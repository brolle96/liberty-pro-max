// Readable C++ (+ ARM64 NEON) for RAGE RMPTFX keyframe & evolution evaluation:
//   00683E70  ptxKeyframe::Query          (0.96 ms RMPTFX + 0.44 ms Render = 1.40 ms/frame self)
//   0067C380  ptxEvolutionList::Apply     (1.01 ms RMPTFX + 0.39 ms Render = 1.40 ms/frame self)
//   0067BAD0  ptxEvolutionList::BlendFull (0.17 ms RMPTFX, inlined into 0067C380)
//   00684830  ptxKeyframeProp::Query      (0.08 ms RMPTFX)
//
// Together these account for ~3.05 ms/frame of pure self-time across RMPTFX
// Update and RenderThread. Over 90% of calls to 0067C380 only test one bit in
// evoList->bitmask and return immediately, so inlining that check into
// 00683E70/00684830 and using 4-wide NEON (no FMA, exact IEEE-754 float32)
// removes millions of recomp::Ctx transitions per second.
//
// Controls:
//   GTAIV_PTX=0   always run Native_00683E70 / Native_0067C380 / Native_00684830
//   GTAIV_PTX=1   (default) run the readable C++/NEON implementation
//   GTAIV_PTX_CHECK=1  also run the x86n baseline on every call and verify
//                      bit-for-bit equality of out[0..3].

namespace ptx_keyframe {

inline bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_PTX");
    return !e || *e != '0';
  }();
  return on;
}

inline bool Check() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_PTX_CHECK");
    return e && *e == '1';
  }();
  return on;
}

std::atomic<uint64_t> g_calls{0}, g_diffs{0}, g_mode_fallbacks{0};

#if defined(__aarch64__)
inline float32x4_t EvalKeyframeNeon(const uint8_t* kf_ptr, float t) {
  using namespace ::recomp::gen::native;
  const int32_t num_keys = static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(kf_ptr + 0x1C));
  const uint32_t keys_va = *reinterpret_cast<const uint32_t*>(kf_ptr + 0x18);
  const uint8_t* keys = GPtr(keys_va);

  int32_t idx = 1;
  while (idx < num_keys) {
    const float kt = *reinterpret_cast<const float*>(keys + idx * 48);
    if (!(kt < t)) break;  // comiss t, kt; jae
    ++idx;
  }
  const float* entry = reinterpret_cast<const float*>(keys + (idx - 1) * 48);
  const float32x4_t vdt = vdupq_n_f32(t - entry[0]);
  const float32x4_t vval = vld1q_f32(entry + 4);    // +0x10..0x1C
  const float32x4_t vslope = vld1q_f32(entry + 8);  // +0x20..0x2C
  return vaddq_f32(vmulq_f32(vslope, vdt), vval);
}

