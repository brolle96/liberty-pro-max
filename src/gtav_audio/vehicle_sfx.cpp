// Tier 2 non-engine GTA V vehicle SFX engine implementation.
// Supports full Dat54 Multitrack + Randomized specs (Volume, Pitch, PitchVar, PreDelay, LPF, Attack),
// dedicated 3D emitter buses for exhaust pops & turbo BOV, interior vs exterior routing,
// optional resident/collision.awc 4-layer jump landings, and real looping GTA V brake squeal waves.
#include "vehicle_sfx.h"

#include <algorithm>
#include <cmath>

namespace gtav_audio {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
// Real seamless-looping GTA V car_brake_squeal (0xD479B4C4) waves in resident/vehicles.awc!
constexpr uint32_t kBrakeSquealStream0 = 233324054u;
constexpr uint32_t kBrakeSquealStream1 = 473602747u;

inline float SampleLinear(const float* pcm, size_t len, double pos) {
  if (len == 0) return 0.0f;
  if (pos <= 0.0) return pcm[0];
  const size_t i0 = static_cast<size_t>(pos);
  if (i0 + 1 >= len) return pcm[len - 1];
  const float frac = static_cast<float>(pos - double(i0));
  return pcm[i0] + frac * (pcm[i0 + 1] - pcm[i0]);
}

inline float SampleLinearLoop(const float* pcm, size_t len, double pos) {
  if (len == 0) return 0.0f;
  double p = std::fmod(pos, double(len));
  if (p < 0.0) p += double(len);
  const size_t i0 = static_cast<size_t>(p) % len;
  const size_t i1 = (i0 + 1u) % len;
  const float frac = static_cast<float>(p - std::floor(p));
  return pcm[i0] + frac * (pcm[i1] - pcm[i0]);
}

inline float ComputeLpfAlpha(uint16_t lpf_hz, uint32_t out_rate) {
  if (lpf_hz == 0 || out_rate == 0 || float(lpf_hz) >= float(out_rate) * 0.42f) return 1.0f;
  const float fc = std::clamp(float(lpf_hz), 120.0f, float(out_rate) * 0.42f);
  return 1.0f - std::exp(-kTwoPi * fc / float(out_rate));
}

}  // namespace

void VehicleSfxEngine::AttachResidentBank(std::shared_ptr<const AwcBank> bank) {
  bank_ = std::move(bank);
  Reset();
}

void VehicleSfxEngine::AttachCollisionBank(std::shared_ptr<const AwcBank> bank) {
  collision_bank_ = std::move(bank);
}

void VehicleSfxEngine::Reset() {
  for (auto& v : voices_) v = OneShotVoice{};
  for (auto& v : exh_voices_) v = MonoEmitterVoice{};
  for (auto& v : eng_voices_) v = MonoEmitterVoice{};
  tracked_handle_ = ~0u;
  prev_door_mask_ = 0;
  prev_wheels_on_ground_ = 4;
  prev_handbrake_ = false;
  prev_indicator_blink_ = false;
  prev_susp_comp_ = 0.0f;
  airborne_sec_ = 0.0f;
  susp_cooldown_ = 0.0f;
  handbrake_cooldown_ = 0.0f;
  door_event_open_cd_.fill(0.0f);
  door_event_close_cd_.fill(0.0f);
  door_cooldown_.fill(0.0f);
  spray_lp1_ = 0.0f;
  spray_lp2_ = 0.0f;
  squeal_pos0_ = 0.0;
  squeal_pos1_ = 0.0;
  squeal_env_ = 0.0f;
}

float VehicleSfxEngine::RandFloat() {
  rng_ = rng_ * 1664525u + 1013904223u;
  return float(rng_ >> 8) * (1.0f / 16777216.0f);
}

uint32_t VehicleSfxEngine::ActiveVoiceCount() const {
  uint32_t n = 0;
  for (const auto& v : voices_) {
    if (v.active) ++n;
  }
  for (const auto& v : exh_voices_) {
    if (v.active) ++n;
  }
  for (const auto& v : eng_voices_) {
    if (v.active) ++n;
  }
  return n;
}

