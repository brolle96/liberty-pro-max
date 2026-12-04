// Direct C++ fast-path rewrites for:
//   1. RenderThread shader-pass binding cluster (0040B830 -> 0040B690, 0040B770 -> 0040DF80, 0040DF10, 0040E0E0)
//      and RAGE D3D9 wrapper constant setters (00404680, 00404B60).
//      Handles BOTH direct HLE IDirect3DDevice9* AND RAGE's proxy device (0x010A9938 -> real_dev at 0x010AAAE4),
//      preserving exact command-buffer recording and RAGE shadow-table caching semantics while bypassing
//      Dispatch + CallThunk + guest stack push/pop on ~40,000 D3D9 calls per frame.
//   2. 00A98790: positive angle atan2 [0, 2*pi) on Main thread (eliminates 0.25 ms/frame of softfloat fpatan).
//
// Toggles:
//   GTAIV_D3D9_FAST=0   fall back to lifted code
//   GTAIV_ATAN2_CHECK=1 differential check 00A98790 against lifted code

#pragma clang fp contract(off)

namespace d3d9_fast {

constexpr uint32_t kRageProxyDev = 0x010A9938u;

struct Api {
  void (*set_rs)(uint32_t dev, uint32_t state, uint32_t val) = nullptr;
  void (*set_tex)(uint32_t dev, uint32_t stage, uint32_t tex) = nullptr;
  void (*set_ss)(uint32_t dev, uint32_t stage, uint32_t type, uint32_t val) = nullptr;
  void (*set_vs)(uint32_t dev, uint32_t vs) = nullptr;
  void (*set_ps)(uint32_t dev, uint32_t ps) = nullptr;
  void (*set_vs_f)(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) = nullptr;
  void (*set_ps_f)(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) = nullptr;
  void (*set_vs_i)(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) = nullptr;
  void (*set_vs_b)(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) = nullptr;
  void (*set_ps_i)(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) = nullptr;
  void (*set_ps_b)(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) = nullptr;
  void (*draw_idx)(uint32_t dev, uint32_t prim, int32_t base_v, uint32_t min_v,
                   uint32_t num_v, uint32_t start_idx, uint32_t prim_count) = nullptr;
  bool ok = false;
};

static Api g_api;
static bool g_api_init = false;

static const bool g_enabled = [] {
  const char* e = std::getenv("GTAIV_D3D9_FAST");
  return !e || *e != '0';
}();

static const bool g_atan2_check = [] {
  const char* e = std::getenv("GTAIV_ATAN2_CHECK");
  return e && *e == '1';
}();

static inline bool IsHleDev(uint32_t dev) {
  return dev != 0 && Rd32(dev + 4u) == 0x4D4F4352u;  // 'RCOM' magic
}

// Resolves the real HLE IDirect3DDevice9* behind `dev` (either direct 'RCOM' or RAGE wrapper 0x010A9938).
static inline uint32_t ResolveRealDev(uint32_t dev) {
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t real = Rd32(kRageProxyDev + 0x11ACu);  // 0x010AAAE4
    return IsHleDev(real) ? real : 0u;
  }
  return IsHleDev(dev) ? dev : 0u;
}

static inline bool EnsureApiFor(uint32_t dev) {
  if (__builtin_expect(g_api_init, 1)) return g_api.ok && ResolveRealDev(dev) != 0u;
  g_api_init = true;
  if (!g_enabled) return false;
  auto load = [](const char* sym) { return dlsym(RTLD_DEFAULT, sym); };
  g_api.set_rs   = reinterpret_cast<decltype(g_api.set_rs)>(load("recomp_d3d9_set_rs"));
  g_api.set_tex  = reinterpret_cast<decltype(g_api.set_tex)>(load("recomp_d3d9_set_tex"));
  g_api.set_ss   = reinterpret_cast<decltype(g_api.set_ss)>(load("recomp_d3d9_set_ss"));
  g_api.set_vs   = reinterpret_cast<decltype(g_api.set_vs)>(load("recomp_d3d9_set_vs"));
  g_api.set_ps   = reinterpret_cast<decltype(g_api.set_ps)>(load("recomp_d3d9_set_ps"));
  g_api.set_vs_f = reinterpret_cast<decltype(g_api.set_vs_f)>(load("recomp_d3d9_set_vs_f"));
  g_api.set_ps_f = reinterpret_cast<decltype(g_api.set_ps_f)>(load("recomp_d3d9_set_ps_f"));
  g_api.set_vs_i = reinterpret_cast<decltype(g_api.set_vs_i)>(load("recomp_d3d9_set_vs_i"));
  g_api.set_vs_b = reinterpret_cast<decltype(g_api.set_vs_b)>(load("recomp_d3d9_set_vs_b"));
  g_api.set_ps_i = reinterpret_cast<decltype(g_api.set_ps_i)>(load("recomp_d3d9_set_ps_i"));
  g_api.set_ps_b = reinterpret_cast<decltype(g_api.set_ps_b)>(load("recomp_d3d9_set_ps_b"));
  g_api.draw_idx = reinterpret_cast<decltype(g_api.draw_idx)>(load("recomp_d3d9_draw_idx"));
  g_api.ok = g_api.set_rs && g_api.set_tex && g_api.set_ss && g_api.set_vs && g_api.set_ps &&
             g_api.set_vs_f && g_api.set_ps_f && g_api.set_vs_i && g_api.set_vs_b &&
             g_api.set_ps_i && g_api.set_ps_b && g_api.draw_idx;
  return g_api.ok && ResolveRealDev(dev) != 0u;
}

