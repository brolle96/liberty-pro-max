// GTA IV -> GTA V granular vehicle audio mapping + .dat151/.dat54/.dat16/.dat10 metadata binding
// + optional vehicle_map.json overrides.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "granular_voice.h"
#include "rel_loader.h"

namespace gtav_audio {

struct VehicleAudioProfile {
  std::string dat151_name;          // GTA V Dat151CarAudioSettings name (e.g. "banshee", "sultan")
  std::string awc_rel_path;         // e.g. "banks/granular/supercar_8_us_v8.awc"
  std::string npc_awc_rel_path;     // e.g. "banks/granular_npc/supercar_8_us_v8_npc.awc"
  GranularVoiceTuning tuning{};     // populated from Dat151 + Dat54 (player) when available
  GranularVoiceTuning npc_tuning{}; // populated from NPC Dat54GranularSound clocks & channel gains!
  bool has_rel_tuning = false;
  bool awc_explicit_override = false;
  bool has_turbo = false;
  bool has_overrun_pops = false;
  bool rear_engine = false;
  float volume_db = 0.0f;
  float idle_revs = 0.20f;          // GTA IV CVehicle::m_fEngineRevs at idle
  float redline_revs = 0.96f;       // GTA IV CVehicle::m_fEngineRevs at redline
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

class VehicleAudioMap {
 public:
  VehicleAudioMap();

  // Initialize built-in mappings, load .rel metadata from mods_root/config/, apply
  // Rockstar's real Dat151/Dat54 tuning, and apply optional vehicle_map.json overrides.
  void Load(const std::filesystem::path& mods_root);

  int16_t Resolve(std::string_view model_name_upper, uint32_t vehicle_type) const;
  const VehicleAudioProfile* GetProfile(int16_t bank_id) const;
  size_t ProfileCount() const { return profiles_.size(); }
  size_t RelBoundCount() const { return rel_bound_count_; }
  const std::filesystem::path& ModsRoot() const { return mods_root_; }
  const RelMetadataStore& RelStore() const { return rel_store_; }

  static float NormalizeRevs(float raw_revs, const VehicleAudioProfile& p);

 private:
  int16_t AddOrUpdateProfile(const std::string& model_upper, VehicleAudioProfile prof);
  void LoadBuiltInDefaults();
  void LoadJsonOverrides(const std::filesystem::path& json_path);
  void ApplyRelMetadata();

  std::filesystem::path mods_root_;
  RelMetadataStore rel_store_;
  std::vector<VehicleAudioProfile> profiles_;
  std::unordered_map<std::string, int16_t> model_to_id_;
  int16_t default_car_id_ = -1;
  int16_t default_bike_id_ = -1;
  size_t rel_bound_count_ = 0;
};

}  // namespace gtav_audio