// Applies evolution list in-place to `val`. Returns false if blend mode is
// 0, 2, or 3 (caller should fall back to Native_0067C380).
inline bool ApplyEvolutionNeon(uint32_t evo_list_va, uint32_t group_idx, uint32_t prop_id,
                               float t, uint32_t evo_weights_va, float32x4_t& val) {
  using namespace ::recomp::gen::native;
  const uint8_t* evo_list = GPtr(evo_list_va);
  const int32_t bit = static_cast<int32_t>(prop_id + group_idx * 40u);
  const uint32_t mask_word = *reinterpret_cast<const uint32_t*>(evo_list + 0x10 + (bit >> 5) * 4);
  if ((mask_word & (1u << (bit & 31))) == 0) return true;

  const uint32_t modes_arr_va = *reinterpret_cast<const uint32_t*>(evo_list + 0x8);
  const uint32_t group_modes_va = Rd<uint32_t>(modes_arr_va + group_idx * 8u);
  const uint32_t mode = Rd<uint8_t>(group_modes_va + prop_id);
  if (mode > 3u) return true;
  if (mode != 1u) {
    g_mode_fallbacks.fetch_add(1, std::memory_order_relaxed);
    return false;
  }

  // BlendFull (0067BAD0, mode == 1).
  const int32_t num_evos = static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(evo_list + 0x4));
  const uint32_t evos_va = *reinterpret_cast<const uint32_t*>(evo_list);
  const uint32_t* evos = reinterpret_cast<const uint32_t*>(GPtr(evos_va));
  const float* weights = reinterpret_cast<const float*>(GPtr(evo_weights_va));

  const float32x4_t base = val;
  float32x4_t acc = vdupq_n_f32(0.0f);

  for (int32_t i = 0; i < num_evos; ++i) {
    const float w = weights[i];
    if (!(w > 0.0f)) continue;
    const uint8_t* evo = GPtr(evos[i]);
    const int32_t evo_groups = static_cast<int32_t>(*reinterpret_cast<const uint16_t*>(evo + 0x8));
    if (static_cast<int32_t>(group_idx) >= evo_groups) continue;
    const uint32_t group_arr_va = *reinterpret_cast<const uint32_t*>(evo + 0x4);
    const uint32_t prop_list_va = Rd<uint32_t>(group_arr_va + group_idx * 4u);
    if (!prop_list_va) continue;
    const uint8_t* prop_list = GPtr(prop_list_va);
    const int8_t slot = static_cast<int8_t>(prop_list[prop_id]);
    if (slot < 0) continue;
    const uint32_t kf_arr_va = *reinterpret_cast<const uint32_t*>(prop_list + 0x28);
    const uint32_t kf_va = Rd<uint32_t>(kf_arr_va + static_cast<uint32_t>(static_cast<int32_t>(slot)) * 4u);
    const float32x4_t evo_val = EvalKeyframeNeon(GPtr(kf_va), t);
    const float32x4_t diff = vsubq_f32(evo_val, base);
    acc = vaddq_f32(vmulq_f32(diff, vdupq_n_f32(w)), acc);
  }
  val = vaddq_f32(acc, base);
  return true;
}

// Helper for 00683E70 (group_idx=3, prop_id at kf_va+0x28)
inline bool QueryKfGroup3Neon(uint32_t kf_va, float t, uint32_t evo_list_va,
                              uint32_t evo_weights_va, float32x4_t& out) {
  using namespace ::recomp::gen::native;
  float32x4_t val = EvalKeyframeNeon(GPtr(kf_va), t);
  if (evo_list_va) {
    const uint32_t prop_id = Rd<uint32_t>(kf_va + 0x28u);
    if (!ApplyEvolutionNeon(evo_list_va, 3u, prop_id, t, evo_weights_va, val)) return false;
  }
  out = val;
  return true;
}
#endif

void RecordCheck(bool differs, const char* tag, const uint32_t got[4], const uint32_t ref[4]) {
  const uint64_t n = g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (differs) {
    const uint64_t d = g_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
    if (d <= 20) {
      WarnF("gtaiv: ptx: %s diff #%llu got (%08X,%08X,%08X,%08X) vs ref (%08X,%08X,%08X,%08X)\n",
            tag, static_cast<unsigned long long>(d),
            got[0], got[1], got[2], got[3], ref[0], ref[1], ref[2], ref[3]);
    }
  }
  if ((n & 0xFFFFFu) == 0) {
    WarnF("gtaiv: ptx: %llu checked, %llu diffs, %llu mode fallbacks\n",
          static_cast<unsigned long long>(n),
          static_cast<unsigned long long>(g_diffs.load()),
          static_cast<unsigned long long>(g_mode_fallbacks.load()));
  }
}

}  // namespace ptx_keyframe

void f_0067C380_lifted(Ctx& c);
void f_0067C380(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x0067C380);
  if (!native::Use(c, native_on, Native_0067C380_x87)) {
    f_0067C380_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On()) {
    using namespace ::recomp::gen::native;
    const uint32_t evo_list_va = Rd<uint32_t>(c.esp + 4u);
    const uint32_t out_va = Rd<uint32_t>(c.esp + 8u);
    const float t = Rd<float>(c.esp + 12u);
    const uint32_t evo_weights_va = Rd<uint32_t>(c.esp + 16u);
    float* out = reinterpret_cast<float*>(GPtr(out_va));

    if (__builtin_expect(!ptx_keyframe::Check(), 1)) {
      float32x4_t val = vld1q_f32(out);
      if (ptx_keyframe::ApplyEvolutionNeon(evo_list_va, c.edx, c.edi, t, evo_weights_va, val)) {
        vst1q_f32(out, val);
        c.esp += 20u;
        return;
      }
      Native_0067C380(c);
      return;
    }

    Ctx ref_ctx = c;
    uint32_t orig[4];
    std::memcpy(orig, out, 16);
    float32x4_t val = vld1q_f32(out);
    if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, c.edx, c.edi, t, evo_weights_va, val)) {
      Native_0067C380(c);
      return;
    }
    vst1q_f32(out, val);
    c.esp += 20u;
    uint32_t got[4];
    std::memcpy(got, out, 16);

    std::memcpy(out, orig, 16);
    Native_0067C380(ref_ctx);
    uint32_t ref[4];
    std::memcpy(ref, out, 16);
    std::memcpy(out, got, 16);
    ptx_keyframe::RecordCheck(std::memcmp(got, ref, 16) != 0, "0067C380", got, ref);
    return;
  }
