// Expanded PGO-ranked native translations (shard 8, toggleable via GTAIV_NATIVE_EX2=0).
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

#include "native/00798430.inc"
#include "native/008DB3C0.inc"
#include "native/00474200.inc"
#include "native/00799870.inc"
#include "native/00D11EAB.inc"
#include "native/00856760.inc"
#include "native/008566F0.inc"
#include "native/004727F0.inc"
#include "native/00787D70.inc"
#include "native/006BA430.inc"
#include "native/008BD280.inc"
#include "native/00511F00.inc"
#include "native/0078F500.inc"
#include "native/004E17A0.inc"
#include "native/00789CF0.inc"
#include "native/004602B0.inc"
#include "native/007B1920.inc"
#include "native/0078B540.inc"
#include "native/00814C20.inc"
#include "native/0078B080.inc"
#include "native/007CFEB0.inc"
#include "native/00844B80.inc"
#include "native/007D2C90.inc"
#include "native/00D0E0AE.inc"
#include "native/00C16950.inc"
#include "native/00A34020.inc"
#include "native/0082DF60.inc"
#include "native/0044D370.inc"
#include "native/00512180.inc"
#include "native/0061AC90.inc"
#include "native/007B57A0.inc"
#include "native/009F8B70.inc"
#include "native/0094C300.inc"
#include "native/009A4650.inc"
#include "native/00543380.inc"
#include "native/008574A0.inc"
#include "native/00D013F2.inc"
#include "native/00919BD0.inc"
#include "native/00405360.inc"
#include "native/00AB4680.inc"
#include "native/007BBC60.inc"
#include "native/00918E30.inc"
#include "native/00403650.inc"
#include "native/007ABCE0.inc"
#include "native/00456D60.inc"
#include "native/006BA130.inc"
#include "native/009BCC00.inc"
#include "native/00A33740.inc"
#include "native/008DDC50.inc"
#include "native/0078A2F0.inc"
#include "native/004144B0.inc"
#include "native/00C02890.inc"
#include "native/00B8C420.inc"
#include "native/009085F0.inc"
#include "native/00464330.inc"
#include "native/00C829D0.inc"
#include "native/0097EE10.inc"
#include "native/00460650.inc"
#include "native/004E4710.inc"
#include "native/00A33A10.inc"
#include "native/00971370.inc"
#include "native/006B8EE0.inc"
#include "native/0094CD00.inc"
#include "native/00C4C4D0.inc"
#include "native/004132D0.inc"
#include "native/00940380.inc"
#include "native/0045DC00.inc"
#include "native/007AF560.inc"
#include "native/00AC7300.inc"
#include "native/00827F70.inc"
#include "native/00842680.inc"
#include "native/00B95CC0.inc"
#include "native/0092FCA0.inc"
#include "native/0078A610.inc"
#include "native/0097BF80.inc"
#include "native/00B61040.inc"
#include "native/00C931C0.inc"
#include "native/0089AF20.inc"
#include "native/00963C40.inc"
#include "native/00CB1680.inc"
#include "native/0094FE10.inc"
#include "native/00915880.inc"
#include "native/00AFB880.inc"
#include "native/00C58CA0.inc"
#include "native/0085D390.inc"
#include "native/009F1BE0.inc"
#include "native/0051EF90.inc"
#include "native/006B9450.inc"
#include "native/0050B750.inc"
#include "native/00475C40.inc"
#include "native/004F0590.inc"
#include "native/00BB5F30.inc"
#include "native/00CF90C6.inc"
#include "native/00453450.inc"
#include "native/00C07750.inc"
#include "native/00871E50.inc"
#include "native/00913380.inc"
#include "native/0094AB90.inc"
#include "native/00A6E0E0.inc"
#include "native/00C58300.inc"
#include "native/0093B300.inc"
#include "native/009648D0.inc"
#include "native/00791E20.inc"
#include "native/00BA5D50.inc"
#include "native/00630FC0.inc"
#include "native/00AC5060.inc"
#include "native/006B9870.inc"
#include "native/00A6E100.inc"
#include "native/00D08767.inc"
#include "native/00594370.inc"
#include "native/00787690.inc"
#include "native/006BB8A0.inc"
#include "native/005B1710.inc"
#include "native/00930CC0.inc"
#include "native/0078AB50.inc"
#include "native/00796960.inc"
#include "native/00906790.inc"
#include "native/00797170.inc"
#include "native/00647F70.inc"
#include "native/0093C170.inc"
#include "native/00A2D040.inc"
#include "native/00BAFA60.inc"
#include "native/00652490.inc"
#include "native/008CEC30.inc"
#include "native/0063A550.inc"
#include "native/0093FAB0.inc"
#include "native/007928E0.inc"
#include "native/00491A20.inc"
#include "native/0065DE90.inc"
#include "native/008B7930.inc"
#include "native/008BB5E0.inc"
#include "native/00536440.inc"
#include "native/007D6BF0.inc"
#include "native/0049F940.inc"
#include "native/008EF2D0.inc"
#include "native/006BB0B0.inc"
#include "native/009DF0A0.inc"
#include "native/0056E610.inc"
#include "native/00ADC670.inc"
#include "native/00536730.inc"
#include "native/00844D90.inc"
#include "native/0093B1B0.inc"
#include "native/00971500.inc"
#include "native/007D1F70.inc"
#include "native/00692910.inc"
#include "native/0046A320.inc"
#include "native/00791EC0.inc"
#include "native/00933150.inc"
#include "native/008E0940.inc"
#include "native/0063DDE0.inc"
#include "native/0040BCB0.inc"
#include "native/00937110.inc"
#include "native/0063E940.inc"
#include "native/00418EC0.inc"
#include "native/006AFED0.inc"
#include "native/0040B590.inc"
#include "native/007F9540.inc"
#include "native/007D5A60.inc"
#include "native/007A3430.inc"
#include "native/006D3F80.inc"
#include "native/00CA3430.inc"
#include "native/00816F90.inc"
#include "native/00932240.inc"
#include "native/00BFD300.inc"
#include "native/00595EB0.inc"
#include "native/007D0940.inc"
#include "native/008E29F0.inc"
#include "native/00648060.inc"
#include "native/0062E9C0.inc"
#include "native/00A2A8D0.inc"
#include "native/0063DEA0.inc"
#include "native/0085EB70.inc"
#include "native/004F13D0.inc"
#include "native/0086B1B0.inc"

