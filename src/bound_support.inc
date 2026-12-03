// Readable C++ (+ ARM64 NEON) for phBoundCurvedGeometry::LocalGetSupportingVertexWithoutMargin
// (00567940), inlining phBoundGeometry::DecompressVertex (004E19C0) and
// Vector3::Normalize (004135D0), plus the curved-edge arc support loop
// (00567B19..0056850B).
//
// In prof-rmptfx (TH=0), Native_00567940 (0.36 ms) + f_004E19C0 (0.27 ms) =
// 0.63 ms/frame was the #1 CPU hotspot on the main thread because most vehicle
// and wheel bounds have curved edges (num_curved > 0 at +0xEC).
//
// Controls:
//   GTAIV_SUPPORT=0   always run Native_00567940 (x86n baseline, for A/B)
//   GTAIV_SUPPORT=1   (default) run the readable C++/NEON implementation
//   GTAIV_SUPPORT_CHECK=1  also run Native_00567940 on every call and verify
//                          bit-for-bit equality of outVec[0..2], *outIdx, eax.

#if defined(__aarch64__)
#include <arm_neon.h>
#endif


namespace bound_support {

bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_SUPPORT");
    return !e || *e != '0';
  }();
  return on;
}

bool Check() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_SUPPORT_CHECK");
    return e && *e == '1';
  }();
  return on;
}

std::atomic<uint64_t> g_calls{0}, g_diffs{0}, g_cw_fallbacks{0};

// x87 precision mode for Vector3::Normalize's 1/sqrt(lenSq): 24, 53, or 0.
int X87Mode(const Ctx& c) {
  const uint32_t cw = c.fpu.cw;
  if ((cw & 0x3Fu) != 0x3Fu) return 0;
  if (((cw >> 10) & 3u) != 0) return 0;
  const uint32_t pc = (cw >> 8) & 3u;
  return pc == 0 ? 24 : pc == 2 ? 53 : 0;
}

// Triple product dot(cross(a, b), n) in exact x86 order of 00567E63..00567FD8:
//   ((cx * nx) + (cz * nz)) + (cy * ny)
// where cx = a.y*b.z - a.z*b.y, cy = a.z*b.x - a.x*b.z, cz = a.x*b.y - a.y*b.x.
inline float TripleDot(float ax, float ay, float az,
                       float bx, float by, float bz,
                       float nx, float ny, float nz) {
  const float cx = ay * bz - az * by;
  const float cy = az * bx - ax * bz;
  const float cz = ax * by - ay * bx;
  return ((cx * nx) + (cz * nz)) + (cy * ny);
}