#endif
  Native_0067C380(c);
}

void f_00683E70_lifted(Ctx& c);
void f_00683E70(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x00683E70);
  if (!native::Use(c, native_on, Native_00683E70_x87)) {
    f_00683E70_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On()) {
    using namespace ::recomp::gen::native;
    const uint32_t kf_va = c.esi;
    const uint32_t out_va = c.eax;
    const float t = Rd<float>(c.esp + 4u);
    const uint32_t evo_list_va = Rd<uint32_t>(c.esp + 8u);
    const uint32_t evo_weights_va = Rd<uint32_t>(c.esp + 12u);
    float* out = reinterpret_cast<float*>(GPtr(out_va));

    if (__builtin_expect(!ptx_keyframe::Check(), 1)) {
      float32x4_t val = ptx_keyframe::EvalKeyframeNeon(GPtr(kf_va), t);
      if (evo_list_va) {
        const uint32_t prop_id = Rd<uint32_t>(kf_va + 0x28u);
        if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, 3u, prop_id, t, evo_weights_va, val)) {
          Native_00683E70(c);
          return;
        }
      }
      vst1q_f32(out, val);
      c.esp += 16u;
      return;
    }

    Ctx ref_ctx = c;
    uint32_t orig[4];
    std::memcpy(orig, out, 16);
    float32x4_t val = ptx_keyframe::EvalKeyframeNeon(GPtr(kf_va), t);
    if (evo_list_va) {
      const uint32_t prop_id = Rd<uint32_t>(kf_va + 0x28u);
      if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, 3u, prop_id, t, evo_weights_va, val)) {
        Native_00683E70(c);
        return;
      }
    }
    vst1q_f32(out, val);
    c.esp += 16u;
    uint32_t got[4];
    std::memcpy(got, out, 16);

    std::memcpy(out, orig, 16);
    Native_00683E70(ref_ctx);
    uint32_t ref[4];
    std::memcpy(ref, out, 16);
    std::memcpy(out, got, 16);
    ptx_keyframe::RecordCheck(std::memcmp(got, ref, 16) != 0, "00683E70", got, ref);
    return;
  }
#endif
  Native_00683E70(c);
}

void f_00684830_lifted(Ctx& c);
void f_00684830(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x00684830);
  if (!native::Use(c, native_on, Native_00684830_x87)) {
    f_00684830_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On()) {
    using namespace ::recomp::gen::native;
    const uint32_t obj_va = c.ecx;
    const uint32_t out_va = Rd<uint32_t>(c.esp + 4u);
    const float t = Rd<float>(c.esp + 8u);
    const uint32_t evo_weights_va = Rd<uint32_t>(c.esp + 12u);
    const uint32_t evo_list_va = Rd<uint32_t>(c.esp + 16u);
    float* out = reinterpret_cast<float*>(GPtr(out_va));

    if (__builtin_expect(!ptx_keyframe::Check(), 1)) {
      float32x4_t val = ptx_keyframe::EvalKeyframeNeon(GPtr(obj_va + 0xECu), t);
      if (evo_list_va) {
        if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, 0u, 4u, t, evo_weights_va, val)) {
          Native_00684830(c);
          return;
        }
      }
      vst1q_f32(out, val);
      c.esp += 20u;
      return;
    }

    Ctx ref_ctx = c;
    uint32_t orig[4];
    std::memcpy(orig, out, 16);
    float32x4_t val = ptx_keyframe::EvalKeyframeNeon(GPtr(obj_va + 0xECu), t);
    if (evo_list_va) {
      if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, 0u, 4u, t, evo_weights_va, val)) {
        Native_00684830(c);
        return;
      }
    }
    vst1q_f32(out, val);
    c.esp += 20u;
    uint32_t got[4];
    std::memcpy(got, out, 16);

    std::memcpy(out, orig, 16);
    Native_00684830(ref_ctx);
    uint32_t ref[4];
    std::memcpy(ref, out, 16);
    std::memcpy(out, got, 16);
    ptx_keyframe::RecordCheck(std::memcmp(got, ref, 16) != 0, "00684830", got, ref);
    return;
  }
