#include "SynthsPart2.h"

namespace VibeVolt::Dsp {

namespace {

inline double safePow(double base, double exp) noexcept {
  return std::pow(base > 0.0 ? base : 0.0, exp);
}

inline LfoShape parseLfoShape(std::string_view s) noexcept {
  if (s == "tri") return LfoShape::Tri;
  if (s == "sine") return LfoShape::Sine;
  if (s == "saw") return LfoShape::Saw;
  if (s == "rev_saw") return LfoShape::RevSaw;
  if (s == "square") return LfoShape::Square;
  if (s == "sh") return LfoShape::Sh;
  return LfoShape::Sh;
}

inline JpOsc1Wave parseJpOsc1Wave(std::string_view s) noexcept {
  if (s == "hypersaw") return JpOsc1Wave::HyperSaw;
  if (s == "tri_mod") return JpOsc1Wave::TriMod;
  if (s == "feedback") return JpOsc1Wave::Feedback;
  if (s == "saw") return JpOsc1Wave::Saw;
  if (s == "pulse" || s == "square") return JpOsc1Wave::Pulse;
  if (s == "tri") return JpOsc1Wave::Tri;
  if (s == "noise") return JpOsc1Wave::Noise;
  return JpOsc1Wave::None;
}

inline JpOsc2Wave parseJpOsc2Wave(std::string_view s) noexcept {
  if (s == "saw") return JpOsc2Wave::Saw;
  if (s == "pulse" || s == "square") return JpOsc2Wave::Pulse;
  if (s == "tri") return JpOsc2Wave::Tri;
  if (s == "noise") return JpOsc2Wave::Noise;
  return JpOsc2Wave::None;
}

inline JpFilterType parseJpFilterType(std::string_view s) noexcept {
  if (s == "hpf") return JpFilterType::Hpf;
  if (s == "bpf") return JpFilterType::Bpf;
  return JpFilterType::Lpf;
}

inline XpandaFilterMode parseXpandaFilterMode(std::string_view s) noexcept {
  if (s == "lp4") return XpandaFilterMode::Lp4;
  if (s == "lp3") return XpandaFilterMode::Lp3;
  if (s == "lp2") return XpandaFilterMode::Lp2;
  if (s == "lp1") return XpandaFilterMode::Lp1;
  if (s == "hp3") return XpandaFilterMode::Hp3;
  if (s == "hp2") return XpandaFilterMode::Hp2;
  if (s == "hp1") return XpandaFilterMode::Hp1;
  if (s == "bp4") return XpandaFilterMode::Bp4;
  if (s == "bp2") return XpandaFilterMode::Bp2;
  if (s == "notch2") return XpandaFilterMode::Notch2;
  if (s == "ap3") return XpandaFilterMode::Ap3;
  if (s == "ph3_lp1") return XpandaFilterMode::Ph3Lp1;
  if (s == "hp2_lp1") return XpandaFilterMode::Hp2Lp1;
  if (s == "hp3_lp1") return XpandaFilterMode::Hp3Lp1;
  if (s == "notch_lp1") return XpandaFilterMode::NotchLp1;
  return XpandaFilterMode::Lp4;
}

inline XpandaModSource parseXpandaModSource(std::string_view s) noexcept {
  if (s == "env1") return XpandaModSource::Env1;
  if (s == "env2") return XpandaModSource::Env2;
  if (s == "env3") return XpandaModSource::Env3;
  if (s == "lfo1") return XpandaModSource::Lfo1;
  if (s == "lfo2") return XpandaModSource::Lfo2;
  if (s == "lfo3") return XpandaModSource::Lfo3;
  if (s == "ramp") return XpandaModSource::Ramp;
  if (s == "vel") return XpandaModSource::Vel;
  if (s == "kbd") return XpandaModSource::Kbd;
  if (s == "wheel") return XpandaModSource::Wheel;
  if (s == "trk") return XpandaModSource::Trk;
  if (s == "lag") return XpandaModSource::Lag;
  if (s == "ramp2") return XpandaModSource::Ramp2;
  return XpandaModSource::None;
}

inline XpandaModDest parseXpandaModDest(std::string_view s) noexcept {
  if (s == "vco1Pitch") return XpandaModDest::Vco1Pitch;
  if (s == "vco2Pitch") return XpandaModDest::Vco2Pitch;
  if (s == "vco12Pitch") return XpandaModDest::Vco12Pitch;
  if (s == "vco1Pw") return XpandaModDest::Vco1Pw;
  if (s == "vco2Pw") return XpandaModDest::Vco2Pw;
  if (s == "fmAmt") return XpandaModDest::FmAmt;
  if (s == "cutoff") return XpandaModDest::Cutoff;
  if (s == "resonance") return XpandaModDest::Resonance;
  if (s == "vca") return XpandaModDest::Vca;
  if (s == "lfo1Rate") return XpandaModDest::Lfo1Rate;
  if (s == "pan") return XpandaModDest::Pan;
  if (s == "vco1Lvl") return XpandaModDest::Vco1Lvl;
  if (s == "vco2Lvl") return XpandaModDest::Vco2Lvl;
  if (s == "noiseLvl") return XpandaModDest::NoiseLvl;
  if (s == "lfo2Rate") return XpandaModDest::Lfo2Rate;
  if (s == "fltEnvAmt") return XpandaModDest::FltEnvAmt;
  return XpandaModDest::None;
}

inline XpandaTrkShape parseXpandaTrkShape(std::string_view s) noexcept {
  if (s == "linear") return XpandaTrkShape::Linear;
  if (s == "exp") return XpandaTrkShape::Exp;
  if (s == "s_curve") return XpandaTrkShape::SCurve;
  if (s == "bell") return XpandaTrkShape::Bell;
  if (s == "inv_v") return XpandaTrkShape::InvV;
  if (s == "step") return XpandaTrkShape::Step;
  return XpandaTrkShape::SCurve;
}

inline XpandaFmDest parseXpandaFmDest(std::string_view s) noexcept {
  if (s == "vco1") return XpandaFmDest::Vco1;
  if (s == "vcf") return XpandaFmDest::Vcf;
  return XpandaFmDest::None;
}

inline double polyBlampTri(double p, double dt) noexcept {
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
  return tri;
}

// ----------------------------------------------------------------------------
// CARP 26 Waveform Maps
// ----------------------------------------------------------------------------
constexpr std::array<WaveShape, 3> ARP_WAVE_VCO1 = {WaveShape::Saw, WaveShape::Square, WaveShape::Pulse};
constexpr std::array<WaveShape, 4> ARP_WAVE_VCO2 = {WaveShape::Saw, WaveShape::Tri, WaveShape::Pulse, WaveShape::Square};
constexpr std::array<WaveShape, 3> ARP_WAVE_VCO3 = {WaveShape::Saw, WaveShape::Pulse, WaveShape::Tri};

// ----------------------------------------------------------------------------
// XD7 Exact YM21280 (OPS) Silicon Algorithm ROM (Ken Shirriff die extraction)
// ----------------------------------------------------------------------------
struct Xd7RomEntry {
  uint8_t sel;
  uint8_t fren;
  uint8_t mrenC;
  uint8_t mrenD;
  uint8_t com;
};

using Xd7AlgRomRow = std::array<Xd7RomEntry, 6>;

constexpr Xd7RomEntry parseXd7Entry(const char* s) noexcept {
  // Format: "sel/fren mrenC mrenD/com", e.g. "1/100/0"
  return Xd7RomEntry{
      static_cast<uint8_t>(s[0] - '0'),
      static_cast<uint8_t>(s[2] - '0'),
      static_cast<uint8_t>(s[3] - '0'),
      static_cast<uint8_t>(s[4] - '0'),
      static_cast<uint8_t>(s[6] - '0'),
  };
}

constexpr Xd7AlgRomRow parseXd7Row(
    const char* c0, const char* c1, const char* c2,
    const char* c3, const char* c4, const char* c5) noexcept {
  return Xd7AlgRomRow{
      parseXd7Entry(c0), parseXd7Entry(c1), parseXd7Entry(c2),
      parseXd7Entry(c3), parseXd7Entry(c4), parseXd7Entry(c5),
  };
}

constexpr std::array<Xd7AlgRomRow, 32> XD7_ALG_ROM = {{
    parseXd7Row("1/100/0", "1/000/0", "1/000/1", "0/001/0", "1/010/1", "5/011/0"), // 1
    parseXd7Row("1/000/0", "1/000/0", "1/000/1", "5/001/0", "1/110/1", "0/011/0"), // 2
    parseXd7Row("1/100/0", "1/000/1", "0/001/0", "1/010/0", "1/010/1", "5/011/0"), // 3
    parseXd7Row("1/000/0", "1/000/1", "0/101/0", "1/010/0", "1/010/1", "5/011/0"), // 4
    parseXd7Row("1/100/2", "0/001/0", "1/010/2", "0/011/0", "1/010/2", "5/011/0"), // 5
    parseXd7Row("1/000/2", "0/101/0", "1/010/2", "0/011/0", "1/010/2", "5/011/0"), // 6
    parseXd7Row("1/100/0", "0/001/0", "2/011/1", "0/001/0", "1/010/1", "5/011/0"), // 7
    parseXd7Row("1/000/0", "5/001/0", "2/111/1", "0/001/0", "1/010/1", "0/011/0"), // 8
    parseXd7Row("1/000/0", "0/001/0", "2/011/1", "5/001/0", "1/110/1", "0/011/0"), // 9
    parseXd7Row("0/001/0", "2/011/1", "5/001/0", "1/110/0", "1/010/1", "0/011/0"), // 10
    parseXd7Row("0/101/0", "2/011/1", "0/001/0", "1/010/0", "1/010/1", "5/011/0"), // 11
    parseXd7Row("0/001/0", "0/011/0", "2/011/1", "5/001/0", "1/110/1", "0/011/0"), // 12
    parseXd7Row("0/101/0", "0/011/0", "2/011/1", "0/001/0", "1/010/1", "5/011/0"), // 13
    parseXd7Row("0/101/0", "2/011/0", "1/000/1", "0/001/0", "1/010/1", "5/011/0"), // 14
    parseXd7Row("0/001/0", "2/011/0", "1/000/1", "5/001/0", "1/110/1", "0/011/0"), // 15
    parseXd7Row("1/100/0", "0/001/0", "1/010/0", "0/011/0", "2/011/0", "5/001/0"), // 16
    parseXd7Row("1/000/0", "0/001/0", "1/010/0", "5/011/0", "2/111/0", "0/001/0"), // 17
    parseXd7Row("1/000/0", "1/000/0", "5/001/0", "0/111/0", "2/011/0", "0/001/0"), // 18
    parseXd7Row("1/100/2", "4/001/2", "0/011/0", "1/010/0", "1/010/2", "5/011/0"), // 19
    parseXd7Row("0/001/0", "2/011/2", "5/001/0", "1/110/2", "4/011/2", "0/011/0"), // 20
    parseXd7Row("1/001/3", "3/001/3", "5/011/0", "1/110/3", "4/011/3", "0/011/0"), // 21
    parseXd7Row("1/100/3", "4/001/3", "4/011/3", "0/011/0", "1/010/3", "5/011/0"), // 22
    parseXd7Row("1/100/3", "4/001/3", "0/011/0", "1/010/3", "0/011/3", "5/011/0"), // 23
    parseXd7Row("1/100/4", "4/001/4", "4/011/4", "0/011/4", "0/011/4", "5/011/0"), // 24
    parseXd7Row("1/100/4", "4/001/4", "0/011/4", "0/011/4", "0/011/4", "5/011/0"), // 25
    parseXd7Row("0/101/0", "2/011/2", "0/001/0", "1/010/2", "0/011/2", "5/011/0"), // 26
    parseXd7Row("0/001/0", "2/011/2", "5/001/0", "1/110/2", "0/011/2", "0/011/0"), // 27
    parseXd7Row("5/001/0", "1/110/0", "1/010/2", "0/011/0", "1/010/2", "0/011/2"), // 28
    parseXd7Row("1/100/3", "0/001/0", "1/010/3", "0/011/3", "0/011/3", "5/011/0"), // 29
    parseXd7Row("5/001/0", "1/110/0", "1/010/3", "0/011/3", "0/011/3", "0/011/3"), // 30
    parseXd7Row("1/100/4", "0/001/4", "0/011/4", "0/011/4", "0/011/4", "5/011/0"), // 31
    parseXd7Row("0/101/5", "0/011/5", "0/011/5", "0/011/5", "0/011/5", "5/011/5"), // 32
}};

constexpr int XD7_SINE_ROM_SIZE = 4096;

const std::array<double, XD7_SINE_ROM_SIZE>& xd7LogSineRom() {
  static const auto rom = []() {
    std::array<double, XD7_SINE_ROM_SIZE> t{};
    for (int i = 0; i < XD7_SINE_ROM_SIZE; ++i) {
      const double s = std::sin(((static_cast<double>(i) + 0.5) / static_cast<double>(XD7_SINE_ROM_SIZE)) * TWO_PI);
      t[static_cast<size_t>(i)] = std::round(s * 8191.0) / 8191.0;
    }
    return t;
  }();
  return rom;
}

constexpr Xd7OperatorParams makeDefaultXd7Op(
    double level = 99.0, double ratio = 1.0,
    double r1 = 95.0, double r2 = 65.0, double r3 = 40.0, double r4 = 65.0,
    double l1 = 99.0, double l2 = 85.0, double l3 = 75.0, double l4 = 0.0) noexcept {
  return Xd7OperatorParams{true, ratio, 0.0, level, 2.0, r1, r2, r3, r4, l1, l2, l3, l4};
}

// ----------------------------------------------------------------------------
// HS8000 HyperSaw Ratios & 11th-Order Szabo Detune Curve LUT
// ----------------------------------------------------------------------------
constexpr std::array<double, 7> HYPERSAW_OFFSETS = {
    -0.11002313,
    -0.06288439,
    -0.01952356,
    0.0,
    0.01991221,
    0.06216538,
    0.10745242,
};

inline double evalJpDetuneCurve(double x) noexcept {
  const double c = clamp(x, 0.0, 1.0);
  const double c2 = c * c;
  const double c3 = c2 * c;
  const double c4 = c2 * c2;
  const double c5 = c4 * c;
  const double c6 = c4 * c2;
  const double c7 = c6 * c;
  const double c8 = c4 * c4;
  const double c9 = c8 * c;
  const double c10 = c8 * c2;
  const double c11 = c10 * c;
  return clamp(
      10028.7312891634 * c11 -
          50818.8652045924 * c10 +
          111363.4808729368 * c9 -
          138150.6761080548 * c8 +
          106649.6679158292 * c7 -
          53046.9642751875 * c6 +
          17019.951858008 * c5 -
          3425.0836591318 * c4 +
          404.2703938388 * c3 -
          24.1878824391 * c2 +
          0.6717417634 * c +
          0.0030115596,
      0.0,
      1.05);
}

const std::array<double, 129>& jpDetuneLut() {
  static const auto lut = []() {
    std::array<double, 129> t{};
    for (int i = 0; i < 129; ++i) {
      t[static_cast<size_t>(i)] = evalJpDetuneCurve(static_cast<double>(i) / 128.0);
    }
    return t;
  }();
  return lut;
}

inline double lookupJpDetuneCurve(double x) noexcept {
  const auto& lut = jpDetuneLut();
  const double idx = clamp(x, 0.0, 1.0) * 128.0;
  const int i0 = static_cast<int>(std::floor(idx));
  const double frac = idx - static_cast<double>(i0);
  const double v0 = lut[static_cast<size_t>(i0)];
  const double v1 = lut[static_cast<size_t>(i0 < 128 ? i0 + 1 : 128)];
  return v0 + (v1 - v0) * frac;
}

// ----------------------------------------------------------------------------
// X-Panda CEM3372 15-Mode Pole-Mixing Buffer Weights
// ----------------------------------------------------------------------------
struct Cem3372Weights {
  double w0, w1, w2, w3, w4, normGain;
};

constexpr std::array<Cem3372Weights, 15> CEM3372_MODES = {{
    {0.0, 0.0, 0.0, 0.0, 1.0, 1.0},  // Lp4
    {0.0, 0.0, 0.0, 1.0, 0.0, 1.0},  // Lp3
    {0.0, 0.0, 1.0, 0.0, 0.0, 1.0},  // Lp2
    {0.0, 1.0, 0.0, 0.0, 0.0, 1.0},  // Lp1
    {1.0, 3.0, 3.0, 1.0, 0.0, 0.92}, // Hp3
    {1.0, 2.0, 1.0, 0.0, 0.0, 0.95}, // Hp2
    {1.0, 1.0, 0.0, 0.0, 0.0, 0.95}, // Hp1
    {0.0, 0.0, 1.0, 2.0, 1.0, 2.15}, // Bp4
    {0.0, 1.0, 1.0, 0.0, 0.0, 1.35}, // Bp2
    {1.0, 2.0, 2.0, 0.0, 0.0, 0.92}, // Notch2
    {1.0, 6.0, 12.0, 8.0, 0.0, 0.85}, // Ap3
    {1.0, 3.0, 6.0, 4.0, 0.0, 0.9},  // Ph3Lp1
    {0.0, 1.0, 2.0, 1.0, 0.0, 2.25}, // Hp2Lp1
    {0.0, 1.0, 3.0, 3.0, 1.0, 2.65}, // Hp3Lp1
    {0.0, 1.0, 2.0, 2.0, 0.0, 1.1},  // NotchLp1
}};

} // namespace

// ============================================================================
// 1. Carp2600Synth Implementation
// ============================================================================
void Carp2600Synth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void Carp2600Synth::noteOn(int midi, double velocity) {
  noteVel_ = clamp(velocity, 0.0, 1.0);
  for (int i = 0; i < noteStackSize_; ++i) {
    if (noteStack_[static_cast<size_t>(i)] == midi) {
      for (int j = i + 1; j < noteStackSize_; ++j) {
        noteStack_[static_cast<size_t>(j - 1)] = noteStack_[static_cast<size_t>(j)];
      }
      --noteStackSize_;
      break;
    }
  }
  const bool wasEmpty = (noteStackSize_ == 0);
  if (noteStackSize_ >= static_cast<int>(noteStack_.size())) {
    for (int j = 1; j < noteStackSize_; ++j) {
      noteStack_[static_cast<size_t>(j - 1)] = noteStack_[static_cast<size_t>(j)];
    }
    --noteStackSize_;
  }
  noteStack_[static_cast<size_t>(noteStackSize_++)] = midi;
  currentMidi_ = midi;
  if (wasEmpty) {
    adsrEnv_.trigger();
    arEnv_.trigger();
  }
}

void Carp2600Synth::noteOff(int midi) {
  for (int i = 0; i < noteStackSize_; ++i) {
    if (noteStack_[static_cast<size_t>(i)] == midi) {
      for (int j = i + 1; j < noteStackSize_; ++j) {
        noteStack_[static_cast<size_t>(j - 1)] = noteStack_[static_cast<size_t>(j)];
      }
      --noteStackSize_;
      break;
    }
  }
  if (noteStackSize_ > 0) {
    currentMidi_ = noteStack_[static_cast<size_t>(noteStackSize_ - 1)];
    if (adsrEnv_.stage == EnvStage::Idle) {
      adsrEnv_.trigger();
      arEnv_.trigger();
    }
  } else {
    adsrEnv_.release();
    arEnv_.release();
  }
}

void Carp2600Synth::allNotesOff() {
  noteStackSize_ = 0;
  adsrEnv_.reset();
  arEnv_.reset();
  filter_.reset();
  sp1_.fill(0.0f);
  sp2_.fill(0.0f);
  sp3_.fill(0.0f);
  spLp_ = 0.0;
  springTailFrames_ = 0;
}

void Carp2600Synth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void Carp2600Synth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void Carp2600Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isRev14012_ = (value.asString() != "rev2_4072");
  else if (key == "vco1Coarse") vco1Coarse_ = value.asNumber(vco1Coarse_);
  else if (key == "vco1Fine") vco1Fine_ = value.asNumber(vco1Fine_);
  else if (key == "vco1Wave") vco1Wave_ = value.asNumber(vco1Wave_);
  else if (key == "vco1LfMode") vco1LfMode_ = value.asBool();
  else if (key == "vco2Coarse") vco2Coarse_ = value.asNumber(vco2Coarse_);
  else if (key == "vco2Fine") vco2Fine_ = value.asNumber(vco2Fine_);
  else if (key == "vco2Wave") vco2Wave_ = value.asNumber(vco2Wave_);
  else if (key == "vco2Pw") vco2Pw_ = value.asNumber(vco2Pw_);
  else if (key == "vco2Sync") vco2Sync_ = value.asBool();
  else if (key == "vco2FmAmt") vco2FmAmt_ = value.asNumber(vco2FmAmt_);
  else if (key == "vco3Coarse") vco3Coarse_ = value.asNumber(vco3Coarse_);
  else if (key == "vco3Fine") vco3Fine_ = value.asNumber(vco3Fine_);
  else if (key == "vco3Wave") vco3Wave_ = value.asNumber(vco3Wave_);
  else if (key == "vco3LfMode") vco3LfMode_ = value.asBool();
  else if (key == "noiseColor") noiseIsWhite_ = (value.asString() == "white");
  else if (key == "shRate") shRate_ = value.asNumber(shRate_);
  else if (key == "shSync") shSync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "shVcoMod") shVcoMod_ = value.asNumber(shVcoMod_);
  else if (key == "shFilterMod") shFilterMod_ = value.asNumber(shFilterMod_);
  else if (key == "vco1Level") vco1Level_ = value.asNumber(vco1Level_);
  else if (key == "vco2Level") vco2Level_ = value.asNumber(vco2Level_);
  else if (key == "vco3Level") vco3Level_ = value.asNumber(vco3Level_);
  else if (key == "ringModLevel") ringModLevel_ = value.asNumber(ringModLevel_);
  else if (key == "noiseLevel") noiseLevel_ = value.asNumber(noiseLevel_);
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "vcfAdsrAmt") vcfAdsrAmt_ = value.asNumber(vcfAdsrAmt_);
  else if (key == "vcfVco2Fm") vcfVco2Fm_ = value.asNumber(vcfVco2Fm_);
  else if (key == "kbdTrack") kbdTrack_ = value.asNumber(kbdTrack_);
  else if (key == "adsrAttack") adsrAttack_ = value.asNumber(adsrAttack_);
  else if (key == "adsrDecay") adsrDecay_ = value.asNumber(adsrDecay_);
  else if (key == "adsrSustain") adsrSustain_ = value.asNumber(adsrSustain_);
  else if (key == "adsrRelease") adsrRelease_ = value.asNumber(adsrRelease_);
  else if (key == "arAttack") arAttack_ = value.asNumber(arAttack_);
  else if (key == "arRelease") arRelease_ = value.asNumber(arRelease_);
  else if (key == "vcaSource") vcaUseAdsr_ = (value.asString() == "adsr");
  else if (key == "portamento") portamento_ = value.asNumber(portamento_);
  else if (key == "springMix") springMix_ = value.asNumber(springMix_);
  else if (key == "vcfDirect") vcfDirect_ = clamp(value.asNumber(vcfDirect_), 0.0, 1.0);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
}

