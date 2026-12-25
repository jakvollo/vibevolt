#pragma once

#include "DspCommon.h"

namespace VibeVolt::Dsp {

// ============================================================================
// 1. CARP 26 Semi-Modular Console Synthesizer (1971)
// ============================================================================
/**
 * CARP 26 Semi-Modular Console Synthesizer (1971).
 * 1:1 Functional Signal Flow:
 * - 3x Discrete Analog VCOs (VCO1 Audio/LF, VCO2 w/ FM+PWM+Sync, VCO3 Audio/LF)
 * - Balanced Diode Ring Modulator (VCO1 x VCO2)
 * - White/Pink Noise Generator + Stepped Sample & Hold (S&H)
 * - 24 dB/oct Ladder VCF with Rev 1 (4012 Ladder-style) vs Rev 2 (4072) Revision Switch
 * - Dual Envelope Generators (ADSR + AR)
 * - Built-in Mechanical Spring Reverb Tank (dispersive multi-spring delay network)
 */
class Carp2600Synth final : public SynthInstrument {
public:
  Carp2600Synth() = default;

  void setEnvironment(const EnvironmentState& env) override;
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  AnalogVco vco1_{2601};
  AnalogVco vco2_{2602};
  AnalogVco vco3_{2603};
  NoiseGenerator noise_{0x260026u};
  Carp2600Filter filter_{};
  AnalogEnvelope adsrEnv_{};
  AnalogEnvelope arEnv_{};
  EnvironmentState envImpact_{};

  // Built-in Spring Reverb Tank (3 prime dispersive spring lengths + damping)
  std::array<float, 4096> sp1_{};
  std::array<float, 4096> sp2_{};
  std::array<float, 4096> sp3_{};
  int spIdx1_ = 0;
  int spIdx2_ = 0;
  int spIdx3_ = 0;
  double spLp_ = 0.0;
  int springTailFrames_ = 0;

  // Sample & Hold state
  double shValue_ = 0.0;
  double shPhase_ = 0.0;
  double prevVco3Phase_ = 0.0;

  std::array<int, 128> noteStack_{};
  int noteStackSize_ = 0;
  int currentMidi_ = 48;
  double glidedMidi_ = 48.0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  // Revision Switch: true = rev1_4012, false = rev2_4072
  bool isRev14012_ = true;

  // VCO 1
  double vco1Coarse_ = 0.0; // -24..+24 st
  double vco1Fine_ = 0.0;
  double vco1Wave_ = 0.0; // 0 saw, 1 sq, 2 pulse
  bool vco1LfMode_ = false;

  // VCO 2
  double vco2Coarse_ = 0.0;
  double vco2Fine_ = 0.1;
  double vco2Wave_ = 0.0; // 0 saw, 1 tri, 2 pulse, 3 sq
  double vco2Pw_ = 0.45;
  bool vco2Sync_ = false;
  double vco2FmAmt_ = 0.0; // ADSR -> VCO2 FM

  // VCO 3
  double vco3Coarse_ = -12.0;
  double vco3Fine_ = -0.08;
  double vco3Wave_ = 0.0;
  bool vco3LfMode_ = false; // When LF, VCO3 becomes LFO + S&H Clock

  // Ring Mod, S&H & Noise
  bool noiseIsWhite_ = true; // 'white' vs 'pink'
  double shRate_ = 0.35;
  bool shSync_ = false;
  double syncBpm_ = 120.0;
  double shVcoMod_ = 0.0;
  double shFilterMod_ = 0.0;

  // Mixer
  double vco1Level_ = 0.72;
  double vco2Level_ = 0.7;
  double vco3Level_ = 0.55;
  double ringModLevel_ = 0.0;
  double noiseLevel_ = 0.0;

  // VCF
  double cutoff_ = 0.54;
  double resonance_ = 0.38;
  double vcfAdsrAmt_ = 0.62;
  double vcfVco2Fm_ = 0.0;
  double kbdTrack_ = 0.75;

  // ADSR & AR
  double adsrAttack_ = 0.005;
  double adsrDecay_ = 0.38;
  double adsrSustain_ = 0.45;
  double adsrRelease_ = 0.3;

  double arAttack_ = 0.008;
  double arRelease_ = 0.32;
  bool vcaUseAdsr_ = false; // 'adsr' vs 'ar'