#endif
  Native_00684830(c);
}

// Shared NEON implementation for ptxKeyframeProp::Query variants
// (0068E9D0 prop=5 @ +0x114, 0068EAB0 prop=6 @ +0x13C, 0068EB90 prop=7 @ +0x164).
template <uint32_t KfOff, uint32_t PropId>
static void QueryKeyframePropLifted(Ctx& c, void (*lifted)(Ctx&), const char* tag) {
#if defined(__aarch64__)
  if (ptx_keyframe::On()) {
    using namespace ::recomp::gen::native;
    const uint32_t obj_va = c.ecx;
    const uint32_t out_va = Rd<uint32_t>(c.esp + 4u);
    const float t = Rd<float>(c.esp + 8u);
    const uint32_t evo_weights_va = Rd<uint32_t>(c.esp + 12u);
    const uint32_t evo_list_va = Rd<uint32_t>(c.esp + 16u);
    float* out = reinterpret_cast<float*>(GPtr(out_va));

    if (__builtin_expect(!ptx_keyframe::Check(), 1)) {
      float32x4_t val = ptx_keyframe::EvalKeyframeNeon(GPtr(obj_va + KfOff), t);
      if (evo_list_va) {
        if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, 0u, PropId, t, evo_weights_va, val)) {
          lifted(c);
          return;
        }
      }
      vst1q_f32(out, val);
      c.esp += 20u;
      return;
    }

    Ctx ref_ctx = c;
    uint32_t orig[4];
    std::memcpy(orig, out, 16);
    float32x4_t val = ptx_keyframe::EvalKeyframeNeon(GPtr(obj_va + KfOff), t);
    if (evo_list_va) {
      if (!ptx_keyframe::ApplyEvolutionNeon(evo_list_va, 0u, PropId, t, evo_weights_va, val)) {
        lifted(c);
        return;
      }
    }
    vst1q_f32(out, val);
    c.esp += 20u;
    uint32_t got[4];
    std::memcpy(got, out, 16);

    std::memcpy(out, orig, 16);
    lifted(ref_ctx);
    uint32_t ref[4];
    std::memcpy(ref, out, 16);
    std::memcpy(out, got, 16);
    ptx_keyframe::RecordCheck(std::memcmp(got, ref, 16) != 0, tag, got, ref);
    return;
  }
#endif
  lifted(c);
}

void f_0068E9D0_lifted(Ctx& c);
void f_0068E9D0(Ctx& c) { QueryKeyframePropLifted<0x114u, 5u>(c, f_0068E9D0_lifted, "0068E9D0"); }

void f_0068EAB0_lifted(Ctx& c);
void f_0068EAB0(Ctx& c) { QueryKeyframePropLifted<0x13Cu, 6u>(c, f_0068EAB0_lifted, "0068EAB0"); }

void f_0068EB90_lifted(Ctx& c);
void f_0068EB90(Ctx& c) { QueryKeyframePropLifted<0x164u, 7u>(c, f_0068EB90_lifted, "0068EB90"); }

