#include "SynthsPart3.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Dsp {

namespace {
inline double safePow(double base, double exp) noexcept {
  return std::pow(std::max(0.0, base), exp);
}
} // namespace

// ============================================================================
// 1. Strina (1974) — 1:1 Divide-Down String Machine & Vocal Choir Ensemble
// ============================================================================
double StrinaVSynth::FormantBiquad::processBandpass(double x, double freqHz, double q, double sr) noexcept {
  const double fc = clamp(freqHz, 40.0, sr * 0.42);
  const double g = std::tan(PI * fc / sr);
  const double k = 1.0 / std::max(0.5, q);
  const double a1 = 1.0 / (1.0 + g * (g + k));
  const double a2 = g * a1;
  const double a3 = g * a2;
  const double v3 = x - s2;
  const double v1 = a1 * s1 + a2 * v3;
  const double v2 = s2 + a2 * s1 + a3 * v3;
  s1 = 2.0 * v1 - s1;
  s2 = 2.0 * v2 - s2;
  return v1;
}

double StrinaVSynth::FormantBiquad::processLowpass(double x, double freqHz, double q, double sr) noexcept {
  const double fc = clamp(freqHz, 40.0, sr * 0.42);
  const double g = std::tan(PI * fc / sr);
  const double k = 1.0 / std::max(0.5, q);
  const double a1 = 1.0 / (1.0 + g * (g + k));
  const double a2 = g * a1;
  const double a3 = g * a2;
  const double v3 = x - s2;
  const double v1 = a1 * s1 + a2 * v3;
  const double v2 = s2 + a2 * s1 + a3 * v3;
  s1 = 2.0 * v1 - s1;
  s2 = 2.0 * v2 - s2;
  return v2;
}

double StrinaVSynth::FormantBiquad::processHighpass(double x, double freqHz, double q, double sr) noexcept {
  const double fc = clamp(freqHz, 20.0, sr * 0.42);
  const double g = std::tan(PI * fc / sr);
  const double k = 1.0 / std::max(0.5, q);
  const double a1 = 1.0 / (1.0 + g * (g + k));
  const double a2 = g * a1;
  const double a3 = g * a2;
  const double v3 = x - s2;
  const double v1 = a1 * s1 + a2 * v3;
  const double v2 = s2 + a2 * s1 + a3 * v3;
  s1 = 2.0 * v1 - s1;
  s2 = 2.0 * v2 - s2;
  return x - k * v1 - v2;
}

StrinaVSynth::StrinaVSynth() {
  for (int i = 0; i < 3; ++i) {
    bbdLines_[static_cast<size_t>(i)].assign(BBD_LEN, 0.0f);
  }
  for (int n = 0; n < 12; ++n) {
    togPhase_[static_cast<size_t>(n)] = static_cast<double>(n) * 0.0713;
    togDriftPhase_[static_cast<size_t>(n)] = static_cast<double>(n) * 0.5236;
  }
}

void StrinaVSynth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void StrinaVSynth::noteOn(int midi, double velocity) {
  const int idx = clamp(midi - BASE_MIDI, 0, NUM_KEYS - 1);
  auto& k = keys_[static_cast<size_t>(idx)];
  if (!k.held) {
    k.floor = 0.0;
    if (heldCount_ == 0) {
      vibDelayEnv_ = 0.0;
      if (paraphonic_ && crescendo_ > 0.02 && paraEnv_ > 0.02) {
        // A new phrase restarts the shared attack. Released keys keep their own latched level,
        // so their tails ring on; a key struck again continues from where it is.
        if (k.gate > 1e-5) {
          k.floor = k.gate * k.latch;
          k.gate = 1.0;
        }
        paraEnv_ = 0.0;
      }
    }
    ++heldCount_;
  }
  const int keyMidi = BASE_MIDI + idx;
  if (glide_ > 0.001 && lastGlideMidi_ >= 0 && lastGlideMidi_ != keyMidi) {
    k.glidePitch = static_cast<double>(lastGlideMidi_);
  } else {
    k.glidePitch = static_cast<double>(keyMidi);
  }
  lastGlideMidi_ = keyMidi;
  k.held = true;
  k.velocity = clamp(velocity, 0.15, 1.0);
  tailFrames_ = 48000;
}

void StrinaVSynth::noteOff(int midi) {
  const int idx = clamp(midi - BASE_MIDI, 0, NUM_KEYS - 1);
  auto& k = keys_[static_cast<size_t>(idx)];
  if (k.held) {
    k.held = false;
    heldCount_ = std::max(0, heldCount_ - 1);
  }
}

void StrinaVSynth::allNotesOff() {
  for (int i = 0; i < NUM_KEYS; ++i) {
    auto& k = keys_[static_cast<size_t>(i)];
    k.held = false;
    k.env = 0.0;
    k.gate = 0.0;
    k.latch = 0.0;
    k.floor = 0.0;
    k.glidePitch = static_cast<double>(BASE_MIDI + i);
    k.glidePhase = 0.0;
  }
  heldCount_ = 0;
  lastGlideMidi_ = -1;
  paraEnv_ = 0.0;
  bassEnv_ = 0.0;
  tailFrames_ = 0;
  for (auto& line : bbdLines_) std::fill(line.begin(), line.end(), 0.0f);
  bbdLp1_.fill(0.0);
  bbdLp2_.fill(0.0);
  upperBrilLp_ = 0.0;
  choirLp_ = 0.0;
  phaserFbL_ = 0.0;
  phaserFbR_ = 0.0;
  for (auto& s : phaserL_) s.reset();
  for (auto& s : phaserR_) s.reset();
}

void StrinaVSynth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void StrinaVSynth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void StrinaVSynth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isVp33v_ = (value.asString() == "vp33v_1979");
  else if (key == "contraLevel") contraLevel_ = clamp(value.asNumber(contraLevel_), 0.0, 1.0);
  else if (key == "celloLevel") celloLevel_ = clamp(value.asNumber(celloLevel_), 0.0, 1.0);
  else if (key == "violaLevel") violaLevel_ = clamp(value.asNumber(violaLevel_), 0.0, 1.0);
  else if (key == "violinLevel") violinLevel_ = clamp(value.asNumber(violinLevel_), 0.0, 1.0);
  else if (key == "trumpetLevel") trumpetLevel_ = clamp(value.asNumber(trumpetLevel_), 0.0, 1.0);
  else if (key == "hornLevel") hornLevel_ = clamp(value.asNumber(hornLevel_), 0.0, 1.0);
  else if (key == "choirLevel") choirLevel_ = clamp(value.asNumber(choirLevel_), 0.0, 1.0);
  else if (key == "choirVowel") choirVowel_ = clamp(value.asNumber(choirVowel_), 0.0, 1.0);
  else if (key == "bassLevel") bassLevel_ = clamp(value.asNumber(bassLevel_), 0.0, 1.0);
  else if (key == "bassSplit") bassSplit_ = value.asBool();
  else if (key == "paraphonic") paraphonic_ = value.asBool();
  else if (key == "crescendo") crescendo_ = clamp(value.asNumber(crescendo_), 0.0, 1.0);
  else if (key == "sustain") sustain_ = clamp(value.asNumber(sustain_), 0.0, 1.0);
  else if (key == "brilliance") brilliance_ = clamp(value.asNumber(brilliance_), 0.0, 1.0);
  else if (key == "glide") glide_ = clamp(value.asNumber(glide_), 0.0, 1.0);
  else if (key == "vibRate") vibRate_ = clamp(value.asNumber(vibRate_), 0.0, 1.0);
  else if (key == "vibDepth") vibDepth_ = clamp(value.asNumber(vibDepth_), 0.0, 1.0);
  else if (key == "vibDelay") vibDelay_ = clamp(value.asNumber(vibDelay_), 0.0, 1.0);
  else if (key == "ensembleMode") {
    const std::string s = value.asString();
    if (s == "off" || s == "0") ensembleMode_ = 0;
    else if (s == "classic" || s == "1") ensembleMode_ = 1;
    else if (s == "stereo" || s == "2") ensembleMode_ = 2;
    else ensembleMode_ = 3;
  } else if (key == "ensDepth") ensDepth_ = clamp(value.asNumber(ensDepth_), 0.0, 1.0);
  else if (key == "ensRate") ensRate_ = clamp(value.asNumber(ensRate_), 0.0, 1.0);
  else if (key == "stereoWidth") stereoWidth_ = clamp(value.asNumber(stereoWidth_), 0.0, 1.0);
  else if (key == "phaserOn") phaserOn_ = value.asBool();
  else if (key == "phaserRate") phaserRate_ = clamp(value.asNumber(phaserRate_), 0.0, 1.0);
  else if (key == "phaserDepth") phaserDepth_ = clamp(value.asNumber(phaserDepth_), 0.0, 1.0);
  else if (key == "masterVol") masterVol_ = clamp(value.asNumber(masterVol_), 0.0, 1.0);
}

