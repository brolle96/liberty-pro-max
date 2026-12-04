// Native versions of hot game functions (src/native_*.cpp): the x86 code
// translated to plain C++ by tools/x86n.py (registers as locals, the
// function's own stack frame a local array, the SSE registers' low lanes
// host floats, no flags but the ones a branch reads), so that it compiles
// to what an ARM compiler would make of the same source. Same operations
// in the same order: the results are the original's bit for bit (checked
// against the x86 code under Unicorn on random inputs).
//
//   GTAIV_NATIVE=0        the lifted originals instead (on by default);
//   GTAIV_NATIVE_OFF=VA,.. the lifted originals of those only.

#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

#include "runtime/lifted.h"
#include "runtime/runtime.h"
#include "runtime/sse.h"
#include "runtime/x87.h"

namespace recomp::gen::native {

template <class T>
inline T Rd(uint32_t va) {
  T v;
  std::memcpy(&v, ::recomp::g_guest_base + va, sizeof v);
  return v;
}
template <class T>
inline void Wr(uint32_t va, T v) {
  std::memcpy(::recomp::g_guest_base + va, &v, sizeof v);
}
template <class T>
inline T FrRd(const uint8_t* f, int off) {
  T v;
  std::memcpy(&v, f + off, sizeof v);
  return v;
}
template <class T>
inline void FrWr(uint8_t* f, int off, T v) {
  std::memcpy(f + off, &v, sizeof v);
}
inline float F(uint32_t u) {
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
inline uint32_t U(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
inline double D64(uint64_t u) {
  double d;
  std::memcpy(&d, &u, 8);
  return d;
}
inline uint64_t U64(double d) {
  uint64_t u;
  std::memcpy(&u, &d, 8);
  return u;
}

// An SSE register's four lanes.
struct V {
  uint32_t l[4];
};

// Bit-exact IEEE-754 packed 128-bit SSE operations using ARM64 NEON.
#if defined(__aarch64__)
[[gnu::always_inline]] inline void VAddPS(V& d, const V& s) {
  float32x4_t a = vreinterpretq_f32_u32(vld1q_u32(d.l));
  float32x4_t b = vreinterpretq_f32_u32(vld1q_u32(s.l));
  vst1q_u32(d.l, vreinterpretq_u32_f32(vaddq_f32(a, b)));
}
[[gnu::always_inline]] inline void VSubPS(V& d, const V& s) {
  float32x4_t a = vreinterpretq_f32_u32(vld1q_u32(d.l));
  float32x4_t b = vreinterpretq_f32_u32(vld1q_u32(s.l));
  vst1q_u32(d.l, vreinterpretq_u32_f32(vsubq_f32(a, b)));
}
[[gnu::always_inline]] inline void VMulPS(V& d, const V& s) {
  float32x4_t a = vreinterpretq_f32_u32(vld1q_u32(d.l));
  float32x4_t b = vreinterpretq_f32_u32(vld1q_u32(s.l));
  vst1q_u32(d.l, vreinterpretq_u32_f32(vmulq_f32(a, b)));
}
[[gnu::always_inline]] inline void VDivPS(V& d, const V& s) {
  float32x4_t a = vreinterpretq_f32_u32(vld1q_u32(d.l));
  float32x4_t b = vreinterpretq_f32_u32(vld1q_u32(s.l));
  vst1q_u32(d.l, vreinterpretq_u32_f32(vdivq_f32(a, b)));
}
[[gnu::always_inline]] inline void VSqrtPS(V& d, const V& s) {
  float32x4_t b = vreinterpretq_f32_u32(vld1q_u32(s.l));
  vst1q_u32(d.l, vreinterpretq_u32_f32(vsqrtq_f32(b)));
}
[[gnu::always_inline]] inline void VMinPS(V& d, const V& s) {
  uint32x4_t au = vld1q_u32(d.l), bu = vld1q_u32(s.l);
  uint32x4_t m = vcltq_f32(vreinterpretq_f32_u32(au), vreinterpretq_f32_u32(bu));
  vst1q_u32(d.l, vbslq_u32(m, au, bu));
}
[[gnu::always_inline]] inline void VMaxPS(V& d, const V& s) {
  uint32x4_t au = vld1q_u32(d.l), bu = vld1q_u32(s.l);
  uint32x4_t m = vcgtq_f32(vreinterpretq_f32_u32(au), vreinterpretq_f32_u32(bu));
  vst1q_u32(d.l, vbslq_u32(m, au, bu));
}
[[gnu::always_inline]] inline void VAndPS(V& d, const V& s) {
  vst1q_u32(d.l, vandq_u32(vld1q_u32(d.l), vld1q_u32(s.l)));
}
[[gnu::always_inline]] inline void VOrPS(V& d, const V& s) {
  vst1q_u32(d.l, vorrq_u32(vld1q_u32(d.l), vld1q_u32(s.l)));
}
[[gnu::always_inline]] inline void VXorPS(V& d, const V& s) {
  vst1q_u32(d.l, veorq_u32(vld1q_u32(d.l), vld1q_u32(s.l)));
}
[[gnu::always_inline]] inline void VAndNPS(V& d, const V& s) {
  vst1q_u32(d.l, vbicq_u32(vld1q_u32(s.l), vld1q_u32(d.l)));
}
[[gnu::always_inline]] inline void VCvtDQ2PS(V& d, const V& s) {
  int32x4_t si = vreinterpretq_s32_u32(vld1q_u32(s.l));
  vst1q_u32(d.l, vreinterpretq_u32_f32(vcvtq_f32_s32(si)));
}
#else
inline void VAddPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = U(F(d.l[i]) + F(s.l[i])); }
inline void VSubPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = U(F(d.l[i]) - F(s.l[i])); }
inline void VMulPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = U(F(d.l[i]) * F(s.l[i])); }
inline void VDivPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = U(F(d.l[i]) / F(s.l[i])); }
inline void VSqrtPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = U(std::sqrt(F(s.l[i]))); }
inline void VMinPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = F(d.l[i]) < F(s.l[i]) ? d.l[i] : s.l[i]; }
inline void VMaxPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = F(d.l[i]) > F(s.l[i]) ? d.l[i] : s.l[i]; }
inline void VAndPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] &= s.l[i]; }
inline void VOrPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] |= s.l[i]; }
inline void VXorPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] ^= s.l[i]; }
inline void VAndNPS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = ~d.l[i] & s.l[i]; }
inline void VCvtDQ2PS(V& d, const V& s) { for (int i = 0; i < 4; i++) d.l[i] = U(float(int32_t(s.l[i]))); }
#endif