static inline bool EnsureApi() {
  return EnsureApiFor(Rd32(0x1745630u));
}

// ---- Exact RAGE proxy (0x010A9938) + direct HLE device wrappers ------------

static inline void WrapSetRS(uint32_t dev, uint32_t state, uint32_t val) {
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > 3u, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, 0x304u);
      Wr32(cur + 4u, state);
      Wr32(cur + 8u, val);
      Wr32(kRageProxyDev + 0x11B4u, rem - 3u);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const uint32_t slot = 0x1749A98u + state * 4u;
    if (Rd32(slot) == val) return;
    Wr32(slot, val);
    g_api.set_rs(Rd32(kRageProxyDev + 0x11ACu), state, val);
    return;
  }
  g_api.set_rs(dev, state, val);
}

static inline void WrapSetTex(uint32_t dev, uint32_t stage, uint32_t tex) {
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > 3u, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, 0x305u);
      Wr32(cur + 4u, stage);
      Wr32(cur + 8u, tex);
      Wr32(kRageProxyDev + 0x11B4u, rem - 3u);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const uint32_t slot = 0x174E298u + stage * 4u;
    if (Rd32(slot) == tex) return;
    Wr32(slot, tex);
    g_api.set_tex(Rd32(kRageProxyDev + 0x11ACu), stage, tex);
    return;
  }
  g_api.set_tex(dev, stage, tex);
}

static inline void WrapSetSS(uint32_t dev, uint32_t stage, uint32_t type, uint32_t val) {
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > 4u, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, 0x406u);
      Wr32(cur + 4u, stage);
      Wr32(cur + 8u, type);
      Wr32(cur + 12u, val);
      Wr32(kRageProxyDev + 0x11B4u, rem - 4u);
      Wr32(kRageProxyDev + 0x11B0u, cur + 16u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const uint32_t slot = 0x1749E98u + ((stage << 4) + type) * 4u;
    if (Rd32(slot) == val) return;
    Wr32(slot, val);
    g_api.set_ss(Rd32(kRageProxyDev + 0x11ACu), stage, type, val);
    return;
  }
  g_api.set_ss(dev, stage, type, val);
}

static inline void WrapSetVS(uint32_t dev, uint32_t vs) {
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > 2u, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, 0x201u);
      Wr32(cur + 4u, vs);
      Wr32(kRageProxyDev + 0x11B4u, rem - 2u);
      Wr32(kRageProxyDev + 0x11B0u, cur + 8u);
      // 00404600 falls through to real_dev->SetVertexShader even when recording!
    } else {
      Wr32(kRageProxyDev + 0x11B4u, 0u);
    }
    g_api.set_vs(Rd32(kRageProxyDev + 0x11ACu), vs);
    return;
  }
  g_api.set_vs(dev, vs);
}

static inline void WrapSetPS(uint32_t dev, uint32_t ps) {
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > 2u, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, 0x203u);
      Wr32(cur + 4u, ps);
      Wr32(kRageProxyDev + 0x11B4u, rem - 2u);
      Wr32(kRageProxyDev + 0x11B0u, cur + 8u);
      // 00404AE0 falls through to real_dev->SetPixelShader even when recording!
    } else {
      Wr32(kRageProxyDev + 0x11B4u, 0u);
    }
    g_api.set_ps(Rd32(kRageProxyDev + 0x11ACu), ps);
    return;
  }
  g_api.set_ps(dev, ps);
}

