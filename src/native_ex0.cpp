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

// overridden in d3d9_fast.inc: #include "native/0040DF80.inc"
// overridden in d3d9_fast.inc: #include "native/0040B770.inc"
#include "native/0085DCF0.inc"
#include "native/006909A0.inc"
#include "native/005B8880.inc"
#include "native/0040B660.inc"
#include "native/00467980.inc"
#include "native/00427450.inc"
#include "native/0095EFE0.inc"
#include "native/004610A0.inc"
#include "native/008E97A0.inc"
#include "native/00439AC0.inc"
#include "native/009073C0.inc"
#include "native/00AF4750.inc"
#include "native/0062B1E0.inc"
#include "native/00844E90.inc"
#include "native/00955320.inc"
#include "native/008F3EF0.inc"
#include "native/0088A690.inc"
#include "native/008E4080.inc"
#include "native/00ADC2E0.inc"
#include "native/004E8CC0.inc"
#include "native/00ADC3A0.inc"
#include "native/00689F20.inc"
#include "native/00508510.inc"
#include "native/005A0950.inc"
#include "native/00A6CCF0.inc"
#include "native/00AF6B20.inc"
#include "native/009196C0.inc"
#include "native/00AEA340.inc"
#include "native/007CD340.inc"
#include "native/00904D10.inc"
#include "native/00948330.inc"
#include "native/00C9F450.inc"
#include "native/00455FF0.inc"
#include "native/00A2D500.inc"
#include "native/006488D0.inc"
#include "native/00A6ECB0.inc"
#include "native/00AEB0D0.inc"
#include "native/00BE3F00.inc"
#include "native/00A6D370.inc"
#include "native/005058B0.inc"
#include "native/009B8340.inc"
#include "native/008E0E90.inc"
#include "native/00909070.inc"
#include "native/0056FB10.inc"
#include "native/00570080.inc"
#include "native/00BE86A0.inc"
#include "native/0084A100.inc"
#include "native/0099F920.inc"
#include "native/006B0F30.inc"
#include "native/008DB8F0.inc"
#include "native/008F2330.inc"
#include "native/008E1270.inc"
#include "native/005E2CB0.inc"
#include "native/00649BE0.inc"
#include "native/00C16040.inc"
#include "native/00961880.inc"
#include "native/009EFEE0.inc"
#include "native/008E0C80.inc"
#include "native/00923F90.inc"
#include "native/00AAF7C0.inc"
#include "native/00A1E700.inc"
#include "native/008FC920.inc"
#include "native/0056E420.inc"
#include "native/009024E0.inc"
#include "native/007AF670.inc"
#include "native/00B06480.inc"
#include "native/00495C20.inc"
#include "native/00C60F90.inc"
#include "native/00B03D10.inc"
#include "native/0068CBB0.inc"
#include "native/008859E0.inc"
#include "native/008F6AB0.inc"
#include "native/00964C80.inc"
#include "native/004F1450.inc"
#include "native/00570120.inc"
#include "native/00681310.inc"
#include "native/008E4A20.inc"
#include "native/009FA320.inc"
#include "native/0050A200.inc"
#include "native/00491AA0.inc"
#include "native/00B70900.inc"
#include "native/005325F0.inc"
#include "native/00A6AC00.inc"
#include "native/0050DCE0.inc"
#include "native/007F42D0.inc"
#include "native/0054C1E0.inc"
#include "native/0088E5C0.inc"
#include "native/0056E670.inc"
#include "native/00623EF0.inc"
#include "native/009AAC40.inc"
#include "native/00CB2FF0.inc"
#include "native/008A8EE0.inc"
#include "native/00A1E2D0.inc"
#include "native/004B8900.inc"
#include "native/00534370.inc"
#include "native/0049DEE0.inc"
#include "native/004265F0.inc"
#include "native/008E47A0.inc"
#include "native/004F04C0.inc"
#include "native/008DFDE0.inc"
#include "native/007ABC70.inc"
#include "native/0050DDE0.inc"
#include "native/009B14D0.inc"
#include "native/004E59A0.inc"
#include "native/00548540.inc"
#include "native/00923100.inc"
#include "native/00533350.inc"
#include "native/008A33E0.inc"
#include "native/00AEB870.inc"
#include "native/00BA6880.inc"
#include "native/00625430.inc"
#include "native/0058CC90.inc"
#include "native/0093AC70.inc"
#include "native/00627920.inc"
#include "native/004147E0.inc"
#include "native/00646F40.inc"
#include "native/00658BA0.inc"
#include "native/00658480.inc"
#include "native/00ABE930.inc"
#include "native/00ADC7C0.inc"
#include "native/005A1320.inc"
#include "native/00844F40.inc"
#include "native/006218B0.inc"
#include "native/009EF510.inc"
#include "native/00405B10.inc"
#include "native/004910E0.inc"
#include "native/00426090.inc"
#include "native/009C6360.inc"
#include "native/008DB670.inc"
#include "native/008E6360.inc"
#include "native/00641920.inc"
#include "native/009967F0.inc"
#include "native/0054C0A0.inc"
#include "native/008E4C20.inc"
#include "native/00533B00.inc"
#include "native/004E62E0.inc"
#include "native/005E2C30.inc"
#include "native/006903C0.inc"
#include "native/00A838D0.inc"
#include "native/00955370.inc"
#include "native/004E1AF0.inc"
#include "native/0065A4A0.inc"
#include "native/004A6980.inc"
#include "native/00983550.inc"
#include "native/00A66A90.inc"
#include "native/005316B0.inc"
#include "native/00C9B350.inc"
#include "native/00446140.inc"
#include "native/00517AB0.inc"
#include "native/00A673B0.inc"
#include "native/0040ECD0.inc"
#include "native/00923B20.inc"
#include "native/00595520.inc"
#include "native/0090BB00.inc"
#include "native/00536840.inc"
#include "native/005483B0.inc"
#include "native/00536620.inc"
#include "native/0083DA70.inc"
#include "native/00A6B8C0.inc"
#include "native/00BC8E90.inc"
#include "native/00B394F0.inc"
#include "native/0083AFE0.inc"
#include "native/00911530.inc"
#include "native/009327D0.inc"
#include "native/006B1A70.inc"
#include "native/007FAD90.inc"
#include "native/0093BE20.inc"
#include "native/00932520.inc"
#include "native/008FE540.inc"
#include "native/00CE6120.inc"
#include "native/00ABD5B0.inc"
#include "native/00BE6DD0.inc"
#include "native/0070A210.inc"

