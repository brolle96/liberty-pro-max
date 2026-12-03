// Readable C for three small routines that pack rotations into 32 bits,
// hot in the chase (2.2 ms of the main thread's frame, 2026-12-02 profile:
// they run for every car and person the game records each frame).
//
//   00C94DC0  Quantize(v, lo, hi), bits in cl: v clamped to [lo, hi], then
//             trunc(((v - lo) / (hi - lo) + 0.5 / N) * N), N = 2^bits - 1,
//             in x87 arithmetic under the thread's control word, the
//             truncation by a control word set to chop (fnstcw/fldcw)
//   00C94E80  the same, the truncation by the CRT's _ftol2 (also chop)
//   00C94F40  PackQuaternion(const float q[4]): q normalised; the
//             component largest in magnitude dropped (its index in bits
//             30-31) after the sign is made positive; the other three, in
//             [-1/sqrt2, 1/sqrt2], quantized to 10 bits each (bits 20-29,
//             10-19, 0-9)
//
// The x87 steps are done in float when the control word says PC=24 and
// round-to-nearest (the game's main thread: D3D's 007F), in double for
// PC=53 and round-to-nearest; any other control word, or unmasked
// exceptions, goes to the lifted code. GTAIV_QPACK=0: always the lifted
// code (A/B). GTAIV_QPACK_CHECK=1: each call also runs the lifted code on
// the same inputs and counts the results that differ (logged).

// The x86 code rounds each multiply and add on its own: no fused multiply-add
// (clang contracts a += b * c into one by default, which differed by an ulp).
#pragma clang fp contract(off)

namespace qpack {

// GTAIV_QPACK=0 off, =alt: off in the chase's odd passes, on in its even
// ones (A/B in turns), otherwise on.
bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_QPACK");
    return !e || *e != '0';
  }();
  return on;
}

bool Check() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_QPACK_CHECK");
    return e && *e == '1';
  }();
  return on;
}

std::atomic<uint64_t> g_calls{0}, g_diffs{0}, g_fallbacks{0};

void Count(bool differs) {
  const uint64_t n = g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (differs) {
    const uint64_t d = g_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
    if (d <= 20) WarnF("gtaiv: qpack: result differs from the lifted code (%llu so far)\n",
                       static_cast<unsigned long long>(d));
  }
  if ((n & 0xFFFFF) == 0)
    WarnF("gtaiv: qpack: %llu checked, %llu differ, %llu to the lifted code\n", static_cast<unsigned long long>(n),
          static_cast<unsigned long long>(g_diffs.load()), static_cast<unsigned long long>(g_fallbacks.load()));
}

float F(uint32_t bits) {
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}

// The x87 mode the code can stand in for: 24 (float), 53 (double), 0 none.
int Mode(const Ctx& c) {
  const uint32_t cw = c.fpu.cw;
  if ((cw & 0x3F) != 0x3F) return 0;      // an exception unmasked
  if (((cw >> 10) & 3) != 0) return 0;    // rounding other than nearest
  const uint32_t pc = (cw >> 8) & 3;
  return pc == 0 ? 24 : pc == 2 ? 53 : 0;
}

// fistp m64 with chop, the low 32 bits (integer indefinite: 0).
template <typename T>
uint32_t TruncLow32(T p) {
  if (!(p > T(-9223372036854775808.0)) || !(p < T(9223372036854775808.0))) return 0;
  return uint32_t(uint64_t(int64_t(p)));
}

// Quantize in the arithmetic T (float: PC=24, double: PC=53).
template <typename T>
uint32_t Quantize(float v, float lo, float hi, uint32_t bits) {
  // The SSE clamps (comiss): unordered compares clamp nothing.
  if (lo > v) v = lo;
  else if (v > hi) v = hi;
  const T n = T(int32_t((1u << (bits & 31)) - 1u));  // fild: exact
  T t = T(v) - T(lo);
  t = t / (T(hi) - T(lo));
  const T k = T(0.5) / n;
  const T p = (t + k) * n;
  return TruncLow32(p);
}

uint32_t QuantizeFor(int mode, float v, float lo, float hi, uint32_t bits) {
  return mode == 24 ? Quantize<float>(v, lo, hi, bits) : Quantize<double>(v, lo, hi, bits);
}

}  // namespace qpack

void f_00C94DC0_lifted(Ctx& c);
void f_00C94E80_lifted(Ctx& c);
void f_00C94F40_lifted(Ctx& c);

// The lifted code on the same state, its eax; the state put back.
uint32_t LiftedResult(Ctx& c, void (*fn)(Ctx&)) {
  Ctx saved = c;
  fn(c);
  const uint32_t r = c.eax;
  c = saved;
  return r;
}