inline void XmmIn(const Ctx& c, V& x0, V& x1, V& x2, V& x3, V& x4, V& x5, V& x6, V& x7) {
  V* x[8] = {&x0, &x1, &x2, &x3, &x4, &x5, &x6, &x7};
  for (int i = 0; i < 8; i++) std::memcpy(x[i], c.xmm[i].data(), 16);
}
inline void XmmOut(Ctx& c, const V& x0, const V& x1, const V& x2, const V& x3, const V& x4, const V& x5,
                   const V& x6, const V& x7) {
  const V* x[8] = {&x0, &x1, &x2, &x3, &x4, &x5, &x6, &x7};
  for (int i = 0; i < 8; i++) std::memcpy(c.xmm[i].data(), x[i], 16);
}
inline void XmmLd(const Ctx& c, int i, V& x) { std::memcpy(&x, c.xmm[i].data(), 16); }
inline void XmmSt(Ctx& c, int i, const V& x) { std::memcpy(c.xmm[i].data(), &x, 16); }

// CVTTSS2SI / CVTTPS2DQ: truncated, 0x80000000 for NaN and out of range.
inline uint32_t CvttF2I(float f) {
  if (!(f > -2147483904.0f && f < 2147483648.0f)) return 0x80000000u;
  return uint32_t(int32_t(f));
}

// CVTPS2DQ: round to nearest even, 0x80000000 for NaN and out of range.
inline uint32_t CvtF2I(float f) {
  if (!(f >= -2147483648.0f && f < 2147483648.0f)) return 0x80000000u;
  return uint32_t(int32_t(std::nearbyint(f)));
}

