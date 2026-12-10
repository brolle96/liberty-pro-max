// Clean-room GTA V Dat10Synth (optamp.dat10.rel) modular submix DSP bytecode VM.
// Executes all 30 opcodes used across GTA V's 94 vehicle EngineSynthDef / ExhaustSynthDef
// programs (peaking EQ, high/low shelf, 2/4-pole biquads, envelope followers, rescales,
// switches, and dynamic gain shaping) with ZERO heap allocations inside ProcessBlock().
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "rel_loader.h"

namespace gtav_audio {

struct Dat10RuntimeVars {
  float rpm = 0.0f;        // [0..1] (0x5B924509)
  float throttle = 0.0f;   // [0..1] (0xEA0151DC)
  float proximity = 1.0f;  // [0..1] (0x1C158A61)
};

class Dat10SynthVm {
 public:
  static constexpr size_t kBlockFrames = 256;
  static constexpr size_t kMaxBuffers = 16;
  static constexpr size_t kMaxRegisters = 48;
  static constexpr size_t kMaxStateBlocks = 64;
  static constexpr size_t kMaxVars = 64;

  Dat10SynthVm() = default;

  // Bind immutable Dat10Synth + optional Dat10SynthPreset from RelMetadataStore.
  // Zero heap allocations (all buffers/registers/state live inline).
  bool Bind(const Dat10Synth* synth, const Dat10SynthPreset* preset);
  void Unbind() { synth_ = nullptr; }
  void ResetState();

  bool IsBound() const { return synth_ != nullptr; }

  // Process `frames` (<= kBlockFrames) in-place on `io_buf` at `sample_rate`.
  // Real-time safe: zero allocations, zero locks, finite-clamped output.
  void ProcessBlock(float* io_buf, size_t frames, float sample_rate,
                    const Dat10RuntimeVars& rv);

 private:
  struct StateBlock {
    // 2-pole / 4-pole biquad delay lines (stage 1 & stage 2)
    float z1 = 0.0f, z2 = 0.0f;
    float z3 = 0.0f, z4 = 0.0f;
    // Envelope follower / generator / trigger latch state
    float env = 0.0f;
    float phase = 0.0f;
    float hold_timer = 0.0f;
    uint8_t stage = 0;  // 0=idle, 1=attack, 2=hold, 3=decay, 4=sustain, 5=release
    bool latched = false;
    bool prev_trig = false;
  };

  float ReadScalar(uint16_t raw) const;
  void WriteReg(uint16_t raw, float v);

  const Dat10Synth* synth_ = nullptr;
  std::array<float, kMaxVars> vars_{};
  uint32_t var_count_ = 0;
  int8_t rpm_var_idx_ = -1;
  int8_t throttle_var_idx_ = -1;
  int8_t proximity_var_idx_ = -1;

  std::array<std::array<float, kBlockFrames>, kMaxBuffers> buffers_{};
  std::array<float, kMaxRegisters> regs_{};
  std::array<StateBlock, kMaxStateBlocks> states_{};
};

}  // namespace gtav_audio