bool StrinaVSynth::hasActiveAudio() const {
  if (heldCount_ > 0 || paraEnv_ > 1e-5 || bassEnv_ > 1e-5 || tailFrames_ > 0) return true;
  for (const auto& k : keys_) {
    if (k.env > 1e-5 || k.gate > 1e-5) return true;
  }
  return false;
}

void StrinaVSynth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (!hasActiveAudio()) return;

  const CircuitEnvFactors envF = computeCircuitEnvFactors(envImpact_, 1.0);
  const double atkSec = 0.005 + safePow(crescendo_, 2.2) * 3.2;
  const double relSec = 0.025 + safePow(sustain_, 2.1) * 4.5;
  const double atkCoeff = 1.0 - std::exp(-1.0 / (atkSec * sampleRate));
  const double relCoeff = 1.0 - std::exp(-1.0 / (relSec * sampleRate));
  // Per-key quick transistor gate smoothing (prevents clicks in paraphonic mode while letting held notes latch cleanly)
  const double keyGateAtkCoeff = 1.0 - std::exp(-1.0 / (0.006 * sampleRate));
  // Authentic 1974 Bass section fixed punchy attack (~18ms) & warm release (scales subtly with sustain)
  const double bassAtkCoeff = 1.0 - std::exp(-1.0 / (0.018 * sampleRate));
  const double bassRelCoeff = 1.0 - std::exp(-1.0 / (clamp(0.18 + sustain_ * 0.95, 0.14, 1.25) * sampleRate));

  const double vibHz = (vibRate_ <= 0.001) ? 0.0 : (0.15 + safePow(vibRate_, 1.8) * 11.85);
  const double vibDelaySec = 0.01 + safePow(vibDelay_, 2.0) * 2.2;
  const double vibDelayInc = 1.0 / (vibDelaySec * sampleRate);

  // Top-Octave-Generator base frequencies (MIDI 96..107 = C7..B7, obeying global Master Tuning A4 Hz!)
  double togFreqs[12];
  for (int n = 0; n < 12; ++n) {
    togFreqs[n] = midiToHz(96.0 + static_cast<double>(n) + envF.pitchOffsetSemis);
  }

  // Brilliance master tone LPF on upper bus
  const double brilHz = clamp((750.0 + safePow(brilliance_, 2.1) * (isVp33v_ ? 14000.0 : 10800.0)) * envF.cutoffMult, 280.0, sampleRate * 0.44);
  const double upperBrilCoeff = 1.0 - std::exp((-TWO_PI * brilHz) / sampleRate);
  const double choirLpCoeff = 1.0 - std::exp((-TWO_PI * 4600.0) / sampleRate);

  // Vocal formant target frequencies (Aah -> Ooh -> Eeh morph)
  double f1Hz, f2Hz, f3Hz;
  if (choirVowel_ <= 0.5) {
    const double t = choirVowel_ * 2.0;
    f1Hz = 730.0 + (320.0 - 730.0) * t;
    f2Hz = 1090.0 + (870.0 - 1090.0) * t;
    f3Hz = 2440.0 + (2240.0 - 2440.0) * t;
  } else {
    const double t = (choirVowel_ - 0.5) * 2.0;
    f1Hz = 320.0 + (280.0 - 320.0) * t;
    f2Hz = 870.0 + (2290.0 - 870.0) * t;
    f3Hz = 2240.0 + (3010.0 - 2240.0) * t;
  }

  // Authentic 1974 TDA1022/MN3004 BBD 2-pole anti-aliasing/reconstruction filter (~6.2 kHz on Classic 1974, ~8.8 kHz on VP-33V)
  const double bbdCutHz = isVp33v_ ? 8800.0 : 6200.0;
  const double bbdLpCoeff = 1.0 - std::exp((-TWO_PI * bbdCutHz) / sampleRate);

  // Authentic 1974 Triple-BBD 3-phase (0 / 120 / 240 deg) dual-LFO calibration:
  // Slow LFO: 0.60 Hz (±1.15 ms) + Fast bow shimmer LFO: 6.0 Hz (±0.14 ms — silky orchestral bloom, zero seasick wobble!)
  const double rateScale = 0.50 + ensRate_ * 1.00; // 0.50 default -> exact 1.0x (0.60 Hz + 6.0 Hz)
  const double slowInc = (TWO_PI * 0.60 * rateScale) / sampleRate;
  const double fastInc = (TWO_PI * 6.00 * rateScale) / sampleRate;
  const double ensCenterMs = ensembleMode_ == 3 ? 6.0 : 5.0;
  const double ensSlowMs = (ensembleMode_ == 2 ? 1.30 : (ensembleMode_ == 3 ? 1.65 : 1.15)) * ensDepth_;
  const double ensFastMs = (ensembleMode_ == 3 ? 0.22 : 0.14) * ensDepth_;
  constexpr int bbdMask = BBD_LEN - 1;

  // 6-stage phaser
  const double phRateHz = 0.08 + safePow(phaserRate_, 2.0) * 3.8;
  const double phInc = (TWO_PI * phRateHz) / sampleRate;

  const double mGain = masterVolToGain(masterVol_) * 0.90;
  bool anyActiveKey = false;

  // Authentic 1974 Bass stop mix: if user raises BASS while both Contra & Cello are 0, supply warm 16'+8' bass so BASS is never silent
  const bool hasExplicitBassStop = (contraLevel_ > 0.005 || celloLevel_ > 0.005);
  const double effContra = hasExplicitBassStop ? contraLevel_ : 0.60;
  const double effCello  = hasExplicitBassStop ? celloLevel_  : 0.40;

  // Pre-collect active keys and lowest held bass key in authentic 1974 lower 20-key zone (C2..G3 = MIDI 36..55)
  static constexpr int kBassSplitTopMidi = 55; // G3 — authentic 1974 lower 20-key bass section (C2..G3)
  int activeIdx[NUM_KEYS];
  int activeCount = 0;
  int lowestSplitBassMidi = -1;
  for (int k = 0; k < NUM_KEYS; ++k) {
    const auto& ks = keys_[static_cast<size_t>(k)];
    if (ks.held || ks.env > 1e-5 || ks.gate > 1e-5) {
      activeIdx[activeCount++] = k;
    }
    if (ks.held && (BASE_MIDI + k) <= kBassSplitTopMidi && lowestSplitBassMidi < 0) {
      lowestSplitBassMidi = BASE_MIDI + k;
    }
  }
  if (lowestSplitBassMidi >= 0) {
    lastMonoBassMidi_ = lowestSplitBassMidi;
  }

  for (int i = 0; i < numSamples; ++i) {
    // Vibrato LFO (zero when vibHz == 0)
    if (heldCount_ > 0) vibDelayEnv_ = std::min(1.0, vibDelayEnv_ + vibDelayInc);
    const double effVibDepth = vibDepth_ * vibDelayEnv_;
    const double vibSig = (vibHz > 0.0 && effVibDepth > 0.001) ? vibLfo_.process(vibHz, sampleRate, LfoShape::Sine) : 0.0;
    const double pitchMult = fastExp2((pitchBend_ * 2.0 + vibSig * effVibDepth * 0.42) * (1.0 / 12.0));

    // Authentic 1974 Strina envelope topology (Sheet 015 0214):
    // Crescendo (attack) is paraphonic via shared VCA (TR3/TR4), while Sustain (release) is polyphonic per key (TDA 0470).
    if (heldCount_ > 0) paraEnv_ += (1.0 - paraEnv_) * atkCoeff;
    const double bassTarget = bassSplit_ ? (lowestSplitBassMidi >= 0 ? 1.0 : 0.0) : (heldCount_ > 0 ? 1.0 : 0.0);
    bassEnv_ += (bassTarget - bassEnv_) * (bassTarget > bassEnv_ ? bassAtkCoeff : bassRelCoeff);
    if (bassTarget == 0.0 && bassEnv_ < 1e-6) bassEnv_ = 0.0;

    // Advance 12 Top-Octave-Generator phases (modulo 128.0 preserves exact phase across 7 octaves of division!)
    double togStep[12];
    for (int n = 0; n < 12; ++n) {
      double dSemi = 0.0;
      if (envF.driftMult > 0.0) {
        togDriftPhase_[static_cast<size_t>(n)] += (TWO_PI * (0.11 + n * 0.017)) / sampleRate;
        if (togDriftPhase_[static_cast<size_t>(n)] >= TWO_PI) togDriftPhase_[static_cast<size_t>(n)] -= TWO_PI;
        dSemi = std::sin(togDriftPhase_[static_cast<size_t>(n)]) * 0.045 * envF.driftMult;
      }
      const double f = togFreqs[n] * pitchMult * (dSemi != 0.0 ? fastExp2(dSemi / 12.0) : 1.0);
      const double dt = f / sampleRate;
      togStep[n] = dt;
      double ph = togPhase_[static_cast<size_t>(n)] + dt;
      if (ph >= 128.0) ph -= 128.0;
      togPhase_[static_cast<size_t>(n)] = ph;
    }

    auto evalDivideDownSaw = [&](int midi, double octMult, double& outPh, double& outDt) noexcept -> double {
      const int pc = midi % 12;
      const int octDown = std::max(0, 8 - (midi / 12)); // C7(96)->0, C2(36)->5
      const double divScale = octMult / static_cast<double>(1u << std::min(octDown, 6));
      const double basePh = togPhase_[static_cast<size_t>(pc)] * divScale;
      outPh = basePh - std::floor(basePh);
      outDt = std::min(0.45, togStep[pc] * divScale);
      return (2.0 * outPh - 1.0) - polyBlep(outPh, outDt);
    };

    double sumViolin = 0.0;
    double sumViola = 0.0;
    double sumTrumpet = 0.0;
    double sumHorn = 0.0;
    double sumChoir = 0.0;
    double sumContra = 0.0;
    double sumCello = 0.0;
    bool anyUpperGateAlive = false;

    for (int a = 0; a < activeCount; ++a) {
      const int kIdx = activeIdx[a];
      auto& ks = keys_[static_cast<size_t>(kIdx)];
      const double tgt = ks.held ? 1.0 : 0.0;
      ks.env += (tgt - ks.env) * (tgt > ks.env ? atkCoeff : relCoeff);
      if (ks.held) {
        ks.gate += (1.0 - ks.gate) * keyGateAtkCoeff;
      } else {
        // Every released key decays independently via its own Sustain RC time (TDA 0470)
        ks.gate += (0.0 - ks.gate) * relCoeff;
        if (ks.gate <= 1e-5) ks.gate = 0.0;
      }
      if (ks.gate > 1e-5) anyUpperGateAlive = true;
      if (ks.held) {
        ks.floor -= ks.floor * relCoeff;
        ks.latch = std::max(paraEnv_, ks.floor);
      }
      const double kEnv = (paraphonic_ ? (ks.gate * ks.latch) : ks.env) *
                          computeVoiceAmpScale(ks.velocity);
      if (kEnv <= 1e-5) {
        if (!ks.held && ks.env <= 1e-5) ks.env = 0.0;
        if (!ks.held && ks.gate <= 1e-5) ks.gate = 0.0;
        continue;
      }
      anyActiveKey = true;

      const int midi = BASE_MIDI + kIdx;
      double ph8 = 0.0, dt8 = 0.0;
      double ph4 = 0.0, dt4 = 0.0;
      double ph16 = 0.0, dt16 = 0.0;
      double saw8 = 0.0, saw4 = 0.0, saw16 = 0.0;
      if (glide_ > 0.001) {
        const double glideSec = 0.012 + safePow(glide_, 2.2) * 1.388;
        const double glideCoeff = 1.0 - std::exp(-1.0 / (glideSec * sampleRate));
        ks.glidePitch += (static_cast<double>(midi) - ks.glidePitch) * glideCoeff;
        const double gFreq8 = midiToHz(ks.glidePitch + envF.pitchOffsetSemis) * pitchMult;
        dt8 = std::min(0.45, gFreq8 / sampleRate);
        ks.glidePhase += dt8;
        if (ks.glidePhase >= 2.0) ks.glidePhase -= 2.0;
        ph8 = ks.glidePhase - std::floor(ks.glidePhase);
        const double p4 = ks.glidePhase * 2.0;
        ph4 = p4 - std::floor(p4);
        dt4 = std::min(0.45, dt8 * 2.0);
        ph16 = ks.glidePhase * 0.5;
        dt16 = std::min(0.45, dt8 * 0.5);
        saw8 = (2.0 * ph8 - 1.0) - polyBlep(ph8, dt8);
        saw4 = (2.0 * ph4 - 1.0) - polyBlep(ph4, dt4);
        saw16 = (2.0 * ph16 - 1.0) - polyBlep(ph16, dt16);
      } else {
        saw8 = evalDivideDownSaw(midi, 1.0, ph8, dt8);
        saw4 = evalDivideDownSaw(midi, 2.0, ph4, dt4);
        saw16 = evalDivideDownSaw(midi, 0.5, ph16, dt16);
      }

      // Narrow 25% pulse-saw for authentic nasal Trumpet harmonic balance
      double sq25 = (ph8 < 0.25 ? 1.0 : -1.0);
      sq25 += polyBlep(ph8, dt8);
      double ph8Shift = ph8 - 0.25;
      if (ph8Shift < 0.0) ph8Shift += 1.0;
      sq25 -= polyBlep(ph8Shift, dt8);
      const double trumpetWave = 0.55 * saw8 + 0.45 * sq25;

      // Hollow square + saw blend for authentic French Horn 16' warmth
      double sq50 = (ph16 < 0.5 ? 1.0 : -1.0);
      sq50 += polyBlep(ph16, dt16);
      double ph16Shift = ph16 - 0.5;
      if (ph16Shift < 0.0) ph16Shift += 1.0;
      sq50 -= polyBlep(ph16Shift, dt16);
      const double hornWave = 0.45 * saw16 + 0.55 * sq50;

      // Upper Strings & Brass registrations (full keyboard polyphony)
      sumViolin  += saw4 * kEnv;
      sumViola   += saw8 * kEnv;
      sumTrumpet += trumpetWave * kEnv;
      sumHorn    += hornWave * kEnv;

      if (choirLevel_ > 0.005) {
        sumChoir += (saw8 * 0.65 + saw4 * 0.45) * kEnv;
      }

      // Full-keyboard polyphonic Bass when bassSplit_ == false
      const bool bassSectionActive = (bassLevel_ > 0.005 || contraLevel_ > 0.005 || celloLevel_ > 0.005);
      if (!bassSplit_ && bassSectionActive) {
        sumContra += saw16 * kEnv;
        sumCello  += saw8  * kEnv;
      }
    }
    if (heldCount_ == 0 && !anyUpperGateAlive) {
      paraEnv_ = 0.0;
    }

    // Authentic 1974 Lower Bass Section (SPLIT mode: monophonic lowest-note priority across C2..G3)
    const bool bassSectionActive = (bassLevel_ > 0.005 || contraLevel_ > 0.005 || celloLevel_ > 0.005);
    if (bassSplit_ && bassSectionActive && bassEnv_ > 1e-5) {
      anyActiveKey = true;
      double phB16 = 0.0, dtB16 = 0.0;
      double phB8 = 0.0, dtB8 = 0.0;
      const double bSaw16 = evalDivideDownSaw(lastMonoBassMidi_, 0.5, phB16, dtB16);
      const double bSaw8  = evalDivideDownSaw(lastMonoBassMidi_, 1.0, phB8, dtB8);
      // Warm upright-bass harmonic shaping (saw + fundamental sine weight)
      const double bWave16 = bSaw16 * 0.72 + std::sin(TWO_PI * phB16) * 0.35;
      const double bWave8  = bSaw8  * 0.80 + std::sin(TWO_PI * phB8)  * 0.22;
      const int bKeyIdx = clamp(lastMonoBassMidi_ - BASE_MIDI, 0, NUM_KEYS - 1);
      const double bVelScale = computeVoiceAmpScale(keys_[static_cast<size_t>(bKeyIdx)].velocity);
      sumContra = bWave16 * bassEnv_ * bVelScale * 1.45;
      sumCello  = bWave8  * bassEnv_ * bVelScale * 1.35;
    }

    // =========================================================================
    // Dedicated 1974 Per-Stop Analog Formant Filter Networks (Pre-Chorus)
    // =========================================================================
    const double normVoices = 0.26 / std::sqrt(std::max(1.0, static_cast<double>(activeCount) * 0.45));

    // 1. Violin 4': 350Hz HPF + classic violin body & bow formants (480Hz / 2.4kHz / 4.8kHz)
    double outViolin = 0.0;
    if (violinLevel_ > 0.005) {
      const double vIn = violinHp_.processHighpass(sumViolin * normVoices, 350.0, 0.75, sampleRate);
      const double vf1 = violinF1_.processBandpass(vIn, 480.0, 1.6, sampleRate);
      const double vf2 = violinF2_.processBandpass(vIn, 2400.0, 2.3, sampleRate);
      const double vf3 = violinF3_.processBandpass(vIn, 4800.0, 1.8, sampleRate);
      outViolin = (vIn * 0.32 + vf1 * 0.55 + vf2 * 0.82 + vf3 * 0.58) * violinLevel_;
    }

    // 2. Viola 8': warm woody mid-range formants (260Hz / 1.1kHz) + gentle 4.8kHz LPF
    double outViola = 0.0;
    if (violaLevel_ > 0.005) {
      const double vaIn = violaHp_.processHighpass(sumViola * normVoices, 165.0, 0.72, sampleRate);
      const double va1 = violaF1_.processBandpass(vaIn, 260.0, 1.5, sampleRate);
      const double va2 = violaF2_.processBandpass(vaIn, 1100.0, 2.0, sampleRate);
      outViola = violaLp_.processLowpass(vaIn * 0.35 + va1 * 0.65 + va2 * 0.78, 4800.0, 0.75, sampleRate) * violaLevel_;
    }

    // 3. Trumpet 8': bright nasal brass formants (1.15kHz / 2.75kHz) + 420Hz HPF
    double outTrumpet = 0.0;
    if (trumpetLevel_ > 0.005) {
      const double trIn = trumpetHp_.processHighpass(sumTrumpet * normVoices, 420.0, 0.85, sampleRate);
      const double tr1 = trumpetF1_.processBandpass(trIn, 1150.0, 2.8, sampleRate);
      const double tr2 = trumpetF2_.processBandpass(trIn, 2750.0, 3.2, sampleRate);
      outTrumpet = (trIn * 0.18 + tr1 * 0.92 + tr2 * 0.85) * trumpetLevel_;
    }

    // 4. Horn 16': warm French Horn resonant LPF (550Hz + 1.05kHz formant)
    double outHorn = 0.0;
    if (hornLevel_ > 0.005) {
      const double hIn = sumHorn * normVoices;
      const double hLp = hornLp_.processLowpass(hIn, 1650.0, 0.95, sampleRate);
      const double hF1 = hornF1_.processBandpass(hIn, 680.0, 2.1, sampleRate);
      outHorn = (hLp * 0.68 + hF1 * 0.62) * hornLevel_;
    }

    // 5 & 6. Lower Bass Section: Contra Bass 16' & Cello 8' (bypasses Triple-BBD, rock-solid center!)
    double outBass = 0.0;
    if (bassSectionActive) {
      const double cScale = bassSplit_ ? 0.42 : (normVoices * 0.95);
      double outContra = 0.0;
      if (effContra > 0.005) {
        const double cbIn = sumContra * cScale;
        const double cb1 = contraF1_.processBandpass(cbIn, 95.0, 1.4, sampleRate);
        const double cb2 = contraF2_.processBandpass(cbIn, 260.0, 1.8, sampleRate);
        const double cbLp = contraLp_.processLowpass(cbIn * 0.65 + cb1 * 0.55 + cb2 * 0.42, 680.0, 0.80, sampleRate);
        outContra = cbLp * effContra;
      }
      double outCello = 0.0;
      if (effCello > 0.005) {
        const double clIn = sumCello * cScale;
        const double cl1 = celloF1_.processBandpass(clIn, 180.0, 1.6, sampleRate);
        const double cl2 = celloF2_.processBandpass(clIn, 580.0, 2.2, sampleRate);
        const double clLp = celloLp_.processLowpass(clIn * 0.45 + cl1 * 0.58 + cl2 * 0.62, 2200.0, 0.78, sampleRate);
        outCello = clLp * effCello;
      }
      // Contra & Cello always sound when raised (even with BASS=0); BASS boosts/reinforces the lower section
      const double effBassGain = hasExplicitBassStop ? (0.78 + bassLevel_ * 0.55) : bassLevel_;
      outBass = (outContra + outCello) * effBassGain;
    }

    // Vocal Choir 3-band formant bank (VP-33V)
    double choirOut = 0.0;
    if (choirLevel_ > 0.005) {
      const double cIn = sumChoir * normVoices * (isVp33v_ ? 1.45 : 1.15);
      const double f1 = choirFormants_[0].processBandpass(cIn, f1Hz, 5.8, sampleRate) * 1.35;
      const double f2 = choirFormants_[1].processBandpass(cIn, f2Hz, 7.5, sampleRate) * 1.15;
      const double f3 = choirFormants_[2].processBandpass(cIn, f3Hz, 9.2, sampleRate) * 0.72;
      choirLp_ += ((f1 + f2 + f3) * choirLevel_ - choirLp_) * choirLpCoeff;
      choirOut = choirLp_;
    }

    // Upper string/brass bus with Brilliance master tone control
    const double upperRaw = outViolin + outViola + outTrumpet + outHorn;
    upperBrilLp_ += (upperRaw - upperBrilLp_) * upperBrilCoeff;
    const double ensembleIn = upperBrilLp_ + choirOut;

    // =========================================================================
    // Authentic 1974 Triple-BBD 3-Phase (0/120/240 deg) Ensemble Chorus
    // 100% WET in Classic/Stereo (ZERO dry cancellation / hollow comb-filtering!)
    // =========================================================================
    double wetL = ensembleIn;
    double wetR = ensembleIn;
    if (ensembleMode_ > 0) {
      ensSlowPhase_ += slowInc;
      if (ensSlowPhase_ >= TWO_PI) ensSlowPhase_ -= TWO_PI;
      ensFastPhase_ += fastInc;
      if (ensFastPhase_ >= TWO_PI) ensFastPhase_ -= TWO_PI;

      constexpr double kPhaseOff[3] = {0.0, TWO_PI / 3.0, 2.0 * TWO_PI / 3.0};
      double taps[3] = {0.0, 0.0, 0.0};
      for (int c = 0; c < 3; ++c) {
        auto& line = bbdLines_[static_cast<size_t>(c)];
        line[static_cast<size_t>(bbdWrite_)] = static_cast<float>(ensembleIn);
        const double lfo = std::sin(ensSlowPhase_ + kPhaseOff[c]) * ensSlowMs +
                           std::sin(ensFastPhase_ + kPhaseOff[c]) * ensFastMs;
        const double dSamp = clamp((ensCenterMs + lfo) * 0.001 * sampleRate, 2.0, static_cast<double>(BBD_LEN - 3));
        const int dInt = static_cast<int>(std::floor(dSamp));
        const double frac = dSamp - static_cast<double>(dInt);
        const int i0 = (bbdWrite_ - dInt) & bbdMask;
        const int i1 = (bbdWrite_ - dInt - 1) & bbdMask;
        const double raw = line[static_cast<size_t>(i0)] + (line[static_cast<size_t>(i1)] - line[static_cast<size_t>(i0)]) * frac;
        // 2-pole BBD anti-aliasing / reconstruction LPF (~6.2 kHz authentic warm patina)
        bbdLp1_[static_cast<size_t>(c)] += (raw - bbdLp1_[static_cast<size_t>(c)]) * bbdLpCoeff;
        bbdLp2_[static_cast<size_t>(c)] += (bbdLp1_[static_cast<size_t>(c)] - bbdLp2_[static_cast<size_t>(c)]) * bbdLpCoeff;
        taps[c] = bbdLp2_[static_cast<size_t>(c)];
      }
      bbdWrite_ = (bbdWrite_ + 1) & bbdMask;

      // 100% WET 3-phase BBD sum (SE-I/II Classic warm stereo, SE-III wide L/C/R, Choir lush)
      const double w = clamp(stereoWidth_, 0.0, 1.0);
      const double monoSum = (taps[0] + taps[1] + taps[2]) * 0.42;
      const double wideL = taps[0] * 0.72 + taps[1] * 0.40 + taps[2] * 0.12;
      const double wideR = taps[2] * 0.72 + taps[1] * 0.40 + taps[0] * 0.12;
      const double effW = (ensembleMode_ == 1) ? (w * 0.65) : w;
      wetL = monoSum * (1.0 - effW) + wideL * effW;
      wetR = monoSum * (1.0 - effW) + wideR * effW;
    }

    // Bass stays solid, dry, and centered beneath the swirling 100%-wet Triple-BBD strings
    double sigL = wetL + outBass;
    double sigR = wetR + outBass;

    // Optional Vintage 6-Stage Analog Phaser (stereo quadrature sweep)
    if (phaserOn_ && phaserDepth_ > 0.005) {
      phaserPhase_ += phInc;
      if (phaserPhase_ >= TWO_PI) phaserPhase_ -= TWO_PI;
      const double swL = 0.5 + 0.5 * std::sin(phaserPhase_);
      const double swR = 0.5 + 0.5 * std::sin(phaserPhase_ + PI * 0.5);
      const double fL = 180.0 * fastExp2(swL * 4.4);
      const double fR = 180.0 * fastExp2(swR * 4.4);
      const double aL = (1.0 - std::tan(PI * clamp(fL, 40.0, sampleRate * 0.35) / sampleRate)) /
                        (1.0 + std::tan(PI * clamp(fL, 40.0, sampleRate * 0.35) / sampleRate));
      const double aR = (1.0 - std::tan(PI * clamp(fR, 40.0, sampleRate * 0.35) / sampleRate)) /
                        (1.0 + std::tan(PI * clamp(fR, 40.0, sampleRate * 0.35) / sampleRate));

      double pL = sigL + phaserFbL_ * 0.42;
      double pR = sigR + phaserFbR_ * 0.42;
      for (int s = 0; s < 6; ++s) {
        pL = phaserL_[static_cast<size_t>(s)].process(pL, aL);
        pR = phaserR_[static_cast<size_t>(s)].process(pR, aR);
      }
      phaserFbL_ = clamp(pL, -2.0, 2.0);
      phaserFbR_ = clamp(pR, -2.0, 2.0);
      const double d = phaserDepth_ * 0.65;
      sigL = sigL * (1.0 - d * 0.35) + pL * d;
      sigR = sigR * (1.0 - d * 0.35) + pR * d;
    }

    outL[i] += static_cast<float>(safeAudioRail(sigL * mGain));
    outR[i] += static_cast<float>(safeAudioRail(sigR * mGain));
  }

  if (anyActiveKey) {
    tailFrames_ = static_cast<int>(sampleRate * 0.6);
  } else if (tailFrames_ > 0) {
    tailFrames_ = std::max(0, tailFrames_ - numSamples);
  }
}

