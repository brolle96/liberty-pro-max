// Tier 2 3D Spatial Audio DSP implementation (VBAP 5.1, dual emitters, Doppler,
// cabin Butterworth LPF, and 8-line Walsh-Hadamard FDN tunnel reverb).
#include "spatial_dsp.h"

#include <algorithm>
#include <cmath>

namespace gtav_audio {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kHalfPi = 1.57079632679489661923f;
constexpr float kDegToRad = kPi / 180.0f;
constexpr float kSpeedOfSound = 343.0f;

inline Vec3 Sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 AddScaled(const Vec3& a, const Vec3& b, float s) {
  return {a.x + b.x * s, a.y + b.y * s, a.z + b.z * s};
}
inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Len(const Vec3& v) { return std::sqrt(Dot(v, v)); }

inline float DbToLinear(float db) { return std::pow(10.0f, db / 20.0f); }

inline float ComputeConeGain(const Vec3& dir_to_listener, const Vec3& cone_axis, float max_cone_db) {
  if (max_cone_db >= -0.05f) return 1.0f;
  const float c = std::clamp(Dot(dir_to_listener, cone_axis), -1.0f, 1.0f);
  // Full gain inside front hemisphere (c >= 0.2), smoothly attenuating to max_cone_db behind (c <= -0.6).
  const float t = std::clamp((0.2f - c) / 0.8f, 0.0f, 1.0f);
  const float db = std::clamp(max_cone_db, -14.0f, 0.0f) * t;
  return DbToLinear(db);
}

inline float ComputeDistanceAtten(float dist, float rolloff_scale, bool is_player) {
  const float max_dist = is_player ? 90.0f : 55.0f;
  if (dist >= max_dist) return 0.0f;
  // Retail game.dat151.rel stores max_rolloff_player = 6.0 and max_rolloff_npc = 3.0.
  // Normalize by 3.0 so NPC = 1.0 (steep drop into street ambience) and Player = 2.0 (2:1 separation!),
  // instead of saturating both at 2.2 (+6 to +12 dB overly loud AI traffic!).
  const float norm_rolloff = (rolloff_scale > 2.2f) ? (rolloff_scale / 3.0f) : rolloff_scale;
  const float scale = std::clamp(norm_rolloff, 0.45f, 2.0f);
  const float d_eff = std::max(0.0f, dist - 2.4f);
  // Steep inverse-square-like acoustic rolloff so distant AI traffic drops cleanly into ambience:
  //   3 m -> 0.89 (-1 dB), 10 m -> 0.26 (-12 dB), 20 m -> 0.08 (-22 dB), 35 m -> 0.028 (-31 dB).
  const float u = d_eff / (5.5f * scale);
  float atten = 1.0f / (1.0f + u * (1.0f + d_eff / (7.5f * scale)));
  const float fade_start = max_dist - 15.0f;
  if (dist > fade_start) {
    atten *= std::clamp((max_dist - dist) / 15.0f, 0.0f, 1.0f);
  }
  return atten;
}

}  // namespace

Vbap51Gains Compute51Vbap(float lx, float lz, float near_blend) {
  Vbap51Gains g;
  const float horiz = std::sqrt(lx * lx + lz * lz);
  if (horiz < 1e-5f) {
    g.fl = g.fr = 0.50f;
    g.fc = 0.35f;
    g.bl = g.br = 0.35f;
    return g;
  }

  // Azimuth angle in degrees: 0 = front center, +30 = FR, -30 = FL, +110 = BR, -110 = BL, +-180 = rear.
  const float deg = std::atan2(lx, lz) / kDegToRad;

  auto pair_pan = [](float a, float a0, float a1, float& g0, float& g1) {
    const float t = std::clamp((a - a0) / std::max(1e-4f, a1 - a0), 0.0f, 1.0f);
    g0 = std::cos(t * kHalfPi);
    g1 = std::sin(t * kHalfPi);
  };

  if (deg >= 0.0f && deg <= 30.0f) {
    pair_pan(deg, 0.0f, 30.0f, g.fc, g.fr);
  } else if (deg < 0.0f && deg >= -30.0f) {
    pair_pan(-deg, 0.0f, 30.0f, g.fc, g.fl);
  } else if (deg > 30.0f && deg <= 110.0f) {
    pair_pan(deg, 30.0f, 110.0f, g.fr, g.br);
  } else if (deg < -30.0f && deg >= -110.0f) {
    pair_pan(-deg, 30.0f, 110.0f, g.fl, g.bl);
  } else if (deg > 110.0f) {
    pair_pan(deg, 110.0f, 250.0f, g.br, g.bl);  // wraps across rear 180 deg to -110 (= +250)
  } else {
    pair_pan(-deg, 110.0f, 250.0f, g.bl, g.br);
  }

  // Near-field widening: gently distributes close front-center sources into FL/FR/BL/BR
  // so chase-cam engine+exhaust sound wide & lush without double-summing into FC clipping!
  const float nb = std::clamp(near_blend, 0.0f, 0.65f);
  if (nb > 1e-4f) {
    const float keep = 1.0f - nb;
    const float omni = nb * 0.44f;
    g.fl = g.fl * keep + omni;
    g.fr = g.fr * keep + omni;
    g.fc = g.fc * keep * 0.72f + omni * 0.25f;
    g.bl = g.bl * keep + omni * 0.65f;
    g.br = g.br * keep + omni * 0.65f;
  }
  return g;
}

