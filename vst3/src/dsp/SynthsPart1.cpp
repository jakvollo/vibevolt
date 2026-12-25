#include "SynthsPart1.h"

namespace VibeVolt::Dsp {

namespace {

inline constexpr std::array<WaveShape, 6> kModelVWaveMap = {
    WaveShape::Tri,
    WaveShape::Shark,
    WaveShape::Saw,
    WaveShape::Square,
    WaveShape::WidePulse,
    WaveShape::Pulse};

inline constexpr std::array<WaveShape, 6> kModelVWaveMapOsc3 = {
    WaveShape::Tri,
    WaveShape::RevSaw,
    WaveShape::Saw,
    WaveShape::Square,
    WaveShape::WidePulse,
    WaveShape::Pulse};

inline constexpr std::array<WaveShape, 4> kMvs20Vco1Waves = {
    WaveShape::Tri,
    WaveShape::Saw,
    WaveShape::Pulse,
    WaveShape::Tri};

inline constexpr std::array<WaveShape, 4> kMvs20Vco2Waves = {
    WaveShape::Saw,
    WaveShape::Square,
    WaveShape::WidePulse,
    WaveShape::Square};

// Fixed per-voice positions, ordered centre-out: the allocator fills low voices
// first, so single notes stay near the middle and only chords spread wide.
inline constexpr std::array<double, 16> kVxaVoicePans = {
    -0.12, 0.12, -0.32, 0.32, -0.58, 0.58, -0.85, 0.85,
    -0.25, 0.25, -0.48, 0.48, -0.78, 0.78, -0.9,  0.9};

inline constexpr std::array<double, 8> kVxaCutoffOffsets = {
    0.025, -0.02, 0.015, -0.028, 0.01, -0.015, 0.022, -0.018};

bool paramEquals(const ParamVal& value, std::string_view target) {
  if (value.kind == ParamVal::Kind::String) {
    return value.str == target;
  }
  return value.asString() == target;
}

double parseModelVRangeMult(const ParamVal& value) {
  if (value.kind == ParamVal::Kind::String) {
    if (value.str == "32") return 0.25;
    if (value.str == "16") return 0.5;
    if (value.str == "8") return 1.0;
    if (value.str == "4") return 2.0;
    if (value.str == "2") return 4.0;
    if (value.str == "LO") return 0.03125;
    return 1.0;
  }
  if (value.kind == ParamVal::Kind::Number && std::isfinite(value.num)) {
    const int r = static_cast<int>(std::llround(value.num));
    if (r == 32) return 0.25;
    if (r == 16) return 0.5;
    if (r == 8) return 1.0;
    if (r == 4) return 2.0;
    if (r == 2) return 4.0;
  }
  return 1.0;
}

double parseShLolRangeMult(const ParamVal& value) {
  if (value.kind == ParamVal::Kind::String) {
    if (value.str == "16") return 0.5;
    if (value.str == "4") return 2.0;
    if (value.str == "2") return 4.0;
    return 1.0;
  }
  if (value.kind == ParamVal::Kind::Number && std::isfinite(value.num)) {
    const int r = static_cast<int>(std::llround(value.num));
    if (r == 16) return 0.5;
    if (r == 4) return 2.0;
    if (r == 2) return 4.0;
  }
  return 1.0;
}

double parseMvs20ScaleMult(const ParamVal& value) {
  if (value.kind == ParamVal::Kind::String) {
    if (value.str == "32") return 0.25;
    if (value.str == "16") return 0.5;
    if (value.str == "8") return 1.0;
    if (value.str == "4") return 2.0;
    if (value.str == "2") return 4.0;
    return 1.0;
  }
  if (value.kind == ParamVal::Kind::Number && std::isfinite(value.num)) {
    const int r = static_cast<int>(std::llround(value.num));
    if (r == 32) return 0.25;
    if (r == 16) return 0.5;
    if (r == 8) return 1.0;
    if (r == 4) return 2.0;
    if (r == 2) return 4.0;
  }
  return 1.0;
}

double parseVunoRangeMult(const ParamVal& value) {
  if (value.kind == ParamVal::Kind::String) {
    if (value.str == "16") return 0.5;
    if (value.str == "4") return 2.0;
    return 1.0;
  }
  if (value.kind == ParamVal::Kind::Number && std::isfinite(value.num)) {
    const int r = static_cast<int>(std::llround(value.num));
    if (r == 16) return 0.5;
    if (r == 4) return 2.0;
  }
  return 1.0;
}

LfoShape parseLfoShape(const ParamVal& value) {
  const std::string_view sv = (value.kind == ParamVal::Kind::String) ? std::string_view(value.str) : std::string_view();
  if (value.kind == ParamVal::Kind::String) {
    if (sv == "sine") return LfoShape::Sine;
    if (sv == "tri") return LfoShape::Tri;
    if (sv == "saw") return LfoShape::Saw;
    if (sv == "rev_saw") return LfoShape::RevSaw;
    if (sv == "square") return LfoShape::Square;
    return LfoShape::Sh;
  }
  const std::string s = value.asString();
  if (s == "sine") return LfoShape::Sine;
  if (s == "tri") return LfoShape::Tri;
  if (s == "saw") return LfoShape::Saw;
  if (s == "rev_saw") return LfoShape::RevSaw;
  if (s == "square") return LfoShape::Square;
  return LfoShape::Sh;
}

void removeFromStack(std::array<int, 128>& stack, int& count, int midi) noexcept {
  for (int i = 0; i < count; ++i) {
    if (stack[static_cast<size_t>(i)] == midi) {
      for (int j = i + 1; j < count; ++j) {
        stack[static_cast<size_t>(j - 1)] = stack[static_cast<size_t>(j)];
      }
      --count;
      return;
    }
  }
}

void pushToStack(std::array<int, 128>& stack, int& count, int midi) noexcept {
  if (count >= 128) {
    for (int i = 1; i < 128; ++i) {
      stack[static_cast<size_t>(i - 1)] = stack[static_cast<size_t>(i)];
    }
    count = 127;
  }
  stack[static_cast<size_t>(count++)] = midi;
}

} // namespace

// ============================================================================
// 1. MOO-D (1970)
// ============================================================================

void ModelVSynth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void ModelVSynth::noteOn(int midi, double velocity) {
  noteVel_ = clamp(velocity, 0.0, 1.0);
  removeFromStack(noteStack_, noteStackCount_, midi);
  const bool wasEmpty = (noteStackCount_ == 0);
  pushToStack(noteStack_, noteStackCount_, midi);
  currentMidi_ = midi;
  if (wasEmpty) {
    glidedMidi_ = glideOn_ ? glidedMidi_ : static_cast<double>(midi);
    filterEnv_.trigger();
    loudEnv_.trigger();
  }
}

void ModelVSynth::noteOff(int midi) {
  removeFromStack(noteStack_, noteStackCount_, midi);
  if (noteStackCount_ > 0) {
    currentMidi_ = noteStack_[static_cast<size_t>(noteStackCount_ - 1)];
    if (loudEnv_.stage == EnvStage::Idle) {
      filterEnv_.trigger();
      loudEnv_.trigger();
    }
  } else {
    filterEnv_.release();
    loudEnv_.release();
  }
}

void ModelVSynth::allNotesOff() {
  noteStackCount_ = 0;
  filterEnv_.reset();
  loudEnv_.reset();
}

void ModelVSynth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void ModelVSynth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void ModelVSynth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isRev1_ = paramEquals(value, "rev1_discrete");
  else if (key == "tune") tune_ = value.asNumber(tune_);
  else if (key == "glide") glide_ = value.asNumber(glide_);
  else if (key == "glideOn") glideOn_ = value.asBool();
  else if (key == "modMix") modMix_ = value.asNumber(modMix_);
  else if (key == "oscModOn") oscModOn_ = value.asBool();
  else if (key == "filterModOn") filterModOn_ = value.asBool();
  else if (key == "osc3Control") osc3Control_ = value.asBool();
  else if (key == "osc1Range") osc1RangeMult_ = parseModelVRangeMult(value);
  else if (key == "osc1Wave") osc1Wave_ = value.asNumber(osc1Wave_);
  else if (key == "osc1On") osc1On_ = value.asBool();
  else if (key == "osc1Vol") osc1Vol_ = value.asNumber(osc1Vol_);
  else if (key == "osc2Range") osc2RangeMult_ = parseModelVRangeMult(value);
  else if (key == "osc2Detune") osc2Detune_ = value.asNumber(osc2Detune_);
  else if (key == "osc2Wave") osc2Wave_ = value.asNumber(osc2Wave_);
  else if (key == "osc2On") osc2On_ = value.asBool();
  else if (key == "osc2Vol") osc2Vol_ = value.asNumber(osc2Vol_);
  else if (key == "osc3Range") osc3RangeMult_ = parseModelVRangeMult(value);
  else if (key == "osc3Detune") osc3Detune_ = value.asNumber(osc3Detune_);
  else if (key == "osc3Wave") osc3Wave_ = value.asNumber(osc3Wave_);
  else if (key == "osc3On") osc3On_ = value.asBool();
  else if (key == "osc3Vol") osc3Vol_ = value.asNumber(osc3Vol_);
  else if (key == "noiseType") noiseIsWhite_ = paramEquals(value, "white");
  else if (key == "noiseOn") noiseOn_ = value.asBool();
  else if (key == "noiseVol") noiseVol_ = value.asNumber(noiseVol_);
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "emphasis") emphasis_ = value.asNumber(emphasis_);
  else if (key == "contourAmt") contourAmt_ = value.asNumber(contourAmt_);
  else if (key == "kbdCtrl1") kbdCtrl1_ = value.asBool();
  else if (key == "kbdCtrl2") kbdCtrl2_ = value.asBool();
  else if (key == "fltAttack") fltAttack_ = value.asNumber(fltAttack_);
  else if (key == "fltDecay") fltDecay_ = value.asNumber(fltDecay_);
  else if (key == "fltSustain") fltSustain_ = value.asNumber(fltSustain_);
  else if (key == "ampAttack") ampAttack_ = value.asNumber(ampAttack_);
  else if (key == "ampDecay") ampDecay_ = value.asNumber(ampDecay_);
  else if (key == "ampSustain") ampSustain_ = value.asNumber(ampSustain_);
  else if (key == "decaySwitch") decaySwitch_ = value.asBool();
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
  else if (key == "a440On") a440On_ = value.asBool();
}

bool ModelVSynth::hasActiveAudio() const {
  return a440On_ || a440Gain_ > 0.0 ||
         loudEnv_.stage != EnvStage::Idle ||
         filterEnv_.stage != EnvStage::Idle ||
         emphasis_ > 0.84;
}