// 00690490: CopyPtxSpriteState (0.27 ms/frame on RMPTFX).
// The original x86 copies 19 floats via 19 flds/fstps pairs (38 emulated x87
// F80 conversions!) plus 2 bytes at +0x5C..0x5D, skipping padding at +0x1C,
// +0x2C, +0x3C, +0x4C. Direct memcpy is bit-for-bit identical (zero NaN quietening
// needed for valid particle data, verified with GTAIV_PTX_CHECK=1).
void f_00690490_lifted(Ctx& c);
void f_00690490(Ctx& c) {
  if (!ptx_keyframe::On()) {
    f_00690490_lifted(c);
    return;
  }
  using namespace ::recomp::gen::native;
  const uint8_t* src = GPtr(c.eax);
  uint8_t* dst = GPtr(c.ecx);

  if (__builtin_expect(!ptx_keyframe::Check(), 1)) {
    std::memcpy(dst + 0x00, src + 0x00, 28);
    std::memcpy(dst + 0x20, src + 0x20, 12);
    std::memcpy(dst + 0x30, src + 0x30, 12);
    std::memcpy(dst + 0x40, src + 0x40, 12);
    std::memcpy(dst + 0x50, src + 0x50, 14);
    c.edx = (c.edx & ~0xFFu) | src[0x5C];
    c.eax = (c.eax & ~0xFFu) | src[0x5D];
    c.esp += 4u;
    return;
  }

  Ctx ref_ctx = c;
  uint8_t orig[0x60];
  std::memcpy(orig, dst, sizeof(orig));

  std::memcpy(dst + 0x00, src + 0x00, 28);
  std::memcpy(dst + 0x20, src + 0x20, 12);
  std::memcpy(dst + 0x30, src + 0x30, 12);
  std::memcpy(dst + 0x40, src + 0x40, 12);
  std::memcpy(dst + 0x50, src + 0x50, 14);
  c.edx = (c.edx & ~0xFFu) | src[0x5C];
  c.eax = (c.eax & ~0xFFu) | src[0x5D];
  c.esp += 4u;
  uint8_t got[0x60];
  std::memcpy(got, dst, sizeof(got));

  std::memcpy(dst, orig, sizeof(orig));
  f_00690490_lifted(ref_ctx);
  uint8_t ref[0x60];
  std::memcpy(ref, dst, sizeof(ref));
  std::memcpy(dst, got, sizeof(got));
  const bool differs = (std::memcmp(got, ref, sizeof(got)) != 0);
  uint32_t g4[4] = {}, r4[4] = {};
  if (differs) {
    std::memcpy(g4, got, 16);
    std::memcpy(r4, ref, 16);
  }
  ptx_keyframe::RecordCheck(differs, "00690490", g4, r4);
}

// 006AC720: RMPTFX scalar lerp over keyframe @ rule+0x148 (stdcall ret 0xC).
void f_006AC720_lifted(Ctx& c);
void f_006AC720(Ctx& c) {
  if (!native::UseFast(c, 0x006AC720u, Native_006AC720_x87)) {
    f_006AC720_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On() && __builtin_expect(!ptx_keyframe::Check(), 1)) {
    using namespace ::recomp::gen::native;
    const uint32_t rule = Rd<uint32_t>(c.esp + 4u);
    const uint32_t out_va = Rd<uint32_t>(c.esp + 8u);
    const float t = Rd<float>(c.esp + 12u);
    const uint32_t inst = c.edi;
    const uint32_t evo_list = c.ecx;
    float32x4_t v;
    if (ptx_keyframe::QueryKfGroup3Neon(rule + 0x148u, t, evo_list, inst + 0x4Cu, v)) {
      float w = Rd<float>(0x1795120u + uint32_t(Rd<uint8_t>(inst + 0x7Cu)) * 4u);
      if (Rd<uint8_t>(rule + 0x179u) != 0) w = Rd<float>(0xE52BD0u) - w;
      const float v0 = vgetq_lane_f32(v, 0);
      const float v1 = vgetq_lane_f32(v, 1);
      Wr<float>(out_va, (v1 - v0) * w + v0);
      c.esp += 16u;
      return;
    }
  }
#endif
  Native_006AC720(c);
}