static inline void WrapSetVSF(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) {
  uint8_t* const B = ::recomp::g_guest_base;
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t need = count * 4u + 3u;
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > need, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, ((count << 10) + 0x300u) | 0x0Bu);
      Wr32(cur + 4u, start);
      Wr32(cur + 8u, count);
      if (count) std::memcpy(B + cur + 12u, B + ptr, size_t(count) * 16u);
      Wr32(kRageProxyDev + 0x11B4u, rem - need);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u + count * 16u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const size_t bytes = size_t(count) * 16u;
    if (!bytes) return;
    uint8_t* const sh = B + 0x174FED8u + start * 16u;
    const uint8_t* const src = B + ptr;
    if (std::memcmp(sh, src, bytes) == 0) return;
    std::memcpy(sh, src, bytes);
    g_api.set_vs_f(Rd32(kRageProxyDev + 0x11ACu), start, ptr, count);
    return;
  }
  g_api.set_vs_f(dev, start, ptr, count);
}

static inline void WrapSetPSF(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) {
  uint8_t* const B = ::recomp::g_guest_base;
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t need = count * 4u + 3u;
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > need, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, ((count << 10) + 0x300u) | 0x0Eu);
      Wr32(cur + 4u, start);
      Wr32(cur + 8u, count);
      if (count) std::memcpy(B + cur + 12u, B + ptr, size_t(count) * 16u);
      Wr32(kRageProxyDev + 0x11B4u, rem - need);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u + count * 16u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const size_t bytes = size_t(count) * 16u;
    if (!bytes) return;
    uint8_t* const sh = B + 0x174EED8u + start * 16u;
    const uint8_t* const src = B + ptr;
    if (std::memcmp(sh, src, bytes) == 0) return;
    std::memcpy(sh, src, bytes);
    g_api.set_ps_f(Rd32(kRageProxyDev + 0x11ACu), start, ptr, count);
    return;
  }
  g_api.set_ps_f(dev, start, ptr, count);
}

static inline void WrapSetVSI(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) {
  uint8_t* const B = ::recomp::g_guest_base;
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t need = count * 4u + 3u;
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > need, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, ((count << 10) + 0x300u) | 0x0Cu);
      Wr32(cur + 4u, start);
      Wr32(cur + 8u, count);
      if (count) std::memcpy(B + cur + 12u, B + ptr, size_t(count) * 16u);
      Wr32(kRageProxyDev + 0x11B4u, rem - need);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u + count * 16u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const size_t bytes = size_t(count) * 4u;
    if (!bytes) return;
    uint8_t* const sh = B + 0x1750ED8u + start * 4u;
    const uint8_t* const src = B + ptr;
    if (std::memcmp(sh, src, bytes) == 0) return;
    std::memcpy(sh, src, bytes);
    g_api.set_vs_i(Rd32(kRageProxyDev + 0x11ACu), start, ptr, count);
    return;
  }
  g_api.set_vs_i(dev, start, ptr, count);
}

static inline void WrapSetVSB(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) {
  uint8_t* const B = ::recomp::g_guest_base;
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t need = count + 3u;
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > need, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, (need << 8) | 0x0Du);
      Wr32(cur + 4u, start);
      Wr32(cur + 8u, count);
      if (count) std::memcpy(B + cur + 12u, B + ptr, size_t(count) * 4u);
      Wr32(kRageProxyDev + 0x11B4u, rem - need);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u + count * 4u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const size_t bytes = size_t(count) * 4u;
    if (!bytes) return;
    uint8_t* const sh = B + 0x17512D8u + start * 4u;
    const uint8_t* const src = B + ptr;
    if (std::memcmp(sh, src, bytes) == 0) return;
    std::memcpy(sh, src, bytes);
    g_api.set_vs_b(Rd32(kRageProxyDev + 0x11ACu), start, ptr, count);
    return;
  }
  g_api.set_vs_b(dev, start, ptr, count);
}

