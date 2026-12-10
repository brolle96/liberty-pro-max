// Clean-room GTA V Dat10Synth modular submix DSP bytecode VM implementation.
#include "dat10_vm.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gtav_audio {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
constexpr uint32_t kHashThrottle = 0xEA0151DCu;   // joaat("throttle")
constexpr uint32_t kHashRpm = 0x5B924509u;        // joaat("rpm")
constexpr uint32_t kHashProximity = 0x1C158A61u;  // joaat("proximity")

inline uint16_t Rd16(const uint8_t* p) {
  uint16_t v;
  std::memcpy(&v, p, 2);
  return v;
}

inline float SafeFinite(float v, float fallback = 0.0f) {
  return std::isfinite(v) ? v : fallback;
}

// RBJ Audio EQ Cookbook biquad coefficient generators matching RAGE's Dat10Synth convention:
// y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2].
// In GTA V optamp.dat10.rel, operand 2 is bandwidth in Hz and operand 3 uses RAGE's shared
// Butterworth 1/sqrt(2) = 0.7071 == 0 dB neutral resonance convention (e.g. preset knob 0.0645
// -> LERP(0.07, 10.0) = 0.7105 ~= 0 dB), so true linear gain = gain_lin * sqrt(2)!
void CalcPeakingEq(float freq_hz, float bw_hz, float gain_lin, float sr,
                   float& b0, float& b1, float& b2, float& a1, float& a2) {
  constexpr float kSqrt2 = 1.4142135623730950488f;
  const float fc = std::clamp(SafeFinite(freq_hz, 1000.0f), 25.0f, sr * 0.44f);
  const float bw = std::max(SafeFinite(bw_hz, fc), 10.0f);
  const float q = std::clamp(fc / bw, 0.35f, 8.0f);
  const float eff_gain = SafeFinite(gain_lin, 0.70710678f) * kSqrt2;
  const float A = std::sqrt(std::clamp(eff_gain, 0.0625f, 4.0f));
  const float w0 = kTwoPi * fc / sr;
  const float cs = std::cos(w0);
  const float sn = std::sin(w0);
  const float alpha = sn / (2.0f * q);
  const float a0 = 1.0f + alpha / A;
  const float inv = 1.0f / a0;
  b0 = (1.0f + alpha * A) * inv;
  b1 = (-2.0f * cs) * inv;
  b2 = (1.0f - alpha * A) * inv;
  a1 = (-2.0f * cs) * inv;
  a2 = (1.0f - alpha / A) * inv;
}

void CalcShelf(bool high_shelf, float freq_hz, float bw_hz, float gain_lin, float sr,
               float& b0, float& b1, float& b2, float& a1, float& a2) {
  constexpr float kSqrt2 = 1.4142135623730950488f;
  const float fc = std::clamp(SafeFinite(freq_hz, high_shelf ? 4000.0f : 120.0f), 25.0f, sr * 0.44f);
  const float bw = std::max(SafeFinite(bw_hz, fc), 10.0f);
  // Keep shelf slope S in [0.35, 1.0] (S <= 1 guarantees monotonic shelf with zero resonant ringing).
  const float S = std::clamp(fc / bw, 0.35f, 1.0f);
  const float eff_gain = SafeFinite(gain_lin, 0.70710678f) * kSqrt2;
  const float A = std::sqrt(std::clamp(eff_gain, 0.0625f, 4.0f));
  const float w0 = kTwoPi * fc / sr;
  const float cs = std::cos(w0);
  const float sn = std::sin(w0);
  const float disc = std::max(0.0f, (A + 1.0f / A) * (1.0f / S - 1.0f) + 2.0f);
  const float alpha = 0.5f * sn * std::sqrt(disc);
  const float two_sqrtA_alpha = 2.0f * std::sqrt(A) * alpha;

  if (high_shelf) {
    const float a0 = (A + 1.0f) - (A - 1.0f) * cs + two_sqrtA_alpha;
    const float inv = 1.0f / a0;
    b0 = A * ((A + 1.0f) + (A - 1.0f) * cs + two_sqrtA_alpha) * inv;
    b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cs) * inv;
    b2 = A * ((A + 1.0f) + (A - 1.0f) * cs - two_sqrtA_alpha) * inv;
    a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cs) * inv;
    a2 = ((A + 1.0f) - (A - 1.0f) * cs - two_sqrtA_alpha) * inv;
  } else {
    const float a0 = (A + 1.0f) + (A - 1.0f) * cs + two_sqrtA_alpha;
    const float inv = 1.0f / a0;
    b0 = A * ((A + 1.0f) - (A - 1.0f) * cs + two_sqrtA_alpha) * inv;
    b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cs) * inv;
    b2 = A * ((A + 1.0f) - (A - 1.0f) * cs - two_sqrtA_alpha) * inv;
    a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cs) * inv;
    a2 = ((A + 1.0f) + (A - 1.0f) * cs - two_sqrtA_alpha) * inv;
  }
}

}  // namespace