  // Console Output + Built-in Spring Reverb Tank
  double portamento_ = 0.04;
  double springMix_ = 0.22;
  double vcfDirect_ = 0.0;
  double masterVol_ = 0.65;
  double noteVel_ = 1.0;
};

// ============================================================================
// 2. Prompt-5 (1978)
// ============================================================================
/**
 * Prompt-5 (1978).
 * 5-voice polyphonic analog with Poly-Mod, Hard Sync, Unison, and Rev 2 (SSM2040) vs Rev 3 (CEM3320) switch.
 */
class Profit5Synth final : public SynthInstrument {
public:
  Profit5Synth();

  void setEnvironment(const EnvironmentState& env) override;
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  struct ProfitVoice {
    bool active = false;
    int midi = 60;
    double glidedMidi = 60.0;
    double velocity = 1.0;
    uint64_t age = 0;
    int layerIndex = 0;
    AnalogVco vcoA{500};
    AnalogVco vcoB{700};
    ProfitFilter filter{};
    AnalogEnvelope fltEnv{};
    AnalogEnvelope ampEnv{};
    double pitchOffset = 0.0;
    double cutoffOffset = 0.0;
  };

  ProfitVoice& allocVoice(int poolLimit, int midi, bool forceNew, double velocity);

  std::array<ProfitVoice, 10> voices_{};
  NoiseGenerator noise_{0x55555u};
  LfoOscillator lfo_{};
  EnvironmentState envImpact_{};
  uint64_t ageCounter_ = 0;
  int lastTriggeredMidi_ = 60;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  // true = rev2_ssm2040, false = rev3_cem3320
  bool isRev2Ssm_ = true;

  double oscAFreq_ = 0.0;
  bool oscASaw_ = true;
  bool oscAPulse_ = false;
  double oscAPw_ = 0.5;
  bool oscASync_ = false;

  double oscBFreq_ = -12.0;
  double oscBFine_ = 0.06;
  bool oscBSaw_ = true;
  bool oscBTri_ = false;
  bool oscBPulse_ = false;
  double oscBPw_ = 0.5;
  bool oscBLowFreq_ = false;
  bool oscBKbd_ = true;

  double oscALevel_ = 0.75;
  double oscBLevel_ = 0.72;
  double noiseLevel_ = 0.0;

  double polyFltEnvAmt_ = 0.0;
  double polyOscBAmt_ = 0.0;
  bool polyDestFreqA_ = false;
  bool polyDestPwA_ = false;
  bool polyDestFilter_ = false;

  double lfoRate_ = 0.35;
  bool lfoSync_ = false;
  double syncBpm_ = 120.0;
  LfoShape lfoShape_ = LfoShape::Tri;
  double lfoInitialAmt_ = 0.0;
  bool wheelDestFreqA_ = true;
  bool wheelDestFreqB_ = true;
  bool wheelDestFilter_ = false;
  bool wheelDestPw_ = false;

  double cutoff_ = 0.52;
  double resonance_ = 0.28;
  double fltEnvAmt_ = 0.55;
  bool kbdTrack_ = true;

  double fltAttack_ = 0.008;
  double fltDecay_ = 0.45;
  double fltSustain_ = 0.35;
  double fltRelease_ = 0.38;

  double ampAttack_ = 0.006;
  double ampDecay_ = 0.4;
  double ampSustain_ = 0.75;
  double ampRelease_ = 0.42;

  bool unison_ = false;
  bool unisonPoly_ = false; // 'mono' vs 'poly'
  double unisonDetune_ = 0.38;
  double glide_ = 0.0;
  double masterVol_ = 0.65;

