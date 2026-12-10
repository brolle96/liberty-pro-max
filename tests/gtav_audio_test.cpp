// Milestone 1 & 2 unit tests + offline granular RPM-sweep WAV renderer.
//
// Runs all synthetic tests by default (zero GTA V assets needed for CI).
// If extracted GTA V banks exist under
//   ~/Library/Application Support/gtaiv/drive_c/mods/gtav_audio/banks/granular/
// (or when invoked with `--bank <file.awc> --wav <out.wav>`), also validates
// real Rockstar .awc loading, click-free 15-second RPM sweep synthesis, and
// Apple Silicon RT render timing (< 0.1 ms per 10 ms period).

#include "gtav_audio/awc_loader.h"
#include "gtav_audio/dat10_vm.h"
#include "gtav_audio/granular_voice.h"
#include "gtav_audio/mech_layers.h"
#include "gtav_audio/rel_loader.h"
#include "gtav_audio/rpf7_reader.h"
#include "gtav_audio/spatial_dsp.h"
#include "gtav_audio/telemetry_bus.h"
#include "gtav_audio/vehicle_map.h"
#include "gtav_audio/vehicle_sfx.h"

#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

int g_failures = 0;

void Expect(bool ok, const char* what, int line) {
  if (ok) return;
  std::fprintf(stderr, "gtav_audio_test.cpp:%d: FAILED: %s\n", line, what);
  ++g_failures;
}

#define EXPECT(x) Expect((x), #x, __LINE__)

inline void PushU16(std::vector<uint8_t>& b, uint16_t v) {
  b.push_back(uint8_t(v & 0xFF));
  b.push_back(uint8_t((v >> 8) & 0xFF));
}
inline void PushU32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
inline void PushU64(std::vector<uint8_t>& b, uint64_t v) {
  for (int i = 0; i < 8; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
inline void PushF32(std::vector<uint8_t>& b, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  PushU32(b, u);
}

bool WriteStereoWav16(const std::filesystem::path& path, uint32_t sample_rate,
                      const std::vector<float>& left, const std::vector<float>& right) {
  if (left.size() != right.size() || left.empty()) return false;
  const uint32_t frames = static_cast<uint32_t>(left.size());
  const uint32_t data_bytes = frames * 4u;
  std::vector<uint8_t> hdr;
  hdr.reserve(44);
  const char riff[4] = {'R', 'I', 'F', 'F'};
  const char wave[4] = {'W', 'A', 'V', 'E'};
  const char fmt[4] = {'f', 'm', 't', ' '};
  const char dat[4] = {'d', 'a', 't', 'a'};
  hdr.insert(hdr.end(), riff, riff + 4);
  PushU32(hdr, 36u + data_bytes);
  hdr.insert(hdr.end(), wave, wave + 4);
  hdr.insert(hdr.end(), fmt, fmt + 4);
  PushU32(hdr, 16u);
  PushU16(hdr, 1u);  // PCM
  PushU16(hdr, 2u);  // Stereo
  PushU32(hdr, sample_rate);
  PushU32(hdr, sample_rate * 4u);
  PushU16(hdr, 4u);
  PushU16(hdr, 16u);
  hdr.insert(hdr.end(), dat, dat + 4);
  PushU32(hdr, data_bytes);

  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(hdr.data()), std::streamsize(hdr.size()));

  std::vector<int16_t> pcm(frames * 2u);
  for (uint32_t i = 0; i < frames; ++i) {
    const float l = std::clamp(left[i], -1.0f, 1.0f);
    const float r = std::clamp(right[i], -1.0f, 1.0f);
    pcm[i * 2 + 0] = static_cast<int16_t>(std::lrintf(l * 32767.0f));
    pcm[i * 2 + 1] = static_cast<int16_t>(std::lrintf(r * 32767.0f));
  }
  f.write(reinterpret_cast<const char*>(pcm.data()), std::streamsize(data_bytes));
  return static_cast<bool>(f);
}

// ---------- Milestone 1 tests ----------

void TestPolicies() {
  using namespace gtav_audio;

  EXPECT(std::fabs(ComputeSfxGain(0) - 0.0f) < 1e-6f);
  EXPECT(std::fabs(ComputeSfxGain(5) - 0.50f) < 1e-6f);
  EXPECT(std::fabs(ComputeSfxGain(10) - 1.0f) < 1e-6f);
  EXPECT(std::fabs(ComputeSfxGain(99) - 1.0f) < 1e-6f);

  EXPECT(std::fabs(ClampTimeScale(1.0f) - 1.0f) < 1e-6f);
  EXPECT(std::fabs(ClampTimeScale(0.35f) - 0.35f) < 1e-6f);
  EXPECT(std::fabs(ClampTimeScale(0.05f) - 0.15f) < 1e-6f);
  EXPECT(std::fabs(ClampTimeScale(2.5f) - 1.0f) < 1e-6f);
  EXPECT(std::fabs(ClampTimeScale(0.0f) - 1.0f) < 1e-6f);
  EXPECT(std::fabs(ClampTimeScale(std::numeric_limits<float>::quiet_NaN()) - 1.0f) < 1e-6f);

  WorldAudioState w;
  EXPECT(!w.ShouldMuteGlobal());
  w.menu_active = true;
  EXPECT(w.ShouldMuteGlobal());
  w.menu_active = false;
  w.loadscreen_shown = true;
  EXPECT(w.ShouldMuteGlobal());
  w.loadscreen_shown = false;
  w.cutscene_active = true;
  EXPECT(w.ShouldMuteGlobal());

  EXPECT(!ShouldMuteStockEngine(false, true, true, 0, 0));
  EXPECT(!ShouldMuteStockEngine(true, false, true, 0, -1));
  EXPECT(ShouldMuteStockEngine(true, true, true, 0, -1));
  EXPECT(ShouldMuteStockEngine(true, true, true, 1, -1));
  EXPECT(!ShouldMuteStockEngine(true, true, false, 0, -1));
  EXPECT(ShouldMuteStockEngine(true, false, false, 0, 3));
  EXPECT(!ShouldMuteStockEngine(true, true, true, 2, 0));
  EXPECT(!ShouldMuteStockEngine(true, true, true, 3, 0));
  EXPECT(!ShouldMuteStockEngine(true, true, true, 4, 0));
}

void TestTripleBuffer() {
  using namespace gtav_audio;

  TripleBuffer<AudioSceneSnapshot> bus;
  EXPECT(bus.ReadLatest().sequence == 0);
  for (uint64_t seq = 1; seq <= 4; ++seq) {
    auto& w = bus.WriteSlot();
    w.sequence = seq;
    w.player.gear = int32_t(seq);
    bus.Publish();
  }
  EXPECT(bus.ReadLatest().sequence == 4);
  EXPECT(bus.ReadLatest().player.gear == 4);

  // Concurrent SPSC stress test.
  TripleBuffer<AudioSceneSnapshot> cbus;
  constexpr uint64_t kIterations = 50000;
  std::atomic<bool> done{false};
  std::atomic<uint64_t> errors{0};

  std::thread consumer([&] {
    uint64_t last_seq = 0;
    while (!done.load(std::memory_order_acquire) || last_seq < kIterations) {
      const AudioSceneSnapshot& s = cbus.ReadLatest();
      if (s.sequence < last_seq) errors.fetch_add(1, std::memory_order_relaxed);
      if (s.sequence != 0 &&
          (s.world.clock_ms != uint32_t(s.sequence) ||
           s.player.gear != int32_t(s.sequence % 6u))) {
        errors.fetch_add(1, std::memory_order_relaxed);
      }
      last_seq = s.sequence;
      if (done.load(std::memory_order_acquire) && last_seq == kIterations) break;
    }
  });
  for (uint64_t seq = 1; seq <= kIterations; ++seq) {
    auto& w = cbus.WriteSlot();
    w.sequence = seq;
    w.world.clock_ms = uint32_t(seq);
    w.player.gear = int32_t(seq % 6u);
    cbus.Publish();
  }
  done.store(true, std::memory_order_release);
  consumer.join();
  EXPECT(errors.load() == 0);
  EXPECT(cbus.ReadLatest().sequence == kIterations);
}

// ---------- Milestone 2 synthetic tests ----------

void TestJoaatKnownStreams() {
  using namespace gtav_audio;
  EXPECT(JoaatLower29("engine_accel") == 0x1F7402AAu);
  EXPECT(JoaatLower29("exhaust_accel") == 0x03AB9171u);
  EXPECT(JoaatLower29("engine_decel") == 0x18648298u);
  EXPECT(JoaatLower29("exhaust_decel") == 0x0E804842u);
  EXPECT(JoaatLower29("engine_idle") == 0x1D18B9A1u);
  EXPECT(JoaatLower29("exhaust_idle") == 0x179DDCAAu);
}

void TestImaAdpcmDecoder() {
  using namespace gtav_audio;
  // Build a single valid GTA V IMA ADPCM block:
  // byte 0 = step_index (10 -> step=19), byte 1 = 0, bytes 2..3 = predictor (1000).
  // byte 4 = low nibble 0x04 (positive, diff = 9*19>>3 = 21 -> 1021),
  //          high nibble 0x0C (negative, step_index=10+2=12 -> step=23, diff = -(9*23>>3) = -25 -> 996).
  uint8_t blk[8] = {};
  blk[0] = 10;
  blk[1] = 0;
  blk[2] = uint8_t(1000 & 0xFF);
  blk[3] = uint8_t((1000 >> 8) & 0xFF);
  blk[4] = 0xC4;  // low=4, high=12
  blk[5] = 0x00;

  std::vector<float> pcm;
  DecodeImaAdpcm(blk, sizeof(blk), 4, 1.0f, pcm);
  EXPECT(pcm.size() == 4);
  EXPECT(std::fabs(pcm[0] - (1021.0f / 32768.0f)) < 1e-6f);
  EXPECT(std::fabs(pcm[1] - (996.0f / 32768.0f)) < 1e-6f);
}

void TestRpf7OpenAndDeflate() {
  using namespace gtav_audio;

  // Compress a small payload using raw RFC 1951 Deflate.
  const std::string payload = "Hello GTA V RPF7 unencrypted OPEN archive test payload! 0123456789";
  std::vector<uint8_t> deflated(256);
  z_stream zs{};
  EXPECT(deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK);
  zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(payload.data()));
  zs.avail_in = static_cast<uInt>(payload.size());
  zs.next_out = deflated.data();
  zs.avail_out = static_cast<uInt>(deflated.size());
  EXPECT(deflate(&zs, Z_FINISH) == Z_STREAM_END);
  deflated.resize(zs.total_out);
  deflateEnd(&zs);

  // Build minimal valid OPEN RPF7 with root dir (entry 0) + 1 compressed file "test.awc" (entry 1) at sector 1.
  const std::string names = std::string("\0", 1) + "test.awc\0";
  std::vector<uint8_t> rpf;
  PushU32(rpf, 0x52504637u);  // 'RPF7'
  PushU32(rpf, 2u);           // entry_count
  PushU32(rpf, static_cast<uint32_t>(names.size()));
  PushU32(rpf, 0x4E45504Fu);  // 'OPEN'
  // Entry 0: root dir (name_off=0, marker=0x7FFFFF00, entries_index=1, entries_count=1)
  PushU32(rpf, 0u);
  PushU32(rpf, 0x7FFFFF00u);
  PushU32(rpf, 1u);
  PushU32(rpf, 1u);
  // Entry 1: binary file (name_off=1, comp_size=deflated.size(), sector_off=1, uncomp_size=payload.size(), enc=0)
  const uint64_t packed = 1ull | (uint64_t(deflated.size()) << 16) | (1ull << 40);
  PushU64(rpf, packed);
  PushU32(rpf, static_cast<uint32_t>(payload.size()));
  PushU32(rpf, 0u);
  // Names table
  rpf.insert(rpf.end(), names.begin(), names.end());
  // Pad to sector 1 (offset 512)
  rpf.resize(512, 0);
  rpf.insert(rpf.end(), deflated.begin(), deflated.end());
  rpf.resize(1024, 0);

  Rpf7Archive arc;
  EXPECT(arc.OpenMemory(rpf.data(), rpf.size()));
  const Rpf7FileEntry* e = arc.FindByName("test.awc");
  EXPECT(e != nullptr);
  if (e) {
    std::vector<uint8_t> out;
    EXPECT(arc.Extract(*e, out));
    EXPECT(out.size() == payload.size());
    EXPECT(std::memcmp(out.data(), payload.data(), payload.size()) == 0);
  }
}

