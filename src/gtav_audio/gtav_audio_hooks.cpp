// GTA V granular vehicle audio sidecar — Milestone 1 guest telemetry bridge
// and selective stock engine-mute hooks for GTA IV 1.0.8.0.
//
// Hooks already-native x86n functions (zero gtaiv.manifest re-lifting):
//   - 0x0082B540 (PopulateVehicleVariables, wrapped in src/native_ex7.cpp)
//   - 0x00835030 (audCarAudioEntity::UpdateVehicleSpecific, wrapped in src/native_ex4.cpp)
//   - 0x00A7CFC0 (CamFollowVehicle_SprungMounting, stamped in src/high_fps_fixes.cpp)

#include "gtav_audio.h"
#include "mixer_source.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "hook_util.h"
#include "option.h"

// Forward declaration for LPM's real turn-indicator state (src/vehicles_misc.cpp).
namespace recomp::gen {
bool IsPlayerTurnIndicatorActive(uint32_t veh_ptr);
}

namespace recomp::gen::gtav_audio {

namespace {

using ::gtav_audio::AudioSceneSnapshot;
using ::gtav_audio::ClampTimeScale;
using ::gtav_audio::ComputeSfxGain;
using ::gtav_audio::IsSupportedGroundVehicle;
using ::gtav_audio::kMutedVolumeDb;
using ::gtav_audio::ListenerTelemetry;
using ::gtav_audio::ShouldMuteStockEngine;
using ::gtav_audio::TripleBuffer;
using ::gtav_audio::Vec3;
using ::gtav_audio::VehicleTelemetry;
using ::gtav_audio::VehicleType;
using ::gtav_audio::WorldAudioState;
using ::recomp::gen::hook::RdF32;
using ::recomp::gen::hook::WrF32;

// Verified GTA IV 1.0.8.0 global virtual addresses.
constexpr uint32_t kClockMs = 0x010FCB6Cu;
constexpr uint32_t kTimeStep = 0x010FCB74u;
constexpr uint32_t kFrameCounter = 0x010FCC30u;
constexpr uint32_t kTimeScale = 0x00F2E090u;
constexpr uint32_t kPlayerIndex = 0x00F2E0B4u;
constexpr uint32_t kPlayerInfos = 0x01100498u;
constexpr uint32_t kVehiclePool = 0x01252CD0u;
constexpr uint32_t kModelInfos = 0x0122C168u;
constexpr uint32_t kSfxVolume = 0x010FC11Cu;  // Pause -> Audio SFX Volume (0..10, 0x007997C0; 0x010FC114 is Music/Radio!)
constexpr uint32_t kMenuActive = 0x010FC63Fu;
constexpr uint32_t kLoadscreenShown = 0x018CB06Cu;
constexpr uint32_t kCutsceneState = 0x011515D0u;
constexpr uint32_t kRainWetness = 0x01311D90u;
constexpr uint32_t kInteriorScene = 0x01399789u;
constexpr uint32_t kInteriorFade = 0x00F498E0u;
constexpr uint32_t kAudioZoneActiveBoxes = 0x01359A90u;
constexpr uint32_t kAudioEnv = 0x010F1EC0u;
constexpr uint32_t kTlsIndexGlobal = 0x01744224u;

constexpr int kModelInfoCount = 31000;
constexpr uint32_t kNone = ~0u;
constexpr size_t kAiTrackerCapacity = 32;
constexpr size_t kMaxActiveAi = 8;  // <= AudioSceneSnapshot::kMaxAiVehicles (10)

// Verified CVehicle offsets (1.0.8.0).
constexpr uint32_t kVehMatrix = 0x0020u;
constexpr uint32_t kVehBlinkOffset = 0x002Cu;
constexpr uint32_t kVehModelIndex = 0x002Eu;
constexpr uint32_t kVehFlags = 0x0F64u;
constexpr uint32_t kVehFlags2 = 0x0F68u;
constexpr uint32_t kVehFlags3 = 0x0F6Cu;
constexpr uint32_t kVehDriver = 0x0FA0u;
constexpr uint32_t kVehWheels = 0x0FD0u;
constexpr uint32_t kVehWheelCount = 0x0FD4u;
constexpr uint32_t kVehDoors = 0x0FD8u;
constexpr uint32_t kVehDoorCount = 0x0FDCu;
constexpr uint32_t kVehGasPedal = 0x10C8u;
constexpr uint32_t kVehBrakePedal = 0x10CCu;
constexpr uint32_t kVehCurrentGear = 0x10E0u;
constexpr uint32_t kVehEngineRevs = 0x10E4u;
constexpr uint32_t kVehEngineHealth = 0x10FCu;
constexpr uint32_t kVehHornCounter = 0x133Cu;
constexpr uint32_t kVehType = 0x1354u;

constexpr uint32_t kWheelStride = 0x170u;
constexpr uint32_t kWheelSuspComp = 0x070u;       // current vertical suspension compression (008310F0.inc:2958)
constexpr uint32_t kWheelSuspCompPrev = 0x074u;   // previous physics-step compression (008310F0.inc:2964)
constexpr uint32_t kWheelTrackIntensity = 0x130u;
constexpr uint32_t kWheelFlags = 0x164u;

// Verified audVehicleAudioEntity / audVehicleVariables / audEnvironment offsets (1.0.8.0).
constexpr uint32_t kAudEntVehicle = 0x0820u;
constexpr uint32_t kAudEntCabinLpfHz = 0x0AECu;   // computed cabin filter cutoff (00835A30.inc:617)
constexpr uint32_t kAudEnvReverbWet = 0x174Cu;    // audEnvironment scalar reverb wetness (007B3BD0)
constexpr uint32_t kAudEnvReverbRooms = 0x1754u;  // 4-room small/med/large/huge sends (007B3C00)
constexpr uint32_t kVarsGear = 0x0004u;
constexpr uint32_t kVarsRawRevs = 0x0008u;
constexpr uint32_t kVarsRawThrottle = 0x000Cu;
constexpr uint32_t kVarsExhaustIdleVolDb = 0x0018u;  // read by 0082CAE0 [+0x844] & 0082C720 backfire!
constexpr uint32_t kVarsEngineIdleVolDb = 0x001Cu;   // read by 0082CAE0 [+0x840] & 0082DAB0 turbo/BOV!
constexpr uint32_t kVarsInductTransVolDb = 0x0028u;  // read by 0082DAB0 transmission & 0082D7A0!
constexpr uint32_t kVarsDriveWheelSpeed = 0x0030u;
constexpr uint32_t kVarsSpeedRatio = 0x0038u;
constexpr uint32_t kVarsEngineVolDb = 0x0054u;
constexpr uint32_t kVarsExhaustVolDb = 0x0058u;

// Verified CVehicleDoor / CVehicleModelInfo offsets (1.0.8.0, verified in 008340E0.inc).
constexpr uint32_t kDoorStride = 0x34u;
constexpr uint32_t kDoorFlags = 0x10u;       // bit 18 = bDoorExists
constexpr uint32_t kDoorAngleFloat = 0x1Cu;  // live float open angle (radians)
constexpr uint32_t kModelGameName = 0x60u;

// O(1) zero-allocation model_index -> uppercase game name + bank_id cache.
// Lock-free fast path on state.load(acquire) != 0; tiny mutex only on first-time lookup.
struct ModelCacheEntry {
  std::atomic<uint8_t> state{0};  // 0 = unresolved, 1 = valid, 2 = invalid
  int16_t bank_id = -1;
  char name[16] = {};
};

inline float SafeFinite(float v, float fallback = 0.0f) {
  return std::isfinite(v) ? v : fallback;
}

struct AiTrackerEntry {
  VehicleTelemetry telem{};
  uint32_t last_seen_ms = 0;
  bool has_prev_pos = false;
  uint32_t prev_pos_ms = 0;
  Vec3 prev_pos = {};
  bool in_active_set = false;
};

struct ProducerState {
  TripleBuffer<AudioSceneSnapshot> bus;
  std::atomic<uint32_t> bonnet_cam_frame{0};
  std::atomic<bool> active{false};
  std::mutex producer_mu;  // guards producer state only (NEVER touched by RT audio mixer thread!)
  std::mutex model_cache_mu;

