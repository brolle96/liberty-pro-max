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

#include "native/004083B0.inc"
#include "native/00851080.inc"
#include "native/00C9EB10.inc"
// overridden in d3d9_fast.inc: #include "native/0040DF10.inc"
#include "native/005B87D0.inc"
#include "native/00405A40.inc"
#include "native/00454950.inc"
#include "native/00905110.inc"
#include "native/00AE5440.inc"
#include "native/005BA5C0.inc"
#include "native/00A224D0.inc"
#include "native/00B6BDE0.inc"
#include "native/0064BEC0.inc"
#include "native/009AB6C0.inc"
#include "native/00A292B0.inc"
#include "native/00A52C90.inc"
#include "native/0054A170.inc"
#include "native/00A31B30.inc"
#include "native/0068F5F0.inc"
#include "native/00685F20.inc"
#include "native/00465CD0.inc"
#include "native/008840A0.inc"
#include "native/00A027F0.inc"
#include "native/0095EAB0.inc"
#include "native/00A6A120.inc"
#include "native/00540990.inc"
#include "native/00AEB530.inc"
#include "native/0064F4E0.inc"
#include "native/00958480.inc"
#include "native/00A2D5A0.inc"
#include "native/00A9FF00.inc"
#include "native/00A1F140.inc"
#include "native/00689AF0.inc"
#include "native/00506FC0.inc"
#include "native/0064F230.inc"
#include "native/00439BD0.inc"
#include "native/00456320.inc"
#include "native/00684610.inc"
#include "native/008C50E0.inc"
#include "native/00923BC0.inc"
#include "native/00642170.inc"
#include "native/006AF9D0.inc"
#include "native/00A26D00.inc"
#include "native/00922C90.inc"
#include "native/0094C8B0.inc"
#include "native/00903B70.inc"
#include "native/00A67680.inc"
#include "native/00A6E950.inc"
#include "native/00A33930.inc"
#include "native/004F3060.inc"
#include "native/004183C0.inc"
#include "native/0094AB20.inc"
#include "native/0051AFB0.inc"
#include "native/0058C650.inc"
#include "native/0080BEE0.inc"
#include "native/00A985C0.inc"
#include "native/00884280.inc"
#include "native/007D1880.inc"
#include "native/005B87A0.inc"
#include "native/00A6BFA0.inc"
#include "native/0098FDA0.inc"
#include "native/008B7BB0.inc"
#include "native/005013A0.inc"
#include "native/00B957F0.inc"
#include "native/00C3B480.inc"
#include "native/005117A0.inc"
#include "native/009504B0.inc"
#include "native/00916400.inc"
#include "native/00B951C0.inc"
#include "native/00CFEA37.inc"
#include "native/00A02550.inc"
#include "native/007F12D0.inc"
#include "native/0050D330.inc"
#include "native/0040AEE0.inc"
#include "native/00BA3CC0.inc"
#include "native/009B2BE0.inc"
#include "native/00812E70.inc"
#include "native/0069C280.inc"
#include "native/008E0710.inc"
#include "native/004098E0.inc"
#include "native/007F8EA0.inc"
#include "native/004399C0.inc"
#include "native/00517ED0.inc"
#include "native/00676AD0.inc"
#include "native/00C316E0.inc"
#include "native/00B94A80.inc"
#include "native/00938BC0.inc"
#include "native/008BE040.inc"
#include "native/005B64B0.inc"
#include "native/00750FF0.inc"
#include "native/00A375B0.inc"
#include "native/0088D0F0.inc"
#include "native/006B4BF0.inc"
#include "native/009A8BD0.inc"
#include "native/0043BEF0.inc"
#include "native/004F38C0.inc"
#include "native/00945470.inc"
#include "native/00CB38B0.inc"
#include "native/00BB8920.inc"
#include "native/00789F00.inc"
#include "native/00BEB200.inc"
#include "native/009ABF60.inc"
#include "native/00A2DAC0.inc"
#include "native/008EF180.inc"
#include "native/0093CAE0.inc"
#include "native/00933A30.inc"
#include "native/0088C690.inc"
#include "native/004ECC60.inc"
#include "native/0089E510.inc"
#include "native/00B90F60.inc"
#include "native/00908590.inc"
#include "native/00689590.inc"
#include "native/00596380.inc"
#include "native/00404840.inc"
#include "native/0085D270.inc"
#include "native/00BC7560.inc"
#include "native/00790810.inc"
#include "native/004E0A60.inc"
#include "native/00B6DCA0.inc"
#include "native/0097B160.inc"
#include "native/00C578F0.inc"
#include "native/00B712F0.inc"
#include "native/00A530D0.inc"
#include "native/00A4AC80.inc"
#include "native/00643420.inc"
#include "native/004B8960.inc"
#include "native/00BA4D60.inc"
#include "native/00419D20.inc"
#include "native/00C5D9C0.inc"
#include "native/004E4FC0.inc"
#include "native/0085FE40.inc"
#include "native/005A74A0.inc"
#include "native/009D1150.inc"
#include "native/00405500.inc"
#include "native/0089B450.inc"
#include "native/005303D0.inc"
#include "native/00A2ADE0.inc"
#include "native/00A4AA40.inc"
#include "native/008D71C0.inc"
#include "native/008E0380.inc"
#include "native/008F3280.inc"
#include "native/00B902C0.inc"
#include "native/006D31C0.inc"
#include "native/0080D920.inc"
#include "native/00B94BB0.inc"
#include "native/00ADA9A0.inc"
#include "native/00A09700.inc"
#include "native/00AB07C0.inc"
#include "native/00ACA850.inc"
#include "native/00B03A90.inc"
#include "native/00922CD0.inc"
#include "native/004BE410.inc"
#include "native/00BC7360.inc"
#include "native/00B90710.inc"
#include "native/0062D1F0.inc"
#include "native/00439A60.inc"
#include "native/008F1930.inc"
#include "native/00BC22E0.inc"
#include "native/00626AF0.inc"
#include "native/006B2F70.inc"
#include "native/00CF5C0B.inc"
#include "native/00A9FDF0.inc"
#include "native/0069C670.inc"
#include "native/00A2E850.inc"
#include "native/008A5240.inc"
#include "native/00512860.inc"
#include "native/00999480.inc"
#include "native/00C4FB10.inc"
#include "native/00AAFDF0.inc"
#include "native/0040DA90.inc"
#include "native/009307C0.inc"
#include "native/00957F80.inc"
#include "native/004F7700.inc"
#include "native/008FDD60.inc"
#include "native/004B1D30.inc"

