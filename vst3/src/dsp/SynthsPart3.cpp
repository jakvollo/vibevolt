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
// 1. Strina V (1974) — Divide-Down String Machine & Vocal Choir Ensemble
// ============================================================================
double StrinaVSynth::FormantBiquad::processBandpass(double x, double freqHz, double q, double sr) noexcept {
  const double fc = clamp(freqHz, 60.0, sr * 0.42);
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
    if (heldCount_ == 0) {
      vibDelayEnv_ = 0.0;
    }
    ++heldCount_;
  }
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
  for (auto& k : keys_) {
    k.held = false;
    k.env = 0.0;
  }
  heldCount_ = 0;
  paraEnv_ = 0.0;
  bassEnv_ = 0.0;
  tailFrames_ = 0;
}

void StrinaVSynth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -1.0, 1.0);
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
  else if (key == "paraphonic") paraphonic_ = value.asBool();
  else if (key == "crescendo") crescendo_ = clamp(value.asNumber(crescendo_), 0.0, 1.0);
  else if (key == "sustain") sustain_ = clamp(value.asNumber(sustain_), 0.0, 1.0);
  else if (key == "brilliance") brilliance_ = clamp(value.asNumber(brilliance_), 0.0, 1.0);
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
  if (heldCount_ > 0 || paraEnv_ > 1e-4 || bassEnv_ > 1e-4 || tailFrames_ > 0) return true;
  for (const auto& k : keys_) {
    if (k.env > 1e-4) return true;
  }
  return false;
}