inline V PackSSDW(const V& a, const V& b) {
  auto sat16 = [](int32_t v) -> uint16_t {
    return uint16_t(int16_t(v < -32768 ? -32768 : v > 32767 ? 32767 : v));
  };
  V r;
  r.l[0] = uint32_t(sat16(int32_t(a.l[0]))) | (uint32_t(sat16(int32_t(a.l[1]))) << 16);
  r.l[1] = uint32_t(sat16(int32_t(a.l[2]))) | (uint32_t(sat16(int32_t(a.l[3]))) << 16);
  r.l[2] = uint32_t(sat16(int32_t(b.l[0]))) | (uint32_t(sat16(int32_t(b.l[1]))) << 16);
  r.l[3] = uint32_t(sat16(int32_t(b.l[2]))) | (uint32_t(sat16(int32_t(b.l[3]))) << 16);
  return r;
}

inline V PunpckLWD(const V& a, const V& b) {
  V r;
  r.l[0] = (a.l[0] & 0xFFFFu) | ((b.l[0] & 0xFFFFu) << 16);
  r.l[1] = (a.l[0] >> 16) | (b.l[0] & 0xFFFF0000u);
  r.l[2] = (a.l[1] & 0xFFFFu) | ((b.l[1] & 0xFFFFu) << 16);
  r.l[3] = (a.l[1] >> 16) | (b.l[1] & 0xFFFF0000u);
  return r;
}

// CVTTSD2SI.
inline uint32_t CvttD2I(double d) {
  if (!(d > -2147483649.0 && d < 2147483648.0)) return 0x80000000u;
  return uint32_t(int32_t(d));
}

// A double in an SSE register's lanes 2k, 2k+1.
inline double GetD(const V& v, int k) {
  double d;
  std::memcpy(&d, &v.l[2 * k], 8);
  return d;
}
inline void SetD(V& v, int k, double d) { std::memcpy(&v.l[2 * k], &d, 8); }

// FIST(P) m32 under the control word's rounding; 0x80000000 when out of range.
template <typename XF>
inline int32_t FistX(const Ctx& c, XF f) {
  if (!(f >= XF(-2147483648.0) && f < XF(2147483648.0))) return int32_t(0x80000000u);
  switch ((c.fpu.cw >> 10) & 3u) {
    case 0: return int32_t(std::nearbyint(f));  // the host rounds to nearest even
    case 1: return int32_t(std::floor(f));
    case 2: return int32_t(std::ceil(f));
    default: return int32_t(f);
  }
}
inline int32_t FistF(const Ctx& c, float f) { return FistX<float>(c, f); }

// FISTP m64 under the control word's rounding; 0x8000000000000000 when out of range.
template <typename XF>
inline int64_t Fist64X(const Ctx& c, XF f) {
  if (!(f >= XF(-9223372036854775808.0) && f < XF(9223372036854775808.0)))
    return int64_t(0x8000000000000000ull);
  switch ((c.fpu.cw >> 10) & 3u) {
    case 0: return int64_t(std::nearbyint(f));
    case 1: return int64_t(std::floor(f));
    case 2: return int64_t(std::ceil(f));
    default: return int64_t(f);
  }
}

// FNSTSW's C0, C2, C3 after FCOM of a with b (unordered: all three).
inline uint32_t FcomSw(double a, double b) {
  if (a != a || b != b) return 0x4500u;
  return a < b ? 0x0100u : a == b ? 0x4000u : 0u;
}

// x87 arithmetic after a FLDCW in translated code assumes the control
// word is back at entry precision/nearest (the game's float-to-int conversions set
// truncation only around a FISTP): reported once if it is not.
template <typename XF>
inline void CheckCwX(const Ctx& c, uint32_t va) {
  constexpr uint32_t want = sizeof(XF) == 8 ? 0x0200u : 0x0000u;
  if ((c.fpu.cw & 0x0F00u) != want) {
    static bool said;
    if (!said) {
      said = true;
      std::fprintf(stderr, "gtaiv: native: x87 arithmetic at %08X under control word %04X (want %04X)\n", va, c.fpu.cw, want);
    }
  }
}
inline void CheckCw(const Ctx& c, uint32_t va) { CheckCwX<float>(c, va); }

