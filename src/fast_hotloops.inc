// Hand-written Native C++ & ARM64 NEON rewrites for the hottest CPU loops
// identified by live macOS `sample` + PGO profiling:
//   1. f_004746D0: zlib 1.2.3 inflate_fast (#1 CPU burner in process, Streaming thread)
//   2. f_0078A800: audMixer linear gain-ramp mix (21.6% of all PGO blocks, Audio thread)
//   3. f_0041A870: hot virtual tailcall thunk (vtable +0x3C on [ecx+0x18])
//
// Toggle: GTAIV_FAST_HOTLOOPS=0 falls back to generated Native_* / lifted code.

#pragma clang fp contract(off)

#include "native/004746D0.inc"
#include "native/0078A800.inc"

namespace fast_hotloops {

static const bool g_enabled = [] {
  const char* e = std::getenv("GTAIV_FAST_HOTLOOPS");
  return !e || *e != '0';
}();

static inline void CopyMatch(uint8_t*& out, uint32_t dist, uint32_t len) {
  const uint8_t* from = out - dist;
  if (__builtin_expect(dist >= 8u, 1)) {
    while (len >= 8u) {
      uint64_t v;
      std::memcpy(&v, from, 8);
      std::memcpy(out, &v, 8);
      from += 8;
      out += 8;
      len -= 8u;
    }
    while (len--) *out++ = *from++;
  } else if (dist == 1u) {
    std::memset(out, from[0], len);
    out += len;
  } else {
    while (len--) *out++ = *from++;
  }
}

static inline uint16_t LoadU16(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return v;
}

}  // namespace fast_hotloops

