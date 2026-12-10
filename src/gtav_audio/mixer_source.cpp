// Real-time x86recomp::audio::Source + async dual-pool (Player + NPC) .awc bank loader.
// Renders Player + top 8 nearest AI vehicles with dual 3D hood/tailpipe emitters,
// directional cones, 5.1 VBAP panning, 3D Doppler, cabin low-pass, and 8-line FDN tunnel reverb.
#include "mixer_source.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "awc_loader.h"
#include "dat10_vm.h"
#include "granular_voice.h"
#include "gtav_audio.h"
#include "mech_layers.h"
#include "rpf7_reader.h"
#include "runtime/audio/mixer.h"
#include "runtime/audio/surround.h"
#include "spatial_dsp.h"
#include "vehicle_sfx.h"

namespace recomp::gen::gtav_audio {

namespace {

using ::gtav_audio::AudioSceneSnapshot;
using ::gtav_audio::AwcBank;
using ::gtav_audio::CabinLowPass;
using ::gtav_audio::ComputeDualEmitterSpatial;
using ::gtav_audio::ComputeTunnelWetness;
using ::gtav_audio::Dat10RuntimeVars;
using ::gtav_audio::Dat10SynthVm;
using ::gtav_audio::DualEmitterSpatial;
using ::gtav_audio::GranularControlInput;
using ::gtav_audio::GranularEngineVoice;
using ::gtav_audio::GranularVoiceTuning;
using ::gtav_audio::LoadAwcFromFile;
using ::gtav_audio::LoadAwcFromMemory;
using ::gtav_audio::MechLayerInput;
using ::gtav_audio::MechLayers;
using ::gtav_audio::Rpf7Archive;
using ::gtav_audio::Rpf7FileEntry;
using ::gtav_audio::SpatialSmoother;
using ::gtav_audio::TunnelReverbFdn;
using ::gtav_audio::Vbap51Gains;
using ::gtav_audio::VehicleAudioMap;
using ::gtav_audio::VehicleAudioProfile;
using ::gtav_audio::VehicleSfxEngine;
using ::gtav_audio::VehicleTelemetry;
using ::gtav_audio::VehicleType;

constexpr size_t kMaxBanks = 512;
constexpr size_t kMaxAiVoices = 8;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr float kMasterCalibrationGain = 0.78f;
constexpr float kAiCalibrationGain = 0.36f;

enum BankState : uint8_t {
  kBankUnloaded = 0,
  kBankLoading = 1,
  kBankReady = 2,
  kBankFailed = 3,
};

struct LoadRequest {
  int16_t bank_id = -1;
  bool npc = false;
};

std::filesystem::path DefaultModsRoot() {
  if (const char* env = std::getenv("GTAIV_GTAV_AUDIO_DIR"); env && *env) {
    return std::filesystem::path(env);
  }
  if (const char* home = std::getenv("HOME"); home && *home) {
    return std::filesystem::path(home) / "Library/Application Support/gtaiv/drive_c/mods/gtav_audio";
  }
  return {};
}

inline float SafeFinite(float v, float fallback = 0.0f) {
  return std::isfinite(v) ? v : fallback;
}

inline float SoftLimit(float x) {
  const float ax = std::fabs(x);
  if (ax <= 0.78f) return x;
  const float excess = ax - 0.78f;
  const float limited = 0.78f + 0.11f * std::tanh(excess / 0.11f);
  return (x < 0.0f) ? -limited : limited;
}

struct BankManager {
  VehicleAudioMap map;
  std::filesystem::path mods_root;
  std::vector<Rpf7Archive> dlc_archives;
  std::unordered_map<std::string, std::shared_ptr<const AwcBank>> path_cache;

  // Player bank slots (immutable once kBankReady).
  std::array<std::shared_ptr<const AwcBank>, kMaxBanks> banks{};
  std::array<std::atomic<uint8_t>, kMaxBanks> state{};

  // Lightweight NPC bank slots (falls back to player bank if NPC file missing).
  std::array<std::shared_ptr<const AwcBank>, kMaxBanks> npc_banks{};
  std::array<std::atomic<uint8_t>, kMaxBanks> npc_state{};

  // Shared Tier 2 resident/vehicles.awc + resident/collision.awc banks (loaded async on worker startup).
  std::shared_ptr<const AwcBank> resident_vehicles_bank;
  std::shared_ptr<const AwcBank> resident_collision_bank;
  std::atomic<bool> resident_ready{false};
  std::atomic<bool> collision_ready{false};

  struct DoorEvent {
    int16_t bank_id = -1;
    uint8_t kind = 0;
    uint8_t door_slot = 0;
    float pan = -0.25f;
    float dist_atten = 1.0f;
  };

  // MPSC-safe 16-slot ring for Phase B intercepted door events.
  // door_push_mu serializes multiple guest producers; RT mixer consumer PopDoorEvent is lock-free!
  static constexpr uint32_t kDoorRingMask = 15u;
  std::mutex door_push_mu;
  std::array<DoorEvent, 16> door_ring{};
  std::atomic<uint32_t> door_write{0};
  std::atomic<uint32_t> door_read{0};

  std::mutex queue_mu;
  std::condition_variable queue_cv;
  std::vector<LoadRequest> pending;
  bool stop = false;
  std::thread worker;
  std::atomic<bool> started{false};
  std::atomic<bool> shutting_down{false};

  std::atomic<bool> voice_attached{false};
  std::mutex attach_mu;
  std::unique_ptr<recomp::audio::Voice> voice;

