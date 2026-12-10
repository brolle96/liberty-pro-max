// Expanded PGO-ranked native translations (shard 7, toggleable via GTAIV_NATIVE_EX2=0).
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

#include "native/00B6BB40.inc"
#include "native/00637370.inc"
#include "native/005989F0.inc"
#include "native/00CF83B0.inc"
#include "native/00CF5C8D.inc"
#include "native/0062F2E0.inc"
#include "native/00CB1CB0.inc"
#include "native/00793B60.inc"
#include "native/007929D0.inc"
#include "native/00409860.inc"
#include "native/0082B540.inc"
#include "native/007B3DE0.inc"
#include "native/00907190.inc"
#include "native/00D060AF.inc"
#include "native/00466DC0.inc"
#include "native/006BB670.inc"
#include "native/007BA080.inc"
#include "native/00AEB070.inc"
#include "native/006B16A0.inc"
#include "native/006F7190.inc"
#include "native/007AEA10.inc"
#include "native/00797DF0.inc"
#include "native/0079E8A0.inc"
#include "native/007B01F0.inc"
#include "native/007AD690.inc"
#include "native/0040B610.inc"
#include "native/0056FD10.inc"
#include "native/009581F0.inc"
#include "native/00955700.inc"
#include "native/00CFFD9C.inc"
#include "native/004B05B0.inc"
#include "native/007FAFF0.inc"
#include "native/00ADD910.inc"
#include "native/008B21A0.inc"
#include "native/008C7590.inc"
#include "native/00796A40.inc"
#include "native/0068B300.inc"
#include "native/0050F840.inc"
#include "native/00445180.inc"
#include "native/006B9A80.inc"
#include "native/009583A0.inc"
#include "native/0079EDA0.inc"
#include "native/0096EA00.inc"
#include "native/0078A540.inc"
#include "native/00456D90.inc"
#include "native/0080B9B0.inc"
#include "native/00629520.inc"
#include "native/00CE5710.inc"
#include "native/00950B70.inc"
#include "native/006578C0.inc"
#include "native/00A3CD10.inc"
#include "native/00791190.inc"
#include "native/00B6D510.inc"
#include "native/005704E0.inc"
#include "native/00570370.inc"
#include "native/0099D1F0.inc"
#include "native/004E79C0.inc"
#include "native/00646150.inc"
#include "native/007A42D0.inc"
#include "native/00C5EDA0.inc"
#include "native/008A33A0.inc"
#include "native/004E3880.inc"
#include "native/00791380.inc"
#include "native/00967810.inc"
#include "native/004E0630.inc"
#include "native/0094F680.inc"
#include "native/00413F70.inc"
#include "native/00968CB0.inc"
#include "native/007908C0.inc"
#include "native/0082AEA0.inc"
#include "native/007AB3A0.inc"
#include "native/00A32F20.inc"
#include "native/0045BD70.inc"
#include "native/004F3DE0.inc"
#include "native/00958820.inc"
#include "native/00A9EB10.inc"
#include "native/009C53A0.inc"
#include "native/009066B0.inc"
#include "native/00821CD0.inc"
#include "native/005B4DB0.inc"
#include "native/008248E0.inc"
#include "native/008EFCD0.inc"
#include "native/00B94C10.inc"
#include "native/0079BC80.inc"
#include "native/00519D60.inc"
#include "native/00B9E890.inc"
#include "native/00A69250.inc"
#include "native/006404A0.inc"
#include "native/008DD2D0.inc"
#include "native/0093BBD0.inc"
#include "native/006B2D60.inc"
#include "native/00ACEC20.inc"
#include "native/0093CF60.inc"
#include "native/00962A80.inc"
#include "native/00A34450.inc"
#include "native/009BD630.inc"
#include "native/0086B9F0.inc"
#include "native/00BA5330.inc"
#include "native/00A3C370.inc"
#include "native/008112B0.inc"
#include "native/004E9FC0.inc"
#include "native/00791DD0.inc"
#include "native/00631E60.inc"
#include "native/00CF86E7.inc"
#include "native/00651E80.inc"
#include "native/00ACD5B0.inc"
#include "native/00790710.inc"
#include "native/00C6A560.inc"
#include "native/00BB4BF0.inc"
#include "native/0045D740.inc"
#include "native/006F71C0.inc"
#include "native/00A3D6E0.inc"
#include "native/00401210.inc"
#include "native/00D0BAE8.inc"
#include "native/00BA4FA0.inc"
#include "native/00BAE300.inc"
#include "native/006404B0.inc"
#include "native/009DEEB0.inc"
#include "native/0079CAB0.inc"
#include "native/0055C440.inc"
#include "native/006BA030.inc"
#include "native/00C64580.inc"
#include "native/00590210.inc"
#include "native/009E1170.inc"
#include "native/00906300.inc"
#include "native/004FAB40.inc"
#include "native/00648600.inc"
#include "native/00841410.inc"
#include "native/00ACC5E0.inc"
#include "native/00AC9920.inc"
#include "native/00C6D020.inc"
#include "native/0062E690.inc"
#include "native/00942960.inc"
#include "native/0061A810.inc"
#include "native/007B1470.inc"
#include "native/00815D00.inc"
#include "native/00A33C80.inc"
#include "native/008305B0.inc"
#include "native/0051B220.inc"
#include "native/00844DA0.inc"
#include "native/00BE99B0.inc"
#include "native/00BB11B0.inc"
#include "native/0058FFC0.inc"
#include "native/00411180.inc"
#include "native/00B4A710.inc"
#include "native/00464720.inc"
#include "native/00AD9F60.inc"
#include "native/007A7E30.inc"
#include "native/00BEAA60.inc"
#include "native/007FA620.inc"
#include "native/006595A0.inc"
#include "native/0050F790.inc"
#include "native/00413C00.inc"
#include "native/005DF760.inc"
#include "native/0092F880.inc"
#include "native/007AB030.inc"
#include "native/006B22F0.inc"
#include "native/00885D60.inc"
#include "native/00BD1A20.inc"
#include "native/0079B7E0.inc"
#include "native/00C809C0.inc"
#include "native/0096BA30.inc"
#include "native/00B94FE0.inc"
#include "native/00C2A900.inc"
#include "native/00A52180.inc"
#include "native/00596EA0.inc"
#include "native/0058E800.inc"
#include "native/00B6CFB0.inc"
#include "native/0091D720.inc"
#include "native/006B94B0.inc"
#include "native/008B2220.inc"
#include "native/00570520.inc"
#include "native/00475970.inc"