// ============================================================================
// 2. West 259 (1975) — Complex Oscillator + Wavefolder + Vactrol LPG
// ============================================================================
double West259Synth::FuncGen::process(
    double sr, double atkSec, double decSec, double curve, bool loop, bool gateHeld) noexcept {
  if (stage == 0) return 0.0;
  const double shapeExp = 0.55 + curve * 1.45;
  if (stage == 1) {
    const double step = 1.0 / std::max(1.0, atkSec * sr);
    val += step;
    if (val >= 1.0) {
      val = 1.0;
      stage = 2;
    }
    return safePow(val, 1.0 / shapeExp);
  }
  // Fall stage
  const double step = 1.0 / std::max(1.0, decSec * sr);
  val -= step;
  if (val <= 0.0) {
    val = 0.0;
    if (loop && gateHeld) {
      stage = 1;
    } else {
      stage = 0;
    }
  }
  return safePow(val, shapeExp);
}

double West259Synth::VactrolLpg::process(
    double input,
    double cvTarget,
    double offset,
    double res,
    double decaySec,
    Wc259LpgSpeed speed,
    Wc259LpgMode mode,
    double sr) noexcept {
  // Authentic Cadmium-Sulfide (CdS) Vactrol cell:
  // Fast opto-LED rise (~2-4ms) + characteristic two-stage woody exponential decay (fast drop + slow glowing tail)
  const double speedMult = speed == Wc259LpgSpeed::Fast ? 0.45 : (speed == Wc259LpgSpeed::Slow ? 1.85 : 1.0);
  const double riseCoeff = 1.0 - std::exp(-1.0 / (0.0025 * speedMult * sr));
  const double fastDecCoeff = 1.0 - std::exp(-1.0 / (std::max(0.015, decaySec * 0.35 * speedMult) * sr));
  const double slowDecCoeff = 1.0 - std::exp(-1.0 / (std::max(0.06, decaySec * 1.65 * speedMult) * sr));

  const double target = clamp(cvTarget, 0.0, 1.35);
  fastCell += (target - fastCell) * (target > fastCell ? riseCoeff : fastDecCoeff);
  slowCell += (target - slowCell) * (target > slowCell ? riseCoeff * 0.55 : slowDecCoeff);
  const double vactrolCv = clamp(offset + fastCell * 0.68 + slowCell * 0.32, 0.0, 1.25);

  if (mode == Wc259LpgMode::Vca) {
    return input * clamp(vactrolCv, 0.0, 1.2);
  }

  // 2-pole gentle resonant Sallen-Key / SVF Low-Pass Gate filter
  const double fc = clamp(32.0 * fastExp2(vactrolCv * 8.6), 28.0, sr * 0.42);
  const double g = std::tan(PI * fc / sr);
  const double k = 1.85 - clamp(res, 0.0, 0.94) * 1.62; // liquid mild self-ringing resonance
  const double a1 = 1.0 / (1.0 + g * (g + k));
  const double a2 = g * a1;
  const double a3 = g * a2;
  const double v3 = input - s2;
  const double v1 = a1 * s1 + a2 * v3;
  const double v2 = s2 + a2 * s1 + a3 * v3;
  s1 = 2.0 * v1 - s1;
  s2 = 2.0 * v2 - s2;

  if (mode == Wc259LpgMode::Lpf) {
    return v2;
  }
  // BOTH mode: simultaneous LPF cutoff + smooth VCA attenuation (signature West-Coast woody pluck!)
  const double vcaGate = clamp(vactrolCv * 1.18, 0.0, 1.15);
  return v2 * vcaGate;
}