bool LocalGetSupportingVertex(Ctx& c) {
  using namespace ::recomp::gen::native;

  const int x87_mode = X87Mode(c);
  if (x87_mode == 0) {
    g_cw_fallbacks.fetch_add(1, std::memory_order_relaxed);
    return false;
  }

  const uint32_t dir_va = c.eax;
  const uint32_t out_va = c.esi;
  const uint32_t bound_va = Rd<uint32_t>(c.esp + 4u);
  const uint32_t out_idx_va = Rd<uint32_t>(c.esp + 8u);

  // Normalize search direction (004135D0), preserving exact x87 1/sqrt rounding.
  const float* dir = reinterpret_cast<const float*>(GPtr(dir_va));
  const float x = dir[0];
  const float y = dir[1];
  const float z = dir[2];
  const float len_sq = (x * x + y * y) + z * z;
  float inv_len = 0.0f;
  if (len_sq != 0.0f && !std::isnan(len_sq)) {
    if (x87_mode == 24) {
      inv_len = 1.0f / std::sqrt(len_sq);
    } else {
      inv_len = static_cast<float>(1.0 / std::sqrt(static_cast<double>(len_sq)));
    }
  }
  const float dx = x * inv_len;
  const float dy = y * inv_len;
  const float dz = z * inv_len;

  // Initial best vertex & threshold (matches 00567990..005679FF).
  float best_vx = Rd<float>(0x18CB7D0u);
  float best_vy = Rd<float>(0x18CB7D4u);
  float best_vz = Rd<float>(0x18CB7D8u);
  const float ref = Rd<float>(0xEDF3A8u);
  const float b0 = ref - Rd<float>(0x10AC9B0u);
  const float b1 = ref - Rd<float>(0x10AC9B4u);
  const float b2 = ref - Rd<float>(0x10AC9B8u);
  float best_d = b0;
  if (b1 > best_d) best_d = b1;
  if (b2 > best_d) best_d = b2;
  int32_t best_idx = -1;

  const uint8_t* bound = GPtr(bound_va);
  const float* q = reinterpret_cast<const float*>(bound + 0x90);
  const float* o = reinterpret_cast<const float*>(bound + 0xA0);
  const float qx = q[0], qy = q[1], qz = q[2];
  const float ox = o[0], oy = o[1], oz = o[2];
  const uint32_t verts_va = *reinterpret_cast<const uint32_t*>(bound + 0xB0);
  const int32_t num_verts = *reinterpret_cast<const int32_t*>(bound + 0xC8);
  const int16_t* verts = verts_va ? reinterpret_cast<const int16_t*>(GPtr(verts_va)) : nullptr;

  // 1. Scan all compressed int16_t[3] vertices (4-wide NEON).
  if (num_verts > 0) {
    int32_t i = 0;

#if defined(__aarch64__)
    const float32x4_t vqx = vdupq_n_f32(qx);
    const float32x4_t vqy = vdupq_n_f32(qy);
    const float32x4_t vqz = vdupq_n_f32(qz);
    const float32x4_t vox = vdupq_n_f32(ox);
    const float32x4_t voy = vdupq_n_f32(oy);
    const float32x4_t voz = vdupq_n_f32(oz);
    const float32x4_t vdx = vdupq_n_f32(dx);
    const float32x4_t vdy = vdupq_n_f32(dy);
    const float32x4_t vdz = vdupq_n_f32(dz);
    float32x4_t vbest = vdupq_n_f32(best_d);

    for (; i + 4 <= num_verts; i += 4) {
      const int16x4x3_t raw = vld3_s16(verts + i * 3);
      const float32x4_t fx = vcvtq_f32_s32(vmovl_s16(raw.val[0]));
      const float32x4_t fy = vcvtq_f32_s32(vmovl_s16(raw.val[1]));
      const float32x4_t fz = vcvtq_f32_s32(vmovl_s16(raw.val[2]));

      const float32x4_t vx = vaddq_f32(vmulq_f32(fx, vqx), vox);
      const float32x4_t vy = vaddq_f32(vmulq_f32(fy, vqy), voy);
      const float32x4_t vz = vaddq_f32(vmulq_f32(fz, vqz), voz);

      const float32x4_t d = vaddq_f32(
          vaddq_f32(vmulq_f32(vy, vdy), vmulq_f32(vx, vdx)),
          vmulq_f32(vz, vdz));

      const uint32x4_t gt = vcgtq_f32(d, vbest);
      if (__builtin_expect(vmaxvq_u32(gt) != 0, 0)) {
        alignas(16) float ds[4], vxs[4], vys[4], vzs[4];
        vst1q_f32(ds, d);
        vst1q_f32(vxs, vx);
        vst1q_f32(vys, vy);
        vst1q_f32(vzs, vz);
        for (int k = 0; k < 4; ++k) {
          if (ds[k] > best_d) {
            best_d = ds[k];
            best_idx = i + k;
            best_vx = vxs[k];
            best_vy = vys[k];
            best_vz = vzs[k];
          }
        }
        vbest = vdupq_n_f32(best_d);
      }
    }
#endif

    for (; i < num_verts; ++i) {
      const int16_t* v = verts + i * 3;
      const float vx = static_cast<float>(v[0]) * qx + ox;
      const float vy = static_cast<float>(v[1]) * qy + oy;
      const float vz = static_cast<float>(v[2]) * qz + oz;
      const float d = (vy * dy + vx * dx) + vz * dz;
      if (d > best_d) {
        best_d = d;
        best_idx = i;
        best_vx = vx;
        best_vy = vy;
        best_vz = vz;
      }
    }
  }

  // 2. Curved edges (circle arcs / full wheel rims, 48 bytes each at bound+0xE4).
  const int32_t num_curved = *reinterpret_cast<const int32_t*>(bound + 0xEC);
  if (num_curved > 0) {
    const uint32_t edges_va = *reinterpret_cast<const uint32_t*>(bound + 0xE4);
    const uint8_t* edge = GPtr(edges_va);
    const float zero_x = Rd<float>(0x18CB7D0u);
    const float zero_y = Rd<float>(0x18CB7D4u);
    const float zero_z = Rd<float>(0x18CB7D8u);
    const float eps0 = Rd<float>(0x10AC9C0u);
    const float eps1 = Rd<float>(0x10AC9C4u);
    const float eps2 = Rd<float>(0x10AC9C8u);
    const float one = Rd<float>(0xE52BD0u);

    for (int32_t e = 0; e < num_curved; ++e, edge += 0x30) {
      const float radius = *reinterpret_cast<const float*>(edge + 0x20);
      if (!(radius > zero_x && radius > zero_y && radius > zero_z)) continue;

      const float nx = *reinterpret_cast<const float*>(edge + 0x10);
      const float ny = *reinterpret_cast<const float*>(edge + 0x14);
      const float nz = *reinterpret_cast<const float*>(edge + 0x18);

      // Project dir onto circle plane: t = cross(n, dir), proj = cross(t, n).
      const float tx = ny * dz - nz * dy;
      const float ty = nz * dx - nx * dz;
      const float tz = nx * dy - ny * dx;
      const float px = ty * nz - tz * ny;
      const float py = tz * nx - tx * nz;
      const float pz = tx * ny - ty * nx;

      const float proj_sq = (py * py + px * px) + pz * pz;
      if (!(proj_sq > eps0 && proj_sq > eps1 && proj_sq > eps2)) continue;

      const float inv_p = one / std::sqrt(proj_sq);
      const float sx = (radius * px) * inv_p;
      const float sy = (radius * py) * inv_p;
      const float sz = (radius * pz) * inv_p;

      const float cen_x = *reinterpret_cast<const float*>(edge + 0x00);
      const float cen_y = *reinterpret_cast<const float*>(edge + 0x04);
      const float cen_z = *reinterpret_cast<const float*>(edge + 0x08);

      const int32_t v0_idx = *reinterpret_cast<const int32_t*>(edge + 0x24);
      const int32_t v1_idx = *reinterpret_cast<const int32_t*>(edge + 0x28);

      bool in_arc = (v0_idx == v1_idx);
      if (!in_arc) {
        const int16_t* p0 = verts + v0_idx * 3;
        const int16_t* p1 = verts + v1_idx * 3;
        const float r0x = (static_cast<float>(p0[0]) * qx + ox) - cen_x;
        const float r0y = (static_cast<float>(p0[1]) * qy + oy) - cen_y;
        const float r0z = (static_cast<float>(p0[2]) * qz + oz) - cen_z;
        const float r1x = (static_cast<float>(p1[0]) * qx + ox) - cen_x;
        const float r1y = (static_cast<float>(p1[1]) * qy + oy) - cen_y;
        const float r1z = (static_cast<float>(p1[2]) * qz + oz) - cen_z;

        const float s01 = TripleDot(r0x, r0y, r0z, r1x, r1y, r1z, nx, ny, nz);
        const float s0c = TripleDot(r0x, r0y, r0z, sx, sy, sz, nx, ny, nz);
        const float sc1 = TripleDot(sx, sy, sz, r1x, r1y, r1z, nx, ny, nz);

        const bool b01 = (zero_x > s01);
        const bool b0c = (zero_x > s0c);
        const bool bc1 = (zero_x > sc1);
        in_arc = (!b01 && !b0c && !bc1) || (b01 && !(b0c && bc1));
      }

      if (in_arc) {
        const float cx = cen_x + sx;
        const float cy = cen_y + sy;
        const float cz = cen_z + sz;
        const float d = ((cx * dx) + (cz * dz)) + (cy * dy);
        if (d > best_d) {
          best_d = d;
          best_vx = cx;
          best_vy = cy;
          best_vz = cz;
        }
      }
    }
  }

  float* out = reinterpret_cast<float*>(GPtr(out_va));
  out[0] = best_vx;
  out[1] = best_vy;
  out[2] = best_vz;
  if (out_idx_va) {
    Wr<int32_t>(out_idx_va, best_idx);
  }
  c.eax = out_va;
  c.esp += 12u;
  return true;
}

}  // namespace bound_support

