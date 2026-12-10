// Real-time phase-locked 6-channel pitch-synchronous granular engine synthesizer.
#include "granular_voice.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace gtav_audio {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

// 4-point Catmull-Rom / Hermite cubic interpolation.
inline float SampleHermite(const float* pcm, size_t len, double pos) {
  if (len == 0) return 0.0f;
  if (pos <= 0.0) return pcm[0];
  const size_t i1 = static_cast<size_t>(pos);
  if (i1 + 1 >= len) return pcm[len - 1];

  const float t = static_cast<float>(pos - double(i1));
  const size_t i0 = (i1 > 0) ? (i1 - 1) : 0;
  const size_t i2 = i1 + 1;
  const size_t i3 = (i1 + 2 < len) ? (i1 + 2) : (len - 1);

  const float y0 = pcm[i0];
  const float y1 = pcm[i1];
  const float y2 = pcm[i2];
  const float y3 = pcm[i3];

  const float c0 = y1;
  const float c1 = 0.5f * (y2 - y0);
  const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
  const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
  return ((c3 * t + c2) * t + c1) * t + c0;
}

inline float HannFade(float t) {
  return 0.5f - 0.5f * std::cos(kPi * std::clamp(t, 0.0f, 1.0f));
}

inline float SoftSaturate(float x, float drive) {
  if (drive <= 1.001f) return x;
  return std::tanh(x * drive) / drive;
}

}  // namespace

uint32_t GranularEngineVoice::NextRand() {
  rng_state_ = rng_state_ * 1664525u + 1013904223u;
  return rng_state_;
}

bool GranularEngineVoice::AttachBank(std::shared_ptr<const AwcBank> bank,
                                     const GranularVoiceTuning& tuning) {
  bank_ = std::move(bank);
  tuning_ = tuning;
  active_channel_mask_ = 0;
  if (!bank_) return false;

  static constexpr const char* kStreamNames[kNumGranularChannels] = {
      "engine_accel", "exhaust_accel",
      "engine_decel", "exhaust_decel",
      "engine_idle",  "exhaust_idle",
  };

  for (size_t i = 0; i < kNumGranularChannels; ++i) {
    channels_[i] = ChannelState{};
    const AwcStreamData* st = bank_->FindStreamByName(kStreamNames[i]);
    if (st && st->HasGranular()) {
      channels_[i].stream = st;
      active_channel_mask_ |= (1u << i);
    }
  }

  // Fallback for custom .awc banks with non-standard stream names.
  if (active_channel_mask_ == 0) {
    for (const AwcStreamData& st : bank_->streams) {
      if (st.HasGranular()) {
        channels_[kChEngineAccel].stream = &st;
        active_channel_mask_ |= (1u << kChEngineAccel);
        break;
      }
    }
  }
  if (active_channel_mask_ == 0) return false;

  // Derive Clock 0 bounds cleanly from the primary accel streams (intersecting engine + exhaust
  // accel ranges so neither stretches far past its top recorded grain at redline!).
  float min_hz = 0.0f;
  float max_hz = std::numeric_limits<float>::max();
  int accel_cnt = 0;
  for (size_t i : {kChEngineAccel, kChExhaustAccel}) {
    if (channels_[i].stream) {
      min_hz = std::max(min_hz, channels_[i].stream->min_grain_hz);
      max_hz = std::min(max_hz, channels_[i].stream->max_grain_hz);
      ++accel_cnt;
    }
  }
  if (accel_cnt == 0 || min_hz >= max_hz || !std::isfinite(max_hz)) {
    min_hz = 12.0f;
    max_hz = 48.0f;
    for (size_t i = 0; i < kChEngineIdle; ++i) {
      if (channels_[i].stream) {
        min_hz = channels_[i].stream->min_grain_hz;
        max_hz = channels_[i].stream->max_grain_hz;
        break;
      }
    }
  }

  const float min_lo = min_hz * 0.80f;
  const float min_hi = std::max(min_lo, max_hz * 0.60f);
  clock0_min_hz_ = (tuning_.clock0_min_hz > 0.0f)
                       ? std::clamp(tuning_.clock0_min_hz, min_lo, min_hi)
                       : min_hz;
  const float max_lo = clock0_min_hz_ + 8.0f;
  const float max_hi = std::max(max_lo, max_hz * 1.18f);
  clock0_max_hz_ = (tuning_.clock0_max_hz > 0.0f)
                       ? std::clamp(tuning_.clock0_max_hz, max_lo, max_hi)
                       : max_hz;
  if (clock0_max_hz_ <= clock0_min_hz_ + 1.0f) clock0_max_hz_ = clock0_min_hz_ + 30.0f;

  // Derive Clock 1 (idle) Hz from idle streams.
  float idle_sum = 0.0f;
  int idle_cnt = 0;
  for (size_t i : {kChEngineIdle, kChExhaustIdle}) {
    if (channels_[i].stream) {
      idle_sum += 0.5f * (channels_[i].stream->min_grain_hz + channels_[i].stream->max_grain_hz);
      ++idle_cnt;
    }
  }
  if (tuning_.clock1_hz > 0.0f) {
    clock1_hz_ = tuning_.clock1_hz;
  } else if (idle_cnt > 0) {
    clock1_hz_ = idle_sum / float(idle_cnt);
  } else {
    clock1_hz_ = clock0_min_hz_;
  }

  Reset();
  return true;
}

