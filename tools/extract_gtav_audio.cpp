// Clean-room macOS GTA V Legacy audio asset extractor for Liberty Pro Max.
//
// Contains ZERO Rockstar keys or assets. Reads PC_AES_KEY locally from the
// user's own GTA5.exe (matched by SHA-1 hash), unlocks the user-supplied
// CodeWalker magic.dat, decrypts retail RPF7 NG archives, strips RSXXTEA from
// extracted .awc containers, and writes plaintext .awc + .dat*.rel files into:
//   ~/Library/Application Support/gtaiv/drive_c/mods/gtav_audio/
//
// Build on macOS:
//   clang++ -std=c++20 -O3 -Wall -Wextra tools/extract_gtav_audio.cpp -lz -o extract_gtav_audio
//
// Usage:
//   ./extract_gtav_audio --gtav-dir ~/Games/GTAV-Audio --magic ~/Games/tools/magic.dat \
//                        --out "$HOME/Library/Application Support/gtaiv/drive_c/mods/gtav_audio"

#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonDigest.h>
#include <zlib.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

// Public SHA-1 hash of GTA V Legacy PC_AES_KEY (no key material stored here).
constexpr uint8_t kPcAesKeySha1[20] = {
    0xA0, 0x79, 0x61, 0x28, 0xA7, 0x75, 0x72, 0x0A, 0xC2, 0x04,
    0xD9, 0x81, 0x9F, 0x68, 0xC1, 0x72, 0xE3, 0x95, 0x2C, 0x6D,
};

inline uint16_t Rd16(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return v;
}
inline uint32_t Rd32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return v;
}
inline uint64_t Rd64(const uint8_t* p) {
  uint64_t v;
  std::memcpy(&v, p, 8);
  return v;
}
inline void Wr16(uint8_t* p, uint16_t v) { std::memcpy(p, &v, 2); }
inline void Wr32(uint8_t* p, uint32_t v) { std::memcpy(p, &v, 4); }

std::string ToLower(std::string s) {
  for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return s;
}

bool ReadFileBytes(const fs::path& path, std::vector<uint8_t>& out) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) return false;
  const std::streamsize sz = f.tellg();
  if (sz < 0) return false;
  out.resize(static_cast<size_t>(sz));
  f.seekg(0, std::ios::beg);
  return sz == 0 || static_cast<bool>(f.read(reinterpret_cast<char*>(out.data()), sz));
}

bool WriteFileBytes(const fs::path& path, const uint8_t* data, size_t size) {
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  return size == 0 || static_cast<bool>(f.write(reinterpret_cast<const char*>(data), std::streamsize(size)));
}

uint32_t JenkHashBytes(const uint8_t* data, size_t len) {
  uint32_t h = 0;
  for (size_t i = 0; i < len; ++i) {
    h += data[i];
    h += (h << 10);
    h ^= (h >> 6);
  }
  h += (h << 3);
  h ^= (h >> 11);
  h += (h << 15);
  return h;
}

// Exact .NET System.Random(int32_t seed) Knuth subtractive generator.
struct DotNetRandom {
  static constexpr int32_t kMBig = 2147483647;
  static constexpr int32_t kMSeed = 161803398;
  int32_t inext = 0;
  int32_t inextp = 21;
  int32_t seed_array[56] = {};

  explicit DotNetRandom(int32_t seed) {
    const int32_t subtraction = (seed == INT32_MIN) ? INT32_MAX : (seed < 0 ? -seed : seed);
    int32_t mj = static_cast<int32_t>(static_cast<uint32_t>(kMSeed) - static_cast<uint32_t>(subtraction));
    seed_array[55] = mj;
    int32_t mk = 1;
    for (int32_t i = 1; i < 55; ++i) {
      const int32_t ii = (21 * i) % 55;
      seed_array[ii] = mk;
      mk = static_cast<int32_t>(static_cast<uint32_t>(mj) - static_cast<uint32_t>(mk));
      if (mk < 0) mk += kMBig;
      mj = seed_array[ii];
    }
    for (int32_t k = 1; k < 5; ++k) {
      for (int32_t i = 1; i < 56; ++i) {
        int32_t v = static_cast<int32_t>(
            static_cast<uint32_t>(seed_array[i]) - static_cast<uint32_t>(seed_array[1 + (i + 30) % 55]));
        if (v < 0) v += kMBig;
        seed_array[i] = v;
      }
    }
    inext = 0;
    inextp = 21;
  }