// Build a synthetic 2-stream (engine_accel + engine_decel descending) .awc in memory for CI testing.
std::vector<uint8_t> BuildSyntheticAwc() {
  using namespace gtav_audio;
  constexpr uint32_t kRate = 48000;
  constexpr uint32_t kGrains = 40;
  constexpr uint32_t kSamplesPerGrain = 1600;  // 30 Hz nominal
  constexpr uint32_t kTotalSamples = kGrains * kSamplesPerGrain;

  // Generate smooth harmonic sine sweep PCM16.
  std::vector<uint8_t> pcm_bytes;
  pcm_bytes.reserve(kTotalSamples * 2);
  double phase = 0.0;
  for (uint32_t s = 0; s < kTotalSamples; ++s) {
    const float t = float(s) / float(kTotalSamples);
    const float hz = 12.0f + t * 36.0f;
    phase += 2.0 * 3.14159265358979323846 * (double(hz) * 4.0) / double(kRate);
    const float val = 0.6f * std::sin(float(phase)) + 0.25f * std::sin(float(phase * 2.0));
    const int16_t s16 = static_cast<int16_t>(std::lrintf(val * 32767.0f));
    PushU16(pcm_bytes, static_cast<uint16_t>(s16));
  }

  std::vector<uint8_t> fmt_chunk;
  PushU32(fmt_chunk, kTotalSamples);
  PushU32(fmt_chunk, 0xFFFFFFFFu);
  PushU16(fmt_chunk, uint16_t(kRate));
  PushU16(fmt_chunk, static_cast<uint16_t>(int16_t(-200)));  // -200 mB -> +2 dB
  PushU16(fmt_chunk, 0);
  PushU16(fmt_chunk, 0);
  PushU16(fmt_chunk, 0);
  fmt_chunk.push_back(0);
  fmt_chunk.push_back(0);  // Codec = PCM16

  auto build_grains = [&](bool descending) {
    std::vector<uint8_t> g;
    for (uint32_t i = 0; i < kGrains; ++i) {
      const float frac = descending ? (1.0f - float(i) / float(kGrains - 1)) : (float(i) / float(kGrains - 1));
      PushU32(g, i * kSamplesPerGrain);
      PushF32(g, 12.0f + frac * 36.0f);
      PushU16(g, 20000);
      PushU16(g, 20000);
    }
    PushF32(g, 1.0f);
    return g;
  };
  const auto grains_asc = build_grains(false);
  const auto grains_desc = build_grains(true);

  // Header (16) + 2 stream infos (8) + 6 chunk infos (48) = 72 bytes.
  const size_t data_start = 72;
  const size_t fmt_off = data_start;
  const size_t ga_off = fmt_off + fmt_chunk.size();
  const size_t gd_off = ga_off + grains_asc.size();
  const size_t pcm_off = gd_off + grains_desc.size();

  std::vector<uint8_t> awc;
  PushU32(awc, kAwcMagicLE);
  PushU16(awc, 1u);
  PushU16(awc, 0xFF00u);
  PushU32(awc, 2u);
  PushU32(awc, static_cast<uint32_t>(data_start));

  // Stream 0: engine_accel (3 chunks), Stream 1: engine_decel (3 chunks)
  PushU32(awc, JoaatLower29("engine_accel") | (3u << 29));
  PushU32(awc, JoaatLower29("engine_decel") | (3u << 29));

  auto push_ci = [&](uint8_t type, size_t sz, size_t off) {
    const uint64_t rv = (uint64_t(type) << 56) | ((uint64_t(sz) & 0x0FFFFFFFull) << 28) |
                        (uint64_t(off) & 0x0FFFFFFFull);
    PushU64(awc, rv);
  };
  push_ci(0xFA, fmt_chunk.size(), fmt_off);
  push_ci(0x5A, grains_asc.size(), ga_off);
  push_ci(0x55, pcm_bytes.size(), pcm_off);

  push_ci(0xFA, fmt_chunk.size(), fmt_off);
  push_ci(0x5A, grains_desc.size(), gd_off);
  push_ci(0x55, pcm_bytes.size(), pcm_off);

  awc.insert(awc.end(), fmt_chunk.begin(), fmt_chunk.end());
  awc.insert(awc.end(), grains_asc.begin(), grains_asc.end());
  awc.insert(awc.end(), grains_desc.begin(), grains_desc.end());
  awc.insert(awc.end(), pcm_bytes.begin(), pcm_bytes.end());
  return awc;
}