void GranularEngineVoice::Reset() {
  clock0_phase_ = 0.0;
  clock1_phase_ = 0.0;
  rev_limit_cycle_ = 0;
  rev_limit_cutting_ = false;
  rev_cut_env_ = 0.0f;
  smoothed_rpm_ = 0.0f;
  smoothed_load_ = 0.0f;
  smoothed_gain_ = 0.0f;
  prev_smoothed_rpm_ = 0.0f;
  smoothed_rpm_deriv_ = 0.0f;
  wobble_elapsed_ = 10.0f;
  last_shift_seq_ = 0;

  for (size_t i = 0; i < kNumGranularChannels; ++i) {
    ChannelState& ch = channels_[i];
    ch.cur_grain = 0;
    ch.cur_gain_scale = 1.0f;
    ch.fading = false;
    ch.tail_pos = 0.0;
    ch.tail_step = 1.0;
    ch.tail_gain_scale = 1.0f;
    ch.fade_pos = 0;
    ch.active_loop = -1;
    ch.loop_cursor = 0;
    if (ch.stream && ch.stream->HasGranular()) {
      const float init_hz = (i >= kChEngineIdle) ? clock1_hz_ : clock0_min_hz_;
      ch.cur_grain = ch.stream->FindNearestGrainByHz(init_hz);
    }
  }
}