const AwcStreamData* VehicleSfxEngine::LookupStream(uint32_t stream_id, bool from_collision) const {
  const AwcBank* b = from_collision ? collision_bank_.get() : bank_.get();
  if (!b) return nullptr;
  return b->FindStream(stream_id);
}

void VehicleSfxEngine::TriggerFromList(const std::vector<uint32_t>& ids, float gain, float pan,
                                       float pitch_jitter, uint32_t out_rate, bool interior) {
  if (!bank_ || ids.empty() || gain <= 1e-4f || out_rate == 0) return;

  const uint32_t pick_idx = static_cast<uint32_t>(RandFloat() * float(ids.size())) %
                            static_cast<uint32_t>(ids.size());
  const AwcStreamData* st = bank_->FindStream(ids[pick_idx]);
  if (!st || st->pcm.empty() || st->sample_rate == 0) return;

  OneShotVoice* slot = &voices_[0];
  for (auto& v : voices_) {
    if (!v.active) {
      slot = &v;
      break;
    }
    if (v.read_pos > slot->read_pos) slot = &v;
  }

  const float jitter = 1.0f + (RandFloat() * 2.0f - 1.0f) * pitch_jitter;
  const float p = std::clamp(pan, -1.0f, 1.0f);
  const float l_scale = std::sqrt(0.5f * (1.0f - p));
  const float r_scale = std::sqrt(0.5f * (1.0f + p));

  slot->stream = st;
  slot->read_pos = 0.0;
  slot->step = (double(st->sample_rate) / double(out_rate)) * double(jitter);
  slot->gain_l = gain * l_scale;
  slot->gain_r = gain * r_scale;
  slot->delay_samples = 0;
  slot->attack_samples = 0;
  slot->played_samples = 0;
  slot->lpf_alpha = 1.0f;
  slot->lpf_state = 0.0f;
  slot->interior = interior;
  slot->active = true;
  ++trigger_count_;
}

void VehicleSfxEngine::TriggerSpec(const Tier2SoundSpec& spec,
                                   const std::vector<uint32_t>& fallback_ids,
                                   float gain, float pan, uint32_t out_rate, bool interior) {
  if (gain <= 1e-4f || out_rate == 0) return;
  if (spec.empty()) {
    TriggerFromList(fallback_ids, gain, pan, 0.04f, out_rate, interior);
    return;
  }

  const float p = std::clamp(pan, -1.0f, 1.0f);
  const float l_scale = std::sqrt(0.5f * (1.0f - p));
  const float r_scale = std::sqrt(0.5f * (1.0f + p));

  // Every Multitrack layer plays simultaneously; within each layer, pick 1 Randomized variant!
  for (const auto& layer : spec.layers) {
    if (layer.variants.empty()) continue;
    const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(layer.variants.size())) %
                         static_cast<uint32_t>(layer.variants.size());
    const ResidentWaveEntry& e = layer.variants[idx];
    const AwcStreamData* st = LookupStream(e.stream_id29, e.from_collision_bank);
    if (!st || st->pcm.empty() || st->sample_rate == 0) continue;

    OneShotVoice* slot = &voices_[0];
    for (auto& v : voices_) {
      if (!v.active) {
        slot = &v;
        break;
      }
      if (v.read_pos > slot->read_pos) slot = &v;
    }

    const float pvar = float(e.pitch_var_cents);
    const float cents = float(e.pitch_cents) + (RandFloat() * 2.0f - 1.0f) * pvar;
    const float pitch_ratio = std::pow(2.0f, std::clamp(cents, -2400.0f, 2400.0f) / 1200.0f);
    const float eff_gain = gain * std::clamp(e.gain, 0.05f, 2.5f);

    slot->stream = st;
    slot->read_pos = 0.0;
    slot->step = (double(st->sample_rate) / double(out_rate)) * double(pitch_ratio);
    slot->gain_l = eff_gain * l_scale;
    slot->gain_r = eff_gain * r_scale;
    slot->delay_samples = (uint32_t(e.pre_delay_ms) * out_rate) / 1000u;
    slot->attack_samples = (uint32_t(e.attack_ms) * out_rate) / 1000u;
    slot->played_samples = 0;
    slot->lpf_alpha = ComputeLpfAlpha(e.lpf_hz, out_rate);
    slot->lpf_state = 0.0f;
    slot->interior = interior;
    slot->active = true;
    ++trigger_count_;
  }
}

