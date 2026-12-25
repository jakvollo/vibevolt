#pragma once

#include "DspCommon.h"

namespace VibeVolt::Dsp {

/**
 * MOO-D (1970).
 * 3x VCO + CP3 Mixer (clean up to 70%, genuine transistor warmth when pushed hotter) +
 * 24 dB/oct Ladder VCF + Dual Contours. Supports Rev 1 (Discrete 3046) & Rev 2 (Heated uA726)
 * plus realistic Ambient Temperature & Humidity thermal drift.
 */
class ModelVSynth final : public SynthInstrument {
public:
  ModelVSynth() = default;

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
  AnalogVco vco1_{11};
  AnalogVco vco2_{23};
  AnalogVco vco3_{37};
  NoiseGenerator noise_{0x1970du};
  Ladder24Filter filter_{};
  AnalogEnvelope filterEnv_{};
  AnalogEnvelope loudEnv_{};

  EnvironmentState envImpact_{};
  double humPhase_ = 0.0;

  std::array<int, 128> noteStack_{};
  int noteStackCount_ = 0;
  int currentMidi_ = 48;
  double glidedMidi_ = 48.0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  bool isRev1_ = true; // rev1_discrete vs rev2_ua726
  double tune_ = 0.0;  // -2.5..+2.5 semitones
  double glide_ = 0.05;
  bool glideOn_ = true;
  double modMix_ = 0.0;
  bool oscModOn_ = false;
  bool filterModOn_ = false;
  bool osc3Control_ = true;

  double osc1RangeMult_ = 1.0; // '8'
  double osc1Wave_ = 2.0;
  bool osc1On_ = true;
  double osc1Vol_ = 0.72;

  double osc2RangeMult_ = 1.0; // '8'
  double osc2Detune_ = -0.12;  // Exact semitones (-7..+7)
  double osc2Wave_ = 2.0;
  bool osc2On_ = true;
  double osc2Vol_ = 0.68;

  double osc3RangeMult_ = 0.5; // '16'
  double osc3Detune_ = 0.08;   // Exact semitones (-7..+7)
  double osc3Wave_ = 2.0;
  bool osc3On_ = true;
  double osc3Vol_ = 0.58;

  bool noiseIsWhite_ = true; // 'white' vs 'pink'
  bool noiseOn_ = false;
  double noiseVol_ = 0.25;

  double cutoff_ = 0.55;
  double emphasis_ = 0.35;
  double contourAmt_ = 0.65;
  bool kbdCtrl1_ = true;
  bool kbdCtrl2_ = true;

  double fltAttack_ = 0.005;
  double fltDecay_ = 0.35;
  double fltSustain_ = 0.25;

  double ampAttack_ = 0.004;
  double ampDecay_ = 0.38;
  double ampSustain_ = 0.75;
  bool decaySwitch_ = true;

  double masterVol_ = 0.65;
  double noteVel_ = 1.0;
  bool a440On_ = false;
  double a440Phase_ = 0.0;
  double a440Gain_ = 0.0;
};

/**
 * SH-LOL (1982).
 * CEM3340 VCO + Flip-Flop Phase-Locked Sub-oscillator (-1 / -2 oct / 25% pulse) +
 * IR3109 24dB LPF + Arpeggiator/Step Sequencer.
 */
class ShLolSynth final : public SynthInstrument {
public:
  ShLolSynth() = default;

  std::array<int, 16> seqNotes = {
      36, 48, 36, 43, 48, 39, 43, 48,
      36, 48, 46, 43, 39, 43, 41, 39};

  void setEnvironment(const EnvironmentState& env) override;
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setParam(const std::string& key, const ParamVal& value) override;
  int getCurrentStep() const;
  void setPatternChainSlotNotes(int slotIdx, const std::array<int, 16>& notes);
  void setPatternChainConfig(bool enabled, int activeSlot, const std::array<bool, 4>& populated, const std::array<int, 4>& repeatCounts);
  int getActivePatternSlot() const { return chain_.activeSlot; }
  bool getClockPosition(double sampleRate, SequencerClockPosition& out) const override;
  void alignClockPosition(int step, double frac, double sampleRate) override;
  void setStepRepeat(bool active, int lengthSteps) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  enum class ArpMode : uint8_t { Off = 0, Up, Down, UpDown };
  enum class PwmSource : uint8_t { Man = 0, Lfo, Env };
  enum class SubMode : uint8_t { OneOct = 0, TwoOctSq, TwoOctPulse };
  enum class VcaMode : uint8_t { Env = 0, Gate };