void ModelVSynth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || !outL || !outR || !(sampleRate > 0.0)) return;

  const bool isRev1 = isRev1_;
  const double vcoSens = isRev1 ? 1.15 : 0.28;
  const CircuitEnvFactors env1 = computeCircuitEnvFactors(envImpact_, vcoSens, 0.9, -0.45);
  const CircuitEnvFactors env2 = computeCircuitEnvFactors(envImpact_, vcoSens, 0.9, 0.55);
  const CircuitEnvFactors env3 = computeCircuitEnvFactors(envImpact_, vcoSens, 0.9, -0.15);

  const double drift1 = (isRev1 ? 0.85 : 0.2) * env1.driftMult;
  const double drift2 = (isRev1 ? 0.95 : 0.22) * env2.driftMult;
  const double drift3 = (isRev1 ? 0.9 : 0.2) * env3.driftMult;

  const double glideTime = glideOn_ ? 0.002 + std::pow(std::max(0.0, glide_), 2.2) * 1.4 : 0.001;
  const double glideCoeff = 1.0 - std::exp(-1.0 / (glideTime * sampleRate));

  const int w1Idx = static_cast<int>(clamp(std::floor(osc1Wave_ + 0.5), 0.0, 5.0));
  const int w2Idx = static_cast<int>(clamp(std::floor(osc2Wave_ + 0.5), 0.0, 5.0));
  const int w3Idx = static_cast<int>(clamp(std::floor(osc3Wave_ + 0.5), 0.0, 5.0));
  const WaveShape w1 = kModelVWaveMap[static_cast<size_t>(w1Idx)];
  const WaveShape w2 = kModelVWaveMap[static_cast<size_t>(w2Idx)];
  const WaveShape w3 = kModelVWaveMapOsc3[static_cast<size_t>(w3Idx)];

  const double m1 = osc1RangeMult_;
  const double m2 = osc2RangeMult_;
  const double m3 = osc3RangeMult_;

  const double fltRel = decaySwitch_ ? fltDecay_ : 0.015;
  const double ampRel = decaySwitch_ ? ampDecay_ : 0.015;
  const double effEmphasis = clamp(emphasis_ * env1.resMult, 0.0, 1.0);

  const double tMult = env1.envTimeMult;
  const double fAtkSec = (0.002 + std::pow(std::max(0.0, fltAttack_), 2.5) * 4.5) * tMult;
  const double fDecSec = (0.005 + std::pow(std::max(0.0, fltDecay_), 2.5) * 6.0) * tMult;
  const double fRelSec = (0.005 + std::pow(std::max(0.0, fltRel), 2.5) * 6.0) * tMult;
  const double aAtkSec = (0.002 + std::pow(std::max(0.0, ampAttack_), 2.5) * 4.0) * tMult;
  const double aDecSec = (0.006 + std::pow(std::max(0.0, ampDecay_), 2.5) * 6.0) * tMult;
  const double aRelSec = (0.006 + std::pow(std::max(0.0, ampRel), 2.5) * 6.0) * tMult;

  const double kbdTrack = (kbdCtrl1_ ? 0.333 : 0.0) + (kbdCtrl2_ ? 0.667 : 0.0);
  const double baseCutHz = 18.0 * std::pow(950.0, clamp(cutoff_, 0.0, 1.0)) * env1.cutoffMult;
  const double a440Dt = 440.0 / sampleRate;
  const double a440Ramp = 1.0 / (0.005 * sampleRate);
  const double humDt = 50.0 / sampleRate;

  for (int i = 0; i < numSamples; ++i) {
    glidedMidi_ += (static_cast<double>(currentMidi_) - glidedMidi_) * glideCoeff;
    const double baseMidi = glidedMidi_ + tune_ + pitchBend_ * 2.0;

    const double nSample = noiseIsWhite_ ? noise_.nextWhite() : noise_.nextPink();

    const double osc3BaseHz = osc3Control_
                                  ? midiToHz(baseMidi + osc3Detune_ + env3.pitchOffsetSemis) * m3
                                  : midiToHz(48.0 + osc3Detune_ + env3.pitchOffsetSemis) * m3;
    const double o3 = vco3_.processSample(osc3BaseHz, sampleRate, w3, 0.15, drift3);

    const double modSig = (o3 * (1.0 - modMix_) + nSample * modMix_) * modWheel_;
    const double oscPitchMod = oscModOn_ ? fastExp2(modSig * 0.5) : 1.0;

    const double o1 = vco1_.processSample(
        midiToHz(baseMidi + env1.pitchOffsetSemis) * m1 * oscPitchMod,
        sampleRate,
        w1,
        0.14,
        drift1);
    const double o2 = vco2_.processSample(
        midiToHz(baseMidi + osc2Detune_ + env2.pitchOffsetSemis) * m2 * oscPitchMod,
        sampleRate,
        w2,
        0.16,
        drift2);

    // CP3 Mixer: linear & articulate at <=0.58, smoothly blending into warm transistor asymmetric compression >0.58
    double mix = 0.0;
    if (osc1On_) mix += o1 * osc1Vol_ * 0.36;
    if (osc2On_) mix += o2 * osc2Vol_ * 0.36;
    if (osc3On_) mix += o3 * osc3Vol_ * 0.36;
    if (noiseOn_) mix += nSample * noiseVol_ * 0.38;

    const double absMix = std::abs(mix);
    const double cpBlend = clamp((absMix - 0.58) / 0.14, 0.0, 1.0);
    const double over = std::max(0.0, absMix - 0.58);
    const double cpDrive = 1.0 + over * (isRev1 ? 1.3 : 0.9);
    const double satMix = asymSat(mix * cpDrive, isRev1 ? 1.2 : 1.05);
    const double preFilter = cpBlend > 0.0 ? mix + (satMix - mix) * cpBlend : mix;

    const double fEnv = filterEnv_.process(sampleRate, fAtkSec, fDecSec, fltSustain_, fRelSec);
    const double aEnv = loudEnv_.process(sampleRate, aAtkSec, aDecSec, ampSustain_, aRelSec);

    const double kbdOffsetOct = ((glidedMidi_ - 48.0) / 12.0) * kbdTrack;
    const double fltModOct = filterModOn_ ? modSig * 2.5 : 0.0;
    const double envOct = fEnv * contourAmt_ * 5.2;

    const double finalCutHz = baseCutHz * fastExp2(kbdOffsetOct + envOct + fltModOct);

    const double filtered = filter_.process(preFilter, finalCutHz, effEmphasis, sampleRate);

    double hum = 0.0;
    if (env1.humLevel > 0.0) {
      humPhase_ = wrap01(humPhase_ + humDt);
      hum = std::sin(humPhase_ * TWO_PI) * env1.humLevel;
    }

    double output = filtered * aEnv * computeVoiceAmpScale(noteVel_) + hum;
    // Model D drawing 1429 places the reference after the note VCA, before output level.
    if (a440On_ || a440Gain_ > 0.0) {
      a440Gain_ = clamp(a440Gain_ + (a440On_ ? a440Ramp : -a440Ramp), 0.0, 1.0);
      a440Phase_ = wrap01(a440Phase_ + a440Dt);
      output += std::sin(a440Phase_ * TWO_PI) * 0.25 * a440Gain_;
    }
    const double vca = safeAudioRail(output * masterVolToGain(masterVol_) * 0.92);
    outL[i] = static_cast<float>(static_cast<double>(outL[i]) + vca);
    outR[i] = static_cast<float>(static_cast<double>(outR[i]) + vca);
  }
}

// ============================================================================
// 2. SH-LOL (1982)
// ============================================================================

void ShLolSynth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void ShLolSynth::noteOn(int midi, double velocity) {
  noteVel_ = clamp(velocity, 0.0, 1.0);
  removeFromStack(noteStack_, noteStackCount_, midi);
  const bool wasEmpty = (noteStackCount_ == 0);
  pushToStack(noteStack_, noteStackCount_, midi);
  currentMidi_ = midi;
  if (wasEmpty || arpMode_ == ArpMode::Off) {
    env_.trigger();
  }
}

void ShLolSynth::noteOff(int midi) {
  removeFromStack(noteStack_, noteStackCount_, midi);
  if (noteStackCount_ > 0) {
    currentMidi_ = noteStack_[static_cast<size_t>(noteStackCount_ - 1)];
  } else if (!seqPlaying_) {
    env_.release();
  }
}

void ShLolSynth::allNotesOff() {
  noteStackCount_ = 0;
  env_.reset();
  seqPlaying_ = false;
}

void ShLolSynth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void ShLolSynth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void ShLolSynth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isNova_ = paramEquals(value, "nova_mod");
  else if (key == "range") rangeMult_ = parseShLolRangeMult(value);
  else if (key == "tune") tune_ = value.asNumber(tune_);
  else if (key == "portamento") portamento_ = value.asNumber(portamento_);
  else if (key == "lfoRate") lfoRate_ = value.asNumber(lfoRate_);
  else if (key == "lfoSync") lfoSync_ = value.asBool();
  else if (key == "lfoShape") lfoShape_ = parseLfoShape(value);
  else if (key == "vcoMod") vcoMod_ = value.asNumber(vcoMod_);
  else if (key == "pwmAmt") pwmAmt_ = value.asNumber(pwmAmt_);
  else if (key == "pwmSource") {
    if (paramEquals(value, "man")) pwmSource_ = PwmSource::Man;
    else if (paramEquals(value, "lfo")) pwmSource_ = PwmSource::Lfo;
    else pwmSource_ = PwmSource::Env;
  } else if (key == "sawLevel") sawLevel_ = value.asNumber(sawLevel_);
  else if (key == "pulseLevel") pulseLevel_ = value.asNumber(pulseLevel_);
  else if (key == "subLevel") subLevel_ = value.asNumber(subLevel_);
  else if (key == "subMode") {
    if (paramEquals(value, "1oct")) subMode_ = SubMode::OneOct;
    else if (paramEquals(value, "2oct_pulse")) subMode_ = SubMode::TwoOctPulse;
    else subMode_ = SubMode::TwoOctSq;
  } else if (key == "noiseLevel") noiseLevel_ = value.asNumber(noiseLevel_);
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "envAmt") envAmt_ = value.asNumber(envAmt_);
  else if (key == "modAmt") modAmt_ = value.asNumber(modAmt_);
  else if (key == "kbdTrack") kbdTrack_ = value.asNumber(kbdTrack_);
  else if (key == "vcaMode") {
    vcaMode_ = paramEquals(value, "gate") ? VcaMode::Gate : VcaMode::Env;
  } else if (key == "attack") attack_ = value.asNumber(attack_);
  else if (key == "decay") decay_ = value.asNumber(decay_);
  else if (key == "sustain") sustain_ = value.asNumber(sustain_);
  else if (key == "release") release_ = value.asNumber(release_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
  else if (key == "arpMode") {
    if (paramEquals(value, "off")) arpMode_ = ArpMode::Off;
    else if (paramEquals(value, "up")) arpMode_ = ArpMode::Up;
    else if (paramEquals(value, "down")) arpMode_ = ArpMode::Down;
    else arpMode_ = ArpMode::UpDown;
  } else if (key == "bpm") {
    bpm_ = clamp(value.asNumber(bpm_), 40.0, 240.0);
  } else if (key == "seqPlaying") {
    seqPlaying_ = value.asBool();
    if (seqPlaying_) {
      stepIdx_ = 0;
      stepSamples_ = 0.0;
      hasTriggeredStep_ = false;
      chain_.resetBarProgress();
    } else {
      hasTriggeredStep_ = false;
      seqGate_ = false;
      env_.release();
    }
  }
}

int ShLolSynth::getCurrentStep() const {
  if (!seqPlaying_ || !hasTriggeredStep_) return -1;
  return repeatActive_ ? (lastAudibleStep_ & 15) : static_cast<int>(static_cast<unsigned int>(stepIdx_ - 1) & 15u);
}

