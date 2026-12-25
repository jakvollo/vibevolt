#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace VibeVolt::Dsp {

inline constexpr double PI = 3.14159265358979323846;
inline constexpr double TWO_PI = 6.28318530717958647692;
inline constexpr double SQRT2 = 1.41421356237309504880;

inline double clamp(double x, double lo, double hi) noexcept {
  return x >= lo ? (x <= hi ? x : hi) : lo;
}

inline double lerp(double a, double b, double t) noexcept {
  return a + (b - a) * t;
}

inline double wrap01(double x) noexcept {
  return x - std::floor(x);
}

// ============================================================================
// Parameter value container (matches TS number | string | boolean)
// ============================================================================
struct ParamVal {
  enum class Kind : uint8_t { Number, Bool, String };

  Kind kind = Kind::Number;
  double num = 0.0;
  bool boolean = false;
  std::string str;

  ParamVal() = default;
  explicit ParamVal(double v) : kind(Kind::Number), num(v), boolean(v != 0.0) {}
  explicit ParamVal(int v) : kind(Kind::Number), num(static_cast<double>(v)), boolean(v != 0) {}
  explicit ParamVal(bool b) : kind(Kind::Bool), num(b ? 1.0 : 0.0), boolean(b) {}
  explicit ParamVal(std::string s) : kind(Kind::String), str(std::move(s)) {}
  explicit ParamVal(const char* s) : kind(Kind::String), str(s ? s : "") {}

  static ParamVal fromNumber(double v) { return ParamVal(v); }
  static ParamVal fromBool(bool b) { return ParamVal(b); }
  static ParamVal fromString(std::string s) { return ParamVal(std::move(s)); }

  double asNumber(double fallback = 0.0) const noexcept {
    if (kind == Kind::Number) return std::isfinite(num) ? num : fallback;
    if (kind == Kind::Bool) return boolean ? 1.0 : 0.0;
    if (str.empty()) return fallback;
    char* end = nullptr;
    const double parsed = std::strtod(str.c_str(), &end);
    if (end == str.c_str() || !std::isfinite(parsed)) return fallback;
    return parsed;
  }

  bool asBool() const noexcept {
    if (kind == Kind::Bool) return boolean;
    if (kind == Kind::Number) return std::isfinite(num) && num != 0.0;
    return !str.empty() && str != "false" && str != "0";
  }

  std::string asString() const {
    if (kind == Kind::String) return str;
    if (kind == Kind::Bool) return boolean ? "true" : "false";
    return std::to_string(num);
  }
};

using ParamMap = std::unordered_map<std::string, ParamVal>;

struct SequencerClockPosition {
  bool playing = false;
  int step = 0;
  double frac = 1.0;
};

struct EnvironmentState {
  bool enabled = false;
  double tempC = 22.0;
  double humidityPct = 45.0;
};

struct CircuitEnvFactors {
  double pitchOffsetSemis = 0.0;
  double driftMult = 0.0;
  double cutoffMult = 1.0;
  double resMult = 1.0;
  double envTimeMult = 1.0;
  double humLevel = 0.0;
};

struct Mvs20PatchCable {
  std::string from;
  std::string to;
  std::string color;
};

// ============================================================================
// Fast Math, Nonlinearities, DAC Quantizers & PRNG
// ============================================================================
namespace detail {

struct MathTables {
  static constexpr int EXP2_LUT_SIZE = 2048;
  std::array<double, EXP2_LUT_SIZE + 1> exp2Lut{};
  std::array<float, 128> muLawDecode{};
  std::array<float, 32> pcm6Decode{};

  MathTables() {
    for (int i = 0; i <= EXP2_LUT_SIZE; ++i) {
      exp2Lut[i] = std::pow(2.0, static_cast<double>(i) / static_cast<double>(EXP2_LUT_SIZE));
    }
    constexpr double MU = 255.0;
    for (int i = 0; i < 128; ++i) {
      muLawDecode[i] = static_cast<float>((std::pow(1.0 + MU, static_cast<double>(i) / 127.0) - 1.0) / MU);
    }
    for (int i = 0; i < 32; ++i) {
      pcm6Decode[i] = static_cast<float>((std::pow(32.0, static_cast<double>(i) / 31.0) - 1.0) / 31.0);
    }
  }
};

inline const MathTables& tables() {
  static const MathTables t;
  return t;
}

} // namespace detail

inline double fastExp2(double x) noexcept {
  if (!(x > -126.0)) return x <= -126.0 ? 0.0 : 1.0;
  if (x >= 126.0) return 1e38;
  const auto& t = detail::tables();
  const double fl = std::floor(x);
  const double pos = (x - fl) * static_cast<double>(detail::MathTables::EXP2_LUT_SIZE);
  const int idx = pos >= detail::MathTables::EXP2_LUT_SIZE
                      ? detail::MathTables::EXP2_LUT_SIZE - 1
                      : (pos < 0.0 ? 0 : static_cast<int>(pos));
  const double base = t.exp2Lut[static_cast<size_t>(idx)];
  const double val = base + (t.exp2Lut[static_cast<size_t>(idx + 1)] - base) * (pos - idx);
  const int ifl = static_cast<int>(fl);
  if (ifl >= 0 && ifl < 31) return val * static_cast<double>(1u << ifl);
  if (ifl < 0 && ifl > -31) return val / static_cast<double>(1u << (-ifl));
  return val * std::pow(2.0, fl);
}

inline std::atomic<double>& masterTuningHzStorage() noexcept {
  static std::atomic<double> sMasterTuningHz{440.0};
  return sMasterTuningHz;
}

inline void setMasterTuningHz(double hz) noexcept {
  if (!std::isfinite(hz)) hz = 440.0;
  masterTuningHzStorage().store(clamp(hz, 415.0, 465.0), std::memory_order_relaxed);
}

inline double getMasterTuningHz() noexcept {
  return masterTuningHzStorage().load(std::memory_order_relaxed);
}

inline double midiToHz(double midi) noexcept {
  return getMasterTuningHz() * fastExp2((midi - 69.0) * (1.0 / 12.0));
}

inline double dbToGain(double db) noexcept {
  return fastExp2(db * 0.16609640474436812);
}

// Internal bus headroom trim (-9.0 dB) applied in the channel mix/bus stage
// so instrument master output knobs read nominal 0.0 dB at default (norm = 0.65).
inline constexpr double kInternalHeadroomDb = -9.0;
inline constexpr double kInternalHeadroomTrim = 0.35481338923357547; // 10^(-9/20)

// Instrument Master Volume logarithmic dB taper:
// norm <= 0.001 -> -inf dB (0.000)
// norm = 0.65   ->  0.0 dB (1.0000) — nominal unity (with -9.0 dB internal headroom in bus)
// norm = 1.00   -> +6.0 dB (1.9953) — +6 dB boost
inline double masterVolNormToDb(double norm) noexcept {
  if (!(norm > 0.001)) return -120.0;
  const double n = norm > 1.0 ? 1.0 : norm;
  if (n >= 0.65) {
    return ((n - 0.65) / 0.35) * 6.0;
  }
  const double u = n / 0.65;
  return 60.0 * (std::pow(u, 0.55) - 1.0);
}

inline double masterVolToGain(double norm) noexcept {
  if (!(norm > 0.001)) return 0.0;
  return dbToGain(masterVolNormToDb(norm));
}

inline double linearGainToDb(double gain) noexcept {
  if (!(gain > 0.0001)) return -120.0;
  return 20.0 * std::log10(gain);
}

inline double fastTanh(double x) noexcept {
  if (x <= -3.0) return -1.0;
  if (x >= 3.0) return 1.0;
  if (!(x > -3.0)) return 0.0;
  const double x2 = x * x;
  return (x * (27.0 + x2)) / (27.0 + 9.0 * x2);
}

inline double softLimit(double x) noexcept {
  const double ax = std::abs(x);
  if (ax <= 0.82) return x;
  if (!std::isfinite(ax)) return std::isinf(x) ? (x < 0.0 ? -1.0 : 1.0) : 0.0;
  const double over = ax - 0.82;
  const double limited = 0.82 + (0.18 * over) / (0.18 + over);
  return x < 0.0 ? -limited : limited;
}