static inline void WrapSetPSI(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) {
  uint8_t* const B = ::recomp::g_guest_base;
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t need = count * 4u + 3u;
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > need, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, ((count << 10) + 0x300u) | 0x0Fu);
      Wr32(cur + 4u, start);
      Wr32(cur + 8u, count);
      if (count) std::memcpy(B + cur + 12u, B + ptr, size_t(count) * 16u);
      Wr32(kRageProxyDev + 0x11B4u, rem - need);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u + count * 16u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const size_t bytes = size_t(count) * 4u;
    if (!bytes) return;
    uint8_t* const sh = B + 0x174EAD8u + start * 4u;
    const uint8_t* const src = B + ptr;
    if (std::memcmp(sh, src, bytes) == 0) return;
    std::memcpy(sh, src, bytes);
    g_api.set_ps_i(Rd32(kRageProxyDev + 0x11ACu), start, ptr, count);
    return;
  }
  g_api.set_ps_i(dev, start, ptr, count);
}

static inline void WrapSetPSB(uint32_t dev, uint32_t start, uint32_t ptr, uint32_t count) {
  uint8_t* const B = ::recomp::g_guest_base;
  if (__builtin_expect(dev == kRageProxyDev, 1)) {
    const uint32_t need = count + 3u;
    const uint32_t rem = Rd32(kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > need, 0)) {
      const uint32_t cur = Rd32(kRageProxyDev + 0x11B0u);
      Wr32(cur, (need << 8) | 0x10u);
      Wr32(cur + 4u, start);
      Wr32(cur + 8u, count);
      if (count) std::memcpy(B + cur + 12u, B + ptr, size_t(count) * 4u);
      Wr32(kRageProxyDev + 0x11B4u, rem - need);
      Wr32(kRageProxyDev + 0x11B0u, cur + 12u + count * 4u);
      return;
    }
    Wr32(kRageProxyDev + 0x11B4u, 0u);
    const size_t bytes = size_t(count) * 4u;
    if (!bytes) return;
    uint8_t* const sh = B + 0x174E6D8u + start * 4u;
    const uint8_t* const src = B + ptr;
    if (std::memcmp(sh, src, bytes) == 0) return;
    std::memcpy(sh, src, bytes);
    g_api.set_ps_b(Rd32(kRageProxyDev + 0x11ACu), start, ptr, count);
    return;
  }
  g_api.set_ps_b(dev, start, ptr, count);
}

static inline uint32_t CallThis0(Ctx& c, uint32_t obj, uint32_t voff, uint32_t site) {
  const uint32_t vt = Rd32(obj);
  const uint32_t fn = Rd32(vt + voff);
  c.ecx = obj;
  c.esp -= 4;
  Wr32(c.esp, site + 2);
  native::DispatchFast(c, fn, site);
  return c.eax;
}

static inline void SetVSConstImpl(uint32_t dev, uint32_t start, uint32_t data_ptr, uint32_t type, uint32_t count) {
  if (type == 1) {
    WrapSetVSI(dev, start, data_ptr, 1);
  } else if (type == 7) {
    WrapSetVSB(dev, start, data_ptr, 1);
  } else {
    const uint32_t n = uint32_t(Rd8(0x109FE6Cu + type)) * count;
    WrapSetVSF(dev, start, data_ptr, n);
  }
}

static inline void SetPSConstImpl(uint32_t dev, uint32_t start, uint32_t data_ptr, uint32_t type, uint32_t count) {
  if (type == 1) {
    WrapSetPSI(dev, start, data_ptr, 1);
  } else if (type == 7) {
    WrapSetPSB(dev, start, data_ptr, 1);
  } else {
    const uint32_t n = uint32_t(Rd8(0x109FE6Cu + type)) * count;
    WrapSetPSF(dev, start, data_ptr, n);
  }
}

static inline void BindTexSamplersImpl(Ctx& c, uint32_t texObj, uint32_t overridePairs,
                                       uint32_t stage, int32_t numOverrides) {
  const uint32_t dev = Rd32(0x1745630u);
  if (!texObj) {
    WrapSetTex(dev, stage, 0);
    return;
  }
  CallThis0(c, texObj, 0x10u, 0x40DFB6u);
  const uint32_t dev2 = Rd32(0x1745630u);
  if (dev2) {
    const uint32_t d3dTex = CallThis0(c, texObj, 0x48u, 0x40DFCEu);
    WrapSetTex(dev2, stage, d3dTex);
  }
  uint32_t ss[13];
  std::memcpy(ss, ::recomp::g_guest_base + 0x109FD8Cu, 13 * 4);
  for (int32_t i = 0; i < numOverrides; i++) {
    const uint32_t idx = Rd32(overridePairs + uint32_t(i) * 8u);
    const uint32_t val = Rd32(overridePairs + uint32_t(i) * 8u + 4u);
    if (idx < 13u) ss[idx] = val;
  }
  ss[10] = CallThis0(c, texObj, 0x40u, 0x40E089u) & 0xFFu;
  uint32_t* cache = reinterpret_cast<uint32_t*>(::recomp::g_guest_base + 0x1746000u + stage * 0x34u);
  const uint32_t* d3d_types = reinterpret_cast<const uint32_t*>(::recomp::g_guest_base + 0x1098F5Cu);
  const uint32_t dev3 = Rd32(0x1745630u);
  for (uint32_t k = 0; k < 12u; k++) {
    if (cache[k] != ss[k]) {
      cache[k] = ss[k];
      WrapSetSS(dev3, stage, d3d_types[k], ss[k]);
    }
  }
}

