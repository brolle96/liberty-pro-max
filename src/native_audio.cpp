// Phase B: 100% Native Apple Silicon ARM64 Vehicle Audio Cluster (27 functions).
// Toggleable via GTAIV_NATIVE_AUDIO=0 (falls back to lifted originals).
// Includes clean C++ subsystem gates for GTA V door audio (0x008302A0/0x008303A0/0x00830560)
// and stock turbo/induction whine (0x0082C720).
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
NATIVE_AUDIO(00829B10)
NATIVE_AUDIO(008310F0)
NATIVE_AUDIO(009B1F90)

// Clean C++ gate: skip GTA IV stock turbo/induction whine when hijacked by GTA V audio (ret 0x4).
void f_0082C720_lifted(Ctx& c);
void f_0082C720(Ctx& c) {
  if (gtav_audio::ShouldMuteStockTurbo(c.ecx)) {
    c.esp += 8u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x0082C720, Native_0082C720_x87))
    Native_0082C720(c);
  else
    f_0082C720_lifted(c);
}

// Clean C++ gates for ALL THREE GTA IV door sound leaf functions (intercepts 0x008340E0,
// 0x00A69EC0 physics, and gen_185.cpp ped enter/exit animations — zero double door slams!).
void f_008302A0_lifted(Ctx& c);
void f_008302A0(Ctx& c) {  // Door Open (ret 0x4 -> esp += 8)
  if (gtav_audio::TryInterceptDoorSound(c.ecx, 0)) {
    c.esp += 8u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x008302A0, Native_008302A0_x87))
    Native_008302A0(c);
  else
    f_008302A0_lifted(c);
}

void f_008303A0_lifted(Ctx& c);
void f_008303A0(Ctx& c) {  // Door Close / Creak (ret 0x8 -> esp += 12)
  if (gtav_audio::TryInterceptDoorSound(c.ecx, 1)) {
    c.esp += 12u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x008303A0, Native_008303A0_x87))
    Native_008303A0(c);
  else
    f_008303A0_lifted(c);
}

void f_00830560_lifted(Ctx& c);
void f_00830560(Ctx& c) {  // Door Slam (ret 0x4 -> esp += 8)
  if (gtav_audio::TryInterceptDoorSound(c.ecx, 2)) {
    c.esp += 8u;
    return;
  }
  if (NativeAudioOn() && native::UseFast(c, 0x00830560, Native_00830560_x87))
    Native_00830560(c);
  else
    f_00830560_lifted(c);
}

}  // namespace recomp::gen
