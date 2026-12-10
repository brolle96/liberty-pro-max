// Clean-room GTA V .awc (Audio Wave Container) loader implementation.
#include "awc_loader.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>

namespace gtav_audio {

namespace {

constexpr uint8_t kChunkData = 0x55;
constexpr uint8_t kChunkGranularGrains = 0x5A;
constexpr uint8_t kChunkGranularLoops = 0xD9;
constexpr uint8_t kChunkFormat = 0xFA;

constexpr int kImaIndexTable[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8,
};

constexpr int kImaStepTable[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,
    19,    21,    23,    25,    28,    31,    34,    37,    41,    45,
    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,
    337,   371,   408,   449,   494,   544,   598,   658,   724,   796,
    876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
    5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};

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
inline uint64_t Rd64(const uint8_t* p) {
  uint64_t v;
  std::memcpy(&v, p, 8);
  return v;
}
inline float RdF32(const uint8_t* p) {
  float v;
  std::memcpy(&v, p, 4);
  return v;
}

}  // namespace

uint32_t JoaatLower(std::string_view text) {
  uint32_t h = 0;
  for (unsigned char ch : text) {
    h += static_cast<uint8_t>(std::tolower(ch));
    h += (h << 10);
    h ^= (h >> 6);
  }
  h += (h << 3);
  h ^= (h >> 11);
  h += (h << 15);
  return h;
}

uint32_t AwcStreamData::FindNearestGrainByHz(float target_hz) const {
  if (grains_by_hz.empty()) return 0;
  auto it = std::lower_bound(grains_by_hz.begin(), grains_by_hz.end(), target_hz,
                             [this](uint32_t idx, float hz) {
                               return grains[idx].pitch_hz < hz;
                             });
  if (it == grains_by_hz.begin()) return *it;
  if (it == grains_by_hz.end()) return grains_by_hz.back();
  const uint32_t hi = *it;
  const uint32_t lo = *(it - 1);
  return (std::fabs(grains[hi].pitch_hz - target_hz) <
          std::fabs(target_hz - grains[lo].pitch_hz))
             ? hi
             : lo;
}

const AwcStreamData* AwcBank::FindStream(uint32_t id29) const {
  auto it = id_to_index.find(id29 & 0x1FFFFFFFu);
  return it == id_to_index.end() ? nullptr : &streams[it->second];
}

const AwcStreamData* AwcBank::FindStreamByName(std::string_view stream_name) const {
  return FindStream(JoaatLower29(stream_name));
}

void DecodeImaAdpcm(const uint8_t* src, size_t src_bytes, uint32_t expected_samples,
                    float gain, std::vector<float>& out) {
  out.clear();
  if (!src || src_bytes < 4 || expected_samples == 0) return;

  constexpr size_t kBlockSize = 2048;
  const float scale = gain / 32768.0f;
  out.reserve(expected_samples);

  size_t off = 0;
  while (off + 4 <= src_bytes && out.size() < expected_samples) {
    const size_t block_len = std::min(kBlockSize, src_bytes - off);
    const uint8_t* blk = src + off;
    off += block_len;

    // GTA V / CodeWalker IMA ADPCM block header (AwcFile.cs:3011-3012):
    // byte 0 = step index (0..88), byte 1 = reserved, bytes 2..3 = int16 initial predictor.
    int step_index = std::clamp<int>(blk[0], 0, 88);
    int predictor = static_cast<int>(RdS16(blk + 2));

    auto decode_nibble = [&](int nibble) {
      const int step = kImaStepTable[step_index];
      int diff = ((((nibble & 7) << 1) + 1) * step) >> 3;
      if (nibble & 8) diff = -diff;
      predictor = std::clamp(predictor + diff, -32768, 32767);
      step_index = std::clamp(step_index + kImaIndexTable[nibble & 0x0F], 0, 88);
      out.push_back(float(predictor) * scale);
    };

    for (size_t i = 4; i < block_len && out.size() < expected_samples; ++i) {
      const uint8_t byte = blk[i];
      decode_nibble(byte & 0x0F);
      if (out.size() < expected_samples) {
        decode_nibble((byte >> 4) & 0x0F);
      }
    }
  }
}

bool LoadAwcFromMemory(const uint8_t* data, size_t size, AwcBank& out,
                       const std::string& bank_name) {
  out = AwcBank{};
  out.name = bank_name;

  if (!data || size < 16) return false;
  const uint32_t magic = Rd32(data + 0);
  if (magic != kAwcMagicLE) return false;  // unencrypted PC LE 'ADAT' required

  out.version = Rd16(data + 4);
  out.flags = Rd16(data + 6);
  const int32_t stream_count = RdS32(data + 8);
  if (stream_count <= 0 || stream_count > 4096) return false;

  const bool has_chunk_indices = (out.flags & 1u) != 0;
  size_t pos = 16 + (has_chunk_indices ? size_t(stream_count) * 2 : 0);
  if (pos + size_t(stream_count) * 4 > size) return false;

  struct RawStream {
    uint32_t id = 0;
    uint32_t chunk_count = 0;
  };
  std::vector<RawStream> raw_streams(static_cast<size_t>(stream_count));
  for (int32_t i = 0; i < stream_count; ++i) {
    const uint32_t rv = Rd32(data + pos);
    pos += 4;
    raw_streams[size_t(i)].id = rv & 0x1FFFFFFFu;
    raw_streams[size_t(i)].chunk_count = rv >> 29;
  }

  out.streams.resize(static_cast<size_t>(stream_count));
  for (int32_t i = 0; i < stream_count; ++i) {
    AwcStreamData& st = out.streams[size_t(i)];
    st.id = raw_streams[size_t(i)].id;
    out.id_to_index[st.id] = size_t(i);

    const uint32_t ccnt = raw_streams[size_t(i)].chunk_count;
    if (pos + size_t(ccnt) * 8 > size) return false;

    size_t data_off = 0, data_sz = 0;
    size_t grains_off = 0, grains_sz = 0;
    size_t loops_off = 0, loops_sz = 0;
    bool has_format = false;

    for (uint32_t c = 0; c < ccnt; ++c) {
      const uint64_t rv = Rd64(data + pos);
      pos += 8;
      const uint8_t ctype = static_cast<uint8_t>(rv >> 56);
      const size_t csz = static_cast<size_t>((rv >> 28) & 0x0FFFFFFFull);
      const size_t coff = static_cast<size_t>(rv & 0x0FFFFFFFull);
      if (coff > size || csz > size - coff) continue;

      if (ctype == kChunkFormat && csz >= 20) {
        st.sample_count = Rd32(data + coff + 0);
        st.loop_point = RdS32(data + coff + 4);
        st.sample_rate = Rd16(data + coff + 8);
        st.headroom_mb = RdS16(data + coff + 10);
        // RAVE stores headroom in millibels (0.01 dB); streams are peak-normalized to -2 dBFS.
        // Restoring original loudness multiplies by 10^(-headroom_mb / 2000).
        st.headroom_gain = std::pow(10.0f, -float(st.headroom_mb) / 2000.0f);
        st.codec = static_cast<AwcCodec>(data[coff + 19]);
        has_format = true;
      } else if (ctype == kChunkData) {
        data_off = coff;
        data_sz = csz;
      } else if (ctype == kChunkGranularGrains) {
        grains_off = coff;
        grains_sz = csz;
      } else if (ctype == kChunkGranularLoops) {
        loops_off = coff;
        loops_sz = csz;
      }
    }

    // Decode audio payload (PCM16 or IMA ADPCM).
    if (has_format && data_sz > 0 && st.sample_count > 0) {
      if (st.codec == AwcCodec::Pcm16) {
        const size_t avail = std::min<size_t>(st.sample_count, data_sz / 2);
        st.pcm.resize(avail);
        const float scale = st.headroom_gain / 32768.0f;
        const uint8_t* p = data + data_off;
        for (size_t s = 0; s < avail; ++s) {
          st.pcm[s] = float(RdS16(p + s * 2)) * scale;
        }
      } else if (st.codec == AwcCodec::ImaAdpcm) {
        DecodeImaAdpcm(data + data_off, data_sz, st.sample_count, st.headroom_gain, st.pcm);
      }
    }

    // Parse AwcGranularGrainsChunk (0x5A): N * 12 bytes + trailing 4-byte rate ratio float.
    // Note: in GTA V .awc files, entry N-1 is the end-of-last-grain sentinel marker,
    // so N markers define (N - 1) complete firing-cycle grains [offset[i], offset[i+1]).
    if (grains_sz >= 16 && !st.pcm.empty()) {
      const size_t raw_n = (grains_sz - 4) / 12;
      const uint32_t pcm_len = static_cast<uint32_t>(st.pcm.size());
      st.grains_rate_ratio = RdF32(data + grains_off + raw_n * 12);

      // Only discard the final 0x5A entry if it is a true end-of-stream sentinel (<= 64 samples left);
      // 3 player + 21 NPC streams include the final entry as a full valid grain referenced by 0xD9 loops!
      size_t complete_n = raw_n;
      if (raw_n >= 2) {
        const uint32_t last_off = std::min(Rd32(data + grains_off + (raw_n - 1) * 12), pcm_len);
        if (pcm_len <= last_off + 64u) complete_n = raw_n - 1;
      }
      st.grains.reserve(complete_n);
      st.grains_by_hz.reserve(complete_n);

      float min_hz = std::numeric_limits<float>::max();
      float max_hz = 0.0f;

      for (size_t g = 0; g < complete_n; ++g) {
        const uint8_t* gp = data + grains_off + g * 12;
        GranularGrain gr;
        gr.sample_start = std::min(Rd32(gp + 0), pcm_len);
        gr.sample_end = (g + 1 < raw_n)
                            ? std::min(Rd32(data + grains_off + (g + 1) * 12), pcm_len)
                            : pcm_len;
        if (gr.sample_end <= gr.sample_start + 64u) continue;

        gr.pitch_hz = RdF32(gp + 4);
        gr.peak_low = Rd16(gp + 8);
        gr.peak_high = Rd16(gp + 10);
        if (!std::isfinite(gr.pitch_hz) || gr.pitch_hz <= 0.5f) {
          gr.pitch_hz = (st.sample_rate > 0)
                            ? (float(st.sample_rate) / float(gr.sample_end - gr.sample_start))
                            : 15.0f;
        }

        const uint32_t idx = static_cast<uint32_t>(st.grains.size());
        st.grains.push_back(gr);
        st.grains_by_hz.push_back(idx);
        min_hz = std::min(min_hz, gr.pitch_hz);
        max_hz = std::max(max_hz, gr.pitch_hz);
      }

      st.min_grain_hz = st.grains.empty() ? 0.0f : min_hz;
      st.max_grain_hz = max_hz;

      // Sort lookup indices ascending by pitch_hz so decel (descending) and accel both binary-search cleanly.
      std::sort(st.grains_by_hz.begin(), st.grains_by_hz.end(),
                [&st](uint32_t a, uint32_t b) { return st.grains[a].pitch_hz < st.grains[b].pitch_hz; });
    }

    // Parse AwcGranularLoopsChunk (0xD9).
    if (loops_sz >= 4 && !st.grains.empty()) {
      const uint32_t lcnt = Rd32(data + loops_off);
      size_t lp = loops_off + 4;
      const size_t lend = loops_off + loops_sz;
      st.loops.reserve(std::min<uint32_t>(lcnt, 256u));

      for (uint32_t l = 0; l < lcnt && lp + 12 <= lend; ++l) {
        GranularLoop gl;
        gl.style = Rd32(data + lp + 0);
        const uint32_t gcnt = Rd32(data + lp + 4);
        gl.identifier = Rd32(data + lp + 8);
        lp += 12;
        if (gcnt > 4096u || lp + size_t(gcnt) * 4 > lend) break;

        gl.grain_indices.reserve(gcnt);
        float lo = std::numeric_limits<float>::max();
        float hi = 0.0f;
        double sum = 0.0;
        for (uint32_t k = 0; k < gcnt; ++k) {
          const uint32_t gi = Rd32(data + lp);
          lp += 4;
          if (gi < st.grains.size()) {
            gl.grain_indices.push_back(gi);
            const float hz = st.grains[gi].pitch_hz;
            lo = std::min(lo, hz);
            hi = std::max(hi, hz);
            sum += hz;
          }
        }
        if (!gl.grain_indices.empty()) {
          gl.min_hz = lo;
          gl.max_hz = hi;
          gl.avg_hz = float(sum / double(gl.grain_indices.size()));
          st.loops.push_back(std::move(gl));
        }
      }
    }
  }
  return true;
}

bool LoadAwcFromFile(const std::filesystem::path& path, AwcBank& out) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) return false;
  const std::streamsize sz = f.tellg();
  if (sz < 16) return false;
  std::vector<uint8_t> buf(static_cast<size_t>(sz));
  f.seekg(0, std::ios::beg);
  if (!f.read(reinterpret_cast<char*>(buf.data()), sz)) return false;
  return LoadAwcFromMemory(buf.data(), buf.size(), out, path.stem().string());
}

}  // namespace gtav_audio
