// Expanded PGO-ranked native translations (shard 9, toggleable via GTAIV_NATIVE_EX2=0).
#pragma clang fp contract(off)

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

#include "native/00CF8440.inc"
#include "native/0079EBA0.inc"
#include "native/007B6030.inc"
#include "native/00788070.inc"
#include "native/004605E0.inc"
#include "native/0078B460.inc"
#include "native/00872D30.inc"
#include "native/0061C6C0.inc"
#include "native/007D33F0.inc"
#include "native/00628DE0.inc"
#include "native/00791230.inc"
#include "native/00AC8E00.inc"
#include "native/004E6120.inc"
#include "native/00417A90.inc"
#include "native/009071E0.inc"
#include "native/00A40A10.inc"
#include "native/00C497D0.inc"
#include "native/008840E0.inc"
#include "native/009BFB90.inc"
#include "native/00904920.inc"
#include "native/00798280.inc"
#include "native/00451D70.inc"
#include "native/00957B50.inc"
#include "native/00AEB090.inc"
#include "native/004231B0.inc"
#include "native/00C84FB0.inc"
#include "native/008840B0.inc"
#include "native/007A6AB0.inc"
#include "native/00642E00.inc"
#include "native/006B9CD0.inc"
#include "native/00900670.inc"
#include "native/00A0A4B0.inc"
#include "native/00874550.inc"
#include "native/00456DA0.inc"
#include "native/00793380.inc"
#include "native/00922C60.inc"
#include "native/00887EF0.inc"
#include "native/0078CE80.inc"
#include "native/007D1480.inc"
#include "native/00495DC0.inc"
#include "native/007B1760.inc"
#include "native/00BAE120.inc"
#include "native/009EEE60.inc"
#include "native/007D3DF0.inc"
#include "native/00860C00.inc"
#include "native/008A3460.inc"
#include "native/00465900.inc"
#include "native/00996C30.inc"
#include "native/0078A100.inc"
#include "native/00451300.inc"
#include "native/008F0110.inc"
#include "native/00924290.inc"
#include "native/0056E4E0.inc"
#include "native/0069CEB0.inc"
#include "native/006B30B0.inc"
#include "native/009566F0.inc"
#include "native/0062DAD0.inc"
#include "native/00937F10.inc"
#include "native/00790420.inc"
#include "native/0078DD10.inc"
#include "native/0094ECB0.inc"
#include "native/0045FC80.inc"
#include "native/0081BC90.inc"
#include "native/0045BD30.inc"
#include "native/00CFFCFB.inc"
#include "native/008B7A60.inc"
#include "native/0096CCF0.inc"
#include "native/006252D0.inc"
#include "native/00418260.inc"
#include "native/00ACA5D0.inc"
#include "native/005B6300.inc"
#include "native/0086EA30.inc"
#include "native/00690040.inc"
#include "native/00642DC0.inc"
#include "native/00C245A0.inc"
#include "native/004F1630.inc"
#include "native/009DE800.inc"
#include "native/00629950.inc"
#include "native/0050F210.inc"
#include "native/004A12F0.inc"
#include "native/008227F0.inc"
#include "native/00B6AC00.inc"
#include "native/00793AD0.inc"
#include "native/0051B380.inc"
#include "native/00CB2770.inc"
#include "native/00951310.inc"
#include "native/009F08A0.inc"
#include "native/005ABFE0.inc"
#include "native/0096ACF0.inc"
#include "native/0063EAB0.inc"
#include "native/00570630.inc"
#include "native/0089B350.inc"
#include "native/008F1240.inc"
#include "native/009F3780.inc"
#include "native/004B8750.inc"
#include "native/00991DC0.inc"
#include "native/009F0700.inc"
#include "native/0054A470.inc"
#include "native/0062C2D0.inc"
#include "native/00B06940.inc"
#include "native/008A5280.inc"
#include "native/009142B0.inc"
#include "native/004FB280.inc"
#include "native/00A3D640.inc"
#include "native/00B038A0.inc"
#include "native/0099B9C0.inc"
#include "native/0097BE40.inc"
#include "native/0096B6A0.inc"
#include "native/00C55D30.inc"
#include "native/006B6BB0.inc"
#include "native/00983A30.inc"
#include "native/007BAC60.inc"
#include "native/00907560.inc"
#include "native/008B9880.inc"
#include "native/00456E10.inc"
#include "native/00BAE1C0.inc"
#include "native/00C689C0.inc"
#include "native/00787260.inc"
#include "native/0067AA40.inc"
#include "native/004227C0.inc"
#include "native/00A426D0.inc"
#include "native/004F71D0.inc"
#include "native/0079A6E0.inc"
#include "native/0061D290.inc"
#include "native/00ABC000.inc"
#include "native/009051A0.inc"
#include "native/00815F80.inc"
#include "native/009BE4D0.inc"
#include "native/00660900.inc"
#include "native/00AB4A20.inc"
#include "native/0092F9B0.inc"
#include "native/00BE69F0.inc"
#include "native/0081B3E0.inc"
#include "native/00823E70.inc"
#include "native/00922B00.inc"
#include "native/00944610.inc"
#include "native/0093F9E0.inc"
#include "native/006B1AC0.inc"
#include "native/00934B80.inc"
#include "native/00ACACA0.inc"
#include "native/0079B760.inc"
#include "native/0093AA70.inc"
#include "native/008DAE70.inc"
#include "native/009AD380.inc"
#include "native/0045DA40.inc"
#include "native/00532070.inc"
#include "native/00642C30.inc"
#include "native/004F3B70.inc"
#include "native/004B2650.inc"
#include "native/0064BCB0.inc"
#include "native/007D2A50.inc"
#include "native/00904E10.inc"
#include "native/00C0B090.inc"
#include "native/009300F0.inc"
#include "native/00BC7750.inc"
#include "native/008B5330.inc"
#include "native/00594D50.inc"
#include "native/00934EE0.inc"
#include "native/00C02B10.inc"
#include "native/00CC37E0.inc"
#include "native/00790950.inc"
#include "native/0096AE20.inc"
#include "native/0066C370.inc"
#include "native/00D0374C.inc"
#include "native/00D02850.inc"
#include "native/00511F70.inc"
#include "native/00C57620.inc"
#include "native/007909E0.inc"
#include "native/0085D780.inc"
#include "native/0062E370.inc"
#include "native/00885AA0.inc"
#include "native/0082B250.inc"
#include "native/0063E200.inc"
#include "native/00BE97D0.inc"
#include "native/0045BBD0.inc"

