// Clean-room GTA V .rel audio metadata parser:
//   - game.dat151.rel  (Dat151CarAudioSettings, Dat151GranularEngineAudioSettings, Dat151VehicleEngineAudioSettings)
//   - sounds.dat54.rel (Dat54GranularSound, SimpleSound, LoopingSound, RandomizedSound, MultitrackSound, SoundSet)
//   - curves.dat16.rel (All 13 Dat16Curve types + evaluation)
//   - optamp.dat10.rel (Dat10Synth + Dat10SynthPreset)
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "granular_voice.h"

namespace gtav_audio {

// Convert RAGE millibels (100 mB = 1 dB) to linear amplitude gain.
inline float MillibelsToLinear(int32_t mb) {
  if (mb <= -10000) return 0.0f;
  return std::pow(10.0f, float(mb) / 2000.0f);
}

struct Dat151CarAudioSettings {
  uint32_t name_hash = 0;
  uint32_t flags = 0;
  uint32_t engine_hash = 0;           // -> Dat151VehicleEngineAudioSettings (Type 4)
  uint32_t granular_engine_hash = 0;  // -> Dat151GranularEngineAudioSettings (Type 88)
  uint32_t horn_sounds_hash = 0;
  uint32_t door_open_hash = 0;
  uint32_t door_close_hash = 0;
  uint32_t boot_open_hash = 0;
  uint32_t boot_close_hash = 0;
  uint32_t suspension_up_hash = 0;
  uint32_t suspension_down_hash = 0;
  uint32_t jump_land_hash = 0;
  uint32_t indicator_on_hash = 0;
  uint32_t indicator_off_hash = 0;
  uint32_t handbrake_hash = 0;
  uint32_t siren_sounds_hash = 0;
  uint32_t startup_revs_hash = 0;
  uint32_t shutdown_hash = 0;
  float brake_squeek_factor = 0.0f;
  float max_rolloff_player = 1.0f;
  float max_rolloff_npc = 1.0f;
  float openness = 0.0f;
  float interior_view_openness = 0.5f;
  uint16_t revs_inc_smoothing = 0;
  uint16_t revs_dec_smoothing = 0;
};

struct Dat151GranularEngineAudioSettings {
  uint32_t name_hash = 0;
  uint32_t flags = 0;
  int32_t master_volume_mb = 0;
  uint32_t engine_accel_hash = 0;     // -> Dat54GranularSound (Type 19)
  uint32_t exhaust_accel_hash = 0;    // -> optional secondary Dat54GranularSound

  // Pre-submix volumes (mB)
  int32_t engine_vol_pre_mb = 0;
  int32_t exhaust_vol_pre_mb = 0;
  int32_t accel_vol_pre_mb = 0;
  int32_t decel_vol_pre_mb = 0;
  int32_t idle_vol_pre_mb = 0;

  // Post-submix volumes & cones (mB)
  int32_t engine_vol_post_mb = 0;
  int32_t exhaust_vol_post_mb = 0;
  int32_t engine_max_cone_atten_mb = 0;
  int32_t exhaust_max_cone_atten_mb = 0;
  int32_t engine_revs_vol_post_mb = 0;
  int32_t exhaust_revs_vol_post_mb = 0;
  int32_t engine_throttle_vol_post_mb = 0;
  int32_t exhaust_throttle_vol_post_mb = 0;

  // Gear-change drivetrain wobble
  uint32_t wobble_length = 0;
  float wobble_length_var = 0.0f;
  float wobble_speed = 0.0f;
  float wobble_speed_var = 0.0f;
  float wobble_pitch = 0.0f;
  float wobble_pitch_var = 0.0f;
  float wobble_vol = 0.0f;
  float wobble_vol_var = 0.0f;

  // Clutch attenuation (mB) & Dat10 submix synth references
  int32_t engine_clutch_atten_mb = 0;
  int32_t exhaust_clutch_atten_mb = 0;
  uint32_t engine_synth_def = 0;
  uint32_t engine_synth_preset = 0;
  uint32_t exhaust_synth_def = 0;
  uint32_t exhaust_synth_preset = 0;