void VehicleSfxEngine::SpawnMonoVoice(std::array<MonoEmitterVoice, kMaxEmitterVoices>& pool,
                                      uint32_t stream_id, bool from_collision, float gain,
                                      int16_t pitch_cents, uint16_t pitch_var_cents,
                                      uint16_t pre_delay_ms, uint16_t lpf_hz,
                                      uint16_t attack_ms, uint32_t out_rate) {
  if (stream_id == 0 || gain <= 1e-4f || out_rate == 0) return;
  const AwcStreamData* st = LookupStream(stream_id, from_collision);
  if (!st || st->pcm.empty() || st->sample_rate == 0) return;

  MonoEmitterVoice* slot = &pool[0];
  for (auto& v : pool) {
    if (!v.active) {
      slot = &v;
      break;
    }
    if (v.read_pos > slot->read_pos) slot = &v;
  }

  const float cents = float(pitch_cents) + (RandFloat() * 2.0f - 1.0f) * float(pitch_var_cents);
  const float pitch_ratio = std::pow(2.0f, std::clamp(cents, -2400.0f, 2400.0f) / 1200.0f);
  slot->stream = st;
  slot->read_pos = 0.0;
  slot->step = (double(st->sample_rate) / double(out_rate)) * double(pitch_ratio);
  slot->gain = gain;
  slot->delay_samples = (uint32_t(pre_delay_ms) * out_rate) / 1000u;
  slot->attack_samples = (uint32_t(attack_ms) * out_rate) / 1000u;
  slot->played_samples = 0;
  slot->lpf_alpha = ComputeLpfAlpha(lpf_hz, out_rate);
  slot->lpf_state = 0.0f;
  slot->active = true;
  ++trigger_count_;
}

void VehicleSfxEngine::TriggerDumpValve(const Tier2SfxBankRefs* refs, float gain, uint32_t out_rate) {
  if (!refs || gain <= 1e-4f) return;
  // Rockstar's dump_valve (0xB29DAB97 & tuner 0xA0787F0C) is a 2-track Multitrack with
  // exact Dat54 volume, pitch (0 c / -600 c), PreDelay (120 ms on track 2), and tuner LPF (1200 Hz)!
  if (!refs->dump_valve_spec.empty()) {
    for (const auto& layer : refs->dump_valve_spec.layers) {
      if (layer.variants.empty()) continue;
      const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(layer.variants.size())) %
                           static_cast<uint32_t>(layer.variants.size());
      const ResidentWaveEntry& tr = layer.variants[idx];
      SpawnMonoVoice(eng_voices_, tr.stream_id29, tr.from_collision_bank, 0.34f * gain * tr.gain,
                     tr.pitch_cents, tr.pitch_var_cents, tr.pre_delay_ms, tr.lpf_hz,
                     tr.attack_ms, out_rate);
    }
    return;
  }
  if (!refs->dump_valve_tracks.empty()) {
    for (const auto& tr : refs->dump_valve_tracks) {
      SpawnMonoVoice(eng_voices_, tr.stream_id29, tr.from_collision_bank, 0.34f * gain * tr.gain,
                     tr.pitch_cents, tr.pitch_var_cents, tr.pre_delay_ms, tr.lpf_hz,
                     tr.attack_ms, out_rate);
    }
    return;
  }
  if (!refs->dump_valve.empty()) {
    const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(refs->dump_valve.size())) %
                         static_cast<uint32_t>(refs->dump_valve.size());
    SpawnMonoVoice(eng_voices_, refs->dump_valve[idx], false, 0.34f * gain,
                   refs->dump_pitch_cents, refs->dump_pitch_var_cents, 0, 0, 0, out_rate);
  }
}