  int32_t InternalSample() {
    if (++inext >= 56) inext = 1;
    if (++inextp >= 56) inextp = 1;
    int32_t ret = seed_array[inext] - seed_array[inextp];
    if (ret == kMBig) --ret;
    if (ret < 0) ret += kMBig;
    seed_array[inext] = ret;
    return ret;
  }

  void NextBytes(std::vector<uint8_t>& buf) {
    for (uint8_t& b : buf) b = static_cast<uint8_t>(InternalSample() & 0xFF);
  }
};

struct KeyMaterial {
  std::array<uint8_t, 32> aes_key{};
  std::array<std::array<uint32_t, 68>, 101> ng_keys{};          // 101 * 272 bytes
  std::array<std::array<std::array<uint32_t, 256>, 16>, 17> ng_tables{};  // 17 * 16 * 256 u32
  std::array<uint8_t, 256> hash_lut{};
  std::array<uint32_t, 4> awc_key{};
};

bool DecryptAes256EcbInPlace(uint8_t* data, size_t len, const std::array<uint8_t, 32>& key) {
  const size_t aligned = len - (len % 16);
  if (aligned == 0) return true;
  size_t out_moved = 0;
  const CCCryptorStatus st = CCCrypt(
      kCCDecrypt, kCCAlgorithmAES, kCCOptionECBMode,
      key.data(), key.size(), nullptr,
      data, aligned, data, aligned, &out_moved);
  return st == kCCSuccess && out_moved == aligned;
}

bool InflateRawDeflate(const uint8_t* src, size_t src_len, std::vector<uint8_t>& dst, size_t hint = 0) {
  z_stream zs{};
  if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) return false;
  zs.next_in = const_cast<Bytef*>(src);
  zs.avail_in = static_cast<uInt>(src_len);

  dst.clear();
  dst.reserve(hint > 0 ? hint : src_len * 2);
  uint8_t chunk[65536];
  int ret = Z_OK;
  while (ret == Z_OK) {
    zs.next_out = chunk;
    zs.avail_out = sizeof(chunk);
    ret = inflate(&zs, Z_NO_FLUSH);
    const size_t produced = sizeof(chunk) - zs.avail_out;
    if (produced > 0) dst.insert(dst.end(), chunk, chunk + produced);
    if (ret == Z_STREAM_END) break;
    if (ret == Z_BUF_ERROR && produced == 0) break;
  }
  inflateEnd(&zs);
  return ret == Z_STREAM_END || (ret == Z_BUF_ERROR && !dst.empty());
}

