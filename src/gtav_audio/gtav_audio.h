// Public entry points for the GTA V granular vehicle audio sidecar.
#pragma once

#include <cstdint>

#include "telemetry_bus.h"

namespace recomp {
struct Ctx;
}

namespace recomp::gen::gtav_audio {

// Called once at process startup (src/main.cpp) and before exit.
void Init();
void Shutdown();

// Runtime switches (env vars / Launcher Extras).
bool Enabled();
bool MuteStockEngineEnabled();
bool TelemetryLogEnabled();
bool AiTrafficEnabled();
bool TunnelReverbEnabled();
bool Tier2SfxEnabled();
bool Dat10SubmixEnabled();

// Exact bonnet / bumper camera detection stamped from CamFollowVehicle_SprungMounting (0x00A7CFC0).
void StampBonnetCamFrame(uint32_t frame);

// Invoked immediately after PopulateVehicleVariables (0x0082B540) returns.
// Captures telemetry and applies selective stock engine/exhaust muting when active.
void OnPopulateVehicleVariables(const ::recomp::Ctx& c, uint32_t audio_entity, uint32_t vars_ptr);

// Invoked immediately after audCarAudioEntity::UpdateVehicleSpecific (0x00835030) returns.
// Tracks player exit / engine-off states when 0x0082B540 is skipped.
void OnUpdateVehicleAudio(const ::recomp::Ctx& c, uint32_t audio_entity);

// Phase B native audio cluster hooks (src/native_audio.cpp):
// - kind: 0 = door open (0x008302A0), 1 = door close (0x008303A0), 2 = door slam (0x00830560)
//   Returns true if GTA V resident/vehicles.awc handled the door sound (skip GTA IV stock).
bool TryInterceptDoorSound(uint32_t audio_entity, uint8_t kind);

// Returns true when GTA V turbo/induction is actively replacing stock 0x0082C720 for this vehicle.
bool ShouldMuteStockTurbo(uint32_t audio_entity);

// Legacy hook compatibility (0x008340E0 now stays active for door physics timestamps while
// 0x008302A0/0x008303A0/0x00830560 intercept every door sound cleanly).
bool ShouldMuteStockDoors(uint32_t audio_entity);

// Consumer entry point for the real-time audio mixer thread (wait-free).
const ::gtav_audio::AudioSceneSnapshot& ConsumeSnapshot();

}  // namespace recomp::gen::gtav_audio