// Transparent floating-point safety rail for internal audio buses & outputs:
// 100% linear (zero THD) across [-knee, +knee] (default ±8.0 = +18 dBFS),
// only catching NaN/Inf/runaway self-oscillation above knee so internal stages
// never clip before faders or DAW >0 dBFS output.
inline double safeAudioRail(double x, double knee = 8.0, double ceiling = 12.0) noexcept {
  const double ax = std::abs(x);
  if (ax <= knee) return x;
  if (!std::isfinite(ax)) return std::isinf(x) ? (x < 0.0 ? -ceiling : ceiling) : 0.0;
  const double span = std::max(0.5, ceiling - knee);
  const double over = ax - knee;
  const double limited = knee + (span * over) / (span + over);
  return x < 0.0 ? -limited : limited;
}

// Linear-headroom feedback loop limiter (100% linear up to ±knee, smooth cap at ±ceiling)
// so clean delays/reverbs/chorus/phaser echoes stay 0.00% THD while runaway feedback cannot blow up.
inline double safeFeedbackLimit(double x, double knee = 2.5, double ceiling = 3.5) noexcept {
  return safeAudioRail(x, knee, ceiling);
}

inline double asymSat(double x, double drive = 1.0) noexcept {
  const double d = x * drive;
  if (d >= 0.0) {
    return fastTanh(d * 1.35) * 0.78;
  }
  return fastTanh(d * 0.95) * 1.02;
}

inline double diodeClip(double x, double threshold = 0.7) noexcept {
  const double ax = std::abs(x);
  if (ax < threshold * 0.5) return x;
  const double excess = ax - threshold * 0.5;
  const double compressed = threshold * 0.5 + (excess / (1.0 + excess / (threshold * 0.8)));
  return x >= 0.0 ? compressed : -compressed;
}

inline double polyBlep(double t, double dt) noexcept {
  if (dt <= 0.0) return 0.0;
  if (t < dt) {
    const double x = t / dt;
    return x + x - x * x - 1.0;
  }
  if (t > 1.0 - dt) {
    const double x = (t - 1.0) / dt;
    return x * x + x + x + 1.0;
  }
  return 0.0;
}

inline double muLawQuantize8Bit(double sample) noexcept {
  static const double invLog = 1.0 / std::log(256.0);
  const double s = clamp(sample, -1.0, 1.0);
  const double sign = s < 0.0 ? -1.0 : 1.0;
  const double absS = std::abs(s);
  int qIdx = static_cast<int>(std::llround(std::log(1.0 + 255.0 * absS) * invLog * 127.0));
  if (qIdx < 0) qIdx = 0;
  if (qIdx > 127) qIdx = 127;
  return sign * static_cast<double>(detail::tables().muLawDecode[static_cast<size_t>(qIdx)]);
}

inline double pcm6BitQuantize(double sample) noexcept {
  static const double invLog = 1.0 / std::log(32.0);
  const double s = clamp(sample, -1.0, 1.0);
  const double sign = s < 0.0 ? -1.0 : 1.0;
  const double absS = std::abs(s);
  int qIdx = static_cast<int>(std::llround(std::log(1.0 + 31.0 * absS) * invLog * 31.0));
  if (qIdx < 0) qIdx = 0;
  if (qIdx > 31) qIdx = 31;
  return sign * static_cast<double>(detail::tables().pcm6Decode[static_cast<size_t>(qIdx)]);
}

inline double xd7DacQuantize(double sample, bool isMk2Clean) noexcept {
  // Preserve bit-exact 12-bit floating-point / 16-bit DAC quantization for |sample| <= 1.0,
  // while extending dynamic shift headroom above 1.0 so dense polyphonic chords never hard-clip before the mixer.
  const double s = safeAudioRail(sample);
  if (isMk2Clean) {
    constexpr double levels = 32767.0;
    return std::round(s * levels) / levels;
  }
  const double absS = std::abs(s);
  if (absS < 1e-6) return 0.0;
  double shift = 1.0;
  if (absS < 0.125) shift = 8.0;
  else if (absS < 0.25) shift = 4.0;
  else if (absS < 0.5) shift = 2.0;
  else if (absS > 1.0) {
    shift = 0.5;
    while (absS * shift > 1.0 && shift > 0.015625) shift *= 0.5;
  }
  const double expanded = s * shift;
  const double mantissa = std::round(expanded * 2047.0) / 2047.0;
  return mantissa / shift;
}

class Xorshift32 {
public:
  explicit Xorshift32(uint32_t seed = 0x13572468u) noexcept : state_(seed ? seed : 1u) {}

  double nextFloat() noexcept {
    uint32_t x = state_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state_ = x;
    return (static_cast<double>(x) / 4294967296.0) * 2.0 - 1.0;
  }

private:
  uint32_t state_;
};

// ============================================================================
// BPM Sync Divisions
// ============================================================================
struct BpmDivision {
  const char* label;
  double beats;
};

inline constexpr std::array<BpmDivision, 16> RATE_SYNC_DIVISIONS = {{
    {"4/1", 16.0},
    {"2/1", 8.0},
    {"1/1", 4.0},
    {"1/2D", 3.0},
    {"1/2", 2.0},
    {"1/4D", 1.5},
    {"1/2T", 4.0 / 3.0},
    {"1/4", 1.0},
    {"1/8D", 0.75},
    {"1/4T", 2.0 / 3.0},
    {"1/8", 0.5},
    {"1/16D", 0.375},
    {"1/8T", 1.0 / 3.0},
    {"1/16", 0.25},
    {"1/16T", 1.0 / 6.0},
    {"1/32", 0.125},
}};

inline constexpr std::array<BpmDivision, 14> DELAY_SYNC_DIVISIONS = {{
    {"1/32", 0.125},
    {"1/16T", 1.0 / 6.0},
    {"1/16", 0.25},
    {"1/8T", 1.0 / 3.0},
    {"1/16D", 0.375},
    {"1/8", 0.5},
    {"1/4T", 2.0 / 3.0},
    {"1/8D", 0.75},
    {"1/4", 1.0},
    {"1/2T", 4.0 / 3.0},
    {"1/4D", 1.5},
    {"1/2", 2.0},
    {"1/2D", 3.0},
    {"1/1", 4.0},
}};

inline double clampBpm(double bpm) noexcept {
  if (!std::isfinite(bpm)) return 120.0;
  return clamp(bpm, 20.0, 300.0);
}

inline double syncedRateHz(double bpm, double norm01) noexcept {
  const double n = std::isfinite(norm01) ? clamp(norm01, 0.0, 1.0) : 0.0;
  const int idx = std::min(static_cast<int>(RATE_SYNC_DIVISIONS.size()) - 1,
                           static_cast<int>(std::floor(n * (static_cast<double>(RATE_SYNC_DIVISIONS.size()) - 0.0001))));
  return clampBpm(bpm) / (60.0 * RATE_SYNC_DIVISIONS[static_cast<size_t>(idx)].beats);
}

inline double syncedDelaySec(double bpm, double norm01, double maxSec = 4.2) noexcept {
  const double n = std::isfinite(norm01) ? clamp(norm01, 0.0, 1.0) : 0.0;
  const int idx = std::min(static_cast<int>(DELAY_SYNC_DIVISIONS.size()) - 1,
                           static_cast<int>(std::floor(n * (static_cast<double>(DELAY_SYNC_DIVISIONS.size()) - 0.0001))));
  return std::min(maxSec, (60.0 / clampBpm(bpm)) * DELAY_SYNC_DIVISIONS[static_cast<size_t>(idx)].beats);
}

