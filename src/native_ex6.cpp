// Expanded PGO-ranked native translations (shard 6, toggleable via GTAIV_NATIVE_EX2=0).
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

// overridden in fast_hotloops.inc: #include "native/0078A800.inc"
#include "native/007B86C0.inc"
#include "native/008DF5B0.inc"
#include "native/0078A360.inc"
#include "native/007AC870.inc"
#include "native/009A93E0.inc"
#include "native/007B59D0.inc"
#include "native/00456ED0.inc"
#include "native/00A428B0.inc"
#include "native/007AF330.inc"
#include "native/007971B0.inc"
#include "native/007AD390.inc"
#include "native/0078D0B0.inc"
#include "native/0078E060.inc"
#include "native/00414050.inc"
#include "native/00C47D20.inc"
#include "native/0079BEA0.inc"
#include "native/00908790.inc"
#include "native/0062DCF0.inc"
#include "native/007AEAB0.inc"
#include "native/00AE44D0.inc"
#include "native/00962880.inc"
#include "native/00D05CD0.inc"
#include "native/0045DB40.inc"
#include "native/00835A30.inc"
#include "native/007BA9C0.inc"
#include "native/007B38D0.inc"
#include "native/0079D280.inc"
#include "native/00CF93F2.inc"
#include "native/00870CB0.inc"
#include "native/00632AA0.inc"
#include "native/0040B2F0.inc"
#include "native/006B43F0.inc"
#include "native/00815BF0.inc"
#include "native/009C03E0.inc"
#include "native/0040A5A0.inc"
#include "native/009384F0.inc"
#include "native/009698D0.inc"
#include "native/007B00F0.inc"
#include "native/0040E1E0.inc"
#include "native/00B94820.inc"
#include "native/009EEF50.inc"
#include "native/00AA40D0.inc"
#include "native/00C0BF70.inc"
#include "native/00793670.inc"
#include "native/00415ED0.inc"
#include "native/00CFE81B.inc"
#include "native/008FD9F0.inc"
#include "native/009F8BF0.inc"
#include "native/0062BC10.inc"
#include "native/00786DD0.inc"
#include "native/008181B0.inc"
#include "native/00A26F00.inc"
#include "native/00CF8B20.inc"
#include "native/00687460.inc"
#include "native/00623F80.inc"
#include "native/0086CDB0.inc"
#include "native/00403320.inc"
#include "native/00475850.inc"
#include "native/004AFB70.inc"
#include "native/00A3C980.inc"
#include "native/00CE5870.inc"
#include "native/0050CE10.inc"
#include "native/00CF93DC.inc"
#include "native/00447720.inc"
#include "native/00AE3EF0.inc"
#include "native/00A681E0.inc"
#include "native/00629A80.inc"
#include "native/00797900.inc"
#include "native/0098BEA0.inc"
#include "native/00900E60.inc"
#include "native/00955720.inc"
#include "native/006B2500.inc"
#include "native/00C80770.inc"
#include "native/009F05A0.inc"
#include "native/004E51A0.inc"
#include "native/004E5E50.inc"
#include "native/007B1B40.inc"
#include "native/00815090.inc"
#include "native/006B1C20.inc"
#include "native/004542C0.inc"
#include "native/00949670.inc"
#include "native/0078A6B0.inc"
#include "native/0095A9F0.inc"
#include "native/00A0A990.inc"
#include "native/0099EFA0.inc"
#include "native/0078AB00.inc"
#include "native/00843D50.inc"
#include "native/00AC4F70.inc"
#include "native/004917E0.inc"
#include "native/00514BE0.inc"
#include "native/004403A0.inc"
#include "native/0079CE20.inc"
#include "native/00A2BC50.inc"
#include "native/008EF4E0.inc"
#include "native/00963E90.inc"
#include "native/00885A50.inc"
#include "native/00A1EBC0.inc"
#include "native/00B9E760.inc"
#include "native/007A8C20.inc"
#include "native/00A3C360.inc"
#include "native/0082A520.inc"
#include "native/00C4BFB0.inc"
#include "native/00506AE0.inc"
#include "native/0079EB40.inc"
#include "native/00AB1A80.inc"
#include "native/007AB120.inc"
#include "native/00A33330.inc"
#include "native/009694A0.inc"
#include "native/0096DF20.inc"
#include "native/007CFE30.inc"
#include "native/00905150.inc"
#include "native/006B6AF0.inc"
#include "native/004ED1F0.inc"
#include "native/00A986E0.inc"
#include "native/00BAE080.inc"
#include "native/00AEDBC0.inc"
#include "native/00885B70.inc"
#include "native/004EE080.inc"
#include "native/00963830.inc"
#include "native/007CDF80.inc"
#include "native/006B5140.inc"
#include "native/00790320.inc"
#include "native/00BE6AF0.inc"
#include "native/00BFF0F0.inc"
#include "native/00A2BCE0.inc"
#include "native/00B6ACF0.inc"
#include "native/008B7960.inc"
#include "native/00C59A10.inc"
#include "native/00629420.inc"
#include "native/00424430.inc"
#include "native/004F4D20.inc"
#include "native/008F7E40.inc"
#include "native/0045CE40.inc"
#include "native/00C832D0.inc"
#include "native/009EED80.inc"
#include "native/0040AE60.inc"
#include "native/00B062E0.inc"
#include "native/00B05CA0.inc"
#include "native/00BA32E0.inc"
#include "native/006BACD0.inc"
#include "native/00975C20.inc"
#include "native/00BA4BC0.inc"
#include "native/00A2E550.inc"
#include "native/00C4D0A0.inc"
#include "native/008F68B0.inc"
#include "native/00BA3EA0.inc"
#include "native/00A37410.inc"
#include "native/00823E30.inc"
#include "native/008EE130.inc"
#include "native/004149A0.inc"
#include "native/0063ACF0.inc"
#include "native/008E1480.inc"
#include "native/008FDE90.inc"
#include "native/0050F7F0.inc"
#include "native/00964FD0.inc"
#include "native/006BA380.inc"
#include "native/00A47FB0.inc"
#include "native/00AAF780.inc"
#include "native/00816250.inc"
#include "native/006B97A0.inc"
#include "native/008F8960.inc"
#include "native/00A03BF0.inc"
#include "native/004563F0.inc"
#include "native/00A026C0.inc"
#include "native/00BD1FC0.inc"
#include "native/004F4220.inc"
#include "native/009A5C40.inc"
#include "native/007D8F70.inc"
#include "native/004E0E20.inc"
#include "native/00451F40.inc"
#include "native/004EF370.inc"
#include "native/00B9E720.inc"
#include "native/00445F00.inc"
#include "native/0062C000.inc"
#include "native/00C4BC10.inc"

