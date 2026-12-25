#include "NativeDspHost.h"
#include "LegacyAliases.h"
#include "../MacroState.h"
#include "../../generated/vibevolt_assets.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace VibeVolt::Dsp {

namespace {

using json = nlohmann::json;

constexpr std::array<const char*, 17> kChannelOrder = {
    "modelv", "vp8000", "mvs20",    "profit5", "vuno106",  "ovxa",    "shlol",
    "xd7",      "carp2600", "d808",  "d909",    "leandrum", "xpanda", "vdsv",
    "strina",   "wc259", "v303",
};

constexpr std::array<const char*, 6> kBpmInstrumentIds = {
    "shlol", "d808", "d909", "leandrum", "vdsv", "v303",
};

// 1-to-1 GM MIDI note mapping (GM drum map style — NO octave wrap-around!)
// Returns empty string_view when a note is unmapped.
std::string_view drumPadForMidiStatic(const std::string& drumId, int midi) noexcept {
  if (drumId == "d808") {
    switch (midi) {
      case 36: return "bd";
      case 37: return "rs";
      case 38: return "sd";
      case 39: return "cp";
      case 42: return "ch";
      case 43: return "lt";
      case 45: return "mt";
      case 46: return "oh";
      case 48: return "ht";
      case 49: return "cy";
      case 56: return "cb";
      default: return {};
    }
  }
  if (drumId == "d909") {
    switch (midi) {
      case 36: return "bd";
      case 37: return "rs";
      case 38: return "sd";
      case 39: return "cp";
      case 42: return "ch";
      case 43: return "lt";
      case 45: return "mt";
      case 46: return "oh";
      case 48: return "ht";
      case 49: return "cr";
      case 51: return "rd";
      default: return {};
    }
  }
  if (drumId == "leandrum") {
    switch (midi) {
      case 36: return "bd";
      case 37: return "ss";
      case 38: return "sd";
      case 39: return "cp";
      case 42: return "ch";
      case 43: return "lt";
      case 45: return "mt";
      case 46: return "oh";
      case 48: return "ht";
      case 49: return "cr";
      case 51: return "rd";
      case 54: return "tam";
      case 56: return "cb";
      case 63: return "cga";
      case 69: return "cab";
      default: return {};
    }
  }
  return {};
}

ParamVal jsonToParamVal(const json& v) {
  if (v.is_boolean()) return ParamVal::fromBool(v.get<bool>());
  if (v.is_number()) return ParamVal::fromNumber(v.get<double>());
  if (v.is_string()) return ParamVal::fromString(v.get<std::string>());
  return ParamVal::fromNumber(0.0);
}

json paramValToJson(const ParamVal& v) {
  switch (v.kind) {
    case ParamVal::Kind::Bool: return json(v.boolean);
    case ParamVal::Kind::String: return json(v.str);
    case ParamVal::Kind::Number:
    default:
      return json(std::isfinite(v.num) ? v.num : 0.0);
  }
}

} // namespace

NativeDspHost::NativeDspHost()
    : modelv_(std::make_unique<ModelVSynth>()),
      vp8000_(std::make_unique<Vp8000Synth>()),
      mvs20_(std::make_unique<Mvs20Synth>()),
      profit5_(std::make_unique<Profit5Synth>()),
      vuno106_(std::make_unique<Vuno106Synth>()),
      ovxa_(std::make_unique<OvXaSynth>()),
      shlol_(std::make_unique<ShLolSynth>()),
      xd7_(std::make_unique<Xd7Synth>()),
      carp2600_(std::make_unique<Carp2600Synth>()),
      xpanda_(std::make_unique<XpandaSynth>()),
      d808_(std::make_unique<D808DrumMachine>()),
      d909_(std::make_unique<D909DrumMachine>()),
      leandrum_(std::make_unique<LeanDrumMachine>()),
      vdsv_(std::make_unique<VdsVDrumMachine>()),
      strina_(std::make_unique<StrinaVSynth>()),
      wc259_(std::make_unique<West259Synth>()),
      acid_(std::make_unique<V303Synth>()),
      globalFxMirror_(createDefaultFxState()),
      mixL_(4096, 0.0f),
      mixR_(4096, 0.0f),
      chL_(4096, 0.0f),
      chR_(4096, 0.0f),
      telemetry_(std::make_shared<UiTelemetry>()) {
  globalFx_.outputFollowsComp = false;
  extFx_.setParams(extFxMirror_);
  for (int i = 0; i < MAX_MACROS; ++i) {
    macroStates_[static_cast<size_t>(i)] = MacroSlotState{
        i + 1, "MACRO " + std::to_string(i + 1), 0.0, false, true};
    macroValues_[static_cast<size_t>(i)] = 0.0;
  }
  for (int i = 0; i < MAX_MOD_LFOS; ++i) {
    auto& lfo = modLfos_[static_cast<size_t>(i)];
    lfo.id = i + 1;
    lfo.name = "LFO " + std::to_string(i + 1);
    lfo.visible = (i < 2);
    lfo.enabled = true;
    lfo.rate = (i == 0) ? 0.28 : 0.42;
    lfo.shape = (i == 1) ? ModLfoShape::Tri : ModLfoShape::Sine;
    lfo.depth = 1.0;
    lfo.rng = 0x9E3779B9u ^ static_cast<uint32_t>((i + 1) * 2654435761u);
  }
  for (int i = 0; i < MAX_MOD_ENVS; ++i) {
    auto& env = modEnvs_[static_cast<size_t>(i)];
    env.id = i + 1;
    env.name = "ENV " + std::to_string(i + 1);
    env.visible = (i < 2);
    env.enabled = true;
    env.trigger = (i == 1) ? ModEnvTrigger::Follow : ModEnvTrigger::Midi;
    env.attack = 0.06;
    env.decay = 0.34;
    env.sustain = 0.35;
    env.release = 0.28;
    env.depth = 1.0;
    env.sensitivity = 0.55;
    env.smoothing = 0.0;
  }

  for (int i = 0; i < NUM_CHANNELS; ++i) {
    auto& ch = channels_[static_cast<size_t>(i)];
    ch.id = kChannelOrder[static_cast<size_t>(i)];
    ch.busIndex = i + 1;
    ch.outputEnabled = true;
    ch.solo = false;
    ch.gain = kInternalHeadroomTrim;
    ch.pan = 0.0;
    ch.baseGain = kInternalHeadroomTrim;
    ch.basePan = 0.0;
    ch.envImpact = EnvironmentState{}; // enabled = false by default -> 0.0 drift
    ch.channelFxMirror = createDefaultFxState();
    channelIndexById_[ch.id] = i;
  }

  channels_[channelIndexById_["modelv"]].synth = modelv_.get();
  channels_[channelIndexById_["vp8000"]].synth = vp8000_.get();
  channels_[channelIndexById_["mvs20"]].synth = mvs20_.get();
  channels_[channelIndexById_["profit5"]].synth = profit5_.get();
  channels_[channelIndexById_["vuno106"]].synth = vuno106_.get();
  channels_[channelIndexById_["ovxa"]].synth = ovxa_.get();
  channels_[channelIndexById_["shlol"]].synth = shlol_.get();
  channels_[channelIndexById_["xd7"]].synth = xd7_.get();
  channels_[channelIndexById_["carp2600"]].synth = carp2600_.get();
  channels_[channelIndexById_["xpanda"]].synth = xpanda_.get();
  channels_[channelIndexById_["strina"]].synth = strina_.get();
  channels_[channelIndexById_["wc259"]].synth = wc259_.get();
  channels_[channelIndexById_["v303"]].synth = acid_.get();

  channels_[channelIndexById_["d808"]].drum = d808_.get();
  channels_[channelIndexById_["d909"]].drum = d909_.get();
  channels_[channelIndexById_["leandrum"]].drum = leandrum_.get();
  channels_[channelIndexById_["vdsv"]].drum = vdsv_.get();

  propagateSyncBpm(hostBpm_);
  propagateEnvironment();

  loadParamMapJson(std::string(
      reinterpret_cast<const char*>(VibeVolt::Assets::PARAM_MAP_JSON_BYTES),
      VibeVolt::Assets::PARAM_MAP_JSON_SIZE));
}

bool NativeDspHost::isClockInstrument(const std::string& id) noexcept {
  for (const char* cid : kBpmInstrumentIds) {
    if (id == cid) return true;
  }
  return false;
}

int NativeDspHost::getSourceCacheIdx(const std::string& source) noexcept {
  if (source == "modWheel") return SRC_IDX_MW;
  if (source == "velocity") return SRC_IDX_VEL;
  if (source.size() >= 6 && source.compare(0, 5, "macro") == 0) {
    const int m = std::atoi(source.c_str() + 5);
    if (m >= 1 && m <= MAX_MACROS) return SRC_IDX_MACRO_BASE + (m - 1);
  }
  if (source.size() >= 4 && source.compare(0, 3, "lfo") == 0) {
    const int idx = std::atoi(source.c_str() + 3);
    if (idx >= 1 && idx <= MAX_MOD_LFOS) return SRC_IDX_LFO_BASE + (idx - 1);
  }
  if (source.size() >= 4 && source.compare(0, 3, "env") == 0) {
    const int idx = std::atoi(source.c_str() + 3);
    if (idx >= 1 && idx <= MAX_MOD_ENVS) return SRC_IDX_ENV_BASE + (idx - 1);
  }
  return -1;
}

ModLfoShape NativeDspHost::parseLfoShape(const std::string& s) noexcept {
  if (s == "tri") return ModLfoShape::Tri;
  if (s == "sawUp" || s == "saw") return ModLfoShape::SawUp;
  if (s == "sawDown" || s == "ramp") return ModLfoShape::SawDown;
  if (s == "square" || s == "sq") return ModLfoShape::Square;
  if (s == "sh" || s == "sampleHold") return ModLfoShape::SampleHold;
  if (s == "smoothRnd" || s == "smooth") return ModLfoShape::SmoothRnd;
  if (s == "expDecay" || s == "exp") return ModLfoShape::ExpDecay;
  if (s == "step8") return ModLfoShape::Step8;
  if (s == "bounce") return ModLfoShape::Bounce;
  if (s == "tresillo") return ModLfoShape::Tresillo;
  if (s == "euclid5") return ModLfoShape::Euclid5;
  return ModLfoShape::Sine;
}

std::string NativeDspHost::lfoShapeToString(ModLfoShape s) {
  switch (s) {
    case ModLfoShape::Sine: return "sine";
    case ModLfoShape::Tri: return "tri";
    case ModLfoShape::SawUp: return "sawUp";
    case ModLfoShape::SawDown: return "sawDown";
    case ModLfoShape::Square: return "square";
    case ModLfoShape::SampleHold: return "sh";
    case ModLfoShape::SmoothRnd: return "smoothRnd";
    case ModLfoShape::Step8: return "step8";
    case ModLfoShape::Bounce: return "bounce";
    case ModLfoShape::Tresillo: return "tresillo";
    case ModLfoShape::Euclid5: return "euclid5";
    case ModLfoShape::ExpDecay: return "expDecay";
  }
  return "sine";
}

ModEnvTrigger NativeDspHost::parseEnvTrigger(const std::string& s) noexcept {
  if (s == "extFollow") return ModEnvTrigger::ExternalFollow;
  if (s == "follow") return ModEnvTrigger::Follow;
  if (s == "transient" || s == "trans") return ModEnvTrigger::Transient;
  if (s == "pad" || s == "drum") return ModEnvTrigger::Pad;
  if (s == "step" || s == "seq") return ModEnvTrigger::Step;
  return ModEnvTrigger::Midi;
}

std::string NativeDspHost::envTriggerToString(ModEnvTrigger t) {
  switch (t) {
    case ModEnvTrigger::Midi: return "midi";
    case ModEnvTrigger::ExternalFollow: return "extFollow";
    case ModEnvTrigger::Follow: return "follow";
    case ModEnvTrigger::Transient: return "transient";
    case ModEnvTrigger::Pad: return "pad";
    case ModEnvTrigger::Step: return "step";
  }
  return "midi";
}

double NativeDspHost::normalizeParamValue(const ParamDef& def, const ParamVal& raw) {
  if (def.kind == "bool") {
    return raw.asBool() ? 1.0 : 0.0;
  }
  if (def.kind == "enum" && def.options.size() > 1) {
    const std::string s = raw.asString();
    int idx = 0;
    for (size_t i = 0; i < def.options.size(); ++i) {
      if (def.options[i] == s) {
        idx = static_cast<int>(i);
        break;
      }
    }
    return static_cast<double>(idx) / static_cast<double>(def.options.size() - 1);
  }
  const double span = (def.max - def.min) != 0.0 ? (def.max - def.min) : 1.0;
  return clamp((raw.asNumber(def.min) - def.min) / span, 0.0, 1.0);
}

ParamVal NativeDspHost::denormalizeParamValue(const ParamDef& def, double norm) {
  const double n = clamp(std::isfinite(norm) ? norm : 0.0, 0.0, 1.0);
  if (def.kind == "bool") {
    return ParamVal::fromBool(n >= 0.5);
  }
  if (def.kind == "enum" && !def.options.empty()) {
    const int maxIdx = static_cast<int>(def.options.size()) - 1;
    const int idx = std::clamp(static_cast<int>(std::llround(n * maxIdx)), 0, maxIdx);
    return ParamVal::fromString(def.options[static_cast<size_t>(idx)]);
  }
  double val = def.min + n * (def.max - def.min);
  if (def.kind == "int" || def.step == 1.0) {
    val = std::round(val);
  } else if (def.step > 0.0) {
    val = std::round(val / def.step) * def.step;
  }
  return ParamVal::fromNumber(val);
}

void NativeDspHost::loadParamMapJson(const std::string& rawJson) {
  if (rawJson.empty()) return;
  try {
    const auto doc = json::parse(rawJson);
    if (!doc.contains("params") || !doc["params"].is_array()) return;

    paramByVstId_.clear();
    vstIdByCanonical_.clear();
    normalizedCache_.clear();

    for (const auto& item : doc["params"]) {
      ParamDef def;
      def.vstId = item.at("vstId").get<uint32_t>();
      def.canonicalId = item.value("canonicalId", "");
      def.scope = item.value("scope", "");
      def.instrumentId = item.value("instrumentId", "");
      def.key = item.value("key", "");
      def.kind = item.value("kind", "float");
      def.min = item.value("min", 0.0);
      def.max = item.value("max", 1.0);
      def.step = item.value("step", 0.0);
      def.defaultNormalized = item.value("defaultNormalized", 0.0);
      if (item.contains("options") && item["options"].is_array()) {
        for (const auto& opt : item["options"]) {
          def.options.push_back(opt.get<std::string>());
        }
      }
      def.defaultValue = denormalizeParamValue(def, def.defaultNormalized);
      vstIdByCanonical_[def.canonicalId] = def.vstId;
      normalizedCache_[def.vstId] = def.defaultNormalized;
      paramByVstId_.emplace(def.vstId, std::move(def));
    }
  } catch (...) {
    // Keep plugin functional even if param-map.json is malformed
  }
}

void NativeDspHost::initDefaultPresets() {
  importStateJson(MacroSlots::factoryState());
}

NativeDspHost::ChannelSlot* NativeDspHost::findChannel(const std::string& id) {
  auto it = channelIndexById_.find(id);
  if (it == channelIndexById_.end()) return nullptr;
  return &channels_[static_cast<size_t>(it->second)];
}

const NativeDspHost::ChannelSlot* NativeDspHost::findChannel(const std::string& id) const {
  auto it = channelIndexById_.find(id);
  if (it == channelIndexById_.end()) return nullptr;
  return &channels_[static_cast<size_t>(it->second)];
}

bool NativeDspHost::isModSourceEnabled(const std::string& source) const noexcept {
  if (source == "modWheel") return modWheelEnabled_;
  if (source == "velocity") return velocityEnabled_;
  if (source.size() >= 6 && source.compare(0, 5, "macro") == 0) {
    const int idx = std::atoi(source.c_str() + 5) - 1;
    if (idx >= 0 && idx < MAX_MACROS) return macroStates_[static_cast<size_t>(idx)].enabled;
  }
  if (source.size() >= 4 && source.compare(0, 3, "lfo") == 0) {
    const int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_LFOS) return modLfos_[static_cast<size_t>(idx)].enabled;
  }
  if (source.size() >= 4 && source.compare(0, 3, "env") == 0) {
    const int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_ENVS) return modEnvs_[static_cast<size_t>(idx)].enabled;
  }
  return true;
}

double NativeDspHost::getModSourceValue(const std::string& source) const noexcept {
  if (source == "modWheel") return modWheelVal_;
  if (source == "velocity") return velocityVal_;
  if (source.size() >= 6 && source.compare(0, 5, "macro") == 0) {
    const int idx = std::atoi(source.c_str() + 5) - 1;
    if (idx >= 0 && idx < MAX_MACROS) return macroValues_[static_cast<size_t>(idx)];
  }
  if (source.size() >= 4 && source.compare(0, 3, "lfo") == 0) {
    const int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_LFOS) return modLfos_[static_cast<size_t>(idx)].outVal;
  }
  if (source.size() >= 4 && source.compare(0, 3, "env") == 0) {
    const int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_ENVS) return modEnvs_[static_cast<size_t>(idx)].outVal;
  }
  return 0.0;
}

double NativeDspHost::computeModulatedModParam(double baseVal, const std::string& targetId) const noexcept {
  if (modRoutes_.empty()) return baseVal;
  double delta = 0.0;
  bool matched = false;
  for (const auto& rt : modRoutes_) {
    if (rt.target != targetId) continue;
    if (!isModSourceEnabled(rt.source)) continue;
    matched = true;
    const double srcVal = getModSourceValue(rt.source);
    const double rMin = std::min(rt.min, rt.max);
    const double rMax = std::max(rt.min, rt.max);
    const double span = rMax - rMin;
    const double u = rt.bipolar ? (srcVal * 2.0 - 1.0) : srcVal;
    delta += u * rt.depth * span * (rt.bipolar ? 0.5 : 1.0);
  }
  if (!matched) return baseVal;
  return clamp(baseVal + delta, 0.0, 1.0);
}

double NativeDspHost::computeModulatedNumericValue(
    double baseVal,
    double pMin,
    double pMax,
    double step,
    const std::string& targetId) const noexcept {
  const double fullSpan = pMax - pMin;
  if (fullSpan <= 0.0 || modRoutes_.empty()) return baseVal;

  double delta = 0.0;
  double boundLo = baseVal;
  double boundHi = baseVal;
  bool matched = false;

  for (const auto& rt : modRoutes_) {
    if (rt.target != targetId) continue;
    if (!isModSourceEnabled(rt.source)) continue;
    matched = true;
    const double srcVal = getModSourceValue(rt.source);
    const double rMin = std::min(rt.min, rt.max);
    const double rMax = std::max(rt.min, rt.max);
    const double winLo = pMin + rMin * fullSpan;
    const double winHi = pMin + rMax * fullSpan;
    const double span = winHi - winLo;
    if (winLo < boundLo) boundLo = winLo;
    if (winHi > boundHi) boundHi = winHi;

    const double u = rt.bipolar ? srcVal * 2.0 - 1.0 : srcVal;
    delta += u * rt.depth * span * (rt.bipolar ? 0.5 : 1.0);
  }

  if (!matched) return baseVal;
  double out = baseVal + delta;
  const double effLo = std::max(pMin, boundLo);
  const double effHi = std::min(pMax, boundHi);
  if (out < effLo) out = effLo;
  if (out > effHi) out = effHi;
  if (step >= 1.0) {
    out = std::round(out / step) * step;
  }
  return out;
}