// ============================================================================
// Environment Thermal / Humidity Circuit Factors
// ============================================================================
inline CircuitEnvFactors computeCircuitEnvFactors(
    const EnvironmentState& env,
    double vcoThermalSens = 1.0,
    double filterThermalSens = 0.85,
    double spreadBias = 0.0) noexcept {
  if (!env.enabled) {
    return CircuitEnvFactors{};
  }
  const double dT = clamp(env.tempC, -50.0, 150.0) - 22.0;
  const double dH = (clamp(env.humidityPct, 5.0, 98.0) - 45.0) / 50.0;

  const double pitchCommon = dT * 0.011 * vcoThermalSens;
  const double pitchSpread = (std::abs(dT) * 0.008 + std::max(0.0, dH) * 0.035) * vcoThermalSens * spreadBias;
  CircuitEnvFactors f;
  f.pitchOffsetSemis = pitchCommon + pitchSpread;
  f.driftMult = 1.0 + (std::abs(dT) * 0.085 + std::max(0.0, dH) * 0.55) * std::max(0.15, vcoThermalSens);
  const double cutoffOctShift = (dT * -0.009 + dH * -0.055) * filterThermalSens;
  f.cutoffMult = std::pow(2.0, cutoffOctShift);
  f.resMult = clamp(1.0 - std::max(0.0, dH) * 0.075 * filterThermalSens + dT * 0.002 * filterThermalSens, 0.84, 1.12);
  f.envTimeMult = clamp(1.0 + dT * 0.0045 - dH * 0.045, 0.82, 1.24);
  f.humLevel = filterThermalSens > 0.0 ? 0.00015 + std::max(0.0, dH) * 0.00045 : 0.0;
  return f;
}

// ============================================================================
// Analog RC / Linear HADSR Envelope
// ============================================================================
enum class EnvStage : uint8_t { Idle = 0, Hold, Attack, Decay, Sustain, Release };

class AnalogEnvelope {
public:
  EnvStage stage = EnvStage::Idle;
  double level = 0.0;

  void trigger(double delayTimeSec = 0.0, double sampleRate = 0.0, double holdMinGateSec = 0.0) noexcept {
    const double sr = sampleRate > 1000.0 ? sampleRate : lastSampleRate_;
    releaseQueued_ = false;
    minGateCounter_ = holdMinGateSec > 0.0005 ? static_cast<int>(std::floor(holdMinGateSec * sr)) : 0;
    if (delayTimeSec > 0.0005) {
      stage = EnvStage::Hold;
      holdCounter_ = static_cast<int>(std::floor(delayTimeSec * sr));
    } else {
      holdCounter_ = 0;
      stage = EnvStage::Attack;
    }
  }

  void release() noexcept {
    if (stage == EnvStage::Idle) return;
    if (minGateCounter_ > 0) {
      releaseQueued_ = true;
    } else {
      stage = EnvStage::Release;
    }
  }

  void reset() noexcept {
    stage = EnvStage::Idle;
    level = 0.0;
    holdCounter_ = 0;
    minGateCounter_ = 0;
    releaseQueued_ = false;
  }

  double process(
      double sampleRate,
      double attackSec,
      double decaySec,
      double sustain,
      double releaseSec,
      bool linearCurve = false) noexcept {
    lastSampleRate_ = sampleRate;
    if (minGateCounter_ > 0) {
      --minGateCounter_;
      if (minGateCounter_ == 0 && releaseQueued_ && stage != EnvStage::Idle) {
        releaseQueued_ = false;
        stage = EnvStage::Release;
      }
    }
    const double sus = clamp(sustain, 0.0, 1.0);

    if (linearCurve) {
      switch (stage) {
        case EnvStage::Idle:
          return 0.0;
        case EnvStage::Hold:
          if (holdCounter_ > 0) --holdCounter_;
          else stage = EnvStage::Attack;
          return level;
        case EnvStage::Attack: {
          const double step = 1.0 / std::max(1.0, std::max(0.001, attackSec) * sampleRate);
          level += step;
          if (level >= 1.0) {
            level = 1.0;
            stage = EnvStage::Decay;
          }
          return level;
        }
        case EnvStage::Decay: {
          const double step = 1.0 / std::max(1.0, std::max(0.002, decaySec) * sampleRate);
          if (level > sus) level = std::max(sus, level - step);
          else level = std::min(sus, level + step);
          if (std::abs(level - sus) < 0.0002) {
            level = sus;
            stage = EnvStage::Sustain;
          }
          return level;
        }
        case EnvStage::Sustain:
          level += (sus - level) * std::min(1.0, 200.0 / sampleRate);
          return level;
        case EnvStage::Release: {
          const double step = 1.0 / std::max(1.0, std::max(0.002, releaseSec) * sampleRate);
          level = std::max(0.0, level - step);
          if (level <= 0.0001) {
            level = 0.0;
            stage = EnvStage::Idle;
          }
          return level;
        }
      }
    }

    switch (stage) {
      case EnvStage::Idle:
        return 0.0;
      case EnvStage::Hold:
        if (holdCounter_ > 0) --holdCounter_;
        else stage = EnvStage::Attack;
        return level;
      case EnvStage::Attack: {
        const double atk = std::max(0.001, attackSec);
        if (cAtkVal_ != atk || cAtkSr_ != sampleRate) {
          cAtkVal_ = atk;
          cAtkSr_ = sampleRate;
          cAtkCoeff_ = 1.0 - std::exp(-1.52 / (atk * sampleRate));
        }
        level += (1.28 - level) * cAtkCoeff_;
        if (level >= 1.0) {
          level = 1.0;
          stage = EnvStage::Decay;
        }
        return level;
      }
      case EnvStage::Decay: {
        const double dec = std::max(0.002, decaySec);
        if (cDecVal_ != dec || cDecSr_ != sampleRate) {
          cDecVal_ = dec;
          cDecSr_ = sampleRate;
          cDecCoeff_ = 1.0 - std::exp(-4.5 / (dec * sampleRate));
        }
        level += (sus - level) * cDecCoeff_;
        if (std::abs(level - sus) < 0.0002) {
          level = sus;
          stage = EnvStage::Sustain;
        }
        return level;
      }
      case EnvStage::Sustain: {
        if (cSusSr_ != sampleRate) {
          cSusSr_ = sampleRate;
          cSusCoeff_ = 1.0 - std::exp(-10.0 / (0.05 * sampleRate));
        }
        level += (sus - level) * cSusCoeff_;
        return level;
      }
      case EnvStage::Release: {
        const double rel = std::max(0.002, releaseSec);
        if (cRelVal_ != rel || cRelSr_ != sampleRate) {
          cRelVal_ = rel;
          cRelSr_ = sampleRate;
          cRelCoeff_ = 1.0 - std::exp(-4.5 / (rel * sampleRate));
        }
        level += (0.0 - level) * cRelCoeff_;
        if (level < 0.00015) {
          level = 0.0;
          stage = EnvStage::Idle;
        }
        return level;
      }
    }
    return 0.0;
  }

private:
  int holdCounter_ = 0;
  int minGateCounter_ = 0;
  bool releaseQueued_ = false;
  double lastSampleRate_ = 48000.0;
  double cAtkSr_ = -1.0, cAtkVal_ = -1.0, cAtkCoeff_ = 0.0;
  double cDecSr_ = -1.0, cDecVal_ = -1.0, cDecCoeff_ = 0.0;
  double cSusSr_ = -1.0, cSusCoeff_ = 0.0;
  double cRelSr_ = -1.0, cRelVal_ = -1.0, cRelCoeff_ = 0.0;
};

// ============================================================================
// Oscillators, Noise & LFO
// ============================================================================
enum class WaveShape : uint8_t { Tri = 0, Shark, Saw, RevSaw, Square, Pulse, WidePulse };
enum class LfoShape : uint8_t { Tri = 0, Sine, Saw, RevSaw, Square, Sh };

inline double bandlimitedPulse(double phase, double dt, double pulseWidth = 0.5) noexcept {
  const double pw = clamp(pulseWidth, 0.04, 0.96);
  const double raw = phase < pw ? 1.0 : -1.0;
  return raw + polyBlep(phase, dt) - polyBlep(wrap01(phase - pw + 1.0), dt);
}

class AnalogVco {
public:
  double phase = 0.0;
  double lastDt = 0.0;
  double out = 0.0;
  bool wrapped = false;

  explicit AnalogVco(int seed = 1) noexcept : driftSeed_(seed) {}

