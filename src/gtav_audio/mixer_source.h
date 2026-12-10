// Real-time x86recomp::audio::Source + async background .awc bank loader.
#pragma once

#include <cstdint>
#include <filesystem>

#include "vehicle_map.h"

namespace recomp::gen::gtav_audio {

// Initialize vehicle map + async .awc loader worker thread.
void MixerBridgeInit();

// Detach persistent voice from recomp::audio::GetMixer(), stop loader thread, free banks.
void MixerBridgeShutdown();

// Lazily attach persistent 5.1/stereo voice once DirectSound opens GetMixer() (rate > 0).
// Returns true once attached and ready to output audio.
bool EnsureMixerAttached();

// Resolve vehicle model + type to a mapped bank_id (>= 0) or -1.
int16_t ResolveMappedBankId(const char* model_name_upper, uint32_t vehicle_type);

// Queue async background decode of player or NPC bank_id (non-blocking, zero mutex on hot path once queued).
void RequestBankAsync(int16_t bank_id);
void RequestNpcBankAsync(int16_t bank_id);

// Wait-free check: true once player, NPC, or Tier 2 resident bank is decoded and ready.
bool IsBankReady(int16_t bank_id);
bool IsNpcBankReady(int16_t bank_id);
bool IsResidentBankReady();

// Lock-free door sound event queue (guest thread -> RT audio mixer thread) with 3D pan, distance & slot!
void PushDoorEvent(int16_t bank_id, uint8_t kind, float pan = -0.25f, float dist_atten = 1.0f,
                   uint8_t door_slot = 0);
bool PopDoorEvent(int16_t& bank_id, uint8_t& kind, float& pan, float& dist_atten,
                  uint8_t& door_slot);

// Direct access to loaded vehicle map (immutable after Init).
const ::gtav_audio::VehicleAudioMap& GetVehicleMap();

}  // namespace recomp::gen::gtav_audio