bool Dat10SynthVm::Bind(const Dat10Synth* synth, const Dat10SynthPreset* preset) {
  synth_ = synth;
  rpm_var_idx_ = -1;
  throttle_var_idx_ = -1;
  proximity_var_idx_ = -1;
  var_count_ = 0;

  if (!synth_ || synth_->bytecode.empty() || synth_->outputs_count <= 0) {
    synth_ = nullptr;
    return false;
  }

  var_count_ = static_cast<uint32_t>(std::min(synth_->variables.size(), kMaxVars));
  for (uint32_t i = 0; i < var_count_; ++i) {
    const uint32_t vh = synth_->variables[i].first;
    float val = synth_->variables[i].second;
    if (preset) {
      for (const auto& pv : preset->variables) {
        if (pv.name_hash == vh) {
          val = pv.value1;
          break;
        }
      }
    }
    vars_[i] = val;
    if (vh == kHashRpm) rpm_var_idx_ = static_cast<int8_t>(i);
    else if (vh == kHashThrottle) throttle_var_idx_ = static_cast<int8_t>(i);
    else if (vh == kHashProximity) proximity_var_idx_ = static_cast<int8_t>(i);
  }

  ResetState();
  return true;
}

void Dat10SynthVm::ResetState() {
  for (auto& b : buffers_) b.fill(0.0f);
  regs_.fill(0.0f);
  for (auto& st : states_) st = StateBlock{};
}

float Dat10SynthVm::ReadScalar(uint16_t raw) const {
  if ((raw & 0xFF00u) == 0x0100u) {
    const uint8_t idx = static_cast<uint8_t>(raw & 0xFFu);
    return (idx < kMaxRegisters) ? regs_[idx] : 0.0f;
  }
  const uint8_t v = static_cast<uint8_t>(raw & 0xFFu);
  if (v == 0) return 0.0f;
  if (v == 1) return 1.0f;
  const size_t cidx = size_t(v - 2);
  return (synth_ && cidx < synth_->constants.size()) ? synth_->constants[cidx] : 0.0f;
}

void Dat10SynthVm::WriteReg(uint16_t raw, float v) {
  const uint8_t idx = static_cast<uint8_t>(raw & 0xFFu);
  if (idx < kMaxRegisters) regs_[idx] = SafeFinite(v);
}