bool Carp2600Synth::hasActiveAudio() const {
  return adsrEnv_.stage != EnvStage::Idle ||
         arEnv_.stage != EnvStage::Idle ||
         springTailFrames_ > 0 ||
         resonance_ > 0.84 ||
         vcfDirect_ > 0.005;
}

void Carp2600Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || sampleRate <= 0.0) return;

  const CircuitEnvFactors env1 = computeCircuitEnvFactors(envImpact_, 1.0, 0.9, -0.35);
  const CircuitEnvFactors env2 = computeCircuitEnvFactors(envImpact_, 1.0, 0.9, 0.4);
  const CircuitEnvFactors env3 = computeCircuitEnvFactors(envImpact_, 1.0, 0.9, -0.1);

  const double portTime = 0.002 + safePow(portamento_, 2.2) * 1.1;
  const double portCoeff = 1.0 - std::exp(-1.0 / (portTime * sampleRate));
  const double shHz = shSync_
                          ? syncedRateHz(syncBpm_, shRate_)
                          : (shRate_ <= 0.001 ? 0.0 : 0.25 * std::pow(80.0, clamp(shRate_, 0.0, 1.0)));
  const double shDt = shHz / sampleRate;

  const WaveShape w1 = ARP_WAVE_VCO1[static_cast<size_t>(clamp(std::round(vco1Wave_), 0.0, 2.0))];
  const WaveShape w2 = ARP_WAVE_VCO2[static_cast<size_t>(clamp(std::round(vco2Wave_), 0.0, 3.0))];
  const WaveShape w3 = ARP_WAVE_VCO3[static_cast<size_t>(clamp(std::round(vco3Wave_), 0.0, 2.0))];

  const double srScale = sampleRate / 48000.0;
  const int spLen1 = static_cast<int>(clamp(std::round(1153.0 * srScale), 64.0, 4094.0));
  const int spLen2 = static_cast<int>(clamp(std::round(1531.0 * srScale), 64.0, 4094.0));
  const int spLen3 = static_cast<int>(clamp(std::round(1877.0 * srScale), 64.0, 4094.0));
  const double spLpCoeff = 1.0 - std::exp((-TWO_PI * 3600.0) / sampleRate);
  const double effRes = clamp(resonance_ * env1.resMult, 0.0, 1.0);

  const double tM = env1.envTimeMult;
  const double adsrAtk = (0.002 + safePow(adsrAttack_, 2.4) * 3.5) * tM;
  const double adsrDec = (0.006 + safePow(adsrDecay_, 2.4) * 5.0) * tM;
  const double adsrRel = (0.006 + safePow(adsrRelease_, 2.4) * 5.0) * tM;
  const double arAtk = (0.002 + safePow(arAttack_, 2.3) * 3.0) * tM;
  const double arRel = (0.006 + safePow(arRelease_, 2.3) * 4.5) * tM;
  const double baseCutHz = 18.0 * std::pow(900.0, clamp(cutoff_, 0.0, 1.0)) * env1.cutoffMult;
  const double d1 = 0.5 * env1.driftMult;
  const double d2 = 0.55 * env2.driftMult;
  const double d3 = 0.55 * env3.driftMult;
  const bool spActive = springMix_ > 0.005;
  double spPeak = 0.0;

  for (int i = 0; i < numSamples; ++i) {
    glidedMidi_ += (static_cast<double>(currentMidi_) - glidedMidi_) * portCoeff;

    const double adsrVal = adsrEnv_.process(sampleRate, adsrAtk, adsrDec, adsrSustain_, adsrRel, false);
    const double arVal = arEnv_.process(sampleRate, arAtk, 0.02, 1.0, arRel, true);

    const double nSample = noiseIsWhite_ ? noise_.nextWhite() : noise_.nextPink();

    // VCO3 runs first (can act as LF clock for S&H or sub audio osc)
    const double f3Midi = (vco3LfMode_ ? 36.0 : glidedMidi_) + vco3Coarse_ + vco3Fine_ + env3.pitchOffsetSemis;
    const double f3Hz = midiToHz(f3Midi) * (vco3LfMode_ ? 0.0625 : 1.0);
    const double o3 = vco3_.processSample(f3Hz, sampleRate, w3, 0.45, d3);

    // S&H clock (clocked by internal clock OR VCO3 wrap in LF mode)
    if (vco3LfMode_) {
      if (vco3_.phase < prevVco3Phase_) {
        shValue_ = nSample;
      }
      prevVco3Phase_ = vco3_.phase;
    } else if (shHz > 0.0) {
      shPhase_ += shDt;
      if (shPhase_ >= 1.0) {
        shPhase_ -= 1.0;
        shValue_ = nSample;
      }
    } else {
      shValue_ = 0.0;
    }

    const double globalPitchMod = shValue_ * shVcoMod_ * 7.0 + pitchBend_ * 2.0;

    // VCO1
    const double f1Hz =
        midiToHz((vco1LfMode_ ? 36.0 : glidedMidi_) + vco1Coarse_ + vco1Fine_ + globalPitchMod + env1.pitchOffsetSemis) *
        (vco1LfMode_ ? 0.0625 : 1.0);
    const double o1 = vco1_.processSample(f1Hz, sampleRate, w1, 0.35, d1);
    const bool vco1Wrapped = vco1_.wrapped;

    // VCO2 (Subsample Sync from VCO1 + ADSR FM)
    const double f2Hz = midiToHz(
        glidedMidi_ +
        vco2Coarse_ +
        vco2Fine_ +
        globalPitchMod +
        adsrVal * vco2FmAmt_ * 12.0 +
        env2.pitchOffsetSemis);
    const double o2 = vco2_.processSample(
        f2Hz,
        sampleRate,
        w2,
        vco2Pw_,
        d2,
        vco2Sync_ && vco1Wrapped,
        vco1_.phase,
        vco1_.lastDt);

    // Diode Ring Modulator (VCO1 x VCO2)
    const double ring = fastTanh(o1 * o2 * 1.4);

    const double mix =
        o1 * vco1Level_ * 0.34 +
        o2 * vco2Level_ * 0.34 +
        o3 * vco3Level_ * 0.34 +
        ring * ringModLevel_ * 0.45 +
        nSample * noiseLevel_ * 0.32;

    const double kbdOct = ((glidedMidi_ - 48.0) / 12.0) * kbdTrack_;
    const double cutHz =
        baseCutHz *
        fastExp2(
            kbdOct +
            adsrVal * vcfAdsrAmt_ * 5.2 +
            shValue_ * shFilterMod_ * 3.2 +
            o2 * vcfVco2Fm_ * 2.2);

    const double filtered = filter_.process(mix, cutHz, effRes, sampleRate, isRev14012_);
    const double vcaGain = vcaUseAdsr_ ? adsrVal : arVal;
    // Authentic CARP 26 Block Diagram (s. 2): Output Mixer receives VCA and direct VCF in parallel, feeding both dry & spring reverb
    const double dry = filtered * vcaGain * computeVoiceAmpScale(noteVel_) + filtered * vcfDirect_;

    // Built-in Mechanical Spring Reverb Tank (characteristic metallic spring twang)
    double springWetL = 0.0;
    double springWetR = 0.0;
    if (spActive) {
      const double tap1 = static_cast<double>(sp1_[static_cast<size_t>((spIdx1_ - spLen1 + 4096) & 4095)]);
      const double tap2 = static_cast<double>(sp2_[static_cast<size_t>((spIdx2_ - spLen2 + 4096) & 4095)]);
      const double tap3 = static_cast<double>(sp3_[static_cast<size_t>((spIdx3_ - spLen3 + 4096) & 4095)]);
      const double spSum = (tap1 + tap2 - tap3) * 0.33;
      spLp_ += (spSum - spLp_) * spLpCoeff;

      sp1_[static_cast<size_t>(spIdx1_)] = static_cast<float>(fastTanh(dry * 0.42 + spLp_ * 0.56));
      sp2_[static_cast<size_t>(spIdx2_)] = static_cast<float>(fastTanh(dry * 0.38 - tap1 * 0.52));
      sp3_[static_cast<size_t>(spIdx3_)] = static_cast<float>(fastTanh(dry * 0.34 + tap2 * 0.48));

      spIdx1_ = (spIdx1_ + 1) & 4095;
      spIdx2_ = (spIdx2_ + 1) & 4095;
      spIdx3_ = (spIdx3_ + 1) & 4095;
      // Decorrelated positive taps preserve stereo width without mono cancellation
      springWetL = spLp_ * 0.72 + tap1 * 0.28;
      springWetR = spLp_ * 0.72 + tap3 * 0.28;
      const double asp = std::abs(springWetL);
      if (asp > spPeak) spPeak = asp;
    }

    const double mGain = masterVolToGain(masterVol_) * 0.92;
    const double outLVal = safeAudioRail((dry * (1.0 - springMix_ * 0.3) + springWetL * springMix_) * mGain);
    const double outRVal = safeAudioRail((dry * (1.0 - springMix_ * 0.3) + springWetR * springMix_) * mGain);

    outL[i] += static_cast<float>(outLVal);
    outR[i] += static_cast<float>(outRVal);
  }

  if (spActive && spPeak > 1e-4) {
    springTailFrames_ = static_cast<int>(std::round(sampleRate * 0.35));
  } else if (!spActive || springTailFrames_ <= 0) {
    springTailFrames_ = 0;
  } else {
    springTailFrames_ = std::max(0, springTailFrames_ - numSamples);
  }
}

