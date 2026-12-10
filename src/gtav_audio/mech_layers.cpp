// Real-time turbocharger spool/BOV flutter & acoustic exhaust overrun pop synthesizer.
#include "mech_layers.h"

#include <algorithm>
#include <cmath>

namespace gtav_audio {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

inline float Smoothstep(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / std::max(1e-5f, edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void MechLayers::Biquad::SetBandpass(float freq_hz, float q, float sample_rate) {
  const float fc = std::clamp(freq_hz, 40.0f, sample_rate * 0.42f);
  const float w0 = kTwoPi * fc / sample_rate;
  const float s = std::sin(w0);
  const float c = std::cos(w0);
  const float alpha = s / (2.0f * std::max(0.25f, q));
  const float inv_a0 = 1.0f / (1.0f + alpha);
  b0 = alpha * inv_a0;
  b1 = 0.0f;
  b2 = -alpha * inv_a0;
  a1 = -2.0f * c * inv_a0;
  a2 = (1.0f - alpha) * inv_a0;
}

void MechLayers::Biquad::SetLowpass(float freq_hz, float q, float sample_rate) {
  const float fc = std::clamp(freq_hz, 40.0f, sample_rate * 0.42f);
  const float w0 = kTwoPi * fc / sample_rate;
  const float s = std::sin(w0);
  const float c = std::cos(w0);
  const float alpha = s / (2.0f * std::max(0.25f, q));
  const float inv_a0 = 1.0f / (1.0f + alpha);
  b0 = 0.5f * (1.0f - c) * inv_a0;
  b1 = (1.0f - c) * inv_a0;
  b2 = b0;
  a1 = -2.0f * c * inv_a0;
  a2 = (1.0f - alpha) * inv_a0;
}

void MechLayers::Reset() {
  boost_ = 0.0f;
  prev_throttle_ = 0.0f;
  last_shift_seq_ = 0;
  last_gear_ = 1;
  turbo_bp_.Reset();
  turbo_air_bp_.Reset();
  bov_active_ = false;
  bov_elapsed_ = 0.0f;
  bov_amp_ = 0.0f;
  bov_bp_.Reset();
  pop_cooldown_ = 0.0f;
  overrun_window_ = 0.0f;
  overrun_pops_left_ = 0;
  peak_load_before_lift_ = 0.0f;
  bov_fired_this_block_ = false;
  pop_fired_this_block_ = false;
  for (auto& p : pops_) p = PopGrain{};
}

float MechLayers::RandFloat() {
  rng_ = rng_ * 1664525u + 1013904223u;
  return float(rng_ >> 8) * (1.0f / 16777216.0f);
}

void MechLayers::TriggerBov(float peak_boost, float sample_rate) {
  bov_active_ = true;
  bov_elapsed_ = 0.0f;
  bov_duration_ = 0.24f + 0.12f * peak_boost;
  bov_amp_ = std::clamp(peak_boost * 0.28f, 0.06f, 0.30f);
  bov_flutter_hz_ = 12.0f + 4.0f * RandFloat();
  bov_bp_.Reset();
  bov_bp_.SetBandpass(2100.0f + 700.0f * RandFloat(), 2.2f, sample_rate);
  ++bov_triggers_;
}

void MechLayers::TriggerPop(float strength, float rpm_norm, float sample_rate) {
  PopGrain* slot = &pops_[0];
  for (auto& p : pops_) {
    if (!p.active) {
      slot = &p;
      break;
    }
    if (p.elapsed > slot->elapsed) slot = &p;
  }
  slot->active = true;
  slot->elapsed = 0.0f;
  slot->duration = 0.028f + 0.036f * RandFloat();
  slot->amplitude = std::clamp(strength * (0.28f + 0.14f * RandFloat()), 0.08f, 0.42f);
  // Acoustic exhaust pressure pop: warm low-mid resonant pipe body (180-340 Hz)
  // + dry upper-mid crackle (1.1-2.4 kHz), driven purely by noise bursts (zero sine beeps!).
  slot->body_lp.Reset();
  slot->body_lp.SetLowpass(180.0f + 140.0f * rpm_norm + 60.0f * RandFloat(), 1.8f, sample_rate);
  slot->crack_bp.Reset();
  slot->crack_bp.SetBandpass(1100.0f + 1200.0f * RandFloat(), 1.4f, sample_rate);
  ++pop_triggers_;
}

void MechLayers::RenderAdd(const MechLayerInput& in, uint32_t sample_rate,
                           float* engine_inout, float* exhaust_inout, size_t frames) {
  bov_fired_this_block_ = false;
  pop_fired_this_block_ = false;
  if (!engine_inout || !exhaust_inout || frames == 0 || sample_rate == 0) return;

  const float sr = float(sample_rate);
  const float inv_rate = 1.0f / sr;
  const float block_dt = float(frames) * inv_rate;
  const float rpm = std::clamp(in.rpm_norm, 0.0f, 1.0f);
  const float thr = std::clamp(in.throttle, 0.0f, 1.0f);
  const float ts = std::clamp(in.time_scale, 0.15f, 1.0f);
  const float gain = in.engine_on ? std::clamp(in.master_gain, 0.0f, 2.0f) : 0.0f;

  const bool shifted = (in.shift_seq != last_shift_seq_ && last_shift_seq_ != 0);
  const bool upshifted = shifted && (in.gear > last_gear_);
  const bool downshifted = shifted && (in.gear < last_gear_ && in.gear > 0);
  last_shift_seq_ = in.shift_seq;
  last_gear_ = in.gear;

  const float d_thr = thr - prev_throttle_;
  prev_throttle_ = thr;

  // Turbo boost simulation + BOV flutter trigger.
  if (in.has_turbo && in.engine_on) {
    const float boost_target =
        (thr > 0.30f && rpm > 0.25f) ? (thr * Smoothstep(0.22f, 0.85f, rpm)) : 0.0f;
    const float tau = (boost_target > boost_) ? 0.40f : 0.15f;
    const float alpha = 1.0f - std::exp(-block_dt / tau);
    const float prev_boost = boost_;
    boost_ += (boost_target - boost_) * alpha;

    const bool sharp_lift = (d_thr < -0.32f && thr < 0.20f);
    if (prev_boost > 0.42f && (sharp_lift || upshifted) && (!bov_active_ || bov_elapsed_ > 0.12f)) {
      bov_fired_this_block_ = true;
      if (!in.suppress_procedural_bov) {
        TriggerBov(prev_boost, sr);
      } else {
        ++bov_triggers_;
      }
      boost_ *= 0.45f;
    }
  } else {
    boost_ *= std::exp(-block_dt / 0.12f);
  }

  // Exhaust overrun crackle/pop scheduling (GTA V-authentic: brief 1-3 pop burst after lifting off
  // hard throttle at high RPM, plus high-RPM shifts & rev limiter — never endless coast spam!).
  pop_cooldown_ = std::max(0.0f, pop_cooldown_ - block_dt);
  overrun_window_ = std::max(0.0f, overrun_window_ - block_dt);
  if (thr > 0.35f) {
    peak_load_before_lift_ = std::max(peak_load_before_lift_, thr);
    overrun_window_ = 0.0f;
    overrun_pops_left_ = 0;
  } else {
    peak_load_before_lift_ *= std::exp(-block_dt / 0.35f);
  }
  if (in.engine_on && gain > 1e-3f) {
    const bool damaged_misfire = (in.engine_health < 350.0f && rpm > 0.25f);
    auto fire_pop = [&](float strength) {
      pop_fired_this_block_ = true;
      if (!in.suppress_procedural_pops) {
        TriggerPop(strength, rpm, sr);
      } else {
        ++pop_triggers_;
      }
    };
    if (in.has_overrun_pops || damaged_misfire) {
      // Arm a short overrun pop burst ONLY when snapping off real throttle above 55% RPM.
      if (peak_load_before_lift_ > 0.50f && thr < 0.08f && rpm > 0.55f && overrun_window_ <= 0.0f) {
        overrun_window_ = 0.55f;
        overrun_pops_left_ = (rpm > 0.78f) ? (2 + (RandFloat() < 0.45f ? 1 : 0)) : (1 + (RandFloat() < 0.50f ? 1 : 0));
        peak_load_before_lift_ = 0.0f;
        pop_cooldown_ = std::max(pop_cooldown_, 0.06f + 0.06f * RandFloat());
      }

      if (upshifted && rpm > 0.72f && pop_cooldown_ <= 0.0f) {
        if (RandFloat() < 0.65f) {
          fire_pop(0.75f);
          pop_cooldown_ = 0.28f;
        }
      } else if (downshifted && rpm > 0.52f && pop_cooldown_ <= 0.0f) {
        if (RandFloat() < 0.75f) {
          fire_pop(0.85f);
          pop_cooldown_ = 0.22f;
        }
      } else if (in.rev_limiter_active && pop_cooldown_ <= 0.0f) {
        fire_pop(0.85f);
        pop_cooldown_ = 0.13f + 0.08f * RandFloat();
      } else if (overrun_window_ > 0.0f && overrun_pops_left_ > 0 && rpm > 0.48f && thr < 0.08f &&
                 pop_cooldown_ <= 0.0f) {
        const float intensity = Smoothstep(0.48f, 0.88f, rpm);
        fire_pop(0.55f + 0.35f * intensity);
        --overrun_pops_left_;
        pop_cooldown_ = 0.13f + 0.14f * RandFloat();
      } else if (damaged_misfire && pop_cooldown_ <= 0.0f) {
        fire_pop(0.70f);
        pop_cooldown_ = 0.30f + 0.50f * RandFloat();
      }
    }
  }

  // Realistic turbocharger impeller air-rush + resonant spool (high-Q bandpass noise —
  // organic turbine whoosh with zero synthetic test-oscillator sine beep!).
  const float turbo_level = (in.has_turbo && gain > 1e-4f) ? (boost_ * boost_ * 0.095f * gain) : 0.0f;
  const float turbo_freq = (2400.0f + 4200.0f * boost_) * ts;
  if (turbo_level > 1e-5f) {
    turbo_bp_.SetBandpass(turbo_freq, 14.0f, sr);
    turbo_air_bp_.SetBandpass(1400.0f + 1600.0f * boost_, 2.2f, sr);
  }

  for (size_t i = 0; i < frames; ++i) {
    float eng_add = 0.0f;
    float exh_add = 0.0f;

    if (turbo_level > 1e-5f) {
      const float wn = RandFloat() * 2.0f - 1.0f;
      const float whistle = turbo_bp_.Process(wn);
      const float air = turbo_air_bp_.Process(wn);
      eng_add += (whistle * 0.72f + air * 0.28f) * turbo_level;
    }

    // BOV air-whoosh flutter ("stu-tu-tu" through stable RBJ bandpass).
    if (bov_active_) {
      bov_elapsed_ += inv_rate;
      if (bov_elapsed_ >= bov_duration_) {
        bov_active_ = false;
      } else {
        const float u = bov_elapsed_ / bov_duration_;
        const float env = std::min(1.0f, bov_elapsed_ / 0.012f) * (1.0f - u) * (1.0f - u);
        const float pulse = 0.45f + 0.55f * (0.5f + 0.5f * std::sin(kTwoPi * bov_flutter_hz_ * bov_elapsed_));
        const float white = RandFloat() * 2.0f - 1.0f;
        const float whoosh = bov_bp_.Process(white);
        eng_add += whoosh * env * pulse * bov_amp_ * gain;
      }
    }

    // Acoustic exhaust overrun pops / crackles (broadband combustion burst through pipe filters).
    for (PopGrain& p : pops_) {
      if (!p.active) continue;
      p.elapsed += inv_rate;
      if (p.elapsed >= p.duration) {
        p.active = false;
        continue;
      }
      const float u = p.elapsed / p.duration;
      const float white = RandFloat() * 2.0f - 1.0f;
      // Sharp 3 ms combustion excitation burst decaying exponentially.
      const float excite = white * std::exp(-18.0f * u);
      const float body = p.body_lp.Process(excite * 3.5f);
      const float crack = p.crack_bp.Process(excite * 1.4f);
      const float out = std::tanh((body * 1.4f + crack * 0.75f) * 1.5f) * (1.0f - u);
      exh_add += out * p.amplitude * gain;
    }

    engine_inout[i] += eng_add;
    exhaust_inout[i] += exh_add;
  }
}

}  // namespace gtav_audio