// overridden in fast_hotloops.inc: NATIVE_EX2(0078A800)
NATIVE_EX2(007B86C0)
NATIVE_EX2(008DF5B0)
NATIVE_EX2(0078A360)
NATIVE_EX2(007AC870)
NATIVE_EX2(009A93E0)
NATIVE_EX2(007B59D0)
NATIVE_EX2(00456ED0)
NATIVE_EX2(00A428B0)
NATIVE_EX2(007AF330)
NATIVE_EX2(007971B0)
NATIVE_EX2(007AD390)
NATIVE_EX2(0078D0B0)
NATIVE_EX2(0078E060)
NATIVE_EX2(00414050)
NATIVE_EX2(00C47D20)
NATIVE_EX2(0079BEA0)
NATIVE_EX2(00908790)
NATIVE_EX2(0062DCF0)
NATIVE_EX2(007AEAB0)
NATIVE_EX2(00AE44D0)
NATIVE_EX2(00962880)
NATIVE_EX2(00D05CD0)
NATIVE_EX2(0045DB40)
NATIVE_EX2(00835A30)
NATIVE_EX2(007BA9C0)
NATIVE_EX2(007B38D0)
NATIVE_EX2(0079D280)
NATIVE_EX2(00CF93F2)
NATIVE_EX2(00870CB0)
NATIVE_EX2(00632AA0)
NATIVE_EX2(0040B2F0)
NATIVE_EX2(006B43F0)
NATIVE_EX2(00815BF0)
NATIVE_EX2(009C03E0)
NATIVE_EX2(0040A5A0)
NATIVE_EX2(009384F0)
NATIVE_EX2(009698D0)
NATIVE_EX2(007B00F0)
NATIVE_EX2(0040E1E0)
NATIVE_EX2(00B94820)
NATIVE_EX2(009EEF50)
NATIVE_EX2(00AA40D0)
NATIVE_EX2(00C0BF70)
NATIVE_EX2(00793670)
NATIVE_EX2(00415ED0)
NATIVE_EX2(00CFE81B)
NATIVE_EX2(008FD9F0)
NATIVE_EX2(009F8BF0)
NATIVE_EX2(0062BC10)
NATIVE_EX2(00786DD0)
NATIVE_EX2(008181B0)
NATIVE_EX2(00A26F00)
NATIVE_EX2(00CF8B20)
NATIVE_EX2(00687460)
NATIVE_EX2(00623F80)
NATIVE_EX2(0086CDB0)
NATIVE_EX2(00403320)
NATIVE_EX2(00475850)
NATIVE_EX2(004AFB70)
NATIVE_EX2(00A3C980)
NATIVE_EX2(00CE5870)
NATIVE_EX2(0050CE10)
NATIVE_EX2(00CF93DC)
NATIVE_EX2(00447720)
NATIVE_EX2(00AE3EF0)
NATIVE_EX2(00A681E0)
NATIVE_EX2(00629A80)
NATIVE_EX2(00797900)
NATIVE_EX2(0098BEA0)
NATIVE_EX2(00900E60)
NATIVE_EX2(00955720)
NATIVE_EX2(006B2500)
NATIVE_EX2(00C80770)
NATIVE_EX2(009F05A0)
NATIVE_EX2(004E51A0)
NATIVE_EX2(004E5E50)
NATIVE_EX2(007B1B40)
NATIVE_EX2(00815090)
NATIVE_EX2(006B1C20)
NATIVE_EX2(004542C0)
NATIVE_EX2(00949670)
NATIVE_EX2(0078A6B0)
NATIVE_EX2(0095A9F0)
NATIVE_EX2(00A0A990)
NATIVE_EX2(0099EFA0)
NATIVE_EX2(0078AB00)
NATIVE_EX2(00843D50)
NATIVE_EX2(00AC4F70)
NATIVE_EX2(004917E0)
NATIVE_EX2(00514BE0)
NATIVE_EX2(004403A0)
NATIVE_EX2(0079CE20)
NATIVE_EX2(00A2BC50)
NATIVE_EX2(008EF4E0)
NATIVE_EX2(00963E90)
NATIVE_EX2(00885A50)
NATIVE_EX2(00A1EBC0)
NATIVE_EX2(00B9E760)
NATIVE_EX2(007A8C20)
NATIVE_EX2(00A3C360)
NATIVE_EX2(0082A520)
NATIVE_EX2(00C4BFB0)
NATIVE_EX2(00506AE0)
NATIVE_EX2(0079EB40)
NATIVE_EX2(00AB1A80)
NATIVE_EX2(007AB120)
NATIVE_EX2(00A33330)
NATIVE_EX2(009694A0)
NATIVE_EX2(0096DF20)
NATIVE_EX2(007CFE30)
NATIVE_EX2(00905150)
NATIVE_EX2(006B6AF0)
NATIVE_EX2(004ED1F0)
NATIVE_EX2(00A986E0)
NATIVE_EX2(00BAE080)
NATIVE_EX2(00AEDBC0)
NATIVE_EX2(00885B70)
NATIVE_EX2(004EE080)
NATIVE_EX2(00963830)
NATIVE_EX2(007CDF80)
NATIVE_EX2(006B5140)
NATIVE_EX2(00790320)
NATIVE_EX2(00BE6AF0)
NATIVE_EX2(00BFF0F0)
NATIVE_EX2(00A2BCE0)
NATIVE_EX2(00B6ACF0)
NATIVE_EX2(008B7960)
NATIVE_EX2(00C59A10)
NATIVE_EX2(00629420)
NATIVE_EX2(00424430)
NATIVE_EX2(004F4D20)
NATIVE_EX2(008F7E40)
NATIVE_EX2(0045CE40)
NATIVE_EX2(00C832D0)
NATIVE_EX2(009EED80)
NATIVE_EX2(0040AE60)
NATIVE_EX2(00B062E0)
NATIVE_EX2(00B05CA0)
NATIVE_EX2(00BA32E0)
NATIVE_EX2(006BACD0)
NATIVE_EX2(00975C20)
NATIVE_EX2(00BA4BC0)
NATIVE_EX2(00A2E550)
NATIVE_EX2(00C4D0A0)
NATIVE_EX2(008F68B0)
NATIVE_EX2(00BA3EA0)
NATIVE_EX2(00A37410)
NATIVE_EX2(00823E30)
NATIVE_EX2(008EE130)
NATIVE_EX2(004149A0)
NATIVE_EX2(0063ACF0)
NATIVE_EX2(008E1480)
NATIVE_EX2(008FDE90)
NATIVE_EX2(0050F7F0)
NATIVE_EX2(00964FD0)
NATIVE_EX2(006BA380)
NATIVE_EX2(00A47FB0)
NATIVE_EX2(00AAF780)
NATIVE_EX2(00816250)
NATIVE_EX2(006B97A0)
NATIVE_EX2(008F8960)
NATIVE_EX2(00A03BF0)
NATIVE_EX2(004563F0)
NATIVE_EX2(00A026C0)
NATIVE_EX2(00BD1FC0)
NATIVE_EX2(004F4220)
NATIVE_EX2(009A5C40)
NATIVE_EX2(007D8F70)
NATIVE_EX2(004E0E20)
NATIVE_EX2(00451F40)
NATIVE_EX2(004EF370)
NATIVE_EX2(00B9E720)
NATIVE_EX2(00445F00)
NATIVE_EX2(0062C000)
NATIVE_EX2(00C4BC10)

}  // namespace recomp::gen