  AnalogVco vco_{101};
  int subCycle_ = 0;
  LfoOscillator lfo_{};
  NoiseGenerator noise_{0x101101u};
  Ir3109Filter filter_{};
  AnalogEnvelope env_{};
  EnvironmentState envImpact_{};

  std::array<int, 128> noteStack_{};
  int noteStackCount_ = 0;
  std::array<int, 128> arpSorted_{};
  int currentMidi_ = 48;
  double glidedMidi_ = 48.0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  bool seqPlaying_ = false;
  ArpMode arpMode_ = ArpMode::Off;
  double bpm_ = 124.0;
  double stepSamples_ = 0.0;
  int stepIdx_ = 0;
  int lastAudibleStep_ = 0;
  bool repeatActive_ = false;
  int repeatLen_ = 2;
  int repeatAnchor_ = 0;
  int repeatSubStep_ = 0;
  bool seqGate_ = false;
  double gateEnv_ = 0.0;

  bool isNova_ = false;   // stock_gray vs nova_mod
  double rangeMult_ = 1.0; // '8'
  double tune_ = 0.0;
  double portamento_ = 0.04;
  double lfoRate_ = 0.35;
  bool lfoSync_ = false;
  LfoShape lfoShape_ = LfoShape::Tri;
  double vcoMod_ = 0.0;
  double pwmAmt_ = 0.25;
  PwmSource pwmSource_ = PwmSource::Lfo;

  double sawLevel_ = 0.8;
  double pulseLevel_ = 0.6;
  double subLevel_ = 0.55;
  SubMode subMode_ = SubMode::OneOct;
  double noiseLevel_ = 0.0;

  double cutoff_ = 0.45;
  double resonance_ = 0.4;
  double envAmt_ = 0.65;
  double modAmt_ = 0.0;
  double kbdTrack_ = 0.6;

  VcaMode vcaMode_ = VcaMode::Env;
  double attack_ = 0.003;
  double decay_ = 0.32;
  double sustain_ = 0.45;
  double release_ = 0.2;
  double masterVol_ = 0.65;
  double noteVel_ = 1.0;
  bool hasTriggeredStep_ = false;
  std::array<std::array<int, 16>, 4> chainNotes_{};
  DspPatternChainRunner chain_{};
};

/**
 * MS-XX (1978).
 * Dual VCO + Ring Mod + Semi-Modular Patchbay + Rev 1 (V35) / Rev 2 (LM13600 OTA)
 * Dual Sallen-Key HPF/LPF with complete modulation routing.
 */
class Mvs20Synth final : public SynthInstrument {
public:
  Mvs20Synth() = default;

  void setEnvironment(const EnvironmentState& env) override;
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setPitchBend(double norm) override;
  void setModWheel(double norm) override;
  void setPatchCables(const std::vector<Mvs20PatchCable>& cables);
  void setParam(const std::string& key, const ParamVal& value) override;
  bool hasActiveAudio() const override;
  void process(float* outL, float* outR, int numSamples, double sampleRate) override;

private:
  enum class PatchFrom : uint8_t {
    None = 0,
    MgTri,
    MgSq,
    Eg1,
    Eg2,
    KbdCv,
    Noise,
    Wheel,
    Button
  };

  enum class PatchTo : uint8_t {
    None = 0,
    Total,
    VcoFreq,
    Vco2Freq,
    HpfCut,
    LpfCut,
    VcaGain
  };

  struct CompiledCable {
    PatchFrom from = PatchFrom::None;
    PatchTo to = PatchTo::None;
  };

  AnalogVco vco1_{201};
  AnalogVco vco2_{202};
  NoiseGenerator noise_{0x20201u};
  Mvs20Filter filter_{};
  AnalogEnvelope eg1_{};
  AnalogEnvelope eg2_{};
  EnvironmentState envImpact_{};

  std::array<int, 128> noteStack_{};
  int noteStackCount_ = 0;
  int currentMidi_ = 48;
  double glidedMidi_ = 48.0;
  double mgPhase_ = 0.0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;
  bool momentaryPressed_ = false;

  bool isRev1V35_ = true; // rev1_v35 vs rev2_ota

  double vco1Wave_ = 1.0;
  double vco1Pw_ = 0.35;
  double vco1ScaleMult_ = 1.0; // '8'

