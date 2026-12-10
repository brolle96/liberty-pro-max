// Clean-room GTA V .rel metadata binary parser implementation.
#include "rel_loader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>

#include "awc_loader.h"

namespace gtav_audio {

namespace {

constexpr float kHalfPi = 1.57079632679489661923f;

inline uint16_t Rd16(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return v;
}
inline int16_t RdS16(const uint8_t* p) {
  int16_t v;
  std::memcpy(&v, p, 2);
  return v;
}
inline uint32_t Rd32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
inline int32_t RdS32(const uint8_t* p) {
  int32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
inline float RdF32(const uint8_t* p) {
  float v;
  std::memcpy(&v, p, 4);
  return v;
}

std::string ToLowerSlash(std::string_view sv) {
  std::string out;
  out.reserve(sv.size());
  for (unsigned char c : sv) {
    char ch = static_cast<char>(std::tolower(c));
    if (ch == '\\') ch = '/';
    out.push_back(ch);
  }
  return out;
}

// Parse bitmask-driven RelSoundHeader on every Dat54 sound record.
// Returns byte offset right after the header, or 0 on bounds error.
struct ParsedSoundHeader {
  size_t body_offset = 0;
  int16_t volume_mb = 0;
  int16_t pitch_cents = 0;
  uint16_t pitch_var_cents = 0;
  uint32_t category_hash = 0;
  uint32_t volume_curve_hash = 0;
};

ParsedSoundHeader ParseRelSoundHeader(const uint8_t* rec, size_t len) {
  ParsedSoundHeader h;
  if (len < 5) return h;
  static constexpr uint8_t kBitSizes[32] = {
      4, 4, 2, 2, 2, 2, 2, 2, 2, 2, 4, 4, 2, 2, 2, 4,
      2, 2, 2, 2, 4, 2, 1, 1, 1, 4, 4, 2, 2, 2, 1, 1,
  };
  const uint32_t flags = Rd32(rec + 1);
  size_t p = 5;
  for (int b = 0; b < 32; ++b) {
    if ((flags & (1u << b)) == 0u) continue;
    const size_t sz = kBitSizes[b];
    if (p + sz > len) return ParsedSoundHeader{};
    if (b == 2) h.volume_mb = RdS16(rec + p);
    else if (b == 4) h.pitch_cents = RdS16(rec + p);
    else if (b == 5) h.pitch_var_cents = Rd16(rec + p);
    else if (b == 15) h.category_hash = Rd32(rec + p);
    else if (b == 20) h.volume_curve_hash = Rd32(rec + p);
    p += sz;
  }
  h.body_offset = p;
  return h;
}

}  // namespace

float Dat16Curve::Evaluate(float x) const {
  if (!std::isfinite(x)) x = min_input;
  const bool clamp_input = (flags & 1u) != 0u;
  if (clamp_input && max_input >= min_input) {
    x = std::clamp(x, min_input, max_input);
  }
  const float span = max_input - min_input;
  const float t_norm = (std::fabs(span) > 1e-7f) ? std::clamp((x - min_input) / span, 0.0f, 1.0f) : 0.0f;

  switch (type_id) {
    case 1:  // ConstantCurve
      return p0;
    case 2:  // LinearCurve (p0=Lx, p1=Ly, p2=Rx, p3=Ry)
    case 3:  // LinearDbCurve
    {
      const float dx = p2 - p0;
      const float t = (std::fabs(dx) > 1e-7f) ? std::clamp((x - p0) / dx, 0.0f, 1.0f) : 0.0f;
      const float y = p1 + t * (p3 - p1);
      return (type_id == 3) ? std::pow(10.0f, y / 20.0f) : y;
    }
    case 4:  // PiecewiseLinearCurve
    {
      if (points.empty()) return 0.0f;
      if (points.size() == 1 || x <= points.front().first) return points.front().second;
      if (x >= points.back().first) return points.back().second;
      auto it = std::lower_bound(points.begin(), points.end(), x,
                                 [](const auto& pt, float val) { return pt.first < val; });
      if (it == points.begin()) return it->second;
      const auto& b = *it;
      const auto& a = *(it - 1);
      const float dx = b.first - a.first;
      const float t = (std::fabs(dx) > 1e-7f) ? ((x - a.first) / dx) : 0.0f;
      return a.second + t * (b.second - a.second);
    }
    case 5:  // EqualPowerCurve
    {
      const float u = flip ? (1.0f - t_norm) : t_norm;
      return std::sin(u * kHalfPi);
    }
    case 6:   // ValueTableCurve
    case 15:  // DistanceAttenuationValueTableCurve
    {
      if (values.empty()) return 0.0f;
      if (values.size() == 1) return values[0];
      const float fidx = t_norm * float(values.size() - 1);
      const size_t i0 = std::min(values.size() - 1, static_cast<size_t>(fidx));
      const size_t i1 = std::min(values.size() - 1, i0 + 1);
      const float frac = fidx - float(i0);
      return values[i0] + frac * (values[i1] - values[i0]);
    }
    case 7:  // ExponentialCurve
    {
      const float u = flip ? (1.0f - t_norm) : t_norm;
      return std::pow(std::max(0.0f, u), p0);
    }
    case 8:  // DecayingExponentialCurve
      return std::exp(-p0 * x);
    case 9:  // DecayingSquaredExponentialCurve
      return std::exp(-p0 * x * x);
    case 10:  // SineCurve (p0=StartPhase, p1=EndPhase, p2=Freq, p3=VScale, p4=VOff)
    {
      const float phase = p0 + t_norm * (p1 - p0);
      return std::sin(phase * p2) * p3 + p4;
    }
    case 12:  // OneOverXSquaredCurve
    {
      const float u = x * p0;
      return 1.0f / (1.0f + u * u);
    }
    case 13:  // DefaultDistanceAttenuationCurve
    {
      const float d = std::max(min_input, x);
      return (d > 1.0f) ? (1.0f / d) : 1.0f;
    }
    default:
      return 0.0f;
  }
}

void RelMetadataStore::IndexNameTable(const uint8_t* nt, size_t nt_len) {
  if (!nt || nt_len < 4) return;
  const uint32_t count = Rd32(nt);
  const size_t str_base = 4 + size_t(count) * 4;
  if (count == 0 || str_base >= nt_len) return;

  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t off = Rd32(nt + 4 + size_t(i) * 4);
    const size_t pos = str_base + off;
    if (pos >= nt_len) continue;
    const char* s = reinterpret_cast<const char*>(nt + pos);
    const size_t maxlen = nt_len - pos;
    const size_t slen = strnlen(s, maxlen);
    if (slen == 0) continue;
    const std::string norm = ToLowerSlash(std::string_view(s, slen));
    container_names_[JoaatLower(norm)] = norm;
  }
}

void RelMetadataStore::ParseDat151Record(uint32_t name_hash, const uint8_t* rec, size_t len) {
  if (len < 16) return;
  const uint8_t tid = rec[0];

  if (tid == 3 && len >= 256) {  // Dat151CarAudioSettings
    Dat151CarAudioSettings c;
    c.name_hash = name_hash;
    c.flags = Rd32(rec + 4);
    c.engine_hash = Rd32(rec + 8);
    c.granular_engine_hash = Rd32(rec + 12);
    c.horn_sounds_hash = Rd32(rec + 16);
    c.door_open_hash = Rd32(rec + 20);
    c.door_close_hash = Rd32(rec + 24);
    c.boot_open_hash = Rd32(rec + 28);
    c.boot_close_hash = Rd32(rec + 32);
    c.brake_squeek_factor = RdF32(rec + 40);
    c.suspension_up_hash = Rd32(rec + 44);
    c.suspension_down_hash = Rd32(rec + 48);
    c.jump_land_hash = Rd32(rec + 80);
    c.indicator_on_hash = Rd32(rec + 100);
    c.indicator_off_hash = Rd32(rec + 104);
    c.handbrake_hash = Rd32(rec + 108);
    c.startup_revs_hash = Rd32(rec + 136);
    c.max_rolloff_player = RdF32(rec + 152);
    c.max_rolloff_npc = RdF32(rec + 156);
    c.siren_sounds_hash = Rd32(rec + 168);
    c.openness = std::clamp(RdF32(rec + 220), 0.0f, 1.0f);
    c.shutdown_hash = Rd32(rec + 236);

    // Variable-length tail (base = 256, +4 = 260, +36 = 292).
    if (len >= 292) {
      c.revs_inc_smoothing = Rd16(rec + 260);
      c.revs_dec_smoothing = Rd16(rec + 262);
      c.interior_view_openness = std::clamp(RdF32(rec + 280), 0.0f, 1.0f);
    }
    cars_[name_hash] = c;
  } else if (tid == 88 && len >= 244) {  // Dat151GranularEngineAudioSettings
    Dat151GranularEngineAudioSettings g;
    g.name_hash = name_hash;
    g.flags = Rd32(rec + 0x04);
    g.master_volume_mb = RdS32(rec + 0x08);
    g.engine_accel_hash = Rd32(rec + 0x0C);
    g.exhaust_accel_hash = Rd32(rec + 0x10);
    g.engine_vol_pre_mb = RdS32(rec + 0x14);
    g.exhaust_vol_pre_mb = RdS32(rec + 0x18);
    g.accel_vol_pre_mb = RdS32(rec + 0x1C);
    g.decel_vol_pre_mb = RdS32(rec + 0x20);
    g.idle_vol_pre_mb = RdS32(rec + 0x24);
    g.engine_vol_post_mb = RdS32(rec + 0x38);
    g.exhaust_vol_post_mb = RdS32(rec + 0x3C);
    g.engine_max_cone_atten_mb = RdS32(rec + 0x40);
    g.exhaust_max_cone_atten_mb = RdS32(rec + 0x44);
    g.engine_revs_vol_post_mb = RdS32(rec + 0x48);
    g.exhaust_revs_vol_post_mb = RdS32(rec + 0x4C);
    g.engine_throttle_vol_post_mb = RdS32(rec + 0x50);
    g.exhaust_throttle_vol_post_mb = RdS32(rec + 0x54);
    g.wobble_length = Rd32(rec + 0x58);
    g.wobble_length_var = RdF32(rec + 0x5C);
    g.wobble_speed = RdF32(rec + 0x60);
    g.wobble_speed_var = RdF32(rec + 0x64);
    g.wobble_pitch = RdF32(rec + 0x68);
    g.wobble_pitch_var = RdF32(rec + 0x6C);
    g.wobble_vol = RdF32(rec + 0x70);
    g.wobble_vol_var = RdF32(rec + 0x74);
    g.engine_clutch_atten_mb = RdS32(rec + 0x78);
    g.exhaust_clutch_atten_mb = RdS32(rec + 0x7C);
    g.engine_synth_def = Rd32(rec + 0x80);
    g.engine_synth_preset = Rd32(rec + 0x84);
    g.exhaust_synth_def = Rd32(rec + 0x88);
    g.exhaust_synth_preset = Rd32(rec + 0x8C);
    g.npc_engine_accel_hash = Rd32(rec + 0x90);
    g.npc_exhaust_accel_hash = Rd32(rec + 0x94);
    g.rev_limiter_pop_hash = Rd32(rec + 0x98);
    g.min_rpm_override = Rd32(rec + 0x9C);
    g.max_rpm_override = Rd32(rec + 0xA0);
    g.exhaust_proximity_vol_post_mb = RdS32(rec + 0xAC);
    g.rev_limiter_grains_to_play = Rd32(rec + 0xB0);
    g.rev_limiter_grains_to_skip = Rd32(rec + 0xB4);
    g.synchronised_synth_hash = Rd32(rec + 0xB8);
    g.engine_idle_vol_post_mb = RdS32(rec + 0xDC);
    g.exhaust_idle_vol_post_mb = RdS32(rec + 0xE0);
    g.startup_boost_engine_mb = RdS32(rec + 0xE4);
    g.startup_boost_exhaust_mb = RdS32(rec + 0xE8);
    g.rev_limiter_apply_type = RdS32(rec + 0xEC);
    g.rev_limiter_volume_cut = RdF32(rec + 0xF0);
    granular_engines_[name_hash] = g;
  } else if (tid == 4 && len >= 140) {  // Dat151VehicleEngineAudioSettings (verified against RelFile.cs)
    Dat151VehicleEngineAudioSettings e;
    e.name_hash = name_hash;
    e.flags = Rd32(rec + 0x04);
    e.turbo_whine_hash = Rd32(rec + 0x4C);
    e.dump_valve_hash = Rd32(rec + 0x58);
    e.gear_trans_loop_hash = Rd32(rec + 0x64);
    e.ignition_hash = Rd32(rec + 0x74);
    e.exhaust_pops_hash = Rd32(rec + 0x80);
    if (len >= 0xE8) {
      const uint32_t upg_pops = Rd32(rec + 0xE4);
      if (e.exhaust_pops_hash == 0 || e.exhaust_pops_hash == 0xE38FCF16u) {
        e.exhaust_pops_hash = upg_pops;
      }
    }
    vehicle_engines_[name_hash] = e;
  }
}

void RelMetadataStore::ParseDat54Record(uint32_t name_hash, const uint8_t* rec, size_t len) {
  if (len < 6) return;
  const uint8_t tid = rec[0];
  const ParsedSoundHeader hdr = ParseRelSoundHeader(rec, len);
  if (hdr.body_offset == 0) return;
  size_t p = hdr.body_offset;

  if (tid == 19) {  // Dat54GranularSound
    if (p + 125 > len) return;
    Dat54GranularSound gs;
    gs.name_hash = name_hash;
    gs.header_volume_mb = hdr.volume_mb;
    gs.category_hash = hdr.category_hash;
    gs.volume_curve_hash = hdr.volume_curve_hash;

    p += 4;  // WaveSlotIndex
    for (int i = 0; i < 6; ++i) {
      gs.channels[size_t(i)].container_hash = Rd32(rec + p);
      gs.channels[size_t(i)].file_hash = Rd32(rec + p + 4);
      p += 8;
    }
    for (int i = 0; i < 6; ++i) {
      gs.channels[size_t(i)].output_buffer = rec[p + 0];
      gs.channels[size_t(i)].clock_index = rec[p + 1];
      gs.channels[size_t(i)].stretch_min = rec[p + 2];
      gs.channels[size_t(i)].stretch_max = rec[p + 3];
      gs.channels[size_t(i)].max_loop_proportion = RdF32(rec + p + 4);
      p += 8;
    }
    gs.loop_rand_change_rate = RdF32(rec + p);
    gs.loop_rand_pitch_fraction = RdF32(rec + p + 4);
    p += 8;
    for (int i = 0; i < 6; ++i) {
      gs.channels[size_t(i)].channel_volume_mb = RdS16(rec + p);
      p += 2;
    }
    gs.parent_sound_hash = Rd32(rec + p);
    p += 4;

    const uint8_t clock_cnt = rec[p++];
    if (p + size_t(clock_cnt) * 8 > len) return;
    gs.clocks.reserve(clock_cnt);
    for (uint8_t c = 0; c < clock_cnt; ++c) {
      const float lo = RdF32(rec + p);
      const float hi = RdF32(rec + p + 4);
      p += 8;
      gs.clocks.emplace_back(lo, hi);
    }
    granular_sounds_[name_hash] = std::move(gs);
  } else if (tid == 12 && p + 8 <= len) {  // Dat54SimpleSound
    Dat54SimpleSound ss;
    ss.name_hash = name_hash;
    ss.header_volume_mb = hdr.volume_mb;
    ss.header_pitch_cents = hdr.pitch_cents;
    ss.header_pitch_var_cents = hdr.pitch_var_cents;
    ss.container_hash = Rd32(rec + p);
    ss.file_hash = Rd32(rec + p + 4);
    simple_sounds_[name_hash] = ss;
  } else if (tid == 6 && p + 4 <= len) {  // Dat54WrapperSound
    const uint32_t child = Rd32(rec + p);
    if (child != 0) {
      Dat54GraphNode gn;
      gn.type_id = tid;
      gn.header_volume_mb = hdr.volume_mb;
      gn.header_pitch_cents = hdr.pitch_cents;
      gn.header_pitch_var_cents = hdr.pitch_var_cents;
      gn.children.push_back(child);
      graph_nodes_[name_hash] = std::move(gn);
    }
  } else if (tid == 1 && p + 10 <= len) {  // Dat54LoopingSound
    Dat54GraphNode gn;
    gn.type_id = tid;
    gn.header_volume_mb = hdr.volume_mb;
    gn.header_pitch_cents = hdr.pitch_cents;
    gn.header_pitch_var_cents = hdr.pitch_var_cents;
    gn.children.push_back(Rd32(rec + p + 6));
    graph_nodes_[name_hash] = std::move(gn);
  } else if (tid == 13 && p + 1 <= len) {  // Dat54MultitrackSound
    const uint8_t cnt = rec[p];
    if (p + 1 + size_t(cnt) * 4 <= len) {
      Dat54GraphNode gn;
      gn.type_id = tid;
      gn.header_volume_mb = hdr.volume_mb;
      gn.header_pitch_cents = hdr.pitch_cents;
      gn.header_pitch_var_cents = hdr.pitch_var_cents;
      gn.children.reserve(cnt);
      for (uint8_t i = 0; i < cnt; ++i) gn.children.push_back(Rd32(rec + p + 1 + size_t(i) * 4));
      graph_nodes_[name_hash] = std::move(gn);
    }
  } else if (tid == 14 && p + 2 <= len) {  // Dat54RandomizedSound
    const uint8_t hcnt = rec[p + 1];
    size_t vp = p + 2 + size_t(hcnt);
    if (vp + 1 <= len) {
      const uint8_t vcnt = rec[vp++];
      if (vp + size_t(vcnt) * 8 <= len) {
        Dat54GraphNode gn;
        gn.type_id = tid;
        gn.header_volume_mb = hdr.volume_mb;
        gn.header_pitch_cents = hdr.pitch_cents;
        gn.header_pitch_var_cents = hdr.pitch_var_cents;
        gn.children.reserve(vcnt);
        for (uint8_t i = 0; i < vcnt; ++i) {
          gn.children.push_back(Rd32(rec + vp));
          vp += 8;
        }
        graph_nodes_[name_hash] = std::move(gn);
      }
    }
  } else if (tid == 32 && p + 4 <= len) {  // Dat54SoundSet
    const uint32_t cnt = Rd32(rec + p);
    if (cnt <= 128u && p + 4 + size_t(cnt) * 8 <= len) {
      Dat54GraphNode gn;
      gn.type_id = tid;
      gn.header_volume_mb = hdr.volume_mb;
      gn.header_pitch_cents = hdr.pitch_cents;
      gn.header_pitch_var_cents = hdr.pitch_var_cents;
      gn.children.reserve(cnt);
      for (uint32_t i = 0; i < cnt; ++i) {
        gn.children.push_back(Rd32(rec + p + 4 + size_t(i) * 8 + 4));
      }
      graph_nodes_[name_hash] = std::move(gn);
    }
  }
}

void RelMetadataStore::ParseDat16Record(uint32_t name_hash, const uint8_t* rec, size_t len) {
  if (len < 16) return;
  Dat16Curve c;
  c.name_hash = name_hash;
  c.type_id = rec[0];
  c.flags = Rd32(rec + 4);
  c.min_input = RdF32(rec + 8);
  c.max_input = RdF32(rec + 12);
  size_t p = 16;

  switch (c.type_id) {
    case 1:
      if (p + 4 > len) return;
      c.p0 = RdF32(rec + p);
      break;
    case 2:
    case 3:
      if (p + 16 > len) return;
      c.p0 = RdF32(rec + p + 0);
      c.p1 = RdF32(rec + p + 4);
      c.p2 = RdF32(rec + p + 8);
      c.p3 = RdF32(rec + p + 12);
      break;
    case 4: {
      if (p + 4 > len) return;
      const uint32_t n = Rd32(rec + p);
      p += 4;
      if (n > 4096u || p + size_t(n) * 8 > len) return;
      c.points.reserve(n);
      for (uint32_t i = 0; i < n; ++i) {
        c.points.emplace_back(RdF32(rec + p), RdF32(rec + p + 4));
        p += 8;
      }
      break;
    }
    case 5:
      if (p + 4 > len) return;
      c.flip = RdS32(rec + p);
      break;
    case 6:
    case 15: {
      if (p + 4 > len) return;
      const uint32_t n = Rd32(rec + p);
      p += 4;
      if (n > 4096u || p + size_t(n) * 4 > len) return;
      c.values.reserve(n);
      for (uint32_t i = 0; i < n; ++i) {
        c.values.push_back(RdF32(rec + p));
        p += 4;
      }
      break;
    }
    case 7:
      if (p + 8 > len) return;
      c.flip = RdS32(rec + p);
      c.p0 = RdF32(rec + p + 4);
      break;
    case 8:
    case 9:
    case 12:
      if (p + 4 > len) return;
      c.p0 = RdF32(rec + p);
      break;
    case 10:
      if (p + 20 > len) return;
      c.p0 = RdF32(rec + p + 0);
      c.p1 = RdF32(rec + p + 4);
      c.p2 = RdF32(rec + p + 8);
      c.p3 = RdF32(rec + p + 12);
      c.p4 = RdF32(rec + p + 16);
      break;
    case 13:
      break;
    default:
      return;
  }
  curves_[name_hash] = std::move(c);
}

void RelMetadataStore::ParseDat10Record(uint32_t name_hash, const uint8_t* rec, size_t len) {
  if (len < 9) return;
  const uint8_t tid = rec[0];
  size_t p = 8;

  if (tid == 1) {  // Dat10SynthPreset
    const uint8_t vc = rec[p++];
    if (p + size_t(vc) * 12 > len) return;
    Dat10SynthPreset pr;
    pr.name_hash = name_hash;
    pr.variables.reserve(vc);
    for (uint8_t i = 0; i < vc; ++i) {
      Dat10SynthPreset::Var v;
      v.name_hash = Rd32(rec + p);
      v.value1 = RdF32(rec + p + 4);
      v.value2 = RdF32(rec + p + 8);
      p += 12;
      pr.variables.push_back(v);
    }
    dat10_presets_[name_hash] = std::move(pr);
  } else if (tid == 3) {  // Dat10Synth
    if (p + 28 > len) return;
    Dat10Synth sy;
    sy.name_hash = name_hash;
    sy.buffers_count = RdS32(rec + p + 0);
    sy.registers_count = RdS32(rec + p + 4);
    sy.outputs_count = RdS32(rec + p + 8);
    std::memcpy(sy.output_indices, rec + p + 12, 4);
    const int32_t bc_len = RdS32(rec + p + 16);
    sy.state_blocks_count = RdS32(rec + p + 20);
    sy.runtime_cost = RdS32(rec + p + 24);
    p += 28;
    if (bc_len < 0 || p + size_t(bc_len) + 8 > len) return;
    sy.bytecode.assign(rec + p, rec + p + size_t(bc_len));
    p += size_t(bc_len);

    const int32_t cc = RdS32(rec + p);
    p += 4;
    if (cc < 0 || p + size_t(cc) * 4 + 4 > len) return;
    sy.constants.reserve(size_t(cc));
    for (int32_t i = 0; i < cc; ++i) {
      sy.constants.push_back(RdF32(rec + p));
      p += 4;
    }

    const int32_t vc = RdS32(rec + p);
    p += 4;
    if (vc < 0 || p + size_t(vc) * 8 > len) return;
    sy.variables.reserve(size_t(vc));
    for (int32_t i = 0; i < vc; ++i) {
      sy.variables.emplace_back(Rd32(rec + p), RdF32(rec + p + 4));
      p += 8;
    }
    dat10_synths_[name_hash] = std::move(sy);
  }
}

bool RelMetadataStore::LoadRelMemory(const uint8_t* data, size_t size) {
  if (!data || size < 16) return false;
  const uint32_t rel_type = Rd32(data + 0);
  const uint32_t data_len = Rd32(data + 4);
  if (8ull + data_len + 8ull > size) return false;

  const uint8_t* data_block = data + 8;
  size_t pos = 8 + size_t(data_len);

  const uint32_t nt_len = Rd32(data + pos);
  pos += 4;
  if (pos + nt_len + 4 > size) return false;
  if (rel_type == 54 && nt_len > 4) {
    IndexNameTable(data + pos, nt_len);
  }
  pos += nt_len;

  const uint32_t idx_count = Rd32(data + pos);
  pos += 4;
  if (pos + uint64_t(idx_count) * 12ull > size) return false;

  for (uint32_t i = 0; i < idx_count; ++i) {
    const uint32_t name_hash = Rd32(data + pos + size_t(i) * 12 + 0);
    const uint32_t rec_off = Rd32(data + pos + size_t(i) * 12 + 4);
    const uint32_t rec_len = Rd32(data + pos + size_t(i) * 12 + 8);
    if (rec_off > data_len || rec_len > data_len - rec_off) continue;
    const uint8_t* rec = data_block + rec_off;

    if (rel_type == 151) ParseDat151Record(name_hash, rec, rec_len);
    else if (rel_type == 54) ParseDat54Record(name_hash, rec, rec_len);
    else if (rel_type == 16) ParseDat16Record(name_hash, rec, rec_len);
    else if (rel_type == 10) ParseDat10Record(name_hash, rec, rec_len);
  }
  return true;
}

bool RelMetadataStore::LoadRelFile(const std::filesystem::path& path) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) return false;
  const std::streamsize sz = f.tellg();
  if (sz < 16) return false;
  std::vector<uint8_t> buf(static_cast<size_t>(sz));
  f.seekg(0, std::ios::beg);
  if (!f.read(reinterpret_cast<char*>(buf.data()), sz)) return false;
  return LoadRelMemory(buf.data(), buf.size());
}