  std::array<double, 10> panL_{};
  std::array<double, 10> panR_{};
  MonoNoteStack monoStack_{};
};

// ============================================================================
// 3. Yahaha XD7 6-Operator FM Synthesizer (1983)
// ============================================================================
struct Xd7OperatorParams {
  bool on = true;
  double ratio = 1.0;   // coarse+fine ratio e.g. 1.0, 2.0, 14.0
  double detune = 0.0;  // -7..+7
  double level = 99.0;  // 0..99
  double velSens = 2.0; // 0..7
  double r1 = 95.0;     // 0..99
  double r2 = 65.0;
  double r3 = 40.0;
  double r4 = 65.0;
  double l1 = 99.0;     // 0..99
  double l2 = 85.0;
  double l3 = 75.0;
  double l4 = 0.0;
};

struct Xd7OpState {
  double phase = 0.0;    // 0..4096
  uint8_t envStage = 0;  // 0=idle, 1=R1->L1, 2=R2->L2, 3=R3->L3(sustain), 4=R4->L4(release)
  double envDb = 0.0;    // 0..99 (logarithmic XD7 level)
};

/**
 * Yahaha XD7 (1983) — Exact YM21280 (OPS) + YM21290 (EGS) 6-operator Phase Modulation engine:
 * - All 32 silicon ROM algorithms
 * - 4096-entry log-sine ROM & logarithmic envelope scaling
 * - 4-rate / 4-level XD7 Operator Envelopes
 * - Tomisawa 2-sample anti-hunting self-feedback filter
 * - BA9221 + TC4066BP 12-bit mantissa + 3-bit shift exponent DAC + 16 kHz Sallen-Key filter
 */
class Xd7Synth final : public SynthInstrument {
public:
  Xd7Synth();

  // Crystal-locked digital FM IC stays pitch-accurate regardless of ambient weather
  void setEnvironment(const EnvironmentState&) override {}
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  struct Xd7Voice {
    bool active = false;
    int midi = 60;
    double velocity = 1.0;
    uint64_t age = 0;
    std::array<Xd7OpState, 6> ops{};
    double fb0 = 0.0;
    double fb1 = 0.0;
    double delayBuf = 0.0; // 1-step pipeline delay (SEL=3)
  };

  static double stepOpEnv(Xd7OpState& st, const Xd7OperatorParams& p, double sampleRate, int midi) noexcept;

  std::array<Xd7Voice, 16> voices_{};
  LfoOscillator lfo_{};
  uint64_t ageCounter_ = 0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;
  double lp16k1_ = 0.0;
  double lp16k2_ = 0.0;
  double sk1S1_ = 0.0;
  double sk1S2_ = 0.0;
  double sk2S1_ = 0.0;
  double sk2S2_ = 0.0;

  // Revision switch: false = mk1_12bit, true = mk2_16bit
  bool isMk2_ = false;

  // Global Patch Params
  int algorithm_ = 5; // 1..32 (Alg 5 = classic E.PIANO 1)
  int feedback_ = 6;  // 0..7
  double transpose_ = 0.0; // -24..+24
  double lfoSpeed_ = 35.0; // 0..99
  bool lfoSync_ = false;
  double syncBpm_ = 120.0;
  LfoShape lfoWave_ = LfoShape::Sine;
  double lfoPmd_ = 0.0; // 0..99
  double lfoAmd_ = 0.0; // 0..99
  double masterVol_ = 0.65;

  std::array<Xd7OperatorParams, 6> opParams_{};
  std::array<double, 6> opDetuneMults_{};
};

// ============================================================================
// 4. HS8000 / VP-8080 Analog Modeling Synthesizer (1997)
// ============================================================================
enum class JpOsc1Wave : uint8_t { HyperSaw = 0, TriMod, Feedback, Saw, Pulse, Tri, Noise, None };
enum class JpOsc2Wave : uint8_t { Saw = 0, Pulse, Tri, Noise, None };
enum class JpFilterType : uint8_t { Lpf = 0, Bpf, Hpf };

class JpSvfFilter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(
      double input,
      double cutoffHz,
      double res,
      double sampleRate,
      JpFilterType type,
      bool slope24) noexcept;

private:
  double s1_ = 0.0;
  double s2_ = 0.0;
  double s3_ = 0.0;
  double s4_ = 0.0;
  double cSr_ = -1.0;
  double cFc_ = -1.0;
  double cg_ = 0.0;
};

/**
 * HS8000 / VP-8080 Analog Modeling Synthesizer (1997).
 * - HyperSaw: Exact 7-oscillator Szabo ratios, 11th-order detune curve, center/side mix curve & HPF mud removal
 * - Feedback Oscillator: tunable short waveguide/comb limiter loop (guitar-like harmonic sustain)
 * - Triangle Mod wavefolder, Cross-Mod (OSC2 -> OSC1 FM), Ring Mod, Osc Sync
 * - Dual-slope 12/24 dB LPF/BPF/HPF + Dual ADSR + Pitch Env + Dual-mode Unison (MONO / POLY)
 * - Onboard Tone EQ, Stereo Chorus & Tempo/Free Delay
 */
class Vp8000Synth final : public SynthInstrument {
public:
  Vp8000Synth();