// ============================================================================
// 2. Profit5Synth Implementation
// ============================================================================
Profit5Synth::Profit5Synth() {
  for (int idx = 0; idx < 10; ++idx) {
    auto& v = voices_[static_cast<size_t>(idx)];
    v.active = false;
    v.midi = 60;
    v.glidedMidi = 60.0;
    v.age = 0;
    v.layerIndex = idx & 1;
    v.vcoA = AnalogVco(500 + idx * 17);
    v.vcoB = AnalogVco(700 + idx * 23);
    v.pitchOffset = static_cast<double>((idx % 5) - 2) * 0.015;
    v.cutoffOffset = (idx % 2 == 0 ? 1.0 : -1.0) * 0.02;
  }
}

void Profit5Synth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

Profit5Synth::ProfitVoice& Profit5Synth::allocVoice(int poolLimit, int midi, bool forceNew, double velocity) {
  const int limit = std::min(poolLimit, static_cast<int>(voices_.size()));
  ProfitVoice* target = nullptr;
  if (!forceNew) {
    for (int i = 0; i < limit; ++i) {
      if (voices_[static_cast<size_t>(i)].active && voices_[static_cast<size_t>(i)].midi == midi) {
        target = &voices_[static_cast<size_t>(i)];
        break;
      }
    }
  }
  if (!target) {
    for (int i = 0; i < limit; ++i) {
      if (voices_[static_cast<size_t>(i)].ampEnv.stage == EnvStage::Idle) {
        target = &voices_[static_cast<size_t>(i)];
        break;
      }
    }
  }
  if (!target) {
    target = &voices_[0];
    for (int i = 1; i < limit; ++i) {
      if (voices_[static_cast<size_t>(i)].age < target->age) {
        target = &voices_[static_cast<size_t>(i)];
      }
    }
  }
  const bool useGlide = glide_ > 0.005;
  if (!useGlide) target->glidedMidi = static_cast<double>(midi);
  else if (target->ampEnv.stage == EnvStage::Idle) target->glidedMidi = static_cast<double>(lastTriggeredMidi_);
  target->active = true;
  target->midi = midi;
  target->velocity = clamp(velocity, 0.0, 1.0);
  target->age = ++ageCounter_;
  target->fltEnv.trigger();
  target->ampEnv.trigger();
  return *target;
}

void Profit5Synth::noteOn(int midi, double velocity) {
  const double vClamped = clamp(velocity, 0.0, 1.0);
  const bool useGlide = glide_ > 0.005;
  if (unison_ && !unisonPoly_) {
    // Classic Prompt-5 MONO UNISON: stacks all 5 hardware voices on 1 note with legato return
    const bool wasEmpty = monoStack_.empty();
    monoStack_.push(midi);
    for (int i = 0; i < 5; ++i) {
      auto& v = voices_[static_cast<size_t>(i)];
      if (!useGlide) v.glidedMidi = static_cast<double>(midi);
      else if (wasEmpty && v.ampEnv.stage == EnvStage::Idle) v.glidedMidi = static_cast<double>(lastTriggeredMidi_);
      v.active = true;
      v.midi = midi;
      v.velocity = vClamped;
      v.age = ++ageCounter_;
      if (wasEmpty || v.ampEnv.stage == EnvStage::Idle) {
        v.fltEnv.trigger();
        v.ampEnv.trigger();
      }
    }
    for (int i = 5; i < 10; ++i) {
      voices_[static_cast<size_t>(i)].active = false;
      voices_[static_cast<size_t>(i)].ampEnv.reset();
    }
    lastTriggeredMidi_ = midi;
    return;
  }

  if (unison_ && unisonPoly_) {
    // Modern POLY STACK: assigns 2 detuned stereo-thickened voices per chord note across 10-voice pool
    for (auto& v : voices_) {
      if (v.active && v.midi == midi) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
      }
    }
    allocVoice(10, midi, true, vClamped).layerIndex = 0;
    allocVoice(10, midi, true, vClamped).layerIndex = 1;
    lastTriggeredMidi_ = midi;
    return;
  }

  allocVoice(5, midi, false, vClamped);
  lastTriggeredMidi_ = midi;
}

void Profit5Synth::noteOff(int midi) {
  if (unison_ && !unisonPoly_) {
    const bool useGlide = glide_ > 0.005;
    monoStack_.remove(midi);
    if (!monoStack_.empty()) {
      const int prevMidi = monoStack_.top();
      for (int i = 0; i < 5; ++i) {
        auto& v = voices_[static_cast<size_t>(i)];
        v.active = true;
        v.midi = prevMidi;
        if (!useGlide) v.glidedMidi = static_cast<double>(prevMidi);
        if (v.ampEnv.stage == EnvStage::Idle) {
          v.fltEnv.trigger();
          v.ampEnv.trigger();
        }
      }
      lastTriggeredMidi_ = prevMidi;
      return;
    }
    for (int i = 0; i < 5; ++i) {
      auto& v = voices_[static_cast<size_t>(i)];
      if (v.active) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
      }
    }
    return;
  }
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      v.fltEnv.release();
      v.ampEnv.release();
    }
  }
}

void Profit5Synth::allNotesOff() {
  monoStack_.clear();
  for (auto& v : voices_) {
    v.active = false;
    v.fltEnv.reset();
    v.ampEnv.reset();
  }
}

void Profit5Synth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void Profit5Synth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void Profit5Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isRev2Ssm_ = (value.asString() == "rev2_ssm2040");
  else if (key == "oscAFreq") oscAFreq_ = value.asNumber(oscAFreq_);
  else if (key == "oscASaw") oscASaw_ = value.asBool();
  else if (key == "oscAPulse") oscAPulse_ = value.asBool();
  else if (key == "oscAPw") oscAPw_ = value.asNumber(oscAPw_);
  else if (key == "oscASync") oscASync_ = value.asBool();
  else if (key == "oscBFreq") oscBFreq_ = value.asNumber(oscBFreq_);
  else if (key == "oscBFine") oscBFine_ = value.asNumber(oscBFine_);
  else if (key == "oscBSaw") oscBSaw_ = value.asBool();
  else if (key == "oscBTri") oscBTri_ = value.asBool();
  else if (key == "oscBPulse") oscBPulse_ = value.asBool();
  else if (key == "oscBPw") oscBPw_ = value.asNumber(oscBPw_);
  else if (key == "oscBLowFreq") oscBLowFreq_ = value.asBool();
  else if (key == "oscBKbd") oscBKbd_ = value.asBool();
  else if (key == "oscALevel") oscALevel_ = value.asNumber(oscALevel_);
  else if (key == "oscBLevel") oscBLevel_ = value.asNumber(oscBLevel_);
  else if (key == "noiseLevel") noiseLevel_ = value.asNumber(noiseLevel_);
  else if (key == "polyFltEnvAmt") polyFltEnvAmt_ = value.asNumber(polyFltEnvAmt_);
  else if (key == "polyOscBAmt") polyOscBAmt_ = value.asNumber(polyOscBAmt_);
  else if (key == "polyDestFreqA") polyDestFreqA_ = value.asBool();
  else if (key == "polyDestPwA") polyDestPwA_ = value.asBool();
  else if (key == "polyDestFilter") polyDestFilter_ = value.asBool();
  else if (key == "lfoRate") lfoRate_ = value.asNumber(lfoRate_);
  else if (key == "lfoSync") lfoSync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "lfoShape") lfoShape_ = parseLfoShape(value.asString());
  else if (key == "lfoInitialAmt") lfoInitialAmt_ = value.asNumber(lfoInitialAmt_);
  else if (key == "wheelDestFreqA") wheelDestFreqA_ = value.asBool();
  else if (key == "wheelDestFreqB") wheelDestFreqB_ = value.asBool();
  else if (key == "wheelDestFilter") wheelDestFilter_ = value.asBool();
  else if (key == "wheelDestPw") wheelDestPw_ = value.asBool();
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "fltEnvAmt") fltEnvAmt_ = value.asNumber(fltEnvAmt_);
  else if (key == "kbdTrack") kbdTrack_ = value.asBool();
  else if (key == "fltAttack") fltAttack_ = value.asNumber(fltAttack_);
  else if (key == "fltDecay") fltDecay_ = value.asNumber(fltDecay_);
  else if (key == "fltSustain") fltSustain_ = value.asNumber(fltSustain_);
  else if (key == "fltRelease") fltRelease_ = value.asNumber(fltRelease_);
  else if (key == "ampAttack") ampAttack_ = value.asNumber(ampAttack_);
  else if (key == "ampDecay") ampDecay_ = value.asNumber(ampDecay_);
  else if (key == "ampSustain") ampSustain_ = value.asNumber(ampSustain_);
  else if (key == "ampRelease") ampRelease_ = value.asNumber(ampRelease_);
  else if (key == "unison") unison_ = value.asBool();
  else if (key == "unisonMode") unisonPoly_ = (value.asString() == "poly");
  else if (key == "unisonDetune") unisonDetune_ = value.asNumber(unisonDetune_);
  else if (key == "glide") glide_ = value.asNumber(glide_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
}

bool Profit5Synth::hasActiveAudio() const {
  if (resonance_ > 0.84) return true;
  for (int i = 0; i < 10; ++i) {
    if (voices_[static_cast<size_t>(i)].ampEnv.stage != EnvStage::Idle) return true;
  }
  return false;
}

void Profit5Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || sampleRate <= 0.0) return;

  const bool isRev2 = isRev2Ssm_;
  const CircuitEnvFactors envF =
      computeCircuitEnvFactors(envImpact_, isRev2 ? 0.9 : 0.3, isRev2 ? 0.9 : 0.45, 0.2);
  const double drift = (isRev2 ? 0.75 : 0.28) * envF.driftMult;
  const double lfoHz = lfoSync_
                           ? syncedRateHz(syncBpm_, lfoRate_)
                           : (lfoRate_ <= 0.001 ? 0.0 : 0.15 * std::pow(100.0, clamp(lfoRate_, 0.0, 1.0)));
  const double baseCutHz = 22.0 * std::pow(750.0, clamp(cutoff_, 0.0, 1.0)) * envF.cutoffMult;
  const double effRes = clamp(resonance_ * envF.resMult, 0.0, 1.0);
  const double glideTime = glide_ > 0.005 ? 0.004 + safePow(glide_, 2.2) * 1.4 : 0.0005;
  const double glideCoeff = 1.0 - std::exp(-1.0 / (glideTime * sampleRate));

  const double tM = envF.envTimeMult;
  const double fAtk = (0.002 + safePow(fltAttack_, 2.4) * 4.5) * tM;
  const double fDec = (0.006 + safePow(fltDecay_, 2.4) * 6.0) * tM;
  const double fRel = (0.006 + safePow(fltRelease_, 2.4) * 6.0) * tM;
  const double aAtk = (0.002 + safePow(ampAttack_, 2.4) * 4.0) * tM;
  const double aDec = (0.006 + safePow(ampDecay_, 2.4) * 6.0) * tM;
  const double aRel = (0.006 + safePow(ampRelease_, 2.4) * 6.0) * tM;
  const double detAmt = 0.05 + unisonDetune_ * 0.24;
  const double oscBMult = oscBLowFreq_ ? 0.03125 : 1.0;
  const bool uni = unison_;
  if (uni) {
    for (int vIdx = 0; vIdx < 10; ++vIdx) {
      const double pan = !unisonPoly_
                             ? (static_cast<double>(vIdx) - 2.0) * 0.35
                             : (voices_[static_cast<size_t>(vIdx)].layerIndex == 0 ? -0.65 : 0.65);
      const double angle = ((pan + 1.0) * PI) * 0.25;
      panL_[static_cast<size_t>(vIdx)] = std::cos(angle);
      panR_[static_cast<size_t>(vIdx)] = std::sin(angle);
    }
  }
  const double scaleGain = (uni ? 0.52 : 0.72) * masterVolToGain(masterVol_);

  for (int i = 0; i < numSamples; ++i) {
    const double lfoVal = lfo_.process(lfoHz, sampleRate, lfoShape_);
    const double wheelDepth = clamp(lfoInitialAmt_, 0.0, 1.2);
    const double modSig = lfoVal * wheelDepth;
    const double nSample = noise_.nextWhite();

    double sumL = 0.0;
    double sumR = 0.0;

    for (int vIdx = 0; vIdx < 10; ++vIdx) {
      auto& v = voices_[static_cast<size_t>(vIdx)];
      if (v.ampEnv.stage == EnvStage::Idle) continue;

      v.glidedMidi += (static_cast<double>(v.midi) - v.glidedMidi) * glideCoeff;

      const double fEnv = v.fltEnv.process(sampleRate, fAtk, fDec, fltSustain_, fRel);
      const double aEnv = v.ampEnv.process(sampleRate, aAtk, aDec, ampSustain_, aRel);

      const double unisonSpread = uni
                                      ? (!unisonPoly_
                                             ? (static_cast<double>(vIdx) - 2.0) * detAmt * 0.48
                                             : (v.layerIndex == 0 ? -1.0 : 1.0) * detAmt * 0.55)
                                      : 0.0;
      const double noteBase = v.glidedMidi + v.pitchOffset + envF.pitchOffsetSemis + unisonSpread + pitchBend_ * 2.0;

      const double oscBMidi = (oscBKbd_ ? noteBase : 48.0) + oscBFreq_ + oscBFine_ * 2.0;
      const double freqB = midiToHz(oscBMidi + (wheelDestFreqB_ ? modSig * 2.5 : 0.0)) * oscBMult;

      const double rawB = v.vcoB.processSample(freqB, sampleRate, WaveShape::Saw, oscBPw_, drift);
      const bool wrapB = v.vcoB.wrapped;
      const double pB = v.vcoB.phase;
      const double dtB = v.vcoB.lastDt;
      double outB = 0.0;
      if (oscBSaw_) outB += rawB;
      if (oscBTri_) outB += polyBlampTri(pB, dtB) * (isRev2 ? 1.1 : 0.9);
      if (oscBPulse_) outB += bandlimitedPulse(pB, dtB, oscBPw_);

      const double polySig = fEnv * polyFltEnvAmt_ + outB * polyOscBAmt_;

      const double freqASemi =
          noteBase +
          oscAFreq_ +
          (wheelDestFreqA_ ? modSig * 2.5 : 0.0) +
          (polyDestFreqA_ ? polySig * 16.0 : 0.0);
      const double freqA = midiToHz(freqASemi);
      const double pwA = clamp(
          oscAPw_ +
              (wheelDestPw_ ? modSig * 0.35 : 0.0) +
              (polyDestPwA_ ? polySig * 0.42 : 0.0),
          0.06,
          0.94);

      const double rawA = v.vcoA.processSample(
          freqA,
          sampleRate,
          WaveShape::Saw,
          pwA,
          drift,
          oscASync_ && wrapB,
          pB,
          dtB);
      const double pA = v.vcoA.phase;
      double outA = 0.0;
      if (oscASaw_) outA += rawA;
      if (oscAPulse_) outA += bandlimitedPulse(pA, v.vcoA.lastDt, pwA);

      const double voiceMix =
          outA * oscALevel_ * 0.32 +
          outB * oscBLevel_ * 0.32 +
          nSample * noiseLevel_ * 0.25;

      const double kbdOct = kbdTrack_ ? (v.glidedMidi - 48.0) / 12.0 : 0.0;
      const double fltOct =
          kbdOct +
          fEnv * fltEnvAmt_ * 5.0 +
          (wheelDestFilter_ ? modSig * 2.5 : 0.0) +
          (polyDestFilter_ ? polySig * 4.5 : 0.0) +
          v.cutoffOffset;

      const double filtered = v.filter.process(
          voiceMix,
          baseCutHz * fastExp2(fltOct),
          effRes,
          sampleRate,
          isRev2);
      const double vSig = filtered * aEnv * computeVoiceAmpScale(v.velocity);
      if (uni) {
        sumL += vSig * panL_[static_cast<size_t>(vIdx)];
        sumR += vSig * panR_[static_cast<size_t>(vIdx)];
      } else {
        sumL += vSig;
        sumR += vSig;
      }
    }

    outL[i] += static_cast<float>(safeAudioRail(sumL * scaleGain));
    outR[i] += static_cast<float>(safeAudioRail(sumR * scaleGain));
  }
}