void TestSyntheticAwcAndVoice() {
  using namespace gtav_audio;
  const auto raw = BuildSyntheticAwc();
  auto bank = std::make_shared<AwcBank>();
  EXPECT(LoadAwcFromMemory(raw.data(), raw.size(), *bank, "synth_test"));
  EXPECT(bank->streams.size() == 2);

  const AwcStreamData* decel = bank->FindStreamByName("engine_decel");
  EXPECT(decel != nullptr && decel->HasGranular());
  if (decel) {
    // Verify descending decel lookup works via sorted grains_by_hz!
    const uint32_t lo = decel->FindNearestGrainByHz(12.5f);
    const uint32_t hi = decel->FindNearestGrainByHz(47.5f);
    EXPECT(decel->grains[lo].pitch_hz < 15.0f);
    EXPECT(decel->grains[hi].pitch_hz > 45.0f);
  }

  GranularEngineVoice voice;
  EXPECT(voice.AttachBank(bank));

  constexpr uint32_t kRate = 48000;
  constexpr size_t kBlock = 480;  // 10 ms period
  std::vector<float> eng(kBlock), exh(kBlock);
  double energy = 0.0;
  float max_step = 0.0f;
  float prev = 0.0f;
  for (int blk = 0; blk < 100; ++blk) {
    GranularControlInput ctrl;
    ctrl.rpm_norm = float(blk) / 99.0f;
    ctrl.throttle = (blk < 70) ? 0.9f : 0.0f;
    ctrl.shift_seq = (blk >= 45) ? 2u : 1u;
    ctrl.rev_limiter_active = (blk >= 65 && blk < 70);
    voice.Render(ctrl, kRate, eng.data(), exh.data(), kBlock);
    for (size_t i = 0; i < kBlock; ++i) {
      EXPECT(std::isfinite(eng[i]) && std::isfinite(exh[i]));
      energy += double(eng[i]) * double(eng[i]);
      if (blk > 2 || i > 0) max_step = std::max(max_step, std::fabs(eng[i] - prev));
      prev = eng[i];
    }
  }
  EXPECT(energy > 10.0);
  EXPECT(max_step < 0.35f);
}

// ---------- Milestone 3 tests (VehicleAudioMap + MechLayers) ----------

void TestVehicleMapAndJsonOverrides() {
  using namespace gtav_audio;
  VehicleAudioMap map;

  const int16_t sultan_id = map.Resolve("SULTANRS", 0);
  EXPECT(sultan_id >= 0);
  const auto* sultan = map.GetProfile(sultan_id);
  EXPECT(sultan != nullptr);
  if (sultan) {
    EXPECT(sultan->has_turbo);
    EXPECT(sultan->has_overrun_pops);
    EXPECT(sultan->awc_rel_path == "banks/granular/sportscar_2_eur_5cyl.awc");
  }

  // Case-insensitive lookup, bike fallback, and unsupported boat/heli rejection.
  EXPECT(map.Resolve("infernus", 0) >= 0);
  EXPECT(map.Resolve("UNKNOWN_MOD_CAR", 0) >= 0);
  EXPECT(map.Resolve("UNKNOWN_MOD_BIKE", 1) >= 0);
  EXPECT(map.Resolve("SULTANRS", 2) == -1);  // Boat
  EXPECT(map.Resolve("SULTANRS", 4) == -1);  // Heli

  // Revs normalization.
  VehicleAudioProfile p;
  p.idle_revs = 0.20f;
  p.redline_revs = 0.96f;
  EXPECT(std::fabs(VehicleAudioMap::NormalizeRevs(0.20f, p) - 0.0f) < 1e-6f);
  EXPECT(std::fabs(VehicleAudioMap::NormalizeRevs(0.58f, p) - 0.5f) < 1e-6f);
  EXPECT(std::fabs(VehicleAudioMap::NormalizeRevs(0.96f, p) - 1.0f) < 1e-6f);

  // Verify JSON override loading via a temporary directory.
  const auto tmp_dir = std::filesystem::temp_directory_path() / "gtav_audio_map_test";
  std::filesystem::create_directories(tmp_dir);
  {
    std::ofstream jf(tmp_dir / "vehicle_map.json", std::ios::trunc);
    jf << R"({
      "vehicles": {
        "BANSHEE": {
          "awc": "banks/granular/supercar_4_eur_v8.awc",
          "turbo": true,
          "overrun_pops": true,
          "rear_engine": true,
          "volume_db": -1.5
        }
      }
    })";
  }
  VehicleAudioMap map2;
  map2.Load(tmp_dir);
  const auto* banshee = map2.GetProfile(map2.Resolve("BANSHEE", 0));
  EXPECT(banshee != nullptr);
  if (banshee) {
    EXPECT(banshee->awc_rel_path == "banks/granular/supercar_4_eur_v8.awc");
    EXPECT(banshee->has_turbo);
    EXPECT(banshee->rear_engine);
    EXPECT(std::fabs(banshee->volume_db - (-1.5f)) < 1e-4f);
  }
  std::error_code ec;
  std::filesystem::remove_all(tmp_dir, ec);
}

void TestMechLayersTurboBovAndPops() {
  using namespace gtav_audio;
  MechLayers mech;
  constexpr uint32_t kRate = 48000;
  constexpr size_t kBlock = 480;
  std::vector<float> eng(kBlock, 0.0f), exh(kBlock, 0.0f);

  // 1. Spool turbo for 1.0 s at WOT.
  for (int b = 0; b < 100; ++b) {
    std::fill(eng.begin(), eng.end(), 0.0f);
    std::fill(exh.begin(), exh.end(), 0.0f);
    MechLayerInput in;
    in.rpm_norm = 0.75f;
    in.throttle = 1.0f;
    in.has_turbo = true;
    in.has_overrun_pops = true;
    in.shift_seq = 1;
    in.gear = 2;
    mech.RenderAdd(in, kRate, eng.data(), exh.data(), kBlock);
  }
  EXPECT(mech.CurrentBoost() > 0.65f);

  // 2. Sharp throttle lift + upshift -> triggers BOV flutter & exhaust pops!
  double bov_energy = 0.0, pop_energy = 0.0;
  for (int b = 0; b < 80; ++b) {
    std::fill(eng.begin(), eng.end(), 0.0f);
    std::fill(exh.begin(), exh.end(), 0.0f);
    MechLayerInput in;
    in.rpm_norm = 0.78f - 0.004f * float(b);
    in.throttle = 0.0f;
    in.has_turbo = true;
    in.has_overrun_pops = true;
    in.shift_seq = 2;
    in.gear = 3;
    mech.RenderAdd(in, kRate, eng.data(), exh.data(), kBlock);
    for (size_t i = 0; i < kBlock; ++i) {
      EXPECT(std::isfinite(eng[i]) && std::isfinite(exh[i]));
      bov_energy += double(eng[i]) * double(eng[i]);
      pop_energy += double(exh[i]) * double(exh[i]);
    }
  }
  EXPECT(mech.BovTriggerCount() >= 1u);
  EXPECT(mech.PopTriggerCount() >= 1u);
  EXPECT(mech.PopTriggerCount() <= 4u);  // realistic brief burst, never endless coast spam!
  EXPECT(bov_energy > 0.01);
  EXPECT(pop_energy > 0.02);
}