// ---- 1. Native C++ inflate_fast (004746D0) ---------------------------------
void f_004746D0_lifted(Ctx& c);
void f_004746D0(Ctx& c) {
  if (__builtin_expect(!fast_hotloops::g_enabled || !native::UseFast(c, 0x004746D0u, false), 0)) {
    if (native::UseFast(c, 0x004746D0u, false)) Native_004746D0(c);
    else f_004746D0_lifted(c);
    return;
  }

  uint8_t* const B = ::recomp::g_guest_base;
  const uint32_t strm  = Rd32(c.esp + 4u);
  const uint32_t start = Rd32(c.esp + 8u);
  const uint32_t state = Rd32(strm + 0x1Cu);

  const uint32_t avail_in  = Rd32(strm + 0x04u);
  const uint32_t avail_out = Rd32(strm + 0x10u);
  if (__builtin_expect(avail_in < 6u || avail_out < 258u, 0)) {
    Native_004746D0(c);
    return;
  }

  const uint8_t* in  = B + Rd32(strm + 0x00u);
  const uint8_t* const last = in + (avail_in - 5u);
  uint8_t* out = B + Rd32(strm + 0x0Cu);
  const uint8_t* const beg = out - (start - avail_out);
  const uint8_t* const end = out + (avail_out - 257u);

  const uint32_t wsize = Rd32(state + 0x28u);
  const uint32_t whave = Rd32(state + 0x2Cu);
  const uint32_t write = Rd32(state + 0x30u);
  const uint32_t win_va = Rd32(state + 0x34u);
  const uint8_t* const window = win_va ? (B + win_va) : nullptr;

  uint64_t hold = Rd32(state + 0x38u);
  uint32_t bits = Rd32(state + 0x3Cu);

  const uint32_t* const lencode  = reinterpret_cast<const uint32_t*>(B + Rd32(state + 0x4Cu));
  const uint32_t* const distcode = reinterpret_cast<const uint32_t*>(B + Rd32(state + 0x50u));
  const uint32_t lmask = (1u << Rd32(state + 0x54u)) - 1u;
  const uint32_t dmask = (1u << Rd32(state + 0x58u)) - 1u;

  do {
    if (bits < 15u) {
      hold |= uint64_t(fast_hotloops::LoadU16(in)) << bits;
      in += 2;
      bits += 16u;
    }
    uint32_t here = lencode[hold & lmask];
  dolen:
    uint32_t b = here >> 24;
    hold >>= b;
    bits -= b;
    uint32_t op = (here >> 16) & 0xFFu;
    if (op == 0u) {
      *out++ = uint8_t(here & 0xFFu);
    } else if (op & 16u) {
      uint32_t len = here & 0xFFFFu;
      op &= 15u;
      if (op) {
        if (bits < op) {
          hold |= uint64_t(*in++) << bits;
          bits += 8u;
        }
        len += uint32_t(hold) & ((1u << op) - 1u);
        hold >>= op;
        bits -= op;
      }
      if (bits < 15u) {
        hold |= uint64_t(fast_hotloops::LoadU16(in)) << bits;
        in += 2;
        bits += 16u;
      }
      here = distcode[hold & dmask];
    dodist:
      b = here >> 24;
      hold >>= b;
      bits -= b;
      op = (here >> 16) & 0xFFu;
      if (op & 16u) {
        uint32_t dist = here & 0xFFFFu;
        op &= 15u;
        if (bits < op) {
          hold |= uint64_t(*in++) << bits;
          bits += 8u;
          if (bits < op) {
            hold |= uint64_t(*in++) << bits;
            bits += 8u;
          }
        }
        dist += uint32_t(hold) & ((1u << op) - 1u);
        hold >>= op;
        bits -= op;
        const uint32_t max_dist = uint32_t(out - beg);
        if (__builtin_expect(dist <= max_dist, 1)) {
          fast_hotloops::CopyMatch(out, dist, len);
        } else {
          uint32_t wop = dist - max_dist;
          if (__builtin_expect(wop > whave, 0)) {
            Wr32(strm + 0x18u, 0x01095EC8u);  // "invalid distance too far back"
            Wr32(state, 0x1Bu);               // BAD
            break;
          }
          if (write == 0u) {
            const uint8_t* from = window + (wsize - wop);
            if (wop < len) {
              std::memcpy(out, from, wop);
              out += wop;
              len -= wop;
              fast_hotloops::CopyMatch(out, dist, len);
            } else {
              std::memcpy(out, from, len);
              out += len;
            }
          } else if (write < wop) {
            const uint8_t* from = window + (wsize + write - wop);
            wop -= write;
            if (wop < len) {
              std::memcpy(out, from, wop);
              out += wop;
              len -= wop;
              if (write < len) {
                std::memcpy(out, window, write);
                out += write;
                len -= write;
                fast_hotloops::CopyMatch(out, dist, len);
              } else {
                std::memcpy(out, window, len);
                out += len;
              }
            } else {
              std::memcpy(out, from, len);
              out += len;
            }
          } else {
            const uint8_t* from = window + (write - wop);
            if (wop < len) {
              std::memcpy(out, from, wop);
              out += wop;
              len -= wop;
              fast_hotloops::CopyMatch(out, dist, len);
            } else {
              std::memcpy(out, from, len);
              out += len;
            }
          }
        }
      } else if ((op & 64u) == 0u) {
        here = distcode[(here & 0xFFFFu) + (uint32_t(hold) & ((1u << op) - 1u))];
        goto dodist;
      } else {
        Wr32(strm + 0x18u, 0x01095EE8u);  // "invalid distance code"
        Wr32(state, 0x1Bu);               // BAD
        break;
      }
    } else if ((op & 64u) == 0u) {
      here = lencode[(here & 0xFFFFu) + (uint32_t(hold) & ((1u << op) - 1u))];
      goto dolen;
    } else if (op & 32u) {
      Wr32(state, 0x0Bu);  // TYPE (end of block)
      break;
    } else {
      Wr32(strm + 0x18u, 0x01095F00u);  // "invalid literal/length code"
      Wr32(state, 0x1Bu);               // BAD
      break;
    }
  } while (in < last && out < end);

  const uint32_t putback = bits >> 3;
  in -= putback;
  bits -= putback << 3;
  hold &= (1ull << bits) - 1ull;

  Wr32(strm + 0x00u, uint32_t(in - B));
  Wr32(strm + 0x04u, uint32_t((last - in) + 5));
  Wr32(strm + 0x0Cu, uint32_t(out - B));
  Wr32(strm + 0x10u, uint32_t((end - out) + 257));
  Wr32(state + 0x38u, uint32_t(hold));
  Wr32(state + 0x3Cu, bits);
  c.esp += 4u;
}