void NativeDspHost::clearDrumMachinePattern(ChannelSlot& ch) {
  drumPatternsMirror_[ch.id].clear();
  drumAccentsMirror_[ch.id].fill(false);
  if (!ch.drum) return;
  auto clearVoices = [&](const auto& voiceList) {
    for (const auto sv : voiceList) {
      const std::string vid(sv);
      for (int s = 0; s < 16; ++s) {
        ch.drum->setPatternStep(s, vid, false, 0);
      }
    }
  };
  if (ch.id == "d808") clearVoices(D808_VOICES);
  else if (ch.id == "d909") clearVoices(D909_VOICES);
  else if (ch.id == "leandrum") clearVoices(LEAN_VOICES);
  else if (ch.id == "vdsv") clearVoices(VDSV_VOICES);
}

void NativeDspHost::setChannelDspEnabled(ChannelSlot& ch, bool enabled) {
  if (ch.dspEnabled == enabled) return;
  ch.dspEnabled = enabled;

  const int ci = channelIndexById_.count(ch.id) ? channelIndexById_[ch.id] : -1;

  if (!enabled) {
    // Completely disconnect module from DSP circuit and free instrument & Channel FX heap memory
    ch.heldNotes.clear();
    ch.seqActive = false;
    ch.awakeFrames = 0;
    ch.peakL = 0.0;
    ch.peakR = 0.0;
    ch.paramMirror["seqPlaying"] = ParamVal::fromBool(false);
    ch.fx.releaseMemory();

    ch.synth = nullptr;
    ch.drum = nullptr;
    if (ch.id == "modelv") modelv_.reset();
    else if (ch.id == "vp8000") vp8000_.reset();
    else if (ch.id == "mvs20") mvs20_.reset();
    else if (ch.id == "profit5") profit5_.reset();
    else if (ch.id == "vuno106") vuno106_.reset();
    else if (ch.id == "ovxa") ovxa_.reset();
    else if (ch.id == "shlol") shlol_.reset();
    else if (ch.id == "xd7") xd7_.reset();
    else if (ch.id == "carp2600") carp2600_.reset();
    else if (ch.id == "xpanda") xpanda_.reset();
    else if (ch.id == "d808") d808_.reset();
    else if (ch.id == "d909") d909_.reset();
    else if (ch.id == "leandrum") leandrum_.reset();
    else if (ch.id == "vdsv") vdsv_.reset();
    else if (ch.id == "strina") strina_.reset();
    else if (ch.id == "wc259") wc259_.reset();
    else if (ch.id == "v303") acid_.reset();

    syncHeldNotesTelemetry();
    if (telemetry_ && ci >= 0 && ci < NUM_CHANNELS) {
      telemetry_->peakL[static_cast<size_t>(ci)].store(0.0f, std::memory_order_relaxed);
      telemetry_->peakR[static_cast<size_t>(ci)].store(0.0f, std::memory_order_relaxed);
      telemetry_->chActive[static_cast<size_t>(ci)].store(0, std::memory_order_relaxed);
      telemetry_->seqStep[static_cast<size_t>(ci)].store(-1, std::memory_order_relaxed);
      telemetry_->patternSlot[static_cast<size_t>(ci)].store(-1, std::memory_order_relaxed);
      telemetry_->chDspEnabled[static_cast<size_t>(ci)].store(0, std::memory_order_relaxed);
    }
    return;
  }

  // Power back ON: recreate instrument instance & re-hydrate all mirrored params/patterns/cables/FX
  if (ch.id == "modelv") { modelv_ = std::make_unique<ModelVSynth>(); ch.synth = modelv_.get(); }
  else if (ch.id == "vp8000") { vp8000_ = std::make_unique<Vp8000Synth>(); ch.synth = vp8000_.get(); }
  else if (ch.id == "mvs20") { mvs20_ = std::make_unique<Mvs20Synth>(); ch.synth = mvs20_.get(); }
  else if (ch.id == "profit5") { profit5_ = std::make_unique<Profit5Synth>(); ch.synth = profit5_.get(); }
  else if (ch.id == "vuno106") { vuno106_ = std::make_unique<Vuno106Synth>(); ch.synth = vuno106_.get(); }
  else if (ch.id == "ovxa") { ovxa_ = std::make_unique<OvXaSynth>(); ch.synth = ovxa_.get(); }
  else if (ch.id == "shlol") { shlol_ = std::make_unique<ShLolSynth>(); ch.synth = shlol_.get(); }
  else if (ch.id == "xd7") { xd7_ = std::make_unique<Xd7Synth>(); ch.synth = xd7_.get(); }
  else if (ch.id == "carp2600") { carp2600_ = std::make_unique<Carp2600Synth>(); ch.synth = carp2600_.get(); }
  else if (ch.id == "xpanda") { xpanda_ = std::make_unique<XpandaSynth>(); ch.synth = xpanda_.get(); }
  else if (ch.id == "strina") { strina_ = std::make_unique<StrinaVSynth>(); ch.synth = strina_.get(); }
  else if (ch.id == "wc259") { wc259_ = std::make_unique<West259Synth>(); ch.synth = wc259_.get(); }
  else if (ch.id == "v303") { acid_ = std::make_unique<V303Synth>(); ch.synth = acid_.get(); }
  else if (ch.id == "d808") { d808_ = std::make_unique<D808DrumMachine>(); ch.drum = d808_.get(); }
  else if (ch.id == "d909") { d909_ = std::make_unique<D909DrumMachine>(); ch.drum = d909_.get(); }
  else if (ch.id == "leandrum") { leandrum_ = std::make_unique<LeanDrumMachine>(); ch.drum = leandrum_.get(); }
  else if (ch.id == "vdsv") { vdsv_ = std::make_unique<VdsVDrumMachine>(); ch.drum = vdsv_.get(); }

  if (ch.synth) {
    ch.synth->setEnvironment(envImpact_);
    ch.synth->setParam("syncBpm", ParamVal::fromNumber(clamp(hostBpm_, 20.0, 300.0)));
    ch.synth->setParams(ch.paramMirror);
    ch.synth->setModWheel(modWheelEnabled_ ? modWheelVal_ : 0.0);
  }
  if (ch.drum) {
    ch.drum->setEnvironment(envImpact_);
    ch.drum->setParams(ch.paramMirror);
    if (auto it = drumPatternsMirror_.find(ch.id); it != drumPatternsMirror_.end()) {
      const auto& acc = drumAccentsMirror_[ch.id];
      for (const auto& [vid, arr] : it->second) {
        for (int s = 0; s < 16; ++s) {
          ch.drum->setPatternStep(s, vid, arr[static_cast<size_t>(s)], acc[static_cast<size_t>(s)] ? 1 : 0);
        }
      }
    }
  }
  if (ch.id == "mvs20" && mvs20_) {
    mvs20_->setPatchCables(mvs20CablesMirror_);
  }
  if (ch.id == "v303" && acid_) acid_->steps = acidMirror_;
  if (ch.id == "shlol" && shlol_) {
    for (size_t i = 0; i < 16; ++i) shlol_->seqNotes[i] = shlolNotesMirror_[i];
  }
  applyPatternChainMirrorToChannel(ch);
  ch.fx.setParam("syncBpm", ParamVal::fromNumber(clamp(hostBpm_, 20.0, 300.0)));
  ch.fx.setParams(ch.channelFxMirror);

  // Reapply any active modulation routes targeting this instrument or its channel FX
  const std::string instPfx = ch.id + ".";
  const std::string fxPfx = "fx." + ch.id + ".";
  for (const auto& tgt : modulatedTargets_) {
    if (tgt.compare(0, instPfx.size(), instPfx) == 0 || tgt.compare(0, fxPfx.size(), fxPfx) == 0) {
      applyEffectiveValueForTarget(tgt);
    }
  }
  syncVoiceAmpVelModForChannel(ch);

  if (telemetry_ && ci >= 0 && ci < NUM_CHANNELS) {
    telemetry_->chDspEnabled[static_cast<size_t>(ci)].store(1, std::memory_order_relaxed);
  }
}

void NativeDspHost::wakeChannel(ChannelSlot& ch, int frames) {
  if (!ch.dspEnabled) return;
  if (frames > ch.awakeFrames) ch.awakeFrames = frames;
}

bool NativeDspHost::checkContinuousDrone(const ChannelSlot& ch) const noexcept {
  if (!ch.dspEnabled) return false;
  auto getBool = [&](const char* key) -> bool {
    auto it = ch.paramMirror.find(key);
    return it != ch.paramMirror.end() && it->second.asBool();
  };
  auto getNum = [&](const char* key) -> double {
    auto it = ch.paramMirror.find(key);
    return it != ch.paramMirror.end() ? it->second.asNumber(0.0) : 0.0;
  };
  if (ch.id == "modelv" && getBool("a440On")) return true;
  if (ch.id == "v303" && getBool("seqPlaying")) return true;
  if (ch.id == "shlol" && (getBool("seqPlaying") || getBool("holdOn"))) return true;
  if (ch.id == "carp2600" && (getNum("vcaInitialGain") > 0.005 || getNum("vcfDirect") > 0.005)) return true;
  if ((ch.id == "profit5" || ch.id == "ovxa") && getBool("hold")) return true;
  if (ch.id == "wc259" && (getNum("lpgOffset") > 0.03 || getBool("f1Loop"))) return true;
  return false;
}

void NativeDspHost::propagateEnvironmentForChannel(ChannelSlot& ch) {
  if (ch.synth) ch.synth->setEnvironment(ch.envImpact);
  if (ch.drum) ch.drum->setEnvironment(ch.envImpact);
}

void NativeDspHost::propagateEnvironment() {
  for (auto& ch : channels_) {
    propagateEnvironmentForChannel(ch);
  }
}

void NativeDspHost::propagateSyncBpm(double bpm) {
  const double safeBpm = clamp(bpm, 20.0, 300.0);
  const ParamVal v = ParamVal::fromNumber(safeBpm);
  for (auto& ch : channels_) {
    if (ch.synth) ch.synth->setParam("syncBpm", v);
    ch.fx.setParam("syncBpm", v);
  }
  globalFx_.setParam("syncBpm", v);
  extFx_.setParam("syncBpm", v);
}

void NativeDspHost::setInstrumentBpmDirect(ChannelSlot& ch, double bpm) {
  const double safeBpm = clamp(bpm, 40.0, 240.0);
  const ParamVal v = ParamVal::fromNumber(safeBpm);
  ch.paramMirror["bpm"] = v;
  if (ch.synth) ch.synth->setParam("bpm", v);
  if (ch.drum) ch.drum->setParam("bpm", v);
}

double NativeDspHost::circularStepDistance(int aStep, double aFrac, int bStep, double bFrac) noexcept {
  const double aPos = std::fmod(std::fmod(static_cast<double>(aStep & 15) + (1.0 - clamp(aFrac, 0.0, 1.0)), 16.0) + 16.0, 16.0);
  const double bPos = std::fmod(std::fmod(static_cast<double>(bStep & 15) + (1.0 - clamp(bFrac, 0.0, 1.0)), 16.0) + 16.0, 16.0);
  double diff = std::abs(aPos - bPos);
  if (diff > 8.0) diff = 16.0 - diff;
  return diff;
}

bool NativeDspHost::getClockPos(const ChannelSlot& ch, double sr, SequencerClockPosition& out) const {
  if (ch.synth) return ch.synth->getClockPosition(sr, out);
  if (ch.drum) return ch.drum->getClockPosition(sr, out);
  return false;
}

void NativeDspHost::alignClockPos(ChannelSlot& ch, int step, double frac, double sr) {
  if (ch.synth) ch.synth->alignClockPosition(step, frac, sr);
  if (ch.drum) ch.drum->alignClockPosition(step, frac, sr);
}

void NativeDspHost::alignSyncedToReference(ChannelSlot& ch, const std::string& refId) {
  if (hasHostClock_ && hostPlaying_ && std::isfinite(lastHostPpq_)) {
    const double total16ths = std::max(0.0, lastHostPpq_ * 4.0);
    const int step = static_cast<int>(std::floor(total16ths)) & 15;
    const double elapsed = total16ths - std::floor(total16ths);
    alignClockPos(ch, step, clamp(1.0 - elapsed, 0.0, 1.0), lastSampleRate_);
    return;
  }
  std::vector<std::string> candidates;
  if (!refId.empty()) candidates.push_back(refId);
  for (const char* cid : kBpmInstrumentIds) candidates.emplace_back(cid);
  for (const auto& cid : candidates) {
    if (cid == ch.id) continue;
    if (const auto* other = findChannel(cid)) {
      SequencerClockPosition pos{};
      if (getClockPos(*other, lastSampleRate_, pos) && pos.playing) {
        alignClockPos(ch, pos.step, pos.frac, lastSampleRate_);
        return;
      }
    }
  }
}

void NativeDspHost::applyDawBpmToSynced(double bpm, bool hasPpq, double ppq, bool playing) {
  const double targetBpm = clamp(bpm, 40.0, 240.0);
  const bool validPpq = hasPpq && std::isfinite(ppq) && playing;
  const double total16ths = validPpq ? std::max(0.0, ppq * 4.0) : 0.0;
  const int targetStep = static_cast<int>(std::floor(total16ths)) & 15;
  const double targetFrac = clamp(1.0 - (total16ths - std::floor(total16ths)), 0.0, 1.0);

  for (const char* cid : kBpmInstrumentIds) {
    auto* ch = findChannel(cid);
    if (!ch) continue;
    auto it = ch->paramMirror.find("dawSync");
    if (it == ch->paramMirror.end() || !it->second.asBool()) continue;
    setInstrumentBpmDirect(*ch, targetBpm);
    if (validPpq) {
      SequencerClockPosition pos{};
      if (getClockPos(*ch, lastSampleRate_, pos) && pos.playing) {
        if (circularStepDistance(pos.step, pos.frac, targetStep, targetFrac) > 0.25) {
          alignClockPos(*ch, targetStep, targetFrac, lastSampleRate_);
        }
      }
    }
  }
}

void NativeDspHost::setHostTransport(double bpm, bool playing, bool hasPpq, double ppq, bool hasHostClock) {
  const double prevHostBpm = hostBpm_;
  const bool wasHostPlaying = hostPlaying_;
  hostBpm_ = clamp(bpm, 40.0, 240.0);
  hasHostClock_ = hasHostClock;
  hostPlaying_ = playing;
  if (hasPpq && std::isfinite(ppq)) lastHostPpq_ = ppq;
  if (std::abs(hostBpm_ - prevHostBpm) > 0.001) {
    propagateSyncBpm(hostBpm_);
    auto it = vstIdByCanonical_.find("studio.hostBpm");
    if (it != vstIdByCanonical_.end()) {
      auto defIt = paramByVstId_.find(it->second);
      if (defIt != paramByVstId_.end()) {
        normalizedCache_[it->second] = normalizeParamValue(defIt->second, ParamVal::fromNumber(hostBpm_));
      }
    }
  }
  // B7: Host Stop = Panic — triggers strictly on DAW play -> stop transition so standalone jamming is never blocked.
  // FX racks (reverb/delay) are NOT reset so wet tails decay naturally.
  if (wasHostPlaying && !playing && hostStopPanic_) {
    for (int idx = 0; idx < NUM_CHANNELS; ++idx) {
      auto& ch = channels_[static_cast<size_t>(idx)];
      ch.heldNotes.clear();
      if (ch.synth) {
        ch.synth->allNotesOff();
      }
      if (isClockInstrument(ch.id)) {
        ch.seqActive = false;
        ch.paramMirror["seqPlaying"] = ParamVal::fromBool(false);
        if (ch.drum) {
          ch.drum->setSequencerState(false, hostBpm_);
          ch.drum->setStepRepeat(false, 2);
        } else if ((ch.id == "shlol" || ch.id == "v303") && ch.synth) {
          ch.synth->setParam("seqPlaying", ParamVal::fromBool(false));
          ch.synth->setStepRepeat(false, 2);
        }
        if (telemetry_) {
          telemetry_->seqStep[static_cast<size_t>(idx)].store(-1, std::memory_order_relaxed);
          telemetry_->chSeqPlaying[static_cast<size_t>(idx)].store(0, std::memory_order_relaxed);
        }
      }
    }
    syncHeldNotesTelemetry();
  }
  applyDawBpmToSynced(hostBpm_, hasPpq, ppq, hostPlaying_);
}

void NativeDspHost::applyVelocityForNoteOn(double velocity) {
  if (!velocityEnabled_) return;
  velocityRaw_ = clamp(velocity, 0.0, 1.0);
  velocityVal_ = SynthInstrument::shapeVelocity(velocityRaw_, velocityCurve_, velocityDeadMin_, velocityDeadMax_);
  for (const auto& t : sourceTargetCache_[SRC_IDX_VEL]) {
    applyEffectiveValueForTarget(t);
  }
}

void NativeDspHost::syncHeldNotesTelemetry() noexcept {
  if (!telemetry_) return;
  uint64_t lo = 0;
  uint64_t hi = 0;
  for (const auto& ch : channels_) {
    lo |= ch.heldNotes.bits[0];
    hi |= ch.heldNotes.bits[1];



  }
  telemetry_->heldNotesLo.store(lo, std::memory_order_relaxed);
  telemetry_->heldNotesHi.store(hi, std::memory_order_relaxed);
}

void NativeDspHost::noteOn(int midi, double velocity, const std::string& targetId) {
  if (telemetry_) {
    telemetry_->lastMidiNote.store(midi, std::memory_order_relaxed);
    telemetry_->lastMidiVelocity.store(static_cast<float>(clamp(velocity, 0.0, 1.0)), std::memory_order_relaxed);
    telemetry_->lastMidiSeq.fetch_add(1u, std::memory_order_release);
  }
  const std::string& id = targetId.empty() ? activeId_ : targetId;
  auto* ch = findChannel(id);
  if (!ch) return;
  if (!ch->dspEnabled) setChannelDspEnabled(*ch, true);
  ch->heldNotes.insert(midi);

  wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.15)));
  const double effVel = velocityEnabled_ ? clamp(velocity, 0.0, 1.0) : 1.0;
  applyVelocityForNoteOn(velocity);
  retriggerModLfos();
  if (ch->synth) {
    triggerModEnvs(ModEnvTrigger::Midi, effVel);
    ch->synth->noteOn(midi, effVel);
  } else if (ch->drum) {
    std::string_view padId;
    if (ch->id == "vdsv" && vdsv_) {
      padId = vdsv_->padIdForMidi(midi);
    } else {
      padId = drumPadForMidiStatic(ch->id, midi);
    }
    if (!padId.empty()) {
      triggerModEnvs(ModEnvTrigger::Pad, effVel);
      ch->drum->triggerPad(std::string(padId), effVel);
    }
  }
  // Only live input fans out. Keep sequencer/targeted messages local and
  // trigger global envelopes once. Note-off follows heldNotes even after unpin.
  if (targetId.empty()) {
    bool triggered = !!ch->synth;
    for (auto& layer : channels_) {
      if (&layer == ch || !layer.midiPin || !layer.synth || !layer.dspEnabled) continue;
      if (!triggered) triggerModEnvs(ModEnvTrigger::Midi, effVel);
      triggered = true;
      layer.heldNotes.insert(midi);
      wakeChannel(layer, static_cast<int>(std::llround(lastSampleRate_ * 0.15)));
      layer.synth->noteOn(midi, effVel);
    }

  }
  syncHeldNotesTelemetry();
}

