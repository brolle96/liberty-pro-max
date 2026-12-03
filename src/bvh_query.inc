// Readable C++ for spatial BVH point query (00A390C0) and PointInAABB (009148C0).
//
// In the chase profile (prof-r), 00A390C0 (0.12 ms/frame self) + 009148C0
// (0.19 ms/frame self) account for ~0.31 ms/frame inside f_00957080 (scene
// visibility/sector lookup), because 00A390C0 allocates a 2 KB guest-stack
// traversal stack and does a full recomp::Ctx call to 009148C0 for every child.
//
// Controls:
//   GTAIV_BVH=0   always run Native_00A390C0 / Native_009148C0 (x86n baseline)
//   GTAIV_BVH=1   (default) run the readable C++ implementation
//   GTAIV_BVH_CHECK=1  also run Native_00A390C0 on every call and verify
//                      bit-for-bit equality of *out_count and out_list[0..n-1].

namespace bvh_query {

bool On() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_BVH");
    return !e || *e != '0';
  }();
  return on;
}

bool Check() {
  static const bool on = [] {
    const char* e = std::getenv("GTAIV_BVH_CHECK");
    return e && *e == '1';
  }();
  return on;
}

std::atomic<uint64_t> g_calls{0}, g_diffs{0};

// Matches 009148C0 (comiss + ja/jbe semantics, including NaN behavior):
// returns true iff none of (min > pt) or (pt > max) holds on x, y, z.
inline bool PointInAABB(const float* box, float px, float py, float pz) {
  return !(box[0] > px || box[1] > py || box[2] > pz ||
           px > box[4] || py > box[5] || pz > box[6]);
}

void QueryPoint(Ctx& c) {
  using namespace ::recomp::gen::native;

  uint32_t cur_va = c.eax;
  const uint32_t pt_va = Rd<uint32_t>(c.esp + 4u);
  const uint32_t out_list_va = Rd<uint32_t>(c.esp + 8u);
  const uint32_t out_count_va = Rd<uint32_t>(c.esp + 12u);

  const float* pt = reinterpret_cast<const float*>(GPtr(pt_va));
  const float px = pt[0], py = pt[1], pz = pt[2];

  const uint32_t root_va = Rd<uint32_t>(0x13E4218u);
  int32_t* out_count = reinterpret_cast<int32_t*>(GPtr(out_count_va));

  if (cur_va == 0) {
    cur_va = root_va;
    if (cur_va != 0) {
      const float* root_box = reinterpret_cast<const float*>(GPtr(cur_va));
      if (!PointInAABB(root_box, px, py, pz)) {
        c.esp += 4u;
        return;
      }
    }
    *out_count = 0;
  }

  if (cur_va == 0) {
    c.esp += 4u;
    return;
  }

  uint32_t* out_list = reinterpret_cast<uint32_t*>(GPtr(out_list_va));
  const uint8_t* nodes_base = GPtr(0x13FDD90u);

  uint32_t node_stack[256];
  uint32_t idx_stack[256];
  int sp = 0;
  uint32_t child_i = 0;

  while (cur_va != 0) {
    const uint8_t* node = GPtr(cur_va);
    const uint32_t is_internal = *reinterpret_cast<const uint32_t*>(node + 0x20);
    if (is_internal == 0) {
      const int32_t cnt = *out_count;
      if (cnt < 15) {
        const int32_t leaf_idx = static_cast<int32_t>(*reinterpret_cast<const int16_t*>(node + 0x24));
        out_list[cnt] = 0x13E4250u + static_cast<uint32_t>(leaf_idx << 6);
        *out_count = cnt + 1;
      }
      if (sp == 0) break;
      --sp;
      cur_va = node_stack[sp];
      child_i = idx_stack[sp];
    } else {
      const uint32_t num_children = node[0x27];
      if (child_i == num_children) {
        if (cur_va == root_va || sp == 0) break;
        --sp;
        cur_va = node_stack[sp];
        child_i = idx_stack[sp];
      } else {
        const uint32_t child_id = node[0x28 + child_i];
        const uint32_t child_off = child_id * 48u;
        const float* child_box = reinterpret_cast<const float*>(nodes_base + child_off);
        if (PointInAABB(child_box, px, py, pz)) {
          node_stack[sp] = cur_va;
          idx_stack[sp] = child_i + 1u;
          ++sp;
          cur_va = 0x13FDD90u + child_off;
          child_i = 0;
        } else {
          ++child_i;
        }
      }
    }
  }

  c.esp += 4u;
}

}  // namespace bvh_query