void RelMetadataStore::LoadFromModsRoot(const std::filesystem::path& mods_root) {
  std::error_code ec;
  const auto cfg = mods_root / "config";
  static constexpr const char* kBaseOrder[] = {
      "curves.dat16.rel",
      "dlctu_curves.dat16.rel",
      "optamp.dat10.rel",
      "sounds.dat54.rel",
      "sp_sounds.dat54.rel",
      "dlc_gtao_sounds.dat54.rel",
      "dlctu_sounds.dat54.rel",
      "game.dat151.rel",
      "dlc_gtao_game.dat151.rel",
      "dlctu_game.dat151.rel",
  };
  for (const char* name : kBaseOrder) {
    const auto p = cfg / name;
    if (std::filesystem::exists(p, ec)) LoadRelFile(p);
  }

  // Also load any custom community *_game.dat151.rel / *_sounds.dat54.rel dropped into banks/.
  const auto banks = mods_root / "banks";
  if (std::filesystem::exists(banks, ec)) {
    std::vector<std::filesystem::path> rels;
    for (const auto& e : std::filesystem::recursive_directory_iterator(banks, ec)) {
      if (!e.is_regular_file(ec)) continue;
      if (ToLowerSlash(e.path().extension().string()) == ".rel") rels.push_back(e.path());
    }
    std::sort(rels.begin(), rels.end());
    for (const auto& p : rels) LoadRelFile(p);
  }
}