void ShLolSynth::setPatternChainSlotNotes(int slotIdx, const std::array<int, 16>& notes) {
  if (slotIdx < 0 || slotIdx >= 4) return;
  chainNotes_[static_cast<size_t>(slotIdx)] = notes;
}

void ShLolSynth::setPatternChainConfig(bool enabled, int activeSlot, const std::array<bool, 4>& populated, const std::array<int, 4>& repeatCounts) {
  chain_.configure(enabled, activeSlot, populated, repeatCounts);
}

void ShLolSynth::setStepRepeat(bool active, int lengthSteps) {
  const int safeLen = (lengthSteps == 1 || lengthSteps == 2 || lengthSteps == 4 || lengthSteps == 8) ? lengthSteps : 2;
  if (active && !repeatActive_) {
    repeatAnchor_ = hasTriggeredStep_ ? ((stepIdx_ + 15) & 15) : 0;
    repeatSubStep_ = hasTriggeredStep_ ? 1 : 0;
    lastAudibleStep_ = repeatAnchor_;
  } else if (!active && repeatActive_ && !repeatSlip_ && hasTriggeredStep_) {
    stepIdx_ = (lastAudibleStep_ + 1) & 15;
  }
  repeatLen_ = safeLen;
  repeatActive_ = active;
}

bool ShLolSynth::getClockPosition(double sampleRate, SequencerClockPosition& out) const {
  if (!seqPlaying_) return false;
  const double base16th = (sampleRate * 60.0) / (bpm_ * 4.0);
  out.playing = true;
  out.step = static_cast<int>(static_cast<unsigned int>(stepIdx_ - 1) & 15u);
  out.frac = clamp(stepSamples_ / std::max(1.0, base16th), 0.0, 1.0);
  return true;
}

void ShLolSynth::alignClockPosition(int step, double frac, double sampleRate) {
  if (!seqPlaying_) return;
  const double base16th = (sampleRate * 60.0) / (bpm_ * 4.0);
  stepIdx_ = static_cast<int>(static_cast<unsigned int>(step + 1) & 15u);
  stepSamples_ = clamp(frac, 0.0, 1.0) * base16th;
  hasTriggeredStep_ = true;
}

bool ShLolSynth::hasActiveAudio() const {
  return seqPlaying_ ||
         noteStackCount_ > 0 ||
         env_.stage != EnvStage::Idle ||
         gateEnv_ > 1e-4 ||
         resonance_ > 0.84;
}

void ShLolSynth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || !outL || !outR || !(sampleRate > 0.0)) return;

  const CircuitEnvFactors envF = computeCircuitEnvFactors(envImpact_, 0.35, 0.7, -0.15);
  const bool isNova = isNova_;
  const double rangeMult = rangeMult_;
  const double portTime = 0.002 + std::pow(std::max(0.0, portamento_), 2.2) * 0.85;
  const double portCoeff = 1.0 - std::exp(-1.0 / (portTime * sampleRate));
  const double lfoHz = lfoSync_
                           ? syncedRateHz(bpm_, lfoRate_)
                           : (lfoRate_ <= 0.001 ? 0.0 : 0.15 * std::pow(120.0, clamp(lfoRate_, 0.0, 1.0)));
  const double samplesPer16th = (sampleRate * 60.0) / (bpm_ * 4.0);
  const double effRes = clamp(resonance_ * envF.resMult, 0.0, 1.0);

  const double tM = envF.envTimeMult;
  const double atkSec = (0.002 + std::pow(std::max(0.0, attack_), 2.4) * 3.5) * tM;
  const double decSec = (0.005 + std::pow(std::max(0.0, decay_), 2.4) * 5.0) * tM;
  const double relSec = (0.005 + std::pow(std::max(0.0, release_), 2.4) * 5.0) * tM;
  const double baseCutHz = 25.0 * std::pow(640.0, clamp(cutoff_, 0.0, 1.0)) * envF.cutoffMult;
  const double gateAlpha = clamp(1.0 / (0.0018 * sampleRate), 0.005, 0.25);
  const double driftAmt = 0.1 * envF.driftMult;

  for (int i = 0; i < numSamples; ++i) {
    if (seqPlaying_ || (arpMode_ != ArpMode::Off && noteStackCount_ > 0)) {
      if (stepSamples_ <= 0.0) {
        if (seqPlaying_) {
          int playStep = static_cast<int>(static_cast<unsigned int>(stepIdx_) & 15u);
          if ((!repeatActive_ || repeatSlip_) && hasTriggeredStep_ && playStep == 0) {
            int nextSlot = -1;
            if (chain_.advanceOnBarWrap(nextSlot) && nextSlot >= 0 && nextSlot < 4) {
              seqNotes = chainNotes_[static_cast<size_t>(nextSlot)];
            }
          }
          hasTriggeredStep_ = true;
          if (repeatActive_) {
            playStep = (repeatAnchor_ + (repeatSubStep_ % repeatLen_)) & 15;
            repeatSubStep_ = (repeatSubStep_ + 1) % repeatLen_;
          }
          lastAudibleStep_ = playStep;
          const int stepVal = seqNotes[static_cast<size_t>(playStep)];
          stepIdx_ = static_cast<int>(static_cast<unsigned int>(stepIdx_ + 1) & 15u);
          if (stepVal == 0) {
            // Authentic SH-LOL REST step: close gate & release envelope
            seqGate_ = false;
            env_.release();
          } else if (stepVal < 0) {
            // Authentic SH-LOL TIE/HOLD step: sustain previous note smoothly without retriggering
            seqGate_ = true;
          } else {
            currentMidi_ = stepVal;
            noteVel_ = 1.0;
            seqGate_ = true;
            env_.trigger();
          }
        } else if (arpMode_ != ArpMode::Off && noteStackCount_ > 0) {
          const int len = noteStackCount_;
          for (int k = 0; k < len; ++k) {
            arpSorted_[static_cast<size_t>(k)] = noteStack_[static_cast<size_t>(k)];
          }
          std::sort(arpSorted_.begin(), arpSorted_.begin() + len);
          int idx = 0;
          if (arpMode_ == ArpMode::Up) {
            idx = stepIdx_ % len;
          } else if (arpMode_ == ArpMode::Down) {
            idx = len - 1 - (stepIdx_ % len);
          } else {
            const int cycle = std::max(1, len * 2 - 2);
            const int pos = stepIdx_ % cycle;
            idx = pos < len ? pos : cycle - pos;
          }
          currentMidi_ = arpSorted_[static_cast<size_t>(idx)];
          ++stepIdx_;
          seqGate_ = true;
          env_.trigger();
        }
        stepSamples_ += samplesPer16th;
      }
      // Keep gate open across step boundary if the next SH-LOL step is a TIE (< 0)
      const int nextPlayStep = repeatActive_
                                   ? ((repeatAnchor_ + (repeatSubStep_ % repeatLen_)) & 15)
                                   : static_cast<int>(static_cast<unsigned int>(stepIdx_) & 15u);
      const bool nextIsTie = seqPlaying_ && (seqNotes[static_cast<size_t>(nextPlayStep)] < 0);
      if (seqGate_ && !nextIsTie && stepSamples_ < samplesPer16th * 0.45) {
        seqGate_ = false;
        env_.release();
      }
      stepSamples_ -= 1.0;
    }

    glidedMidi_ += (static_cast<double>(currentMidi_) - glidedMidi_) * portCoeff;
    const double lfoVal = lfo_.process(lfoHz, sampleRate, lfoShape_);
    const double envVal = env_.process(sampleRate, atkSec, decSec, sustain_, relSec);

    const double pitchMod =
        lfoVal * vcoMod_ * 5.0 + pitchBend_ * 2.0 + tune_ * 2.0;
    const double baseHz = midiToHz(glidedMidi_ + pitchMod + envF.pitchOffsetSemis) * rangeMult;

    double pw = 0.5;
    if (pwmSource_ == PwmSource::Man) pw = 0.5 - pwmAmt_ * 0.44;
    else if (pwmSource_ == PwmSource::Lfo) pw = 0.5 + lfoVal * pwmAmt_ * 0.44;
    else pw = 0.5 + (envVal * 2.0 - 1.0) * pwmAmt_ * 0.44;

    const double saw = vco_.processSample(baseHz, sampleRate, WaveShape::Saw, pw, driftAmt);
    if (vco_.wrapped) {
      subCycle_ = (subCycle_ + 1) & 3;
    }
    const double p = vco_.phase;
    const double dt = vco_.lastDt;
    const double pulse = bandlimitedPulse(p, dt, pw);

    // CD4013 phase-locked flip-flop sub-oscillator
    double sub = 0.0;
    if (subMode_ == SubMode::OneOct) {
      const double subPhase = (static_cast<double>(subCycle_ & 1) + p) * 0.5;
      sub = bandlimitedPulse(subPhase, dt * 0.5, 0.5);
    } else {
      const double subPhase = (static_cast<double>(subCycle_) + p) * 0.25;
      const double duty = (subMode_ == SubMode::TwoOctPulse) ? 0.25 : 0.5;
      sub = bandlimitedPulse(subPhase, dt * 0.25, duty);
    }

    const double n = noise_.nextWhite();

    const double mix =
        saw * sawLevel_ * 0.36 +
        pulse * pulseLevel_ * 0.36 +
        sub * subLevel_ * 0.4 +
        n * noiseLevel_ * 0.32;

    const double kbdOct = ((glidedMidi_ - 48.0) / 12.0) * kbdTrack_;
    const double fmAudioMod = isNova ? sub * 1.4 : 0.0;
    const double cutHz =
        baseCutHz * fastExp2(kbdOct + envVal * envAmt_ * 5.4 + lfoVal * modAmt_ * 3.5 + fmAudioMod);

    const double filtered = filter_.process(mix, cutHz, effRes, sampleRate, true);
    const bool gateActive = (seqPlaying_ || arpMode_ != ArpMode::Off) ? seqGate_ : (noteStackCount_ > 0);
    gateEnv_ += ((gateActive ? 1.0 : 0.0) - gateEnv_) * gateAlpha;
    const double vca = (vcaMode_ == VcaMode::Gate) ? gateEnv_ : envVal;
    const double out = safeAudioRail(filtered * vca * computeVoiceAmpScale(noteVel_) * masterVolToGain(masterVol_) * 0.90);

    outL[i] = static_cast<float>(static_cast<double>(outL[i]) + out);
    outR[i] = static_cast<float>(static_cast<double>(outR[i]) + out);
  }
}

// ============================================================================
// 3. MS-XX (1978)
// ============================================================================

void Mvs20Synth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void Mvs20Synth::noteOn(int midi, double velocity) {
  noteVel_ = clamp(velocity, 0.0, 1.0);
  removeFromStack(noteStack_, noteStackCount_, midi);
  const bool wasEmpty = (noteStackCount_ == 0);
  pushToStack(noteStack_, noteStackCount_, midi);
  currentMidi_ = midi;
  if (wasEmpty) {
    const double e1DelaySec = eg1Delay_ <= 0.001 ? 0.0 : (std::pow(std::max(0.0, eg1Delay_), 2.2) * 3.0);
    eg1_.trigger(e1DelaySec, 0.0, 0.0);
    eg2_.trigger(0.0, 0.0, eg2Hold_ * 0.85);
  }
}

