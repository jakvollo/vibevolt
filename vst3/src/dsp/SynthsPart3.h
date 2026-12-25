#pragma once

#include "DspCommon.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace VibeVolt::Dsp {

// ============================================================================
// 1. Strina (1974) — Classic Divide-Down String Machine & Vocal Choir Ensemble
// ============================================================================
// - True 12-note Top-Octave-Generator (TOG) + octave divider bank (48-note full polyphony, zero stealing)
// - 6 iconic registration stops: Bass (Contra 16', Cello 8') & Strings (Viola 8', Violin 4', Trumpet 8', Horn 16')
// - Parallel 3-formant analog vocal Choir bank (Male 8' + Female 4', continuous vowel morph Aah/Ooh/Eeh)
// - Paraphonic (1974 single-gate) vs Polyphonic (per-key AR) envelope modes
// - Authentic 3-Phase 120-degree Dual-LFO Triple-BBD Stereo Ensemble Chorus + 6-Stage Analog Phaser
// ============================================================================
class StrinaVSynth final : public SynthInstrument {
public:
  StrinaVSynth();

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
  static constexpr int NUM_KEYS = 61; // MIDI 36 (C2) .. 96 (C7)
  static constexpr int BASE_MIDI = 36;
  static constexpr int BBD_LEN = 2048;

  struct KeyState {
    bool held = false;
    double env = 0.0;
    double gate = 0.0;
    double latch = 0.0; // attack level of the shared VCA, frozen for this key once it is released
    double floor = 0.0; // level carried over when a still-ringing key is struck again
    double velocity = 0.85;
    double glidePitch = 60.0;
    double glidePhase = 0.0;
  };

  struct FormantBiquad {
    double s1 = 0.0;
    double s2 = 0.0;
    void reset() noexcept { s1 = s2 = 0.0; }
    double processBandpass(double x, double freqHz, double q, double sr) noexcept;
    double processLowpass(double x, double freqHz, double q, double sr) noexcept;
    double processHighpass(double x, double freqHz, double q, double sr) noexcept;
  };

  struct AllpassStage {
    double z = 0.0;
    void reset() noexcept { z = 0.0; }
    double process(double x, double a) noexcept {
      const double y = -a * x + z;
      z = x + a * y;
      return y;
    }
  };

  // 12 phase-locked Top-Octave-Generator phases (C7..B7) -> divided down cleanly across 7 octaves (wrap @ 128.0)
  std::array<double, 12> togPhase_{};
  std::array<double, 12> togDriftPhase_{};
  std::array<KeyState, NUM_KEYS> keys_{};
  int heldCount_ = 0;
  int lastMonoBassMidi_ = 48; // Remembers lowest bass key during release tail in 1974 SPLIT mode
  int lastGlideMidi_ = -1;    // Last played MIDI note for optional Strina portamento/glide
  double paraEnv_ = 0.0;
  double bassEnv_ = 0.0;

  // Vibrato LFO (with true 0Hz stop!)
  LfoOscillator vibLfo_{};
  double vibDelayEnv_ = 0.0;

  // Triple-BBD 3-phase 120-degree Ensemble Chorus (100% wet in Classic/Stereo, 6.2kHz reconstruction)
  std::array<std::vector<float>, 3> bbdLines_;
  int bbdWrite_ = 0;
  double ensSlowPhase_ = 0.0;
  double ensFastPhase_ = 0.0;
  std::array<double, 3> bbdLp1_{};
  std::array<double, 3> bbdLp2_{};

  // Vintage 6-Stage Analog Phaser (L/R stereo)
  std::array<AllpassStage, 6> phaserL_{};
  std::array<AllpassStage, 6> phaserR_{};
  double phaserFbL_ = 0.0;
  double phaserFbR_ = 0.0;
  double phaserPhase_ = 0.0;

  // Dedicated 1974 per-stop formant filter banks (Violin, Viola, Trumpet, Horn, Cello, Contra Bass)
  FormantBiquad violinHp_{}, violinF1_{}, violinF2_{}, violinF3_{};
  FormantBiquad violaHp_{}, violaF1_{}, violaF2_{}, violaLp_{};
  FormantBiquad trumpetHp_{}, trumpetF1_{}, trumpetF2_{};
  FormantBiquad hornLp_{}, hornF1_{};
  FormantBiquad celloF1_{}, celloF2_{}, celloLp_{};
  FormantBiquad contraF1_{}, contraF2_{}, contraLp_{};
  double upperBrilLp_ = 0.0;