bool ScanForAesKey(const std::vector<uint8_t>& exe, std::array<uint8_t, 32>& out_key) {
  auto scan_range = [&](size_t start, size_t end, size_t stride) -> bool {
    if (start >= exe.size()) return false;
    end = std::min(end, exe.size());
    if (end < start + 32) return false;
    uint8_t digest[CC_SHA1_DIGEST_LENGTH];
    for (size_t off = start; off + 32 <= end; off += stride) {
      CC_SHA1(exe.data() + off, 32, digest);
      if (std::memcmp(digest, kPcAesKeySha1, 20) == 0) {
        std::memcpy(out_key.data(), exe.data() + off, 32);
        std::printf("Found PC_AES_KEY in GTA5.exe at file offset 0x%08zX\n", off);
        return true;
      }
    }
    return false;
  };

  // Fast path: scan .data and .rdata PE sections first.
  if (exe.size() > 0x200 && exe[0] == 'M' && exe[1] == 'Z') {
    const uint32_t pe_off = Rd32(exe.data() + 0x3C);
    if (pe_off + 24 < exe.size() && std::memcmp(exe.data() + pe_off, "PE\0\0", 4) == 0) {
      const uint16_t nsec = Rd16(exe.data() + pe_off + 6);
      const uint16_t opt_sz = Rd16(exe.data() + pe_off + 20);
      const size_t sec_off = size_t(pe_off) + 24 + opt_sz;
      for (uint16_t i = 0; i < nsec && sec_off + (i + 1) * 40 <= exe.size(); ++i) {
        const uint8_t* sh = exe.data() + sec_off + i * 40;
        const uint32_t rsz = Rd32(sh + 16);
        const uint32_t raw = Rd32(sh + 20);
        if (std::memcmp(sh, ".data\0", 6) == 0 || std::memcmp(sh, ".rdata\0", 7) == 0) {
          if (scan_range(raw, size_t(raw) + rsz, 4)) return true;
        }
      }
    }
  }
  // Fallback: full exe 8-byte aligned scan (matches CodeWalker HashSearch).
  return scan_range(0, exe.size(), 8);
}

bool LoadKeys(const fs::path& exe_path, const fs::path& magic_path, KeyMaterial& keys) {
  std::vector<uint8_t> exe;
  if (!ReadFileBytes(exe_path, exe)) {
    std::fprintf(stderr, "error: failed to read %s\n", exe_path.c_str());
    return false;
  }
  if (!ScanForAesKey(exe, keys.aes_key)) {
    std::fprintf(stderr, "error: PC_AES_KEY not found in %s\n", exe_path.c_str());
    return false;
  }

  std::vector<uint8_t> magic;
  if (!ReadFileBytes(magic_path, magic)) {
    std::fprintf(stderr, "error: failed to read %s\n", magic_path.c_str());
    return false;
  }

  const int32_t seed = static_cast<int32_t>(JenkHashBytes(keys.aes_key.data(), keys.aes_key.size()));
  DotNetRandom rnd(seed);
  std::vector<uint8_t> rb1(magic.size()), rb2(magic.size()), rb3(magic.size()), rb4(magic.size());
  rnd.NextBytes(rb1);
  rnd.NextBytes(rb2);
  rnd.NextBytes(rb3);
  rnd.NextBytes(rb4);

  std::vector<uint8_t> db(magic.size());
  for (size_t i = 0; i < magic.size(); ++i) {
    db[i] = static_cast<uint8_t>((int(magic[i]) - int(rb1[i]) - int(rb2[i]) - int(rb3[i]) - int(rb4[i])) & 0xFF);
  }

  if (!DecryptAes256EcbInPlace(db.data(), db.size(), keys.aes_key)) {
    std::fprintf(stderr, "error: AES decrypt failed on magic.dat\n");
    return false;
  }

  std::vector<uint8_t> raw;
  constexpr size_t kExpectedSize = 27472 + 278528 + 256 + 16;
  if (!InflateRawDeflate(db.data(), db.size(), raw, kExpectedSize) || raw.size() < kExpectedSize) {
    std::fprintf(stderr, "error: inflate failed on magic.dat (got %zu bytes, want %zu)\n",
                 raw.size(), kExpectedSize);
    return false;
  }

  size_t off = 0;
  for (size_t i = 0; i < 101; ++i) {
    for (size_t w = 0; w < 68; ++w) {
      keys.ng_keys[i][w] = Rd32(raw.data() + off);
      off += 4;
    }
  }
  for (size_t r = 0; r < 17; ++r) {
    for (size_t b = 0; b < 16; ++b) {
      for (size_t k = 0; k < 256; ++k) {
        keys.ng_tables[r][b][k] = Rd32(raw.data() + off);
        off += 4;
      }
    }
  }
  std::memcpy(keys.hash_lut.data(), raw.data() + off, 256);
  off += 256;
  for (size_t i = 0; i < 4; ++i) {
    keys.awc_key[i] = Rd32(raw.data() + off);
    off += 4;
  }

  std::printf("Unlocked NG keys (101), decrypt tables (17x16x256), hash LUT (256), and AWC key.\n");
  return true;
}