void Mvs20Synth::noteOff(int midi) {
  removeFromStack(noteStack_, noteStackCount_, midi);
  if (noteStackCount_ > 0) {
    currentMidi_ = noteStack_[static_cast<size_t>(noteStackCount_ - 1)];
  } else {
    eg1_.release();
    eg2_.release();
  }
}

void Mvs20Synth::allNotesOff() {
  noteStackCount_ = 0;
  eg1_.reset();
  eg2_.reset();
}

void Mvs20Synth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void Mvs20Synth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void Mvs20Synth::setPatchCables(const std::vector<Mvs20PatchCable>& cables) {
  const size_t count = std::min<size_t>(cables.size(), 12u);
  cableCount_ = static_cast<int>(count);
  for (size_t i = 0; i < count; ++i) {
    CompiledCable cc{};
    const std::string& from = cables[i].from;
    if (from == "mg_tri") cc.from = PatchFrom::MgTri;
    else if (from == "mg_sq") cc.from = PatchFrom::MgSq;
    else if (from == "eg1") cc.from = PatchFrom::Eg1;
    else if (from == "eg2") cc.from = PatchFrom::Eg2;
    else if (from == "kbd_cv") cc.from = PatchFrom::KbdCv;
    else if (from == "noise") cc.from = PatchFrom::Noise;
    else if (from == "wheel") cc.from = PatchFrom::Wheel;
    else if (from == "button") cc.from = PatchFrom::Button;
    else cc.from = PatchFrom::None;

    const std::string& to = cables[i].to;
    if (to == "total") cc.to = PatchTo::Total;
    else if (to == "vco_freq") cc.to = PatchTo::VcoFreq;
    else if (to == "vco2_freq") cc.to = PatchTo::Vco2Freq;
    else if (to == "hpf_cut") cc.to = PatchTo::HpfCut;
    else if (to == "lpf_cut") cc.to = PatchTo::LpfCut;
    else if (to == "vca_gain") cc.to = PatchTo::VcaGain;
    else cc.to = PatchTo::None;

    patchCables_[i] = cc;
  }
}

void Mvs20Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") isRev1V35_ = paramEquals(value, "rev1_v35");
  else if (key == "vco1Wave") vco1Wave_ = value.asNumber(vco1Wave_);
  else if (key == "vco1Pw") vco1Pw_ = value.asNumber(vco1Pw_);
  else if (key == "vco1Scale") vco1ScaleMult_ = parseMvs20ScaleMult(value);
  else if (key == "vco2Wave") vco2Wave_ = value.asNumber(vco2Wave_);
  else if (key == "vco2Pitch") vco2Pitch_ = value.asNumber(vco2Pitch_);
  else if (key == "vco2Scale") vco2ScaleMult_ = parseMvs20ScaleMult(value);
  else if (key == "masterTune") masterTune_ = value.asNumber(masterTune_);
  else if (key == "portamento") portamento_ = value.asNumber(portamento_);
  else if (key == "vco1Level") vco1Level_ = value.asNumber(vco1Level_);
  else if (key == "vco2Level") vco2Level_ = value.asNumber(vco2Level_);
  else if (key == "hpfCutoff") hpfCutoff_ = value.asNumber(hpfCutoff_);
  else if (key == "hpfPeak") hpfPeak_ = value.asNumber(hpfPeak_);
  else if (key == "hpfMgAmt") hpfMgAmt_ = value.asNumber(hpfMgAmt_);
  else if (key == "hpfEg2Amt") hpfEg2Amt_ = value.asNumber(hpfEg2Amt_);
  else if (key == "lpfCutoff") lpfCutoff_ = value.asNumber(lpfCutoff_);
  else if (key == "lpfPeak") lpfPeak_ = value.asNumber(lpfPeak_);
  else if (key == "mgRate") mgRate_ = value.asNumber(mgRate_);
  else if (key == "mgSync") mgSync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "mgShape") mgShape_ = value.asNumber(mgShape_);
  else if (key == "mgPitchAmt") mgPitchAmt_ = value.asNumber(mgPitchAmt_);
  else if (key == "mgFilterAmt") mgFilterAmt_ = value.asNumber(mgFilterAmt_);
  else if (key == "eg1PitchAmt") eg1PitchAmt_ = value.asNumber(eg1PitchAmt_);
  else if (key == "eg2FilterAmt") eg2FilterAmt_ = value.asNumber(eg2FilterAmt_);
  else if (key == "modAmt") modAmt_ = value.asNumber(modAmt_);
  else if (key == "eg1Delay") eg1Delay_ = value.asNumber(eg1Delay_);
  else if (key == "eg1Attack") eg1Attack_ = value.asNumber(eg1Attack_);
  else if (key == "eg1Release") eg1Release_ = value.asNumber(eg1Release_);
  else if (key == "eg2Hold") eg2Hold_ = value.asNumber(eg2Hold_);
  else if (key == "eg2Attack") eg2Attack_ = value.asNumber(eg2Attack_);
  else if (key == "eg2Decay") eg2Decay_ = value.asNumber(eg2Decay_);
  else if (key == "eg2Sustain") eg2Sustain_ = value.asNumber(eg2Sustain_);
  else if (key == "eg2Release") eg2Release_ = value.asNumber(eg2Release_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
  else if (key == "momentaryPressed") momentaryPressed_ = value.asBool();
}

bool Mvs20Synth::hasActiveAudio() const {
  return eg2_.stage != EnvStage::Idle ||
         eg1_.stage != EnvStage::Idle ||
         hpfPeak_ > 0.8 ||
         lpfPeak_ > 0.8;
}

void Mvs20Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || !outL || !outR || !(sampleRate > 0.0)) return;

  const bool isV35 = isRev1V35_;
  const CircuitEnvFactors env1 = computeCircuitEnvFactors(envImpact_, isV35 ? 0.95 : 0.7, 0.95, -0.3);
  const CircuitEnvFactors env2 = computeCircuitEnvFactors(envImpact_, isV35 ? 0.95 : 0.7, 0.95, 0.35);

  const double portTime = 0.002 + std::pow(std::max(0.0, portamento_), 2.2) * 0.9;
  const double portCoeff = 1.0 - std::exp(-1.0 / (portTime * sampleRate));
  const double mgHz = mgSync_
                          ? syncedRateHz(syncBpm_, mgRate_)
                          : (mgRate_ <= 0.001 ? 0.0 : 0.15 * std::pow(160.0, clamp(mgRate_, 0.0, 1.0)));
  const double mgDt = mgHz / sampleRate;

  const double m1 = vco1ScaleMult_;
  const double m2 = vco2ScaleMult_;

  const double tM = env1.envTimeMult;
  const double e1Atk = (0.002 + std::pow(std::max(0.0, eg1Attack_), 2.3) * 3.0) * tM;
  const double e1Rel = (0.005 + std::pow(std::max(0.0, eg1Release_), 2.3) * 4.0) * tM;
  const double e2Atk = (0.002 + std::pow(std::max(0.0, eg2Attack_), 2.3) * 3.0) * tM;
  const double e2Dec = (0.005 + std::pow(std::max(0.0, eg2Decay_), 2.3) * 4.5) * tM;
  const double e2Rel = (0.005 + std::pow(std::max(0.0, eg2Release_), 2.3) * 4.5) * tM;

  const double baseHpfHz = 20.0 * std::pow(400.0, clamp(hpfCutoff_, 0.0, 1.0)) * env1.cutoffMult;
  const double baseLpfHz = 28.0 * std::pow(600.0, clamp(lpfCutoff_, 0.0, 1.0)) * env1.cutoffMult;
  const double effHpPeak = clamp(hpfPeak_ * env1.resMult, 0.0, 1.0);
  const double effLpPeak = clamp(lpfPeak_ * env1.resMult, 0.0, 1.0);
  const int w1Idx = static_cast<int>(clamp(std::floor(vco1Wave_ + 0.5), 0.0, 3.0));
  const int w2Idx = static_cast<int>(clamp(std::floor(vco2Wave_ + 0.5), 0.0, 3.0));
  const WaveShape w1Shape = kMvs20Vco1Waves[static_cast<size_t>(w1Idx)];
  const WaveShape w2Shape = kMvs20Vco2Waves[static_cast<size_t>(w2Idx)];
  const double drift1 = 0.3 * env1.driftMult;
  const double drift2 = 0.35 * env2.driftMult;
  const double s = clamp(mgShape_, 0.02, 0.98);
  const double invS = 1.0 / s;
  const double invOneMinusS = 1.0 / (1.0 - s);
  const double mAmt = clamp(modAmt_, 0.0, 1.5);
  const int cableCount = cableCount_;

  for (int i = 0; i < numSamples; ++i) {
    glidedMidi_ += (static_cast<double>(currentMidi_) - glidedMidi_) * portCoeff;
    double mgTri = 0.0;
    double mgSq = 0.0;
    if (mgHz > 0.0) {
      mgPhase_ += mgDt;
      if (mgPhase_ >= 1.0) mgPhase_ -= 1.0;
      mgTri = mgPhase_ < s
                  ? mgPhase_ * invS * 2.0 - 1.0
                  : 1.0 - (mgPhase_ - s) * invOneMinusS * 2.0;
      mgSq = mgPhase_ < s ? 1.0 : -1.0;
    }

    const double e1 = eg1_.process(sampleRate, e1Atk, 0.02, 1.0, e1Rel);
    const double e2 = eg2_.process(sampleRate, e2Atk, e2Dec, eg2Sustain_, e2Rel);

    const double nWhite = noise_.nextWhite();
    const double nPink = noise_.nextPink();
    const double kbdCv = (glidedMidi_ - 48.0) / 24.0;

    double pTotal = 0.0;
    double pVcoFreq = 0.0;
    double pVco2Freq = 0.0;
    double pHpfCut = 0.0;
    double pLpfCut = 0.0;
    double pVcaGain = 0.0;

    for (int c = 0; c < cableCount; ++c) {
      const CompiledCable& cable = patchCables_[static_cast<size_t>(c)];
      double srcVal = 0.0;
      switch (cable.from) {
        case PatchFrom::MgTri: srcVal = mgTri; break;
        case PatchFrom::MgSq: srcVal = mgSq; break;
        case PatchFrom::Eg1: srcVal = e1; break;
        case PatchFrom::Eg2: srcVal = e2; break;
        case PatchFrom::KbdCv: srcVal = kbdCv; break;
        case PatchFrom::Noise: srcVal = nPink; break;
        case PatchFrom::Wheel: srcVal = modWheel_; break;
        case PatchFrom::Button: srcVal = momentaryPressed_ ? 1.0 : 0.0; break;
        case PatchFrom::None: break;
      }
      switch (cable.to) {
        case PatchTo::Total: pTotal += srcVal * mAmt; break;
        case PatchTo::VcoFreq: pVcoFreq += srcVal * mAmt; break;
        case PatchTo::Vco2Freq: pVco2Freq += srcVal * mAmt; break;
        case PatchTo::HpfCut: pHpfCut += srcVal * mAmt; break;
        case PatchTo::LpfCut: pLpfCut += srcVal * mAmt; break;
        case PatchTo::VcaGain: pVcaGain += srcVal * mAmt; break;
        case PatchTo::None: break;
      }
    }

    // Hardware MS-XX hardwired attenuators (LFO->PIT, ENV1->PIT, LFO->HPF/LPF, ENV2->HPF/LPF)
    // act directly without being scaled by patchbay MOD AMT, so turning MOD AMT never shifts filter cutoff when unpatched.
    const double pitchModSemis =
        mgTri * mgPitchAmt_ * 7.0 +
        e1 * eg1PitchAmt_ * 12.0 +
        (pTotal + pVcoFreq) * 7.0 +
        pitchBend_ * 2.0 +
        masterTune_ * 2.0;

    const double freq1 = midiToHz(glidedMidi_ + pitchModSemis + env1.pitchOffsetSemis) * m1;
    const double freq2 =
        midiToHz(glidedMidi_ + pitchModSemis + vco2Pitch_ + pVco2Freq * 12.0 + env2.pitchOffsetSemis) * m2;

    const double vco1Sig = vco1_.processSample(freq1, sampleRate, w1Idx == 3 ? WaveShape::Pulse : w1Shape, vco1Pw_, drift1);
    const double o1Raw = (w1Idx == 3) ? nWhite : vco1Sig;
    const double o2Pure = vco2_.processSample(freq2, sampleRate, w2Shape, 0.5, drift2);
    // Authentic KLM-127 IC7 (4011 CMOS Quad NAND XOR) RING modulator:
    // driven by VCO1 pulse (subject to PW) and VCO2 square regardless of VCO1 waveform selector.
    double o2Raw = o2Pure;
    if (w2Idx == 3) {
      const double vco1RingPulse = bandlimitedPulse(vco1_.phase, vco1_.lastDt, vco1Pw_);
      const double vco2RingSq = bandlimitedPulse(vco2_.phase, vco2_.lastDt, 0.5);
      o2Raw = vco1RingPulse * vco2RingSq * 0.78;
    }

    const double mix = o1Raw * vco1Level_ * 0.44 + o2Raw * vco2Level_ * 0.44;

    const double hpfHz =
        baseHpfHz *
        fastExp2(e2 * hpfEg2Amt_ * 4.5 + mgTri * hpfMgAmt_ * 3.5 + (pTotal + pHpfCut) * 2.5);

    const double lpfHz =
        baseLpfHz *
        fastExp2(
            e2 * eg2FilterAmt_ * 4.8 +
            mgTri * mgFilterAmt_ * 3.5 +
            (pTotal + pLpfCut) * 3.0);

    const double filtered = filter_.process(
        mix,
        hpfHz,
        effHpPeak,
        lpfHz,
        effLpPeak,
        sampleRate,
        isV35);
    const double vcaAmt = clamp(e2 + pVcaGain * 0.5, 0.0, 1.4);
    const double out = safeAudioRail(filtered * vcaAmt * computeVoiceAmpScale(noteVel_) * masterVolToGain(masterVol_) * 0.90);

    outL[i] = static_cast<float>(static_cast<double>(outL[i]) + out);
    outR[i] = static_cast<float>(static_cast<double>(outR[i]) + out);
  }
}