void NativeDspHost::noteOff(int midi, const std::string& targetId) {
  if (targetId.empty()) {
    bool matchedAny = false;
    bool anyHeldLeft = false;
    for (auto& ch : channels_) {
      if (ch.heldNotes.erase(midi) > 0) {
        matchedAny = true;
        if (ch.dspEnabled) {
          wakeChannel(ch, static_cast<int>(std::llround(lastSampleRate_ * 0.12)));
          if (ch.synth) ch.synth->noteOff(midi);
        }
      }
      if (!ch.heldNotes.empty()) anyHeldLeft = true;
    }
    if (!matchedAny) {
      if (auto* ch = findChannel(activeId_)) {
        if (ch->dspEnabled) {
          wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.12)));
          if (ch->synth) ch->synth->noteOff(midi);
        }
      }
    }
    if (!anyHeldLeft) releaseModEnvs(ModEnvTrigger::Midi);
    syncHeldNotesTelemetry();
    return;
  }
  auto* ch = findChannel(targetId);
  if (!ch) return;
  const bool erased = (ch->heldNotes.erase(midi) > 0);
  if (!erased) {
    for (auto& other : channels_) {
      if (&other == ch) continue;
      if (other.heldNotes.erase(midi) > 0 && other.dspEnabled) {
        wakeChannel(other, static_cast<int>(std::llround(lastSampleRate_ * 0.12)));
        if (other.synth) other.synth->noteOff(midi);
      }
    }
  }
  bool anyHeldLeft = false;
  for (const auto& c : channels_) {
    if (!c.heldNotes.empty()) { anyHeldLeft = true; break; }
  }
  if (!anyHeldLeft) releaseModEnvs(ModEnvTrigger::Midi);
  syncHeldNotesTelemetry();
  if (!ch->dspEnabled) return;
  wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.12)));
  if (ch->synth) ch->synth->noteOff(midi);
}

void NativeDspHost::allNotesOff(const std::string& targetId) {
  if (!targetId.empty()) {
    if (auto* ch = findChannel(targetId)) {
      ch->heldNotes.clear();
      ch->seqActive = false;
      ch->awakeFrames = 0;
      ch->uiActiveHoldFrames = 0;
      if (ch->synth) ch->synth->allNotesOff();
      if (ch->drum) {
        const bool synced = ch->paramMirror.count("dawSync") && ch->paramMirror["dawSync"].asBool();
        const double keepBpm = synced ? hostBpm_
                                      : (ch->paramMirror.count("bpm") ? ch->paramMirror["bpm"].asNumber(120.0) : 120.0);
        ch->drum->setSequencerState(false, keepBpm);
        ch->drum->setStepRepeat(false, 2);
        ch->drum->stopAllVoices();
      }
      if ((ch->id == "shlol" || ch->id == "v303") && ch->synth) {
        ch->synth->setParam("seqPlaying", ParamVal::fromBool(false));
        ch->synth->setStepRepeat(false, 2);
        ch->paramMirror["seqPlaying"] = ParamVal::fromBool(false);
      }
      ch->fx.reset();
    }
    globalFx_.reset();
    syncHeldNotesTelemetry();
    return;
  }
  pitchBendVal_ = 0.0;
  for (auto& ch : channels_) {
    ch.heldNotes.clear();
    ch.seqActive = false;
    ch.awakeFrames = 0;
    ch.uiActiveHoldFrames = 0;
    if (ch.synth) {
      ch.synth->setPitchBend(0.0);
      ch.synth->allNotesOff();
    }
    if (ch.drum) {
      const bool synced = ch.paramMirror.count("dawSync") && ch.paramMirror["dawSync"].asBool();
      const double keepBpm = synced ? hostBpm_
                                    : (ch.paramMirror.count("bpm") ? ch.paramMirror["bpm"].asNumber(120.0) : 120.0);
      ch.drum->setSequencerState(false, keepBpm);
      ch.drum->setStepRepeat(false, 2);
      ch.drum->stopAllVoices();
    }
    if ((ch.id == "shlol" || ch.id == "v303") && ch.synth) {
      ch.synth->setParam("seqPlaying", ParamVal::fromBool(false));
      ch.synth->setStepRepeat(false, 2);
      ch.paramMirror["seqPlaying"] = ParamVal::fromBool(false);
    }
    ch.fx.reset();
  }
  globalFx_.reset();
  extFx_.reset();
  syncHeldNotesTelemetry();
}

void NativeDspHost::setPitchBendRange(double semitones, bool manual) {
  userPitchBendRange_ = clamp(semitones, 1.0, 48.0);
  if (manual) dawPitchBendRange_ = 0.0;
  pitchBendRangeSemitones_ = dawPitchBendRange_ > 0.0 ? dawPitchBendRange_ : userPitchBendRange_;
  pitchBend(pitchBendVal_);
}

void NativeDspHost::setDawPitchBendRange(double semitones) {
  dawPitchBendRange_ = clamp(semitones, 1.0, 48.0);
  pitchBendRangeSemitones_ = dawPitchBendRange_;
  pitchBend(pitchBendVal_);
}

void NativeDspHost::pitchBend(double norm, const std::string& targetId) {
  double pb = clamp(norm, -1.0, 1.0);
  if (std::abs(pb) < 0.004) pb = 0.0; // Deadzone prevents hardware wheel resting jitter / drift
  pitchBendVal_ = pb;
  const double scaledPb = pb * (pitchBendRangeSemitones_ * 0.5); // Synths default to +/-2 st per 1.0 unit
  if (targetId.empty()) {
    for (auto& ch : channels_) {
      if (!ch.synth) continue;
      ch.synth->setPitchBend((ch.id == activeId_ || ch.midiPin) ? scaledPb : 0.0);
    }
  } else if (auto* ch = findChannel(targetId)) {
    if (ch->synth) ch->synth->setPitchBend(scaledPb);
  }
}

void NativeDspHost::pitchBendSemitones(double semitones, const std::string& targetId) {
  const double clSemis = clamp(semitones, -48.0, 48.0);
  const double scaledPb = (std::abs(clSemis) < 0.005) ? 0.0 : (clSemis * 0.5); // Synths apply pitchBend_ * 2.0 st
  if (targetId.empty()) {
    for (auto& ch : channels_) {
      if (!ch.synth) continue;
      ch.synth->setPitchBend((ch.id == activeId_ || ch.midiPin) ? scaledPb : 0.0);
    }
  } else if (auto* ch = findChannel(targetId)) {
    if (ch->synth) ch->synth->setPitchBend(scaledPb);
  }
}

void NativeDspHost::modWheel(double norm, const std::string& targetId) {
  modWheelVal_ = clamp(norm, 0.0, 1.0);
  if (telemetry_) {
    telemetry_->modWheel.store(static_cast<float>(modWheelVal_), std::memory_order_relaxed);
    telemetry_->modWheelSeq.fetch_add(1u, std::memory_order_release);
  }
  if (auto it = vstIdByCanonical_.find("studio.modWheel"); it != vstIdByCanonical_.end()) {
    normalizedCache_[it->second] = modWheelVal_;
  }
  const double effMw = modWheelEnabled_ ? modWheelVal_ : 0.0;
  if (targetId.empty()) {
    for (auto& ch : channels_) {
      if (!ch.synth) continue;
      ch.synth->setModWheel(((ch.id == activeId_ || ch.midiPin) && ch.dspEnabled) ? effMw : 0.0);
    }
  } else if (auto* ch = findChannel(targetId); ch && ch->dspEnabled) {
    if (ch->synth) ch->synth->setModWheel(effMw);
  }
  if (!modWheelEnabled_) return;
  for (const auto& t : sourceTargetCache_[SRC_IDX_MW]) {
    applyEffectiveValueForTarget(t);
  }
}

void NativeDspHost::setVelocity(double value) {
  velocityVal_ = clamp(value, 0.0, 1.0);
  if (!velocityEnabled_) return;
  for (const auto& t : sourceTargetCache_[SRC_IDX_VEL]) {
    applyEffectiveValueForTarget(t);
  }
}

void NativeDspHost::setMacro(int index, double value, const std::string* name,
                             const bool* visible, const bool* enabled) {
  if (index < 1 || index > MAX_MACROS) return;
  const size_t slot = static_cast<size_t>(index - 1);
  const double v = clamp(value, 0.0, 1.0);
  macroValues_[slot] = v;
  auto& st = macroStates_[slot];
  st.value = v;
  if (name) st.name = *name;
  if (visible) st.visible = *visible;
  if (enabled) st.enabled = *enabled;
  for (const auto& t : sourceTargetCache_[static_cast<size_t>(SRC_IDX_MACRO_BASE + slot)]) {
    applyEffectiveValueForTarget(t);
  }
}

void NativeDspHost::triggerModEnvs(ModEnvTrigger trigKind, double /*vel*/) {
  for (auto& env : modEnvs_) {
    if (!env.enabled || env.trigger != trigKind) continue;
    env.env.trigger();
    if (trigKind == ModEnvTrigger::Pad || trigKind == ModEnvTrigger::Step || trigKind == ModEnvTrigger::Transient) {
      env.trigHoldFrames = static_cast<int>(std::llround(lastSampleRate_ * 0.045));
    }
  }
}

void NativeDspHost::releaseModEnvs(ModEnvTrigger trigKind) {
  for (auto& env : modEnvs_) {
    if (env.trigger != trigKind) continue;
    env.env.release();
  }
}

void NativeDspHost::retriggerModLfos() {
  for (auto& lfo : modLfos_) {
    if (!lfo.enabled || !lfo.retrigger) continue;
    lfo.phase = 0.0;
  }
}