  void MountDlcRpfs() {
    dlc_archives.clear();
    const auto dlc_dir = mods_root / "dlc";
    std::error_code ec;
    if (!std::filesystem::exists(dlc_dir, ec)) return;

    std::vector<std::filesystem::path> rpfs;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dlc_dir, ec)) {
      if (!entry.is_regular_file(ec)) continue;
      auto ext = entry.path().extension().string();
      for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
      if (ext == ".rpf") rpfs.push_back(entry.path());
    }
    std::sort(rpfs.begin(), rpfs.end());
    for (const auto& p : rpfs) {
      Rpf7Archive arc;
      if (arc.Open(p)) {
        if (TelemetryLogEnabled()) {
          std::fprintf(stderr, "gtav_audio: mounted OPEN RPF7 %s (%zu files)\n",
                       p.filename().c_str(), arc.Entries().size());
        }
        dlc_archives.push_back(std::move(arc));
      }
    }
  }

  std::shared_ptr<const AwcBank> LoadByRelPath(const std::string& rel_path) {
    if (rel_path.empty()) return nullptr;
    if (auto it = path_cache.find(rel_path); it != path_cache.end()) {
      return it->second;
    }

    auto bank = std::make_shared<AwcBank>();
    const auto loose_path = mods_root / rel_path;
    std::error_code ec;
    if (std::filesystem::exists(loose_path, ec) && LoadAwcFromFile(loose_path, *bank)) {
      path_cache[rel_path] = bank;
      return bank;
    }

    const std::string base = std::filesystem::path(rel_path).filename().string();
    for (const Rpf7Archive& arc : dlc_archives) {
      if (const Rpf7FileEntry* e = arc.FindByName(base)) {
        std::vector<uint8_t> raw;
        if (arc.Extract(*e, raw) && LoadAwcFromMemory(raw.data(), raw.size(), *bank, base)) {
          path_cache[rel_path] = bank;
          return bank;
        }
      }
    }
    return nullptr;
  }

  void WorkerLoop() {
    MountDlcRpfs();
    // Preload Tier 2 resident/vehicles.awc + resident/collision.awc asynchronously!
    if (Tier2SfxEnabled()) {
      auto res = LoadByRelPath("banks/resident/vehicles.awc");
      if (res) {
        resident_vehicles_bank = std::move(res);
        resident_ready.store(true, std::memory_order_release);
        if (TelemetryLogEnabled()) {
          std::fprintf(stderr, "gtav_audio: loaded Tier 2 resident/vehicles.awc (%zu streams)\n",
                       resident_vehicles_bank->streams.size());
        }
      }
      auto col = LoadByRelPath("banks/resident/collision.awc");
      if (col) {
        resident_collision_bank = std::move(col);
        collision_ready.store(true, std::memory_order_release);
        if (TelemetryLogEnabled()) {
          std::fprintf(stderr, "gtav_audio: loaded Tier 2 resident/collision.awc (%zu streams)\n",
                       resident_collision_bank->streams.size());
        }
      }
    }
    for (;;) {
      LoadRequest req;
      {
        std::unique_lock<std::mutex> lk(queue_mu);
        queue_cv.wait(lk, [&] { return stop || !pending.empty(); });
        if (stop) break;
        req = pending.back();
        pending.pop_back();
      }
      if (req.bank_id < 0 || size_t(req.bank_id) >= kMaxBanks) continue;
      const VehicleAudioProfile* prof = map.GetProfile(req.bank_id);
      if (!prof) continue;

      if (!req.npc) {
        auto decoded = LoadByRelPath(prof->awc_rel_path);
        if (decoded) {
          banks[size_t(req.bank_id)] = std::move(decoded);
          state[size_t(req.bank_id)].store(kBankReady, std::memory_order_release);
          if (TelemetryLogEnabled()) {
            std::fprintf(stderr, "gtav_audio: loaded player bank %d (%s, %zu streams)\n",
                         int(req.bank_id), prof->awc_rel_path.c_str(),
                         banks[size_t(req.bank_id)]->streams.size());
          }
        } else {
          state[size_t(req.bank_id)].store(kBankFailed, std::memory_order_release);
        }
      } else {
        std::shared_ptr<const AwcBank> decoded;
        if (!prof->npc_awc_rel_path.empty()) {
          decoded = LoadByRelPath(prof->npc_awc_rel_path);
        }
        if (!decoded) {
          decoded = LoadByRelPath(prof->awc_rel_path);  // seamless fallback to player bank
        }
        if (decoded) {
          npc_banks[size_t(req.bank_id)] = std::move(decoded);
          npc_state[size_t(req.bank_id)].store(kBankReady, std::memory_order_release);
        } else {
          npc_state[size_t(req.bank_id)].store(kBankFailed, std::memory_order_release);
        }
      }
    }
  }
};

BankManager g_mgr;

// Real-time 5.1 / stereo multi-vehicle spatial engine source (zero heap allocs, zero locks in Read).
class GranularEngineSource final : public recomp::audio::Source {
 public:
  GranularEngineSource(int channels, int rate) {
    channels_ = (channels >= recomp::audio::kBedChannels) ? recomp::audio::kBedChannels : 2;
    rate_ = rate;
  }

  bool Seek(int64_t) override { return true; }