double West259Synth::analogWavefolder(double x, double drive, double symmetry, bool hot7Stage) noexcept {
  // Authentic 259 (B2590-3A) 5-stage parallel CA3160 wavefolder (IC36-40) + Symmetry warp (IC23-27)
  // Preserves wc259_hot 7-stage extension while matching the stepped non-uniform fold geometry of 259a.
  const double symOff = (symmetry - 0.5) * 1.15;
  const double warped = x + symOff * (0.45 * (1.0 - x * x) + 0.35 * x * x);
  const double d = clamp(drive, 0.0, 1.0);
  if (d <= 1e-4) {
    return fastTanh(warped);
  }
  const double gain = 1.0 + d * (hot7Stage ? 8.2 : 5.8);
  const double u = warped * gain + symOff * (0.65 * d);
  auto cell = [](double v, double th) noexcept -> double {
    return th * fastTanh(v / th);
  };
  double folded = u
                  - 1.95 * cell(u, 0.45)
                  + 1.90 * cell(u, 1.15)
                  - 1.85 * cell(u, 2.05)
                  + 1.80 * cell(u, 3.15)
                  - 1.75 * cell(u, 4.45);
  if (hot7Stage) {
    folded += 1.70 * cell(u, 5.95) - 1.65 * cell(u, 7.60);
  }
  const double wet = clamp(d * 1.4, 0.0, 1.0);
  return fastTanh(warped) * (1.0 - wet) + fastTanh(folded * 1.08) * wet;
}