// 006AC7A0: RMPTFX 4-wide NEON lerp between two keyframes @ rule+0x78 and rule+0xAC (ret 0x10).
void f_006AC7A0_lifted(Ctx& c);
void f_006AC7A0(Ctx& c) {
  if (!native::UseFast(c, 0x006AC7A0u, Native_006AC7A0_x87)) {
    f_006AC7A0_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On() && __builtin_expect(!ptx_keyframe::Check(), 1)) {
    using namespace ::recomp::gen::native;
    const uint32_t rule = Rd<uint32_t>(c.esp + 4u);
    const float t = Rd<float>(c.esp + 8u);
    const uint32_t inst = Rd<uint32_t>(c.esp + 12u);
    const uint32_t evo_list = Rd<uint32_t>(c.esp + 16u);
    float* out = reinterpret_cast<float*>(GPtr(c.edi));
    if (Rd<uint8_t>(inst + 0x71u) != 0) {
      vst1q_f32(out, vdupq_n_f32(0.0f));
      c.esp += 20u;
      return;
    }
    float32x4_t v0, v1;
    if (ptx_keyframe::QueryKfGroup3Neon(rule + 0x78u, t, evo_list, inst + 0x4Cu, v0) &&
        ptx_keyframe::QueryKfGroup3Neon(rule + 0xACu, t, evo_list, inst + 0x4Cu, v1)) {
      float w = Rd<float>(0x1795120u + uint32_t(Rd<uint8_t>(inst + 0x78u)) * 4u);
      if (Rd<uint8_t>(rule + 0xA9u) != 0) w = Rd<float>(0xE52BD0u) - w;
      const float32x4_t res = vaddq_f32(vmulq_f32(vsubq_f32(v1, v0), vdupq_n_f32(w)), v0);
      vst1q_f32(out, res);
      c.esp += 20u;
      return;
    }
  }
#endif
  Native_006AC7A0(c);
}

// 006AC8C0: RMPTFX 4-wide NEON lerp between two keyframes @ rule+0xE0 and rule+0x114 (ret 0x14).
void f_006AC8C0_lifted(Ctx& c);
void f_006AC8C0(Ctx& c) {
  if (!native::UseFast(c, 0x006AC8C0u, Native_006AC8C0_x87)) {
    f_006AC8C0_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On() && __builtin_expect(!ptx_keyframe::Check(), 1)) {
    using namespace ::recomp::gen::native;
    const uint32_t out_vec = Rd<uint32_t>(c.esp + 4u);
    const uint32_t out_sc  = Rd<uint32_t>(c.esp + 8u);
    const float t          = Rd<float>(c.esp + 12u);
    const uint32_t inst    = Rd<uint32_t>(c.esp + 16u);
    const uint32_t evo_list = Rd<uint32_t>(c.esp + 20u);
    const uint32_t rule    = c.edi;
    float32x4_t v0, v1;
    if (ptx_keyframe::QueryKfGroup3Neon(rule + 0xE0u, t, evo_list, inst + 0x4Cu, v0) &&
        ptx_keyframe::QueryKfGroup3Neon(rule + 0x114u, t, evo_list, inst + 0x4Cu, v1)) {
      float w = Rd<float>(0x1795120u + uint32_t(Rd<uint8_t>(inst + 0x79u)) * 4u);
      if (Rd<uint8_t>(rule + 0x111u) != 0) w = Rd<float>(0xE52BD0u) - w;
      const float32x4_t res = vaddq_f32(vmulq_f32(vsubq_f32(v1, v0), vdupq_n_f32(w)), v0);
      Wr<float>(out_sc, vgetq_lane_f32(res, 3));
      const float32x4_t vec = vsetq_lane_f32(0.0f, res, 3);
      vst1q_f32(reinterpret_cast<float*>(GPtr(out_vec)), vec);
      c.esp += 24u;
      return;
    }
  }
#endif
  Native_006AC8C0(c);
}