// Calls out of translated code: to a lifted (or replaced) function, or
// through the dispatcher for an indirect target; a tail call returns for
// the translated function.
extern uint64_t g_disp_lo, g_disp_size;
extern const ::recomp::GuestFn* g_disp_table;
void DispatchSlowInit(Ctx& c, uint32_t target, uint32_t site);
[[gnu::always_inline]] inline void DispatchFast(Ctx& c, uint32_t target, uint32_t site) {
  const uint64_t off = uint64_t(target) - g_disp_lo;
  if (__builtin_expect(off < g_disp_size, 1)) {
    if (const ::recomp::GuestFn fn = g_disp_table[off]) {
      fn(c);
      return;
    }
  }
  DispatchSlowInit(c, target, site);
}
#define CALL_DIRECT(fn, va, nret) fn(c)
#define CALL_TAIL(fn, va) fn(c)
#define CALL_INDIRECT(t, site) ::recomp::gen::native::DispatchFast(c, t, site)

inline bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_NATIVE");
    return !e || *e != '0';
  }();
  return on;
}

// Whether a native version runs for this call: GTAIV_NATIVE on, the
// function not in GTAIV_NATIVE_OFF (a comma-separated list of addresses,
// to bisect), MXCSR as usual and, for a function with x87 arithmetic, the
// FPU at PC=24 or PC=53 with RC=nearest.
bool Enabled(uint32_t va);
// Fast path: when GTAIV_NATIVE=1 (default) and GTAIV_NATIVE_OFF is unset, avoid per-function static init guards.
extern const bool g_fast_all_on;
[[gnu::always_inline]] inline bool Use(Ctx& c, bool enabled, bool x87) {
  if (__builtin_expect(!enabled || (c.mxcsr & 0xFFC0u) != 0x1F80u, 0)) return false;
  if (!x87) return true;
  const uint32_t m = c.fpu.cw & 0x0F00u;
  return m == 0x0000u || m == 0x0200u;
}
[[gnu::always_inline]] inline bool UseFast(Ctx& c, uint32_t va, bool x87) {
  const bool ok = __builtin_expect(g_fast_all_on, 1) ? true : (On() && Enabled(va));
  return Use(c, ok, x87);
}