West259Synth::West259Synth() {
  constexpr double kPans[4] = {-0.45, 0.45, -0.2, 0.2};
  constexpr double kDet[4] = {-1.0, 1.0, -0.4, 0.4};
  for (int i = 0; i < 4; ++i) {
    voices_[static_cast<size_t>(i)].pan = kPans[i];
    voices_[static_cast<size_t>(i)].detuneSeed = kDet[i];
  }
  rndTarget_ = prng_.nextWhite();
  rndSmoothed_ = rndTarget_;
}

void West259Synth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void West259Synth::triggerVoice(WcVoice& v, int midi, double velocity, bool forceNoGlide) {
  const bool useGlide = !forceNoGlide && glide_ > 0.01;
  if (!useGlide) v.glidedMidi = static_cast<double>(midi);
  else if (!v.active && v.lpg.slowCell < 1e-3) v.glidedMidi = static_cast<double>(lastMidi_);

  v.active = true;
  v.midi = midi;
  v.velocity = clamp(velocity, 0.12, 1.0);
  v.age = ++ageCounter_;
  v.strikePulse = strikeAmt_ * v.velocity;
  v.tailEnv = 1.0;
  v.func1.trigger();
  v.func2.trigger();
}

void West259Synth::noteOn(int midi, double velocity) {
  if (polyMode_ == Wc259PolyMode::Mono || polyMode_ == Wc259PolyMode::Unison) {
    const int count = polyMode_ == Wc259PolyMode::Unison ? 4 : 1;
    const bool wasEmpty = monoStack_.empty();
    monoStack_.push(midi);
    for (int i = 0; i < count; ++i) {
      auto& v = voices_[static_cast<size_t>(i)];
      if (wasEmpty || !v.active) {
        triggerVoice(v, midi, velocity, false);
      } else {
        v.midi = midi;
        v.velocity = clamp(velocity, 0.12, 1.0);
        v.strikePulse = strikeAmt_ * v.velocity;
        v.tailEnv = 1.0;
        v.func1.trigger();
        v.func2.trigger();
      }
    }
    for (int i = count; i < 4; ++i) {
      voices_[static_cast<size_t>(i)].active = false;
      voices_[static_cast<size_t>(i)].tailEnv = 0.0;
      voices_[static_cast<size_t>(i)].func1.reset();
      voices_[static_cast<size_t>(i)].lpg.reset();
    }
    lastMidi_ = midi;
    return;
  }

  // 4-voice poly
  WcVoice* target = nullptr;
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) { target = &v; break; }
  }
  if (!target) {
    for (auto& v : voices_) {
      if (!v.active && v.lpg.slowCell < 1e-3 && v.tailEnv < 1e-3) { target = &v; break; }
    }
  }
  if (!target) {
    target = &voices_[0];
    for (size_t i = 1; i < voices_.size(); ++i) {
      if (voices_[i].age < target->age) target = &voices_[i];
    }
  }
  triggerVoice(*target, midi, velocity, true);
  lastMidi_ = midi;
}