static inline void BindVSImpl(Ctx& c, uint32_t pass, uint32_t vsEntry, uint32_t inst, uint32_t eff) {
  const uint32_t vs = Rd32(vsEntry + 8u);
  if (vs != Rd32(0x1745FBCu)) {
    Wr32(0x1745FBCu, vs);
    WrapSetVS(Rd32(0x1745630u), vs);
  }
  const int32_t count = int32_t(Rd16(pass + 8u));
  if (count <= 0) return;
  const uint32_t pairs = Rd32(pass + 4u);
  const uint32_t types = Rd32(inst + 0x10u);
  const uint32_t vals  = Rd32(inst);
  const uint32_t regs  = Rd32(vsEntry + 4u);
  const uint32_t dev   = Rd32(0x1745630u);
  for (int32_t i = 0; i < count; i++) {
    const uint32_t pIdx   = Rd8(pairs + uint32_t(i) * 2u);
    const uint32_t rIdx   = Rd8(pairs + uint32_t(i) * 2u + 1u);
    const uint32_t arrCnt = Rd8(types + pIdx);
    const uint32_t data   = Rd32(vals + pIdx * 4u);
    if (arrCnt == 0) {
      const uint32_t effArr = Rd32(eff);
      const uint32_t meta = effArr + pIdx * 48u;
      const int32_t nOv = int32_t(Rd8(meta + 2u) >> 1);
      const uint32_t ovPtr = Rd32(meta + 0x18u);
      const uint32_t stage = uint32_t(Rd16(regs + rIdx * 8u + 2u)) + 0x101u;
      BindTexSamplersImpl(c, data, ovPtr, stage, nOv);
    } else {
      const uint32_t regEntry = regs + rIdx * 8u;
      const uint32_t regTy = Rd8(regEntry);
      const uint32_t start = Rd16(regEntry + 2u);
      SetVSConstImpl(dev, start, data, regTy, arrCnt);
    }
  }
}

static inline void BindPSImpl(Ctx& c, uint32_t passSub, uint32_t psEntry, uint32_t inst, uint32_t eff) {
  const uint32_t ps = Rd32(psEntry + 8u);
  if (ps != Rd32(0x1098F58u)) {
    Wr32(0x1098F58u, ps);
    WrapSetPS(Rd32(0x1745630u), ps);
  }
  const int32_t count = int32_t(Rd16(passSub + 8u));
  if (count <= 0) return;
  const uint32_t pairs = Rd32(passSub + 4u);
  const uint32_t types = Rd32(inst + 0x10u);
  const uint32_t vals  = Rd32(inst);
  const uint32_t regs  = Rd32(psEntry + 4u);
  const uint32_t dev   = Rd32(0x1745630u);
  for (int32_t i = 0; i < count; i++) {
    const uint32_t pIdx   = Rd8(pairs + uint32_t(i) * 2u);
    const uint32_t rIdx   = Rd8(pairs + uint32_t(i) * 2u + 1u);
    const uint32_t arrCnt = Rd8(types + pIdx);
    const uint32_t data   = Rd32(vals + pIdx * 4u);
    if (arrCnt == 0) {
      const uint32_t effArr = Rd32(eff);
      const uint32_t meta = effArr + pIdx * 48u;
      const int32_t nOv = int32_t(Rd8(meta + 2u) >> 1);
      const uint32_t ovPtr = Rd32(meta + 0x18u);
      const uint32_t stage = uint32_t(Rd16(regs + rIdx * 8u + 2u));
      BindTexSamplersImpl(c, data, ovPtr, stage, nOv);
    } else {
      const uint32_t regEntry = regs + rIdx * 8u;
      const uint32_t regTy = Rd8(regEntry);
      const uint32_t start = Rd16(regEntry + 2u);
      SetPSConstImpl(dev, start, data, regTy, arrCnt);
    }
  }
}