void NativeDspHost::processDynamicModulators(int numSamples, double sampleRate, double audioRms, double audioPeak) {
  const double dt = static_cast<double>(numSamples) / std::max(1.0, sampleRate);

  auto evalLfoWave = [](ModLfoState& lfo, double p) -> double {
    const double ph = p - std::floor(p);
    switch (lfo.shape) {
      case ModLfoShape::Sine:
        return 0.5 + 0.5 * std::sin(ph * TWO_PI);
      case ModLfoShape::Tri:
        return (ph < 0.5) ? (ph * 2.0) : (2.0 - ph * 2.0);
      case ModLfoShape::SawUp:
        return ph;
      case ModLfoShape::SawDown:
        return 1.0 - ph;
      case ModLfoShape::Square:
        return (ph < 0.5) ? 1.0 : 0.0;
      case ModLfoShape::SampleHold:
        return lfo.shVal;
      case ModLfoShape::SmoothRnd: {
        const double t = ph * ph * (3.0 - 2.0 * ph);
        return lfo.shPrev + (lfo.shVal - lfo.shPrev) * t;
      }
      case ModLfoShape::Step8:
        return std::floor(ph * 8.0) / 7.0;
      case ModLfoShape::Bounce: {
        // Four progressively shorter parabolic bounces within one cycle.
        const double start = ph < 0.5 ? 0.0 : ph < 0.75 ? 0.5 : ph < 0.875 ? 0.75 : 0.875;
        const double length = start < 0.75 ? (1.0 - start) * 0.5 : 0.125;
        const double t = (ph - start) / length;
        return (1.0 - start) * 4.0 * t * (1.0 - t);
      }
      case ModLfoShape::Tresillo:
      case ModLfoShape::Euclid5: {
        // Onsets at 0,3,6 or 0,2,3,5,6. Phase offset rotates the pattern.
        const unsigned mask = lfo.shape == ModLfoShape::Tresillo ? 0x49u : 0x6du;
        const double position = ph * 8.0;
        const auto step = static_cast<unsigned>(position);
        const double decay = 1.0 - (position - step);
        return (mask & (1u << step)) ? decay * decay : 0.0;
      }
      case ModLfoShape::ExpDecay:
        return std::exp(-5.0 * ph);
    }
    return 0.5;
  };

  auto syncDivBeats = [](double r) -> double {
    static constexpr double kDivs[12] = {16.0, 8.0, 4.0, 2.0, 1.5, 1.0, 0.75, 0.5, 0.375, 0.25, 0.125, 0.0625};
    const int idx = std::clamp(static_cast<int>(std::llround(r * 11.0)), 0, 11);
    return kDivs[idx];
  };

  // Pass 1: Advance all visible or routed LFOs (modulator-modulates-modulator evaluated on rate/depth)
  for (int i = 0; i < MAX_MOD_LFOS; ++i) {
    auto& lfo = modLfos_[static_cast<size_t>(i)];
    const bool hasRoutes = !sourceTargetCache_[static_cast<size_t>(SRC_IDX_LFO_BASE + i)].empty();
    if (!lfo.visible && !hasRoutes) continue;
    if (!lfo.enabled) {
      lfo.outVal = lfo.bipolar ? 0.5 : 0.0;
      if (telemetry_) telemetry_->modLfoOut[static_cast<size_t>(i)].store(static_cast<float>(lfo.outVal), std::memory_order_relaxed);
      continue;
    }

    const std::string pfx = "mod.lfo" + std::to_string(lfo.id) + ".";
    const double effRate = computeModulatedModParam(lfo.rate, pfx + "rate");
    const double effDepth = computeModulatedModParam(lfo.depth, pfx + "depth");

    double hz = 0.0;
    if (lfo.sync && !lfo.audioRate) {
      const double beatsPerSec = clamp(hostBpm_, 20.0, 300.0) / 60.0;
      hz = beatsPerSec / std::max(0.03125, syncDivBeats(effRate));
    } else if (lfo.audioRate) {
      // Audio-rate AM / tremolo mode: 0.5 Hz .. 240 Hz exponential
      hz = 0.5 * std::pow(480.0, clamp(effRate, 0.0, 1.0));
    } else {
      // Standard LFO: 0.05 Hz .. 20.0 Hz exponential
      hz = 0.05 * std::pow(400.0, clamp(effRate, 0.0, 1.0));
    }

    const double prevPhase = lfo.phase;
    lfo.phase += hz * dt;
    if (lfo.phase >= 1.0 || prevPhase > lfo.phase) {
      lfo.phase -= std::floor(lfo.phase);
      lfo.shPrev = lfo.shVal;
      lfo.rng = lfo.rng * 1664525u + 1013904223u;
      lfo.shVal = static_cast<double>((lfo.rng >> 8) & 0xFFFFFFu) / static_cast<double>(0xFFFFFFu);
    }

    const double raw = evalLfoWave(lfo, lfo.phase + lfo.phaseOffset);
    const double scaled = lfo.bipolar ? (0.5 + (raw - 0.5) * effDepth) : (raw * effDepth);
    lfo.outVal = clamp(scaled, 0.0, 1.0);
    if (telemetry_) {
      telemetry_->modLfoOut[static_cast<size_t>(i)].store(static_cast<float>(lfo.outVal), std::memory_order_relaxed);
    }
  }

  // Pass 2: Advance all visible or routed ENVs
  const double peakDecay = std::exp(-dt / 0.012);
  const double baselineCoeff = 1.0 - std::exp(-dt / 0.065);
  for (int i = 0; i < MAX_MOD_ENVS; ++i) {
    auto& env = modEnvs_[static_cast<size_t>(i)];
    const bool hasRoutes = !sourceTargetCache_[static_cast<size_t>(SRC_IDX_ENV_BASE + i)].empty();
    if (!env.visible && !hasRoutes) continue;
    if (!env.enabled) {
      env.outVal = 0.0;
      if (telemetry_) telemetry_->modEnvOut[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
      continue;
    }

    const std::string pfx = "mod.env" + std::to_string(env.id) + ".";
    const double effDepth = computeModulatedModParam(env.depth, pfx + "depth");
    const double effAtkNorm = computeModulatedModParam(env.attack, pfx + "attack");
    const double effDecNorm = computeModulatedModParam(env.decay, pfx + "decay");
    const double effRelNorm = computeModulatedModParam(env.release, pfx + "release");

    const double atkSec = 0.001 * std::pow(2500.0, clamp(effAtkNorm, 0.0, 1.0));
    const double decSec = 0.005 * std::pow(800.0, clamp(effDecNorm, 0.0, 1.0));
    const double relSec = 0.005 * std::pow(800.0, clamp(effRelNorm, 0.0, 1.0));

    double val = 0.0;
    const bool external = env.trigger == ModEnvTrigger::ExternalFollow;
    if (env.trigger == ModEnvTrigger::Follow || external) {
      const double gain = 0.6 + env.sensitivity * 4.4;
      const double target = clamp((external ? lastExternalRms_ : audioRms) * gain, 0.0, 1.0);
      const double atkC = 1.0 - std::exp(-dt / std::max(0.001, atkSec * 0.35));
      const double relC = 1.0 - std::exp(-dt / std::max(0.004, relSec * 0.50));
      env.followLevel += (target - env.followLevel) * ((target > env.followLevel) ? atkC : relC);
      val = clamp(env.followLevel, 0.0, 1.0);
    } else {
      if (env.trigger == ModEnvTrigger::Transient) {
        // Catch single-sample peaks even when the host uses very short blocks.
        env.fastEnv = std::max(audioPeak, env.fastEnv * peakDecay);
        const double rise = env.fastEnv - env.slowEnv;
        const double threshold = 0.20 * std::pow(0.01, env.sensitivity) + 0.22 * env.slowEnv;
        env.slowEnv += (env.fastEnv - env.slowEnv) * baselineCoeff;
        if (rise < threshold * 0.5) env.transientArmed = true;
        if (rise > threshold && env.transientArmed && env.trigHoldFrames <= 0) {
          env.transientArmed = false;
          env.env.trigger();
          env.trigHoldFrames = static_cast<int>(std::llround(sampleRate * 0.055));
        }
      }
      if (env.trigHoldFrames > 0) {
        env.trigHoldFrames -= numSamples;
        if (env.trigHoldFrames <= 0) {
          env.trigHoldFrames = 0;
          env.env.release();
        }
      }
      // Step the AnalogEnvelope smoothly across the block
      const int subSteps = std::max(1, std::min(numSamples, 16));
      const double subSr = sampleRate * (static_cast<double>(subSteps) / static_cast<double>(std::max(1, numSamples)));
      for (int s = 0; s < subSteps; ++s) {
        val = env.env.process(subSr, atkSec, decSec, env.sustain, relSec);
      }
    }

    const double targetOut = clamp(val * effDepth, 0.0, 1.0);
    if (env.smoothing > 0 && (external || env.trigger == ModEnvTrigger::Transient || env.trigger == ModEnvTrigger::Follow))
      env.outVal += (targetOut - env.outVal) * (1.0 - std::exp(-dt / (0.25 * env.smoothing * env.smoothing)));
    else
      env.outVal = targetOut;
    if (telemetry_) {
      telemetry_->modEnvOut[static_cast<size_t>(i)].store(static_cast<float>(env.outVal), std::memory_order_relaxed);
    }
  }

  // Pass 3: Apply all non-modulator targets driven by dynamic LFOs/ENVs
  if (hasDynamicModRoutes_) {
    for (const auto& t : dynamicModTargets_) {
      applyEffectiveValueForTarget(t);
    }
  }
}

void NativeDspHost::setModSourceEnabled(const std::string& source, bool enabled) {
  if (source == "modWheel") {
    modWheelEnabled_ = enabled;
    const double effMw = enabled ? modWheelVal_ : 0.0;
    for (auto& ch : channels_) {
      if (ch.dspEnabled && ch.synth) ch.synth->setModWheel(effMw);
    }
  } else if (source == "velocity") {
    velocityEnabled_ = enabled;
    syncVoiceAmpVelModAll();
  } else if (source.size() >= 6 && source.compare(0, 5, "macro") == 0) {
    const int slot = std::atoi(source.c_str() + 5) - 1;
    if (slot >= 0 && slot < MAX_MACROS) {
      macroStates_[static_cast<size_t>(slot)].enabled = enabled;
    }
  } else if (source.size() >= 4 && source.compare(0, 3, "lfo") == 0) {
    const int slot = std::atoi(source.c_str() + 3) - 1;
    if (slot >= 0 && slot < MAX_MOD_LFOS) {
      modLfos_[static_cast<size_t>(slot)].enabled = enabled;
    }
  } else if (source.size() >= 4 && source.compare(0, 3, "env") == 0) {
    const int slot = std::atoi(source.c_str() + 3) - 1;
    if (slot >= 0 && slot < MAX_MOD_ENVS) {
      modEnvs_[static_cast<size_t>(slot)].enabled = enabled;
    }
  }
  const int cacheIdx = getSourceCacheIdx(source);
  if (cacheIdx >= 0 && cacheIdx < MAX_MOD_SOURCES) {
    for (const auto& t : sourceTargetCache_[static_cast<size_t>(cacheIdx)]) {
      applyEffectiveValueForTarget(t);
    }
  }
}

void NativeDspHost::syncVoiceAmpVelModForChannel(ChannelSlot& ch) {
  if (!ch.dspEnabled || !ch.synth) return;
  const std::string wantTarget = ch.id + ".voiceAmp";
  if (!velocityEnabled_) {
    ch.synth->setVoiceAmpVelMod(false, 0.0, 1.0);
    return;
  }
  for (const auto& r : modRoutes_) {
    if (r.source == "velocity" && r.target == wantTarget) {
      const double lo = clamp(std::min(r.min, r.max), 0.0, 1.0);
      const double hiRaw = clamp(std::max(r.min, r.max), 0.0, 1.0);
      const double depth = clamp(std::abs(r.depth), 0.0, 1.0);
      const double hi = clamp(lo + (hiRaw - lo) * depth, 0.0, 1.0);
      ch.synth->setVoiceAmpVelMod(true, lo, hi, velocityCurve_, velocityDeadMin_, velocityDeadMax_);
      return;
    }
  }
  ch.synth->setVoiceAmpVelMod(false, 0.0, 1.0, velocityCurve_, velocityDeadMin_, velocityDeadMax_);
}

void NativeDspHost::syncVoiceAmpVelModAll() {
  for (auto& ch : channels_) {
    syncVoiceAmpVelModForChannel(ch);
  }
}

void NativeDspHost::applyPatternChainMirrorToChannel(ChannelSlot& ch) {
  auto it = patternChainMirrors_.find(ch.id);
  if (it == patternChainMirrors_.end()) return;
  const auto& m = it->second;
  if (ch.id == "v303" && acid_) {
    acid_->slots = m.melodicSlots;
    acid_->chain.configure(m.enabled, m.activeSlot, m.populated, m.repeatCounts);
  } else if (ch.id == "shlol" && shlol_) {
    for (int s = 0; s < 4; ++s) {
      shlol_->setPatternChainSlotNotes(s, m.melodicSlots[static_cast<size_t>(s)]);
    }
    shlol_->setPatternChainConfig(m.enabled, m.activeSlot, m.populated, m.repeatCounts);
  } else if (ch.drum) {
    for (int s = 0; s < 4; ++s) {
      ch.drum->clearPatternChainSlot(s);
      const auto& acc = m.drumAccentSlots[static_cast<size_t>(s)];
      for (const auto& [vid, steps] : m.drumSlots[static_cast<size_t>(s)]) {
        for (int st = 0; st < 16; ++st) {
          ch.drum->setPatternChainSlotStep(s, st, vid, steps[static_cast<size_t>(st)], acc[static_cast<size_t>(st)] ? 1 : 0);
        }
      }
    }
    ch.drum->setPatternChainConfig(m.enabled, m.activeSlot, m.populated, m.repeatCounts);
  }
}

void NativeDspHost::rebuildModCaches(const std::unordered_set<std::string>& prevTargets) {
  modulatedTargets_.clear();
  for (auto& vec : sourceTargetCache_) vec.clear();
  dynamicModTargets_.clear();
  hasDynamicModRoutes_ = false;
  hasAudioRateModLfo_ = false;
  std::array<std::unordered_set<std::string>, MAX_MOD_SOURCES> perSourceSets;
  std::unordered_set<std::string> dynTargetSet;

  for (const auto& r : modRoutes_) {
    if (r.target.empty()) continue;
    // Per-voice voiceAmp routes are evaluated directly per voice inside each synth, never via global velocityVal_
    if (r.target.size() > 9 && r.target.compare(r.target.size() - 9, 9, ".voiceAmp") == 0) {
      continue;
    }
    const int srcIdx = getSourceCacheIdx(r.source);
    const bool isModTarget = (r.target.compare(0, 4, "mod.") == 0);
    if (!isModTarget) {
      modulatedTargets_.insert(r.target);
    }
    if (srcIdx >= 0 && srcIdx < MAX_MOD_SOURCES) {
      if (!isModTarget) {
        perSourceSets[static_cast<size_t>(srcIdx)].insert(r.target);
      }
      if (srcIdx >= SRC_IDX_LFO_BASE) {
        hasDynamicModRoutes_ = true;
        if (!isModTarget) dynTargetSet.insert(r.target);
        if (srcIdx < SRC_IDX_ENV_BASE) {
          const auto& lfo = modLfos_[static_cast<size_t>(srcIdx - SRC_IDX_LFO_BASE)];
          if (lfo.enabled && lfo.audioRate) hasAudioRateModLfo_ = true;
        }
      }
    }
  }
  for (size_t s = 0; s < MAX_MOD_SOURCES; ++s) {
    sourceTargetCache_[s].assign(perSourceSets[s].begin(), perSourceSets[s].end());
  }
  dynamicModTargets_.assign(dynTargetSet.begin(), dynTargetSet.end());
  for (const auto& oldT : prevTargets) {
    if (modulatedTargets_.find(oldT) == modulatedTargets_.end()) {
      applyEffectiveValueForTarget(oldT);
    }
  }
  for (const auto& curT : modulatedTargets_) {
    applyEffectiveValueForTarget(curT);
  }
  syncVoiceAmpVelModAll();
}

void NativeDspHost::applyEffectiveValueForTarget(const std::string& targetId) {
  const ParamDef* def = nullptr;
  auto vit = vstIdByCanonical_.find(targetId);
  if (vit != vstIdByCanonical_.end()) {
    auto dit = paramByVstId_.find(vit->second);
    if (dit != paramByVstId_.end()) def = &dit->second;
  }
  const bool isMod = modulatedTargets_.find(targetId) != modulatedTargets_.end();

  if (targetId.starts_with("fx.extin.")) {
    const auto key = targetId.substr(9);
    const auto it = extFxMirror_.find(key);
    if (it == extFxMirror_.end()) return;
    auto value = it->second;
    if (isMod && value.kind == ParamVal::Kind::Number) {
      auto mapped = vstIdByCanonical_.find("fx.global." + key);
      if (mapped != vstIdByCanonical_.end()) {
        auto meta = paramByVstId_.find(mapped->second);
        if (meta != paramByVstId_.end()) {
          const auto& d = meta->second;
          value = ParamVal::fromNumber(computeModulatedNumericValue(value.num,d.min,d.max,d.step,targetId));
        }
      }
    }
    extFx_.setParam(key,value);
    return;
  }
  if (targetId.compare(0, 10, "fx.global.") == 0) {
    const std::string key = targetId.substr(10);
    auto it = globalFxMirror_.find(key);
    const ParamVal* basePtr = it != globalFxMirror_.end() ? &it->second : (def ? &def->defaultValue : nullptr);
    if (!basePtr) return;
    ParamVal eff = *basePtr;
    if (isMod && basePtr->kind == ParamVal::Kind::Number && def && def->kind != "bool" && def->kind != "enum") {
      eff = ParamVal::fromNumber(computeModulatedNumericValue(basePtr->num, def->min, def->max, def->step, targetId));
    }
    globalFx_.setParam(key, eff);
    return;
  }

  if (targetId.compare(0, 3, "fx.") == 0) {
    const size_t dot2 = targetId.find('.', 3);
    if (dot2 == std::string::npos || dot2 <= 3) return;
    const std::string chId = targetId.substr(3, dot2 - 3);
    const std::string key = targetId.substr(dot2 + 1);
    auto* ch = findChannel(chId);
    if (!ch) return;
    auto it = ch->channelFxMirror.find(key);
    const ParamVal* basePtr = it != ch->channelFxMirror.end() ? &it->second : (def ? &def->defaultValue : nullptr);
    if (!basePtr) return;
    ParamVal eff = *basePtr;
    if (isMod && basePtr->kind == ParamVal::Kind::Number && def && def->kind != "bool" && def->kind != "enum") {
      eff = ParamVal::fromNumber(computeModulatedNumericValue(basePtr->num, def->min, def->max, def->step, targetId));
    }
    ch->fx.setParam(key, eff);
    return;
  }

  if (targetId.compare(0, 6, "mixer.") == 0) {
    const size_t dot2 = targetId.find('.', 6);
    if (dot2 == std::string::npos || dot2 <= 6) return;
    const std::string chId = targetId.substr(6, dot2 - 6);
    const std::string key = targetId.substr(dot2 + 1);
    if (chId == "extin") {
      if (key == "gain") {
        extGain_ = clamp(isMod ? computeModulatedNumericValue(extBaseGain_, 0.0, 1.5, 0.0, targetId) : extBaseGain_, 0.0, 1.5);
      } else if (key == "pan") {
        extPan_ = clamp(isMod ? computeModulatedNumericValue(extBasePan_, -1.0, 1.0, 0.0, targetId) : extBasePan_, -1.0, 1.0);
      }
      return;
    }
    auto* ch = findChannel(chId);
    if (!ch) return;
    if (key == "gain") {
      const double base = ch->baseGain;
      ch->gain = clamp(isMod && def ? computeModulatedNumericValue(base, def->min, def->max, 0.0, targetId) : base, 0.0, 1.5);
    } else if (key == "pan") {
      const double base = ch->basePan;
      ch->pan = clamp(isMod && def ? computeModulatedNumericValue(base, def->min, def->max, 0.0, targetId) : base, -1.0, 1.0);
    }
    return;
  }

  const size_t dot = targetId.find('.');
  if (dot == std::string::npos || dot == 0) return;
  const std::string instId = targetId.substr(0, dot);
  const std::string key = targetId.substr(dot + 1);
  auto* ch = findChannel(instId);
  if (!ch) return;

  if (instId == "shlol" && key.compare(0, 7, "seqNote") == 0) {
    const int step = std::atoi(key.c_str() + 7);
    if (step >= 0 && step < 16) {
      const double base = static_cast<double>(shlolNotesMirror_[static_cast<size_t>(step)]);
      const double eff = isMod && def ? computeModulatedNumericValue(base, def->min, def->max, 1.0, targetId) : base;
      if (shlol_) shlol_->seqNotes[static_cast<size_t>(step)] = static_cast<int>(std::llround(eff));
    }
    return;
  }

  auto it = ch->paramMirror.find(key);
  const ParamVal* basePtr = it != ch->paramMirror.end() ? &it->second : (def ? &def->defaultValue : nullptr);
  if (!basePtr) return;
  ParamVal eff = *basePtr;
  if (isMod && basePtr->kind == ParamVal::Kind::Number && def && def->kind != "bool" && def->kind != "enum") {
    eff = ParamVal::fromNumber(computeModulatedNumericValue(basePtr->num, def->min, def->max, def->step, targetId));
  }
  if (ch->synth) ch->synth->setParam(key, eff);
  if (ch->drum) ch->drum->setParam(key, eff);
}

void NativeDspHost::setInstrumentParamInternal(ChannelSlot& ch, const std::string& key, const ParamVal& value) {
  if (ch.id == "shlol" && key.compare(0, 7, "seqNote") == 0) {
    const int step = std::atoi(key.c_str() + 7);
    if (step >= 0 && step < 16) {
      const double rawN = std::round(value.asNumber(48.0));
      const int note = (rawN <= 0.0) ? (rawN < -0.5 ? -1 : 0) : static_cast<int>(clamp(rawN, 1.0, 127.0));
      shlolNotesMirror_[static_cast<size_t>(step)] = note;
      ch.paramMirror[key] = ParamVal::fromNumber(static_cast<double>(note));
      const std::string cid = "shlol." + key;
      if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
        applyEffectiveValueForTarget(cid);
      } else if (shlol_) {
        shlol_->seqNotes[static_cast<size_t>(step)] = note;
      }
    }
    return;
  }
  if (ch.drum && key == "seqPlaying") {
    const bool playing = ch.dspEnabled && value.asBool();
    const double curBpm = ch.paramMirror.count("bpm") ? ch.paramMirror["bpm"].asNumber(120.0) : 120.0;
    ch.seqActive = playing;
    if (playing) wakeChannel(ch, static_cast<int>(std::llround(lastSampleRate_ * 0.15)));
    const bool synced = ch.paramMirror.count("dawSync") && ch.paramMirror["dawSync"].asBool();
    const double effBpm = synced ? hostBpm_ : clamp(curBpm, 40.0, 240.0);
    ch.paramMirror["bpm"] = ParamVal::fromNumber(effBpm);
    ch.paramMirror["seqPlaying"] = ParamVal::fromBool(playing);
    ch.drum->setSequencerState(playing, effBpm);
    if (playing && synced) alignSyncedToReference(ch);
    return;
  }
  if (isClockInstrument(ch.id) && key == "dawSync") {
    const bool synced = value.asBool();
    ch.paramMirror["dawSync"] = ParamVal::fromBool(synced);
    if (ch.synth) ch.synth->setParam(key, ParamVal::fromBool(synced));
    if (ch.drum) ch.drum->setParam(key, ParamVal::fromBool(synced));
    if (synced) {
      setInstrumentBpmDirect(ch, hostBpm_);
      alignSyncedToReference(ch);
    }
  } else if (isClockInstrument(ch.id) && key == "bpm" &&
             ch.paramMirror.count("dawSync") && ch.paramMirror["dawSync"].asBool()) {
    setInstrumentBpmDirect(ch, hostBpm_);
  } else {
    ch.paramMirror[key] = value;
    const std::string cid = ch.id + "." + key;
    if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
      applyEffectiveValueForTarget(cid);
    } else {
      if (ch.synth) ch.synth->setParam(key, value);
      if (ch.drum) ch.drum->setParam(key, value);
    }
  }
  if ((ch.id == "shlol" || ch.id == "v303") && key == "seqPlaying") {
    const bool playing = value.asBool();
    ch.seqActive = playing;
    if (playing && ch.paramMirror.count("dawSync") && ch.paramMirror["dawSync"].asBool()) {
      alignSyncedToReference(ch);
    }
  }
  if (checkContinuousDrone(ch)) {
    wakeChannel(ch, static_cast<int>(std::llround(lastSampleRate_ * 0.1)));
  }
}

bool NativeDspHost::setParamByVstId(uint32_t vstId, double normValue) {
  auto it = paramByVstId_.find(vstId);
  if (it == paramByVstId_.end()) return false;
  const ParamDef& def = it->second;
  const double clampedNorm = clamp(std::isfinite(normValue) ? normValue : 0.0, 0.0, 1.0);
  normalizedCache_[vstId] = clampedNorm;
  const ParamVal raw = denormalizeParamValue(def, clampedNorm);

  if (def.scope == "instrument") {
    if (auto* ch = findChannel(def.instrumentId)) {
      setInstrumentParamInternal(*ch, def.key, raw);
    }
    return true;
  }
  if (def.scope == "globalFx") {
    globalFxMirror_[def.key] = raw;
    const std::string cid = "fx.global." + def.key;
    if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
      applyEffectiveValueForTarget(cid);
    } else {
      globalFx_.setParam(def.key, raw);
    }
    return true;
  }
  if (def.scope == "channelFx") {
    if (auto* ch = findChannel(def.instrumentId)) {
      ch->channelFxMirror[def.key] = raw;
      const std::string cid = "fx." + ch->id + "." + def.key;
      if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
        applyEffectiveValueForTarget(cid);
      } else {
        ch->fx.setParam(def.key, raw);
      }
    }
    return true;
  }
  if (def.scope == "mixer") {
    if (auto* ch = findChannel(def.instrumentId)) {
      if (def.key == "gain") {
        ch->baseGain = clamp(raw.asNumber(kInternalHeadroomTrim), 0.0, 1.5);
        const std::string cid = "mixer." + ch->id + ".gain";
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          ch->gain = ch->baseGain;
        }
      } else if (def.key == "pan") {
        ch->basePan = clamp(raw.asNumber(0.0), -1.0, 1.0);
        const std::string cid = "mixer." + ch->id + ".pan";
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          ch->pan = ch->basePan;
        }
      } else if (def.key == "outputEnabled") {
        ch->outputEnabled = raw.asBool();
      } else if (def.key == "solo") {
        ch->solo = raw.asBool();
      }
    }
    return true;
  }
  if (def.scope == "studio") {
    if (def.key == "activeInstrument" && raw.kind == ParamVal::Kind::String) {
      activeId_ = raw.str;
    } else if (def.key == "hostBpm") {
      setHostTransport(raw.asNumber(120.0), hostPlaying_, false, 0.0, hasHostClock_);
    } else if (def.key == "modWheel") {
      modWheel(raw.asNumber(0.0));
    } else if (def.key == "velocity") {
      setVelocity(raw.asNumber(0.88));
    } else if (def.key.size() >= 6 && def.key.compare(0, 5, "macro") == 0) {
      const int mIdx = std::atoi(def.key.c_str() + 5);
      if (mIdx >= 1 && mIdx <= MAX_MACROS) setMacro(mIdx, raw.asNumber(0.0));
    } else if (def.key == "enabled") {
      envImpact_.enabled = raw.asBool();
      if (auto* ch = findChannel(activeId_)) {
        ch->envImpact.enabled = envImpact_.enabled;
        propagateEnvironmentForChannel(*ch);
      }
    } else if (def.key == "tempC") {
      envImpact_.tempC = clamp(raw.asNumber(22.0), -15.0, 55.0);
      if (auto* ch = findChannel(activeId_)) {
        ch->envImpact.tempC = envImpact_.tempC;
        propagateEnvironmentForChannel(*ch);
      }
    } else if (def.key == "humidityPct") {
      envImpact_.humidityPct = clamp(raw.asNumber(45.0), 5.0, 98.0);
      if (auto* ch = findChannel(activeId_)) {
        ch->envImpact.humidityPct = envImpact_.humidityPct;
        propagateEnvironmentForChannel(*ch);
      }
    }
    return true;
  }
  return false;
}