uint32_t Gta5Hash(const std::string& name, const std::array<uint8_t, 256>& lut) {
  uint32_t result = 0;
  for (unsigned char ch : name) {
    const uint32_t temp = 1025u * (uint32_t(lut[ch]) + result);
    result = (temp >> 6) ^ temp;
  }
  const uint32_t r9 = 9u * result;
  return 32769u * ((r9 >> 11) ^ r9);
}

inline void DecryptNgRoundA(uint8_t d[16], const uint32_t k[4],
                            const std::array<std::array<uint32_t, 256>, 16>& t) {
  const uint32_t x1 = t[0][d[0]] ^ t[1][d[1]] ^ t[2][d[2]] ^ t[3][d[3]] ^ k[0];
  const uint32_t x2 = t[4][d[4]] ^ t[5][d[5]] ^ t[6][d[6]] ^ t[7][d[7]] ^ k[1];
  const uint32_t x3 = t[8][d[8]] ^ t[9][d[9]] ^ t[10][d[10]] ^ t[11][d[11]] ^ k[2];
  const uint32_t x4 = t[12][d[12]] ^ t[13][d[13]] ^ t[14][d[14]] ^ t[15][d[15]] ^ k[3];
  Wr32(d + 0, x1);
  Wr32(d + 4, x2);
  Wr32(d + 8, x3);
  Wr32(d + 12, x4);
}

inline void DecryptNgRoundB(uint8_t d[16], const uint32_t k[4],
                            const std::array<std::array<uint32_t, 256>, 16>& t) {
  const uint32_t x1 = t[0][d[0]] ^ t[7][d[7]] ^ t[10][d[10]] ^ t[13][d[13]] ^ k[0];
  const uint32_t x2 = t[1][d[1]] ^ t[4][d[4]] ^ t[11][d[11]] ^ t[14][d[14]] ^ k[1];
  const uint32_t x3 = t[2][d[2]] ^ t[5][d[5]] ^ t[8][d[8]] ^ t[15][d[15]] ^ k[2];
  const uint32_t x4 = t[3][d[3]] ^ t[6][d[6]] ^ t[9][d[9]] ^ t[12][d[12]] ^ k[3];
  Wr32(d + 0, x1);
  Wr32(d + 4, x2);
  Wr32(d + 8, x3);
  Wr32(d + 12, x4);
}

void DecryptNgInPlace(uint8_t* data, size_t len, const std::string& name, uint32_t key_len,
                      const KeyMaterial& keys) {
  const uint32_t h = Gta5Hash(name, keys.hash_lut);
  const uint32_t key_idx = (h + key_len + 61u) % 101u;
  const auto& key = keys.ng_keys[key_idx];
  const size_t blocks = len / 16;
  for (size_t b = 0; b < blocks; ++b) {
    uint8_t* blk = data + b * 16;
    DecryptNgRoundA(blk, &key[0], keys.ng_tables[0]);
    DecryptNgRoundA(blk, &key[4], keys.ng_tables[1]);
    for (int r = 2; r <= 15; ++r) {
      DecryptNgRoundB(blk, &key[r * 4], keys.ng_tables[r]);
    }
    DecryptNgRoundA(blk, &key[64], keys.ng_tables[16]);
  }
}