uint32_t GranularEngineVoice::PickNextGrain(ChannelState& ch, float target_hz,
                                            bool steady_rpm, bool is_idle_channel) {
  const AwcStreamData& st = *ch.stream;
  const size_t n = st.grains.size();
  if (n <= 1) return 0;

  if (is_idle_channel) {
    return static_cast<uint32_t>((ch.cur_grain + 1u) % n);
  }

  // Steady RPM: walk curated GranularLoops to avoid buzzing on a single grain.
  if (steady_rpm && !st.loops.empty()) {
    int32_t chosen_loop = -1;
    float best_dist = std::numeric_limits<float>::max();
    for (size_t l = 0; l < st.loops.size(); ++l) {
      const GranularLoop& gl = st.loops[l];
      if (gl.grain_indices.size() < 2) continue;
      if (target_hz >= gl.min_hz * 0.94f && target_hz <= gl.max_hz * 1.06f) {
        const float d = std::fabs(gl.avg_hz - target_hz);
        if (d < best_dist) {
          best_dist = d;
          chosen_loop = static_cast<int32_t>(l);
        }
      }
    }
    if (chosen_loop >= 0) {
      const GranularLoop& gl = st.loops[size_t(chosen_loop)];
      if (chosen_loop != ch.active_loop) {
        ch.active_loop = chosen_loop;
        ch.loop_cursor = 0;
      } else {
        ch.loop_cursor = (ch.loop_cursor + 1u) % gl.grain_indices.size();
      }
      return gl.grain_indices[ch.loop_cursor];
    }
  }
  ch.active_loop = -1;

  // Prefer natural consecutive grain (cur_grain + 1) whenever its pitch is still close to target_hz,
  // giving seamless bit-exact continuous playback during smooth accelerations & coast-downs!
  if (ch.cur_grain + 1u < n) {
    const float next_hz = st.grains[ch.cur_grain + 1u].pitch_hz;
    if (std::fabs(next_hz - target_hz) <= target_hz * 0.035f) {
      return ch.cur_grain + 1u;
    }
  }

  uint32_t nearest = st.FindNearestGrainByHz(target_hz);

  // If pinned on the same grain (e.g. holding steady near redline outside a loop),
  // walk back-and-forth across the top 4-6 grains rather than repeating 1 single grain.
  if (nearest == ch.cur_grain && n >= 4) {
    const uint32_t span = std::min<uint32_t>(4u, static_cast<uint32_t>(n - 1));
    const int32_t step = (NextRand() & 1u) ? 1 : -1;
    int32_t cand = int32_t(nearest) + step;
    if (cand < 0) cand = 1;
    if (cand >= int32_t(n)) cand = int32_t(n) - 1 - int32_t(NextRand() % span);
    if (std::fabs(st.grains[size_t(cand)].pitch_hz - target_hz) <= target_hz * 0.08f) {
      nearest = static_cast<uint32_t>(cand);
    }
  }
  return nearest;
}

void GranularEngineVoice::AdvanceChannelCycle(ChannelState& ch, float target_hz,
                                              float cycle_step_per_sample,
                                              bool steady_rpm, bool is_idle_channel,
                                              float new_gain_scale,
                                              uint32_t fade_len_samples) {
  if (!ch.stream || ch.stream->grains.empty()) return;
  const AwcStreamData& st = *ch.stream;
  const GranularGrain& prev_g = st.grains[ch.cur_grain];
  const uint32_t next_idx = PickNextGrain(ch, target_hz, steady_rpm, is_idle_channel);
  const GranularGrain& next_g = st.grains[next_idx];

  // If the new grain starts right where the previous grain ended AND gain didn't jump,
  // playback is already 100% sample-continuous (zero crossfade needed!).
  const bool seamless = (next_g.sample_start == prev_g.sample_end) &&
                        (std::fabs(new_gain_scale - ch.cur_gain_scale) < 1e-4f);

  if (!seamless && prev_g.sample_end < st.pcm.size()) {
    // Phase-aligned OLA: continue reading the outgoing grain's natural post-grain tail
    // [prev_end, prev_end + fade] (phase 0..+phi) while crossfading into [next_start, next_start + fade]!
    const double prev_len = double(std::max<uint32_t>(64u, prev_g.sample_end - prev_g.sample_start));
    ch.fading = true;
    ch.tail_pos = double(prev_g.sample_end);
    ch.tail_step = prev_len * double(cycle_step_per_sample);
    ch.tail_gain_scale = ch.cur_gain_scale;
    ch.fade_pos = 0;
    // Clamp fade length so tail never runs past end of PCM buffer or past half a cycle.
    const uint32_t max_tail = static_cast<uint32_t>(
        std::max(1.0, (double(st.pcm.size() - prev_g.sample_end) - 2.0) / std::max(0.25, ch.tail_step)));
    const uint32_t half_cycle = static_cast<uint32_t>(0.35 / std::max(1e-5, double(cycle_step_per_sample)));
    ch.fade_len = std::min({fade_len_samples, max_tail, std::max<uint32_t>(16u, half_cycle)});
    if (ch.fade_len < 8u) ch.fading = false;
  } else {
    ch.fading = false;
  }

  ch.cur_grain = next_idx;
  ch.cur_gain_scale = new_gain_scale;
}