// A callee's float/double result, left in st0 by it: taken off the x87 model.
// Fast inline path avoids cross-dylib calls into librecomp_x87.dylib for exact normal/zero values.
[[gnu::always_inline]] inline uint32_t X87PopF32(Ctx& c) {
  auto& s = c.fpu;
  const uint8_t top = s.top;
  if (__builtin_expect((s.cw & 0x3Fu) == 0x3Fu && !(s.empty & (1u << top)), 1)) {
    const ::recomp::x87::F80 r = s.r[top];
    const uint32_t exp = r.se & 0x7FFFu;
    if (r.sig == 0 && exp == 0) {
      s.empty |= uint8_t(1u << top);
      s.top = (top + 1u) & 7u;
      s.sw &= ~0x0200u;
      return uint32_t(r.se & 0x8000u) << 16;
    }
    if ((r.sig & 0xFFFFFFFFFFull) == 0 && (r.sig >> 63) == 1) {
      const int e = int(exp) - (16383 - 127);
      if (e >= 1 && e <= 254) {
        s.empty |= uint8_t(1u << top);
        s.top = (top + 1u) & 7u;
        s.sw &= ~0x0200u;
        return (uint32_t(r.se & 0x8000u) << 16) | (uint32_t(e) << 23) | uint32_t((r.sig >> 40) & 0x7FFFFFu);
      }
    }
  }
  const uint32_t v = ::recomp::x87::StoreF32(c.fpu);
  ::recomp::x87::Pop(c.fpu);
  return v;
}
template <typename XF>
[[gnu::always_inline]] inline XF X87PopX(Ctx& c) {
  if constexpr (sizeof(XF) == 8) {
    auto& s = c.fpu;
    const uint8_t top = s.top;
    if (__builtin_expect((s.cw & 0x3Fu) == 0x3Fu && !(s.empty & (1u << top)), 1)) {
      const ::recomp::x87::F80 r = s.r[top];
      const uint32_t exp = r.se & 0x7FFFu;
      if (r.sig == 0 && exp == 0) {
        s.empty |= uint8_t(1u << top);
        s.top = (top + 1u) & 7u;
        s.sw &= ~0x0200u;
        return D64(uint64_t(r.se & 0x8000u) << 48);
      }
      if ((r.sig & 0x7FFull) == 0 && (r.sig >> 63) == 1) {
        const int e = int(exp) - (16383 - 1023);
        if (e >= 1 && e <= 2046) {
          s.empty |= uint8_t(1u << top);
          s.top = (top + 1u) & 7u;
          s.sw &= ~0x0200u;
          return D64((uint64_t(r.se & 0x8000u) << 48) | (uint64_t(e) << 52) | ((r.sig >> 11) & 0xFFFFFFFFFFFFFull));
        }
      }
    }
    const uint64_t v = ::recomp::x87::StoreF64(c.fpu);
    ::recomp::x87::Pop(c.fpu);
    return D64(v);
  } else {
    return F(X87PopF32(c));
  }
}
// This function's float/double result, left in st0 for the caller.
[[gnu::always_inline]] inline void X87PushF32(Ctx& c, uint32_t v) {
  auto& s = c.fpu;
  const uint8_t top = (s.top - 1u) & 7u;
  const uint32_t exp = (v >> 23) & 0xFFu;
  if (__builtin_expect((s.cw & 0x3Fu) == 0x3Fu && (s.empty & (1u << top)) &&
                       ((exp >= 1 && exp <= 254) || (v & 0x7FFFFFFFu) == 0), 1)) {
    ::recomp::x87::F80 r;
    if ((v & 0x7FFFFFFFu) == 0) {
      r.sig = 0;
      r.se = uint16_t((v >> 16) & 0x8000u);
    } else {
      r.sig = (uint64_t(1) << 63) | (uint64_t(v & 0x7FFFFFu) << 40);
      r.se = uint16_t(((v >> 16) & 0x8000u) | (exp + (16383u - 127u)));
    }
    s.r[top] = r;
    s.empty &= uint8_t(~(1u << top));
    s.top = top;
    s.sw &= ~0x0200u;
    return;
  }
  ::recomp::x87::LoadF32(c.fpu, v);
}
template <typename XF>
[[gnu::always_inline]] inline void X87PushX(Ctx& c, XF v) {
  if constexpr (sizeof(XF) == 8) {
    const uint64_t u = U64(double(v));
    auto& s = c.fpu;
    const uint8_t top = (s.top - 1u) & 7u;
    const uint32_t exp = uint32_t((u >> 52) & 0x7FFu);
    if (__builtin_expect((s.cw & 0x3Fu) == 0x3Fu && (s.empty & (1u << top)) &&
                         ((exp >= 1 && exp <= 2046) || (u & 0x7FFFFFFFFFFFFFFFull) == 0), 1)) {
      ::recomp::x87::F80 r;
      if ((u & 0x7FFFFFFFFFFFFFFFull) == 0) {
        r.sig = 0;
        r.se = uint16_t((u >> 48) & 0x8000u);
      } else {
        r.sig = (uint64_t(1) << 63) | ((u & 0xFFFFFFFFFFFFFull) << 11);
        r.se = uint16_t(((u >> 48) & 0x8000u) | (exp + (16383u - 1023u)));
      }
      s.r[top] = r;
      s.empty &= uint8_t(~(1u << top));
      s.top = top;
      s.sw &= ~0x0200u;
      return;
    }
    ::recomp::x87::LoadF64(c.fpu, u);
  } else {
    X87PushF32(c, U(float(v)));
  }
}

}  // namespace recomp::gen::native