NATIVE_EX2(00798430)
NATIVE_EX2(008DB3C0)
NATIVE_EX2(00474200)
NATIVE_EX2(00799870)
NATIVE_EX2(00D11EAB)
NATIVE_EX2(00856760)
NATIVE_EX2(008566F0)
NATIVE_EX2(004727F0)
NATIVE_EX2(00787D70)
NATIVE_EX2(006BA430)
NATIVE_EX2(008BD280)
NATIVE_EX2(00511F00)
NATIVE_EX2(0078F500)
NATIVE_EX2(004E17A0)
NATIVE_EX2(00789CF0)
NATIVE_EX2(004602B0)
NATIVE_EX2(007B1920)
NATIVE_EX2(0078B540)
NATIVE_EX2(00814C20)
NATIVE_EX2(0078B080)
NATIVE_EX2(007CFEB0)
NATIVE_EX2(00844B80)
NATIVE_EX2(007D2C90)
NATIVE_EX2(00D0E0AE)
NATIVE_EX2(00C16950)
NATIVE_EX2(00A34020)
NATIVE_EX2(0082DF60)
NATIVE_EX2(0044D370)
NATIVE_EX2(00512180)
NATIVE_EX2(0061AC90)
NATIVE_EX2(007B57A0)
NATIVE_EX2(009F8B70)
NATIVE_EX2(0094C300)
NATIVE_EX2(009A4650)
NATIVE_EX2(00543380)
NATIVE_EX2(008574A0)
NATIVE_EX2(00D013F2)
NATIVE_EX2(00919BD0)
NATIVE_EX2(00405360)
NATIVE_EX2(00AB4680)
NATIVE_EX2(007BBC60)
NATIVE_EX2(00918E30)
NATIVE_EX2(00403650)
NATIVE_EX2(007ABCE0)
NATIVE_EX2(00456D60)
NATIVE_EX2(006BA130)
NATIVE_EX2(009BCC00)
NATIVE_EX2(00A33740)
NATIVE_EX2(008DDC50)
NATIVE_EX2(0078A2F0)
NATIVE_EX2(004144B0)
NATIVE_EX2(00C02890)
NATIVE_EX2(00B8C420)
NATIVE_EX2(009085F0)
NATIVE_EX2(00464330)
NATIVE_EX2(00C829D0)
NATIVE_EX2(0097EE10)
NATIVE_EX2(00460650)
NATIVE_EX2(004E4710)
NATIVE_EX2(00A33A10)
NATIVE_EX2(00971370)
NATIVE_EX2(006B8EE0)
NATIVE_EX2(0094CD00)
NATIVE_EX2(00C4C4D0)
NATIVE_EX2(004132D0)
NATIVE_EX2(00940380)
NATIVE_EX2(0045DC00)
NATIVE_EX2(007AF560)
NATIVE_EX2(00AC7300)
NATIVE_EX2(00827F70)
NATIVE_EX2(00842680)
NATIVE_EX2(00B95CC0)
NATIVE_EX2(0092FCA0)
NATIVE_EX2(0078A610)
NATIVE_EX2(0097BF80)
NATIVE_EX2(00B61040)
NATIVE_EX2(00C931C0)
NATIVE_EX2(0089AF20)
NATIVE_EX2(00963C40)
NATIVE_EX2(00CB1680)
NATIVE_EX2(0094FE10)
NATIVE_EX2(00915880)
NATIVE_EX2(00AFB880)
NATIVE_EX2(00C58CA0)
NATIVE_EX2(0085D390)
NATIVE_EX2(009F1BE0)
NATIVE_EX2(0051EF90)
NATIVE_EX2(006B9450)
NATIVE_EX2(0050B750)
NATIVE_EX2(00475C40)
NATIVE_EX2(004F0590)
NATIVE_EX2(00BB5F30)
NATIVE_EX2(00CF90C6)
NATIVE_EX2(00453450)
NATIVE_EX2(00C07750)
NATIVE_EX2(00871E50)
NATIVE_EX2(00913380)
NATIVE_EX2(0094AB90)
NATIVE_EX2(00A6E0E0)
NATIVE_EX2(00C58300)
NATIVE_EX2(0093B300)
NATIVE_EX2(009648D0)
NATIVE_EX2(00791E20)
NATIVE_EX2(00BA5D50)
NATIVE_EX2(00630FC0)
NATIVE_EX2(00AC5060)
NATIVE_EX2(006B9870)
NATIVE_EX2(00A6E100)
NATIVE_EX2(00D08767)
NATIVE_EX2(00594370)
NATIVE_EX2(00787690)
NATIVE_EX2(006BB8A0)
NATIVE_EX2(005B1710)
NATIVE_EX2(00930CC0)
NATIVE_EX2(0078AB50)
NATIVE_EX2(00796960)
NATIVE_EX2(00906790)
NATIVE_EX2(00797170)
NATIVE_EX2(00647F70)
NATIVE_EX2(0093C170)
NATIVE_EX2(00A2D040)
NATIVE_EX2(00BAFA60)
NATIVE_EX2(00652490)
NATIVE_EX2(008CEC30)
NATIVE_EX2(0063A550)
NATIVE_EX2(0093FAB0)
NATIVE_EX2(007928E0)
NATIVE_EX2(00491A20)
NATIVE_EX2(0065DE90)
NATIVE_EX2(008B7930)
NATIVE_EX2(008BB5E0)
NATIVE_EX2(00536440)
NATIVE_EX2(007D6BF0)
NATIVE_EX2(0049F940)
NATIVE_EX2(008EF2D0)
NATIVE_EX2(006BB0B0)
NATIVE_EX2(009DF0A0)
NATIVE_EX2(0056E610)
NATIVE_EX2(00ADC670)
NATIVE_EX2(00536730)
NATIVE_EX2(00844D90)
NATIVE_EX2(0093B1B0)
NATIVE_EX2(00971500)
NATIVE_EX2(007D1F70)
NATIVE_EX2(00692910)
NATIVE_EX2(0046A320)
NATIVE_EX2(00791EC0)
NATIVE_EX2(00933150)
NATIVE_EX2(008E0940)
NATIVE_EX2(0063DDE0)
NATIVE_EX2(0040BCB0)
NATIVE_EX2(00937110)
NATIVE_EX2(0063E940)
NATIVE_EX2(00418EC0)
NATIVE_EX2(006AFED0)
NATIVE_EX2(0040B590)
NATIVE_EX2(007F9540)
NATIVE_EX2(007D5A60)
NATIVE_EX2(007A3430)
NATIVE_EX2(006D3F80)
NATIVE_EX2(00CA3430)
NATIVE_EX2(00816F90)
NATIVE_EX2(00932240)
NATIVE_EX2(00BFD300)
NATIVE_EX2(00595EB0)
NATIVE_EX2(007D0940)
NATIVE_EX2(008E29F0)
NATIVE_EX2(00648060)
NATIVE_EX2(0062E9C0)
NATIVE_EX2(00A2A8D0)
NATIVE_EX2(0063DEA0)
NATIVE_EX2(0085EB70)
NATIVE_EX2(004F13D0)
NATIVE_EX2(0086B1B0)

}  // namespace recomp::gen