  int Read(float* out, int n) override {
    if (!out || n <= 0) return 0;

    const AudioSceneSnapshot& snap = ConsumeSnapshot();

    // Detect stale/frozen game clock (> 200 ms without advancing -> smooth fade out).
    if (snap.world.clock_ms == last_clock_ms_) {
      stale_frames_ += uint32_t(n);
    } else {
      last_clock_ms_ = snap.world.clock_ms;
      stale_frames_ = 0;
    }
    const bool clock_stale = (stale_frames_ > uint32_t(rate_ / 5));
    const bool global_active = !snap.world.ShouldMuteGlobal() && !clock_stale;

    // 1. Switch player bank wait-free when ready (and bind Tier 2 resident banks once ready).
    if (!sfx_attached_ && Tier2SfxEnabled() && g_mgr.resident_ready.load(std::memory_order_acquire)) {
      sfx_.AttachResidentBank(g_mgr.resident_vehicles_bank);
      sfx_attached_ = true;
    }
    if (!col_attached_ && sfx_attached_ && g_mgr.collision_ready.load(std::memory_order_acquire)) {
      sfx_.AttachCollisionBank(g_mgr.resident_collision_bank);
      col_attached_ = true;
    }

    const int16_t want_id = snap.player.valid ? snap.player.bank_id : -1;
    if (want_id >= 0 && size_t(want_id) < kMaxBanks && want_id != active_bank_id_) {
      if (g_mgr.state[size_t(want_id)].load(std::memory_order_acquire) == kBankReady) {
        const VehicleAudioProfile* prof = g_mgr.map.GetProfile(want_id);
        const GranularVoiceTuning tuning = prof ? prof->tuning : GranularVoiceTuning{};
        if (player_voice_.AttachBank(g_mgr.banks[size_t(want_id)], tuning)) {
          active_bank_id_ = want_id;
          active_profile_ = prof;
          player_mech_.Reset();
          // Bind Rockstar's Dat10Synth submix EQ/saturation programs for this car!
          engine_dat10_.Unbind();
          exhaust_dat10_.Unbind();
          if (prof && Dat10SubmixEnabled()) {
            const auto& rs = g_mgr.map.RelStore();
            if (prof->engine_synth_def != 0) {
              engine_dat10_.Bind(rs.FindDat10Synth(prof->engine_synth_def),
                                 rs.FindDat10Preset(prof->engine_synth_preset));
            }
            if (prof->exhaust_synth_def != 0) {
              exhaust_dat10_.Bind(rs.FindDat10Synth(prof->exhaust_synth_def),
                                  rs.FindDat10Preset(prof->exhaust_synth_preset));
            }
          }
        }
      }
    }

    const bool player_playable = global_active && snap.player.valid && snap.player.engine_on &&
                                 player_voice_.IsReady() && (want_id == active_bank_id_) &&
                                 active_profile_ != nullptr;

    const float player_prof_gain = active_profile_
                                       ? std::pow(10.0f, active_profile_->volume_db / 20.0f)
                                       : 1.0f;
    const float player_master = player_playable
                                    ? (snap.world.sfx_gain * player_prof_gain * kMasterCalibrationGain)
                                    : 0.0f;

    const float player_rpm = (player_playable && active_profile_)
                                 ? VehicleAudioMap::NormalizeRevs(snap.player.raw_revs, *active_profile_)
                                 : 0.0f;
    const float player_thr = player_playable
                                 ? std::clamp(SafeFinite(snap.player.raw_throttle, 0.0f), 0.0f, 1.0f)
                                 : 0.0f;
    const bool player_revlim = player_playable && (player_rpm >= 0.96f) &&
                               (std::fabs(SafeFinite(snap.player.gas_pedal, 0.0f)) > 0.50f);

    // Dual 3D emitter spatialization for player car (hood + tailpipe with cones & 5.1 VBAP!).
    const DualEmitterSpatial player_spat =
        (player_playable && active_profile_)
            ? ComputeDualEmitterSpatial(snap.player, snap.listener, true, active_profile_->rear_engine,
                                        active_profile_->engine_max_cone_db,
                                        active_profile_->exhaust_max_cone_db,
                                        active_profile_->max_rolloff_player, false)
            : DualEmitterSpatial{};

    const float player_prox = std::clamp(1.0f - player_spat.distance / 20.0f, 0.0f, 1.0f);

    GranularControlInput g_ctrl;
    g_ctrl.rpm_norm = player_rpm;
    g_ctrl.throttle = player_thr;
    g_ctrl.proximity = player_prox;
    g_ctrl.time_scale = snap.world.time_scale;
    g_ctrl.doppler_ratio = 1.0f;
    g_ctrl.master_gain = player_master;
    g_ctrl.shift_seq = snap.player.shift_seq;
    g_ctrl.engine_on = player_playable;
    g_ctrl.rev_limiter_active = player_revlim;

    MechLayerInput m_ctrl;
    m_ctrl.rpm_norm = player_rpm;
    m_ctrl.throttle = player_thr;
    m_ctrl.engine_health = snap.player.engine_health;
    m_ctrl.time_scale = snap.world.time_scale;
    m_ctrl.master_gain = player_master;
    m_ctrl.shift_seq = snap.player.shift_seq;
    m_ctrl.gear = snap.player.gear;
    m_ctrl.engine_on = player_playable;
    m_ctrl.rev_limiter_active = player_revlim;
    const bool use_real_bov = sfx_attached_ && active_profile_ &&
                              !active_profile_->tier2_sfx.dump_valve.empty();
    const bool use_real_pops = sfx_attached_ && active_profile_ &&
                               !active_profile_->tier2_sfx.rev_limiter_pop.empty();
    m_ctrl.has_turbo = active_profile_ && active_profile_->has_turbo;
    m_ctrl.has_overrun_pops = active_profile_ && active_profile_->has_overrun_pops;
    m_ctrl.suppress_procedural_bov = use_real_bov;
    m_ctrl.suppress_procedural_pops = use_real_pops;

    // 2. Match incoming top-8 AI vehicles to persistent AI voice slots (zero allocations!).
    const bool ai_on = global_active && AiTrafficEnabled();
    const uint32_t snap_ai_count = ai_on ? std::min<uint32_t>(snap.ai_count, kMaxAiVoices) : 0u;
    std::array<bool, kMaxAiVoices> slot_matched{};
    std::array<int, kMaxAiVoices> ai_to_slot{};
    ai_to_slot.fill(-1);

    // First pass: keep existing vehicle_handle -> slot assignments intact for zero-click continuity.
    for (uint32_t a = 0; a < snap_ai_count; ++a) {
      const uint32_t h = snap.ai[a].vehicle_handle;
      for (size_t s = 0; s < kMaxAiVoices; ++s) {
        if (ai_slots_[s].handle == h && h != ~0u) {
          ai_to_slot[a] = int(s);
          slot_matched[s] = true;
          break;
        }
      }
    }
    // Second pass: assign newly entered AI vehicles to completely faded-out slots first,
    // or else the unmatched slot with lowest fade_gain (preserving smooth 50 ms fade-outs!).
    for (uint32_t a = 0; a < snap_ai_count; ++a) {
      if (ai_to_slot[a] >= 0) continue;
      int best_slot = -1;
      float lowest_fade = 2.0f;
      for (size_t s = 0; s < kMaxAiVoices; ++s) {
        if (slot_matched[s]) continue;
        if (ai_slots_[s].fade_gain < lowest_fade) {
          lowest_fade = ai_slots_[s].fade_gain;
          best_slot = int(s);
          if (lowest_fade <= 1e-4f) break;
        }
      }
      if (best_slot >= 0) {
        const size_t s = size_t(best_slot);
        ai_to_slot[a] = best_slot;
        slot_matched[s] = true;
        ai_slots_[s].handle = snap.ai[a].vehicle_handle;
        ai_slots_[s].bank_id = -1;
        ai_slots_[s].fade_gain = 0.0f;
        ai_slots_[s].smoother.Reset();
      }
    }
    // Prepare active AI voice parameters once per Read() call (smooth WOT ducking & idle trim).
    const float ai_wot_duck =
        player_playable ? (1.0f - 0.22f * std::clamp((player_thr - 0.45f) / 0.45f, 0.0f, 1.0f)) : 1.0f;
    for (size_t s = 0; s < kMaxAiVoices; ++s) {
      ai_slots_[s].present = false;
    }
    for (uint32_t a = 0; a < snap_ai_count; ++a) {
      const int s = ai_to_slot[a];
      if (s < 0) continue;
      AiVoiceSlot& slot = ai_slots_[size_t(s)];
      const VehicleTelemetry& av = snap.ai[a];
      const int16_t bid = av.bank_id;
      if (bid < 0 || size_t(bid) >= kMaxBanks) continue;
      if (g_mgr.npc_state[size_t(bid)].load(std::memory_order_acquire) != kBankReady) continue;

      const VehicleAudioProfile* prof = g_mgr.map.GetProfile(bid);
      if (!prof) continue;
      if (slot.bank_id != bid) {
        // Bind NPC-specific Dat54 clocks & channel gains (fixes -15.1 st pitch error on 35/76 cars!).
        if (slot.voice.AttachBank(g_mgr.npc_banks[size_t(bid)], prof->npc_tuning)) {
          slot.bank_id = bid;
          slot.profile = prof;
        } else {
          continue;
        }
      }

      slot.spatial = ComputeDualEmitterSpatial(av, snap.listener, false, prof->rear_engine,
                                               prof->engine_max_cone_db, prof->exhaust_max_cone_db,
                                               prof->max_rolloff_npc, true);
      if (!slot.spatial.audible) continue;

      slot.present = true;
      slot.ctrl = GranularControlInput{};
      slot.ctrl.rpm_norm = VehicleAudioMap::NormalizeRevs(av.raw_revs, *prof);
      slot.ctrl.throttle = std::clamp(SafeFinite(av.raw_throttle, 0.0f), 0.0f, 1.0f);
      slot.ctrl.proximity = std::clamp(1.0f - slot.spatial.distance / 20.0f, 0.0f, 1.0f);
      slot.ctrl.time_scale = snap.world.time_scale;
      slot.ctrl.doppler_ratio = slot.spatial.doppler_ratio;
      // Smooth idle trim (-5 dB at standstill idle, fading smoothly out by 22% RPM / 15% throttle).
      const float idle_frac = (1.0f - std::clamp(slot.ctrl.rpm_norm / 0.22f, 0.0f, 1.0f)) *
                              (1.0f - std::clamp(slot.ctrl.throttle / 0.15f, 0.0f, 1.0f));
      const float ai_idle_trim = 1.0f - 0.44f * idle_frac;
      slot.ctrl.master_gain = snap.world.sfx_gain * kAiCalibrationGain * ai_wot_duck * ai_idle_trim *
                              std::pow(10.0f, prof->volume_db / 20.0f);
      slot.ctrl.engine_on = av.engine_on;
    }

    // 3. Dynamic cabin low-pass cutoff (respects open-top convertibles, broken windows & open doors!).
    const bool bonnet = snap.listener.bonnet_cam;
    const bool player_is_bike =
        snap.player.valid && (snap.player.vehicle_type == static_cast<uint32_t>(VehicleType::Bike));
    if (bonnet && snap.player.valid && !player_is_bike && active_profile_) {
      const float prof_open = std::max(active_profile_->openness, active_profile_->interior_openness);
      const float eff_open = std::clamp(prof_open + 0.55f * snap.player.cabin_openness, 0.0f, 1.0f);
      float fc = 2600.0f + eff_open * 15000.0f;
      if (snap.player.cabin_lpf_hz >= 400.0f && snap.player.cabin_lpf_hz > fc) {
        fc = std::min(snap.player.cabin_lpf_hz, 24000.0f);
      }
      cabin_lpf_.SetCutoff(fc, float(rate_));
    } else {
      cabin_lpf_.SetCutoff(24000.0f, float(rate_));  // bypass
    }

    // 4. Tunnel / underpass / interior FDN reverb target wetness.
    const float tunnel_wet =
        (global_active && TunnelReverbEnabled()) ? ComputeTunnelWetness(snap.world) : 0.0f;

    const float eng_cam_gain = bonnet ? 1.24f : 1.0f;
    const float exh_cam_gain = bonnet ? 0.78f : 1.0f;
    const float lfe_alpha = 1.0f - std::exp(-kTwoPi * 90.0f / float(std::max(1, rate_)));
    const float ai_fade_step = 1.0f / std::max(1.0f, float(rate_) * 0.050f);  // 50 ms handoff

    constexpr int kChunk = 256;
    float p_eng[kChunk];
    float p_exh[kChunk];
    float ai_eng[kChunk];
    float ai_exh[kChunk];
    float sfx_l[kChunk];
    float sfx_r[kChunk];
    float int_l[kChunk];
    float int_r[kChunk];
    float bed_chunk[kChunk][recomp::audio::kBedChannels];
    float rev_send[kChunk];

    // Exterior Tier 2 SFX camera distance attenuation (closer in chase/bonnet, quieter when camera is far).
    const float ext_sfx_dist_atten =
        (snap.player.valid && snap.listener.valid)
            ? std::clamp(1.0f / (1.0f + std::max(0.0f, player_spat.distance - 4.5f) * 0.12f), 0.30f, 1.0f)
            : 1.0f;

    int done = 0;
    while (done < n) {
      const int chunk = std::min(kChunk, n - done);
      for (int i = 0; i < chunk; ++i) {
        for (int c = 0; c < recomp::audio::kBedChannels; ++c) bed_chunk[i][c] = 0.0f;
        rev_send[i] = 0.0f;
        int_l[i] = 0.0f;
        int_r[i] = 0.0f;
      }

      // Render Player Vehicle with Dat10Synth submix VM + real GTA V BOV/pop waves + smoothed 5.1 pan!
      if (player_voice_.IsReady()) {
        player_voice_.Render(g_ctrl, static_cast<uint32_t>(rate_), p_eng, p_exh, size_t(chunk));
        player_mech_.RenderAdd(m_ctrl, static_cast<uint32_t>(rate_), p_eng, p_exh, size_t(chunk));
        if (use_real_bov && player_mech_.ConsumeBovTriggered()) {
          sfx_.TriggerDumpValve(&active_profile_->tier2_sfx, player_master, static_cast<uint32_t>(rate_));
        }
        if (use_real_pops && player_mech_.ConsumePopTriggered()) {
          sfx_.TriggerExhaustPop(&active_profile_->tier2_sfx, player_master, static_cast<uint32_t>(rate_));
        }
        // Mix real GTA V exhaust pops directly into the tailpipe bus BEFORE Dat10Synth exhaust EQ
        // & 3D rear-cone spatializer + FDN tunnel reverb (1:1 with GTA V's exhaust submix!).
        if (sfx_attached_) {
          sfx_.RenderExhaustPopsAdd(p_exh, size_t(chunk));
        }
        // Keep Dat10Synth active while engine OR trailing pops are audible (zero fade-out tonal jump!).
        if (Dat10SubmixEnabled() && (player_playable || sfx_.ActiveVoiceCount() > 0u)) {
          Dat10RuntimeVars d10v;
          d10v.rpm = player_rpm;
          d10v.throttle = player_thr;
          d10v.proximity = player_prox;
          if (engine_dat10_.IsBound()) engine_dat10_.ProcessBlock(p_eng, size_t(chunk), float(rate_), d10v);
          if (exhaust_dat10_.IsBound()) exhaust_dat10_.ProcessBlock(p_exh, size_t(chunk), float(rate_), d10v);
        }
        // Mix real GTA V multitrack turbo BOV directly into the 3D engine/hood emitter bus!
        if (sfx_attached_) {
          sfx_.RenderDumpValveAdd(p_eng, size_t(chunk));
        }
        const float p_alpha = player_smoother_.SetTarget(
            player_spat, eng_cam_gain, exh_cam_gain, float(rate_), 0.014f);
        for (int i = 0; i < chunk; ++i) {
          player_smoother_.StepAndAdd(p_alpha, p_eng[i], p_exh[i], bed_chunk[i]);
          rev_send[i] += p_exh[i] * player_smoother_.SmoothedExhaustGain() * 0.85f +
                         p_eng[i] * player_smoother_.SmoothedEngineGain() * 0.30f;
        }
      }

      // Render up to 8 active AI vehicles with 50 ms handoff fade + per-sample smoothed 5.1 VBAP + Doppler.
      for (size_t s = 0; s < kMaxAiVoices; ++s) {
        AiVoiceSlot& slot = ai_slots_[s];
        if (!slot.voice.IsReady()) continue;
        if (!slot.present && slot.fade_gain <= 1e-4f) {
          slot.handle = ~0u;
          continue;
        }
        if (!slot.present) slot.ctrl.engine_on = false;

        slot.voice.Render(slot.ctrl, static_cast<uint32_t>(rate_), ai_eng, ai_exh, size_t(chunk));
        const float ai_alpha = slot.smoother.SetTarget(slot.spatial, 1.0f, 1.0f, float(rate_), 0.016f);
        for (int i = 0; i < chunk; ++i) {
          if (slot.present) {
            slot.fade_gain = std::min(1.0f, slot.fade_gain + ai_fade_step);
          } else {
            slot.fade_gain = std::max(0.0f, slot.fade_gain - ai_fade_step);
          }
          const float fg = slot.fade_gain;
          if (fg <= 1e-4f) continue;
          const float e = ai_eng[i] * fg;
          const float x = ai_exh[i] * fg;
          slot.smoother.StepAndAdd(ai_alpha, e, x, bed_chunk[i]);
          rev_send[i] += x * slot.smoother.SmoothedExhaustGain() * 0.65f +
                         e * slot.smoother.SmoothedEngineGain() * 0.20f;
        }
      }

      // Always drain intercepted Phase B door events (ignoring clock_stale so exit door slams
      // while walking on foot never drop or delay; discard cleanly if menu/load/cutscene active).
      const bool allow_sfx_output = sfx_attached_ && Tier2SfxEnabled() && !snap.world.ShouldMuteGlobal();
      {
        int16_t d_bank = -1;
        uint8_t d_kind = 0;
        float d_pan = -0.25f;
        float d_atten = 1.0f;
        uint8_t d_slot = 0;
        while (PopDoorEvent(d_bank, d_kind, d_pan, d_atten, d_slot)) {
          if (!allow_sfx_output) continue;
          const auto* d_prof = g_mgr.map.GetProfile(d_bank);
          if (d_prof) {
            sfx_.TriggerDoorEvent(&d_prof->tier2_sfx, d_kind,
                                  snap.world.sfx_gain * kMasterCalibrationGain * d_atten,
                                  static_cast<uint32_t>(rate_), d_pan, d_slot);
          }
        }
      }

      // Render Tier 2 non-engine vehicle SFX split cleanly into exterior (doors, susp, jump_land,
      // wet_spray, real looping brake_squeal -> distance-attenuated + cabin LPF + FDN tunnel reverb!)
      // and interior cabin (indicators, handbrake -> added AFTER cabin LPF, zero tunnel reverb!).
      if (allow_sfx_output) {
        std::fill_n(sfx_l, chunk, 0.0f);
        std::fill_n(sfx_r, chunk, 0.0f);
        const bool ground_player_live = !clock_stale && snap.player.valid && (want_id >= 0);
        const VehicleTelemetry empty_veh{};
        const VehicleTelemetry& sfx_veh = ground_player_live ? snap.player : empty_veh;
        const VehicleAudioProfile* sfx_prof =
            ground_player_live ? g_mgr.map.GetProfile(want_id) : nullptr;
        const auto* sfx_refs = sfx_prof ? &sfx_prof->tier2_sfx : nullptr;
        sfx_.RenderAdd(sfx_veh, snap.world, sfx_refs,
                       snap.world.sfx_gain * kMasterCalibrationGain,
                       static_cast<uint32_t>(rate_), sfx_l, sfx_r, size_t(chunk), false,
                       int_l, int_r);
        for (int i = 0; i < chunk; ++i) {
          const float el = sfx_l[i] * ext_sfx_dist_atten;
          const float er = sfx_r[i] * ext_sfx_dist_atten;
          bed_chunk[i][recomp::audio::kFL] += el * 0.85f;
          bed_chunk[i][recomp::audio::kFR] += er * 0.85f;
          bed_chunk[i][recomp::audio::kBL] += el * 0.35f;
          bed_chunk[i][recomp::audio::kBR] += er * 0.35f;
          rev_send[i] += 0.35f * (el + er);
        }
      }

      // Post-mix: Cabin LPF (exterior only) + FDN Tunnel Reverb + Interior Cabin SFX + LFE + Linked SoftLimit.
      for (int i = 0; i < chunk; ++i) {
        float& fl = bed_chunk[i][recomp::audio::kFL];
        float& fr = bed_chunk[i][recomp::audio::kFR];
        float& fc = bed_chunk[i][recomp::audio::kFC];
        float& bl = bed_chunk[i][recomp::audio::kBL];
        float& br = bed_chunk[i][recomp::audio::kBR];

        cabin_lpf_.ProcessFrame5(fl, fr, fc, bl, br);

        float rfl = 0.0f, rfr = 0.0f, rbl = 0.0f, rbr = 0.0f;
        tunnel_reverb_.ProcessSample(rev_send[i], float(rate_), tunnel_wet, rfl, rfr, rbl, rbr);
        fl += rfl;
        fr += rfr;
        bl += rbl;
        br += rbr;

        // Interior cabin sounds (indicator clicks, handbrake ratchet) bypass exterior cabin LPF & tunnel reverb!
        fl += int_l[i] * 0.85f;
        fr += int_r[i] * 0.85f;

        // Include center channel (kFC) in LFE tap and trim to 0.11 so Core Audio headphone +10 dB LFE
        // adds clean sub-bass weight without +5 dB mud!
        const float mono_low = 0.20f * (fl + fr + fc + bl + br);
        lfe_lp_state_ += lfe_alpha * (mono_low - lfe_lp_state_);
        bed_chunk[i][recomp::audio::kLFE] = SoftLimit(lfe_lp_state_ * 0.11f);

        // Linked peak-preserving 5.1 SoftLimit: preserves exact stereo/surround image on hot transients!
        const float peak5 = std::max({std::fabs(fl), std::fabs(fr), std::fabs(fc),
                                      std::fabs(bl), std::fabs(br)});
        if (peak5 > 0.78f) {
          const float scale = SoftLimit(peak5) / peak5;
          fl *= scale;
          fr *= scale;
          fc *= scale;
          bl *= scale;
          br *= scale;
        }

        float* dst = out + size_t(done + i) * size_t(channels_);
        if (channels_ >= recomp::audio::kBedChannels) {
          for (int c = 0; c < recomp::audio::kBedChannels; ++c) dst[c] = bed_chunk[i][c];
        } else {
          float l = 0.0f, r = 0.0f;
          recomp::audio::FoldToStereo(bed_chunk[i], recomp::audio::kBedChannels, &l, &r);
          const float peak2 = std::max(std::fabs(l), std::fabs(r));
          if (peak2 > 0.78f) {
            const float s2 = SoftLimit(peak2) / peak2;
            l *= s2;
            r *= s2;
          }
          dst[0] = l;
          dst[1] = r;
        }
      }
      done += chunk;
    }
    return n;
  }