  // NPC granular sounds & rev-limiter
  uint32_t npc_engine_accel_hash = 0;
  uint32_t npc_exhaust_accel_hash = 0;
  uint32_t rev_limiter_pop_hash = 0;
  uint32_t min_rpm_override = 0;
  uint32_t max_rpm_override = 0;
  int32_t exhaust_proximity_vol_post_mb = 0;
  uint32_t rev_limiter_grains_to_play = 4;
  uint32_t rev_limiter_grains_to_skip = 2;
  uint32_t synchronised_synth_hash = 0;
  int32_t engine_idle_vol_post_mb = 0;
  int32_t exhaust_idle_vol_post_mb = 0;
  int32_t startup_boost_engine_mb = 0;
  int32_t startup_boost_exhaust_mb = 0;
  int32_t rev_limiter_apply_type = 0;
  float rev_limiter_volume_cut = 0.2f;
};

struct Dat151VehicleEngineAudioSettings {
  uint32_t name_hash = 0;
  int32_t master_volume_mb = 0;      // +0x04 (int32 mB, NOT flags!)
  uint32_t turbo_whine_hash = 0;     // +0x4C
  uint32_t dump_valve_hash = 0;      // +0x58
  uint32_t dump_valve_prob = 0;      // +0x5C (0..100)
  uint32_t turbo_spinup_speed = 0;   // +0x60
  uint32_t gear_trans_loop_hash = 0; // +0x64
  uint32_t ignition_hash = 0;        // +0x74
  uint32_t exhaust_pops_hash = 0;    // +0x80
  int32_t master_turbo_vol_mb = 0;   // +0x88
  uint32_t upgraded_dump_valve_hash = 0;   // +0xD0
  uint32_t upgraded_turbo_whine_hash = 0;  // +0xDC
  uint32_t upgraded_exhaust_pops_hash = 0; // +0xE4
};

struct Dat54GranularChannel {
  uint32_t container_hash = 0;
  uint32_t file_hash = 0;       // full 32-bit hash; mask with 0x1FFFFFFF for AWC stream ID
  uint8_t output_buffer = 0;    // 0 = Engine Bay, 1 = Exhaust
  uint8_t clock_index = 0;      // 0 = Accel/Decel, 1 = Idle
  uint8_t stretch_min = 0;
  uint8_t stretch_max = 0;
  float max_loop_proportion = 1.0f;
  int16_t channel_volume_mb = 0;
};

struct Dat54GranularSound {
  uint32_t name_hash = 0;
  int16_t header_volume_mb = 0;
  uint32_t category_hash = 0;
  uint32_t volume_curve_hash = 0;
  std::array<Dat54GranularChannel, 6> channels{};
  float loop_rand_change_rate = 0.0f;
  float loop_rand_pitch_fraction = 0.0f;
  uint32_t parent_sound_hash = 0;
  std::vector<std::pair<float, float>> clocks;  // (min_hz, max_hz)
};

struct Dat54SimpleSound {
  uint32_t name_hash = 0;
  int16_t header_volume_mb = 0;
  int16_t header_pitch_cents = 0;
  uint16_t header_pitch_var_cents = 0;
  uint16_t header_pre_delay_ms = 0;
  uint16_t header_lpf_hz = 0;
  uint16_t header_attack_ms = 0;
  uint32_t container_hash = 0;
  uint32_t file_hash = 0;
};

struct Dat54GraphNode {
  uint8_t type_id = 0;  // 1=Looping, 2=Envelope, 6=Wrapper, 13=Multitrack, 14=Randomized, 25=VarBlock, 28=ParamTransform, 32=SoundSet
  int16_t header_volume_mb = 0;
  int16_t header_pitch_cents = 0;
  uint16_t header_pitch_var_cents = 0;
  uint16_t header_pre_delay_ms = 0;
  uint16_t header_lpf_hz = 0;
  uint16_t header_attack_ms = 0;
  std::vector<uint32_t> children;
};

struct Dat54ModularSynthNode {
  uint32_t synth_def = 0;
  uint32_t synth_preset = 0;
  int16_t header_volume_mb = 0;
  int16_t header_pitch_cents = 0;
};

struct ResolvedWaveRef {
  std::string awc_rel_path;  // e.g. "banks/resident/vehicles.awc"
  uint32_t stream_id29 = 0;
  float gain = 1.0f;
  int16_t pitch_cents = 0;
  uint16_t pitch_var_cents = 0;
  uint16_t pre_delay_ms = 0;
  uint16_t lpf_hz = 0;
  uint16_t attack_ms = 0;
};

struct ResidentWaveEntry {
  uint32_t stream_id29 = 0;
  bool from_collision_bank = false;  // true -> resident/collision.awc, false -> resident/vehicles.awc
  float gain = 1.0f;
  int16_t pitch_cents = 0;
  uint16_t pitch_var_cents = 0;
  uint16_t pre_delay_ms = 0;
  uint16_t lpf_hz = 0;
  uint16_t attack_ms = 0;
};

struct Tier2SoundLayer {
  std::vector<ResidentWaveEntry> variants;
};

struct Tier2SoundSpec {
  // Multitrack layers play simultaneously; within each layer, 1 variant is randomly selected.
  std::vector<Tier2SoundLayer> layers;
  bool empty() const { return layers.empty(); }
};

struct Tier2SfxBankRefs {
  // Structured Dat54 specs preserving Multitrack vs Randomized, Volume, Pitch, PreDelay, LPF, Attack!
  Tier2SoundSpec door_open_spec;
  Tier2SoundSpec door_close_spec;
  Tier2SoundSpec boot_open_spec;
  Tier2SoundSpec boot_close_spec;
  Tier2SoundSpec susp_up_spec;
  Tier2SoundSpec susp_down_spec;
  Tier2SoundSpec jump_land_spec;
  Tier2SoundSpec handbrake_spec;
  Tier2SoundSpec indicator_on_spec;
  Tier2SoundSpec indicator_off_spec;
  Tier2SoundSpec pop_spec;
  Tier2SoundSpec dump_valve_spec;