  void reset(double p = 0.0) noexcept {
    phase = p;
    lastDt = 0.0;
    out = 0.0;
    wrapped = false;
  }

  void syncPhase(double masterPhase, double masterDt, double slaveDt = -1.0) noexcept {
    const double sDt = slaveDt >= 0.0 ? slaveDt : lastDt;
    const double after = masterDt > 1e-7 ? clamp(masterPhase / masterDt, 0.0, 1.0) : 0.0;
    phase = after * sDt;
    if (phase >= 1.0) phase -= std::floor(phase);
  }

  double processSample(
      double freq,
      double sampleRate,
      WaveShape shape,
      double pulseWidth = 0.5,
      double driftAmount = 0.0,
      bool syncIn = false,
      double syncMasterPhase = -1.0,
      double syncMasterDt = 0.0) noexcept {
    double driftRatio = 1.0;
    if (driftAmount > 0.0) {
      driftPhase_ += (0.17 + static_cast<double>(driftSeed_ % 7) * 0.03) / sampleRate;
      if (driftPhase_ >= 1.0) driftPhase_ -= 1.0;
      if ((driftSampleCtr_++ & 7) == 0) {
        driftRatioCache_ = 1.0 + std::sin(driftPhase_ * TWO_PI + static_cast<double>(driftSeed_)) * driftAmount * 0.0025;
      }
      driftRatio = driftRatioCache_;
    }

    const double dt = clamp((freq * driftRatio) / sampleRate, 0.0, 0.45);
    lastDt = dt;
    bool didWrap = false;

    if (syncIn) {
      if (syncMasterPhase >= 0.0 && syncMasterDt > 1e-7) {
        const double after = clamp(syncMasterPhase / syncMasterDt, 0.0, 1.0);
        phase = after * dt;
      } else {
        phase = 0.0;
      }
      if (phase >= 1.0) phase -= std::floor(phase);
      didWrap = true;
    } else {
      phase += dt;
      if (phase >= 1.0) {
        phase -= 1.0;
        didWrap = true;
      }
    }

    const double p = phase;
    const double pw = clamp(pulseWidth, 0.04, 0.96);
    double sample = 0.0;

    switch (shape) {
      case WaveShape::Saw: {
        sample = (2.0 * p - 1.0) - polyBlep(p, dt);
        break;
      }
      case WaveShape::RevSaw: {
        sample = (1.0 - 2.0 * p) + polyBlep(p, dt);
        break;
      }
      case WaveShape::Square: {
        const double raw = p < 0.5 ? 1.0 : -1.0;
        sample = raw + polyBlep(p, dt) - polyBlep(wrap01(p + 0.5), dt);
        break;
      }
      case WaveShape::Pulse: {
        sample = bandlimitedPulse(p, dt, pw);
        break;
      }
      case WaveShape::WidePulse: {
        sample = bandlimitedPulse(p, dt, 0.25);
        break;
      }
      case WaveShape::Tri: {
        double tri = 1.0 - 4.0 * std::abs(std::round(p - 0.25) - (p - 0.25));
        if (dt > 1e-5) {
          double d0 = p - 0.25;
          if (d0 > 0.5) d0 -= 1.0;
          else if (d0 < -0.5) d0 += 1.0;
          if (std::abs(d0) < dt) {
            const double x = 1.0 - std::abs(d0) / dt;
            tri -= 2.0 * dt * x * x;
          }
          double d1 = p - 0.75;
          if (d1 > 0.5) d1 -= 1.0;
          else if (d1 < -0.5) d1 += 1.0;
          if (std::abs(d1) < dt) {
            const double x = 1.0 - std::abs(d1) / dt;
            tri += 2.0 * dt * x * x;
          }
        }
        sample = tri;
        break;
      }
      case WaveShape::Shark: {
        double tri = 1.0 - 4.0 * std::abs(std::round(p - 0.25) - (p - 0.25));
        if (dt > 1e-5) {
          double d0 = p - 0.25;
          if (d0 > 0.5) d0 -= 1.0;
          else if (d0 < -0.5) d0 += 1.0;
          if (std::abs(d0) < dt) {
            const double x = 1.0 - std::abs(d0) / dt;
            tri -= 2.0 * dt * x * x;
          }
          double d1 = p - 0.75;
          if (d1 > 0.5) d1 -= 1.0;
          else if (d1 < -0.5) d1 += 1.0;
          if (std::abs(d1) < dt) {
            const double x = 1.0 - std::abs(d1) / dt;
            tri += 2.0 * dt * x * x;
          }
        }
        const double revSaw = 1.0 - 2.0 * p + polyBlep(p, dt);
        sample = (tri * 0.48 + revSaw * 0.52) * 1.05;
        break;
      }
    }

    out = sample;
    wrapped = didWrap;
    return sample;
  }

private:
  double driftPhase_ = 0.0;
  int driftSeed_ = 1;
  int driftSampleCtr_ = 0;
  double driftRatioCache_ = 1.0;
};

class VunoDco {
public:
  double saw = 0.0;
  double pulse = 0.0;
  double sub = 0.0;

  void reset() noexcept {
    phase_ = 0.0;
    subHalf_ = 0;
    saw = pulse = sub = 0.0;
  }

  void processSample(double freq, double sampleRate, double pulseWidth) noexcept {
    const double dt = clamp(freq / sampleRate, 0.0, 0.45);
    phase_ += dt;
    if (phase_ >= 1.0) {
      phase_ -= 1.0;
      subHalf_ ^= 1;
    }
    const double p = phase_;
    const double curvedP = p * (0.94 + 0.06 * p);
    saw = (1.0 - 2.0 * curvedP) + polyBlep(p, dt);
    const double pwClamped = clamp(pulseWidth, 0.04, 0.96);
    pulse = bandlimitedPulse(p, dt, pwClamped) - (2.0 * pwClamped - 1.0);
    const double subPhase = (static_cast<double>(subHalf_) + p) * 0.5;
    const double subDt = dt * 0.5;
    sub = (subPhase < 0.5 ? 1.0 : -1.0) + polyBlep(subPhase, subDt) - polyBlep(wrap01(subPhase + 0.5), subDt);
  }

private:
  double phase_ = 0.0;
  int subHalf_ = 0;
};

class NoiseGenerator {
public:
  explicit NoiseGenerator(uint32_t seed = 0x55aa3311u) noexcept : prng_(seed) {}

  double nextWhite() noexcept { return prng_.nextFloat(); }

  double nextPink() noexcept {
    const double white = prng_.nextFloat();
    b0_ = 0.99886 * b0_ + white * 0.0555179;
    b1_ = 0.99332 * b1_ + white * 0.0750759;
    b2_ = 0.96900 * b2_ + white * 0.1538520;
    b3_ = 0.86650 * b3_ + white * 0.3104856;
    b4_ = 0.55000 * b4_ + white * 0.5329522;
    b5_ = -0.7616 * b5_ - white * 0.0168980;
    const double pink = b0_ + b1_ + b2_ + b3_ + b4_ + b5_ + b6_ + white * 0.5362;
    b6_ = white * 0.115926;
    return clamp(pink * 0.11, -1.0, 1.0);
  }

private:
  Xorshift32 prng_;
  double b0_ = 0.0, b1_ = 0.0, b2_ = 0.0, b3_ = 0.0, b4_ = 0.0, b5_ = 0.0, b6_ = 0.0;
};

class LfoOscillator {
public:
  LfoOscillator() noexcept {
    prng_.nextFloat();
    shValue_ = prng_.nextFloat();
  }

  void reset() noexcept {
    phase_ = 0.0;
    shValue_ = prng_.nextFloat();
  }

  double process(double rateHz, double sampleRate, LfoShape shape) noexcept {
    if (!(rateHz > 0.0)) return 0.0;
    const double dt = clamp(rateHz / sampleRate, 0.0, 0.25);
    phase_ += dt;
    if (phase_ >= 1.0) {
      phase_ -= 1.0;
      shValue_ = prng_.nextFloat();
    }
    const double p = phase_;
    switch (shape) {
      case LfoShape::Sine: return std::sin(p * TWO_PI);
      case LfoShape::Tri: return 1.0 - 4.0 * std::abs(std::round(p - 0.25) - (p - 0.25));
      case LfoShape::Saw: return 2.0 * p - 1.0;
      case LfoShape::RevSaw: return 1.0 - 2.0 * p;
      case LfoShape::Square: return p < 0.5 ? 1.0 : -1.0;
      case LfoShape::Sh: return shValue_;
    }
    return shValue_;
  }

private:
  double phase_ = 0.0;
  double shValue_ = 0.0;
  Xorshift32 prng_{0x99887766u};
};