// 00A98790: positive angle atan2(y, x) in [0, 2*pi), x=[esp+4], y=[esp+8].
template <typename XF>
static inline XF Atan2Pos(float x, float y) {
  if (x == 0.0f && y == 0.0f) return XF(0.0);
  const float ax = (0.0f > x) ? (-0.0f - x) : x;
  const float ay = (0.0f > y) ? (-0.0f - y) : y;
  constexpr float kHalfPi = 1.5707963705062866f;   // 0x3FC90FDB
  constexpr float kPi     = 3.1415927410125732f;   // 0x40490FDB
  constexpr float k3HalPi = 4.7123889923095703f;   // 0x4096CBE4
  constexpr float kTwoPi  = 6.2831854820251465f;   // 0x40C90FDB
  if (ay > ax) {
    if (y > 0.0f) {
      if (x > 0.0f) {
        const XF r = XF(x) / XF(y);
        return XF(kHalfPi) - XF(std::atan(double(r)));
      } else {
        const XF r = (XF(-1.0f) / XF(y)) * XF(x);
        return XF(std::atan(double(r))) + XF(kHalfPi);
      }
    } else {
      if (x > 0.0f) {
        const XF r = (XF(-1.0f) / XF(y)) * XF(x);
        return XF(std::atan(double(r))) + XF(k3HalPi);
      } else {
        const XF r = XF(x) / XF(y);
        return XF(k3HalPi) - XF(std::atan(double(r)));
      }
    }
  } else {
    if (y > 0.0f) {
      if (x > 0.0f) {
        const XF r = XF(y) / XF(x);
        return XF(std::atan(double(r)));
      } else {
        const XF r = (XF(-1.0f) / XF(x)) * XF(y);
        return XF(kPi) - XF(std::atan(double(r)));
      }
    } else {
      if (x > 0.0f) {
        const XF r = (XF(-1.0f) / XF(x)) * XF(y);
        return XF(kTwoPi) - XF(std::atan(double(r)));
      } else {
        const XF r = XF(y) / XF(x);
        return XF(std::atan(double(r))) + XF(kPi);
      }
    }
  }
}

static std::atomic<uint64_t> g_a2_calls{0}, g_a2_diffs{0};

}  // namespace d3d9_fast

// Direct rewrites of RAGE proxy SetVertexShaderConstantF / SetPixelShaderConstantF (stdcall ret 0x10)
void f_00404680_lifted(Ctx& c);
void f_00404680(Ctx& c) {
  const uint32_t dev = Rd32(c.esp + 4u);
  if (!d3d9_fast::EnsureApiFor(dev)) return f_00404680_lifted(c);
  const uint32_t start = Rd32(c.esp + 8u);
  const uint32_t ptr   = Rd32(c.esp + 12u);
  const uint32_t count = Rd32(c.esp + 16u);
  d3d9_fast::WrapSetVSF(dev, start, ptr, count);
  c.eax = 0u;
  c.esp += 20u;
}

void f_00404400_lifted(Ctx& c);
void f_00404400(Ctx& c) {
  const uint32_t dev = Rd32(c.esp + 4u);
  if (!d3d9_fast::EnsureApiFor(dev)) return f_00404400_lifted(c);
  const uint32_t prim       = Rd32(c.esp + 8u);
  const int32_t  base_v     = int32_t(Rd32(c.esp + 12u));
  const uint32_t min_v      = Rd32(c.esp + 16u);
  const uint32_t num_v      = Rd32(c.esp + 20u);
  const uint32_t start_idx  = Rd32(c.esp + 24u);
  const uint32_t prim_count = Rd32(c.esp + 28u);
  if (__builtin_expect(dev == d3d9_fast::kRageProxyDev, 1)) {
    const uint32_t rem = Rd32(d3d9_fast::kRageProxyDev + 0x11B4u);
    if (__builtin_expect(rem > 7u, 0)) {
      const uint32_t cur = Rd32(d3d9_fast::kRageProxyDev + 0x11B0u);
      Wr32(cur, 0x708u);
      Wr32(cur + 4u,  prim);
      Wr32(cur + 8u,  uint32_t(base_v));
      Wr32(cur + 12u, min_v);
      Wr32(cur + 16u, num_v);
      Wr32(cur + 20u, start_idx);
      Wr32(cur + 24u, prim_count);
      Wr32(d3d9_fast::kRageProxyDev + 0x11B4u, rem - 7u);
      Wr32(d3d9_fast::kRageProxyDev + 0x11B0u, cur + 0x1Cu);
      c.eax = 0u;
      c.esp += 32u;
      return;
    }
    Wr32(d3d9_fast::kRageProxyDev + 0x11B4u, 0u);
    d3d9_fast::g_api.draw_idx(Rd32(d3d9_fast::kRageProxyDev + 0x11ACu),
                              prim, base_v, min_v, num_v, start_idx, prim_count);
  } else {
    d3d9_fast::g_api.draw_idx(dev, prim, base_v, min_v, num_v, start_idx, prim_count);
  }
  c.eax = 0u;
  c.esp += 32u;
}