// ============================================================================
// 3. Xd7Synth Implementation
// ============================================================================
Xd7Synth::Xd7Synth() {
  (void)xd7LogSineRom(); // Prime ROM lookup table before audio processing
  opParams_ = {{
      makeDefaultXd7Op(99.0, 1.0, 96.0, 25.0, 25.0, 67.0, 99.0, 75.0, 0.0, 0.0),
      makeDefaultXd7Op(58.0, 14.0, 95.0, 50.0, 35.0, 78.0, 99.0, 75.0, 0.0, 0.0),
      makeDefaultXd7Op(99.0, 1.0, 95.0, 20.0, 20.0, 50.0, 99.0, 95.0, 0.0, 0.0),
      makeDefaultXd7Op(89.0, 1.0, 95.0, 29.0, 20.0, 50.0, 99.0, 95.0, 0.0, 0.0),
      makeDefaultXd7Op(99.0, 1.0, 95.0, 20.0, 20.0, 50.0, 99.0, 95.0, 0.0, 0.0),
      makeDefaultXd7Op(79.0, 1.0, 95.0, 29.0, 20.0, 50.0, 99.0, 95.0, 0.0, 0.0),
  }};
}

void Xd7Synth::noteOn(int midi, double velocity) {
  Xd7Voice* target = nullptr;
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) {
      target = &v;
      break;
    }
  }
  if (!target) {
    for (auto& v : voices_) {
      if (!v.active) {
        bool allIdle = true;
        for (int o = 0; o < 6; ++o) {
          if (v.ops[static_cast<size_t>(o)].envStage != 0) {
            allIdle = false;
            break;
          }
        }
        if (allIdle) {
          target = &v;
          break;
        }
      }
    }
  }
  if (!target) {
    target = &voices_[0];
    for (size_t i = 1; i < voices_.size(); ++i) {
      if (voices_[i].age < target->age) {
        target = &voices_[i];
      }
    }
  }
  const bool wasSameMidiActive = target->active && target->midi == midi;
  bool anyOpSounding = wasSameMidiActive;
  if (!anyOpSounding) {
    for (int o = 0; o < 6; ++o) {
      if (target->ops[static_cast<size_t>(o)].envStage != 0) {
        anyOpSounding = true;
        break;
      }
    }
  }
  target->active = true;
  target->midi = midi;
  target->velocity = clamp(velocity, 0.0, 1.0);
  target->age = ++ageCounter_;
  if (!anyOpSounding) {
    target->fb0 = 0.0;
    target->fb1 = 0.0;
    target->delayBuf = 0.0;
  }
  for (int o = 0; o < 6; ++o) {
    auto& st = target->ops[static_cast<size_t>(o)];
    const double l4 = opParams_[static_cast<size_t>(o)].l4;
    if (!anyOpSounding) {
      st.phase = 0.0;
      st.envDb = l4;
    } else {
      st.envDb = std::max(st.envDb, l4);
    }
    st.envStage = 1;
  }
}

void Xd7Synth::noteOff(int midi) {
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      for (int o = 0; o < 6; ++o) {
        v.ops[static_cast<size_t>(o)].envStage = 4;
      }
    }
  }
}

void Xd7Synth::allNotesOff() {
  for (auto& v : voices_) {
    v.active = false;
    for (int o = 0; o < 6; ++o) {
      v.ops[static_cast<size_t>(o)].envStage = 0;
      v.ops[static_cast<size_t>(o)].envDb = 0.0;
    }
  }
  lp16k1_ = lp16k2_ = 0.0;
  sk1S1_ = sk1S2_ = sk2S1_ = sk2S2_ = 0.0;
}

void Xd7Synth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void Xd7Synth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void Xd7Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key.size() > 4 && key[0] == 'o' && key[1] == 'p') {
    if (key[2] >= '1' && key[2] <= '6') {
      const int idx = key[2] - '1';
      const std::string_view field(key.data() + 4, key.size() - 4);
      auto& op = opParams_[static_cast<size_t>(idx)];
      if (field == "on") op.on = value.asBool();
      else if (field == "ratio") op.ratio = value.asNumber(op.ratio);
      else if (field == "detune") op.detune = value.asNumber(op.detune);
      else if (field == "level") op.level = value.asNumber(op.level);
      else if (field == "velSens") op.velSens = value.asNumber(op.velSens);
      else if (field == "r1") op.r1 = value.asNumber(op.r1);
      else if (field == "r2") op.r2 = value.asNumber(op.r2);
      else if (field == "r3") op.r3 = value.asNumber(op.r3);
      else if (field == "r4") op.r4 = value.asNumber(op.r4);
      else if (field == "l1") op.l1 = value.asNumber(op.l1);
      else if (field == "l2") op.l2 = value.asNumber(op.l2);
      else if (field == "l3") op.l3 = value.asNumber(op.l3);
      else if (field == "l4") op.l4 = value.asNumber(op.l4);
    }
    return;
  }

  if (key == "revision") isMk2_ = (value.asString() == "mk2_16bit");
  else if (key == "algorithm") algorithm_ = static_cast<int>(clamp(std::round(value.asNumber(algorithm_)), 1.0, 32.0));
  else if (key == "feedback") feedback_ = static_cast<int>(clamp(std::round(value.asNumber(feedback_)), 0.0, 7.0));
  else if (key == "transpose") transpose_ = value.asNumber(transpose_);
  else if (key == "lfoSpeed") lfoSpeed_ = value.asNumber(lfoSpeed_);
  else if (key == "lfoSync") lfoSync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "lfoWave") lfoWave_ = parseLfoShape(value.asString());
  else if (key == "lfoPmd") lfoPmd_ = value.asNumber(lfoPmd_);
  else if (key == "lfoAmd") lfoAmd_ = value.asNumber(lfoAmd_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
}

bool Xd7Synth::hasActiveAudio() const {
  for (int vIdx = 0; vIdx < 16; ++vIdx) {
    const auto& v = voices_[static_cast<size_t>(vIdx)];
    if (v.active) return true;
    for (int o = 0; o < 6; ++o) {
      if (v.ops[static_cast<size_t>(o)].envStage != 0) return true;
    }
  }
  return false;
}

double Xd7Synth::stepOpEnv(Xd7OpState& st, const Xd7OperatorParams& p, double sampleRate, int midi) noexcept {
  if (st.envStage == 0) return 0.0;

  double rate = p.r1;
  double target = p.l1;
  if (st.envStage == 2) {
    rate = p.r2;
    target = p.l2;
  } else if (st.envStage == 3) {
    rate = p.r3;
    target = p.l3;
  } else if (st.envStage == 4) {
    rate = p.r4;
    target = p.l4;
  }

  // XD7 Keyboard Rate Scaling: higher keys snap slightly faster (EGS KSR approximation)
  const double rateScaled = clamp(rate + (static_cast<double>(midi - 60) * (1.0 / 48.0)) * 6.0, 0.0, 99.0);
  const double normRate = rateScaled * (1.0 / 99.0);
  // log2(35000) = 15.0950673977
  const double speedPerSec = 2.2 * fastExp2(normRate * 15.0950673977);
  const double delta = speedPerSec / sampleRate;

  if (st.envDb < target) {
    st.envDb = std::min(target, st.envDb + delta * 1.4);
  } else if (st.envDb > target) {
    st.envDb = std::max(target, st.envDb - delta * 0.55);
  }

  if (std::abs(st.envDb - target) < 0.05) {
    st.envDb = target;
    if (st.envStage == 1) st.envStage = 2;
    else if (st.envStage == 2) st.envStage = 3;
    else if (st.envStage == 4 && target <= 0.5) st.envStage = 0;
  }

  const double effectiveDb = clamp(st.envDb + (p.level - 99.0), 0.0, 99.0);
  if (effectiveDb <= 0.5) return 0.0;
  return fastExp2((effectiveDb - 99.0) * 0.1111111111111111);
}

void Xd7Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || sampleRate <= 0.0) return;

  const auto& romRow = XD7_ALG_ROM[static_cast<size_t>(std::clamp(algorithm_, 1, 32) - 1)];
  const auto& sineRom = xd7LogSineRom();
  const bool isMk2 = isMk2_;
  const double lfoHz = lfoSync_
                           ? syncedRateHz(syncBpm_, clamp(lfoSpeed_, 0.0, 99.0) / 99.0)
                           : (lfoSpeed_ <= 0.5 ? 0.0 : 0.08 * std::pow(350.0, clamp(lfoSpeed_, 0.0, 99.0) / 99.0));
  const double fbShift = feedback_ == 0 ? 0.0 : std::pow(2.0, static_cast<double>(feedback_ - 7)) * 0.54;
  // Authentic XD7 Mk I analog output stage (xd7-circuit.pdf, s. 3 & 7):
  // IC56 summing RC deglitch pole + IC54 dual active Sallen-Key 5th-order reconstruction LPF (~16.2 kHz)
  const double reconFc = clamp(16200.0, 1000.0, sampleRate * 0.41);
  const double rcDeGlitch = 1.0 - std::exp((-TWO_PI * clamp(reconFc * 1.15, 1200.0, sampleRate * 0.43)) / sampleRate);
  const double gRecon = std::tan(PI * reconFc / sampleRate);
  constexpr double kSk1 = 1.618034; // Stage 1 (IC54 1/2): smooth passband (Q ~ 0.618)
  constexpr double kSk2 = 0.80;     // Stage 2 (IC54 2/2): steep rolloff without FM transient overshoot (Q = 1.25)
  const double a1_1 = 1.0 / (1.0 + gRecon * (gRecon + kSk1));
  const double a2_1 = gRecon * a1_1;
  const double a3_1 = gRecon * a2_1;
  const double a1_2 = 1.0 / (1.0 + gRecon * (gRecon + kSk2));
  const double a2_2 = gRecon * a1_2;
  const double a3_2 = gRecon * a2_2;
  const double invSrRom = static_cast<double>(XD7_SINE_ROM_SIZE) / sampleRate;
  const double invRomSize = 1.0 / static_cast<double>(XD7_SINE_ROM_SIZE);
  const double modSpan = static_cast<double>(XD7_SINE_ROM_SIZE) * 0.95;

  for (int o = 0; o < 6; ++o) {
    const auto& p = opParams_[static_cast<size_t>(o)];
    opDetuneMults_[static_cast<size_t>(o)] = p.ratio * std::pow(2.0, (p.detune * 2.2) / 1200.0);
  }

  for (int i = 0; i < numSamples; ++i) {
    const double lfoVal = lfo_.process(lfoHz, sampleRate, lfoWave_);
    const double pmdSemis = lfoVal * ((lfoPmd_ / 99.0) * 1.2);
    const double amdMod = 1.0 - ((lfoVal + 1.0) * 0.5) * (lfoAmd_ / 99.0) * 0.75;

    // 2 time-multiplexed Sample & Hold channels (SH1/SH2, IC52 -> IC53) before analog summing at IC56
    double sh1Sum = 0.0;
    double sh2Sum = 0.0;
    int activeVoices = 0;

    for (int vIdx = 0; vIdx < 16; ++vIdx) {
      auto& v = voices_[static_cast<size_t>(vIdx)];
      if (!v.active && v.ops[0].envStage == 0 && v.ops[2].envStage == 0 && v.ops[4].envStage == 0) {
        bool anyAlive = false;
        for (int o = 0; o < 6; ++o) {
          if (v.ops[static_cast<size_t>(o)].envStage != 0) {
            anyAlive = true;
            break;
          }
        }
        if (!anyAlive) continue;
      }

      const double baseHz = midiToHz(static_cast<double>(v.midi) + transpose_ + pmdSemis + pitchBend_ * 2.0);

      double mReg = 0.0;
      double currentMod = 0.0;
      int currentCom = 0;

      const auto& colWrap = romRow[5];
      if (colWrap.sel == 5) {
        currentMod = ((v.fb0 + v.fb1) * 0.5) * fbShift;
      }
      currentCom = static_cast<int>(colWrap.com);

      for (int step = 0; step < 6; ++step) {
        const int opIdx = 5 - step;
        const auto& p = opParams_[static_cast<size_t>(opIdx)];
        auto& st = v.ops[static_cast<size_t>(opIdx)];
        const auto& entry = romRow[static_cast<size_t>(step)];

        double opOut = 0.0;
        if (p.on && st.envStage != 0) {
          const double opHz = baseHz * opDetuneMults_[static_cast<size_t>(opIdx)] + p.detune * 0.03;
          st.phase += opHz * invSrRom;
          if (st.phase >= static_cast<double>(XD7_SINE_ROM_SIZE) || st.phase < 0.0) {
            st.phase -= std::floor(st.phase * invRomSize) * static_cast<double>(XD7_SINE_ROM_SIZE);
          }

          const double modOffset = currentMod * modSpan;
          const int idx = static_cast<int>(std::floor(st.phase + modOffset)) & (XD7_SINE_ROM_SIZE - 1);

          const double envAmp = stepOpEnv(st, p, sampleRate, v.midi);
          const double shapedVel = shapeVelocity(v.velocity, velAmpCurve_, velAmpDeadMin_, velAmpDeadMax_);
          const double velScale = 1.0 - (p.velSens / 7.0) * (1.0 - shapedVel) * 0.72;
          const double comScale = 1.0 / std::sqrt(static_cast<double>(currentCom + 1));
          const bool isCarrier = (entry.mrenD == 1);
          const double amdScale = isCarrier ? amdMod : 1.0;

          opOut = sineRom[static_cast<size_t>(idx)] * envAmp * velScale * comScale * amdScale;
        }

        currentCom = static_cast<int>(entry.com);

        if (entry.fren == 1) {
          v.fb1 = v.fb0;
          v.fb0 = opOut;
        }

        if (entry.mrenC == 0 && entry.mrenD == 1) {
          mReg = opOut;
        } else if (entry.mrenC == 1 && entry.mrenD == 1) {
          mReg += opOut;
        }

        if (step == 0 && algorithm_ == 21) {
          v.delayBuf = opOut;
        }

        if (step < 5) {
          switch (entry.sel) {
            case 0: currentMod = 0.0; break;
            case 1: currentMod = opOut; break;
            case 2: currentMod = mReg; break;
            case 3: currentMod = v.delayBuf; break;
            case 4: currentMod = v.fb0; break;
            case 5: currentMod = ((v.fb0 + v.fb1) * 0.5) * fbShift; break;
            default: currentMod = 0.0; break;
          }
        }
      }

      const double vSample = mReg * computeVoiceAmpScale(v.velocity);
      if ((vIdx & 1) == 0) sh1Sum += vSample;
      else sh2Sum += vSample;
      ++activeVoices;
    }

    const double polyScale = 0.42 / std::sqrt(std::max(1.0, static_cast<double>(activeVoices) * 0.50));
    const double dacSample = isMk2
                                 ? xd7DacQuantize((sh1Sum + sh2Sum) * polyScale, true)
                                 : (xd7DacQuantize(sh1Sum * polyScale, false) +
                                    xd7DacQuantize(sh2Sum * polyScale, false));

    // IC56 summing RC pole -> IC54 1/2 + IC54 2/2 5th-order active Sallen-Key reconstruction LPF
    lp16k1_ += (dacSample - lp16k1_) * rcDeGlitch;
    const double v3_1 = lp16k1_ - sk1S2_;
    const double v1_1 = a1_1 * sk1S1_ + a2_1 * v3_1;
    const double v2_1 = sk1S2_ + a2_1 * sk1S1_ + a3_1 * v3_1;
    sk1S1_ = 2.0 * v1_1 - sk1S1_;
    sk1S2_ = 2.0 * v2_1 - sk1S2_;

    const double v3_2 = v2_1 - sk2S2_;
    const double v1_2 = a1_2 * sk2S1_ + a2_2 * v3_2;
    const double v2_2 = sk2S2_ + a2_2 * sk2S1_ + a3_2 * v3_2;
    sk2S1_ = 2.0 * v1_2 - sk2S1_;
    sk2S2_ = 2.0 * v2_2 - sk2S2_;
    lp16k2_ = v2_2;

    const double out = safeAudioRail(lp16k2_ * masterVolToGain(masterVol_) * 1.22);

    outL[i] += static_cast<float>(out);
    outR[i] += static_cast<float>(out);
  }
}