// ============================================================================
// 4. VU106 / VU60 (1984)
// ============================================================================

void Vuno106Synth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void Vuno106Synth::allocVoice(int poolLimit, int midi, bool forceNew, double velocity) {
  VunoVoice* target = nullptr;
  if (!forceNew) {
    for (int i = 0; i < poolLimit; ++i) {
      VunoVoice& v = voices_[static_cast<size_t>(i)];
      if (v.active && v.midi == midi) {
        target = &v;
        break;
      }
    }
  }
  if (!target) {
    for (int i = 0; i < poolLimit; ++i) {
      VunoVoice& v = voices_[static_cast<size_t>(i)];
      if (v.env.stage == EnvStage::Idle) {
        target = &v;
        break;
      }
    }
  }
  if (!target) {
    target = &voices_[0];
    for (int i = 1; i < poolLimit; ++i) {
      VunoVoice& v = voices_[static_cast<size_t>(i)];
      if (v.age < target->age) {
        target = &v;
      }
    }
  }
  target->active = true;
  target->midi = midi;
  if (extEnabled_ && extGlideMs_ > 0.001) {
    target->glidedMidi = static_cast<double>(lastTriggeredMidi_);
  } else {
    target->glidedMidi = static_cast<double>(midi);
  }
  lastTriggeredMidi_ = midi;
  target->velocity = clamp(velocity, 0.0, 1.0);
  target->age = ++ageCounter_;
  target->env.trigger();
  target->extFltEnv.trigger();
}

void Vuno106Synth::noteOn(int midi, double velocity) {
  const double vClamped = clamp(velocity, 0.0, 1.0);
  int activeCountBefore = 0;
  for (int i = 0; i < 12; ++i) {
    if (voices_[static_cast<size_t>(i)].active) ++activeCountBefore;
  }

  if (unison_ && unisonMode_ == UnisonMode::Mono) {
    // MONO UNISON: 6 DCO voices stacked on 1 note with last-note-priority legato return
    const bool wasEmpty = monoStack_.empty();
    monoStack_.push(midi);
    for (int i = 0; i < 6; ++i) {
      VunoVoice& v = voices_[static_cast<size_t>(i)];
      v.active = true;
      v.midi = midi;
      if (wasEmpty || !(extEnabled_ && extGlideMs_ > 0.001)) {
        v.glidedMidi = static_cast<double>(midi);
      }
      v.velocity = vClamped;
      v.age = ++ageCounter_;
      if (wasEmpty || v.env.stage == EnvStage::Idle) {
        v.env.trigger();
        v.extFltEnv.trigger();
      }
    }
    lastTriggeredMidi_ = midi;
    for (int i = 6; i < 12; ++i) {
      voices_[static_cast<size_t>(i)].active = false;
      voices_[static_cast<size_t>(i)].env.reset();
      voices_[static_cast<size_t>(i)].extFltEnv.reset();
    }
  } else if (unison_ && unisonMode_ == UnisonMode::Poly) {
    // POLY STACK: 2 detuned DCO voices per chord note across 12-voice pool
    for (VunoVoice& v : voices_) {
      if (v.active && v.midi == midi) {
        v.active = false;
        v.env.release();
        v.extFltEnv.release();
      }
    }
    allocVoice(12, midi, true, vClamped);
    allocVoice(12, midi, true, vClamped);
  } else {
    allocVoice(6, midi, false, vClamped);
  }

  if (activeCountBefore == 0) {
    lfoDelayGain_ = 0.0;
  }
}

void Vuno106Synth::noteOff(int midi) {
  if (unison_ && unisonMode_ == UnisonMode::Mono) {
    monoStack_.remove(midi);
    if (!monoStack_.empty()) {
      const int prevMidi = monoStack_.top();
      for (int i = 0; i < 6; ++i) {
        VunoVoice& v = voices_[static_cast<size_t>(i)];
        v.active = true;
        v.midi = prevMidi;
        if (v.env.stage == EnvStage::Idle) {
          v.env.trigger();
          v.extFltEnv.trigger();
        }
      }
      return;
    }
    for (int i = 0; i < 6; ++i) {
      VunoVoice& v = voices_[static_cast<size_t>(i)];
      if (v.active) {
        v.active = false;
        v.env.release();
        v.extFltEnv.release();
      }
    }
    return;
  }
  for (VunoVoice& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      v.env.release();
      v.extFltEnv.release();
    }
  }
}

void Vuno106Synth::allNotesOff() {
  monoStack_.clear();
  for (VunoVoice& v : voices_) {
    v.active = false;
    v.gateLevel = 0.0;
    v.env.reset();
    v.extFltEnv.reset();
    v.filter.reset();
  }
  chorus_.reset();
  chorusTailFrames_ = 0;
  busHpfState_ = 0.0;
  busLpBassState_ = 0.0;
  busHpfStateR_ = 0.0;
  busLpBassStateR_ = 0.0;
}

void Vuno106Synth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void Vuno106Synth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void Vuno106Synth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") is106_ = paramEquals(value, "vuno106");
  else if (key == "range") rangeMult_ = parseVunoRangeMult(value);
  else if (key == "lfoRate") lfoRate_ = value.asNumber(lfoRate_);
  else if (key == "lfoSync") lfoSync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "lfoDelay") lfoDelay_ = value.asNumber(lfoDelay_);
  else if (key == "lfoPitchAmt") lfoPitchAmt_ = value.asNumber(lfoPitchAmt_);
  else if (key == "pwmAmt") pwmAmt_ = value.asNumber(pwmAmt_);
  else if (key == "pwmMode") {
    if (paramEquals(value, "man")) pwmMode_ = PwmMode::Man;
    else if (paramEquals(value, "lfo")) pwmMode_ = PwmMode::Lfo;
    else pwmMode_ = PwmMode::Env;
  } else if (key == "pulseOn") pulseOn_ = value.asBool();
  else if (key == "sawOn") sawOn_ = value.asBool();
  else if (key == "subLevel") subLevel_ = value.asNumber(subLevel_);
  else if (key == "noiseLevel") noiseLevel_ = value.asNumber(noiseLevel_);
  else if (key == "hpfMode") hpfMode_ = static_cast<int>(std::llround(value.asNumber(static_cast<double>(hpfMode_))));
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "envPolarity") envPolarity_ = value.asNumber(envPolarity_) < 0.0 ? -1.0 : 1.0;
  else if (key == "envAmt") envAmt_ = value.asNumber(envAmt_);
  else if (key == "lfoFilterAmt") lfoFilterAmt_ = value.asNumber(lfoFilterAmt_);
  else if (key == "kbdTrack") kbdTrack_ = value.asNumber(kbdTrack_);
  else if (key == "vcaMode") {
    vcaMode_ = paramEquals(value, "gate") ? VcaMode::Gate : VcaMode::Env;
  } else if (key == "vcaLevel") vcaLevel_ = value.asNumber(vcaLevel_);
  else if (key == "attack") attack_ = value.asNumber(attack_);
  else if (key == "decay") decay_ = value.asNumber(decay_);
  else if (key == "sustain") sustain_ = value.asNumber(sustain_);
  else if (key == "release") release_ = value.asNumber(release_);
  else if (key == "chorusMode") {
    chorusMode_ = static_cast<int>(clamp(std::floor(value.asNumber(static_cast<double>(chorusMode_)) + 0.5), 0.0, 3.0));
  } else if (key == "bbdNoise") bbdNoise_ = value.asBool();
  else if (key == "unison") unison_ = value.asBool();
  else if (key == "unisonMode") {
    unisonMode_ = paramEquals(value, "mono") ? UnisonMode::Mono : UnisonMode::Poly;
  } else if (key == "unisonDetune") unisonDetune_ = value.asNumber(unisonDetune_);
  // EXTENDED (Portion 1) parameters — bypassed bit-exact when extEnabled_ == false
  else if (key == "extEnabled") extEnabled_ = value.asBool();
  else if (key == "extFltEnvOn") extFltEnvOn_ = value.asBool();
  else if (key == "extFltAttack") extFltAttack_ = clamp(value.asNumber(extFltAttack_), 0.0, 1.0);
  else if (key == "extFltDecay") extFltDecay_ = clamp(value.asNumber(extFltDecay_), 0.0, 1.0);
  else if (key == "extFltSustain") extFltSustain_ = clamp(value.asNumber(extFltSustain_), 0.0, 1.0);
  else if (key == "extFltRelease") extFltRelease_ = clamp(value.asNumber(extFltRelease_), 0.0, 1.0);
  else if (key == "extSubShape") {
    if (paramEquals(value, "tri")) extSubShape_ = ExtSubShape::Tri;
    else if (paramEquals(value, "saw")) extSubShape_ = ExtSubShape::Saw;
    else if (paramEquals(value, "sub2")) extSubShape_ = ExtSubShape::Sub2Oct;
    else extSubShape_ = ExtSubShape::Square;
  } else if (key == "extVoiceSpread") extVoiceSpread_ = clamp(value.asNumber(extVoiceSpread_), 0.0, 1.0);
  else if (key == "extGlideMs") extGlideMs_ = clamp(value.asNumber(extGlideMs_), 0.0, 1.0);
  else if (key == "extVcfDrive") extVcfDrive_ = clamp(value.asNumber(extVcfDrive_), 0.0, 1.0);
  else if (key == "extBassComp") extBassComp_ = clamp(value.asNumber(extBassComp_), 0.0, 1.0);
  else if (key == "extChorusMix") extChorusMix_ = clamp(value.asNumber(extChorusMix_), 0.0, 1.0);
  else if (key == "extChorusWidth") extChorusWidth_ = clamp(value.asNumber(extChorusWidth_), 0.0, 1.0);
}