  // Vocal formant resonators (VP-33V Choir bank)
  std::array<FormantBiquad, 3> choirFormants_{};
  double choirLp_ = 0.0;

  EnvironmentState envImpact_{};
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;
  int tailFrames_ = 0;

  // Revision: false = strina_1974, true = vp33v_1979
  bool isVp33v_ = false;

  // 6 Registration Stops + Choir + Bass Section
  double contraLevel_ = 0.38;
  double celloLevel_ = 0.55;
  double violaLevel_ = 0.72;
  double violinLevel_ = 0.78;
  double trumpetLevel_ = 0.18;
  double hornLevel_ = 0.25;
  double choirLevel_ = 0.0;
  double choirVowel_ = 0.25; // 0 = Aah, 0.5 = Ooh, 1.0 = Eeh
  double bassLevel_ = 0.65;
  bool bassSplit_ = true;    // true = authentic 1974 lower 20-key mono split (C2..G3), false = full keyboard

  // Articulation & Tone
  bool paraphonic_ = true;
  double crescendo_ = 0.22;  // Attack
  double sustain_ = 0.42;    // Release
  double brilliance_ = 0.64; // Tone LPF
  double glide_ = 0.0;       // Portamento/glide (0 = authentic 1974 TOG bypass; planned to move to EXTENDED)
  double vibRate_ = 0.0;     // 0Hz true stop at 0%
  double vibDepth_ = 0.0;
  double vibDelay_ = 0.25;

  // Ensemble Chorus & Vintage Phaser
  int ensembleMode_ = 1; // 0=OFF, 1=CLASSIC I, 2=STEREO II, 3=CHOIR III
  double ensDepth_ = 0.68;
  double ensRate_ = 0.5;
  double stereoWidth_ = 0.82;
  bool phaserOn_ = false;
  double phaserRate_ = 0.24;
  double phaserDepth_ = 0.62;

  // Master Volume (-9.0 dB default headroom = 0.65)
  double masterVol_ = 0.65;
};

// ============================================================================
// 2. West 259 (1975) — West-Coast Complex Oscillator + Wavefolder + Vactrol LPG
// ============================================================================
// - Principal Oscillator (Pure Sine -> Continuous Wave Morph) + 2x Oversampled 5/7-Stage Analog Diode Wavefolder
// - Modulation Oscillator (LO / AUDIO / TRACK) with Thru-Zero Linear FM, AM/Ring, and Mod -> Wavefolder Timbre
// - Authentic Organic Cadmium-Sulfide (CdS) Vactrol Low-Pass Gate (BOTH / LPF / VCA) with 2-stage woody decay
// - Dual West-Coast Function Generators (FUNC 1 LPG/Amp + FUNC 2 Timbre/FM/Pitch with Cycle/Loop)
// - Fluctuating / Quantized Random Source (true 0Hz stop at 0%)
// ============================================================================
enum class Wc259LpgMode : uint8_t { Both = 0, Lpf, Vca };
enum class Wc259ModMode : uint8_t { Track = 0, Audio, Lo };
enum class Wc259LpgSpeed : uint8_t { Fast = 0, Med, Slow };
enum class Wc259PolyMode : uint8_t { Poly = 0, Mono, Unison };

class West259Synth final : public SynthInstrument {
public:
  West259Synth();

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
  struct FuncGen {
    int stage = 0; // 0=Idle, 1=Rise, 2=Fall
    double val = 0.0;
    void trigger() noexcept { stage = 1; }
    void reset() noexcept { stage = 0; val = 0.0; }
    double process(double sr, double atkSec, double decSec, double curve, bool loop, bool gateHeld) noexcept;
  };

  struct VactrolLpg {
    double fastCell = 0.0;
    double slowCell = 0.0;
    double s1 = 0.0;
    double s2 = 0.0;
    void reset() noexcept { fastCell = slowCell = s1 = s2 = 0.0; }
    double process(double input, double cvTarget, double offset, double res,
                   double decaySec, Wc259LpgSpeed speed, Wc259LpgMode mode, double sr) noexcept;
  };