NATIVE_EX2(00CF8440)
NATIVE_EX2(0079EBA0)
NATIVE_EX2(007B6030)
NATIVE_EX2(00788070)
NATIVE_EX2(004605E0)
NATIVE_EX2(0078B460)
NATIVE_EX2(00872D30)
NATIVE_EX2(0061C6C0)
NATIVE_EX2(007D33F0)
NATIVE_EX2(00628DE0)
NATIVE_EX2(00791230)
NATIVE_EX2(00AC8E00)
NATIVE_EX2(004E6120)
NATIVE_EX2(00417A90)
NATIVE_EX2(009071E0)
NATIVE_EX2(00A40A10)
NATIVE_EX2(00C497D0)
NATIVE_EX2(008840E0)
NATIVE_EX2(009BFB90)
NATIVE_EX2(00904920)
NATIVE_EX2(00798280)
NATIVE_EX2(00451D70)
NATIVE_EX2(00957B50)
NATIVE_EX2(00AEB090)
NATIVE_EX2(004231B0)
NATIVE_EX2(00C84FB0)
NATIVE_EX2(008840B0)
NATIVE_EX2(007A6AB0)
NATIVE_EX2(00642E00)
NATIVE_EX2(006B9CD0)
NATIVE_EX2(00900670)
NATIVE_EX2(00A0A4B0)
NATIVE_EX2(00874550)
NATIVE_EX2(00456DA0)
NATIVE_EX2(00793380)
NATIVE_EX2(00922C60)
NATIVE_EX2(00887EF0)
NATIVE_EX2(0078CE80)
NATIVE_EX2(007D1480)
NATIVE_EX2(00495DC0)
NATIVE_EX2(007B1760)
NATIVE_EX2(00BAE120)
NATIVE_EX2(009EEE60)
NATIVE_EX2(007D3DF0)
NATIVE_EX2(00860C00)
NATIVE_EX2(008A3460)
NATIVE_EX2(00465900)
NATIVE_EX2(00996C30)
NATIVE_EX2(0078A100)
NATIVE_EX2(00451300)
NATIVE_EX2(008F0110)
NATIVE_EX2(00924290)
NATIVE_EX2(0056E4E0)
NATIVE_EX2(0069CEB0)
NATIVE_EX2(006B30B0)
NATIVE_EX2(009566F0)
NATIVE_EX2(0062DAD0)
NATIVE_EX2(00937F10)
NATIVE_EX2(00790420)
NATIVE_EX2(0078DD10)
NATIVE_EX2(0094ECB0)
NATIVE_EX2(0045FC80)
NATIVE_EX2(0081BC90)
NATIVE_EX2(0045BD30)
NATIVE_EX2(00CFFCFB)
NATIVE_EX2(008B7A60)
NATIVE_EX2(0096CCF0)
NATIVE_EX2(006252D0)
NATIVE_EX2(00418260)
NATIVE_EX2(00ACA5D0)
NATIVE_EX2(005B6300)
NATIVE_EX2(0086EA30)
NATIVE_EX2(00690040)
NATIVE_EX2(00642DC0)
NATIVE_EX2(00C245A0)
NATIVE_EX2(004F1630)
NATIVE_EX2(009DE800)
NATIVE_EX2(00629950)
NATIVE_EX2(0050F210)
NATIVE_EX2(004A12F0)
NATIVE_EX2(008227F0)
NATIVE_EX2(00B6AC00)
NATIVE_EX2(00793AD0)
NATIVE_EX2(0051B380)
NATIVE_EX2(00CB2770)
NATIVE_EX2(00951310)
NATIVE_EX2(009F08A0)
NATIVE_EX2(005ABFE0)
NATIVE_EX2(0096ACF0)
NATIVE_EX2(0063EAB0)
NATIVE_EX2(00570630)
NATIVE_EX2(0089B350)
NATIVE_EX2(008F1240)
NATIVE_EX2(009F3780)
NATIVE_EX2(004B8750)
NATIVE_EX2(00991DC0)
NATIVE_EX2(009F0700)
NATIVE_EX2(0054A470)
NATIVE_EX2(0062C2D0)
NATIVE_EX2(00B06940)
NATIVE_EX2(008A5280)
NATIVE_EX2(009142B0)
NATIVE_EX2(004FB280)
NATIVE_EX2(00A3D640)
NATIVE_EX2(00B038A0)
NATIVE_EX2(0099B9C0)
NATIVE_EX2(0097BE40)
NATIVE_EX2(0096B6A0)
NATIVE_EX2(00C55D30)
NATIVE_EX2(006B6BB0)
NATIVE_EX2(00983A30)
NATIVE_EX2(007BAC60)
NATIVE_EX2(00907560)
NATIVE_EX2(008B9880)
NATIVE_EX2(00456E10)
NATIVE_EX2(00BAE1C0)
NATIVE_EX2(00C689C0)
NATIVE_EX2(00787260)
NATIVE_EX2(0067AA40)
NATIVE_EX2(004227C0)
NATIVE_EX2(00A426D0)
NATIVE_EX2(004F71D0)
NATIVE_EX2(0079A6E0)
NATIVE_EX2(0061D290)
NATIVE_EX2(00ABC000)
NATIVE_EX2(009051A0)
NATIVE_EX2(00815F80)
NATIVE_EX2(009BE4D0)
NATIVE_EX2(00660900)
NATIVE_EX2(00AB4A20)
NATIVE_EX2(0092F9B0)
NATIVE_EX2(00BE69F0)
NATIVE_EX2(0081B3E0)
NATIVE_EX2(00823E70)
NATIVE_EX2(00922B00)
NATIVE_EX2(00944610)
NATIVE_EX2(0093F9E0)
NATIVE_EX2(006B1AC0)
NATIVE_EX2(00934B80)
NATIVE_EX2(00ACACA0)
NATIVE_EX2(0079B760)
NATIVE_EX2(0093AA70)
NATIVE_EX2(008DAE70)
NATIVE_EX2(009AD380)
NATIVE_EX2(0045DA40)
NATIVE_EX2(00532070)
NATIVE_EX2(00642C30)
NATIVE_EX2(004F3B70)
NATIVE_EX2(004B2650)
NATIVE_EX2(0064BCB0)
NATIVE_EX2(007D2A50)
NATIVE_EX2(00904E10)
NATIVE_EX2(00C0B090)
NATIVE_EX2(009300F0)
NATIVE_EX2(00BC7750)
NATIVE_EX2(008B5330)
NATIVE_EX2(00594D50)
NATIVE_EX2(00934EE0)
NATIVE_EX2(00C02B10)
NATIVE_EX2(00CC37E0)
NATIVE_EX2(00790950)
NATIVE_EX2(0096AE20)
NATIVE_EX2(0066C370)
NATIVE_EX2(00D0374C)
NATIVE_EX2(00D02850)
NATIVE_EX2(00511F70)
NATIVE_EX2(00C57620)
NATIVE_EX2(007909E0)
NATIVE_EX2(0085D780)
NATIVE_EX2(0062E370)
NATIVE_EX2(00885AA0)
NATIVE_EX2(0082B250)
NATIVE_EX2(0063E200)
NATIVE_EX2(00BE97D0)
NATIVE_EX2(0045BBD0)

}  // namespace recomp::gen