 private:
  struct AiVoiceSlot {
    uint32_t handle = ~0u;
    int16_t bank_id = -1;
    const VehicleAudioProfile* profile = nullptr;
    GranularEngineVoice voice;
    GranularControlInput ctrl{};
    DualEmitterSpatial spatial{};
    SpatialSmoother smoother{};
    float fade_gain = 0.0f;
    bool present = false;
  };

  GranularEngineVoice player_voice_;
  MechLayers player_mech_;
  Dat10SynthVm engine_dat10_;
  Dat10SynthVm exhaust_dat10_;
  SpatialSmoother player_smoother_;
  int16_t active_bank_id_ = -1;
  const VehicleAudioProfile* active_profile_ = nullptr;

  std::array<AiVoiceSlot, kMaxAiVoices> ai_slots_{};
  CabinLowPass cabin_lpf_;
  TunnelReverbFdn tunnel_reverb_;
  VehicleSfxEngine sfx_;
  bool sfx_attached_ = false;
  bool col_attached_ = false;

  uint32_t last_clock_ms_ = 0;
  uint32_t stale_frames_ = 0;
  float lfe_lp_state_ = 0.0f;
};

}  // namespace

void MixerBridgeInit() {
  if (g_mgr.started.exchange(true, std::memory_order_acq_rel)) return;
  g_mgr.shutting_down.store(false, std::memory_order_release);
  {
    std::lock_guard<std::mutex> lk(g_mgr.queue_mu);
    g_mgr.stop = false;
  }
  for (auto& st : g_mgr.state) st.store(kBankUnloaded, std::memory_order_relaxed);
  for (auto& st : g_mgr.npc_state) st.store(kBankUnloaded, std::memory_order_relaxed);
  g_mgr.mods_root = DefaultModsRoot();
  g_mgr.map.Load(g_mgr.mods_root);
  g_mgr.worker = std::thread([] { g_mgr.WorkerLoop(); });
  if (TelemetryLogEnabled()) {
    std::fprintf(stderr, "gtav_audio: mods_root=%s (%zu vehicle profiles, %zu bound to Dat151/Dat54)\n",
                 g_mgr.mods_root.c_str(), g_mgr.map.ProfileCount(), g_mgr.map.RelBoundCount());
  }
}

