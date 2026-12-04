// Auto-generated shard of expanded x86n.py native functions.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>
#include "native.h"
#pragma clang fp contract(off)

namespace recomp::gen {
namespace {
const bool g_ex_on = [] {
  const char* e = std::getenv("GTAIV_NATIVE_EX");
  return !e || *e != '0';
}();
inline bool NativeExOn() { return g_ex_on; }
}  // namespace

#include "native/00426430.inc"
// overridden in d3d9_fast.inc: #include "native/0040B690.inc"
#include "native/00695C40.inc"
#include "native/00451840.inc"
// overridden in d3d9_fast.inc: #include "native/0040B830.inc"
#include "native/00407600.inc"
#include "native/0056FE40.inc"
#include "native/0040EFE0.inc"
#include "native/00958A10.inc"
#include "native/00BAA1A0.inc"
#include "native/0095EE70.inc"
#include "native/00412490.inc"
#include "native/0095E930.inc"
#include "native/00C5CDE0.inc"
#include "native/0040EB00.inc"
#include "native/00AA7000.inc"
#include "native/00C16CB0.inc"
#include "native/009C2540.inc"
#include "native/008F4E80.inc"
#include "native/008C07C0.inc"
#include "native/00ADC230.inc"
#include "native/00549E80.inc"
#include "native/004A3D10.inc"
#include "native/00873F20.inc"
#include "native/00506BF0.inc"
#include "native/0040C9F0.inc"
#include "native/00690C00.inc"
#include "native/00904110.inc"
#include "native/00C610E0.inc"
#include "native/00B6C8A0.inc"
#include "native/00915660.inc"
#include "native/009F54C0.inc"
#include "native/008EE510.inc"
#include "native/009593E0.inc"
#include "native/00689C50.inc"
#include "native/00B71E50.inc"
#include "native/00AE4390.inc"
#include "native/00CFE9C0.inc"
#include "native/00ADC500.inc"
#include "native/008FEF50.inc"
#include "native/00689B40.inc"
#include "native/00864020.inc"
#include "native/009228B0.inc"
#include "native/00454D00.inc"
#include "native/00B71E70.inc"
#include "native/00AB5AA0.inc"
#include "native/00930760.inc"
#include "native/00AEEAE0.inc"
#include "native/004126C0.inc"
#include "native/00958870.inc"
#include "native/004121E0.inc"
#include "native/004F0470.inc"
#include "native/006665B0.inc"
#include "native/00418730.inc"
#include "native/008DB280.inc"
#include "native/00B9EC20.inc"
#include "native/00446AA0.inc"
#include "native/00905F40.inc"
#include "native/00619950.inc"
#include "native/00A2CCA0.inc"
#include "native/0095F420.inc"
#include "native/00A52AD0.inc"
#include "native/008E82E0.inc"
#include "native/00863620.inc"
#include "native/00906770.inc"
#include "native/00D01205.inc"
#include "native/005B0230.inc"
#include "native/00935CA0.inc"
#include "native/00947EF0.inc"
#include "native/00715390.inc"
#include "native/004B8830.inc"
#include "native/00BAAB40.inc"
#include "native/0086B630.inc"
#include "native/007B1BE0.inc"
#include "native/00412B60.inc"
#include "native/00A6F010.inc"
#include "native/00977F30.inc"
#include "native/008E5B30.inc"
#include "native/00A2B5C0.inc"
#include "native/0099DBC0.inc"
#include "native/007D0680.inc"
#include "native/0050A330.inc"
#include "native/00509140.inc"
#include "native/004F7940.inc"
#include "native/00496AE0.inc"
#include "native/00954D90.inc"
#include "native/00512070.inc"
#include "native/00933220.inc"
#include "native/00A35AA0.inc"
#include "native/008A50C0.inc"
#include "native/008DB320.inc"
#include "native/004AF100.inc"
#include "native/0094E330.inc"
#include "native/00412D10.inc"
#include "native/00AE5040.inc"
#include "native/005425F0.inc"
#include "native/0086F300.inc"
#include "native/008E2F90.inc"
#include "native/008E38F0.inc"
#include "native/004ACFB0.inc"
#include "native/0095E6A0.inc"
#include "native/00A1E1A0.inc"
#include "native/008C7E50.inc"
#include "native/005077A0.inc"
#include "native/0094CF30.inc"
#include "native/0064EB20.inc"
#include "native/007D0150.inc"
#include "native/00CFE892.inc"
#include "native/004FC260.inc"
#include "native/0091E660.inc"
#include "native/00978000.inc"
#include "native/0085F300.inc"
#include "native/009C72A0.inc"
#include "native/00C59FA0.inc"
#include "native/00401020.inc"
#include "native/00A0C580.inc"
#include "native/008C69F0.inc"
#include "native/0077D0A0.inc"
#include "native/00960BE0.inc"
#include "native/0094C630.inc"
#include "native/0086F1F0.inc"
#include "native/00AD8660.inc"
#include "native/00621850.inc"
#include "native/004F4A00.inc"
#include "native/00C54F10.inc"
#include "native/00BA5ED0.inc"
#include "native/00AEB6B0.inc"
#include "native/008FDEE0.inc"
#include "native/00A26EA0.inc"
#include "native/009BD700.inc"
#include "native/00975D50.inc"
#include "native/0054A8A0.inc"
#include "native/0056E580.inc"
#include "native/00904C60.inc"
#include "native/00905CB0.inc"
#include "native/00B066A0.inc"
#include "native/008DDD80.inc"
#include "native/00C02C20.inc"
#include "native/00647FC0.inc"
#include "native/00AE2130.inc"
#include "native/0054BB40.inc"
#include "native/008DB8A0.inc"
#include "native/008DFB00.inc"
#include "native/004AD200.inc"
#include "native/00961750.inc"
#include "native/006434D0.inc"
#include "native/0056FDB0.inc"
#include "native/007CCA60.inc"
#include "native/00C55070.inc"
#include "native/004CDF30.inc"
#include "native/008C3C70.inc"
#include "native/008EB130.inc"
#include "native/0097DEE0.inc"
#include "native/008DB640.inc"
#include "native/00A95760.inc"
#include "native/00BA6AB0.inc"
#include "native/0093D0E0.inc"
#include "native/004AFA60.inc"
#include "native/00924070.inc"
#include "native/00997180.inc"
#include "native/00BB6740.inc"
#include "native/00A2DA50.inc"
#include "native/006B0EC0.inc"
#include "native/00BA6120.inc"
#include "native/009B0410.inc"
#include "native/009CE440.inc"
#include "native/00545970.inc"
#include "native/009A0BD0.inc"
#include "native/00A26D30.inc"
#include "native/007505A0.inc"
#include "native/00A641F0.inc"
#include "native/00C1F100.inc"
#include "native/0083C480.inc"
#include "native/00627500.inc"
#include "native/00911330.inc"
#include "native/00B05D40.inc"

#define NATIVE_EX(VA) \
  void f_##VA##_lifted(Ctx& c); \
  void f_##VA(Ctx& c) { \
    if (NativeExOn() && native::UseFast(c, 0x##VA, Native_##VA##_x87)) \
      Native_##VA(c); \
    else \
      f_##VA##_lifted(c); \
  }

NATIVE_EX(00426430)
// overridden in d3d9_fast.inc: NATIVE_EX(0040B690)
NATIVE_EX(00695C40)
NATIVE_EX(00451840)
// overridden in d3d9_fast.inc: NATIVE_EX(0040B830)
NATIVE_EX(00407600)
NATIVE_EX(0056FE40)
NATIVE_EX(0040EFE0)
NATIVE_EX(00958A10)
NATIVE_EX(00BAA1A0)
NATIVE_EX(0095EE70)
NATIVE_EX(00412490)
NATIVE_EX(0095E930)
NATIVE_EX(00C5CDE0)
NATIVE_EX(0040EB00)
NATIVE_EX(00AA7000)
NATIVE_EX(00C16CB0)
NATIVE_EX(009C2540)
NATIVE_EX(008F4E80)
NATIVE_EX(008C07C0)
NATIVE_EX(00ADC230)
NATIVE_EX(00549E80)
NATIVE_EX(004A3D10)
NATIVE_EX(00873F20)
NATIVE_EX(00506BF0)
NATIVE_EX(0040C9F0)
NATIVE_EX(00690C00)
NATIVE_EX(00904110)
NATIVE_EX(00C610E0)
NATIVE_EX(00B6C8A0)
NATIVE_EX(00915660)
NATIVE_EX(009F54C0)
NATIVE_EX(008EE510)
NATIVE_EX(009593E0)
NATIVE_EX(00689C50)
NATIVE_EX(00B71E50)
NATIVE_EX(00AE4390)
NATIVE_EX(00CFE9C0)
NATIVE_EX(00ADC500)
NATIVE_EX(008FEF50)
NATIVE_EX(00689B40)
NATIVE_EX(00864020)
NATIVE_EX(009228B0)
NATIVE_EX(00454D00)
NATIVE_EX(00B71E70)
NATIVE_EX(00AB5AA0)
NATIVE_EX(00930760)
NATIVE_EX(00AEEAE0)
NATIVE_EX(004126C0)
NATIVE_EX(00958870)
NATIVE_EX(004121E0)
NATIVE_EX(004F0470)
NATIVE_EX(006665B0)
NATIVE_EX(00418730)
NATIVE_EX(008DB280)
NATIVE_EX(00B9EC20)
NATIVE_EX(00446AA0)
NATIVE_EX(00905F40)
NATIVE_EX(00619950)
NATIVE_EX(00A2CCA0)
NATIVE_EX(0095F420)
NATIVE_EX(00A52AD0)
NATIVE_EX(008E82E0)
NATIVE_EX(00863620)
NATIVE_EX(00906770)
NATIVE_EX(00D01205)
NATIVE_EX(005B0230)
NATIVE_EX(00935CA0)
NATIVE_EX(00947EF0)
NATIVE_EX(00715390)
NATIVE_EX(004B8830)
NATIVE_EX(00BAAB40)
NATIVE_EX(0086B630)
NATIVE_EX(007B1BE0)
NATIVE_EX(00412B60)
NATIVE_EX(00A6F010)
NATIVE_EX(00977F30)
NATIVE_EX(008E5B30)
NATIVE_EX(00A2B5C0)
NATIVE_EX(0099DBC0)
NATIVE_EX(007D0680)
NATIVE_EX(0050A330)
NATIVE_EX(00509140)
NATIVE_EX(004F7940)
NATIVE_EX(00496AE0)
NATIVE_EX(00954D90)
NATIVE_EX(00512070)
NATIVE_EX(00933220)
NATIVE_EX(00A35AA0)
NATIVE_EX(008A50C0)
NATIVE_EX(008DB320)
NATIVE_EX(004AF100)
NATIVE_EX(0094E330)
NATIVE_EX(00412D10)
NATIVE_EX(00AE5040)
NATIVE_EX(005425F0)
NATIVE_EX(0086F300)
NATIVE_EX(008E2F90)
NATIVE_EX(008E38F0)
NATIVE_EX(004ACFB0)
NATIVE_EX(0095E6A0)
NATIVE_EX(00A1E1A0)
NATIVE_EX(008C7E50)
NATIVE_EX(005077A0)
NATIVE_EX(0094CF30)
NATIVE_EX(0064EB20)
NATIVE_EX(007D0150)
NATIVE_EX(00CFE892)
NATIVE_EX(004FC260)
NATIVE_EX(0091E660)
NATIVE_EX(00978000)
NATIVE_EX(0085F300)
NATIVE_EX(009C72A0)
NATIVE_EX(00C59FA0)
NATIVE_EX(00401020)
NATIVE_EX(00A0C580)
NATIVE_EX(008C69F0)
NATIVE_EX(0077D0A0)
NATIVE_EX(00960BE0)
NATIVE_EX(0094C630)
NATIVE_EX(0086F1F0)
NATIVE_EX(00AD8660)
NATIVE_EX(00621850)
NATIVE_EX(004F4A00)
NATIVE_EX(00C54F10)
NATIVE_EX(00BA5ED0)
NATIVE_EX(00AEB6B0)
NATIVE_EX(008FDEE0)
NATIVE_EX(00A26EA0)
NATIVE_EX(009BD700)
NATIVE_EX(00975D50)
NATIVE_EX(0054A8A0)
NATIVE_EX(0056E580)
NATIVE_EX(00904C60)
NATIVE_EX(00905CB0)
NATIVE_EX(00B066A0)
NATIVE_EX(008DDD80)
NATIVE_EX(00C02C20)
NATIVE_EX(00647FC0)
NATIVE_EX(00AE2130)
NATIVE_EX(0054BB40)
NATIVE_EX(008DB8A0)
NATIVE_EX(008DFB00)
NATIVE_EX(004AD200)
NATIVE_EX(00961750)
NATIVE_EX(006434D0)
NATIVE_EX(0056FDB0)
NATIVE_EX(007CCA60)
NATIVE_EX(00C55070)
NATIVE_EX(004CDF30)
NATIVE_EX(008C3C70)
NATIVE_EX(008EB130)
NATIVE_EX(0097DEE0)
NATIVE_EX(008DB640)
NATIVE_EX(00A95760)
NATIVE_EX(00BA6AB0)
NATIVE_EX(0093D0E0)
NATIVE_EX(004AFA60)
NATIVE_EX(00924070)
NATIVE_EX(00997180)
NATIVE_EX(00BB6740)
NATIVE_EX(00A2DA50)
NATIVE_EX(006B0EC0)
NATIVE_EX(00BA6120)
NATIVE_EX(009B0410)
NATIVE_EX(009CE440)
NATIVE_EX(00545970)
NATIVE_EX(009A0BD0)
NATIVE_EX(00A26D30)
NATIVE_EX(007505A0)
NATIVE_EX(00A641F0)
NATIVE_EX(00C1F100)
NATIVE_EX(0083C480)
NATIVE_EX(00627500)
NATIVE_EX(00911330)
NATIVE_EX(00B05D40)

}  // namespace recomp::gen