void DecryptRsXxteaInPlace(uint8_t* data, size_t len, const std::array<uint32_t, 4>& key) {
  const size_t n = len / 4;
  if (n < 2) return;
  std::vector<uint32_t> blocks(n);
  std::memcpy(blocks.data(), data, n * 4);
  uint32_t b = blocks[0];
  uint32_t sum = 0x9E3779B9u * static_cast<uint32_t>(6 + 52 / n);
  do {
    const uint32_t e = (sum >> 2) & 3u;
    for (size_t p = n; p-- > 0;) {
      const uint32_t a = blocks[p > 0 ? p - 1 : n - 1];
      const uint32_t mx = (((a >> 5) ^ (b << 2)) + ((b >> 3) ^ (a << 4))) ^
                          ((sum ^ b) + (key[(p & 3u) ^ e] ^ a ^ 0x7B3A207Fu));
      b = (blocks[p] -= mx);
    }
    sum -= 0x9E3779B9u;
  } while (sum != 0u);
  std::memcpy(data, blocks.data(), n * 4);
}

// Strip whole-file or per-chunk RSXXTEA encryption from an .awc buffer in-place.
bool DecryptAwcInPlace(std::vector<uint8_t>& buf, const KeyMaterial& keys, bool& was_encrypted) {
  was_encrypted = false;
  if (buf.size() < 16) return false;
  uint32_t magic = Rd32(buf.data());
  if (magic != 0x54414441u && magic != 0x41444154u) {
    if ((buf.size() % 4) != 0) return false;
    DecryptRsXxteaInPlace(buf.data(), buf.size(), keys.awc_key);
    was_encrypted = true;
    magic = Rd32(buf.data());
  }
  if (magic != 0x54414441u) return false;  // expect PC LE 'ADAT'

  const uint16_t flags = Rd16(buf.data() + 6);
  const bool chunk_indices = (flags & 1u) != 0;
  const bool single_enc = (flags & 2u) != 0;
  const bool multi_chan = (flags & 4u) != 0;
  const bool multi_enc = (flags & 8u) != 0;

  if (!was_encrypted && (single_enc || multi_enc)) {
    const uint32_t stream_count = Rd32(buf.data() + 8);
    size_t pos = 16 + (chunk_indices ? size_t(stream_count) * 2 : 0);
    if (pos + size_t(stream_count) * 4 > buf.size()) return false;

    std::vector<uint32_t> chunk_counts(stream_count);
    for (uint32_t i = 0; i < stream_count; ++i) {
      const uint32_t raw = Rd32(buf.data() + pos);
      pos += 4;
      chunk_counts[i] = raw >> 29;
    }

    uint32_t multi_block_count = 0;
    uint32_t multi_block_size = 0;
    std::vector<std::pair<size_t, size_t>> data_chunks;

    for (uint32_t i = 0; i < stream_count; ++i) {
      for (uint32_t j = 0; j < chunk_counts[i]; ++j) {
        if (pos + 8 > buf.size()) return false;
        const uint64_t raw = Rd64(buf.data() + pos);
        pos += 8;
        const uint8_t type = static_cast<uint8_t>(raw >> 56);
        const size_t csize = static_cast<size_t>((raw >> 28) & 0x0FFFFFFFull);
        const size_t coff = static_cast<size_t>(raw & 0x0FFFFFFFull);
        if (coff + csize > buf.size()) continue;
        if (type == 0x55) {  // data chunk
          data_chunks.push_back({coff, csize});
        } else if (type == 0x48 && csize >= 12) {  // streamformat chunk
          multi_block_count = Rd32(buf.data() + coff + 0);
          multi_block_size = Rd32(buf.data() + coff + 4);
        }
      }
    }

    if (multi_chan && multi_enc && multi_block_size > 0) {
      for (auto [coff, csize] : data_chunks) {
        for (uint32_t b = 0; b < multi_block_count; ++b) {
          const size_t boff = size_t(b) * multi_block_size;
          if (boff >= csize) break;
          const size_t blen = std::min<size_t>(multi_block_size, csize - boff);
          DecryptRsXxteaInPlace(buf.data() + coff + boff, blen, keys.awc_key);
        }
      }
      Wr16(buf.data() + 6, static_cast<uint16_t>(flags & ~8u));
      was_encrypted = true;
    } else if (!multi_chan && single_enc) {
      for (auto [coff, csize] : data_chunks) {
        DecryptRsXxteaInPlace(buf.data() + coff, csize, keys.awc_key);
      }
      Wr16(buf.data() + 6, static_cast<uint16_t>(flags & ~2u));
      was_encrypted = true;
    }
  }
  return true;
}

