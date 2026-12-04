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

#include "native/00956820.inc"
#include "native/00874040.inc"
#include "native/00CA0180.inc"
#include "native/0043BB80.inc"
#include "native/00C9F4C0.inc"
#include "native/00650CF0.inc"
// overridden in d3d9_fast.inc: #include "native/0040E0E0.inc"
#include "native/0040B420.inc"
#include "native/007CD570.inc"
#include "native/006900A0.inc"
#include "native/009582C0.inc"
#include "native/00A30BF0.inc"
#include "native/00884300.inc"
#include "native/00543CB0.inc"
#include "native/00CF96DC.inc"
#include "native/00A548E0.inc"
#include "native/004A3C50.inc"
#include "native/00531D50.inc"
#include "native/00AE1700.inc"
#include "native/00648F90.inc"
#include "native/0068EC70.inc"
#include "native/00905B40.inc"
#include "native/00CF5D95.inc"
#include "native/00699450.inc"
#include "native/004FC1F0.inc"
#include "native/00412290.inc"
#include "native/00691D70.inc"
#include "native/0093A7D0.inc"
#include "native/006C1A10.inc"
#include "native/00A09B80.inc"
#include "native/00914410.inc"
#include "native/00689F50.inc"
#include "native/008E07A0.inc"
#include "native/00687A20.inc"
#include "native/00657780.inc"
#include "native/005EDFC0.inc"
#include "native/008640F0.inc"
#include "native/0049E960.inc"
#include "native/0040AFF0.inc"
#include "native/0056E220.inc"
#include "native/0069A1D0.inc"
#include "native/00860530.inc"
#include "native/007CC700.inc"
#include "native/008448C0.inc"
#include "native/00A6C270.inc"
#include "native/00439B80.inc"
#include "native/00491920.inc"
#include "native/00439A10.inc"
#include "native/00517D20.inc"
#include "native/007B2E10.inc"
#include "native/004E0900.inc"
#include "native/006B0E40.inc"
#include "native/00BE7C60.inc"
#include "native/00AF4570.inc"
#include "native/0058E5F0.inc"
#include "native/00509A80.inc"
#include "native/00862FB0.inc"
#include "native/00AE51B0.inc"
#include "native/00915700.inc"
#include "native/0094C980.inc"
#include "native/0056F8F0.inc"
#include "native/008F1D20.inc"
#include "native/0054AAF0.inc"
#include "native/0044ECE0.inc"
#include "native/0050B400.inc"
#include "native/0051A6E0.inc"
#include "native/00BE7A70.inc"
#include "native/00421BB0.inc"
#include "native/00A42C60.inc"
#include "native/0084ACF0.inc"
#include "native/008E22C0.inc"
#include "native/00A0B8C0.inc"
#include "native/008DAE60.inc"
#include "native/0056F880.inc"
#include "native/00963C00.inc"
#include "native/00BC7190.inc"
#include "native/009223F0.inc"
#include "native/0062E3C0.inc"
#include "native/00905D80.inc"
#include "native/00512540.inc"
#include "native/006AFC40.inc"
#include "native/0099AEC0.inc"
#include "native/005137C0.inc"
#include "native/00940C60.inc"
#include "native/008B9130.inc"
#include "native/009813A0.inc"
#include "native/00642E80.inc"
#include "native/00405BC0.inc"
#include "native/007ED900.inc"
#include "native/005B8EC0.inc"
#include "native/00903900.inc"
#include "native/004F43B0.inc"
#include "native/0094BF50.inc"
#include "native/005086E0.inc"
#include "native/00863230.inc"
#include "native/00C57DD0.inc"
#include "native/00902470.inc"
#include "native/0056F5C0.inc"
#include "native/00BADFA0.inc"
#include "native/006899C0.inc"
#include "native/00860330.inc"
#include "native/004B8920.inc"
#include "native/00454FB0.inc"
#include "native/00BAB560.inc"
#include "native/004179B0.inc"
#include "native/00A94870.inc"
#include "native/00A9E9C0.inc"
#include "native/00C23A20.inc"
#include "native/00903A40.inc"
#include "native/00902630.inc"
#include "native/00A2BB80.inc"
#include "native/006795D0.inc"
#include "native/0050F6C0.inc"
#include "native/00536C10.inc"
#include "native/004E5570.inc"
#include "native/00861A80.inc"
#include "native/00685D30.inc"
#include "native/0085F3B0.inc"
#include "native/0049F3A0.inc"
#include "native/00683310.inc"
#include "native/008F6C70.inc"
#include "native/00AF9FB0.inc"
#include "native/00863130.inc"
#include "native/00935690.inc"
#include "native/0061F450.inc"
#include "native/008F2630.inc"
#include "native/004114A0.inc"
#include "native/0059DAA0.inc"
#include "native/008F2360.inc"
#include "native/00D0125C.inc"
#include "native/00A6BA30.inc"
#include "native/00682C30.inc"
#include "native/00873420.inc"
#include "native/00646950.inc"
#include "native/0089B4D0.inc"
#include "native/00907110.inc"
#include "native/00C54460.inc"
#include "native/008EDB10.inc"
#include "native/00532CC0.inc"
#include "native/0040AE20.inc"
#include "native/00BB85C0.inc"
#include "native/006576C0.inc"
#include "native/004EDEB0.inc"
#include "native/00B9EBC0.inc"
#include "native/004B1E40.inc"
#include "native/00B60730.inc"
#include "native/0093FE20.inc"
#include "native/00B6FD70.inc"
#include "native/00AB5980.inc"
#include "native/007CCB50.inc"
#include "native/00A2D120.inc"
#include "native/0080B1E0.inc"
#include "native/008F6F30.inc"
#include "native/00957080.inc"
#include "native/00943F70.inc"
#include "native/00996330.inc"
#include "native/006B0180.inc"
#include "native/008EAEA0.inc"
#include "native/008C8B10.inc"
#include "native/00AD96F0.inc"
#include "native/008E30D0.inc"
#include "native/00AAF4E0.inc"
#include "native/00460C60.inc"
#include "native/00CE5C80.inc"
#include "native/00AEB190.inc"
#include "native/00940980.inc"
#include "native/00A52490.inc"
#include "native/0096C150.inc"
#include "native/0050B7E0.inc"
#include "native/0090FB20.inc"
#include "native/004ED190.inc"
#include "native/00405870.inc"
#include "native/009F1DE0.inc"
#include "native/00C1F920.inc"
#include "native/009554D0.inc"
#include "native/005B9C30.inc"