  uint64_t publish_seq = 0;
  uint32_t last_player_veh = 0;
  uint32_t last_player_handle = kNone;
  int32_t last_player_gear = 0;
  uint32_t player_shift_seq = 0;
  bool last_player_muted = false;
  bool last_player_engine_on = false;
  bool last_bonnet_cam = false;
  bool last_interior = false;
  int32_t last_zone_boxes = 0;
  uint8_t player_door_mask = 0;

  bool has_prev_pos = false;
  uint32_t prev_pos_clock_ms = 0;
  Vec3 prev_pos = {};

  AiTrackerEntry ai_pool[kAiTrackerCapacity]{};
  uint32_t last_onfoot_publish_frame = 0;

  uint32_t last_log_clock_ms = 0;
};

ProducerState g_state;
ModelCacheEntry g_model_cache[kModelInfoCount];

uint32_t PlayerPed() {
  const uint32_t idx = Rd32(kPlayerIndex);
  if (idx == kNone || idx >= 32u) return 0;
  const uint32_t info = Rd32(kPlayerInfos + 4u * idx);
  return info ? Rd32(info + 0x58Cu) : 0;
}

uint32_t PlayerVehicle(uint32_t ped) {
  if (!ped) return 0;
  return (Rd8(ped + 0x26Cu) & 4u) ? Rd32(ped + 0xB40u) : 0;
}

uint32_t VehicleHandle(uint32_t veh) {
  const uint32_t pool = Rd32(kVehiclePool);
  if (!pool || !veh) return kNone;
  const uint32_t base = Rd32(pool);
  const uint32_t flags = Rd32(pool + 0x04u);
  const uint32_t count = Rd32(pool + 0x08u);
  const uint32_t size = Rd32(pool + 0x0Cu);
  if (!base || !flags || !size || veh < base || ((veh - base) % size) != 0u) return kNone;
  const uint32_t slot = (veh - base) / size;
  if (slot >= count) return kNone;
  return (slot << 8) | Rd8(flags + slot);
}

const ModelCacheEntry& ResolveModelInfo(int16_t model_index, uint32_t vehicle_type) {
  static const ModelCacheEntry kEmpty{};
  if (model_index < 0 || model_index >= kModelInfoCount) return kEmpty;
  ModelCacheEntry& entry = g_model_cache[model_index];
  if (entry.state.load(std::memory_order_acquire) != 0) return entry;

  std::lock_guard<std::mutex> lk(g_state.model_cache_mu);
  if (entry.state.load(std::memory_order_relaxed) != 0) return entry;

  const uint32_t info = Rd32(kModelInfos + 4u * uint32_t(model_index));
  if (!info) {
    entry.state.store(2, std::memory_order_release);
    return entry;
  }

  size_t len = 0;
  for (uint32_t i = 0; i < 12u; ++i) {
    const uint8_t ch = Rd8(info + kModelGameName + i);
    if (ch == 0) break;
    if (!std::isalnum(ch) && ch != '_') {
      len = 0;
      break;
    }
    entry.name[len++] = char(std::toupper(ch));
  }
  entry.name[len] = '\0';
  entry.bank_id = ResolveMappedBankId(entry.name, vehicle_type);
  entry.state.store((len >= 2) ? 1 : 2, std::memory_order_release);
  return entry;
}

WorldAudioState ReadWorldState() {
  WorldAudioState w;
  w.clock_ms = Rd32(kClockMs);
  w.frame = Rd32(kFrameCounter);
  w.time_step = SafeFinite(RdF32(kTimeStep), 0.0f);
  w.time_scale = ClampTimeScale(RdF32(kTimeScale));
  w.rain_wetness = std::clamp(SafeFinite(RdF32(kRainWetness), 0.0f), 0.0f, 1.0f);
  w.sfx_volume = Rd32(kSfxVolume);
  w.sfx_gain = ComputeSfxGain(w.sfx_volume);
  w.menu_active = Rd8(kMenuActive) != 0;
  w.loadscreen_shown = Rd8(kLoadscreenShown) != 0;
  w.cutscene_active = Rd32(kCutsceneState) != 0;
  w.interior_scene = Rd8(kInteriorScene) != 0;
  w.interior_fade = std::clamp(SafeFinite(RdF32(kInteriorFade), 0.0f), 0.0f, 1.0f);
  // Read GTA IV's real acoustic environment wetness (audEnvironment +0x174C & 4-room sends +0x1754..+0x1760)
  // so tunnel reverb ONLY engages in actual tunnels/underpasses/garages, never open-air CAudioZones!
  const float env_wet = std::clamp(SafeFinite(RdF32(kAudioEnv + kAudEnvReverbWet), 0.0f), 0.0f, 1.0f);
  const float r0 = std::clamp(SafeFinite(RdF32(kAudioEnv + kAudEnvReverbRooms + 0x00u), 0.0f), 0.0f, 1.0f);
  const float r1 = std::clamp(SafeFinite(RdF32(kAudioEnv + kAudEnvReverbRooms + 0x04u), 0.0f), 0.0f, 1.0f);
  const float r2 = std::clamp(SafeFinite(RdF32(kAudioEnv + kAudEnvReverbRooms + 0x08u), 0.0f), 0.0f, 1.0f);
  const float r3 = std::clamp(SafeFinite(RdF32(kAudioEnv + kAudEnvReverbRooms + 0x0Cu), 0.0f), 0.0f, 1.0f);
  // Large/huge rooms (r2/r3 = tunnels, bridges, garages) drive strong reverb; tiny ambient bleed ignored.
  const float room_wet = std::clamp(r1 * 0.45f + r2 * 0.85f + r3 * 1.0f + r0 * 0.25f, 0.0f, 1.0f);
  w.env_reverb_wet = std::max(env_wet, room_wet);
  w.active_audio_zone_boxes = int32_t(Rd32(kAudioZoneActiveBoxes));
  return w;
}

// Mirrors 0x008105F0 (GetListenerMatrix) and 0x00823C80 (GetListenerVel) directly in C++.
ListenerTelemetry ReadListener(const ::recomp::Ctx& c, uint32_t current_frame) {
  ListenerTelemetry out;
  const uint32_t bonnet_frame = g_state.bonnet_cam_frame.load(std::memory_order_relaxed);
  out.bonnet_cam = (bonnet_frame != 0u) && (current_frame >= bonnet_frame) &&
                   ((current_frame - bonnet_frame) <= 1u);

  if (!c.fs_base) return out;
  const uint32_t tls_array = Rd32(c.fs_base + 0x2Cu);
  if (!tls_array) return out;
  const uint32_t tls_idx = Rd32(kTlsIndexGlobal);
  if (tls_idx >= 1024u) return out;
  const uint32_t tls_block = Rd32(tls_array + 4u * tls_idx);
  if (!tls_block) return out;
  const uint32_t buf_slot = Rd32(tls_block + 0x70u);
  if (buf_slot >= 4u) return out;

  const uint32_t mat_va = kAudioEnv + (buf_slot << 6);
  const uint32_t vel_va = kAudioEnv + ((buf_slot + 0x144u) << 4);
  auto finite_vec = [](const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
  };
  const Vec3 right = {RdF32(mat_va + 0x00u), RdF32(mat_va + 0x04u), RdF32(mat_va + 0x08u)};
  const Vec3 forward = {RdF32(mat_va + 0x10u), RdF32(mat_va + 0x14u), RdF32(mat_va + 0x18u)};
  const Vec3 up = {RdF32(mat_va + 0x20u), RdF32(mat_va + 0x24u), RdF32(mat_va + 0x28u)};
  const Vec3 pos = {RdF32(mat_va + 0x30u), RdF32(mat_va + 0x34u), RdF32(mat_va + 0x38u)};
  const Vec3 vel = {RdF32(vel_va + 0x00u), RdF32(vel_va + 0x04u), RdF32(vel_va + 0x08u)};
  if (!finite_vec(right) || !finite_vec(forward) || !finite_vec(up) || !finite_vec(pos)) {
    return out;
  }
  out.right = right;
  out.forward = forward;
  out.up = up;
  out.pos = pos;
  out.vel = finite_vec(vel) ? vel : Vec3{};
  out.valid = true;
  return out;
}

// Read CVehicleDoor open bitmask using real float angle (+0x1C) with hysteresis
// (open > 0.14 rad, closed < 0.04 rad) so physics micro-jitter never flickers open/close!
uint8_t ReadDoorOpenMask(uint32_t veh, uint8_t prev_mask, uint8_t& out_count) {
  const uint32_t doors = Rd32(veh + kVehDoors);
  const uint32_t door_count = std::min<uint32_t>(Rd32(veh + kVehDoorCount), 8u);
  out_count = static_cast<uint8_t>(door_count);
  if (!doors || door_count == 0u) return 0;

  uint8_t mask = 0;
  for (uint32_t i = 0; i < door_count; ++i) {
    const uint32_t dp = doors + i * kDoorStride;
    const bool exists = ((Rd32(dp + kDoorFlags) >> 18) & 1u) != 0u;
    if (!exists) continue;
    const float angle = std::fabs(RdF32(dp + kDoorAngleFloat));
    if (!std::isfinite(angle)) continue;
    const bool was_open = (prev_mask & uint8_t(1u << i)) != 0u;
    const bool is_open = was_open ? (angle > 0.04f) : (angle > 0.14f);
    if (is_open) mask |= uint8_t(1u << i);
  }
  return mask;
}

float ComputeCabinOpenness(uint32_t vehicle_type, uint8_t door_open_mask) {
  if (vehicle_type == static_cast<uint32_t>(VehicleType::Bike)) return 1.0f;
  uint32_t open_doors = 0;
  for (uint32_t i = 0; i < 6u; ++i) {
    if (door_open_mask & uint8_t(1u << i)) ++open_doors;
  }
  return open_doors > 0 ? std::min(1.0f, 0.5f * float(open_doors)) : 0.0f;
}

VehicleTelemetry ReadVehicle(uint32_t veh, uint32_t vars_ptr, bool is_player, uint32_t clock_ms,
                             bool muted, float stock_engine_db, float stock_exhaust_db) {
  VehicleTelemetry v;
  v.valid = true;
  v.is_player = is_player;
  v.vehicle_ptr = veh;
  v.vehicle_handle = VehicleHandle(veh);
  v.model_index = int16_t(Rd16(veh + kVehModelIndex));
  v.vehicle_type = Rd32(veh + kVehType);

  const ModelCacheEntry& info = ResolveModelInfo(v.model_index, v.vehicle_type);
  v.bank_id = info.bank_id;
  std::memcpy(v.model_name, info.name, sizeof(v.model_name));
  if (v.model_name[0] == '\0') std::snprintf(v.model_name, sizeof(v.model_name), "MODEL_%d", int(v.model_index));

  const uint32_t flags = Rd32(veh + kVehFlags);
  const uint32_t flags2 = Rd32(veh + kVehFlags2);
  const uint8_t light_flags = Rd8(veh + kVehFlags3);
  v.engine_on = (flags & 0x08u) != 0u;
  v.engine_starting = (flags & 0x10u) != 0u;
  v.handbrake_on = (flags & 0x80u) != 0u;
  v.siren_on = (flags2 & 0x1000u) != 0u;
  v.horn_active = Rd32(veh + kVehHornCounter) != 0u;
  // Hazard lights (0x02) OR Liberty Pro Max's real turn-indicator state (g_ind.side in vehicles_misc.cpp).
  // (Never check CVehicle+0xF6C bits 0x04/0x08 — those are non-blinking/taxi flags in stock GTA IV!)
  v.indicator_active =
      ((light_flags & 0x02u) != 0u) || (is_player && ::recomp::gen::IsPlayerTurnIndicatorActive(veh));
  v.indicator_blink_on = (((uint32_t(Rd16(veh + kVehBlinkOffset)) + clock_ms) >> 9) & 1u) != 0u;

  // Read CVehicleDoor open bitmask (+0xFD8 / +0xFDC) via verified float angle + hysteresis.
  const uint8_t prev_dmask = is_player ? g_state.player_door_mask : 0u;
  v.door_open_mask = ReadDoorOpenMask(veh, prev_dmask, v.door_count);
  if (is_player) g_state.player_door_mask = v.door_open_mask;

  // Read CVehicleWheel state (+0xFD0 / +0xFD4) for Tier 2 jump landings, suspension, and skids.
  // Use GTA IV's exact physics-step suspension compression delta (CWheel +0x070 - +0x074, 008310F0.inc:2958)
  // taking max across wheels so single-wheel curb hits aren't diluted and triggers are FPS-independent!
  if (is_player) {
    const uint32_t wheels = Rd32(veh + kVehWheels);
    const uint32_t wcnt = std::min<uint32_t>(Rd32(veh + kVehWheelCount), 8u);
    v.wheel_count = static_cast<uint8_t>(wcnt);
    uint8_t on_ground = 0;
    float max_skid = 0.0f;
    float max_susp_delta = 0.0f;
    if (wheels && wcnt > 0u) {
      for (uint32_t i = 0; i < wcnt; ++i) {
        const uint32_t wp = wheels + i * kWheelStride;
        if ((Rd32(wp + kWheelFlags) & 2u) != 0u) ++on_ground;
        const float skid = std::fabs(RdF32(wp + kWheelTrackIntensity));
        if (std::isfinite(skid)) max_skid = std::max(max_skid, skid);
        const float c_now = RdF32(wp + kWheelSuspComp);
        const float c_prev = RdF32(wp + kWheelSuspCompPrev);
        if (std::isfinite(c_now) && std::isfinite(c_prev)) {
          const float d = c_now - c_prev;
          if (std::fabs(d) > std::fabs(max_susp_delta)) max_susp_delta = d;
        }
      }
      v.susp_compression = std::clamp(max_susp_delta, -1.0f, 1.0f);
    }
    v.wheels_on_ground = on_ground;
    v.max_skid_intensity = max_skid;
  }

  v.gas_pedal = SafeFinite(RdF32(veh + kVehGasPedal), 0.0f);
  v.brake_pedal = SafeFinite(RdF32(veh + kVehBrakePedal), 0.0f);
  v.engine_health = SafeFinite(RdF32(veh + kVehEngineHealth), 1000.0f);

  if (vars_ptr) {
    v.gear = int32_t(Rd32(vars_ptr + kVarsGear));
    v.raw_revs = SafeFinite(RdF32(vars_ptr + kVarsRawRevs), 0.0f);
    v.raw_throttle = SafeFinite(RdF32(vars_ptr + kVarsRawThrottle), 0.0f);
    v.drive_wheel_speed = SafeFinite(RdF32(vars_ptr + kVarsDriveWheelSpeed), 0.0f);
    v.speed_ratio = SafeFinite(RdF32(vars_ptr + kVarsSpeedRatio), 0.0f);
  } else {
    v.gear = int32_t(int16_t(Rd16(veh + kVehCurrentGear)));
    v.raw_revs = SafeFinite(RdF32(veh + kVehEngineRevs), 0.0f);
    v.raw_throttle = std::fabs(v.gas_pedal);
  }

  v.stock_engine_muted = muted;
  v.stock_engine_db = stock_engine_db;
  v.stock_exhaust_db = stock_exhaust_db;
  v.cabin_openness = ComputeCabinOpenness(v.vehicle_type, v.door_open_mask);

  const uint32_t mat = Rd32(veh + kVehMatrix);
  bool mat_valid = false;
  if (mat) {
    const Vec3 fwd = {RdF32(mat + 0x10u), RdF32(mat + 0x14u), RdF32(mat + 0x18u)};
    const Vec3 up = {RdF32(mat + 0x20u), RdF32(mat + 0x24u), RdF32(mat + 0x28u)};
    const Vec3 pos = {RdF32(mat + 0x30u), RdF32(mat + 0x34u), RdF32(mat + 0x38u)};
    auto finite_vec = [](const Vec3& q) {
      return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z);
    };
    if (finite_vec(fwd) && finite_vec(up) && finite_vec(pos)) {
      v.forward = fwd;
      v.up = up;
      v.pos = pos;
      mat_valid = true;
    }
  }