  void setEnvironment(const EnvironmentState&) override {}
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  static constexpr int FB_LINE_LEN = 4096;
  static constexpr int CHORUS_BUF_LEN = 4096;
  static constexpr int DELAY_BUF_LEN = 262144;

  struct JpVoice {
    bool active = false;
    int midi = 60;
    double glidedMidi = 60.0;
    double velocity = 1.0;
    uint64_t age = 0;
    int layerIndex = 0;
    std::array<double, 7> ssPhases{};
    double osc1Phase = 0.0;
    double osc2Phase = 0.0;
    std::vector<float> fbLine;
    int fbWrite = 0;
    double fbLp = 0.0;
    double ssHpState = 0.0;
    JpSvfFilter filter{};
    AnalogEnvelope fltEnv{};
    AnalogEnvelope ampEnv{};
    AnalogEnvelope pitchEnv{};
    double pan = 0.0;
    double detuneSeed = 0.0;
    double prevOut2 = 0.0;
  };

  void allocateVoice(int midi, double velocity, int layerIndex, double pan, double detuneSeed);

  std::array<JpVoice, 16> voices_{};
  LfoOscillator lfo1_{};
  LfoOscillator lfo2_{};
  NoiseGenerator noise_{0x800080u};
  uint64_t ageCounter_ = 0;
  int lastTriggeredMidi_ = 60;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;
  int delayTailFrames_ = 0;
  std::array<double, 16> panL_{};
  std::array<double, 16> panR_{};

  // Stereo Chorus & Delay FX lines internal to HS8000 voice path (pre-allocated in constructor)
  std::vector<float> chorusBuf_;
  int chorusWrite_ = 0;
  double chorusLfoPhase_ = 0.0;
  std::vector<float> delayBufL_;
  std::vector<float> delayBufR_;
  int delayWrite_ = 0;
  double delayLpL_ = 0.0;
  double delayLpR_ = 0.0;
  double bassLpL_ = 0.0;
  double bassLpR_ = 0.0;
  double trebLpL_ = 0.0;
  double trebLpR_ = 0.0;

  // Revision: false = vp8000_1997, true = vp8080_1998
  bool is8080_ = false;

  // Oscillator Common
  double oscBalance_ = 0.22; // 0 = 100% OSC1, 1 = 100% OSC2
  double xmod_ = 0.0;
  double pitchEnvDepth_ = 0.0;
  double pitchEnvDecay_ = 0.18;

  // OSC 1 (HyperSaw / Feedback / Tri-Mod / Wave)
  JpOsc1Wave osc1Wave_ = JpOsc1Wave::HyperSaw;
  double osc1Ctrl1_ = 0.56; // HyperSaw Detune / Tri-Mod Warp / Feedback Amt
  double osc1Ctrl2_ = 0.68; // HyperSaw Mix / Pulse Width / Feedback Harmonic

  // OSC 2
  JpOsc2Wave osc2Wave_ = JpOsc2Wave::Saw;
  double osc2Range_ = 0.0; // -24..+24 semitones
  double osc2Fine_ = 0.08; // -1..+1
  double osc2Pw_ = 0.5;
  bool osc2Sync_ = false;
  bool ringMod_ = false;

  // Filter
  JpFilterType filterType_ = JpFilterType::Lpf;
  bool slope24_ = true;
  double cutoff_ = 0.64;
  double resonance_ = 0.22;
  double keyFollow_ = 0.55;
  double fltEnvAmt_ = 0.45;
  double fltLfoAmt_ = 0.0;

  // Envelopes
  double fltAttack_ = 0.008;
  double fltDecay_ = 0.44;
  double fltSustain_ = 0.36;
  double fltRelease_ = 0.35;

  double ampAttack_ = 0.006;
  double ampDecay_ = 0.38;
  double ampSustain_ = 0.78;
  double ampRelease_ = 0.42;

  // LFO
  double syncBpm_ = 120.0;
  double lfo1Rate_ = 0.34;
  bool lfo1Sync_ = false;
  LfoShape lfo1Shape_ = LfoShape::Tri;
  double lfo1PitchAmt_ = 0.0;
  double lfo2Rate_ = 0.24;
  bool lfo2Sync_ = false;
  double lfo2CtrlAmt_ = 0.0;