void StrinaVSynth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (!hasActiveAudio()) return;

  const CircuitEnvFactors envF = computeCircuitEnvFactors(envImpact_, 1.0);
  const double atkSec = 0.004 + safePow(crescendo_, 2.2) * 3.2;
  const double relSec = 0.025 + safePow(sustain_, 2.1) * 4.2;
  const double atkCoeff = 1.0 - std::exp(-1.0 / (atkSec * sampleRate));
  const double relCoeff = 1.0 - std::exp(-1.0 / (relSec * sampleRate));
  const double bassAtkCoeff = 1.0 - std::exp(-1.0 / (0.012 * sampleRate));
  const double bassRelCoeff = 1.0 - std::exp(-1.0 / (std::max(0.06, relSec * 0.6) * sampleRate));

  const double vibHz = (vibRate_ <= 0.001) ? 0.0 : (0.15 + safePow(vibRate_, 1.8) * 11.85);
  const double vibDelaySec = 0.01 + safePow(vibDelay_, 2.0) * 2.2;
  const double vibDelayInc = 1.0 / (vibDelaySec * sampleRate);

  // Top-Octave-Generator base frequencies (MIDI 96..107 = C7..B7)
  // Note: divide-down dividers produce sub-octaves by exact bit shifts / phase wrapping!
  double togFreqs[12];
  for (int n = 0; n < 12; ++n) {
    togFreqs[n] = midiToHz(96.0 + static_cast<double>(n) + envF.pitchOffsetSemis);
  }

  // Tone shaping coefficients
  const double brilHz = clamp((650.0 + safePow(brilliance_, 2.2) * (isVp33v_ ? 14500.0 : 11500.0)) * envF.cutoffMult, 250.0, sampleRate * 0.44);
  const double strLpCoeff = 1.0 - std::exp((-TWO_PI * brilHz) / sampleRate);
  const double strHpCoeff = 1.0 - std::exp((-TWO_PI * 145.0) / sampleRate);
  const double hornLpCoeff = 1.0 - std::exp((-TWO_PI * 1350.0) / sampleRate);
  const double bassLpCoeff = 1.0 - std::exp((-TWO_PI * 720.0) / sampleRate);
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
  const double bbdLpCoeff = 1.0 - std::exp((-TWO_PI * (isVp33v_ ? 9800.0 : 8200.0)) / sampleRate);

  // Triple-BBD 3-phase 120-degree dual-LFO rates (0.62 Hz slow + 5.95 Hz fast classic 1974 string ensemble)
  const double rateScale = 0.45 + ensRate_ * 1.35;
  const double slowInc = (TWO_PI * 0.62 * rateScale) / sampleRate;
  const double fastInc = (TWO_PI * 5.95 * rateScale) / sampleRate;
  const double ensCenterMs = ensembleMode_ == 3 ? 6.2 : 5.4;
  const double ensSlowMs = (ensembleMode_ == 2 ? 1.85 : (ensembleMode_ == 3 ? 2.1 : 1.45)) * ensDepth_;
  const double ensFastMs = (ensembleMode_ == 3 ? 0.52 : 0.36) * ensDepth_;
  constexpr int bbdMask = BBD_LEN - 1;

  // 6-stage phaser
  const double phRateHz = 0.08 + safePow(phaserRate_, 2.0) * 3.8;
  const double phInc = (TWO_PI * phRateHz) / sampleRate;

  const double mGain = masterVolToGain(masterVol_) * 0.85;
  bool anyActiveKey = false;

  // Pre-collect active key indices (fast inner loop)
  int activeIdx[NUM_KEYS];
  int activeCount = 0;
  for (int k = 0; k < NUM_KEYS; ++k) {
    if (keys_[static_cast<size_t>(k)].held || keys_[static_cast<size_t>(k)].env > 1e-4) {
      activeIdx[activeCount++] = k;
    }
  }

  for (int i = 0; i < numSamples; ++i) {
    // Vibrato LFO (zero when vibHz == 0)
    if (heldCount_ > 0) vibDelayEnv_ = std::min(1.0, vibDelayEnv_ + vibDelayInc);
    const double effVibDepth = (vibDepth_ + modWheel_ * 0.65) * vibDelayEnv_;
    const double vibSig = (vibHz > 0.0 && effVibDepth > 0.001) ? vibLfo_.process(vibHz, sampleRate, LfoShape::Sine) : 0.0;
    const double pitchMult = fastExp2((pitchBend_ * 2.0 + vibSig * effVibDepth * 0.42) * (1.0 / 12.0));

    // Paraphonic global gate envelopes
    const double paraTarget = heldCount_ > 0 ? 1.0 : 0.0;
    paraEnv_ += (paraTarget - paraEnv_) * (paraTarget > paraEnv_ ? atkCoeff : relCoeff);
    bassEnv_ += (paraTarget - bassEnv_) * (paraTarget > bassEnv_ ? bassAtkCoeff : bassRelCoeff);

    // Advance 12 Top-Octave-Generator phases (phase-locked divide-down!)
    for (int n = 0; n < 12; ++n) {
      double dSemi = 0.0;
      if (envF.driftMult > 0.0) {
        togDriftPhase_[static_cast<size_t>(n)] += (TWO_PI * (0.11 + n * 0.017)) / sampleRate;
        if (togDriftPhase_[static_cast<size_t>(n)] >= TWO_PI) togDriftPhase_[static_cast<size_t>(n)] -= TWO_PI;
        dSemi = std::sin(togDriftPhase_[static_cast<size_t>(n)]) * 0.045 * envF.driftMult;
      }
      const double f = togFreqs[n] * pitchMult * (dSemi != 0.0 ? fastExp2(dSemi / 12.0) : 1.0);
      double ph = togPhase_[static_cast<size_t>(n)] + f / sampleRate;
      if (ph >= 16.0) ph -= 16.0; // modulo 16 preserves phase across 4 octaves of division!
      togPhase_[static_cast<size_t>(n)] = ph;
    }

    double sumBass = 0.0;
    double sumStrings = 0.0;
    double sumHorn = 0.0;
    double sumChoir = 0.0;

    for (int a = 0; a < activeCount; ++a) {
      const int kIdx = activeIdx[a];
      auto& ks = keys_[static_cast<size_t>(kIdx)];
      const double tgt = ks.held ? 1.0 : 0.0;
      ks.env += (tgt - ks.env) * (tgt > ks.env ? atkCoeff : relCoeff);
      const double kEnv = paraphonic_ ? (ks.held ? paraEnv_ : ks.env * paraEnv_) : ks.env;
      if (kEnv <= 1e-4) continue;
      anyActiveKey = true;

      const int midi = BASE_MIDI + kIdx;
      const int pitchClass = midi % 12;
      const int octDown = std::max(0, 8 - (midi / 12)); // C7 (96) -> octDown 0, C2 (36) -> octDown 5
      const double divScale = 1.0 / static_cast<double>(1u << std::min(octDown, 6));

      // Derive phase-coherent divide-down sawtooths at 16', 8', 4' from master TOG phase
      const double basePh = togPhase_[static_cast<size_t>(pitchClass)] * divScale;
      const double ph8 = basePh - std::floor(basePh);
      const double ph4 = (basePh * 2.0) - std::floor(basePh * 2.0);
      const double ph16 = (basePh * 0.5) - std::floor(basePh * 0.5);

      const double saw8 = 2.0 * ph8 - 1.0;
      const double saw4 = 2.0 * ph4 - 1.0;
      const double saw16 = 2.0 * ph16 - 1.0;
      // Narrow bright pulse-saw for Trumpet/Violin nasal bite
      const double bright8 = saw8 - 0.55 * (ph8 < 0.25 ? 1.0 : -1.0);

      // Lower 2 octaves feed Contra Bass & Cello stops (authentic 1974 lower split range <= C4)
      if (midi <= 60) {
        const double bEnv = paraphonic_ ? bassEnv_ * (ks.held ? 1.0 : ks.env) : ks.env;
        sumBass += (saw16 * contraLevel_ * 0.65 + saw8 * celloLevel_ * 0.55) * bEnv;
      }

      // Upper String registrations
      const double strSig =
          saw8 * violaLevel_ * 0.45 +
          saw4 * violinLevel_ * 0.42 +
          bright8 * trumpetLevel_ * 0.36;
      sumStrings += strSig * kEnv;
      sumHorn += saw16 * hornLevel_ * 0.48 * kEnv;

      if (choirLevel_ > 0.005) {
        // Rich sawtooth chorus source (Male 8' + Female 4') for vocal formant bank
        sumChoir += (saw8 * 0.65 + saw4 * 0.45) * kEnv;
      }
    }

    // Filter string, horn, bass & choir buses
    const double normVoices = 0.24;
    strLpState_ += (sumStrings * normVoices - strLpState_) * strLpCoeff;
    strHpState_ += (strLpState_ - strHpState_) * strHpCoeff;
    const double cleanStr = strLpState_ - strHpState_;

    hornLpState_ += (sumHorn * normVoices - hornLpState_) * hornLpCoeff;
    bassLpState_ += (sumBass * normVoices * bassLevel_ - bassLpState_) * bassLpCoeff;

    double choirOut = 0.0;
    if (choirLevel_ > 0.005) {
      const double cIn = sumChoir * normVoices * (isVp33v_ ? 1.45 : 1.15);
      const double f1 = choirFormants_[0].processBandpass(cIn, f1Hz, 5.8, sampleRate) * 1.35;
      const double f2 = choirFormants_[1].processBandpass(cIn, f2Hz, 7.5, sampleRate) * 1.15;
      const double f3 = choirFormants_[2].processBandpass(cIn, f3Hz, 9.2, sampleRate) * 0.72;
      choirLp_ += ((f1 + f2 + f3) * choirLevel_ - choirLp_) * choirLpCoeff;
      choirOut = choirLp_;
    }

    const double ensembleIn = cleanStr + hornLpState_ + choirOut;

    // Triple-BBD 3-Phase 120-Degree Dual-LFO Stereo Ensemble Chorus!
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
        // 2-pole BBD reconstruction LPF
        bbdLp1_[static_cast<size_t>(c)] += (raw - bbdLp1_[static_cast<size_t>(c)]) * bbdLpCoeff;
        bbdLp2_[static_cast<size_t>(c)] += (bbdLp1_[static_cast<size_t>(c)] - bbdLp2_[static_cast<size_t>(c)]) * bbdLpCoeff;
        taps[c] = bbdLp2_[static_cast<size_t>(c)];
      }
      bbdWrite_ = (bbdWrite_ + 1) & bbdMask;

      // Classic L / Center / R 3-phase stereo spread
      const double w = clamp(stereoWidth_, 0.0, 1.0);
      const double monoSum = (taps[0] + taps[1] + taps[2]) * 0.36;
      const double wideL = taps[0] * 0.62 + taps[1] * 0.38 + taps[2] * 0.14;
      const double wideR = taps[2] * 0.62 + taps[1] * 0.38 + taps[0] * 0.14;
      const double dryMix = ensembleMode_ == 1 ? 0.28 : 0.15;
      wetL = ensembleIn * dryMix + (monoSum * (1.0 - w) + wideL * w) * 0.92;
      wetR = ensembleIn * dryMix + (monoSum * (1.0 - w) + wideR * w) * 0.92;
    }

    // Bass stays tight and centered beneath the lush BBD strings (classic 1974 topology)
    double sigL = wetL + bassLpState_ * 0.85;
    double sigR = wetR + bassLpState_ * 0.85;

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

    outL[i] += static_cast<float>(softLimit(sigL * mGain));
    outR[i] += static_cast<float>(softLimit(sigR * mGain));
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
  const double bias = (symmetry - 0.5) * 1.45;
  const double stages = hot7Stage ? 7.0 : 5.0;
  const double g = 1.0 + drive * (stages * 1.35);
  double s = x * g + bias;
  // Smooth continuous sinusoidal/diode folding cascade (zero harsh digital corners!)
  const double folded = std::sin(s * (PI * 0.5)) * 0.72 + std::sin(s * PI) * 0.22;
  // Blend cleanly from pure core wave at drive=0 into full analog wavefolder
  const double wet = clamp(drive * 1.25, 0.0, 1.0);
  const double dry = fastTanh(x);
  return dry * (1.0 - wet) + fastTanh(folded * 1.32) * wet;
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
        v.func1.trigger();
        v.func2.trigger();
      }
    }
    for (int i = count; i < 4; ++i) {
      voices_[static_cast<size_t>(i)].active = false;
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
      if (!v.active && v.lpg.slowCell < 1e-3) { target = &v; break; }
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
    v.func1.reset();
    v.func2.reset();
    v.lpg.reset();
  }
}