float GranularEngineVoice::SampleChannel(ChannelState& ch, double clock_phase) {
  if (!ch.stream || ch.stream->grains.empty()) return 0.0f;
  const AwcStreamData& st = *ch.stream;
  const GranularGrain& g = st.grains[ch.cur_grain];
  const double len = double(g.sample_end - g.sample_start);
  const double pos = double(g.sample_start) + clock_phase * len;
  const float s_new = SampleHermite(st.pcm.data(), st.pcm.size(), pos) * ch.cur_gain_scale;

  if (!ch.fading) return s_new;

  const float s_old = SampleHermite(st.pcm.data(), st.pcm.size(), ch.tail_pos) * ch.tail_gain_scale;
  ch.tail_pos += ch.tail_step;

  const float t = float(ch.fade_pos) / float(std::max<uint32_t>(1u, ch.fade_len));
  const float w_new = HannFade(t);
  ++ch.fade_pos;
  if (ch.fade_pos >= ch.fade_len) ch.fading = false;

  return s_old * (1.0f - w_new) + s_new * w_new;
}

void GranularEngineVoice::Render(const GranularControlInput& ctrl, uint32_t output_sample_rate,
                                 float* engine_out, float* exhaust_out, size_t frames) {
  if (!engine_out || !exhaust_out || frames == 0) return;
  if (!IsReady() || output_sample_rate == 0) {
    std::fill_n(engine_out, frames, 0.0f);
    std::fill_n(exhaust_out, frames, 0.0f);
    return;
  }

  const float inv_rate = 1.0f / float(output_sample_rate);
  const float block_dt = float(frames) * inv_rate;
  const uint32_t fade_len_samples = std::max<uint32_t>(24u, output_sample_rate / 750u);  // ~1.3 ms

  if (ctrl.shift_seq != last_shift_seq_) {
    if (last_shift_seq_ != 0) wobble_elapsed_ = 0.0f;
    last_shift_seq_ = ctrl.shift_seq;
  }

  const float target_rpm = std::clamp(ctrl.rpm_norm, 0.0f, 1.0f);
  const float target_throttle = std::clamp(ctrl.throttle, 0.0f, 1.0f);
  const float target_gain = ctrl.engine_on ? std::clamp(ctrl.master_gain, 0.0f, 2.0f) : 0.0f;
  const float time_scale = std::clamp(ctrl.time_scale, 0.15f, 1.0f);
  const float doppler = std::clamp(ctrl.doppler_ratio, 0.70f, 1.40f);

  // Compute RPM derivative from smoothed_rpm_ and low-pass filter (~55 ms tau) so 60 Hz
  // telemetry updates never alias into 0/0/3x spikes across 187.5 Hz audio blocks!
  const float raw_deriv = (block_dt > 1e-5f) ? ((smoothed_rpm_ - prev_smoothed_rpm_) / block_dt) : 0.0f;
  prev_smoothed_rpm_ = smoothed_rpm_;
  const float deriv_alpha = 1.0f - std::exp(-block_dt / 0.055f);
  smoothed_rpm_deriv_ += (raw_deriv - smoothed_rpm_deriv_) * deriv_alpha;
  const bool steady_rpm = std::fabs(smoothed_rpm_deriv_) < 0.15f;

  // Physical load synthesis: responsive attack, smooth lift-off release.
  const float load_target = std::clamp(target_throttle * 0.90f + std::max(0.0f, smoothed_rpm_deriv_) * 0.25f,
                                       0.0f, 1.0f);

  const float rpm_alpha = 1.0f - std::exp(-inv_rate / 0.022f);
  const float load_tau = (load_target > smoothed_load_) ? 0.040f : 0.120f;
  const float load_alpha = 1.0f - std::exp(-inv_rate / load_tau);
  const float gain_alpha = 1.0f - std::exp(-inv_rate / 0.025f);
  const float rev_cut_alpha = 1.0f - std::exp(-inv_rate / 0.004f);

  const bool has_decel_eng = (active_channel_mask_ & (1u << kChEngineDecel)) != 0;
  const bool has_decel_exh = (active_channel_mask_ & (1u << kChExhaustDecel)) != 0;
  const bool has_idle_eng = (active_channel_mask_ & (1u << kChEngineIdle)) != 0;
  const bool has_idle_exh = (active_channel_mask_ & (1u << kChExhaustIdle)) != 0;

  for (size_t i = 0; i < frames; ++i) {
    smoothed_rpm_ += (target_rpm - smoothed_rpm_) * rpm_alpha;
    smoothed_load_ += (load_target - smoothed_load_) * load_alpha;
    smoothed_gain_ += (target_gain - smoothed_gain_) * gain_alpha;

    if (smoothed_gain_ < 1e-5f && target_gain < 1e-5f) {
      engine_out[i] = 0.0f;
      exhaust_out[i] = 0.0f;
      continue;
    }

    // Subtle GTA V drivetrain wobble + brief clutch dip during gear shifts.
    float wobble_pitch_mult = 1.0f;
    float wobble_vol_mult = 1.0f;
    if (wobble_elapsed_ < tuning_.wobble_length_sec && tuning_.wobble_length_sec > 0.001f) {
      const float env = 1.0f - (wobble_elapsed_ / tuning_.wobble_length_sec);
      const float osc = std::sin(kTwoPi * tuning_.wobble_speed_hz * wobble_elapsed_) * env;
      wobble_pitch_mult = std::pow(2.0f, (osc * tuning_.wobble_pitch_cents) / 1200.0f);
      wobble_vol_mult = std::pow(10.0f, (osc * tuning_.wobble_vol_db) / 20.0f);

      if (wobble_elapsed_ < tuning_.clutch_dip_sec && tuning_.clutch_dip_sec > 0.001f) {
        const float cu = wobble_elapsed_ / tuning_.clutch_dip_sec;
        const float dip = std::sin(kPi * cu);  // smooth 0 -> 1 -> 0 dip
        wobble_vol_mult *= (1.0f - dip * (1.0f - tuning_.clutch_dip_gain));
      }
      wobble_elapsed_ += inv_rate;
    }

    // Smooth fuel-cut envelope (4 ms attack/release, coefficient hoisted outside loop).
    const float rev_cut_target = (ctrl.rev_limiter_active && rev_limit_cutting_) ? 1.0f : 0.0f;
    rev_cut_env_ += (rev_cut_target - rev_cut_env_) * rev_cut_alpha;

    const float rev_pitch_mult = 1.0f - rev_cut_env_ * tuning_.rev_limiter_pitch_drop;
    const float rev_vol_mult = 1.0f - rev_cut_env_ * std::clamp(tuning_.rev_limiter_volume_cut, 0.0f, 0.55f);

    const float pitch_mult = time_scale * doppler * wobble_pitch_mult * rev_pitch_mult;
    const float clock0_hz = clock0_min_hz_ + smoothed_rpm_ * (clock0_max_hz_ - clock0_min_hz_);
    const float c0_step = (clock0_hz * pitch_mult) * inv_rate;
    const float c1_step = (clock1_hz_ * pitch_mult) * inv_rate;

    // Advance Clock 0 (shared by ALL 4 Accel/Decel engine + exhaust channels!).
    clock0_phase_ += double(c0_step);
    if (clock0_phase_ >= 1.0) {
      clock0_phase_ -= std::floor(clock0_phase_);
      if (ctrl.rev_limiter_active) {
        const uint32_t cycle = tuning_.rev_limiter_grains_to_play + tuning_.rev_limiter_grains_to_skip;
        const uint32_t ph = (cycle > 0) ? (rev_limit_cycle_ % cycle) : 0;
        ++rev_limit_cycle_;
        rev_limit_cutting_ = (ph >= tuning_.rev_limiter_grains_to_play);
      } else {
        rev_limit_cycle_ = 0;
        rev_limit_cutting_ = false;
      }
      for (size_t c = 0; c < kChEngineIdle; ++c) {
        if (active_channel_mask_ & (1u << c)) {
          AdvanceChannelCycle(channels_[c], clock0_hz, c0_step, steady_rpm, false,
                              1.0f, fade_len_samples);
        }
      }
    }

    // Advance Clock 1 (shared by Engine Idle + Exhaust Idle).
    clock1_phase_ += double(c1_step);
    if (clock1_phase_ >= 1.0) {
      clock1_phase_ -= std::floor(clock1_phase_);
      for (size_t c = kChEngineIdle; c < kNumGranularChannels; ++c) {
        if (active_channel_mask_ & (1u << c)) {
          AdvanceChannelCycle(channels_[c], clock1_hz_, c1_step, true, true,
                              1.0f, fade_len_samples);
        }
      }
    }

    // Equal-power Accel/Decel + smooth Idle blend.
    // During a rev-limiter fuel cut, combustion load drops sharply into the high-RPM Decel layer
    // so the engine stays roaring while bouncing rhythmically ("bap-bap-bap") instead of muting!
    const float eff_load = std::clamp(smoothed_load_ * (1.0f - 0.85f * rev_cut_env_), 0.0f, 1.0f);
    const float g_accel = std::sqrt(eff_load);
    const float g_decel = std::sqrt(1.0f - eff_load);

    const float rpm_idle_t = 1.0f - std::clamp(smoothed_rpm_ / 0.16f, 0.0f, 1.0f);
    const float thr_idle_t = 1.0f - std::clamp(target_throttle / 0.12f, 0.0f, 1.0f);
    const float idle_blend = rpm_idle_t * thr_idle_t;
    const float rev_blend = std::sqrt(std::clamp(1.0f - idle_blend, 0.0f, 1.0f));
    const float idle_gain = std::sqrt(std::clamp(idle_blend, 0.0f, 1.0f));

    float eng = 0.0f;
    float exh = 0.0f;

    if (active_channel_mask_ & (1u << kChEngineAccel)) {
      const float s = SampleChannel(channels_[kChEngineAccel], clock0_phase_);
      const float w = has_decel_eng ? g_accel : 1.0f;
      eng += s * w * tuning_.channel_gain[kChEngineAccel] * (has_idle_eng ? rev_blend : 1.0f);
    }
    if (active_channel_mask_ & (1u << kChExhaustAccel)) {
      const float s = SampleChannel(channels_[kChExhaustAccel], clock0_phase_);
      const float w = has_decel_exh ? g_accel : 1.0f;
      exh += s * w * tuning_.channel_gain[kChExhaustAccel] * (has_idle_exh ? rev_blend : 1.0f);
    }
    if (has_decel_eng) {
      const float s = SampleChannel(channels_[kChEngineDecel], clock0_phase_);
      eng += s * g_decel * tuning_.channel_gain[kChEngineDecel] * (has_idle_eng ? rev_blend : 1.0f);
    }
    if (has_decel_exh) {
      const float s = SampleChannel(channels_[kChExhaustDecel], clock0_phase_);
      exh += s * g_decel * tuning_.channel_gain[kChExhaustDecel] * (has_idle_exh ? rev_blend : 1.0f);
    }
    if (has_idle_eng && idle_gain > 1e-4f) {
      eng += SampleChannel(channels_[kChEngineIdle], clock1_phase_) * idle_gain *
             tuning_.channel_gain[kChEngineIdle];
    }
    if (has_idle_exh && idle_gain > 1e-4f) {
      exh += SampleChannel(channels_[kChExhaustIdle], clock1_phase_) * idle_gain *
             tuning_.channel_gain[kChExhaustIdle];
    }

    const float bus_mod = wobble_vol_mult * rev_vol_mult;
    eng = (eng * tuning_.engine_bus_gain * bus_mod) * smoothed_gain_;
    exh = (exh * tuning_.exhaust_bus_gain * bus_mod) * smoothed_gain_;
    if (tuning_.exhaust_sat_drive > 1.01f) {
      const float sat_drive = 1.0f + (tuning_.exhaust_sat_drive - 1.0f) * eff_load;
      exh = SoftSaturate(exh, sat_drive);
    }

    engine_out[i] = eng;
    exhaust_out[i] = exh;
  }
}

}  // namespace gtav_audio