// ============================================================================
// 4. Vp8000Synth & JpSvfFilter Implementation
// ============================================================================
double JpSvfFilter::process(
    double input,
    double cutoffHz,
    double res,
    double sampleRate,
    JpFilterType type,
    bool slope24) noexcept {
  const double fc = clamp(cutoffHz, 22.0, sampleRate * 0.44);
  if (sampleRate != cSr_ || std::abs(fc - cFc_) > fc * 0.0005) {
    cSr_ = sampleRate;
    cFc_ = fc;
    cg_ = std::tan((PI * fc) / sampleRate);
  }
  const double g = cg_;
  const double g2 = g * g;
  const double r = clamp(res, 0.0, 1.0);
  const double k = clamp(r * 3.85, 0.0, 3.85);
  const double seed = (input == 0.0 && s1_ == 0.0 && s2_ == 0.0 && r > 0.85) ? 1e-6 : 0.0;

  // 2-pole ZDF SVF core: in 24dB mode stagger Q (gentle stage 1, resonant stage 2) to avoid Q^2 screech
  const double R1 = slope24 ? clamp(1.0 - r * 0.78, 0.22, 1.0) : clamp(1.0 - r * 1.01, -0.02, 1.0);
  const double denom1 = 1.0 + 2.0 * R1 * g + g2;
  const double hp1 = (input + seed - (2.0 * R1 + g) * s1_ - s2_) / denom1;
  const double bp1 = std::tanh((g * hp1 + s1_) * 0.65) / 0.65;
  const double lp1 = g * bp1 + s2_;
  s1_ = g * hp1 + bp1;
  s2_ = g * bp1 + lp1;

  const double stage1 = type == JpFilterType::Hpf ? hp1 : (type == JpFilterType::Bpf ? bp1 : lp1);
  if (!slope24) {
    return std::tanh(stage1 * (1.0 + k * 0.1));
  }

  // 24 dB/oct cascade (stage 2) supports crisp Vintage self-oscillation near max res
  const double R2 = clamp(1.0 - r * 1.015, -0.025, 1.0);
  const double denom2 = 1.0 + 2.0 * R2 * g + g2;
  const double hp2 = (stage1 + seed - (2.0 * R2 + g) * s3_ - s4_) / denom2;
  const double bp2 = std::tanh((g * hp2 + s3_) * 0.65) / 0.65;
  const double lp2 = g * bp2 + s4_;
  s3_ = g * hp2 + bp2;
  s4_ = g * bp2 + lp2;

  const double out = type == JpFilterType::Hpf ? hp2 : (type == JpFilterType::Bpf ? bp2 : lp2);
  return std::tanh(out * (1.0 + k * 0.14));
}

Vp8000Synth::Vp8000Synth()
    : chorusBuf_(static_cast<size_t>(CHORUS_BUF_LEN), 0.0f),
      delayBufL_(static_cast<size_t>(DELAY_BUF_LEN), 0.0f),
      delayBufR_(static_cast<size_t>(DELAY_BUF_LEN), 0.0f) {
  (void)jpDetuneLut(); // Prime LUT before audio processing
  for (int idx = 0; idx < 16; ++idx) {
    auto& v = voices_[static_cast<size_t>(idx)];
    v.active = false;
    v.midi = 60;
    v.glidedMidi = 60.0;
    v.velocity = 1.0;
    v.age = 0;
    v.layerIndex = 0;
    for (int k = 0; k < 7; ++k) {
      v.ssPhases[static_cast<size_t>(k)] = std::fmod(static_cast<double>(idx) * 0.37 + static_cast<double>(k) * 0.19, 1.0);
    }
    v.osc1Phase = std::fmod(static_cast<double>(idx) * 0.13, 1.0);
    v.osc2Phase = std::fmod(static_cast<double>(idx) * 0.29, 1.0);
    v.fbLine.assign(static_cast<size_t>(FB_LINE_LEN), 0.0f);
    v.fbWrite = 0;
    v.fbLp = 0.0;
    v.ssHpState = 0.0;
    const double pan = (idx % 2 == 0 ? -1.0 : 1.0) * (0.25 + static_cast<double>(idx % 4) * 0.2);
    v.pan = pan;
    v.detuneSeed = (static_cast<double>(idx) - 7.5) * 0.012;
    v.prevOut2 = 0.0;

    panL_[static_cast<size_t>(idx)] = std::cos(((pan + 1.0) * PI) * 0.25);
    panR_[static_cast<size_t>(idx)] = std::sin(((pan + 1.0) * PI) * 0.25);
  }
}

void Vp8000Synth::allocateVoice(int midi, double velocity, int layerIndex, double pan, double detuneSeed) {
  const bool useGlide = portamento_ > 0.005;
  JpVoice* target = nullptr;
  for (auto& v : voices_) {
    if (v.ampEnv.stage == EnvStage::Idle) {
      target = &v;
      break;
    }
  }
  if (!target) {
    target = &voices_[0];
    for (size_t i = 1; i < voices_.size(); ++i) {
      if (voices_[i].age < target->age) {
        target = &voices_[i];
      }
    }
  }
  if (!useGlide) target->glidedMidi = static_cast<double>(midi);
  else if (target->ampEnv.stage == EnvStage::Idle) target->glidedMidi = static_cast<double>(lastTriggeredMidi_);

  target->active = true;
  target->midi = midi;
  target->velocity = clamp(velocity, 0.15, 1.2);
  target->age = ++ageCounter_;
  target->layerIndex = layerIndex;
  target->pan = pan;
  target->detuneSeed = detuneSeed;
  std::fill(target->fbLine.begin(), target->fbLine.end(), 0.0f);
  target->fltEnv.trigger();
  target->ampEnv.trigger();
  target->pitchEnv.trigger();
}

void Vp8000Synth::noteOn(int midi, double velocity) {
  if (unison_ && unisonMono_) {
    // Classic hardware MONO UNISON: stack 6 stereo-spread voices with legato return
    constexpr std::array<double, 6> pans = {-0.85, 0.85, -0.45, 0.45, -0.15, 0.15};
    constexpr std::array<double, 6> detunes = {-1.0, 1.0, -0.58, 0.58, -0.22, 0.22};
    const bool wasEmpty = monoStack_.empty();
    monoStack_.push(midi);
    if (wasEmpty) {
      for (auto& v : voices_) {
        v.active = false;
        v.fltEnv.reset();
        v.ampEnv.reset();
        v.pitchEnv.reset();
      }
      for (int i = 0; i < 6; ++i) {
        allocateVoice(midi, velocity, i, pans[static_cast<size_t>(i)], detunes[static_cast<size_t>(i)]);
      }
    } else {
      const bool useGlide = portamento_ > 0.005;
      for (int i = 0; i < 6; ++i) {
        auto& v = voices_[static_cast<size_t>(i)];
        v.active = true;
        v.midi = midi;
        if (!useGlide) v.glidedMidi = static_cast<double>(midi);
        v.velocity = clamp(velocity, 0.15, 1.2);
        if (v.ampEnv.stage == EnvStage::Idle) {
          v.fltEnv.trigger();
          v.ampEnv.trigger();
          v.pitchEnv.trigger();
        }
      }
    }
    lastTriggeredMidi_ = midi;
    return;
  }

  // Release any previous active voices for same MIDI key cleanly
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      v.fltEnv.release();
      v.ampEnv.release();
      v.pitchEnv.release();
    }
  }

  if (unison_ && !unisonMono_) {
    // Modern POLY STACK: 2 wide stereo voices per chord key (8-note poly)
    allocateVoice(midi, velocity, 0, -0.68, -0.65);
    allocateVoice(midi, velocity, 1, 0.68, 0.65);
    lastTriggeredMidi_ = midi;
    return;
  }

  // Standard 1 voice per key (up to 16 voices)
  allocateVoice(midi, velocity, 0, 0.0, 0.0);
  lastTriggeredMidi_ = midi;
}

void Vp8000Synth::noteOff(int midi) {
  if (unison_ && unisonMono_) {
    const bool useGlide = portamento_ > 0.005;
    monoStack_.remove(midi);
    if (!monoStack_.empty()) {
      const int prevMidi = monoStack_.top();
      for (int i = 0; i < 6; ++i) {
        auto& v = voices_[static_cast<size_t>(i)];
        v.active = true;
        v.midi = prevMidi;
        if (!useGlide) v.glidedMidi = static_cast<double>(prevMidi);
        if (v.ampEnv.stage == EnvStage::Idle) {
          v.fltEnv.trigger();
          v.ampEnv.trigger();
          v.pitchEnv.trigger();
        }
      }
      lastTriggeredMidi_ = prevMidi;
      return;
    }
    for (int i = 0; i < 6; ++i) {
      auto& v = voices_[static_cast<size_t>(i)];
      if (v.active) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
        v.pitchEnv.release();
      }
    }
    return;
  }
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      v.fltEnv.release();
      v.ampEnv.release();
      v.pitchEnv.release();
    }
  }
}

void Vp8000Synth::allNotesOff() {
  monoStack_.clear();
  for (auto& v : voices_) {
    v.active = false;
    v.fltEnv.reset();
    v.ampEnv.reset();
    v.pitchEnv.reset();
    v.filter.reset();
  }
  std::fill(chorusBuf_.begin(), chorusBuf_.end(), 0.0f);
  std::fill(delayBufL_.begin(), delayBufL_.end(), 0.0f);
  std::fill(delayBufR_.begin(), delayBufR_.end(), 0.0f);
  delayLpL_ = 0.0;
  delayLpR_ = 0.0;
  delayTailFrames_ = 0;
}

void Vp8000Synth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void Vp8000Synth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void Vp8000Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") is8080_ = (value.asString() == "vp8080_1998");
  else if (key == "oscBalance") oscBalance_ = value.asNumber(oscBalance_);
  else if (key == "xmod") xmod_ = value.asNumber(xmod_);
  else if (key == "pitchEnvDepth") pitchEnvDepth_ = value.asNumber(pitchEnvDepth_);
  else if (key == "pitchEnvDecay") pitchEnvDecay_ = value.asNumber(pitchEnvDecay_);
  else if (key == "osc1Wave") osc1Wave_ = parseJpOsc1Wave(value.asString());
  else if (key == "osc1Ctrl1") osc1Ctrl1_ = value.asNumber(osc1Ctrl1_);
  else if (key == "osc1Ctrl2") osc1Ctrl2_ = value.asNumber(osc1Ctrl2_);
  else if (key == "osc2Wave") osc2Wave_ = parseJpOsc2Wave(value.asString());
  else if (key == "osc2Range") osc2Range_ = value.asNumber(osc2Range_);
  else if (key == "osc2Fine") osc2Fine_ = value.asNumber(osc2Fine_);
  else if (key == "osc2Pw") osc2Pw_ = value.asNumber(osc2Pw_);
  else if (key == "osc2Sync") osc2Sync_ = value.asBool();
  else if (key == "ringMod") ringMod_ = value.asBool();
  else if (key == "filterType") filterType_ = parseJpFilterType(value.asString());
  else if (key == "slope24") slope24_ = value.asBool();
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "keyFollow") keyFollow_ = value.asNumber(keyFollow_);
  else if (key == "fltEnvAmt") fltEnvAmt_ = value.asNumber(fltEnvAmt_);
  else if (key == "fltLfoAmt") fltLfoAmt_ = value.asNumber(fltLfoAmt_);
  else if (key == "fltAttack") fltAttack_ = value.asNumber(fltAttack_);
  else if (key == "fltDecay") fltDecay_ = value.asNumber(fltDecay_);
  else if (key == "fltSustain") fltSustain_ = value.asNumber(fltSustain_);
  else if (key == "fltRelease") fltRelease_ = value.asNumber(fltRelease_);
  else if (key == "ampAttack") ampAttack_ = value.asNumber(ampAttack_);
  else if (key == "ampDecay") ampDecay_ = value.asNumber(ampDecay_);
  else if (key == "ampSustain") ampSustain_ = value.asNumber(ampSustain_);
  else if (key == "ampRelease") ampRelease_ = value.asNumber(ampRelease_);
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "lfo1Rate") lfo1Rate_ = value.asNumber(lfo1Rate_);
  else if (key == "lfo1Sync") lfo1Sync_ = value.asBool();
  else if (key == "lfo1Shape") lfo1Shape_ = parseLfoShape(value.asString());
  else if (key == "lfo1PitchAmt") lfo1PitchAmt_ = value.asNumber(lfo1PitchAmt_);
  else if (key == "lfo2Rate") lfo2Rate_ = value.asNumber(lfo2Rate_);
  else if (key == "lfo2Sync") lfo2Sync_ = value.asBool();
  else if (key == "lfo2CtrlAmt") lfo2CtrlAmt_ = value.asNumber(lfo2CtrlAmt_);
  else if (key == "unison") unison_ = value.asBool();
  else if (key == "unisonMode") unisonMono_ = (value.asString() == "mono");
  else if (key == "unisonDetune") unisonDetune_ = value.asNumber(unisonDetune_);
  else if (key == "portamento") portamento_ = value.asNumber(portamento_);
  else if (key == "toneBass") toneBass_ = value.asNumber(toneBass_);
  else if (key == "toneTreble") toneTreble_ = value.asNumber(toneTreble_);
  else if (key == "chorusMix") chorusMix_ = value.asNumber(chorusMix_);
  else if (key == "delayTime") delayTime_ = value.asNumber(delayTime_);
  else if (key == "delaySync") delaySync_ = value.asBool();
  else if (key == "delayFeedback") delayFeedback_ = value.asNumber(delayFeedback_);
  else if (key == "delayMix") delayMix_ = value.asNumber(delayMix_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
}

bool Vp8000Synth::hasActiveAudio() const {
  if (resonance_ > 0.86 || delayTailFrames_ > 0) return true;
  for (size_t i = 0; i < voices_.size(); ++i) {
    if (voices_[i].ampEnv.stage != EnvStage::Idle) return true;
  }
  return false;
}