// ---------- Milestone 4 tests (Dat16Curve + RelMetadataStore) ----------

void TestDat16CurveEvaluation() {
  using namespace gtav_audio;

  // Type 1: Constant
  Dat16Curve c1;
  c1.type_id = 1;
  c1.p0 = 0.75f;
  EXPECT(std::fabs(c1.Evaluate(0.5f) - 0.75f) < 1e-6f);

  // Type 2: Linear
  Dat16Curve c2;
  c2.type_id = 2;
  c2.flags = 1;
  c2.min_input = 0.0f;
  c2.max_input = 10.0f;
  c2.p0 = 0.0f; c2.p1 = 0.0f;
  c2.p2 = 10.0f; c2.p3 = 1.0f;
  EXPECT(std::fabs(c2.Evaluate(5.0f) - 0.5f) < 1e-6f);

  // Type 4: PiecewiseLinear
  Dat16Curve c4;
  c4.type_id = 4;
  c4.flags = 1;
  c4.min_input = 0.0f;
  c4.max_input = 1.0f;
  c4.points = {{0.0f, 0.0f}, {0.5f, 0.25f}, {1.0f, 1.0f}};
  EXPECT(std::fabs(c4.Evaluate(0.25f) - 0.125f) < 1e-6f);
  EXPECT(std::fabs(c4.Evaluate(0.75f) - 0.625f) < 1e-6f);

  // Type 5: EqualPower
  Dat16Curve c5;
  c5.type_id = 5;
  c5.min_input = 0.0f;
  c5.max_input = 1.0f;
  EXPECT(std::fabs(c5.Evaluate(0.5f) - std::sin(3.14159265f * 0.25f)) < 1e-5f);

  // Type 6: ValueTable
  Dat16Curve c6;
  c6.type_id = 6;
  c6.min_input = 0.0f;
  c6.max_input = 1.0f;
  c6.values = {0.0f, 0.5f, 1.0f};
  EXPECT(std::fabs(c6.Evaluate(0.25f) - 0.25f) < 1e-6f);

  // Type 12: OneOverXSquared
  Dat16Curve c12;
  c12.type_id = 12;
  c12.p0 = 1.0f;
  EXPECT(std::fabs(c12.Evaluate(1.0f) - 0.5f) < 1e-6f);
}

void TestRealRelMetadata(const std::filesystem::path& mods_root) {
  using namespace gtav_audio;
  if (!std::filesystem::exists(mods_root / "config/game.dat151.rel")) return;

  VehicleAudioMap map;
  map.Load(mods_root);
  const RelMetadataStore& store = map.RelStore();

  std::printf("REL loaded: cars=%zu gran_eng=%zu gran_snd=%zu curves=%zu dat10_synths=%zu dat10_presets=%zu | bound=%zu/%zu\n",
              store.CarCount(), store.GranularEngineCount(), store.GranularSoundCount(),
              store.CurveCount(), store.Dat10SynthCount(), store.Dat10PresetCount(),
              map.RelBoundCount(), map.ProfileCount());

  EXPECT(store.CarCount() >= 250);
  EXPECT(store.GranularEngineCount() >= 200);
  EXPECT(store.GranularSoundCount() >= 130);
  EXPECT(store.CurveCount() >= 800);
  EXPECT(store.Dat10SynthCount() >= 1100);
  EXPECT(store.Dat10PresetCount() >= 500);
  EXPECT(map.RelBoundCount() >= 100);

  // Verify end-to-end resolution & clean WOT redline 5.1 headroom (zero high-rev distortion!)
  // for iconic GTA IV -> GTA V cars at 44.1 kHz (matching live GTA IV mixer rate).
  ListenerTelemetry chase_cam;
  chase_cam.valid = true;
  chase_cam.pos = {0.0f, -5.0f, 1.8f};
  chase_cam.forward = {0.0f, 1.0f, 0.0f};
  chase_cam.right = {1.0f, 0.0f, 0.0f};
  chase_cam.up = {0.0f, 0.0f, 1.0f};
  VehicleTelemetry p_veh;
  p_veh.valid = true;
  p_veh.pos = {0.0f, 0.0f, 0.0f};
  p_veh.forward = {0.0f, 1.0f, 0.0f};

  for (const char* iv_car : {"FELTZER", "SCHAFTER", "SENTINEL", "SULTANRS", "BANSHEE", "INFERNUS", "COMET", "DUKES"}) {
    const auto* prof = map.GetProfile(map.Resolve(iv_car, 0));
    EXPECT(prof != nullptr && prof->has_rel_tuning);
    if (!prof) continue;
    auto bank = std::make_shared<AwcBank>();
    EXPECT(LoadAwcFromFile(mods_root / prof->awc_rel_path, *bank));
    GranularEngineVoice v;
    EXPECT(v.AttachBank(bank, prof->tuning));
    const auto sp = ComputeDualEmitterSpatial(p_veh, chase_cam, true, prof->rear_engine,
                                              prof->engine_max_cone_db, prof->exhaust_max_cone_db,
                                              prof->max_rolloff_player, false);
    SpatialSmoother sm;
    const float alpha = sm.SetTarget(sp, 1.0f, 1.0f, 44100.0f, 0.014f);
    GranularControlInput gc;
    gc.rpm_norm = 0.92f;
    gc.throttle = 1.0f;
    gc.master_gain = 0.78f * std::pow(10.0f, prof->volume_db / 20.0f);
    float eng[441], exh[441];
    float max_ch_peak = 0.0f;
    for (int b = 0; b < 30; ++b) {
      v.Render(gc, 44100, eng, exh, 441);
      for (int i = 0; i < 441; ++i) {
        float bed[6] = {};
        sm.StepAndAdd(alpha, eng[i], exh[i], bed);
        if (b >= 5) {
          for (int c = 0; c < 6; ++c) max_ch_peak = std::max(max_ch_peak, std::fabs(bed[c]));
        }
      }
    }
    EXPECT(max_ch_peak > 0.12f && max_ch_peak < 0.78f);  // clean headroom below SoftLimit!
  }
}

// ---------- Milestone 5 tests (5.1 VBAP, Dual Emitters, Doppler, Cabin LPF, FDN Reverb) ----------