bool EnsureMixerAttached() {
  if (g_mgr.shutting_down.load(std::memory_order_acquire)) return false;
  if (g_mgr.voice_attached.load(std::memory_order_acquire)) return true;
  recomp::audio::Mixer& m = recomp::audio::GetMixer();
  if (m.rate() <= 0) return false;

  std::lock_guard<std::mutex> lk(g_mgr.attach_mu);
  if (g_mgr.shutting_down.load(std::memory_order_acquire) ||
      !g_mgr.started.load(std::memory_order_acquire)) {
    return false;
  }
  if (g_mgr.voice_attached.load(std::memory_order_relaxed)) return true;

  const int rate = m.rate();
  const int ch = m.channels();
  auto v = std::make_unique<recomp::audio::Voice>();
  v->src = std::make_unique<GranularEngineSource>(ch, rate);
  v->dsound = true;
  v->volume = 1.0f;
  v->pan = 0.0f;
  v->loops = 0;
  v->read_chunk = 256;
  v->state = recomp::audio::Voice::State::Playing;

  {
    std::lock_guard<std::mutex> ml(m.mu());
    m.Add(v.get());
  }
  g_mgr.voice = std::move(v);
  g_mgr.voice_attached.store(true, std::memory_order_release);
  std::fprintf(stderr, "gtav_audio: attached GranularEngineSource (%d ch @ %d Hz, player + %zu AI + FDN reverb)\n",
               (ch >= recomp::audio::kBedChannels) ? 6 : 2, rate, kMaxAiVoices);
  return true;
}