  double vco2Wave_ = 0.0;
  double vco2Pitch_ = 0.08;    // -12..+12 semitones
  double vco2ScaleMult_ = 2.0; // '4'

  double masterTune_ = 0.0;
  double portamento_ = 0.05;
  double vco1Level_ = 0.78;
  double vco2Level_ = 0.72;

  double hpfCutoff_ = 0.08;
  double hpfPeak_ = 0.2;
  double hpfMgAmt_ = 0.0;
  double hpfEg2Amt_ = 0.0;

  double lpfCutoff_ = 0.68;
  double lpfPeak_ = 0.45;
  double mgFilterAmt_ = 0.0;
  double eg2FilterAmt_ = 0.55;

  double mgRate_ = 0.35;
  bool mgSync_ = false;
  double syncBpm_ = 120.0;
  double mgShape_ = 0.5;
  double mgPitchAmt_ = 0.0;
  double eg1PitchAmt_ = 0.0;
  double modAmt_ = 1.0;

  double eg1Delay_ = 0.0;
  double eg1Attack_ = 0.02;
  double eg1Release_ = 0.35;

  double eg2Hold_ = 0.0;
  double eg2Attack_ = 0.005;
  double eg2Decay_ = 0.35;
  double eg2Sustain_ = 0.7;
  double eg2Release_ = 0.28;

  double masterVol_ = 0.65;
  double noteVel_ = 1.0;
  std::array<CompiledCable, 12> patchCables_{};
  int cableCount_ = 0;
};

/**
 * VU106 / VU60 (1984).
 * Crystal-locked DCO + IR3109 2x O/S VCF + MN3009 BBD Chorus.
 */
class Vuno106Synth final : public SynthInstrument {
public:
  Vuno106Synth() = default;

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
  enum class PwmMode : uint8_t { Lfo = 0, Man, Env };
  enum class VcaMode : uint8_t { Env = 0, Gate };
  enum class UnisonMode : uint8_t { Mono = 0, Poly };

  enum class ExtSubShape : uint8_t { Square = 0, Tri, Saw, Sub2Oct };

  struct VunoVoice {
    bool active = false;
    int midi = 60;
    double glidedMidi = 60.0;
    double velocity = 1.0;
    uint64_t age = 0;
    VunoDco dco{};
    Ir3109Filter filter{};
    AnalogEnvelope env{};
    AnalogEnvelope extFltEnv{};
    double extSubPhase = 0.0;
    double hpfState = 0.0;
    double hp180State = 0.0;
    double lp105State = 0.0;
    double gateLevel = 0.0;
  };

  void allocVoice(int poolLimit, int midi, bool forceNew, double velocity);

  std::array<VunoVoice, 12> voices_{};
  LfoOscillator lfo_{};
  NoiseGenerator noise_{0x106106u};
  Mn3009BbdChorus chorus_{2048};
  EnvironmentState envImpact_{};
  uint64_t ageCounter_ = 0;
  int lastTriggeredMidi_ = 60;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  bool is106_ = true;     // vuno106 vs vuno60
  double rangeMult_ = 1.0; // '8'
  double lfoRate_ = 0.32;
  bool lfoSync_ = false;
  double syncBpm_ = 120.0;
  double lfoDelay_ = 0.12;
  double lfoPitchAmt_ = 0.0;
  double pwmAmt_ = 0.35;
  PwmMode pwmMode_ = PwmMode::Lfo;
  bool pulseOn_ = true;
  bool sawOn_ = true;
  double subLevel_ = 0.45;
  double noiseLevel_ = 0.05;

  int hpfMode_ = 1;
  double cutoff_ = 0.56;
  double resonance_ = 0.25;
  double envPolarity_ = 1.0; // 1 or -1
  double envAmt_ = 0.52;
  double lfoFilterAmt_ = 0.0;
  double kbdTrack_ = 0.65;

  VcaMode vcaMode_ = VcaMode::Env;
  double vcaLevel_ = 0.65;
  double attack_ = 0.01;
  double decay_ = 0.42;
  double sustain_ = 0.58;
  double release_ = 0.36;

  int chorusMode_ = 1;
  bool bbdNoise_ = true;
  bool unison_ = false;
  UnisonMode unisonMode_ = UnisonMode::Poly;
  double unisonDetune_ = 0.35;