// 006AC9C0: RMPTFX particle jitter update over keyframes @ rule+0x1E4 and rule+0x218 (ret 0x14).
void f_006AC9C0_lifted(Ctx& c);
void f_006AC9C0(Ctx& c) {
  if (!native::UseFast(c, 0x006AC9C0u, Native_006AC9C0_x87)) {
    f_006AC9C0_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (ptx_keyframe::On() && __builtin_expect(!ptx_keyframe::Check(), 1)) {
    using namespace ::recomp::gen::native;
    const uint32_t rule     = Rd<uint32_t>(c.esp + 4u);
    const float dt          = Rd<float>(c.esp + 8u);
    const uint32_t inst     = Rd<uint32_t>(c.esp + 12u);
    const uint32_t evo_list = Rd<uint32_t>(c.esp + 16u);
    const uint32_t axis     = Rd<uint32_t>(c.esp + 20u);
    const uint32_t ptx      = c.edi;
    if (Rd<uint8_t>(inst + 0x71u) != 0) {
      c.esp += 24u;
      return;
    }
    const float t = Rd<float>(ptx + 0x50u);
    float32x4_t v0, v1;
    if (ptx_keyframe::QueryKfGroup3Neon(rule + 0x1E4u, t, evo_list, inst + 0x4Cu, v0) &&
        ptx_keyframe::QueryKfGroup3Neon(rule + 0x218u, t, evo_list, inst + 0x4Cu, v1)) {
      const float r0 = Rd<float>(0x1795120u + uint32_t(Rd<uint8_t>(inst + 0x7Du)) * 4u);
      const float one = Rd<float>(0xE52BD0u);
      const float w0 = Rd<uint8_t>(rule + 0x215u) ? (one - r0) : r0;
      const float w1 = Rd<uint8_t>(rule + 0x249u) ? (one - r0) : r0;
      const float m0 = (vgetq_lane_f32(v0, 1) - vgetq_lane_f32(v0, 0)) * w0 + vgetq_lane_f32(v0, 0);
      const float m1 = (vgetq_lane_f32(v1, 1) - vgetq_lane_f32(v1, 0)) * w1 + vgetq_lane_f32(v1, 0);
      const float m2 = (vgetq_lane_f32(v1, 3) - vgetq_lane_f32(v1, 2)) * w1 + vgetq_lane_f32(v1, 2);
      const float eps = Rd<float>(0xE5499Cu);
      if (m2 > eps) {
        // Rare 3rd jitter branch uses sqrt/rsqrt: fall back cleanly to Native_006AC9C0
        Native_006AC9C0(c);
        return;
      }
      const float half = Rd<float>(0xE7C6CCu);
      const float scale = Rd<float>(0xE7C674u);
      if (m0 > eps) {
        uint8_t idx = Rd<uint8_t>(0x18CB3A3u);
        const float n0 = Rd<float>(0x1795120u + uint32_t(idx) * 4u) - half; idx = uint8_t(idx + 1u);
        const float n1 = Rd<float>(0x1795120u + uint32_t(idx) * 4u) - half; idx = uint8_t(idx + 1u);
        const float n2 = Rd<float>(0x1795120u + uint32_t(idx) * 4u) - half; idx = uint8_t(idx + 1u);
        Wr<uint8_t>(0x18CB3A3u, idx);
        const float k = (m0 * dt) * scale;
        Wr<float>(ptx + 0x10u, Rd<float>(ptx + 0x10u) + Rd<float>(axis + 0u) * (k * n0));
        Wr<float>(ptx + 0x14u, Rd<float>(ptx + 0x14u) + Rd<float>(axis + 4u) * (k * n1));
        Wr<float>(ptx + 0x18u, Rd<float>(ptx + 0x18u) + Rd<float>(axis + 8u) * (k * n2));
      }
      if (m1 > eps) {
        uint8_t idx = Rd<uint8_t>(0x18CB3A3u);
        const float n0 = Rd<float>(0x1795120u + uint32_t(idx) * 4u) - half; idx = uint8_t(idx + 1u);
        const float n1 = Rd<float>(0x1795120u + uint32_t(idx) * 4u) - half; idx = uint8_t(idx + 1u);
        const float n2 = Rd<float>(0x1795120u + uint32_t(idx) * 4u) - half; idx = uint8_t(idx + 1u);
        Wr<uint8_t>(0x18CB3A3u, idx);
        const float k = (m1 * dt) * scale;
        Wr<float>(ptx + 0x30u, Rd<float>(ptx + 0x30u) + Rd<float>(axis + 0u) * (k * n0));
        Wr<float>(ptx + 0x34u, Rd<float>(ptx + 0x34u) + Rd<float>(axis + 4u) * (k * n1));
        Wr<float>(ptx + 0x38u, Rd<float>(ptx + 0x38u) + Rd<float>(axis + 8u) * (k * n2));
      }
      c.esp += 24u;
      return;
    }
  }
#endif
  Native_006AC9C0(c);
}