void Vp8000Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || sampleRate <= 0.0) return;

  const bool is8080 = is8080_;
  bool anyVoiceActive = resonance_ > 0.86;
  if (!anyVoiceActive) {
    for (size_t vIdx = 0; vIdx < voices_.size(); ++vIdx) {
      if (voices_[vIdx].ampEnv.stage != EnvStage::Idle) {
        anyVoiceActive = true;
        break;
      }
    }
  }
  if (!anyVoiceActive && delayTailFrames_ <= 0) {
    return;
  }
  if (anyVoiceActive) {
    delayTailFrames_ =
        delayMix_ > 0.005
            ? static_cast<int>(std::floor(sampleRate * (0.75 + clamp(delayFeedback_, 0.0, 0.99) * 3.0)))
            : (chorusMix_ > 0.005 ? 4096 : 0);
  } else {
    delayTailFrames_ = std::max(0, delayTailFrames_ - numSamples);
  }

  const double lfo1Hz = lfo1Sync_
                            ? syncedRateHz(syncBpm_, lfo1Rate_)
                            : (lfo1Rate_ <= 0.001 ? 0.0 : 0.15 * std::pow(90.0, clamp(lfo1Rate_, 0.0, 1.0)));
  const double lfo2Hz = lfo2Sync_
                            ? syncedRateHz(syncBpm_, lfo2Rate_)
                            : (lfo2Rate_ <= 0.001 ? 0.0 : 0.12 * std::pow(70.0, clamp(lfo2Rate_, 0.0, 1.0)));
  const double baseCutHz = 28.0 * std::pow(680.0, clamp(cutoff_, 0.0, 1.0));
  const double effRes = clamp(resonance_, 0.0, 1.0);

  const double fAtk = 0.002 + safePow(fltAttack_, 2.3) * 4.2;
  const double fDec = 0.006 + safePow(fltDecay_, 2.3) * 5.8;
  const double fRel = 0.006 + safePow(fltRelease_, 2.3) * 5.8;
  const double aAtk = 0.002 + safePow(ampAttack_, 2.3) * 3.8;
  const double aDec = 0.006 + safePow(ampDecay_, 2.3) * 5.6;
  const double aRel = 0.006 + safePow(ampRelease_, 2.3) * 5.8;
  const double pDec = 0.008 + safePow(pitchEnvDecay_, 2.2) * 2.4;

  const double lfo1PitchDepth = lfo1PitchAmt_ * 2.5;
  const double fltLfoDepth = fltLfoAmt_ * 3.2;
  const double lfo2CtrlDepth = lfo2CtrlAmt_ * 0.4;
  const double pitchBendSemi = pitchBend_ * 2.0;
  const double osc2Semi = osc2Range_ + osc2Fine_ * 0.5;
  const double osc2PwClampedBase = osc2Pw_;
  const double osc2LfoPwAmt = lfo2CtrlAmt_ * 0.35;
  const bool hasPitchModGlobal = (lfo1PitchDepth != 0.0 || pitchEnvDepth_ != 0.0 || pitchBendSemi != 0.0 || unison_);

  const double glideTime = portamento_ > 0.005 ? 0.004 + safePow(portamento_, 2.1) * 1.1 : 0.0004;
  const double glideCoeff = 1.0 - std::exp(-1.0 / (glideTime * sampleRate));

  const double mixBal = clamp(oscBalance_, 0.0, 1.0);
  const double gOsc1 = std::cos(mixBal * PI * 0.5);
  const double gOsc2 = std::sin(mixBal * PI * 0.5);

  const double bassCoeff = 1.0 - std::exp((-TWO_PI * 160.0) / sampleRate);
  const double trebCoeff = 1.0 - std::exp((-TWO_PI * 3600.0) / sampleRate);
  const double bassAmt = (toneBass_ - 0.5) * 1.4;
  const double trebAmt = (toneTreble_ - 0.5) * 1.4;
  const bool useTone = std::abs(bassAmt) > 0.005 || std::abs(trebAmt) > 0.005;

  constexpr int delayBufMask = DELAY_BUF_LEN - 1;
  constexpr int chorusBufMask = CHORUS_BUF_LEN - 1;
  constexpr int fbLineMask = FB_LINE_LEN - 1;

  const double delaySec = delaySync_
                              ? syncedDelaySec(syncBpm_, delayTime_, static_cast<double>(DELAY_BUF_LEN - 4) / sampleRate)
                              : clamp(0.03 + delayTime_ * 0.65, 0.02, 0.9);
  const int delaySamples = static_cast<int>(clamp(
      std::floor(delaySec * sampleRate),
      1.0,
      static_cast<double>(DELAY_BUF_LEN - 2)));
  const double delayLpCoeff = 1.0 - std::exp((-TWO_PI * (is8080 ? 7200.0 : 5400.0)) / sampleRate);
  const double cMix = clamp(chorusMix_, 0.0, 1.0);
  const bool useChorus = cMix > 0.005;
  const double dMix = clamp(delayMix_, 0.0, 1.0);
  const bool useDelay = dMix > 0.005;
  const double fb = clamp(delayFeedback_ * 0.85, 0.0, 0.88);
  const double masterGain = 0.88 * masterVolToGain(masterVol_);
  const double chorusLfoInc = 0.65 / sampleRate;
  const double ssRateScale = (TWO_PI * 0.85) / sampleRate;
  const double srMax45 = sampleRate * 0.45;
  const double ssActiveDetuneConst = lookupJpDetuneCurve(osc1Ctrl1_);
  const double ssCenterConst = -0.55366 * osc1Ctrl2_ + 0.99785;
  const double ssSideConst =
      clamp(-0.73764 * osc1Ctrl2_ * osc1Ctrl2_ + 1.2841 * osc1Ctrl2_ + 0.044372, 0.0, 0.9) * 0.78;
  const bool useLfo2Ctrl = (lfo2CtrlDepth != 0.0);

  for (int i = 0; i < numSamples; ++i) {
    const double l1 = anyVoiceActive ? lfo1_.process(lfo1Hz, sampleRate, lfo1Shape_) : 0.0;
    const double l2 = (anyVoiceActive && (useLfo2Ctrl || osc2LfoPwAmt != 0.0))
                          ? lfo2_.process(lfo2Hz, sampleRate, LfoShape::Sine)
                          : 0.0;
    const double nWhite = anyVoiceActive ? noise_.nextWhite() : 0.0;

    double sumL = 0.0;
    double sumR = 0.0;

    if (anyVoiceActive) {
      for (size_t vIdx = 0; vIdx < voices_.size(); ++vIdx) {
        auto& v = voices_[vIdx];
        if (v.ampEnv.stage == EnvStage::Idle) continue;

        v.glidedMidi += (static_cast<double>(v.midi) - v.glidedMidi) * glideCoeff;

        const double fEnv = v.fltEnv.process(sampleRate, fAtk, fDec, fltSustain_, fRel);
        const double aEnv = v.ampEnv.process(sampleRate, aAtk, aDec, ampSustain_, aRel);
        const double pEnv = pitchEnvDepth_ != 0.0 ? v.pitchEnv.process(sampleRate, 0.001, pDec, 0.0, 0.04) : 0.0;

        double pitchMod = pitchBendSemi + l1 * lfo1PitchDepth + pEnv * pitchEnvDepth_ * 24.0;
        if (unison_) {
          pitchMod += v.detuneSeed * (0.04 + unisonDetune_ * 0.34);
        }

        const double noteVal = v.glidedMidi + (hasPitchModGlobal ? pitchMod : 0.0);
        const double f1Base = midiToHz(noteVal);
        const double f2Base = midiToHz(noteVal + osc2Semi);

        // OSC 1 first (Master for Sync OSC1->OSC2, receives X-Mod from OSC 2 prevOut2)
        const double ctrl1Mod = useLfo2Ctrl ? clamp(osc1Ctrl1_ + l2 * lfo2CtrlDepth, 0.0, 1.0) : osc1Ctrl1_;
        const double ctrl2Mod = useLfo2Ctrl ? clamp(osc1Ctrl2_ + l2 * lfo2CtrlDepth, 0.0, 1.0) : osc1Ctrl2_;
        const double f1 = xmod_ != 0.0
                              ? clamp(f1Base * fastExp2(v.prevOut2 * xmod_ * 2.8), 16.0, srMax45)
                              : clamp(f1Base, 16.0, srMax45);

        double out1 = 0.0;
        bool wrapped1 = false;
        double masterPhase1 = 0.0;
        double masterDt1 = 0.0;

        if (osc1Wave_ == JpOsc1Wave::HyperSaw) {
          double sSum = 0.0;
          const double activeDetune = useLfo2Ctrl ? lookupJpDetuneCurve(ctrl1Mod) : ssActiveDetuneConst;
          const double centerGainDyn = useLfo2Ctrl ? (-0.55366 * ctrl2Mod + 0.99785) : ssCenterConst;
          const double sideGainDyn =
              useLfo2Ctrl
                  ? clamp(-0.73764 * ctrl2Mod * ctrl2Mod + 1.2841 * ctrl2Mod + 0.044372, 0.0, 0.9) * 0.78
                  : ssSideConst;
          const double invSrF1 = f1 / sampleRate;
          for (int k = 0; k < 7; ++k) {
            const double dtK = clamp(invSrF1 * (1.0 + HYPERSAW_OFFSETS[static_cast<size_t>(k)] * activeDetune), 0.0, 0.44);
            double ph = v.ssPhases[static_cast<size_t>(k)] + dtK;
            if (ph >= 1.0) {
              ph -= 1.0;
              if (k == 3) {
                wrapped1 = true;
                masterPhase1 = ph;
                masterDt1 = dtK;
              }
            }
            v.ssPhases[static_cast<size_t>(k)] = ph;
            const double sawK = 2.0 * ph - 1.0 - polyBlep(ph, dtK);
            sSum += sawK * (k == 3 ? centerGainDyn : sideGainDyn);
          }
          const double ssHpCoeff = clamp(f1Base * ssRateScale, 0.001, 0.45);
          v.ssHpState += (sSum - v.ssHpState) * ssHpCoeff;
          out1 = (sSum - v.ssHpState * 0.88) * 0.68;
        } else {
          const double dt1 = clamp(f1 / sampleRate, 0.0, 0.45);
          v.osc1Phase += dt1;
          if (v.osc1Phase >= 1.0) {
            v.osc1Phase -= 1.0;
            wrapped1 = true;
          }
          masterPhase1 = v.osc1Phase;
          masterDt1 = dt1;
          const double p1 = v.osc1Phase;
          switch (osc1Wave_) {
            case JpOsc1Wave::TriMod: {
              const double triRaw = 1.0 - 4.0 * std::abs(std::round(p1 - 0.25) - (p1 - 0.25));
              const double fold = 1.0 + ctrl1Mod * 3.6;
              out1 = std::sin(triRaw * fold * PI * 0.5) * (1.0 - ctrl2Mod * 0.25) + triRaw * ctrl2Mod * 0.3;
              break;
            }
            case JpOsc1Wave::Feedback: {
              const double exciter = std::tanh((2.0 * p1 - 1.0 - polyBlep(p1, dt1)) * (1.0 + ctrl2Mod * 1.8));
              const double delayLen = clamp(sampleRate / f1, 8.0, static_cast<double>(FB_LINE_LEN - 3));
              const int dInt = static_cast<int>(std::floor(delayLen));
              const double dFrac = delayLen - static_cast<double>(dInt);
              const int i0 = (v.fbWrite - dInt) & fbLineMask;
              const int i1 = (v.fbWrite - dInt - 1) & fbLineMask;
              const double fb0 = static_cast<double>(v.fbLine[static_cast<size_t>(i0)]);
              const double fb1 = static_cast<double>(v.fbLine[static_cast<size_t>(i1)]);
              const double delayed = fb0 + (fb1 - fb0) * dFrac;
              v.fbLp += (delayed - v.fbLp) * (0.25 + ctrl2Mod * 0.65);
              const double fbGain = 0.72 + ctrl1Mod * 0.275;
              const double sig = std::tanh(exciter * 0.55 + v.fbLp * fbGain);
              v.fbLine[static_cast<size_t>(v.fbWrite)] = static_cast<float>(sig);
              v.fbWrite = (v.fbWrite + 1) & fbLineMask;
              out1 = sig * 1.15;
              break;
            }
            case JpOsc1Wave::Saw:
              out1 = 2.0 * p1 - 1.0 - polyBlep(p1, dt1);
              break;
            case JpOsc1Wave::Pulse:
              out1 = bandlimitedPulse(p1, dt1, clamp(0.08 + ctrl1Mod * 0.84, 0.06, 0.94));
              break;
            case JpOsc1Wave::Tri:
              out1 = 1.0 - 4.0 * std::abs(std::round(p1 - 0.25) - (p1 - 0.25));
              break;
            case JpOsc1Wave::Noise:
              out1 = nWhite;
              break;
            case JpOsc1Wave::HyperSaw:
            case JpOsc1Wave::None:
              break;
          }
        }

        // OSC 2 (Slave when osc2Sync is active: OSC1 -> OSC2 subsample sync)
        const double dt2 = clamp(f2Base / sampleRate, 0.0, 0.45);
        if (osc2Sync_ && wrapped1) {
          const double after = masterDt1 > 1e-7 ? clamp(masterPhase1 / masterDt1, 0.0, 1.0) : 0.0;
          v.osc2Phase = after * dt2;
        } else {
          v.osc2Phase += dt2;
          if (v.osc2Phase >= 1.0) v.osc2Phase -= 1.0;
        }
        const double p2 = v.osc2Phase;
        double out2 = 0.0;
        switch (osc2Wave_) {
          case JpOsc2Wave::Saw:
            out2 = 2.0 * p2 - 1.0 - polyBlep(p2, dt2);
            break;
          case JpOsc2Wave::Pulse:
            out2 = bandlimitedPulse(p2, dt2, clamp(osc2PwClampedBase + l2 * osc2LfoPwAmt, 0.06, 0.94));
            break;
          case JpOsc2Wave::Tri:
            out2 = 1.0 - 4.0 * std::abs(std::round(p2 - 0.25) - (p2 - 0.25));
            break;
          case JpOsc2Wave::Noise:
            out2 = nWhite;
            break;
          case JpOsc2Wave::None:
            break;
        }
        v.prevOut2 = out2;

        double oscMix = out1 * gOsc1 + out2 * gOsc2;
        if (ringMod_) {
          oscMix = oscMix * 0.5 + out1 * out2 * 0.9;
        }

        const double kbdOct = ((v.glidedMidi - 48.0) / 12.0) * keyFollow_;
        const double envOct = fEnv * fltEnvAmt_ * 6.0;
        const double lfoOct = l1 * fltLfoDepth;
        const double cutHz = baseCutHz * fastExp2(kbdOct + envOct + lfoOct);

        const double filtered = v.filter.process(
            oscMix * 0.42,
            cutHz,
            effRes,
            sampleRate,
            filterType_,
            slope24_);
        const double vGain = filtered * aEnv * (0.65 + v.velocity * 0.35) * computeVoiceAmpScale(v.velocity);

        sumL += vGain * panL_[vIdx];
        sumR += vGain * panR_[vIdx];
      }

      // HS8000 internal 1997 slight 16-bit DAC quantization character on rev1
      if (!is8080) {
        sumL = std::round(sumL * 8192.0) / 8192.0;
        sumR = std::round(sumR * 8192.0) / 8192.0;
      }
    }

    double tL = sumL;
    double tR = sumR;
    if (useTone) {
      bassLpL_ += (sumL - bassLpL_) * bassCoeff;
      bassLpR_ += (sumR - bassLpR_) * bassCoeff;
      trebLpL_ += (sumL - trebLpL_) * trebCoeff;
      trebLpR_ += (sumR - trebLpR_) * trebCoeff;
      tL = sumL + bassLpL_ * bassAmt + (sumL - trebLpL_) * trebAmt;
      tR = sumR + bassLpR_ * bassAmt + (sumR - trebLpR_) * trebAmt;
    }

    if (useChorus) {
      const double monoIn = 0.5 * (tL + tR);
      chorusBuf_[static_cast<size_t>(chorusWrite_)] = static_cast<float>(monoIn);
      chorusLfoPhase_ += chorusLfoInc;
      if (chorusLfoPhase_ >= 1.0) chorusLfoPhase_ -= 1.0;
      const double mod = std::sin(chorusLfoPhase_ * TWO_PI);
      const double d1 = (0.008 + mod * 0.0032) * sampleRate;
      const double d2 = (0.009 - mod * 0.0032) * sampleRate;
      const int d1i = static_cast<int>(std::floor(d1));
      const int d2i = static_cast<int>(std::floor(d2));
      const double cL0 = static_cast<double>(chorusBuf_[static_cast<size_t>((chorusWrite_ - d1i) & chorusBufMask)]);
      const double cL1 = static_cast<double>(chorusBuf_[static_cast<size_t>((chorusWrite_ - d1i - 1) & chorusBufMask)]);
      const double cR0 = static_cast<double>(chorusBuf_[static_cast<size_t>((chorusWrite_ - d2i) & chorusBufMask)]);
      const double cR1 = static_cast<double>(chorusBuf_[static_cast<size_t>((chorusWrite_ - d2i - 1) & chorusBufMask)]);
      const double cWetL = cL0 + (cL1 - cL0) * (d1 - static_cast<double>(d1i));
      const double cWetR = cR0 + (cR1 - cR0) * (d2 - static_cast<double>(d2i));
      chorusWrite_ = (chorusWrite_ + 1) & chorusBufMask;
      tL = tL * (1.0 - cMix * 0.35) + cWetL * cMix * 0.65;
      tR = tR * (1.0 - cMix * 0.35) + cWetR * cMix * 0.65;
    }

    if (useDelay) {
      const int dRead = (delayWrite_ - delaySamples) & delayBufMask;
      delayLpL_ += (static_cast<double>(delayBufL_[static_cast<size_t>(dRead)]) - delayLpL_) * delayLpCoeff;
      delayLpR_ += (static_cast<double>(delayBufR_[static_cast<size_t>(dRead)]) - delayLpR_) * delayLpCoeff;
      delayBufL_[static_cast<size_t>(delayWrite_)] = static_cast<float>(safeFeedbackLimit(tL + delayLpR_ * fb));
      delayBufR_[static_cast<size_t>(delayWrite_)] = static_cast<float>(safeFeedbackLimit(tR + delayLpL_ * fb));
      delayWrite_ = (delayWrite_ + 1) & delayBufMask;

      tL = tL + delayLpL_ * dMix * 0.75;
      tR = tR + delayLpR_ * dMix * 0.75;
    }

    outL[i] += static_cast<float>(safeAudioRail(tL * masterGain));
    outR[i] += static_cast<float>(safeAudioRail(tR * masterGain));
  }
}

