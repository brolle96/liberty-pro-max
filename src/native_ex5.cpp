// Expanded PGO-ranked native translations (shard 5, toggleable via GTAIV_NATIVE_EX2=0).
#pragma clang fp contract(off)

#include "gtav_audio/gtav_audio.h"
#include "native.h"

namespace recomp::gen {

namespace {
inline bool NativeEx2On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_NATIVE_EX2");
    return !e || *e != '0';
  }();
  return on;
}
}  // namespace

#define NATIVE_EX2(VA)                                                  \
  void f_##VA##_lifted(Ctx& c);                                         \
  void f_##VA(Ctx& c) {                                                 \
    if (NativeEx2On() && native::UseFast(c, 0x##VA, Native_##VA##_x87)) \
      Native_##VA(c);                                                   \
    else                                                                \
      f_##VA##_lifted(c);                                               \
  }

#include "native/00797E60.inc"
#include "native/0079C3D0.inc"
#include "native/007B3FD0.inc"
#include "native/0079DC00.inc"
#include "native/00790B80.inc"
#include "native/00959080.inc"
#include "native/0079EC30.inc"
#include "native/007AECE0.inc"
#include "native/00A3CB90.inc"
#include "native/00970610.inc"
#include "native/009600A0.inc"
#include "native/007ACD00.inc"
#include "native/00694760.inc"
#include "native/00907EC0.inc"
#include "native/007F3D10.inc"
#include "native/00791C00.inc"
#include "native/006B9AE0.inc"
#include "native/00452030.inc"
#include "native/0098B5D0.inc"
#include "native/00443600.inc"
#include "native/008B9470.inc"
#include "native/0063EF20.inc"
#include "native/00AB60A0.inc"
#include "native/00900B80.inc"
#include "native/00A3C9B0.inc"
#include "native/007D2E20.inc"
#include "native/0085E360.inc"
#include "native/006B6780.inc"
#include "native/007A9FF0.inc"
#include "native/008E2340.inc"
#include "native/00456DD0.inc"
#include "native/0063E300.inc"
#include "native/008DDAA0.inc"
#include "native/00A294D0.inc"
#include "native/00472D40.inc"
#include "native/007B8D60.inc"
#include "native/004E5A40.inc"
#include "native/00916640.inc"
#include "native/00956EB0.inc"
#include "native/004E5B00.inc"
#include "native/007AA640.inc"
#include "native/007A33D0.inc"
#include "native/008F0150.inc"
#include "native/008E2800.inc"
#include "native/00B6AFD0.inc"
#include "native/0043A490.inc"
#include "native/00642250.inc"
#include "native/00555D70.inc"
#include "native/004A3C20.inc"
#include "native/00793EF0.inc"
#include "native/007A2AD0.inc"
#include "native/0094A0E0.inc"
#include "native/004C4DC0.inc"
#include "native/0089FB90.inc"
#include "native/007B7000.inc"
#include "native/007962D0.inc"
#include "native/00A536D0.inc"
#include "native/00A69EC0.inc"
#include "native/006BAAC0.inc"
#include "native/00AC6330.inc"
#include "native/0067C4C0.inc"
#include "native/0069A0C0.inc"
#include "native/00B05120.inc"
#include "native/00BAE160.inc"
#include "native/005B6C90.inc"
#include "native/0090A750.inc"
#include "native/00A2D33D.inc"
#include "native/009F14C0.inc"
#include "native/00905600.inc"
#include "native/00C4E9B0.inc"
#include "native/00519110.inc"
#include "native/00759CD0.inc"
#include "native/006588D0.inc"
#include "native/0045CD20.inc"
#include "native/008FD7D0.inc"
#include "native/0081AE50.inc"
#include "native/00905BF0.inc"
#include "native/004AD0B0.inc"
#include "native/00C1FAF0.inc"
#include "native/00651D90.inc"
#include "native/006B9900.inc"
#include "native/00798510.inc"
#include "native/008DB950.inc"
#include "native/004AF970.inc"
#include "native/00B02BB0.inc"
#include "native/00CE5920.inc"
#include "native/00946220.inc"
#include "native/0050A6B0.inc"
#include "native/0058D2C0.inc"
#include "native/0090D270.inc"
#include "native/0099B370.inc"
#include "native/00640450.inc"
#include "native/00C55310.inc"
#include "native/009318D0.inc"
#include "native/007B3080.inc"
#include "native/007CD400.inc"
#include "native/008E0660.inc"
#include "native/0094FD10.inc"
#include "native/006B2120.inc"
#include "native/0093A6A0.inc"
#include "native/0079EDD0.inc"
#include "native/005AE000.inc"
#include "native/00625360.inc"
#include "native/00439B20.inc"
#include "native/006B4D90.inc"
#include "native/008E13B0.inc"
#include "native/0040AAE0.inc"
#include "native/00C4BAA0.inc"
#include "native/004758B0.inc"
#include "native/004F3F20.inc"
#include "native/00627800.inc"
#include "native/00425490.inc"
#include "native/00792540.inc"
#include "native/006B1E50.inc"
#include "native/00CB3BC0.inc"
#include "native/00595F70.inc"
#include "native/0063DDF0.inc"
#include "native/00796E40.inc"
#include "native/0095F5A0.inc"
#include "native/008E01A0.inc"
#include "native/008340E0.inc"
#include "native/00B6C180.inc"
#include "native/008C7CE0.inc"
#include "native/00BE88D0.inc"
#include "native/004F52F0.inc"
#include "native/0062E720.inc"
#include "native/00ACC080.inc"
#include "native/00418230.inc"
#include "native/00A0A3F0.inc"
#include "native/00C0BD80.inc"
#include "native/004678F0.inc"
#include "native/00C55F40.inc"
#include "native/008C1410.inc"
#include "native/0081A370.inc"
#include "native/00C00050.inc"
#include "native/00CE58B0.inc"
#include "native/00C5C6E0.inc"
#include "native/00B6D2A0.inc"
#include "native/00C83090.inc"
#include "native/008E6270.inc"
#include "native/00A2D820.inc"
#include "native/0099B530.inc"
#include "native/00444C10.inc"
#include "native/00AB2110.inc"
#include "native/008F0DB0.inc"
#include "native/009625A0.inc"
#include "native/00C54FD0.inc"
#include "native/009B2940.inc"
#include "native/0094DA60.inc"
#include "native/00A67450.inc"
#include "native/004A4420.inc"
#include "native/00CB2AB0.inc"
#include "native/00AC2660.inc"
#include "native/00CA3D60.inc"
#include "native/009489B0.inc"
#include "native/00BE8090.inc"
#include "native/00930BC0.inc"
#include "native/0062DE30.inc"
#include "native/009CBC30.inc"
#include "native/00AEE900.inc"
#include "native/00914B50.inc"
#include "native/00C80C90.inc"
#include "native/008FE2B0.inc"
#include "native/00530A50.inc"
#include "native/0045FE40.inc"
#include "native/0064CAD0.inc"
#include "native/004EAD00.inc"
#include "native/00C06F60.inc"
#include "native/0098B610.inc"
#include "native/0095FC20.inc"
#include "native/004033C0.inc"
#include "native/00814750.inc"
#include "native/006BC840.inc"
#include "native/00C4B8C0.inc"

NATIVE_EX2(00797E60)
NATIVE_EX2(0079C3D0)
NATIVE_EX2(007B3FD0)
NATIVE_EX2(0079DC00)
NATIVE_EX2(00790B80)
NATIVE_EX2(00959080)
NATIVE_EX2(0079EC30)
NATIVE_EX2(007AECE0)
NATIVE_EX2(00A3CB90)
NATIVE_EX2(00970610)
NATIVE_EX2(009600A0)
NATIVE_EX2(007ACD00)
NATIVE_EX2(00694760)
NATIVE_EX2(00907EC0)
NATIVE_EX2(007F3D10)
NATIVE_EX2(00791C00)
NATIVE_EX2(006B9AE0)
NATIVE_EX2(00452030)
NATIVE_EX2(0098B5D0)
NATIVE_EX2(00443600)
NATIVE_EX2(008B9470)
NATIVE_EX2(0063EF20)
NATIVE_EX2(00AB60A0)
NATIVE_EX2(00900B80)
NATIVE_EX2(00A3C9B0)
NATIVE_EX2(007D2E20)
NATIVE_EX2(0085E360)
NATIVE_EX2(006B6780)
NATIVE_EX2(007A9FF0)
NATIVE_EX2(008E2340)
NATIVE_EX2(00456DD0)
NATIVE_EX2(0063E300)
NATIVE_EX2(008DDAA0)
NATIVE_EX2(00A294D0)
NATIVE_EX2(00472D40)
NATIVE_EX2(007B8D60)
NATIVE_EX2(004E5A40)
NATIVE_EX2(00916640)
NATIVE_EX2(00956EB0)
NATIVE_EX2(004E5B00)
NATIVE_EX2(007AA640)
NATIVE_EX2(007A33D0)
NATIVE_EX2(008F0150)
NATIVE_EX2(008E2800)
NATIVE_EX2(00B6AFD0)
NATIVE_EX2(0043A490)
NATIVE_EX2(00642250)
NATIVE_EX2(00555D70)
NATIVE_EX2(004A3C20)
NATIVE_EX2(00793EF0)
NATIVE_EX2(007A2AD0)
NATIVE_EX2(0094A0E0)
NATIVE_EX2(004C4DC0)
NATIVE_EX2(0089FB90)
NATIVE_EX2(007B7000)
NATIVE_EX2(007962D0)
NATIVE_EX2(00A536D0)
NATIVE_EX2(00A69EC0)
NATIVE_EX2(006BAAC0)
NATIVE_EX2(00AC6330)
NATIVE_EX2(0067C4C0)
NATIVE_EX2(0069A0C0)
NATIVE_EX2(00B05120)
NATIVE_EX2(00BAE160)
NATIVE_EX2(005B6C90)
NATIVE_EX2(0090A750)
NATIVE_EX2(00A2D33D)
NATIVE_EX2(009F14C0)
NATIVE_EX2(00905600)
NATIVE_EX2(00C4E9B0)
NATIVE_EX2(00519110)
NATIVE_EX2(00759CD0)
NATIVE_EX2(006588D0)
NATIVE_EX2(0045CD20)
NATIVE_EX2(008FD7D0)
NATIVE_EX2(0081AE50)
NATIVE_EX2(00905BF0)
NATIVE_EX2(004AD0B0)
NATIVE_EX2(00C1FAF0)
NATIVE_EX2(00651D90)
NATIVE_EX2(006B9900)
NATIVE_EX2(00798510)
NATIVE_EX2(008DB950)
NATIVE_EX2(004AF970)
NATIVE_EX2(00B02BB0)
NATIVE_EX2(00CE5920)
NATIVE_EX2(00946220)
NATIVE_EX2(0050A6B0)
NATIVE_EX2(0058D2C0)
NATIVE_EX2(0090D270)
NATIVE_EX2(0099B370)
NATIVE_EX2(00640450)
NATIVE_EX2(00C55310)
NATIVE_EX2(009318D0)
NATIVE_EX2(007B3080)
NATIVE_EX2(007CD400)
NATIVE_EX2(008E0660)
NATIVE_EX2(0094FD10)
NATIVE_EX2(006B2120)
NATIVE_EX2(0093A6A0)
NATIVE_EX2(0079EDD0)
NATIVE_EX2(005AE000)
NATIVE_EX2(00625360)
NATIVE_EX2(00439B20)
NATIVE_EX2(006B4D90)
NATIVE_EX2(008E13B0)
NATIVE_EX2(0040AAE0)
NATIVE_EX2(00C4BAA0)
NATIVE_EX2(004758B0)
NATIVE_EX2(004F3F20)
NATIVE_EX2(00627800)
NATIVE_EX2(00425490)
NATIVE_EX2(00792540)
NATIVE_EX2(006B1E50)
NATIVE_EX2(00CB3BC0)
NATIVE_EX2(00595F70)
NATIVE_EX2(0063DDF0)
NATIVE_EX2(00796E40)
NATIVE_EX2(0095F5A0)
NATIVE_EX2(008E01A0)
void f_008340E0_lifted(Ctx& c);
void f_008340E0(Ctx& c) {
  // When Tier 2 GTA V door SFX is active for the player's car, skip GTA IV's stock
  // door open/slam routine (stdcall ret 0x4 -> esp += 8) so door slams never play twice!
  if (gtav_audio::ShouldMuteStockDoors(c.ecx)) {
    c.esp += 8u;
    return;
  }
  if (NativeEx2On() && native::UseFast(c, 0x008340E0, Native_008340E0_x87))
    Native_008340E0(c);
  else
    f_008340E0_lifted(c);
}
NATIVE_EX2(00B6C180)
NATIVE_EX2(008C7CE0)
NATIVE_EX2(00BE88D0)
NATIVE_EX2(004F52F0)
NATIVE_EX2(0062E720)
NATIVE_EX2(00ACC080)
NATIVE_EX2(00418230)
NATIVE_EX2(00A0A3F0)
NATIVE_EX2(00C0BD80)
NATIVE_EX2(004678F0)
NATIVE_EX2(00C55F40)
NATIVE_EX2(008C1410)
NATIVE_EX2(0081A370)
NATIVE_EX2(00C00050)
NATIVE_EX2(00CE58B0)
NATIVE_EX2(00C5C6E0)
NATIVE_EX2(00B6D2A0)
NATIVE_EX2(00C83090)
NATIVE_EX2(008E6270)
NATIVE_EX2(00A2D820)
NATIVE_EX2(0099B530)
NATIVE_EX2(00444C10)
NATIVE_EX2(00AB2110)
NATIVE_EX2(008F0DB0)
NATIVE_EX2(009625A0)
NATIVE_EX2(00C54FD0)
NATIVE_EX2(009B2940)
NATIVE_EX2(0094DA60)
NATIVE_EX2(00A67450)
NATIVE_EX2(004A4420)
NATIVE_EX2(00CB2AB0)
NATIVE_EX2(00AC2660)
NATIVE_EX2(00CA3D60)
NATIVE_EX2(009489B0)
NATIVE_EX2(00BE8090)
NATIVE_EX2(00930BC0)
NATIVE_EX2(0062DE30)
NATIVE_EX2(009CBC30)
NATIVE_EX2(00AEE900)
NATIVE_EX2(00914B50)
NATIVE_EX2(00C80C90)
NATIVE_EX2(008FE2B0)
NATIVE_EX2(00530A50)
NATIVE_EX2(0045FE40)
NATIVE_EX2(0064CAD0)
NATIVE_EX2(004EAD00)
NATIVE_EX2(00C06F60)
NATIVE_EX2(0098B610)
NATIVE_EX2(0095FC20)
NATIVE_EX2(004033C0)
NATIVE_EX2(00814750)
NATIVE_EX2(006BC840)
NATIVE_EX2(00C4B8C0)

}  // namespace recomp::gen