#define NATIVE_EX(VA) \
  void f_##VA##_lifted(Ctx& c); \
  void f_##VA(Ctx& c) { \
    if (NativeExOn() && native::UseFast(c, 0x##VA, Native_##VA##_x87)) \
      Native_##VA(c); \
    else \
      f_##VA##_lifted(c); \
  }

// overridden in d3d9_fast.inc: NATIVE_EX(0040DF80)
// overridden in d3d9_fast.inc: NATIVE_EX(0040B770)
NATIVE_EX(0085DCF0)
NATIVE_EX(006909A0)
NATIVE_EX(005B8880)
NATIVE_EX(0040B660)
NATIVE_EX(00467980)
NATIVE_EX(00427450)
NATIVE_EX(0095EFE0)
NATIVE_EX(004610A0)
NATIVE_EX(008E97A0)
NATIVE_EX(00439AC0)
NATIVE_EX(009073C0)
NATIVE_EX(00AF4750)
NATIVE_EX(0062B1E0)
NATIVE_EX(00844E90)
NATIVE_EX(00955320)
NATIVE_EX(008F3EF0)
NATIVE_EX(0088A690)
NATIVE_EX(008E4080)
NATIVE_EX(00ADC2E0)
NATIVE_EX(004E8CC0)
NATIVE_EX(00ADC3A0)
NATIVE_EX(00689F20)
NATIVE_EX(00508510)
NATIVE_EX(005A0950)
NATIVE_EX(00A6CCF0)
NATIVE_EX(00AF6B20)
NATIVE_EX(009196C0)
NATIVE_EX(00AEA340)
NATIVE_EX(007CD340)
NATIVE_EX(00904D10)
NATIVE_EX(00948330)
NATIVE_EX(00C9F450)
NATIVE_EX(00455FF0)
NATIVE_EX(00A2D500)
NATIVE_EX(006488D0)
NATIVE_EX(00A6ECB0)
NATIVE_EX(00AEB0D0)
NATIVE_EX(00BE3F00)
NATIVE_EX(00A6D370)
NATIVE_EX(005058B0)
NATIVE_EX(009B8340)
NATIVE_EX(008E0E90)
NATIVE_EX(00909070)
NATIVE_EX(0056FB10)
NATIVE_EX(00570080)
NATIVE_EX(00BE86A0)
NATIVE_EX(0084A100)
NATIVE_EX(0099F920)
NATIVE_EX(006B0F30)
NATIVE_EX(008DB8F0)
NATIVE_EX(008F2330)
NATIVE_EX(008E1270)
NATIVE_EX(005E2CB0)
NATIVE_EX(00649BE0)
NATIVE_EX(00C16040)
NATIVE_EX(00961880)
NATIVE_EX(009EFEE0)
NATIVE_EX(008E0C80)
NATIVE_EX(00923F90)
NATIVE_EX(00AAF7C0)
NATIVE_EX(00A1E700)
NATIVE_EX(008FC920)
NATIVE_EX(0056E420)
NATIVE_EX(009024E0)
NATIVE_EX(007AF670)
NATIVE_EX(00B06480)
NATIVE_EX(00495C20)
NATIVE_EX(00C60F90)
NATIVE_EX(00B03D10)
NATIVE_EX(0068CBB0)
NATIVE_EX(008859E0)
NATIVE_EX(008F6AB0)
NATIVE_EX(00964C80)
NATIVE_EX(004F1450)
NATIVE_EX(00570120)
NATIVE_EX(00681310)
NATIVE_EX(008E4A20)
NATIVE_EX(009FA320)
NATIVE_EX(0050A200)
NATIVE_EX(00491AA0)
NATIVE_EX(00B70900)
NATIVE_EX(005325F0)
NATIVE_EX(00A6AC00)
NATIVE_EX(0050DCE0)
NATIVE_EX(007F42D0)
NATIVE_EX(0054C1E0)
NATIVE_EX(0088E5C0)
NATIVE_EX(0056E670)
NATIVE_EX(00623EF0)
NATIVE_EX(009AAC40)
NATIVE_EX(00CB2FF0)
NATIVE_EX(008A8EE0)
NATIVE_EX(00A1E2D0)
NATIVE_EX(004B8900)
NATIVE_EX(00534370)
NATIVE_EX(0049DEE0)
NATIVE_EX(004265F0)
NATIVE_EX(008E47A0)
NATIVE_EX(004F04C0)
NATIVE_EX(008DFDE0)
NATIVE_EX(007ABC70)
NATIVE_EX(0050DDE0)
NATIVE_EX(009B14D0)
NATIVE_EX(004E59A0)
NATIVE_EX(00548540)
NATIVE_EX(00923100)
NATIVE_EX(00533350)
NATIVE_EX(008A33E0)
NATIVE_EX(00AEB870)
NATIVE_EX(00BA6880)
NATIVE_EX(00625430)
NATIVE_EX(0058CC90)
NATIVE_EX(0093AC70)
NATIVE_EX(00627920)
NATIVE_EX(004147E0)
NATIVE_EX(00646F40)
NATIVE_EX(00658BA0)
NATIVE_EX(00658480)
NATIVE_EX(00ABE930)
NATIVE_EX(00ADC7C0)
NATIVE_EX(005A1320)
NATIVE_EX(00844F40)
NATIVE_EX(006218B0)
NATIVE_EX(009EF510)
NATIVE_EX(00405B10)
NATIVE_EX(004910E0)
NATIVE_EX(00426090)
NATIVE_EX(009C6360)
NATIVE_EX(008DB670)
NATIVE_EX(008E6360)
NATIVE_EX(00641920)
NATIVE_EX(009967F0)
NATIVE_EX(0054C0A0)
NATIVE_EX(008E4C20)
NATIVE_EX(00533B00)
NATIVE_EX(004E62E0)
NATIVE_EX(005E2C30)
NATIVE_EX(006903C0)
NATIVE_EX(00A838D0)
NATIVE_EX(00955370)
NATIVE_EX(004E1AF0)
NATIVE_EX(0065A4A0)
NATIVE_EX(004A6980)
NATIVE_EX(00983550)
NATIVE_EX(00A66A90)
NATIVE_EX(005316B0)
NATIVE_EX(00C9B350)
NATIVE_EX(00446140)
NATIVE_EX(00517AB0)
NATIVE_EX(00A673B0)
NATIVE_EX(0040ECD0)
NATIVE_EX(00923B20)
NATIVE_EX(00595520)
NATIVE_EX(0090BB00)
NATIVE_EX(00536840)
NATIVE_EX(005483B0)
NATIVE_EX(00536620)
NATIVE_EX(0083DA70)
NATIVE_EX(00A6B8C0)
NATIVE_EX(00BC8E90)
NATIVE_EX(00B394F0)
NATIVE_EX(0083AFE0)
NATIVE_EX(00911530)
NATIVE_EX(009327D0)
NATIVE_EX(006B1A70)
NATIVE_EX(007FAD90)
NATIVE_EX(0093BE20)
NATIVE_EX(00932520)
NATIVE_EX(008FE540)
NATIVE_EX(00CE6120)
NATIVE_EX(00ABD5B0)
NATIVE_EX(00BE6DD0)
NATIVE_EX(0070A210)

}  // namespace recomp::gen