  // Performance / Unison / FX
  bool unison_ = false;
  bool unisonMono_ = false; // 'mono' vs 'poly' (default 'poly')
  double unisonDetune_ = 0.38;
  double portamento_ = 0.0;
  double toneBass_ = 0.54;
  double toneTreble_ = 0.56;
  double chorusMix_ = 0.28;
  double delayTime_ = 0.34;
  bool delaySync_ = false;
  double delayFeedback_ = 0.32;
  double delayMix_ = 0.18;
  double masterVol_ = 0.65;
  MonoNoteStack monoStack_{};
};

// ============================================================================
// 5. X-Panda / Vatrix-12 Analog Synthesizer (1984)
// ============================================================================
enum class XpandaFilterMode : uint8_t {
  Lp4 = 0,
  Lp3,
  Lp2,
  Lp1,
  Hp3,
  Hp2,
  Hp1,
  Bp4,
  Bp2,
  Notch2,
  Ap3,
  Ph3Lp1,
  Hp2Lp1,
  Hp3Lp1,
  NotchLp1
};

enum class XpandaModSource : uint8_t {
  None = 0,
  Env1,
  Env2,
  Env3,
  Lfo1,
  Lfo2,
  Lfo3,
  Ramp,
  Vel,
  Kbd,
  Wheel,
  Trk,
  Lag,
  Ramp2
};

enum class XpandaModDest : uint8_t {
  Vco1Pitch = 0,
  Vco2Pitch,
  Vco12Pitch,
  Vco1Pw,
  Vco2Pw,
  FmAmt,
  Cutoff,
  Resonance,
  Vca,
  Lfo1Rate,
  Pan,
  Vco1Lvl,
  Vco2Lvl,
  NoiseLvl,
  Lfo2Rate,
  FltEnvAmt,
  None
};

enum class XpandaTrkShape : uint8_t { Linear = 0, Exp, SCurve, Bell, InvV, Step };

enum class XpandaFmDest : uint8_t { Vco1 = 0, Vcf, None };

/**
 * X-Panda CEM3372 4-Pole OTA Cascade + Buffered Pole-Mixing Matrix (15 filter modes).
 * 2x oversampled ZDF solver with per-stage OTA soft saturation & bass-compensated resonance.
 */
class Cem3372MultiFilter {
public:
  void reset() noexcept { s1_ = s2_ = s3_ = s4_ = 0.0; }

  double process(
      double input,
      double cutoffHz,
      double resonance,
      double sampleRate,
      XpandaFilterMode mode) noexcept;

private:
  double s1_ = 0.0;
  double s2_ = 0.0;
  double s3_ = 0.0;
  double s4_ = 0.0;
  double thermal_ = 1e-6;
  double cSr_ = -1.0;
  double cFc_ = -1.0;
  double cG_ = 0.0;
  double cOneMinusG_ = 1.0;
  double cG2_ = 0.0;
  double cG3_ = 0.0;
  double cG4_ = 0.0;
};

/**
 * X-Panda (1984) — 6-Voice (12-Voice Vatrix-12 mod) Matrix Modulation Analog Synthesizer.
 * - Dual CEM3374 VCOs with simultaneous Tri/Saw/PWM, Hard Sync (VCO1->VCO2), and Linear FM (VCO2 Tri -> VCO1 or VCF)
 * - Exact CEM3372 15-Mode Pole-Mixing ZDF Filter with per-stage OTA saturation & bass-retaining resonance
 * - 3x DADSR Envelopes + 3x Multi-Wave/S&H LFOs + Dual Ramp Generators + Tracking Generator + Lag Processor + 10-Slot Matrix
 */
class XpandaSynth final : public SynthInstrument {
public:
  XpandaSynth();

  void setEnvironment(const EnvironmentState& env) override;
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  static constexpr int NUM_MOD_SLOTS = 10;

  struct ModSlot {
    XpandaModSource src = XpandaModSource::None;
    XpandaModDest dst = XpandaModDest::Cutoff;
    double amt = 0.0;
    bool enabled = true;
  };

  struct XpandaVoice {
    bool active = false;
    int midi = 60;
    double glidedMidi = 60.0;
    double velocity = 0.85;
    uint64_t age = 0;
    AnalogVco vco1{1984};
    AnalogVco vco2{2084};
    Cem3372MultiFilter filter{};
    AnalogEnvelope env1{};
    AnalogEnvelope env2{};
    AnalogEnvelope env3{};
    LfoOscillator lfo1{};
    LfoOscillator lfo2{};
    LfoOscillator lfo3{};
    double rampVal = 0.0;
    double ramp2Val = 0.0;
    double lagVal = 0.0;
    double pan = 0.0;
    double pitchOffset = 0.0;
    double cutoffOffset = 0.0;
  };