// ============================================================================
// Vuno MN3009 BBD Stereo Chorus
// ============================================================================
class Mn3009BbdChorus {
public:
  double outL = 0.0;
  double outR = 0.0;

  explicit Mn3009BbdChorus(int maxSamples = 2048) {
    int size = 1;
    while (size < maxSamples) size <<= 1;
    bufL_.assign(static_cast<size_t>(size), 0.0f);
    bufR_.assign(static_cast<size_t>(size), 0.0f);
    bufMask_ = size - 1;
  }

  void reset() noexcept {
    std::fill(bufL_.begin(), bufL_.end(), 0.0f);
    std::fill(bufR_.begin(), bufR_.end(), 0.0f);
    lpL_ = lpR_ = lpL2_ = lpR2_ = lfoPhase_ = outL = outR = 0.0;
  }

  void processStereo(double input, double sampleRate, int mode, bool noiseEnabled = true) noexcept {
    if (mode == 0) {
      outL = input;
      outR = input;
      return;
    }
    double rateHz = 0.513;
    double minDelayMs = 1.66;
    double maxDelayMs = 5.35;
    if (mode == 2) {
      rateHz = 0.863;
      minDelayMs = 1.54;
      maxDelayMs = 5.50;
    } else if (mode == 3) {
      // Authentic MN3009 Mode I+II: fast 9.75 Hz clock with shallow ~0.32 ms sweep (±10.7 cents shimmer, not ±64 cents vibrato)
      rateHz = 9.75;
      minDelayMs = 3.04;
      maxDelayMs = 3.36;
    }

    lfoPhase_ += rateHz / sampleRate;
    if (lfoPhase_ >= 1.0) lfoPhase_ -= 1.0;

    const double tri = 1.0 - std::abs(2.0 * lfoPhase_ - 1.0);
    const double triInv = 1.0 - tri;
    const double delaySamplesL = ((minDelayMs + tri * (maxDelayMs - minDelayMs)) * 0.001) * sampleRate;
    const double delaySamplesR = ((minDelayMs + triInv * (maxDelayMs - minDelayMs)) * 0.001) * sampleRate;

    const double hiss = noiseEnabled ? prng_.nextFloat() * 0.00038 : 0.0;
    const double driven = safeFeedbackLimit(input + hiss, 2.5, 3.5);

    bufL_[static_cast<size_t>(writePos_)] = static_cast<float>(driven);
    bufR_[static_cast<size_t>(writePos_)] = static_cast<float>(driven);

    const double wetL = readInterp(bufL_, delaySamplesL);
    const double wetR = readInterp(bufR_, delaySamplesR);

    if (cachedSr_ != sampleRate) {
      cachedSr_ = sampleRate;
      lpCoeff_ = 1.0 - std::exp((-TWO_PI * 9500.0) / sampleRate);
    }
    lpL_ += (wetL - lpL_) * lpCoeff_;
    lpL2_ += (lpL_ - lpL2_) * lpCoeff_;
    lpR_ += (wetR - lpR_) * lpCoeff_;
    lpR2_ += (lpR_ - lpR2_) * lpCoeff_;

    writePos_ = (writePos_ + 1) & bufMask_;

    // Complementary-phase BBD stereo output stage (dry + wetL on L, dry - wetR on R)
    outL = safeAudioRail(input * 0.72 + lpL2_ * 0.62);
    outR = safeAudioRail(input * 0.72 - lpR2_ * 0.62);
  }

private:
  double readInterp(const std::vector<float>& buf, double delaySamples) const noexcept {
    const double readPos = static_cast<double>(writePos_) - delaySamples;
    const double fl = std::floor(readPos);
    const int idx0 = static_cast<int>(fl);
    const double frac = readPos - fl;
    const int i0 = idx0 & bufMask_;
    const int i1 = (idx0 + 1) & bufMask_;
    return static_cast<double>(buf[static_cast<size_t>(i0)]) +
           (static_cast<double>(buf[static_cast<size_t>(i1)]) - static_cast<double>(buf[static_cast<size_t>(i0)])) * frac;
  }

  std::vector<float> bufL_;
  std::vector<float> bufR_;
  int bufMask_ = 2047;
  int writePos_ = 0;
  double lfoPhase_ = 0.0;
  double lpL_ = 0.0, lpR_ = 0.0;
  double lpL2_ = 0.0, lpR2_ = 0.0;
  Xorshift32 prng_{0x4242106u};
  double cachedSr_ = -1.0;
  double lpCoeff_ = 0.0;
};

// ============================================================================
// Analog Filter Suite (1:1 port of src/dsp/common/filters.ts)
// ============================================================================
inline double satScale(double x, double satThreshold) noexcept {
  return fastTanh(x / satThreshold) * satThreshold;
}

class Ladder24Filter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(double input, double cutoffHz, double emphasis, double sampleRate) noexcept {
    const double fs = sampleRate * 2.0;
    const double fc = clamp(cutoffHz, 12.0, fs * 0.42);
    if (sampleRate != cSr_ || std::abs(fc - cFc_) > fc * 0.0005) {
      cSr_ = sampleRate;
      cFc_ = fc;
      const double g = std::tan((PI * fc) / fs);
      const double G = g / (1.0 + g);
      cG_ = G;
      cOneMinusG_ = 1.0 - G;
      const double G2 = G * G;
      cG2_ = G2;
      cG3_ = G2 * G;
      cG4_ = G2 * G2;
    }
    const double G = cG_, oneMinusG = cOneMinusG_, G2 = cG2_, G3 = cG3_, G4 = cG4_;
    const double k = clamp(emphasis, 0.0, 1.0) * 4.55;
    constexpr double sat = 2.15;

    double out = 0.0;
    for (int os = 0; os < 2; ++os) {
      thermal_ = -thermal_;
      const double sig = input + thermal_ * 0.5;
      const double S = oneMinusG * (G3 * s1_ + G2 * s2_ + G * s3_ + s4_);
      const double u = (sig - k * S) / (1.0 + k * G4);
      const double drive = satScale(u, sat);

      const double v1 = (drive - s1_) * G;
      const double y1 = satScale(v1 + s1_, sat);
      s1_ = y1 + v1;

      const double v2 = (y1 - s2_) * G;
      const double y2 = satScale(v2 + s2_, sat);
      s2_ = y2 + v2;

      const double v3 = (y2 - s3_) * G;
      const double y3 = satScale(v3 + s3_, sat);
      s3_ = y3 + v3;

      const double v4 = (y3 - s4_) * G;
      const double y4 = satScale(v4 + s4_, sat);
      s4_ = y4 + v4;
      out = y4;
    }
    return out;
  }

private:
  double s1_ = 0.0, s2_ = 0.0, s3_ = 0.0, s4_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0, cFc_ = -1.0, cG_ = 0.0, cOneMinusG_ = 1.0, cG2_ = 0.0, cG3_ = 0.0, cG4_ = 0.0;
};

class Mvs20Filter {
public:
  void reset() noexcept { hp1_ = hp2_ = lp1_ = lp2_ = 0.0; }