void MixerBridgeShutdown() {
  // Set shutting_down FIRST and lock attach_mu unconditionally so EnsureMixerAttached
  // can never race or re-attach a voice during/after teardown!
  g_mgr.shutting_down.store(true, std::memory_order_release);
  {
    std::lock_guard<std::mutex> lk(g_mgr.attach_mu);
    if (g_mgr.voice) {
      recomp::audio::Mixer& m = recomp::audio::GetMixer();
      {
        std::lock_guard<std::mutex> ml(m.mu());
        m.Remove(g_mgr.voice.get());
      }
      g_mgr.voice.reset();
    }
    g_mgr.voice_attached.store(false, std::memory_order_release);
  }

  if (g_mgr.started.exchange(false, std::memory_order_acq_rel)) {
    {
      std::lock_guard<std::mutex> lk(g_mgr.queue_mu);
      g_mgr.stop = true;
      g_mgr.pending.clear();
    }
    g_mgr.queue_cv.notify_all();
    if (g_mgr.worker.joinable()) g_mgr.worker.join();
    for (size_t i = 0; i < kMaxBanks; ++i) {
      g_mgr.banks[i].reset();
      g_mgr.npc_banks[i].reset();
      g_mgr.state[i].store(kBankUnloaded, std::memory_order_relaxed);
      g_mgr.npc_state[i].store(kBankUnloaded, std::memory_order_relaxed);
    }
    g_mgr.resident_vehicles_bank.reset();
    g_mgr.resident_collision_bank.reset();
    g_mgr.resident_ready.store(false, std::memory_order_relaxed);
    g_mgr.collision_ready.store(false, std::memory_order_relaxed);
    g_mgr.dlc_archives.clear();
    g_mgr.path_cache.clear();
  }
}