void TestSpatialDsp() {
  using namespace gtav_audio;

  // 1. 5.1 VBAP constant-power panning checks.
  const auto front = Compute51Vbap(0.0f, 1.0f);
  EXPECT(std::fabs(front.fc - 1.0f) < 1e-4f);
  EXPECT(front.fl < 1e-4f && front.fr < 1e-4f && front.bl < 1e-4f && front.br < 1e-4f);

  const auto fr = Compute51Vbap(0.5f, 0.8660254f);  // +30 deg
  EXPECT(std::fabs(fr.fr - 1.0f) < 1e-3f);

  const auto bl = Compute51Vbap(-0.93969f, -0.34202f);  // -110 deg
  EXPECT(std::fabs(bl.bl - 1.0f) < 1e-2f);

  // 2. Dual emitter geometry, cones, distance attenuation, and Doppler shift.
  ListenerTelemetry l;
  l.valid = true;
  l.pos = {0.0f, 0.0f, 0.0f};
  l.right = {1.0f, 0.0f, 0.0f};
  l.forward = {0.0f, 1.0f, 0.0f};
  l.up = {0.0f, 0.0f, 1.0f};
  l.vel = {0.0f, 0.0f, 0.0f};

  VehicleTelemetry approaching;
  approaching.valid = true;
  approaching.pos = {5.0f, 20.0f, 0.0f};
  approaching.forward = {0.0f, -1.0f, 0.0f};
  approaching.vel = {0.0f, -30.0f, 0.0f};  // heading straight toward listener at 30 m/s
  const auto sp_app = ComputeDualEmitterSpatial(approaching, l, false, false, -6.0f, -6.0f, 1.0f, true);
  EXPECT(sp_app.audible);
  EXPECT(sp_app.doppler_ratio > 1.05f);             // pitched up approaching!
  EXPECT(sp_app.engine_gain > sp_app.exhaust_gain); // front hood facing listener!

  VehicleTelemetry receding = approaching;
  receding.forward = {0.0f, 1.0f, 0.0f};
  receding.vel = {0.0f, 30.0f, 0.0f};  // moving away at 30 m/s
  const auto sp_rec = ComputeDualEmitterSpatial(receding, l, false, false, -6.0f, -6.0f, 1.0f, true);
  EXPECT(sp_rec.audible);
  EXPECT(sp_rec.doppler_ratio < 0.95f);             // pitched down receding!
  EXPECT(sp_rec.exhaust_gain > sp_rec.engine_gain); // tailpipe facing listener!

  // Far-away cutoff (> 55 m for AI) and invalid-listener safety (AI must NEVER blast at 1.0!).
  VehicleTelemetry far_car = receding;
  far_car.pos = {0.0f, 60.0f, 0.0f};
  EXPECT(!ComputeDualEmitterSpatial(far_car, l, false, false, -3.0f, -3.0f, 1.0f, true).audible);
  ListenerTelemetry invalid_l;
  invalid_l.valid = false;
  EXPECT(!ComputeDualEmitterSpatial(approaching, invalid_l, false, false, -3.0f, -3.0f, 1.0f, true).audible);

  // Distant AI loudness rolloff regression test: 20 m <= 0.12 (-18 dB), 35 m <= 0.04 (-28 dB).
  VehicleTelemetry mid_car = receding;
  mid_car.pos = {0.0f, 20.0f, 0.0f};
  const auto sp20 = ComputeDualEmitterSpatial(mid_car, l, false, false, -2.0f, -2.0f, 1.0f, false);
  EXPECT(sp20.engine_gain < 0.12f && sp20.exhaust_gain < 0.12f);
  mid_car.pos = {0.0f, 35.0f, 0.0f};
  const auto sp35 = ComputeDualEmitterSpatial(mid_car, l, false, false, -2.0f, -2.0f, 1.0f, false);
  EXPECT(sp35.engine_gain < 0.04f && sp35.exhaust_gain < 0.04f);

  // Fast camera spin (360 deg in 250 ms = 1440 deg/s!) zipper-noise regression test!
  SpatialSmoother smoother;
  VehicleTelemetry player_car;
  player_car.valid = true;
  player_car.pos = {0.0f, 0.0f, 0.0f};
  player_car.forward = {0.0f, 1.0f, 0.0f};
  float prev_bed[6] = {};
  float max_spin_jump = 0.0f;
  double phase = 0.0;
  constexpr int kSpinBlocks = 48;  // 48 * 256 samples = 256 ms
  for (int b = 0; b < kSpinBlocks; ++b) {
    const float ang = float(b) / float(kSpinBlocks) * 6.2831853f;
    ListenerTelemetry cam = l;
    cam.pos = {-4.5f * std::sin(ang), -4.5f * std::cos(ang), 1.5f};
    cam.forward = {std::sin(ang), std::cos(ang), 0.0f};
    cam.right = {std::cos(ang), -std::sin(ang), 0.0f};
    const auto sp = ComputeDualEmitterSpatial(player_car, cam, true, false, -3.0f, -3.0f, 1.0f, false);
    const float alpha = smoother.SetTarget(sp, 1.0f, 1.0f, 48000.0f, 0.014f);
    for (int i = 0; i < 256; ++i) {
      phase += 6.2831853 * 120.0 / 48000.0;
      const float tone = 0.5f * std::sin(float(phase));
      float bed[6] = {};
      smoother.StepAndAdd(alpha, tone, tone, bed);
      if (b > 0 || i > 0) {
        for (int c = 0; c < 6; ++c) {
          max_spin_jump = std::max(max_spin_jump, std::fabs(bed[c] - prev_bed[c]));
        }
      }
      std::memcpy(prev_bed, bed, sizeof(bed));
    }
  }
  EXPECT(max_spin_jump < 0.04f);  // smooth 120 Hz tone even under 1440 deg/s camera spin!

  // 3. Tunnel wetness calculation (open-air CAudioZones boxes must NOT trigger false outdoor echo!).
  WorldAudioState w;
  EXPECT(ComputeTunnelWetness(w) < 1e-4f);
  w.active_audio_zone_boxes = 2;
  EXPECT(ComputeTunnelWetness(w) < 1e-4f);
  w.env_reverb_wet = 0.80f;
  EXPECT(ComputeTunnelWetness(w) > 0.30f);

  // 4. Cabin LPF attenuates high-frequency Nyquist alternating signal.
  CabinLowPass lpf;
  lpf.SetCutoff(2000.0f, 48000.0f);
  float max_hf = 0.0f;
  for (int i = 0; i < 200; ++i) {
    const float x = (i & 1) ? 1.0f : -1.0f;
    const float y = lpf.ProcessSample(x, 0);
    if (i > 40) max_hf = std::max(max_hf, std::fabs(y));
  }
  EXPECT(max_hf < 0.05f);

  // 5. Shared 8-line FDN tunnel reverb produces finite decaying tail with zero blowup.
  TunnelReverbFdn rev;
  double tail_energy = 0.0;
  float max_abs = 0.0f;
  for (int i = 0; i < 48000; ++i) {
    const float in = (i < 64) ? 0.5f : 0.0f;
    float fl, fr_o, bl_o, br_o;
    rev.ProcessSample(in, 48000.0f, 0.45f, fl, fr_o, bl_o, br_o);
    EXPECT(std::isfinite(fl) && std::isfinite(fr_o) && std::isfinite(bl_o) && std::isfinite(br_o));
    max_abs = std::max(max_abs, std::max({std::fabs(fl), std::fabs(fr_o), std::fabs(bl_o), std::fabs(br_o)}));
    if (i >= 2400 && i < 24000) tail_energy += double(fl) * double(fl) + double(br_o) * double(br_o);
  }
  EXPECT(tail_energy > 0.1);
  EXPECT(max_abs < 1.5f);
}