  struct WcVoice {
    bool active = false;
    int midi = 60;
    double glidedMidi = 60.0;
    double velocity = 0.85;
    uint64_t age = 0;
    double pPhase = 0.0;
    double mPhase = 0.0;
    double strikePulse = 0.0;
    FuncGen func1{};
    FuncGen func2{};
    VactrolLpg lpg{};
    double pan = 0.0;
    double detuneSeed = 0.0;
    double tailEnv = 0.0;
    double amVactrol = 0.0;
  };

  static double analogWavefolder(double x, double drive, double symmetry, bool hot7Stage) noexcept;
  void triggerVoice(WcVoice& v, int midi, double velocity, bool forceNoGlide);

  std::array<WcVoice, 4> voices_{};
  NoiseGenerator prng_{0x259292u};
  MonoNoteStack monoStack_{};
  EnvironmentState envImpact_{};
  uint64_t ageCounter_ = 0;
  int lastMidi_ = 60;
  double pitchBend_ = 0.0;
  double modWheel_ = 0.0;

  // Source of Uncertainty (Random)
  double rndPhase_ = 0.0;
  double rndTarget_ = 0.0;
  double rndSmoothed_ = 0.0;
  double dcX_ = 0.0;
  double dcY_ = 0.0;

  // Revision: false = wc259_1975 (5-stage), true = wc259_hot (7-stage 259e)
  bool isHotMod_ = false;

  // Principal Osc & Wavefolder
  double waveMorph_ = 0.12;    // 0=Sine, 0.33=Tri, 0.66=Saw, 1.0=Square
  double foldTimbre_ = 0.42;   // 0..1 wavefolder drive
  double foldSymmetry_ = 0.5;  // 0..1 (0.5 = symmetric)
  double subLevel_ = 0.2;

  // Modulation Osc (Thru-Zero FM / AM / Fold FM)
  Wc259ModMode modMode_ = Wc259ModMode::Track;
  int modWave_ = 0;            // 0=Sine, 1=Tri, 2=Saw, 3=Sqr
  double modCoarse_ = 0.0;     // -24..+24 st
  double modFine_ = 0.0;       // -1..+1 st
  double fmIndex_ = 0.18;      // Thru-Zero Linear FM depth
  double amAmt_ = 0.0;         // Ring/AM depth
  double modToFold_ = 0.0;     // Mod osc -> Wavefolder Timbre

  // Vactrol 292 Low-Pass Gate
  Wc259LpgMode lpgMode_ = Wc259LpgMode::Both;
  Wc259LpgSpeed lpgSpeed_ = Wc259LpgSpeed::Med;
  double lpgOffset_ = 0.0;
  double lpgRes_ = 0.24;
  double lpgDecay_ = 0.45;
  double strikeAmt_ = 0.65;

  // Dual Function Generators (281)
  double f1Attack_ = 0.005;
  double f1Decay_ = 0.42;
  double f1Curve_ = 0.65;
  bool f1Loop_ = false;
  // BPM mode: the DECAY knob picks a note value and attack + decay (one loop cycle) lasts exactly that.
  bool f1Sync_ = false;
  bool f2Sync_ = false;
  double syncBpm_ = 120.0;
  double f2Attack_ = 0.01;
  double f2Decay_ = 0.32;
  bool f2Loop_ = false;
  double f2ToFold_ = 0.48;
  double f2ToFm_ = 0.15;
  double f2ToPitch_ = 0.0;

  // Random Source (266)
  double rndRate_ = 0.0;       // 0Hz true stop at 0%
  double rndSmooth_ = 0.5;     // 0=stepped, 1=fluctuating smooth
  double rndToFold_ = 0.0;
  double rndToPitch_ = 0.0;

  // Voice & Master (-9.0 dB default headroom = 0.65)
  Wc259PolyMode polyMode_ = Wc259PolyMode::Poly;
  double glide_ = 0.0;
  double masterVol_ = 0.65;
};

} // namespace VibeVolt::Dsp