void f_00567940_lifted(Ctx& c);
void f_00567940(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x00567940);
  if (!native::Use(c, native_on, Native_00567940_x87)) {
    f_00567940_lifted(c);
    return;
  }
  if (!bound_support::On()) {
    Native_00567940(c);
    return;
  }

  if (__builtin_expect(!bound_support::Check(), 1)) {
    if (!bound_support::LocalGetSupportingVertex(c)) {
      Native_00567940(c);
    }
    return;
  }

  // Differential check mode (GTAIV_SUPPORT_CHECK=1): compare against Native_00567940.
  using namespace ::recomp::gen::native;
  const uint32_t out_va = c.esi;
  const uint32_t out_idx_va = Rd<uint32_t>(c.esp + 8u);
  Ctx ref_ctx = c;
  uint32_t orig_out[3] = {Rd<uint32_t>(out_va), Rd<uint32_t>(out_va + 4u), Rd<uint32_t>(out_va + 8u)};
  uint32_t orig_idx = out_idx_va ? Rd<uint32_t>(out_idx_va) : 0;

  if (!bound_support::LocalGetSupportingVertex(c)) {
    Native_00567940(c);
    return;
  }

  uint32_t got_out[3] = {Rd<uint32_t>(out_va), Rd<uint32_t>(out_va + 4u), Rd<uint32_t>(out_va + 8u)};
  uint32_t got_idx = out_idx_va ? Rd<uint32_t>(out_idx_va) : 0;
  uint32_t got_eax = c.eax;

  Wr<uint32_t>(out_va, orig_out[0]);
  Wr<uint32_t>(out_va + 4u, orig_out[1]);
  Wr<uint32_t>(out_va + 8u, orig_out[2]);
  if (out_idx_va) Wr<uint32_t>(out_idx_va, orig_idx);
  Native_00567940(ref_ctx);

  uint32_t ref_out[3] = {Rd<uint32_t>(out_va), Rd<uint32_t>(out_va + 4u), Rd<uint32_t>(out_va + 8u)};
  uint32_t ref_idx = out_idx_va ? Rd<uint32_t>(out_idx_va) : 0;
  const bool differs = (got_eax != ref_ctx.eax) || (got_idx != ref_idx) ||
                       (got_out[0] != ref_out[0]) || (got_out[1] != ref_out[1]) || (got_out[2] != ref_out[2]);

  Wr<uint32_t>(out_va, got_out[0]);
  Wr<uint32_t>(out_va + 4u, got_out[1]);
  Wr<uint32_t>(out_va + 8u, got_out[2]);
  if (out_idx_va) Wr<uint32_t>(out_idx_va, got_idx);

  const uint64_t n = bound_support::g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (differs) {
    const uint64_t d = bound_support::g_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
    if (d <= 20) {
      WarnF("gtaiv: support: diff #%llu idx %d vs %d out (%08X,%08X,%08X) vs (%08X,%08X,%08X)\n",
            static_cast<unsigned long long>(d), static_cast<int>(got_idx), static_cast<int>(ref_idx),
            got_out[0], got_out[1], got_out[2], ref_out[0], ref_out[1], ref_out[2]);
    }
  }
  if ((n & 0xFFFFFu) == 0) {
    WarnF("gtaiv: support: %llu checked, %llu diffs, %llu cw fallbacks\n",
          static_cast<unsigned long long>(n),
          static_cast<unsigned long long>(bound_support::g_diffs.load()),
          static_cast<unsigned long long>(bound_support::g_cw_fallbacks.load()));
  }
}
