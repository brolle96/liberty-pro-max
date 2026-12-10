// Clean-room unencrypted RPF7 reader implementation.
#include "rpf7_reader.h"

#include <zlib.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>

namespace gtav_audio {

namespace {

constexpr uint32_t kRpf7Magic = 0x52504637u;      // 'RPF7'
constexpr uint32_t kRpfEncNone = 0x00000000u;
constexpr uint32_t kRpfEncOpen = 0x4E45504Fu;     // 'OPEN'
constexpr uint32_t kDirMarker = 0x7FFFFF00u;
constexpr int kMaxNestedDepth = 4;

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

std::string ToLower(std::string s) {
  for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return s;
}

}  // namespace

bool InflateRawDeflate(const uint8_t* src, size_t src_len, std::vector<uint8_t>& dst, size_t hint) {
  z_stream zs{};
  if (inflateInit2(&zs, -MAX_WBITS) != Z_OK) return false;
  zs.next_in = const_cast<Bytef*>(src);
  zs.avail_in = static_cast<uInt>(src_len);

  dst.clear();
  dst.reserve(hint > 0 ? hint : src_len * 2);
  uint8_t chunk[32768];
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

bool Rpf7Archive::Open(const std::filesystem::path& path) {
  entries_.clear();
  by_path_.clear();
  by_name_.clear();
  mem_buf_.clear();
  file_path_ = path;

  std::error_code ec;
  const uint64_t sz = std::filesystem::file_size(path, ec);
  if (ec || sz < 16) return false;
  total_size_ = sz;
  return ParseRegion(0, total_size_, "", 0);
}

bool Rpf7Archive::OpenMemory(const uint8_t* data, size_t size, const std::string& virtual_root) {
  entries_.clear();
  by_path_.clear();
  by_name_.clear();
  file_path_.clear();
  if (!data || size < 16) return false;
  mem_buf_.assign(data, data + size);
  total_size_ = size;
  return ParseRegion(0, total_size_, virtual_root, 0);
}

bool Rpf7Archive::ReadRange(uint64_t offset, size_t size, std::vector<uint8_t>& out) const {
  if (offset > total_size_ || size > total_size_ - offset) return false;
  out.resize(size);
  if (size == 0) return true;
  if (!mem_buf_.empty()) {
    std::memcpy(out.data(), mem_buf_.data() + offset, size);
    return true;
  }
  std::ifstream f(file_path_, std::ios::binary);
  if (!f) return false;
  f.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
  return static_cast<bool>(f.read(reinterpret_cast<char*>(out.data()), std::streamsize(size)));
}

bool Rpf7Archive::ParseRegion(uint64_t base_offset, uint64_t region_size,
                              const std::string& prefix, int depth) {
  if (depth > kMaxNestedDepth || region_size < 16) return false;

  std::vector<uint8_t> hdr;
  if (!ReadRange(base_offset, 16, hdr)) return false;

  const uint32_t magic = Rd32(hdr.data() + 0);
  const uint32_t entry_count = Rd32(hdr.data() + 4);
  const uint32_t names_len = Rd32(hdr.data() + 8);
  const uint32_t enc = Rd32(hdr.data() + 12);

  if (magic != kRpf7Magic) return false;
  if (enc != kRpfEncNone && enc != kRpfEncOpen) return false;
  if (entry_count == 0 || entry_count > 1000000u || names_len > 64u * 1024u * 1024u) return false;

  const uint64_t toc_bytes = uint64_t(entry_count) * 16ull;
  if (16ull + toc_bytes + names_len > region_size) return false;

  std::vector<uint8_t> entries_buf;
  std::vector<uint8_t> names_buf;
  if (!ReadRange(base_offset + 16ull, size_t(toc_bytes), entries_buf)) return false;
  if (!ReadRange(base_offset + 16ull + toc_bytes, names_len, names_buf)) return false;

  struct RawEntry {
    bool is_dir = false;
    bool is_bin = false;
    std::string name;
    std::string full_path;
    uint32_t entries_index = 0;
    uint32_t entries_count = 0;
    uint32_t comp_size = 0;
    uint32_t uncomp_size = 0;
    uint32_t sector_offset = 0;
    bool is_encrypted = false;
  };

  std::vector<RawEntry> raw(entry_count);
  for (uint32_t i = 0; i < entry_count; ++i) {
    const uint8_t* p = entries_buf.data() + size_t(i) * 16;
    const uint32_t y = Rd32(p + 0);
    const uint32_t x = Rd32(p + 4);
    RawEntry& e = raw[i];
    uint32_t name_off = 0;
    if (x == kDirMarker) {
      e.is_dir = true;
      name_off = y;
      e.entries_index = Rd32(p + 8);
      e.entries_count = Rd32(p + 12);
    } else if ((x & 0x80000000u) == 0u) {
      e.is_bin = true;
      const uint64_t b = Rd64(p);
      name_off = static_cast<uint32_t>(b & 0xFFFFu);
      e.comp_size = static_cast<uint32_t>((b >> 16) & 0xFFFFFFu);
      e.sector_offset = static_cast<uint32_t>((b >> 40) & 0xFFFFFFu);
      e.uncomp_size = Rd32(p + 8);
      e.is_encrypted = (Rd32(p + 12) == 1u);
    } else {
      continue;  // resource entry (not used for audio .awc/.rel)
    }

    if (name_off < names_buf.size()) {
      const char* s = reinterpret_cast<const char*>(names_buf.data() + name_off);
      const size_t max_len = std::min<size_t>(256, names_buf.size() - name_off);
      e.name = ToLower(std::string(s, strnlen(s, max_len)));
    }
  }

  if (!raw[0].is_dir) return false;
  std::vector<uint8_t> visited(entry_count, 0);
  visited[0] = 1;
  std::vector<uint32_t> stack = {0};
  raw[0].full_path = prefix;

  while (!stack.empty()) {
    const uint32_t idx = stack.back();
    stack.pop_back();
    const RawEntry& dir = raw[idx];
    const uint32_t end = std::min<uint32_t>(entry_count, dir.entries_index + dir.entries_count);
    for (uint32_t c = dir.entries_index; c < end; ++c) {
      RawEntry& ch = raw[c];
      if (!ch.is_dir && !ch.is_bin) continue;
      ch.full_path = dir.full_path.empty() ? ch.name : (dir.full_path + "/" + ch.name);
      if (ch.is_dir) {
        if (!visited[c]) {
          visited[c] = 1;
          stack.push_back(c);
        }
        continue;
      }

      const uint64_t abs_off = base_offset + uint64_t(ch.sector_offset) * 512ull;
      const uint64_t on_disk = ch.comp_size > 0 ? ch.comp_size : ch.uncomp_size;
      if (abs_off + on_disk > base_offset + region_size) continue;

      const bool is_nested_rpf = ch.name.size() >= 4 &&
                                 ch.name.compare(ch.name.size() - 4, 4, ".rpf") == 0;
      if (is_nested_rpf && ch.comp_size == 0 && !ch.is_encrypted) {
        ParseRegion(abs_off, on_disk, ch.full_path, depth + 1);
      } else {
        Rpf7FileEntry fe;
        fe.path_lower = ch.full_path;
        fe.name_lower = ch.name;
        fe.data_offset = abs_off;
        fe.compressed_size = ch.comp_size;
        fe.uncompressed_size = ch.uncomp_size;
        fe.is_encrypted = ch.is_encrypted;
        const size_t new_idx = entries_.size();
        entries_.push_back(std::move(fe));
        by_path_[entries_[new_idx].path_lower] = new_idx;
        if (by_name_.find(entries_[new_idx].name_lower) == by_name_.end()) {
          by_name_[entries_[new_idx].name_lower] = new_idx;
        }
      }
    }
  }
  return true;
}

const Rpf7FileEntry* Rpf7Archive::FindByPath(const std::string& path_lower) const {
  auto it = by_path_.find(ToLower(path_lower));
  return it == by_path_.end() ? nullptr : &entries_[it->second];
}

const Rpf7FileEntry* Rpf7Archive::FindByName(const std::string& name_lower) const {
  auto it = by_name_.find(ToLower(name_lower));
  return it == by_name_.end() ? nullptr : &entries_[it->second];
}

bool Rpf7Archive::Extract(const Rpf7FileEntry& entry, std::vector<uint8_t>& out) const {
  if (entry.is_encrypted) return false;  // only unencrypted RPF7 entries supported at runtime
  const size_t on_disk = entry.compressed_size > 0 ? entry.compressed_size : entry.uncompressed_size;
  if (on_disk == 0) {
    out.clear();
    return true;
  }
  std::vector<uint8_t> raw;
  if (!ReadRange(entry.data_offset, on_disk, raw)) return false;
  if (entry.compressed_size > 0) {
    return InflateRawDeflate(raw.data(), raw.size(), out, entry.uncompressed_size);
  }
  out = std::move(raw);
  return true;
}

}  // namespace gtav_audio