bool RelMetadataStore::ResolveContainerRelPath(uint32_t container_hash,
                                               std::string& out_rel_path) const {
  auto it = container_names_.find(container_hash);
  if (it == container_names_.end()) return false;
  const std::string& full = it->second;  // e.g. "streamed_vehicles_granular/supercar_8_us_v8"
  const size_t slash = full.find_last_of('/');
  const std::string stem = (slash == std::string::npos) ? full : full.substr(slash + 1);
  if (full.rfind("streamed_vehicles_granular_npc/", 0) == 0) {
    out_rel_path = "banks/granular_npc/" + stem + ".awc";
  } else if (full.rfind("streamed_vehicles_granular/", 0) == 0) {
    out_rel_path = "banks/granular/" + stem + ".awc";
  } else if (full.rfind("streamed_vehicles/", 0) == 0) {
    out_rel_path = "banks/vehicles/" + stem + ".awc";
  } else if (full.rfind("resident/", 0) == 0) {
    out_rel_path = "banks/resident/" + stem + ".awc";
  } else {
    out_rel_path = "banks/" + stem + ".awc";
  }
  return true;
}

void RelMetadataStore::ResolveSoundWaves(uint32_t sound_hash, std::vector<ResolvedWaveRef>& out,
                                         size_t max_waves, int depth,
                                         int32_t accum_vol_mb, int32_t accum_pitch_c,
                                         uint16_t accum_pitch_var) const {
  if (depth > 6 || sound_hash == 0 || out.size() >= max_waves) return;
  if (const Dat54SimpleSound* ss = FindSimpleSound(sound_hash)) {
    ResolvedWaveRef ref;
    if (ResolveContainerRelPath(ss->container_hash, ref.awc_rel_path)) {
      ref.stream_id29 = ss->file_hash & 0x1FFFFFFFu;
      ref.gain = MillibelsToLinear(accum_vol_mb + int32_t(ss->header_volume_mb));
      ref.pitch_cents = static_cast<int16_t>(
          std::clamp<int32_t>(accum_pitch_c + int32_t(ss->header_pitch_cents), -2400, 2400));
      ref.pitch_var_cents = std::max(accum_pitch_var, ss->header_pitch_var_cents);
      out.push_back(std::move(ref));
    }
    return;
  }
  auto it = graph_nodes_.find(sound_hash);
  if (it == graph_nodes_.end()) return;
  const int32_t next_vol = accum_vol_mb + int32_t(it->second.header_volume_mb);
  const int32_t next_pitch = accum_pitch_c + int32_t(it->second.header_pitch_cents);
  const uint16_t next_pvar = std::max(accum_pitch_var, it->second.header_pitch_var_cents);
  for (uint32_t child : it->second.children) {
    if (out.size() >= max_waves) break;
    ResolveSoundWaves(child, out, max_waves, depth + 1, next_vol, next_pitch, next_pvar);
  }
}