void VehicleSfxEngine::TriggerExhaustPop(const Tier2SfxBankRefs* refs, float gain, uint32_t out_rate) {
  if (!refs || gain <= 1e-4f) return;
  if (!refs->pop_spec.empty()) {
    for (const auto& layer : refs->pop_spec.layers) {
      if (layer.variants.empty()) continue;
      const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(layer.variants.size())) %
                           static_cast<uint32_t>(layer.variants.size());
      const ResidentWaveEntry& e = layer.variants[idx];
      SpawnMonoVoice(exh_voices_, e.stream_id29, e.from_collision_bank, 0.42f * gain * e.gain,
                     e.pitch_cents, e.pitch_var_cents, e.pre_delay_ms, e.lpf_hz,
                     e.attack_ms, out_rate);
    }
    return;
  }
  if (refs->rev_limiter_pop.empty()) return;
  const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(refs->rev_limiter_pop.size())) %
                       static_cast<uint32_t>(refs->rev_limiter_pop.size());
  SpawnMonoVoice(exh_voices_, refs->rev_limiter_pop[idx], false, 0.42f * gain,
                 refs->pop_pitch_cents, refs->pop_pitch_var_cents, 0, 0, 0, out_rate);
}

void VehicleSfxEngine::RenderExhaustPopsAdd(float* exh_inout, size_t frames) {
  if (!exh_inout || frames == 0) return;
  for (auto& v : exh_voices_) {
    if (!v.active || !v.stream) continue;
    const float* pcm = v.stream->pcm.data();
    const size_t len = v.stream->pcm.size();
    for (size_t i = 0; i < frames; ++i) {
      if (v.delay_samples > 0) {
        --v.delay_samples;
        continue;
      }
      if (v.read_pos >= double(len - 1)) {
        v.active = false;
        break;
      }
      float s = SampleLinear(pcm, len, v.read_pos);
      if (v.lpf_alpha < 0.999f) {
        v.lpf_state += (s - v.lpf_state) * v.lpf_alpha;
        s = v.lpf_state;
      }
      if (v.attack_samples > 0 && v.played_samples < v.attack_samples) {
        s *= float(v.played_samples) / float(v.attack_samples);
      }
      ++v.played_samples;
      exh_inout[i] += s * v.gain;
      v.read_pos += v.step;
    }
  }
}

void VehicleSfxEngine::RenderDumpValveAdd(float* eng_inout, size_t frames) {
  if (!eng_inout || frames == 0) return;
  for (auto& v : eng_voices_) {
    if (!v.active || !v.stream) continue;
    const float* pcm = v.stream->pcm.data();
    const size_t len = v.stream->pcm.size();
    for (size_t i = 0; i < frames; ++i) {
      if (v.delay_samples > 0) {
        --v.delay_samples;
        continue;
      }
      if (v.read_pos >= double(len - 1)) {
        v.active = false;
        break;
      }
      float s = SampleLinear(pcm, len, v.read_pos);
      if (v.lpf_alpha < 0.999f) {
        v.lpf_state += (s - v.lpf_state) * v.lpf_alpha;
        s = v.lpf_state;
      }
      if (v.attack_samples > 0 && v.played_samples < v.attack_samples) {
        s *= float(v.played_samples) / float(v.attack_samples);
      }
      ++v.played_samples;
      eng_inout[i] += s * v.gain;
      v.read_pos += v.step;
    }
  }
}

void VehicleSfxEngine::TriggerDoorEvent(const Tier2SfxBankRefs* refs, uint8_t kind,
                                        float gain, uint32_t out_rate, float pan,
                                        uint8_t door_slot) {
  if (!refs || gain <= 1e-4f) return;
  // kind: 0 = door open, 1 = door close, 2 = boot/hood open, 3 = boot/hood close,
  //       bit 7 (0x80) = soft close flag.
  const bool is_soft = (kind & 0x80u) != 0u;
  const uint8_t base_kind = kind & 0x7Fu;
  const bool is_open = (base_kind == 0u || base_kind == 2u);
  const bool is_boot = (base_kind == 2u || base_kind == 3u);
  const size_t slot_i = size_t(door_slot % 6u);
  const float eff_pan = is_boot ? 0.0f : std::clamp(pan, -0.85f, 0.85f);

  if (is_open) {
    if (door_event_open_cd_[slot_i] > 0.0f) return;
    door_event_open_cd_[slot_i] = 0.24f;
    const Tier2SoundSpec& spec =
        (is_boot && !refs->boot_open_spec.empty()) ? refs->boot_open_spec : refs->door_open_spec;
    const auto& fb = (is_boot && !refs->boot_open.empty()) ? refs->boot_open : refs->door_open;
    TriggerSpec(spec, fb, 0.36f * gain, eff_pan, out_rate, false);
  } else {
    if (door_event_close_cd_[slot_i] > 0.0f) return;
    door_event_close_cd_[slot_i] = 0.24f;
    const Tier2SoundSpec& spec =
        (is_boot && !refs->boot_close_spec.empty()) ? refs->boot_close_spec : refs->door_close_spec;
    const auto& fb = (is_boot && !refs->boot_close.empty()) ? refs->boot_close : refs->door_close;
    const float vol = is_soft ? 0.28f : 0.42f;
    TriggerSpec(spec, fb, vol * gain, eff_pan, out_rate, false);
  }
}

