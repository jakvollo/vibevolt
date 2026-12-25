#pragma once

#include "DspCommon.h"

namespace VibeVolt::Dsp {

inline constexpr std::array<std::string_view, 11> D808_VOICES = {
    "bd", "sd", "lt", "mt", "ht", "rs", "cp", "cb", "cy", "oh", "ch"};

inline constexpr std::array<std::string_view, 11> D909_VOICES = {
    "bd", "sd", "lt", "mt", "ht", "rs", "cp", "ch", "oh", "cr", "rd"};

inline constexpr std::array<std::string_view, 15> LEAN_VOICES = {
    "bd", "sd", "ss", "ch", "oh", "lt", "mt", "ht", "cr", "rd", "cb", "cp", "cab", "tam", "cga"};

inline constexpr std::array<std::string_view, 16> VDSV_VOICES = {
    "bd", "sd", "lt", "mt", "ht", "hh", "cy",
    "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"};

// ============================================================================
// 1. 808 Rhythm Composer (1980)
// ============================================================================
class D808DrumMachine final : public DrumInstrument {
public:
  enum class Revision : uint8_t { Stock1980 = 0, BoomMod };

  D808DrumMachine();

  void setEnvironment(const EnvironmentState& env) override;
  void triggerPad(const std::string& padId, double velocity) override;
  void setPatternStep(int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setSequencerState(bool playing, double bpm) override;
  void stopAllVoices() override;
  int getCurrentStep() const override;
  bool getClockPosition(double sampleRate, SequencerClockPosition& out) const override;
  void alignClockPosition(int step, double frac, double sampleRate) override;
  void setStepRepeat(bool active, int lengthSteps) override;
  void clearPatternChainSlot(int slotIdx) override;
  void setPatternChainSlotStep(int slotIdx, int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setPatternChainConfig(bool enabled, int activeSlot, const std::array<bool, 4>& populated, const std::array<int, 4>& repeatCounts) override;
  int getActivePatternSlot() const override { return chain_.activeSlot; }
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  enum VoiceIdx : int {
    BD = 0,
    SD,
    LT,
    MT,
    HT,
    RS,
    CP,
    CB,
    CY,
    OH,
    CH,
    VOICE_COUNT = 11
  };

  class BridgedTResonator {
  public:
    bool isActive() const noexcept { return std::abs(x_) + std::abs(v_) > 1e-6; }
    void excite(double impulse) noexcept { v_ += impulse; }
    void silence() noexcept { x_ = 0.0; v_ = 0.0; }
    double process(double freqHz, double decaySamples, double sampleRate) noexcept;

  private:
    double x_ = 0.0;
    double v_ = 0.0;
    double cSr_ = -1.0;
    double cFreq_ = -1.0;
    double cDec_ = -1.0;
    double cr_ = 0.0;
    double cCos_ = 1.0;
    double cSin_ = 0.0;
  };

  class BiquadBpf {
  public:
    double process(double x, double fc, double q, double sampleRate) noexcept;

  private:
    void updateCoeffs(double fc, double q, double sampleRate) noexcept;

    double z1_ = 0.0;
    double z2_ = 0.0;
    double a0_ = 0.0;
    double a2_ = 0.0;
    double b1_ = 0.0;
    double b2_ = 0.0;
    double cachedSr_ = 0.0;
    double cachedFc_ = 0.0;
    double cachedQ_ = 0.0;
  };

  // Bilinear-transformed 3rd-order resonant BPF (Werner, Abel & Smith, ICMC 2014)
  class BilinearBpf3 {
  public:
    BilinearBpf3(double zRe0, double pRe0, double pIm0, double pRe1, double kS) noexcept
        : zRe0_(zRe0), pRe0_(pRe0), pIm0_(pIm0), pRe1_(pRe1), kS_(kS) {}

    double process(double x, double sampleRate) noexcept;

  private:
    void configure(double fs) noexcept;

    double fosX1_ = 0.0;
    double fosY1_ = 0.0;
    double s1_ = 0.0;
    double s2_ = 0.0;
    double fosPole_ = 0.0;
    double a0_ = 0.0;
    double a1_ = 0.0;
    double a2_ = 0.0;
    double b1_ = 0.0;
    double b2_ = 0.0;
    double cachedSr_ = 0.0;
    double zRe0_;
    double pRe0_;
    double pIm0_;
    double pRe1_;
    double kS_;
  };

  // Bilinear-transformed 2nd-order Sallen-Key HPF (Werner et al., ICMC 2014)
  class BilinearHpf2 {
  public:
    BilinearHpf2(double pRe, double pIm, double kS) noexcept
        : pRe_(pRe), pIm_(pIm), kS_(kS) {}

    double process(double x, double sampleRate) noexcept;

  private:
    void configure(double fs) noexcept;

    double s1_ = 0.0;
    double s2_ = 0.0;
    double a0_ = 0.0;
    double a1_ = 0.0;
    double a2_ = 0.0;
    double b1_ = 0.0;
    double b2_ = 0.0;
    double cachedSr_ = 0.0;
    double pRe_;
    double pIm_;
    double kS_;
  };

  // Bilinear-transformed 3rd-order Sallen-Key HPF (Werner et al., ICMC 2014)
  class BilinearHpf3 {
  public:
    BilinearHpf3(double pRe0, double pIm0, double pRe1, double kS) noexcept
        : pRe0_(pRe0), pIm0_(pIm0), pRe1_(pRe1), kS_(kS) {}

    double process(double x, double sampleRate) noexcept;

  private:
    void configure(double fs) noexcept;

    double fosX1_ = 0.0;
    double fosY1_ = 0.0;
    double s1_ = 0.0;
    double s2_ = 0.0;
    double fosPole_ = 0.0;
    double a0_ = 0.0;
    double a1_ = 0.0;
    double a2_ = 0.0;
    double b1_ = 0.0;
    double b2_ = 0.0;
    double cachedSr_ = 0.0;
    double pRe0_;
    double pIm0_;
    double pRe1_;
    double kS_;
  };

  static int voiceIndex(std::string_view id) noexcept;
  void triggerVoice(int voiceIdx, double velocity) noexcept;

  NoiseGenerator noise_{0x808808u};
  BridgedTResonator bdRes_;
  BridgedTResonator sdRes1_;
  BridgedTResonator sdRes2_;
  BridgedTResonator ltRes_;
  BridgedTResonator mtRes_;
  BridgedTResonator htRes_;
  BridgedTResonator rsRes1_;
  BridgedTResonator rsRes2_;

  BiquadBpf cbFilter_;
  BiquadBpf cpFilter_;
  BiquadBpf cyMidFilter_;

  BilinearBpf3 metalBpf1_{-131302.5210084, -1793.40028694, 21627.29000861, -9182.73645546, -8912.6559714795};
  BilinearBpf3 metalBpf2_{-270562.77056277, -3695.49150037, 44565.32486623, -45454.54545455, -27548.20936639118};
  BilinearHpf2 hatHpf0_{-8130.08130081, 13426.38737959, 1.0};
  BilinearHpf2 hatHpf1_{-27777.77777778, 48112.52243247, 2.0};
  BilinearHpf3 hatHpf2_{-5749.67889223, 64618.05691577, -32681.30805396, 2.7727272727272725};

  EnvironmentState envImpact_{};
  double humPhase_ = 0.0;

  std::array<double, 6> metalPhases_{};
  static constexpr std::array<double, 6> metalFreqs_ = {205.3, 304.4, 369.6, 522.7, 540.0, 800.0};
  std::array<double, 6> metalDts_{};

  double bdPitchEnv_ = 0.0;
  double bdClickEnv_ = 0.0;
  double bdClickLp_ = 0.0;
  double bdSighCap_ = 0.0;
  double sdNoiseEnv_ = 0.0;
  double ltNoiseEnv_ = 0.0;
  double ltNoiseLp_ = 0.0;
  int cpTime_ = -1;
  double cpTailEnv_ = 0.0;
  double cpTailPeak_ = 0.0;
  bool cpTailFired_ = false;

  double cbFastEnv_ = 0.0;
  double cbSlowEnv_ = 0.0;

  double cyHighEnv_ = 0.0;
  double cyHighVca_ = 0.0;
  double cyMidEnv_ = 0.0;
  double cyMidVca_ = 0.0;
  double ohEnv_ = 0.0;
  double ohVca_ = 0.0;
  double chEnv_ = 0.0;
  double chVca_ = 0.0;

  double bdLp_ = 0.0;
  double sdHp1_ = 0.0;
  double sdHp2_ = 0.0;
  int metalTailFrames_ = 0;

  bool seqPlaying_ = false;
  double bpm_ = 122.0;
  double swing_ = 0.0;
  double stepSamples_ = 0.0;
  int currentStep_ = -1;
  int lastAudibleStep_ = -1;
  bool repeatActive_ = false;
  int repeatLen_ = 2;
  int repeatAnchor_ = 0;
  int repeatSubStep_ = 0;
  std::array<std::array<bool, 16>, VOICE_COUNT> pattern_{};
  std::array<bool, 16> accents_{};
  std::array<std::array<std::array<bool, 16>, VOICE_COUNT>, 4> chainPatterns_{};
  std::array<std::array<bool, 16>, 4> chainAccents_{};
  DspPatternChainRunner chain_{};

  Revision revision_ = Revision::Stock1980;
  double masterVol_ = 0.65;
  double accentLevel_ = 0.65;

  double bdLevel_ = 0.92;
  double bdTone_ = 0.45;
  double bdDecay_ = 0.58;

  double sdLevel_ = 0.82;
  double sdTone_ = 0.52;
  double sdSnappy_ = 0.68;

  double ltLevel_ = 0.72;
  double ltTuning_ = 0.45;
  bool ltConga_ = false;

  double mtLevel_ = 0.72;
  double mtTuning_ = 0.5;
  bool mtConga_ = false;

  double htLevel_ = 0.72;
  double htTuning_ = 0.55;
  bool htConga_ = false;

  double rsLevel_ = 0.7;
  bool rsClaves_ = false;

  double cpLevel_ = 0.78;
  double cbLevel_ = 0.68;
  double cyLevel_ = 0.65;
  double cyTone_ = 0.55;
  double cyDecay_ = 0.55;
  double ohLevel_ = 0.68;
  double ohDecay_ = 0.5;
  double chLevel_ = 0.75;

  void silenceVoice(int voiceIdx) noexcept;
  std::array<uint8_t, VOICE_COUNT> chokeGroup_{};
  std::array<double, VOICE_COUNT> chokeMult_{};
  std::array<uint8_t, VOICE_COUNT> chokeFading_{};
};

// ============================================================================
// 2. 909 Rhythm Composer (1983)
// ============================================================================
class D909DrumMachine final : public DrumInstrument {
public:
  enum class Revision : uint8_t { Stock1983 = 0, TechnoClip };

  D909DrumMachine();

  void setEnvironment(const EnvironmentState& env) override;
  void triggerPad(const std::string& padId, double velocity) override;
  void setPatternStep(int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setSequencerState(bool playing, double bpm) override;
  void stopAllVoices() override;
  int getCurrentStep() const override;
  bool getClockPosition(double sampleRate, SequencerClockPosition& out) const override;
  void alignClockPosition(int step, double frac, double sampleRate) override;
  void setStepRepeat(bool active, int lengthSteps) override;
  void clearPatternChainSlot(int slotIdx) override;
  void setPatternChainSlotStep(int slotIdx, int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setPatternChainConfig(bool enabled, int activeSlot, const std::array<bool, 4>& populated, const std::array<int, 4>& repeatCounts) override;
  int getActivePatternSlot() const override { return chain_.activeSlot; }
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  enum VoiceIdx : int {
    BD = 0,
    SD,
    LT,
    MT,
    HT,
    RS,
    CP,
    CH,
    OH,
    CR,
    RD,
    VOICE_COUNT = 11
  };

  static int voiceIndex(std::string_view id) noexcept;
  void triggerVoice(int voiceIdx, double velocity) noexcept;
  static double readPcmZoh(const float* buf, int len, double pos) noexcept;

  NoiseGenerator noise_{0x909909u};
  EnvironmentState envImpact_{};

  std::array<double, 3> tomBases_{};
  std::array<double, 3> tomDecCoeffs_{};
  std::array<double, 3> tomLvls_{};

  double bdPhase_ = 0.0;
  double bdAmpEnv_ = 0.0;
  double bdPitchEnv_ = 0.0;
  double bdClickEnv_ = 0.0;

  double sdPh1_ = 0.0;
  double sdPh2_ = 0.0;
  double sdToneEnv_ = 0.0;
  double sdNoiseEnv_ = 0.0;
  double sdHp_ = 0.0;
  double sdLp_ = 0.0;

  std::array<double, 3> tomPh_{};
  std::array<double, 3> tomPh2_{};
  std::array<double, 3> tomEnv_{};
  std::array<double, 3> tomPitchEnv_{};
  std::array<double, 3> tomClickEnv_{};

  double rsPh1_ = 0.0;
  double rsPh2_ = 0.0;
  double rsPh3_ = 0.0;
  double rsEnv_ = 0.0;

  int cpTime_ = -1;
  double cpTail_ = 0.0;
  double cpBp1_ = 0.0;
  double cpBp2_ = 0.0;

  static constexpr double epromRate_ = 32000.0;
  const float* hatPcm_ = nullptr;
  int hatPcmLen_ = 0;
  const float* crashPcm_ = nullptr;
  int crashPcmLen_ = 0;
  const float* ridePcm_ = nullptr;
  int ridePcmLen_ = 0;

  double chPos_ = -1.0;
  double chEnv_ = 0.0;
  double ohPos_ = -1.0;
  double ohEnv_ = 0.0;
  double crPos_ = -1.0;
  double crEnv_ = 0.0;
  double rdPos_ = -1.0;
  double rdEnv_ = 0.0;

  double hatHp_ = 0.0;
  double hatLp_ = 0.0;
  double cymHp_ = 0.0;
  double cymLp_ = 0.0;

  bool seqPlaying_ = false;
  double bpm_ = 134.0;
  double shuffle_ = 0.08;
  double stepSamples_ = 0.0;
  int currentStep_ = -1;
  int lastAudibleStep_ = -1;
  bool repeatActive_ = false;
  int repeatLen_ = 2;
  int repeatAnchor_ = 0;
  int repeatSubStep_ = 0;
  std::array<std::array<bool, 16>, VOICE_COUNT> pattern_{};
  std::array<bool, 16> accents_{};
  std::array<std::array<std::array<bool, 16>, VOICE_COUNT>, 4> chainPatterns_{};
  std::array<std::array<bool, 16>, 4> chainAccents_{};
  DspPatternChainRunner chain_{};

  Revision revision_ = Revision::Stock1983;
  double masterVol_ = 0.65;
  double accentLevel_ = 0.65;

  double bdLevel_ = 0.92;
  double bdTune_ = 0.45;
  double bdAttack_ = 0.55;
  double bdDecay_ = 0.52;

  double sdLevel_ = 0.82;
  double sdTune_ = 0.48;
  double sdTone_ = 0.55;
  double sdSnappy_ = 0.72;

  double ltLevel_ = 0.72;
  double ltTune_ = 0.4;
  double ltDecay_ = 0.45;

  double mtLevel_ = 0.72;
  double mtTune_ = 0.5;
  double mtDecay_ = 0.45;

  double htLevel_ = 0.72;
  double htTune_ = 0.6;
  double htDecay_ = 0.45;

  double rsLevel_ = 0.72;
  double cpLevel_ = 0.78;

  double chLevel_ = 0.76;
  double chDecay_ = 0.35;
  double ohLevel_ = 0.72;
  double ohDecay_ = 0.55;
  double crLevel_ = 0.65;
  double crTune_ = 0.5;
  double rdLevel_ = 0.65;
  double rdTune_ = 0.5;

  void silenceVoice(int voiceIdx) noexcept;
  std::array<uint8_t, VOICE_COUNT> chokeGroup_{};
  std::array<double, VOICE_COUNT> chokeMult_{};
  std::array<uint8_t, VOICE_COUNT> chokeFading_{};
};

// ============================================================================
// 3. LeanDrum LM-V / LM-V1 (1982)
// ============================================================================
class LeanDrumMachine final : public DrumInstrument {
public:
  enum class Revision : uint8_t { Lmv_35kHz = 0, Lmv1_28kHz };

  LeanDrumMachine();

  void setEnvironment(const EnvironmentState& env) override;
  void triggerPad(const std::string& padId, double velocity) override;
  void setPatternStep(int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setSequencerState(bool playing, double bpm) override;
  void stopAllVoices() override;
  int getCurrentStep() const override;
  bool getClockPosition(double sampleRate, SequencerClockPosition& out) const override;
  void alignClockPosition(int step, double frac, double sampleRate) override;
  void setStepRepeat(bool active, int lengthSteps) override;
  void clearPatternChainSlot(int slotIdx) override;
  void setPatternChainSlotStep(int slotIdx, int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setPatternChainConfig(bool enabled, int activeSlot, const std::array<bool, 4>& populated, const std::array<int, 4>& repeatCounts) override;
  int getActivePatternSlot() const override { return chain_.activeSlot; }
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  enum VoiceIdx : int {
    BD = 0,
    SD,
    SS,
    CH,
    OH,
    LT,
    MT,
    HT,
    CR,
    RD,
    CB,
    CP,
    CAB,
    TAM,
    CGA,
    VOICE_COUNT = 15
  };

  struct VoiceState {
    double pos = 0.0;
    bool active = false;
    double vel = 1.0;
    double lp1 = 0.0;
    double lp2 = 0.0;
    double lp3 = 0.0;
    double lp4 = 0.0;
    double cemEnv = 0.0; // ~30 ms CEM3320 attack CV pulse on Bass/Toms/Conga
  };

  struct PcmView {
    const float* data = nullptr;
    int length = 0;
  };

  static int voiceIndex(std::string_view id) noexcept;
  void triggerVoice(int voiceIdx, double velocity) noexcept;

  std::array<PcmView, VOICE_COUNT> bufs35k_{};
  std::array<PcmView, VOICE_COUNT> bufs28k_{};
  std::array<VoiceState, VOICE_COUNT> voices_{};
  EnvironmentState envImpact_{};

  // U37 LM556 + 1uF Capacitor -> U91 CEM3360 VCA shared by CH & OH
  double hatVcaCap_ = 0.0;
  bool chActiveCap_ = false;
  bool ohActiveCap_ = false;

  bool seqPlaying_ = false;
  double bpm_ = 116.0;
  double shuffle_ = 0.14;
  double stepSamples_ = 0.0;
  int currentStep_ = -1;
  int lastAudibleStep_ = -1;
  bool repeatActive_ = false;
  int repeatLen_ = 2;
  int repeatAnchor_ = 0;
  int repeatSubStep_ = 0;
  std::array<std::array<bool, 16>, VOICE_COUNT> pattern_{};
  std::array<bool, 16> accents_{};
  std::array<std::array<std::array<bool, 16>, VOICE_COUNT>, 4> chainPatterns_{};
  std::array<std::array<bool, 16>, 4> chainAccents_{};
  DspPatternChainRunner chain_{};

  Revision revision_ = Revision::Lmv_35kHz;
  double masterVol_ = 0.65;
  double hiHatDecay_ = 0.45;

  double tuneBass_ = 0.0;
  double tuneSnare_ = 0.0;
  double tuneTom_ = 0.0;
  double tuneConga_ = 0.0;

  std::array<double, VOICE_COUNT> levels_{};
  std::array<double, VOICE_COUNT> pans_{};

  std::array<uint8_t, VOICE_COUNT> voiceHasCem3320_{};
  std::array<uint8_t, VOICE_COUNT> voiceIsHat_{};
  std::array<double, VOICE_COUNT> voicePitchMult_{};
  std::array<double, VOICE_COUNT> voiceLpCoeff_{};
  std::array<double, VOICE_COUNT> voiceGain_{};
  std::array<double, VOICE_COUNT> voicePanL_{};
  std::array<double, VOICE_COUNT> voicePanR_{};

  std::array<uint8_t, VOICE_COUNT> chokeGroup_{};
  std::array<double, VOICE_COUNT> chokeMult_{};
  std::array<uint8_t, VOICE_COUNT> chokeFading_{};
};

// ============================================================================
// 4. Lemons HEX-V Analog & Hybrid Hexagonal Drum Brain (1981)
//    + 16 Dynamic Pads & EXTENDED Mode (Bit-Exact Bypass when OFF)
// ============================================================================
struct VdsExtendedParams {
  bool enabled = false;

  // 1. Tone & Harmonics
  double waveform = 0.33;     // Drum: Sine->Tri->Saw->Pulse; Metal: EPROM->6Osc->ModalBronze->China
  double subOct = 0.0;        // -1 oct sub oscillator level (0..1)
  double fmDepth = 0.0;       // Exponential FM depth (0..1)
  double fmRatio = 0.25;      // Mapped 0.50 .. 8.00
  double fmDecay = 0.30;      // 5 ms .. 800 ms
  double harmSpread = 0.0;    // Bessel drum modes / bronze partial detune spread (0..1)
  double sweepTime = 0.25;    // 5 ms .. 600 ms
  uint8_t sweepCurve = 0;     // 0=exp, 1=lin, 2=snap

  // 2. Noise, Snare Wire & Wash
  uint8_t noiseType = 0;      // 0=white, 1=pink, 2=banded, 3=grain, 4=metal
  double noiseDecay = 0.40;   // 15 ms .. 3.5 s
  double noiseHpf = 0.25;     // 80 Hz .. 10 kHz
  double noiseLpf = 1.0;      // 800 Hz .. 18 kHz
  double snareWire = 0.0;     // Delayed bottom-head + wire comb resonator (0..1)
  double shimmer = 0.0;       // Slow bronze/wash shimmer modulation (0..1)

  // 3. Transient & Exciter
  uint8_t transMode = 0;      // 0=click, 1=stick, 2=beater, 3=rim, 4=bell, 5=clap
  double transTone = 0.50;    // 300 Hz .. 10 kHz
  double transDecay = 0.25;   // 1 ms .. 80 ms
  double clapSpread = 0.35;   // 4 ms .. 45 ms multi-clap / flam spacing

  // 4. Filter & EQ
  uint8_t filterMode = 0;     // 0=lpf (SSM2044), 1=bpf, 2=hpf, 3=notch
  double resonance = 0.15;    // 0 .. 0.95
  double filterEnv = 0.35;    // -1 .. +1 (negative = crash bloom!)
  double filterDecay = 0.35;  // 15 ms .. 2.0 s
  double lowShelf = 0.0;      // -1 .. +1 (-12..+12 dB)
  double highShelf = 0.0;     // -1 .. +1 (-12..+12 dB)

  // 5. Drive, Dynamics & Stereo
  double drive = 0.0;         // 0..1 saturator gain
  double driveBias = 0.0;     // -1..+1 asymmetry directly before drive
  double punch = 0.0;         // -1..+1 transient shaper
  double bitClock = 0.0;      // 0..1 12-bit Sampler / VDS-7 bit & clock crunch
  double stereoWidth = 0.0;   // 0..1 mono -> wide stereo decorrelation

  // 6. Articulation & Kit Feel
  uint8_t chokeGroup = 0;     // 0=off, 1..4 = G1..G4
  double ampAttack = 0.0;     // 0..150 ms (crash swell/bloom)
  uint8_t decayCurve = 0;     // 0=exp, 1=punch, 2=gated
  uint8_t flamRoll = 0;       // 0=off, 1=flam, 2=drag, 3=roll2, 4=roll3, 5=roll4
  double velTimbre = 0.35;    // 0..1 velocity -> brightness / FM / decay
  double humanize = 0.0;      // 0..1 per-hit micro pitch/filter/phase variation
  // Two velocity routes: 0 off, 1 pitch, 2 decay, 3 filter, 4 FM, 5 noise, 6 drive.
  int velDest[2] = {0, 0};
  double velAmt[2] = {0.0, 0.0}; // -1..+1
  // How far a hit moves one destination; a velocity of 0.7 is the neutral point.
  double velMod(int dest, double velocity) const noexcept {
    double sum = 0.0;
    for (int i = 0; i < 2; ++i)
      if (velDest[i] == dest) sum += (velocity - 0.7) * velAmt[i] * 2.0;
    return sum;
  }
};

struct VdsChannelParams {
  bool active = true;         // Slots 0..6 active by default; 7..15 dynamic
  bool isMetal = false;       // Drum card vs Cymbal/Hi-Hat card
  int midiNote = 36;          // 1-to-1 MIDI note (0..127)
  double pitch = 0.5;
  double bend = 0.0;
  double decay = 0.5;
  double tone = 0.5;
  double balance = 0.2;
  double click = 0.5;
  double level = 0.85;
  double pan = 0.0;
  VdsExtendedParams ext{};
};

class VdsVDrumMachine final : public DrumInstrument {
public:
  enum class Revision : uint8_t { Sds5_1981 = 0, Sds7Mod };
  static constexpr int MAX_VOICES = 16;

  VdsVDrumMachine();

  void setEnvironment(const EnvironmentState& env) override;
  void triggerPad(const std::string& padId, double velocity) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  void setPatternStep(int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setSequencerState(bool playing, double bpm) override;
  void stopAllVoices() override;
  int getCurrentStep() const override;
  bool getClockPosition(double sampleRate, SequencerClockPosition& out) const override;
  void alignClockPosition(int step, double frac, double sampleRate) override;
  void setStepRepeat(bool active, int lengthSteps) override;
  void clearPatternChainSlot(int slotIdx) override;
  void setPatternChainSlotStep(int slotIdx, int step, const std::string& voiceId, bool active, int accentTriState = -1) override;
  void setPatternChainConfig(bool enabled, int activeSlot, const std::array<bool, 4>& populated, const std::array<int, 4>& repeatCounts) override;
  int getActivePatternSlot() const override { return chain_.activeSlot; }
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

  // 1-to-1 MIDI lookup (returns empty view if no active pad matches midi)
  std::string_view padIdForMidi(int midi) const noexcept;
  static int defaultMidiNoteForIndex(int idx) noexcept;

private:
  enum VoiceIdx : int {
    BD = 0,
    SD,
    LT,
    MT,
    HT,
    HH,
    CY,
    VOICE_COUNT = MAX_VOICES
  };

  class Ssm2044VoiceFilter {
  public:
    double process(double input, double cutoffHz, double resonance, double sampleRate) noexcept;

  private:
    double s1_ = 0.0;
    double s2_ = 0.0;
    double s3_ = 0.0;
    double s4_ = 0.0;
    double cSr_ = -1.0;
    double cFc_ = -1.0;
    double cG_ = 0.0;
    double cOneMinusG_ = 1.0;
    double cG2_ = 0.0;
    double cG3_ = 0.0;
    double cG4_ = 0.0;
  };

  struct TptSvf {
    double ic1 = 0.0;
    double ic2 = 0.0;
    void process(double in, double cutoffHz, double res, double sr,
                 double& lp, double& bp, double& hp, double& notch) noexcept;
  };

  static constexpr int WIRE_BUF_SIZE = 128;
  static constexpr int BRONZE_PARTIALS = 24;

  struct ChannelState {
    double phase = 0.0;
    double subPhase = 0.0;
    double fmPhase = 0.0;
    double mode2Phase = 0.0;
    double mode3Phase = 0.0;
    double bendEnv = 0.0;
    double fmEnv = 0.0;
    double ampEnv = 0.0;
    double noiseEnv = 0.0;
    double fltEnv = 0.0;
    double clickEnv = 0.0;
    double bellEnv = 0.0;
    double attackEnv = 1.0;
    double trigRamp = 1.0;
    double velNorm = 0.8;
    double chokeMult = 1.0;
    bool choking = false;

    // Humanize per-hit offsets (neutral 1.0 / 0.0 when humanize==0)
    double hitPitchMult = 1.0;
    double hitCutMult = 1.0;
    double hitDecMult = 1.0;

    // Stock filter/noise states
    double vcoLpfState = 0.0;
    double noiseHpfState = 0.0;
    double noiseHpf2State = 0.0;
    double clickHpfState = 0.0;
    double clickHpPrev = 0.0;
    double epromPhase = 0.0;
    int epromIdx = 0;
    int epromDir = 1;
    double epromHold = 0.0;
    double bellPhase1 = 0.0;
    double bellPhase2 = 0.0;
    double bellPhase3 = 0.0;
    Ssm2044VoiceFilter filter;

    // Extended DSP states (only executed when ext.enabled == true)
    TptSvf svf;
    double pink0 = 0.0, pink1 = 0.0, pink2 = 0.0;
    double grainHold = 0.0;
    int grainCnt = 0;
    double extNoiseHp = 0.0;
    double extNoiseLp = 0.0;
    double extMetalHp1 = 0.0;
    double extMetalHp2 = 0.0;
    double extMetalBp1 = 0.0;
    double extMetalBp2 = 0.0;
    double nPrevMetal = 0.0;
    double transBp1 = 0.0;
    double transBp2 = 0.0;
    double clapFormant1 = 0.0;
    double clapFormant2 = 0.0;
    double transAgeSec = 10.0;
    double gateHoldSec = 0.0;
    double shimmerPhase = 0.0;
    double lowShelfState = 0.0;
    double highShelfState = 0.0;
    double dcBlockX1 = 0.0;
    double dcBlockY1 = 0.0;
    double punchFast = 0.0;
    double punchSlow = 0.0;
    double bitHold = 0.0;
    double bitPhase = 0.0;
    double apL1 = 0.0, apL2 = 0.0;
    double apR1 = 0.0, apR2 = 0.0;
    std::array<double, 6> metal6Phase{};
    std::array<double, 6> metalHiPhase{};
    std::array<double, 4> cymApX{};
    std::array<double, 4> cymApY{};
    double cymWashLp = 0.0;
    double cymWashHp = 0.0;
    double cymAirHp = 0.0;
    double cymFlangeBp1 = 0.0;
    double cymFlangeBp2 = 0.0;
    double cymBloomEnv = 0.0;
    std::array<double, BRONZE_PARTIALS> bronzePhase{};
    std::array<double, BRONZE_PARTIALS> bronzeEnv{};
    std::array<double, BRONZE_PARTIALS> bronzePrev{};
    std::array<float, WIRE_BUF_SIZE> wireBuf{};
    int wireWrite = 0;

    // RT-safe Flam / Roll sub-trigger queue
    int rollRemaining = 0;
    int rollCountdown = 0;
    int rollSpacingSamples = 0;
    double rollVel = 0.8;
  };

  static int voiceIndex(std::string_view id) noexcept;
  void triggerVoice(int voiceIdx, double velocity, bool isSubHit = false) noexcept;

  static constexpr int EPROM_LEN = 4096;
  const float* epromTable_ = nullptr;

  std::array<ChannelState, MAX_VOICES> channels_{};
  std::array<VdsChannelParams, MAX_VOICES> chParams_{};
  NoiseGenerator noise_{0x19815d5u};
  EnvironmentState envImpact_{};

  Revision revision_ = Revision::Sds5_1981;
  double bpm_ = 122.0;
  double shuffle_ = 0.06;
  double masterVol_ = 0.975;
  double psuSag_ = 0.0;
  double psuRailEnv_ = 0.0;

  std::array<std::array<bool, 16>, MAX_VOICES> pattern_{};
  std::array<bool, 16> accents_{};
  std::array<std::array<std::array<bool, 16>, MAX_VOICES>, 4> chainPatterns_{};
  std::array<std::array<bool, 16>, 4> chainAccents_{};
  DspPatternChainRunner chain_{};
  bool seqPlaying_ = false;
  bool hasTriggeredStep_ = false;
  int currentStep_ = 0;
  int lastAudibleStep_ = 0;
  bool repeatActive_ = false;
  int repeatLen_ = 2;
  int repeatAnchor_ = 0;
  int repeatSubStep_ = 0;
  double stepSampleCounter_ = 0.0;
  double lastSampleRate_ = 48000.0;

  std::array<double, MAX_VOICES> vBaseFreqOrClk_{};
  std::array<double, MAX_VOICES> vAmpCoeff_{};
  std::array<double, MAX_VOICES> vFltCoeff_{};
  std::array<double, MAX_VOICES> vPanL_{};
  std::array<double, MAX_VOICES> vPanR_{};
  std::array<double, MAX_VOICES> vBellStep1_{};
  std::array<double, MAX_VOICES> vBellStep2_{};
};

} // namespace VibeVolt::Dsp