  double process(
      double input,
      double hpfHz,
      double hpfPeak,
      double lpfHz,
      double lpfPeak,
      double sampleRate,
      bool isV35) noexcept {
    const double fs = sampleRate * 2.0;
    const double hpFc = clamp(hpfHz, 15.0, fs * 0.41);
    const double lpFc = clamp(lpfHz, 20.0, fs * 0.41);
    if (sampleRate != cSr_) {
      cSr_ = sampleRate;
      cHpFc_ = -1.0;
      cLpFc_ = -1.0;
    }
    if (std::abs(hpFc - cHpFc_) > hpFc * 0.0005) {
      cHpFc_ = hpFc;
      const double gHp = std::tan((PI * hpFc) / fs);
      const double GHp = gHp / (1.0 + gHp);
      cGHp_ = GHp;
      cOneMinusGHp_ = 1.0 - GHp;
    }
    if (std::abs(lpFc - cLpFc_) > lpFc * 0.0005) {
      cLpFc_ = lpFc;
      const double gLp = std::tan((PI * lpFc) / fs);
      const double GLp = gLp / (1.0 + gLp);
      cGLp_ = GLp;
      cOneMinusGLp_ = 1.0 - GLp;
    }
    const double GHp = cGHp_, oneMinusGHp = cOneMinusGHp_;
    const double GLp = cGLp_, oneMinusGLp = cOneMinusGLp_;
    const double resHp = clamp(hpfPeak, 0.0, 1.0) * (isV35 ? 2.38 : 2.28);
    const double resLp = clamp(lpfPeak, 0.0, 1.0) * (isV35 ? 2.42 : 2.32);

    double out = 0.0;
    for (int os = 0; os < 2; ++os) {
      thermal_ = -thermal_;
      const double sig = input + thermal_ * 0.5;

      const double SHp = oneMinusGHp * (hp2_ - GHp * hp1_);
      const double uHpLin = (sig + resHp * SHp) / (1.0 - resHp * GHp * oneMinusGHp);
      const double yHp2Est = GHp * oneMinusGHp * (uHpLin - hp1_) + oneMinusGHp * hp2_;
      const double hpRaw = yHp2Est * resHp;
      const double hpClip = isV35 ? asymSat(hpRaw, 1.18) / 1.18 : diodeClip(hpRaw, 0.96);
      const double fbGainHp = std::abs(hpRaw) > 1e-5 ? clamp(hpClip / hpRaw, 0.0, 1.15) : 1.0;
      const double uHp = (sig + resHp * fbGainHp * SHp) / (1.0 - resHp * fbGainHp * GHp * oneMinusGHp);

      const double vHp1 = (uHp - hp1_) * GHp;
      const double yHp1 = vHp1 + hp1_;
      hp1_ = yHp1 + vHp1;
      const double hpOut1 = uHp - yHp1;

      const double vHp2 = (hpOut1 - hp2_) * GHp;
      const double yHp2 = vHp2 + hp2_;
      hp2_ = yHp2 + vHp2;
      const double hpOut2 = hpOut1 - yHp2;

      // Rev 1 (V35) HPF is 6 dB/oct (1 HP + 1 LP feedback); Rev 2 (KLM-307 LM13600) cascades 2 HP stages (12 dB/oct)
      const double hpSig = isV35 ? hpOut1 : hpOut2;
      const double afterHpf = isV35 ? satScale(hpSig, 1.48) : satScale(hpSig, 2.05);

      const double SLp = oneMinusGLp * (oneMinusGLp * lp1_ - lp2_);
      const double uLpLin = (afterHpf + resLp * SLp) / (1.0 - resLp * GLp * oneMinusGLp);
      const double bpLpEst = GLp * oneMinusGLp * uLpLin + SLp;
      const double lpRaw = bpLpEst * resLp;
      const double lpClip = isV35 ? asymSat(lpRaw, 1.2) / 1.2 : diodeClip(lpRaw, 0.94);
      const double fbGainLp = std::abs(lpRaw) > 1e-5 ? clamp(lpClip / lpRaw, 0.0, 1.15) : 1.0;
      const double uLp = (afterHpf + resLp * fbGainLp * SLp) / (1.0 - resLp * fbGainLp * GLp * oneMinusGLp);

      const double vLp1 = (uLp - lp1_) * GLp;
      const double yLp1 = vLp1 + lp1_;
      lp1_ = yLp1 + vLp1;

      const double vLp2 = (yLp1 - lp2_) * GLp;
      const double yLp2 = vLp2 + lp2_;
      lp2_ = yLp2 + vLp2;

      out = isV35 ? satScale(yLp2, 1.55) : satScale(yLp2, 2.15);
    }
    return out;
  }

private:
  double hp1_ = 0.0, hp2_ = 0.0, lp1_ = 0.0, lp2_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0, cHpFc_ = -1.0, cLpFc_ = -1.0;
  double cGHp_ = 0.0, cOneMinusGHp_ = 1.0, cGLp_ = 0.0, cOneMinusGLp_ = 1.0;
};

class Ir3109Filter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(double input, double cutoffHz, double resonance, double sampleRate, bool isShLol) noexcept {
    const double fs = sampleRate * 2.0;
    const double fc = clamp(cutoffHz, 15.0, fs * 0.42);
    if (sampleRate != cSr_ || std::abs(fc - cFc_) > fc * 0.0005) {
      cSr_ = sampleRate;
      cFc_ = fc;
      const double g = std::tan((PI * fc) / fs);
      const double G = g / (1.0 + g);
      cG_ = G;
      cOneMinusG_ = 1.0 - G;
      const double G2 = G * G;
      cG2_ = G2;
      cG3_ = G2 * G;
      cG4_ = G2 * G2;
    }
    const double G = cG_, oneMinusG = cOneMinusG_, G2 = cG2_, G3 = cG3_, G4 = cG4_;
    const double r = clamp(resonance, 0.0, 1.0);
    const double k = r * (isShLol ? 4.48 : 4.35);
    constexpr double sat = 2.25;

    double out = 0.0;
    for (int os = 0; os < 2; ++os) {
      thermal_ = -thermal_;
      const double compInput = (!isShLol ? input * (1.0 + r * 0.45) : input) + thermal_ * 0.5;
      const double S = oneMinusG * (G3 * s1_ + G2 * s2_ + G * s3_ + s4_);
      const double fb = isShLol ? diodeClip(S, 1.15) : satScale(S, sat);
      const double u = (compInput - k * fb) / (1.0 + k * G4);
      const double drive = satScale(u, sat);

      const double v1 = (drive - s1_) * G;
      const double y1 = v1 + s1_;
      s1_ = y1 + v1;

      const double v2 = (y1 - s2_) * G;
      const double y2 = v2 + s2_;
      s2_ = y2 + v2;

      const double v3 = (y2 - s3_) * G;
      const double y3 = v3 + s3_;
      s3_ = y3 + v3;

      const double v4 = (y3 - s4_) * G;
      const double y4 = v4 + s4_;
      s4_ = y4 + v4;
      out = y4;
    }
    return isShLol ? out * (1.0 + r * 0.22) : out;
  }

private:
  double s1_ = 0.0, s2_ = 0.0, s3_ = 0.0, s4_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0, cFc_ = -1.0, cG_ = 0.0, cOneMinusG_ = 1.0, cG2_ = 0.0, cG3_ = 0.0, cG4_ = 0.0;
};

class ProfitFilter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(double input, double cutoffHz, double resonance, double sampleRate, bool isRev2Ssm) noexcept {
    const double fs = sampleRate * 2.0;
    const double fc = clamp(cutoffHz, 18.0, fs * 0.42);
    if (sampleRate != cSr_ || std::abs(fc - cFc_) > fc * 0.0005) {
      cSr_ = sampleRate;
      cFc_ = fc;
      const double g = std::tan((PI * fc) / fs);
      const double G = g / (1.0 + g);
      cG_ = G;
      cOneMinusG_ = 1.0 - G;
      const double G2 = G * G;
      cG2_ = G2;
      cG3_ = G2 * G;
      cG4_ = G2 * G2;
    }
    const double G = cG_, oneMinusG = cOneMinusG_, G2 = cG2_, G3 = cG3_, G4 = cG4_;
    const double r = clamp(resonance, 0.0, 1.0);
    const double k = r * (isRev2Ssm ? 4.45 : 4.4);
    const double sat = isRev2Ssm ? 1.85 : 2.6;