// ============================================================================
// 5. Cem3372MultiFilter & XpandaSynth Implementation
// ============================================================================
double Cem3372MultiFilter::process(
    double input,
    double cutoffHz,
    double resonance,
    double sampleRate,
    XpandaFilterMode mode) noexcept {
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
  const double G = cG_;
  const double oneMinusG = cOneMinusG_;
  const double G2 = cG2_;
  const double G3 = cG3_;
  const double G4 = cG4_;

  const double r = clamp(resonance, 0.0, 1.0);
  const double k = r * 4.18;
  const size_t modeIdx = static_cast<size_t>(mode) < CEM3372_MODES.size() ? static_cast<size_t>(mode) : 0u;
  const auto& w = CEM3372_MODES[modeIdx];
  const double bassComp = (mode == XpandaFilterMode::Lp4 || mode == XpandaFilterMode::Lp3) ? (1.0 + r * 0.34) : 1.0;

  double out = 0.0;
  for (int os = 0; os < 2; ++os) {
    thermal_ = -thermal_;
    const double sig = input * bassComp + thermal_ * 0.5;
    const double S = oneMinusG * (G3 * s1_ + G2 * s2_ + G * s3_ + s4_);
    const double uRaw = (sig - k * S) / (1.0 + k * G4);
    const double y0 = fastTanh(uRaw / 2.25) * 2.25;

    // Authentic CEM3372 4-stage OTA cascade with warm interstage tanh compression
    const double v1 = (y0 - s1_) * G;
    const double y1 = fastTanh((v1 + s1_) / 2.65) * 2.65;
    s1_ = y1 + v1;

    const double v2 = (y1 - s2_) * G;
    const double y2 = fastTanh((v2 + s2_) / 2.65) * 2.65;
    s2_ = y2 + v2;

    const double v3 = (y2 - s3_) * G;
    const double y3 = fastTanh((v3 + s3_) / 2.65) * 2.65;
    s3_ = y3 + v3;

    const double v4 = (y3 - s4_) * G;
    const double y4 = fastTanh((v4 + s4_) / 2.65) * 2.65;
    s4_ = y4 + v4;

    out = (w.w0 * y0 - w.w1 * y1 + w.w2 * y2 - w.w3 * y3 + w.w4 * y4) * w.normGain;
  }

  return out * (1.0 + r * 0.14);
}

double XpandaSynth::evalTrackingCurve(double xNorm, XpandaTrkShape shape) noexcept {
  const double x = clamp(xNorm, 0.0, 1.0);
  switch (shape) {
    case XpandaTrkShape::Linear: return x * 2.0 - 1.0;
    case XpandaTrkShape::Exp: return (x * x) * 2.0 - 1.0;
    case XpandaTrkShape::SCurve: {
      const double s = x * x * (3.0 - 2.0 * x);
      return s * 2.0 - 1.0;
    }
    case XpandaTrkShape::Bell: {
      const double d = (x - 0.5) * 2.0;
      return std::exp(-d * d * 3.2) * 2.0 - 1.0;
    }
    case XpandaTrkShape::InvV: return std::abs(x * 2.0 - 1.0) * 2.0 - 1.0;
    case XpandaTrkShape::Step: return (std::floor(x * 5.0) * 0.25) * 2.0 - 1.0;
  }
  return x * 2.0 - 1.0;
}

XpandaSynth::XpandaSynth() {
  constexpr std::array<double, 12> kVoicePans = {
      -0.82, 0.82, -0.5, 0.5, -0.22, 0.22, -0.68, 0.68, -0.36, 0.36, -0.1, 0.1};
  constexpr std::array<double, 6> kCutoffOffsets = {0.02, -0.02, 0.015, -0.015, 0.01, -0.01};

  for (int idx = 0; idx < 12; ++idx) {
    auto& v = voices_[static_cast<size_t>(idx)];
    v.active = false;
    v.midi = 60;
    v.glidedMidi = 60.0;
    v.velocity = 0.85;
    v.age = 0;
    v.vco1 = AnalogVco(1984 + idx * 17);
    v.vco2 = AnalogVco(2084 + idx * 29);
    v.rampVal = 0.0;
    v.ramp2Val = 0.0;
    v.lagVal = 0.0;
    v.pan = kVoicePans[static_cast<size_t>(idx)];
    v.pitchOffset = (static_cast<double>(idx % 6) - 2.5) * 0.012;
    v.cutoffOffset = kCutoffOffsets[static_cast<size_t>(idx % 6)];
  }
  modSlots_[0] = {XpandaModSource::Lfo1, XpandaModDest::Vco12Pitch, 0.0};
  modSlots_[1] = {XpandaModSource::Env3, XpandaModDest::FmAmt, 0.0};
  modSlots_[2] = {XpandaModSource::Lfo2, XpandaModDest::Vco1Pw, 0.0};
  modSlots_[3] = {XpandaModSource::Vel, XpandaModDest::Cutoff, 0.28};
  modSlots_[4] = {XpandaModSource::Wheel, XpandaModDest::Lfo1Rate, 0.15};
  modSlots_[5] = {XpandaModSource::Ramp, XpandaModDest::Cutoff, 0.0};
  for (int i = 6; i < NUM_MOD_SLOTS; ++i) {
    modSlots_[static_cast<size_t>(i)] = {XpandaModSource::None, XpandaModDest::Cutoff, 0.0};
  }
  activeSlotSrcs_.fill(XpandaModSource::None);
  activeSlotDsts_.fill(XpandaModDest::Cutoff);
  activeSlotAmts_.fill(0.0);
}

void XpandaSynth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void XpandaSynth::triggerVoice(XpandaVoice& v, int midi, double velocity, bool forceNoGlide) {
  const bool useGlide = !forceNoGlide && lagRate_ > 0.015;
  if (!useGlide) v.glidedMidi = static_cast<double>(midi);
  else if (v.env2.stage == EnvStage::Idle) v.glidedMidi = static_cast<double>(lastMidi_);

  v.active = true;
  v.midi = midi;
  v.velocity = clamp(velocity, 0.1, 1.15);
  v.age = ++ageCounter_;
  v.rampVal = 0.0;
  v.ramp2Val = 0.0;

  v.env1.trigger();
  v.env2.trigger();
  const double d3 = env3Delay_ > 0.01 ? safePow(env3Delay_, 2.0) * 2.5 : 0.0;
  v.env3.trigger(d3, lastSr_);
}

void XpandaSynth::noteOn(int midi, double velocity) {
  const int poolSize = isMatrix12_ ? 12 : 6;
  if (unisonMode_) {
    const int count = isMatrix12_ ? 8 : 6;
    const bool wasEmpty = monoStack_.empty();
    monoStack_.push(midi);
    for (int i = 0; i < count; ++i) {
      auto& v = voices_[static_cast<size_t>(i)];
      if (wasEmpty || v.env2.stage == EnvStage::Idle) {
        triggerVoice(v, midi, velocity, false);
      } else {
        v.active = true;
        v.midi = midi;
        v.velocity = clamp(velocity, 0.1, 1.0);
      }
    }
    for (int i = count; i < static_cast<int>(voices_.size()); ++i) {
      voices_[static_cast<size_t>(i)].active = false;
      voices_[static_cast<size_t>(i)].env2.reset();
    }
    lastMidi_ = midi;
    return;
  }

  XpandaVoice* target = nullptr;
  for (int i = 0; i < poolSize; ++i) {
    if (voices_[static_cast<size_t>(i)].active && voices_[static_cast<size_t>(i)].midi == midi) {
      target = &voices_[static_cast<size_t>(i)];
      break;
    }
  }
  if (!target) {
    for (int i = 0; i < poolSize; ++i) {
      if (voices_[static_cast<size_t>(i)].env2.stage == EnvStage::Idle) {
        target = &voices_[static_cast<size_t>(i)];
        break;
      }
    }
  }
  if (!target) {
    target = &voices_[0];
    for (int i = 1; i < poolSize; ++i) {
      if (voices_[static_cast<size_t>(i)].age < target->age) {
        target = &voices_[static_cast<size_t>(i)];
      }
    }
  }
  triggerVoice(*target, midi, velocity, false);
  lastMidi_ = midi;
}

void XpandaSynth::noteOff(int midi) {
  if (unisonMode_) {
    const int count = isMatrix12_ ? 8 : 6;
    monoStack_.remove(midi);
    if (!monoStack_.empty()) {
      const int prevMidi = monoStack_.top();
      for (int i = 0; i < count; ++i) {
        auto& v = voices_[static_cast<size_t>(i)];
        v.active = true;
        v.midi = prevMidi;
        if (v.env2.stage == EnvStage::Idle) {
          triggerVoice(v, prevMidi, v.velocity, false);
        }
      }
      lastMidi_ = prevMidi;
      return;
    }
    for (int i = 0; i < count; ++i) {
      auto& v = voices_[static_cast<size_t>(i)];
      if (v.active) {
        v.active = false;
        v.env1.release();
        v.env2.release();
        v.env3.release();
      }
    }
    return;
  }
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      v.env1.release();
      v.env2.release();
      v.env3.release();
    }
  }
}

void XpandaSynth::allNotesOff() {
  monoStack_.clear();
  for (auto& v : voices_) {
    v.active = false;
    v.env1.reset();
    v.env2.reset();
    v.env3.reset();
  }
}

void XpandaSynth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void XpandaSynth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void XpandaSynth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isMatrix12_ = (value.asString() == "vatrix12_mod");
  else if (key == "vco1Pitch") vco1Pitch_ = value.asNumber(vco1Pitch_);
  else if (key == "vco1Tri") vco1Tri_ = value.asBool();
  else if (key == "vco1Saw") vco1Saw_ = value.asBool();
  else if (key == "vco1Pulse") vco1Pulse_ = value.asBool();
  else if (key == "vco1Pw") vco1Pw_ = value.asNumber(vco1Pw_);
  else if (key == "vco1Level") vco1Level_ = value.asNumber(vco1Level_);

  else if (key == "vco2Pitch") vco2Pitch_ = value.asNumber(vco2Pitch_);
  else if (key == "vco2Fine") vco2Fine_ = value.asNumber(vco2Fine_);
  else if (key == "vco2Tri") vco2Tri_ = value.asBool();
  else if (key == "vco2Saw") vco2Saw_ = value.asBool();
  else if (key == "vco2Pulse") vco2Pulse_ = value.asBool();
  else if (key == "vco2Pw") vco2Pw_ = value.asNumber(vco2Pw_);
  else if (key == "vco2Sync") vco2Sync_ = value.asBool();
  else if (key == "vco2Level") vco2Level_ = value.asNumber(vco2Level_);

  else if (key == "fmAmt") fmAmt_ = value.asNumber(fmAmt_);
  else if (key == "fmDest") fmDest_ = parseXpandaFmDest(value.asString());
  else if (key == "noiseLevel") noiseLevel_ = value.asNumber(noiseLevel_);

  else if (key == "filterMode") filterMode_ = parseXpandaFilterMode(value.asString());
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "fltEnvAmt") fltEnvAmt_ = value.asNumber(fltEnvAmt_);
  else if (key == "kbdTrack") kbdTrack_ = value.asNumber(kbdTrack_);

  else if (key == "env1Attack") env1Attack_ = value.asNumber(env1Attack_);
  else if (key == "env1Decay") env1Decay_ = value.asNumber(env1Decay_);
  else if (key == "env1Sustain") env1Sustain_ = value.asNumber(env1Sustain_);
  else if (key == "env1Release") env1Release_ = value.asNumber(env1Release_);

  else if (key == "env2Attack") env2Attack_ = value.asNumber(env2Attack_);
  else if (key == "env2Decay") env2Decay_ = value.asNumber(env2Decay_);
  else if (key == "env2Sustain") env2Sustain_ = value.asNumber(env2Sustain_);
  else if (key == "env2Release") env2Release_ = value.asNumber(env2Release_);

  else if (key == "env3Delay") env3Delay_ = value.asNumber(env3Delay_);
  else if (key == "env3Attack") env3Attack_ = value.asNumber(env3Attack_);
  else if (key == "env3Decay") env3Decay_ = value.asNumber(env3Decay_);
  else if (key == "env3Sustain") env3Sustain_ = value.asNumber(env3Sustain_);
  else if (key == "env3Release") env3Release_ = value.asNumber(env3Release_);

  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "lfo1Rate") lfo1Rate_ = value.asNumber(lfo1Rate_);
  else if (key == "lfo1Sync") lfo1Sync_ = value.asBool();
  else if (key == "lfo1Shape") lfo1Shape_ = parseLfoShape(value.asString());
  else if (key == "lfo2Rate") lfo2Rate_ = value.asNumber(lfo2Rate_);
  else if (key == "lfo2Sync") lfo2Sync_ = value.asBool();
  else if (key == "lfo2Shape") lfo2Shape_ = parseLfoShape(value.asString());
  else if (key == "lfo3Rate") lfo3Rate_ = value.asNumber(lfo3Rate_);
  else if (key == "lfo3Sync") lfo3Sync_ = value.asBool();
  else if (key == "lfo3Shape") lfo3Shape_ = parseLfoShape(value.asString());
  else if (key == "rampTime") rampTime_ = value.asNumber(rampTime_);
  else if (key == "ramp2Time") ramp2Time_ = value.asNumber(ramp2Time_);
  else if (key == "lagRate") lagRate_ = value.asNumber(lagRate_);
  else if (key == "lagSrc") lagSrc_ = parseXpandaModSource(value.asString());
  else if (key == "trkSrc") trkSrc_ = parseXpandaModSource(value.asString());
  else if (key == "trkShape") trkShape_ = parseXpandaTrkShape(value.asString());
  else if (key == "trkDepth") trkDepth_ = clamp(value.asNumber(trkDepth_), -1.0, 1.0);

  else if (key == "polyMode") unisonMode_ = (value.asString() == "unison");
  else if (key == "unisonDetune") unisonDetune_ = value.asNumber(unisonDetune_);
  else if (key == "panSpread") panSpread_ = value.asNumber(panSpread_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);

  else if (key.size() >= 6 && key.compare(0, 3, "mod") == 0) {
    int idx = -1;
    size_t suffixPos = 0;
    if (key.size() >= 7 && key[3] == '1' && key[4] == '0') {
      idx = 9;
      suffixPos = 5;
    } else if (key[3] >= '1' && key[3] <= '9') {
      idx = key[3] - '1';
      suffixPos = 4;
    }
    if (idx >= 0 && idx < NUM_MOD_SLOTS) {
      const std::string_view suf(key.data() + suffixPos, key.size() - suffixPos);
      auto& sl = modSlots_[static_cast<size_t>(idx)];
      if (suf == "Src") sl.src = parseXpandaModSource(value.asString());
      else if (suf == "Dst") sl.dst = parseXpandaModDest(value.asString());
      else if (suf == "Amt") sl.amt = clamp(value.asNumber(sl.amt), -1.0, 1.0);
      else if (suf == "On") sl.enabled = value.asBool();
    }
  }
}

bool XpandaSynth::hasActiveAudio() const {
  if (resonance_ > 0.84) return true;
  for (size_t i = 0; i < voices_.size(); ++i) {
    if (voices_[i].env2.stage != EnvStage::Idle) return true;
  }
  return false;
}