  if (is_player) {
    const bool same_vehicle = (veh == g_state.last_player_veh) && (v.vehicle_handle == g_state.last_player_handle);
    if (!same_vehicle) {
      g_state.last_player_veh = veh;
      g_state.last_player_handle = v.vehicle_handle;
      g_state.last_player_gear = v.gear;
      g_state.has_prev_pos = false;
    } else if (v.gear != g_state.last_player_gear) {
      v.prev_gear = g_state.last_player_gear;
      g_state.last_player_gear = v.gear;
      ++g_state.player_shift_seq;
    } else {
      v.prev_gear = g_state.last_player_gear;
    }
    v.shift_seq = g_state.player_shift_seq;

    if (mat_valid) {
      if (g_state.has_prev_pos && clock_ms > g_state.prev_pos_clock_ms) {
        const float dt = float(clock_ms - g_state.prev_pos_clock_ms) * 0.001f;
        const float dx = v.pos.x - g_state.prev_pos.x;
        const float dy = v.pos.y - g_state.prev_pos.y;
        const float dz = v.pos.z - g_state.prev_pos.z;
        const float dist_sq = dx * dx + dy * dy + dz * dz;
        if (dt > 0.001f && dt < 0.5f && dist_sq < 625.0f) {  // ignore teleports (> 25 m / tick)
          v.vel = {dx / dt, dy / dt, dz / dt};
        }
      }
      g_state.prev_pos = v.pos;
      g_state.prev_pos_clock_ms = clock_ms;
      g_state.has_prev_pos = true;
    }
  }