struct RpfEntry {
  bool is_dir = false;
  bool is_resource = false;
  std::string name;
  std::string path;
  uint32_t entries_index = 0;
  uint32_t entries_count = 0;
  uint32_t file_size = 0;             // compressed on-disk size (0 = uncompressed)
  uint32_t file_offset = 0;           // in 512-byte sectors
  uint32_t file_uncompressed_size = 0;
  bool is_encrypted = false;
};

struct RpfArchive {
  fs::path file_path;
  std::string name;
  uint64_t start_pos = 0;
  uint64_t file_size = 0;
  uint32_t encryption = 0;
  std::vector<RpfEntry> entries;
};

bool OpenRpf(const fs::path& path, const KeyMaterial& keys, RpfArchive& arc) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) {
    std::fprintf(stderr, "error: cannot open %s\n", path.c_str());
    return false;
  }
  arc.file_path = path;
  arc.name = path.filename().string();
  arc.start_pos = 0;
  arc.file_size = static_cast<uint64_t>(f.tellg());
  f.seekg(0, std::ios::beg);

  uint8_t hdr[16];
  if (!f.read(reinterpret_cast<char*>(hdr), 16)) return false;
  const uint32_t magic = Rd32(hdr + 0);
  const uint32_t entry_count = Rd32(hdr + 4);
  const uint32_t names_len = Rd32(hdr + 8);
  arc.encryption = Rd32(hdr + 12);

  if (magic != 0x52504637u) {
    std::fprintf(stderr, "error: %s is not RPF7 (magic=0x%08X)\n", path.c_str(), magic);
    return false;
  }

  std::vector<uint8_t> entries_buf(size_t(entry_count) * 16);
  std::vector<uint8_t> names_buf(names_len);
  if (!f.read(reinterpret_cast<char*>(entries_buf.data()), std::streamsize(entries_buf.size())) ||
      !f.read(reinterpret_cast<char*>(names_buf.data()), std::streamsize(names_buf.size()))) {
    return false;
  }

  if (arc.encryption == 0x0FFFFFF9u) {
    DecryptAes256EcbInPlace(entries_buf.data(), entries_buf.size(), keys.aes_key);
    DecryptAes256EcbInPlace(names_buf.data(), names_buf.size(), keys.aes_key);
  } else if (arc.encryption != 0u && arc.encryption != 0x4E45504Fu) {
    DecryptNgInPlace(entries_buf.data(), entries_buf.size(), arc.name, uint32_t(arc.file_size), keys);
    DecryptNgInPlace(names_buf.data(), names_buf.size(), arc.name, uint32_t(arc.file_size), keys);
  }

  arc.entries.resize(entry_count);
  for (uint32_t i = 0; i < entry_count; ++i) {
    const uint8_t* p = entries_buf.data() + i * 16;
    const uint32_t y = Rd32(p + 0);
    const uint32_t x = Rd32(p + 4);
    RpfEntry& e = arc.entries[i];
    uint32_t name_off = 0;
    if (x == 0x7FFFFF00u) {
      e.is_dir = true;
      name_off = y;
      e.entries_index = Rd32(p + 8);
      e.entries_count = Rd32(p + 12);
    } else if ((x & 0x80000000u) == 0u) {
      const uint64_t b = Rd64(p);
      name_off = static_cast<uint32_t>(b & 0xFFFFu);
      e.file_size = static_cast<uint32_t>((b >> 16) & 0xFFFFFFu);
      e.file_offset = static_cast<uint32_t>((b >> 40) & 0xFFFFFFu);
      e.file_uncompressed_size = Rd32(p + 8);
      e.is_encrypted = (Rd32(p + 12) == 1u);
    } else {
      e.is_resource = true;
      name_off = Rd16(p);
    }
    if (name_off < names_buf.size()) {
      const char* s = reinterpret_cast<const char*>(names_buf.data() + name_off);
      const size_t max_len = std::min<size_t>(256, names_buf.size() - name_off);
      e.name.assign(s, strnlen(s, max_len));
    }
  }

  // Build full slash-separated paths from root entry 0.
  if (!arc.entries.empty() && arc.entries[0].is_dir) {
    std::vector<uint32_t> stack = {0};
    arc.entries[0].path = "";
    while (!stack.empty()) {
      const uint32_t idx = stack.back();
      stack.pop_back();
      const RpfEntry& dir = arc.entries[idx];
      const uint32_t end = std::min<uint32_t>(entry_count, dir.entries_index + dir.entries_count);
      for (uint32_t c = dir.entries_index; c < end; ++c) {
        RpfEntry& child = arc.entries[c];
        child.path = dir.path.empty() ? child.name : (dir.path + "/" + child.name);
        if (child.is_dir) stack.push_back(c);
      }
    }
  }
  return true;
}