bool Vuno106Synth::hasActiveAudio() const {
  if (resonance_ > 0.84 || chorusTailFrames_ > 0) return true;
  for (int i = 0; i < 12; ++i) {
    const VunoVoice& v = voices_[static_cast<size_t>(i)];
    if (v.env.stage != EnvStage::Idle || v.gateLevel >= 0.0002) return true;
  }
  return false;
}

void Vuno106Synth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || !outL || !outR || !(sampleRate > 0.0)) return;

  // DCO master clock is crystal-locked (vcoSens = 0), while analog IR3109 OTA VCF & caps respond gently
  const CircuitEnvFactors envF = computeCircuitEnvFactors(envImpact_, 0.0, 0.7, 0.0);
  const bool is106 = is106_;
  const double rangeMult = rangeMult_;
  const double lfoHz = lfoSync_
                           ? syncedRateHz(syncBpm_, lfoRate_)
                           : (lfoRate_ <= 0.001 ? 0.0 : 0.2 * std::pow(80.0, clamp(lfoRate_, 0.0, 1.0)));
  const double delaySec = 0.005 + (lfoDelay_ * lfoDelay_) * 2.5;
  const double delayStep = 1.0 / (delaySec * sampleRate);

  const double hpfHz =
      (hpfMode_ == 1 && !is106)
          ? 180.0
          : (hpfMode_ == 2
                 ? (is106 ? 225.0 : 350.0)
                 : (hpfMode_ == 3
                        ? (is106 ? 680.0 : 750.0)
                        : 12.0));
  const double hpfCoeff = 1.0 - std::exp((-TWO_PI * hpfHz) / sampleRate);
  const double lpBassCoeff = 1.0 - std::exp((-TWO_PI * 125.0) / sampleRate);
  const double gateAlpha = clamp(1.0 / (0.0016 * sampleRate), 0.005, 0.25);
  const double smoothAlpha = 1.0 - std::exp(-1.0 / (0.0035 * sampleRate));

  if (!smoothInit_) {
    smCutoff_ = cutoff_;
    smResonance_ = resonance_;
    smVcaLevel_ = vcaLevel_;
    smSubLevel_ = subLevel_;
    smNoiseLevel_ = noiseLevel_;
    smPwmAmt_ = pwmAmt_;
    smoothInit_ = true;
  }

  const double tM = envF.envTimeMult;
  const double atkSec = (0.001 + std::pow(std::max(0.0, attack_), 2.5) * 3.5) * tM;
  const double decSec = (0.005 + std::pow(std::max(0.0, decay_), 2.5) * 5.5) * tM;
  const double relSec = (0.005 + std::pow(std::max(0.0, release_), 2.5) * 5.5) * tM;
  const double uniBase = (unisonMode_ == UnisonMode::Mono)
                             ? (0.03 + unisonDetune_ * 0.14)
                             : (0.025 + unisonDetune_ * 0.12);
  const double norm = (unison_ && unisonMode_ == UnisonMode::Mono) ? 0.36 : (unison_ ? 0.46 : 0.58);
  double sumPeak = 0.0;

  // STRICT BIT-EXACT BYPASS PATH WHEN EXTENDED == OFF
  if (!extEnabled_) {
    for (int i = 0; i < numSamples; ++i) {
      smCutoff_ += (cutoff_ - smCutoff_) * smoothAlpha;
      smResonance_ += (resonance_ - smResonance_) * smoothAlpha;
      smVcaLevel_ += (vcaLevel_ - smVcaLevel_) * smoothAlpha;
      smSubLevel_ += (subLevel_ - smSubLevel_) * smoothAlpha;
      smNoiseLevel_ += (noiseLevel_ - smNoiseLevel_) * smoothAlpha;
      smPwmAmt_ += (pwmAmt_ - smPwmAmt_) * smoothAlpha;

      const double baseCutHz = 24.0 * std::pow(720.0, clamp(smCutoff_, 0.0, 1.0)) * envF.cutoffMult;
      const double effRes = clamp(smResonance_ * envF.resMult, 0.0, 1.0);

      lfoDelayGain_ = clamp(lfoDelayGain_ + delayStep, 0.0, 1.0);
      // Hardware VU106 LFO is a triangle relaxation oscillator
      const double lfoVal = lfo_.process(lfoHz, sampleRate, LfoShape::Tri) * lfoDelayGain_;
      const double nSample = noise_.nextWhite();

      double sum = 0.0;

      for (int vIdx = 0; vIdx < 12; ++vIdx) {
        VunoVoice& v = voices_[static_cast<size_t>(vIdx)];
        v.gateLevel += ((v.active ? 1.0 : 0.0) - v.gateLevel) * gateAlpha;
        if (v.env.stage == EnvStage::Idle && v.gateLevel < 0.0002) continue;

        const double env = v.env.process(sampleRate, atkSec, decSec, sustain_, relSec);

        double unisonDetuneSemis = 0.0;
        if (unison_) {
          unisonDetuneSemis =
              (unisonMode_ == UnisonMode::Mono)
                  ? (static_cast<double>(vIdx) - 2.5) * uniBase
                  : (((vIdx & 1) == 0 ? -1.0 : 1.0) * uniBase);
        }
        const double pitchMod =
            lfoVal * lfoPitchAmt_ * 2.5 + pitchBend_ * 2.0;
        const double freq = midiToHz(static_cast<double>(v.midi) + pitchMod + unisonDetuneSemis) * rangeMult;

        double pw = 0.5;
        if (pwmMode_ == PwmMode::Man) pw = 0.5 - smPwmAmt_ * 0.44;
        else if (pwmMode_ == PwmMode::Lfo) pw = 0.5 + lfoVal * smPwmAmt_ * 0.44;
        else pw = 0.5 - env * smPwmAmt_ * 0.44;

        v.dco.processSample(freq, sampleRate, pw);
        double raw = 0.0;
        if (sawOn_) raw += v.dco.saw * 0.42;
        if (pulseOn_) raw += v.dco.pulse * 0.42;
        raw += v.dco.sub * smSubLevel_ * 0.48;
        raw += nSample * smNoiseLevel_ * 0.32;

        const double kbdOct = (static_cast<double>(v.midi - 48) / 12.0) * kbdTrack_;
        const double envOct = env * envAmt_ * 7.2 * envPolarity_;
        const double lfoOct = lfoVal * lfoFilterAmt_ * 3.5;
        const double cutHz = baseCutHz * fastExp2(kbdOct + envOct + lfoOct);

        // 1:1 hardware signal chain: DCO Mixer -> IR3109 24dB OTA VCF -> BA662 VCA
        const double vcfIn = is106 ? raw : raw * 1.12;
        const double filtered = v.filter.process(vcfIn, cutHz, effRes, sampleRate, false);
        const double vca = (vcaMode_ == VcaMode::Gate) ? v.gateLevel : env;
        sum += filtered * vca * computeVoiceAmpScale(v.velocity);
      }

      // 1:1 hardware global post-VCA 4-position HPF (Pos 0 = +3.8 dB 125 Hz Bass Boost on 106)
      busHpfState_ += (sum - busHpfState_) * hpfCoeff;
      busLpBassState_ += (sum - busLpBassState_) * lpBassCoeff;
      double busOut = sum;
      if (hpfMode_ == 0 && is106) {
        busOut = sum + busLpBassState_ * 0.55;
      } else if (hpfMode_ == 1 && !is106) {
        busOut = sum - busHpfState_;
      } else if (hpfMode_ >= 2) {
        busOut = sum - busHpfState_;
      }

      const double absSum = std::abs(busOut);
      if (absSum > sumPeak) sumPeak = absSum;
      const double mono = safeAudioRail(busOut * norm * masterVolToGain(smVcaLevel_) * 1.05);
      chorus_.processStereo(mono, sampleRate, chorusMode_, bbdNoise_);
      outL[i] = static_cast<float>(static_cast<double>(outL[i]) + safeAudioRail(chorus_.outL * 0.90));
      outR[i] = static_cast<float>(static_cast<double>(outR[i]) + safeAudioRail(chorus_.outR * 0.90));
    }
  } else {
    // EXTENDED PATH (Portion 1): Dedicated Filter ADSR, Sub-Osc Shapes, Glide, Stereo Voice Spread, VCF Drive + Bass Comp, Extended Chorus Mix/Width
    static constexpr double kVoicePans[12] = {-0.85, 0.85, -0.55, 0.55, -0.25, 0.25, -0.95, 0.95, -0.65, 0.65, -0.35, 0.35};
    const double fAtkSec = (0.001 + std::pow(extFltAttack_, 2.5) * 3.5) * tM;
    const double fDecSec = (0.005 + std::pow(extFltDecay_, 2.5) * 5.5) * tM;
    const double fRelSec = (0.005 + std::pow(extFltRelease_, 2.5) * 5.5) * tM;
    const double glideSec = (extGlideMs_ > 0.001) ? (0.004 + extGlideMs_ * extGlideMs_ * 0.95) : 0.0;
    const double glideAlpha = (glideSec > 0.0) ? (1.0 - std::exp(-1.0 / (glideSec * sampleRate))) : 1.0;
    const double driveGain = 1.0 + extVcfDrive_ * 3.8;
    const double driveComp = 1.0 / (1.0 + extVcfDrive_ * 0.85);

    for (int i = 0; i < numSamples; ++i) {
      smCutoff_ += (cutoff_ - smCutoff_) * smoothAlpha;
      smResonance_ += (resonance_ - smResonance_) * smoothAlpha;
      smVcaLevel_ += (vcaLevel_ - smVcaLevel_) * smoothAlpha;
      smSubLevel_ += (subLevel_ - smSubLevel_) * smoothAlpha;
      smNoiseLevel_ += (noiseLevel_ - smNoiseLevel_) * smoothAlpha;
      smPwmAmt_ += (pwmAmt_ - smPwmAmt_) * smoothAlpha;

      const double baseCutHz = 24.0 * std::pow(720.0, clamp(smCutoff_, 0.0, 1.0)) * envF.cutoffMult;
      const double effRes = clamp(smResonance_ * envF.resMult, 0.0, 1.0);
      const double bassCompBoost = 1.0 + extBassComp_ * effRes * 0.85;

      lfoDelayGain_ = clamp(lfoDelayGain_ + delayStep, 0.0, 1.0);
      const double lfoVal = lfo_.process(lfoHz, sampleRate, LfoShape::Tri) * lfoDelayGain_;
      const double nSample = noise_.nextWhite();

      double sumL = 0.0;
      double sumR = 0.0;

      for (int vIdx = 0; vIdx < 12; ++vIdx) {
        VunoVoice& v = voices_[static_cast<size_t>(vIdx)];
        v.gateLevel += ((v.active ? 1.0 : 0.0) - v.gateLevel) * gateAlpha;
        if (v.env.stage == EnvStage::Idle && v.gateLevel < 0.0002) continue;

        const double ampEnv = v.env.process(sampleRate, atkSec, decSec, sustain_, relSec);
        const double fltEnv = extFltEnvOn_
                                  ? v.extFltEnv.process(sampleRate, fAtkSec, fDecSec, extFltSustain_, fRelSec)
                                  : ampEnv;

        v.glidedMidi += (static_cast<double>(v.midi) - v.glidedMidi) * glideAlpha;

        double unisonDetuneSemis = 0.0;
        if (unison_) {
          unisonDetuneSemis =
              (unisonMode_ == UnisonMode::Mono)
                  ? (static_cast<double>(vIdx) - 2.5) * uniBase
                  : (((vIdx & 1) == 0 ? -1.0 : 1.0) * uniBase);
        }
        const double pitchMod =
            lfoVal * lfoPitchAmt_ * 2.5 + pitchBend_ * 2.0;
        const double freq = midiToHz(v.glidedMidi + pitchMod + unisonDetuneSemis) * rangeMult;

        double pw = 0.5;
        if (pwmMode_ == PwmMode::Man) pw = 0.5 - smPwmAmt_ * 0.44;
        else if (pwmMode_ == PwmMode::Lfo) pw = 0.5 + lfoVal * smPwmAmt_ * 0.44;
        else pw = 0.5 - fltEnv * smPwmAmt_ * 0.44;

        v.dco.processSample(freq, sampleRate, pw);

        // Extended Sub-Oscillator shapes
        double subOut = v.dco.sub;
        if (extSubShape_ != ExtSubShape::Square) {
          const double subFreq = (extSubShape_ == ExtSubShape::Sub2Oct) ? (freq * 0.25) : (freq * 0.5);
          v.extSubPhase += subFreq / sampleRate;
          if (v.extSubPhase >= 1.0) v.extSubPhase -= std::floor(v.extSubPhase);
          if (extSubShape_ == ExtSubShape::Tri) {
            subOut = (v.extSubPhase < 0.5) ? (4.0 * v.extSubPhase - 1.0) : (3.0 - 4.0 * v.extSubPhase);
          } else if (extSubShape_ == ExtSubShape::Saw) {
            subOut = 2.0 * v.extSubPhase - 1.0;
          } else {
            subOut = (v.extSubPhase < 0.5) ? 1.0 : -1.0;
          }
        }

        double raw = 0.0;
        if (sawOn_) raw += v.dco.saw * 0.42;
        if (pulseOn_) raw += v.dco.pulse * 0.42;
        raw += subOut * smSubLevel_ * 0.48;
        raw += nSample * smNoiseLevel_ * 0.32;

        const double kbdOct = (static_cast<double>(v.midi - 48) / 12.0) * kbdTrack_;
        const double envOct = fltEnv * envAmt_ * 7.2 * envPolarity_;
        const double lfoOct = lfoVal * lfoFilterAmt_ * 3.5;
        const double cutHz = baseCutHz * fastExp2(kbdOct + envOct + lfoOct);

        // Pre-VCF analog overdrive + IR3109 24dB OTA VCF + resonance bass compensation
        double vcfIn = (is106 ? raw : raw * 1.12);
        if (extVcfDrive_ > 0.001) {
          vcfIn = std::tanh(vcfIn * driveGain) * driveComp;
        }
        const double filtered = v.filter.process(vcfIn, cutHz, effRes, sampleRate, false) * bassCompBoost;
        const double vca = (vcaMode_ == VcaMode::Gate) ? v.gateLevel : ampEnv;
        const double voiceSig = filtered * vca * computeVoiceAmpScale(v.velocity);

        // Stereo voice spread
        const double pan = kVoicePans[static_cast<size_t>(vIdx)] * extVoiceSpread_;
        const double pAng = (pan + 1.0) * 0.25 * PI;
        sumL += voiceSig * std::cos(pAng) * SQRT2;
        sumR += voiceSig * std::sin(pAng) * SQRT2;
      }

      busHpfState_ += (sumL - busHpfState_) * hpfCoeff;
      busLpBassState_ += (sumL - busLpBassState_) * lpBassCoeff;
      busHpfStateR_ += (sumR - busHpfStateR_) * hpfCoeff;
      busLpBassStateR_ += (sumR - busLpBassStateR_) * lpBassCoeff;
      double busOutL = sumL;
      double busOutR = sumR;
      if (hpfMode_ == 0 && is106) {
        busOutL = sumL + busLpBassState_ * 0.55;
        busOutR = sumR + busLpBassStateR_ * 0.55;
      } else if ((hpfMode_ == 1 && !is106) || hpfMode_ >= 2) {
        busOutL = sumL - busHpfState_;
        busOutR = sumR - busHpfStateR_;
      }

      const double absSum = std::max(std::abs(busOutL), std::abs(busOutR));
      if (absSum > sumPeak) sumPeak = absSum;

      const double gainMul = norm * masterVolToGain(smVcaLevel_) * 1.05;
      const double dryL = safeAudioRail(busOutL * gainMul);
      const double dryR = safeAudioRail(busOutR * gainMul);
      const double monoSum = 0.5 * (dryL + dryR);
      chorus_.processStereo(monoSum, sampleRate, chorusMode_, bbdNoise_);

      // Extended BBD Chorus wet/dry & stereo width blending
      const double cMid = 0.5 * (chorus_.outL + chorus_.outR);
      const double cSide = 0.5 * (chorus_.outL - chorus_.outR) * extChorusWidth_;
      const double wetL = cMid + cSide;
      const double wetR = cMid - cSide;
      const double mixAmt = (chorusMode_ > 0) ? extChorusMix_ : 0.0;
      const double mixL = dryL * (1.0 - mixAmt * 0.5) + wetL * mixAmt;
      const double mixR = dryR * (1.0 - mixAmt * 0.5) + wetR * mixAmt;
      outL[i] = static_cast<float>(static_cast<double>(outL[i]) + safeAudioRail(mixL * 0.90));
      outR[i] = static_cast<float>(static_cast<double>(outR[i]) + safeAudioRail(mixR * 0.90));
    }
  }

  if (chorusMode_ > 0 && sumPeak > 1e-4) {
    chorusTailFrames_ = static_cast<int>(std::llround(sampleRate * 0.04));
  } else if (chorusMode_ == 0) {
    chorusTailFrames_ = 0;
  } else {
    chorusTailFrames_ = std::max(0, chorusTailFrames_ - numSamples);
  }
}