void f_009148C0_lifted(Ctx& c);
void f_009148C0(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x009148C0);
  if (!native::Use(c, native_on, Native_009148C0_x87)) {
    f_009148C0_lifted(c);
    return;
  }
  if (!bvh_query::On()) {
    Native_009148C0(c);
    return;
  }
  using namespace ::recomp::gen::native;
  const float* box = reinterpret_cast<const float*>(GPtr(c.ecx));
  const float* pt = reinterpret_cast<const float*>(GPtr(Rd<uint32_t>(c.esp + 4u)));
  const uint32_t hit = bvh_query::PointInAABB(box, pt[0], pt[1], pt[2]) ? 1u : 0u;
  c.eax = (c.eax & ~0xFFu) | hit;
  c.esp += 8u;
}

void f_00A390C0_lifted(Ctx& c);
void f_00A390C0(Ctx& c) {
  static const bool native_on = native::On() && native::Enabled(0x00A390C0);
  if (!native::Use(c, native_on, Native_00A390C0_x87)) {
    f_00A390C0_lifted(c);
    return;
  }
  if (!bvh_query::On()) {
    Native_00A390C0(c);
    return;
  }

  if (__builtin_expect(!bvh_query::Check(), 1)) {
    bvh_query::QueryPoint(c);
    return;
  }

  // Differential check mode (GTAIV_BVH_CHECK=1).
  using namespace ::recomp::gen::native;
  const uint32_t out_list_va = Rd<uint32_t>(c.esp + 8u);
  const uint32_t out_count_va = Rd<uint32_t>(c.esp + 12u);
  Ctx ref_ctx = c;
  int32_t orig_count = static_cast<int32_t>(Rd<uint32_t>(out_count_va));
  uint32_t orig_list[15];
  std::memcpy(orig_list, GPtr(out_list_va), sizeof(orig_list));

  bvh_query::QueryPoint(c);

  int32_t got_count = static_cast<int32_t>(Rd<uint32_t>(out_count_va));
  uint32_t got_list[15];
  std::memcpy(got_list, GPtr(out_list_va), sizeof(got_list));

  Wr<int32_t>(out_count_va, orig_count);
  std::memcpy(GPtr(out_list_va), orig_list, sizeof(orig_list));
  Native_00A390C0(ref_ctx);

  int32_t ref_count = static_cast<int32_t>(Rd<uint32_t>(out_count_va));
  uint32_t ref_list[15];
  std::memcpy(ref_list, GPtr(out_list_va), sizeof(ref_list));

  bool differs = (got_count != ref_count);
  if (!differs && got_count > 0) {
    const int n = got_count < 15 ? got_count : 15;
    if (std::memcmp(got_list, ref_list, static_cast<size_t>(n) * 4u) != 0) differs = true;
  }

  Wr<int32_t>(out_count_va, got_count);
  std::memcpy(GPtr(out_list_va), got_list, sizeof(got_list));

  const uint64_t n = bvh_query::g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (differs) {
    const uint64_t d = bvh_query::g_diffs.fetch_add(1, std::memory_order_relaxed) + 1;
    if (d <= 20) {
      WarnF("gtaiv: bvh: diff #%llu count %d vs %d\n", static_cast<unsigned long long>(d), got_count, ref_count);
    }
  }
  if ((n & 0x3FFFFu) == 0) {
    WarnF("gtaiv: bvh: %llu checked, %llu diffs\n",
          static_cast<unsigned long long>(n),
          static_cast<unsigned long long>(bvh_query::g_diffs.load()));
  }
}
