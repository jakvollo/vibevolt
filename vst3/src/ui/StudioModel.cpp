#include "StudioBridge.h"
#include "../dsp/FxDefaults.h"
#include "QolLinks.h"
#include "SmartRandom.h"
#include "../dsp/LegacyAliases.h"
#include "../PresetManager.h"
#include "../../generated/vibevolt_assets.h"
#include "../MacroState.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <random>
#include <sstream>
#include <unordered_set>

namespace VibeVolt::Ui {

namespace {

using json = nlohmann::json;

uint32_t parseHexColor(const std::string& s, uint32_t fallback = 0xFFE08B38u) {
  if (s.size() < 4 || s[0] != '#') return fallback;
  std::string hex = s.substr(1);
  if (hex.size() == 3) {
    hex = {hex[0], hex[0], hex[1], hex[1], hex[2], hex[2]};
  }
  if (hex.size() == 6) {
    try {
      uint32_t rgb = static_cast<uint32_t>(std::stoul(hex, nullptr, 16));
      return 0xFF000000u | rgb;
    } catch (...) {
      return fallback;
    }
  }
  if (hex.size() == 8) {
    try {
      uint32_t rgba = static_cast<uint32_t>(std::stoul(hex, nullptr, 16));
      uint32_t a = rgba & 0xFFu;
      return (a << 24) | (rgba >> 8);
    } catch (...) {
      return fallback;
    }
  }
  return fallback;
}

Dsp::ParamVal jsonToParamVal(const json& v) {
  if (v.is_boolean()) return Dsp::ParamVal::fromBool(v.get<bool>());
  if (v.is_number()) return Dsp::ParamVal::fromNumber(v.get<double>());
  if (v.is_string()) return Dsp::ParamVal::fromString(v.get<std::string>());
  return Dsp::ParamVal::fromNumber(0.0);
}

json paramValToJson(const Dsp::ParamVal& v) {
  if (v.kind == Dsp::ParamVal::Kind::Bool) return v.boolean;
  if (v.kind == Dsp::ParamVal::Kind::String) return v.str;
  return v.num;
}

// Walk backwards through MOD -> MOD links. A foreign macro is never
// included just because it modulates something in this instrument.
struct PresetRoutes {
  const StudioModel& model;
  const std::string owner, synth, fx;
  std::unordered_set<std::string> local, external;

  static std::string targetSource(const std::string& target) {
    if (!target.starts_with("mod.")) return {};
    return target.substr(4, target.find('.', 4) - 4);
  }

  PresetRoutes(const StudioModel& m, const std::string& inst)
      : model(m), owner(inst), synth(inst + "."), fx("fx." + inst + ".") {
    for (const auto& r : m.modRoutes()) {
      if (auto n = MacroSlots::id(r.source)) {
        auto target = targetSource(r.target);
        if (!target.empty() && m.macros()[n - 1].owner == owner) local.insert(target);
      } else if (!r.target.starts_with("mod.")) {
        (direct(r) ? local : external).insert(r.source);
      }
    }
    for (auto* set : {&local, &external}) {
      size_t previous;
      do {
        previous = set->size();
        for (const auto& r : m.modRoutes())
          if (set->contains(targetSource(r.target))) set->insert(r.source);
      } while (previous != set->size());
    }
  }

  bool direct(const ModRouteUi& r) const {
    return r.target.starts_with(synth) || r.target.starts_with(fx);
  }