void QuantizeHook(Ctx& c, void (*lifted)(Ctx&)) {
  const int mode = qpack::Mode(c);
  if (!qpack::On() || !mode) {
    if (mode == 0) qpack::g_fallbacks.fetch_add(1, std::memory_order_relaxed);
    return lifted(c);
  }
  const float v = qpack::F(Rd32(c.esp + 4)), lo = qpack::F(Rd32(c.esp + 8)), hi = qpack::F(Rd32(c.esp + 12));
  const uint32_t r = qpack::QuantizeFor(mode, v, lo, hi, c.ecx & 0xFF);
  if (qpack::Check()) {
    const uint32_t want = LiftedResult(c, lifted);
    if (want != r)
      WarnF("gtaiv: qpack: quantize %08X %08X %08X bits %u mode %d: %u, lifted %u\n", Rd32(c.esp + 4),
            Rd32(c.esp + 8), Rd32(c.esp + 12), c.ecx & 0xFF, mode, r, want);
    qpack::Count(want != r);
  }
  c.eax = r;
  c.esp += 4;  // ret (cdecl: the caller pops the arguments)
}

void f_00C94DC0(Ctx& c) { QuantizeHook(c, f_00C94DC0_lifted); }
void f_00C94E80(Ctx& c) { QuantizeHook(c, f_00C94E80_lifted); }

void f_00C94F40(Ctx& c) {
  const int mode = qpack::Mode(c);
  if (!qpack::On() || !mode) {
    if (mode == 0) qpack::g_fallbacks.fetch_add(1, std::memory_order_relaxed);
    return f_00C94F40_lifted(c);
  }
  const uint32_t q = Rd32(c.esp + 4);
  const float x = qpack::F(Rd32(q)), y = qpack::F(Rd32(q + 4)), z = qpack::F(Rd32(q + 8)), w = qpack::F(Rd32(q + 12));
  // SSE, in the code's order: w*w + z*z + y*y + x*x.
  float ss = w * w;
  ss += z * z;
  ss += y * y;
  ss += x * x;
  const float inv = ss == 0.0f ? 0.0f : 1.0f / std::sqrt(ss);  // NaN: 1/sqrt(NaN)
  float e[4] = {inv * x, inv * y, inv * z, inv * w};
  // |v| as the code makes it: -0.0 - v when 0 > v.
  auto mag = [](float v) { return 0.0f > v ? -0.0f - v : v; };
  uint32_t idx = 0;
  float best = mag(e[0]), sel = e[0];
  for (uint32_t i = 1; i < 4; i++) {
    const float m = mag(e[i]);
    if (m > best) {
      idx = i;
      sel = e[i];
      best = m;
    }
  }
  if ((sel > 0.0f) != (best > 0.0f))
    for (float& v : e) v = -0.0f - v;
  float rest[3];
  for (uint32_t i = 0, j = 0; i < 4; i++)
    if (i != idx) rest[j++] = e[i];
  const float r = 1.0f / float(std::sqrt(2.0));  // cvtsd2ss(sqrt(2.0)), divss
  const float lo = -0.0f - r;
  const uint32_t a = qpack::QuantizeFor(mode, rest[0], lo, r, 10), b = qpack::QuantizeFor(mode, rest[1], lo, r, 10),
                 d = qpack::QuantizeFor(mode, rest[2], lo, r, 10);
  const uint32_t edx = idx << 30 | a << 20 | b << 10;
  const uint32_t result = edx | d;
  if (qpack::Check()) {
    const uint32_t want = LiftedResult(c, f_00C94F40_lifted);
    if (want != result)
      WarnF("gtaiv: qpack: pack %08X %08X %08X %08X mode %d: %08X, lifted %08X\n", Rd32(q), Rd32(q + 4),
            Rd32(q + 8), Rd32(q + 12), mode, result, want);
    qpack::Count(want != result);
  }
  c.eax = result;
  c.edx = edx;
  c.ecx = 10;
  c.esp += 4;  // ret
}

// The replay recorder's frame (007E9520, called by CReplayMgr::Process at
// 007EB4FD): what the Video Editor keeps. Off by default (Richard doesn't
// use the Video Editor, 2026-12-02; in turns it took the slowest 1% of
// frames from 51-54 ms to 37-42 ms). GTAIV_REPLAY_REC=1 records again,
// =alt records in the chase's even passes only (A/B in turns).
void f_007E9520(Ctx& c);
void hook_007EB4FD(Ctx& c) {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_REPLAY_REC");
    return e && *e == '1';
  }();
  if (!on) return;
  c.esp -= 4;  // call 007E9520: its return address, which its ret pops
  Wr32(c.esp, 0x007EB502u);
  f_007E9520(c);
}