    double out = 0.0;
    for (int os = 0; os < 2; ++os) {
      thermal_ = -thermal_;
      const double sig = input + thermal_ * 0.5;
      const double S = oneMinusG * (G3 * s1_ + G2 * s2_ + G * s3_ + s4_);
      const double u = (sig - k * S) / (1.0 + k * G4);
      const double d = satScale(u, sat);
      if (isRev2Ssm) {
        const double v1 = (d - s1_) * G;
        const double y1 = satScale(v1 + s1_, sat);
        s1_ = y1 + v1;
        const double v2 = (y1 - s2_) * G;
        const double y2 = satScale(v2 + s2_, sat);
        s2_ = y2 + v2;
        const double v3 = (y2 - s3_) * G;
        const double y3 = satScale(v3 + s3_, sat);
        s3_ = y3 + v3;
        const double v4 = (y3 - s4_) * G;
        const double y4 = satScale(v4 + s4_, sat);
        s4_ = y4 + v4;
        out = y4;
      } else {
        const double v1 = (d - s1_) * G;
        const double y1 = v1 + s1_;
        s1_ = y1 + v1;
        const double v2 = (y1 - s2_) * G;
        const double y2 = v2 + s2_;
        s2_ = y2 + v2;
        const double v3 = (y2 - s3_) * G;
        const double y3 = v3 + s3_;
        s3_ = y3 + v3;
        const double v4 = (y3 - s4_) * G;
        const double y4 = v4 + s4_;
        s4_ = y4 + v4;
        out = y4 * (1.0 + r * 0.28);
      }
    }
    return out;
  }

private:
  double s1_ = 0.0, s2_ = 0.0, s3_ = 0.0, s4_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0, cFc_ = -1.0, cG_ = 0.0, cOneMinusG_ = 1.0, cG2_ = 0.0, cG3_ = 0.0, cG4_ = 0.0;
};

enum class OvFilterMode : uint8_t { Vxa24 = 0, Vxa12, Sem12 };

class OvFilter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(
      double input,
      double cutoffHz,
      double resonance,
      double sampleRate,
      OvFilterMode mode,
      double svfMorph = 0.0,
      bool svfBandpass = false) noexcept {
    const double fs = sampleRate * 2.0;
    const double fc = clamp(cutoffHz, 18.0, fs * 0.42);
    if (sampleRate != cSr_ || std::abs(fc - cFc_) > fc * 0.0005) {
      cSr_ = sampleRate;
      cFc_ = fc;
      const double g = std::tan((PI * fc) / fs);
      cg_ = g;
      const double G = g / (1.0 + g);
      cG_ = G;
      cOneMinusG_ = 1.0 - G;
      const double G2 = G * G;
      cG2_ = G2;
      cG3_ = G2 * G;
      cG4_ = G2 * G2;
    }
    constexpr double sat = 2.45;
    const double r = clamp(resonance, 0.0, 1.0);

    if (mode == OvFilterMode::Vxa24) {
      const double G = cG_, oneMinusG = cOneMinusG_, G2 = cG2_, G3 = cG3_, G4 = cG4_;
      const double k = r * 4.38;
      double out = 0.0;
      for (int os = 0; os < 2; ++os) {
        thermal_ = -thermal_;
        const double sig = input + thermal_ * 0.5;
        const double S = oneMinusG * (G3 * s1_ + G2 * s2_ + G * s3_ + s4_);
        const double u = satScale((sig - k * S) / (1.0 + k * G4), sat);

        const double v1 = (u - s1_) * G;
        const double y1 = v1 + s1_;
        s1_ = y1 + v1;
        const double v2 = (y1 - s2_) * G;
        const double y2 = v2 + s2_;
        s2_ = y2 + v2;
        const double v3 = (y2 - s3_) * G;
        const double y3 = v3 + s3_;
        s3_ = y3 + v3;
        const double v4 = (y3 - s4_) * G;
        const double y4 = v4 + s4_;
        s4_ = y4 + v4;
        out = y4;
      }
      return out * (1.0 + r * 0.22);
    }

    const double g = cg_;
    // V-Xa A5 2-pole CEM3320 LPF self-oscillates smoothly with mild bass compensation; Sem12 stays discrete SEM SVF
    const double damp = mode == OvFilterMode::Sem12 ? (2.0 - r * 1.94) : (2.0 - r * 1.96);
    const double denom = 1.0 + g * (g + damp);
    double out = 0.0;
    for (int os = 0; os < 2; ++os) {
      const double hp = (input - (damp + g) * s1_ - s2_) / denom;
      const double v1 = g * hp;
      const double bp = satScale(v1 + s1_, sat);
      s1_ = bp + v1;
      const double v2 = g * bp;
      const double lp = satScale(v2 + s2_, sat);
      s2_ = lp + v2;

      if (mode == OvFilterMode::Vxa12) {
        out = lp * (1.0 + r * 0.14);
      } else if (svfBandpass) {
        out = bp;
      } else {
        const double m = clamp(svfMorph, 0.0, 1.0);
        out = lp * (1.0 - m) + hp * m;
      }
    }
    return out;
  }

private:
  double s1_ = 0.0, s2_ = 0.0, s3_ = 0.0, s4_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0, cFc_ = -1.0, cg_ = 0.0, cG_ = 0.0, cOneMinusG_ = 1.0, cG2_ = 0.0, cG3_ = 0.0, cG4_ = 0.0;
};

class Carp2600Filter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(double input, double cutoffHz, double resonance, double sampleRate, bool isRev14012) noexcept {
    const double fs = sampleRate * 2.0;
    const double maxHz = !isRev14012 ? std::min(11800.0, fs * 0.4) : fs * 0.42;
    const double fc = clamp(cutoffHz, 14.0, maxHz);
    if (sampleRate != cSr_ || std::abs(fc - cFc_) > fc * 0.0005) {
      cSr_ = sampleRate;
      cFc_ = fc;
      const double g = std::tan((PI * fc) / fs);
      const double G = g / (1.0 + g);
      cG_ = G;
      cOneMinusG_ = 1.0 - G;
      const double G2 = G * G;
      cG2_ = G2;
      cG3_ = G2 * G;
      cG4_ = G2 * G2;
    }
    const double G = cG_, oneMinusG = cOneMinusG_, G2 = cG2_, G3 = cG3_, G4 = cG4_;
    const double r = clamp(resonance, 0.0, 1.0);
    const double k = r * (isRev14012 ? 4.5 : 4.38);
    const double sat = isRev14012 ? 1.95 : 2.55;

    double out = 0.0;
    for (int os = 0; os < 2; ++os) {
      thermal_ = -thermal_;
      const double sig = input + thermal_ * 0.5;
      const double S = oneMinusG * (G3 * s1_ + G2 * s2_ + G * s3_ + s4_);
      const double u = satScale((sig - k * S) / (1.0 + k * G4), sat);

      const double v1 = (u - s1_) * G;
      const double y1 = satScale(v1 + s1_, sat);
      s1_ = y1 + v1;
      const double v2 = (y1 - s2_) * G;
      const double y2 = satScale(v2 + s2_, sat);
      s2_ = y2 + v2;
      const double v3 = (y2 - s3_) * G;
      const double y3 = satScale(v3 + s3_, sat);
      s3_ = y3 + v3;
      const double v4 = (y3 - s4_) * G;
      const double y4 = satScale(v4 + s4_, sat);
      s4_ = y4 + v4;
      out = y4;
    }
    return out;
  }

private:
  double s1_ = 0.0, s2_ = 0.0, s3_ = 0.0, s4_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0, cFc_ = -1.0, cG_ = 0.0, cOneMinusG_ = 1.0, cG2_ = 0.0, cG3_ = 0.0, cG4_ = 0.0;
};

// ============================================================================
// RT-Safe Mono Note Stack (Last-Note Priority for Legato / Mono Unison)
// ============================================================================
struct MonoNoteStack {
  std::array<int, 32> notes{};
  int count = 0;

  bool empty() const noexcept { return count <= 0; }
  int top() const noexcept { return count > 0 ? notes[static_cast<size_t>(count - 1)] : 60; }
  void clear() noexcept { count = 0; }

  void remove(int midi) noexcept {
    for (int i = 0; i < count; ++i) {
      if (notes[static_cast<size_t>(i)] == midi) {
        for (int j = i + 1; j < count; ++j) {
          notes[static_cast<size_t>(j - 1)] = notes[static_cast<size_t>(j)];
        }
        --count;
        return;
      }
    }
  }

