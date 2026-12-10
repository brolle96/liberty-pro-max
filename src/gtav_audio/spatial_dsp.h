// Tier 2 3D Spatial Audio DSP (Milestone 5):
// - Dual 3D emitters (front hood + rear tailpipe) with directional cones & distance rolloff
// - 5.1 VBAP panning (FL -30, FC 0, FR +30, BR +110, BL -110 deg)
// - 3D Doppler pitch ratio computation
// - Dynamic 2-pole Butterworth cabin low-pass filter
// - Shared 8-line Walsh-Hadamard FDN tunnel / underpass / garage reverb
// Pure C++20, zero heap allocations / zero locks on the real-time audio thread.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "telemetry_bus.h"

namespace gtav_audio {

struct Vbap51Gains {
  float fl = 0.0f;
  float fr = 0.0f;
  float fc = 0.0f;
  float bl = 0.0f;
  float br = 0.0f;
};

struct DualEmitterSpatial {
  Vbap51Gains engine_pan{};
  Vbap51Gains exhaust_pan{};
  float engine_gain = 0.0f;   // distance * cone attenuation (0 when !audible)
  float exhaust_gain = 0.0f;  // distance * cone attenuation (0 when !audible)
  float distance = 0.0f;
  float doppler_ratio = 1.0f;
  bool audible = false;
};

// Compute constant-power 5.1 VBAP speaker gains from a direction in listener-local space
// (lx = right, lz = forward). near_blend in [0..1] widens near-field sources smoothly.
Vbap51Gains Compute51Vbap(float lx, float lz, float near_blend = 0.0f);

// Compute dual 3D emitter panning, cones, distance attenuation, and Doppler shift
// for a vehicle relative to the active 3D listener.
DualEmitterSpatial ComputeDualEmitterSpatial(const VehicleTelemetry& veh,
                                             const ListenerTelemetry& listener,
                                             bool is_player,
                                             bool rear_engine,
                                             float engine_max_cone_db,
                                             float exhaust_max_cone_db,
                                             float rolloff_scale,
                                             bool enable_doppler);

// Per-sample one-pole smoother for all 10 dual-emitter 5.1 pan+gain weights.
// Eliminates zipper noise and glitches during fast camera rotation!
class SpatialSmoother {
 public:
  void Reset() { initialized_ = false; }

  // Set target pan*gain weights for the next block and return per-sample smoothing alpha.
  float SetTarget(const DualEmitterSpatial& spat, float eng_scale, float exh_scale,
                  float sample_rate, float tau_sec = 0.014f);

  // Advance one sample and add smoothly-panned engine + exhaust samples into bed[6].
  void StepAndAdd(float alpha, float eng_sample, float exh_sample, float bed[6]);

  // Smoothed scalar engine/exhaust gains for click-free FDN reverb sends!
  float SmoothedEngineGain() const { return cur_eng_gain_; }
  float SmoothedExhaustGain() const { return cur_exh_gain_; }

 private:
  float cur_[10] = {};   // [0..4] = eng (FL,FR,FC,BL,BR), [5..9] = exh (FL,FR,FC,BL,BR)
  float tgt_[10] = {};
  float cur_eng_gain_ = 0.0f;
  float tgt_eng_gain_ = 0.0f;
  float cur_exh_gain_ = 0.0f;
  float tgt_exh_gain_ = 0.0f;
  bool initialized_ = false;
};

// Compute smooth target tunnel/underpass/interior reverb wetness in [0..0.55].
float ComputeTunnelWetness(const WorldAudioState& world);

// Dynamic 2-pole Butterworth low-pass filter for cabin muffling (stereo or 5-channel bed).
class CabinLowPass {
 public:
  void Reset();
  void SetCutoff(float cutoff_hz, float sample_rate);
  void ProcessFrame5(float& fl, float& fr, float& fc, float& bl, float& br);
  float ProcessSample(float x, int ch);

 private:
  float b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f;
  float a1_ = 0.0f, a2_ = 0.0f;
  bool bypass_ = true;
  float z1_[5] = {};
  float z2_[5] = {};
};

// Shared 8-line Walsh-Hadamard Feedback Delay Network (FDN) reverb for tunnels,
// underpasses, bridges, and garages. Fixed compile-time delay buffers (zero heap allocs!).
class TunnelReverbFdn {
 public:
  TunnelReverbFdn();
  void Reset();

  // Process one mono reverb send sample and output 4 decorrelated corner reflections
  // (out_fl, out_fr, out_bl, out_br) scaled by wet_gain.
  void ProcessSample(float input, float sample_rate, float wet_gain,
                     float& out_fl, float& out_fr, float& out_bl, float& out_br);

 private:
  static constexpr size_t kLines = 8;
  // Mutually prime delay lengths (~14 ms to ~49 ms at 48 kHz; fits comfortably in ~20 KB L1).
  static constexpr std::array<size_t, kLines> kDelays = {
      683, 887, 1093, 1327, 1559, 1811, 2089, 2357,
  };
  static constexpr size_t kMaxDelay = 2400;

  std::array<std::array<float, kMaxDelay>, kLines> buf_{};
  std::array<size_t, kLines> idx_{};
  std::array<float, kLines> damp_lp_{};
  float smoothed_wet_ = 0.0f;
  float cached_sr_ = 0.0f;
  float wet_alpha_ = 0.0f;
  float damp_a_ = 0.0f;
  bool active_tail_ = false;
};

}  // namespace gtav_audio