  return v;
}

void MaybeLogTelemetry(const AudioSceneSnapshot& snap, const char* event_tag) {
  if (!TelemetryLogEnabled()) return;

  const uint32_t now = snap.world.clock_ms;
  const bool periodic = (now < g_state.last_log_clock_ms) || ((now - g_state.last_log_clock_ms) >= 200u);
  if (!event_tag && !periodic) return;
  g_state.last_log_clock_ms = now;

  const VehicleTelemetry& p = snap.player;
  if (!p.valid) {
    std::fprintf(stderr, "gtav_audio: [%s] t=%u player=on_foot menu=%d load=%d cut=%d zones=%d\n",
                 event_tag ? event_tag : "tick", now, int(snap.world.menu_active),
                 int(snap.world.loadscreen_shown), int(snap.world.cutscene_active),
                 snap.world.active_audio_zone_boxes);
    return;
  }

  const float kmh = std::fabs(p.drive_wheel_speed) * 3.6f;
  std::fprintf(stderr,
               "gtav_audio: [%s] t=%u car=%s(type=%u) eng=%d mute=%d gear=%d revs=%.3f thr=%.2f "
               "gas=%.2f brk=%.2f kmh=%.1f engDb=%.1f exhDb=%.1f bonnet=%d lv=%d open=%.1f "
               "int=%d(%.2f) zones=%d ai=%u rain=%.2f ts=%.2f sfx=%u\n",
               event_tag ? event_tag : "tick", now, p.model_name, p.vehicle_type, int(p.engine_on),
               int(p.stock_engine_muted), p.gear, p.raw_revs, p.raw_throttle, p.gas_pedal,
               p.brake_pedal, kmh, p.stock_engine_db, p.stock_exhaust_db,
               int(snap.listener.bonnet_cam), int(snap.listener.valid), p.cabin_openness,
               int(snap.world.interior_scene), snap.world.interior_fade,
               snap.world.active_audio_zone_boxes, snap.ai_count, snap.world.rain_wetness,
               snap.world.time_scale, snap.world.sfx_volume);
}

// Update AI pool entry for a non-player ground vehicle and return whether it is currently
// selected in the top-8 active spatial AI set.
// Scans the full pool for an existing (veh, handle) match before taking a free slot so
// expiring lower slots never duplicate active AI vehicles!
bool UpdateAiTracker(uint32_t veh, uint32_t vars_ptr, uint32_t clock_ms,
                     float stock_engine_db, float stock_exhaust_db, bool muted) {
  const uint32_t handle = VehicleHandle(veh);
  AiTrackerEntry* slot = nullptr;
  AiTrackerEntry* free_slot = nullptr;
  AiTrackerEntry* oldest = &g_state.ai_pool[0];

  for (size_t i = 0; i < kAiTrackerCapacity; ++i) {
    AiTrackerEntry& e = g_state.ai_pool[i];
    if (e.telem.valid && e.telem.vehicle_ptr == veh && e.telem.vehicle_handle == handle) {
      slot = &e;
      break;
    }
    if (!e.telem.valid && !free_slot) {
      free_slot = &e;
    }
    if (e.telem.valid && (!oldest->telem.valid || e.last_seen_ms < oldest->last_seen_ms)) {
      oldest = &e;
    }
  }
  if (!slot) {
    slot = free_slot ? free_slot : oldest;
    *slot = AiTrackerEntry{};
  }

  const bool was_active = slot->in_active_set;
  VehicleTelemetry v = ReadVehicle(veh, vars_ptr, false, clock_ms, muted, stock_engine_db, stock_exhaust_db);

  // Finite-difference AI velocity for 3D Doppler pass-bys.
  if (slot->has_prev_pos && clock_ms > slot->prev_pos_ms) {
    const float dt = float(clock_ms - slot->prev_pos_ms) * 0.001f;
    const float dx = v.pos.x - slot->prev_pos.x;
    const float dy = v.pos.y - slot->prev_pos.y;
    const float dz = v.pos.z - slot->prev_pos.z;
    if (dt > 0.001f && dt < 0.5f && (dx * dx + dy * dy + dz * dz) < 625.0f) {
      v.vel = {dx / dt, dy / dt, dz / dt};
    }
  }
  slot->prev_pos = v.pos;
  slot->prev_pos_ms = clock_ms;
  slot->has_prev_pos = true;
  slot->telem = v;
  slot->last_seen_ms = clock_ms;
  return was_active;
}

// Rank non-stale AI vehicles by distance & RPM, populate snap.ai[0..kMaxActiveAi-1],
// mark active set, and queue async NPC bank decodes.
void PopulateActiveAiVehicles(AudioSceneSnapshot& dst, uint32_t player_veh) {
  dst.ai_count = 0;
  if (!AiTrafficEnabled()) {
    for (auto& e : g_state.ai_pool) e.in_active_set = false;
    return;
  }

  const uint32_t now = dst.world.clock_ms;
  const Vec3 ref_pos = dst.listener.valid ? dst.listener.pos
                                          : (dst.player.valid ? dst.player.pos : Vec3{});

  struct Candidate {
    size_t pool_idx;
    float score;
  };
  Candidate cands[kAiTrackerCapacity];
  size_t cand_count = 0;

  for (size_t i = 0; i < kAiTrackerCapacity; ++i) {
    AiTrackerEntry& e = g_state.ai_pool[i];
    e.in_active_set = false;
    if (!e.telem.valid) continue;
    // Expire entries that haven't ticked in > 350 ms, jumped backwards on save reload, or became player's car.
    const bool clock_rewound = (now < e.last_seen_ms);
    const uint32_t age_ms = clock_rewound ? 0xFFFFFFFFu : (now - e.last_seen_ms);
    if (e.telem.vehicle_ptr == player_veh || !e.telem.engine_on || e.telem.bank_id < 0 ||
        age_ms > 350u) {
      if (e.telem.vehicle_ptr == player_veh || age_ms > 600u) {
        e = AiTrackerEntry{};
      }
      continue;
    }
    const float dx = e.telem.pos.x - ref_pos.x;
    const float dy = e.telem.pos.y - ref_pos.y;
    const float dz = e.telem.pos.z - ref_pos.z;
    const float dist_sq = dx * dx + dy * dy + dz * dz;
    if (dist_sq > 55.0f * 55.0f) continue;

    const float rpm = std::clamp(e.telem.raw_revs, 0.0f, 1.0f);
    const float score = (1.0f + 0.5f * rpm) / (1.0f + dist_sq / 120.0f);
    cands[cand_count++] = {i, score};
  }

  // Partial sort top kMaxActiveAi by highest priority score.
  const size_t take = std::min(cand_count, kMaxActiveAi);
  for (size_t k = 0; k < take; ++k) {
    size_t best = k;
    for (size_t j = k + 1; j < cand_count; ++j) {
      if (cands[j].score > cands[best].score) best = j;
    }
    if (best != k) std::swap(cands[k], cands[best]);
    AiTrackerEntry& chosen = g_state.ai_pool[cands[k].pool_idx];
    chosen.in_active_set = true;
    RequestNpcBankAsync(chosen.telem.bank_id);
    dst.ai[dst.ai_count++] = chosen.telem;
  }
}

void PublishPlayerSnapshot(const ::recomp::Ctx& c, uint32_t veh, uint32_t vars_ptr, bool muted,
                           float stock_engine_db, float stock_exhaust_db,
                           uint32_t audio_entity = 0) {
  const WorldAudioState world = ReadWorldState();
  const ListenerTelemetry listener = ReadListener(c, world.frame);

  const uint32_t prev_veh = g_state.last_player_veh;
  const uint32_t prev_shift_seq = g_state.player_shift_seq;
  const bool prev_muted = g_state.last_player_muted;
  const bool prev_engine_on = g_state.last_player_engine_on;
  const bool prev_bonnet = g_state.last_bonnet_cam;
  const bool prev_interior = g_state.last_interior;
  const int32_t prev_zones = g_state.last_zone_boxes;

  AudioSceneSnapshot& dst = g_state.bus.WriteSlot();
  dst = AudioSceneSnapshot{};
  dst.sequence = ++g_state.publish_seq;
  dst.world = world;
  dst.listener = listener;
  if (veh) {
    dst.player = ReadVehicle(veh, vars_ptr, true, world.clock_ms, muted, stock_engine_db, stock_exhaust_db);
    if (audio_entity) {
      const float lpf = SafeFinite(RdF32(audio_entity + kAudEntCabinLpfHz), 24000.0f);
      if (lpf >= 400.0f && lpf <= 24000.0f) dst.player.cabin_lpf_hz = lpf;
    }
  } else {
    g_state.last_player_veh = 0;
    g_state.last_player_handle = kNone;
    g_state.has_prev_pos = false;
  }
  PopulateActiveAiVehicles(dst, veh);

  const char* event_tag = nullptr;
  if (veh != prev_veh) {
    event_tag = veh ? "enter_veh" : "exit_veh";
  } else if (veh && dst.player.shift_seq != prev_shift_seq) {
    event_tag = "shift";
  } else if (veh && muted != prev_muted) {
    event_tag = muted ? "mute_on" : "mute_off";
  } else if (veh && dst.player.engine_on != prev_engine_on) {
    event_tag = dst.player.engine_on ? "engine_on" : "engine_off";
  } else if (listener.bonnet_cam != prev_bonnet) {
    event_tag = listener.bonnet_cam ? "bonnet_on" : "bonnet_off";
  } else if (world.interior_scene != prev_interior || world.active_audio_zone_boxes != prev_zones) {
    event_tag = "zone";
  }

  g_state.last_player_muted = veh ? muted : false;
  g_state.last_player_engine_on = veh ? dst.player.engine_on : false;
  g_state.last_bonnet_cam = listener.bonnet_cam;
  g_state.last_interior = world.interior_scene;
  g_state.last_zone_boxes = world.active_audio_zone_boxes;

  MaybeLogTelemetry(dst, event_tag);
  g_state.bus.Publish();
}

}  // namespace