void West259Synth::noteOff(int midi) {
  if (polyMode_ == Wc259PolyMode::Mono || polyMode_ == Wc259PolyMode::Unison) {
    const int count = polyMode_ == Wc259PolyMode::Unison ? 4 : 1;
    const bool wasTop = !monoStack_.empty() && monoStack_.top() == midi;
    monoStack_.remove(midi);
    if (monoStack_.empty()) {
      for (int i = 0; i < count; ++i) voices_[static_cast<size_t>(i)].active = false;
    } else if (wasTop) {
      const int retMidi = monoStack_.top();
      for (int i = 0; i < count; ++i) voices_[static_cast<size_t>(i)].midi = retMidi;
      lastMidi_ = retMidi;
    }
    return;
  }
  for (auto& v : voices_) {
    if (v.active && v.midi == midi) v.active = false;
  }
}

void West259Synth::allNotesOff() {
  monoStack_.clear();
  for (auto& v : voices_) {
    v.active = false;
    v.strikePulse = 0.0;
    v.tailEnv = 0.0;
    v.amVactrol = 0.0;
    v.func1.reset();
    v.func2.reset();
    v.lpg.reset();
  }
}

void West259Synth::setPitchBend(double norm) { pitchBend_ = clamp(norm, -24.0, 24.0); }
void West259Synth::setModWheel(double norm) { modWheel_ = clamp(norm, 0.0, 1.0); }