void NativeDspHost::handleMessageJson(const std::string& rawJson) {
  if (rawJson.empty()) return;
  try {
    const auto msg = json::parse(rawJson);
    if (!msg.is_object()) return;
    const std::string type = msg.value("type", "");

    auto updateNormCache = [&](const std::string& canonicalId, const ParamVal& v) {
      auto vit = vstIdByCanonical_.find(canonicalId);
      if (vit != vstIdByCanonical_.end()) {
        auto dit = paramByVstId_.find(vit->second);
        if (dit != paramByVstId_.end()) {
          normalizedCache_[vit->second] = normalizeParamValue(dit->second, v);
        }
      }
    };

    if (type == "setActiveInstrument") {
      const std::string nextId = msg.value("id", activeId_);
      if (nextId != activeId_) {
        pitchBendVal_ = 0.0;
        for (auto& ch : channels_) {
        if (ch.synth && !ch.midiPin) {
            ch.synth->setPitchBend(0.0);
            ch.synth->setModWheel(0.0);
          }
        }
      }
      activeId_ = nextId;
      updateNormCache("studio.activeInstrument", ParamVal::fromString(activeId_));
    } else if (type == "noteOn") {
      noteOn(msg.value("midi", 60), msg.value("velocity", 0.88), msg.value("id", ""));
    } else if (type == "noteOff") {
      noteOff(msg.value("midi", 60), msg.value("id", ""));
    } else if (type == "allNotesOff") {
      allNotesOff(msg.value("id", ""));
    } else if (type == "resetVoices") {
      if (auto* ch = findChannel(msg.value("id", ""))) {
        ch->heldNotes.clear();
        if (ch->synth) ch->synth->allNotesOff();
        if (!ch->seqActive) ch->uiActiveHoldFrames = 0;
        syncHeldNotesTelemetry();
      }
    } else if (type == "stopInstrument") {
      allNotesOff(msg.value("id", ""));
    } else if (type == "pitchBend") {
      const double norm = msg.contains("norm") ? msg["norm"].get<double>() : msg.value("value", 0.0);
      pitchBend(norm, msg.value("id", ""));
    } else if (type == "modWheel") {
      const double norm = msg.contains("norm") ? msg["norm"].get<double>() : msg.value("value", 0.0);
      modWheel(norm, msg.value("id", ""));
      updateNormCache("studio.modWheel", ParamVal::fromNumber(norm));
    } else if (type == "setVelocity") {
      const double val = msg.value("value", 0.88);
      setVelocity(val);
      updateNormCache("studio.velocity", ParamVal::fromNumber(val));
    } else if (type == "setModSourceEnabled") {
      setModSourceEnabled(msg.value("source", ""), msg.value("enabled", true));
    } else if (type == "setParam") {
      const std::string id = msg.value("id", "");
      const std::string key = msg.value("key", "");
      if (auto* ch = findChannel(id); ch && msg.contains("value")) {
        const ParamVal val = jsonToParamVal(msg["value"]);
        setInstrumentParamInternal(*ch, key, val);
        updateNormCache(id + "." + key, val);
        if (key == "dawSync" && val.asBool()) {
          updateNormCache(id + ".bpm", ParamVal::fromNumber(hostBpm_));
        }
      }
    } else if (type == "setParams") {
      const std::string id = msg.value("id", "");
      if (auto* ch = findChannel(id); ch && msg.contains("params") && msg["params"].is_object()) {
        ParamMap effective;
        for (auto it = msg["params"].begin(); it != msg["params"].end(); ++it) {
          effective[it.key()] = jsonToParamVal(it.value());
        }
        if (isClockInstrument(id)) {
          const bool nextDawSync = effective.count("dawSync")
                                       ? effective["dawSync"].asBool()
                                       : (ch->paramMirror.count("dawSync") && ch->paramMirror["dawSync"].asBool());
          if (nextDawSync) effective["bpm"] = ParamVal::fromNumber(hostBpm_);
        }
        for (const auto& [k, v] : effective) {
          ch->paramMirror[k] = v;
          updateNormCache(id + "." + k, v);
        }
        if (ch->synth) ch->synth->setParams(effective);
        if (ch->drum) {
          ch->drum->setParams(effective);
          if (effective.count("seqPlaying"))
            setInstrumentParamInternal(*ch, "seqPlaying", effective.at("seqPlaying"));
        }
        for (const auto& [k, _] : effective) {
          const std::string cid = id + "." + k;
          if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
            applyEffectiveValueForTarget(cid);
          }
        }
        if ((id == "shlol" || id == "v303") && effective.count("seqPlaying")) {
          ch->seqActive = ch->dspEnabled && effective["seqPlaying"].asBool();
        }
        if (checkContinuousDrone(*ch)) {
          wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.1)));
        }
      }
    } else if (type == "mvs20Cables") {
      if (msg.contains("cables") && msg["cables"].is_array()) {
        mvs20CablesMirror_.clear();
        for (const auto& c : msg["cables"]) {
          mvs20CablesMirror_.push_back(Mvs20PatchCable{
              c.value("from", ""), c.value("to", ""), c.value("color", "")});
        }
        if (mvs20_) mvs20_->setPatchCables(mvs20CablesMirror_);
      }
    } else if (type == "v303Steps") {
      acidMirror_ = msg.at("notes").get<AcidPattern>();
      if (acid_) acid_->steps = acidMirror_;
    } else if (type == "shlolSeqNotes") {
      if (msg.contains("notes") && msg["notes"].is_array()) {
        for (size_t i = 0; i < 16 && i < msg["notes"].size(); ++i) {
          const int note = std::clamp(msg["notes"][i].get<int>(), -1, 127);
          shlolNotesMirror_[i] = note;
          if (shlol_) shlol_->seqNotes[i] = note;
        }
      }
    } else if (type == "drumPad") {
      if (auto* ch = findChannel(msg.value("id", ""))) {
        if (!ch->dspEnabled) setChannelDspEnabled(*ch, true);
        if (ch->drum) {
          wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.15)));
          const double vel = msg.value("velocity", 0.9);
          const double effVel = velocityEnabled_ ? clamp(vel, 0.0, 1.0) : 1.0;
          applyVelocityForNoteOn(vel);
          const std::string padId = msg.contains("padId") ? msg["padId"].get<std::string>() : msg.value("voice", "bd");
          triggerModEnvs(ModEnvTrigger::Pad, effVel);
          ch->drum->triggerPad(padId, effVel);
        }
      }
    } else if (type == "drumStep") {
      const std::string id = msg.value("id", "");
      if (auto* ch = findChannel(id)) {
        const int step = std::clamp(msg.value("step", 0), 0, 15);
        const bool accentOnly = msg.value("accentOnly", false) ||
                                (msg.contains("voice") && msg["voice"].is_string() && msg["voice"].get<std::string>() == "accent");
        if (accentOnly) {
          const bool acc = msg.contains("accent") ? msg["accent"].get<bool>() : msg.value("on", false);
          drumAccentsMirror_[id][static_cast<size_t>(step)] = acc;
          if (ch->drum) {
            const bool bdActive = drumPatternsMirror_[id]["bd"][static_cast<size_t>(step)];
            ch->drum->setPatternStep(step, "bd", bdActive, acc ? 1 : 0);
          }
        } else {
          const std::string voiceId = msg.contains("voiceId") ? msg["voiceId"].get<std::string>() : msg.value("voice", "bd");
          const bool active = msg.contains("active") ? msg["active"].get<bool>() : msg.value("on", false);
          auto& patArr = drumPatternsMirror_[id][voiceId];
          patArr[static_cast<size_t>(step)] = active;
          int accTri = -1;
          if (msg.contains("accent") && msg["accent"].is_boolean()) {
            const bool acc = msg["accent"].get<bool>();
            drumAccentsMirror_[id][static_cast<size_t>(step)] = acc;
            accTri = acc ? 1 : 0;
          }
          if (ch->drum) ch->drum->setPatternStep(step, voiceId, active, accTri);
        }
      }
    } else if (type == "drumPattern") {
      const std::string id = msg.value("id", "");
      if (auto* ch = findChannel(id); ch && msg.contains("pattern") && msg["pattern"].is_object()) {
        // CRITICAL: Clear ALL voices & accents from previous preset before applying new preset pattern!
        clearDrumMachinePattern(*ch);
        const bool hasAcc = msg.contains("accents") && msg["accents"].is_array();
        if (hasAcc) {
          for (size_t s = 0; s < 16; ++s) {
            drumAccentsMirror_[id][s] = s < msg["accents"].size() ? msg["accents"][s].get<bool>() : false;
          }
        }
        for (auto it = msg["pattern"].begin(); it != msg["pattern"].end(); ++it) {
          if (!it.value().is_array()) continue;
          auto& arr = drumPatternsMirror_[id][it.key()];
          for (size_t s = 0; s < 16; ++s) {
            const bool act = s < it.value().size() ? it.value()[s].get<bool>() : false;
            arr[s] = act;
            const int accTri = hasAcc ? (drumAccentsMirror_[id][s] ? 1 : 0) : -1;
            if (ch->drum) ch->drum->setPatternStep(static_cast<int>(s), it.key(), act, accTri);
          }
        }
      }
    } else if (type == "patternChainSync") {
      const std::string id = msg.value("id", "");
      if (auto* ch = findChannel(id)) {
        PatternChainMirror& m = patternChainMirrors_[id];
        m.enabled = msg.value("enabled", false);
        m.activeSlot = clamp(msg.value("activeSlot", 0), 0, 3);
        m.populated.fill(false);
        m.repeatCounts = {1, 0, 0, 0};
        if (msg.contains("repeatCounts") && msg["repeatCounts"].is_array()) {
          for (size_t i = 0; i < 4 && i < msg["repeatCounts"].size(); ++i) {
            m.repeatCounts[i] = clamp(msg["repeatCounts"][i].get<int>(), 0, 8);
          }
        }
        if (msg.contains("slots") && msg["slots"].is_array()) {
          for (size_t i = 0; i < 4 && i < msg["slots"].size(); ++i) {
            const auto& sj = msg["slots"][i];
            if (!sj.is_object()) continue;
            m.populated[i] = sj.value("populated", false);
            m.melodicSlots[i].fill(0);
            m.drumSlots[i].clear();
            m.drumAccentSlots[i].fill(false);
            if (id == "v303") {
              m.melodicSlots[i] = sj.value("v303Steps", AcidPattern{});
            } else if (id == "shlol") {
              if (sj.contains("shlolNotes") && sj["shlolNotes"].is_array()) {
                for (size_t st = 0; st < 16 && st < sj["shlolNotes"].size(); ++st) {
                  m.melodicSlots[i][st] = std::clamp(sj["shlolNotes"][st].get<int>(), -1, 127);
                }
              }
            } else {
              const char* accentKey = sj.contains("drumAccents") ? "drumAccents" : "accents";
              if (sj.contains(accentKey) && sj[accentKey].is_array()) {
                for (size_t st = 0; st < 16 && st < sj[accentKey].size(); ++st) {
                  m.drumAccentSlots[i][st] = sj[accentKey][st].get<bool>();
                }
              }
              const char* patternKey = sj.contains("drumPattern") ? "drumPattern" : "pattern";
              if (sj.contains(patternKey) && sj[patternKey].is_object()) {
                for (auto pit = sj[patternKey].begin(); pit != sj[patternKey].end(); ++pit) {
                  if (!pit.value().is_array()) continue;
                  auto& arr = m.drumSlots[i][pit.key()];
                  arr.fill(false);
                  for (size_t st = 0; st < 16 && st < pit.value().size(); ++st) {
                    arr[st] = pit.value()[st].get<bool>();
                  }
                }
              }
            }
          }
        }
        applyPatternChainMirrorToChannel(*ch);
      }
    } else if (type == "drumSeq") {
      const std::string id = msg.value("id", "");
      if (auto* ch = findChannel(id)) {
        const bool playing = msg.value("playing", false);
        if (playing && !ch->dspEnabled) setChannelDspEnabled(*ch, true);
        if (ch->dspEnabled && ch->drum) {
          ch->seqActive = playing;
          if (playing) wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.15)));
          const bool synced = ch->paramMirror.count("dawSync") && ch->paramMirror["dawSync"].asBool();
          const double effBpm = synced ? hostBpm_ : clamp(msg.value("bpm", 120.0), 40.0, 240.0);
          ch->paramMirror["bpm"] = ParamVal::fromNumber(effBpm);
          ch->drum->setSequencerState(playing, effBpm);
          if (playing && synced) alignSyncedToReference(*ch);
        }
      }
    } else if (type == "setHostTransport") {
      const double bpm = msg.value("bpm", hostBpm_);
      const bool hasClock = msg.contains("hasHostClock") ? msg["hasHostClock"].get<bool>() : hasHostClock_;
      const bool playing = msg.contains("playing") ? msg["playing"].get<bool>() : hostPlaying_;
      const bool hasPpq = msg.contains("ppq") && msg["ppq"].is_number();
      const double ppq = hasPpq ? msg["ppq"].get<double>() : lastHostPpq_;
      setHostTransport(bpm, playing, hasPpq, ppq, hasClock);
    } else if (type == "syncAllBpm") {
      const double targetBpm = clamp(msg.value("bpm", 120.0), 40.0, 240.0);
      const bool hasDawSyncAll = msg.contains("dawSyncAll") && msg["dawSyncAll"].is_boolean();
      const bool dawSyncAll = hasDawSyncAll ? msg["dawSyncAll"].get<bool>() : false;
      const bool alignPhase = msg.value("alignPhase", true);
      const bool playingOnly = msg.value("playingOnly",false);
      const std::string sourceId = msg.value("sourceId", "");
      bool hasRef = false;
      SequencerClockPosition refPos{};
      std::string refId;
      if (alignPhase) {
        if (dawSyncAll && hasHostClock_ && hostPlaying_ && std::isfinite(lastHostPpq_)) {
          const double total16ths = std::max(0.0, lastHostPpq_ * 4.0);
          refPos.playing = true;
          refPos.step = static_cast<int>(std::floor(total16ths)) & 15;
          refPos.frac = clamp(1.0 - (total16ths - std::floor(total16ths)), 0.0, 1.0);
          hasRef = true;
        } else {
          std::vector<std::string> candidates;
          if (!sourceId.empty()) candidates.push_back(sourceId);
          for (const char* cid : kBpmInstrumentIds) candidates.emplace_back(cid);
          for (const auto& cid : candidates) {
            if (const auto* other = findChannel(cid)) {
              SequencerClockPosition p{};
              if (getClockPos(*other, lastSampleRate_, p) && p.playing) {
                refPos = p;
                refId = cid;
                hasRef = true;
                break;
              }
            }
          }
        }
      }
      for (const char* cid : kBpmInstrumentIds) {
        auto* ch = findChannel(cid);
        if (!ch || (playingOnly && (!ch->seqActive || !hasRef))) continue;
        if (hasDawSyncAll) {
          ch->paramMirror["dawSync"] = ParamVal::fromBool(dawSyncAll);
          updateNormCache(ch->id + ".dawSync", ParamVal::fromBool(dawSyncAll));
        }
        const bool synced = ch->paramMirror.count("dawSync") && ch->paramMirror["dawSync"].asBool();
        const double finalBpm = synced ? hostBpm_ : targetBpm;
        setInstrumentBpmDirect(*ch, finalBpm);
        updateNormCache(ch->id + ".bpm", ParamVal::fromNumber(finalBpm));
        if (hasRef && ch->id != refId) {
          alignClockPos(*ch, refPos.step, refPos.frac, lastSampleRate_);
        }
      }
    } else if (type == "setHostStopPanic") {
      hostStopPanic_ = msg.value("enabled", true);
    } else if (type == "setMasterTuning") {
      setMasterTuningHz(msg.value("hz", 440.0));
    } else if (type == "setPitchBendRange") {
      setPitchBendRange(msg.value("semitones", 2.0), msg.value("manual", false));
    } else if (type == "playAllSeq") {
      const bool playing = msg.value("playing", false);
      const double targetBpm = clamp(msg.value("bpm", hostBpm_), 40.0, 240.0);
      std::unordered_set<std::string> filterIds;
      if (msg.contains("ids") && msg["ids"].is_array()) {
        for (const auto& item : msg["ids"]) {
          if (item.is_string()) filterIds.insert(item.get<std::string>());
        }
      }
      if (!playing) {
        for (const char* cid : kBpmInstrumentIds) {
          if (!filterIds.empty() && !filterIds.count(cid)) continue;
          auto* ch = findChannel(cid);
          if (!ch) continue;
          ch->seqActive = false;
          ch->paramMirror["seqPlaying"] = ParamVal::fromBool(false);
          if (ch->drum) {
            const double curBpm = ch->paramMirror.count("bpm") ? ch->paramMirror["bpm"].asNumber(targetBpm) : targetBpm;
            ch->drum->setSequencerState(false, curBpm);
            ch->drum->setStepRepeat(false, 2);
          } else if ((ch->id == "shlol" || ch->id == "v303") && ch->synth) {
            ch->synth->setParam("seqPlaying", ParamVal::fromBool(false));
            ch->synth->setStepRepeat(false, 2);
          }
        }
      } else {
        // Find shared phase reference (DAW PPQ if playing, else already-playing sequencer, else step 0 phase 0)
        int refStep = 0;
        double refFrac = 0.0;
        bool hasRef = false;
        if (hasHostClock_ && hostPlaying_ && std::isfinite(lastHostPpq_)) {
          const double total16ths = std::max(0.0, lastHostPpq_ * 4.0);
          refStep = static_cast<int>(std::floor(total16ths)) & 15;
          refFrac = clamp(1.0 - (total16ths - std::floor(total16ths)), 0.0, 1.0);
          hasRef = true;
        } else {
          for (const char* cid : kBpmInstrumentIds) {
            if (const auto* other = findChannel(cid)) {
              SequencerClockPosition p{};
              if (getClockPos(*other, lastSampleRate_, p) && p.playing) {
                refStep = p.step;
                refFrac = p.frac;
                hasRef = true;
                break;
              }
            }
          }
        }
        for (const char* cid : kBpmInstrumentIds) {
          if (!filterIds.empty() && !filterIds.count(cid)) continue;
          auto* ch = findChannel(cid);
          if (!ch || !ch->dspEnabled) continue;
          const bool synced = ch->paramMirror.count("dawSync") && ch->paramMirror["dawSync"].asBool();
          const double effBpm = synced ? hostBpm_ : targetBpm;
          ch->paramMirror["bpm"] = ParamVal::fromNumber(effBpm);
          ch->paramMirror["seqPlaying"] = ParamVal::fromBool(true);
          ch->seqActive = true;
          wakeChannel(*ch, static_cast<int>(std::llround(lastSampleRate_ * 0.2)));
          if (ch->drum) {
            ch->drum->setSequencerState(true, effBpm);
          } else if ((ch->id == "shlol" || ch->id == "v303") && ch->synth) {
            ch->synth->setParam("bpm", ParamVal::fromNumber(effBpm));
            ch->synth->setParam("seqPlaying", ParamVal::fromBool(true));
          }
          if (hasRef) {
            alignClockPos(*ch, refStep, refFrac, lastSampleRate_);
          }
        }
      }
    } else if (type == "seqRepeat") {
      const std::string id = msg.contains("id") ? msg.value("id", "") : msg.value("instId", "");
      const bool active = msg.value("active", false);
      const int length = msg.value("length", 2);
      // The release message must see the mode chosen on press, so only set it while active.
      if (active) {
        const bool slip = msg.value("slip", false);
        for (auto& ch : channels_) {
          if (ch.drum) ch.drum->setRepeatSlip(slip);
          else if (ch.synth) ch.synth->setRepeatSlip(slip);
        }
      }
      if (id.empty() || id == "all") {
        for (const char* cid : kBpmInstrumentIds) {
          if (auto* ch = findChannel(cid)) {
            if (ch->drum) ch->drum->setStepRepeat(active, length);
            else if (ch->synth) ch->synth->setStepRepeat(active, length);
          }
        }
      } else if (auto* ch = findChannel(id)) {
        if (ch->drum) ch->drum->setStepRepeat(active, length);
        else if (ch->synth) ch->synth->setStepRepeat(active, length);
      }
    } else if (type == "fxParam") {
      const std::string key = msg.value("key", "");
      if (msg.contains("value")) {
        const ParamVal v = jsonToParamVal(msg["value"]);
        globalFxMirror_[key] = v;
        const std::string cid = "fx.global." + key;
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          globalFx_.setParam(key, v);
        }
        updateNormCache(cid, v);
      }
    } else if (type == "fxParams") {
      if (msg.contains("params") && msg["params"].is_object()) {
        ParamMap batch;
        for (auto it = msg["params"].begin(); it != msg["params"].end(); ++it) {
          const ParamVal v = jsonToParamVal(it.value());
          batch[it.key()] = v;
          globalFxMirror_[it.key()] = v;
          updateNormCache("fx.global." + it.key(), v);
        }
        globalFx_.setParams(batch);
        for (const auto& [k, _] : batch) {
          const std::string cid = "fx.global." + k;
          if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
            applyEffectiveValueForTarget(cid);
          }
        }
      }
    } else if ((type == "channelFxParam" || type == "channelFxParams") && msg.value("id", "") == "extin") {
      auto apply = [&](const std::string& k, const json& raw) {
        extFxMirror_[k] = jsonToParamVal(raw);
        applyEffectiveValueForTarget("fx.extin." + k);
      };
      if (type == "channelFxParam" && msg.contains("value")) apply(msg.value("key",""), msg["value"]);
      if (type == "channelFxParams" && msg.contains("params") && msg["params"].is_object())
        for (auto it = msg["params"].begin(); it != msg["params"].end(); ++it) apply(it.key(),it.value());
    } else if (type == "channelFxParam") {
      const std::string id = msg.value("id", "");
      const std::string key = msg.value("key", "");
      if (auto* ch = findChannel(id); ch && msg.contains("value")) {
        const ParamVal v = jsonToParamVal(msg["value"]);
        ch->channelFxMirror[key] = v;
        const std::string cid = "fx." + id + "." + key;
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          ch->fx.setParam(key, v);
        }
        updateNormCache(cid, v);
      }
    } else if (type == "channelFxParams") {
      const std::string id = msg.value("id", "");
      if (auto* ch = findChannel(id); ch && msg.contains("params") && msg["params"].is_object()) {
        ParamMap batch;
        for (auto it = msg["params"].begin(); it != msg["params"].end(); ++it) {
          const ParamVal v = jsonToParamVal(it.value());
          batch[it.key()] = v;
          ch->channelFxMirror[it.key()] = v;
          updateNormCache("fx." + id + "." + it.key(), v);
        }
        ch->fx.setParams(batch);
        for (const auto& [k, _] : batch) {
          const std::string cid = "fx." + id + "." + k;
          if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
            applyEffectiveValueForTarget(cid);
          }
        }
      }
  } else if (type == "setMidiPin") {
    if (auto* layer = findChannel(msg.value("id", ""))) {
      layer->midiPin = msg.value("enabled", false);
      if (layer->synth && !layer->midiPin && layer->id != activeId_) {
        layer->synth->setPitchBend(0.0);
        layer->synth->setModWheel(0.0);
      }
    }
    } else if (type == "setChannelOutput") {
      const std::string cid = msg.value("id", "");
      if (cid == "extin") {
        extOutputEnabled_ = msg.value("enabled", true);
      } else if (auto* ch = findChannel(cid)) {
        ch->outputEnabled = msg.value("enabled", true);
        updateNormCache("mixer." + ch->id + ".outputEnabled", ParamVal::fromBool(ch->outputEnabled));
      }
    } else if (type == "setChannelDspEnabled") {
      if (auto* ch = findChannel(msg.value("id", ""))) {
        setChannelDspEnabled(*ch, msg.value("enabled", true));
      }
    } else if (type == "setFxLoop") {
      fxLoopRack_ = msg.value("rack", "");
      fxLoopPos_ = std::clamp(msg.value("pos", 2), 0, 6);
      fxLoopMix_ = std::clamp(msg.value("mix", 1.0), 0.0, 1.0);
    } else if (type == "setChannelSolo") {
      const std::string cid = msg.value("id", "");
      if (cid == "extin") {
        extSolo_ = msg.value("solo", false);
      } else if (auto* ch = findChannel(cid)) {
        ch->solo = msg.value("solo", false);
        updateNormCache("mixer." + ch->id + ".solo", ParamVal::fromBool(ch->solo));
      }
    } else if (type == "setChannelGain") {
      const std::string idStr = msg.value("id", "");
      if (idStr == "extin") {
        extBaseGain_ = clamp(msg.value("gain", 1.0), 0.0, 1.5);
        const std::string cid = "mixer.extin.gain";
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          extGain_ = extBaseGain_;
        }
      } else if (auto* ch = findChannel(idStr)) {
        ch->baseGain = clamp(msg.value("gain", kInternalHeadroomTrim), 0.0, 1.5);
        const std::string cid = "mixer." + ch->id + ".gain";
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          ch->gain = ch->baseGain;
        }
        updateNormCache(cid, ParamVal::fromNumber(ch->baseGain));
      }
    } else if (type == "setChannelPan") {
      const std::string idStr = msg.value("id", "");
      if (idStr == "extin") {
        extBasePan_ = clamp(msg.value("pan", 0.0), -1.0, 1.0);
        const std::string cid = "mixer.extin.pan";
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          extPan_ = extBasePan_;
        }
      } else if (auto* ch = findChannel(idStr)) {
        ch->basePan = clamp(msg.value("pan", 0.0), -1.0, 1.0);
        const std::string cid = "mixer." + ch->id + ".pan";
        if (modulatedTargets_.find(cid) != modulatedTargets_.end()) {
          applyEffectiveValueForTarget(cid);
        } else {
          ch->pan = ch->basePan;
        }
        updateNormCache(cid, ParamVal::fromNumber(ch->basePan));
      }
    } else if (type == "setEnvImpact") {
      // Legacy global REAL ENV message: apply to all channels for lossless old-project migration
      const json& e = (msg.contains("env") && msg["env"].is_object()) ? msg["env"] : msg;
      envImpact_.enabled = e.value("enabled", envImpact_.enabled);
      envImpact_.tempC = clamp(e.value("tempC", envImpact_.tempC), -15.0, 55.0);
      envImpact_.humidityPct = clamp(e.value("humidityPct", envImpact_.humidityPct), 5.0, 98.0);
      for (auto& ch : channels_) {
        ch.envImpact = envImpact_;
      }
      propagateEnvironment();
      updateNormCache("env.enabled", ParamVal::fromBool(envImpact_.enabled));
      updateNormCache("env.tempC", ParamVal::fromNumber(envImpact_.tempC));
      updateNormCache("env.humidityPct", ParamVal::fromNumber(envImpact_.humidityPct));
    } else if (type == "setInstEnvImpact") {
      const std::string chId = msg.value("id", activeId_);
      if (auto* ch = findChannel(chId)) {
        const json& e = (msg.contains("env") && msg["env"].is_object()) ? msg["env"] : msg;
        ch->envImpact.enabled = e.value("enabled", ch->envImpact.enabled);
        ch->envImpact.tempC = clamp(e.value("tempC", ch->envImpact.tempC), -50.0, 150.0);
        ch->envImpact.humidityPct = clamp(e.value("humidityPct", ch->envImpact.humidityPct), 5.0, 98.0);
        propagateEnvironmentForChannel(*ch);
      }
    } else if (type == "setInstArtifacts") {
      const std::string chId = msg.value("id", activeId_);
      if (auto* ch = findChannel(chId)) {
        ch->artifacts.enabled = msg.value("enabled", ch->artifacts.enabled);
      }
    } else if (type == "setModLfo") {
      const int idx = msg.value("id", 0) - 1;
      if (idx >= 0 && idx < MAX_MOD_LFOS) {
        auto& lfo = modLfos_[static_cast<size_t>(idx)];
        if (msg.contains("name") && msg["name"].is_string()) lfo.name = msg["name"].get<std::string>();
        if (msg.contains("visible") && msg["visible"].is_boolean()) lfo.visible = msg["visible"].get<bool>();
        if (msg.contains("enabled") && msg["enabled"].is_boolean()) lfo.enabled = msg["enabled"].get<bool>();
        if (msg.contains("rate") && msg["rate"].is_number()) lfo.rate = clamp(msg["rate"].get<double>(), 0.0, 1.0);
        if (msg.contains("audioRate") && msg["audioRate"].is_boolean()) lfo.audioRate = msg["audioRate"].get<bool>();
        if (msg.contains("sync") && msg["sync"].is_boolean()) lfo.sync = msg["sync"].get<bool>();
        if (msg.contains("shape") && msg["shape"].is_string()) lfo.shape = parseLfoShape(msg["shape"].get<std::string>());
        if (msg.contains("depth") && msg["depth"].is_number()) lfo.depth = clamp(msg["depth"].get<double>(), 0.0, 1.0);
        if (msg.contains("phaseOffset") && msg["phaseOffset"].is_number()) lfo.phaseOffset = clamp(msg["phaseOffset"].get<double>(), 0.0, 1.0);
        if (msg.contains("retrigger") && msg["retrigger"].is_boolean()) lfo.retrigger = msg["retrigger"].get<bool>();
        if (msg.contains("bipolar") && msg["bipolar"].is_boolean()) lfo.bipolar = msg["bipolar"].get<bool>();
        rebuildModCaches(modulatedTargets_);
      }
    } else if (type == "setModEnv") {
      const int idx = msg.value("id", 0) - 1;
      if (idx >= 0 && idx < MAX_MOD_ENVS) {
        auto& env = modEnvs_[static_cast<size_t>(idx)];
        if (msg.contains("name") && msg["name"].is_string()) env.name = msg["name"].get<std::string>();
        if (msg.contains("visible") && msg["visible"].is_boolean()) env.visible = msg["visible"].get<bool>();
        if (msg.contains("enabled") && msg["enabled"].is_boolean()) env.enabled = msg["enabled"].get<bool>();
        if (msg.contains("trigger") && msg["trigger"].is_string()) env.trigger = parseEnvTrigger(msg["trigger"].get<std::string>());
        if (msg.contains("attack") && msg["attack"].is_number()) env.attack = clamp(msg["attack"].get<double>(), 0.0, 1.0);
        if (msg.contains("decay") && msg["decay"].is_number()) env.decay = clamp(msg["decay"].get<double>(), 0.0, 1.0);
        if (msg.contains("sustain") && msg["sustain"].is_number()) env.sustain = clamp(msg["sustain"].get<double>(), 0.0, 1.0);
        if (msg.contains("release") && msg["release"].is_number()) env.release = clamp(msg["release"].get<double>(), 0.0, 1.0);
        if (msg.contains("depth") && msg["depth"].is_number()) env.depth = clamp(msg["depth"].get<double>(), 0.0, 1.0);
        if (msg.contains("sensitivity") && msg["sensitivity"].is_number()) env.sensitivity = clamp(msg["sensitivity"].get<double>(), 0.0, 1.0);
        if (msg.contains("smoothing") && msg["smoothing"].is_number()) env.smoothing = clamp(msg["smoothing"].get<double>(), 0.0, 1.0);
        rebuildModCaches(modulatedTargets_);
      }
    } else if (type == "setMacro") {
      const int idx = msg.value("index", 0);
      const double val = msg.value("value", 0.0);
      std::string nameVal;
      const std::string* namePtr = nullptr;
      if (msg.contains("name") && msg["name"].is_string()) {
        nameVal = msg["name"].get<std::string>();
        namePtr = &nameVal;
      }
      bool visVal = false;
      const bool* visPtr = nullptr;
      if (msg.contains("visible") && msg["visible"].is_boolean()) {
        visVal = msg["visible"].get<bool>();
        visPtr = &visVal;
      }
      bool enVal = true;
      const bool* enPtr = nullptr;
      if (msg.contains("enabled") && msg["enabled"].is_boolean()) {
        enVal = msg["enabled"].get<bool>();
        enPtr = &enVal;
      }
      if (idx < 1 || idx > MAX_MACROS) return;
      auto& slot = macroStates_[idx - 1];
      if (msg.contains("owner")) slot.owner = msg.at("owner").get<std::string>();
      if (msg.contains("color")) slot.color = msg.at("color").get<uint32_t>();
      setMacro(idx, val, namePtr, visPtr, enPtr);
      updateNormCache("studio.macro" + std::to_string(idx), ParamVal::fromNumber(val));
    } else if (type == "setModRoutes") {
      const auto prevTargets = modulatedTargets_;
      modRoutes_.clear();
      if (msg.contains("routes") && msg["routes"].is_array()) {
        for (const auto& r : msg["routes"]) {
          ModRoute rt;
          rt.id = r.value("id", "");
          rt.source = r.value("source", "modWheel");
          rt.target = r.value("target", "");
          rt.min = r.value("min", 0.0);
          rt.max = r.value("max", 1.0);
          rt.depth = r.value("depth", 0.0);
          rt.bipolar = r.value("bipolar", false);
          modRoutes_.push_back(std::move(rt));
        }
      }
      if (msg.contains("modWheelEnabled") && msg["modWheelEnabled"].is_boolean()) {
        modWheelEnabled_ = msg["modWheelEnabled"].get<bool>();
        const double effMw = modWheelEnabled_ ? modWheelVal_ : 0.0;
        for (auto& ch : channels_) {
          if (ch.dspEnabled && ch.synth) ch.synth->setModWheel(effMw);
        }
      }
      if (msg.contains("velocityEnabled") && msg["velocityEnabled"].is_boolean()) {
        velocityEnabled_ = msg["velocityEnabled"].get<bool>();
      }
      if (msg.contains("velocityCurve") && msg["velocityCurve"].is_number()) {
        velocityCurve_ = std::clamp(msg["velocityCurve"].get<int>(), 0, 4);
      }
      if (msg.contains("velocityDeadMin") && msg["velocityDeadMin"].is_number()) {
        velocityDeadMin_ = clamp(msg["velocityDeadMin"].get<double>(), 0.0, 0.95);
      }
      if (msg.contains("velocityDeadMax") && msg["velocityDeadMax"].is_number()) {
        velocityDeadMax_ = clamp(msg["velocityDeadMax"].get<double>(), velocityDeadMin_ + 0.05, 1.0);
      }
      if (msg.contains("macroStates") && msg["macroStates"].is_array()) {
        // A short legacy session or compact UI message replaces the pool.
        for (size_t i = msg["macroStates"].size(); i < macroStates_.size(); ++i) {
          if (i >= 8 && macroStates_[i].owner.empty() && !macroStates_[i].visible &&
              macroValues_[i] == 0.0 && macroStates_[i].enabled && !macroStates_[i].color) continue;
          macroStates_[i] = MacroSlotState{int(i + 1), "MACRO " + std::to_string(i + 1)};
          macroValues_[i] = 0.0;
          if (i < 8) updateNormCache("studio.macro" + std::to_string(i + 1), ParamVal::fromNumber(0.0));
        }
        for (size_t i = 0; i < static_cast<size_t>(MAX_MACROS) && i < msg["macroStates"].size(); ++i) {
          const auto& st = msg["macroStates"][i];
          if (!st.is_object()) continue;
          macroStates_[i].id = static_cast<int>(i + 1);
          macroStates_[i].owner = st.value("owner", "");
          macroStates_[i].color = st.value("color", 0u);
          macroStates_[i].name = st.value("name", "MACRO " + std::to_string(i + 1));
          macroStates_[i].value = clamp(st.value("value", 0.0), 0.0, 1.0);
          macroStates_[i].visible = st.value("visible", false);
          macroStates_[i].enabled = st.value("enabled", true);
          macroValues_[i] = macroStates_[i].value;
          updateNormCache("studio.macro" + std::to_string(macroStates_[i].id),
                          ParamVal::fromNumber(macroStates_[i].value));
        }
      }
      if (msg.contains("modLfos") && msg["modLfos"].is_array()) {
        for (size_t i = 0; i < MAX_MOD_LFOS && i < msg["modLfos"].size(); ++i) {
          const auto& st = msg["modLfos"][i];
          if (!st.is_object()) continue;
          auto& lfo = modLfos_[i];
          lfo.id = st.value("id", static_cast<int>(i + 1));
          lfo.name = st.value("name", "LFO " + std::to_string(i + 1));
          lfo.visible = st.value("visible", i < 2);
          lfo.enabled = st.value("enabled", true);
          lfo.rate = clamp(st.value("rate", 0.28), 0.0, 1.0);
          lfo.audioRate = st.value("audioRate", false);
          lfo.sync = st.value("sync", false);
          lfo.shape = parseLfoShape(st.value("shape", "sine"));
          lfo.depth = clamp(st.value("depth", 1.0), 0.0, 1.0);
          lfo.phaseOffset = clamp(st.value("phaseOffset", 0.0), 0.0, 1.0);
          lfo.retrigger = st.value("retrigger", false);
          lfo.bipolar = st.value("bipolar", true);
        }
      }
      if (msg.contains("modEnvs") && msg["modEnvs"].is_array()) {
        for (size_t i = 0; i < MAX_MOD_ENVS && i < msg["modEnvs"].size(); ++i) {
          const auto& st = msg["modEnvs"][i];
          if (!st.is_object()) continue;
          auto& env = modEnvs_[i];
          env.id = st.value("id", static_cast<int>(i + 1));
          env.name = st.value("name", "ENV " + std::to_string(i + 1));
          env.visible = st.value("visible", i < 2);
          env.enabled = st.value("enabled", true);
          env.trigger = parseEnvTrigger(st.value("trigger", "midi"));
          env.attack = clamp(st.value("attack", 0.06), 0.0, 1.0);
          env.decay = clamp(st.value("decay", 0.34), 0.0, 1.0);
          env.sustain = clamp(st.value("sustain", 0.35), 0.0, 1.0);
          env.release = clamp(st.value("release", 0.28), 0.0, 1.0);
          env.depth = clamp(st.value("depth", 1.0), 0.0, 1.0);
          env.sensitivity = clamp(st.value("sensitivity", 0.55), 0.0, 1.0);
          env.smoothing = clamp(st.value("smoothing", 0.0), 0.0, 1.0);
        }
      }
      rebuildModCaches(prevTargets);
    } else if (type == "importStudioState") {
      if (msg.contains("json") && msg["json"].is_string()) {
        importStateJson(msg["json"].get<std::string>());
      }
    }
  } catch (...) {
    // Ignore malformed UI message JSON
  }
}