// ============================================================================
// 5. V-Xa / SVF (1980)
// ============================================================================

OvXaSynth::OvXaSynth() {
  for (int idx = 0; idx < 16; ++idx) {
    ObVoice& v = voices_[static_cast<size_t>(idx)];
    v.active = false;
    v.midi = 60;
    v.age = 0;
    v.vco1 = AnalogVco(800 + idx * 19);
    v.vco2 = AnalogVco(900 + idx * 31);
    v.pan = kVxaVoicePans[static_cast<size_t>(idx)];
    v.pitchOffset = (static_cast<double>(idx % 8) - 3.5) * 0.015;
    v.cutoffOffset = kVxaCutoffOffsets[static_cast<size_t>(idx % 8)];
    v.prevOut2 = 0.0;
  }
}

void OvXaSynth::setEnvironment(const EnvironmentState& env) {
  envImpact_ = env;
}

void OvXaSynth::allocVoice(int poolLimit, int midi, bool forceNew, double velocity) {
  ObVoice* target = nullptr;
  if (!forceNew) {
    for (int i = 0; i < poolLimit; ++i) {
      ObVoice& v = voices_[static_cast<size_t>(i)];
      if (v.active && v.midi == midi) {
        target = &v;
        break;
      }
    }
  }
  if (!target) {
    for (int i = 0; i < poolLimit; ++i) {
      ObVoice& v = voices_[static_cast<size_t>(i)];
      if (v.ampEnv.stage == EnvStage::Idle) {
        target = &v;
        break;
      }
    }
  }
  if (!target) {
    target = &voices_[0];
    for (int i = 1; i < poolLimit; ++i) {
      ObVoice& v = voices_[static_cast<size_t>(i)];
      if (v.age < target->age) {
        target = &v;
      }
    }
  }
  target->active = true;
  target->midi = midi;
  target->velocity = clamp(velocity, 0.0, 1.0);
  target->age = ++ageCounter_;
  target->fltEnv.trigger();
  target->ampEnv.trigger();
}

void OvXaSynth::noteOn(int midi, double velocity) {
  const double vClamped = clamp(velocity, 0.0, 1.0);
  if (unison_ && unisonMode_ == UnisonMode::Mono) {
    // Classic V-Xa MONO UNISON: all 8 stereo voices stacked on one note with legato return
    const bool wasEmpty = monoStack_.empty();
    monoStack_.push(midi);
    for (int i = 0; i < 8; ++i) {
      ObVoice& v = voices_[static_cast<size_t>(i)];
      v.active = true;
      v.midi = midi;
      v.velocity = vClamped;
      v.age = ++ageCounter_;
      if (wasEmpty || v.ampEnv.stage == EnvStage::Idle) {
        v.fltEnv.trigger();
        v.ampEnv.trigger();
      }
    }
    for (int i = 8; i < 16; ++i) {
      voices_[static_cast<size_t>(i)].active = false;
      voices_[static_cast<size_t>(i)].ampEnv.reset();
    }
    return;
  }

  if (unison_ && unisonMode_ == UnisonMode::Poly) {
    // POLY STACK: 2 wide stereo detuned voices per chord note across 16-voice pool
    for (ObVoice& v : voices_) {
      if (v.active && v.midi == midi) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
      }
    }
    allocVoice(16, midi, true, vClamped);
    allocVoice(16, midi, true, vClamped);
    return;
  }

  allocVoice(8, midi, false, vClamped);
}

void OvXaSynth::noteOff(int midi) {
  if (unison_ && unisonMode_ == UnisonMode::Mono) {
    monoStack_.remove(midi);
    if (!monoStack_.empty()) {
      const int prevMidi = monoStack_.top();
      for (int i = 0; i < 8; ++i) {
        ObVoice& v = voices_[static_cast<size_t>(i)];
        v.active = true;
        v.midi = prevMidi;
        if (v.ampEnv.stage == EnvStage::Idle) {
          v.fltEnv.trigger();
          v.ampEnv.trigger();
        }
      }
      return;
    }
    for (int i = 0; i < 8; ++i) {
      ObVoice& v = voices_[static_cast<size_t>(i)];
      if (v.active) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
      }
    }
    return;
  }
  for (ObVoice& v : voices_) {
    if (v.active && v.midi == midi) {
      v.active = false;
      v.fltEnv.release();
      v.ampEnv.release();
    }
  }
}