bool ExtractBinaryEntry(std::ifstream& f, const RpfArchive& arc, const RpfEntry& e,
                        const KeyMaterial& keys, std::vector<uint8_t>& out) {
  if (e.is_dir || e.is_resource) return false;
  const uint32_t on_disk = e.file_size > 0 ? e.file_size : e.file_uncompressed_size;
  if (on_disk == 0) {
    out.clear();
    return true;
  }
  const uint64_t pos = arc.start_pos + uint64_t(e.file_offset) * 512ull;
  f.seekg(static_cast<std::streamoff>(pos), std::ios::beg);
  std::vector<uint8_t> raw(on_disk);
  if (!f.read(reinterpret_cast<char*>(raw.data()), std::streamsize(on_disk))) return false;

  if (e.is_encrypted) {
    if (arc.encryption == 0x0FFFFFF9u) {
      DecryptAes256EcbInPlace(raw.data(), raw.size(), keys.aes_key);
    } else {
      DecryptNgInPlace(raw.data(), raw.size(), e.name, e.file_uncompressed_size, keys);
    }
  }

  if (e.file_size > 0) {
    if (!InflateRawDeflate(raw.data(), raw.size(), out, e.file_uncompressed_size)) return false;
  } else {
    out = std::move(raw);
  }
  return true;
}

struct ExtractStats {
  size_t files_written = 0;
  size_t awc_decrypted = 0;
  size_t awc_verified = 0;
  size_t errors = 0;
  uint64_t total_bytes = 0;
};

void ExtractFromArchive(const fs::path& rpf_path, const KeyMaterial& keys,
                        const fs::path& out_dir, const std::string& path_prefix_lower,
                        bool flatten_names, ExtractStats& stats) {
  if (!fs::exists(rpf_path)) {
    std::printf("Skipping missing archive: %s\n", rpf_path.c_str());
    return;
  }
  RpfArchive arc;
  if (!OpenRpf(rpf_path, keys, arc)) {
    ++stats.errors;
    return;
  }

  std::ifstream f(rpf_path, std::ios::binary);
  size_t count_here = 0;
  for (const RpfEntry& e : arc.entries) {
    if (e.is_dir || e.is_resource || e.name.empty()) continue;
    const std::string pl = ToLower(e.path);
    if (!path_prefix_lower.empty() && pl.rfind(path_prefix_lower, 0) != 0) continue;

    const std::string nl = ToLower(e.name);
    const bool is_awc = nl.size() >= 4 && nl.substr(nl.size() - 4) == ".awc";
    const bool is_rel = nl.size() >= 4 && nl.substr(nl.size() - 4) == ".rel";
    if (!is_awc && !is_rel) continue;

    std::vector<uint8_t> data;
    if (!ExtractBinaryEntry(f, arc, e, keys, data)) {
      std::fprintf(stderr, "  warn: failed to extract %s from %s\n", e.path.c_str(), arc.name.c_str());
      ++stats.errors;
      continue;
    }

    if (is_awc) {
      bool was_enc = false;
      if (!DecryptAwcInPlace(data, keys, was_enc)) {
        std::fprintf(stderr, "  warn: AWC verify/decrypt failed for %s\n", e.path.c_str());
        ++stats.errors;
        continue;
      }
      if (was_enc) ++stats.awc_decrypted;
      ++stats.awc_verified;
    }

    const fs::path dst = flatten_names ? (out_dir / nl) : (out_dir / pl);
    if (!WriteFileBytes(dst, data.data(), data.size())) {
      std::fprintf(stderr, "  error: failed to write %s\n", dst.c_str());
      ++stats.errors;
      continue;
    }
    ++count_here;
    ++stats.files_written;
    stats.total_bytes += data.size();
  }
  std::printf("Extracted %4zu files from %s -> %s\n", count_here, arc.name.c_str(), out_dir.c_str());
}

}  // namespace

