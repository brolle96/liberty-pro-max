// Tier 2 non-engine GTA V vehicle SFX engine implementation.
#include "vehicle_sfx.h"

#include <algorithm>
#include <cmath>

namespace gtav_audio {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

inline float SampleLinear(const float* pcm, size_t len, double pos) {
  if (len == 0) return 0.0f;
  if (pos <= 0.0) return pcm[0];
  const size_t i0 = static_cast<size_t>(pos);
  if (i0 + 1 >= len) return pcm[len - 1];
  const float frac = static_cast<float>(pos - double(i0));
  return pcm[i0] + frac * (pcm[i0 + 1] - pcm[i0]);
}

}  // namespace

void VehicleSfxEngine::AttachResidentBank(std::shared_ptr<const AwcBank> bank) {
  bank_ = std::move(bank);
  Reset();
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
  door_event_open_cd_ = 0.0f;
  door_event_close_cd_ = 0.0f;
  door_cooldown_.fill(0.0f);
  spray_lp1_ = 0.0f;
  spray_lp2_ = 0.0f;
  squeal_phase_ = 0.0;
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

void VehicleSfxEngine::TriggerFromList(const std::vector<uint32_t>& ids, float gain, float pan,
                                       float pitch_jitter, uint32_t out_rate) {
  if (!bank_ || ids.empty() || gain <= 1e-4f || out_rate == 0) return;

  const uint32_t pick_idx = static_cast<uint32_t>(RandFloat() * float(ids.size())) %
                            static_cast<uint32_t>(ids.size());
  const AwcStreamData* st = bank_->FindStream(ids[pick_idx]);
  if (!st || st->pcm.empty() || st->sample_rate == 0) return;

  // Find a free voice or steal the oldest furthest-along voice.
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
  slot->active = true;
  ++trigger_count_;
}

void VehicleSfxEngine::SpawnMonoVoice(std::array<MonoEmitterVoice, kMaxEmitterVoices>& pool,
                                      uint32_t stream_id, float gain, int16_t pitch_cents,
                                      uint16_t pitch_var_cents, uint32_t out_rate) {
  if (!bank_ || stream_id == 0 || gain <= 1e-4f || out_rate == 0) return;
  const AwcStreamData* st = bank_->FindStream(stream_id);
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
  slot->active = true;
  ++trigger_count_;
}

void VehicleSfxEngine::TriggerDumpValve(const Tier2SfxBankRefs* refs, float gain, uint32_t out_rate) {
  if (!refs || gain <= 1e-4f) return;
  // Rockstar's dump_valve (0xB29DAB97) is a 2-track Multitrack: play all tracks layered together
  // with their exact Dat54 volume & pitch offsets (0 mB / 0 c + -400 mB / -600 c)!
  if (!refs->dump_valve_tracks.empty()) {
    for (const auto& tr : refs->dump_valve_tracks) {
      SpawnMonoVoice(eng_voices_, tr.stream_id29, 0.34f * gain * tr.gain,
                     tr.pitch_cents, tr.pitch_var_cents > 0 ? tr.pitch_var_cents : 60, out_rate);
    }
    return;
  }
  if (!refs->dump_valve.empty()) {
    const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(refs->dump_valve.size())) %
                         static_cast<uint32_t>(refs->dump_valve.size());
    SpawnMonoVoice(eng_voices_, refs->dump_valve[idx], 0.34f * gain,
                   refs->dump_pitch_cents, refs->dump_pitch_var_cents, out_rate);
  }
}

void VehicleSfxEngine::TriggerExhaustPop(const Tier2SfxBankRefs* refs, float gain, uint32_t out_rate) {
  if (!refs || refs->rev_limiter_pop.empty() || gain <= 1e-4f) return;
  const uint32_t idx = static_cast<uint32_t>(RandFloat() * float(refs->rev_limiter_pop.size())) %
                       static_cast<uint32_t>(refs->rev_limiter_pop.size());
  // Apply exact Rockstar Dat54 Pitch (+400 cents) & PitchVar (+-200 cents) so the tailpipe
  // pops snap cleanly like GTA V instead of playing 4 semitones low!
  SpawnMonoVoice(exh_voices_, refs->rev_limiter_pop[idx], 0.42f * gain,
                 refs->pop_pitch_cents, refs->pop_pitch_var_cents, out_rate);
}