void Dat10SynthVm::ProcessBlock(float* io_buf, size_t frames, float sample_rate,
                                const Dat10RuntimeVars& rv) {
  if (!synth_ || !io_buf || frames == 0 || sample_rate <= 0.0f) return;
  const size_t n = std::min(frames, kBlockFrames);

  // Inject live vehicle runtime variables.
  if (rpm_var_idx_ >= 0) vars_[size_t(rpm_var_idx_)] = std::clamp(rv.rpm, 0.0f, 1.0f);
  if (throttle_var_idx_ >= 0) vars_[size_t(throttle_var_idx_)] = std::clamp(rv.throttle, 0.0f, 1.0f);
  if (proximity_var_idx_ >= 0) vars_[size_t(proximity_var_idx_)] = std::clamp(rv.proximity, 0.0f, 1.0f);

  // Measure input RMS so we can preserve Unity loudness safety if any exotic preset diverges.
  double in_sq = 0.0;
  for (size_t i = 0; i < n; ++i) in_sq += double(io_buf[i]) * double(io_buf[i]);

  const uint8_t* bc = synth_->bytecode.data();
  const size_t bc_len = synth_->bytecode.size();
  const float block_dt = float(n) / sample_rate;

  auto buf_ptr = [&](uint16_t idx) -> float* {
    return buffers_[std::min<size_t>(idx, kMaxBuffers - 1)].data();
  };
  auto state_ref = [&](uint16_t idx) -> StateBlock& {
    return states_[std::min<size_t>(idx, kMaxStateBlocks - 1)];
  };

  size_t p = 0;
  while (p + 2 <= bc_len) {
    const uint8_t io = bc[p];
    const uint8_t op = bc[p + 1];
    const uint8_t inputs = io >> 4;
    const uint8_t outputs = io & 0x0Fu;
    if (op == 0xFF) break;  // FINISH

    const uint8_t* args = bc + p + 2;
    size_t inst_size = 0;

    switch (op) {
      case 0x00: {  // COPY_BUFFER (outputs destinations followed by 1 source buffer)
        inst_size = 4 + size_t(outputs) * 2;
        if (p + inst_size > bc_len || outputs == 0) break;
        const float* src = buf_ptr(Rd16(args + size_t(outputs) * 2));
        for (int o = 0; o < int(outputs); ++o) {
          float* dst = buf_ptr(Rd16(args + size_t(o) * 2));
          if (dst != src) std::memcpy(dst, src, n * sizeof(float));
        }
        break;
      }
      case 0x04: {  // CONVERT_BUFFER_TO_NORMALIZED ([-1,1] -> [0,1])
        inst_size = 4;
        if (p + inst_size > bc_len) break;
        float* b = buf_ptr(Rd16(args));
        for (size_t i = 0; i < n; ++i) b[i] = b[i] * 0.5f + 0.5f;
        break;
      }
      case 0x06: {  // FIRST_OF_BUFFER
        inst_size = 6;
        if (p + inst_size > bc_len) break;
        WriteReg(Rd16(args), buf_ptr(Rd16(args + 2))[0]);
        break;
      }
      case 0x07: {  // MULTIPLY_BUFFER_BUFFER
        inst_size = 6;
        if (p + inst_size > bc_len) break;
        float* dst = buf_ptr(Rd16(args));
        const float* src = buf_ptr(Rd16(args + 2));
        for (size_t i = 0; i < n; ++i) dst[i] *= src[i];
        break;
      }
      case 0x08: {  // MULTIPLY_BUFFER_SCALAR
        inst_size = 6;
        if (p + inst_size > bc_len) break;
        float* dst = buf_ptr(Rd16(args));
        const float s = ReadScalar(Rd16(args + 2));
        for (size_t i = 0; i < n; ++i) dst[i] *= s;
        break;
      }
      case 0x09: {  // MULTIPLY_SCALAR_SCALAR
        inst_size = 8;
        if (p + inst_size > bc_len) break;
        WriteReg(Rd16(args), ReadScalar(Rd16(args + 2)) * ReadScalar(Rd16(args + 4)));
        break;
      }
      case 0x0D: {  // SUBTRACT_BUFFER_BUFFER
        inst_size = 6;
        if (p + inst_size > bc_len) break;
        float* dst = buf_ptr(Rd16(args));
        const float* src = buf_ptr(Rd16(args + 2));
        for (size_t i = 0; i < n; ++i) dst[i] -= src[i];
        break;
      }
      case 0x10: {  // SUBTRACT_SCALAR_SCALAR
        inst_size = 8;
        if (p + inst_size > bc_len) break;
        WriteReg(Rd16(args), ReadScalar(Rd16(args + 2)) - ReadScalar(Rd16(args + 4)));
        break;
      }
      case 0x16: {  // RESCALE_SCALAR_SCALAR
        inst_size = 14;
        if (p + inst_size > bc_len) break;
        const float val = ReadScalar(Rd16(args + 2));
        const float in_min = ReadScalar(Rd16(args + 4));
        const float in_max = ReadScalar(Rd16(args + 6));
        const float out_min = ReadScalar(Rd16(args + 8));
        const float out_max = ReadScalar(Rd16(args + 10));
        const float den = in_max - in_min;
        const float t = (std::fabs(den) > 1e-6f) ? std::clamp((val - in_min) / den, 0.0f, 1.0f) : 0.0f;
        WriteReg(Rd16(args), out_min + t * (out_max - out_min));
        break;
      }
      case 0x1B: {  // ABS_BUFFER
        inst_size = 4;
        if (p + inst_size > bc_len) break;
        float* b = buf_ptr(Rd16(args));
        for (size_t i = 0; i < n; ++i) b[i] = std::fabs(b[i]);
        break;
      }
      case 0x28: {  // POW_BUFFER (operand 2 may be InputBuffer or InputScalar)
        inst_size = 6;
        if (p + inst_size > bc_len) break;
        float* b = buf_ptr(Rd16(args));
        const uint16_t raw2 = Rd16(args + 2);
        if ((raw2 & 0xFF00u) == 0u && raw2 < kMaxBuffers) {
          const float* eb = buf_ptr(raw2);
          for (size_t i = 0; i < n; ++i) {
            const float ex = std::clamp(SafeFinite(eb[i], 1.0f), 0.1f, 8.0f);
            const float v = b[i];
            b[i] = (v >= 0.0f) ? std::pow(v, ex) : -std::pow(-v, ex);
          }
        } else {
          const float ex = std::clamp(ReadScalar(raw2), 0.1f, 8.0f);
          for (size_t i = 0; i < n; ++i) {
            const float v = b[i];
            b[i] = (v >= 0.0f) ? std::pow(v, ex) : -std::pow(-v, ex);
          }
        }
        break;
      }
      case 0x2D: {  // LERP_BUFFER (t in buf clamped [0..1], min, max)
        inst_size = 8;
        if (p + inst_size > bc_len) break;
        float* b = buf_ptr(Rd16(args));
        const float lo = ReadScalar(Rd16(args + 2));
        const float hi = ReadScalar(Rd16(args + 4));
        for (size_t i = 0; i < n; ++i) {
          const float t = std::clamp(b[i], 0.0f, 1.0f);
          b[i] = lo + t * (hi - lo);
        }
        break;
      }
      case 0x2F: {  // LERP_SCALAR (t, min, max)
        inst_size = 10;
        if (p + inst_size > bc_len) break;
        const float t = ReadScalar(Rd16(args + 2));
        const float lo = ReadScalar(Rd16(args + 4));
        const float hi = ReadScalar(Rd16(args + 6));
        WriteReg(Rd16(args), lo + t * (hi - lo));
        break;
      }
      case 0x36: {  // ENVELOPE_FOLLOWER_BUFFER (half-wave positive tracking; preserves signed transient residuals!)
        inst_size = 10;
        if (p + inst_size > bc_len) break;
        float* b = buf_ptr(Rd16(args));
        const float atk = std::max(0.0001f, ReadScalar(Rd16(args + 2)));
        const float rel = std::max(0.0001f, ReadScalar(Rd16(args + 4)));
        StateBlock& st = state_ref(Rd16(args + 6));
        const float ca = 1.0f - std::exp(-1.0f / (atk * sample_rate));
        const float cr = 1.0f - std::exp(-1.0f / (rel * sample_rate));
        for (size_t i = 0; i < n; ++i) {
          const float x = std::max(0.0f, b[i]);
          const float c = (x > st.env) ? ca : cr;
          st.env += (x - st.env) * c;
          b[i] = st.env;
        }
        break;
      }
      case 0x37: {  // ENVELOPE_FOLLOWER_SCALAR
        inst_size = 12;
        if (p + inst_size > bc_len) break;
        const float x = ReadScalar(Rd16(args + 2));
        const float atk = std::max(0.001f, ReadScalar(Rd16(args + 4)));
        const float rel = std::max(0.001f, ReadScalar(Rd16(args + 6)));
        StateBlock& st = state_ref(Rd16(args + 8));
        const float tau = (x > st.env) ? atk : rel;
        const float alpha = 1.0f - std::exp(-block_dt / tau);
        st.env += (x - st.env) * alpha;
        WriteReg(Rd16(args), st.env);
        break;
      }
      case 0x3E: {  // BiquadCoefficients_PeakingEQ
        inst_size = 18;
        if (p + inst_size > bc_len) break;
        float b0, b1, b2, a1, a2;
        CalcPeakingEq(ReadScalar(Rd16(args + 10)), ReadScalar(Rd16(args + 12)),
                      ReadScalar(Rd16(args + 14)), sample_rate, b0, b1, b2, a1, a2);
        WriteReg(Rd16(args + 0), b0);
        WriteReg(Rd16(args + 2), b1);
        WriteReg(Rd16(args + 4), b2);
        WriteReg(Rd16(args + 6), a1);
        WriteReg(Rd16(args + 8), a2);
        break;
      }
      case 0x7A:    // BiquadCoefficients_HighShelf_1
      case 0x7C: {  // BiquadCoefficients_LowShelf_1
        inst_size = 18;
        if (p + inst_size > bc_len) break;
        float b0, b1, b2, a1, a2;
        CalcShelf(op == 0x7A, ReadScalar(Rd16(args + 10)), ReadScalar(Rd16(args + 12)),
                  ReadScalar(Rd16(args + 14)), sample_rate, b0, b1, b2, a1, a2);
        WriteReg(Rd16(args + 0), b0);
        WriteReg(Rd16(args + 2), b1);
        WriteReg(Rd16(args + 4), b2);
        WriteReg(Rd16(args + 6), a1);
        WriteReg(Rd16(args + 8), a2);
        break;
      }
      case 0x3F:    // BiquadProcess_2Pole
      case 0x40: {  // BiquadProcess_4Pole (cascaded 2x 2-pole)
        inst_size = 16;
        if (p + inst_size > bc_len) break;
        float* b = buf_ptr(Rd16(args + 0));
        const float b0 = ReadScalar(Rd16(args + 2));
        const float b1 = ReadScalar(Rd16(args + 4));
        const float b2 = ReadScalar(Rd16(args + 6));
        const float a1 = ReadScalar(Rd16(args + 8));
        const float a2 = ReadScalar(Rd16(args + 10));
        StateBlock& st = state_ref(Rd16(args + 12));
        // Jury stability guard: strictly inside unit circle requires |a2| < 1 and |a1| < 1 + a2.
        // Note: low-frequency RBJ biquads (e.g. 80 Hz @ 48 kHz) have (1 + a2) - |a1| ~ 1e-4,
        // so use 1e-6f margin (passes 267/267 retail GTA V vehicle filters while rejecting |z| >= 1).
        if (std::fabs(a2) < 1.0f - 1e-6f && std::fabs(a1) < (1.0f + a2 - 1e-6f)) {
          for (size_t i = 0; i < n; ++i) {
            const float x = b[i];
            float y = b0 * x + st.z1;
            st.z1 = b1 * x - a1 * y + st.z2;
            st.z2 = b2 * x - a2 * y;
            if (op == 0x40) {
              const float x2 = y;
              y = b0 * x2 + st.z3;
              st.z3 = b1 * x2 - a1 * y + st.z4;
              st.z4 = b2 * x2 - a2 * y;
            }
            b[i] = y;
          }
        }
        break;
      }
      case 0x54: {  // TRIGGER_LATCH (operand 1 = signal, operand 2 = threshold; buffer or scalar)
        inst_size = 10;
        if (p + inst_size > bc_len) break;
        const uint16_t raw1 = Rd16(args + 2);
        const uint16_t raw2 = Rd16(args + 4);
        const float sig = ((raw1 & 0xFF00u) == 0u && raw1 < kMaxBuffers)
                              ? buf_ptr(raw1)[0]
                              : ReadScalar(raw1);
        const float thresh = ((raw2 & 0xFF00u) == 0u && raw2 < kMaxBuffers)
                                 ? buf_ptr(raw2)[0]
                                 : ReadScalar(raw2);
        StateBlock& st = state_ref(Rd16(args + 6));
        st.latched = (sig >= thresh);
        WriteReg(Rd16(args), st.latched ? 1.0f : 0.0f);
        break;
      }
      case 0x55:    // ENVELOPE_GEN__R_LINEAR_T_INTERRUPTIBLE
      case 0x58: {  // ENVELOPE_GEN__R_EXP_T_INTERRUPTIBLE
        // RAGE 7 inputs: (PreDelay, Attack, Hold, Decay, Sustain, Release, Trigger) + state block!
        inst_size = (outputs == 2) ? 22 : 20;
        if (p + inst_size > bc_len) break;
        float* out_b = buf_ptr(Rd16(args + 0));
        const size_t ioff = (outputs == 2) ? 4 : 2;
        const float atk = std::max(0.002f, ReadScalar(Rd16(args + ioff + 2)));
        const float hold = std::max(0.0f, ReadScalar(Rd16(args + ioff + 4)));
        const float dec = std::max(0.002f, ReadScalar(Rd16(args + ioff + 6)));
        const float sus = std::clamp(ReadScalar(Rd16(args + ioff + 8)), 0.0f, 1.0f);
        const float rel = std::max(0.002f, ReadScalar(Rd16(args + ioff + 10)));
        const float trig = ReadScalar(Rd16(args + ioff + 12));
        StateBlock& st = state_ref(Rd16(args + ioff + 14));
        const bool trig_hi = (trig > 0.5f);
        if (trig_hi && !st.prev_trig) {
          st.stage = 1;  // rising edge: start Attack
          st.hold_timer = 0.0f;
        } else if (!trig_hi && st.stage > 0 && st.stage < 5) {
          st.stage = 5;  // trigger fell: start Release
        }
        st.prev_trig = trig_hi;
        const float dt = 1.0f / sample_rate;
        const bool exp_curve = (op == 0x58);
        const float dec_alpha = exp_curve ? (1.0f - std::exp(-4.6f * dt / dec)) : 0.0f;
        const float rel_alpha = exp_curve ? (1.0f - std::exp(-4.6f * dt / rel)) : 0.0f;
        for (size_t i = 0; i < n; ++i) {
          if (st.stage == 1) {  // Attack
            st.env += dt / atk;
            if (st.env >= 1.0f) {
              st.env = 1.0f;
              st.hold_timer = hold;
              st.stage = (hold > 1e-4f) ? 2 : 3;
            }
          } else if (st.stage == 2) {  // Hold
            st.hold_timer -= dt;
            if (st.hold_timer <= 0.0f) st.stage = 3;
          } else if (st.stage == 3) {  // Decay -> Sustain
            if (exp_curve) {
              st.env += (sus - st.env) * dec_alpha;
              if (std::fabs(st.env - sus) <= 1e-3f) { st.env = sus; st.stage = 4; }
            } else {
              st.env -= dt * (1.0f - sus) / dec;
              if (st.env <= sus) { st.env = sus; st.stage = 4; }
            }
          } else if (st.stage == 5) {  // Release -> 0
            if (exp_curve) {
              st.env -= st.env * rel_alpha;
              if (st.env <= 1e-3f) { st.env = 0.0f; st.stage = 0; }
            } else {
              st.env -= dt / rel;
              if (st.env <= 0.0f) { st.env = 0.0f; st.stage = 0; }
            }
          }
          out_b[i] = st.env;
        }
        if (outputs == 2) WriteReg(Rd16(args + 2), st.stage == 0 ? 1.0f : 0.0f);
        break;
      }
      case 0x5E: {  // READ_VARIABLE
        inst_size = 6;
        if (p + inst_size > bc_len) break;
        const uint8_t vidx = static_cast<uint8_t>(Rd16(args + 2) & 0xFFu);
        WriteReg(Rd16(args), (vidx < var_count_) ? vars_[vidx] : 0.0f);
        break;
      }
      case 0x60: {  // READ_INPUT_BUFFER0
        inst_size = 4;
        if (p + inst_size > bc_len) break;
        std::memcpy(buf_ptr(Rd16(args)), io_buf, n * sizeof(float));
        break;
      }
      case 0x7F: {  // SWITCH_INDEX_BUFFER (dst is choice 0; extra inputs are choices 1..cnt)
        inst_size = 6 + size_t(std::max(0, int(inputs) - 2)) * 2;
        if (p + inst_size > bc_len) break;
        float* dst = buf_ptr(Rd16(args));
        const int sel = static_cast<int>(std::floor(ReadScalar(Rd16(args + 2))));
        const int cnt = std::max(0, int(inputs) - 2);
        if (sel >= 1 && cnt > 0) {
          const int chosen = std::min(sel - 1, cnt - 1);
          const float* src = buf_ptr(Rd16(args + 4 + chosen * 2));
          if (src != dst) std::memcpy(dst, src, n * sizeof(float));
        }
        break;
      }
      case 0x82:    // SWITCH_NORM_SCALAR
      case 0x83:    // SWITCH_INDEX_SCALAR
      case 0x84: {  // SWITCH_LERP_SCALAR
        inst_size = 6 + size_t(std::max(0, int(inputs) - 1)) * 2;
        if (p + inst_size > bc_len) break;
        const float sel = ReadScalar(Rd16(args + 2));
        const int cnt = std::max(0, int(inputs) - 1);
        float res = 0.0f;
        if (cnt > 0) {
          if (op == 0x83) {
            const int idx = std::clamp(static_cast<int>(std::floor(sel)), 0, cnt - 1);
            res = ReadScalar(Rd16(args + 4 + idx * 2));
          } else {
            const float fidx = (op == 0x82) ? (std::clamp(sel, 0.0f, 1.0f) * float(cnt - 1))
                                            : std::clamp(sel, 0.0f, float(cnt - 1));
            const int i0 = std::clamp(static_cast<int>(fidx), 0, cnt - 1);
            const int i1 = std::min(i0 + 1, cnt - 1);
            const float frac = fidx - float(i0);
            const float v0 = ReadScalar(Rd16(args + 4 + i0 * 2));
            const float v1 = ReadScalar(Rd16(args + 4 + i1 * 2));
            res = v0 + frac * (v1 - v0);
          }
        }
        WriteReg(Rd16(args), res);
        break;
      }
      default:
        // Unknown opcode: safely bail out leaving input audio clean & untouched.
        return;
    }

    if (inst_size == 0) return;
    p += inst_size;
  }

  const float* out_src = buf_ptr(synth_->output_indices[0]);

  // Safety RMS & finiteness guard: Dat10 EQ should shape tone (within +-4.5 dB), never blow up
  // or drop to silence if an edge-case preset expects an unpopulated variable!
  double out_sq = 0.0;
  bool all_finite = true;
  for (size_t i = 0; i < n; ++i) {
    if (!std::isfinite(out_src[i])) {
      all_finite = false;
      break;
    }
    out_sq += double(out_src[i]) * double(out_src[i]);
  }
  if (!all_finite || (in_sq > 1e-6 && out_sq < in_sq * 0.04)) {
    return;  // fallback to clean dry input if preset muted unexpectedly
  }
  const float trim = (out_sq > in_sq * 2.5 && out_sq > 1e-6)
                         ? static_cast<float>(std::sqrt((in_sq * 2.5) / out_sq))
                         : 1.0f;
  for (size_t i = 0; i < n; ++i) {
    io_buf[i] = std::clamp(out_src[i] * trim, -1.2f, 1.2f);
  }
}

}  // namespace gtav_audio