#define NATIVE_EX(VA) \
  void f_##VA##_lifted(Ctx& c); \
  void f_##VA(Ctx& c) { \
    if (NativeExOn() && native::UseFast(c, 0x##VA, Native_##VA##_x87)) \
      Native_##VA(c); \
    else \
      f_##VA##_lifted(c); \
  }

NATIVE_EX(00956820)
NATIVE_EX(00874040)
NATIVE_EX(00CA0180)
NATIVE_EX(0043BB80)
NATIVE_EX(00C9F4C0)
NATIVE_EX(00650CF0)
// overridden in d3d9_fast.inc: NATIVE_EX(0040E0E0)
NATIVE_EX(0040B420)
NATIVE_EX(007CD570)
NATIVE_EX(006900A0)
NATIVE_EX(009582C0)
NATIVE_EX(00A30BF0)
NATIVE_EX(00884300)
NATIVE_EX(00543CB0)
NATIVE_EX(00CF96DC)
NATIVE_EX(00A548E0)
NATIVE_EX(004A3C50)
NATIVE_EX(00531D50)
NATIVE_EX(00AE1700)
NATIVE_EX(00648F90)
NATIVE_EX(0068EC70)
NATIVE_EX(00905B40)
NATIVE_EX(00CF5D95)
NATIVE_EX(00699450)
NATIVE_EX(004FC1F0)
NATIVE_EX(00412290)
NATIVE_EX(00691D70)
NATIVE_EX(0093A7D0)
NATIVE_EX(006C1A10)
NATIVE_EX(00A09B80)
NATIVE_EX(00914410)
NATIVE_EX(00689F50)
NATIVE_EX(008E07A0)
NATIVE_EX(00687A20)
NATIVE_EX(00657780)
NATIVE_EX(005EDFC0)
NATIVE_EX(008640F0)
NATIVE_EX(0049E960)
NATIVE_EX(0040AFF0)
NATIVE_EX(0056E220)
NATIVE_EX(0069A1D0)
NATIVE_EX(00860530)
NATIVE_EX(007CC700)
NATIVE_EX(008448C0)
NATIVE_EX(00A6C270)
NATIVE_EX(00439B80)
NATIVE_EX(00491920)
NATIVE_EX(00439A10)
NATIVE_EX(00517D20)
NATIVE_EX(007B2E10)
NATIVE_EX(004E0900)
NATIVE_EX(006B0E40)
NATIVE_EX(00BE7C60)
NATIVE_EX(00AF4570)
NATIVE_EX(0058E5F0)
NATIVE_EX(00509A80)
NATIVE_EX(00862FB0)
NATIVE_EX(00AE51B0)
NATIVE_EX(00915700)
NATIVE_EX(0094C980)
NATIVE_EX(0056F8F0)
NATIVE_EX(008F1D20)
NATIVE_EX(0054AAF0)
NATIVE_EX(0044ECE0)
NATIVE_EX(0050B400)
NATIVE_EX(0051A6E0)
NATIVE_EX(00BE7A70)
NATIVE_EX(00421BB0)
NATIVE_EX(00A42C60)
NATIVE_EX(0084ACF0)
NATIVE_EX(008E22C0)
NATIVE_EX(00A0B8C0)
NATIVE_EX(008DAE60)
NATIVE_EX(0056F880)
NATIVE_EX(00963C00)
NATIVE_EX(00BC7190)
NATIVE_EX(009223F0)
NATIVE_EX(0062E3C0)
NATIVE_EX(00905D80)
NATIVE_EX(00512540)
NATIVE_EX(006AFC40)
NATIVE_EX(0099AEC0)
NATIVE_EX(005137C0)
NATIVE_EX(00940C60)
NATIVE_EX(008B9130)
NATIVE_EX(009813A0)
NATIVE_EX(00642E80)
NATIVE_EX(00405BC0)
NATIVE_EX(007ED900)
NATIVE_EX(005B8EC0)
NATIVE_EX(00903900)
NATIVE_EX(004F43B0)
NATIVE_EX(0094BF50)
NATIVE_EX(005086E0)
NATIVE_EX(00863230)
NATIVE_EX(00C57DD0)
NATIVE_EX(00902470)
NATIVE_EX(0056F5C0)
NATIVE_EX(00BADFA0)
NATIVE_EX(006899C0)
NATIVE_EX(00860330)
NATIVE_EX(004B8920)
NATIVE_EX(00454FB0)
NATIVE_EX(00BAB560)
NATIVE_EX(004179B0)
NATIVE_EX(00A94870)
NATIVE_EX(00A9E9C0)
NATIVE_EX(00C23A20)
NATIVE_EX(00903A40)
NATIVE_EX(00902630)
NATIVE_EX(00A2BB80)
NATIVE_EX(006795D0)
NATIVE_EX(0050F6C0)
NATIVE_EX(00536C10)
NATIVE_EX(004E5570)
NATIVE_EX(00861A80)
NATIVE_EX(00685D30)
NATIVE_EX(0085F3B0)
NATIVE_EX(0049F3A0)
NATIVE_EX(00683310)
NATIVE_EX(008F6C70)
NATIVE_EX(00AF9FB0)
NATIVE_EX(00863130)
NATIVE_EX(00935690)
NATIVE_EX(0061F450)
NATIVE_EX(008F2630)
NATIVE_EX(004114A0)
NATIVE_EX(0059DAA0)
NATIVE_EX(008F2360)
NATIVE_EX(00D0125C)
NATIVE_EX(00A6BA30)
NATIVE_EX(00682C30)
NATIVE_EX(00873420)
NATIVE_EX(00646950)
NATIVE_EX(0089B4D0)
NATIVE_EX(00907110)
NATIVE_EX(00C54460)
NATIVE_EX(008EDB10)
NATIVE_EX(00532CC0)
NATIVE_EX(0040AE20)
NATIVE_EX(00BB85C0)
NATIVE_EX(006576C0)
NATIVE_EX(004EDEB0)
NATIVE_EX(00B9EBC0)
NATIVE_EX(004B1E40)
NATIVE_EX(00B60730)
NATIVE_EX(0093FE20)
NATIVE_EX(00B6FD70)
NATIVE_EX(00AB5980)
NATIVE_EX(007CCB50)
NATIVE_EX(00A2D120)
NATIVE_EX(0080B1E0)
NATIVE_EX(008F6F30)
NATIVE_EX(00957080)
NATIVE_EX(00943F70)
NATIVE_EX(00996330)
NATIVE_EX(006B0180)
NATIVE_EX(008EAEA0)
NATIVE_EX(008C8B10)
NATIVE_EX(00AD96F0)
NATIVE_EX(008E30D0)
NATIVE_EX(00AAF4E0)
NATIVE_EX(00460C60)
NATIVE_EX(00CE5C80)
NATIVE_EX(00AEB190)
NATIVE_EX(00940980)
NATIVE_EX(00A52490)
NATIVE_EX(0096C150)
NATIVE_EX(0050B7E0)
NATIVE_EX(0090FB20)
NATIVE_EX(004ED190)
NATIVE_EX(00405870)
NATIVE_EX(009F1DE0)
NATIVE_EX(00C1F920)
NATIVE_EX(009554D0)
NATIVE_EX(005B9C30)

}  // namespace recomp::gen