NATIVE_EX2(00B6BB40)
NATIVE_EX2(00637370)
NATIVE_EX2(005989F0)
NATIVE_EX2(00CF83B0)
NATIVE_EX2(00CF5C8D)
NATIVE_EX2(0062F2E0)
NATIVE_EX2(00CB1CB0)
NATIVE_EX2(00793B60)
NATIVE_EX2(007929D0)
NATIVE_EX2(00409860)
void f_0082B540_lifted(Ctx& c);
void f_0082B540(Ctx& c) {
  const uint32_t audio_entity = c.ecx;
  const uint32_t vars_ptr = native::Rd<uint32_t>(c.esp + 4u);
  if (NativeEx2On() && native::UseFast(c, 0x0082B540, Native_0082B540_x87))
    Native_0082B540(c);
  else
    f_0082B540_lifted(c);
  gtav_audio::OnPopulateVehicleVariables(c, audio_entity, vars_ptr);
}
NATIVE_EX2(007B3DE0)
NATIVE_EX2(00907190)
NATIVE_EX2(00D060AF)
NATIVE_EX2(00466DC0)
NATIVE_EX2(006BB670)
NATIVE_EX2(007BA080)
NATIVE_EX2(00AEB070)
NATIVE_EX2(006B16A0)
NATIVE_EX2(006F7190)
NATIVE_EX2(007AEA10)
NATIVE_EX2(00797DF0)
NATIVE_EX2(0079E8A0)
NATIVE_EX2(007B01F0)
NATIVE_EX2(007AD690)
NATIVE_EX2(0040B610)
NATIVE_EX2(0056FD10)
NATIVE_EX2(009581F0)
NATIVE_EX2(00955700)
NATIVE_EX2(00CFFD9C)
NATIVE_EX2(004B05B0)
NATIVE_EX2(007FAFF0)
NATIVE_EX2(00ADD910)
NATIVE_EX2(008B21A0)
NATIVE_EX2(008C7590)
NATIVE_EX2(00796A40)
NATIVE_EX2(0068B300)
NATIVE_EX2(0050F840)
NATIVE_EX2(00445180)
NATIVE_EX2(006B9A80)
NATIVE_EX2(009583A0)
NATIVE_EX2(0079EDA0)
NATIVE_EX2(0096EA00)
NATIVE_EX2(0078A540)
NATIVE_EX2(00456D90)
NATIVE_EX2(0080B9B0)
NATIVE_EX2(00629520)
NATIVE_EX2(00CE5710)
NATIVE_EX2(00950B70)
NATIVE_EX2(006578C0)
NATIVE_EX2(00A3CD10)
NATIVE_EX2(00791190)
NATIVE_EX2(00B6D510)
NATIVE_EX2(005704E0)
NATIVE_EX2(00570370)
NATIVE_EX2(0099D1F0)
NATIVE_EX2(004E79C0)
NATIVE_EX2(00646150)
NATIVE_EX2(007A42D0)
NATIVE_EX2(00C5EDA0)
NATIVE_EX2(008A33A0)
NATIVE_EX2(004E3880)
NATIVE_EX2(00791380)
NATIVE_EX2(00967810)
NATIVE_EX2(004E0630)
NATIVE_EX2(0094F680)
NATIVE_EX2(00413F70)
NATIVE_EX2(00968CB0)
NATIVE_EX2(007908C0)
NATIVE_EX2(0082AEA0)
NATIVE_EX2(007AB3A0)
NATIVE_EX2(00A32F20)
NATIVE_EX2(0045BD70)
NATIVE_EX2(004F3DE0)
NATIVE_EX2(00958820)
NATIVE_EX2(00A9EB10)
NATIVE_EX2(009C53A0)
NATIVE_EX2(009066B0)
NATIVE_EX2(00821CD0)
NATIVE_EX2(005B4DB0)
NATIVE_EX2(008248E0)
NATIVE_EX2(008EFCD0)
NATIVE_EX2(00B94C10)
NATIVE_EX2(0079BC80)
NATIVE_EX2(00519D60)
NATIVE_EX2(00B9E890)
NATIVE_EX2(00A69250)
NATIVE_EX2(006404A0)
NATIVE_EX2(008DD2D0)
NATIVE_EX2(0093BBD0)
NATIVE_EX2(006B2D60)
NATIVE_EX2(00ACEC20)
NATIVE_EX2(0093CF60)
NATIVE_EX2(00962A80)
NATIVE_EX2(00A34450)
NATIVE_EX2(009BD630)
NATIVE_EX2(0086B9F0)
NATIVE_EX2(00BA5330)
NATIVE_EX2(00A3C370)
NATIVE_EX2(008112B0)
NATIVE_EX2(004E9FC0)
NATIVE_EX2(00791DD0)
NATIVE_EX2(00631E60)
NATIVE_EX2(00CF86E7)
NATIVE_EX2(00651E80)
NATIVE_EX2(00ACD5B0)
NATIVE_EX2(00790710)
NATIVE_EX2(00C6A560)
NATIVE_EX2(00BB4BF0)
NATIVE_EX2(0045D740)
NATIVE_EX2(006F71C0)
NATIVE_EX2(00A3D6E0)
NATIVE_EX2(00401210)
NATIVE_EX2(00D0BAE8)
NATIVE_EX2(00BA4FA0)
NATIVE_EX2(00BAE300)
NATIVE_EX2(006404B0)
NATIVE_EX2(009DEEB0)
NATIVE_EX2(0079CAB0)
NATIVE_EX2(0055C440)
NATIVE_EX2(006BA030)
NATIVE_EX2(00C64580)
NATIVE_EX2(00590210)
NATIVE_EX2(009E1170)
NATIVE_EX2(00906300)
NATIVE_EX2(004FAB40)
NATIVE_EX2(00648600)
NATIVE_EX2(00841410)
NATIVE_EX2(00ACC5E0)
NATIVE_EX2(00AC9920)
NATIVE_EX2(00C6D020)
NATIVE_EX2(0062E690)
NATIVE_EX2(00942960)
NATIVE_EX2(0061A810)
NATIVE_EX2(007B1470)
NATIVE_EX2(00815D00)
NATIVE_EX2(00A33C80)
NATIVE_EX2(008305B0)
NATIVE_EX2(0051B220)
NATIVE_EX2(00844DA0)
NATIVE_EX2(00BE99B0)
NATIVE_EX2(00BB11B0)
NATIVE_EX2(0058FFC0)
NATIVE_EX2(00411180)
NATIVE_EX2(00B4A710)
NATIVE_EX2(00464720)
NATIVE_EX2(00AD9F60)
NATIVE_EX2(007A7E30)
NATIVE_EX2(00BEAA60)
NATIVE_EX2(007FA620)
NATIVE_EX2(006595A0)
NATIVE_EX2(0050F790)
NATIVE_EX2(00413C00)
NATIVE_EX2(005DF760)
NATIVE_EX2(0092F880)
NATIVE_EX2(007AB030)
NATIVE_EX2(006B22F0)
NATIVE_EX2(00885D60)
NATIVE_EX2(00BD1A20)
NATIVE_EX2(0079B7E0)
NATIVE_EX2(00C809C0)
NATIVE_EX2(0096BA30)
NATIVE_EX2(00B94FE0)
NATIVE_EX2(00C2A900)
NATIVE_EX2(00A52180)
NATIVE_EX2(00596EA0)
NATIVE_EX2(0058E800)
NATIVE_EX2(00B6CFB0)
NATIVE_EX2(0091D720)
NATIVE_EX2(006B94B0)
NATIVE_EX2(008B2220)
NATIVE_EX2(00570520)
NATIVE_EX2(00475970)

}  // namespace recomp::gen