void West259Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isHotMod_ = (value.asString() == "wc259_hot");
  else if (key == "waveMorph") waveMorph_ = clamp(value.asNumber(waveMorph_), 0.0, 1.0);
  else if (key == "foldTimbre") foldTimbre_ = clamp(value.asNumber(foldTimbre_), 0.0, 1.0);
  else if (key == "foldSymmetry") foldSymmetry_ = clamp(value.asNumber(foldSymmetry_), 0.0, 1.0);
  else if (key == "subLevel") subLevel_ = clamp(value.asNumber(subLevel_), 0.0, 1.0);
  else if (key == "modMode") {
    const std::string s = value.asString();
    modMode_ = s == "audio" ? Wc259ModMode::Audio : (s == "lo" ? Wc259ModMode::Lo : Wc259ModMode::Track);
  } else if (key == "modWave") {
    const std::string s = value.asString();
    modWave_ = s == "tri" ? 1 : (s == "saw" ? 2 : (s == "square" ? 3 : 0));
  } else if (key == "modCoarse") modCoarse_ = clamp(value.asNumber(modCoarse_), -24.0, 24.0);
  else if (key == "modFine") modFine_ = clamp(value.asNumber(modFine_), -1.0, 1.0);
  else if (key == "fmIndex") fmIndex_ = clamp(value.asNumber(fmIndex_), 0.0, 1.0);
  else if (key == "amAmt") amAmt_ = clamp(value.asNumber(amAmt_), 0.0, 1.0);
  else if (key == "modToFold") modToFold_ = clamp(value.asNumber(modToFold_), 0.0, 1.0);
  else if (key == "lpgMode") {
    const std::string s = value.asString();
    lpgMode_ = s == "lpf" ? Wc259LpgMode::Lpf : (s == "vca" ? Wc259LpgMode::Vca : Wc259LpgMode::Both);
  } else if (key == "lpgSpeed") {
    const std::string s = value.asString();
    lpgSpeed_ = s == "fast" ? Wc259LpgSpeed::Fast : (s == "slow" ? Wc259LpgSpeed::Slow : Wc259LpgSpeed::Med);
  } else if (key == "lpgOffset") lpgOffset_ = clamp(value.asNumber(lpgOffset_), 0.0, 1.0);
  else if (key == "lpgRes") lpgRes_ = clamp(value.asNumber(lpgRes_), 0.0, 0.95);
  else if (key == "lpgDecay") lpgDecay_ = clamp(value.asNumber(lpgDecay_), 0.0, 1.0);
  else if (key == "strikeAmt") strikeAmt_ = clamp(value.asNumber(strikeAmt_), 0.0, 1.0);
  else if (key == "f1Attack") f1Attack_ = clamp(value.asNumber(f1Attack_), 0.0, 1.0);
  else if (key == "f1Decay") f1Decay_ = clamp(value.asNumber(f1Decay_), 0.0, 1.0);
  else if (key == "f1Curve") f1Curve_ = clamp(value.asNumber(f1Curve_), 0.0, 1.0);
  else if (key == "f1Loop") f1Loop_ = value.asBool();
  else if (key == "f1Sync") f1Sync_ = value.asBool();
  else if (key == "f2Sync") f2Sync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "f2Attack") f2Attack_ = clamp(value.asNumber(f2Attack_), 0.0, 1.0);
  else if (key == "f2Decay") f2Decay_ = clamp(value.asNumber(f2Decay_), 0.0, 1.0);
  else if (key == "f2Loop") f2Loop_ = value.asBool();
  else if (key == "f2ToFold") f2ToFold_ = clamp(value.asNumber(f2ToFold_), -1.0, 1.0);
  else if (key == "f2ToFm") f2ToFm_ = clamp(value.asNumber(f2ToFm_), -1.0, 1.0);
  else if (key == "f2ToPitch") f2ToPitch_ = clamp(value.asNumber(f2ToPitch_), -1.0, 1.0);
  else if (key == "rndRate") rndRate_ = clamp(value.asNumber(rndRate_), 0.0, 1.0);
  else if (key == "rndSmooth") rndSmooth_ = clamp(value.asNumber(rndSmooth_), 0.0, 1.0);
  else if (key == "rndToFold") rndToFold_ = clamp(value.asNumber(rndToFold_), 0.0, 1.0);
  else if (key == "rndToPitch") rndToPitch_ = clamp(value.asNumber(rndToPitch_), 0.0, 1.0);
  else if (key == "polyMode") {
    const std::string s = value.asString();
    polyMode_ = s == "mono" ? Wc259PolyMode::Mono : (s == "unison" ? Wc259PolyMode::Unison : Wc259PolyMode::Poly);
  } else if (key == "glide") glide_ = clamp(value.asNumber(glide_), 0.0, 1.0);
  else if (key == "masterVol") masterVol_ = clamp(value.asNumber(masterVol_), 0.0, 1.0);
}

bool West259Synth::hasActiveAudio() const {
  if (lpgOffset_ >= 0.35) {
    for (const auto& v : voices_) {
      if (v.active || v.tailEnv > 1e-5 || v.lpg.slowCell > 1e-6 || v.lpg.fastCell > 1e-6) return true;
    }
  }
  for (const auto& v : voices_) {
    if (v.active || v.func1.stage != 0 || v.tailEnv > 1e-5 ||
        v.lpg.slowCell > 1e-6 || v.lpg.fastCell > 1e-6 ||
        (std::abs(v.lpg.s1) + std::abs(v.lpg.s2)) > 1e-6) {
      return true;
    }
  }
  return false;
}

