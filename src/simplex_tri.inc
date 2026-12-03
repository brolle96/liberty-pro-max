// Readable C++ for btVoronoiSimplexSolver::closestPtPointTriangle (005B10C0).
//
// Computes the closest point on triangle (a, b, c) to the origin (0, 0, 0)
// using Ericson's Voronoi region test (7 regions: A, B, AB, C, AC, BC, ABC).
//
// In the chase profile (prof-r), 005B10C0 + its tiny vector helpers (00413680
// Dot, 004134C0 Copy, 004136D0 Negate, 00413530 Sub, 00504C30 Madd) account
// for ~17% of f_004F17C0 (narrowphase collision) because each vector op was a
// full recomp::Ctx call across 37 call sites.
//
// Controls:
//   GTAIV_SIMPLEX=0   always run Native_005B10C0 (x86n baseline)
//   GTAIV_SIMPLEX=1   (default) run the readable C++ implementation
//   GTAIV_SIMPLEX_CHECK=1  also run Native_005B10C0 on every call and verify
//                          bit-for-bit equality of the 48-byte result + al.

namespace simplex_tri {

bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_SIMPLEX");
    return !e || *e != '0';
  }();
  return on;
}

bool Check() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_SIMPLEX_CHECK");
    return e && *e == '1';
  }();
  return on;
}

std::atomic<uint64_t> g_calls{0}, g_diffs{0}, g_fallbacks{0};

int X87Mode(const Ctx& c) {
  const uint32_t cw = c.fpu.cw;
  if ((cw & 0x3Fu) != 0x3Fu) return 0;
  if (((cw >> 10) & 3u) != 0) return 0;
  const uint32_t pc = (cw >> 8) & 3u;
  return pc == 0 ? 24 : pc == 2 ? 53 : 0;
}

struct Vec3 {
  float x, y, z;
};

// Matches 00413680: ((u.z * v.z) + (u.y * v.y)) + (u.x * v.x) in x87 T.
template <typename T>
inline float Dot(const Vec3& u, const Vec3& v) {
  return static_cast<float>((T(u.z) * T(v.z) + T(u.y) * T(v.y)) + T(u.x) * T(v.x));
}

inline Vec3 Sub(const Vec3& a, const Vec3& b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Vec3 Neg(const Vec3& a, float zero) {
  return {zero - a.x, zero - a.y, zero - a.z};
}

inline Vec3 Madd(const Vec3& base, const Vec3& dir, float s) {
  return {dir.x * s + base.x, dir.y * s + base.y, dir.z * s + base.z};
}

template <typename T>
void Solve(const float* a_ptr, const float* b_ptr, const float* c_ptr, uint32_t res_va) {
  using namespace ::recomp::gen::native;

  const Vec3 a{a_ptr[0], a_ptr[1], a_ptr[2]};
  const Vec3 b{b_ptr[0], b_ptr[1], b_ptr[2]};
  const Vec3 c{c_ptr[0], c_ptr[1], c_ptr[2]};

  const float zero = Rd<float>(0xE5499Cu);
  const float neg_zero = Rd<float>(0xEDF3A8u);
  const float one = Rd<float>(0xE52BD0u);
  const uint32_t used_true = Rd<uint32_t>(0x1752530u);

  float* res_closest = reinterpret_cast<float*>(GPtr(res_va));
  uint32_t* res_used = reinterpret_cast<uint32_t*>(GPtr(res_va + 0x10u));
  float* res_bary = reinterpret_cast<float*>(GPtr(res_va + 0x20u));

  // Clear used-vertex mask (00409070).
  res_used[0] = 0;
  res_used[1] = 0;
  res_used[2] = 0;
  res_used[3] = 0;

  const Vec3 ab = Sub(b, a);
  const Vec3 ac = Sub(c, a);
  const Vec3 ap = Neg(a, neg_zero);
  const float d1 = Dot<T>(ab, ap);
  const float d2 = Dot<T>(ac, ap);

  // Region A
  if (zero >= d1 && zero >= d2) {
    std::memcpy(res_closest, a_ptr, 16);
    res_used[0] = used_true;
    res_bary[0] = 1.0f;
    res_bary[1] = 0.0f;
    res_bary[2] = 0.0f;
    res_bary[3] = 0.0f;
    return;
  }

  // Region B
  const Vec3 bp = Neg(b, neg_zero);
  const float d3 = Dot<T>(ab, bp);
  const float d4 = Dot<T>(ac, bp);
  if (d3 >= zero && d3 >= d4) {
    std::memcpy(res_closest, b_ptr, 16);
    res_used[1] = used_true;
    res_bary[0] = 0.0f;
    res_bary[1] = 1.0f;
    res_bary[2] = 0.0f;
    res_bary[3] = 0.0f;
    return;
  }

  // Region AB
  const float vc = d1 * d4 - d3 * d2;
  if (zero >= vc && d1 >= zero && zero >= d3) {
    const float v = d1 / (d1 - d3);
    const Vec3 p = Madd(a, ab, v);
    res_closest[0] = p.x;
    res_closest[1] = p.y;
    res_closest[2] = p.z;
    res_used[0] = used_true;
    res_used[1] = used_true;
    res_bary[0] = one - v;
    res_bary[1] = v;
    res_bary[2] = 0.0f;
    res_bary[3] = 0.0f;
    return;
  }

  // Region C
  const Vec3 cp = Neg(c, neg_zero);
  const float d5 = Dot<T>(ab, cp);
  const float d6 = Dot<T>(ac, cp);
  if (d6 >= zero && d6 >= d5) {
    std::memcpy(res_closest, c_ptr, 16);
    res_used[2] = used_true;
    res_bary[0] = 0.0f;
    res_bary[1] = 0.0f;
    res_bary[2] = 1.0f;
    res_bary[3] = 0.0f;
    return;
  }

  // Region AC
  const float vb = d5 * d2 - d1 * d6;
  if (zero >= vb && d2 >= zero && zero >= d6) {
    const float w = d2 / (d2 - d6);
    const Vec3 p = Madd(a, ac, w);
    res_closest[0] = p.x;
    res_closest[1] = p.y;
    res_closest[2] = p.z;
    res_used[0] = used_true;
    res_used[2] = used_true;
    res_bary[0] = one - w;
    res_bary[1] = 0.0f;
    res_bary[2] = w;
    res_bary[3] = 0.0f;
    return;
  }

  // Region BC
  const float va = d3 * d6 - d5 * d4;
  if (zero >= va && (d4 - d3) >= zero && (d5 - d6) >= zero) {
    const float d43 = d4 - d3;
    const float w = d43 / (d43 + (d5 - d6));
    const Vec3 bc = Sub(c, b);
    const Vec3 p = Madd(b, bc, w);
    res_closest[0] = p.x;
    res_closest[1] = p.y;
    res_closest[2] = p.z;
    res_used[1] = used_true;
    res_used[2] = used_true;
    res_bary[0] = 0.0f;
    res_bary[1] = one - w;
    res_bary[2] = w;
    res_bary[3] = 0.0f;
    return;
  }

  // Region ABC (face interior)
  const float denom = one / ((va + vb) + vc);
  const float v = vb * denom;
  const float w = vc * denom;
  const Vec3 p0 = Madd(a, ab, v);
  const Vec3 p = Madd(p0, ac, w);
  res_closest[0] = p.x;
  res_closest[1] = p.y;
  res_closest[2] = p.z;
  res_used[0] = used_true;
  res_used[1] = used_true;
  res_used[2] = used_true;
  res_bary[0] = (one - v) - w;
  res_bary[1] = v;
  res_bary[2] = w;
  res_bary[3] = 0.0f;
}

bool ClosestPtPointTriangle(Ctx& c) {
  using namespace ::recomp::gen::native;

  const int mode = X87Mode(c);
  if (mode == 0) {
    g_fallbacks.fetch_add(1, std::memory_order_relaxed);
    return false;
  }

  const uint32_t a_va = Rd<uint32_t>(c.esp + 4u);
  const uint32_t b_va = Rd<uint32_t>(c.esp + 8u);
  const uint32_t c_va = Rd<uint32_t>(c.esp + 12u);
  const uint32_t res_va = Rd<uint32_t>(c.esp + 16u);

  const float* a_ptr = reinterpret_cast<const float*>(GPtr(a_va));
  const float* b_ptr = reinterpret_cast<const float*>(GPtr(b_va));
  const float* c_ptr = reinterpret_cast<const float*>(GPtr(c_va));

  if (mode == 24) {
    Solve<float>(a_ptr, b_ptr, c_ptr, res_va);
  } else {
    Solve<double>(a_ptr, b_ptr, c_ptr, res_va);
  }

  c.eax = (c.eax & ~0xFFu) | 1u;
  c.esp += 4u;
  return true;
}

}  // namespace simplex_tri