DualEmitterSpatial ComputeDualEmitterSpatial(const VehicleTelemetry& veh,
                                             const ListenerTelemetry& listener,
                                             bool is_player,
                                             bool rear_engine,
                                             float engine_max_cone_db,
                                             float exhaust_max_cone_db,
                                             float rolloff_scale,
                                             bool enable_doppler) {
  DualEmitterSpatial out;

  // If listener matrix isn't available yet: keep player balanced, NEVER blast distant AI at 1.0!
  if (!listener.valid) {
    if (!is_player) {
      out.audible = false;
      return out;
    }
    out.engine_pan.fl = out.engine_pan.fr = rear_engine ? 0.34f : 0.56f;
    out.engine_pan.fc = rear_engine ? 0.16f : 0.34f;
    out.engine_pan.bl = out.engine_pan.br = rear_engine ? 0.54f : 0.14f;
    out.exhaust_pan.fl = out.exhaust_pan.fr = 0.36f;
    out.exhaust_pan.fc = 0.12f;
    out.exhaust_pan.bl = out.exhaust_pan.br = 0.62f;
    out.engine_gain = 1.0f;
    out.exhaust_gain = 1.0f;
    out.audible = true;
    return out;
  }

  const Vec3 center_delta = Sub(veh.pos, listener.pos);
  const float center_dist = Len(center_delta);
  out.distance = center_dist;
  const float max_dist = is_player ? 90.0f : 55.0f;
  if (center_dist >= max_dist) {
    out.audible = false;
    return out;
  }

  // World-space front hood (or rear mid-engine) & rear tailpipe emitter positions.
  const Vec3 eng_pos = AddScaled(veh.pos, veh.forward, rear_engine ? -1.15f : 1.35f);
  const Vec3 exh_pos = AddScaled(veh.pos, veh.forward, -1.95f);

  const Vec3 eng_vec = Sub(eng_pos, listener.pos);
  const Vec3 exh_vec = Sub(exh_pos, listener.pos);
  const float eng_dist = Len(eng_vec);
  const float exh_dist = Len(exh_vec);

  // Near-field widening when camera is within ~5.5 m (player chase/bonnet cam).
  const float eng_near = std::clamp(1.0f - (eng_dist - 1.5f) / 6.0f, 0.0f, 0.50f);
  const float exh_near = std::clamp(1.0f - (exh_dist - 1.5f) / 6.0f, 0.0f, 0.45f);

  // Transform emitter vectors into listener-local frame (right, forward).
  const float eng_lx = Dot(eng_vec, listener.right);
  const float eng_lz = Dot(eng_vec, listener.forward);
  const float exh_lx = Dot(exh_vec, listener.right);
  const float exh_lz = Dot(exh_vec, listener.forward);

  out.engine_pan = Compute51Vbap(eng_lx, eng_lz, eng_near);
  out.exhaust_pan = Compute51Vbap(exh_lx, exh_lz, exh_near);

  // Directional cone attenuation (engine radiates forward / mid-rear; exhaust radiates backward).
  const Vec3 eng_to_l = (eng_dist > 1e-4f)
                            ? Vec3{-eng_vec.x / eng_dist, -eng_vec.y / eng_dist, -eng_vec.z / eng_dist}
                            : Vec3{0.0f, 1.0f, 0.0f};
  const Vec3 exh_to_l = (exh_dist > 1e-4f)
                            ? Vec3{-exh_vec.x / exh_dist, -exh_vec.y / exh_dist, -exh_vec.z / exh_dist}
                            : Vec3{0.0f, -1.0f, 0.0f};
  const Vec3 eng_axis = rear_engine ? Vec3{-veh.forward.x, -veh.forward.y, -veh.forward.z} : veh.forward;
  const Vec3 exh_axis = {-veh.forward.x, -veh.forward.y, -veh.forward.z};

  const float eng_cone = ComputeConeGain(eng_to_l, eng_axis, engine_max_cone_db);
  const float exh_cone = ComputeConeGain(exh_to_l, exh_axis, exhaust_max_cone_db);

  out.engine_gain = ComputeDistanceAtten(eng_dist, rolloff_scale, is_player) * eng_cone;
  out.exhaust_gain = ComputeDistanceAtten(exh_dist, rolloff_scale, is_player) * exh_cone;

  // 3D Doppler shift (radial relative velocity).
  if (enable_doppler && center_dist > 1.5f) {
    const Vec3 dir = {center_delta.x / center_dist, center_delta.y / center_dist, center_delta.z / center_dist};
    const Vec3 rel_vel = Sub(veh.vel, listener.vel);
    const float v_radial = Dot(rel_vel, dir);  // >0 receding, <0 approaching
    const float denom = std::max(50.0f, kSpeedOfSound + v_radial);
    out.doppler_ratio = std::clamp(kSpeedOfSound / denom, 0.72f, 1.38f);
  } else {
    out.doppler_ratio = 1.0f;
  }

  out.audible = (out.engine_gain > 0.004f) || (out.exhaust_gain > 0.004f);
  return out;
}