void XpandaSynth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || sampleRate <= 0.0) return;
  lastSr_ = sampleRate;

  const bool isVatrix12 = isMatrix12_;
  const CircuitEnvFactors envF =
      computeCircuitEnvFactors(envImpact_, isVatrix12 ? 0.35 : 0.72, 0.85, 0.15);

  const double lagSec = 0.001 + safePow(lagRate_, 2.2) * 1.15;
  const double lagCoeff = 1.0 - std::exp(-1.0 / (lagSec * sampleRate));
  const double rampSec = 0.008 + safePow(rampTime_, 2.2) * 4.2;
  const double rampStep = 1.0 / (rampSec * sampleRate);
  const double ramp2Sec = 0.008 + safePow(ramp2Time_, 2.2) * 4.2;
  const double ramp2Step = 1.0 / (ramp2Sec * sampleRate);

  const double lfo1BaseHz = lfo1Sync_
                                ? syncedRateHz(syncBpm_, lfo1Rate_)
                                : (lfo1Rate_ <= 0.001 ? 0.0 : 0.08 * std::pow(160.0, clamp(lfo1Rate_, 0.0, 1.0)));
  const double lfo2BaseHz = lfo2Sync_
                                ? syncedRateHz(syncBpm_, lfo2Rate_)
                                : (lfo2Rate_ <= 0.001 ? 0.0 : 0.08 * std::pow(160.0, clamp(lfo2Rate_, 0.0, 1.0)));
  const double lfo3BaseHz = lfo3Sync_
                                ? syncedRateHz(syncBpm_, lfo3Rate_)
                                : (lfo3Rate_ <= 0.001 ? 0.0 : 0.08 * std::pow(160.0, clamp(lfo3Rate_, 0.0, 1.0)));

  const double baseCutHz = 20.0 * std::pow(820.0, clamp(cutoff_, 0.0, 1.0)) * envF.cutoffMult;
  const double baseRes = clamp(resonance_ * envF.resMult, 0.0, 1.0);

  const double tM = envF.envTimeMult;
  const double e1Atk = (0.002 + safePow(env1Attack_, 2.3) * 4.5) * tM;
  const double e1Dec = (0.006 + safePow(env1Decay_, 2.3) * 6.0) * tM;
  const double e1Rel = (0.006 + safePow(env1Release_, 2.3) * 6.0) * tM;
  const double e2Atk = (0.002 + safePow(env2Attack_, 2.3) * 4.0) * tM;
  const double e2Dec = (0.006 + safePow(env2Decay_, 2.3) * 5.8) * tM;
  const double e2Rel = (0.006 + safePow(env2Release_, 2.3) * 6.0) * tM;
  const double e3Atk = (0.002 + safePow(env3Attack_, 2.3) * 4.5) * tM;
  const double e3Dec = (0.006 + safePow(env3Decay_, 2.3) * 6.0) * tM;
  const double e3Rel = (0.006 + safePow(env3Release_, 2.3) * 6.0) * tM;

  int slotCount = 0;
  bool hasLfo1Mod = false;
  bool hasLfo2Mod = false;
  bool hasPanMod = false;
  for (int i = 0; i < NUM_MOD_SLOTS; ++i) {
    const auto& sl = modSlots_[static_cast<size_t>(i)];
    if (sl.enabled && sl.src != XpandaModSource::None && std::abs(sl.amt) > 0.002) {
      activeSlotSrcs_[static_cast<size_t>(slotCount)] = sl.src;
      activeSlotDsts_[static_cast<size_t>(slotCount)] = sl.dst;
      activeSlotAmts_[static_cast<size_t>(slotCount)] = sl.amt;
      if (sl.dst == XpandaModDest::Lfo1Rate) hasLfo1Mod = true;
      if (sl.dst == XpandaModDest::Lfo2Rate) hasLfo2Mod = true;
      if (sl.dst == XpandaModDest::Pan) hasPanMod = true;
      ++slotCount;
    }
  }

  const bool isUnison = unisonMode_;
  const int poolCount = isUnison ? (isVatrix12 ? 8 : 6) : (isVatrix12 ? 12 : 6);
  const double normGain = (isUnison ? 0.40 : 0.62) * masterVolToGain(masterVol_);
  const double drift = (isVatrix12 ? 0.16 : 0.35) * envF.driftMult;
  const double uniDetuneStep = 0.025 + unisonDetune_ * 0.14;

  if (!hasPanMod) {
    for (int vIdx = 0; vIdx < poolCount; ++vIdx) {
      const double panPos = clamp(voices_[static_cast<size_t>(vIdx)].pan * panSpread_, -1.0, 1.0);
      const double ang = ((panPos + 1.0) * PI) * 0.25;
      panL_[static_cast<size_t>(vIdx)] = std::cos(ang);
      panR_[static_cast<size_t>(vIdx)] = std::sin(ang);
    }
  }

  for (int i = 0; i < numSamples; ++i) {
    const double nWhite = noise_.nextWhite();
    double sumL = 0.0;
    double sumR = 0.0;

    for (int vIdx = 0; vIdx < poolCount; ++vIdx) {
      auto& v = voices_[static_cast<size_t>(vIdx)];
      if (v.env2.stage == EnvStage::Idle) continue;

      v.glidedMidi += (static_cast<double>(v.midi) - v.glidedMidi) * lagCoeff;
      v.rampVal = std::min(1.0, v.rampVal + rampStep);
      v.ramp2Val = std::min(1.0, v.ramp2Val + ramp2Step);

      const double e1 = v.env1.process(sampleRate, e1Atk, e1Dec, env1Sustain_, e1Rel, false);
      const double e2 = v.env2.process(sampleRate, e2Atk, e2Dec, env2Sustain_, e2Rel, false);
      const double e3 = v.env3.process(sampleRate, e3Atk, e3Dec, env3Sustain_, e3Rel, false);

      const double kbdSig = clamp((v.glidedMidi - 60.0) * (1.0 / 36.0), -1.0, 1.0);

      double preLfo1Mod = 0.0;
      double preLfo2Mod = 0.0;
      if (hasLfo1Mod || hasLfo2Mod) {
        for (int s = 0; s < slotCount; ++s) {
          const auto dst = activeSlotDsts_[static_cast<size_t>(s)];
          if (dst != XpandaModDest::Lfo1Rate && dst != XpandaModDest::Lfo2Rate) continue;
          double sv = 0.0;
          switch (activeSlotSrcs_[static_cast<size_t>(s)]) {
            case XpandaModSource::Env1: sv = e1; break;
            case XpandaModSource::Env2: sv = e2; break;
            case XpandaModSource::Env3: sv = e3; break;
            case XpandaModSource::Ramp: sv = v.rampVal; break;
            case XpandaModSource::Ramp2: sv = v.ramp2Val; break;
            case XpandaModSource::Vel: sv = v.velocity; break;
            case XpandaModSource::Kbd: sv = kbdSig; break;
            case XpandaModSource::Wheel: sv = modWheel_; break;
            case XpandaModSource::Lag: sv = v.lagVal; break;
            default: sv = 0.0; break;
          }
          if (dst == XpandaModDest::Lfo1Rate) preLfo1Mod += sv * activeSlotAmts_[static_cast<size_t>(s)];
          else preLfo2Mod += sv * activeSlotAmts_[static_cast<size_t>(s)];
        }
      }
      const double l1 = v.lfo1.process(
          (hasLfo1Mod && lfo1BaseHz > 0.0) ? clamp(lfo1BaseHz * fastExp2(preLfo1Mod * 3.5), 0.05, 48.0) : lfo1BaseHz,
          sampleRate,
          lfo1Shape_);
      const double l2 = v.lfo2.process(
          (hasLfo2Mod && lfo2BaseHz > 0.0) ? clamp(lfo2BaseHz * fastExp2(preLfo2Mod * 3.5), 0.05, 48.0) : lfo2BaseHz,
          sampleRate,
          lfo2Shape_);
      const double l3 = v.lfo3.process(lfo3BaseHz, sampleRate, lfo3Shape_);

      // Lag Processor (smooths selected source via lagRate)
      double lagIn = kbdSig;
      if (lagSrc_ == XpandaModSource::Lfo1) lagIn = l1;
      else if (lagSrc_ == XpandaModSource::Env1) lagIn = e1;
      else if (lagSrc_ == XpandaModSource::Wheel) lagIn = modWheel_;
      else if (lagSrc_ == XpandaModSource::Vel) lagIn = v.velocity;
      v.lagVal += (lagIn - v.lagVal) * lagCoeff;

      // Tracking Generator (non-linear curve shaper for KBD/VEL/LFO1/ENV1/WHEEL)
      double trkInNorm = 0.5;
      if (trkSrc_ == XpandaModSource::Kbd) trkInNorm = clamp((kbdSig + 1.0) * 0.5, 0.0, 1.0);
      else if (trkSrc_ == XpandaModSource::Vel) trkInNorm = clamp(v.velocity, 0.0, 1.0);
      else if (trkSrc_ == XpandaModSource::Lfo1) trkInNorm = clamp((l1 + 1.0) * 0.5, 0.0, 1.0);
      else if (trkSrc_ == XpandaModSource::Env1) trkInNorm = clamp(e1, 0.0, 1.0);
      else if (trkSrc_ == XpandaModSource::Wheel) trkInNorm = clamp(modWheel_, 0.0, 1.0);
      const double trkSig = evalTrackingCurve(trkInNorm, trkShape_) * trkDepth_;

      double mVco1P = 0.0, mVco2P = 0.0, mBothP = 0.0, mPw1 = 0.0, mPw2 = 0.0;
      double mFm = 0.0, mCut = 0.0, mRes = 0.0, mVca = 0.0, mPan = 0.0;
      double mV1Lvl = 0.0, mV2Lvl = 0.0, mNseLvl = 0.0, mFltEnv = 0.0;

      for (int s = 0; s < slotCount; ++s) {
        double srcVal = 0.0;
        switch (activeSlotSrcs_[static_cast<size_t>(s)]) {
          case XpandaModSource::Env1: srcVal = e1; break;
          case XpandaModSource::Env2: srcVal = e2; break;
          case XpandaModSource::Env3: srcVal = e3; break;
          case XpandaModSource::Lfo1: srcVal = l1; break;
          case XpandaModSource::Lfo2: srcVal = l2; break;
          case XpandaModSource::Lfo3: srcVal = l3; break;
          case XpandaModSource::Ramp: srcVal = v.rampVal; break;
          case XpandaModSource::Ramp2: srcVal = v.ramp2Val; break;
          case XpandaModSource::Vel: srcVal = v.velocity; break;
          case XpandaModSource::Kbd: srcVal = kbdSig; break;
          case XpandaModSource::Wheel: srcVal = modWheel_; break;
          case XpandaModSource::Trk: srcVal = trkSig; break;
          case XpandaModSource::Lag: srcVal = v.lagVal; break;
          case XpandaModSource::None: break;
        }
        const double delta = srcVal * activeSlotAmts_[static_cast<size_t>(s)];
        switch (activeSlotDsts_[static_cast<size_t>(s)]) {
          case XpandaModDest::Vco1Pitch: mVco1P += delta; break;
          case XpandaModDest::Vco2Pitch: mVco2P += delta; break;
          case XpandaModDest::Vco12Pitch: mBothP += delta; break;
          case XpandaModDest::Vco1Pw: mPw1 += delta; break;
          case XpandaModDest::Vco2Pw: mPw2 += delta; break;
          case XpandaModDest::FmAmt: mFm += delta; break;
          case XpandaModDest::Cutoff: mCut += delta; break;
          case XpandaModDest::Resonance: mRes += delta; break;
          case XpandaModDest::Vca: mVca += delta; break;
          case XpandaModDest::Pan: mPan += delta; break;
          case XpandaModDest::Vco1Lvl: mV1Lvl += delta; break;
          case XpandaModDest::Vco2Lvl: mV2Lvl += delta; break;
          case XpandaModDest::NoiseLvl: mNseLvl += delta; break;
          case XpandaModDest::FltEnvAmt: mFltEnv += delta; break;
          case XpandaModDest::Lfo1Rate:
          case XpandaModDest::Lfo2Rate:
          case XpandaModDest::None:
            break;
        }
      }

      const double uniDetune = isUnison
                                   ? (static_cast<double>(vIdx) - static_cast<double>(poolCount - 1) * 0.5) * uniDetuneStep
                                   : 0.0;
      const double noteBase =
          v.glidedMidi + v.pitchOffset + envF.pitchOffsetSemis + uniDetune + pitchBend_ * 2.0 + mBothP * 7.0;

      const double effPw1 = clamp(vco1Pw_ + mPw1 * 0.44, 0.05, 0.95);
      const double effPw2 = clamp(vco2Pw_ + mPw2 * 0.44, 0.05, 0.95);

      const double baseF1 = midiToHz(noteBase + vco1Pitch_ + mVco1P * 12.0);
      const double baseF2 = midiToHz(noteBase + vco2Pitch_ + vco2Fine_ * 0.5 + mVco2P * 12.0);

      const double vco2PrevTri = polyBlampTri(v.vco2.phase, v.vco2.lastDt);
      const double effFmAmt = clamp(fmAmt_ + mFm, 0.0, 1.4);
      const double fmLinVco1 = fmDest_ == XpandaFmDest::Vco1 ? (1.0 + vco2PrevTri * effFmAmt * 1.18) : 1.0;
      const double f1Hz = clamp(baseF1 * std::max(0.08, fmLinVco1), 8.0, sampleRate * 0.44);

      const double raw1 = v.vco1.processSample(f1Hz, sampleRate, WaveShape::Saw, effPw1, drift);
      const bool w1 = v.vco1.wrapped;
      const double p1 = v.vco1.phase;
      const double dt1 = v.vco1.lastDt;
      double out1 = 0.0;
      if (vco1Saw_) out1 += raw1;
      if (vco1Tri_) out1 += polyBlampTri(p1, dt1);
      if (vco1Pulse_) out1 += bandlimitedPulse(p1, dt1, effPw1);

      const double raw2 = v.vco2.processSample(
          baseF2,
          sampleRate,
          WaveShape::Saw,
          effPw2,
          drift,
          vco2Sync_ && w1,
          p1,
          dt1);
      const double p2 = v.vco2.phase;
      const double dt2 = v.vco2.lastDt;
      const double tri2 = polyBlampTri(p2, dt2);
      double out2 = 0.0;
      if (vco2Saw_) out2 += raw2;
      if (vco2Tri_) out2 += tri2;
      if (vco2Pulse_) out2 += bandlimitedPulse(p2, dt2, effPw2);

      const double effV1L = clamp(vco1Level_ + mV1Lvl, 0.0, 1.35);
      const double effV2L = clamp(vco2Level_ + mV2Lvl, 0.0, 1.35);
      const double effNL = clamp(noiseLevel_ + mNseLvl, 0.0, 1.2);
      const double voiceMix = out1 * effV1L * 0.34 + out2 * effV2L * 0.34 + nWhite * effNL * 0.28;

      const double kbdOct = ((v.glidedMidi - 48.0) * (1.0 / 12.0)) * kbdTrack_;
      const double vcfFmOct = fmDest_ == XpandaFmDest::Vcf ? tri2 * effFmAmt * 2.8 : 0.0;
      const double effFltEnv = clamp(fltEnvAmt_ + mFltEnv, -1.4, 1.4);
      const double cutOct = kbdOct + e1 * effFltEnv * 5.2 + mCut * 4.5 + vcfFmOct + v.cutoffOffset;
      const double cutHz = baseCutHz * fastExp2(cutOct);
      const double res = clamp(baseRes + mRes * 0.65, 0.0, 1.0);

      const double filtered = v.filter.process(voiceMix, cutHz, res, sampleRate, filterMode_);
      const double vcaGain = clamp(e2 * (1.0 + mVca * 0.6), 0.0, 1.5);
      const double vOut = filtered * vcaGain * computeVoiceAmpScale(v.velocity);

      if (hasPanMod) {
        const double panPos = clamp(v.pan * panSpread_ + mPan * 0.85, -1.0, 1.0);
        const double ang = ((panPos + 1.0) * PI) * 0.25;
        sumL += vOut * std::cos(ang);
        sumR += vOut * std::sin(ang);
      } else {
        sumL += vOut * panL_[static_cast<size_t>(vIdx)];
        sumR += vOut * panR_[static_cast<size_t>(vIdx)];
      }
    }

    outL[i] += static_cast<float>(safeAudioRail(sumL * normGain));
    outR[i] += static_cast<float>(safeAudioRail(sumR * normGain));
  }
}

} // namespace VibeVolt::Dsp