void f_00404B60_lifted(Ctx& c);
void f_00404B60(Ctx& c) {
  const uint32_t dev = Rd32(c.esp + 4u);
  if (!d3d9_fast::EnsureApiFor(dev)) return f_00404B60_lifted(c);
  const uint32_t start = Rd32(c.esp + 8u);
  const uint32_t ptr   = Rd32(c.esp + 12u);
  const uint32_t count = Rd32(c.esp + 16u);
  d3d9_fast::WrapSetPSF(dev, start, ptr, count);
  c.eax = 0u;
  c.esp += 20u;
}

void f_0040E0E0_lifted(Ctx& c);
void f_0040E0E0(Ctx& c) {
  if (!d3d9_fast::EnsureApi()) return f_0040E0E0_lifted(c);
  const uint32_t dev = Rd32(0x1745630u);
  const uint32_t type = Rd32(c.esp + 4u);
  const uint32_t count = Rd32(c.esp + 8u);
  d3d9_fast::SetPSConstImpl(dev, c.edx, c.ecx, type, count);
  c.esp += 4u;
}

void f_0040DF10_lifted(Ctx& c);
void f_0040DF10(Ctx& c) {
  if (!d3d9_fast::EnsureApi()) return f_0040DF10_lifted(c);
  const uint32_t dev = Rd32(0x1745630u);
  const uint32_t type = Rd32(c.esp + 4u);
  const uint32_t count = Rd32(c.esp + 8u);
  d3d9_fast::SetVSConstImpl(dev, c.edx, c.ecx, type, count);
  c.esp += 4u;
}

void f_0040DF80_lifted(Ctx& c);
void f_0040DF80(Ctx& c) {
  if (!d3d9_fast::EnsureApi()) return f_0040DF80_lifted(c);
  const uint32_t stage = Rd32(c.esp + 4u);
  const int32_t numOv  = int32_t(Rd32(c.esp + 8u));
  const uint32_t texObj = c.ecx;
  const uint32_t ovPtr  = c.eax;
  const uint32_t saved_ebx = c.ebx, saved_ebp = c.ebp, saved_esi = c.esi, saved_edi = c.edi;
  d3d9_fast::BindTexSamplersImpl(c, texObj, ovPtr, stage, numOv);
  c.ebx = saved_ebx; c.ebp = saved_ebp; c.esi = saved_esi; c.edi = saved_edi;
  c.esp += 4u;
}

void f_0040B690_lifted(Ctx& c);
void f_0040B690(Ctx& c) {
  if (!d3d9_fast::EnsureApi()) return f_0040B690_lifted(c);
  const uint32_t pass    = Rd32(c.esp + 4u);
  const uint32_t vsEntry = Rd32(c.esp + 8u);
  const uint32_t inst    = Rd32(c.esp + 12u);
  const uint32_t eff     = Rd32(c.esp + 16u);
  const uint32_t saved_ebx = c.ebx, saved_ebp = c.ebp, saved_esi = c.esi, saved_edi = c.edi;
  d3d9_fast::BindVSImpl(c, pass, vsEntry, inst, eff);
  c.ebx = saved_ebx; c.ebp = saved_ebp; c.esi = saved_esi; c.edi = saved_edi;
  c.esp += 20u;
}