int main(int argc, char** argv) {
  fs::path gtav_dir;
  fs::path magic_path;
  fs::path out_dir;

  if (const char* home = std::getenv("HOME")) {
    gtav_dir = fs::path(home) / "Games/GTAV-Audio";
    magic_path = fs::path(home) / "Games/tools/magic.dat";
    out_dir = fs::path(home) / "Library/Application Support/gtaiv/drive_c/mods/gtav_audio";
  }

  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--gtav-dir" && i + 1 < argc) gtav_dir = argv[++i];
    else if (arg == "--magic" && i + 1 < argc) magic_path = argv[++i];
    else if (arg == "--out" && i + 1 < argc) out_dir = argv[++i];
    else if (arg == "-h" || arg == "--help") {
      std::printf("Usage: %s [--gtav-dir DIR] [--magic FILE] [--out DIR]\n", argv[0]);
      return 0;
    }
  }

  KeyMaterial keys;
  if (!LoadKeys(gtav_dir / "GTA5.exe", magic_path, keys)) return 1;

  ExtractStats stats;
  // 1. Base metadata (.dat151, .dat54, .dat16, .dat10) from audio_rel.rpf,
  //    then overlay newer patched configs from update/update.rpf!
  ExtractFromArchive(gtav_dir / "x64/audio/audio_rel.rpf", keys, out_dir / "config", "config/", true, stats);
  ExtractFromArchive(gtav_dir / "update/update.rpf", keys, out_dir / "config", "x64/audio/config/", true, stats);

  // 2. Granular player & NPC engine banks (.awc)
  ExtractFromArchive(gtav_dir / "x64/audio/sfx/STREAMED_VEHICLES_GRANULAR.rpf", keys,
                     out_dir / "banks/granular", "", true, stats);
  ExtractFromArchive(gtav_dir / "x64/audio/sfx/STREAMED_VEHICLES_GRANULAR_NPC.rpf", keys,
                     out_dir / "banks/granular_npc", "", true, stats);

  // 3. Auxiliary vehicle banks (horns, sirens, legacy) & Tier 2 resident SFX (skids, crashes, doors)
  ExtractFromArchive(gtav_dir / "x64/audio/sfx/STREAMED_VEHICLES.rpf", keys,
                     out_dir / "banks/vehicles", "", true, stats);
  ExtractFromArchive(gtav_dir / "x64/audio/sfx/RESIDENT.rpf", keys,
                     out_dir / "banks/resident", "", true, stats);

  std::printf("\nDone: %zu files written (%.1f MB), %zu AWC verified (%zu RSXXTEA-stripped), %zu errors.\n",
              stats.files_written, double(stats.total_bytes) / (1024.0 * 1024.0),
              stats.awc_verified, stats.awc_decrypted, stats.errors);
  return stats.errors == 0 ? 0 : 2;
}