bool Enabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO", false);
  return on;
}

bool MuteStockEngineEnabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO_MUTE_STOCK", false);
  return on;
}

bool TelemetryLogEnabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO_LOG", false);
  return on;
}

bool AiTrafficEnabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO_AI", true);
  return on;
}

bool TunnelReverbEnabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO_REVERB", true);
  return on;
}

bool Tier2SfxEnabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO_TIER2", true);
  return on;
}

bool Dat10SubmixEnabled() {
  static const bool on = OptionOn("GTAIV_GTAV_AUDIO_DAT10", true);
  return on;
}

void Init() {
  if (g_state.active.exchange(true, std::memory_order_acq_rel)) return;
  if (!Enabled()) {
    g_state.active.store(false, std::memory_order_release);
    return;
  }
  MixerBridgeInit();
  std::fprintf(stderr, "gtav_audio: initialized (tier 2: ai=%d reverb=%d sfx=%d dat10=%d mute_stock=%d log=%d)\n",
               int(AiTrafficEnabled()), int(TunnelReverbEnabled()), int(Tier2SfxEnabled()),
               int(Dat10SubmixEnabled()), int(MuteStockEngineEnabled()), int(TelemetryLogEnabled()));
}

void Shutdown() {
  if (!g_state.active.exchange(false, std::memory_order_acq_rel)) return;
  MixerBridgeShutdown();
  if (Enabled() && TelemetryLogEnabled()) {
    uint64_t seq = 0;
    {
      std::lock_guard<std::mutex> lk(g_state.producer_mu);
      seq = g_state.publish_seq;
    }
    std::fprintf(stderr, "gtav_audio: shutdown (published %llu snapshots)\n",
                 static_cast<unsigned long long>(seq));
  }
}