#define NATIVE_EX(VA) \
  void f_##VA##_lifted(Ctx& c); \
  void f_##VA(Ctx& c) { \
    if (NativeExOn() && native::UseFast(c, 0x##VA, Native_##VA##_x87)) \
      Native_##VA(c); \
    else \
      f_##VA##_lifted(c); \
  }

NATIVE_EX(004083B0)
NATIVE_EX(00851080)
NATIVE_EX(00C9EB10)
// overridden in d3d9_fast.inc: NATIVE_EX(0040DF10)
NATIVE_EX(005B87D0)
NATIVE_EX(00405A40)
NATIVE_EX(00454950)
NATIVE_EX(00905110)
NATIVE_EX(00AE5440)
NATIVE_EX(005BA5C0)
NATIVE_EX(00A224D0)
NATIVE_EX(00B6BDE0)
NATIVE_EX(0064BEC0)
NATIVE_EX(009AB6C0)
NATIVE_EX(00A292B0)
NATIVE_EX(00A52C90)
NATIVE_EX(0054A170)
NATIVE_EX(00A31B30)
NATIVE_EX(0068F5F0)
NATIVE_EX(00685F20)
NATIVE_EX(00465CD0)
NATIVE_EX(008840A0)
NATIVE_EX(00A027F0)
NATIVE_EX(0095EAB0)
NATIVE_EX(00A6A120)
NATIVE_EX(00540990)
NATIVE_EX(00AEB530)
NATIVE_EX(0064F4E0)
NATIVE_EX(00958480)
NATIVE_EX(00A2D5A0)
NATIVE_EX(00A9FF00)
NATIVE_EX(00A1F140)
NATIVE_EX(00689AF0)
NATIVE_EX(00506FC0)
NATIVE_EX(0064F230)
NATIVE_EX(00439BD0)
NATIVE_EX(00456320)
NATIVE_EX(00684610)
NATIVE_EX(008C50E0)
NATIVE_EX(00923BC0)
NATIVE_EX(00642170)
NATIVE_EX(006AF9D0)
NATIVE_EX(00A26D00)
NATIVE_EX(00922C90)
NATIVE_EX(0094C8B0)
NATIVE_EX(00903B70)
NATIVE_EX(00A67680)
NATIVE_EX(00A6E950)
NATIVE_EX(00A33930)
NATIVE_EX(004F3060)
NATIVE_EX(004183C0)
NATIVE_EX(0094AB20)
NATIVE_EX(0051AFB0)
NATIVE_EX(0058C650)
NATIVE_EX(0080BEE0)
NATIVE_EX(00A985C0)
NATIVE_EX(00884280)
NATIVE_EX(007D1880)
NATIVE_EX(005B87A0)
NATIVE_EX(00A6BFA0)
NATIVE_EX(0098FDA0)
NATIVE_EX(008B7BB0)
NATIVE_EX(005013A0)
NATIVE_EX(00B957F0)
NATIVE_EX(00C3B480)
NATIVE_EX(005117A0)
NATIVE_EX(009504B0)
NATIVE_EX(00916400)
NATIVE_EX(00B951C0)
NATIVE_EX(00CFEA37)
NATIVE_EX(00A02550)
NATIVE_EX(007F12D0)
NATIVE_EX(0050D330)
NATIVE_EX(0040AEE0)
NATIVE_EX(00BA3CC0)
NATIVE_EX(009B2BE0)
NATIVE_EX(00812E70)
NATIVE_EX(0069C280)
NATIVE_EX(008E0710)
NATIVE_EX(004098E0)
NATIVE_EX(007F8EA0)
NATIVE_EX(004399C0)
NATIVE_EX(00517ED0)
NATIVE_EX(00676AD0)
NATIVE_EX(00C316E0)
NATIVE_EX(00B94A80)
NATIVE_EX(00938BC0)
NATIVE_EX(008BE040)
NATIVE_EX(005B64B0)
NATIVE_EX(00750FF0)
NATIVE_EX(00A375B0)
NATIVE_EX(0088D0F0)
NATIVE_EX(006B4BF0)
NATIVE_EX(009A8BD0)
NATIVE_EX(0043BEF0)
NATIVE_EX(004F38C0)
NATIVE_EX(00945470)
NATIVE_EX(00CB38B0)
NATIVE_EX(00BB8920)
NATIVE_EX(00789F00)
NATIVE_EX(00BEB200)
NATIVE_EX(009ABF60)
NATIVE_EX(00A2DAC0)
NATIVE_EX(008EF180)
NATIVE_EX(0093CAE0)
NATIVE_EX(00933A30)
NATIVE_EX(0088C690)
NATIVE_EX(004ECC60)
NATIVE_EX(0089E510)
NATIVE_EX(00B90F60)
NATIVE_EX(00908590)
NATIVE_EX(00689590)
NATIVE_EX(00596380)
NATIVE_EX(00404840)
NATIVE_EX(0085D270)
NATIVE_EX(00BC7560)
NATIVE_EX(00790810)
NATIVE_EX(004E0A60)
NATIVE_EX(00B6DCA0)
NATIVE_EX(0097B160)
NATIVE_EX(00C578F0)
NATIVE_EX(00B712F0)
NATIVE_EX(00A530D0)
NATIVE_EX(00A4AC80)
NATIVE_EX(00643420)
NATIVE_EX(004B8960)
NATIVE_EX(00BA4D60)
NATIVE_EX(00419D20)
NATIVE_EX(00C5D9C0)
NATIVE_EX(004E4FC0)
NATIVE_EX(0085FE40)
NATIVE_EX(005A74A0)
NATIVE_EX(009D1150)
NATIVE_EX(00405500)
NATIVE_EX(0089B450)
NATIVE_EX(005303D0)
NATIVE_EX(00A2ADE0)
NATIVE_EX(00A4AA40)
NATIVE_EX(008D71C0)
NATIVE_EX(008E0380)
NATIVE_EX(008F3280)
NATIVE_EX(00B902C0)
NATIVE_EX(006D31C0)
NATIVE_EX(0080D920)
NATIVE_EX(00B94BB0)
NATIVE_EX(00ADA9A0)
NATIVE_EX(00A09700)
NATIVE_EX(00AB07C0)
NATIVE_EX(00ACA850)
NATIVE_EX(00B03A90)
NATIVE_EX(00922CD0)
NATIVE_EX(004BE410)
NATIVE_EX(00BC7360)
NATIVE_EX(00B90710)
NATIVE_EX(0062D1F0)
NATIVE_EX(00439A60)
NATIVE_EX(008F1930)
NATIVE_EX(00BC22E0)
NATIVE_EX(00626AF0)
NATIVE_EX(006B2F70)
NATIVE_EX(00CF5C0B)
NATIVE_EX(00A9FDF0)
NATIVE_EX(0069C670)
NATIVE_EX(00A2E850)
NATIVE_EX(008A5240)
NATIVE_EX(00512860)
NATIVE_EX(00999480)
NATIVE_EX(00C4FB10)
NATIVE_EX(00AAFDF0)
NATIVE_EX(0040DA90)
NATIVE_EX(009307C0)
NATIVE_EX(00957F80)
NATIVE_EX(004F7700)
NATIVE_EX(008FDD60)
NATIVE_EX(004B1D30)

}  // namespace recomp::gen