void f_005B10C0_lifted(Ctx& c);
void f_005B10C0(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x005B10C0);
  if (!native::Use(c, native_on, Native_005B10C0_x87)) {
    f_005B10C0_lifted(c);
    return;
  }
  if (!simplex_tri::On()) {
    Native_005B10C0(c);
    return;
  }

  if (__builtin_expect(!simplex_tri::Check(), 1)) {
    if (!simplex_tri::ClosestPtPointTriangle(c)) {
      Native_005B10C0(c);
    }
    return;
  }

  // Differential check mode (GTAIV_SIMPLEX_CHECK=1).
  using namespace ::recomp::gen::native;
  const uint32_t res_va = Rd<uint32_t>(c.esp + 16u);
  Ctx ref_ctx = c;
  uint32_t orig_res[12];
  std::memcpy(orig_res, GPtr(res_va), sizeof(orig_res));

  if (!simplex_tri::ClosestPtPointTriangle(c)) {
    Native_005B10C0(c);
    return;
  }

  uint32_t got_res[12];
  std::memcpy(got_res, GPtr(res_va), sizeof(got_res));
  const uint32_t got_al = c.eax & 0xFFu;

  std::memcpy(GPtr(res_va), orig_res, sizeof(orig_res));
  Native_005B10C0(ref_ctx);

  uint32_t ref_res[12];
  std::memcpy(ref_res, GPtr(res_va), sizeof(ref_res));
  const uint32_t ref_al = ref_ctx.eax & 0xFFu;

  const bool differs = (got_al != ref_al) || (std::memcmp(got_res, ref_res, sizeof(got_res)) != 0);
  std::memcpy(GPtr(res_va), got_res, sizeof(got_res));

  const uint64_t n = simplex_tri::g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (differs) {
    const uint64_t d = simplex_tri::g_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
    if (d <= 20) {
      WarnF("gtaiv: simplex: diff #%llu al %u vs %u closest (%08X,%08X,%08X) vs (%08X,%08X,%08X)\n",
            static_cast<unsigned long long>(d), got_al, ref_al,
            got_res[0], got_res[1], got_res[2], ref_res[0], ref_res[1], ref_res[2]);
    }
  }
  if ((n & 0x3FFFFu) == 0) {
    WarnF("gtaiv: simplex: %llu checked, %llu diffs, %llu fallbacks\n",
          static_cast<unsigned long long>(n),
          static_cast<unsigned long long>(simplex_tri::g_diffs.load()),
          static_cast<unsigned long long>(simplex_tri::g_fallbacks.load()));
  }
}
