// Expanded PGO-ranked native translations (shard 4, toggleable via GTAIV_NATIVE_EX2=0).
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

// overridden in fast_hotloops.inc: #include "native/004746D0.inc"
#include "native/00793480.inc"
#include "native/0048F0B0.inc"
#include "native/00470F20.inc"
#include "native/00796310.inc"
#include "native/008AA210.inc"
#include "native/006BA750.inc"
#include "native/00D11297.inc"
#include "native/009713D0.inc"
#include "native/00CF8380.inc"
#include "native/007ACBF0.inc"
#include "native/00631EF0.inc"
#include "native/0078AFC0.inc"
#include "native/00D06045.inc"
#include "native/00D06099.inc"
#include "native/0078B670.inc"
#include "native/0094FF00.inc"
#include "native/00D0D0F5.inc"
#include "native/009856A0.inc"
#include "native/00D0CFFE.inc"
#include "native/00835030.inc"
#include "native/0094D500.inc"
#include "native/00641F50.inc"
#include "native/007884F0.inc"
#include "native/008BA260.inc"
#include "native/007ABE00.inc"
#include "native/008BF210.inc"
#include "native/0068FC60.inc"
#include "native/009A8450.inc"
#include "native/0096DEF0.inc"
#include "native/008B4E80.inc"
#include "native/007A64D0.inc"
#include "native/0093D400.inc"
#include "native/00902A70.inc"
#include "native/00B8C380.inc"
#include "native/00862CC0.inc"
#include "native/009792B0.inc"
#include "native/00A0A840.inc"
#include "native/009A8AE0.inc"
#include "native/007844A0.inc"
#include "native/006B9750.inc"
#include "native/0096ACA0.inc"
#include "native/004F1570.inc"
#include "native/0091FF00.inc"
#include "native/00B6C630.inc"
#include "native/007B2CC0.inc"
#include "native/004E56D0.inc"
#include "native/00625990.inc"
#include "native/00CE57C0.inc"
#include "native/008E4660.inc"
#include "native/00871F20.inc"
#include "native/00A29F50.inc"
#include "native/00904BA0.inc"
#include "native/008E2880.inc"
#include "native/004E1720.inc"
#include "native/00AF99E0.inc"
#include "native/00932970.inc"
#include "native/00A26DE0.inc"
#include "native/004ED330.inc"
#include "native/00419370.inc"
#include "native/007A88A0.inc"
#include "native/00BA6C40.inc"
#include "native/007CDD90.inc"
#include "native/0093D9D0.inc"
#include "native/00CF9467.inc"
#include "native/00D041FB.inc"
#include "native/009250B0.inc"
#include "native/004AF8A0.inc"
#include "native/0098D250.inc"
#include "native/00904B10.inc"
#include "native/0082EFF0.inc"
#include "native/00A0A2B0.inc"
#include "native/004F69C0.inc"
#include "native/00506F10.inc"
#include "native/00460AC0.inc"
#include "native/004FFA50.inc"
#include "native/004ECF50.inc"
#include "native/00791820.inc"
#include "native/006B97F0.inc"
#include "native/007B1120.inc"
#include "native/00844EE0.inc"
#include "native/004534F0.inc"
#include "native/007CEC20.inc"
#include "native/009381D0.inc"
#include "native/00CFFD52.inc"
#include "native/00B8C440.inc"
#include "native/005BA070.inc"
#include "native/00A4AB70.inc"
#include "native/00792F80.inc"
#include "native/0059AB10.inc"
#include "native/00BE8B40.inc"
#include "native/0078A6D0.inc"
#include "native/006BC6D0.inc"
#include "native/009D69F0.inc"
#include "native/005638D0.inc"
#include "native/00413100.inc"
#include "native/00B6C940.inc"
#include "native/0040D7E0.inc"
#include "native/0063D160.inc"
#include "native/00CFBABC.inc"
#include "native/00A2B6A0.inc"
#include "native/0078AAC0.inc"
#include "native/00C467F0.inc"
#include "native/007CD230.inc"
#include "native/00CF67F0.inc"
#include "native/009BD870.inc"
#include "native/00905080.inc"
#include "native/008F2990.inc"
#include "native/005947F0.inc"
#include "native/0091AA90.inc"
#include "native/004E2540.inc"
#include "native/00C4B9B0.inc"
#include "native/0045D170.inc"
#include "native/0081A220.inc"
#include "native/0094BBB0.inc"
#include "native/00543E10.inc"
#include "native/00954E80.inc"
#include "native/00818FB0.inc"
#include "native/00506E30.inc"
#include "native/00983970.inc"
#include "native/008FEE40.inc"
#include "native/00443B10.inc"
#include "native/00843A80.inc"
#include "native/009AC850.inc"
#include "native/005369A0.inc"
#include "native/00859370.inc"
#include "native/007AD4D0.inc"
#include "native/00AB1090.inc"
#include "native/00475CB0.inc"
#include "native/00B05500.inc"
#include "native/005A11C0.inc"
#include "native/004FC3C0.inc"
#include "native/0042BD10.inc"
#include "native/00CB2C80.inc"
#include "native/00B6B8D0.inc"
#include "native/006B9340.inc"
#include "native/00A3D690.inc"
#include "native/00CB2AF0.inc"
#include "native/006B9130.inc"
#include "native/00904FF0.inc"
#include "native/008F7590.inc"
#include "native/00B6DD10.inc"
#include "native/0086B5E0.inc"
#include "native/00C493D0.inc"
#include "native/00796B20.inc"
#include "native/00A6D4A0.inc"
#include "native/008EF550.inc"
#include "native/00A57760.inc"
#include "native/008F0F40.inc"
#include "native/00940030.inc"
#include "native/004C6230.inc"
#include "native/008B4560.inc"
#include "native/00C91A50.inc"
#include "native/005069D0.inc"
#include "native/0041AAD0.inc"
#include "native/008CB3C0.inc"
#include "native/007A2340.inc"
#include "native/00519FA0.inc"
#include "native/006B1DB0.inc"
#include "native/0084B180.inc"
#include "native/00AB5850.inc"
#include "native/004E5330.inc"
#include "native/008E0020.inc"
#include "native/00418250.inc"
#include "native/00A547E0.inc"
#include "native/004E0D70.inc"
#include "native/0089B630.inc"
#include "native/00AE6050.inc"
#include "native/006BAE40.inc"
#include "native/00421DA0.inc"
#include "native/00B6E0E0.inc"
#include "native/00962D30.inc"
#include "native/0099AC10.inc"