bool RelMetadataStore::ResolveCarAudio(std::string_view gtav_car_name,
                                       ResolvedCarAudio& out) const {
  const uint32_t car_hash = JoaatLower(gtav_car_name);
  const Dat151CarAudioSettings* car = FindCarSettings(car_hash);
  if (!car || car->granular_engine_hash == 0) return false;

  const Dat151GranularEngineAudioSettings* ge = FindGranularEngine(car->granular_engine_hash);
  if (!ge || ge->engine_accel_hash == 0) return false;

  const Dat54GranularSound* gs = FindGranularSound(ge->engine_accel_hash);
  if (!gs) return false;

  out = ResolvedCarAudio{};
  out.openness = car->openness;
  out.interior_openness = car->interior_view_openness;
  out.max_rolloff_player = (car->max_rolloff_player > 0.05f) ? car->max_rolloff_player : 1.0f;
  out.max_rolloff_npc = (car->max_rolloff_npc > 0.05f) ? car->max_rolloff_npc : 1.0f;
  out.engine_max_cone_db = float(ge->engine_max_cone_atten_mb) * 0.01f;
  out.exhaust_max_cone_db = float(ge->exhaust_max_cone_atten_mb) * 0.01f;
  out.engine_synth_def = ge->engine_synth_def;
  out.engine_synth_preset = ge->engine_synth_preset;
  out.exhaust_synth_def = ge->exhaust_synth_def;
  out.exhaust_synth_preset = ge->exhaust_synth_preset;

  // Resolve primary player .awc container path from Channel 0 (or first non-zero channel).
  for (const auto& ch : gs->channels) {
    if (ch.container_hash != 0 && ResolveContainerRelPath(ch.container_hash, out.player_awc_rel_path)) {
      break;
    }
  }
  if (out.player_awc_rel_path.empty()) return false;

  // Resolve optional NPC .awc container path for Tier 2 multi-car AI traffic.
  if (ge->npc_engine_accel_hash != 0) {
    if (const Dat54GranularSound* ngs = FindGranularSound(ge->npc_engine_accel_hash)) {
      for (const auto& ch : ngs->channels) {
        if (ch.container_hash != 0 && ResolveContainerRelPath(ch.container_hash, out.npc_awc_rel_path)) {
          break;
        }
      }
    }
  }

  // Populate GranularVoiceTuning directly from Rockstar's Dat54 + Dat151 records!
  GranularVoiceTuning& t = out.tuning;
  if (!gs->clocks.empty() && gs->clocks[0].first > 1.0f && gs->clocks[0].second > gs->clocks[0].first) {
    t.clock0_min_hz = gs->clocks[0].first;
    t.clock0_max_hz = gs->clocks[0].second;
  }
  if (gs->clocks.size() >= 2 && gs->clocks[1].first > 1.0f) {
    t.clock1_hz = gs->clocks[1].first;
  }

  // Per-channel gains from Dat54GranularSound::ChannelVolume0..5 + PreSubmix balances.
  // Normalize accel/decel peak gain to <= 1.0 so cars with +400/+500 mB Dat54 trims
  // preserve exact relative balance without overdriving the granular bus into clipping!
  float max_rev_gain = 1.0f;
  for (size_t i = 0; i < kNumGranularChannels; ++i) {
    int32_t mb = int32_t(gs->channels[i].channel_volume_mb);
    if (i == kChEngineAccel || i == kChExhaustAccel) mb += ge->accel_vol_pre_mb;
    else if (i == kChEngineDecel || i == kChExhaustDecel) mb += ge->decel_vol_pre_mb;
    else mb += ge->idle_vol_pre_mb;
    t.channel_gain[i] = (mb <= -9000) ? 0.0f : std::clamp(MillibelsToLinear(mb), 0.15f, 2.2f);
    if (i < kChEngineIdle) max_rev_gain = std::max(max_rev_gain, t.channel_gain[i]);
  }
  if (max_rev_gain > 1.0f) {
    const float inv = 1.0f / max_rev_gain;
    for (float& g : t.channel_gain) g *= inv;
  }

  // Relative Engine vs Exhaust post-submix balance, calibrated cleanly for dual-emitter 5.1 summing
  // so WOT redline stays well below -4 dBFS with zero clipping distortion.
  const float eng_post = MillibelsToLinear(ge->engine_vol_pre_mb + ge->engine_vol_post_mb);
  const float exh_post = MillibelsToLinear(ge->exhaust_vol_pre_mb + ge->exhaust_vol_post_mb);
  const float norm = std::max(0.25f, 0.5f * (eng_post + exh_post));
  t.engine_bus_gain = std::clamp(0.54f * (eng_post / norm), 0.28f, 0.78f);
  t.exhaust_bus_gain = std::clamp(0.54f * (exh_post / norm), 0.28f, 0.78f);

  // Master volume trim from Dat151 (clamped gently so all cars blend with GTA IV radio/SFX).
  out.master_volume_db = std::clamp(float(ge->master_volume_mb) * 0.01f, -6.0f, 3.0f);

  // Gear-change wobble & clutch attenuation from Dat151.
  if (ge->wobble_length > 0) {
    // Rockstar stores wobble_length in ~10ms/frame units (typical 25-60 -> 150-300 ms).
    t.wobble_length_sec = std::clamp(float(ge->wobble_length) * 0.005f, 0.12f, 0.35f);
  }
  if (ge->wobble_speed > 0.01f) {
    t.wobble_speed_hz = std::clamp(ge->wobble_speed * 35.0f, 5.0f, 14.0f);
  }
  if (ge->wobble_pitch > 0.001f) {
    t.wobble_pitch_cents = std::clamp(ge->wobble_pitch * 180.0f, 8.0f, 38.0f);
  }
  const int32_t avg_clutch_mb = (ge->engine_clutch_atten_mb + ge->exhaust_clutch_atten_mb) / 2;
  if (avg_clutch_mb < 0) {
    t.clutch_dip_gain = std::clamp(MillibelsToLinear(avg_clutch_mb), 0.45f, 0.90f);
  }

  // Exact Rev-Limiter grain gating from Dat151!
  if (ge->rev_limiter_grains_to_play > 0 && ge->rev_limiter_grains_to_play <= 16) {
    t.rev_limiter_grains_to_play = ge->rev_limiter_grains_to_play;
  }
  if (ge->rev_limiter_grains_to_skip > 0 && ge->rev_limiter_grains_to_skip <= 12) {
    t.rev_limiter_grains_to_skip = ge->rev_limiter_grains_to_skip;
  }
  if (std::isfinite(ge->rev_limiter_volume_cut) && ge->rev_limiter_volume_cut > 0.0f) {
    t.rev_limiter_volume_cut = std::clamp(ge->rev_limiter_volume_cut, 0.12f, 0.45f);
  }

  // Flag bit 0x10 enables rev-limiter pops & exhaust overrun backfire on performance cars.
  out.has_overrun_pops = ((ge->flags & 0x10u) != 0u) || (ge->rev_limiter_pop_hash != 0u);

  // Resolve Tier 2 resident/vehicles.awc wave stream IDs for doors, suspension, jump land,
  // handbrake, indicator clicks, rev-limiter pops, and turbo dump valve!
  auto collect_resident_ids = [&](uint32_t hash, std::vector<uint32_t>& dst,
                                  int16_t* out_pitch_c = nullptr, uint16_t* out_pitch_var = nullptr) {
    if (hash == 0) return;
    std::vector<ResolvedWaveRef> refs;
    ResolveSoundWaves(hash, refs, 10);
    for (const auto& r : refs) {
      if (r.awc_rel_path == "banks/resident/vehicles.awc" && r.stream_id29 != 0) {
        if (dst.empty()) {
          if (out_pitch_c) *out_pitch_c = r.pitch_cents;
          if (out_pitch_var) *out_pitch_var = r.pitch_var_cents;
        }
        if (std::find(dst.begin(), dst.end(), r.stream_id29) == dst.end()) {
          dst.push_back(r.stream_id29);
        }
      }
    }
  };

  out.tier2_sfx.brake_squeek_factor = std::clamp(car->brake_squeek_factor, 0.0f, 2.0f);
  collect_resident_ids(car->door_open_hash, out.tier2_sfx.door_open);
  collect_resident_ids(car->door_close_hash, out.tier2_sfx.door_close);
  collect_resident_ids(car->boot_open_hash, out.tier2_sfx.boot_open);
  collect_resident_ids(car->boot_close_hash, out.tier2_sfx.boot_close);
  collect_resident_ids(car->suspension_up_hash, out.tier2_sfx.susp_up);
  collect_resident_ids(car->suspension_down_hash, out.tier2_sfx.susp_down);
  collect_resident_ids(car->jump_land_hash, out.tier2_sfx.jump_land);
  collect_resident_ids(car->handbrake_hash, out.tier2_sfx.handbrake);
  collect_resident_ids(car->indicator_on_hash, out.tier2_sfx.indicator_on);
  collect_resident_ids(car->indicator_off_hash, out.tier2_sfx.indicator_off);
  collect_resident_ids(ge->rev_limiter_pop_hash, out.tier2_sfx.rev_limiter_pop,
                       &out.tier2_sfx.pop_pitch_cents, &out.tier2_sfx.pop_pitch_var_cents);
  auto collect_resident_entries = [&](uint32_t hash, std::vector<uint32_t>& dst_ids,
                                      std::vector<ResidentWaveEntry>* dst_entries) {
    if (hash == 0) return;
    std::vector<ResolvedWaveRef> refs;
    ResolveSoundWaves(hash, refs, 10);
    for (const auto& r : refs) {
      if (r.awc_rel_path == "banks/resident/vehicles.awc" && r.stream_id29 != 0) {
        if (std::find(dst_ids.begin(), dst_ids.end(), r.stream_id29) == dst_ids.end()) {
          dst_ids.push_back(r.stream_id29);
          if (dst_entries) {
            dst_entries->push_back(ResidentWaveEntry{
                r.stream_id29, r.gain, r.pitch_cents, r.pitch_var_cents});
          }
        }
      }
    }
  };
  if (const Dat151VehicleEngineAudioSettings* ve = FindVehicleEngine(car->engine_hash)) {
    if (out.tier2_sfx.rev_limiter_pop.empty()) {
      collect_resident_ids(ve->exhaust_pops_hash, out.tier2_sfx.rev_limiter_pop,
                           &out.tier2_sfx.pop_pitch_cents, &out.tier2_sfx.pop_pitch_var_cents);
    }
    collect_resident_entries(ve->dump_valve_hash, out.tier2_sfx.dump_valve,
                             &out.tier2_sfx.dump_valve_tracks);
  }
  if (out.tier2_sfx.dump_valve.empty()) {
    collect_resident_entries(JoaatLower("dump_valve"), out.tier2_sfx.dump_valve,
                             &out.tier2_sfx.dump_valve_tracks);
  }
  // Fallback to Rockstar's standard 10-wave GTA V exhaust pop bank (0x68A35E88, +400 +/- 200 cents)
  // so no performance car ever falls back to synthetic procedural bottle pops!
  if (out.tier2_sfx.rev_limiter_pop.empty()) {
    collect_resident_ids(0x68A35E88u, out.tier2_sfx.rev_limiter_pop,
                         &out.tier2_sfx.pop_pitch_cents, &out.tier2_sfx.pop_pitch_var_cents);
  }

  // Default GTA V indicator relay click from resident/vehicles.awc when car has NULL_SOUND.
  if (out.tier2_sfx.indicator_on.empty()) out.tier2_sfx.indicator_on.push_back(316537440u);
  if (out.tier2_sfx.indicator_off.empty()) out.tier2_sfx.indicator_off.push_back(316537440u);

  return true;
}