void VehicleSfxEngine::RenderAdd(const VehicleTelemetry& player,
                                 const WorldAudioState& world,
                                 const Tier2SfxBankRefs* refs,
                                 float master_gain,
                                 uint32_t sample_rate,
                                 float* l_inout,
                                 float* r_inout,
                                 size_t frames,
                                 bool enable_doors,
                                 float* int_l_inout,
                                 float* int_r_inout) {
  if (!l_inout || !r_inout || frames == 0 || sample_rate == 0) return;
  float* out_int_l = int_l_inout ? int_l_inout : l_inout;
  float* out_int_r = int_r_inout ? int_r_inout : r_inout;

  const float inv_rate = 1.0f / float(sample_rate);
  const float block_dt = float(frames) * inv_rate;
  const float gain = world.ShouldMuteGlobal() ? 0.0f : std::clamp(master_gain, 0.0f, 2.0f);

  susp_cooldown_ = std::max(0.0f, susp_cooldown_ - block_dt);
  handbrake_cooldown_ = std::max(0.0f, handbrake_cooldown_ - block_dt);
  for (float& cd : door_event_open_cd_) cd = std::max(0.0f, cd - block_dt);
  for (float& cd : door_event_close_cd_) cd = std::max(0.0f, cd - block_dt);
  for (float& cd : door_cooldown_) cd = std::max(0.0f, cd - block_dt);

  // Edge detection for player vehicle mechanical SFX.
  if (player.valid && gain > 1e-4f) {
    if (player.vehicle_handle != tracked_handle_) {
      tracked_handle_ = player.vehicle_handle;
      prev_door_mask_ = player.door_open_mask;
      prev_wheels_on_ground_ = player.wheels_on_ground;
      prev_handbrake_ = player.handbrake_on;
      prev_indicator_blink_ = player.indicator_blink_on;
      prev_susp_comp_ = player.susp_compression;
      airborne_sec_ = 0.0f;
    } else if (refs) {
      // 1. Door / boot open & slam transitions (only when enable_doors=true; in-game Phase B uses
      //    TriggerDoorEvent from 0x008302A0/0x008303A0).
      if (enable_doors) {
        const uint8_t diff = static_cast<uint8_t>(player.door_open_mask ^ prev_door_mask_);
        if (diff != 0) {
          for (uint8_t bit = 0; bit < 6; ++bit) {
            if ((diff & (1u << bit)) == 0) continue;
            if (door_cooldown_[bit] > 0.0f) continue;
            door_cooldown_[bit] = 0.28f;
            const bool opened = (player.door_open_mask & (1u << bit)) != 0;
            const bool is_boot_or_bonnet = (bit >= 4);
            const float pan = (bit == 0 || bit == 2) ? -0.35f : (bit == 1 || bit == 3) ? 0.35f : 0.0f;
            if (opened) {
              const auto& spec = (is_boot_or_bonnet && !refs->boot_open_spec.empty())
                                     ? refs->boot_open_spec : refs->door_open_spec;
              const auto& fb = (is_boot_or_bonnet && !refs->boot_open.empty())
                                   ? refs->boot_open : refs->door_open;
              TriggerSpec(spec, fb, 0.36f * gain, pan, sample_rate, false);
            } else {
              const auto& spec = (is_boot_or_bonnet && !refs->boot_close_spec.empty())
                                     ? refs->boot_close_spec : refs->door_close_spec;
              const auto& fb = (is_boot_or_bonnet && !refs->boot_close.empty())
                                   ? refs->boot_close : refs->door_close;
              TriggerSpec(spec, fb, 0.44f * gain, pan, sample_rate, false);
            }
          }
          prev_door_mask_ = player.door_open_mask;
        }
      } else {
        prev_door_mask_ = player.door_open_mask;
      }

      // 2. Airborne tracking -> authentic 4-layer GTA V jump landing thump!
      //    Sets susp_cooldown_ so landing never double-fires with susp_down on the same block!
      if (player.wheel_count > 0) {
        if (player.wheels_on_ground == 0) {
          airborne_sec_ += block_dt;
        } else {
          if (prev_wheels_on_ground_ == 0 && airborne_sec_ >= 0.18f) {
            const float strength = std::clamp(0.32f + airborne_sec_ * 0.38f, 0.32f, 0.65f);
            const auto& spec = !refs->jump_land_spec.empty() ? refs->jump_land_spec : refs->susp_down_spec;
            const auto& fb = !refs->jump_land.empty() ? refs->jump_land : refs->susp_down;
            TriggerSpec(spec, fb, strength * gain, 0.0f, sample_rate, false);
            susp_cooldown_ = 0.25f;
          }
          airborne_sec_ = 0.0f;
        }
        prev_wheels_on_ground_ = player.wheels_on_ground;
      }

      // 3. Suspension compression bump thumps (using true physics-step CWheel +0x70 - +0x74 delta,
      //    FPS-independent and capturing single-wheel curb hits!).
      const float susp_delta = player.susp_compression;
      prev_susp_comp_ = player.susp_compression;
      if (susp_cooldown_ <= 0.0f && std::fabs(susp_delta) > 0.055f) {
        const float amp = std::clamp(std::fabs(susp_delta) * 1.45f, 0.14f, 0.38f);
        if (susp_delta > 0.0f) {
          TriggerSpec(refs->susp_down_spec, refs->susp_down, amp * gain, 0.0f, sample_rate, false);
        } else {
          TriggerSpec(refs->susp_up_spec, refs->susp_up, amp * 0.85f * gain, 0.0f, sample_rate, false);
        }
        susp_cooldown_ = 0.18f;
      }

      // 4. Handbrake ratchet pull on rising edge (interior cabin bus, calibrated -13 dB vs doors!).
      if (player.handbrake_on && !prev_handbrake_ && handbrake_cooldown_ <= 0.0f) {
        TriggerSpec(refs->handbrake_spec, refs->handbrake, 0.12f * gain, 0.12f, sample_rate, true);
        handbrake_cooldown_ = 0.24f;
      }
      prev_handbrake_ = player.handbrake_on;

      // 5. Turn-signal / hazard cabin relay tick-tock (interior cabin bus, crisp audible level,
      //    distinct on/off relay waves!).
      if (player.indicator_active && player.indicator_blink_on != prev_indicator_blink_) {
        const auto& spec = player.indicator_blink_on ? refs->indicator_on_spec : refs->indicator_off_spec;
        const auto& fb = player.indicator_blink_on ? refs->indicator_on : refs->indicator_off;
        TriggerSpec(spec, fb, 0.55f * gain, -0.12f, sample_rate, true);
      }
      prev_indicator_blink_ = player.indicator_blink_on;
    }
  } else {
    tracked_handle_ = ~0u;
  }

  // True horizontal ground speed (falling back to drive_wheel_speed only if vel is zeroed in tests).
  const float horiz_vel = std::hypot(player.vel.x, player.vel.y);
  const float speed_mps = (horiz_vel > 0.05f) ? horiz_vel : std::fabs(player.drive_wheel_speed);

  const float wet_spray_level =
      (player.valid && player.wheels_on_ground > 0 && world.rain_wetness > 0.08f && speed_mps > 3.0f)
          ? (std::clamp((speed_mps - 3.0f) / 28.0f, 0.0f, 1.0f) *
             world.rain_wetness * 0.09f * gain)
          : 0.0f;

  // Real seamless-looping GTA V car_brake_squeal waves from resident/vehicles.awc (zero sine beeps!).
  const AwcStreamData* sq0 = bank_ ? bank_->FindStream(kBrakeSquealStream0) : nullptr;
  const AwcStreamData* sq1 = bank_ ? bank_->FindStream(kBrakeSquealStream1) : nullptr;
  const float brake_squeak_fac = refs ? std::max(0.0f, refs->brake_squeek_factor) : 0.0f;
  const float squeal_target =
      (sq0 && !sq0->pcm.empty() && player.valid && player.wheels_on_ground > 0 &&
       brake_squeak_fac > 0.05f && player.brake_pedal > 0.55f && speed_mps > 1.2f && speed_mps < 14.0f)
          ? ((player.brake_pedal - 0.55f) * 2.2f * std::min(1.5f, brake_squeak_fac) * 0.075f * gain)
          : 0.0f;

  const float spray_a1 = 1.0f - std::exp(-kTwoPi * 3600.0f * inv_rate);
  const float spray_a2 = 1.0f - std::exp(-kTwoPi * 900.0f * inv_rate);
  const float sq_alpha = 1.0f - std::exp(-inv_rate / 0.035f);
  const double sq_step0 = (sq0 && sq0->sample_rate > 0)
                              ? (double(sq0->sample_rate) / double(sample_rate)) * (0.94 + 0.10 * (speed_mps / 14.0))
                              : 0.0;
  const double sq_step1 = (sq1 && sq1->sample_rate > 0)
                              ? (double(sq1->sample_rate) / double(sample_rate)) * (0.97 + 0.08 * (speed_mps / 14.0))
                              : 0.0;

  for (size_t i = 0; i < frames; ++i) {
    float ext_l = 0.0f;
    float ext_r = 0.0f;
    float int_l = 0.0f;
    float int_r = 0.0f;

    // Mix active one-shot resident/vehicles.awc & collision.awc voices.
    for (auto& v : voices_) {
      if (!v.active || !v.stream) continue;
      if (v.delay_samples > 0) {
        --v.delay_samples;
        continue;
      }
      const size_t len = v.stream->pcm.size();
      if (v.read_pos >= double(len - 1)) {
        v.active = false;
        continue;
      }
      float s = SampleLinear(v.stream->pcm.data(), len, v.read_pos);
      if (v.lpf_alpha < 0.999f) {
        v.lpf_state += (s - v.lpf_state) * v.lpf_alpha;
        s = v.lpf_state;
      }
      if (v.attack_samples > 0 && v.played_samples < v.attack_samples) {
        s *= float(v.played_samples) / float(v.attack_samples);
      }
      ++v.played_samples;
      if (v.interior) {
        int_l += s * v.gain_l;
        int_r += s * v.gain_r;
      } else {
        ext_l += s * v.gain_l;
        ext_r += s * v.gain_r;
      }
      v.read_pos += v.step;
    }

    // Wet-road tire water spray (band-limited 900-3600 Hz noise).
    if (wet_spray_level > 1e-5f) {
      const float white = RandFloat() * 2.0f - 1.0f;
      spray_lp1_ += (white - spray_lp1_) * spray_a1;
      spray_lp2_ += (spray_lp1_ - spray_lp2_) * spray_a2;
      const float bp = (spray_lp1_ - spray_lp2_) * wet_spray_level;
      ext_l += bp;
      ext_r += bp * 0.96f;
    }

    // Real looping GTA V brake squeal (smoothly faded in/out over 35 ms).
    squeal_env_ += (squeal_target - squeal_env_) * sq_alpha;
    if (squeal_env_ > 1e-5f && sq0 && !sq0->pcm.empty()) {
      float sq = SampleLinearLoop(sq0->pcm.data(), sq0->pcm.size(), squeal_pos0_);
      squeal_pos0_ += sq_step0;
      if (sq1 && !sq1->pcm.empty()) {
        sq = 0.55f * sq + 0.45f * SampleLinearLoop(sq1->pcm.data(), sq1->pcm.size(), squeal_pos1_);
        squeal_pos1_ += sq_step1;
      }
      ext_l += sq * squeal_env_;
      ext_r += sq * squeal_env_;
    }

    l_inout[i] += ext_l;
    r_inout[i] += ext_r;
    out_int_l[i] += int_l;
    out_int_r[i] += int_r;
  }
}

}  // namespace gtav_audio
