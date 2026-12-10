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

// Exact bonnet / bumper camera detection stamped from CamFollowVehicle_SprungMounting (0x00A7CFC0).
void StampBonnetCamFrame(uint32_t frame);

// Invoked immediately after PopulateVehicleVariables (0x0082B540) returns.
// Captures telemetry and applies selective stock engine/exhaust muting when active.
void OnPopulateVehicleVariables(const ::recomp::Ctx& c, uint32_t audio_entity, uint32_t vars_ptr);

// Invoked immediately after audCarAudioEntity::UpdateVehicleSpecific (0x00835030) returns.
// Tracks player exit / engine-off states when 0x0082B540 is skipped.
void OnUpdateVehicleAudio(const ::recomp::Ctx& c, uint32_t audio_entity);

// Returns true when Tier 2 GTA V door SFX is actively replacing stock GTA IV door audio
// for this audio_entity (wrapped around 0x008340E0 in src/native_ex5.cpp).
bool ShouldMuteStockDoors(uint32_t audio_entity);

// Consumer entry point for the real-time audio mixer thread (wait-free).
const ::gtav_audio::AudioSceneSnapshot& ConsumeSnapshot();

}  // namespace recomp::gen::gtav_audio