// overridden in fast_hotloops.inc: NATIVE_EX2(004746D0)
NATIVE_EX2(00793480)
NATIVE_EX2(0048F0B0)
NATIVE_EX2(00470F20)
NATIVE_EX2(00796310)
NATIVE_EX2(008AA210)
NATIVE_EX2(006BA750)
NATIVE_EX2(00D11297)
NATIVE_EX2(009713D0)
NATIVE_EX2(00CF8380)
NATIVE_EX2(007ACBF0)
NATIVE_EX2(00631EF0)
NATIVE_EX2(0078AFC0)
NATIVE_EX2(00D06045)
NATIVE_EX2(00D06099)
NATIVE_EX2(0078B670)
NATIVE_EX2(0094FF00)
NATIVE_EX2(00D0D0F5)
NATIVE_EX2(009856A0)
NATIVE_EX2(00D0CFFE)
void f_00835030_lifted(Ctx& c);
void f_00835030(Ctx& c) {
  const uint32_t audio_entity = c.ecx;
  if (NativeEx2On() && native::UseFast(c, 0x00835030, Native_00835030_x87))
    Native_00835030(c);
  else
    f_00835030_lifted(c);
  gtav_audio::OnUpdateVehicleAudio(c, audio_entity);
}
NATIVE_EX2(0094D500)
NATIVE_EX2(00641F50)
NATIVE_EX2(007884F0)
NATIVE_EX2(008BA260)
NATIVE_EX2(007ABE00)
NATIVE_EX2(008BF210)
NATIVE_EX2(0068FC60)
NATIVE_EX2(009A8450)
NATIVE_EX2(0096DEF0)
NATIVE_EX2(008B4E80)
NATIVE_EX2(007A64D0)
NATIVE_EX2(0093D400)
NATIVE_EX2(00902A70)
NATIVE_EX2(00B8C380)
NATIVE_EX2(00862CC0)
NATIVE_EX2(009792B0)
NATIVE_EX2(00A0A840)
NATIVE_EX2(009A8AE0)
NATIVE_EX2(007844A0)
NATIVE_EX2(006B9750)
NATIVE_EX2(0096ACA0)
NATIVE_EX2(004F1570)
NATIVE_EX2(0091FF00)
NATIVE_EX2(00B6C630)
NATIVE_EX2(007B2CC0)
NATIVE_EX2(004E56D0)
NATIVE_EX2(00625990)
NATIVE_EX2(00CE57C0)
NATIVE_EX2(008E4660)
NATIVE_EX2(00871F20)
NATIVE_EX2(00A29F50)
NATIVE_EX2(00904BA0)
NATIVE_EX2(008E2880)
NATIVE_EX2(004E1720)
NATIVE_EX2(00AF99E0)
NATIVE_EX2(00932970)
NATIVE_EX2(00A26DE0)
NATIVE_EX2(004ED330)
NATIVE_EX2(00419370)
NATIVE_EX2(007A88A0)
NATIVE_EX2(00BA6C40)
NATIVE_EX2(007CDD90)
NATIVE_EX2(0093D9D0)
NATIVE_EX2(00CF9467)
NATIVE_EX2(00D041FB)
NATIVE_EX2(009250B0)
NATIVE_EX2(004AF8A0)
NATIVE_EX2(0098D250)
NATIVE_EX2(00904B10)
NATIVE_EX2(0082EFF0)
NATIVE_EX2(00A0A2B0)
NATIVE_EX2(004F69C0)
NATIVE_EX2(00506F10)
NATIVE_EX2(00460AC0)
NATIVE_EX2(004FFA50)
NATIVE_EX2(004ECF50)
NATIVE_EX2(00791820)
NATIVE_EX2(006B97F0)
NATIVE_EX2(007B1120)
NATIVE_EX2(00844EE0)
NATIVE_EX2(004534F0)
NATIVE_EX2(007CEC20)
NATIVE_EX2(009381D0)
NATIVE_EX2(00CFFD52)
NATIVE_EX2(00B8C440)
NATIVE_EX2(005BA070)
NATIVE_EX2(00A4AB70)
NATIVE_EX2(00792F80)
NATIVE_EX2(0059AB10)
NATIVE_EX2(00BE8B40)
NATIVE_EX2(0078A6D0)
NATIVE_EX2(006BC6D0)
NATIVE_EX2(009D69F0)
NATIVE_EX2(005638D0)
NATIVE_EX2(00413100)
NATIVE_EX2(00B6C940)
NATIVE_EX2(0040D7E0)
NATIVE_EX2(0063D160)
NATIVE_EX2(00CFBABC)
NATIVE_EX2(00A2B6A0)
NATIVE_EX2(0078AAC0)
NATIVE_EX2(00C467F0)
NATIVE_EX2(007CD230)
NATIVE_EX2(00CF67F0)
NATIVE_EX2(009BD870)
NATIVE_EX2(00905080)
NATIVE_EX2(008F2990)
NATIVE_EX2(005947F0)
NATIVE_EX2(0091AA90)
NATIVE_EX2(004E2540)
NATIVE_EX2(00C4B9B0)
NATIVE_EX2(0045D170)
NATIVE_EX2(0081A220)
NATIVE_EX2(0094BBB0)
NATIVE_EX2(00543E10)
NATIVE_EX2(00954E80)
NATIVE_EX2(00818FB0)
NATIVE_EX2(00506E30)
NATIVE_EX2(00983970)
NATIVE_EX2(008FEE40)
NATIVE_EX2(00443B10)
NATIVE_EX2(00843A80)
NATIVE_EX2(009AC850)
NATIVE_EX2(005369A0)
NATIVE_EX2(00859370)
NATIVE_EX2(007AD4D0)
NATIVE_EX2(00AB1090)
NATIVE_EX2(00475CB0)
NATIVE_EX2(00B05500)
NATIVE_EX2(005A11C0)
NATIVE_EX2(004FC3C0)
NATIVE_EX2(0042BD10)
NATIVE_EX2(00CB2C80)
NATIVE_EX2(00B6B8D0)
NATIVE_EX2(006B9340)
NATIVE_EX2(00A3D690)
NATIVE_EX2(00CB2AF0)
NATIVE_EX2(006B9130)
NATIVE_EX2(00904FF0)
NATIVE_EX2(008F7590)
NATIVE_EX2(00B6DD10)
NATIVE_EX2(0086B5E0)
NATIVE_EX2(00C493D0)
NATIVE_EX2(00796B20)
NATIVE_EX2(00A6D4A0)
NATIVE_EX2(008EF550)
NATIVE_EX2(00A57760)
NATIVE_EX2(008F0F40)
NATIVE_EX2(00940030)
NATIVE_EX2(004C6230)
NATIVE_EX2(008B4560)
NATIVE_EX2(00C91A50)
NATIVE_EX2(005069D0)
NATIVE_EX2(0041AAD0)
NATIVE_EX2(008CB3C0)
NATIVE_EX2(007A2340)
NATIVE_EX2(00519FA0)
NATIVE_EX2(006B1DB0)
NATIVE_EX2(0084B180)
NATIVE_EX2(00AB5850)
NATIVE_EX2(004E5330)
NATIVE_EX2(008E0020)
NATIVE_EX2(00418250)
NATIVE_EX2(00A547E0)
NATIVE_EX2(004E0D70)
NATIVE_EX2(0089B630)
NATIVE_EX2(00AE6050)
NATIVE_EX2(006BAE40)
NATIVE_EX2(00421DA0)
NATIVE_EX2(00B6E0E0)
NATIVE_EX2(00962D30)
NATIVE_EX2(0099AC10)

}  // namespace recomp::gen