int16_t ResolveMappedBankId(const char* model_name_upper, uint32_t vehicle_type) {
  return g_mgr.map.Resolve(model_name_upper ? model_name_upper : "", vehicle_type);
}

void RequestBankAsync(int16_t bank_id) {
  if (!g_mgr.started.load(std::memory_order_acquire) ||
      g_mgr.shutting_down.load(std::memory_order_acquire) ||
      bank_id < 0 || size_t(bank_id) >= kMaxBanks) {
    return;
  }
  uint8_t expected = kBankUnloaded;
  if (!g_mgr.state[size_t(bank_id)].compare_exchange_strong(
          expected, kBankLoading, std::memory_order_acq_rel, std::memory_order_acquire)) {
    return;
  }
  {
    std::lock_guard<std::mutex> lk(g_mgr.queue_mu);
    if (g_mgr.stop) return;
    g_mgr.pending.push_back({bank_id, false});
  }
  g_mgr.queue_cv.notify_one();
}

void RequestNpcBankAsync(int16_t bank_id) {
  if (!g_mgr.started.load(std::memory_order_acquire) ||
      g_mgr.shutting_down.load(std::memory_order_acquire) ||
      bank_id < 0 || size_t(bank_id) >= kMaxBanks) {
    return;
  }
  uint8_t expected = kBankUnloaded;
  if (!g_mgr.npc_state[size_t(bank_id)].compare_exchange_strong(
          expected, kBankLoading, std::memory_order_acq_rel, std::memory_order_acquire)) {
    return;
  }
  {
    std::lock_guard<std::mutex> lk(g_mgr.queue_mu);
    if (g_mgr.stop) return;
    g_mgr.pending.push_back({bank_id, true});
  }
  g_mgr.queue_cv.notify_one();
}

