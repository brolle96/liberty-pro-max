// Clean-room unencrypted (NONE / OPEN) RPF7 archive reader for macOS mod packs.
// Supports recursive mounting of nested .rpf archives and raw RFC 1951 Deflate.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace gtav_audio {

struct Rpf7FileEntry {
  std::string path_lower;     // forward-slash lowercased path inside archive
  std::string name_lower;     // lowercased filename
  uint64_t data_offset = 0;   // absolute byte offset in outer physical file
  uint32_t compressed_size = 0;
  uint32_t uncompressed_size = 0;
  bool is_encrypted = false;
};

class Rpf7Archive {
 public:
  // Mount an unencrypted RPF7 archive from disk (recursively indexing nested .rpf files).
  bool Open(const std::filesystem::path& path);

  // Mount an unencrypted RPF7 archive from an in-memory buffer (useful for unit tests).
  bool OpenMemory(const uint8_t* data, size_t size, const std::string& virtual_root = "");

  bool IsOpen() const { return !entries_.empty(); }
  const std::vector<Rpf7FileEntry>& Entries() const { return entries_; }

  // Find a file by exact lowercased path or basename.
  const Rpf7FileEntry* FindByPath(const std::string& path_lower) const;
  const Rpf7FileEntry* FindByName(const std::string& name_lower) const;

  // Read and decompress (if compressed_size > 0) a binary file entry.
  bool Extract(const Rpf7FileEntry& entry, std::vector<uint8_t>& out) const;

 private:
  bool ParseRegion(uint64_t base_offset, uint64_t region_size, const std::string& prefix, int depth);
  bool ReadRange(uint64_t offset, size_t size, std::vector<uint8_t>& out) const;

  std::filesystem::path file_path_;
  std::vector<uint8_t> mem_buf_;  // non-empty only for OpenMemory()
  uint64_t total_size_ = 0;
  std::vector<Rpf7FileEntry> entries_;
  std::unordered_map<std::string, size_t> by_path_;
  std::unordered_map<std::string, size_t> by_name_;
};

// Raw RFC 1951 Deflate helpers (macOS system libz).
bool InflateRawDeflate(const uint8_t* src, size_t src_len, std::vector<uint8_t>& dst, size_t hint = 0);

}  // namespace gtav_audio