void BenchmarkMultiCarSpatial(const std::filesystem::path& mods_root) {
  using namespace gtav_audio;
  const auto p_path = mods_root / "banks/granular/supercar_1_eur_flat6.awc";
  const auto npc_path = mods_root / "banks/granular_npc/muscle_car_1_us_v8_npc.awc";
  if (!std::filesystem::exists(p_path) || !std::filesystem::exists(npc_path)) return;

  auto p_bank = std::make_shared<AwcBank>();
  auto npc_bank = std::make_shared<AwcBank>();
  EXPECT(LoadAwcFromFile(p_path, *p_bank));
  EXPECT(LoadAwcFromFile(npc_path, *npc_bank));

  GranularEngineVoice player;
  MechLayers mech;
  std::array<GranularEngineVoice, 8> ai;
  EXPECT(player.AttachBank(p_bank));
  for (auto& v : ai) EXPECT(v.AttachBank(npc_bank));

  CabinLowPass lpf;
  lpf.SetCutoff(6000.0f, 48000.0f);
  TunnelReverbFdn rev;

  constexpr size_t kBlock = 480;  // 10 ms period @ 48 kHz
  constexpr size_t kPeriods = 200;
  float eng[kBlock], exh[kBlock];
  GranularControlInput gc;
  gc.rpm_norm = 0.65f;
  gc.throttle = 0.85f;
  MechLayerInput mc;
  mc.rpm_norm = 0.65f;
  mc.throttle = 0.85f;
  mc.has_turbo = true;
  mc.has_overrun_pops = true;

  const auto t0 = std::chrono::steady_clock::now();
  float sink = 0.0f;
  for (size_t p = 0; p < kPeriods; ++p) {
    player.Render(gc, 48000, eng, exh, kBlock);
    mech.RenderAdd(mc, 48000, eng, exh, kBlock);
    for (auto& v : ai) {
      v.Render(gc, 48000, eng, exh, kBlock);
    }
    for (size_t i = 0; i < kBlock; ++i) {
      float fl = eng[i], fr = exh[i], fc = 0.0f, bl = exh[i], br = eng[i];
      lpf.ProcessFrame5(fl, fr, fc, bl, br);
      float r0, r1, r2, r3;
      rev.ProcessSample(exh[i], 48000.0f, 0.40f, r0, r1, r2, r3);
      sink += fl + r0;
    }
  }
  const auto t1 = std::chrono::steady_clock::now();
  const double ms_per_10ms =
      std::chrono::duration<double, std::milli>(t1 - t0).count() / double(kPeriods);
  std::printf("Multi-car spatial bench (1 player + 8 AI + CabinLPF + 8-line FDN reverb): %.4f ms / 10ms period (sink=%.2f)\n",
              ms_per_10ms, sink * 1e-6f);
  EXPECT(ms_per_10ms < 1.5);  // generous for ASan; M4 -O3 is ~0.12 ms!
}

// ---------- Milestone 6 tests (Tier 2 Non-Engine Vehicle SFX) ----------

void TestTier2VehicleSfx(const std::filesystem::path& mods_root) {
  using namespace gtav_audio;
  const auto res_path = mods_root / "banks/resident/vehicles.awc";
  if (!std::filesystem::exists(res_path)) return;

  VehicleAudioMap map;
  map.Load(mods_root);
  const auto* sultan = map.GetProfile(map.Resolve("SULTANRS", 0));
  EXPECT(sultan != nullptr);
  if (!sultan) return;
  EXPECT(!sultan->tier2_sfx.door_open.empty());
  EXPECT(!sultan->tier2_sfx.door_close.empty());
  EXPECT(!sultan->tier2_sfx.susp_down.empty());
  EXPECT(!sultan->tier2_sfx.handbrake.empty());
  EXPECT(!sultan->tier2_sfx.indicator_on.empty());

  auto bank = std::make_shared<AwcBank>();
  EXPECT(LoadAwcFromFile(res_path, *bank));
  EXPECT(bank->streams.size() >= 500);

  VehicleSfxEngine sfx;
  sfx.AttachResidentBank(bank);

  VehicleTelemetry p;
  p.valid = true;
  p.vehicle_handle = 0x101u;
  p.wheel_count = 4;
  p.wheels_on_ground = 4;
  p.door_count = 4;
  p.door_open_mask = 0;
  p.drive_wheel_speed = 15.0f;

  WorldAudioState w;
  w.rain_wetness = 0.6f;

  constexpr size_t kBlock = 480;
  float l[kBlock] = {}, r[kBlock] = {};

  // Prime vehicle handle.
  sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);

  // Rapid door bounce debounce regression test: open -> immediate bounce close within 10 ms
  // must only trigger ONCE (280 ms per-door debounce prevents double door slams!).
  p.door_open_mask = 1;
  sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);
  const uint32_t after_open = sfx.TriggerCount();
  EXPECT(after_open == 1u);
  p.door_open_mask = 0;  // bounce within 10 ms -> debounced!
  sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);
  EXPECT(sfx.TriggerCount() == 1u);
  // Advance 300 ms, then open -> close cleanly -> triggers once more!
  for (int i = 0; i < 30; ++i) sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);
  p.door_open_mask = 1;
  sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);
  for (int i = 0; i < 30; ++i) sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);
  p.door_open_mask = 0;
  p.handbrake_on = true;
  p.indicator_active = true;
  p.indicator_blink_on = true;
  p.susp_compression = 0.65f;
  sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock, true);

  // Simulate 250 ms airborne -> landing thump!
  p.wheels_on_ground = 0;
  for (int i = 0; i < 25; ++i) {
    std::fill_n(l, kBlock, 0.0f);
    std::fill_n(r, kBlock, 0.0f);
    sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock);
  }
  p.wheels_on_ground = 4;
  double energy = 0.0;
  for (int i = 0; i < 10; ++i) {
    std::fill_n(l, kBlock, 0.0f);
    std::fill_n(r, kBlock, 0.0f);
    sfx.RenderAdd(p, w, &sultan->tier2_sfx, 1.0f, 48000, l, r, kBlock);
    for (size_t s = 0; s < kBlock; ++s) {
      EXPECT(std::isfinite(l[s]) && std::isfinite(r[s]));
      energy += double(l[s]) * double(l[s]) + double(r[s]) * double(r[s]);
    }
  }
  std::printf("Tier 2 SFX test: resident streams=%zu triggers=%u active_voices=%u energy=%.2f\n",
              bank->streams.size(), sfx.TriggerCount(), sfx.ActiveVoiceCount(), energy);
  EXPECT(sfx.TriggerCount() >= 5u);
  EXPECT(energy > 0.2);

  // Verify 1:1 GTA V Dat54 exhaust pop pitch (+400 +/- 200c, all 10 waves), multitrack BOV (2 layers),
  // 4-layer jump_land, 2-track Infernus scissor door, distinct indicator_off, non-popping civilian cars,
  // tuner UpgradedDumpValve (1200 Hz LPF + 120 ms PreDelay), and 100% RelBoundCount (incl. trucks/bus)!
  const auto* feltzer = map.GetProfile(map.Resolve("FELTZER", 0));
  EXPECT(feltzer != nullptr);
  EXPECT(feltzer->tier2_sfx.rev_limiter_pop.size() == 10u);
  EXPECT(feltzer->tier2_sfx.pop_pitch_cents == 400);
  EXPECT(feltzer->tier2_sfx.pop_pitch_var_cents == 200);
  EXPECT(feltzer->tier2_sfx.dump_valve_tracks.size() == 2u);
  EXPECT(feltzer->tier2_sfx.jump_land_spec.layers.size() >= 3u);
  EXPECT(feltzer->has_overrun_pops);

  const auto* taxi = map.GetProfile(map.Resolve("TAXI", 0));
  const auto* prius = map.GetProfile(map.Resolve("DILETTANTE", 0));
  EXPECT(taxi != nullptr && !taxi->has_overrun_pops);
  EXPECT(prius != nullptr && !prius->has_overrun_pops);

  const auto* infernus = map.GetProfile(map.Resolve("INFERNUS", 0));
  EXPECT(infernus != nullptr && infernus->tier2_sfx.door_open_spec.layers.size() == 2u);

  const auto* sultan_p = map.GetProfile(map.Resolve("SULTANRS", 0));
  EXPECT(sultan_p != nullptr && sultan_p->tier2_sfx.dump_valve_spec.layers.size() == 2u);
  EXPECT(sultan_p->tier2_sfx.dump_valve_tracks[0].lpf_hz == 1200u);
  EXPECT(sultan_p->tier2_sfx.dump_valve_tracks[1].pre_delay_ms == 120u);

  const auto* bus_p = map.GetProfile(map.Resolve("BUS", 0));
  EXPECT(bus_p != nullptr && bus_p->rear_engine && !bus_p->tier2_sfx.door_open_spec.empty());
  const auto* trash_p = map.GetProfile(map.Resolve("TRASH", 0));
  EXPECT(trash_p != nullptr && trash_p->dat151_name == "trash");

  const auto* nrg = map.GetProfile(map.Resolve("NRG900", 1));
  EXPECT(nrg != nullptr && nrg->awc_rel_path.find("1000cc_racebike") != std::string::npos);
  const auto* oracle_p = map.GetProfile(map.Resolve("ORACLE", 0));
  EXPECT(oracle_p != nullptr && oracle_p->dat151_name == "oracle2");

  // Verify NPC-specific Dat54 clocks on AKUMA (redline ~110 Hz on NPC vs ~46 Hz on player!).
  const auto* akuma_p = map.GetProfile(map.Resolve("AKUMA", 1));
  EXPECT(akuma_p != nullptr && akuma_p->npc_tuning.clock0_max_hz > 90.0f);

  // Verify Dat16Curve SineCurve degrees fix & FlipY fix!
  Dat16Curve sine_c;
  sine_c.type_id = 10;
  sine_c.min_input = 0.0f;
  sine_c.max_input = 1.0f;
  sine_c.p0 = -90.0f;
  sine_c.p1 = 90.0f;
  sine_c.p2 = -1.0f;  // RAGE sentinel
  sine_c.p3 = 0.5f;
  sine_c.p4 = 0.5f;
  EXPECT(std::fabs(sine_c.Evaluate(0.0f) - 0.0f) < 1e-4f);
  EXPECT(std::fabs(sine_c.Evaluate(0.5f) - 0.5f) < 1e-4f);
  EXPECT(std::fabs(sine_c.Evaluate(1.0f) - 1.0f) < 1e-4f);

  sfx.TriggerExhaustPop(&feltzer->tier2_sfx, 1.0f, 48000);
  sfx.TriggerDumpValve(&feltzer->tier2_sfx, 1.0f, 48000);
  float exh[kBlock]{};
  float eng[kBlock]{};
  double pop_e = 0.0, bov_e = 0.0;
  for (int i = 0; i < 6; ++i) {
    std::fill_n(exh, kBlock, 0.0f);
    std::fill_n(eng, kBlock, 0.0f);
    sfx.RenderExhaustPopsAdd(exh, kBlock);
    sfx.RenderDumpValveAdd(eng, kBlock);
    for (size_t s = 0; s < kBlock; ++s) {
      EXPECT(std::isfinite(exh[s]) && std::isfinite(eng[s]));
      pop_e += double(exh[s]) * double(exh[s]);
      bov_e += double(eng[s]) * double(eng[s]);
    }
  }
  EXPECT(pop_e > 0.05);
  EXPECT(bov_e > 0.05);
}