  void push(int midi) noexcept {
    remove(midi);
    if (count >= static_cast<int>(notes.size())) {
      for (int j = 1; j < count; ++j) {
        notes[static_cast<size_t>(j - 1)] = notes[static_cast<size_t>(j)];
      }
      --count;
    }
    notes[static_cast<size_t>(count++)] = midi;
  }
};

struct DspPatternChainRunner {
  bool enabled = false;
  int activeSlot = 0;
  int barsPlayed = 0;
  std::array<bool, 4> populated{true, false, false, false};
  std::array<int, 4> repeatCounts{1, 0, 0, 0};

  void configure(bool en, int slot, const std::array<bool, 4>& pop, const std::array<int, 4>& reps) noexcept {
    enabled = en;
    const int clampedSlot = (slot >= 0 && slot < 4) ? slot : 0;
    if (clampedSlot != activeSlot) {
      activeSlot = clampedSlot;
      barsPlayed = 0;
    }
    if (!enabled) barsPlayed = 0;
    populated = pop;
    for (size_t i = 0; i < 4; ++i) {
      repeatCounts[i] = std::max(0, std::min(8, reps[i]));
    }
  }

  void resetBarProgress() noexcept {
    barsPlayed = 0;
  }

  // Called strictly on the exact sample where step 15 wraps to step 0, BEFORE step 0 triggers.
  bool advanceOnBarWrap(int& outNewSlot) noexcept {
    if (!enabled) return false;
    const int curTarget = std::max(1, repeatCounts[static_cast<size_t>(activeSlot)]);
    ++barsPlayed;
    if (barsPlayed < curTarget) return false;
    barsPlayed = 0;
    for (int offset = 1; offset <= 4; ++offset) {
      const int cand = (activeSlot + offset) & 3;
      if (populated[static_cast<size_t>(cand)] && repeatCounts[static_cast<size_t>(cand)] > 0) {
        if (cand != activeSlot) {
          activeSlot = cand;
          outNewSlot = cand;
          return true;
        }
        return false;
      }
    }
    return false;
  }
};

// ============================================================================
// Abstract Instrument Interfaces (matching src/dsp/common/types.ts)
// ============================================================================
class SynthInstrument {
public:
  virtual ~SynthInstrument() = default;
  virtual void noteOn(int midi, double velocity) = 0;
  virtual void noteOff(int midi) = 0;
  virtual void allNotesOff() = 0;
  virtual void setParam(const std::string& key, const ParamVal& value) = 0;
  virtual void setParams(const ParamMap& params) {
    for (const auto& [k, v] : params) setParam(k, v);
  }
  virtual void setPitchBend(double norm) = 0;
  virtual void setModWheel(double norm) = 0;
  virtual void setEnvironment(const EnvironmentState&) {}
  virtual bool getClockPosition(double /*sampleRate*/, SequencerClockPosition& /*out*/) const { return false; }
  virtual void alignClockPosition(int /*step*/, double /*frac*/, double /*sampleRate*/) {}
  virtual void setStepRepeat(bool /*active*/, int /*lengthSteps*/) {}
  // SLIP: the sequencer keeps counting under the repeat and release jumps to that position.
  void setRepeatSlip(bool slip) noexcept { repeatSlip_ = slip; }
 protected:
  bool repeatSlip_ = false;
 public:
  virtual bool hasActiveAudio() const = 0;
  virtual void process(float* outL, float* outR, int numSamples, double sampleRate) = 0;

  // Velocity curve & dead-zone transfer function shared by MOD Velocity card & per-voice voiceAmp:
  // curve: 0=LIN, 1=SOFT (x^2), 2=HARD (sqrt(x)), 3=S-CRV (smoothstep), 4=DEEP (x^3 / wide piano)
  static inline double shapeVelocity(double rawVel, int curve, double deadMin, double deadMax) noexcept {
    const double dMin = clamp(deadMin, 0.0, 0.95);
    const double dMax = clamp(deadMax, dMin + 0.05, 1.0);
    const double v = clamp(rawVel, 0.0, 1.0);
    if (v <= dMin) return 0.0;
    if (v >= dMax) return 1.0;
    const double t = (v - dMin) / (dMax - dMin);
    switch (curve) {
      case 1: return t * t;                           // SOFT
      case 2: return std::sqrt(t);                    // HARD
      case 3: return t * t * (3.0 - 2.0 * t);         // S-CRV
      case 4: return t * t * t;                       // DEEP
      default: return t;                              // LIN
    }
  }

  // Per-voice Velocity -> VCA modulation (driven strictly by VELOCITY -> <inst>.voiceAmp route).
  // Inactive by default (returns 1.0) so existing presets and DAW projects remain 100% bit-exact.
  void setVoiceAmpVelMod(bool enabled, double minVal, double maxVal,
                         int curve = 0, double deadMin = 0.0, double deadMax = 1.0) noexcept {
    velAmpModEnabled_ = enabled;
    velAmpModMin_ = clamp(minVal, 0.0, 1.0);
    velAmpModMax_ = clamp(maxVal, 0.0, 1.0);
    velAmpCurve_ = std::clamp(curve, 0, 4);
    velAmpDeadMin_ = clamp(deadMin, 0.0, 0.95);
    velAmpDeadMax_ = clamp(deadMax, velAmpDeadMin_ + 0.05, 1.0);
  }
  double computeVoiceAmpScale(double velocity) const noexcept {
    if (!velAmpModEnabled_) return 1.0;
    const double lo = std::min(velAmpModMin_, velAmpModMax_);
    const double hi = std::max(velAmpModMin_, velAmpModMax_);
    const double curved = shapeVelocity(velocity, velAmpCurve_, velAmpDeadMin_, velAmpDeadMax_);
    return lo + (hi - lo) * curved;
  }

protected:
  bool velAmpModEnabled_ = false;
  double velAmpModMin_ = 0.0;
  double velAmpModMax_ = 1.0;
  int velAmpCurve_ = 0;
  double velAmpDeadMin_ = 0.0;
  double velAmpDeadMax_ = 1.0;
};

class DrumInstrument {
public:
  virtual ~DrumInstrument() = default;
  virtual void triggerPad(const std::string& padId, double velocity) = 0;
  virtual void setParam(const std::string& key, const ParamVal& value) = 0;
  virtual void setParams(const ParamMap& params) {
    for (const auto& [k, v] : params) setParam(k, v);
  }
  virtual void setPatternStep(int step, const std::string& voiceId, bool active, int accentTriState = -1) = 0;
  virtual void setSequencerState(bool playing, double bpm) = 0;
  virtual void stopAllVoices() {}
  virtual int getCurrentStep() const = 0;
  virtual void setEnvironment(const EnvironmentState&) {}
  virtual bool getClockPosition(double /*sampleRate*/, SequencerClockPosition& /*out*/) const { return false; }
  virtual void alignClockPosition(int /*step*/, double /*frac*/, double /*sampleRate*/) {}
  virtual void setStepRepeat(bool /*active*/, int /*lengthSteps*/) {}
  // SLIP: the sequencer keeps counting under the repeat and release jumps to that position.
  void setRepeatSlip(bool slip) noexcept { repeatSlip_ = slip; }
 protected:
  bool repeatSlip_ = false;
 public:
  virtual void clearPatternChainSlot(int /*slotIdx*/) {}
  virtual void setPatternChainSlotStep(int /*slotIdx*/, int /*step*/, const std::string& /*voiceId*/, bool /*active*/, int /*accentTriState*/ = -1) {}
  virtual void setPatternChainConfig(bool /*enabled*/, int /*activeSlot*/, const std::array<bool, 4>& /*populated*/, const std::array<int, 4>& /*repeatCounts*/) {}
  virtual int getActivePatternSlot() const { return -1; }
  virtual bool hasActiveAudio() const = 0;
  virtual void process(float* outL, float* outR, int numSamples, double sampleRate) = 0;
};

} // namespace VibeVolt::Dsp