std::string NativeDspHost::exportStateJson() const {
  json j;
  j["format"] = "vibevolt-studio-state";
  j["version"] = 1;
  j["activeId"] = activeId_;
  j["hostBpm"] = hostBpm_;
  j["envImpact"] = {
      {"enabled", envImpact_.enabled},
      {"tempC", envImpact_.tempC},
      {"humidityPct", envImpact_.humidityPct},
  };

  json instEnvObj = json::object();
  json instObj = json::object();
  json chFxObj = json::object();
  json chObj = json::object();
  for (const auto& ch : channels_) {
    json pObj = json::object();
    for (const auto& [k, v] : ch.paramMirror) pObj[k] = paramValToJson(v);
    instObj[ch.id] = std::move(pObj);

    json fxObj = json::object();
    for (const auto& [k, v] : ch.channelFxMirror) fxObj[k] = paramValToJson(v);
    chFxObj[ch.id] = std::move(fxObj);

    chObj[ch.id] = {
        {"dspEnabled", ch.dspEnabled},
        {"outputEnabled", ch.outputEnabled},
        {"midiPin", ch.midiPin},
        {"solo", ch.solo},
        {"gain", ch.gain},
        {"pan", ch.pan},
    };
    instEnvObj[ch.id] = {
        {"enabled", ch.envImpact.enabled},
        {"tempC", ch.envImpact.tempC},
        {"humidityPct", ch.envImpact.humidityPct},
    };
  }
  j["instruments"] = std::move(instObj);
  for (const auto& [key, value] : extFxMirror_) chFxObj["extin"][key] = paramValToJson(value);
  chObj["extin"] = {
      {"dspEnabled", true},
      {"outputEnabled", extOutputEnabled_},
      {"midiPin", false},
      {"solo", extSolo_},
      {"gain", extBaseGain_},
      {"pan", extBasePan_},
  };
  j["channelFx"] = std::move(chFxObj);
  j["fxLoop"] = {{"rack", fxLoopRack_}, {"pos", fxLoopPos_}, {"mix", fxLoopMix_}};
  j["channels"] = std::move(chObj);
  j["instEnvImpact"] = std::move(instEnvObj);

  json cablesArr = json::array();
  for (const auto& c : mvs20CablesMirror_) {
    cablesArr.push_back({{"from", c.from}, {"to", c.to}, {"color", c.color}});
  }
  j["mvs20Cables"] = std::move(cablesArr);

  json shNotes = json::array();
  for (int n : shlolNotesMirror_) shNotes.push_back(n);
  j["v303Steps"] = acid_ ? acid_->steps : acidMirror_;
  // Persist the same slot layout that the editor uses, including live chain position.
  for (const auto& [id, m] : patternChainMirrors_) {
    int active = m.activeSlot;
    if (id == "v303" && acid_) active = acid_->chain.activeSlot;
    else if (id == "shlol" && shlol_) active = shlol_->getActivePatternSlot();
    else if (const auto* ch = findChannel(id); ch && ch->drum) active = ch->drum->getActivePatternSlot();
    j["patternChains"][id] = {{"enabled", m.enabled}, {"repeatCounts", m.repeatCounts}, {"activeSlot", active}};
    auto& slots = j["sequenceSlots"][id];
    for (size_t i = 0; i < 4; ++i) {
      json slot = {{"populated", m.populated[i]}};
      if (id == "v303" || id == "shlol")
        slot[id == "v303" ? "v303Steps" : "shlolNotes"] = m.melodicSlots[i];
      else {
        slot["drumPattern"] = m.drumSlots[i];
        slot["drumAccents"] = m.drumAccentSlots[i];
      }
      slots.push_back(std::move(slot));
    }
  }
  if (shlol_) shNotes = shlol_->seqNotes;
  j["shlolNotes"] = std::move(shNotes);

  json dPats = json::object();
  for (const auto& [id, voices] : drumPatternsMirror_) {
    json vObj = json::object();
    for (const auto& [vid, arr] : voices) {
      json stepArr = json::array();
      for (bool b : arr) stepArr.push_back(b);
      vObj[vid] = std::move(stepArr);
    }
    dPats[id] = std::move(vObj);
  }


  json dAccs = json::object();
  for (const auto& [id, arr] : drumAccentsMirror_) {
    json accArr = json::array();
    for (bool b : arr) accArr.push_back(b);
    dAccs[id] = std::move(accArr);
  }
  // The DSP advances without an editor message on a bar boundary.
  for (const auto& [id, m] : patternChainMirrors_) {
    const auto* ch = findChannel(id);
    if (!m.enabled || !ch || !ch->drum) continue;
    const int active = ch->drum->getActivePatternSlot();
    if (active < 0 || active >= 4 || !m.populated[active]) continue;
    dPats[id] = m.drumSlots[active];
    dAccs[id] = m.drumAccentSlots[active];
  }
  j["drumPatterns"] = std::move(dPats);
  j["drumAccents"] = std::move(dAccs);

  json gFx = json::object();
  for (const auto& [k, v] : globalFxMirror_) gFx[k] = paramValToJson(v);
  j["globalFx"] = std::move(gFx);

  j["modWheelValue"] = modWheelVal_;
  j["modWheelEnabled"] = modWheelEnabled_;
  j["velocityValue"] = velocityVal_;
  j["velocityEnabled"] = velocityEnabled_;
  j["velocityCurve"] = velocityCurve_;
  j["velocityDeadMin"] = velocityDeadMin_;
  j["velocityDeadMax"] = velocityDeadMax_;
  j["pitchBendRange"] = userPitchBendRange_;
  if (dawPitchBendRange_ > 0.0) j["dawPitchBendRange"] = dawPitchBendRange_;

  json macArr = json::array();
  for (const auto& m : macroStates_) {
    macArr.push_back({
        {"owner", m.owner},
        {"id", m.id},
        {"name", m.name},
        {"value", m.value},
        {"visible", m.visible},
        {"enabled", m.enabled},
    });
    if (m.color) macArr.back()["color"] = m.color;
  }
  j["macros"] = std::move(macArr);

  json lfoArr = json::array();
  for (const auto& l : modLfos_) {
    lfoArr.push_back({
        {"id", l.id},
        {"name", l.name},
        {"visible", l.visible},
        {"enabled", l.enabled},
        {"rate", l.rate},
        {"audioRate", l.audioRate},
        {"sync", l.sync},
        {"shape", lfoShapeToString(l.shape)},
        {"depth", l.depth},
        {"phaseOffset", l.phaseOffset},
        {"retrigger", l.retrigger},
        {"bipolar", l.bipolar},
    });
  }
  j["modLfos"] = std::move(lfoArr);

  json envArr = json::array();
  for (const auto& e : modEnvs_) {
    envArr.push_back({
        {"id", e.id},
        {"name", e.name},
        {"visible", e.visible},
        {"enabled", e.enabled},
        {"trigger", envTriggerToString(e.trigger)},
        {"attack", e.attack},
        {"decay", e.decay},
        {"sustain", e.sustain},
        {"release", e.release},
        {"depth", e.depth},
        {"sensitivity", e.sensitivity}, {"smoothing", e.smoothing},
    });
  }
  j["modEnvs"] = std::move(envArr);

  json rtArr = json::array();
  for (const auto& r : modRoutes_) {
    rtArr.push_back({
        {"id", r.id},
        {"source", r.source},
        {"target", r.target},
        {"min", r.min},
        {"max", r.max},
        {"depth", r.depth},
        {"bipolar", r.bipolar},
    });
  }
  j["modRoutes"] = std::move(rtArr);
  return j.dump();
}

