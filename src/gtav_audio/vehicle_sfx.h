// Tier 2 non-engine GTA V vehicle SFX engine (Milestone 6):
// Plays real decoded waves from banks/resident/vehicles.awc (doors, boot,
// suspension thumps, jump landings, handbrake, indicator relay clicks,
// real GTA V dump valve & exhaust pops) plus wet-road spray & brake squeal.
// Real-time safe: ZERO heap allocations, ZERO locks inside RenderAdd().
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "awc_loader.h"
#include "rel_loader.h"
#include "telemetry_bus.h"

namespace gtav_audio {

class VehicleSfxEngine {
 public:
  VehicleSfxEngine() = default;

  // Bind immutable decoded resident/vehicles.awc (+ optional resident/collision.awc) banks.
  void AttachResidentBank(std::shared_ptr<const AwcBank> bank);
  void AttachCollisionBank(std::shared_ptr<const AwcBank> bank);
  void Reset();

  bool IsReady() const { return bank_ != nullptr; }

  // Update edge triggers from player telemetry and additively mix Tier 2 SFX into
  // exterior (l_inout, r_inout) and optional interior cabin (int_l_inout, int_r_inout) buffers.
  // If int_l_inout/int_r_inout are null, interior SFX mix into l_inout/r_inout directly.
  void RenderAdd(const VehicleTelemetry& player,
                 const WorldAudioState& world,
                 const Tier2SfxBankRefs* refs,
                 float master_gain,
                 uint32_t sample_rate,
                 float* l_inout,
                 float* r_inout,
                 size_t frames,
                 bool enable_doors = false,
                 float* int_l_inout = nullptr,
                 float* int_r_inout = nullptr);

  // Trigger real GTA V resident/vehicles.awc turbo dump valve, exhaust pop, or door waves!
  // Exhaust pops & dump valve render into dedicated mono 3D emitter buses (tailpipe & engine/hood)
  // so they pass through Dat10Synth exhaust EQ, 3D cone/VBAP spatialization, cabin LPF & FDN reverb.
  void TriggerDumpValve(const Tier2SfxBankRefs* refs, float gain, uint32_t out_rate);
  void TriggerExhaustPop(const Tier2SfxBankRefs* refs, float gain, uint32_t out_rate);
  void RenderExhaustPopsAdd(float* exh_inout, size_t frames);
  void RenderDumpValveAdd(float* eng_inout, size_t frames);
  void TriggerDoorEvent(const Tier2SfxBankRefs* refs, uint8_t kind, float gain, uint32_t out_rate,
                        float pan = -0.25f, uint8_t door_slot = 0);

  uint32_t ActiveVoiceCount() const;
  uint32_t TriggerCount() const { return trigger_count_; }

 private:
  static constexpr size_t kMaxVoices = 16;
  static constexpr size_t kMaxEmitterVoices = 6;

  struct OneShotVoice {
    const AwcStreamData* stream = nullptr;
    double read_pos = 0.0;
    double step = 1.0;
    float gain_l = 0.0f;
    float gain_r = 0.0f;
    uint32_t delay_samples = 0;
    uint32_t attack_samples = 0;
    uint32_t played_samples = 0;
    float lpf_alpha = 1.0f;
    float lpf_state = 0.0f;
    bool interior = false;
    bool active = false;
  };

  struct MonoEmitterVoice {
    const AwcStreamData* stream = nullptr;
    double read_pos = 0.0;
    double step = 1.0;
    float gain = 0.0f;
    uint32_t delay_samples = 0;
    uint32_t attack_samples = 0;
    uint32_t played_samples = 0;
    float lpf_alpha = 1.0f;
    float lpf_state = 0.0f;
    bool active = false;
  };

  const AwcStreamData* LookupStream(uint32_t stream_id, bool from_collision) const;
  void TriggerFromList(const std::vector<uint32_t>& ids, float gain, float pan,
                       float pitch_jitter, uint32_t out_rate, bool interior = false);
  void TriggerSpec(const Tier2SoundSpec& spec, const std::vector<uint32_t>& fallback_ids,
                   float gain, float pan, uint32_t out_rate, bool interior = false);
  void SpawnMonoVoice(std::array<MonoEmitterVoice, kMaxEmitterVoices>& pool,
                      uint32_t stream_id, bool from_collision, float gain, int16_t pitch_cents,
                      uint16_t pitch_var_cents, uint16_t pre_delay_ms, uint16_t lpf_hz,
                      uint16_t attack_ms, uint32_t out_rate);
  float RandFloat();

  std::shared_ptr<const AwcBank> bank_;
  std::shared_ptr<const AwcBank> collision_bank_;
  std::array<OneShotVoice, kMaxVoices> voices_{};
  std::array<MonoEmitterVoice, kMaxEmitterVoices> exh_voices_{};
  std::array<MonoEmitterVoice, kMaxEmitterVoices> eng_voices_{};

  // Edge-detection state for the current player vehicle.
  uint32_t tracked_handle_ = ~0u;
  uint8_t prev_door_mask_ = 0;
  uint8_t prev_wheels_on_ground_ = 4;
  bool prev_handbrake_ = false;
  bool prev_indicator_blink_ = false;
  float prev_susp_comp_ = 0.0f;
  float airborne_sec_ = 0.0f;
  float susp_cooldown_ = 0.0f;
  float handbrake_cooldown_ = 0.0f;
  std::array<float, 6> door_event_open_cd_{};
  std::array<float, 6> door_event_close_cd_{};
  std::array<float, 6> door_cooldown_{};

  // Continuous wet-road tire spray & real looping GTA V brake squeal state.
  float spray_lp1_ = 0.0f;
  float spray_lp2_ = 0.0f;
  double squeal_pos0_ = 0.0;
  double squeal_pos1_ = 0.0;
  float squeal_env_ = 0.0f;

  uint32_t rng_ = 0x517CC1B7u;
  uint32_t trigger_count_ = 0;
};

}  // namespace gtav_audio