void West259Synth::setPitchBend(double norm) { pitchBend_ = clamp(norm, -1.0, 1.0); }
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
  if (lpgOffset_ > 0.03) {
    for (const auto& v : voices_) {
      if (v.active || v.lpg.slowCell > 1e-6 || v.lpg.fastCell > 1e-6) return true;
    }
  }
  for (const auto& v : voices_) {
    if (v.active || v.func1.stage != 0 || (f1Loop_ && v.lpg.slowCell > 1e-6) ||
        v.lpg.slowCell > 1e-6 || v.lpg.fastCell > 1e-6) {
      return true;
    }
  }
  return false;
}

void West259Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (!hasActiveAudio()) return;

  const CircuitEnvFactors envF = computeCircuitEnvFactors(envImpact_, 1.0);
  const double f1AtkSec = 0.001 + safePow(f1Attack_, 2.2) * 2.2;
  const double f1DecSec = 0.025 + safePow(f1Decay_, 2.2) * 3.8;
  const double f2AtkSec = 0.001 + safePow(f2Attack_, 2.2) * 2.2;
  const double f2DecSec = 0.020 + safePow(f2Decay_, 2.2) * 3.5;
  const double vactrolDecSec = 0.025 + safePow(lpgDecay_, 2.1) * 2.4;
  const double glideTime = glide_ > 0.01 ? (0.004 + safePow(glide_, 2.0) * 0.8) : 0.0004;
  const double glideCoeff = 1.0 - std::exp(-1.0 / (glideTime * sampleRate));

  const double rndHz = (rndRate_ <= 0.001) ? 0.0 : (0.15 + safePow(rndRate_, 1.9) * 15.85);
  const double rndSlew = rndSmooth_ > 0.01 ? (1.0 - std::exp(-TWO_PI * (0.8 + (1.0 - rndSmooth_) * 35.0) / sampleRate)) : 1.0;

  const double normGain = (polyMode_ == Wc259PolyMode::Unison ? 0.42 : 0.72) * masterVolToGain(masterVol_);
  const double fs2 = sampleRate * 2.0; // 2x oversampled wavefolder core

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
      if (!v.active && v.func1.stage == 0 && v.lpg.slowCell < 1e-6 && v.lpg.fastCell < 1e-6) continue;

      v.glidedMidi += (static_cast<double>(v.midi) - v.glidedMidi) * glideCoeff;
      const double f1 = v.func1.process(sampleRate, f1AtkSec, f1DecSec, f1Curve_, f1Loop_, v.active);
      const double f2 = v.func2.process(sampleRate, f2AtkSec, f2DecSec, 0.55, f2Loop_, v.active);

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

      const double effFm = clamp(fmIndex_ + f2 * f2ToFm_ * 0.75 + modWheel_ * 0.45, 0.0, 1.35);
      const double effFold = clamp(foldTimbre_ + f2 * f2ToFold_ * 0.75 + rndSig * rndToFold_ * 0.5 + modWheel_ * 0.35, 0.0, 1.0);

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
          sig = sig * (1.0 - amAmt_) + (sig * mSig) * amAmt_ * 1.35;
        }
        if (subLevel_ > 0.005) {
          sig += std::sin(PI * ph) * subLevel_ * 0.45;
        }
        foldedOut += sig * 0.5;
      }

      // Vactrol 292 Low-Pass Gate driven by Func 1 + Velocity Strike
      const double lpgCv = clamp((f1 * (0.45 + 0.55 * v.velocity) + strike * 0.85), 0.0, 1.3);
      const double vOut = v.lpg.process(foldedOut, lpgCv, lpgOffset_, lpgRes_, vactrolDecSec, lpgSpeed_, lpgMode_, sampleRate);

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

    outL[i] += static_cast<float>(softLimit((sumL - dcOff) * normGain));
    outR[i] += static_cast<float>(softLimit((sumR - dcOff) * normGain));
  }
}

} // namespace VibeVolt::Dsp