bool NativeDspHost::importStateJson(const std::string& rawJson) {
  if (rawJson.empty()) return false;
  try {
    auto st = json::parse(rawJson);
    if (!st.is_object()) return false;
    Aliases::normalizeStudioStateJson(st);
    if (!MacroSlots::normalize(st)) return false;
    if (st.contains("format") && st["format"].is_string() && st["format"] != "vibevolt-studio-state") {
      return false;
    }
    if (!st.contains("activeId") || !st["activeId"].is_string() ||
        !st.contains("instruments") || !st["instruments"].is_object()) {
      return false;
    }

    if (st.contains("hostBpm") && st["hostBpm"].is_number()) {
      hostBpm_ = clamp(st["hostBpm"].get<double>(), 40.0, 240.0);
    }
    propagateSyncBpm(hostBpm_);

    activeId_ = st["activeId"].get<std::string>();

    if (st.contains("instEnvImpact") && st["instEnvImpact"].is_object()) {
      for (auto& ch : channels_) ch.envImpact = EnvironmentState{};
      for (auto it = st["instEnvImpact"].begin(); it != st["instEnvImpact"].end(); ++it) {
        if (!it.value().is_object()) continue;
        json msg = {{"type", "setInstEnvImpact"}, {"id", it.key()}, {"env", it.value()}};
        handleMessageJson(msg.dump());
      }
      propagateEnvironment();
    } else if (st.contains("envImpact") && st["envImpact"].is_object()) {
      json msg = {{"type", "setEnvImpact"}, {"env", st["envImpact"]}};
      handleMessageJson(msg.dump());
    }

    auto lookupCanonicalDefault = [&](const std::string& cid, json& outVal) -> bool {
      auto vit = vstIdByCanonical_.find(cid);
      if (vit == vstIdByCanonical_.end()) return false;
      auto dit = paramByVstId_.find(vit->second);
      if (dit == paramByVstId_.end()) return false;
      outVal = paramValToJson(dit->second.defaultValue);
      return true;
    };

    for (auto it = st["instruments"].begin(); it != st["instruments"].end(); ++it) {
      if (it.value().is_object()) {
        json fullParams = it.value();
        std::vector<std::string> omittedKeys;
        if (auto* ch = findChannel(it.key())) {
          for (const auto& [k, _] : ch->paramMirror) {
            if (!fullParams.contains(k)) {
              omittedKeys.push_back(k);
              json defJ;
              if (lookupCanonicalDefault(it.key() + "." + k, defJ)) {
                fullParams[k] = std::move(defJ);
              } else if (k.size() > 5 && k.compare(k.size() - 5, 5, "Choke") == 0) {
                fullParams[k] = "off";
              }
            }
          }
        }
        json msg = {{"type", "setParams"}, {"id", it.key()}, {"params", std::move(fullParams)}};
        handleMessageJson(msg.dump());
        if (auto* ch = findChannel(it.key())) {
          for (const auto& k : omittedKeys) ch->paramMirror.erase(k);
        }
      }
    }

    if (st.contains("mvs20Cables") && st["mvs20Cables"].is_array()) {
      json msg = {{"type", "mvs20Cables"}, {"cables", st["mvs20Cables"]}};
      handleMessageJson(msg.dump());
    }
    for (const char* id : kBpmInstrumentIds) {
      if (st.contains("sequenceSlots") && st["sequenceSlots"].contains(id)) {
        json config = st.value("patternChains", json::object()).value(id, json::object());
        config["slots"] = st["sequenceSlots"][id];
        config["type"] = "patternChainSync";
        config["id"] = id;
        handleMessageJson(config.dump());
      } else if (patternChainMirrors_.count(id)) {
        patternChainMirrors_[id] = PatternChainMirror{};
        if (auto* ch = findChannel(id)) applyPatternChainMirrorToChannel(*ch);
      }
    }
    if (st.contains("v303Steps")) {
      acidMirror_ = st.at("v303Steps").get<AcidPattern>();
      if (acid_) acid_->steps = acidMirror_;
    }
    if (st.contains("shlolNotes") && st["shlolNotes"].is_array()) {
      json msg = {{"type", "shlolSeqNotes"}, {"notes", st["shlolNotes"]}};
      handleMessageJson(msg.dump());
    }
    if (st.contains("drumPatterns") && st["drumPatterns"].is_object()) {
      for (auto it = st["drumPatterns"].begin(); it != st["drumPatterns"].end(); ++it) {
        if (!it.value().is_object()) continue;
        json msg = {{"type", "drumPattern"}, {"id", it.key()}, {"pattern", it.value()}};
        if (st.contains("drumAccents") && st["drumAccents"].is_object() && st["drumAccents"].contains(it.key())) {
          msg["accents"] = st["drumAccents"][it.key()];
        }
        handleMessageJson(msg.dump());
      }
    }
    if (st.contains("globalFx") && st["globalFx"].is_object()) {
      json fullGfx = st["globalFx"];
      std::vector<std::string> omittedGfx;
      for (const auto& [k, _] : globalFxMirror_) {
        if (!fullGfx.contains(k)) {
          omittedGfx.push_back(k);
          json defJ;
          if (lookupCanonicalDefault("fx.global." + k, defJ)) {
            fullGfx[k] = std::move(defJ);
          } else if (k == "delayLink") {
            fullGfx[k] = false;
          }
        }
      }
      json msg = {{"type", "fxParams"}, {"params", std::move(fullGfx)}};
      handleMessageJson(msg.dump());
      for (const auto& k : omittedGfx) globalFxMirror_.erase(k);
    }
    fxLoopRack_.clear();
    fxLoopPos_ = 2;
    fxLoopMix_ = 1.0;
    if (st.contains("fxLoop") && st["fxLoop"].is_object()) {
      fxLoopRack_ = st["fxLoop"].value("rack", "");
      fxLoopPos_ = std::clamp(st["fxLoop"].value("pos", 2), 0, 6);
      fxLoopMix_ = std::clamp(st["fxLoop"].value("mix", 1.0), 0.0, 1.0);
    }
    extFx_.reset();
    extFxMirror_ = externalFxDefaults();
    extFx_.setParams(extFxMirror_);
    if (st.contains("channelFx") && st["channelFx"].is_object()) {
      for (auto it = st["channelFx"].begin(); it != st["channelFx"].end(); ++it) {
        if (!it.value().is_object()) continue;
        json fullCfx = it.value();
        std::vector<std::string> omittedCfx;
        if (auto* ch = findChannel(it.key())) {
          for (const auto& [k, _] : ch->channelFxMirror) {
            if (!fullCfx.contains(k)) {
              omittedCfx.push_back(k);
              json defJ;
              if (lookupCanonicalDefault("fx." + it.key() + "." + k, defJ)) {
                fullCfx[k] = std::move(defJ);
              } else if (k == "delayLink") {
                fullCfx[k] = false;
              }
            }
          }
        }
        json msg = {{"type", "channelFxParams"}, {"id", it.key()}, {"params", std::move(fullCfx)}};
        handleMessageJson(msg.dump());
        if (auto* ch = findChannel(it.key())) {
          for (const auto& k : omittedCfx) ch->channelFxMirror.erase(k);
        }
      }
    }
    if (st.contains("channels") && st["channels"].is_object()) {
      for (auto it = st["channels"].begin(); it != st["channels"].end(); ++it) {
        if (!it.value().is_object()) continue;
        const auto& c = it.value();
      if (auto* channel = findChannel(it.key()))
        channel->midiPin = c.value("midiPin", false);
        if (c.contains("dspEnabled")) {
          handleMessageJson(json({{"type", "setChannelDspEnabled"}, {"id", it.key()}, {"enabled", c["dspEnabled"]}}).dump());
        }
        if (c.contains("outputEnabled")) {
          handleMessageJson(json({{"type", "setChannelOutput"}, {"id", it.key()}, {"enabled", c["outputEnabled"]}}).dump());
        }
        if (c.contains("solo")) {
          handleMessageJson(json({{"type", "setChannelSolo"}, {"id", it.key()}, {"solo", c["solo"]}}).dump());
        }
        if (c.contains("gain")) {
          handleMessageJson(json({{"type", "setChannelGain"}, {"id", it.key()}, {"gain", c["gain"]}}).dump());
        }
        if (c.contains("pan")) {
          handleMessageJson(json({{"type", "setChannelPan"}, {"id", it.key()}, {"pan", c["pan"]}}).dump());
        }
      }
    }

    modWheelEnabled_ = st.value("modWheelEnabled", true);
    velocityEnabled_ = st.value("velocityEnabled", true);
    velocityCurve_ = std::clamp(st.value("velocityCurve", 0), 0, 4);
    velocityDeadMin_ = clamp(st.value("velocityDeadMin", 0.0), 0.0, 0.95);
    velocityDeadMax_ = clamp(st.value("velocityDeadMax", 1.0), velocityDeadMin_ + 0.05, 1.0);
    if (st.contains("velocityValue") && st["velocityValue"].is_number()) {
      velocityVal_ = clamp(st["velocityValue"].get<double>(), 0.0, 1.0);
    }
    if (st.contains("modWheelValue") && st["modWheelValue"].is_number()) {
      modWheel(st["modWheelValue"].get<double>());
    }
    if (st.contains("pitchBendRange") && st["pitchBendRange"].is_number()) {
      setPitchBendRange(st["pitchBendRange"].get<double>());
    }
    // Kept in the project, because a host may not repeat the announcement on reload.
    if (st.contains("dawPitchBendRange") && st["dawPitchBendRange"].is_number()) {
      setDawPitchBendRange(st["dawPitchBendRange"].get<double>());
    }

    json modMsg = {
        {"type", "setModRoutes"},
        {"routes", st.contains("modRoutes") && st["modRoutes"].is_array() ? st["modRoutes"] : json::array()},
        {"modWheelEnabled", modWheelEnabled_},
        {"velocityEnabled", velocityEnabled_},
        {"velocityCurve", velocityCurve_},
        {"velocityDeadMin", velocityDeadMin_},
        {"velocityDeadMax", velocityDeadMax_},
    };
    if (st.contains("macros") && st["macros"].is_array()) {
      modMsg["macroStates"] = st["macros"];
    }
    if (st.contains("modLfos") && st["modLfos"].is_array()) {
      modMsg["modLfos"] = st["modLfos"];
    }
    if (st.contains("modEnvs") && st["modEnvs"].is_array()) {
      modMsg["modEnvs"] = st["modEnvs"];
    }
    handleMessageJson(modMsg.dump());
    return true;
  } catch (...) {
    return false;
  }
}