bool IsBankReady(int16_t bank_id) {
  if (bank_id < 0 || size_t(bank_id) >= kMaxBanks) return false;
  return g_mgr.state[size_t(bank_id)].load(std::memory_order_acquire) == kBankReady;
}

bool IsNpcBankReady(int16_t bank_id) {
  if (bank_id < 0 || size_t(bank_id) >= kMaxBanks) return false;
  return g_mgr.npc_state[size_t(bank_id)].load(std::memory_order_acquire) == kBankReady;
}

bool IsResidentBankReady() {
  return g_mgr.resident_ready.load(std::memory_order_acquire);
}

void PushDoorEvent(int16_t bank_id, uint8_t kind, float pan, float dist_atten, uint8_t door_slot) {
  if (bank_id < 0 || g_mgr.shutting_down.load(std::memory_order_acquire)) return;
  std::lock_guard<std::mutex> lk(g_mgr.door_push_mu);
  const uint32_t w = g_mgr.door_write.load(std::memory_order_relaxed);
  const uint32_t r = g_mgr.door_read.load(std::memory_order_acquire);
  if ((w - r) >= 16u) return;  // ring full
  g_mgr.door_ring[w & BankManager::kDoorRingMask] =
      BankManager::DoorEvent{bank_id, kind, door_slot, pan, dist_atten};
  g_mgr.door_write.store(w + 1u, std::memory_order_release);
}

bool PopDoorEvent(int16_t& bank_id, uint8_t& kind, float& pan, float& dist_atten,
                  uint8_t& door_slot) {
  const uint32_t r = g_mgr.door_read.load(std::memory_order_relaxed);
  const uint32_t w = g_mgr.door_write.load(std::memory_order_acquire);
  if (r == w) return false;
  const BankManager::DoorEvent ev = g_mgr.door_ring[r & BankManager::kDoorRingMask];
  g_mgr.door_read.store(r + 1u, std::memory_order_release);
  bank_id = ev.bank_id;
  kind = ev.kind;
  pan = ev.pan;
  dist_atten = ev.dist_atten;
  door_slot = ev.door_slot;
  return true;
}

const VehicleAudioMap& GetVehicleMap() { return g_mgr.map; }

}  // namespace recomp::gen::gtav_audio