void West259Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (!hasActiveAudio()) return;

  const CircuitEnvFactors envF = computeCircuitEnvFactors(envImpact_, 1.0);
  const double f1AtkSec = 0.001 + safePow(f1Attack_, 2.2) * 2.2;
  const double f1DecSec = f1Sync_ ? std::max(0.002, syncedDelaySec(syncBpm_, f1Decay_, 16.0) - f1AtkSec)
                                  : 0.025 + safePow(f1Decay_, 2.2) * 3.8;
  const double f2AtkSec = 0.001 + safePow(f2Attack_, 2.2) * 2.2;
  const double f2DecSec = f2Sync_ ? std::max(0.002, syncedDelaySec(syncBpm_, f2Decay_, 16.0) - f2AtkSec)
                                  : 0.020 + safePow(f2Decay_, 2.2) * 3.5;
  const double vactrolDecSec = 0.025 + safePow(lpgDecay_, 2.1) * 2.4;
  const double glideTime = glide_ > 0.01 ? (0.004 + safePow(glide_, 2.0) * 0.8) : 0.0004;
  const double glideCoeff = 1.0 - std::exp(-1.0 / (glideTime * sampleRate));
  const double tailAtkCoeff = 1.0 - std::exp(-1.0 / (0.004 * sampleRate));
  const double tailRelCoeff = 1.0 - std::exp(-1.0 / (0.065 * sampleRate));

  const double rndHz = (rndRate_ <= 0.001) ? 0.0 : (0.15 + safePow(rndRate_, 1.9) * 15.85);
  const double rndSlew = rndSmooth_ > 0.01 ? (1.0 - std::exp(-TWO_PI * (0.8 + (1.0 - rndSmooth_) * 35.0) / sampleRate)) : 1.0;

  // Calibrated to match the studio RMS target of the other 15 instruments (wavefolder crest factor is ~+8 dB hotter)
  const double normGain = (polyMode_ == Wc259PolyMode::Unison ? 0.21 : 0.30) * masterVolToGain(masterVol_);
  const double fs2 = sampleRate * 2.0; // 2x oversampled wavefolder core
  // 259 vactrol H AM opto-cell slew (B2590-4A IC35 + C27 220pF hi-freq rolloff)
  const double amRise = 1.0 - std::exp(-1.0 / (0.0007 * fs2));
  const double amFall = 1.0 - std::exp(-1.0 / (0.0032 * fs2));
  const bool droneMode = (lpgOffset_ >= 0.35);

  for (int i = 0; i < numSamples; ++i) {
    // Source of Uncertainty (Random — exact 0.0 when rndRate <= 0.001!)
    double rndSig = 0.0;
    if (rndHz > 0.0) {
      rndPhase_ += rndHz / sampleRate;
      if (rndPhase_ >= 1.0) {
        rndPhase_ -= 1.0;
        rndTarget_ = prng_.nextWhite();
      }
      rndSmoothed_ += (rndTarget_ - rndSmoothed_) * rndSlew;
      rndSig = rndSmoothed_;
    }

    double sumL = 0.0;
    double sumR = 0.0;

    for (size_t vi = 0; vi < voices_.size(); ++vi) {
      auto& v = voices_[vi];
      const bool lpgAlive = (v.lpg.slowCell >= 1e-6 || v.lpg.fastCell >= 1e-6);
      const bool svfAlive = ((std::abs(v.lpg.s1) + std::abs(v.lpg.s2)) >= 1e-6);
      if (!v.active && v.func1.stage == 0 && !lpgAlive && v.tailEnv < 1e-5 && !svfAlive) {
        v.lpg.reset();
        v.tailEnv = 0.0;
        continue;
      }

      v.glidedMidi += (static_cast<double>(v.midi) - v.glidedMidi) * glideCoeff;
      const double f1 = v.func1.process(sampleRate, f1AtkSec, f1DecSec, f1Curve_, f1Loop_, v.active);
      const double f2 = v.func2.process(sampleRate, f2AtkSec, f2DecSec, 0.55, f2Loop_, v.active);

      // Smooth per-voice post-release gate eliminates hard cutoff pops when lpgOffset > 0
      const bool voiceExcited = v.active || v.func1.stage != 0 || v.lpg.fastCell > 2e-4 || v.lpg.slowCell > 2e-4 || droneMode;
      const double tailTarget = voiceExcited ? 1.0 : 0.0;
      v.tailEnv += (tailTarget - v.tailEnv) * (tailTarget > v.tailEnv ? tailAtkCoeff : tailRelCoeff);
      if (!voiceExcited && v.tailEnv < 1e-5) {
        v.tailEnv = 0.0;
      }

      // Decay short vactrol strike impulse
      const double strike = v.strikePulse;
      v.strikePulse *= 0.96;

      const double uniDet = polyMode_ == Wc259PolyMode::Unison ? v.detuneSeed * 0.14 : 0.0;
      const double pitchSemi = v.glidedMidi + envF.pitchOffsetSemis + uniDet + pitchBend_ * 2.0 +
                               f2 * f2ToPitch_ * 12.0 + rndSig * rndToPitch_ * 7.0;
      const double pBaseHz = midiToHz(pitchSemi);

      double mHz = 0.0;
      if (modMode_ == Wc259ModMode::Track) {
        mHz = midiToHz(pitchSemi + modCoarse_ + modFine_);
      } else if (modMode_ == Wc259ModMode::Audio) {
        mHz = midiToHz(60.0 + modCoarse_ + modFine_);
      } else {
        mHz = 0.15 * fastExp2((modCoarse_ + 24.0) * 0.16);
      }

      const double effFm = clamp(fmIndex_ + f2 * f2ToFm_ * 0.75, 0.0, 1.35);
      const double effFold = clamp(foldTimbre_ + f2 * f2ToFold_ * 0.75 + rndSig * rndToFold_ * 0.5, 0.0, 1.0);

      // 2x oversampled Complex Oscillator + Analog Diode Wavefolder
      double foldedOut = 0.0;
      for (int os = 0; os < 2; ++os) {
        v.mPhase += mHz / fs2;
        if (v.mPhase >= 1.0) v.mPhase -= std::floor(v.mPhase);
        double mSig = 0.0;
        switch (modWave_) {
          case 1: mSig = 1.0 - 4.0 * std::abs(std::round(v.mPhase - 0.25) - (v.mPhase - 0.25)); break;
          case 2: mSig = 2.0 * v.mPhase - 1.0; break;
          case 3: mSig = v.mPhase < 0.5 ? 1.0 : -1.0; break;
          default: mSig = std::sin(TWO_PI * v.mPhase); break;
        }

        // True Thru-Zero Linear FM!
        const double instHz = pBaseHz * (1.0 + mSig * effFm * 3.8);
        v.pPhase += instHz / fs2;
        v.pPhase -= std::floor(v.pPhase);

        // Continuous Principal core wave morph: Sine -> Tri -> Saw -> Square
        const double ph = v.pPhase;
        const double wSin = std::sin(TWO_PI * ph);
        const double wTri = 1.0 - 4.0 * std::abs(std::round(ph - 0.25) - (ph - 0.25));
        const double wSaw = 2.0 * ph - 1.0;
        const double wSqr = ph < 0.5 ? 1.0 : -1.0;
        double core = wSin;
        if (waveMorph_ < 0.333) {
          const double t = waveMorph_ * 3.0;
          core = wSin * (1.0 - t) + wTri * t;
        } else if (waveMorph_ < 0.667) {
          const double t = (waveMorph_ - 0.333) * 3.0;
          core = wTri * (1.0 - t) + wSaw * t;
        } else {
          const double t = (waveMorph_ - 0.667) * 3.0;
          core = wSaw * (1.0 - t) + wSqr * t;
        }

        const double dynFold = clamp(effFold + mSig * modToFold_ * 0.45, 0.0, 1.0);
        double sig = analogWavefolder(core, dynFold, foldSymmetry_, isHotMod_);
        if (amAmt_ > 0.005) {
          v.amVactrol += (mSig - v.amVactrol) * (mSig > v.amVactrol ? amRise : amFall);
          const double amMod = 0.65 * v.amVactrol + 0.35 * mSig;
          sig = sig * (1.0 - amAmt_) + (sig * amMod) * amAmt_ * 1.35;
        }
        if (subLevel_ > 0.005) {
          sig += std::sin(PI * ph) * subLevel_ * 0.45;
        }
        foldedOut += sig * 0.5;
      }

      // Vactrol 292 Low-Pass Gate driven by Func 1 + Velocity Strike
      const double lpgCv = clamp((f1 * (0.45 + 0.55 * v.velocity) + strike * 0.85), 0.0, 1.3);
      const double effOffset = lpgOffset_ * v.tailEnv;
      const double vOut = v.lpg.process(foldedOut, lpgCv, effOffset, lpgRes_, vactrolDecSec, lpgSpeed_, lpgMode_, sampleRate) *
                          v.tailEnv * computeVoiceAmpScale(v.velocity);

      if (polyMode_ == Wc259PolyMode::Mono) {
        sumL += vOut;
        sumR += vOut;
      } else {
        const double ang = ((v.pan + 1.0) * PI) * 0.25;
        sumL += vOut * std::cos(ang);
        sumR += vOut * std::sin(ang);
      }
    }

    // Gentle 18 Hz DC blocker (keeps asymmetric wavefolder DC-clean!)
    const double monoDc = (sumL + sumR) * 0.5;
    const double dcOut = monoDc - dcX_ + 0.9975 * dcY_;
    const double dcOff = monoDc - dcOut;
    dcX_ = monoDc;
    dcY_ = dcOut;

    outL[i] += static_cast<float>(safeAudioRail((sumL - dcOff) * normGain));
    outR[i] += static_cast<float>(safeAudioRail((sumR - dcOff) * normGain));
  }
}

} // namespace VibeVolt::Dsp