void OvXaSynth::allNotesOff() {
  monoStack_.clear();
  for (ObVoice& v : voices_) {
    v.active = false;
    v.fltEnv.reset();
    v.ampEnv.reset();
  }
}

void OvXaSynth::setPitchBend(double norm) {
  pitchBend_ = clamp(norm, -24.0, 24.0);
}

void OvXaSynth::setModWheel(double norm) {
  modWheel_ = clamp(norm, 0.0, 1.0);
}

void OvXaSynth::setParam(const std::string& key, const ParamVal& value) {
  if (key == "revision") {
    if (paramEquals(value, "ovxa_24")) revision_ = OvFilterMode::Vxa24;
    else if (paramEquals(value, "svf_12")) revision_ = OvFilterMode::Sem12;
    else revision_ = OvFilterMode::Vxa12;
  } else if (key == "svfMorph") svfMorph_ = value.asNumber(svfMorph_);
  else if (key == "svfBandpass") svfBandpass_ = value.asBool();
  else if (key == "osc1Pitch") osc1Pitch_ = value.asNumber(osc1Pitch_);
  else if (key == "osc1Saw") osc1Saw_ = value.asBool();
  else if (key == "osc1Pulse") osc1Pulse_ = value.asBool();
  else if (key == "osc2Pitch") osc2Pitch_ = value.asNumber(osc2Pitch_);
  else if (key == "osc2Detune") osc2Detune_ = value.asNumber(osc2Detune_);
  else if (key == "osc2Saw") osc2Saw_ = value.asBool();
  else if (key == "osc2Pulse") osc2Pulse_ = value.asBool();
  else if (key == "pw") pw_ = value.asNumber(pw_);
  else if (key == "osc2Sync") osc2Sync_ = value.asBool();
  else if (key == "xmod") xmod_ = value.asNumber(xmod_);
  else if (key == "fEnvOsc2") fEnvOsc2_ = value.asNumber(fEnvOsc2_);
  else if (key == "vco2Half") vco2Half_ = value.asBool();
  else if (key == "noiseLevel") noiseLevel_ = value.asNumber(noiseLevel_);
  else if (key == "cutoff") cutoff_ = value.asNumber(cutoff_);
  else if (key == "resonance") resonance_ = value.asNumber(resonance_);
  else if (key == "fltEnvAmt") fltEnvAmt_ = value.asNumber(fltEnvAmt_);
  else if (key == "kbdTrack") kbdTrack_ = value.asBool();
  else if (key == "lfoRate") lfoRate_ = value.asNumber(lfoRate_);
  else if (key == "lfoSync") lfoSync_ = value.asBool();
  else if (key == "syncBpm") syncBpm_ = value.asNumber(syncBpm_);
  else if (key == "lfoShape") lfoShape_ = parseLfoShape(value);
  else if (key == "lfoOscAmt") lfoOscAmt_ = value.asNumber(lfoOscAmt_);
  else if (key == "lfoFltAmt") lfoFltAmt_ = value.asNumber(lfoFltAmt_);
  else if (key == "lfoPwmAmt") lfoPwmAmt_ = value.asNumber(lfoPwmAmt_);
  else if (key == "fltAttack") fltAttack_ = value.asNumber(fltAttack_);
  else if (key == "fltDecay") fltDecay_ = value.asNumber(fltDecay_);
  else if (key == "fltSustain") fltSustain_ = value.asNumber(fltSustain_);
  else if (key == "fltRelease") fltRelease_ = value.asNumber(fltRelease_);
  else if (key == "ampAttack") ampAttack_ = value.asNumber(ampAttack_);
  else if (key == "ampDecay") ampDecay_ = value.asNumber(ampDecay_);
  else if (key == "ampSustain") ampSustain_ = value.asNumber(ampSustain_);
  else if (key == "ampRelease") ampRelease_ = value.asNumber(ampRelease_);
  else if (key == "panSpread") panSpread_ = value.asNumber(panSpread_);
  else if (key == "unison") unison_ = value.asBool();
  else if (key == "unisonMode") {
    unisonMode_ = paramEquals(value, "poly") ? UnisonMode::Poly : UnisonMode::Mono;
  } else if (key == "unisonDetune") unisonDetune_ = value.asNumber(unisonDetune_);
  else if (key == "masterVol") masterVol_ = value.asNumber(masterVol_);
}

bool OvXaSynth::hasActiveAudio() const {
  if (resonance_ > 0.84) return true;
  for (int i = 0; i < 16; ++i) {
    if (voices_[static_cast<size_t>(i)].ampEnv.stage != EnvStage::Idle) return true;
  }
  return false;
}

void OvXaSynth::process(float* outL, float* outR, int numSamples, double sampleRate) {
  if (numSamples <= 0 || !outL || !outR || !(sampleRate > 0.0)) return;

  const bool isSvf = (revision_ == OvFilterMode::Sem12);
  const CircuitEnvFactors envF =
      computeCircuitEnvFactors(envImpact_, isSvf ? 0.85 : 0.35, isSvf ? 0.9 : 0.55, 0.1);
  const double lfoHz = lfoSync_
                           ? syncedRateHz(syncBpm_, lfoRate_)
                           : (lfoRate_ <= 0.001 ? 0.0 : 0.06 * std::pow(250.0, clamp(lfoRate_, 0.0, 1.0)));
  const double baseCutHz = 24.0 * std::pow(700.0, clamp(cutoff_, 0.0, 1.0)) * envF.cutoffMult;
  const double effRes = clamp(resonance_ * envF.resMult, 0.0, 1.0);

  const double tM = envF.envTimeMult;
  const double fAtk = (0.002 + std::pow(std::max(0.0, fltAttack_), 2.4) * 4.5) * tM;
  const double fDec = (0.006 + std::pow(std::max(0.0, fltDecay_), 2.4) * 6.0) * tM;
  const double fRel = (0.006 + std::pow(std::max(0.0, fltRelease_), 2.4) * 6.0) * tM;
  const double aAtk = (0.002 + std::pow(std::max(0.0, ampAttack_), 2.4) * 4.0) * tM;
  const double aDec = (0.006 + std::pow(std::max(0.0, ampDecay_), 2.4) * 6.0) * tM;
  const double aRel = (0.006 + std::pow(std::max(0.0, ampRelease_), 2.4) * 6.0) * tM;
  const double d1 = 0.45 * envF.driftMult;
  const double d2 = 0.5 * envF.driftMult;
  const bool uni = unison_;
  const bool uniMono = uni && (unisonMode_ == UnisonMode::Mono);
  const double norm = (uniMono ? 0.42 : (uni ? 0.52 : 0.72)) * masterVolToGain(masterVol_);
  const double o2MixGain = vco2Half_ ? 0.16 : 0.32;

  for (int vIdx = 0; vIdx < 16; ++vIdx) {
    const double panPos = voices_[static_cast<size_t>(vIdx)].pan * panSpread_;
    const double ang = ((panPos + 1.0) * PI) * 0.25;
    panL_[static_cast<size_t>(vIdx)] = std::cos(ang);
    panR_[static_cast<size_t>(vIdx)] = std::sin(ang);
  }

  for (int i = 0; i < numSamples; ++i) {
    const double lfoVal = lfo_.process(lfoHz, sampleRate, lfoShape_);
    const double nSample = noise_.nextWhite();

    double sumL = 0.0;
    double sumR = 0.0;

    for (int vIdx = 0; vIdx < 16; ++vIdx) {
      ObVoice& v = voices_[static_cast<size_t>(vIdx)];
      if (v.ampEnv.stage == EnvStage::Idle) continue;

      const double fEnv = v.fltEnv.process(sampleRate, fAtk, fDec, fltSustain_, fRel);
      const double aEnv = v.ampEnv.process(sampleRate, aAtk, aDec, ampSustain_, aRel);

      double unisonSpread = 0.0;
      if (uni) {
        if (uniMono) {
          unisonSpread = (static_cast<double>(vIdx) - 3.5) * (0.03 + unisonDetune_ * 0.12);
        } else {
          unisonSpread =
              (((vIdx & 1) == 0 ? -1.0 : 1.0) * (0.025 + unisonDetune_ * 0.14)) +
              (static_cast<double>((vIdx >> 1) & 3) - 1.5) * 0.015 * unisonDetune_;
        }
      }
      const double pitchMod =
          lfoVal * lfoOscAmt_ * 3.0 + pitchBend_ * 2.0;
      const double noteBase =
          static_cast<double>(v.midi) + v.pitchOffset + envF.pitchOffsetSemis + unisonSpread + pitchMod;
      const double rawPw = pw_ + lfoVal * lfoPwmAmt_ * 0.35;
      double effPw = rawPw;
      if (rawPw > 0.88) effPw = 0.88 + 0.06 * std::tanh((rawPw - 0.88) / 0.06);
      else if (rawPw < 0.12) effPw = 0.12 - 0.06 * std::tanh((0.12 - rawPw) / 0.06);

      const double f1 = midiToHz(noteBase + osc1Pitch_ + v.prevOut2 * xmod_ * 14.0);
      const double raw1 = v.vco1.processSample(f1, sampleRate, WaveShape::Saw, effPw, d1);
      const bool w1 = v.vco1.wrapped;
      const double p1 = v.vco1.phase;
      double out1 = 0.0;
      if (osc1Saw_) out1 += raw1;
      if (osc1Pulse_) out1 += bandlimitedPulse(p1, v.vco1.lastDt, effPw);

      // Authentic V-Xa Voice Card 1520 F-ENV -> OSC 2 pitch modulation (A13 -> A4 4016 -> A2 CEM3340)
      const double f2 = midiToHz(noteBase + osc2Pitch_ + osc2Detune_ * 1.5 + fEnv * fEnvOsc2_ * 24.0);
      const double raw2 = v.vco2.processSample(
          f2,
          sampleRate,
          WaveShape::Saw,
          effPw,
          d2,
          osc2Sync_ && w1,
          p1,
          v.vco1.lastDt);
      const double p2 = v.vco2.phase;
      double out2 = 0.0;
      if (osc2Saw_) out2 += raw2;
      if (osc2Pulse_) out2 += bandlimitedPulse(p2, v.vco2.lastDt, effPw);
      v.prevOut2 = out2;

      const double voiceMix = out1 * 0.32 + out2 * o2MixGain + nSample * noiseLevel_ * 0.25;

      const double kbdOct = kbdTrack_ ? (static_cast<double>(v.midi - 48) / 12.0) : 0.0;
      const double cutHz =
          baseCutHz *
          fastExp2(kbdOct + fEnv * fltEnvAmt_ * 5.2 + lfoVal * lfoFltAmt_ * 3.5 + v.cutoffOffset);

      const double filtered = v.filter.process(
          voiceMix,
          cutHz,
          effRes,
          sampleRate,
          revision_,
          svfMorph_,
          svfBandpass_);
      const double amp = filtered * aEnv * computeVoiceAmpScale(v.velocity);
      sumL += amp * panL_[static_cast<size_t>(vIdx)];
      sumR += amp * panR_[static_cast<size_t>(vIdx)];
    }

    outL[i] = static_cast<float>(static_cast<double>(outL[i]) + safeAudioRail(sumL * norm));
    outR[i] = static_cast<float>(static_cast<double>(outR[i]) + safeAudioRail(sumR * norm));
  }
}

} // namespace VibeVolt::Dsp