  // Flat resident/vehicles.awc IDs kept for backwards compatibility & diagnostics.
  std::vector<uint32_t> door_open;
  std::vector<uint32_t> door_close;
  std::vector<uint32_t> boot_open;
  std::vector<uint32_t> boot_close;
  std::vector<uint32_t> susp_up;
  std::vector<uint32_t> susp_down;
  std::vector<uint32_t> jump_land;
  std::vector<uint32_t> handbrake;
  std::vector<uint32_t> indicator_on;
  std::vector<uint32_t> indicator_off;
  std::vector<uint32_t> rev_limiter_pop;
  int16_t pop_pitch_cents = 400;        // Rockstar Dat54 Pitch (e.g. +400 cents on 0x68A35E88)
  uint16_t pop_pitch_var_cents = 200;   // Rockstar Dat54 PitchVariance (e.g. +-200 cents)
  std::vector<uint32_t> dump_valve;
  std::vector<ResidentWaveEntry> dump_valve_tracks;  // Multitrack layers with exact Dat54 vol/pitch/delay/lpf
  int16_t dump_pitch_cents = 0;
  uint16_t dump_pitch_var_cents = 100;
  float brake_squeek_factor = 0.0f;
};

struct Dat16Curve {
  uint32_t name_hash = 0;
  uint8_t type_id = 0;
  uint32_t flags = 0;
  float min_input = 0.0f;
  float max_input = 1.0f;

  // Payload union-like fields depending on type_id (all 13 types supported).
  float p0 = 0.0f, p1 = 0.0f, p2 = 0.0f, p3 = 0.0f, p4 = 0.0f;
  int32_t flip = 0;
  std::vector<std::pair<float, float>> points;  // Type 4 PiecewiseLinear
  std::vector<float> values;                    // Type 6 ValueTable, Type 15 DistAttenTable

  float Evaluate(float x) const;
};

struct Dat10SynthPreset {
  uint32_t name_hash = 0;
  struct Var {
    uint32_t name_hash = 0;
    float value1 = 0.0f;
    float value2 = 0.0f;
  };
  std::vector<Var> variables;
};

struct Dat10Synth {
  uint32_t name_hash = 0;
  int32_t buffers_count = 0;
  int32_t registers_count = 0;
  int32_t outputs_count = 0;
  uint8_t output_indices[4] = {};
  int32_t state_blocks_count = 0;
  int32_t runtime_cost = 0;
  std::vector<uint8_t> bytecode;
  std::vector<float> constants;
  std::vector<std::pair<uint32_t, float>> variables;
};

struct ResolvedCarAudio {
  bool has_granular_engine = false;
  std::string player_awc_rel_path;  // e.g. "banks/granular/supercar_8_us_v8.awc"
  std::string npc_awc_rel_path;     // e.g. "banks/granular_npc/supercar_8_us_v8_npc.awc"
  GranularVoiceTuning tuning;
  GranularVoiceTuning npc_tuning;   // NPC-specific Dat54 clocks & channel gains!
  bool has_turbo = false;
  bool has_overrun_pops = false;
  float master_volume_db = 0.0f;
  float engine_max_cone_db = -1.0f;
  float exhaust_max_cone_db = -1.0f;
  float openness = 0.0f;
  float interior_openness = 0.0f;
  float max_rolloff_player = 6.0f;
  float max_rolloff_npc = 3.0f;
  uint32_t engine_synth_def = 0;
  uint32_t engine_synth_preset = 0;
  uint32_t exhaust_synth_def = 0;
  uint32_t exhaust_synth_preset = 0;
  Tier2SfxBankRefs tier2_sfx{};
};

class RelMetadataStore {
 public:
  bool LoadRelFile(const std::filesystem::path& path);
  bool LoadRelMemory(const uint8_t* data, size_t size);

