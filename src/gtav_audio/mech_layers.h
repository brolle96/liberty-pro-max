// Real-time mechanical vehicle audio layers (Tier 1):
// - Turbocharger spool whine + stable RBJ-biquad BOV air-whoosh flutter
// - Acoustic exhaust overrun crackles/pops (filtered impulse + pipe body, zero sine beeps!)
// Real-time safe: zero heap allocations, zero locks inside RenderAdd().
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace gtav_audio {

struct MechLayerInput {
  float rpm_norm = 0.0f;          // [0..1]
  float throttle = 0.0f;          // [0..1]
  float engine_health = 1000.0f;  // GTA IV [0..1000]
  float time_scale = 1.0f;        // slow-motion pitch scale
  float master_gain = 1.0f;
  uint32_t shift_seq = 0;
  int32_t gear = 1;
  bool engine_on = true;
  bool rev_limiter_active = false;
  bool has_turbo = false;
  bool has_overrun_pops = false;
  bool suppress_procedural_bov = false;   // true when real GTA V dump_valve waves play
  bool suppress_procedural_pops = false;  // true when real GTA V rev_limiter_pop waves play
};

class MechLayers {
 public:
  MechLayers() = default;
  void Reset();

  void RenderAdd(const MechLayerInput& in, uint32_t sample_rate,
                 float* engine_inout, float* exhaust_inout, size_t frames);

  float CurrentBoost() const { return boost_; }
  uint32_t PopTriggerCount() const { return pop_triggers_; }
  uint32_t BovTriggerCount() const { return bov_triggers_; }
  bool ConsumeBovTriggered() {
    const bool v = bov_fired_this_block_;
    bov_fired_this_block_ = false;
    return v;
  }
  bool ConsumePopTriggered() {
    const bool v = pop_fired_this_block_;
    pop_fired_this_block_ = false;
    return v;
  }

 private:
  struct Biquad {
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void Reset() { z1 = z2 = 0.0f; }
    void SetBandpass(float freq_hz, float q, float sample_rate);
    void SetLowpass(float freq_hz, float q, float sample_rate);
    float Process(float x) {
      const float y = b0 * x + z1;
      z1 = b1 * x - a1 * y + z2;
      z2 = b2 * x - a2 * y;
      return y;
    }
  };

  struct PopGrain {
    bool active = false;
    float elapsed = 0.0f;
    float duration = 0.045f;
    float amplitude = 0.0f;
    Biquad body_lp{};
    Biquad crack_bp{};
  };

  void TriggerBov(float peak_boost, float sample_rate);
  void TriggerPop(float strength, float rpm_norm, float sample_rate);
  float RandFloat();  // [0, 1]

  float boost_ = 0.0f;
  float prev_throttle_ = 0.0f;
  uint32_t last_shift_seq_ = 0;
  int32_t last_gear_ = 1;

  // Subtle turbo spool impeller air-rush state (resonant bandpass noise — zero sine-wave beeps!).
  Biquad turbo_bp_{};
  Biquad turbo_air_bp_{};

  // BOV flutter air-whoosh state (stable RBJ biquad bandpass).
  bool bov_active_ = false;
  float bov_elapsed_ = 0.0f;
  float bov_duration_ = 0.30f;
  float bov_amp_ = 0.0f;
  float bov_flutter_hz_ = 13.5f;
  Biquad bov_bp_{};

  // Exhaust overrun pop scheduler + active pop voices.
  float pop_cooldown_ = 0.0f;
  float overrun_window_ = 0.0f;
  int overrun_pops_left_ = 0;
  float peak_load_before_lift_ = 0.0f;
  std::array<PopGrain, 4> pops_{};

  uint32_t rng_ = 0x9E3779B9u;
  uint32_t pop_triggers_ = 0;
  uint32_t bov_triggers_ = 0;
  bool bov_fired_this_block_ = false;
  bool pop_fired_this_block_ = false;
};

}  // namespace gtav_audio