void StampBonnetCamFrame(uint32_t frame) {
  if (!g_state.active.load(std::memory_order_acquire)) return;
  g_state.bonnet_cam_frame.store(frame, std::memory_order_relaxed);
}

void OnPopulateVehicleVariables(const ::recomp::Ctx& c, uint32_t audio_entity, uint32_t vars_ptr) {
  if (!g_state.active.load(std::memory_order_acquire) || !audio_entity || !vars_ptr) return;

  const uint32_t veh = Rd32(audio_entity + kAudEntVehicle);
  if (!veh) return;

  const uint32_t ped = PlayerPed();
  const uint32_t player_veh = PlayerVehicle(ped);
  const bool is_player = (veh == player_veh) || (ped != 0u && Rd32(veh + kVehDriver) == ped);

  const uint32_t veh_type = Rd32(veh + kVehType);
  const int16_t model_idx = int16_t(Rd16(veh + kVehModelIndex));

  EnsureMixerAttached();

  const ModelCacheEntry& info = ResolveModelInfo(model_idx, veh_type);
  const float stock_engine_db = SafeFinite(RdF32(vars_ptr + kVarsEngineVolDb), 0.0f);
  const float stock_exhaust_db = SafeFinite(RdF32(vars_ptr + kVarsExhaustVolDb), 0.0f);

  std::lock_guard<std::mutex> guard(g_state.producer_mu);
  if (!g_state.active.load(std::memory_order_acquire)) return;

  int16_t active_bank_id = -1;
  bool mute = false;
  if (is_player) {
    if (info.bank_id >= 0) {
      RequestBankAsync(info.bank_id);
      if (IsBankReady(info.bank_id)) active_bank_id = info.bank_id;
    }
    mute = ShouldMuteStockEngine(true, MuteStockEngineEnabled(), true, veh_type, active_bank_id);
    if (mute) {
      // Mute ALL stock GTA IV engine/exhaust/idle-ramp/backfire-audio/turbo/trans variables:
      // +0x54/+0x58 = main loops (0082CAE0 [+0x828..+0x834]),
      // +0x18 = exhaust idle/ramp (0082CAE0 [+0x844]) & stock backfire sound (0082C720, keeps flames!),
      // +0x1C = engine idle/ramp (0082CAE0 [+0x840]) & stock turbo/BOV (0082DAB0),
      // +0x28 = stock induction/transmission whine (0082DAB0) & rattle (0082D7A0).
      WrF32(vars_ptr + kVarsEngineVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsExhaustVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsExhaustIdleVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsEngineIdleVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsInductTransVolDb, kMutedVolumeDb);
    }
    PublishPlayerSnapshot(c, veh, vars_ptr, mute, stock_engine_db, stock_exhaust_db, audio_entity);
  } else if (AiTrafficEnabled() && IsSupportedGroundVehicle(veh_type) && info.bank_id >= 0) {
    const uint32_t clock_ms = Rd32(kClockMs);
    const bool in_top_ai = UpdateAiTracker(veh, vars_ptr, clock_ms, stock_engine_db, stock_exhaust_db, false);
    if (in_top_ai && IsNpcBankReady(info.bank_id)) {
      mute = true;
      WrF32(vars_ptr + kVarsEngineVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsExhaustVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsExhaustIdleVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsEngineIdleVolDb, kMutedVolumeDb);
      WrF32(vars_ptr + kVarsInductTransVolDb, kMutedVolumeDb);
    }
    // When player is on foot, still publish top-8 AI traffic once per game frame so sidewalk pass-bys work!
    if (player_veh == 0u) {
      const uint32_t frame = Rd32(kFrameCounter);
      if (frame != g_state.last_onfoot_publish_frame) {
        g_state.last_onfoot_publish_frame = frame;
        PublishPlayerSnapshot(c, 0u, 0u, false, 0.0f, 0.0f);
      }
    }
  }
}