float SpatialSmoother::SetTarget(const DualEmitterSpatial& spat, float eng_scale, float exh_scale,
                                 float sample_rate, float tau_sec) {
  const float eg = spat.audible ? (spat.engine_gain * eng_scale) : 0.0f;
  const float xg = spat.audible ? (spat.exhaust_gain * exh_scale) : 0.0f;
  tgt_[0] = spat.engine_pan.fl * eg;
  tgt_[1] = spat.engine_pan.fr * eg;
  tgt_[2] = spat.engine_pan.fc * eg;
  tgt_[3] = spat.engine_pan.bl * eg;
  tgt_[4] = spat.engine_pan.br * eg;
  tgt_[5] = spat.exhaust_pan.fl * xg;
  tgt_[6] = spat.exhaust_pan.fr * xg;
  tgt_[7] = spat.exhaust_pan.fc * xg;
  tgt_[8] = spat.exhaust_pan.bl * xg;
  tgt_[9] = spat.exhaust_pan.br * xg;
  tgt_eng_gain_ = spat.audible ? eg : 0.0f;
  tgt_exh_gain_ = spat.audible ? xg : 0.0f;
  if (!initialized_) {
    for (int i = 0; i < 10; ++i) cur_[i] = tgt_[i];
    cur_eng_gain_ = tgt_eng_gain_;
    cur_exh_gain_ = tgt_exh_gain_;
    initialized_ = true;
  }
  return 1.0f - std::exp(-1.0f / std::max(1.0f, sample_rate * std::max(0.001f, tau_sec)));
}

void SpatialSmoother::StepAndAdd(float alpha, float eng_sample, float exh_sample, float bed[6]) {
  for (int i = 0; i < 10; ++i) {
    cur_[i] += (tgt_[i] - cur_[i]) * alpha;
  }
  cur_eng_gain_ += (tgt_eng_gain_ - cur_eng_gain_) * alpha;
  cur_exh_gain_ += (tgt_exh_gain_ - cur_exh_gain_) * alpha;
  bed[0] += eng_sample * cur_[0] + exh_sample * cur_[5];  // FL
  bed[1] += eng_sample * cur_[1] + exh_sample * cur_[6];  // FR
  bed[2] += eng_sample * cur_[2] + exh_sample * cur_[7];  // FC
  bed[4] += eng_sample * cur_[3] + exh_sample * cur_[8];  // BL
  bed[5] += eng_sample * cur_[4] + exh_sample * cur_[9];  // BR
}

float ComputeTunnelWetness(const WorldAudioState& world) {
  // Drive tunnel/garage/underpass reverb ONLY from GTA IV's real acoustic environment wetness
  // (audEnvironment +0x174C / +0x1754..+0x1760) + true interior flags — NEVER from CAudioZones
  // box count (0x01359A90), which includes open-air neighborhood/park/bridge boxes!
  float wet = 0.0f;
  if (world.interior_scene) wet = std::max(wet, 0.34f);
  if (world.interior_fade > 0.02f) wet = std::max(wet, 0.40f * std::clamp(world.interior_fade, 0.0f, 1.0f));
  if (world.env_reverb_wet > 0.02f) {
    wet = std::max(wet, 0.48f * std::clamp(world.env_reverb_wet, 0.0f, 1.0f));
  }
  return std::clamp(wet, 0.0f, 0.50f);
}

void CabinLowPass::Reset() {
  for (int i = 0; i < 5; ++i) {
    z1_[i] = 0.0f;
    z2_[i] = 0.0f;
  }
}