  // Load config/{game.dat151,sounds.dat54,curves.dat16,optamp.dat10,dlc_gtao_*}.rel
  // plus any loose *.rel files under banks/.
  void LoadFromModsRoot(const std::filesystem::path& mods_root);

  bool ResolveCarAudio(std::string_view gtav_car_name, ResolvedCarAudio& out) const;
  bool ResolveContainerRelPath(uint32_t container_hash, std::string& out_rel_path) const;
  void ResolveSoundWaves(uint32_t sound_hash, std::vector<ResolvedWaveRef>& out,
                         size_t max_waves = 8, int depth = 0,
                         int32_t accum_vol_mb = 0, int32_t accum_pitch_c = 0,
                         uint16_t accum_pitch_var = 0, uint16_t accum_pre_delay_ms = 0,
                         uint16_t accum_lpf_hz = 0, uint16_t accum_attack_ms = 0) const;
  void ResolveTier2Spec(uint32_t sound_hash, Tier2SoundSpec& out, bool allow_collision = false,
                        int depth = 0, int32_t accum_vol_mb = 0, int32_t accum_pitch_c = 0,
                        uint16_t accum_pitch_var = 0, uint16_t accum_pre_delay_ms = 0,
                        uint16_t accum_lpf_hz = 0, uint16_t accum_attack_ms = 0) const;

  const Dat151CarAudioSettings* FindCarSettings(uint32_t hash) const;
  const Dat151GranularEngineAudioSettings* FindGranularEngine(uint32_t hash) const;
  const Dat151VehicleEngineAudioSettings* FindVehicleEngine(uint32_t hash) const;
  const Dat54GranularSound* FindGranularSound(uint32_t hash) const;
  const Dat54SimpleSound* FindSimpleSound(uint32_t hash) const;
  const Dat16Curve* FindCurve(uint32_t hash) const;
  const Dat10Synth* FindDat10Synth(uint32_t hash) const;
  const Dat10SynthPreset* FindDat10Preset(uint32_t hash) const;

  size_t CarCount() const { return cars_.size(); }
  size_t GranularEngineCount() const { return granular_engines_.size(); }
  size_t GranularSoundCount() const { return granular_sounds_.size(); }
  size_t CurveCount() const { return curves_.size(); }
  size_t Dat10SynthCount() const { return dat10_synths_.size(); }
  size_t Dat10PresetCount() const { return dat10_presets_.size(); }

 private:
  void ParseDat151Record(uint32_t name_hash, const uint8_t* rec, size_t len);
  void ParseDat54Record(uint32_t name_hash, const uint8_t* rec, size_t len);
  void ParseDat16Record(uint32_t name_hash, const uint8_t* rec, size_t len);
  void ParseDat10Record(uint32_t name_hash, const uint8_t* rec, size_t len);
  void IndexNameTable(const uint8_t* nt, size_t nt_len);

  std::unordered_map<uint32_t, std::string> container_names_;
  std::unordered_map<uint32_t, Dat151CarAudioSettings> cars_;
  std::unordered_map<uint32_t, Dat151GranularEngineAudioSettings> granular_engines_;
  std::unordered_map<uint32_t, Dat151VehicleEngineAudioSettings> vehicle_engines_;
  std::unordered_map<uint32_t, Dat54GranularSound> granular_sounds_;
  std::unordered_map<uint32_t, Dat54SimpleSound> simple_sounds_;
  std::unordered_map<uint32_t, Dat54GraphNode> graph_nodes_;
  std::unordered_map<uint32_t, Dat16Curve> curves_;
  std::unordered_map<uint32_t, Dat10Synth> dat10_synths_;
  std::unordered_map<uint32_t, Dat10SynthPreset> dat10_presets_;
};

}  // namespace gtav_audio