void VehicleSfxEngine::RenderExhaustPopsAdd(float* exh_inout, size_t frames) {
  if (!exh_inout || frames == 0) return;
  for (auto& v : exh_voices_) {
    if (!v.active || !v.stream) continue;
    const float* pcm = v.stream->pcm.data();
    const size_t len = v.stream->pcm.size();
    for (size_t i = 0; i < frames; ++i) {
      if (v.read_pos >= double(len - 1)) {
        v.active = false;
        break;
      }
      exh_inout[i] += SampleLinear(pcm, len, v.read_pos) * v.gain;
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
      if (v.read_pos >= double(len - 1)) {
        v.active = false;
        break;
      }
      eng_inout[i] += SampleLinear(pcm, len, v.read_pos) * v.gain;
      v.read_pos += v.step;
    }
  }
}

void VehicleSfxEngine::TriggerDoorEvent(const Tier2SfxBankRefs* refs, uint8_t kind,
                                        float gain, uint32_t out_rate) {
  if (!refs || gain <= 1e-4f) return;
  // kind: 0 = door open, 1 = door close, 2 = boot/hood open, 3 = boot/hood close,
  //       bit 7 (0x80) = soft close flag.
  const bool is_soft = (kind & 0x80u) != 0u;
  const uint8_t base_kind = kind & 0x7Fu;
  const bool is_open = (base_kind == 0u || base_kind == 2u);
  const bool is_boot = (base_kind == 2u || base_kind == 3u);
  const float pan = is_boot ? 0.0f : -0.25f;

  if (is_open) {
    if (door_event_open_cd_ > 0.0f) return;
    door_event_open_cd_ = 0.26f;
    const auto& list = (is_boot && !refs->boot_open.empty()) ? refs->boot_open : refs->door_open;
    TriggerFromList(list, 0.34f * gain, pan, 0.04f, out_rate);
  } else {
    if (door_event_close_cd_ > 0.0f) return;
    door_event_close_cd_ = 0.26f;
    const auto& list = (is_boot && !refs->boot_close.empty()) ? refs->boot_close : refs->door_close;
    const float vol = is_soft ? 0.28f : 0.42f;
    TriggerFromList(list, vol * gain, pan, 0.05f, out_rate);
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
                                 bool enable_doors) {
  if (!l_inout || !r_inout || frames == 0 || sample_rate == 0) return;

  const float inv_rate = 1.0f / float(sample_rate);
  const float block_dt = float(frames) * inv_rate;
  const float gain = world.ShouldMuteGlobal() ? 0.0f : std::clamp(master_gain, 0.0f, 2.0f);

  susp_cooldown_ = std::max(0.0f, susp_cooldown_ - block_dt);
  handbrake_cooldown_ = std::max(0.0f, handbrake_cooldown_ - block_dt);
  door_event_open_cd_ = std::max(0.0f, door_event_open_cd_ - block_dt);
  door_event_close_cd_ = std::max(0.0f, door_event_close_cd_ - block_dt);
  for (float& cd : door_cooldown_) cd = std::max(0.0f, cd - block_dt);

  // Edge detection for player vehicle mechanical SFX.
  if (player.valid && gain > 1e-4f) {
    if (player.vehicle_handle != tracked_handle_) {
      // Entered a new vehicle: sync edge state without spurious triggers.
      tracked_handle_ = player.vehicle_handle;
      prev_door_mask_ = player.door_open_mask;
      prev_wheels_on_ground_ = player.wheels_on_ground;
      prev_handbrake_ = player.handbrake_on;
      prev_indicator_blink_ = player.indicator_blink_on;
      prev_susp_comp_ = player.susp_compression;
      airborne_sec_ = 0.0f;
    } else if (refs) {
      // 1. Door / boot open & slam transitions (gated until 008302A0/008303A0/00830560
      //    are replaced in the Phase B manifest pass so stock GTA IV door slams never double-fire).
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
              const auto& list = (is_boot_or_bonnet && !refs->boot_open.empty())
                                     ? refs->boot_open
                                     : refs->door_open;
              TriggerFromList(list, 0.36f * gain, pan, 0.04f, sample_rate);
            } else {
              const auto& list = (is_boot_or_bonnet && !refs->boot_close.empty())
                                     ? refs->boot_close
                                     : refs->door_close;
              TriggerFromList(list, 0.44f * gain, pan, 0.05f, sample_rate);
            }
          }
          prev_door_mask_ = player.door_open_mask;
        }
      } else {
        prev_door_mask_ = player.door_open_mask;
      }

      // 2. Airborne tracking -> jump landing thump!
      if (player.wheel_count > 0) {
        if (player.wheels_on_ground == 0) {
          airborne_sec_ += block_dt;
        } else {
          if (prev_wheels_on_ground_ == 0 && airborne_sec_ >= 0.18f) {
            const float strength = std::clamp(0.35f + airborne_sec_ * 0.45f, 0.35f, 0.72f);
            const auto& list = !refs->jump_land.empty() ? refs->jump_land : refs->susp_down;
            TriggerFromList(list, strength * gain, 0.0f, 0.06f, sample_rate);
          }
          airborne_sec_ = 0.0f;
        }
        prev_wheels_on_ground_ = player.wheels_on_ground;
      }

      // 3. Suspension compression bump thumps.
      const float susp_delta = player.susp_compression - prev_susp_comp_;
      prev_susp_comp_ = player.susp_compression;
      if (susp_cooldown_ <= 0.0f && std::fabs(susp_delta) > 0.28f) {
        const float amp = std::clamp(std::fabs(susp_delta) * 0.42f, 0.16f, 0.46f);
        if (susp_delta > 0.0f) {
          TriggerFromList(refs->susp_down, amp * gain, 0.0f, 0.07f, sample_rate);
        } else {
          TriggerFromList(refs->susp_up, amp * 0.85f * gain, 0.0f, 0.07f, sample_rate);
        }
        susp_cooldown_ = 0.16f;
      }

      // 4. Handbrake ratchet pull on rising edge.
      if (player.handbrake_on && !prev_handbrake_ && handbrake_cooldown_ <= 0.0f) {
        TriggerFromList(refs->handbrake, 0.28f * gain, 0.12f, 0.03f, sample_rate);
        handbrake_cooldown_ = 0.24f;
      }
      prev_handbrake_ = player.handbrake_on;

      // 5. Turn-signal / hazard cabin relay tick!
      if (player.indicator_active && player.indicator_blink_on != prev_indicator_blink_) {
        const auto& list = player.indicator_blink_on ? refs->indicator_on : refs->indicator_off;
        TriggerFromList(list, 0.14f * gain, -0.15f, 0.02f, sample_rate);
      }
      prev_indicator_blink_ = player.indicator_blink_on;
    }
  } else {
    tracked_handle_ = ~0u;
  }

  // Continuous wet-road tire spray & subtle brake squeal levels.
  const float speed_mps = std::fabs(player.drive_wheel_speed);
  const float wet_spray_level =
      (player.valid && player.wheels_on_ground > 0 && world.rain_wetness > 0.08f && speed_mps > 3.0f)
          ? (std::clamp((speed_mps - 3.0f) / 28.0f, 0.0f, 1.0f) *
             world.rain_wetness * 0.11f * gain)
          : 0.0f;

  const float brake_squeak_fac = refs ? std::max(0.0f, refs->brake_squeek_factor) : 0.0f;
  const float squeal_level =
      (player.valid && player.wheels_on_ground > 0 && brake_squeak_fac > 0.05f &&
       player.brake_pedal > 0.55f && speed_mps > 1.2f && speed_mps < 14.0f)
          ? ((player.brake_pedal - 0.55f) * 2.2f * std::min(1.0f, brake_squeak_fac) * 0.028f * gain)
          : 0.0f;

  const float spray_a1 = 1.0f - std::exp(-kTwoPi * 3600.0f * inv_rate);
  const float spray_a2 = 1.0f - std::exp(-kTwoPi * 900.0f * inv_rate);
  const float squeal_freq = 4200.0f + 750.0f * (speed_mps / 14.0f);

  for (size_t i = 0; i < frames; ++i) {
    float l = 0.0f;
    float r = 0.0f;

    // Mix active real GTA V one-shot waves from resident/vehicles.awc.
    for (OneShotVoice& v : voices_) {
      if (!v.active || !v.stream) continue;
      const size_t len = v.stream->pcm.size();
      if (v.read_pos >= double(len - 1)) {
        v.active = false;
        continue;
      }
      const float s = SampleLinear(v.stream->pcm.data(), len, v.read_pos);
      l += s * v.gain_l;
      r += s * v.gain_r;
      v.read_pos += v.step;
    }

    // Wet-road tire spray hiss (band-limited pink-ish noise in 900-3600 Hz).
    if (wet_spray_level > 1e-5f) {
      const float white = RandFloat() * 2.0f - 1.0f;
      spray_lp1_ += spray_a1 * (white - spray_lp1_);
      spray_lp2_ += spray_a2 * (spray_lp1_ - spray_lp2_);
      const float spray = (spray_lp1_ - spray_lp2_) * wet_spray_level;
      l += spray;
      r += spray;
    }

    // Subtle brake pad squeal on cars with BrakeSqueekFactor > 0.
    if (squeal_level > 1e-5f) {
      squeal_phase_ += double(kTwoPi * squeal_freq * inv_rate);
      if (squeal_phase_ > double(kTwoPi)) squeal_phase_ -= double(kTwoPi);
      const float sq = std::sin(float(squeal_phase_)) * squeal_level;
      l += sq;
      r += sq;
    }

    l_inout[i] += l;
    r_inout[i] += r;
  }
}

}  // namespace gtav_audio