  bool includes(const ModRouteUi& r, bool removing) const {
    if (int n = MacroSlots::id(r.source)) return model.macros()[n - 1].owner == owner;
    if (direct(r)) return true;
    const auto target = targetSource(r.target);
    return local.contains(target) && (!removing || !external.contains(target));
  }
};

const char* kBpmInstrumentIds[6] = {"shlol", "d808", "d909", "leandrum", "vdsv", "v303"};

} // namespace

uint32_t StudioModel::defaultMacroColor(int macroId) noexcept {
  static constexpr uint32_t kDefaults[8] = {
      0xFF38BDF8u, // M1: Ice Cyan
      0xFFF472B6u, // M2: Neon Magenta
      0xFF34D399u, // M3: Mint Emerald
      0xFFFBBF24u, // M4: Warm Gold
      0xFFA78BFAu, // M5: Electric Violet
      0xFFFB7185u, // M6: Coral Rose
      0xFF2DD4BFu, // M7: Studio Teal
      0xFFFB923Cu, // M8: Sunset Orange
  };
  return kDefaults[static_cast<size_t>(std::max(0, macroId - 1) & 7)];
}

uint32_t StudioModel::defaultLfoColor(int lfoId) noexcept {
  static constexpr uint32_t kCols[8] = {
      0xFF34D399u, 0xFF2DD4BFu, 0xFF38BDF8u, 0xFF818CF8u,
      0xFFA78BFAu, 0xFF60A5FAu, 0xFF4ADE80u, 0xFF22D3EEu,
  };
  return kCols[static_cast<size_t>(std::max(0, lfoId - 1) & 7)];
}

uint32_t StudioModel::defaultEnvColor(int envId) noexcept {
  static constexpr uint32_t kCols[8] = {
      0xFFFBBF24u, 0xFFFB923Cu, 0xFFF472B6u, 0xFFFB7185u,
      0xFFE879F9u, 0xFFF59E0Bu, 0xFFF97316u, 0xFFFACC15u,
  };
  return kCols[static_cast<size_t>(std::max(0, envId - 1) & 7)];
}

double StudioModel::mixerGainToFaderPos(double gain) noexcept {
  const double g = std::clamp(gain, 0.0, 1.5);
  return std::clamp(std::cbrt(g / 1.5), 0.0, 1.0);
}

double StudioModel::faderPosToMixerGain(double pos) noexcept {
  const double t = std::clamp(pos, 0.0, 1.0);
  return std::clamp(1.5 * t * t * t, 0.0, 1.5);
}

StudioModel::StudioModel(IHostBridge* bridge) : bridge_(bridge) {
  for (int i = 0; i < MAX_MACROS; ++i) {
    macros_[static_cast<size_t>(i)] =
        MacroSlotUi{i + 1, "MACRO " + std::to_string(i + 1), 0.0, false, true, defaultMacroColor(i + 1)};
  }
  for (int i = 0; i < MAX_MOD_LFOS; ++i) {
    auto& l = modLfos_[static_cast<size_t>(i)];
    l.id = i + 1;
    l.name = "LFO " + std::to_string(i + 1);
    l.visible = (i < 2);
    l.enabled = true;
    l.rate = (i == 0) ? 0.28 : 0.42;
    l.shape = (i == 1) ? "tri" : "sine";
    l.depth = 1.0;
    l.color = defaultLfoColor(i + 1);
  }
  for (int i = 0; i < MAX_MOD_ENVS; ++i) {
    auto& e = modEnvs_[static_cast<size_t>(i)];
    e.id = i + 1;
    e.name = "ENV " + std::to_string(i + 1);
    e.visible = (i < 2);
    e.enabled = true;
    e.trigger = (i == 1) ? "follow" : "midi";
    e.attack = 0.06;
    e.decay = 0.34;
    e.sustain = 0.35;
    e.release = 0.28;
    e.depth = 1.0;
    e.sensitivity = 0.55;
    e.smoothing = 0.0;
    e.color = defaultEnvColor(i + 1);
  }
  modCardOrder_.clear();
  modCardOrder_.push_back("modWheel");
  modCardOrder_.push_back("velocity");
  for (int i = 1; i <= MAX_MACROS; ++i) modCardOrder_.push_back("macro" + std::to_string(i));
  for (int i = 1; i <= MAX_MOD_LFOS; ++i) modCardOrder_.push_back("lfo" + std::to_string(i));
  for (int i = 1; i <= MAX_MOD_ENVS; ++i) modCardOrder_.push_back("env" + std::to_string(i));
  modCardOrder_.push_back("realEnv");

  loadEmbeddedCatalog();
  resetToFactoryDefaults();
  refreshAllUserPresets();
}

void StudioModel::setHostBridge(IHostBridge* bridge) {
  bridge_ = bridge;
  refreshAllUserPresets();
}

void StudioModel::loadEmbeddedCatalog() {
  // 1. Instruments metadata
  instruments_.clear();
  instIndexById_.clear();
  try {
    auto arr = json::parse(Assets::asStringView(Assets::INSTRUMENTS_META_JSON_BYTES, Assets::INSTRUMENTS_META_JSON_SIZE));
    if (arr.is_array()) {
      for (const auto& item : arr) {
        InstrumentMeta m;
        m.id = item.value("id", "");
        m.brand = item.value("brand", "");
        m.name = item.value("parodyName", m.id);
        m.subtitle = item.value("subtitle", "");
        m.circuitTag = item.value("circuitTag", "");
        m.category = item.value("category", "synth");
        m.year = item.value("year", 1980);
        m.accentColor = parseHexColor(item.value("accentColor", "#e08b38"));
        m.supportsEnvImpact = item.value("supportsEnvImpact", true);
        if (item.contains("revisions") && item["revisions"].is_array()) {
          for (const auto& r : item["revisions"]) {
            RevisionMeta rm;
            rm.id = r.value("id", "");
            rm.label = r.value("label", rm.id);
            rm.note = r.value("note", "");
            m.revisions.push_back(std::move(rm));
          }
        }
        int idx = static_cast<int>(instruments_.size());
        instIndexById_[m.id] = idx;
        if (idx < NUM_CHANNELS) {
          channels_[static_cast<size_t>(idx)].id = m.id;
        }
        instruments_.push_back(std::move(m));
      }
    }
  } catch (...) {
  }

  // 2. Param catalog (1333 VST3 params)
  params_.clear();
  paramIdxByCanonical_.clear();
  paramIdxByVstId_.clear();
  try {
    auto doc = json::parse(Assets::asStringView(Assets::PARAM_MAP_JSON_BYTES, Assets::PARAM_MAP_JSON_SIZE));
    if (doc.contains("params") && doc["params"].is_array()) {
      params_.reserve(doc["params"].size() + 140);
      for (const auto& item : doc["params"]) {
        ParamInfo p;
        p.vstId = item.value("vstId", 0u);
        p.canonicalId = item.value("canonicalId", "");
        p.scope = item.value("scope", "");
        p.instrumentId = item.value("instrumentId", "");
        p.key = item.value("key", "");
        p.label = item.value("label", p.key);
        p.kind = item.value("kind", "float");
        p.min = item.value("min", 0.0);
        p.max = item.value("max", 1.0);
        p.step = item.value("step", 0.0);
        p.defaultNormalized = item.value("defaultNormalized", 0.0);
        if (item.contains("options") && item["options"].is_array()) {
          for (const auto& o : item["options"]) {
            if (o.is_string()) p.options.push_back(o.get<std::string>());
          }
        }
        if (item.contains("defaultValue")) {
          p.defaultValue = jsonToParamVal(item["defaultValue"]);
        } else if (p.kind == "bool") {
          p.defaultValue = Dsp::ParamVal::fromBool(p.defaultNormalized >= 0.5);
        } else if (p.kind == "enum" && !p.options.empty()) {
          size_t idxOpt = static_cast<size_t>(std::clamp<long long>(
              std::llround(p.defaultNormalized * static_cast<double>(p.options.size() - 1)),
              0, static_cast<long long>(p.options.size() - 1)));
          p.defaultValue = Dsp::ParamVal::fromString(p.options[idxOpt]);
        } else if (p.kind == "int") {
          p.defaultValue = Dsp::ParamVal::fromNumber(
              std::llround(p.min + p.defaultNormalized * (p.max - p.min)));
        } else {
          p.defaultValue = Dsp::ParamVal::fromNumber(
              p.min + p.defaultNormalized * (p.max - p.min));
        }
        const size_t idx = params_.size();
        paramIdxByCanonical_[p.canonicalId] = idx;
        if (p.vstId != 0) paramIdxByVstId_[p.vstId] = idx;
        params_.push_back(std::move(p));
      }
    }
  } catch (...) {
  }

  // Ensure "bitcrusher" is registered in fx.global.driveModel options & synthesize driveBoost (+0..24 dB)
  if (auto git = paramIdxByCanonical_.find("fx.global.driveModel"); git != paramIdxByCanonical_.end()) {
    auto& opts = params_[git->second].options;
    if (std::find(opts.begin(), opts.end(), "bitcrusher") == opts.end()) {
      opts.push_back("bitcrusher");
    }
  }
  if (!paramIdxByCanonical_.count("fx.global.driveBoost")) {
    ParamInfo bp;
    bp.vstId = 0;
    bp.canonicalId = "fx.global.driveBoost";
    bp.scope = "globalFx";
    bp.instrumentId = "global";
    bp.key = "driveBoost";
    bp.label = "Global FX Drive Boost (dB)";
    bp.kind = "float";
    bp.min = 0.0;
    bp.max = 24.0;
    bp.step = 1.0;
    bp.defaultNormalized = 0.0;
    bp.defaultValue = Dsp::ParamVal::fromNumber(0.0);
    const size_t idx = params_.size();
    paramIdxByCanonical_[bp.canonicalId] = idx;
    params_.push_back(std::move(bp));
  }
  if (!paramIdxByCanonical_.count("fx.global.delayLink")) {
    ParamInfo lp;
    lp.vstId = 0;
    lp.canonicalId = "fx.global.delayLink";
    lp.scope = "globalFx";
    lp.instrumentId = "global";
    lp.key = "delayLink";
    lp.label = "Global FX Delay L/R Link";
    lp.kind = "bool";
    lp.min = 0.0;
    lp.max = 1.0;
    lp.step = 1.0;
    lp.defaultNormalized = 0.0;
    lp.defaultValue = Dsp::ParamVal::fromBool(false);
    const size_t idx = params_.size();
    paramIdxByCanonical_[lp.canonicalId] = idx;
    params_.push_back(std::move(lp));
  }
  if (!paramIdxByCanonical_.count("strina.bassSplit")) {
    ParamInfo sp;
    sp.vstId = 0;
    sp.canonicalId = "strina.bassSplit";
    sp.scope = "instrument";
    sp.instrumentId = "strina";
    sp.key = "bassSplit";
    sp.label = "Strina Bass Zone Split";
    sp.kind = "bool";
    sp.min = 0.0;
    sp.max = 1.0;
    sp.step = 1.0;
    sp.defaultNormalized = 1.0;
    sp.defaultValue = Dsp::ParamVal::fromBool(true);
    const size_t idx = params_.size();
    paramIdxByCanonical_[sp.canonicalId] = idx;
    params_.push_back(std::move(sp));
  }
  if (!paramIdxByCanonical_.count("strina.glide")) {
    ParamInfo gp;
    gp.vstId = 0; // preserves 1500 VST3 vstId parity; planned to move to Strina EXTENDED
    gp.canonicalId = "strina.glide";
    gp.scope = "instrument";
    gp.instrumentId = "strina";
    gp.key = "glide";
    gp.label = "Strina Glide / Portamento";
    gp.kind = "number";
    gp.min = 0.0;
    gp.max = 1.0;
    gp.step = 0.0;
    gp.defaultNormalized = 0.0;
    gp.defaultValue = Dsp::ParamVal::fromNumber(0.0);
    const size_t idx = params_.size();
    paramIdxByCanonical_[gp.canonicalId] = idx;
    params_.push_back(std::move(gp));
  }
  // West 259: tempo mode of the two function generators (vstId = 0, no host ID shifts)
  for (const auto& [key, label] : {std::pair{"f1Sync", "Func 1 BPM"}, std::pair{"f2Sync", "Func 2 BPM"}}) {
    const std::string cid = std::string("wc259.") + key;
    if (paramIdxByCanonical_.count(cid)) continue;
    ParamInfo sp;
    sp.vstId = 0;
    sp.canonicalId = cid;
    sp.scope = "instrument";
    sp.instrumentId = "wc259";
    sp.key = key;
    sp.label = label;
    sp.kind = "bool";
    sp.min = 0.0;
    sp.max = 1.0;
    sp.step = 1.0;
    sp.defaultNormalized = 0.0;
    sp.defaultValue = Dsp::ParamVal::fromBool(false);
    paramIdxByCanonical_[cid] = params_.size();
    params_.push_back(std::move(sp));
  }
  // v41.5: Dedicated Per-Voice Velocity -> VCA modulation target (vstId = 0, preserves 1333/1333 Golden v32 & 1500 total VST3 IDs)
  for (const char* synthId : {"modelv", "vp8000", "mvs20", "profit5", "vuno106", "ovxa", "shlol", "xd7", "carp2600", "xpanda", "strina", "wc259", "v303"}) {
    const std::string cid = std::string(synthId) + ".voiceAmp";
    if (!paramIdxByCanonical_.count(cid)) {
      ParamInfo vp;
      vp.vstId = 0;
      vp.canonicalId = cid;
      vp.scope = "instrument";
      vp.instrumentId = synthId;
      vp.key = "voiceAmp";
      vp.label = "Voice Amp (Per-Voice)";
      vp.kind = "float";
      vp.min = 0.0;
      vp.max = 1.0;
      vp.step = 0.0;
      vp.defaultNormalized = 1.0;
      vp.defaultValue = Dsp::ParamVal::fromNumber(1.0);
      const size_t idx = params_.size();
      paramIdxByCanonical_[vp.canonicalId] = idx;
      params_.push_back(std::move(vp));
    }
  }
  if (auto git = paramIdxByCanonical_.find("fx.global.driveMix"); git != paramIdxByCanonical_.end()) {
    params_[git->second].defaultNormalized = 1.0;
    params_[git->second].defaultValue = Dsp::ParamVal::fromNumber(1.0);
  }

  if (!paramIdxByCanonical_.count("fx.global.modRateHzOverride")) {
    ParamInfo mp;
    mp.vstId = 0;
    mp.canonicalId = "fx.global.modRateHzOverride";
    mp.scope = "globalFx";
    mp.instrumentId = "global";
    mp.key = "modRateHzOverride";
    mp.label = "Global FX Mod Rate Override (Hz)";
    mp.kind = "float";
    mp.min = 0.0;
    mp.max = 500.0;
    mp.defaultNormalized = 0.0;
    mp.defaultValue = Dsp::ParamVal::fromNumber(0.0);
    const size_t idx = params_.size();
    paramIdxByCanonical_[mp.canonicalId] = idx;
    params_.push_back(std::move(mp));
  }

  // Synthesize non-VST3 UI metadata for extra Channel FX keys (models, driveBias, driveBoost, delayLink, BPM sync toggles)
  // so Channel FX cards work 1:1 with Global Master FX without altering the 1333 VST3 parameter IDs.
  static const char* kExtraChannelFxKeys[] = {
      "driveModel", "delayModel", "reverbModel", "eqModel", "compModel",
      "driveBias", "driveBoost", "modRateSync", "modRateHzOverride", "delayTimeLSync", "delayTimeRSync", "delayLink"};
  for (const auto& inst : instruments_) {
    if (auto mit = paramIdxByCanonical_.find("fx." + inst.id + ".driveMix"); mit != paramIdxByCanonical_.end()) {
      params_[mit->second].defaultNormalized = 1.0;
      params_[mit->second].defaultValue = Dsp::ParamVal::fromNumber(1.0);
    }
    for (const char* k : kExtraChannelFxKeys) {
      const std::string cid = "fx." + inst.id + "." + k;
      if (paramIdxByCanonical_.count(cid)) continue;
      auto git = paramIdxByCanonical_.find(std::string("fx.global.") + k);
      if (git == paramIdxByCanonical_.end()) continue;
      ParamInfo cp = params_[git->second];
      cp.vstId = 0; // UI/DSP only (not a separate VST3 parameter ID)
      cp.canonicalId = cid;
      cp.scope = "channelFx";
      cp.instrumentId = inst.id;
      cp.label = inst.id + " FX " + cp.key;
      const size_t idx = params_.size();
      paramIdxByCanonical_[cp.canonicalId] = idx;
      params_.push_back(std::move(cp));
    }
  }

  // Same controls and ranges as Master, isolated state, no host ID changes.
  const auto extDefaults = Dsp::externalFxDefaults();
  const auto originalSize = params_.size();
  for (size_t i = 0; i < originalSize; ++i) {
    if (params_[i].scope != "globalFx") continue;
    auto p = params_[i];
    p.canonicalId = "fx.extin." + p.key;
    p.instrumentId = "extin";
    if (p.label.starts_with("Master ")) p.label.replace(0,7,"EXT IN ");
    p.scope = "channelFx";
    p.vstId = 0;
    if (auto d = extDefaults.find(p.key); d != extDefaults.end()) {
      p.defaultValue = d->second;
      p.defaultNormalized = normalize(p, d->second);
    }
    paramIdxByCanonical_[p.canonicalId] = params_.size();
    params_.push_back(std::move(p));
  }

  // Non-VST3 mixer parameters for dynamic Bridge / EXT IN channel (vstId = 0, zero host ID shifts)
  {
    auto addExtMixParam = [&](const std::string& key, const std::string& label, const std::string& kind,
                              double minV, double maxV, double stepV, const Dsp::ParamVal& defVal) {
      const std::string cid = "mixer.extin." + key;
      if (paramIdxByCanonical_.count(cid)) return;
      ParamInfo p;
      p.vstId = 0;
      p.canonicalId = cid;
      p.scope = "mixer";
      p.instrumentId = "extin";
      p.key = key;
      p.label = label;
      p.kind = kind;
      p.min = minV;
      p.max = maxV;
      p.step = stepV;
      p.defaultValue = defVal;
      p.defaultNormalized = normalize(p, defVal);
      paramIdxByCanonical_[p.canonicalId] = params_.size();
      params_.push_back(std::move(p));
    };
    addExtMixParam("gain", "EXT IN Gain", "float", 0.0, 1.5, 0.01, Dsp::ParamVal::fromNumber(1.0));
    addExtMixParam("pan", "EXT IN Pan", "float", -1.0, 1.0, 0.01, Dsp::ParamVal::fromNumber(0.0));
    addExtMixParam("outputEnabled", "EXT IN Output", "bool", 0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(true));
    addExtMixParam("solo", "EXT IN Solo", "bool", 0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(false));
  }

  // Synthesize non-VST3 UI/DSP metadata for Choke Groups (G1-G4, default OFF) across 808, 909, and LeanDrum (C1)
  {
    auto addDrumChoke = [&](const std::string& instId, const std::string& voiceId) {
      const std::string key = voiceId + "Choke";
      const std::string cid = instId + "." + key;
      if (paramIdxByCanonical_.count(cid)) return;
      ParamInfo p;
      p.vstId = 0;
      p.canonicalId = cid;
      p.scope = "instrument";
      p.instrumentId = instId;
      p.key = key;
      p.label = instId + " " + voiceId + " Choke Group";
      p.kind = "enum";
      p.min = 0.0;
      p.max = 4.0;
      p.step = 1.0;
      p.options = {"off", "g1", "g2", "g3", "g4"};
      p.defaultValue = Dsp::ParamVal::fromString("off");
      p.defaultNormalized = 0.0;
      const size_t idx = params_.size();
      paramIdxByCanonical_[p.canonicalId] = idx;
      params_.push_back(std::move(p));
    };
    for (const char* v : {"bd", "sd", "lt", "mt", "ht", "rs", "cp", "cb", "cy", "oh", "ch"}) {
      addDrumChoke("d808", v);
    }
    for (const char* v : {"bd", "sd", "lt", "mt", "ht", "rs", "cp", "ch", "oh", "cr", "rd"}) {
      addDrumChoke("d909", v);
    }
    for (const char* v : {"bd", "sd", "ss", "ch", "oh", "lt", "mt", "ht", "cr", "rd", "cb", "cp", "cab", "tam", "cga"}) {
      addDrumChoke("leandrum", v);
    }
  }

  // Synthesize non-VST3 UI/DSP metadata for Lemons HEX-V 16 dynamic pads & EXTENDED mode (vstId = 0)
  // so knobs, selectors, preset save/load, and DAW project JSON state work seamlessly while preserving all 1333 VST3 IDs.
  {
    auto addVdsParam = [&](const std::string& key, const std::string& label, const std::string& kind,
                           double minV, double maxV, double stepV, const Dsp::ParamVal& defVal,
                           std::vector<std::string> opts = {}) {
      const std::string cid = "vdsv." + key;
      if (paramIdxByCanonical_.count(cid)) return;
      ParamInfo p;
      p.vstId = 0;
      p.canonicalId = cid;
      p.scope = "instrument";
      p.instrumentId = "vdsv";
      p.key = key;
      p.label = label;
      p.kind = kind;
      p.min = minV;
      p.max = maxV;
      p.step = stepV;
      p.defaultValue = defVal;
      p.options = std::move(opts);
      p.defaultNormalized = normalize(p, defVal);
      const size_t idx = params_.size();
      paramIdxByCanonical_[p.canonicalId] = idx;
      params_.push_back(std::move(p));
    };

    addVdsParam("psuSag", "PSU Sag", "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));

    static constexpr const char* kIds[16] = {
        "bd", "sd", "lt", "mt", "ht", "hh", "cy",
        "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"};
    static constexpr const char* kNames[16] = {
        "BASS", "SNARE", "TOM 1", "TOM 2", "TOM 3", "HI-HAT", "CYMBAL",
        "OPEN HH", "RIDE", "CHINA", "SPLASH", "CLAP", "RIM", "FLOOR", "TOM 4", "PERC"};
    static constexpr const char* kCols[16] = {
        "#EF476F", "#FFBE0B", "#3A86FF", "#2EC4B6", "#FB8500", "#94A3B8", "#A855F7",
        "#CBD5E1", "#EAB308", "#F43F5E", "#38BDF8", "#22C55E", "#F97316", "#60A5FA", "#14B8A6", "#EC4899"};
    static constexpr int kMidi[16] = {36, 38, 43, 45, 48, 42, 49, 46, 51, 52, 55, 39, 37, 41, 47, 50};
    static constexpr bool kMetal[16] = {
        false, false, false, false, false, true, true,
        true, true, true, true, false, false, false, false, false};
    static constexpr double kDefPitch[16] = {0.34, 0.48, 0.30, 0.48, 0.68, 0.58, 0.48, 0.54, 0.62, 0.36, 0.74, 0.55, 0.76, 0.22, 0.58, 0.78};
    static constexpr double kDefBend[16]  = {0.62, 0.28, 0.68, 0.64, 0.60, 0.08,-0.06, 0.04,-0.02,-0.14, 0.06, 0.05, 0.18, 0.65, 0.62, 0.55};
    static constexpr double kDefDecay[16] = {0.48, 0.38, 0.56, 0.52, 0.48, 0.24, 0.78, 0.66, 0.84, 0.72, 0.44, 0.34, 0.18, 0.62, 0.50, 0.42};
    static constexpr double kDefTone[16]  = {0.55, 0.68, 0.58, 0.62, 0.68, 0.78, 0.82, 0.80, 0.84, 0.76, 0.88, 0.76, 0.82, 0.52, 0.65, 0.72};
    static constexpr double kDefBal[16]   = {0.14, 0.64, 0.16, 0.18, 0.20, 0.44, 0.38, 0.42, 0.30, 0.52, 0.36, 0.86, 0.32, 0.14, 0.18, 0.22};
    static constexpr double kDefClick[16] = {0.72, 0.45, 0.55, 0.58, 0.62, 0.40, 0.52, 0.42, 0.70, 0.45, 0.50, 0.68, 0.78, 0.52, 0.60, 0.64};
    static constexpr double kDefLvl[16]   = {0.92, 0.88, 0.82, 0.82, 0.82, 0.78, 0.80, 0.78, 0.80, 0.80, 0.76, 0.82, 0.80, 0.82, 0.82, 0.82};
    static constexpr double kDefPan[16]   = {0.00, 0.00,-0.36, 0.06, 0.38,-0.26, 0.30,-0.22, 0.36,-0.40, 0.18, 0.12,-0.15,-0.45, 0.22, 0.45};

    for (int i = 0; i < 16; ++i) {
      const std::string v = kIds[i];
      const std::string n = kNames[i];
      // Stock params (bd..cy already exist in PARAM_MAP_JSON; p8..p16 synthesized here)
      addVdsParam(v + "Pitch",   n + " Pitch",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefPitch[i]));
      addVdsParam(v + "Bend",    n + " Sweep",   "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefBend[i]));
      addVdsParam(v + "Decay",   n + " Decay",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefDecay[i]));
      addVdsParam(v + "Tone",    n + " Filter",  "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefTone[i]));
      addVdsParam(v + "Balance", n + " Balance", "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefBal[i]));
      addVdsParam(v + "Click",   n + " Click",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefClick[i]));
      addVdsParam(v + "Level",   n + " Level",   "float", 0.0, 1.3, 0.0, Dsp::ParamVal::fromNumber(kDefLvl[i]));
      addVdsParam("pan_" + v,    n + " Pan",     "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kDefPan[i]));

      // Pad identity & 1:1 MIDI metadata
      addVdsParam(v + "Active",   n + " Active",    "bool",   0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(i < 7));
      addVdsParam(v + "IsMetal",  n + " Card Type", "bool",   0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(kMetal[i]));
      addVdsParam(v + "MidiNote", n + " MIDI Note", "int",    0.0, 127.0, 1.0, Dsp::ParamVal::fromNumber(kMidi[i]));
      addVdsParam(v + "Name",     n + " Name",      "string", 0.0, 1.0, 0.0, Dsp::ParamVal::fromString(n));
      addVdsParam(v + "Color",    n + " Color",     "string", 0.0, 1.0, 0.0, Dsp::ParamVal::fromString(kCols[i]));

      // EXTENDED engine params (master bypass OFF by default — 100% bit-exact 1981 HEX-V when OFF!)
      const double defExtWave = (i == 5 || i == 7) ? 0.42 : (i == 9 ? 0.98 : (kMetal[i] ? 0.68 : 0.33));
      const double defExtHarm = kMetal[i] ? 0.42 : 0.0;
      const double defExtNoiseHpf = (i == 5 || i == 7) ? 0.76 : (kMetal[i] ? 0.66 : 0.25);
      const double defExtNoiseDec = (i == 5) ? 0.24 : (kMetal[i] ? 0.68 : 0.40);
      const double defExtShimmer = kMetal[i] ? 0.32 : 0.0;
      const char* defExtTrans = (i == 6 || i == 8) ? "bell" : (kMetal[i] ? "stick" : "click");
      const double defExtRes = kMetal[i] ? 0.10 : 0.15;
      const double defExtFltEnv = kMetal[i] ? 0.22 : 0.35;

      addVdsParam(v + "ExtOn",         n + " Extended",       "bool",  0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(false));
      addVdsParam(v + "ExtWave",       n + " Waveform/Alloy", "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtWave));
      addVdsParam(v + "ExtSub",        n + " Sub Octave",     "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtFmDepth",    n + " FM Depth",       "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtFmRatio",    n + " FM Ratio",       "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.29));
      addVdsParam(v + "ExtFmDecay",    n + " FM Decay",       "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.24));
      addVdsParam(v + "ExtHarm",       n + " Harmonics",      "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtHarm));
      addVdsParam(v + "ExtSweepTime",  n + " Sweep Time",     "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.25));
      addVdsParam(v + "ExtSweepCurve", n + " Sweep Curve",    "enum",  0.0, 2.0, 1.0, Dsp::ParamVal::fromString("exp"), {"exp", "lin", "snap"});

      addVdsParam(v + "ExtNoiseType",  n + " Noise Type",     "enum",  0.0, 4.0, 1.0, Dsp::ParamVal::fromString("white"), {"white", "pink", "banded", "grain", "metal"});
      addVdsParam(v + "ExtNoiseDecay", n + " Noise Decay",    "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtNoiseDec));
      addVdsParam(v + "ExtNoiseHpf",   n + " Noise HPF",      "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtNoiseHpf));
      addVdsParam(v + "ExtNoiseLpf",   n + " Noise LPF",      "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.96));
      addVdsParam(v + "ExtWire",       n + " Snare Wire",     "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtShimmer",    n + " Shimmer",        "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtShimmer));

      addVdsParam(v + "ExtTransMode",  n + " Transient Mode", "enum",  0.0, 5.0, 1.0, Dsp::ParamVal::fromString(defExtTrans), {"click", "stick", "beater", "rim", "bell", "clap"});
      addVdsParam(v + "ExtTransTone",  n + " Transient Tone", "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(kMetal[i] ? 0.70 : 0.50));
      addVdsParam(v + "ExtTransDecay", n + " Transient Dec",  "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber((i == 6 || i == 8) ? 0.52 : 0.24));
      addVdsParam(v + "ExtClapSpread", n + " Spread",         "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.35));

      addVdsParam(v + "ExtFltMode",    n + " Filter Mode",    "enum",  0.0, 3.0, 1.0, Dsp::ParamVal::fromString("lpf"), {"lpf", "bpf", "hpf", "notch"});
      addVdsParam(v + "ExtRes",        n + " Resonance",      "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtRes));
      addVdsParam(v + "ExtFltEnv",     n + " Filter Env",     "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(defExtFltEnv));
      addVdsParam(v + "ExtFltDecay",   n + " Filter Decay",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.35));
      addVdsParam(v + "ExtLowEq",      n + " Low Shelf",      "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtHighEq",     n + " High Shelf",     "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));

      addVdsParam(v + "ExtDrive",      n + " Drive",          "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtBias",       n + " Drive Bias",     "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtPunch",      n + " Punch",          "float",-1.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtBitClk",     n + " Bit / Clock",    "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtWidth",      n + " Stereo Width",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));

      addVdsParam(v + "ExtChoke",      n + " Choke Group",    "enum",  0.0, 4.0, 1.0, Dsp::ParamVal::fromString("off"), {"off", "g1", "g2", "g3", "g4"});
      addVdsParam(v + "ExtAttack",     n + " Amp Attack",     "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      addVdsParam(v + "ExtDecCurve",   n + " Decay Curve",    "enum",  0.0, 2.0, 1.0, Dsp::ParamVal::fromString("exp"), {"exp", "punch", "gated"});
      addVdsParam(v + "ExtRoll",       n + " Flam / Roll",    "enum",  0.0, 5.0, 1.0, Dsp::ParamVal::fromString("off"), {"off", "flam", "drag", "roll2", "roll3", "roll4"});
      addVdsParam(v + "ExtVelTimbre",  n + " Vel -> Timbre",  "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.35));
      addVdsParam(v + "ExtHuman",      n + " Humanize",       "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
      for (const char* slot : {"1", "2"}) {
        const std::string sl = slot;
        addVdsParam(v + "ExtVel" + sl + "Dest", n + " Vel " + sl + " Target", "enum", 0.0, 6.0, 1.0,
                    Dsp::ParamVal::fromString("off"), {"off", "pitch", "decay", "filter", "fm", "noise", "drive"});
        addVdsParam(v + "ExtVel" + sl + "Amt", n + " Vel " + sl + " Amount", "float", -1.0, 1.0, 0.0,
                    Dsp::ParamVal::fromNumber(0.0));
      }
    }
  }

  // Synthesize non-VST3 UI/DSP metadata for VU106 EXTENDED (Portion 1, vstId = 0 -> preserves 1333 Golden v32)
  {
    auto addVunoExt = [&](const std::string& key, const std::string& label, const std::string& kind,
                          double mn, double mx, double stp, Dsp::ParamVal defVal,
                          std::vector<std::string> opts = {}) {
      const std::string cid = "vuno106." + key;
      if (paramIdxByCanonical_.count(cid) > 0) return;
      ParamInfo pi;
      pi.vstId = 0;
      pi.canonicalId = cid;
      pi.scope = "instrument";
      pi.instrumentId = "vuno106";
      pi.key = key;
      pi.label = label;
      pi.kind = kind;
      pi.min = mn;
      pi.max = mx;
      pi.step = stp;
      pi.defaultValue = defVal;
      pi.options = std::move(opts);
      pi.defaultNormalized = normalize(pi, pi.defaultValue);
      paramIdxByCanonical_[pi.canonicalId] = params_.size();
      params_.push_back(std::move(pi));
    };
    addVunoExt("extEnabled",     "EXTENDED Mode",   "bool",  0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(false));
    addVunoExt("extFltEnvOn",    "Filter ADSR On",  "bool",  0.0, 1.0, 1.0, Dsp::ParamVal::fromBool(false));
    addVunoExt("extFltAttack",   "Filter Attack",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.01));
    addVunoExt("extFltDecay",    "Filter Decay",    "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.35));
    addVunoExt("extFltSustain",  "Filter Sustain",  "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.25));
    addVunoExt("extFltRelease",  "Filter Release",  "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.30));
    addVunoExt("extSubShape",    "Sub-Osc Shape",   "enum",  0.0, 3.0, 1.0, Dsp::ParamVal::fromString("square"), {"square", "tri", "saw", "sub2"});
    addVunoExt("extVoiceSpread", "Voice Spread",    "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
    addVunoExt("extGlideMs",     "Glide / Porta",   "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
    addVunoExt("extVcfDrive",    "IR3109 Drive",    "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
    addVunoExt("extBassComp",    "Bass Comp",       "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.0));
    addVunoExt("extChorusMix",   "Chorus Mix",      "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(0.50));
    addVunoExt("extChorusWidth", "Chorus Width",    "float", 0.0, 1.0, 0.0, Dsp::ParamVal::fromNumber(1.0));
  }

  // Synthesize modulator-modulates-modulator targets (mod.lfo1..16.rate/depth, mod.env1..16.depth/attack/decay/release)
  {
    auto addModTarget = [&](const std::string& cid, const std::string& key, const std::string& label, double defV) {
      if (paramIdxByCanonical_.count(cid) > 0) return;
      ParamInfo pi;
      pi.vstId = 0;
      pi.canonicalId = cid;
      pi.scope = "mod";
      pi.key = key;
      pi.label = label;
      pi.kind = "float";
      pi.min = 0.0;
      pi.max = 1.0;
      pi.step = 0.0;
      pi.defaultValue = Dsp::ParamVal::fromNumber(defV);
      pi.defaultNormalized = defV;
      paramIdxByCanonical_[pi.canonicalId] = params_.size();
      params_.push_back(std::move(pi));
    };
    for (int i = 9; i <= MAX_MACROS; ++i) {
      const std::string s = std::to_string(i);
      const std::string cid = "studio.macro" + s;
      if (paramIdxByCanonical_.count(cid) > 0) continue;
      ParamInfo pi;
      pi.vstId = 0; // Internal studio macro beyond DAW-mapped 1..8 (preserves all existing VST3 vstIds)
      pi.canonicalId = cid;
      pi.scope = "studio";
      pi.key = "macro" + s;
      pi.label = "Macro " + s;
      pi.kind = "float";
      pi.min = 0.0;
      pi.max = 1.0;
      pi.step = 0.0;
      pi.defaultValue = Dsp::ParamVal::fromNumber(0.0);
      pi.defaultNormalized = 0.0;
      paramIdxByCanonical_[pi.canonicalId] = params_.size();
      params_.push_back(std::move(pi));
    }
    for (int i = 1; i <= MAX_MOD_LFOS; ++i) {
      const std::string s = std::to_string(i);
      addModTarget("mod.lfo" + s + ".rate",  "rate",  "LFO " + s + " Rate",  0.28);
      addModTarget("mod.lfo" + s + ".depth", "depth", "LFO " + s + " Depth", 1.0);
    }
    for (int i = 1; i <= MAX_MOD_ENVS; ++i) {
      const std::string s = std::to_string(i);
      addModTarget("mod.env" + s + ".depth",   "depth",   "ENV " + s + " Depth",   1.0);
      addModTarget("mod.env" + s + ".attack",  "attack",  "ENV " + s + " Attack",  0.06);
      addModTarget("mod.env" + s + ".decay",   "decay",   "ENV " + s + " Decay",   0.34);
      addModTarget("mod.env" + s + ".release", "release", "ENV " + s + " Release", 0.28);
    }
  }

  // 3. Factory presets (239 presets across 14 instruments)
  factoryPresets_.clear();
  try {
    auto doc = json::parse(Assets::asStringView(Assets::FACTORY_PRESETS_JSON_BYTES, Assets::FACTORY_PRESETS_JSON_SIZE));
    if (doc.is_object()) {
      for (auto it = doc.begin(); it != doc.end(); ++it) {
        if (!it.value().is_array()) continue;
        std::vector<PresetEntry> list;
        list.reserve(it.value().size());
        for (const auto& p : it.value()) {
          PresetEntry e;
          e.name = p.value("name", "Preset");
          e.category = p.value("category", "");
          e.author = p.value("author", "VibeVolt");
          e.isUser = false;
          if (p.contains("tags") && p["tags"].is_array()) {
            for (const auto& t : p["tags"]) {
              if (t.is_number_integer()) e.tags.push_back(static_cast<uint8_t>(std::clamp(t.get<int>(), 0, 7)));
            }
          }
          e.rawJson = p.dump();
          list.push_back(std::move(e));
        }
        factoryPresets_[it.key()] = std::move(list);
      }
    }
  } catch (...) {
  }

  for (const auto& m : instruments_) {
    combinedPresets_[m.id] = factoryPresets_[m.id];
    activePresetIdx_[m.id] = 0;
  }
}

void StudioModel::resetToFactoryDefaults() {
  importStateJson(MacroSlots::factoryState());
}

void StudioModel::refreshUserPresets(const std::string& instId) {
  auto& out = combinedPresets_[instId];
  out = factoryPresets_[instId];
  auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr;
  if (!pm) return;
  try {
    auto arr = json::parse(pm->listUserPresetsJson(instId));
    if (!arr.is_array()) return;
    for (const auto& item : arr) {
      std::string raw;
      std::string relPath;
      std::string packName;
      if (item.is_string()) {
        raw = item.get<std::string>();
      } else if (item.is_object()) {
        raw = item.value("raw", "");
        relPath = item.value("relPath", "");
        packName = item.value("packName", "");
      } else {
        continue;
      }
      if (raw.empty()) continue;
      auto parsed = json::parse(raw);
      PresetEntry e;
      e.name = parsed.value("name", parsed.value("filename", "User Preset"));
      e.category = parsed.value("category", "User");
      e.author = parsed.value("author", "User");
      e.filename = parsed.value("filename", e.name);
      if (e.filename.empty()) e.filename = e.name;
      e.relPath = std::move(relPath);
      e.packName = std::move(packName);
      e.isUser = true;
      if (parsed.contains("tags") && parsed["tags"].is_array()) {
        for (const auto& t : parsed["tags"]) {
          if (t.is_number_integer()) e.tags.push_back(static_cast<uint8_t>(std::clamp(t.get<int>(), 0, 7)));
        }
      }
      e.rawJson = std::move(raw);
      out.push_back(std::move(e));
    }
  } catch (...) {
  }
}

void StudioModel::refreshAllUserPresets() {
  for (const auto& m : instruments_) {
    refreshUserPresets(m.id);
  }
}

const InstrumentMeta* StudioModel::findInstrument(const std::string& id) const {
  auto it = instIndexById_.find(id);
  if (it == instIndexById_.end()) return nullptr;
  return &instruments_[static_cast<size_t>(it->second)];
}

int StudioModel::instrumentIndex(const std::string& id) const {
  auto it = instIndexById_.find(id);
  return it != instIndexById_.end() ? it->second : -1;
}

const ParamInfo* StudioModel::findParam(const std::string& canonicalId) const {
  auto it = paramIdxByCanonical_.find(canonicalId);
  if (it == paramIdxByCanonical_.end()) return nullptr;
  return &params_[it->second];
}

const ParamInfo* StudioModel::findParamByVstId(uint32_t vstId) const {
  auto it = paramIdxByVstId_.find(vstId);
  if (it == paramIdxByVstId_.end()) return nullptr;
  return &params_[it->second];
}

std::vector<const ParamInfo*> StudioModel::modulatableParamsFor(const std::string& instId) const {
  std::vector<const ParamInfo*> out;
  for (const auto& p : params_) {
    if (p.kind != "float" && p.kind != "int") continue;
    if (p.scope == "instrument" && p.instrumentId == instId) {
      if (p.vstId == 0) continue;
      out.push_back(&p);
    } else if (p.scope == "channelFx" && p.instrumentId == instId) {
      out.push_back(&p);
    } else if (p.scope == "globalFx") {
      out.push_back(&p);
    } else if (p.scope == "mixer" && p.instrumentId == instId) {
      out.push_back(&p);
    }
  }
  return out;
}

std::vector<const ParamInfo*> StudioModel::modulatableParamsAllGrouped(const std::string& activeInstId) const {
  std::vector<const ParamInfo*> actSynth;
  std::vector<const ParamInfo*> actChFx;
  std::vector<const ParamInfo*> modTargets;
  std::vector<const ParamInfo*> globFx;
  std::vector<const ParamInfo*> mixer;
  std::vector<const ParamInfo*> otherSynth;

  for (const auto& p : params_) {
    if (p.kind != "float" && p.kind != "int") continue;
    if (p.scope == "instrument") {
      if (p.vstId == 0) {
        if (p.instrumentId == "vuno106" && activeInstId == "vuno106" && p.key.rfind("ext", 0) == 0) {
          actSynth.push_back(&p);
        }
        continue;
      }
      if (p.instrumentId == activeInstId) actSynth.push_back(&p);
      else otherSynth.push_back(&p);
    } else if (p.scope == "mod") {
      bool vis = false;
      if (p.canonicalId.rfind("mod.lfo", 0) == 0) {
        const int idx = std::atoi(p.canonicalId.c_str() + 7) - 1;
        if (idx >= 0 && idx < MAX_MOD_LFOS) vis = modLfos_[static_cast<size_t>(idx)].visible;
      } else if (p.canonicalId.rfind("mod.env", 0) == 0) {
        const int idx = std::atoi(p.canonicalId.c_str() + 7) - 1;
        if (idx >= 0 && idx < MAX_MOD_ENVS) vis = modEnvs_[static_cast<size_t>(idx)].visible;
      }
      if (vis) modTargets.push_back(&p);
    } else if (p.scope == "channelFx" && (p.instrumentId == activeInstId ||
               (p.instrumentId == "extin" && bridge_ && bridge_->supportsExternalInput()))) {
      actChFx.push_back(&p);
    } else if (p.scope == "globalFx") {
      globFx.push_back(&p);
    } else if (p.scope == "mixer") {
      mixer.push_back(&p);
    }
  }

  std::vector<const ParamInfo*> out;
  out.reserve(actSynth.size() + actChFx.size() + modTargets.size() + globFx.size() + mixer.size() + otherSynth.size());
  out.insert(out.end(), actSynth.begin(), actSynth.end());
  out.insert(out.end(), actChFx.begin(), actChFx.end());
  out.insert(out.end(), modTargets.begin(), modTargets.end());
  out.insert(out.end(), globFx.begin(), globFx.end());
  out.insert(out.end(), mixer.begin(), mixer.end());
  out.insert(out.end(), otherSynth.begin(), otherSynth.end());
  return out;
}

const std::vector<PresetEntry>& StudioModel::presetsFor(const std::string& instId) const {
  static const std::vector<PresetEntry> kEmpty;
  auto it = combinedPresets_.find(instId);
  return it != combinedPresets_.end() ? it->second : kEmpty;
}

int StudioModel::activePresetIndex(const std::string& instId) const {
  auto it = activePresetIdx_.find(instId);
  return it != activePresetIdx_.end() ? it->second : 0;
}

bool StudioModel::loadPreset(const std::string& instId, int presetIndex) {
  const auto& list = presetsFor(instId);
  if (presetIndex < 0 || presetIndex >= static_cast<int>(list.size())) return false;
  return loadPresetFromJson(instId, list[static_cast<size_t>(presetIndex)].rawJson, presetIndex);
}

std::vector<uint8_t> StudioModel::effectivePresetTags(const std::string& instId, int presetIndex) const {
  const auto& list = presetsFor(instId);
  if (presetIndex < 0 || presetIndex >= static_cast<int>(list.size())) return {};
  auto it = presetTagOverrides_.find(instId + "|" + list[static_cast<size_t>(presetIndex)].name);
  if (it != presetTagOverrides_.end()) return it->second;
  return list[static_cast<size_t>(presetIndex)].tags;
}

void StudioModel::togglePresetTag(const std::string& instId, int presetIndex, int colorIdx) {
  if (colorIdx < 0 || colorIdx > 7) return;
  const auto& list = presetsFor(instId);
  if (presetIndex < 0 || presetIndex >= static_cast<int>(list.size())) return;
  const std::string key = instId + "|" + list[static_cast<size_t>(presetIndex)].name;
  std::vector<uint8_t> cur;
  auto it = presetTagOverrides_.find(key);
  if (it != presetTagOverrides_.end()) cur = it->second;
  else cur = list[static_cast<size_t>(presetIndex)].tags;
  auto pos = std::find(cur.begin(), cur.end(), static_cast<uint8_t>(colorIdx));
  if (pos != cur.end()) cur.erase(pos);
  else cur.push_back(static_cast<uint8_t>(colorIdx));
  std::sort(cur.begin(), cur.end());
  presetTagOverrides_[key] = std::move(cur);
  notifyChanged();
}

void StudioModel::setPresetTagOverrides(const std::unordered_map<std::string, std::vector<uint8_t>>& overrides) {
  presetTagOverrides_ = overrides;
  notifyChanged();
}

std::string StudioModel::presetTagOverridesJson() const {
  json o = json::object();
  for (const auto& [k, v] : presetTagOverrides_) {
    json arr = json::array();
    for (uint8_t c : v) arr.push_back(static_cast<int>(c));
    o[k] = std::move(arr);
  }
  return o.dump();
}

bool StudioModel::loadPresetFromJson(const std::string& instId, const std::string& rawJson, int presetIndexToSet) {
  try {
    auto doc = json::parse(rawJson);
    if (!doc.is_object()) return false;
    if (!findInstrument(instId)) return false;
    // Preflight even route-only presets. Claim free original IDs first so a
    // displaced source cannot take another source's automation slot.
    auto plan = macroPlan(instId);
    std::array<bool, MAX_MACROS + 1> required{};
    if (doc.contains("macros")) {
      if (!doc["macros"].is_array()) return false;
      for (const auto& m : doc["macros"]) {
        int n = m.value("id", 0);
        if (n < 1 || n > MAX_MACROS || required[n]) return false;
        required[n] = true;
      }
    }
    if (doc.contains("modRoutes")) {
      if (!doc["modRoutes"].is_array()) return false;
      for (const auto& route : doc["modRoutes"]) {
        auto src = route.value("source", "");
        if (!src.starts_with("macro")) continue;
        int n = MacroSlots::id(src);
        if (!n) return false;
        required[n] = true;
      }
    }
    for (int n = 1; n <= MAX_MACROS; ++n)
      if (required[n] && !plan.busy[n]) plan.claim(n);
    for (int n = 1; n <= MAX_MACROS; ++n) {
      if (required[n] && !plan.claim(n)) {
        macroCapacityError_ = true;
        notifyChanged();
        return false;
      }
    }
    const PresetRoutes scope(*this, instId);
    // Plan LFO/ENV dependencies as well. A failed nested target must not
    // silently point to a different instrument's modulator.
    auto reserveMods = [&](const std::string& prefix, const char* field,
                           const auto& masks, auto& remap) {
      const int limit = static_cast<int>(remap.size()) - 1;
      uint32_t busy = 0;
      for (const auto& [owner, mask] : masks) if (owner != instId) busy |= mask;
      auto number = [&](const std::string& source) {
        if (!source.starts_with(prefix)) return 0;
        int n = std::atoi(source.c_str() + prefix.size());
        return n > 0 && n <= limit ? n : -1;
      };
      for (const auto& r : modRoutes_) {
        if (scope.includes(r, true)) continue;
        for (int n : {number(r.source), number(PresetRoutes::targetSource(r.target))})
          if (n > 0) busy |= 1u << (n - 1);
      }
      auto reserve = [&](int n) {
        if (n < 1 || n > limit) return false;
        if (remap[n]) return true;
        int dest = n;
        if (busy & (1u << (dest - 1))) {
          dest = 1;
          while (dest <= limit && (busy & (1u << (dest - 1)))) ++dest;
          if (dest > limit) return false;
        }
        busy |= 1u << (dest - 1);
        remap[n] = dest;
        return true;
      };
      if (doc.contains(field)) {
        for (const auto& entry : doc[field]) if (!reserve(entry.value("id", 0))) return false;
      }
      if (doc.contains("modRoutes")) {
        for (const auto& r : doc["modRoutes"]) {
          for (int n : {number(r.value("source", "")), number(PresetRoutes::targetSource(r.value("target", "")))})
            if (n && !reserve(n)) return false;
        }
      }
      return true;
    };
    std::array<int, MAX_MOD_LFOS + 1> lfoRemap{};
    std::array<int, MAX_MOD_ENVS + 1> envRemap{};
    if (!reserveMods("lfo", "modLfos", userAddedLfosByInst_, lfoRemap) ||
        !reserveMods("env", "modEnvs", userAddedEnvsByInst_, envRemap)) return false;

    macroCapacityError_ = false;
    if (presetIndexToSet >= 0) activePresetIdx_[instId] = presetIndexToSet;

    if (doc.contains("params") && doc["params"].is_object()) {
      auto& pmap = instParams_[instId];
      const bool prevSeqPlaying = pmap.count("seqPlaying") ? pmap["seqPlaying"].asBool() : false;
      const bool prevDawSync = pmap.count("dawSync") ? pmap["dawSync"].asBool() : false;
      json batch = json::object();

      // 1. Clean-slate reset of ALL parameters for this instrument to canonical defaults
      //    so omitted keys from a previous preset (e.g. CARP 26 S&H chirps, Ring Mod, FM, Sync) NEVER bleed over!
      for (const auto& def : params_) {
        if (def.scope != "instrument" || def.instrumentId != instId) continue;
        if (def.key == "seqPlaying" || def.key == "dawSync") continue;
        if (instId == "shlol" && def.key.rfind("seqNote", 0) == 0) continue;
        pmap[def.key] = def.defaultValue;
        batch[def.key] = paramValToJson(def.defaultValue);
      }

      // Neutralize modulation depths & per-osc switches whose catalog init values are non-zero,
      // so clean presets that omit them stay completely pure (zero leaked or injected mod!).
      auto setNeutral = [&](const char* k, const Dsp::ParamVal& v) {
        pmap[k] = v;
        batch[k] = paramValToJson(v);
      };
      if (instId == "xpanda") {
        for (const char* k : {"vco1Tri", "vco1Saw", "vco1Pulse", "vco2Tri", "vco2Saw", "vco2Pulse"}) {
          setNeutral(k, Dsp::ParamVal::fromBool(false));
        }
        for (const char* k : {"mod1Amt", "mod2Amt", "mod3Amt", "mod4Amt", "mod5Amt",
                              "mod6Amt", "mod7Amt", "mod8Amt", "mod9Amt", "mod10Amt"}) {
          setNeutral(k, Dsp::ParamVal::fromNumber(0.0));
        }
        for (const char* k : {"mod1On", "mod2On", "mod3On", "mod4On", "mod5On",
                              "mod6On", "mod7On", "mod8On", "mod9On", "mod10On"}) {
          setNeutral(k, Dsp::ParamVal::fromBool(true));
        }
      } else if (instId == "modelv") {
        setNeutral("glideOn", Dsp::ParamVal::fromBool(false));
      } else if (instId == "mvs20") {
        setNeutral("mgFilterAmt", Dsp::ParamVal::fromNumber(0.0));
      } else if (instId == "shlol") {
        setNeutral("modAmt", Dsp::ParamVal::fromNumber(0.0));
      } else if (instId == "vuno106") {
        setNeutral("lfoPitchAmt", Dsp::ParamVal::fromNumber(0.0));
        setNeutral("lfoFilterAmt", Dsp::ParamVal::fromNumber(0.0));
        setNeutral("noiseLevel", Dsp::ParamVal::fromNumber(0.0));
      } else if (instId == "vp8000") {
        setNeutral("lfo1PitchAmt", Dsp::ParamVal::fromNumber(0.0));
        setNeutral("lfo2CtrlAmt", Dsp::ParamVal::fromNumber(0.0));
        setNeutral("fltLfoAmt", Dsp::ParamVal::fromNumber(0.0));
      } else if (instId == "ovxa") {
        setNeutral("lfoOscAmt", Dsp::ParamVal::fromNumber(0.0));
        setNeutral("lfoPwmAmt", Dsp::ParamVal::fromNumber(0.0));
      }

      // 2. Overlay the target preset's explicit parameter values
      for (auto it = doc["params"].begin(); it != doc["params"].end(); ++it) {
        Dsp::ParamVal pv = jsonToParamVal(it.value());
        pmap[it.key()] = pv;
        batch[it.key()] = it.value();
      }

      // Switching patches while playing must not reset a sequencer's clock.
      if (prevSeqPlaying || !doc["params"].contains("seqPlaying")) {
        batch.erase("seqPlaying");
        pmap["seqPlaying"] = Dsp::ParamVal::fromBool(prevSeqPlaying);
      }
      if (!doc["params"].contains("dawSync")) {
        pmap["dawSync"] = Dsp::ParamVal::fromBool(prevDawSync);
      }
      if (pmap["dawSync"].asBool() && hasHostClock_) {
        pmap["bpm"] = Dsp::ParamVal::fromNumber(hostBpm_);
        batch["bpm"] = hostBpm_;
      }

      if (bridge_) {
        // Silence hanging voices/envelopes/LPG tails from the previous preset before applying the new patch
        json resetMsg = {{"type", "resetVoices"}, {"id", instId}};
        if (!prevSeqPlaying || (instId != "v303" && instId != "shlol"))
          bridge_->sendDspMessage(resetMsg.dump());
        json msg = {{"type", "setParams"}, {"id", instId}, {"params", batch}};
        bridge_->sendDspMessage(msg.dump());
      }
    }

    if (instId == "vdsv") {
      resetVdsVPadOrder();
      if (doc.contains("vdsvPadOrder") && doc["vdsvPadOrder"].is_array()) {
        std::vector<std::string> nextOrder;
        for (const auto& item : doc["vdsvPadOrder"]) {
          if (item.is_string()) {
            const std::string pid = item.get<std::string>();
            if (std::find(nextOrder.begin(), nextOrder.end(), pid) == nextOrder.end()) {
              nextOrder.push_back(pid);
            }
          }
        }
        for (const char* defId : {"bd", "sd", "lt", "mt", "ht", "hh", "cy",
                                  "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"}) {
          if (std::find(nextOrder.begin(), nextOrder.end(), defId) == nextOrder.end()) {
            nextOrder.emplace_back(defId);
          }
        }
        vdsvPadOrder_ = std::move(nextOrder);
      }
    }

    if (instId == "mvs20") {
      // Always replace MS-XX patch cables cleanly (empty if preset uses no cables!)
      std::vector<Dsp::Mvs20PatchCable> cables;
      if (doc.contains("mvs20Cables") && doc["mvs20Cables"].is_array()) {
        for (const auto& c : doc["mvs20Cables"]) {
          cables.push_back(Dsp::Mvs20PatchCable{c.value("from", ""), c.value("to", "")});
        }
      }
      setMvs20Cables(cables);
    }

    // A one-pattern preset replaces the previous chain instead of writing over its live slot.
    if (!doc.contains("patternSlots") && (doc.contains("v303Steps") ||
        doc.contains("shlolNotes") || doc.contains("drumPattern"))) {
      sequenceSlots_[instId] = {};
      patternChains_[instId] = {};
    }
    if (instId == "v303" && doc.contains("v303Steps")) {
      acidSteps_ = doc.at("v303Steps").get<Dsp::AcidPattern>();
      sendAcidSteps();
      autoSaveActiveSequenceSlot(instId);
    }
    if (instId == "shlol" && doc.contains("shlolNotes") && doc["shlolNotes"].is_array()) {
      const auto& arr = doc["shlolNotes"];
      for (size_t i = 0; i < 16 && i < arr.size(); ++i) {
        const int v = arr[i].get<int>();
        shlolNotes_[i] = (v < 0) ? -1 : (v == 0 ? 0 : std::clamp(v, 1, 127));
      }
      if (bridge_) {
        json msg = {{"type", "shlolSeqNotes"}, {"notes", shlolNotes_}};
        bridge_->sendDspMessage(msg.dump());
      }
      autoSaveActiveSequenceSlot("shlol");
    }

    if (doc.contains("drumPattern") && doc["drumPattern"].is_object()) {
      auto& pat = drumPatterns_[instId];
      pat.clear();
      for (auto it = doc["drumPattern"].begin(); it != doc["drumPattern"].end(); ++it) {
        if (!it.value().is_array()) continue;
        std::array<bool, 16> steps{};
        for (size_t i = 0; i < 16 && i < it.value().size(); ++i) {
          steps[i] = it.value()[i].is_boolean() ? it.value()[i].get<bool>() : (it.value()[i].get<int>() != 0);
        }
        pat[it.key()] = steps;
      }
      std::array<bool, 16> acc{};
      if (doc.contains("drumAccents") && doc["drumAccents"].is_array()) {
        for (size_t i = 0; i < 16 && i < doc["drumAccents"].size(); ++i) {
          acc[i] = doc["drumAccents"][i].is_boolean() ? doc["drumAccents"][i].get<bool>() : (doc["drumAccents"][i].get<int>() != 0);
        }
      }
      drumAccents_[instId] = acc;
      if (bridge_) {
        json msg = {{"type", "drumPattern"}, {"id", instId}, {"pattern", doc["drumPattern"]}, {"accents", acc}};
        bridge_->sendDspMessage(msg.dump());
      }
      autoSaveActiveSequenceSlot(instId);
    }

    // Multi-slot A-D preset support (patternSlots + patternChainEnabled + patternRepeatCounts)
    if (doc.contains("patternSlots") && doc["patternSlots"].is_array()) {
      auto& slots = sequenceSlots_[instId];
      auto& chain = patternChains_[instId];
      for (size_t s = 0; s < 4; ++s) {
        slots[s] = SavedSequenceSlot{};
      }
      int populatedCount = 0;
      for (size_t s = 0; s < 4 && s < doc["patternSlots"].size(); ++s) {
        const auto& sj = doc["patternSlots"][s];
        if (!sj.is_object()) continue;
        auto& dst = slots[s];
        dst.version = 1;
        dst.populated = sj.value("populated", true);
        dst.label = sj.value("label", std::string(1, static_cast<char>('A' + s)));
        dst.drumPattern.clear();
        if (sj.contains("drumPattern") && sj["drumPattern"].is_object()) {
          for (auto vit = sj["drumPattern"].begin(); vit != sj["drumPattern"].end(); ++vit) {
            if (!vit.value().is_array()) continue;
            std::array<bool, 16> stArr{};
            for (size_t k = 0; k < 16 && k < vit.value().size(); ++k) {
              stArr[k] = vit.value()[k].is_boolean() ? vit.value()[k].get<bool>() : (vit.value()[k].get<int>() != 0);
            }
            dst.drumPattern[vit.key()] = stArr;
          }
        }
        dst.drumAccents.fill(false);
        if (sj.contains("drumAccents") && sj["drumAccents"].is_array()) {
          for (size_t k = 0; k < 16 && k < sj["drumAccents"].size(); ++k) {
            dst.drumAccents[k] = sj["drumAccents"][k].is_boolean() ? sj["drumAccents"][k].get<bool>() : (sj["drumAccents"][k].get<int>() != 0);
          }
        }
        if (sj.contains("v303Steps")) dst.v303Steps = sj.at("v303Steps").get<Dsp::AcidPattern>();
        if (sj.contains("shlolNotes") && sj["shlolNotes"].is_array()) {
          for (size_t k = 0; k < 16 && k < sj["shlolNotes"].size(); ++k) {
            dst.shlolNotes[k] = std::clamp(sj["shlolNotes"][k].get<int>(), -1, 127);
          }
        }
        if (dst.populated) ++populatedCount;
      }
      chain.activeSlot = 0;
      chain.barsPlayedInSlot = 0;
      chain.lastObservedStep = -1;
      chain.enabled = doc.value("patternChainEnabled", populatedCount > 1);
      if (doc.contains("patternRepeatCounts") && doc["patternRepeatCounts"].is_array()) {
        for (size_t s = 0; s < 4 && s < doc["patternRepeatCounts"].size(); ++s) {
          chain.repeatCounts[s] = std::clamp(doc["patternRepeatCounts"][s].get<int>(), 0, 8);
        }
      } else {
        for (size_t s = 0; s < 4; ++s) {
          chain.repeatCounts[s] = slots[s].populated ? 1 : 0;
        }
      }
      if (instId == "shlol" && slots[0].populated) {
        shlolNotes_ = slots[0].shlolNotes;
        if (bridge_) bridge_->sendDspMessage(json{{"type","shlolSeqNotes"},{"notes",shlolNotes_}}.dump());
      }
      if (instId == "v303" && slots[0].populated) {
        acidSteps_ = slots[0].v303Steps;
        sendAcidSteps();
      }
      if (slots[0].populated && !slots[0].drumPattern.empty()) {
        drumPatterns_[instId] = slots[0].drumPattern;
        drumAccents_[instId] = slots[0].drumAccents;
        if (bridge_) {
          json pobj = json::object();
          for (const auto& [vk, stArr] : slots[0].drumPattern) pobj[vk] = stArr;
          json msg = {{"type", "drumPattern"}, {"id", instId}, {"pattern", pobj}, {"accents", slots[0].drumAccents}};
          bridge_->sendDspMessage(msg.dump());
        }
      }
      syncPatternChainToDsp(instId);
    }

    const std::string pfx = instId + ".";
    // Evaluate membership before releasing any slot.
    std::erase_if(modRoutes_, [&](const auto& r) { return scope.includes(r, true); });
    userAddedLfosByInst_[instId] = 0u;
    userAddedEnvsByInst_[instId] = 0u;
    for (auto& m : macros_) {
      if (m.owner == instId)
        m = MacroSlotUi{m.id, "MACRO " + std::to_string(m.id), 0.0, false, true, defaultMacroColor(m.id)};
    }
    for (int local = 1; local <= MAX_MACROS; ++local) {
      if (int n = plan.mapped[local]) {
        macros_[n - 1] = MacroSlotUi{n, "MACRO " + std::to_string(local), 0.0, true, true,
                                     defaultMacroColor(n), instId};
      }
    }
    uint32_t presetLfoMask = 0u;
    uint32_t presetEnvMask = 0u;
    if (doc.contains("modRoutes") && doc["modRoutes"].is_array()) {
      int rIdx = 0;
      for (const auto& rt : doc["modRoutes"]) {
        ModRouteUi mr;
        mr.id = "preset_" + instId + "_" + std::to_string(rIdx++) + "_" + std::to_string(nextRouteSeq_++);
        mr.source = rt.value("source", "velocity");
        std::string tgt = rt.value("target", "");
        if (!tgt.empty() && tgt.find('.') == std::string::npos) tgt = pfx + tgt;
        mr.target = tgt;
        mr.min = rt.value("min", 0.0);
        mr.max = rt.value("max", 1.0);
        mr.depth = rt.value("depth", 0.0);
        mr.bipolar = rt.value("bipolar", false);
        if (!mr.target.empty()) {
          bool dropRoute = false;
          if (mr.source.size() >= 6 && mr.source.rfind("macro", 0) == 0) {
            const int origMid = std::atoi(mr.source.c_str() + 5);
            const int mid = plan.mapped[origMid];
            if (mid >= 1 && mid <= MAX_MACROS) {
              mr.source = "macro" + std::to_string(mid);
              auto& slot = macros_[static_cast<size_t>(mid - 1)];
              slot.visible = true;
              slot.enabled = true;
            } else {
              dropRoute = true;
            }
          } else if (mr.source.size() >= 4 && mr.source.rfind("lfo", 0) == 0) {
            const int origLid = std::atoi(mr.source.c_str() + 3);
            const int lid = lfoRemap.at(origLid);
            if (lid >= 1 && lid <= MAX_MOD_LFOS) {
              mr.source = "lfo" + std::to_string(lid);
              presetLfoMask |= (1u << (lid - 1));
              auto& lfo = modLfos_[static_cast<size_t>(lid - 1)];
              lfo.visible = true;
              lfo.enabled = true;
            } else {
              dropRoute = true;
            }
          } else if (mr.source.size() >= 4 && mr.source.rfind("env", 0) == 0) {
            const int origEid = std::atoi(mr.source.c_str() + 3);
            const int eid = envRemap.at(origEid);
            if (eid >= 1 && eid <= MAX_MOD_ENVS) {
              mr.source = "env" + std::to_string(eid);
              presetEnvMask |= (1u << (eid - 1));
              auto& env = modEnvs_[static_cast<size_t>(eid - 1)];
              env.visible = true;
              env.enabled = true;
            } else {
              dropRoute = true;
            }
          }
          // Also remap mod-mod-mod targets ("mod.lfo<k>.*", "mod.env<k>.*") to this preset's isolated slots
          if (!dropRoute && mr.target.rfind("mod.lfo", 0) == 0) {
            const size_t dot2 = mr.target.find('.', 7);
            if (dot2 != std::string::npos) {
              const int origT = std::atoi(mr.target.c_str() + 7);
              const int mappedT = lfoRemap.at(origT);
              if (mappedT >= 1 && mappedT <= MAX_MOD_LFOS) {
                mr.target = "mod.lfo" + std::to_string(mappedT) + mr.target.substr(dot2);
                presetLfoMask |= (1u << (mappedT - 1));
              }
            }
          } else if (!dropRoute && mr.target.rfind("mod.env", 0) == 0) {
            const size_t dot2 = mr.target.find('.', 7);
            if (dot2 != std::string::npos) {
              const int origT = std::atoi(mr.target.c_str() + 7);
              const int mappedT = envRemap.at(origT);
              if (mappedT >= 1 && mappedT <= MAX_MOD_ENVS) {
                mr.target = "mod.env" + std::to_string(mappedT) + mr.target.substr(dot2);
                presetEnvMask |= (1u << (mappedT - 1));
              }
            }
          }
          if (!dropRoute) modRoutes_.push_back(std::move(mr));
        }
      }
    }
    if (doc.contains("velocityCurve") && doc["velocityCurve"].is_number()) {
      velocityCurve_ = std::clamp(doc["velocityCurve"].get<int>(), 0, 4);
    }
    if (doc.contains("velocityDeadMin") && doc["velocityDeadMin"].is_number()) {
      velocityDeadMin_ = std::clamp(doc["velocityDeadMin"].get<double>(), 0.0, 0.95);
    }
    if (doc.contains("velocityDeadMax") && doc["velocityDeadMax"].is_number()) {
      velocityDeadMax_ = std::clamp(doc["velocityDeadMax"].get<double>(), velocityDeadMin_ + 0.05, 1.0);
    }
    if (doc.contains("macros") && doc["macros"].is_array()) {
      for (const auto& mc : doc["macros"]) {
        const int origMid = mc.value("id", 0);
        const int mid = plan.mapped[origMid];
        if (mid >= 1 && mid <= MAX_MACROS) {
          auto& slot = macros_[static_cast<size_t>(mid - 1)];
          if (mc.contains("name") && mc["name"].is_string()) slot.name = mc["name"].get<std::string>();
          if (mc.contains("value") && mc["value"].is_number()) slot.value = std::clamp(mc["value"].get<double>(), 0.0, 1.0);
          slot.visible = mc.value("visible", true);
          slot.enabled = mc.value("enabled", true);
          if (mc.contains("color") && mc["color"].is_number_unsigned()) {
            slot.color = mc["color"].get<uint32_t>() | 0xFF000000u;
          }
        }
      }
    }
    if (doc.contains("modLfos") && doc["modLfos"].is_array()) {
      for (const auto& lc : doc["modLfos"]) {
        if (!lc.is_object()) continue;
        const int origLid = lc.value("id", 0);
        const int lid = lfoRemap.at(origLid);
        if (lid >= 1 && lid <= MAX_MOD_LFOS) {
          presetLfoMask |= (1u << (lid - 1));
          auto& lfo = modLfos_[static_cast<size_t>(lid - 1)];
          if (lc.contains("name") && lc["name"].is_string()) lfo.name = lc["name"].get<std::string>();
          lfo.visible = lc.value("visible", true);
          lfo.enabled = lc.value("enabled", true);
          if (lc.contains("rate") && lc["rate"].is_number()) lfo.rate = std::clamp(lc["rate"].get<double>(), 0.0, 1.0);
          if (lc.contains("audioRate") && lc["audioRate"].is_boolean()) lfo.audioRate = lc["audioRate"].get<bool>();
          if (lc.contains("sync") && lc["sync"].is_boolean()) lfo.sync = lc["sync"].get<bool>();
          if (lc.contains("shape") && lc["shape"].is_string()) lfo.shape = lc["shape"].get<std::string>();
          if (lc.contains("depth") && lc["depth"].is_number()) lfo.depth = std::clamp(lc["depth"].get<double>(), 0.0, 1.0);
          if (lc.contains("phaseOffset") && lc["phaseOffset"].is_number()) lfo.phaseOffset = std::clamp(lc["phaseOffset"].get<double>(), 0.0, 1.0);
          if (lc.contains("retrigger") && lc["retrigger"].is_boolean()) lfo.retrigger = lc["retrigger"].get<bool>();
          if (lc.contains("bipolar") && lc["bipolar"].is_boolean()) lfo.bipolar = lc["bipolar"].get<bool>();
          if (lc.contains("color") && lc["color"].is_number_unsigned()) lfo.color = lc["color"].get<uint32_t>() | 0xFF000000u;
        }
      }
    }
    if (doc.contains("modEnvs") && doc["modEnvs"].is_array()) {
      for (const auto& ec : doc["modEnvs"]) {
        if (!ec.is_object()) continue;
        const int origEid = ec.value("id", 0);
        const int eid = envRemap.at(origEid);
        if (eid >= 1 && eid <= MAX_MOD_ENVS) {
          presetEnvMask |= (1u << (eid - 1));
          auto& env = modEnvs_[static_cast<size_t>(eid - 1)];
          if (ec.contains("name") && ec["name"].is_string()) env.name = ec["name"].get<std::string>();
          env.visible = ec.value("visible", true);
          env.enabled = ec.value("enabled", true);
          if (ec.contains("trigger") && ec["trigger"].is_string()) env.trigger = ec["trigger"].get<std::string>();
          if (ec.contains("attack") && ec["attack"].is_number()) env.attack = std::clamp(ec["attack"].get<double>(), 0.0, 1.0);
          if (ec.contains("decay") && ec["decay"].is_number()) env.decay = std::clamp(ec["decay"].get<double>(), 0.0, 1.0);
          if (ec.contains("sustain") && ec["sustain"].is_number()) env.sustain = std::clamp(ec["sustain"].get<double>(), 0.0, 1.0);
          if (ec.contains("release") && ec["release"].is_number()) env.release = std::clamp(ec["release"].get<double>(), 0.0, 1.0);
          if (ec.contains("depth") && ec["depth"].is_number()) env.depth = std::clamp(ec["depth"].get<double>(), 0.0, 1.0);
          if (ec.contains("sensitivity") && ec["sensitivity"].is_number()) env.sensitivity = std::clamp(ec["sensitivity"].get<double>(), 0.0, 1.0);
          if (ec.contains("smoothing") && ec["smoothing"].is_number()) env.smoothing = std::clamp(ec["smoothing"].get<double>(), 0.0, 1.0);
          if (ec.contains("color") && ec["color"].is_number_unsigned()) env.color = ec["color"].get<uint32_t>() | 0xFF000000u;
        }
      }
    }
    userAddedLfosByInst_[instId] = presetLfoMask;
    userAddedEnvsByInst_[instId] = presetEnvMask;

    // Reset per-instrument channel FX (zero FX bleed between presets) and apply preset channelFx if present
    resetFxScope(instId);
    if (doc.contains("channelFx") && doc["channelFx"].is_object()) {
      for (auto it = doc["channelFx"].begin(); it != doc["channelFx"].end(); ++it) {
        setFxParam(instId, it.key(), jsonToParamVal(it.value()));
      }
    }
    pushModRoutesToDsp();
    syncStateToHostNow();
    notifyChanged();
    return true;
  } catch (...) {
    return false;
  }
}

bool StudioModel::stepPreset(const std::string& instId, int delta) {
  const auto& list = presetsFor(instId);
  if (list.empty()) return false;
  // Step in the order the browser shows: USER first, then each category in order of first appearance.
  std::vector<std::string> categories;
  std::vector<std::pair<int, int>> order; // (group, preset index)
  for (int k = 0; k < static_cast<int>(list.size()); ++k) {
    const auto& p = list[static_cast<size_t>(k)];
    const std::string cat = p.category.empty() ? (p.isUser ? "User" : "Factory") : p.category;
    int group = -1;
    if (!(p.isUser && (cat == "User" || cat == "USER"))) {
      auto found = std::find(categories.begin(), categories.end(), cat);
      group = static_cast<int>(found - categories.begin());
      if (found == categories.end()) categories.push_back(cat);
    }
    order.emplace_back(group, k);
  }
  std::sort(order.begin(), order.end());
  const int cur = activePresetIndex(instId);
  const int n = static_cast<int>(order.size());
  int pos = 0;
  for (int k = 0; k < n; ++k)
    if (order[static_cast<size_t>(k)].second == cur) pos = k;
  int next = (pos + delta) % n;
  if (next < 0) next += n;
  return loadPreset(instId, order[static_cast<size_t>(next)].second);
}

std::string StudioModel::serializePresetJson(const std::string& instId,
                                             const std::string& presetName,
                                             const std::string& category) const {
  json doc = json::object();
  doc["format"] = "vibevolt-preset";
  doc["version"] = 1;
  doc["instrument"] = instId;
  doc["name"] = presetName;
  doc["filename"] = presetName;
  doc["category"] = category.empty() ? "User" : category;
  doc["author"] = "User";

  json paramsObj = json::object();
  if (auto it = instParams_.find(instId); it != instParams_.end()) {
    for (const auto& [k, v] : it->second) paramsObj[k] = paramValToJson(v);
  }
  doc["params"] = paramsObj;

  if (auto fit = channelFx_.find(instId); fit != channelFx_.end() && !fit->second.empty()) {
    json fxObj = json::object();
    for (const auto& [k, v] : fit->second) fxObj[k] = paramValToJson(v);
    doc["channelFx"] = std::move(fxObj);
  }

  if (instId == "mvs20") {
    json arr = json::array();
    for (const auto& c : mvs20Cables_) arr.push_back({{"from", c.from}, {"to", c.to}});
    doc["mvs20Cables"] = arr;
  }
  if (instId == "v303") doc["v303Steps"] = acidSteps_;
  if (instId == "shlol") {
    doc["shlolNotes"] = shlolNotes_;
  }
  if (auto pit = drumPatterns_.find(instId); pit != drumPatterns_.end()) {
    json pobj = json::object();
    for (const auto& [vk, st] : pit->second) pobj[vk] = st;
    doc["drumPattern"] = pobj;
  }
  if (auto ait = drumAccents_.find(instId); ait != drumAccents_.end()) {
    doc["drumAccents"] = ait->second;
  }
  if (auto sit = sequenceSlots_.find(instId); sit != sequenceSlots_.end()) {
    bool anyMulti = false;
    for (size_t s = 1; s < 4; ++s) {
      if (sit->second[s].populated) anyMulti = true;
    }
    if (anyMulti) {
      json sArr = json::array();
      for (size_t s = 0; s < 4; ++s) {
        const auto& sl = sit->second[s];
        json dp = json::object();
        for (const auto& [vk, stArr] : sl.drumPattern) dp[vk] = stArr;
        sArr.push_back({
            {"populated", sl.populated},
            {"label", sl.label},
            {"drumPattern", std::move(dp)},
            {"drumAccents", sl.drumAccents},
            {"shlolNotes", sl.shlolNotes},
            {"v303Steps", sl.v303Steps},
        });
      }
      doc["patternSlots"] = std::move(sArr);
      const auto& ch = patternChain(instId);
      doc["patternChainEnabled"] = ch.enabled;
      doc["patternRepeatCounts"] = ch.repeatCounts;
    }
  }
  json rArr = json::array();
  const PresetRoutes scope(*this, instId);
  uint32_t usedLfoMask = 0u;
  uint32_t usedEnvMask = 0u;
  for (const auto& r : modRoutes_) {
    if (scope.includes(r, false)) {
      rArr.push_back({{"source", r.source},
                      {"target", r.target},
                      {"min", r.min},
                      {"max", r.max},
                      {"depth", r.depth},
                      {"bipolar", r.bipolar}});
      for (const auto& source : {r.source, PresetRoutes::targetSource(r.target)}) {
        if (source.starts_with("lfo") || source.starts_with("env")) {
          int n = std::atoi(source.c_str() + 3);
          if (n >= 1 && n <= (source.starts_with("lfo") ? MAX_MOD_LFOS : MAX_MOD_ENVS))
            (source.starts_with("lfo") ? usedLfoMask : usedEnvMask) |= 1u << (n - 1);
        }
      }
    }
  }
  if (!rArr.empty()) doc["modRoutes"] = std::move(rArr);
  for (const auto& m : macros_) {
    if (m.owner != instId) continue;
    doc["macros"].push_back({{"id", m.id}, {"name", m.name}, {"value", m.value},
                             {"visible", m.visible}, {"enabled", m.enabled}, {"color", m.color}});
  }
  if (usedLfoMask != 0u) {
    json lArr = json::array();
    for (int lid = 1; lid <= MAX_MOD_LFOS; ++lid) {
      if ((usedLfoMask & (1u << (lid - 1))) == 0u) continue;
      const auto& l = modLfos_[static_cast<size_t>(lid - 1)];
      lArr.push_back({{"id", l.id}, {"name", l.name}, {"visible", l.visible}, {"enabled", l.enabled},
                      {"rate", l.rate}, {"audioRate", l.audioRate}, {"sync", l.sync}, {"shape", l.shape},
                      {"depth", l.depth}, {"phaseOffset", l.phaseOffset}, {"retrigger", l.retrigger},
                      {"bipolar", l.bipolar}, {"color", l.color}});
    }
    doc["modLfos"] = std::move(lArr);
  }
  if (usedEnvMask != 0u) {
    json eArr = json::array();
    for (int eid = 1; eid <= MAX_MOD_ENVS; ++eid) {
      if ((usedEnvMask & (1u << (eid - 1))) == 0u) continue;
      const auto& e = modEnvs_[static_cast<size_t>(eid - 1)];
      eArr.push_back({{"id", e.id}, {"name", e.name}, {"visible", e.visible}, {"enabled", e.enabled},
                      {"trigger", e.trigger}, {"attack", e.attack}, {"decay", e.decay},
                      {"sustain", e.sustain}, {"release", e.release}, {"depth", e.depth},
                      {"sensitivity", e.sensitivity}, {"smoothing", e.smoothing}, {"color", e.color}});
    }
    doc["modEnvs"] = std::move(eArr);
  }
  return doc.dump(2);
}

bool StudioModel::saveUserPreset(const std::string& instId,
                                 const std::string& presetName,
                                 const std::string& category) {
  auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr;
  if (!pm || presetName.empty()) return false;

  const std::string raw = serializePresetJson(instId, presetName, category);
  const bool ok = pm->saveUserPreset(instId, presetName, raw);
  if (ok) {
    refreshUserPresets(instId);
    const auto& list = presetsFor(instId);
    for (int i = static_cast<int>(list.size()) - 1; i >= 0; --i) {
      if (list[static_cast<size_t>(i)].isUser && list[static_cast<size_t>(i)].name == presetName) {
        activePresetIdx_[instId] = i;
        break;
      }
    }
    notifyChanged();
  }
  return ok;
}

bool StudioModel::exportCurrentPresetToFile(const std::string& instId) const {
  auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr;
  if (!pm) return false;
  const auto& list = presetsFor(instId);
  const int cur = activePresetIndex(instId);
  std::string name = instId + "_patch";
  std::string cat = "User";
  if (cur >= 0 && cur < static_cast<int>(list.size())) {
    name = list[static_cast<size_t>(cur)].name;
    cat = list[static_cast<size_t>(cur)].category;
  }
  return pm->exportPresetDialog(name, serializePresetJson(instId, name, cat));
}

bool StudioModel::importPresetFromFile(const std::string& instId) {
  auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr;
  if (!pm) return false;
  std::string fname;
  const std::string raw = pm->importPresetDialog(fname);
  if (raw.empty()) return false;
  try {
    auto doc = json::parse(raw);
    if (!doc.is_object()) return false;
    Aliases::normalizePresetJson(doc);
    std::string targetInst = doc.value("instrument", instId);
    if (!findInstrument(targetInst)) targetInst = instId;
    std::string pName = doc.value("name", fname.empty() ? "Imported Patch" : fname);
    doc["name"] = pName;
    doc["filename"] = pName;
    doc["instrument"] = targetInst;
    // A capacity rejection must leave both the selected instrument and
    // any existing user preset with the same filename untouched.
    if (!loadPresetFromJson(targetInst, doc.dump())) return false;
    if (targetInst != activeId_) setActiveInstrument(targetInst);
    if (!pm->saveUserPreset(targetInst, pName, doc.dump(2))) return false;
    refreshUserPresets(targetInst);
    const auto& list = presetsFor(targetInst);
    int idx = -1;
    for (int i = static_cast<int>(list.size()) - 1; i >= 0; --i) {
      if (list[static_cast<size_t>(i)].isUser && list[static_cast<size_t>(i)].name == pName) {
        idx = i;
        break;
      }
    }
    if (idx >= 0) activePresetIdx_[targetInst] = idx;
    syncStateToHostNow();
    notifyChanged();
    return true;
  } catch (...) {
    return false;
  }
}

bool StudioModel::deleteUserPreset(const std::string& instId, int presetIndex) {
  auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr;
  const auto& list = presetsFor(instId);
  if (!pm || presetIndex < 0 || presetIndex >= static_cast<int>(list.size())) return false;
  const auto& entry = list[static_cast<size_t>(presetIndex)];
  const std::string targetFile = !entry.relPath.empty() ? entry.relPath : entry.filename;
  if (!entry.isUser || targetFile.empty()) return false;
  const bool ok = pm->deleteUserPreset(instId, targetFile);
  if (ok) {
    refreshUserPresets(instId);
    activePresetIdx_[instId] = std::min(activePresetIdx_[instId], std::max(0, static_cast<int>(presetsFor(instId).size()) - 1));
    notifyChanged();
  }
  return ok;
}

bool StudioModel::importStateJson(const std::string& rawJson) {
  if (rawJson.empty()) return false;
  try {
    auto doc = json::parse(rawJson);
    if (!doc.is_object()) return false;
    Aliases::normalizeStudioStateJson(doc);
    if (!MacroSlots::normalize(doc)) return false;
    macroCapacityError_ = false;
    const bool isFullState = (doc.value("format", "") == "vibevolt-studio-state");

    if (doc.contains("activeId") && doc["activeId"].is_string()) {
      const std::string aid = doc["activeId"].get<std::string>();
      if (findInstrument(aid)) activeId_ = aid;
    }
    if (doc.contains("hostBpm") && doc["hostBpm"].is_number()) {
      hostBpm_ = std::clamp(doc["hostBpm"].get<double>(), 40.0, 240.0);
    }
    if (doc.contains("instEnvImpact") && doc["instEnvImpact"].is_object()) {
      instEnvImpact_.clear();
      for (auto it = doc["instEnvImpact"].begin(); it != doc["instEnvImpact"].end(); ++it) {
        if (!it.value().is_object()) continue;
        Dsp::EnvironmentState es{};
        es.enabled = it.value().value("enabled", false);
        es.tempC = std::clamp(it.value().value("tempC", 22.0), -15.0, 55.0);
        es.humidityPct = std::clamp(it.value().value("humidityPct", 45.0), 5.0, 98.0);
        instEnvImpact_[it.key()] = es;
      }
    } else if (doc.contains("envImpact") && doc["envImpact"].is_object()) {
      const auto& e = doc["envImpact"];
      envImpact_.enabled = e.value("enabled", false);
      envImpact_.tempC = std::clamp(e.value("tempC", 22.0), -15.0, 55.0);
      envImpact_.humidityPct = std::clamp(e.value("humidityPct", 45.0), 5.0, 98.0);
      instEnvImpact_.clear();
      if (envImpact_.enabled) {
        for (const auto& m : instruments_) instEnvImpact_[m.id] = envImpact_;
      }
    }
    if (doc.contains("instruments") && doc["instruments"].is_object()) {
      for (auto it = doc["instruments"].begin(); it != doc["instruments"].end(); ++it) {
        if (!it.value().is_object()) continue;
        auto& pmap = instParams_[it.key()];
        if (isFullState) pmap.clear();
        for (auto pit = it.value().begin(); pit != it.value().end(); ++pit) {
          pmap[pit.key()] = jsonToParamVal(pit.value());
        }
      }
    }
    if (doc.contains("globalFx") && doc["globalFx"].is_object()) {
      if (isFullState) globalFx_.clear();
      for (auto it = doc["globalFx"].begin(); it != doc["globalFx"].end(); ++it) {
        globalFx_[it.key()] = jsonToParamVal(it.value());
      }
    }
    if (isFullState) {
      channelFx_.erase("extin");
      fxLoopRack_.clear();
      fxLoopPos_ = 2;
      fxLoopMix_ = 1.0;
    }
    if (doc.contains("fxLoop") && doc["fxLoop"].is_object()) {
      fxLoopRack_ = doc["fxLoop"].value("rack", "");
      fxLoopPos_ = std::clamp(doc["fxLoop"].value("pos", 2), 0, 6);
      fxLoopMix_ = std::clamp(doc["fxLoop"].value("mix", 1.0), 0.0, 1.0);
    }
    if (doc.contains("channelFx") && doc["channelFx"].is_object()) {
      for (auto it = doc["channelFx"].begin(); it != doc["channelFx"].end(); ++it) {
        if (!it.value().is_object()) continue;
        auto& fx = channelFx_[it.key()];
        if (isFullState) fx.clear();
        for (auto pit = it.value().begin(); pit != it.value().end(); ++pit) {
          fx[pit.key()] = jsonToParamVal(pit.value());
        }
      }
    }
    if (doc.contains("channels") && doc["channels"].is_object()) {
      for (auto it = doc["channels"].begin(); it != doc["channels"].end(); ++it) {
        if (!it.value().is_object()) continue;
        if (it.key() == "extin") {
          extChannel_.dspEnabled = true;
          extChannel_.outputEnabled = it.value().value("outputEnabled", true);
          extChannel_.solo = it.value().value("solo", false);
          extChannel_.gain = std::clamp(it.value().value("gain", 1.0), 0.0, 1.5);
          extChannel_.pan = std::clamp(it.value().value("pan", 0.0), -1.0, 1.0);
          continue;
        }
        int idx = instrumentIndex(it.key());
        if (idx < 0 || idx >= NUM_CHANNELS) continue;
        auto& ch = channels_[static_cast<size_t>(idx)];
        ch.dspEnabled = it.value().value("dspEnabled", true);
        ch.outputEnabled = it.value().value("outputEnabled", true);
        ch.midiPin = it.value().value("midiPin", false);
        ch.solo = it.value().value("solo", false);
        ch.gain = std::clamp(it.value().value("gain", Dsp::kInternalHeadroomTrim), 0.0, 1.5);
        ch.pan = std::clamp(it.value().value("pan", 0.0), -1.0, 1.0);
      }
    }
    if (doc.contains("mvs20Cables") && doc["mvs20Cables"].is_array()) {
      mvs20Cables_.clear();
      for (const auto& c : doc["mvs20Cables"]) {
        mvs20Cables_.push_back(Dsp::Mvs20PatchCable{c.value("from", ""), c.value("to", "")});
      }
    }
    if (doc.contains("v303Steps")) acidSteps_ = doc.at("v303Steps").get<Dsp::AcidPattern>();
    if (doc.contains("shlolNotes") && doc["shlolNotes"].is_array()) {
      for (size_t i = 0; i < 16 && i < doc["shlolNotes"].size(); ++i) {
        const int v = doc["shlolNotes"][i].get<int>();
        shlolNotes_[i] = (v < 0) ? -1 : (v == 0 ? 0 : std::clamp(v, 1, 127));
      }
    }
    if (doc.contains("drumPatterns") && doc["drumPatterns"].is_object()) {
      for (auto it = doc["drumPatterns"].begin(); it != doc["drumPatterns"].end(); ++it) {
        if (!it.value().is_object()) continue;
        auto& pat = drumPatterns_[it.key()];
        pat.clear();
        for (auto vit = it.value().begin(); vit != it.value().end(); ++vit) {
          if (!vit.value().is_array()) continue;
          std::array<bool, 16> steps{};
          for (size_t i = 0; i < 16 && i < vit.value().size(); ++i) {
            steps[i] = vit.value()[i].is_boolean() ? vit.value()[i].get<bool>() : (vit.value()[i].get<int>() != 0);
          }
          pat[vit.key()] = steps;
        }
      }
    }
    if (doc.contains("drumAccents") && doc["drumAccents"].is_object()) {
      for (auto it = doc["drumAccents"].begin(); it != doc["drumAccents"].end(); ++it) {
        if (!it.value().is_array()) continue;
        std::array<bool, 16> acc{};
        for (size_t i = 0; i < 16 && i < it.value().size(); ++i) {
          acc[i] = it.value()[i].is_boolean() ? it.value()[i].get<bool>() : (it.value()[i].get<int>() != 0);
        }
        drumAccents_[it.key()] = acc;
      }
    }
    if (doc.contains("vdsvPadOrder") && doc["vdsvPadOrder"].is_array()) {
      std::vector<std::string> nextOrder;
      for (const auto& item : doc["vdsvPadOrder"]) {
        if (item.is_string()) {
          const std::string pid = item.get<std::string>();
          if (std::find(nextOrder.begin(), nextOrder.end(), pid) == nextOrder.end()) {
            nextOrder.push_back(pid);
          }
        }
      }
      for (const char* defId : {"bd", "sd", "lt", "mt", "ht", "hh", "cy",
                                "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"}) {
        if (std::find(nextOrder.begin(), nextOrder.end(), defId) == nextOrder.end()) {
          nextOrder.emplace_back(defId);
        }
      }
      vdsvPadOrder_ = std::move(nextOrder);
    }
    modWheelVal_ = std::clamp(doc.value("modWheelValue", modWheelVal_), 0.0, 1.0);
    modWheelEnabled_ = doc.value("modWheelEnabled", modWheelEnabled_);
    velocityVal_ = std::clamp(doc.value("velocityValue", velocityVal_), 0.0, 1.0);
    velocityEnabled_ = doc.value("velocityEnabled", velocityEnabled_);
    velocityCurve_ = std::clamp(doc.value("velocityCurve", velocityCurve_), 0, 4);
    velocityDeadMin_ = std::clamp(doc.value("velocityDeadMin", velocityDeadMin_), 0.0, 0.95);
    velocityDeadMax_ = std::clamp(doc.value("velocityDeadMax", velocityDeadMax_), velocityDeadMin_ + 0.05, 1.0);

    for (auto& m : macros_)
      m = MacroSlotUi{m.id, "MACRO " + std::to_string(m.id), 0.0, false, true, defaultMacroColor(m.id)};
    if (doc.contains("macros") && doc["macros"].is_array()) {
      for (size_t i = 0; i < static_cast<size_t>(MAX_MACROS) && i < doc["macros"].size(); ++i) {
        const auto& m = doc["macros"][i];
        macros_[i].owner = m.value("owner", "");
        macros_[i].name = m.value("name", "MACRO " + std::to_string(i + 1));
        macros_[i].value = std::clamp(m.value("value", 0.0), 0.0, 1.0);
        macros_[i].visible = m.value("visible", false);
        macros_[i].enabled = m.value("enabled", true);
        if (m.contains("color") && m["color"].is_number_unsigned()) {
          macros_[i].color = m["color"].get<uint32_t>() | 0xFF000000u;
        } else {
          macros_[i].color = defaultMacroColor(static_cast<int>(i + 1));
        }
      }
    }
    auto loadInstMaskMap = [&](const char* key, std::unordered_map<std::string, uint32_t>& dst) {
      if (doc.contains(key) && doc[key].is_object()) {
        dst.clear();
        for (auto it = doc[key].begin(); it != doc[key].end(); ++it) {
          if (it.value().is_number_unsigned() || it.value().is_number_integer()) {
            dst[it.key()] = it.value().get<uint32_t>();
          }
        }
      }
    };

    loadInstMaskMap("userAddedLfosByInst", userAddedLfosByInst_);
    loadInstMaskMap("userAddedEnvsByInst", userAddedEnvsByInst_);
    if (doc.contains("modLfos") && doc["modLfos"].is_array()) {
      for (size_t i = 0; i < MAX_MOD_LFOS && i < doc["modLfos"].size(); ++i) {
        const auto& l = doc["modLfos"][i];
        if (!l.is_object()) continue;
        modLfos_[i].id = l.value("id", static_cast<int>(i + 1));
        modLfos_[i].name = l.value("name", "LFO " + std::to_string(i + 1));
        modLfos_[i].visible = l.value("visible", i < 2);
        modLfos_[i].enabled = l.value("enabled", true);
        modLfos_[i].rate = std::clamp(l.value("rate", 0.28), 0.0, 1.0);
        modLfos_[i].audioRate = l.value("audioRate", false);
        modLfos_[i].sync = l.value("sync", false);
        modLfos_[i].shape = l.value("shape", "sine");
        modLfos_[i].depth = std::clamp(l.value("depth", 1.0), 0.0, 1.0);
        modLfos_[i].phaseOffset = std::clamp(l.value("phaseOffset", 0.0), 0.0, 1.0);
        modLfos_[i].retrigger = l.value("retrigger", false);
        modLfos_[i].bipolar = l.value("bipolar", true);
        if (l.contains("color") && l["color"].is_number_unsigned()) {
          modLfos_[i].color = l["color"].get<uint32_t>() | 0xFF000000u;
        } else {
          modLfos_[i].color = defaultLfoColor(static_cast<int>(i + 1));
        }
      }
    }
    if (doc.contains("modEnvs") && doc["modEnvs"].is_array()) {
      for (size_t i = 0; i < MAX_MOD_ENVS && i < doc["modEnvs"].size(); ++i) {
        const auto& e = doc["modEnvs"][i];
        if (!e.is_object()) continue;
        modEnvs_[i].id = e.value("id", static_cast<int>(i + 1));
        modEnvs_[i].name = e.value("name", "ENV " + std::to_string(i + 1));
        modEnvs_[i].visible = e.value("visible", i < 2);
        modEnvs_[i].enabled = e.value("enabled", true);
        modEnvs_[i].trigger = e.value("trigger", "midi");
        modEnvs_[i].attack = std::clamp(e.value("attack", 0.06), 0.0, 1.0);
        modEnvs_[i].decay = std::clamp(e.value("decay", 0.34), 0.0, 1.0);
        modEnvs_[i].sustain = std::clamp(e.value("sustain", 0.35), 0.0, 1.0);
        modEnvs_[i].release = std::clamp(e.value("release", 0.28), 0.0, 1.0);
        modEnvs_[i].depth = std::clamp(e.value("depth", 1.0), 0.0, 1.0);
        modEnvs_[i].sensitivity = std::clamp(e.value("sensitivity", 0.55), 0.0, 1.0);
        modEnvs_[i].smoothing = std::clamp(e.value("smoothing", 0.0), 0.0, 1.0);
        if (e.contains("color") && e["color"].is_number_unsigned()) {
          modEnvs_[i].color = e["color"].get<uint32_t>() | 0xFF000000u;
        } else {
          modEnvs_[i].color = defaultEnvColor(static_cast<int>(i + 1));
        }
      }
    }
    if (doc.contains("modCardOrder") && doc["modCardOrder"].is_array()) {
      std::vector<std::string> ord;
      for (const auto& item : doc["modCardOrder"]) {
        if (item.is_string()) {
          const std::string s = item.get<std::string>();
          if (std::find(ord.begin(), ord.end(), s) == ord.end()) ord.push_back(s);
        }
      }
      for (const auto& cur : modCardOrder_) {
        if (std::find(ord.begin(), ord.end(), cur) == ord.end()) ord.push_back(cur);
      }
      modCardOrder_ = std::move(ord);
    }
    if (doc.contains("modRoutes") && doc["modRoutes"].is_array()) {
      modRoutes_.clear();
      for (const auto& rt : doc["modRoutes"]) {
        ModRouteUi r;
        r.id = rt.value("id", "r_" + std::to_string(nextRouteSeq_++));
        r.source = rt.value("source", "");
        if (r.source.empty()) continue;
        r.target = rt.value("target", "");
        r.min = rt.value("min", 0.0);
        r.max = rt.value("max", 1.0);
        r.depth = rt.value("depth", 0.0);
        r.bipolar = rt.value("bipolar", false);
        if (!r.target.empty()) modRoutes_.push_back(std::move(r));
      }
    }
    if (doc.contains("sequenceSlots") && doc["sequenceSlots"].is_object()) {
      sequenceSlots_.clear();
      for (auto it = doc["sequenceSlots"].begin(); it != doc["sequenceSlots"].end(); ++it) {
        if (!it.value().is_array()) continue;
        auto& slots = sequenceSlots_[it.key()];
        for (size_t s = 0; s < 4 && s < it.value().size(); ++s) {
          const auto& sj = it.value()[s];
          if (!sj.is_object()) continue;
          auto& dst = slots[s];
          dst.version = sj.value("version", 1);
          dst.populated = sj.value("populated", false);
          dst.label = sj.value("label", "");
          dst.drumPattern.clear();
          if (sj.contains("drumPattern") && sj["drumPattern"].is_object()) {
            for (auto vit = sj["drumPattern"].begin(); vit != sj["drumPattern"].end(); ++vit) {
              if (!vit.value().is_array()) continue;
              std::array<bool, 16> st{};
              for (size_t k = 0; k < 16 && k < vit.value().size(); ++k) {
                st[k] = vit.value()[k].is_boolean() ? vit.value()[k].get<bool>() : (vit.value()[k].get<int>() != 0);
              }
              dst.drumPattern[vit.key()] = st;
            }
          }
          dst.drumAccents.fill(false);
          if (sj.contains("drumAccents") && sj["drumAccents"].is_array()) {
            for (size_t k = 0; k < 16 && k < sj["drumAccents"].size(); ++k) {
              dst.drumAccents[k] = sj["drumAccents"][k].is_boolean() ? sj["drumAccents"][k].get<bool>() : (sj["drumAccents"][k].get<int>() != 0);
            }
          }
          dst.shlolNotes.fill(0);
          if (sj.contains("v303Steps")) dst.v303Steps = sj.at("v303Steps").get<Dsp::AcidPattern>();
          if (sj.contains("shlolNotes") && sj["shlolNotes"].is_array()) {
            for (size_t k = 0; k < 16 && k < sj["shlolNotes"].size(); ++k) {
              dst.shlolNotes[k] = std::clamp(sj["shlolNotes"][k].get<int>(), -1, 127);
            }
          }
          dst.vdsvPadCards.clear();
          if (sj.contains("vdsvPadCards") && sj["vdsvPadCards"].is_array()) {
            for (const auto& pc : sj["vdsvPadCards"]) {
              if (!pc.is_object()) continue;
              SequencePadCard card;
              card.padId = pc.value("padId", "");
              card.name = pc.value("name", "");
              card.midiNote = pc.value("midiNote", 36);
              card.isMetal = pc.value("isMetal", false);
              if (!card.padId.empty()) dst.vdsvPadCards.push_back(std::move(card));
            }
          }
        }
      }
    } else if (doc.value("format", "") == "vibevolt-studio-state") {
      sequenceSlots_.clear();
    }
    if (doc.contains("patternChains") && doc["patternChains"].is_object()) {
      patternChains_.clear();
      for (auto it = doc["patternChains"].begin(); it != doc["patternChains"].end(); ++it) {
        if (!it.value().is_object()) continue;
        auto& ch = patternChains_[it.key()];
        ch.enabled = it.value().value("enabled", false);
        ch.activeSlot = std::clamp(it.value().value("activeSlot", 0), 0, 3);
        ch.barsPlayedInSlot = 0;
        ch.lastObservedStep = -1;
        if (it.value().contains("repeatCounts") && it.value()["repeatCounts"].is_array()) {
          for (size_t s = 0; s < 4 && s < it.value()["repeatCounts"].size(); ++s) {
            ch.repeatCounts[s] = std::clamp(it.value()["repeatCounts"][s].get<int>(), 0, 8);
          }
        }
      }
    } else if (doc.value("format", "") == "vibevolt-studio-state") {
      patternChains_.clear();
    }
    notifyChanged();
    return true;
  } catch (...) {
    return false;
  }
}

bool StudioModel::applyUndoRedoStateJson(const std::string& rawJson) {
  if (rawJson.empty()) return false;
  std::vector<std::pair<size_t, double>> prevNorms;
  prevNorms.reserve(params_.size());
  for (size_t i = 0; i < params_.size(); ++i) {
    const auto& p = params_[i];
    if (p.vstId != 0 && p.canonicalId != "studio.hostBpm" && p.canonicalId != "studio.activeInstrument") {
      prevNorms.emplace_back(i, getCanonicalNormalized(p.canonicalId));
    }
  }
  if (!importStateJson(rawJson)) return false;
  if (bridge_) {
    json msg = {{"type", "importStudioState"}, {"json", rawJson}};
    bridge_->sendModulationMessage(msg.dump());
    for (const auto& [idx, oldN] : prevNorms) {
      const auto& p = params_[idx];
      const double newN = getCanonicalNormalized(p.canonicalId);
      if (std::abs(newN - oldN) > 1e-6) {
        bridge_->sendParamEdit(p.vstId, newN);
      }
    }
    bridge_->syncStateToHost(rawJson);
  }
  return true;
}

std::string StudioModel::exportStateJson() const {
  json doc = json::object();
  doc["format"] = "vibevolt-studio-state";
  doc["version"] = 1;
  doc["activeId"] = activeId_;
  doc["hostBpm"] = hostBpm_;
  doc["envImpact"] = {
      {"enabled", envImpact_.enabled},
      {"tempC", envImpact_.tempC},
      {"humidityPct", envImpact_.humidityPct},
  };

  json instObj = json::object();
  for (const auto& [id, pmap] : instParams_) {
    json po = json::object();
    for (const auto& [k, v] : pmap) po[k] = paramValToJson(v);
    instObj[id] = std::move(po);
  }
  doc["instruments"] = std::move(instObj);

  json gfx = json::object();
  for (const auto& [k, v] : globalFx_) gfx[k] = paramValToJson(v);
  doc["globalFx"] = std::move(gfx);

  json cfx = json::object();
  for (const auto& [id, pmap] : channelFx_) {
    json po = json::object();
    for (const auto& [k, v] : pmap) po[k] = paramValToJson(v);
    cfx[id] = std::move(po);
  }
  doc["channelFx"] = std::move(cfx);
  doc["fxLoop"] = {{"rack", fxLoopRack_}, {"pos", fxLoopPos_}, {"mix", fxLoopMix_}};

  json chObj = json::object();
  for (const auto& ch : channels_) {
    if (ch.id.empty()) continue;
    chObj[ch.id] = {
        {"dspEnabled", ch.dspEnabled},
        {"outputEnabled", ch.outputEnabled},
      {"midiPin", ch.midiPin},
        {"solo", ch.solo},
        {"gain", ch.gain},
        {"pan", ch.pan},
    };
  }
  chObj["extin"] = {
      {"dspEnabled", true},
      {"outputEnabled", extChannel_.outputEnabled},
      {"midiPin", false},
      {"solo", extChannel_.solo},
      {"gain", extChannel_.gain},
      {"pan", extChannel_.pan},
  };
  doc["channels"] = std::move(chObj);

  json cabArr = json::array();
  for (const auto& c : mvs20Cables_) cabArr.push_back({{"from", c.from}, {"to", c.to}});
  doc["mvs20Cables"] = std::move(cabArr);
  doc["v303Steps"] = acidSteps_;
  doc["shlolNotes"] = shlolNotes_;

  json dpObj = json::object();
  for (const auto& [id, voices] : drumPatterns_) {
    json vo = json::object();
    for (const auto& [vk, st] : voices) vo[vk] = st;
    dpObj[id] = std::move(vo);
  }
  doc["drumPatterns"] = std::move(dpObj);

  json daObj = json::object();
  for (const auto& [id, acc] : drumAccents_) daObj[id] = acc;
  doc["drumAccents"] = std::move(daObj);
  doc["vdsvPadOrder"] = vdsvPadOrder_;

  if (!sequenceSlots_.empty()) {
    json ssObj = json::object();
    for (const auto& [id, slots] : sequenceSlots_) {
      json arr = json::array();
      for (const auto& sl : slots) {
        json dp = json::object();
        for (const auto& [vk, st] : sl.drumPattern) dp[vk] = st;
        json cards = json::array();
        for (const auto& c : sl.vdsvPadCards) {
          cards.push_back({{"padId", c.padId}, {"name", c.name}, {"midiNote", c.midiNote}, {"isMetal", c.isMetal}});
        }
        arr.push_back({
            {"version", sl.version},
            {"populated", sl.populated},
            {"label", sl.label},
            {"drumPattern", std::move(dp)},
            {"drumAccents", sl.drumAccents},
            {"shlolNotes", sl.shlolNotes},
            {"v303Steps", sl.v303Steps},
            {"vdsvPadCards", std::move(cards)},
        });
      }
      ssObj[id] = std::move(arr);
    }
    doc["sequenceSlots"] = std::move(ssObj);
  }
  if (!patternChains_.empty()) {
    json pcObj = json::object();
    for (const auto& [id, ch] : patternChains_) {
      pcObj[id] = {
          {"enabled", ch.enabled},
          {"activeSlot", ch.activeSlot},
          {"repeatCounts", ch.repeatCounts},
      };
    }
    doc["patternChains"] = std::move(pcObj);
  }

  doc["modWheelValue"] = modWheelVal_;
  doc["modWheelEnabled"] = modWheelEnabled_;
  doc["velocityValue"] = velocityVal_;
  doc["velocityEnabled"] = velocityEnabled_;
  doc["velocityCurve"] = velocityCurve_;
  doc["velocityDeadMin"] = velocityDeadMin_;
  doc["velocityDeadMax"] = velocityDeadMax_;

  json macArr = json::array();
  for (const auto& m : macros_) {
    macArr.push_back({
        {"id", m.id},
        {"owner", m.owner},
        {"color", m.color},
        {"name", m.name},
        {"value", m.value},
        {"visible", m.visible},
        {"enabled", m.enabled},
    });
  }
  doc["macros"] = std::move(macArr);

  json instEnvObj = json::object();
  for (const auto& [id, es] : instEnvImpact_) {
    instEnvObj[id] = {{"enabled", es.enabled}, {"tempC", es.tempC}, {"humidityPct", es.humidityPct}};
  }
  doc["instEnvImpact"] = std::move(instEnvObj);

  json lfoArr = json::array();
  for (const auto& l : modLfos_) {
    lfoArr.push_back({
        {"id", l.id}, {"name", l.name}, {"visible", l.visible}, {"enabled", l.enabled},
        {"rate", l.rate}, {"audioRate", l.audioRate}, {"sync", l.sync}, {"shape", l.shape},
        {"depth", l.depth}, {"phaseOffset", l.phaseOffset}, {"retrigger", l.retrigger},
        {"bipolar", l.bipolar}, {"color", l.color},
    });
  }
  doc["modLfos"] = std::move(lfoArr);

  json envArr = json::array();
  for (const auto& e : modEnvs_) {
    envArr.push_back({
        {"id", e.id}, {"name", e.name}, {"visible", e.visible}, {"enabled", e.enabled},
        {"trigger", e.trigger}, {"attack", e.attack}, {"decay", e.decay},
        {"sustain", e.sustain}, {"release", e.release}, {"depth", e.depth},
        {"sensitivity", e.sensitivity}, {"smoothing", e.smoothing}, {"color", e.color},
    });
  }
  doc["modEnvs"] = std::move(envArr);
  doc["modCardOrder"] = modCardOrder_;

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
  doc["modRoutes"] = std::move(rtArr);

  if (!userAddedLfosByInst_.empty()) doc["userAddedLfosByInst"] = userAddedLfosByInst_;
  if (!userAddedEnvsByInst_.empty()) doc["userAddedEnvsByInst"] = userAddedEnvsByInst_;

  return doc.dump();
}

void StudioModel::applyHostParamNormalized(uint32_t vstId, double normVal) {
  const auto* p = findParamByVstId(vstId);
  if (!p) return;
  const double clamped = std::clamp(normVal, 0.0, 1.0);
  const Dsp::ParamVal raw = denormalize(*p, clamped);

  if (p->scope == "instrument") {
    instParams_[p->instrumentId][p->key] = raw;
  } else if (p->scope == "globalFx") {
    globalFx_[p->key] = raw;
    if (p->key == "modRate") globalFx_["modRateHzOverride"] = Dsp::ParamVal::fromNumber(0.0);
  } else if (p->scope == "channelFx") {
    channelFx_[p->instrumentId][p->key] = raw;
    if (p->key == "modRate") channelFx_[p->instrumentId]["modRateHzOverride"] = Dsp::ParamVal::fromNumber(0.0);
  } else if (p->scope == "mixer") {
    int idx = instrumentIndex(p->instrumentId);
    if (idx >= 0 && idx < NUM_CHANNELS) {
      auto& ch = channels_[static_cast<size_t>(idx)];
      if (p->key == "outputEnabled") ch.outputEnabled = raw.asBool();
      else if (p->key == "solo") ch.solo = raw.asBool();
      else if (p->key == "gain") ch.gain = std::clamp(raw.asNumber(Dsp::kInternalHeadroomTrim), 0.0, 1.5);
      else if (p->key == "pan") ch.pan = std::clamp(raw.asNumber(0.0), -1.0, 1.0);
    }
  } else if (p->scope == "studio") {
    // Strictly never echo studio.hostBpm back to DAW!
    if (p->key == "hostBpm") hostBpm_ = std::clamp(raw.asNumber(120.0), 40.0, 240.0);
    else if (p->key == "modWheel") modWheelVal_ = clamped;
    else if (p->key == "velocity") velocityVal_ = clamped;
    else if (p->key == "enabled" || p->key == "envEnabled") envImpact_.enabled = raw.asBool();
    else if (p->key == "tempC" || p->key == "envTempC") envImpact_.tempC = std::clamp(raw.asNumber(22.0), -15.0, 55.0);
    else if (p->key == "humidityPct" || p->key == "envHumidityPct") envImpact_.humidityPct = std::clamp(raw.asNumber(45.0), 5.0, 98.0);
    else if (p->key.rfind("qol", 0) == 0) {
      const double prev = qolValues_.count(p->key) ? qolValues_[p->key] : 0.0;
      qolValues_[p->key] = clamped;
      QolLinks::handle(*this, p->key, prev, clamped);
    }
    else if (p->key.size() >= 6 && p->key.rfind("macro", 0) == 0) {
      int mIdx = std::atoi(p->key.c_str() + 5) - 1;
      if (mIdx >= 0 && mIdx < MAX_MACROS) macros_[static_cast<size_t>(mIdx)].value = clamped;
    }
  }
  notifyChanged();
}

void StudioModel::applyHostTransport(double bpm, bool playing, bool valid) {
  const bool wasPlaying = hostPlaying_;
  if (valid && std::isfinite(bpm) && bpm > 1.0) {
    hostBpm_ = std::clamp(bpm, 40.0, 240.0);
    hasHostClock_ = true;
  }
  hostPlaying_ = playing;
  if (wasPlaying && !playing) {
    for (const char* cid : {"d808", "d909", "leandrum", "vdsv", "shlol", "v303"}) {
      auto it = instParams_.find(cid);
      if (it != instParams_.end()) {
        it->second["seqPlaying"] = Dsp::ParamVal::fromBool(false);
      }
    }
  }
  notifyChanged();
}

void StudioModel::setActiveInstrument(const std::string& id) {
  if (!findInstrument(id)) return;
  activeId_ = id;
  if (bridge_) {
    json msg = {{"type", "setActiveInstrument"}, {"id", id}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

double StudioModel::getNum(const std::string& instId, const std::string& key, double fallback) const {
  if (auto it = instParams_.find(instId); it != instParams_.end()) {
    if (auto pit = it->second.find(key); pit != it->second.end()) {
      return pit->second.asNumber(fallback);
    }
  }
  if (const auto* def = findParam(instId + "." + key)) {
    return def->defaultValue.asNumber(fallback);
  }
  return fallback;
}

bool StudioModel::getBool(const std::string& instId, const std::string& key, bool fallback) const {
  if (auto it = instParams_.find(instId); it != instParams_.end()) {
    if (auto pit = it->second.find(key); pit != it->second.end()) {
      return pit->second.asBool();
    }
  }
  if (const auto* def = findParam(instId + "." + key)) {
    return def->defaultValue.asBool();
  }
  return fallback;
}

std::string StudioModel::getStr(const std::string& instId, const std::string& key, const std::string& fallback) const {
  if (auto it = instParams_.find(instId); it != instParams_.end()) {
    if (auto pit = it->second.find(key); pit != it->second.end()) {
      return pit->second.asString();
    }
  }
  if (const auto* def = findParam(instId + "." + key)) {
    const std::string s = def->defaultValue.asString();
    if (!s.empty()) return s;
  }
  return fallback;
}

void StudioModel::setInstrumentParam(const std::string& instId, const std::string& key, const Dsp::ParamVal& val) {
  if (!channel(instId).dspEnabled) setChannelDspEnabled(instId, true);
  instParams_[instId][key] = val;
  if (bridge_) {
    json msg = {{"type", "setParam"}, {"id", instId}, {"key", key}, {"value", paramValToJson(val)}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped(instId + "." + key, val);
  }
  notifyChanged();
}

void StudioModel::resetParamToDefault(const std::string& canonicalId) {
  const auto* p = findParam(canonicalId);
  if (!p) return;
  if (p->scope == "instrument") {
    setInstrumentParam(p->instrumentId, p->key, p->defaultValue);
  } else if (p->scope == "globalFx") {
    setFxParam("global", p->key, p->defaultValue);
  } else if (p->scope == "channelFx") {
    setFxParam(p->instrumentId, p->key, p->defaultValue);
  } else if (p->scope == "mixer") {
    if (p->key == "gain") setChannelGain(p->instrumentId, p->defaultValue.asNumber(1.0));
    else if (p->key == "pan") setChannelPan(p->instrumentId, p->defaultValue.asNumber(0.0));
  }
}

double StudioModel::getFxNum(const std::string& scopeId, const std::string& key, double fallback) const {
  const Dsp::ParamMap* mp = (scopeId == "global") ? &globalFx_ : nullptr;
  if (!mp) {
    if (auto it = channelFx_.find(scopeId); it != channelFx_.end()) mp = &it->second;
  }
  if (mp) {
    if (auto pit = mp->find(key); pit != mp->end()) return pit->second.asNumber(fallback);
  }
  return fallback;
}

bool StudioModel::getFxBool(const std::string& scopeId, const std::string& key, bool fallback) const {
  const Dsp::ParamMap* mp = (scopeId == "global") ? &globalFx_ : nullptr;
  if (!mp) {
    if (auto it = channelFx_.find(scopeId); it != channelFx_.end()) mp = &it->second;
  }
  if (mp) {
    if (auto pit = mp->find(key); pit != mp->end()) return pit->second.asBool();
  }
  return fallback;
}

std::string StudioModel::getFxStr(const std::string& scopeId, const std::string& key, const std::string& fallback) const {
  const Dsp::ParamMap* mp = (scopeId == "global") ? &globalFx_ : nullptr;
  if (!mp) {
    if (auto it = channelFx_.find(scopeId); it != channelFx_.end()) mp = &it->second;
  }
  if (mp) {
    if (auto pit = mp->find(key); pit != mp->end()) return pit->second.asString();
  }
  return fallback;
}

void StudioModel::setFxParam(const std::string& scopeId, const std::string& key, const Dsp::ParamVal& val) {
  auto writeOne = [&](const std::string& k, const Dsp::ParamVal& v) {
    if (scopeId == "global") {
      globalFx_[k] = v;
      if (bridge_) {
        json msg = {{"type", "fxParam"}, {"key", k}, {"value", paramValToJson(v)}};
        bridge_->sendDspMessage(msg.dump());
        emitVstParamEditIfMapped("fx.global." + k, v);
      }
    } else {
      channelFx_[scopeId][k] = v;
      if (bridge_) {
        json msg = {{"type", "channelFxParam"}, {"id", scopeId}, {"key", k}, {"value", paramValToJson(v)}};
        bridge_->sendDspMessage(msg.dump());
        emitVstParamEditIfMapped("fx." + scopeId + "." + k, v);
      }
    }
  };

  writeOne(key, val);
  if (key == "modRate") {
    writeOne("modRateHzOverride", Dsp::ParamVal::fromNumber(0.0));
  }

  const bool linked = (key == "delayLink") ? val.asBool() : getFxBool(scopeId, "delayLink", false);
  if (linked) {
    if (key == "delayLink" && val.asBool()) {
      writeOne("delayTimeR", Dsp::ParamVal::fromNumber(getFxNum(scopeId, "delayTimeL", 0.375)));
      writeOne("delayTimeRSync", Dsp::ParamVal::fromBool(getFxBool(scopeId, "delayTimeLSync", false)));
    } else if (key == "delayTimeL") {
      writeOne("delayTimeR", val);
    } else if (key == "delayTimeR") {
      writeOne("delayTimeL", val);
    } else if (key == "delayTimeLSync") {
      writeOne("delayTimeRSync", val);
    } else if (key == "delayTimeRSync") {
      writeOne("delayTimeLSync", val);
    }
  }
  notifyChanged();
}

void StudioModel::setFxLoop(const std::string& rack, int pos) {
  fxLoopRack_ = rack;
  fxLoopPos_ = std::clamp(pos, 0, 6);
  if (bridge_) {
    json msg = {{"type", "setFxLoop"}, {"rack", fxLoopRack_}, {"pos", fxLoopPos_}, {"mix", fxLoopMix_}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::setFxLoopMix(double mix) {
  fxLoopMix_ = std::clamp(mix, 0.0, 1.0);
  setFxLoop(fxLoopRack_, fxLoopPos_);
}

void StudioModel::resetFxScope(const std::string& scopeId) {
  static const std::pair<const char*, Dsp::ParamVal> kDryDefaults[] = {
      {"chainOrder", Dsp::ParamVal::fromString("drive,mod,delay,reverb,eq,comp")},
      {"driveEnabled", Dsp::ParamVal::fromBool(false)},
      {"driveModel", Dsp::ParamVal::fromString("tape_1073")},
      {"driveAmount", Dsp::ParamVal::fromNumber(0.25)},
      {"driveTone", Dsp::ParamVal::fromNumber(0.55)},
      {"driveBias", Dsp::ParamVal::fromNumber(0.5)},
      {"driveBoost", Dsp::ParamVal::fromNumber(0.0)},
      {"driveMix", Dsp::ParamVal::fromNumber(1.0)},
      {"modEnabled", Dsp::ParamVal::fromBool(false)},
      {"modMode", Dsp::ParamVal::fromString("chorus")},
      {"modRate", Dsp::ParamVal::fromNumber(0.28)},
      {"modRateSync", Dsp::ParamVal::fromBool(false)},
      {"modRateHzOverride", Dsp::ParamVal::fromNumber(0.0)},
      {"modDepth", Dsp::ParamVal::fromNumber(0.45)},
      {"modFeedback", Dsp::ParamVal::fromNumber(0.35)},
      {"modMix", Dsp::ParamVal::fromNumber(0.45)},
      {"delayEnabled", Dsp::ParamVal::fromBool(false)},
      {"delayModel", Dsp::ParamVal::fromString("space_vibe_201")},
      {"delayTimeL", Dsp::ParamVal::fromNumber(0.375)},
      {"delayTimeLSync", Dsp::ParamVal::fromBool(true)},
      {"delayTimeR", Dsp::ParamVal::fromNumber(0.375)},
      {"delayTimeRSync", Dsp::ParamVal::fromBool(true)},
      {"delayLink", Dsp::ParamVal::fromBool(true)},
      {"delayPingPong", Dsp::ParamVal::fromBool(true)},
      {"delayFeedback", Dsp::ParamVal::fromNumber(0.38)},
      {"delayDamp", Dsp::ParamVal::fromNumber(0.55)},
      {"delayFlutter", Dsp::ParamVal::fromNumber(0.18)},
      {"delayMix", Dsp::ParamVal::fromNumber(0.24)},
      {"reverbEnabled", Dsp::ParamVal::fromBool(false)},
      {"reverbModel", Dsp::ParamVal::fromString("hall_224")},
      {"reverbPreDelay", Dsp::ParamVal::fromNumber(0.018)},
      {"reverbSize", Dsp::ParamVal::fromNumber(0.62)},
      {"reverbDecay", Dsp::ParamVal::fromNumber(0.65)},
      {"reverbDamp", Dsp::ParamVal::fromNumber(0.45)},
      {"reverbWidth", Dsp::ParamVal::fromNumber(0.85)},
      {"reverbMix", Dsp::ParamVal::fromNumber(0.28)},
      {"eqEnabled", Dsp::ParamVal::fromBool(true)},
      {"eqModel", Dsp::ParamVal::fromString("console_4000v")},
      {"eqLowDb", Dsp::ParamVal::fromNumber(0.0)},
      {"eqMidDb", Dsp::ParamVal::fromNumber(0.0)},
      {"eqHighDb", Dsp::ParamVal::fromNumber(0.0)},
      {"compEnabled", Dsp::ParamVal::fromBool(true)},
      {"compModel", Dsp::ParamVal::fromString("vbus_vca")},
      {"compThreshold", Dsp::ParamVal::fromNumber(1.0)},
      {"compRatio", Dsp::ParamVal::fromNumber(1.0)},
      {"compMakeup", Dsp::ParamVal::fromNumber(1.0)},
      {"masterGain", Dsp::ParamVal::fromNumber(1.0)},
  };

  json batch = json::object();
  const std::string pfx = (scopeId == "global") ? "fx.global." : ("fx." + scopeId + ".");
  auto& targetMap = (scopeId == "global") ? globalFx_ : channelFx_[scopeId];
  for (const auto& [k, v] : kDryDefaults) {
    targetMap[k] = v;
    batch[k] = paramValToJson(v);
  }
  if (scopeId == "extin") {
    targetMap = Dsp::externalFxDefaults();
    for (const auto& [k,v] : targetMap) batch[k] = paramValToJson(v);
  }
  if (bridge_) {
    json msg = (scopeId == "global")
                   ? json{{"type", "fxParams"}, {"params", batch}}
                   : json{{"type", "channelFxParams"}, {"id", scopeId}, {"params", batch}};
    bridge_->sendDspMessage(msg.dump());
    for (const auto& [k, v] : kDryDefaults) {
      emitVstParamEditIfMapped(pfx + k, v);
    }
  }
  notifyChanged();
}

const ChannelUiState& StudioModel::channel(const std::string& instId) const {
  if (instId == "extin") return extChannel_;
  static const ChannelUiState kFallback{};
  int idx = instrumentIndex(instId);
  return (idx >= 0 && idx < NUM_CHANNELS) ? channels_[static_cast<size_t>(idx)] : kFallback;
}

void StudioModel::setChannelDspEnabled(const std::string& instId, bool enabled) {
  int idx = instrumentIndex(instId);
  if (idx < 0 || idx >= NUM_CHANNELS) return;
  channels_[static_cast<size_t>(idx)].dspEnabled = enabled;
  if (!enabled) {
    instParams_[instId]["seqPlaying"] = Dsp::ParamVal::fromBool(false);
  }
  if (bridge_) {
    json msg = {{"type", "setChannelDspEnabled"}, {"id", instId}, {"enabled", enabled}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

bool StudioModel::syncChannelDspEnabledFromTelemetry(int chIdx, bool enabled) {
  if (chIdx < 0 || chIdx >= NUM_CHANNELS) return false;
  auto& ch = channels_[static_cast<size_t>(chIdx)];
  if (ch.dspEnabled == enabled) return false;
  ch.dspEnabled = enabled;
  if (!enabled && !ch.id.empty()) {
    instParams_[ch.id]["seqPlaying"] = Dsp::ParamVal::fromBool(false);
  }
  notifyChanged();
  return true;
}

bool StudioModel::syncSeqPlayingFromTelemetry(const std::string& instId, bool livePlaying) {
  auto it = instParams_.find(instId);
  if (it == instParams_.end()) return false;
  const bool cur = it->second.count("seqPlaying") ? it->second["seqPlaying"].asBool() : false;
  if (cur == livePlaying) return false;
  it->second["seqPlaying"] = Dsp::ParamVal::fromBool(livePlaying);
  notifyChanged();
  return true;
}

bool StudioModel::syncModWheelFromTelemetry(double mw) {
  const double clamped = std::clamp(mw, 0.0, 1.0);
  if (std::abs(modWheelVal_ - clamped) < 1e-4) return false;
  modWheelVal_ = clamped;
  notifyChanged();
  return true;
}

void StudioModel::setMidiPin(const std::string& id, bool enabled) {
  const int idx = instrumentIndex(id);
  if (idx < 0 || idx >= NUM_CHANNELS) return;
  channels_[static_cast<size_t>(idx)].midiPin = enabled;
  if (bridge_) {
    json msg = {{"type","setMidiPin"},{"id",id},{"enabled",enabled}};
    bridge_->sendDspMessage(msg.dump());
    syncStateToHostNow();
  }
  notifyChanged();
}

void StudioModel::setChannelOutput(const std::string& instId, bool enabled) {
  if (instId == "extin") {
    extChannel_.outputEnabled = enabled;
    if (bridge_) {
      json msg = {{"type", "setChannelOutput"}, {"id", "extin"}, {"enabled", enabled}};
      bridge_->sendDspMessage(msg.dump());
      syncStateToHostNow();
    }
    notifyChanged();
    return;
  }
  int idx = instrumentIndex(instId);
  if (idx < 0 || idx >= NUM_CHANNELS) return;
  channels_[static_cast<size_t>(idx)].outputEnabled = enabled;
  if (bridge_) {
    json msg = {{"type", "setChannelOutput"}, {"id", instId}, {"enabled", enabled}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("mixer." + instId + ".outputEnabled", Dsp::ParamVal::fromBool(enabled));
  }
  notifyChanged();
}

void StudioModel::setChannelSolo(const std::string& instId, bool solo) {
  if (instId == "extin") {
    extChannel_.solo = solo;
    if (bridge_) {
      json msg = {{"type", "setChannelSolo"}, {"id", "extin"}, {"solo", solo}};
      bridge_->sendDspMessage(msg.dump());
      syncStateToHostNow();
    }
    notifyChanged();
    return;
  }
  int idx = instrumentIndex(instId);
  if (idx < 0 || idx >= NUM_CHANNELS) return;
  channels_[static_cast<size_t>(idx)].solo = solo;
  if (bridge_) {
    json msg = {{"type", "setChannelSolo"}, {"id", instId}, {"solo", solo}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("mixer." + instId + ".solo", Dsp::ParamVal::fromBool(solo));
  }
  notifyChanged();
}

void StudioModel::setChannelGain(const std::string& instId, double gain) {
  const double g = std::clamp(gain, 0.0, 1.5);
  if (instId == "extin") {
    extChannel_.gain = g;
    if (bridge_) {
      json msg = {{"type", "setChannelGain"}, {"id", "extin"}, {"gain", g}};
      bridge_->sendDspMessage(msg.dump());
      syncStateToHostNow();
    }
    notifyChanged();
    return;
  }
  int idx = instrumentIndex(instId);
  if (idx < 0 || idx >= NUM_CHANNELS) return;
  channels_[static_cast<size_t>(idx)].gain = g;
  if (bridge_) {
    json msg = {{"type", "setChannelGain"}, {"id", instId}, {"gain", g}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("mixer." + instId + ".gain", Dsp::ParamVal::fromNumber(g));
  }
  notifyChanged();
}

void StudioModel::setChannelPan(const std::string& instId, double pan) {
  const double p = std::clamp(pan, -1.0, 1.0);
  if (instId == "extin") {
    extChannel_.pan = p;
    if (bridge_) {
      json msg = {{"type", "setChannelPan"}, {"id", "extin"}, {"pan", p}};
      bridge_->sendDspMessage(msg.dump());
      syncStateToHostNow();
    }
    notifyChanged();
    return;
  }
  int idx = instrumentIndex(instId);
  if (idx < 0 || idx >= NUM_CHANNELS) return;
  channels_[static_cast<size_t>(idx)].pan = p;
  if (bridge_) {
    json msg = {{"type", "setChannelPan"}, {"id", instId}, {"pan", p}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("mixer." + instId + ".pan", Dsp::ParamVal::fromNumber(p));
  }
  notifyChanged();
}

void StudioModel::unmuteAllChannels() {
  for (const auto& im : instruments_) {
    const auto& ch = channel(im.id);
    if (!ch.outputEnabled) setChannelOutput(im.id, true);
    if (ch.solo) setChannelSolo(im.id, false);
  }
  if (!extChannel_.outputEnabled) setChannelOutput("extin", true);
  if (extChannel_.solo) setChannelSolo("extin", false);
}

bool StudioModel::isInstrumentSequencerRunning(const std::string& instId) const {
  if (!channel(instId).dspEnabled) return false;
  return getBool(instId, "seqPlaying", false);
}

void StudioModel::setManualBpm(double bpm) {
  hostBpm_ = std::clamp(bpm, 40.0, 240.0);
  if (bridge_) {
    json msg = {{"type", "setHostTransport"}, {"bpm", hostBpm_}, {"playing", hostPlaying_}, {"hasHostClock", hasHostClock_}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::syncAllBpmToActive(bool syncSteps) {
  // A running DAW follower is authoritative. Otherwise prefer the selected
  // sequence, falling back to the first running one when editing another synth.
  std::string source;
  int priority = 0;
  for (const char* id : kBpmInstrumentIds) {
    if (syncSteps && !isInstrumentSequencerRunning(id)) continue;
    const int rank = (activeId_ == id ? 2 : 0) +
                     (syncSteps ? (getBool(id,"dawSync") ? 4 : 1) : 0);
    if (rank > priority) { source = id; priority = rank; }
  }
  if (syncSteps && source.empty()) return;
  const bool host = source.empty() || getBool(source,"dawSync");
  const double target = std::clamp(host ? hostBpm_ : getNum(source,"bpm",hostBpm_),40.,240.);
  for (const char* id : kBpmInstrumentIds) {
    if (syncSteps && !isInstrumentSequencerRunning(id)) continue;
    instParams_[id]["bpm"] = Dsp::ParamVal::fromNumber(getBool(id,"dawSync") ? hostBpm_ : target);
  }
  if (bridge_) {
    json msg = {{"type","syncAllBpm"},{"bpm",target},{"sourceId",source},
                {"alignPhase",syncSteps},{"playingOnly",syncSteps}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

int StudioModel::sequencerCount() { return static_cast<int>(std::size(kBpmInstrumentIds)); }

int StudioModel::countDawSyncedInstruments() const {
  int cnt = 0;
  for (const char* bid : kBpmInstrumentIds) {
    if (getBool(bid, "dawSync", false)) ++cnt;
  }
  return cnt;
}

void StudioModel::toggleDawSyncAll() {
  const bool next = (countDawSyncedInstruments() < sequencerCount());
  for (const char* bid : kBpmInstrumentIds) {
    setInstrumentParam(bid, "dawSync", Dsp::ParamVal::fromBool(next));
  }
}

void StudioModel::setEnvImpact(bool enabled, double tempC, double humidityPct) {
  envImpact_.enabled = enabled;
  envImpact_.tempC = std::clamp(tempC, -15.0, 55.0);
  envImpact_.humidityPct = std::clamp(humidityPct, 5.0, 98.0);
  for (const auto& m : instruments_) {
    instEnvImpact_[m.id] = envImpact_;
  }
  if (bridge_) {
    json msg = {{"type", "setEnvImpact"},
                {"env",
                 {{"enabled", envImpact_.enabled},
                  {"tempC", envImpact_.tempC},
                  {"humidityPct", envImpact_.humidityPct}}}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("env.enabled", Dsp::ParamVal::fromBool(envImpact_.enabled));
    emitVstParamEditIfMapped("env.tempC", Dsp::ParamVal::fromNumber(envImpact_.tempC));
    emitVstParamEditIfMapped("env.humidityPct", Dsp::ParamVal::fromNumber(envImpact_.humidityPct));
  }
  notifyChanged();
}

const Dsp::EnvironmentState& StudioModel::instEnvImpact(const std::string& instId) const {
  static const Dsp::EnvironmentState kDefaultOff{};
  auto it = instEnvImpact_.find(instId);
  return (it != instEnvImpact_.end()) ? it->second : kDefaultOff;
}

void StudioModel::setInstEnvImpact(const std::string& instId, bool enabled, double tempC, double humidityPct) {
  auto& es = instEnvImpact_[instId];
  es.enabled = enabled;
  es.tempC = std::clamp(tempC, -50.0, 150.0);
  es.humidityPct = std::clamp(humidityPct, 5.0, 98.0);
  if (bridge_) {
    json msg = {{"type", "setInstEnvImpact"},
                {"id", instId},
                {"env", {{"enabled", es.enabled}, {"tempC", es.tempC}, {"humidityPct", es.humidityPct}}}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

bool StudioModel::instArtifactsEnabled(const std::string& instId) const {
  auto it = instArtifacts_.find(instId);
  return (it != instArtifacts_.end()) ? it->second : false;
}

void StudioModel::setInstArtifactsEnabled(const std::string& instId, bool enabled) {
  instArtifacts_[instId] = enabled;
  if (bridge_) {
    json msg = {{"type", "setInstArtifacts"}, {"id", instId}, {"enabled", enabled}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::resetVunoExtended() {
  static const char* kKeys[] = {
      "extFltEnvOn", "extFltAttack", "extFltDecay", "extFltSustain", "extFltRelease",
      "extSubShape", "extVoiceSpread", "extGlideMs", "extVcfDrive", "extBassComp",
      "extChorusMix", "extChorusWidth"};
  for (const char* k : kKeys) {
    resetParamToDefault(std::string("vuno106.") + k);
  }
}

void StudioModel::noteOn(int midi, double velocity, const std::string& targetId) {
  const std::string& effId = targetId.empty() ? activeInstrumentId() : targetId;
  if (!channel(effId).dspEnabled) setChannelDspEnabled(effId, true);
  if (!bridge_) return;
  json msg = {{"type", "noteOn"}, {"midi", midi}, {"velocity", std::clamp(velocity, 0.0, 1.0)}};
  if (!targetId.empty()) msg["id"] = targetId;
  bridge_->sendDspMessage(msg.dump());
}

void StudioModel::noteOff(int midi, const std::string& targetId) {
  if (!bridge_) return;
  json msg = {{"type", "noteOff"}, {"midi", midi}};
  if (!targetId.empty()) msg["id"] = targetId;
  bridge_->sendDspMessage(msg.dump());
}

void StudioModel::panicAllNotesOff() {
  if (channel("modelv").dspEnabled && getBool("modelv", "a440On")) setInstrumentParam("modelv", "a440On", Dsp::ParamVal::fromBool(false));
  if (bridge_) {
    bridge_->sendDspMessage(R"({"type":"allNotesOff"})");
  }
  for (const char* cid : {"d808", "d909", "leandrum", "vdsv", "shlol", "v303"}) {
    instParams_[cid]["seqPlaying"] = Dsp::ParamVal::fromBool(false);
  }
  notifyChanged();
}

void StudioModel::stopInstrument(const std::string& instId) {
  if (instId == "modelv" && channel(instId).dspEnabled && getBool(instId, "a440On"))
    setInstrumentParam(instId, "a440On", Dsp::ParamVal::fromBool(false));
  instParams_[instId]["seqPlaying"] = Dsp::ParamVal::fromBool(false);
  if (bridge_) {
    json msg = {{"type", "stopInstrument"}, {"id", instId}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::setHostStopPanic(bool enabled) {
  if (bridge_) {
    json msg = {{"type", "setHostStopPanic"}, {"enabled", enabled}};
    bridge_->sendDspMessage(msg.dump());
  }
}

void StudioModel::setMasterTuningHz(double hz) {
  const double clamped = std::clamp(std::round(hz * 10.0) / 10.0, 415.0, 465.0);
  Dsp::setMasterTuningHz(clamped);
  if (bridge_) {
    json msg = {{"type", "setMasterTuning"}, {"hz", clamped}};
    bridge_->sendDspMessage(msg.dump());
  }
}

void StudioModel::setPitchBendRange(double semitones, bool manual) {
  const double clamped = std::clamp(std::round(semitones), 1.0, 48.0);
  if (bridge_) {
    json msg = {{"type", "setPitchBendRange"}, {"semitones", clamped}, {"manual", manual}};
    bridge_->sendDspMessage(msg.dump());
  }
}

bool StudioModel::isAnySequencerPlaying() const {
  for (const char* cid : {"d808", "d909", "leandrum", "vdsv", "shlol", "v303"}) {
    if (getBool(cid, "seqPlaying", false)) return true;
  }
  return false;
}

void StudioModel::playAllSequencers(bool playing) {
  const double effBpm = hasHostClock_ ? hostBpm_ : getNum(activeId_, "bpm", hostBpm_);
  for (const char* cid : {"d808", "d909", "leandrum", "vdsv", "shlol", "v303"}) {
    const bool dspOn = channel(cid).dspEnabled;
    if (!playing) {
      instParams_[cid]["seqPlaying"] = Dsp::ParamVal::fromBool(false);
    } else if (dspOn) {
      instParams_[cid]["seqPlaying"] = Dsp::ParamVal::fromBool(true);
      if (!getBool(cid, "dawSync", false)) {
        instParams_[cid]["bpm"] = Dsp::ParamVal::fromNumber(std::clamp(effBpm, 40.0, 240.0));
      }
    }
  }
  if (bridge_) {
    json msg = {{"type", "playAllSeq"}, {"playing", playing}, {"bpm", std::clamp(effBpm, 40.0, 240.0)}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::setSequencerRepeat(const std::string& instId, bool active, int lengthSteps, bool slip) {
  if (bridge_) {
    json msg = {{"type", "seqRepeat"}, {"id", instId}, {"active", active}, {"length", lengthSteps}, {"slip", slip}};
    bridge_->sendDspMessage(msg.dump());
  }
}

void StudioModel::setPitchBend(double norm) {
  if (!bridge_) return;
  json msg = {{"type", "pitchBend"}, {"norm", std::clamp(norm, -1.0, 1.0)}};
  bridge_->sendDspMessage(msg.dump());
}

void StudioModel::setModWheel(double norm) {
  modWheelVal_ = std::clamp(norm, 0.0, 1.0);
  if (bridge_) {
    json msg = {{"type", "modWheel"}, {"norm", modWheelVal_}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("studio.modWheel", Dsp::ParamVal::fromNumber(modWheelVal_));
  }
  notifyChanged();
}

void StudioModel::setVelocity(double norm) {
  velocityVal_ = std::clamp(norm, 0.0, 1.0);
  if (bridge_) {
    json msg = {{"type", "setVelocity"}, {"value", velocityVal_}};
    bridge_->sendDspMessage(msg.dump());
    emitVstParamEditIfMapped("studio.velocity", Dsp::ParamVal::fromNumber(velocityVal_));
  }
  notifyChanged();
}

void StudioModel::setVelocityShape(int curve, double deadMin, double deadMax) {
  velocityCurve_ = std::clamp(curve, 0, 4);
  velocityDeadMin_ = std::clamp(deadMin, 0.0, 0.95);
  velocityDeadMax_ = std::clamp(deadMax, velocityDeadMin_ + 0.05, 1.0);
  pushModRoutesToDsp();
  notifyChanged();
}

void StudioModel::setModSourceEnabled(const std::string& source, bool enabled) {
  if (source == "modWheel") modWheelEnabled_ = enabled;
  else if (source == "velocity") velocityEnabled_ = enabled;
  else if (source.size() >= 6 && source.rfind("macro", 0) == 0) {
    int idx = std::atoi(source.c_str() + 5) - 1;
    if (idx >= 0 && idx < MAX_MACROS) macros_[static_cast<size_t>(idx)].enabled = enabled;
  } else if (source.rfind("lfo", 0) == 0 && source.size() >= 4) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_LFOS) modLfos_[static_cast<size_t>(idx)].enabled = enabled;
  } else if (source.rfind("env", 0) == 0 && source.size() >= 4) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_ENVS) modEnvs_[static_cast<size_t>(idx)].enabled = enabled;
  }
  if (bridge_) {
    json msg = {{"type", "setModSourceEnabled"}, {"source", source}, {"enabled", enabled}};
    bridge_->sendModulationMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

bool StudioModel::isModSourceEnabled(const std::string& source) const {
  if (source == "modWheel") return modWheelEnabled_;
  if (source == "velocity") return velocityEnabled_;
  if (source.size() >= 6 && source.rfind("macro", 0) == 0) {
    int idx = std::atoi(source.c_str() + 5) - 1;
    if (idx >= 0 && idx < MAX_MACROS) return macros_[static_cast<size_t>(idx)].enabled;
  }
  if (source.rfind("lfo", 0) == 0 && source.size() >= 4) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_LFOS) return modLfos_[static_cast<size_t>(idx)].enabled;
  }
  if (source.rfind("env", 0) == 0 && source.size() >= 4) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_ENVS) return modEnvs_[static_cast<size_t>(idx)].enabled;
  }
  return true;
}

void StudioModel::triggerDrumPad(const std::string& instId, const std::string& voice, double vel) {
  if (!channel(instId).dspEnabled) setChannelDspEnabled(instId, true);
  if (instId == "vdsv") ++drumTaps_[voice];
  if (!bridge_) return;
  json msg = {{"type", "drumPad"}, {"id", instId}, {"padId", voice}, {"velocity", std::clamp(vel, 0.0, 1.0)}};
  bridge_->sendDspMessage(msg.dump());
}

bool StudioModel::getDrumStep(const std::string& instId, const std::string& voice, int step) const {
  if (step < 0 || step >= 16) return false;
  auto it = drumPatterns_.find(instId);
  if (it == drumPatterns_.end()) return false;
  auto vit = it->second.find(voice);
  if (vit == it->second.end()) return false;
  return vit->second[static_cast<size_t>(step)];
}

void StudioModel::setDrumStep(const std::string& instId, const std::string& voice, int step, bool on) {
  if (step < 0 || step >= 16) return;
  drumPatterns_[instId][voice][static_cast<size_t>(step)] = on;
  if (bridge_) {
    json msg = {{"type", "drumStep"}, {"id", instId}, {"step", step}, {"voiceId", voice}, {"active", on}};
    bridge_->sendDspMessage(msg.dump());
  }
  autoSaveActiveSequenceSlot(instId);
  notifyChanged();
}

bool StudioModel::getDrumAccent(const std::string& instId, int step) const {
  if (step < 0 || step >= 16) return false;
  auto it = drumAccents_.find(instId);
  if (it == drumAccents_.end()) return false;
  return it->second[static_cast<size_t>(step)];
}

void StudioModel::setDrumAccent(const std::string& instId, int step, bool on) {
  if (step < 0 || step >= 16) return;
  drumAccents_[instId][static_cast<size_t>(step)] = on;
  if (bridge_) {
    json msg = {{"type", "drumStep"}, {"id", instId}, {"step", step}, {"accentOnly", true}, {"accent", on}};
    bridge_->sendDspMessage(msg.dump());
  }
  autoSaveActiveSequenceSlot(instId);
  notifyChanged();
}

void StudioModel::clearDrumVoicePattern(const std::string& instId, const std::string& voice, bool accent) {
  for (int s = 0; s < 16; ++s) {
    if (accent) setDrumAccent(instId, s, false);
    else setDrumStep(instId, voice, s, false);
  }
}

void StudioModel::clearDrumAllPatterns(const std::string& instId) {
  auto& pat = drumPatterns_[instId];
  json patJson = json::object();
  for (auto& [vk, arr] : pat) {
    arr.fill(false);
    patJson[vk] = arr;
  }
  std::array<bool, 16> zeroAcc{};
  zeroAcc.fill(false);
  drumAccents_[instId] = zeroAcc;
  if (bridge_) {
    json msg = {{"type", "drumPattern"}, {"id", instId}, {"pattern", patJson}, {"accents", zeroAcc}};
    bridge_->sendDspMessage(msg.dump());
  }
  autoSaveActiveSequenceSlot(instId);
  syncStateToHostNow();
  notifyChanged();
}

const std::array<StudioModel::SavedSequenceSlot, 4>& StudioModel::sequenceSlots(const std::string& instId) const {
  static const std::array<SavedSequenceSlot, 4> kEmpty{};
  if (auto it = sequenceSlots_.find(instId); it != sequenceSlots_.end()) return it->second;
  return kEmpty;
}

const StudioModel::PatternChainState& StudioModel::patternChain(const std::string& instId) const {
  static const PatternChainState kEmpty{};
  if (auto it = patternChains_.find(instId); it != patternChains_.end()) return it->second;
  return kEmpty;
}

void StudioModel::autoSaveActiveSequenceSlot(const std::string& instId) {
  auto& chain = patternChains_[instId];
  const int slotIdx = std::clamp(chain.activeSlot, 0, 3);
  chain.activeSlot = slotIdx;
  auto& slot = sequenceSlots_[instId][static_cast<size_t>(slotIdx)];
  slot.version = 1;
  slot.populated = true;
  slot.label = std::string(1, static_cast<char>('A' + slotIdx));
  if (instId == "v303") {
    slot.v303Steps = acidSteps_;
  } else if (instId == "shlol") {
    slot.shlolNotes = shlolNotes_;
  } else {
    slot.drumPattern = drumPatterns_[instId];
    slot.drumAccents = drumAccents_[instId];
    slot.vdsvPadCards.clear();
    if (instId == "vdsv") {
      for (const auto& p : vdsvActivePads()) {
        slot.vdsvPadCards.push_back(SequencePadCard{p.id, p.name, p.midiNote, p.isMetal});
      }
    }
  }
  syncPatternChainToDsp(instId);
}

void StudioModel::saveSequenceSlot(const std::string& instId, int slotIdx) {
  if (slotIdx < 0 || slotIdx >= 4) return;
  auto& chain = patternChains_[instId];
  chain.activeSlot = slotIdx;
  autoSaveActiveSequenceSlot(instId);
  if (chain.repeatCounts[static_cast<size_t>(slotIdx)] <= 0) {
    chain.repeatCounts[static_cast<size_t>(slotIdx)] = 1;
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::selectSequenceSlot(const std::string& instId, int slotIdx) {
  if (slotIdx < 0 || slotIdx >= 4) return;
  // Always auto-save current edits into the currently active slot before switching so nothing is ever lost!
  autoSaveActiveSequenceSlot(instId);
  auto& chain = patternChains_[instId];
  if (chain.activeSlot == slotIdx) return;

  auto& slots = sequenceSlots_[instId];
  auto& target = slots[static_cast<size_t>(slotIdx)];
  if (!target.populated) {
    // Initialize a clean, editable new slot (keeps memory persistent & enables it in Chain by default)
    target = SavedSequenceSlot{};
    target.version = 1;
    target.populated = true;
    target.label = std::string(1, static_cast<char>('A' + slotIdx));
    if (instId == "v303") {
      target.v303Steps.fill(268);
    } else if (instId == "shlol") {
      target.shlolNotes.fill(0);
    } else {
      for (const auto& [vk, _] : drumPatterns_[instId]) {
        target.drumPattern[vk].fill(false);
      }
      target.drumAccents.fill(false);
      if (instId == "vdsv") {
        for (const auto& p : vdsvActivePads()) {
          target.vdsvPadCards.push_back(SequencePadCard{p.id, p.name, p.midiNote, p.isMetal});
        }
      }
    }
    if (chain.repeatCounts[static_cast<size_t>(slotIdx)] <= 0) {
      chain.repeatCounts[static_cast<size_t>(slotIdx)] = 1;
    }
  }
  loadSequenceSlot(instId, slotIdx);
}

bool StudioModel::loadSequenceSlot(const std::string& instId, int slotIdx) {
  if (slotIdx < 0 || slotIdx >= 4) return false;
  auto it = sequenceSlots_.find(instId);
  if (it == sequenceSlots_.end()) return false;
  const auto& slot = it->second[static_cast<size_t>(slotIdx)];
  if (!slot.populated) return false;

  // Set activeSlot BEFORE pushing notes so auto-save targets the newly loaded slot
  patternChains_[instId].activeSlot = slotIdx;

  if (instId == "v303") {
    acidSteps_ = slot.v303Steps;
    sendAcidSteps();
  } else if (instId == "shlol") {
    for (size_t i = 0; i < 16; ++i) {
      const int v = slot.shlolNotes[i];
      shlolNotes_[i] = (v < 0) ? -1 : (v == 0 ? 0 : std::clamp(v, 1, 127));
    }
    if (bridge_) {
      json msg = {{"type", "shlolSeqNotes"}, {"notes", shlolNotes_}};
      bridge_->sendDspMessage(msg.dump());
    }
  } else {
    // Missing-pad safety for HEX-V: re-activate any pad referenced by this saved sequence using its saved card
    if (instId == "vdsv" && !slot.vdsvPadCards.empty()) {
      json batch = json::object();
      auto& pmap = instParams_["vdsv"];
      for (const auto& card : slot.vdsvPadCards) {
        if (!getBool("vdsv", card.padId + "Active", false)) {
          pmap[card.padId + "Active"] = Dsp::ParamVal::fromBool(true);
          pmap[card.padId + "Name"] = Dsp::ParamVal::fromString(card.name);
          pmap[card.padId + "MidiNote"] = Dsp::ParamVal::fromNumber(static_cast<double>(card.midiNote));
          pmap[card.padId + "IsMetal"] = Dsp::ParamVal::fromBool(card.isMetal);
          batch[card.padId + "Active"] = true;
          batch[card.padId + "Name"] = card.name;
          batch[card.padId + "MidiNote"] = card.midiNote;
          batch[card.padId + "IsMetal"] = card.isMetal;
        }
      }
      if (!batch.empty() && bridge_) {
        json msg = {{"type", "setParams"}, {"id", "vdsv"}, {"params", batch}};
        bridge_->sendDspMessage(msg.dump());
      }
    }
    drumPatterns_[instId] = slot.drumPattern;
    drumAccents_[instId] = slot.drumAccents;
    json patJson = json::object();
    for (const auto& [vk, st] : slot.drumPattern) patJson[vk] = st;
    if (bridge_) {
      json msg = {{"type", "drumPattern"}, {"id", instId}, {"pattern", patJson}, {"accents", slot.drumAccents}};
      bridge_->sendDspMessage(msg.dump());
    }
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
  return true;
}

void StudioModel::clearSequenceSlot(const std::string& instId, int slotIdx) {
  if (slotIdx < 0 || slotIdx >= 4) return;
  auto& chain = patternChains_[instId];
  auto& slot = sequenceSlots_[instId][static_cast<size_t>(slotIdx)];
  slot = SavedSequenceSlot{};
  slot.version = 1;
  slot.label = std::string(1, static_cast<char>('A' + slotIdx));
  if (chain.activeSlot == slotIdx) {
    slot.populated = true;
    if (instId == "v303") {
      slot.v303Steps.fill(268);
      acidSteps_ = slot.v303Steps;
      sendAcidSteps();
    } else if (instId == "shlol") {
      shlolNotes_.fill(0);
      slot.shlolNotes.fill(0);
      if (bridge_) {
        json msg = {{"type", "shlolSeqNotes"}, {"notes", shlolNotes_}};
        bridge_->sendDspMessage(msg.dump());
      }
    } else {
      clearDrumAllPatterns(instId);
    }
  } else {
    chain.repeatCounts[static_cast<size_t>(slotIdx)] = 0;
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::swapSequenceSlots(const std::string& instId, int slotA, int slotB) {
  if (slotA < 0 || slotA >= 4 || slotB < 0 || slotB >= 4 || slotA == slotB) return;
  autoSaveActiveSequenceSlot(instId);
  auto& slots = sequenceSlots_[instId];
  auto& chain = patternChains_[instId];
  std::swap(slots[static_cast<size_t>(slotA)], slots[static_cast<size_t>(slotB)]);
  slots[static_cast<size_t>(slotA)].label = std::string(1, static_cast<char>('A' + slotA));
  slots[static_cast<size_t>(slotB)].label = std::string(1, static_cast<char>('A' + slotB));
  std::swap(chain.repeatCounts[static_cast<size_t>(slotA)], chain.repeatCounts[static_cast<size_t>(slotB)]);
  if (chain.activeSlot == slotA) {
    chain.activeSlot = slotB;
  } else if (chain.activeSlot == slotB) {
    chain.activeSlot = slotA;
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::copySequenceSlot(const std::string& instId, int fromIdx, int toIdx) {
  if (fromIdx < 0 || fromIdx >= 4 || toIdx < 0 || toIdx >= 4 || fromIdx == toIdx) return;
  autoSaveActiveSequenceSlot(instId);
  auto& slots = sequenceSlots_[instId];
  auto& chain = patternChains_[instId];
  slots[static_cast<size_t>(toIdx)] = slots[static_cast<size_t>(fromIdx)];
  slots[static_cast<size_t>(toIdx)].populated = true;
  slots[static_cast<size_t>(toIdx)].label = std::string(1, static_cast<char>('A' + toIdx));
  if (chain.repeatCounts[static_cast<size_t>(toIdx)] <= 0) {
    chain.repeatCounts[static_cast<size_t>(toIdx)] = std::max(1, chain.repeatCounts[static_cast<size_t>(fromIdx)]);
  }
  if (chain.activeSlot == toIdx) {
    loadSequenceSlot(instId, toIdx);
    return;
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::toggleSequenceSlotInChain(const std::string& instId, int slotIdx) {
  if (slotIdx < 0 || slotIdx >= 4) return;
  autoSaveActiveSequenceSlot(instId);
  auto& chain = patternChains_[instId];
  auto& slot = sequenceSlots_[instId][static_cast<size_t>(slotIdx)];
  int& cnt = chain.repeatCounts[static_cast<size_t>(slotIdx)];
  if (cnt > 0) {
    cnt = 0;
  } else {
    cnt = 1;
    if (!slot.populated) {
      slot.version = 1;
      slot.populated = true;
      slot.label = std::string(1, static_cast<char>('A' + slotIdx));
    }
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::setPatternChainEnabled(const std::string& instId, bool enabled) {
  auto& chain = patternChains_[instId];
  chain.enabled = enabled;
  chain.barsPlayedInSlot = 0;
  chain.lastObservedStep = -1;
  if (enabled) {
    autoSaveActiveSequenceSlot(instId);
    if (chain.repeatCounts[static_cast<size_t>(std::clamp(chain.activeSlot, 0, 3))] <= 0) {
      chain.repeatCounts[static_cast<size_t>(std::clamp(chain.activeSlot, 0, 3))] = 1;
    }
  }
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::setPatternChainSlotBars(const std::string& instId, int slotIdx, int bars) {
  if (slotIdx < 0 || slotIdx >= 4) return;
  auto& chain = patternChains_[instId];
  chain.repeatCounts[static_cast<size_t>(slotIdx)] = std::clamp(bars, 0, 8);
  syncPatternChainToDsp(instId);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::syncPatternChainToDsp(const std::string& instId) {
  if (!bridge_) return;
  const auto& chain = patternChain(instId);
  const auto& slots = sequenceSlots(instId);
  json slotsArr = json::array();
  for (size_t i = 0; i < 4; ++i) {
    const auto& sl = slots[i];
    json sj = {{"populated", sl.populated}};
    if (instId == "v303") {
      sj["v303Steps"] = sl.v303Steps;
    } else if (instId == "shlol") {
      sj["shlolNotes"] = sl.shlolNotes;
    } else {
      json pat = json::object();
      for (const auto& [vk, st] : sl.drumPattern) pat[vk] = st;
      sj["pattern"] = std::move(pat);
      sj["accents"] = sl.drumAccents;
    }
    slotsArr.push_back(std::move(sj));
  }
  json msg = {
      {"type", "patternChainSync"},
      {"id", instId},
      {"enabled", chain.enabled},
      {"activeSlot", std::clamp(chain.activeSlot, 0, 3)},
      {"repeatCounts", chain.repeatCounts},
      {"slots", std::move(slotsArr)},
  };
  bridge_->sendDspMessage(msg.dump());
}

bool StudioModel::syncActivePatternSlotFromTelemetry(const std::string& instId, int liveSlot) {
  if (liveSlot < 0 || liveSlot >= 4) return false;
  auto it = patternChains_.find(instId);
  if (it == patternChains_.end() || !it->second.enabled) return false;
  auto& chain = it->second;
  if (chain.activeSlot == liveSlot) return false;

  auto sit = sequenceSlots_.find(instId);
  if (sit == sequenceSlots_.end() || !sit->second[static_cast<size_t>(liveSlot)].populated) return false;

  // Mirror DSP's sample-accurate slot switch into UI state WITHOUT sending pattern messages back to DSP.
  chain.activeSlot = liveSlot;
  const auto& slot = sit->second[static_cast<size_t>(liveSlot)];
  if (instId == "v303") {
    acidSteps_ = slot.v303Steps;
  } else if (instId == "shlol") {
    for (size_t i = 0; i < 16; ++i) {
      const int v = slot.shlolNotes[i];
      shlolNotes_[i] = (v < 0) ? -1 : (v == 0 ? 0 : std::clamp(v, 1, 127));
    }
  } else {
    drumPatterns_[instId] = slot.drumPattern;
    drumAccents_[instId] = slot.drumAccents;
  }
  notifyChanged();
  return true;
}

void StudioModel::advancePatternChainFromStep(const std::string& instId, int liveStep) {
  auto it = patternChains_.find(instId);
  if (it == patternChains_.end() || !it->second.enabled) return;
  auto& chain = it->second;
  if (liveStep < 0) {
    chain.lastObservedStep = -1;
    chain.barsPlayedInSlot = 0;
    return;
  }
  const bool wrappedBar = (chain.lastObservedStep >= 12 && liveStep <= 3);
  chain.lastObservedStep = liveStep;
  if (!wrappedBar) return;

  const auto& slots = sequenceSlots(instId);
  const int curBarsTarget = std::max(1, chain.repeatCounts[static_cast<size_t>(chain.activeSlot)]);
  chain.barsPlayedInSlot++;
  if (chain.barsPlayedInSlot < curBarsTarget) return;

  chain.barsPlayedInSlot = 0;
  // Find next populated slot with repeatCounts > 0
  for (int offset = 1; offset <= 4; ++offset) {
    const int cand = (chain.activeSlot + offset) & 3;
    if (slots[static_cast<size_t>(cand)].populated && chain.repeatCounts[static_cast<size_t>(cand)] > 0) {
      if (cand != chain.activeSlot) {
        loadSequenceSlot(instId, cand);
      }
      return;
    }
  }
}

void StudioModel::applyVdsVTomFill() {
  setDrumStep("vdsv", "ht", 10, true);
  setDrumStep("vdsv", "ht", 11, true);
  setDrumStep("vdsv", "mt", 12, true);
  setDrumStep("vdsv", "mt", 13, true);
  setDrumStep("vdsv", "lt", 14, true);
  setDrumStep("vdsv", "lt", 15, true);
}

namespace {

constexpr std::array<const char*, 16> kVdsVAllIds = {
    "bd", "sd", "lt", "mt", "ht", "hh", "cy",
    "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"};

constexpr std::array<const char*, 40> kVdsVExtSuffixes = {
    "ExtOn", "ExtWave", "ExtSub", "ExtFmDepth", "ExtFmRatio", "ExtFmDecay", "ExtHarm",
    "ExtSweepTime", "ExtSweepCurve", "ExtNoiseType", "ExtNoiseDecay", "ExtNoiseHpf",
    "ExtNoiseLpf", "ExtWire", "ExtShimmer", "ExtTransMode", "ExtTransTone",
    "ExtTransDecay", "ExtClapSpread", "ExtFltMode", "ExtRes", "ExtFltEnv", "ExtFltDecay",
    "ExtLowEq", "ExtHighEq", "ExtDrive", "ExtBias", "ExtPunch", "ExtBitClk", "ExtWidth",
    "ExtChoke", "ExtAttack", "ExtDecCurve", "ExtRoll", "ExtVelTimbre", "ExtHuman",
    "ExtVel1Dest", "ExtVel1Amt", "ExtVel2Dest", "ExtVel2Amt"};

constexpr std::array<const char*, 7> kVdsVStockSuffixes = {
    "Pitch", "Bend", "Decay", "Tone", "Balance", "Click", "Level"};

constexpr std::array<int, 20> kVdsVPreferredMidiPool = {
    46, 51, 52, 55, 39, 37, 41, 47, 50, 53, 54, 56, 57, 40, 44, 58, 59, 60, 61, 62};

std::string colorToHexString(uint32_t argb) {
  char buf[16];
  std::snprintf(buf, sizeof(buf), "#%06X", static_cast<unsigned>(argb & 0xFFFFFFu));
  return std::string(buf);
}

} // namespace

StudioModel::VdsVPadUiInfo StudioModel::vdsvPadInfo(const std::string& padId) const {
  VdsVPadUiInfo info;
  info.id = padId;
  int slotIdx = -1;
  for (int i = 0; i < 16; ++i) {
    if (padId == kVdsVAllIds[static_cast<size_t>(i)]) { slotIdx = i; break; }
  }
  const bool defActive = (slotIdx >= 0 && slotIdx < 7);
  const bool defMetal = (slotIdx >= 5 && slotIdx <= 10);
  const int defMidi = (slotIdx >= 0 && slotIdx < 16)
                          ? static_cast<int>(std::llround(getNum("vdsv", padId + "MidiNote", 36 + slotIdx)))
                          : 36;
  info.active = getBool("vdsv", padId + "Active", defActive);
  info.isMetal = getBool("vdsv", padId + "IsMetal", defMetal);
  info.midiNote = std::clamp(defMidi, 0, 127);
  info.name = getStr("vdsv", padId + "Name", padId);
  info.color = parseHexColor(getStr("vdsv", padId + "Color", "#FFBE0B"), 0xFFFFBE0Bu);
  info.extOn = getBool("vdsv", padId + "ExtOn", false);
  info.choke = getStr("vdsv", padId + "ExtChoke", "off");
  return info;
}

std::vector<StudioModel::VdsVPadUiInfo> StudioModel::vdsvActivePads() const {
  std::vector<VdsVPadUiInfo> out;
  out.reserve(16);
  for (const auto& id : vdsvPadOrder_) {
    auto info = vdsvPadInfo(id);
    if (info.active) out.push_back(std::move(info));
  }
  if (out.empty()) out.push_back(vdsvPadInfo("bd"));
  return out;
}

void StudioModel::reorderVdsVPad(const std::string& srcPadId, const std::string& dstPadId) {
  if (srcPadId.empty() || dstPadId.empty() || srcPadId == dstPadId) return;
  auto itSrc = std::find(vdsvPadOrder_.begin(), vdsvPadOrder_.end(), srcPadId);
  auto itDst = std::find(vdsvPadOrder_.begin(), vdsvPadOrder_.end(), dstPadId);
  if (itSrc == vdsvPadOrder_.end() || itDst == vdsvPadOrder_.end()) return;
  std::iter_swap(itSrc, itDst);
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::resetVdsVPadOrder() {
  vdsvPadOrder_ = {
      "bd", "sd", "lt", "mt", "ht", "hh", "cy",
      "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"};
}

std::string StudioModel::addVdsVPadClone(const std::string& sourcePadId) {
  std::string dstId;
  for (int i = 7; i < 16; ++i) {
    const std::string cand = kVdsVAllIds[static_cast<size_t>(i)];
    if (!getBool("vdsv", cand + "Active", false)) {
      dstId = cand;
      break;
    }
  }
  if (dstId.empty()) return {};

  // Pick next unused MIDI note (1-to-1 unique!)
  std::array<bool, 128> usedMidi{};
  for (const auto& p : vdsvActivePads()) {
    if (p.midiNote >= 0 && p.midiNote < 128) usedMidi[static_cast<size_t>(p.midiNote)] = true;
  }
  int nextMidi = 60;
  for (int cand : kVdsVPreferredMidiPool) {
    if (!usedMidi[static_cast<size_t>(cand)]) { nextMidi = cand; break; }
  }
  if (usedMidi[static_cast<size_t>(nextMidi)]) {
    for (int m = 36; m < 120; ++m) {
      if (!usedMidi[static_cast<size_t>(m)]) { nextMidi = m; break; }
    }
  }

  auto& pmap = instParams_["vdsv"];
  json batch = json::object();
  auto setVal = [&](const std::string& k, const Dsp::ParamVal& v) {
    pmap[k] = v;
    batch[k] = paramValToJson(v);
  };

  const auto srcInfo = vdsvPadInfo(sourcePadId);
  // Copy stock params (translating core slot frequency/clock curves onto p8..p16 so cloned pads match Hz 1:1!)
  for (const char* suf : kVdsVStockSuffixes) {
    const std::string sk = sourcePadId + suf;
    const std::string dk = dstId + suf;
    double val = getNum("vdsv", sk, 0.5);
    if (std::string_view(suf) == "Pitch") {
      if (sourcePadId == "hh") {
        const double srcClk = 14000.0 * std::pow(4.4, val);
        val = std::clamp(std::log(srcClk / 7500.0) / std::log(5.6), 0.0, 1.0);
      } else if (!srcInfo.isMetal) {
        double fMin = 36.0, fMax = 560.0;
        if (sourcePadId == "bd") { fMin = 34.0; fMax = 128.0; }
        else if (sourcePadId == "sd") { fMin = 98.0; fMax = 285.0; }
        else if (sourcePadId == "lt") { fMin = 50.0; fMax = 195.0; }
        else if (sourcePadId == "mt") { fMin = 72.0; fMax = 275.0; }
        else if (sourcePadId == "ht") { fMin = 108.0; fMax = 415.0; }
        const double srcHz = fMin * std::pow(fMax / fMin, val);
        val = std::clamp(std::log(srcHz / 36.0) / std::log(560.0 / 36.0), 0.0, 1.0);
      }
    }
    setVal(dk, Dsp::ParamVal::fromNumber(val));
  }
  setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(getNum("vdsv", "pan_" + sourcePadId, 0.0)));

  // Copy all EXTENDED params
  for (const char* suf : kVdsVExtSuffixes) {
    const std::string sk = sourcePadId + suf;
    const std::string dk = dstId + suf;
    auto it = pmap.find(sk);
    if (it != pmap.end()) {
      setVal(dk, it->second);
    } else if (const auto* def = findParam("vdsv." + sk)) {
      setVal(dk, def->defaultValue);
    }
  }

  // Give cloned pad a clean numbered name
  std::string baseName = srcInfo.name;
  while (!baseName.empty() && (std::isdigit(static_cast<unsigned char>(baseName.back())) || baseName.back() == ' ')) {
    baseName.pop_back();
  }
  if (baseName.empty()) baseName = "PAD";
  int copyNum = 2;
  for (const auto& p : vdsvActivePads()) {
    if (p.name.rfind(baseName, 0) == 0) ++copyNum;
  }
  std::string newName = baseName + " " + std::to_string(copyNum);
  if (newName.size() > 9) newName = baseName.substr(0, 7) + std::to_string(copyNum);

  setVal(dstId + "Active", Dsp::ParamVal::fromBool(true));
  setVal(dstId + "IsMetal", Dsp::ParamVal::fromBool(srcInfo.isMetal));
  setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(nextMidi));
  setVal(dstId + "Name", Dsp::ParamVal::fromString(newName));
  setVal(dstId + "Color", Dsp::ParamVal::fromString(colorToHexString(srcInfo.color)));

  if (bridge_) {
    json msg = {{"type", "setParams"}, {"id", "vdsv"}, {"params", batch}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
  return dstId;
}

std::string StudioModel::addVdsVPadFromTemplate(const std::string& tmplId) {
  std::string dstId;
  for (int i = 7; i < 16; ++i) {
    const std::string cand = kVdsVAllIds[static_cast<size_t>(i)];
    if (!getBool("vdsv", cand + "Active", false)) {
      dstId = cand;
      break;
    }
  }
  if (dstId.empty()) return {};

  std::array<bool, 128> usedMidi{};
  for (const auto& p : vdsvActivePads()) {
    if (p.midiNote >= 0 && p.midiNote < 128) usedMidi[static_cast<size_t>(p.midiNote)] = true;
  }
  auto pickMidi = [&](int preferred) {
    if (preferred >= 0 && preferred < 128 && !usedMidi[static_cast<size_t>(preferred)]) return preferred;
    for (int cand : kVdsVPreferredMidiPool) {
      if (!usedMidi[static_cast<size_t>(cand)]) return cand;
    }
    for (int m = 36; m < 120; ++m) {
      if (!usedMidi[static_cast<size_t>(m)]) return m;
    }
    return 60;
  };

  auto& pmap = instParams_["vdsv"];
  json batch = json::object();
  auto setVal = [&](const std::string& k, const Dsp::ParamVal& v) {
    pmap[k] = v;
    batch[k] = paramValToJson(v);
  };
  auto setNum = [&](const std::string& suf, double v) { setVal(dstId + suf, Dsp::ParamVal::fromNumber(v)); };
  auto setStr = [&](const std::string& suf, const std::string& v) { setVal(dstId + suf, Dsp::ParamVal::fromString(v)); };
  auto setB = [&](const std::string& suf, bool v) { setVal(dstId + suf, Dsp::ParamVal::fromBool(v)); };

  // Reset all EXTENDED params on dstId to clean neutral baseline first
  for (const char* suf : kVdsVExtSuffixes) {
    if (const auto* def = findParam("vdsv." + dstId + suf)) {
      setVal(dstId + suf, def->defaultValue);
    }
  }
  setNum("ExtSub", 0.0); setNum("ExtFmDepth", 0.0); setNum("ExtWire", 0.0);
  setNum("ExtLowEq", 0.0); setNum("ExtHighEq", 0.0); setNum("ExtDrive", 0.0);
  setNum("ExtBias", 0.0); setNum("ExtPunch", 0.0); setNum("ExtBitClk", 0.0);
  setNum("ExtWidth", 0.0); setNum("ExtAttack", 0.0); setStr("ExtFltMode", "lpf");
  setStr("ExtChoke", "off"); setStr("ExtDecCurve", "exp"); setStr("ExtRoll", "off");

  // Studio-tuned HEX-V EXTENDED Pad Presets (v35 C6: Allpass-Dispersed Bronze Wash, Ride Bell & Conical China)
  if (tmplId == "ride") {
    setB("IsMetal", true); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(51)));
    setStr("Name", "RIDE"); setStr("Color", "#EAB308");
    setNum("Pitch", 0.58); setNum("Bend", -0.01); setNum("Decay", 0.68); setNum("Tone", 0.88);
    setNum("Balance", 0.24); setNum("Click", 0.62); setNum("Level", 0.86); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(0.34));
    setB("ExtOn", true); setNum("ExtWave", 0.67); setNum("ExtHarm", 0.36); setNum("ExtShimmer", 0.22);
    setNum("ExtFmDepth", 0.44); setNum("ExtFmRatio", 0.36); setNum("ExtFmDecay", 0.16);
    setStr("ExtNoiseType", "white"); setNum("ExtNoiseDecay", 0.54); setNum("ExtNoiseHpf", 0.74); setNum("ExtNoiseLpf", 0.94);
    setStr("ExtTransMode", "bell"); setNum("ExtTransTone", 0.72); setNum("ExtTransDecay", 0.32);
    setNum("ExtRes", 0.06); setNum("ExtFltEnv", 0.18); setNum("ExtFltDecay", 0.30);
    setNum("ExtHighEq", 0.16); setNum("ExtWidth", 0.40); setNum("ExtVelTimbre", 0.48); setNum("ExtHuman", 0.20);
  } else if (tmplId == "crash") {
    setB("IsMetal", true); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(57)));
    setStr("Name", "CRASH"); setStr("Color", "#A855F7");
    setNum("Pitch", 0.48); setNum("Bend", -0.02); setNum("Decay", 0.84); setNum("Tone", 0.90);
    setNum("Balance", 0.34); setNum("Click", 0.52); setNum("Level", 0.86); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(-0.34));
    setB("ExtOn", true); setNum("ExtWave", 0.67); setNum("ExtHarm", 0.56); setNum("ExtShimmer", 0.54);
    setNum("ExtFmDepth", 0.06); setNum("ExtFmRatio", 0.30); setNum("ExtFmDecay", 0.18);
    setStr("ExtNoiseType", "white"); setNum("ExtNoiseDecay", 0.78); setNum("ExtNoiseHpf", 0.68); setNum("ExtNoiseLpf", 0.97);
    setStr("ExtTransMode", "stick"); setNum("ExtTransTone", 0.74); setNum("ExtTransDecay", 0.22);
    setNum("ExtRes", 0.06); setNum("ExtFltEnv", 0.26); setNum("ExtFltDecay", 0.48);
    setNum("ExtHighEq", 0.22); setNum("ExtDrive", 0.04); setNum("ExtWidth", 0.72); setNum("ExtVelTimbre", 0.50); setNum("ExtHuman", 0.24);
  } else if (tmplId == "china") {
    setB("IsMetal", true); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(52)));
    setStr("Name", "CHINA"); setStr("Color", "#F43F5E");
    setNum("Pitch", 0.42); setNum("Bend", -0.04); setNum("Decay", 0.42); setNum("Tone", 0.86);
    setNum("Balance", 0.38); setNum("Click", 0.58); setNum("Level", 0.86); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(-0.44));
    setB("ExtOn", true); setNum("ExtWave", 1.00); setNum("ExtHarm", 0.54); setNum("ExtShimmer", 0.28);
    setNum("ExtFmDepth", 0.08); setNum("ExtFmRatio", 0.24); setNum("ExtFmDecay", 0.14);
    setStr("ExtNoiseType", "banded"); setNum("ExtNoiseDecay", 0.40); setNum("ExtNoiseHpf", 0.52); setNum("ExtNoiseLpf", 0.88);
    setStr("ExtTransMode", "stick"); setNum("ExtTransTone", 0.66); setNum("ExtTransDecay", 0.18);
    setNum("ExtRes", 0.14); setNum("ExtFltEnv", 0.30); setNum("ExtFltDecay", 0.24);
    setNum("ExtLowEq", -0.08); setNum("ExtHighEq", 0.12); setNum("ExtDrive", 0.12); setNum("ExtBias", 0.06);
    setNum("ExtPunch", 0.28); setStr("ExtDecCurve", "punch"); setNum("ExtWidth", 0.64); setNum("ExtHuman", 0.20);
  } else if (tmplId == "splash") {
    setB("IsMetal", true); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(55)));
    setStr("Name", "SPLASH"); setStr("Color", "#38BDF8");
    setNum("Pitch", 0.84); setNum("Bend", -0.01); setNum("Decay", 0.24); setNum("Tone", 0.94);
    setNum("Balance", 0.36); setNum("Click", 0.54); setNum("Level", 0.84); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(0.24));
    setB("ExtOn", true); setNum("ExtWave", 0.67); setNum("ExtHarm", 0.48); setNum("ExtShimmer", 0.32);
    setNum("ExtFmDepth", 0.12); setNum("ExtFmRatio", 0.38); setNum("ExtFmDecay", 0.10);
    setStr("ExtNoiseType", "white"); setNum("ExtNoiseDecay", 0.24); setNum("ExtNoiseHpf", 0.78); setNum("ExtNoiseLpf", 0.98);
    setStr("ExtTransMode", "stick"); setNum("ExtTransTone", 0.82); setNum("ExtTransDecay", 0.14);
    setNum("ExtRes", 0.05); setNum("ExtFltEnv", 0.24); setNum("ExtFltDecay", 0.16);
    setNum("ExtHighEq", 0.28); setNum("ExtPunch", 0.16); setNum("ExtWidth", 0.54); setNum("ExtHuman", 0.20);
  } else if (tmplId == "oh") {
    setB("IsMetal", true); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(46)));
    setStr("Name", "OPEN HH"); setStr("Color", "#CBD5E1");
    setNum("Pitch", 0.62); setNum("Bend", 0.01); setNum("Decay", 0.58); setNum("Tone", 0.90);
    setNum("Balance", 0.38); setNum("Click", 0.48); setNum("Level", 0.82); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(-0.26));
    setB("ExtOn", true); setNum("ExtWave", 0.46); setNum("ExtHarm", 0.38); setNum("ExtShimmer", 0.24);
    setStr("ExtNoiseType", "white"); setNum("ExtNoiseDecay", 0.56); setNum("ExtNoiseHpf", 0.80); setNum("ExtNoiseLpf", 0.96);
    setStr("ExtTransMode", "stick"); setNum("ExtTransTone", 0.76); setNum("ExtTransDecay", 0.15);
    setNum("ExtRes", 0.08); setNum("ExtHighEq", 0.18); setNum("ExtWidth", 0.34);
    setStr("ExtChoke", "g1"); setNum("ExtHuman", 0.20);
    // Also place stock Closed HH into Choke Group G1 so Closed Hat chokes Open Hat immediately!
    setVal("hhExtChoke", Dsp::ParamVal::fromString("g1"));
  } else if (tmplId == "clap") {
    setB("IsMetal", false); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(39)));
    setStr("Name", "CLAP"); setStr("Color", "#22C55E");
    setNum("Pitch", 0.52); setNum("Bend", 0.0); setNum("Decay", 0.28); setNum("Tone", 0.86);
    setNum("Balance", 1.00); setNum("Click", 0.84); setNum("Level", 0.86); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(0.10));
    setB("ExtOn", true); setStr("ExtNoiseType", "banded"); setNum("ExtNoiseDecay", 0.26);
    setNum("ExtNoiseHpf", 0.42); setNum("ExtNoiseLpf", 0.82); setStr("ExtTransMode", "clap");
    setNum("ExtTransTone", 0.54); setNum("ExtTransDecay", 0.52); setNum("ExtClapSpread", 0.44);
    setNum("ExtRes", 0.16); setNum("ExtPunch", 0.32); setNum("ExtDrive", 0.14); setNum("ExtWidth", 0.56); setNum("ExtHuman", 0.22);
  } else if (tmplId == "rim") {
    setB("IsMetal", false); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(37)));
    setStr("Name", "RIM"); setStr("Color", "#F97316");
    setNum("Pitch", 0.91); setNum("Bend", 0.10); setNum("Decay", 0.12); setNum("Tone", 0.86);
    setNum("Balance", 0.22); setNum("Click", 0.88); setNum("Level", 0.84); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(-0.14));
    setB("ExtOn", true); setNum("ExtWave", 0.22); setNum("ExtFmDepth", 0.42); setNum("ExtFmRatio", 0.34); setNum("ExtFmDecay", 0.10);
    setStr("ExtTransMode", "rim"); setNum("ExtTransTone", 0.66); setNum("ExtTransDecay", 0.16);
    setNum("ExtNoiseDecay", 0.12); setNum("ExtNoiseHpf", 0.52); setNum("ExtPunch", 0.46); setNum("ExtHuman", 0.16);
  } else if (tmplId == "snare") {
    setB("IsMetal", false); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(40)));
    setStr("Name", "SNARE 2"); setStr("Color", "#FFBE0B");
    setNum("Pitch", 0.60); setNum("Bend", 0.24); setNum("Decay", 0.38); setNum("Tone", 0.78);
    setNum("Balance", 0.54); setNum("Click", 0.64); setNum("Level", 0.88); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(0.0));
    setB("ExtOn", true); setNum("ExtWave", 0.28); setNum("ExtHarm", 0.32); setNum("ExtWire", 0.56);
    setStr("ExtNoiseType", "white"); setNum("ExtNoiseDecay", 0.40); setNum("ExtNoiseHpf", 0.34); setNum("ExtNoiseLpf", 0.92);
    setStr("ExtTransMode", "stick"); setNum("ExtTransTone", 0.64); setNum("ExtTransDecay", 0.20);
    setNum("ExtPunch", 0.34); setNum("ExtDrive", 0.18); setNum("ExtWidth", 0.24); setNum("ExtHuman", 0.20);
  } else if (tmplId == "kick") {
    setB("IsMetal", false); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(35)));
    setStr("Name", "SUB KICK"); setStr("Color", "#EF476F");
    setNum("Pitch", 0.07); setNum("Bend", 0.74); setNum("Decay", 0.56); setNum("Tone", 0.52);
    setNum("Balance", 0.06); setNum("Click", 0.70); setNum("Level", 0.94); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(0.0));
    setB("ExtOn", true); setNum("ExtWave", 0.08); setNum("ExtSub", 0.52); setNum("ExtSweepTime", 0.20);
    setStr("ExtSweepCurve", "snap"); setStr("ExtTransMode", "beater"); setNum("ExtTransTone", 0.44);
    setNum("ExtLowEq", 0.28); setNum("ExtDrive", 0.24); setNum("ExtBias", 0.16); setNum("ExtPunch", 0.38);
  } else { // "tom" or fallback
    setB("IsMetal", false); setVal(dstId + "MidiNote", Dsp::ParamVal::fromNumber(pickMidi(41)));
    setStr("Name", "FLOOR"); setStr("Color", "#3A86FF");
    setNum("Pitch", 0.23); setNum("Bend", 0.58); setNum("Decay", 0.62); setNum("Tone", 0.62);
    setNum("Balance", 0.14); setNum("Click", 0.58); setNum("Level", 0.86); setVal("pan_" + dstId, Dsp::ParamVal::fromNumber(-0.46));
    setB("ExtOn", true); setNum("ExtWave", 0.24); setNum("ExtHarm", 0.28); setNum("ExtSub", 0.24);
    setStr("ExtTransMode", "stick"); setNum("ExtTransTone", 0.52); setNum("ExtLowEq", 0.16); setNum("ExtPunch", 0.24); setNum("ExtHuman", 0.18);
  }

  setB("Active", true);

  if (bridge_) {
    json msg = {{"type", "setParams"}, {"id", "vdsv"}, {"params", batch}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
  return dstId;
}

bool StudioModel::removeVdsVPad(const std::string& padId) {
  int slotIdx = -1;
  for (int i = 0; i < 16; ++i) {
    if (padId == kVdsVAllIds[static_cast<size_t>(i)]) { slotIdx = i; break; }
  }
  if (slotIdx < 7) return false; // Core 7 Lemons HEX-V pads stay present
  clearDrumVoicePattern("vdsv", padId, false);
  setInstrumentParam("vdsv", padId + "ExtOn", Dsp::ParamVal::fromBool(false));
  setInstrumentParam("vdsv", padId + "Active", Dsp::ParamVal::fromBool(false));
  syncStateToHostNow();
  return true;
}

void StudioModel::setVdsVPadMidiNote(const std::string& padId, int midiNote) {
  const int target = std::clamp(midiNote, 0, 127);
  const int prevNote = vdsvPadInfo(padId).midiNote;
  auto& pmap = instParams_["vdsv"];
  json batch = json::object();

  // Keep 1-to-1 uniqueness: if another active pad already owns `target`, swap notes cleanly!
  for (const auto& other : vdsvActivePads()) {
    if (other.id != padId && other.midiNote == target) {
      pmap[other.id + "MidiNote"] = Dsp::ParamVal::fromNumber(prevNote);
      batch[other.id + "MidiNote"] = prevNote;
    }
  }
  pmap[padId + "MidiNote"] = Dsp::ParamVal::fromNumber(target);
  batch[padId + "MidiNote"] = target;

  if (bridge_) {
    json msg = {{"type", "setParams"}, {"id", "vdsv"}, {"params", batch}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::setVdsVPadMeta(const std::string& padId, const std::string* name,
                                 const uint32_t* color, const bool* isMetal) {
  auto& pmap = instParams_["vdsv"];
  json batch = json::object();
  if (name && !name->empty()) {
    std::string clean = *name;
    if (clean.size() > 10) clean.resize(10);
    pmap[padId + "Name"] = Dsp::ParamVal::fromString(clean);
    batch[padId + "Name"] = clean;
  }
  if (color) {
    const std::string hex = colorToHexString(*color);
    pmap[padId + "Color"] = Dsp::ParamVal::fromString(hex);
    batch[padId + "Color"] = hex;
  }
  if (isMetal) {
    pmap[padId + "IsMetal"] = Dsp::ParamVal::fromBool(*isMetal);
    batch[padId + "IsMetal"] = *isMetal;
  }
  if (!batch.empty()) {
    if (bridge_) {
      json msg = {{"type", "setParams"}, {"id", "vdsv"}, {"params", batch}};
      bridge_->sendDspMessage(msg.dump());
    }
    syncStateToHostNow();
    notifyChanged();
  }
}

void StudioModel::resetVdsVPadExtended(const std::string& padId) {
  auto& pmap = instParams_["vdsv"];
  json batch = json::object();
  for (const char* suf : kVdsVExtSuffixes) {
    const std::string key = padId + suf;
    if (std::string_view(suf) == "ExtOn") continue; // preserve ON/OFF state when resetting extended knobs
    if (const auto* def = findParam("vdsv." + key)) {
      pmap[key] = def->defaultValue;
      batch[key] = paramValToJson(def->defaultValue);
    }
  }
  if (bridge_) {
    json msg = {{"type", "setParams"}, {"id", "vdsv"}, {"params", batch}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::setShLolStepNote(int step, int midi) {
  if (step < 0 || step >= 16) return;
  shlolNotes_[static_cast<size_t>(step)] = (midi < 0) ? -1 : (midi == 0 ? 0 : std::clamp(midi, 1, 127));
  if (bridge_) {
    json msg = {{"type", "shlolSeqNotes"}, {"notes", shlolNotes_}};
    bridge_->sendDspMessage(msg.dump());
  }
  autoSaveActiveSequenceSlot("shlol");
  notifyChanged();
}

void StudioModel::sendAcidSteps() {
  if (bridge_) bridge_->sendDspMessage(json{{"type","v303Steps"},{"notes",acidSteps_}}.dump());
}

void StudioModel::setAcidSteps(const Dsp::AcidPattern& steps) {
  acidSteps_ = steps;
  sendAcidSteps();
  autoSaveActiveSequenceSlot("v303");
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::setShLolNotes(const std::array<int, 16>& notes) {
  for (size_t i = 0; i < 16; ++i) {
    const int v = notes[i];
    shlolNotes_[i] = (v < 0) ? -1 : (v == 0 ? 0 : std::clamp(v, 1, 127));
  }
  if (bridge_) {
    json msg = {{"type", "shlolSeqNotes"}, {"notes", shlolNotes_}};
    bridge_->sendDspMessage(msg.dump());
  }
  autoSaveActiveSequenceSlot("shlol");
  notifyChanged();
}

void StudioModel::clearShLolSequence() {
  std::array<int, 16> rests{};
  rests.fill(0);
  setShLolNotes(rests);
}

void StudioModel::setMvs20Cables(const std::vector<Dsp::Mvs20PatchCable>& cables) {
  mvs20Cables_ = cables;
  if (mvs20Cables_.size() > 12) mvs20Cables_.resize(12);
  if (bridge_) {
    json arr = json::array();
    for (const auto& c : mvs20Cables_) arr.push_back({{"from", c.from}, {"to", c.to}});
    json msg = {{"type", "mvs20Cables"}, {"cables", arr}};
    bridge_->sendDspMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::setMacroValue(int macroId, double norm) {
  if (macroId < 1 || macroId > MAX_MACROS) return;
  auto& slot = macros_[static_cast<size_t>(macroId - 1)];
  slot.value = std::clamp(norm, 0.0, 1.0);
  if (bridge_) {
    json msg = {{"type", "setMacro"}, {"index", macroId}, {"value", slot.value}};
    bridge_->sendModulationMessage(msg.dump());
    emitVstParamEditIfMapped("studio.macro" + std::to_string(macroId), Dsp::ParamVal::fromNumber(slot.value));
  }
  notifyChanged();
}

void StudioModel::setMacroEnabled(int macroId, bool enabled) {
  if (macroId < 1 || macroId > MAX_MACROS) return;
  auto& slot = macros_[static_cast<size_t>(macroId - 1)];
  slot.enabled = enabled;
  if (bridge_) {
    json msg = {{"type", "setMacro"}, {"index", macroId}, {"value", slot.value}, {"enabled", enabled}};
    bridge_->sendModulationMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::setMacroColor(int macroId, uint32_t argb) {
  if (macroId < 1 || macroId > MAX_MACROS) return;
  auto& slot = macros_[macroId - 1];
  slot.color = argb | 0xFF000000u;
  if (bridge_) bridge_->sendModulationMessage(json{{"type", "setMacro"}, {"index", macroId},
                                            {"value", slot.value}, {"color", slot.color}}.dump());
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::randomizeMacroColor(int macroId) {
  if (macroId < 1 || macroId > MAX_MACROS) return;
  static thread_local std::mt19937 rng{std::random_device{}()};
  std::uniform_real_distribution<double> hueDist(0.0, 360.0);
  std::uniform_real_distribution<double> satDist(0.75, 0.96);
  std::uniform_real_distribution<double> litDist(0.52, 0.66);
  const double h = hueDist(rng);
  const double s = satDist(rng);
  const double l = litDist(rng);
  const double c = (1.0 - std::abs(2.0 * l - 1.0)) * s;
  const double x = c * (1.0 - std::abs(std::fmod(h / 60.0, 2.0) - 1.0));
  const double m = l - c * 0.5;
  double r = 0.0, g = 0.0, b = 0.0;
  if (h < 60.0) { r = c; g = x; }
  else if (h < 120.0) { r = x; g = c; }
  else if (h < 180.0) { g = c; b = x; }
  else if (h < 240.0) { g = x; b = c; }
  else if (h < 300.0) { r = x; b = c; }
  else { r = c; b = x; }
  const uint32_t R = static_cast<uint32_t>(std::clamp<int>(static_cast<int>(std::lround((r + m) * 255.0)), 0, 255));
  const uint32_t G = static_cast<uint32_t>(std::clamp<int>(static_cast<int>(std::lround((g + m) * 255.0)), 0, 255));
  const uint32_t B = static_cast<uint32_t>(std::clamp<int>(static_cast<int>(std::lround((b + m) * 255.0)), 0, 255));
  setMacroColor(macroId, 0xFF000000u | (R << 16) | (G << 8) | B);
}

void StudioModel::renameMacro(int macroId, const std::string& name) {
  if (macroId < 1 || macroId > MAX_MACROS) return;
  auto& slot = macros_[static_cast<size_t>(macroId - 1)];
  std::string trimmed = name;
  while (!trimmed.empty() && trimmed.front() == ' ') trimmed.erase(trimmed.begin());
  while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
  slot.name = trimmed.empty() ? ("MACRO " + std::to_string(macroId)) : trimmed;
  if (bridge_) {
    json msg = {{"type", "setMacro"},
                {"index", macroId},
                {"owner", slot.owner},
                {"color", slot.color},
                {"value", slot.value},
                {"name", slot.name},
                {"visible", slot.visible},
                {"enabled", slot.enabled}};
    bridge_->sendModulationMessage(msg.dump());
  }
  notifyChanged();
}

void StudioModel::renameModSource(const std::string& sourceId, const std::string& name) {
  std::string trimmed = name;
  while (!trimmed.empty() && trimmed.front() == ' ') trimmed.erase(trimmed.begin());
  while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
  if (sourceId.size() >= 6 && sourceId.rfind("macro", 0) == 0) {
    renameMacro(std::atoi(sourceId.c_str() + 5), trimmed);
    return;
  }
  if (sourceId.rfind("lfo", 0) == 0 && sourceId.size() >= 4) {
    const int id = std::atoi(sourceId.c_str() + 3);
    if (id >= 1 && id <= MAX_MOD_LFOS) {
      auto copy = modLfos_[static_cast<size_t>(id - 1)];
      copy.name = trimmed.empty() ? ("LFO " + std::to_string(id)) : trimmed;
      updateModLfo(copy);
    }
    return;
  }
  if (sourceId.rfind("env", 0) == 0 && sourceId.size() >= 4) {
    const int id = std::atoi(sourceId.c_str() + 3);
    if (id >= 1 && id <= MAX_MOD_ENVS) {
      auto copy = modEnvs_[static_cast<size_t>(id - 1)];
      copy.name = trimmed.empty() ? ("ENV " + std::to_string(id)) : trimmed;
      updateModEnv(copy);
    }
  }
}

bool StudioModel::isMacroRelevantToInstrument(int macroId, const std::string& instId) const {
  if (macroId < 1 || macroId > MAX_MACROS) return false;
  const auto& slot = macros_[static_cast<size_t>(macroId - 1)];
  return slot.visible && slot.owner == instId;
}

bool StudioModel::isLfoRelevantToInstrument(int lfoId, const std::string& instId) const {
  if (lfoId < 1 || lfoId > MAX_MOD_LFOS) return false;
  const auto& l = modLfos_[static_cast<size_t>(lfoId - 1)];
  if (!l.visible) return false;
  const uint32_t bit = (1u << (lfoId - 1));
  if (auto it = userAddedLfosByInst_.find(instId); it != userAddedLfosByInst_.end()) {
    if ((it->second & bit) != 0u) return true;
  }
  const std::string src = "lfo" + std::to_string(lfoId);
  const std::string pInst = instId + ".";
  const std::string pChFx = "fx." + instId + ".";
  const std::string pMix = "mixer." + instId + ".";
  bool hasAnyRoute = false;
  for (const auto& r : modRoutes_) {
    if (r.source != src) continue;
    hasAnyRoute = true;
    if (r.target.rfind(pInst, 0) == 0 || r.target.rfind(pChFx, 0) == 0 ||
        r.target.rfind(pMix, 0) == 0 || r.target.rfind("fx.global.", 0) == 0 ||
        r.target.rfind("mod.", 0) == 0) {
      return true;
    }
  }
  // If unclaimed by any other instrument (e.g. default LFO 1/2 before any routing), show as available
  if (!hasAnyRoute) {
    for (const auto& kv : userAddedLfosByInst_) {
      if (kv.first != instId && (kv.second & bit) != 0u) return false;
    }
    return true;
  }
  return false;
}

bool StudioModel::isEnvRelevantToInstrument(int envId, const std::string& instId) const {
  if (envId < 1 || envId > MAX_MOD_ENVS) return false;
  const auto& e = modEnvs_[static_cast<size_t>(envId - 1)];
  if (!e.visible) return false;
  const uint32_t bit = (1u << (envId - 1));
  if (auto it = userAddedEnvsByInst_.find(instId); it != userAddedEnvsByInst_.end()) {
    if ((it->second & bit) != 0u) return true;
  }
  const std::string src = "env" + std::to_string(envId);
  const std::string pInst = instId + ".";
  const std::string pChFx = "fx." + instId + ".";
  const std::string pMix = "mixer." + instId + ".";
  bool hasAnyRoute = false;
  for (const auto& r : modRoutes_) {
    if (r.source != src) continue;
    hasAnyRoute = true;
    if (r.target.rfind(pInst, 0) == 0 || r.target.rfind(pChFx, 0) == 0 ||
        r.target.rfind(pMix, 0) == 0 || r.target.rfind("fx.global.", 0) == 0 ||
        r.target.rfind("mod.", 0) == 0) {
      return true;
    }
  }
  if (!hasAnyRoute) {
    for (const auto& kv : userAddedEnvsByInst_) {
      if (kv.first != instId && (kv.second & bit) != 0u) return false;
    }
    return true;
  }
  return false;
}

MacroSlots::Plan StudioModel::macroPlan(const std::string& replacing) const {
  MacroSlots::Plan plan;
  for (const auto& slot : macros_)
    plan.busy[slot.id] = !slot.owner.empty() && slot.owner != replacing;
  return plan;
}

int StudioModel::occupiedMacros() const {
  return static_cast<int>(std::count_if(macros_.begin(), macros_.end(),
                                        [](const auto& m) { return !m.owner.empty(); }));
}

int StudioModel::addNextVisibleMacroForInstrument(const std::string& instId) {
  if (!findInstrument(instId)) return -1;
  const int macroId = macroPlan().claim();
  macroCapacityError_ = !macroId;
  if (!macroId) { notifyChanged(); return -1; }
  int local = 1;
  for (;;) {
    const auto name = "MACRO " + std::to_string(local);
    if (std::none_of(macros_.begin(), macros_.end(), [&](const auto& m) {
          return m.owner == instId && m.name == name;
        })) break;
    ++local;
  }
  auto& slot = macros_[macroId - 1];
  slot = MacroSlotUi{macroId, "MACRO " + std::to_string(local), 0.0, true, true,
                     defaultMacroColor(macroId), instId};
  if (bridge_) {
    json msg = {{"type", "setMacro"},
                {"index", macroId},
                {"owner", slot.owner},
                {"color", slot.color},
                {"value", slot.value},
                {"name", slot.name},
                {"visible", true},
                {"enabled", true}};
    bridge_->sendModulationMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
  return macroId;
}

int StudioModel::addNextVisibleMacro() {
  return addNextVisibleMacroForInstrument(activeId_);
}

void StudioModel::removeMacroSlot(int macroId, bool globalDelete) {
  if (macroId < 1 || macroId > MAX_MACROS) return;
  const std::string src = "macro" + std::to_string(macroId);
  auto& slot = macros_[macroId - 1];
  if (!globalDelete && slot.owner != activeId_) return;
  std::erase_if(modRoutes_, [&](const auto& r) { return r.source == src; });
  slot = MacroSlotUi{macroId, "MACRO " + std::to_string(macroId), 0.0, false, true,
                     defaultMacroColor(macroId)};
  macroCapacityError_ = false;
  pushModRoutesToDsp();
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::addModRoute(const std::string& source, const std::string& targetCanonicalId) {
  const auto* p = findParam(targetCanonicalId);
  if (!p || (p->kind != "float" && p->kind != "int")) return;
  const std::string ownerInst = (!p->instrumentId.empty()) ? p->instrumentId : activeId_;
  if (source.starts_with("macro")) {
    const int n = MacroSlots::id(source);
    if (!n) return;
    auto& slot = macros_[n - 1];
    if (slot.owner.empty()) return; // Do not resurrect a deleted source.
    slot.visible = true;
  } else if (source.size() >= 4 && source.rfind("lfo", 0) == 0) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_LFOS) {
      modLfos_[static_cast<size_t>(idx)].visible = true;
      userAddedLfosByInst_[ownerInst] |= (1u << idx);
    }
  } else if (source.size() >= 4 && source.rfind("env", 0) == 0) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_ENVS) {
      modEnvs_[static_cast<size_t>(idx)].visible = true;
      userAddedEnvsByInst_[ownerInst] |= (1u << idx);
    }
  }
  ModRouteUi r;
  do {
    r.id = "rt_" + std::to_string(nextRouteSeq_++);
  } while (std::any_of(modRoutes_.begin(), modRoutes_.end(),
                       [&](const auto& existing) { return existing.id == r.id; }));
  r.source = source;
  r.target = targetCanonicalId;
  const bool isVoiceAmp = (targetCanonicalId.size() > 9 &&
                           targetCanonicalId.compare(targetCanonicalId.size() - 9, 9, ".voiceAmp") == 0);
  r.min = isVoiceAmp ? 0.25 : 0.0;
  r.max = 1.0;
  r.depth = isVoiceAmp ? 1.0 : 0.45;
  r.bipolar = false;
  modRoutes_.push_back(std::move(r));
  pushModRoutesToDsp();
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::updateModRoute(const std::string& routeId, double minV, double maxV, double depth, bool bipolar) {
  for (auto& r : modRoutes_) {
    if (r.id == routeId) {
      r.min = std::clamp(minV, 0.0, 1.0);
      r.max = std::clamp(maxV, 0.0, 1.0);
      if (r.min > r.max) std::swap(r.min, r.max);
      r.depth = std::clamp(depth, -1.0, 1.0);
      r.bipolar = bipolar;
      pushModRoutesToDsp();
      notifyChanged();
      return;
    }
  }
}

void StudioModel::setModRouteTarget(const std::string& routeId, const std::string& newTarget) {
  for (auto& r : modRoutes_) {
    if (r.id == routeId) {
      r.target = newTarget;
      pushModRoutesToDsp();
      notifyChanged();
      return;
    }
  }
}

void StudioModel::transferModRoutes(const std::string& fromMacro, const std::string& to, bool move) {
  const int from = MacroSlots::id(fromMacro);
  if (!from || fromMacro == to) return;
  std::vector<ModRouteUi> copies;
  for (const auto& r : modRoutes_)
    if (r.source == fromMacro) copies.push_back(r);
  if (copies.empty()) return;
  const bool toWheel = (to == "modWheel");
  if (!toWheel) {
    const int dst = MacroSlots::id(to);
    if (!dst || macros_[static_cast<size_t>(dst - 1)].owner.empty()) return;
    macros_[static_cast<size_t>(dst - 1)].visible = true;
  }
  // The wheel rests at zero, so it takes over from where the macro stands: at rest the sound
  // does not change. A macro that stays keeps its share; a moved one hands over its full travel.
  const double value = macros_[static_cast<size_t>(from - 1)].value;
  const bool fullTravel = move || value > 0.95;
  for (auto& c : copies) {
    if (toWheel) {
      c.depth *= c.bipolar ? (fullTravel ? 0.5 : 1.0 - value) : (fullTravel ? 1.0 : 1.0 - value);
      c.bipolar = false;
    }
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) { return r.source == to && r.target == c.target; }),
                     modRoutes_.end());
    c.source = to;
    do {
      c.id = "rt_" + std::to_string(nextRouteSeq_++);
    } while (std::any_of(modRoutes_.begin(), modRoutes_.end(), [&](const auto& r) { return r.id == c.id; }));
    modRoutes_.push_back(c);
  }
  if (move)
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) { return r.source == fromMacro; }),
                     modRoutes_.end());
  pushModRoutesToDsp();
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::removeModRoute(const std::string& routeId) {
  modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                  [&](const ModRouteUi& r) { return r.id == routeId; }),
                   modRoutes_.end());
  pushModRoutesToDsp();
  notifyChanged();
}

double StudioModel::liveModSourceValue(const std::string& source) const {
  if (source == "modWheel") return modWheelVal_;
  if (source == "velocity") return velocityVal_;
  if (source.size() >= 6 && source.rfind("macro", 0) == 0) {
    int idx = std::atoi(source.c_str() + 5) - 1;
    if (idx >= 0 && idx < MAX_MACROS) return macros_[static_cast<size_t>(idx)].value;
  }
  auto tel = bridge_ ? bridge_->getTelemetry() : nullptr;
  if (source.rfind("lfo", 0) == 0 && source.size() >= 4) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_LFOS) {
      return tel ? static_cast<double>(tel->modLfoOut[static_cast<size_t>(idx)].load(std::memory_order_relaxed)) : 0.5;
    }
  }
  if (source.rfind("env", 0) == 0 && source.size() >= 4) {
    int idx = std::atoi(source.c_str() + 3) - 1;
    if (idx >= 0 && idx < MAX_MOD_ENVS) {
      return tel ? static_cast<double>(tel->modEnvOut[static_cast<size_t>(idx)].load(std::memory_order_relaxed)) : 0.0;
    }
  }
  return 0.0;
}

void StudioModel::reorderModCard(const std::string& srcId, const std::string& dstId) {
  if (srcId.empty() || dstId.empty() || srcId == dstId) return;
  auto itSrc = std::find(modCardOrder_.begin(), modCardOrder_.end(), srcId);
  auto itDst = std::find(modCardOrder_.begin(), modCardOrder_.end(), dstId);
  if (itSrc == modCardOrder_.end() || itDst == modCardOrder_.end()) return;
  std::iter_swap(itSrc, itDst);
  syncStateToHostNow();
  notifyChanged();
}

int StudioModel::addNextVisibleLfoForInstrument(const std::string& instId) {
  for (int i = 0; i < MAX_MOD_LFOS; ++i) {
    auto& l = modLfos_[static_cast<size_t>(i)];
    if (!l.visible) {
      l.visible = true;
      l.enabled = true;
      userAddedLfosByInst_[instId] |= (1u << i);
      pushModRoutesToDsp();
      syncStateToHostNow();
      notifyChanged();
      return l.id;
    }
  }
  return 0;
}

int StudioModel::addNextVisibleLfo() {
  return addNextVisibleLfoForInstrument(activeId_);
}

void StudioModel::removeModLfo(int lfoId, bool globalDelete) {
  if (lfoId < 1 || lfoId > MAX_MOD_LFOS) return;
  const std::string src = "lfo" + std::to_string(lfoId);
  const std::string tgtPfx = "mod.lfo" + std::to_string(lfoId) + ".";
  const uint32_t bit = (1u << (lfoId - 1));
  if (globalDelete) {
    for (auto& kv : userAddedLfosByInst_) kv.second &= ~bit;
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) {
                                      return r.source == src || r.target.rfind(tgtPfx, 0) == 0;
                                    }),
                     modRoutes_.end());
  } else {
    const std::string pInst = activeId_ + ".";
    const std::string pChFx = "fx." + activeId_ + ".";
    const std::string pMix = "mixer." + activeId_ + ".";
    userAddedLfosByInst_[activeId_] &= ~bit;
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) {
                                      if (r.source != src) return false;
                                      return r.target.rfind(pInst, 0) == 0 || r.target.rfind(pChFx, 0) == 0 ||
                                             r.target.rfind(pMix, 0) == 0 || r.target.rfind("fx.global.", 0) == 0;
                                    }),
                     modRoutes_.end());
  }
  bool stillUsedElsewhere = std::any_of(modRoutes_.begin(), modRoutes_.end(),
                                        [&](const ModRouteUi& r) { return r.source == src; });
  if (!stillUsedElsewhere) {
    for (const auto& kv : userAddedLfosByInst_) {
      if ((kv.second & bit) != 0u) { stillUsedElsewhere = true; break; }
    }
  }
  if (!stillUsedElsewhere) {
    auto& l = modLfos_[static_cast<size_t>(lfoId - 1)];
    l.visible = false;
    l.enabled = false;
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) { return r.target.rfind(tgtPfx, 0) == 0; }),
                     modRoutes_.end());
  }
  pushModRoutesToDsp();
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::updateModLfo(const ModLfoUi& updated) {
  if (updated.id < 1 || updated.id > MAX_MOD_LFOS) return;
  modLfos_[static_cast<size_t>(updated.id - 1)] = updated;
  if (bridge_) {
    json msg = {
        {"type", "setModLfo"}, {"id", updated.id}, {"name", updated.name},
        {"visible", updated.visible}, {"enabled", updated.enabled},
        {"rate", updated.rate}, {"audioRate", updated.audioRate},
        {"sync", updated.sync}, {"shape", updated.shape},
        {"depth", updated.depth}, {"phaseOffset", updated.phaseOffset},
        {"retrigger", updated.retrigger}, {"bipolar", updated.bipolar},
    };
    bridge_->sendModulationMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

int StudioModel::addNextVisibleEnvForInstrument(const std::string& instId) {
  for (int i = 0; i < MAX_MOD_ENVS; ++i) {
    auto& e = modEnvs_[static_cast<size_t>(i)];
    if (!e.visible) {
      e.visible = true;
      e.enabled = true;
      userAddedEnvsByInst_[instId] |= (1u << i);
      pushModRoutesToDsp();
      syncStateToHostNow();
      notifyChanged();
      return e.id;
    }
  }
  return 0;
}

int StudioModel::addNextVisibleEnv() {
  return addNextVisibleEnvForInstrument(activeId_);
}

void StudioModel::removeModEnv(int envId, bool globalDelete) {
  if (envId < 1 || envId > MAX_MOD_ENVS) return;
  const std::string src = "env" + std::to_string(envId);
  const std::string tgtPfx = "mod.env" + std::to_string(envId) + ".";
  const uint32_t bit = (1u << (envId - 1));
  if (globalDelete) {
    for (auto& kv : userAddedEnvsByInst_) kv.second &= ~bit;
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) {
                                      return r.source == src || r.target.rfind(tgtPfx, 0) == 0;
                                    }),
                     modRoutes_.end());
  } else {
    const std::string pInst = activeId_ + ".";
    const std::string pChFx = "fx." + activeId_ + ".";
    const std::string pMix = "mixer." + activeId_ + ".";
    userAddedEnvsByInst_[activeId_] &= ~bit;
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) {
                                      if (r.source != src) return false;
                                      return r.target.rfind(pInst, 0) == 0 || r.target.rfind(pChFx, 0) == 0 ||
                                             r.target.rfind(pMix, 0) == 0 || r.target.rfind("fx.global.", 0) == 0;
                                    }),
                     modRoutes_.end());
  }
  bool stillUsedElsewhere = std::any_of(modRoutes_.begin(), modRoutes_.end(),
                                        [&](const ModRouteUi& r) { return r.source == src; });
  if (!stillUsedElsewhere) {
    for (const auto& kv : userAddedEnvsByInst_) {
      if ((kv.second & bit) != 0u) { stillUsedElsewhere = true; break; }
    }
  }
  if (!stillUsedElsewhere) {
    auto& e = modEnvs_[static_cast<size_t>(envId - 1)];
    e.visible = false;
    e.enabled = false;
    modRoutes_.erase(std::remove_if(modRoutes_.begin(), modRoutes_.end(),
                                    [&](const ModRouteUi& r) { return r.target.rfind(tgtPfx, 0) == 0; }),
                     modRoutes_.end());
  }
  pushModRoutesToDsp();
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::updateModEnv(const ModEnvUi& updated) {
  if (updated.id < 1 || updated.id > MAX_MOD_ENVS) return;
  modEnvs_[static_cast<size_t>(updated.id - 1)] = updated;
  if (bridge_) {
    json msg = {
        {"type", "setModEnv"}, {"id", updated.id}, {"name", updated.name},
        {"visible", updated.visible}, {"enabled", updated.enabled},
        {"trigger", updated.trigger}, {"attack", updated.attack},
        {"decay", updated.decay}, {"sustain", updated.sustain},
        {"release", updated.release}, {"depth", updated.depth},
        {"sensitivity", updated.sensitivity}, {"smoothing", updated.smoothing},
    };
    bridge_->sendModulationMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

void StudioModel::pushModRoutesToDsp() {
  if (!bridge_) return;
  json arr = json::array();
  for (const auto& r : modRoutes_) {
    arr.push_back({
        {"id", r.id},
        {"source", r.source},
        {"target", r.target},
        {"min", r.min},
        {"max", r.max},
        {"depth", r.depth},
        {"bipolar", r.bipolar},
    });
  }
  json macStates = json::array();
  // Retain positional indices and automation slots but omit the unused
  // tail. DSP resets it on receipt, including after deleting a high slot.
  size_t end = macros_.size();
  while (end > 8 && macros_[end - 1].owner.empty()) --end;
  for (size_t i = 0; i < end; ++i) {
    const auto& m = macros_[i];
    macStates.push_back({
        {"id", m.id},
        {"owner", m.owner},
        {"color", m.color},
        {"name", m.name},
        {"value", m.value},
        {"visible", m.visible},
        {"enabled", m.enabled},
    });
  }
  json lfoStates = json::array();
  for (const auto& l : modLfos_) {
    lfoStates.push_back({
        {"id", l.id}, {"name", l.name}, {"visible", l.visible}, {"enabled", l.enabled},
        {"rate", l.rate}, {"audioRate", l.audioRate}, {"sync", l.sync}, {"shape", l.shape},
        {"depth", l.depth}, {"phaseOffset", l.phaseOffset}, {"retrigger", l.retrigger},
        {"bipolar", l.bipolar},
    });
  }
  json envStates = json::array();
  for (const auto& e : modEnvs_) {
    envStates.push_back({
        {"id", e.id}, {"name", e.name}, {"visible", e.visible}, {"enabled", e.enabled},
        {"trigger", e.trigger}, {"attack", e.attack}, {"decay", e.decay},
        {"sustain", e.sustain}, {"release", e.release}, {"depth", e.depth},
        {"sensitivity", e.sensitivity}, {"smoothing", e.smoothing},
    });
  }
  json msg = {
      {"type", "setModRoutes"},
      {"routes", arr},
      {"modWheelEnabled", modWheelEnabled_},
      {"velocityEnabled", velocityEnabled_},
      {"velocityCurve", velocityCurve_},
      {"velocityDeadMin", velocityDeadMin_},
      {"velocityDeadMax", velocityDeadMax_},
      {"macroStates", std::move(macStates)},
      {"modLfos", lfoStates},
      {"modEnvs", envStates},
  };
  bridge_->sendModulationMessage(msg.dump());
}

StudioModel::ModVisualRange StudioModel::getModVisualFor(const std::string& canonicalId) const {
  ModVisualRange out;
  const double base = getCanonicalNormalized(canonicalId);
  out.baseNorm = base;
  double lo = base;
  double hi = base;
  double curOffset = 0.0;
  bool any = false;

  std::array<std::string, 8> seenSources{};
  int seenCount = 0;

  for (const auto& r : modRoutes_) {
    if (r.target != canonicalId) continue;
    if (!isModSourceEnabled(r.source)) continue;
    any = true;
    double srcVal = liveModSourceValue(r.source);
    uint32_t srcColor = 0xFF38BDF8u;
    if (r.source == "modWheel") {
      srcColor = 0xFF38BDF8u; // Ice cyan
    } else if (r.source == "velocity") {
      srcColor = 0xFF22D3EEu; // Bright aqua
    } else if (r.source.size() >= 6 && r.source.rfind("macro", 0) == 0) {
      int idx = std::atoi(r.source.c_str() + 5) - 1;
      if (idx >= 0 && idx < MAX_MACROS) srcColor = macros_[static_cast<size_t>(idx)].color;
    } else if (r.source.rfind("lfo", 0) == 0 && r.source.size() >= 4) {
      int idx = std::atoi(r.source.c_str() + 3) - 1;
      if (idx >= 0 && idx < MAX_MOD_LFOS) srcColor = modLfos_[static_cast<size_t>(idx)].color;
    } else if (r.source.rfind("env", 0) == 0 && r.source.size() >= 4) {
      int idx = std::atoi(r.source.c_str() + 3) - 1;
      if (idx >= 0 && idx < MAX_MOD_ENVS) srcColor = modEnvs_[static_cast<size_t>(idx)].color;
    }

    bool alreadySeen = false;
    for (int s = 0; s < seenCount; ++s) {
      if (seenSources[static_cast<size_t>(s)] == r.source) {
        alreadySeen = true;
        break;
      }
    }
    if (!alreadySeen && seenCount < 8) {
      seenSources[static_cast<size_t>(seenCount)] = r.source;
      out.sourceColors[static_cast<size_t>(seenCount)] = srcColor;
      ++seenCount;
    }

    const double rMin = std::clamp(std::min(r.min, r.max), 0.0, 1.0);
    const double rMax = std::clamp(std::max(r.min, r.max), 0.0, 1.0);
    const double span = std::max(0.0, rMax - rMin);
    const double boundLo = std::min(base, rMin);
    const double boundHi = std::max(base, rMax);
    if (r.bipolar) {
      const double halfAmp = std::abs(r.depth) * span * 0.5;
      const double a = std::clamp(base - halfAmp, boundLo, boundHi);
      const double b = std::clamp(base + halfAmp, boundLo, boundHi);
      lo = std::min(lo, a);
      hi = std::max(hi, b);
      curOffset += (srcVal * 2.0 - 1.0) * r.depth * span * 0.5;
    } else {
      const double end = std::clamp(base + r.depth * span, boundLo, boundHi);
      lo = std::min(lo, end);
      hi = std::max(hi, end);
      curOffset += srcVal * r.depth * span;
    }
  }
  out.active = any;
  out.minNorm = std::clamp(lo, 0.0, 1.0);
  out.maxNorm = std::clamp(hi, 0.0, 1.0);
  out.currentNorm = std::clamp(base + curOffset, out.minNorm, out.maxNorm);
  out.sourceCount = seenCount;
  return out;
}

double StudioModel::normalize(const ParamInfo& p, const Dsp::ParamVal& raw) {
  if (p.kind == "bool") return raw.asBool() ? 1.0 : 0.0;
  if (p.kind == "enum" && !p.options.empty()) {
    const std::string s = raw.asString();
    for (size_t i = 0; i < p.options.size(); ++i) {
      if (p.options[i] == s) {
        return p.options.size() > 1 ? static_cast<double>(i) / static_cast<double>(p.options.size() - 1) : 0.0;
      }
    }
    return p.defaultNormalized;
  }
  const double span = p.max - p.min;
  if (std::abs(span) < 1e-12) return 0.0;
  return std::clamp((raw.asNumber(p.min) - p.min) / span, 0.0, 1.0);
}

Dsp::ParamVal StudioModel::denormalize(const ParamInfo& p, double norm) {
  const double c = std::clamp(norm, 0.0, 1.0);
  if (p.kind == "bool") return Dsp::ParamVal::fromBool(c >= 0.5);
  if (p.kind == "enum" && !p.options.empty()) {
    size_t idx = static_cast<size_t>(std::llround(c * static_cast<double>(p.options.size() - 1)));
    idx = std::min(idx, p.options.size() - 1);
    return Dsp::ParamVal::fromString(p.options[idx]);
  }
  double val = p.min + c * (p.max - p.min);
  if (p.kind == "int") val = std::round(val);
  else if (p.step > 0.0) val = p.min + std::round((val - p.min) / p.step) * p.step;
  return Dsp::ParamVal::fromNumber(std::clamp(val, p.min, p.max));
}

double StudioModel::getCanonicalNormalized(const std::string& canonicalId) const {
  const auto* p = findParam(canonicalId);
  if (!p) return 0.0;
  if (p->scope == "instrument") {
    if (auto it = instParams_.find(p->instrumentId); it != instParams_.end()) {
      if (auto pit = it->second.find(p->key); pit != it->second.end()) {
        return normalize(*p, pit->second);
      }
    }
    return p->defaultNormalized;
  }
  if (p->scope == "globalFx") {
    if (auto pit = globalFx_.find(p->key); pit != globalFx_.end()) return normalize(*p, pit->second);
    return p->defaultNormalized;
  }
  if (p->scope == "channelFx") {
    if (auto it = channelFx_.find(p->instrumentId); it != channelFx_.end()) {
      if (auto pit = it->second.find(p->key); pit != it->second.end()) return normalize(*p, pit->second);
    }
    return p->defaultNormalized;
  }
  if (p->scope == "mixer") {
    const auto& ch = channel(p->instrumentId);
    if (p->key == "gain") return normalize(*p, Dsp::ParamVal::fromNumber(ch.gain));
    if (p->key == "pan") return normalize(*p, Dsp::ParamVal::fromNumber(ch.pan));
    if (p->key == "outputEnabled") return ch.outputEnabled ? 1.0 : 0.0;
    if (p->key == "solo") return ch.solo ? 1.0 : 0.0;
  }
  if (p->scope == "mod") {
    if (canonicalId.rfind("mod.lfo", 0) == 0) {
      const int idx = std::atoi(canonicalId.c_str() + 7) - 1;
      if (idx >= 0 && idx < MAX_MOD_LFOS) {
        if (p->key == "rate") return modLfos_[static_cast<size_t>(idx)].rate;
        if (p->key == "depth") return modLfos_[static_cast<size_t>(idx)].depth;
      }
    } else if (canonicalId.rfind("mod.env", 0) == 0) {
      const int idx = std::atoi(canonicalId.c_str() + 7) - 1;
      if (idx >= 0 && idx < MAX_MOD_ENVS) {
        if (p->key == "depth") return modEnvs_[static_cast<size_t>(idx)].depth;
        if (p->key == "attack") return modEnvs_[static_cast<size_t>(idx)].attack;
        if (p->key == "decay") return modEnvs_[static_cast<size_t>(idx)].decay;
        if (p->key == "release") return modEnvs_[static_cast<size_t>(idx)].release;
      }
    }
  }
  if (p->scope == "studio") {
    if (p->key == "modWheel") return modWheelVal_;
    if (p->key == "velocity") return velocityVal_;
    if (p->key.rfind("qol", 0) == 0) {
      auto it = qolValues_.find(p->key);
      return it != qolValues_.end() ? it->second : 0.0;
    }
    if (p->key.size() >= 6 && p->key.rfind("macro", 0) == 0) {
      int idx = std::atoi(p->key.c_str() + 5) - 1;
      if (idx >= 0 && idx < MAX_MACROS) return macros_[static_cast<size_t>(idx)].value;
    }
  }
  return p->defaultNormalized;
}

void StudioModel::setCanonicalNormalized(const std::string& canonicalId, double norm) {
  const auto* p = findParam(canonicalId);
  if (!p) return;
  const Dsp::ParamVal raw = denormalize(*p, norm);
  if (p->scope == "instrument") setInstrumentParam(p->instrumentId, p->key, raw);
  else if (p->scope == "globalFx") setFxParam("global", p->key, raw);
  else if (p->scope == "channelFx") setFxParam(p->instrumentId, p->key, raw);
  else if (p->scope == "mixer") {
    if (p->key == "gain") setChannelGain(p->instrumentId, raw.asNumber(Dsp::kInternalHeadroomTrim));
    else if (p->key == "pan") setChannelPan(p->instrumentId, raw.asNumber(0.0));
    else if (p->key == "outputEnabled") setChannelOutput(p->instrumentId, raw.asBool());
    else if (p->key == "solo") setChannelSolo(p->instrumentId, raw.asBool());
  } else if (p->scope == "mod") {
    if (canonicalId.rfind("mod.lfo", 0) == 0) {
      const int idx = std::atoi(canonicalId.c_str() + 7) - 1;
      if (idx >= 0 && idx < MAX_MOD_LFOS) {
        auto copy = modLfos_[static_cast<size_t>(idx)];
        if (p->key == "rate") copy.rate = std::clamp(norm, 0.0, 1.0);
        else if (p->key == "depth") copy.depth = std::clamp(norm, 0.0, 1.0);
        updateModLfo(copy);
      }
    } else if (canonicalId.rfind("mod.env", 0) == 0) {
      const int idx = std::atoi(canonicalId.c_str() + 7) - 1;
      if (idx >= 0 && idx < MAX_MOD_ENVS) {
        auto copy = modEnvs_[static_cast<size_t>(idx)];
        if (p->key == "depth") copy.depth = std::clamp(norm, 0.0, 1.0);
        else if (p->key == "attack") copy.attack = std::clamp(norm, 0.0, 1.0);
        else if (p->key == "decay") copy.decay = std::clamp(norm, 0.0, 1.0);
        else if (p->key == "release") copy.release = std::clamp(norm, 0.0, 1.0);
        updateModEnv(copy);
      }
    }
  } else if (p->scope == "studio") {
    if (p->key == "modWheel") setModWheel(norm);
    else if (p->key == "velocity") setVelocity(norm);
    else if (p->key.rfind("qol", 0) == 0) {
      const double clamped = std::clamp(norm, 0.0, 1.0);
      const double prev = qolValues_.count(p->key) ? qolValues_[p->key] : 0.0;
      qolValues_[p->key] = clamped;
      emitVstParamEditIfMapped(canonicalId, Dsp::ParamVal::fromNumber(clamped));
      QolLinks::handle(*this, p->key, prev, clamped);
    } else if (p->key.size() >= 6 && p->key.rfind("macro", 0) == 0) {
      setMacroValue(std::atoi(p->key.c_str() + 5), norm);
    }
  }
}

void StudioModel::randomizeCanonical(const std::string& canonicalId) {
  static thread_local std::mt19937 rng(0x56494245u);
  std::uniform_real_distribution<double> dist(0.08, 0.92);
  setCanonicalNormalized(canonicalId, dist(rng));
}

void StudioModel::randomizeInstrumentSafe(const std::string& instId) {
  static thread_local std::mt19937 rng(0x56494235u);
  std::uniform_real_distribution<double> distFloat(0.12, 0.88);
  std::uniform_real_distribution<double> dist01(0.0, 1.0);

  auto isExcludedKey = [&](const std::string& k) -> bool {
    if (k == "masterVol" || k == "vcaLevel" || k == "bpm" || k == "dawSync" ||
        k == "a440On" || k == "seqPlaying" || k == "revision" || k == "holdOn" || k == "arpMode") {
      return true;
    }
    if (k.rfind("seqNote", 0) == 0) return true;
    if (k.rfind("lvl_", 0) == 0 || k.rfind("pan_", 0) == 0) return true;
    auto endsWith = [&](const char* suf) {
      const size_t sl = std::strlen(suf);
      return k.size() >= sl && k.compare(k.size() - sl, sl, suf) == 0;
    };
    if (endsWith("Level") || endsWith("Active") || endsWith("MidiNote") ||
        endsWith("Name") || endsWith("Color") || endsWith("IsMetal") || endsWith("ExtChoke")) {
      return true;
    }
    return false;
  };

  const auto* instrument = findInstrument(instId);
  const bool tonal = rndSmart_ && instrument && instrument->category == "synth";
  auto& pmap = instParams_[instId];
  json batch = json::object();
  for (const auto& def : params_) {
    if (def.scope != "instrument" || def.instrumentId != instId) continue;
    if (isExcludedKey(def.key)) continue;

    if (tonal && (def.key == "midiGlide" || def.key == "glideMs")) continue;
    Dsp::ParamVal val = def.defaultValue;
    if (def.kind == "float") {
      double n;
      if (rndSmart_) {
        // RND 2.0: musical ranges — bias levels upward, keep other params moderate
        auto keyEndsWith = [&](const char* suf) {
          const size_t sl = std::strlen(suf);
          return def.key.size() >= sl && def.key.compare(def.key.size() - sl, sl, suf) == 0;
        };
        const bool isLevelKey = keyEndsWith("Level") || keyEndsWith("Vol") || def.key == "level" ||
                                def.key == "volume" || def.key == "mix" || def.key == "Mix";
        n = isLevelKey ? (0.58 + dist01(rng) * 0.36) : (0.22 + dist01(rng) * 0.56);
        if (def.key == "cutoff" || def.key == "lpfCutoff") n = std::max(n, 0.30);
        if (def.key == "hpfCutoff") n = std::min(n, 0.42);
        if (def.key == "attack" || def.key == "ampAttack" || def.key == "f1Attack" || def.key == "fltAttack") n = std::min(n, 0.38);
        if (def.key == "decay" || def.key == "ampDecay" || def.key == "lpgDecay" || def.key == "f1Decay") n = std::max(n, 0.20);
        if (def.key == "sustain" || def.key == "ampSustain") n = std::max(n, 0.18);
        // Musical LFO rate/depth & S&H microtonality limits
        if (def.key == "lfoRate" || def.key == "lfoSpeed" || def.key == "mgRate" || def.key == "vibRate" || def.key == "modRate") {
          n = 0.15 + dist01(rng) * 0.45;
        }
        if (def.key == "lfoDepth" || def.key == "pmd" || def.key == "amd" || def.key == "mgPitchAmt" ||
            def.key == "mgFilterAmt" || def.key == "vibDepth" || def.key == "lfoAmt" || def.key == "modAmt") {
          n = 0.04 + dist01(rng) * 0.28;
        }
        if (def.key == "shAmt" || def.key == "rndToPitch" || def.key == "rndToFold" || def.key == "fmAmt") {
          n = dist01(rng) * 0.16;
        }
        if (def.key == "detune" || def.key == "osc2Detune" || def.key == "unisonDetune" || def.key == "fine" || def.key == "osc2Fine") {
          n = 0.06 + dist01(rng) * 0.28;
        }
      } else {
        n = distFloat(rng);
      }
      // Keep resonance, noise, and feedback in musical non-clipping zones
      if (def.key.find("res") != std::string::npos || def.key.find("Res") != std::string::npos ||
          def.key.find("noise") != std::string::npos || def.key.find("Noise") != std::string::npos ||
          def.key.find("feedback") != std::string::npos || def.key.find("Feedback") != std::string::npos) {
        n *= (rndSmart_ ? 0.5 : 0.65);
      }
      val = denormalize(def, n);
    } else if (def.kind == "int") {
      val = denormalize(def, dist01(rng));
    } else if (def.kind == "bool") {
      // RND 2.0: force operator/enable switches ON so a randomized patch always makes sound.
      const bool isOnKey = def.key.size() >= 3 && def.key.compare(def.key.size() - 3, 3, ".on") == 0;
      const bool isPrimaryOsc = (def.key == "dcoSaw" || def.key == "vco1Saw" || def.key == "osc1Saw");
      if (rndSmart_ && (isOnKey || isPrimaryOsc)) {
        val = Dsp::ParamVal::fromBool(true);
      } else {
        // Keep at least one oscillator waveform enabled when randomizing bools
        const double prob = (def.key.find("Saw") != std::string::npos || def.key.find("Pulse") != std::string::npos) ? 0.65 : 0.40;
        val = Dsp::ParamVal::fromBool(dist01(rng) < prob);
      }
    } else if (def.kind == "enum" && !def.options.empty()) {
      const size_t pick = static_cast<size_t>(std::floor(dist01(rng) * static_cast<double>(def.options.size()))) % def.options.size();
      val = Dsp::ParamVal::fromString(def.options[pick]);
    }
    if (tonal) val = SmartRandom::shape(def, val, dist01(rng));
    pmap[def.key] = val;
    batch[def.key] = paramValToJson(val);
    emitVstParamEditIfMapped(def.canonicalId, val);
  }
  if (rndSmart_ && instId == "xd7") {
    // Carrier operators derived from the existing 32-algorithm XD7 UI topology table.
    static constexpr std::array<uint8_t, 32> kCarrierMasks = {
        0x05, 0x05, 0x09, 0x09, 0x15, 0x15, 0x1D, 0x1D,
        0x1D, 0x39, 0x39, 0x3D, 0x3D, 0x35, 0x35, 0x17,
        0x17, 0x0F, 0x19, 0x3B, 0x3B, 0x1D, 0x1B, 0x1F,
        0x1F, 0x3B, 0x3B, 0x25, 0x17, 0x27, 0x1F, 0x3F,
    };
    const int algorithm = std::clamp(static_cast<int>(std::llround(getNum(instId, "algorithm", 5.0))), 1, 32);
    const uint8_t carrierMask = kCarrierMasks[static_cast<size_t>(algorithm - 1)];
    for (int op = 1; op <= 6; ++op) {
      const std::string prefix = "op" + std::to_string(op) + ".";
      const bool isCarrier = (carrierMask & (1u << (op - 1))) != 0;
      auto setInt = [&](const char* suffix, int minimum) {
        const std::string key = prefix + suffix;
        const int current = static_cast<int>(std::llround(pmap[key].asNumber(0.0)));
        if (current < minimum) {
          const auto* def = findParam(instId + "." + key);
          if (!def) return;
          const Dsp::ParamVal value = Dsp::ParamVal::fromNumber(static_cast<double>(minimum));
          pmap[key] = value;
          batch[key] = paramValToJson(value);
          emitVstParamEditIfMapped(def->canonicalId, value);
        }
      };
      if (isCarrier) {
        const std::string onKey = prefix + "on";
        if (!pmap[onKey].asBool()) {
          const auto* def = findParam(instId + "." + onKey);
          if (def) {
            const Dsp::ParamVal value = Dsp::ParamVal::fromBool(true);
            pmap[onKey] = value;
            batch[onKey] = paramValToJson(value);
            emitVstParamEditIfMapped(def->canonicalId, value);
          }
        }
        setInt("level", 72);
        setInt("l1", 80);
        setInt("r1", 35);
      } else {
        const std::string levelKey = prefix + "level";
        const int level = static_cast<int>(std::llround(pmap[levelKey].asNumber(0.0)));
        if (level > 82) {
          const auto* def = findParam(instId + "." + levelKey);
          if (def) {
            const Dsp::ParamVal value = Dsp::ParamVal::fromNumber(82.0);
            pmap[levelKey] = value;
            batch[levelKey] = paramValToJson(value);
            emitVstParamEditIfMapped(def->canonicalId, value);
          }
        }
      }
    }
  }
  if (!batch.empty() && bridge_) {
    json msg = {{"type", "setParams"}, {"id", instId}, {"params", batch}};
    bridge_->sendDspMessage(msg.dump());
  }
  syncStateToHostNow();
  notifyChanged();
}

std::string StudioModel::formatParamValue(const std::string& canonicalId, double rawVal) const {
  const auto* p = findParam(canonicalId);
  char buf[48]{};
  if (!p) {
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::llround(rawVal * 100.0)));
    return buf;
  }
  if (p->scope == "instrument" && (p->key == "masterVol" || canonicalId == "vuno106.vcaLevel")) {
    const double span = (p->max > p->min) ? (p->max - p->min) : 1.0;
    const double norm = std::clamp((rawVal - p->min) / span, 0.0, 1.0);
    if (norm <= 0.001) return "-inf";
    const double db = Dsp::masterVolNormToDb(norm);
    if (db >= 0.05) {
      std::snprintf(buf, sizeof(buf), "+%.1fdB", db);
    } else if (db > -0.05) {
      std::snprintf(buf, sizeof(buf), "0.0dB");
    } else {
      std::snprintf(buf, sizeof(buf), "%.1fdB", db);
    }
    return buf;
  }
  if ((p->scope == "mixer" && p->key == "gain") ||
      ((p->scope == "channelFx" || p->scope == "globalFx") && p->key == "masterGain") ||
      (p->scope == "instrument" && (p->key == "volume" || p->key == "level" ||
       (p->key.size() >= 5 && p->key.compare(p->key.size() - 5, 5, "Level") == 0) ||
       (p->key.size() >= 3 && p->key.compare(p->key.size() - 3, 3, "Vol") == 0)))) {
    if (rawVal <= 0.001) return "-inf";
    const double db = Dsp::linearGainToDb(rawVal);
    if (db >= 0.05) {
      std::snprintf(buf, sizeof(buf), "+%.1fdB", db);
    } else if (db > -0.05) {
      std::snprintf(buf, sizeof(buf), "0.0dB");
    } else {
      std::snprintf(buf, sizeof(buf), "%.1fdB", db);
    }
    return buf;
  }
  if (p->kind == "int") {
    if (p->min < 0.0) {
      std::snprintf(buf, sizeof(buf), "%+d", static_cast<int>(std::llround(rawVal)));
    } else {
      std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(std::llround(rawVal)));
    }
    return buf;
  }
  if (p->min >= 0.0 && p->max <= 1.001) {
    std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::llround(rawVal * 100.0)));
    return buf;
  }
  if (p->min < 0.0 && p->max > 0.0 && p->max <= 1.5) {
    std::snprintf(buf, sizeof(buf), "%+.2f", rawVal);
    return buf;
  }
  if (p->max > 20.0) {
    std::snprintf(buf, sizeof(buf), "%.0f", rawVal);
    return buf;
  }
  std::snprintf(buf, sizeof(buf), "%.2f", rawVal);
  return buf;
}

void StudioModel::emitVstParamEditIfMapped(const std::string& canonicalId, const Dsp::ParamVal& rawVal) {
  if (!bridge_) return;
  // Digital is stored in FX state. Keep the five original VST automation positions intact.
  if (canonicalId.ends_with(".delayModel") && rawVal.asString() == "digital") return;
  if (canonicalId == "studio.hostBpm") return; // Never echo DAW host BPM back
  const auto* p = findParam(canonicalId);
  if (!p || p->vstId == 0) return;
  bridge_->sendParamEdit(p->vstId, normalize(*p, rawVal));
}

void StudioModel::notifyChanged() {
  if (onStateChanged_) onStateChanged_();
}

void StudioModel::syncStateToHostNow() {
  if (bridge_) {
    bridge_->syncStateToHost(exportStateJson());
  }
}

} // namespace VibeVolt::Ui