void CabinLowPass::SetCutoff(float cutoff_hz, float sample_rate) {
  if (sample_rate <= 0.0f || cutoff_hz >= sample_rate * 0.40f) {
    bypass_ = true;
    return;
  }
  bypass_ = false;
  const float fc = std::clamp(cutoff_hz, 400.0f, sample_rate * 0.40f);
  const float w0 = kTwoPi * fc / sample_rate;
  const float s = std::sin(w0);
  const float c = std::cos(w0);
  // 2-pole Butterworth (Q = 0.7071).
  const float alpha = s / (2.0f * 0.70710678f);
  const float inv_a0 = 1.0f / (1.0f + alpha);
  b0_ = 0.5f * (1.0f - c) * inv_a0;
  b1_ = (1.0f - c) * inv_a0;
  b2_ = b0_;
  a1_ = -2.0f * c * inv_a0;
  a2_ = (1.0f - alpha) * inv_a0;
}

float CabinLowPass::ProcessSample(float x, int ch) {
  if (bypass_) return x;
  const float y = b0_ * x + z1_[ch];
  z1_[ch] = b1_ * x - a1_ * y + z2_[ch];
  z2_[ch] = b2_ * x - a2_ * y;
  return y;
}

void CabinLowPass::ProcessFrame5(float& fl, float& fr, float& fc, float& bl, float& br) {
  if (bypass_) return;
  fl = ProcessSample(fl, 0);
  fr = ProcessSample(fr, 1);
  fc = ProcessSample(fc, 2);
  bl = ProcessSample(bl, 3);
  br = ProcessSample(br, 4);
}

TunnelReverbFdn::TunnelReverbFdn() { Reset(); }

void TunnelReverbFdn::Reset() {
  for (auto& line : buf_) line.fill(0.0f);
  idx_.fill(0);
  damp_lp_.fill(0.0f);
  smoothed_wet_ = 0.0f;
  active_tail_ = false;
}

void TunnelReverbFdn::ProcessSample(float input, float sample_rate, float wet_gain,
                                    float& out_fl, float& out_fr, float& out_bl, float& out_br) {
  const float target_wet = std::clamp(wet_gain, 0.0f, 0.65f);
  if (sample_rate != cached_sr_ && sample_rate > 0.0f) {
    cached_sr_ = sample_rate;
    wet_alpha_ = 1.0f - std::exp(-1.0f / std::max(1.0f, sample_rate * 0.12f));
    damp_a_ = 1.0f - std::exp(-kTwoPi * 4200.0f / std::max(8000.0f, sample_rate));
  }

  smoothed_wet_ += (target_wet - smoothed_wet_) * wet_alpha_;

  // Outdoors bypass: zero per-sample FDN cost once wet envelope reaches silence.
  if (smoothed_wet_ < 1e-4f && target_wet < 1e-4f) {
    if (active_tail_) Reset();
    out_fl = out_fr = out_bl = out_br = 0.0f;
    return;
  }
  active_tail_ = true;

  // Read delayed outputs + apply concrete-wall 1-pole HF damping (~4.2 kHz).
  float y[kLines];
  for (size_t i = 0; i < kLines; ++i) {
    const float raw = buf_[i][idx_[i]];
    damp_lp_[i] += damp_a_ * (raw - damp_lp_[i]);
    y[i] = damp_lp_[i];
  }

  // Fast 8-point orthonormal Walsh-Hadamard transform (norm factor = 1 / sqrt(8) = 0.35355339).
  float h[kLines];
  for (size_t i = 0; i < kLines; ++i) h[i] = y[i];
  // Stage 1 (stride 1)
  for (size_t i = 0; i < kLines; i += 2) {
    const float a = h[i], b = h[i + 1];
    h[i] = a + b;
    h[i + 1] = a - b;
  }
  // Stage 2 (stride 2)
  for (size_t i = 0; i < kLines; i += 4) {
    for (size_t j = 0; j < 2; ++j) {
      const float a = h[i + j], b = h[i + j + 2];
      h[i + j] = a + b;
      h[i + j + 2] = a - b;
    }
  }
  // Stage 3 (stride 4)
  for (size_t j = 0; j < 4; ++j) {
    const float a = h[j], b = h[j + 4];
    h[j] = a + b;
    h[j + 4] = a - b;
  }

  // RT60 ~ 1.5 s tunnel tail: feedback g = 0.78 * (1/sqrt(8)) = 0.2758.
  constexpr float kFb = 0.78f * 0.35355339f;
  const float inj = input * 0.35f;
  static constexpr float kSign[kLines] = {1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f};

  for (size_t i = 0; i < kLines; ++i) {
    buf_[i][idx_[i]] = std::clamp(h[i] * kFb + inj * kSign[i], -2.0f, 2.0f);
    if (++idx_[i] >= kDelays[i]) idx_[i] = 0;
  }

  // Decorrelated 4-corner surround reflections (FL, FR, BL, BR).
  const float w = smoothed_wet_ * 0.42f;
  out_fl = (y[0] + y[4]) * w;
  out_fr = (y[1] + y[5]) * w;
  out_bl = (y[2] + y[6]) * w;
  out_br = (y[3] + y[7]) * w;
}

}  // namespace gtav_audio