  static double evalTrackingCurve(double xNorm, XpandaTrkShape shape) noexcept;
  void triggerVoice(XpandaVoice& v, int midi, double velocity, bool forceNoGlide);

  std::array<XpandaVoice, 12> voices_{};
  NoiseGenerator noise_{0x19840bu};
  EnvironmentState envImpact_{};
  uint64_t ageCounter_ = 0;
  int lastMidi_ = 60;
  double lastSr_ = 48000.0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  // Revision: false = xpanda_1984, true = vatrix12_mod
  bool isMatrix12_ = false;

  // VCO 1 (CEM3374)
  double vco1Pitch_ = 0.0;
  bool vco1Tri_ = true;
  bool vco1Saw_ = true;
  bool vco1Pulse_ = false;
  double vco1Pw_ = 0.45;
  double vco1Level_ = 0.72;

  // VCO 2 (CEM3374)
  double vco2Pitch_ = 0.0;
  double vco2Fine_ = 0.12;
  bool vco2Tri_ = false;
  bool vco2Saw_ = true;
  bool vco2Pulse_ = false;
  double vco2Pw_ = 0.4;
  bool vco2Sync_ = false;
  double vco2Level_ = 0.68;

  // Linear FM & Noise
  double fmAmt_ = 0.0;
  XpandaFmDest fmDest_ = XpandaFmDest::Vco1;
  double noiseLevel_ = 0.0;

  // CEM3372 15-Mode Pole-Mixing VCF
  XpandaFilterMode filterMode_ = XpandaFilterMode::Lp4;
  double cutoff_ = 0.52;
  double resonance_ = 0.28;
  double fltEnvAmt_ = 0.55;
  double kbdTrack_ = 0.65;

  // Envelopes (ENV1 Filter, ENV2 Amp, ENV3 Free Mod)
  double env1Attack_ = 0.008;
  double env1Decay_ = 0.48;
  double env1Sustain_ = 0.38;
  double env1Release_ = 0.42;

  double env2Attack_ = 0.006;
  double env2Decay_ = 0.42;
  double env2Sustain_ = 0.82;
  double env2Release_ = 0.45;

  double env3Delay_ = 0.0;
  double env3Attack_ = 0.22;
  double env3Decay_ = 0.55;
  double env3Sustain_ = 0.5;
  double env3Release_ = 0.48;

  // 3x LFO + Dual Ramp + Lag Processor + Tracking Generator
  double syncBpm_ = 120.0;
  double lfo1Rate_ = 0.28;
  bool lfo1Sync_ = false;
  LfoShape lfo1Shape_ = LfoShape::Tri;
  double lfo2Rate_ = 0.42;
  bool lfo2Sync_ = false;
  LfoShape lfo2Shape_ = LfoShape::Sine;
  double lfo3Rate_ = 0.65;
  bool lfo3Sync_ = false;
  LfoShape lfo3Shape_ = LfoShape::Sh;
  double rampTime_ = 0.35;
  double ramp2Time_ = 0.65;
  double lagRate_ = 0.02;
  XpandaModSource lagSrc_ = XpandaModSource::Kbd;
  XpandaModSource trkSrc_ = XpandaModSource::Kbd;
  XpandaTrkShape trkShape_ = XpandaTrkShape::SCurve;
  double trkDepth_ = 0.65;

  // Voice & Master (-9.0 dB default headroom = 0.65)
  bool unisonMode_ = false; // 'poly' vs 'unison'
  double unisonDetune_ = 0.38;
  double panSpread_ = 0.78;
  double masterVol_ = 0.65;

  // 10-Slot Authentic Matrix Modulation
  std::array<ModSlot, NUM_MOD_SLOTS> modSlots_{};

  std::array<double, 12> panL_{};
  std::array<double, 12> panR_{};
  std::array<XpandaModSource, NUM_MOD_SLOTS> activeSlotSrcs_{};
  std::array<XpandaModDest, NUM_MOD_SLOTS> activeSlotDsts_{};
  std::array<double, NUM_MOD_SLOTS> activeSlotAmts_{};
  MonoNoteStack monoStack_{};
};

} // namespace VibeVolt::Dsp
