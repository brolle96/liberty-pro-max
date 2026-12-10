// Lock-free telemetry data model and triple buffer for the GTA V audio sidecar.
// Pure C++20 header (no guest/runtime dependencies) so unit tests can include it directly.
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace gtav_audio {

constexpr float kMutedVolumeDb = -100.0f;

// GTA IV 1.0.8.0 CVehicle::m_nVehicleType (+0x1354)
enum class VehicleType : uint32_t {
  Car = 0,
  Bike = 1,
  Boat = 2,
  Train = 3,
  Heli = 4,
  Plane = 5,
};

struct Vec3 {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
};

struct VehicleTelemetry {
  uint32_t vehicle_ptr = 0;         // guest CVehicle* (0 when empty)
  uint32_t vehicle_handle = ~0u;    // CPool handle (slot << 8 | flags)
  int16_t model_index = -1;         // CEntity::m_nModelIndex (+0x2E)
  int16_t bank_id = -1;             // -1 = unmapped/stock, >= 0 = loaded bank
  uint32_t vehicle_type = 0;        // CVehicle::m_nVehicleType (+0x1354)
  char model_name[16] = {};         // uppercase CVehicleModelInfo::m_sGameName

  bool valid = false;
  bool is_player = false;
  bool stock_engine_muted = false;
  bool engine_on = false;           // m_nVehicleFlags (+0xF64) bit 3
  bool engine_starting = false;     // m_nVehicleFlags (+0xF64) bit 4
  bool handbrake_on = false;        // m_nVehicleFlags (+0xF64) bit 7
  bool siren_on = false;            // m_nVehicleFlags2 (+0xF68) bit 12
  bool horn_active = false;         // m_nHornCounter (+0x133C) > 0
  bool indicator_active = false;    // m_nVehicleFlags3 (+0xF6C) hazard/indicator active
  bool indicator_blink_on = false;  // 512 ms blink phase matching vehicles_misc.cpp

  uint8_t door_open_mask = 0;       // bit i = door i open (CVehicleDoor +0x13 != 0)
  uint8_t door_count = 0;           // CVehicle +0xFDC (clamped <= 8)
  uint8_t wheels_on_ground = 0;     // count of wheels with bNotInAir (+0x164 bit 1)
  uint8_t wheel_count = 0;          // CVehicle +0xFD4 (clamped <= 8)

  int32_t gear = 0;                 // 0 = Reverse, 1..N = Forward
  int32_t prev_gear = 0;
  uint32_t shift_seq = 0;           // increments on every gear transition

  float raw_revs = 0.0f;            // audVehicleVariables +0x08 / CVehicle +0x10E4
  float raw_throttle = 0.0f;        // audVehicleVariables +0x0C
  float gas_pedal = 0.0f;           // CVehicle +0x10C8
  float brake_pedal = 0.0f;         // CVehicle +0x10CC
  float drive_wheel_speed = 0.0f;   // audVehicleVariables +0x30
  float speed_ratio = 0.0f;         // audVehicleVariables +0x38
  float engine_health = 1000.0f;    // CVehicle +0x10FC
  float stock_engine_db = 0.0f;     // pre-mute audVehicleVariables +0x54
  float stock_exhaust_db = 0.0f;    // pre-mute audVehicleVariables +0x58
  float cabin_openness = 1.0f;      // 0 = closed cabin, 1 = open exterior/bike/convertible
  float cabin_lpf_hz = 0.0f;        // GTA IV audVehicleAudioEntity +0xAEC uint32 Hz (0 = unset, 24000 = open)
  float max_skid_intensity = 0.0f;  // max CVehicleWheel::m_fTrackIntensity (+0x130)
  float susp_compression = 0.0f;    // max wheel physics-step compression delta (CWheel +0x070 - +0x074)

  Vec3 pos = {};
  Vec3 forward = {0.0f, 1.0f, 0.0f};
  Vec3 up = {0.0f, 0.0f, 1.0f};
  Vec3 vel = {};
};

struct ListenerTelemetry {
  Vec3 pos = {};
  Vec3 forward = {0.0f, 1.0f, 0.0f};
  Vec3 right = {1.0f, 0.0f, 0.0f};
  Vec3 up = {0.0f, 0.0f, 1.0f};
  Vec3 vel = {};
  bool valid = false;
  bool bonnet_cam = false;          // exact 0x00A7CFC0 frame stamp
};

struct WorldAudioState {
  uint32_t clock_ms = 0;            // 0x010FCB6C
  uint32_t frame = 0;               // 0x010FCC30
  float time_step = 0.0f;           // 0x010FCB74
  float time_scale = 1.0f;          // 0x00F2E090 (clamped)
  float rain_wetness = 0.0f;        // 0x01311D90
  uint32_t sfx_volume = 10;         // 0x010FC11C (0..10; 0x010FC114 is Music/Radio)
  float sfx_gain = 1.0f;            // linear taper matching GTA IV 0x007BB12B (0.0..1.0)
  bool menu_active = false;         // 0x010FC63F
  bool loadscreen_shown = false;    // 0x018CB06C
  bool cutscene_active = false;     // 0x011515D0
  bool interior_scene = false;      // 0x01399789
  float interior_fade = 0.0f;       // 0x00F498E0
  float env_reverb_wet = 0.0f;      // audEnvironment (0x010F1EC0) +0x174C / +0x1754..+0x1760 real reverb!
  int32_t active_audio_zone_boxes = 0;  // 0x01359A90 (diagnostic only — includes open-air zones)

  bool ShouldMuteGlobal() const {
    return menu_active || loadscreen_shown || cutscene_active;
  }
};

struct AudioSceneSnapshot {
  static constexpr size_t kMaxAiVehicles = 10;

  uint64_t sequence = 0;
  WorldAudioState world = {};
  ListenerTelemetry listener = {};
  VehicleTelemetry player = {};
  std::array<VehicleTelemetry, kMaxAiVehicles> ai = {};
  uint32_t ai_count = 0;
};

// RAGE SFX slider (0..10) linear gain taper matching GTA IV 0x007BB12B (v * (1/11), normalized to 1.0 @ 10).
inline float ComputeSfxGain(uint32_t sfx_volume) {
  return float(std::min<uint32_t>(sfx_volume, 10u)) * 0.1f;
}

// Clamp CTimer::ms_fTimeScale so slow-motion pitches down cleanly without stalling.
inline float ClampTimeScale(float time_scale) {
  if (!std::isfinite(time_scale) || time_scale <= 0.0f) return 1.0f;
  return std::clamp(time_scale, 0.15f, 1.0f);
}

// Only ground vehicles (Cars = 0, Bikes = 1) are handled by the granular engine sidecar.
inline bool IsSupportedGroundVehicle(uint32_t vehicle_type) {
  return vehicle_type == static_cast<uint32_t>(VehicleType::Car) ||
         vehicle_type == static_cast<uint32_t>(VehicleType::Bike);
}

// Decide whether to silence stock GTA IV engine/exhaust loops for a given vehicle.
inline bool ShouldMuteStockEngine(bool enabled, bool mute_stock_diag, bool is_player,
                                  uint32_t vehicle_type, int16_t bank_id) {
  if (!enabled || !IsSupportedGroundVehicle(vehicle_type)) return false;
  if (bank_id >= 0) return true;
  return is_player && mute_stock_diag;
}

// Lock-free single-producer / single-consumer triple buffer.
// Consumer ReadLatest() is wait-free with zero locks and zero heap allocations.
template <typename T>
class TripleBuffer {
 public:
  TripleBuffer() = default;

  // Producer: mutable reference to the currently owned write buffer.
  T& WriteSlot() { return slots_[back_idx_]; }

  // Producer: publish the current write slot and acquire the previous middle slot.
  void Publish() {
    const uint8_t desired = static_cast<uint8_t>(back_idx_ | kNewBit);
    const uint8_t prev = shared_.exchange(desired, std::memory_order_acq_rel);
    back_idx_ = static_cast<uint8_t>(prev & kIdxMask);
  }

  // Consumer: atomically swap in the latest published slot if newer data arrived.
  const T& ReadLatest() {
    const uint8_t cur = shared_.load(std::memory_order_relaxed);
    if (cur & kNewBit) {
      const uint8_t prev = shared_.exchange(front_idx_, std::memory_order_acq_rel);
      front_idx_ = static_cast<uint8_t>(prev & kIdxMask);
    }
    return slots_[front_idx_];
  }

  // Consumer: inspect the currently held front slot without swapping.
  const T& Current() const { return slots_[front_idx_]; }

 private:
  static constexpr uint8_t kIdxMask = 0x03u;
  static constexpr uint8_t kNewBit = 0x04u;

  std::array<T, 3> slots_{};
  uint8_t back_idx_ = 0;
  uint8_t front_idx_ = 2;
  std::atomic<uint8_t> shared_{1};  // middle index = 1, dirty bit = 0
};

}  // namespace gtav_audio
