// Readable C++ (+ ARM64 NEON) for four tiny, ultra-hot Main & RenderThread routines:
//   00954F90  Main #1 guest fn  (0.27 ms/frame): visibility bitmask test (inlines 008C7570 + 008C7580)
//   00413A60  Render #3         (0.30 ms/frame): 4x4 matrix multiply (16 NEON ops, no FMA)
//   004177F0  Render #1         (0.34 ms/frame): SetVertexShaderConstantF dirty-cache memcmp/memcpy
//   00417550  Render #4         (0.28 ms/frame): SetPixelShaderConstantF dirty-cache memcmp/memcpy
//
// Combined: ~1.19 ms/frame of pure self-time across Main and RenderThread.
//
// Controls:
//   GTAIV_RHOT=0   always run the baseline (Native_* / *_lifted)
//   GTAIV_RHOT=1   (default) run the readable C++/NEON implementations
//   GTAIV_RHOT_CHECK=1  differential bit-for-bit verification of 00954F90 & 00413A60.

namespace render_hot {

bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_RHOT");
    return !e || *e != '0';
  }();
  return on;
}

bool Check() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_RHOT_CHECK");
    return e && *e == '1';
  }();
  return on;
}

std::atomic<uint64_t> g_calls{0}, g_diffs{0};

void RecordCheck(bool differs, const char* tag) {
  const uint64_t n = g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (differs) {
    const uint64_t d = g_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
    if (d <= 20) {
      WarnF("gtaiv: rhot: %s diff #%llu\n", tag, static_cast<unsigned long long>(d));
    }
  }
  if ((n & 0xFFFFFu) == 0) {
    WarnF("gtaiv: rhot: %llu checked, %llu diffs\n",
          static_cast<unsigned long long>(n),
          static_cast<unsigned long long>(g_diffs.load()));
  }
}

// 00954F90: inlines 008C7570 (byte @ 0x12284BD) + 008C7580 (uint32 @ 0x12284C0 & arg1).
inline uint32_t VisibilityMaskCheck(uint32_t mask) {
  using namespace ::recomp::gen::native;
  if (Rd<uint8_t>(0x12284BDu) == 0) return 1u;
  return (Rd<uint32_t>(0x12284C0u) & mask) != 0 ? 1u : 0u;
}

#if defined(__aarch64__)
// 00413A60: out[k] = (((b[k].w * a[3]) + (b[k].z * a[2])) + (b[k].y * a[1])) + (b[k].x * a[0])
// Exact x86 mulps/addps order (no FMA via #pragma clang fp contract(off)).
inline void Mat44MulNeon(float* out, const float* a, const float* b) {
  const float32x4_t a0 = vld1q_f32(a + 0);
  const float32x4_t a1 = vld1q_f32(a + 4);
  const float32x4_t a2 = vld1q_f32(a + 8);
  const float32x4_t a3 = vld1q_f32(a + 12);

  for (int k = 0; k < 4; ++k) {
    const float32x4_t bk = vld1q_f32(b + k * 4);
    float32x4_t r = vmulq_laneq_f32(a3, bk, 3);
    r = vaddq_f32(r, vmulq_laneq_f32(a2, bk, 2));
    r = vaddq_f32(r, vmulq_laneq_f32(a1, bk, 1));
    r = vaddq_f32(r, vmulq_laneq_f32(a0, bk, 0));
    vst1q_f32(out + k * 4, r);
  }
}
#endif

// 004177F0 (VS, cache=0x174FED8, vtable_off=0x178, ret=0x004178C6)
// 00417550 (PS, cache=0x174EED8, vtable_off=0x1B4, ret=0x00417626)
template <uint32_t CacheBase, uint32_t VtableOff, uint32_t RetVa>
inline void SetShaderConstF(Ctx& c) {
  using namespace ::recomp::gen::native;
  const uint32_t obj_va = Rd<uint32_t>(c.esp + 4u);
  const uint32_t start_reg = Rd<uint32_t>(c.esp + 8u);
  const uint32_t src_va = Rd<uint32_t>(c.esp + 12u);
  const uint32_t count = Rd<uint32_t>(c.esp + 16u);

  const uint32_t nbytes = count << 4;
  uint8_t* cache = GPtr(CacheBase + (start_reg << 4));
  const uint8_t* src = GPtr(src_va);

  if (nbytes == 0 || std::memcmp(cache, src, nbytes) == 0) {
    c.eax = 0;
    c.esp += 20u;
    return;
  }

  std::memcpy(cache, src, nbytes);

  const uint32_t dev_va = Rd<uint32_t>(obj_va + 0x11ACu);
  const uint32_t vtbl_va = Rd<uint32_t>(dev_va);
  const uint32_t fn_va = Rd<uint32_t>(vtbl_va + VtableOff);

  const uint32_t saved_esp = c.esp;
  c.esp -= 20u;
  Wr<uint32_t>(c.esp + 0u, RetVa);
  Wr<uint32_t>(c.esp + 4u, dev_va);
  Wr<uint32_t>(c.esp + 8u, start_reg);
  Wr<uint32_t>(c.esp + 12u, src_va);
  Wr<uint32_t>(c.esp + 16u, count);
  Dispatch(c, fn_va, RetVa);
  c.esp = saved_esp + 20u;
}

}  // namespace render_hot