uint32_t NativeDspHost::processMultiBus(
    float* const* busL,
    float* const* busR,
    int numBuses,
    int numSamples,
    double sampleRate,
    ExternalInput ext) {
  if (numSamples <= 0) return 0u;
  const double fs = (std::isfinite(sampleRate) && sampleRate > 0.0) ? sampleRate : 48000.0;
  lastSampleRate_ = fs;

  // Audio-rate LFO AM/tremolo: slice into 32-sample sub-blocks (~1.5 kHz mod update rate) with zero heap allocations
  if (hasAudioRateModLfo_ && numSamples > 32) {
    uint32_t mask = 0u;
    std::array<float*, NUM_BUSES> subL{};
    std::array<float*, NUM_BUSES> subR{};
    const int nb = std::min(numBuses, NUM_BUSES);
    int offset = 0;
    while (offset < numSamples) {
      const int chunk = std::min(32, numSamples - offset);
      for (int b = 0; b < nb; ++b) {
        subL[static_cast<size_t>(b)] = (busL && busL[b]) ? (busL[b] + offset) : nullptr;
        subR[static_cast<size_t>(b)] = (busR && busR[b]) ? (busR[b] + offset) : nullptr;
      }
      const bool savedAr = hasAudioRateModLfo_;
      hasAudioRateModLfo_ = false;
      mask |= processMultiBus(subL.data(), subR.data(), nb, chunk, fs, ext.slice(offset));
      hasAudioRateModLfo_ = savedAr;
      offset += chunk;
    }
    return mask;
  }

  processDynamicModulators(numSamples, fs, lastBlockAudioRms_, lastBlockAudioPeak_);

  const size_t n = static_cast<size_t>(numSamples);
  if (mixL_.size() < n) {
    mixL_.assign(n, 0.0f);
    mixR_.assign(n, 0.0f);
    chL_.assign(n, 0.0f);
    chR_.assign(n, 0.0f);
  }
  std::memset(mixL_.data(), 0, n * sizeof(float));
  std::memset(mixR_.data(), 0, n * sizeof(float));

  bool anySolo = extSolo_;
  for (const auto& ch : channels_) {
    if (ch.solo) {
      anySolo = true;
      break;
    }
  }

  const double decayMult = std::exp(-static_cast<double>(numSamples) / (fs * 0.14));
  uint32_t activeBusMask = 0u;
  bool anyMixContributed = false;
  // Read before writing stems, as hosts can reuse sidechain buffers for output.
  const bool connected = ext.busActive || ext.left || ext.right;
  float inputL = 0.f, inputR = 0.f;
  double externalPower = 0.0;
  if (ext.left || ext.right) {
    for (size_t i = 0; i < n; ++i) {
      const float l = ext.left ? ext.left[i] : 0.f;
      const float r = ext.right ? ext.right[i] : 0.f;
      const float cleanL = std::isfinite(l) ? l : 0.f;
      const float cleanR = std::isfinite(r) ? r : 0.f;
      externalPower += double(cleanL) * cleanL + double(cleanR) * cleanR;
      inputL = std::max(inputL, std::abs(cleanL));
      inputR = std::max(inputR, std::abs(cleanR));
      mixL_[i] = cleanL;
      mixR_[i] = cleanR;
    }
    anyMixContributed = inputL > 0.f || inputR > 0.f;
  }
  const bool extAudible = extOutputEnabled_ && (!anySolo || extSolo_);
  float meterExtL = 0.f, meterExtR = 0.f;
  // The mix buffer still contains EXT IN alone. Process here, before synth
  // summing, so neither the input rack nor its tails affect instrument stems.
  auto loopTap = [&](bool owns) {
    MasterFxRack::LoopTap tap{};
    if (owns && ext.loop.sendL) tap = {ext.loop.sendL, ext.loop.sendR, ext.loop.retL, ext.loop.retR, fxLoopPos_, fxLoopMix_};
    return tap;
  };
  // A connected loop keeps its rack running: the DAW effects may still ring after the input stops.
  const bool loopLive = ext.loop.sendL != nullptr;
  extFx_.loop = loopTap(fxLoopRack_ == "extin");
  if (anyMixContributed || extFx_.hasTailActivity() || extFx_.loop.sendL) {
    extFx_.process(mixL_.data(), mixR_.data(), numSamples, fs);
    const double panAngle = ((extPan_ + 1.0) * 0.5) * (PI * 0.5);
    const double gainL = std::cos(panAngle) * SQRT2 * extGain_;
    const double gainR = std::sin(panAngle) * SQRT2 * extGain_;
    // Same meter point as instrument channels: after rack, pan and gain, before SOLO/OUT.
    for (size_t i = 0; i < n; ++i) {
      const float sl = static_cast<float>(safeAudioRail(static_cast<double>(mixL_[i]) * gainL));
      const float sr = static_cast<float>(safeAudioRail(static_cast<double>(mixR_[i]) * gainR));
      meterExtL = std::max(meterExtL, std::abs(sl));
      meterExtR = std::max(meterExtR, std::abs(sr));
      mixL_[i] = extAudible ? sl : 0.f;
      mixR_[i] = extAudible ? sr : 0.f;
    }
    anyMixContributed = extAudible && (meterExtL > 1e-8f || meterExtR > 1e-8f);
  }
  // Same one-slice timing as AUDIO FLW. Take the detector before SOLO and FX.
  lastExternalRms_ = std::sqrt(externalPower / (2.0 * n));
  if (telemetry_) {
    using Route = UiTelemetry::ExtRoute;
    const auto route = !connected ? Route::Off : !extAudible ? Route::SoloMuted : Route::Master;
    if (connected || telemetry_->extRoute.load(std::memory_order_relaxed) != Route::Off) {
      auto publish = [&](std::atomic<float>& meter, float peak) {
        const float held = meter.load(std::memory_order_relaxed) * static_cast<float>(decayMult);
        meter.store(connected ? std::max(peak, held < 1e-6f ? 0.f : held) : 0.f, std::memory_order_relaxed);
      };
      publish(telemetry_->extPeakL, meterExtL);
      publish(telemetry_->extPeakR, meterExtR);
      telemetry_->extRoute.store(route, std::memory_order_relaxed);
    }
  }

  for (int ci = 0; ci < NUM_CHANNELS; ++ci) {
    auto& ch = channels_[static_cast<size_t>(ci)];
    float* stemL = (ch.busIndex < numBuses && busL) ? busL[ch.busIndex] : nullptr;
    float* stemR = (ch.busIndex < numBuses && busR) ? (busR[ch.busIndex] ? busR[ch.busIndex] : stemL) : nullptr;

    if (!ch.dspEnabled || (!ch.synth && !ch.drum)) {
      ch.peakL = 0.0;
      ch.peakR = 0.0;
      ch.awakeFrames = 0;
      ch.uiActiveHoldFrames = 0;
      ch.lastSeqStep = -1;
      if (telemetry_) {
        telemetry_->peakL[static_cast<size_t>(ci)].store(0.0f, std::memory_order_relaxed);
        telemetry_->peakR[static_cast<size_t>(ci)].store(0.0f, std::memory_order_relaxed);
        telemetry_->chActive[static_cast<size_t>(ci)].store(0, std::memory_order_relaxed);
        telemetry_->seqStep[static_cast<size_t>(ci)].store(-1, std::memory_order_relaxed);
        telemetry_->chDspEnabled[static_cast<size_t>(ci)].store(0, std::memory_order_relaxed);
        telemetry_->chSeqPlaying[static_cast<size_t>(ci)].store(0, std::memory_order_relaxed);
      }
      if ((stemDirtyMask_ & (1u << ch.busIndex)) != 0u) {
        if (stemL) std::memset(stemL, 0, n * sizeof(float));
        if (stemR && stemR != stemL) std::memset(stemR, 0, n * sizeof(float));
        stemDirtyMask_ &= ~(1u << ch.busIndex);
      }
      continue;
    }

    const bool instActiveNow = ch.synth ? ch.synth->hasActiveAudio() : (ch.drum ? ch.drum->hasActiveAudio() : false);
    const bool isPlaying =
        !ch.heldNotes.empty() ||
        ch.seqActive ||
        checkContinuousDrone(ch) ||
        ch.awakeFrames > 0 ||
        instActiveNow ||
        ch.fx.hasTailActivity();
    const bool loopHere = loopLive && ch.id == fxLoopRack_;

    if (!isPlaying && !loopHere) {
      ch.peakL *= decayMult;
      ch.peakR *= decayMult;
      if (ch.peakL < 1e-6) ch.peakL = 0.0;
      if (ch.peakR < 1e-6) ch.peakR = 0.0;
      ch.uiActiveHoldFrames = std::max(0, ch.uiActiveHoldFrames - numSamples);
      ch.lastSeqStep = -1;
      if (telemetry_) {
        telemetry_->peakL[static_cast<size_t>(ci)].store(static_cast<float>(ch.peakL), std::memory_order_relaxed);
        telemetry_->peakR[static_cast<size_t>(ci)].store(static_cast<float>(ch.peakR), std::memory_order_relaxed);
        telemetry_->chActive[static_cast<size_t>(ci)].store(ch.uiActiveHoldFrames > 0 ? 1u : 0u, std::memory_order_relaxed);
        telemetry_->seqStep[static_cast<size_t>(ci)].store(-1, std::memory_order_relaxed);
        telemetry_->chSeqPlaying[static_cast<size_t>(ci)].store(0, std::memory_order_relaxed);
      }
      if ((stemDirtyMask_ & (1u << ch.busIndex)) != 0u) {
        if (stemL) std::memset(stemL, 0, n * sizeof(float));
        if (stemR && stemR != stemL) std::memset(stemR, 0, n * sizeof(float));
        stemDirtyMask_ &= ~(1u << ch.busIndex);
      }
      continue;
    }

    std::memset(chL_.data(), 0, n * sizeof(float));
    std::memset(chR_.data(), 0, n * sizeof(float));

    if (isPlaying) {
      if (ch.synth) ch.synth->process(chL_.data(), chR_.data(), numSamples, fs);
      else if (ch.drum) ch.drum->process(chL_.data(), chR_.data(), numSamples, fs);
      processCircuitArtifacts(ch.id, ch.artifacts, chL_.data(), chR_.data(), numSamples, fs);
    }

    // Channel gain itself defaults to -9.0 dB (kInternalHeadroomTrim) so headroom is visible on the top/mixer slider.

    ch.fx.loop = loopTap(loopHere);
    ch.fx.process(chL_.data(), chR_.data(), numSamples, fs);
    ch.fx.loop = {};

    const double panAngle = ((ch.pan + 1.0) * 0.5) * (PI * 0.5);
    const double gainL = std::cos(panAngle) * SQRT2 * ch.gain;
    const double gainR = std::sin(panAngle) * SQRT2 * ch.gain;

    const bool mixActive = ch.outputEnabled && (!anySolo || ch.solo);
    // (v43.6) SOLO must also mute the per-instrument Multi-Out stems (OUT 1-32),
    // so monitoring via stems matches the Main Mix solo instead of only slightly ducking.
    const bool stemActive = ch.outputEnabled && (!anySolo || ch.solo);

    double pL = std::isfinite(ch.peakL) ? ch.peakL * decayMult : 0.0;
    double pR = std::isfinite(ch.peakR) ? ch.peakR * decayMult : 0.0;
    double blockPeak = 0.0;
    bool chNonFinite = false;

    for (size_t i = 0; i < n; ++i) {
      const double rawL = static_cast<double>(chL_[i]);
      const double rawR = static_cast<double>(chR_[i]);
      double sl = 0.0;
      double sr = 0.0;
      if (std::isfinite(rawL)) sl = safeAudioRail(rawL * gainL);
      else chNonFinite = true;
      if (std::isfinite(rawR)) sr = safeAudioRail(rawR * gainR);
      else chNonFinite = true;

      const double al = std::abs(sl);
      const double ar = std::abs(sr);
      if (al > pL) pL = al;
      if (ar > pR) pR = ar;
      if (al > blockPeak) blockPeak = al;
      if (ar > blockPeak) blockPeak = ar;

      if (mixActive) {
        mixL_[i] += static_cast<float>(sl);
        mixR_[i] += static_cast<float>(sr);
      }
      if (stemL) stemL[i] = stemActive ? static_cast<float>(sl) : 0.0f;
      if (stemR && stemR != stemL) stemR[i] = stemActive ? static_cast<float>(sr) : 0.0f;
    }

    if (chNonFinite) {
      if (ch.synth) ch.synth->allNotesOff();
      ch.fx.reset();
    }

    if (mixActive && blockPeak > 1e-8) {
      anyMixContributed = true;
    }
    if (stemActive && blockPeak > 1e-8) {
      activeBusMask |= (1u << ch.busIndex);
      stemDirtyMask_ |= (1u << ch.busIndex);
    } else if ((stemDirtyMask_ & (1u << ch.busIndex)) != 0u) {
      if (stemL) std::memset(stemL, 0, n * sizeof(float));
      if (stemR && stemR != stemL) std::memset(stemR, 0, n * sizeof(float));
      stemDirtyMask_ &= ~(1u << ch.busIndex);
    }

    ch.peakL = pL;
    ch.peakR = pR;

    const bool instStillActive = ch.synth ? ch.synth->hasActiveAudio() : (ch.drum ? ch.drum->hasActiveAudio() : (blockPeak > 1e-7));
    const bool fxStillActive = ch.fx.hasTailActivity();
    // Returned loop audio must not keep an idle synth awake on its own.
    if (!ch.heldNotes.empty() || ch.seqActive || checkContinuousDrone(ch) || instStillActive || fxStillActive ||
        (!loopHere && blockPeak > 1e-7)) {
      // Generous 3.0s continuous-silence hysteresis prevents noise-gate chopping on slow waves, LPG tails, or huge reverbs
      ch.awakeFrames = static_cast<int>(std::llround(fs * 3.0));
    } else {
      ch.awakeFrames = std::max(0, ch.awakeFrames - numSamples);
    }

    if (ch.seqActive || !ch.heldNotes.empty() || blockPeak > 1e-4 || ch.peakL > 0.002 || ch.peakR > 0.002) {
      // 650ms UI hold hysteresis eliminates top-bar indicator stroboscoping on low-frequency waves & quiet decays
      ch.uiActiveHoldFrames = static_cast<int>(std::llround(fs * 0.65));
    } else {
      ch.uiActiveHoldFrames = std::max(0, ch.uiActiveHoldFrames - numSamples);
    }

    int32_t stepOut = -1;
    int32_t slotOut = -1;
    if (ch.drum) {
      slotOut = ch.drum->getActivePatternSlot();
    } else if (ch.id == "shlol" && shlol_) {
      slotOut = shlol_->getActivePatternSlot();
    } else if (ch.id == "v303" && acid_) {
      slotOut = acid_->chain.activeSlot;
    }
    if (ch.seqActive) {
      if (ch.drum) {
        stepOut = ch.drum->getCurrentStep();
      } else if (ch.id == "shlol" && shlol_) {
        stepOut = shlol_->getCurrentStep();
      } else if (ch.id == "v303" && acid_) {
        stepOut = acid_->currentStep();
      } else {
        SequencerClockPosition pos{};
        if (getClockPos(ch, fs, pos) && pos.playing) {
          stepOut = pos.step & 15;
        }
      }
      if (stepOut >= 0 && stepOut != ch.lastSeqStep) {
        ch.lastSeqStep = stepOut;
        triggerModEnvs(ModEnvTrigger::Step, 1.0);
      }
    } else {
      ch.lastSeqStep = -1;
    }

    if (telemetry_) {
      telemetry_->peakL[static_cast<size_t>(ci)].store(static_cast<float>(ch.peakL), std::memory_order_relaxed);
      telemetry_->peakR[static_cast<size_t>(ci)].store(static_cast<float>(ch.peakR), std::memory_order_relaxed);
      telemetry_->chActive[static_cast<size_t>(ci)].store(ch.uiActiveHoldFrames > 0 ? 1u : 0u, std::memory_order_relaxed);
      telemetry_->seqStep[static_cast<size_t>(ci)].store(stepOut, std::memory_order_relaxed);
      telemetry_->patternSlot[static_cast<size_t>(ci)].store(slotOut, std::memory_order_relaxed);
      telemetry_->chSeqPlaying[static_cast<size_t>(ci)].store(ch.seqActive ? 1u : 0u, std::memory_order_relaxed);
    }
  }

  // Feed RMS and Peak into MOD Follow/Transient ENVs for next modulation tick
  if (anyMixContributed) {
    double sumSq = 0.0;
    double pk = 0.0;
    for (size_t i = 0; i < n; ++i) {
      const double l = mixL_[i], r = mixR_[i];
      sumSq += 0.5 * (l*l + r*r);
      pk = std::max(pk, std::max(std::abs(l), std::abs(r)));
    }
    lastBlockAudioRms_ = std::sqrt(sumSq / static_cast<double>(std::max<size_t>(1, n)));
    lastBlockAudioPeak_ = pk;
  } else {
    lastBlockAudioRms_ = 0.0;
    lastBlockAudioPeak_ = 0.0;
  }

  float* masterL = (numBuses > 0 && busL) ? busL[0] : nullptr;
  float* masterR = (numBuses > 0 && busR) ? (busR[0] ? busR[0] : masterL) : nullptr;
  globalFx_.loop = loopTap(fxLoopRack_ == "global");
  const bool runMasterFx = anyMixContributed || globalFx_.hasTailActivity() || globalFx_.loop.sendL;

  double mPeakL = masterPeakL_ * decayMult;
  double mPeakR = masterPeakR_ * decayMult;

  if (runMasterFx) {
    globalFx_.process(mixL_.data(), mixR_.data(), numSamples, fs);
    double mixPeak = 0.0;
    bool masterNonFinite = false;
    uint32_t wpos = telemetry_ ? telemetry_->scopeWritePos.load(std::memory_order_relaxed) : 0u;
    for (size_t i = 0; i < n; ++i) {
      double vl = static_cast<double>(mixL_[i]);
      double vr = static_cast<double>(mixR_[i]);
      if (!std::isfinite(vl)) { vl = 0.0; masterNonFinite = true; }
      if (!std::isfinite(vr)) { vr = 0.0; masterNonFinite = true; }
      if (masterL) masterL[i] = static_cast<float>(vl);
      if (masterR && masterR != masterL) masterR[i] = static_cast<float>(vr);
      const double al = std::abs(vl);
      const double ar = std::abs(vr);
      if (al > mPeakL) mPeakL = al;
      if (ar > mPeakR) mPeakR = ar;
      if (al > mixPeak) mixPeak = al;
      if (ar > mixPeak) mixPeak = ar;
      if (telemetry_ && ((scopeDecimCounter_++ & 3u) == 0u)) {
        telemetry_->scopeRing[wpos & (UiTelemetry::SCOPE_SIZE - 1u)].store(
            static_cast<float>(0.5 * (vl + vr)), std::memory_order_relaxed);
        ++wpos;
      }
    }
    if (telemetry_) {
      telemetry_->scopeWritePos.store(wpos, std::memory_order_release);
    }
    if (masterNonFinite) globalFx_.reset();
    if (mixPeak > 1e-8 || anyMixContributed || globalFx_.hasTailActivity()) {
      activeBusMask |= 1u;
    }
  } else {
    // A later MIDI or modulation slice can make the whole block active.
    // Always write silence, even if the previous output buffer was clean.
    if (masterL) std::memset(masterL, 0, n * sizeof(float));
    if (masterR && masterR != masterL) std::memset(masterR, 0, n * sizeof(float));
    if (telemetry_ && (mPeakL > 1e-5 || mPeakR > 1e-5)) {
      uint32_t wpos = telemetry_->scopeWritePos.load(std::memory_order_relaxed);
      const size_t zeroes = std::min<size_t>(n / 4, UiTelemetry::SCOPE_SIZE);
      for (size_t i = 0; i < zeroes; ++i) {
        telemetry_->scopeRing[wpos & (UiTelemetry::SCOPE_SIZE - 1u)].store(0.0f, std::memory_order_relaxed);
        ++wpos;
      }
      telemetry_->scopeWritePos.store(wpos, std::memory_order_release);
    }
  }

  globalFx_.loop = {};
  extFx_.loop = {};

  masterPeakL_ = mPeakL < 1e-6 ? 0.0 : mPeakL;
  masterPeakR_ = mPeakR < 1e-6 ? 0.0 : mPeakR;
  if (telemetry_) {
    telemetry_->masterPeakL.store(static_cast<float>(masterPeakL_), std::memory_order_relaxed);
    telemetry_->masterPeakR.store(static_cast<float>(masterPeakR_), std::memory_order_relaxed);
  }

  return activeBusMask;
}

} // namespace VibeVolt::Dsp