const Dat151CarAudioSettings* RelMetadataStore::FindCarSettings(uint32_t hash) const {
  auto it = cars_.find(hash);
  return it == cars_.end() ? nullptr : &it->second;
}
const Dat151GranularEngineAudioSettings* RelMetadataStore::FindGranularEngine(uint32_t hash) const {
  auto it = granular_engines_.find(hash);
  return it == granular_engines_.end() ? nullptr : &it->second;
}
const Dat151VehicleEngineAudioSettings* RelMetadataStore::FindVehicleEngine(uint32_t hash) const {
  auto it = vehicle_engines_.find(hash);
  return it == vehicle_engines_.end() ? nullptr : &it->second;
}
const Dat54GranularSound* RelMetadataStore::FindGranularSound(uint32_t hash) const {
  auto it = granular_sounds_.find(hash);
  return it == granular_sounds_.end() ? nullptr : &it->second;
}
const Dat54SimpleSound* RelMetadataStore::FindSimpleSound(uint32_t hash) const {
  auto it = simple_sounds_.find(hash);
  return it == simple_sounds_.end() ? nullptr : &it->second;
}
const Dat16Curve* RelMetadataStore::FindCurve(uint32_t hash) const {
  auto it = curves_.find(hash);
  return it == curves_.end() ? nullptr : &it->second;
}
const Dat10Synth* RelMetadataStore::FindDat10Synth(uint32_t hash) const {
  auto it = dat10_synths_.find(hash);
  return it == dat10_synths_.end() ? nullptr : &it->second;
}
const Dat10SynthPreset* RelMetadataStore::FindDat10Preset(uint32_t hash) const {
  auto it = dat10_presets_.find(hash);
  return it == dat10_presets_.end() ? nullptr : &it->second;
}

}  // namespace gtav_audio
