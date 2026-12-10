// Clean-room GTA V .awc (Audio Wave Container) loader.
// Decodes PC LE 'ADAT' containers with PCM16 (codec 0) & IMA ADPCM (codec 4),
// Headroom millibel normalization, granulargrains (0x5A), and granularloops (0xD9).
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace gtav_audio {

constexpr uint32_t kAwcMagicLE = 0x54414441u;  // 'ADAT'

enum class AwcCodec : uint8_t {
  Pcm16 = 0,
  ImaAdpcm = 4,
};

struct GranularGrain {
  uint32_t sample_start = 0;   // inclusive PCM sample index
  uint32_t sample_end = 0;     // exclusive PCM sample index
  float pitch_hz = 0.0f;       // recorded fundamental cycle frequency (Hz)
  uint16_t peak_low = 0;
  uint16_t peak_high = 0;
};

struct GranularLoop {
  uint32_t style = 0;          // 2 = walk / randomized loop
  uint32_t identifier = 0;     // JOAAT hash (e.g. 0x4C633D07 = "loop")
  std::vector<uint32_t> grain_indices;
  float min_hz = 0.0f;
  float max_hz = 0.0f;
  float avg_hz = 0.0f;
};

struct AwcStreamData {
  uint32_t id = 0;             // 29-bit stream hash (joaat_lower(name) & 0x1FFFFFFF)
  uint32_t sample_rate = 0;
  uint32_t sample_count = 0;
  int32_t loop_point = -1;
  int16_t headroom_mb = 0;     // millibels (0.01 dB); applied gain = 10^(-headroom_mb / 2000)
  float headroom_gain = 1.0f;
  AwcCodec codec = AwcCodec::Pcm16;

  // Decoded mono float32 PCM (normalized with headroom_gain already applied).
  std::vector<float> pcm;

  // Granular metadata (present for vehicle engine/exhaust/idle streams).
  std::vector<GranularGrain> grains;
  // Grain indices sorted in ascending order of pitch_hz (handles both accel & decel sweeps!).
  std::vector<uint32_t> grains_by_hz;
  float grains_rate_ratio = 1.0f;
  float min_grain_hz = 0.0f;
  float max_grain_hz = 0.0f;

  std::vector<GranularLoop> loops;

  bool HasGranular() const { return !grains.empty() && !pcm.empty(); }

  // Find the grain index whose pitch_hz is closest to target_hz (O(log N) binary search).
  uint32_t FindNearestGrainByHz(float target_hz) const;
};

struct AwcBank {
  std::string name;
  uint16_t version = 0;
  uint16_t flags = 0;
  std::vector<AwcStreamData> streams;
  std::unordered_map<uint32_t, size_t> id_to_index;

  const AwcStreamData* FindStream(uint32_t id29) const;
  const AwcStreamData* FindStreamByName(std::string_view stream_name) const;
};

// Lowercased Jenkins one-at-a-time hash (full 32-bit and 29-bit AWC stream ID).
uint32_t JoaatLower(std::string_view text);
inline uint32_t JoaatLower29(std::string_view text) { return JoaatLower(text) & 0x1FFFFFFFu; }

// Decode GTA V 2048-byte block IMA ADPCM into float32 samples scaled by gain.
void DecodeImaAdpcm(const uint8_t* src, size_t src_bytes, uint32_t expected_samples,
                    float gain, std::vector<float>& out);

// Load an unencrypted PC .awc file from memory or disk.
bool LoadAwcFromMemory(const uint8_t* data, size_t size, AwcBank& out,
                       const std::string& bank_name = "");
bool LoadAwcFromFile(const std::filesystem::path& path, AwcBank& out);

}  // namespace gtav_audio