  // VU106 EXTENDED (Portion 1) — 100% bit-exact bypass when extEnabled_ == false
  bool extEnabled_ = false;
  bool extFltEnvOn_ = false;
  double extFltAttack_ = 0.01;
  double extFltDecay_ = 0.35;
  double extFltSustain_ = 0.25;
  double extFltRelease_ = 0.30;
  ExtSubShape extSubShape_ = ExtSubShape::Square;
  double extVoiceSpread_ = 0.0;
  double extGlideMs_ = 0.0;
  double extVcfDrive_ = 0.0;
  double extBassComp_ = 0.0;
  double extChorusMix_ = 0.50;
  double extChorusWidth_ = 1.0;
  double busHpfStateR_ = 0.0;
  double busLpBassStateR_ = 0.0;

  double lfoDelayGain_ = 0.0;
  int chorusTailFrames_ = 0;
  MonoNoteStack monoStack_{};

  // D8: Hardware-accurate global post-VCA 4-position HPF state + automation smoothers
  double busHpfState_ = 0.0;
  double busLpBassState_ = 0.0;
  double smCutoff_ = 0.56;
  double smResonance_ = 0.25;
  double smVcaLevel_ = 0.85;
  double smSubLevel_ = 0.45;
  double smNoiseLevel_ = 0.05;
  double smPwmAmt_ = 0.35;
  bool smoothInit_ = false;
};

/**
 * V-Xa / SVF (1980).
 * 8-voice polyphonic analog with selectable hardware filter revisions
 * (V-Xa 24dB, V-Xa 12dB, SVF Discrete 12dB SVF).
 */
class OvXaSynth final : public SynthInstrument {
public:
  OvXaSynth();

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
  enum class UnisonMode : uint8_t { Mono = 0, Poly };

  struct ObVoice {
    bool active = false;
    int midi = 60;
    double velocity = 1.0;
    uint64_t age = 0;
    AnalogVco vco1{800};
    AnalogVco vco2{900};
    OvFilter filter{};
    AnalogEnvelope fltEnv{};
    AnalogEnvelope ampEnv{};
    double pan = 0.0;
    double pitchOffset = 0.0;
    double cutoffOffset = 0.0;
    double prevOut2 = 0.0;
  };

  void allocVoice(int poolLimit, int midi, bool forceNew, double velocity);

  std::array<ObVoice, 16> voices_{};
  LfoOscillator lfo_{};
  NoiseGenerator noise_{0x0b8au};
  EnvironmentState envImpact_{};
  uint64_t ageCounter_ = 0;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  OvFilterMode revision_ = OvFilterMode::Vxa12;
  double svfMorph_ = 0.0;
  bool svfBandpass_ = false;

  double osc1Pitch_ = 0.0;
  bool osc1Saw_ = true;
  bool osc1Pulse_ = false;
  double osc2Pitch_ = 0.0;
  double osc2Detune_ = 0.12;
  bool osc2Saw_ = true;
  bool osc2Pulse_ = false;
  double pw_ = 0.5;
  bool osc2Sync_ = false;
  double xmod_ = 0.0;
  double fEnvOsc2_ = 0.0;
  bool vco2Half_ = false;
  double noiseLevel_ = 0.0;

  double cutoff_ = 0.56;
  double resonance_ = 0.28;
  double fltEnvAmt_ = 0.58;
  bool kbdTrack_ = true;

  double lfoRate_ = 0.35;
  bool lfoSync_ = false;
  double syncBpm_ = 120.0;
  LfoShape lfoShape_ = LfoShape::Sine;
  double lfoOscAmt_ = 0.0;
  double lfoFltAmt_ = 0.0;
  double lfoPwmAmt_ = 0.0;

  double fltAttack_ = 0.012;
  double fltDecay_ = 0.55;
  double fltSustain_ = 0.42;
  double fltRelease_ = 0.45;

  double ampAttack_ = 0.015;
  double ampDecay_ = 0.48;
  double ampSustain_ = 0.78;
  double ampRelease_ = 0.48;

  double panSpread_ = 0.72;
  bool unison_ = false;
  UnisonMode unisonMode_ = UnisonMode::Mono;
  double unisonDetune_ = 0.42;
  double masterVol_ = 0.65;

  std::array<double, 16> panL_{};
  std::array<double, 16> panR_{};
  MonoNoteStack monoStack_{};
};

} // namespace VibeVolt::Dsp