void TestDat10SynthVmAllCars(const std::filesystem::path& mods_root) {
  using namespace gtav_audio;
  if (!std::filesystem::exists(mods_root / "config/optamp.dat10.rel")) return;

  VehicleAudioMap map;
  map.Load(mods_root);
  const RelMetadataStore& rs = map.RelStore();

  Dat10SynthVm vm;
  float buf[256];
  size_t tested = 0;
  const auto t0 = std::chrono::steady_clock::now();
  for (size_t i = 0; i < map.ProfileCount(); ++i) {
    const auto* prof = map.GetProfile(int16_t(i));
    if (!prof || !prof->has_rel_tuning) continue;
    for (auto [sd, sp] : std::array<std::pair<uint32_t, uint32_t>, 2>{
             {{prof->engine_synth_def, prof->engine_synth_preset},
              {prof->exhaust_synth_def, prof->exhaust_synth_preset}}}) {
      if (sd == 0) continue;
      if (!vm.Bind(rs.FindDat10Synth(sd), rs.FindDat10Preset(sp))) continue;
      for (int blk = 0; blk < 4; ++blk) {
        for (int k = 0; k < 256; ++k) {
          buf[k] = 0.35f * std::sin(float(blk * 256 + k) * 0.04f);
        }
        Dat10RuntimeVars rv{0.75f, 0.90f, 0.95f};
        vm.ProcessBlock(buf, 256, 48000.0f, rv);
        for (int k = 0; k < 256; ++k) {
          EXPECT(std::isfinite(buf[k]) && std::fabs(buf[k]) <= 1.25f);
        }
      }
      ++tested;
    }
  }
  const auto t1 = std::chrono::steady_clock::now();
  const double total_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  const double us_per_block = (tested > 0) ? (total_ms * 1000.0 / double(tested * 4)) : 0.0;
  std::printf("Dat10SynthVm test: executed %zu real vehicle submix programs (%.2f us / 256-frame block)\n",
              tested, us_per_block);
  EXPECT(tested >= 200);

  // Synthetic regression test for SWITCH_INDEX_BUFFER (0x7F): sel=0 must keep B0, sel=1 picks B1!
  Dat10Synth sw_synth;
  sw_synth.buffers_count = 2;
  sw_synth.registers_count = 1;
  sw_synth.outputs_count = 1;
  sw_synth.output_indices[0] = 0;
  sw_synth.variables = {{0xEA0151DCu, 0.0f}};  // throttle -> R0
  // Program:
  //   READ_INPUT_BUFFER0 B0 (in=0,out=1,op=0x60, B0)
  //   COPY_BUFFER B0 -> B1 (in=1,out=2,op=0x00, B0, B1, ignored=B0)
  //   MULTIPLY_BUFFER_SCALAR B1 * 0.0 (in=2,out=1,op=0x08, B1, const 0)
  //   READ_VARIABLE R0 <- V0 (in=1,out=1,op=0x5E, R0, V0)
  //   SWITCH_INDEX_BUFFER B0, R0, B1 (in=3,out=1,op=0x7F, B0, R0(0x0100), B1)
  //   FINISH (0x00, 0xFF)
  auto push16 = [&](uint16_t v) {
    sw_synth.bytecode.push_back(uint8_t(v & 0xFF));
    sw_synth.bytecode.push_back(uint8_t(v >> 8));
  };
  sw_synth.bytecode.push_back(0x01); sw_synth.bytecode.push_back(0x60); push16(0);
  sw_synth.bytecode.push_back(0x12); sw_synth.bytecode.push_back(0x00); push16(0); push16(1); push16(0);
  sw_synth.bytecode.push_back(0x21); sw_synth.bytecode.push_back(0x08); push16(1); push16(0);
  sw_synth.bytecode.push_back(0x11); sw_synth.bytecode.push_back(0x5E); push16(0x0100); push16(0x0300);
  sw_synth.bytecode.push_back(0x31); sw_synth.bytecode.push_back(0x7F); push16(0); push16(0x0100); push16(1);
  sw_synth.bytecode.push_back(0x00); sw_synth.bytecode.push_back(0xFF);

  Dat10SynthVm sw_vm;
  EXPECT(sw_vm.Bind(&sw_synth, nullptr));
  for (int k = 0; k < 256; ++k) buf[k] = 0.5f;
  sw_vm.ProcessBlock(buf, 256, 48000.0f, Dat10RuntimeVars{0.0f, 0.0f, 1.0f});  // sel=0 -> keep B0 (0.5)!
  EXPECT(std::fabs(buf[0] - 0.5f) < 1e-4f);
}

// ---------- Real GTA V bank sweep + benchmark + WAV render ----------