void f_0040B770_lifted(Ctx& c);
void f_0040B770(Ctx& c) {
  if (!d3d9_fast::EnsureApi()) return f_0040B770_lifted(c);
  const uint32_t passSub = Rd32(c.esp + 4u);
  const uint32_t eff     = Rd32(c.esp + 8u);
  const uint32_t psEntry = c.edi;
  const uint32_t inst    = c.esi;
  const uint32_t saved_ebx = c.ebx, saved_ebp = c.ebp, saved_esi = c.esi, saved_edi = c.edi;
  d3d9_fast::BindPSImpl(c, passSub, psEntry, inst, eff);
  c.ebx = saved_ebx; c.ebp = saved_ebp; c.esi = saved_esi; c.edi = saved_edi;
  c.esp += 12u;
}

void f_0040B830_lifted(Ctx& c);
void f_0040B830(Ctx& c) {
  if (!d3d9_fast::EnsureApi()) return f_0040B830_lifted(c);
  const uint32_t pass     = c.eax;
  const uint32_t vsArrPtr = Rd32(c.esp + 4u);
  const uint32_t psArrPtr = Rd32(c.esp + 8u);
  const uint32_t inst     = Rd32(c.esp + 12u);
  const uint32_t eff      = Rd32(c.esp + 16u);
  const uint32_t saved_ebx = c.ebx, saved_ebp = c.ebp, saved_esi = c.esi, saved_edi = c.edi;

  const int32_t nRs = int32_t(Rd16(pass + 0x1Cu));
  if (nRs > 0) {
    const uint32_t rsArr = Rd32(pass + 0x18u);
    const uint32_t dev = Rd32(0x1745630u);
    for (int32_t i = 0; i < nRs; i++) {
      const uint32_t idx = Rd32(rsArr + uint32_t(i) * 8u);
      const uint32_t rs  = Rd32(0x10AFA18u + idx * 4u);
      if (rs != 0xFFFFFFFFu) {
        const uint32_t val = Rd32(rsArr + uint32_t(i) * 8u + 4u);
        d3d9_fast::WrapSetRS(dev, rs, val);
      }
    }
  }
  const uint32_t vsEntry = Rd32(vsArrPtr) + Rd32(pass) * 12u;
  d3d9_fast::BindVSImpl(c, pass, vsEntry, inst, eff);
  const uint32_t psEntry = Rd32(psArrPtr) + Rd32(pass + 0xCu) * 12u;
  d3d9_fast::BindPSImpl(c, pass + 0xCu, psEntry, inst, eff);

  c.ebx = saved_ebx; c.ebp = saved_ebp; c.esi = saved_esi; c.edi = saved_edi;
  c.esp += 20u;
}

void f_00A98790_lifted(Ctx& c);
void f_00A98790(Ctx& c) {
  if (!d3d9_fast::g_enabled) return f_00A98790_lifted(c);
  const uint32_t cw = c.fpu.cw;
  const uint32_t mode = cw & 0x0F00u;
  if ((cw & 0x3Fu) != 0x3Fu || (mode != 0x0000u && mode != 0x0200u)) return f_00A98790_lifted(c);
  const float x = native::F(Rd32(c.esp + 4u));
  const float y = native::F(Rd32(c.esp + 8u));
  if (!(x == x) || !(y == y)) return f_00A98790_lifted(c);
  if (d3d9_fast::g_atan2_check) {
    Ctx ref = c;
    f_00A98790_lifted(ref);
    const float want = native::F(::recomp::x87::StoreF32(ref.fpu));
    const float got = (mode == 0x0200u) ? float(d3d9_fast::Atan2Pos<double>(x, y)) : d3d9_fast::Atan2Pos<float>(x, y);
    const uint64_t n = d3d9_fast::g_a2_calls.fetch_add(1, std::memory_order_relaxed) + 1;
    const uint32_t wu = native::U(want), gu = native::U(got);
    if (wu != gu && (std::abs(int32_t(wu) - int32_t(gu)) > 1)) {
      const uint64_t d = d3d9_fast::g_a2_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
      if (d <= 10) WarnF("gtaiv: atan2: diff #%llu (%g,%g) got %08X want %08X\n",
                         static_cast<unsigned long long>(d), x, y, gu, wu);
    }
    if ((n & 0xFFFFF) == 0)
      WarnF("gtaiv: atan2: %llu checked, %llu diffs(>1ulp)\n",
            static_cast<unsigned long long>(n), static_cast<unsigned long long>(d3d9_fast::g_a2_diffs.load()));
  }
  if (mode == 0x0200u) {
    native::X87PushX<double>(c, d3d9_fast::Atan2Pos<double>(x, y));
  } else {
    native::X87PushF32(c, native::U(d3d9_fast::Atan2Pos<float>(x, y)));
  }
  c.esp += 4u;
}
