// Phase B: 100% Native Apple Silicon ARM64 Vehicle Audio Cluster (27 functions).
// Toggleable via GTAIV_NATIVE_AUDIO=0 (falls back to lifted originals).
// Includes clean C++ door audio gates on 0x008302A0 (open) & 0x008303A0 (close/slam).
#pragma clang fp contract(off)

#include "gtav_audio/gtav_audio.h"
#include "native.h"

namespace recomp::gen {

namespace {
inline bool NativeAudioOn() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_NATIVE_AUDIO");
    return !e || *e != '0';
  }();
  return on;
}
}  // namespace

#define NATIVE_AUDIO(VA)                                                  \
  void f_##VA##_lifted(Ctx& c);                                           \
  void f_##VA(Ctx& c) {                                                   \
    if (NativeAudioOn() && native::UseFast(c, 0x##VA, Native_##VA##_x87)) \
      Native_##VA(c);                                                     \
    else                                                                  \
      f_##VA##_lifted(c);                                                 \
  }

#include "native/00834290.inc"
#include "native/0082CAE0.inc"
#include "native/0082D7A0.inc"
#include "native/0082D9C0.inc"
#include "native/0082C720.inc"
#include "native/0082DAB0.inc"
#include "native/00828220.inc"
#include "native/0082B100.inc"
#include "native/00830BA0.inc"
#include "native/00827920.inc"
#include "native/00823C80.inc"
#include "native/008105F0.inc"
#include "native/0079B810.inc"
#include "native/0079B9B0.inc"
#include "native/00821590.inc"
#include "native/00829310.inc"
#include "native/0082FF10.inc"
#include "native/00824530.inc"
#include "native/008345C0.inc"
#include "native/008263F0.inc"
#include "native/008289C0.inc"
#include "native/00829B10.inc"
#include "native/008310F0.inc"
#include "native/009B1F90.inc"
#include "native/008302A0.inc"
#include "native/008303A0.inc"
#include "native/00830560.inc"

// Core native ARM64 audio functions
NATIVE_AUDIO(00834290)
NATIVE_AUDIO(0082CAE0)
NATIVE_AUDIO(0082D7A0)
NATIVE_AUDIO(0082D9C0)
NATIVE_AUDIO(0082C720)
NATIVE_AUDIO(0082DAB0)
NATIVE_AUDIO(00828220)
NATIVE_AUDIO(0082B100)
NATIVE_AUDIO(00830BA0)
NATIVE_AUDIO(00827920)
NATIVE_AUDIO(00823C80)
NATIVE_AUDIO(008105F0)
NATIVE_AUDIO(0079B810)
NATIVE_AUDIO(0079B9B0)
NATIVE_AUDIO(00821590)
NATIVE_AUDIO(00829310)
NATIVE_AUDIO(0082FF10)
NATIVE_AUDIO(00824530)
NATIVE_AUDIO(008345C0)
NATIVE_AUDIO(008263F0)
NATIVE_AUDIO(008289C0)
NATIVE_AUDIO(008310F0)
NATIVE_AUDIO(009B1F90)
NATIVE_AUDIO(00830560)  // 99% max-open hinge stop (leave native; not a door slam)

// Clean C++ gate for GTA IV jump landing (0x00829B10, ret 0x4 -> esp += 8) so stock GTA IV
// landing thumps never double-play with GTA V 4-layer jump_land!
void f_00829B10_lifted(Ctx& c);
void f_00829B10(Ctx& c) {
  if (gtav_audio::TryInterceptJumpLandSound(c.ecx)) {
    c.esp += 8u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x00829B10, Native_00829B10_x87))
    Native_00829B10(c);
  else
    f_00829B10_lifted(c);
}

// Clean C++ gates for GTA IV door open (0x008302A0) and door close/slam (0x008303A0),
// intercepting 0x008340E0, 0x00A69EC0 physics, and gen_185.cpp ped enter/exit animations
// with door_bone (0x27 hood / 0x28 boot) and is_soft routing — zero double door slams!
void f_008302A0_lifted(Ctx& c);
void f_008302A0(Ctx& c) {  // Door Open (thiscall: door_bone; ret 0x4 -> esp += 8)
  const uint32_t door_bone = native::Rd<uint32_t>(c.esp + 4u);
  if (gtav_audio::TryInterceptDoorSound(c.ecx, 0, door_bone, false)) {
    c.esp += 8u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x008302A0, Native_008302A0_x87))
    Native_008302A0(c);
  else
    f_008302A0_lifted(c);
}

void f_008303A0_lifted(Ctx& c);
void f_008303A0(Ctx& c) {  // Door Close / Slam (thiscall: door_bone, is_soft; ret 0x8 -> esp += 12)
  const uint32_t door_bone = native::Rd<uint32_t>(c.esp + 4u);
  const bool is_soft = native::Rd<uint8_t>(c.esp + 8u) != 0u;
  if (gtav_audio::TryInterceptDoorSound(c.ecx, 1, door_bone, is_soft)) {
    c.esp += 12u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x008303A0, Native_008303A0_x87))
    Native_008303A0(c);
  else
    f_008303A0_lifted(c);
}

}  // namespace recomp::gen