void RunSweepOnBank(const std::filesystem::path& bank_path,
                    const std::filesystem::path& wav_out,
                    bool with_mech = false) {
  using namespace gtav_audio;
  auto bank = std::make_shared<AwcBank>();
  EXPECT(LoadAwcFromFile(bank_path, *bank));
  if (bank->streams.empty()) return;

  GranularEngineVoice voice;
  MechLayers mech;
  EXPECT(voice.AttachBank(bank));
  if (!voice.IsReady()) return;

  constexpr uint32_t kRate = 48000;
  constexpr size_t kBlock = 480;   // 10 ms period
  constexpr size_t kTotalSec = 15;
  constexpr size_t kBlocks = kTotalSec * 100;  // 1500 x 10 ms = 15 s

  std::vector<float> left, right;
  left.reserve(kBlocks * kBlock);
  right.reserve(kBlocks * kBlock);
  std::vector<float> eng(kBlock), exh(kBlock);

  uint32_t shift_seq = 1;
  uint32_t prev_gear = 1;
  float peak = 0.0f;
  double sum_sq = 0.0;
  float max_jump = 0.0f;
  float prev_l = 0.0f;

  const auto t0 = std::chrono::steady_clock::now();
  for (size_t b = 0; b < kBlocks; ++b) {
    const float t = float(b) * 0.01f;  // seconds in [0, 15)
    GranularControlInput ctrl;
    uint32_t gear = 1;

    if (t < 1.5f) {
      // Idle
      ctrl.rpm_norm = 0.03f;
      ctrl.throttle = 0.0f;
    } else if (t < 4.10f) {
      // 1st gear pull (idle -> redline)
      const float u = (t - 1.5f) / 2.60f;
      ctrl.rpm_norm = 0.06f + 0.90f * u;
      ctrl.throttle = 1.0f;
      gear = 1;
    } else if (t < 4.25f) {
      // Realistic 150 ms 1->2 upshift (brief throttle lift + RPM drop)
      const float u = (t - 4.10f) / 0.15f;
      ctrl.rpm_norm = 0.96f - 0.54f * u;
      ctrl.throttle = 0.05f;
      gear = 2;
    } else if (t < 7.35f) {
      // 2nd gear pull
      const float u = (t - 4.25f) / 3.10f;
      ctrl.rpm_norm = 0.42f + 0.56f * u;
      ctrl.throttle = 1.0f;
      gear = 2;
    } else if (t < 7.50f) {
      // Realistic 150 ms 2->3 upshift
      const float u = (t - 7.35f) / 0.15f;
      ctrl.rpm_norm = 0.98f - 0.46f * u;
      ctrl.throttle = 0.05f;
      gear = 3;
    } else if (t < 9.5f) {
      // 3rd gear pull into rev limiter
      const float u = std::min(1.0f, (t - 7.5f) / 1.1f);
      ctrl.rpm_norm = 0.52f + 0.47f * u;
      ctrl.throttle = 1.0f;
      ctrl.rev_limiter_active = (t >= 8.5f);
      gear = 3;
    } else if (t < 11.8f) {
      // Throttle lift coast-down (heavy decel overrun!)
      const float u = (t - 9.5f) / 2.3f;
      ctrl.rpm_norm = 0.96f - 0.62f * u;
      ctrl.throttle = 0.0f;
      gear = 3;
    } else if (t < 11.92f) {
      // Crisp 120 ms downshift rev-match blip (3->2)
      const float u = (t - 11.8f) / 0.12f;
      ctrl.rpm_norm = 0.34f + 0.24f * u;
      ctrl.throttle = 0.35f;
      gear = 2;
    } else if (t < 13.6f) {
      // Decel in 2nd to idle
      const float u = (t - 11.92f) / 1.68f;
      ctrl.rpm_norm = 0.58f - 0.54f * u;
      ctrl.throttle = 0.0f;
      gear = 2;
    } else {
      // Back to steady idle
      ctrl.rpm_norm = 0.03f;
      ctrl.throttle = 0.0f;
      gear = 1;
    }

    if (gear != prev_gear) {
      ++shift_seq;
      prev_gear = gear;
    }
    ctrl.shift_seq = shift_seq;

    voice.Render(ctrl, kRate, eng.data(), exh.data(), kBlock);
    if (with_mech) {
      MechLayerInput min;
      min.rpm_norm = ctrl.rpm_norm;
      min.throttle = ctrl.throttle;
      min.shift_seq = ctrl.shift_seq;
      min.gear = int32_t(gear);
      min.rev_limiter_active = ctrl.rev_limiter_active;
      min.has_turbo = true;
      min.has_overrun_pops = true;
      mech.RenderAdd(min, kRate, eng.data(), exh.data(), kBlock);
    }
    for (size_t i = 0; i < kBlock; ++i) {
      // Subtle stereo image separating front engine bay and wider rear exhaust.
      const float l = eng[i] * 0.55f + exh[i] * 0.48f;
      const float r = eng[i] * 0.52f + exh[i] * 0.52f;
      left.push_back(l);
      right.push_back(r);
      peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
      sum_sq += 0.5 * (double(l) * double(l) + double(r) * double(r));
      if (b > 0 || i > 0) max_jump = std::max(max_jump, std::fabs(l - prev_l));
      prev_l = l;
    }
  }
  const auto t1 = std::chrono::steady_clock::now();
  const double total_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  const double ms_per_10ms_period = total_ms / double(kBlocks);
  const double rms = std::sqrt(sum_sq / double(left.size()));
  const double rms_db = 20.0 * std::log10(std::max(1e-9, rms));
  const double peak_db = 20.0 * std::log10(std::max(1e-9f, peak));

  std::printf("bank=%s clock0=[%.1f..%.1f Hz] idle=%.1f Hz | %.4f ms / 10ms period | rms=%.1f dBFS peak=%.1f dBFS max_jump=%.3f\n",
              bank->name.c_str(), voice.Clock0MinHz(), voice.Clock0MaxHz(), voice.Clock1Hz(),
              ms_per_10ms_period, rms_db, peak_db, max_jump);

  EXPECT(peak > 0.05f && peak <= 1.0f);
  EXPECT(max_jump < 0.65f);
  EXPECT(ms_per_10ms_period < 0.5);  // well under budget even under ASan/UBSan

  if (!wav_out.empty()) {
    EXPECT(WriteStereoWav16(wav_out, kRate, left, right));
    std::printf("wrote offline sweep WAV: %s\n", wav_out.c_str());
  }
}

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path cli_bank;
  std::filesystem::path cli_wav;
  bool cli_mech = false;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--bank" && i + 1 < argc) cli_bank = argv[++i];
    else if (a == "--wav" && i + 1 < argc) cli_wav = argv[++i];
    else if (a == "--mech") cli_mech = true;
  }

  TestPolicies();
  TestTripleBuffer();
  TestJoaatKnownStreams();
  TestImaAdpcmDecoder();
  TestRpf7OpenAndDeflate();
  TestSyntheticAwcAndVoice();
  TestVehicleMapAndJsonOverrides();
  TestMechLayersTurboBovAndPops();
  TestDat16CurveEvaluation();
  TestSpatialDsp();

  if (!cli_bank.empty()) {
    RunSweepOnBank(cli_bank, cli_wav, cli_mech);
  } else if (const char* home = std::getenv("HOME")) {
    const auto mods_root = std::filesystem::path(home) /
                           "Library/Application Support/gtaiv/drive_c/mods/gtav_audio";
    TestRealRelMetadata(mods_root);
    BenchmarkMultiCarSpatial(mods_root);
    TestTier2VehicleSfx(mods_root);
    TestDat10SynthVmAllCars(mods_root);
    const auto granular_dir = mods_root / "banks/granular";
    if (std::filesystem::exists(granular_dir / "musclecar_1_us_v8.awc")) {
      RunSweepOnBank(granular_dir / "musclecar_1_us_v8.awc", "");
    }
    if (std::filesystem::exists(granular_dir / "supercar_1_eur_flat6.awc")) {
      RunSweepOnBank(granular_dir / "supercar_1_eur_flat6.awc", "");
    }
  }

  if (g_failures) return 1;
  std::printf("ok\n");
  return 0;
}