void OnUpdateVehicleAudio(const ::recomp::Ctx& c, uint32_t audio_entity) {
  if (!g_state.active.load(std::memory_order_acquire) || !audio_entity) return;
  EnsureMixerAttached();

  const uint32_t veh = Rd32(audio_entity + kAudEntVehicle);
  const uint32_t ped = PlayerPed();
  const uint32_t player_veh = PlayerVehicle(ped);

  std::lock_guard<std::mutex> guard(g_state.producer_mu);
  if (!g_state.active.load(std::memory_order_acquire)) return;

  // Case 1: player exited their previous vehicle — clear player slot cleanly.
  if (player_veh == 0u && g_state.last_player_veh != 0u) {
    PublishPlayerSnapshot(c, 0u, 0u, false, 0.0f, 0.0f);
    return;
  }

  // Case 2: player is in this vehicle with engine off (where 0x0082B540 may be skipped).
  if (veh != 0u && veh == player_veh) {
    const bool engine_on = (Rd32(veh + kVehFlags) & 0x08u) != 0u;
    if (!engine_on) {
      PublishPlayerSnapshot(c, veh, 0u, false, 0.0f, 0.0f);
    }
  }
}

bool TryInterceptDoorSound(uint32_t audio_entity, uint8_t kind, uint32_t door_bone, bool is_soft) {
  if (!g_state.active.load(std::memory_order_acquire) || !Tier2SfxEnabled() ||
      !audio_entity || !IsResidentBankReady() || !EnsureMixerAttached()) {
    return false;
  }
  const uint32_t veh = Rd32(audio_entity + kAudEntVehicle);
  if (!veh) return false;
  const uint32_t veh_type = Rd32(veh + kVehType);
  if (!IsSupportedGroundVehicle(veh_type)) return false;

  // Intercept player's car OR the car Niko is right next to while entering/exiting (< 5.5 m),
  // computing true distance attenuation and left/right pan so passenger & NPC doors sound 3D!
  const uint32_t ped = PlayerPed();
  const uint32_t player_veh = PlayerVehicle(ped);
  const bool is_player_car = (veh == player_veh) || (ped != 0u && Rd32(veh + kVehDriver) == ped);
  bool near_player = is_player_car;
  float dist = 0.0f;
  float pan = (door_bone == 0x22u || door_bone == 0x24u) ? 0.30f : -0.30f;
  if (ped != 0u) {
    const uint32_t pmat = Rd32(ped + kVehMatrix);
    const uint32_t vmat = Rd32(veh + kVehMatrix);
    if (pmat && vmat) {
      const float dx = RdF32(vmat + 0x30u) - RdF32(pmat + 0x30u);
      const float dy = RdF32(vmat + 0x34u) - RdF32(pmat + 0x34u);
      const float dz = RdF32(vmat + 0x38u) - RdF32(pmat + 0x38u);
      if (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dz)) {
        const float d2 = dx * dx + dy * dy + dz * dz;
        dist = std::sqrt(d2);
        if (!near_player) near_player = (d2 < 5.5f * 5.5f);
        if (!is_player_car && dist > 0.35f) {
          const float rx = RdF32(pmat + 0x00u);
          const float ry = RdF32(pmat + 0x04u);
          const float rz = RdF32(pmat + 0x08u);
          if (std::isfinite(rx) && std::isfinite(ry) && std::isfinite(rz)) {
            pan = std::clamp((dx * rx + dy * ry + dz * rz) / dist, -0.80f, 0.80f);
          }
        }
      }
    }
  }
  if (!near_player) return false;

  // Lock-free fast-path model cache lookup (zero contention with producer_mu!).
  const int16_t model_idx = int16_t(Rd16(veh + kVehModelIndex));
  const ModelCacheEntry& info = ResolveModelInfo(model_idx, veh_type);
  if (info.bank_id < 0) return false;
  const auto* prof = GetVehicleMap().GetProfile(info.bank_id);
  if (!prof) return false;

  // Route hood (0x27) & trunk/boot (0x28) to boot_open/boot_close; others to side door_open/door_close.
  const bool is_boot = (door_bone == 0x27u || door_bone == 0x28u);
  const bool is_open = (kind == 0u);
  if (is_open) {
    if (is_boot && prof->tier2_sfx.boot_open.empty() && prof->tier2_sfx.door_open.empty()) return false;
    if (!is_boot && prof->tier2_sfx.door_open.empty()) return false;
  } else {
    if (is_boot && prof->tier2_sfx.boot_close.empty() && prof->tier2_sfx.door_close.empty()) return false;
    if (!is_boot && prof->tier2_sfx.door_close.empty()) return false;
  }

  uint8_t packed_kind = is_boot ? (is_open ? 2u : 3u) : (is_open ? 0u : 1u);
  if (is_soft) packed_kind |= 0x80u;
  const uint8_t door_slot = static_cast<uint8_t>(door_bone % 6u);
  const float dist_atten = is_player_car ? 1.0f : std::clamp(1.0f / (1.0f + dist * 0.35f), 0.25f, 1.0f);
  PushDoorEvent(info.bank_id, packed_kind, is_boot ? 0.0f : pan, dist_atten, door_slot);
  return true;
}

bool TryInterceptJumpLandSound(uint32_t audio_entity) {
  if (!g_state.active.load(std::memory_order_acquire) || !Tier2SfxEnabled() ||
      !audio_entity || !IsResidentBankReady() || !EnsureMixerAttached()) {
    return false;
  }
  const uint32_t veh = Rd32(audio_entity + kAudEntVehicle);
  if (!veh) return false;
  const uint32_t ped = PlayerPed();
  const uint32_t player_veh = PlayerVehicle(ped);
  if (veh != player_veh) return false;
  return IsSupportedGroundVehicle(Rd32(veh + kVehType));
}

bool ShouldMuteStockDoors(uint32_t) { return false; }

const AudioSceneSnapshot& ConsumeSnapshot() { return g_state.bus.ReadLatest(); }

}  // namespace recomp::gen::gtav_audio
