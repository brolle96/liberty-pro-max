// Real-time pitch-synchronous 6-channel granular vehicle engine synthesizer.
// Uses two shared phase-locked GranularClocks (Clock 0 = Accel/Decel, Clock 1 = Idle)
// with phase-aligned post-grain Hann overlap-add crossfading.
// Real-time safe: ZERO heap allocations, ZERO locks inside Render().
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "awc_loader.h"

namespace gtav_audio {

// Standard GTA V 6-channel Dat54GranularSound layout.
enum GranularChannelId : size_t {
  kChEngineAccel = 0,   // OutputBuffer 0 (Engine Bay), Clock 0
  kChExhaustAccel = 1,  // OutputBuffer 1 (Exhaust),    Clock 0
  kChEngineDecel = 2,   // OutputBuffer 0 (Engine Bay), Clock 0
  kChExhaustDecel = 3,  // OutputBuffer 1 (Exhaust),    Clock 0
  kChEngineIdle = 4,    // OutputBuffer 0 (Engine Bay), Clock 1
  kChExhaustIdle = 5,   // OutputBuffer 1 (Exhaust),    Clock 1
  kNumGranularChannels = 6,
};

struct GranularVoiceTuning {
  // Clock 0 (Accel/Decel) Hz bounds; 0 = auto-derive from loaded bank's accel grains.
  float clock0_min_hz = 0.0f;
  float clock0_max_hz = 0.0f;
  // Clock 1 (Idle) Hz; 0 = auto-derive from idle stream grains.
  float clock1_hz = 0.0f;

  // Per-channel linear gains (overridden by Dat54 ChannelVolume0..5 in M4).
  std::array<float, kNumGranularChannels> channel_gain = {1.0f, 1.0f, 0.90f, 0.95f, 0.90f, 0.95f};

  // Master bus trims (clean headroom for dual-emitter 5.1 chase-cam summing).
  float engine_bus_gain = 0.54f;
  float exhaust_bus_gain = 0.58f;
  float exhaust_sat_drive = 1.0f;  // clean linear bus (no fuzz distortion at high revs)

  // Dynamic Dat151 PostSubmix volume shaping (dB, 0 = flat).
  float engine_revs_vol_db = 0.0f;
  float exhaust_revs_vol_db = 0.0f;
  float engine_throttle_vol_db = 0.0f;
  float exhaust_throttle_vol_db = 0.0f;
  float engine_idle_vol_db = 0.0f;
  float exhaust_idle_vol_db = 0.0f;
  float exhaust_proximity_vol_db = 0.0f;
  float revs_inc_smoothing_sec = 0.022f;

  // Authentic GTA V gear-change drivetrain wobble + per-bus clutch dip (0 = disabled).
  float wobble_length_sec = 0.0f;
  float wobble_speed_hz = 8.0f;
  float wobble_pitch_cents = 0.0f;
  float wobble_vol_db = 0.0f;
  float clutch_dip_sec = 0.075f;
  float engine_clutch_dip_gain = 1.0f;
  float exhaust_clutch_dip_gain = 1.0f;

  // Rev-limiter fuel-cut bounce (play N combustion grains, fuel-cut M grains).
  uint32_t rev_limiter_grains_to_play = 4;
  uint32_t rev_limiter_grains_to_skip = 3;
  float rev_limiter_volume_cut = 0.24f;  // Dat151 fraction (mapped to deep fuel-cut drop)
  float rev_limiter_pitch_drop = 0.045f; // ~4.5% RPM bounce dip during fuel cut
};

struct GranularControlInput {
  float rpm_norm = 0.0f;         // normalized [0.0 .. 1.0] (0 = idle, 1 = redline)
  float throttle = 0.0f;         // [0.0 .. 1.0]
  float proximity = 1.0f;        // [0.0 = far .. 1.0 = close] for ExhaustProximityVolume
  float time_scale = 1.0f;       // slow-motion pitch/clock scale [0.15 .. 1.0]
  float doppler_ratio = 1.0f;    // external Doppler pitch multiplier [0.70 .. 1.40]
  float master_gain = 1.0f;      // combined SFX slider + global mute fade
  uint32_t shift_seq = 0;        // increments on every gear change
  bool engine_on = true;
  bool rev_limiter_active = false;
};

class GranularEngineVoice {
 public:
  GranularEngineVoice() = default;

  // Bind an immutable decoded AwcBank (zero heap allocations).
  bool AttachBank(std::shared_ptr<const AwcBank> bank,
                  const GranularVoiceTuning& tuning = {});

  void Reset();

  bool IsReady() const { return bank_ != nullptr && active_channel_mask_ != 0; }
  float Clock0MinHz() const { return clock0_min_hz_; }
  float Clock0MaxHz() const { return clock0_max_hz_; }
  float Clock1Hz() const { return clock1_hz_; }

  // Synthesize `frames` samples into Engine Bay + Exhaust Tailpipe mono float buffers.
  void Render(const GranularControlInput& ctrl, uint32_t output_sample_rate,
              float* engine_out, float* exhaust_out, size_t frames);

 private:
  struct ChannelState {
    const AwcStreamData* stream = nullptr;

    // Active grain synchronized to its shared clock phase in [0, 1).
    uint32_t cur_grain = 0;
    float cur_gain_scale = 1.0f;

    // Phase-aligned outgoing continuation tail (plays [prev_end, prev_end + fade] in phase
    // with the new grain's [new_start, new_start + fade] across the first ~1 ms of the cycle).
    bool fading = false;
    double tail_pos = 0.0;
    double tail_step = 1.0;
    float tail_gain_scale = 1.0f;
    uint32_t fade_pos = 0;
    uint32_t fade_len = 48;

    // Steady-RPM loop walk state (style == 2 uses ping-pong walk direction!).
    int32_t active_loop = -1;
    size_t loop_cursor = 0;
    int32_t loop_dir = 1;
  };

  uint32_t PickNextGrain(ChannelState& ch, float target_hz, bool steady_rpm,
                         bool is_idle_channel);
  void AdvanceChannelCycle(ChannelState& ch, float target_hz, float cycle_step_per_sample,
                           bool steady_rpm, bool is_idle_channel, float new_gain_scale,
                           uint32_t fade_len_samples);
  float SampleChannel(ChannelState& ch, double clock_phase);
  uint32_t NextRand();

  std::shared_ptr<const AwcBank> bank_;
  GranularVoiceTuning tuning_{};
  std::array<ChannelState, kNumGranularChannels> channels_{};
  uint32_t active_channel_mask_ = 0;

  float clock0_min_hz_ = 12.0f;
  float clock0_max_hz_ = 48.0f;
  float clock1_hz_ = 12.0f;

  // Shared phase-locked GranularClocks in [0, 1).
  double clock0_phase_ = 0.0;
  double clock1_phase_ = 0.0;
  uint32_t rev_limit_cycle_ = 0;
  bool rev_limit_cutting_ = false;
  float rev_cut_env_ = 0.0f;  // smoothed [0 = firing, 1 = fuel cut]

  // Smoothed runtime parameters.
  float smoothed_rpm_ = 0.0f;
  float smoothed_load_ = 0.0f;
  float smoothed_gain_ = 0.0f;
  float prev_smoothed_rpm_ = 0.0f;
  float smoothed_rpm_deriv_ = 0.0f;

  // Gear-change wobble + clutch dip state.
  uint32_t last_shift_seq_ = 0;
  float wobble_elapsed_ = 10.0f;

  uint32_t rng_state_ = 0x12345678u;
};

}  // namespace gtav_audio