// ---- 2. Native ARM64 NEON audMixer gain-ramp mix (0078A800) ----------------
void f_0078A800_lifted(Ctx& c);
void f_0078A800(Ctx& c) {
  if (__builtin_expect(!fast_hotloops::g_enabled || !native::UseFast(c, 0x0078A800u, true), 0)) {
    if (native::UseFast(c, 0x0078A800u, true)) Native_0078A800(c);
    else f_0078A800_lifted(c);
    return;
  }

  const uint32_t nchan = Rd32(c.esp + 0x10u);
  if (nchan == 0u) {
    c.esp += 4u;
    return;
  }
  const uint32_t nsamp = Rd32(c.esp + 0x0Cu);
  if (nsamp == 0u) {
    c.esp += 4u;
    return;
  }

  uint8_t* const B = ::recomp::g_guest_base;
  const float* const src = reinterpret_cast<const float*>(B + Rd32(c.esp + 0x04u));
  float* dst             = reinterpret_cast<float*>(B + Rd32(c.esp + 0x08u));
  const float* const sg  = reinterpret_cast<const float*>(B + Rd32(c.esp + 0x14u));
  const float* const eg  = reinterpret_cast<const float*>(B + Rd32(c.esp + 0x18u));

  const float inv_n = ((c.fpu.cw & 0x0F00u) == 0x0200u)
                          ? float(1.0 / double(nsamp))
                          : (1.0f / float(nsamp));

  for (uint32_t ch = 0u; ch < nchan; ch++) {
    const float g0 = sg[ch];
    const float step = (eg[ch] - g0) * inv_n;
    const float g1 = g0 + step;
    const float g2 = g0 + step * 2.0f;
    const float g3 = g0 + step * 3.0f;
    const float step4 = step * 4.0f;
#if defined(__aarch64__)
    const float g_init[4] = {g0, g1, g2, g3};
    float32x4_t vg = vld1q_f32(g_init);
    const float32x4_t vs = vdupq_n_f32(step4);
    for (uint32_t i = 0u; i < nsamp; i += 8u) {
      float32x4_t s0 = vld1q_f32(src + i);
      float32x4_t s1 = vld1q_f32(src + i + 4u);
      float32x4_t d1 = vld1q_f32(dst + i + 4u);
      float32x4_t m0 = vmulq_f32(s0, vg);
      vg = vaddq_f32(vg, vs);
      float32x4_t m1 = vmulq_f32(s1, vg);
      d1 = vaddq_f32(d1, m1);
      float32x4_t d0 = vld1q_f32(dst + i);
      d0 = vaddq_f32(d0, m0);
      vst1q_f32(dst + i, d0);
      vst1q_f32(dst + i + 4u, d1);
      vg = vaddq_f32(vg, vs);
    }
#else
    float g[4] = {g0, g1, g2, g3};
    for (uint32_t i = 0u; i < nsamp; i += 8u) {
      float m0[4], m1[4];
      for (int k = 0; k < 4; k++) { m0[k] = src[i + k] * g[k]; g[k] += step4; }
      for (int k = 0; k < 4; k++) { m1[k] = src[i + 4u + k] * g[k]; g[k] += step4; }
      for (int k = 0; k < 4; k++) dst[i + k] += m0[k];
      for (int k = 0; k < 4; k++) dst[i + 4u + k] += m1[k];
    }
#endif
    dst += nsamp;
  }

  c.esp += 4u;
}

// ---- 3. Hot virtual tailcall thunk (0041A870) ------------------------------
void f_0041A870_lifted(Ctx& c);
void f_0041A870(Ctx& c) {
  const uint32_t obj = Rd32(c.ecx + 0x18u);
  if (__builtin_expect(!obj, 0)) {
    c.eax = 0u;
    c.esp += 4u;
    return;
  }
  c.ecx = obj;
  const uint32_t vt = Rd32(obj);
  const uint32_t target = Rd32(vt + 0x3Cu);
  c.eax = vt;
  c.edx = target;
  ::recomp::gen::native::DispatchFast(c, target, 0x0041A87Eu);
}