void f_00954F90_lifted(Ctx& c);
void f_00954F90(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x00954F90);
  if (!native::Use(c, native_on, Native_00954F90_x87)) {
    f_00954F90_lifted(c);
    return;
  }
  if (!render_hot::On()) {
    Native_00954F90(c);
    return;
  }
  using namespace ::recomp::gen::native;
  const uint32_t mask = Rd<uint32_t>(c.esp + 8u);
  if (__builtin_expect(!render_hot::Check(), 1)) {
    c.eax = (c.eax & ~0xFFu) | render_hot::VisibilityMaskCheck(mask);
    c.esp += 4u;
    return;
  }
  Ctx ref_ctx = c;
  const uint32_t got = render_hot::VisibilityMaskCheck(mask);
  c.eax = (c.eax & ~0xFFu) | got;
  c.esp += 4u;
  Native_00954F90(ref_ctx);
  render_hot::RecordCheck(got != (ref_ctx.eax & 0xFFu), "00954F90");
}

void f_00413A60_lifted(Ctx& c);
void f_00413A60(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x00413A60);
  if (!native::Use(c, native_on, Native_00413A60_x87)) {
    f_00413A60_lifted(c);
    return;
  }
#if defined(__aarch64__)
  if (render_hot::On()) {
    using namespace ::recomp::gen::native;
    const uint32_t out_va = c.ecx;
    const uint32_t a_va = Rd<uint32_t>(c.esp + 4u);
    const uint32_t b_va = Rd<uint32_t>(c.esp + 8u);
    float* out = reinterpret_cast<float*>(GPtr(out_va));
    const float* a = reinterpret_cast<const float*>(GPtr(a_va));
    const float* b = reinterpret_cast<const float*>(GPtr(b_va));

    if (__builtin_expect(!render_hot::Check(), 1)) {
      render_hot::Mat44MulNeon(out, a, b);
      c.eax = out_va;
      c.esp += 12u;
      return;
    }

    Ctx ref_ctx = c;
    uint32_t orig_out[16], orig_a[16], orig_b[16];
    std::memcpy(orig_out, out, 64);
    std::memcpy(orig_a, a, 64);
    std::memcpy(orig_b, b, 64);

    render_hot::Mat44MulNeon(out, a, b);
    c.eax = out_va;
    c.esp += 12u;
    uint32_t got[16];
    std::memcpy(got, out, 64);

    std::memcpy(out, orig_out, 64);
    if (out_va == a_va) std::memcpy(out, orig_a, 64);
    if (out_va == b_va) std::memcpy(out, orig_b, 64);
    Native_00413A60(ref_ctx);
    uint32_t ref[16];
    std::memcpy(ref, out, 64);
    std::memcpy(out, got, 64);
    render_hot::RecordCheck(std::memcmp(got, ref, 64) != 0, "00413A60");
    return;
  }
#endif
  Native_00413A60(c);
}

void f_004177F0_lifted(Ctx& c);
void f_004177F0(Ctx& c) {
  if (!render_hot::On()) {
    f_004177F0_lifted(c);
    return;
  }
  render_hot::SetShaderConstF<0x174FED8u, 0x178u, 0x004178C6u>(c);
}

void f_00417550_lifted(Ctx& c);
void f_00417550(Ctx& c) {
  if (!render_hot::On()) {
    f_00417550_lifted(c);
    return;
  }
  render_hot::SetShaderConstF<0x174EED8u, 0x1B4u, 0x00417626u>(c);
}
