#include "Bios.h"
#include "UiApp.h"
#include "Orbit.h"
#include "ForgeNew.h"
#include "Skin.h"
#include "views/QolLinksView.h"
#include "../PresetManager.h"
#include "../dsp/DspCommon.h"
#include "../dsp/CircuitArtifacts.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace VibeVolt::Ui {

namespace {

inline BLRgba32 col(uint32_t argb) noexcept { return BLRgba32(SkinTone::map(argb)); }

constexpr bool kIsBlackKey[12] = {false, true, false, true, false, false, true, false, true, false, true, false};

// QWERTY piano mapping matching WebView2 keyboardView.ts (2 rows: Z–M lower, Q–P upper)
int qwertyKeyToSemitone(int keyCode) noexcept {
  switch (keyCode) {
    case 'Z': case 'z': return 0;
    case 'S': case 's': return 1;
    case 'X': case 'x': return 2;
    case 'D': case 'd': return 3;
    case 'C': case 'c': return 4;
    case 'V': case 'v': return 5;
    case 'G': case 'g': return 6;
    case 'B': case 'b': return 7;
    case 'H': case 'h': return 8;
    case 'N': case 'n': return 9;
    case 'J': case 'j': return 10;
    case 'M': case 'm': return 11;
    case 0xBC: case ',': return 12; // VK_OEM_COMMA
    case 'Q': case 'q': return 12;
    case '2': return 13;
    case 'W': case 'w': return 14;
    case '3': return 15;
    case 'E': case 'e': return 16;
    case 'R': case 'r': return 17;
    case '5': return 18;
    case 'T': case 't': return 19;
    case '6': return 20;
    case 'Y': case 'y': return 21;
    case '7': return 22;
    case 'U': case 'u': return 23;
    case 'I': case 'i': return 24;
    case '9': return 25;
    case 'O': case 'o': return 26;
    case '0': return 27;
    case 'P': case 'p': return 28;
    default: return -1;
  }
}

} // namespace

UiApp::UiApp(IHostBridge* bridge) : model_(bridge), bridge_(bridge) {
  if (bridge && bridge->getPresetManager()) {
    themes_.attachPresetManager(bridge->getPresetManager());
  }
  if (userConfig_.load()) {
    const auto& cfg = userConfig_.data();
    // Base Knob Layout switch removed — always use default Layout A
    themes_.setActiveLayout("theme-a-hardware");
    if (!cfg.packId.empty()) themes_.setActivePack(cfg.packId);
    if (cfg.fontMode == "system") themes_.setFontMode(FontMode::SystemUi);
    else if (cfg.fontMode == "dosis") themes_.setFontMode(FontMode::Dosis);
    else if (cfg.fontMode == "terminal3270") themes_.setFontMode(FontMode::Terminal3270);
    else themes_.setFontMode(FontMode::Default);
    themes_.setSidebarMode(cfg.sidebarMode == "side" ? SidebarMode::SidePanel : SidebarMode::TopRetractable);
    themes_.setUiScale(cfg.uiScale);
    model_.setRndSmart(cfg.rndSmart);
    tooltipsEnabled_ = cfg.tooltipsEnabled;
  }
  model_.setHostStopPanic(userConfig_.data().hostStopPanic);
  model_.setMasterTuningHz(userConfig_.data().masterTuningHz);
  model_.setPitchBendRange(userConfig_.data().pitchBendRange);
  model_.setOnStateChanged([this]() { dirty_ = true; });
  model_.setThemeCycleCallback([this](int delta) {
    std::vector<std::string> ids = {""};
    for (const auto& pk : themes_.userPacks()) ids.push_back(pk.id);
    if (ids.empty()) return;
    int cur = 0;
    for (size_t i = 0; i < ids.size(); ++i) {
      if (ids[i] == themes_.activePackId()) { cur = static_cast<int>(i); break; }
    }
    const int n = static_cast<int>(ids.size());
    const int next = ((cur + delta) % n + n) % n;
    themes_.setActivePack(ids[static_cast<size_t>(next)]);
    persistUserConfig();
    dirty_ = true;
  });
  drumEditVoices_["d808"] = "bd";
  drumEditVoices_["d909"] = "bd";
  drumEditVoices_["leandrum"] = "bd";
  drumEditVoices_["vdsv"] = "bd";
}

void UiApp::setLanguage(Language lang, bool persist) {
  if (userConfig_.data().language == lang) return;
  userConfig_.data().language = lang;
  if (persist) persistUserConfig();
  dirty_ = true;
}

void UiApp::persistUserConfig() {
  auto& cfg = userConfig_.data();
  cfg.layoutId = themes_.activeLayoutId();
  cfg.packId = themes_.activePackId();
  if (themes_.fontMode() == FontMode::SystemUi) cfg.fontMode = "system";
  else if (themes_.fontMode() == FontMode::Dosis) cfg.fontMode = "dosis";
  else if (themes_.fontMode() == FontMode::Terminal3270) cfg.fontMode = "terminal3270";
  else cfg.fontMode = "default";
  cfg.sidebarMode = (themes_.sidebarMode() == SidebarMode::SidePanel) ? "side" : "top";
  cfg.uiScale = themes_.uiScale();
  cfg.tooltipsEnabled = tooltipsEnabled_;
  userConfig_.save();
}

void UiApp::setHostBridge(IHostBridge* bridge) {
  bridge_ = bridge;
  model_.setHostBridge(bridge);
  model_.setHostStopPanic(userConfig_.data().hostStopPanic);
  model_.setMasterTuningHz(userConfig_.data().masterTuningHz);
  model_.setPitchBendRange(userConfig_.data().pitchBendRange);
  if (bridge && bridge->getPresetManager()) {
    themes_.attachPresetManager(bridge->getPresetManager());
    if (!userConfig_.data().packId.empty()) {
      themes_.setActivePack(userConfig_.data().packId);
    }
  }
  dirty_ = true;
}

bool UiApp::consumeDirty() noexcept {
  bool was = dirty_;
  dirty_ = false;
  return was;
}

void UiApp::setViewportSize(int physicalW, int physicalH) {
  viewportW_ = std::max(1, physicalW);
  viewportH_ = std::max(1, physicalH);
  dirty_ = true;
}

void UiApp::toLogical(double physX, double physY, double& outX, double& outY) const noexcept {
  const double sx = kDesignW / std::max(1, viewportW_);
  const double sy = (kDesignH + extraH()) / std::max(1, viewportH_);
  outX = physX * sx;
  outY = physY * sy;
}

double UiApp::currentDockHeight() const noexcept {
  switch (kbdMode_) {
    case KeyboardMode::Full: return 96.0;
    case KeyboardMode::Hidden: return 26.0;
  }
  return 96.0;
}

void UiApp::setTab(WorkspaceTab tab) {
  tab_ = tab;
  overlay_ = OverlayKind::None;
  contextMenuOpen_ = false;
  contextInputActive_ = false;
  editingMacroId_ = 0;
  hoveredId_.clear();
  hoveredTipTitle_.clear();
  hoveredTipDetail_.clear();
  hoverTimeSec_ = 0.0;
  forceTooltipVisible_ = false;
  dirty_ = true;
}

void UiApp::setKeyboardMode(KeyboardMode mode) {
  if (kbdMode_ == mode) return;
  kbdMode_ = mode;
  dirty_ = true;
}

void UiApp::setMacroDrawerOpen(bool open) {
  macroDrawerOpen_ = open;
  if (!open) {
    editingMacroId_ = 0;
    colorPickerMacroId_ = 0;
  }
  hoveredId_.clear();
  hoveredTipTitle_.clear();
  hoveredTipDetail_.clear();
  hoverTimeSec_ = 0.0;
  forceTooltipVisible_ = false;
  dirty_ = true;
}

void UiApp::setPresetSearchQuery(const std::string& query) {
  presetSearchBuf_ = query.substr(0, 64);
  presetSearchInputActive_ = false;
  presetScrollY_ = 0.0;
  dirty_ = true;
}

void UiApp::setOverlay(OverlayKind ov) {
  overlay_ = ov;
  dropdownOpen_ = false;
  if (ov == OverlayKind::PresetBrowser) {
    model_.refreshUserPresets(model_.activeInstrumentId());
    // Restore persisted preset color-tag overrides from userconfig.json
    try {
      auto parsed = nlohmann::json::parse(userConfig_.data().presetTagsJson);
      if (parsed.is_object()) {
        std::unordered_map<std::string, std::vector<uint8_t>> overrides;
        for (auto it = parsed.begin(); it != parsed.end(); ++it) {
          if (!it.value().is_array()) continue;
          std::vector<uint8_t> tags;
          for (const auto& t : it.value()) {
            if (t.is_number_integer()) tags.push_back(static_cast<uint8_t>(std::clamp(t.get<int>(), 0, 7)));
          }
          overrides[it.key()] = std::move(tags);
        }
        model_.setPresetTagOverrides(overrides);
      }
    } catch (...) {
    }
  } else if (ov == OverlayKind::Settings) {
    themes_.reloadUserPacks();
  }
  presetTagEditIdx_ = -1;
  contextMenuOpen_ = false;
  contextInputActive_ = false;
  savingPresetInputActive_ = false;
  presetSearchInputActive_ = false;
  presetSearchBuf_.clear();
  presetTagFilter_ = -1;
  savePresetPanelOpen_ = false;
  if (ov == OverlayKind::PresetBrowser) {
    presetSearchInputActive_ = true;
  }
  settingsChangelogOpen_ = false;
  editingMacroId_ = 0;
  hoveredId_.clear();
  hoveredTipTitle_.clear();
  hoveredTipDetail_.clear();
  hoverTimeSec_ = 0.0;
  forceTooltipVisible_ = false;
  dirty_ = true;
}

void UiApp::openDropdown(const RectF& anchor,
                         const std::vector<DropdownOption>& options,
                         const std::string& selectedValue,
                         std::function<void(const std::string&)> onPick) {
  dropdownAnchor_ = anchor;
  dropdownOptions_ = options;
  dropdownSelected_ = selectedValue;
  dropdownScrollY_ = 0.0;
  dropdownSearchable_ = false;
  dropdownSearchQuery_.clear();
  dropdownCatFilter_ = "all";
  dropdownCallback_ = std::move(onPick);
  dropdownOpen_ = true;
  contextMenuOpen_ = false;
  contextInputActive_ = false;
  hoveredId_.clear();
  hoveredTipTitle_.clear();
  hoveredTipDetail_.clear();
  hoverTimeSec_ = 0.0;
  forceTooltipVisible_ = false;
  dirty_ = true;
}

void UiApp::openGroupedModTargetDropdown(const RectF& anchor,
                                         const std::string& selectedValue,
                                         std::function<void(const std::string&)> onPick,
                                         const std::string& sourceId) {
  const std::string& activeId = model_.activeInstrumentId();
  const bool isVelSource = (sourceId == "velocity");
  auto list = model_.modulatableParamsAllGrouped(activeId);
  std::vector<DropdownOption> opts;
  opts.reserve(list.size() + 12);

  auto catFor = [&](const ParamInfo* p) -> std::string {
    if (p->scope == "instrument") return (p->instrumentId == activeId) ? "synth" : "other";
    if (p->scope == "channelFx" || p->scope == "globalFx") return "fx";
    if (p->scope == "mod") return "mod";
    if (p->scope == "mixer") return "mix";
    return "other";
  };

  std::string lastGroup;
  auto groupFor = [&](const ParamInfo* p) -> std::string {
    if (p->scope == "instrument") {
      if (p->instrumentId == activeId) return std::string(tr("ACTIVE SYNTH (", "AKTYWNY SYNTH (")) + shortInstrumentLabel(activeId) + ")";
      return tr("OTHER INSTRUMENTS", "INNE INSTRUMENTY");
    }
    if (p->scope == "mod") return tr("MODULATORS (LFO / ENV)", "MODULATORY (LFO / ENV)");
    if (p->scope == "channelFx" && p->instrumentId == "extin") return "EXT IN FX";
    if (p->scope == "channelFx") return "CHANNEL FX (" + shortInstrumentLabel(p->instrumentId) + ")";
    if (p->scope == "globalFx") return "GLOBAL MASTER FX";
    if (p->scope == "mixer") return "MIXER";
    return "STUDIO";
  };

  // For VELOCITY source, put Per-Voice Voice Amp right at the top of the active synth group
  const std::string activeVoiceAmpCid = activeId + ".voiceAmp";
  if (isVelSource) {
    if (const auto* vp = model_.findParam(activeVoiceAmpCid)) {
      const std::string g = groupFor(vp);
      const std::string c = catFor(vp);
      opts.push_back({"", g, "", true, c});
      lastGroup = g;
      opts.push_back({vp->canonicalId, vp->label, vp->canonicalId, false, c});
    }
  }

  std::string initialCat = "synth";
  for (const auto* p : list) {
    const bool isVoiceAmp = (p->key == "voiceAmp");
    if (isVoiceAmp && !isVelSource) continue;
    if (isVoiceAmp && p->canonicalId == activeVoiceAmpCid) continue; // already placed at top
    // Avoid self-modulation of a modulator onto its own parameters
    if (p->scope == "mod" && !sourceId.empty() && p->canonicalId.rfind("mod." + sourceId + ".", 0) == 0) continue;
    // Only show visible LFO/ENV slots in MODULATORS group so list stays tidy
    if (p->scope == "mod") {
      if (p->canonicalId.rfind("mod.lfo", 0) == 0) {
        const int id = std::atoi(p->canonicalId.c_str() + 7);
        if (id >= 1 && id <= StudioModel::MAX_MOD_LFOS && !model_.modLfos()[static_cast<size_t>(id - 1)].visible) continue;
      } else if (p->canonicalId.rfind("mod.env", 0) == 0) {
        const int id = std::atoi(p->canonicalId.c_str() + 7);
        if (id >= 1 && id <= StudioModel::MAX_MOD_ENVS && !model_.modEnvs()[static_cast<size_t>(id - 1)].visible) continue;
      }
    }
    const std::string g = groupFor(p);
    const std::string c = catFor(p);
    if (!selectedValue.empty() && p->canonicalId == selectedValue) {
      initialCat = c;
    }
    if (g != lastGroup) {
      opts.push_back({"", g, "", true, c});
      lastGroup = g;
    }
    std::string disp = p->label;
    if (p->scope == "instrument" && p->instrumentId != activeId) {
      disp = "[" + shortInstrumentLabel(p->instrumentId) + "] " + p->label;
    } else if (p->scope == "mixer") {
      disp = "[" + shortInstrumentLabel(p->instrumentId) + "] " + p->key;
    } else if (p->scope == "channelFx") {
      disp = "CH FX · " + p->key;
    }
    opts.push_back({p->canonicalId, disp, p->canonicalId, false, c});
  }
  openDropdown(anchor, opts, selectedValue, std::move(onPick));
  dropdownSearchable_ = true;
  dropdownSearchQuery_.clear();
  dropdownCatFilter_ = initialCat;
}

void UiApp::simulateHover(double logicalX, double logicalY) {
  mouseX_ = logicalX;
  mouseY_ = logicalY;
  forceTooltipVisible_ = true;
  if (const auto* hit = hitTest(logicalX, logicalY)) {
    hoveredId_ = hit->id;
    hoveredTipTitle_ = hit->tipTitle;
    hoveredTipDetail_ = hit->tipDetail;
  }
  dirty_ = true;
}

std::string& UiApp::drumEditVoice(const std::string& instId) {
  auto& s = drumEditVoices_[instId];
  if (s.empty()) s = "bd";
  return s;
}

bool& UiApp::drumEditAccent(const std::string& instId) {
  return drumEditAccents_[instId];
}

bool UiApp::isMultiSelected(const std::string& cid) const {
  return std::find(multiSelected_.begin(), multiSelected_.end(), cid) != multiSelected_.end();
}

int UiApp::getLiveSeqStep(const std::string& instId) const {
  auto tel = bridge_ ? bridge_->getTelemetry() : nullptr;
  if (!tel) return -1;
  int idx = Dsp::telemetryChannelIndex(instId);
  if (idx < 0 || idx >= Dsp::UiTelemetry::NUM_CHANNELS) return -1;
  return tel->seqStep[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
}

void UiApp::getLiveMeters(const std::string& instId, float& outL, float& outR) const {
  outL = 0.0f;
  outR = 0.0f;
  auto tel = bridge_ ? bridge_->getTelemetry() : nullptr;
  if (!tel) return;
  int idx = Dsp::telemetryChannelIndex(instId);
  if (idx < 0 || idx >= Dsp::UiTelemetry::NUM_CHANNELS) return;
  outL = tel->peakL[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
  outR = tel->peakR[static_cast<size_t>(idx)].load(std::memory_order_relaxed);
}

bool UiApp::isInstrumentPlayingNow(const std::string& instId) const {
  if (!model_.channel(instId).dspEnabled) return false;
  if (model_.isInstrumentSequencerRunning(instId)) return true;
  auto tel = bridge_ ? bridge_->getTelemetry() : nullptr;
  if (!tel) return false;
  int idx = Dsp::telemetryChannelIndex(instId);
  if (idx < 0 || idx >= Dsp::UiTelemetry::NUM_CHANNELS) return false;
  const size_t si = static_cast<size_t>(idx);
  return tel->chActive[si].load(std::memory_order_relaxed) != 0 ||
         tel->peakL[si].load(std::memory_order_relaxed) > 0.004f ||
         tel->peakR[si].load(std::memory_order_relaxed) > 0.004f;
}

void UiApp::drawLiveMiniScope(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, uint32_t accent) {
  drawOledWindow(ctx, rt, r, accent, 4.0, false);

  ctx.set_stroke_style(col(0x18FFFFFFu));
  ctx.set_stroke_width(0.75);
  ctx.stroke_line(r.x + 3.0, r.cy(), r.right() - 3.0, r.cy());

  const RectF plot{r.x + 4.0, r.y + 3.0, r.w - 8.0, r.h - 6.0};
  BLPath wave;
  auto tel = bridge_ ? bridge_->getTelemetry() : nullptr;
  constexpr int N = 96;
  uint32_t wpos = tel ? tel->scopeWritePos.load(std::memory_order_acquire) : 0u;
  for (int i = 0; i < N; ++i) {
    float samp = 0.0f;
    if (tel) {
      uint32_t idx = (wpos - N + static_cast<uint32_t>(i)) & (Dsp::UiTelemetry::SCOPE_SIZE - 1u);
      samp = std::clamp(tel->scopeRing[idx].load(std::memory_order_relaxed), -1.0f, 1.0f);
    }
    double px = plot.x + (plot.w * i) / (N - 1);
    double py = plot.cy() - samp * (plot.h * 0.44);
    if (i == 0) wave.move_to(px, py);
    else wave.line_to(px, py);
  }
  ctx.save();
  ctx.set_comp_op(BL_COMP_OP_PLUS);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.lcdText, 75)));
  ctx.set_stroke_width(3.0);
  ctx.stroke_path(wave);
  ctx.restore();
  ctx.set_stroke_style(col(rt.colors.lcdText));
  ctx.set_stroke_width(1.4);
  ctx.stroke_path(wave);
}

bool UiApp::isMixerGainParam(const std::string& canonicalId) {
  if (canonicalId == "fx.global.masterGain") return true;
  return canonicalId.rfind("mixer.", 0) == 0 && canonicalId.size() > 11 &&
         canonicalId.compare(canonicalId.size() - 5, 5, ".gain") == 0;
}

std::string UiApp::shortInstrumentLabel(const std::string& id) {
  if (id == "modelv") return "MOO-D";
  if (id == "vp8000") return "HS8000";
  if (id == "mvs20") return "MS-XX";
  if (id == "profit5") return "Prompt-5";
  if (id == "vuno106") return "VU106";
  if (id == "ovxa") return "V-Xa";
  if (id == "v303") return "3003";
  if (id == "shlol") return "SH-LOL";
  if (id == "xd7") return "XD7";
  if (id == "carp2600") return "CARP 26";
  if (id == "xpanda") return "X-Panda";
  if (id == "d808") return "8008";
  if (id == "d909") return "9009";
  if (id == "leandrum") return "LM-V";
  if (id == "vdsv") return "HEX-V";
  if (id == "strina") return "Strina";
  if (id == "wc259") return "West 259";
  return id;
}

namespace {
std::string maskActiveIdForUndoCompare(const std::string& raw) {
  static constexpr std::string_view kKey = "\"activeId\":\"";
  const size_t pos = raw.find(kKey);
  if (pos == std::string::npos) return raw;
  const size_t valStart = pos + kKey.size();
  const size_t valEnd = raw.find('"', valStart);
  if (valEnd == std::string::npos) return raw;
  std::string out;
  out.reserve(raw.size() - (valEnd - valStart));
  out.append(raw, 0, valStart);
  out.append(raw, valEnd, std::string::npos);
  return out;
}

bool undoableStateDiffers(const std::string& a, const std::string& b) {
  if (a == b) return false;
  return maskActiveIdForUndoCompare(a) != maskActiveIdForUndoCompare(b);
}
} // namespace

void UiApp::pushUndoSnapshot() {
  const std::string snap = model_.exportStateJson();
  if (!undoStack_.empty() && !undoableStateDiffers(undoStack_.back(), snap)) {
    autoUndoPushedThisAction_ = true;
    return;
  }
  const size_t limit = static_cast<size_t>(std::clamp(userConfig_.data().undoLimit, 20, 500));
  if (undoStack_.size() >= limit) undoStack_.pop_front();
  undoStack_.push_back(snap);
  redoStack_.clear();
  autoUndoPushedThisAction_ = true;
}

void UiApp::pushUndoSnapshotIfChanged(const std::string& beforeSnap) {
  if (beforeSnap.empty()) return;
  const std::string afterSnap = model_.exportStateJson();
  if (!undoableStateDiffers(beforeSnap, afterSnap)) return;
  if (!undoStack_.empty() && !undoableStateDiffers(undoStack_.back(), beforeSnap)) return;
  const size_t limit = static_cast<size_t>(std::clamp(userConfig_.data().undoLimit, 20, 500));
  if (undoStack_.size() >= limit) undoStack_.pop_front();
  undoStack_.push_back(beforeSnap);
  redoStack_.clear();
  autoUndoPushedThisAction_ = true;
}

bool UiApp::undo() {
  if (undoStack_.empty()) return false;
  pendingDragUndoState_.clear();
  lastWheelUndoId_.clear();
  const std::string cur = model_.exportStateJson();
  const std::string prev = undoStack_.back();
  undoStack_.pop_back();
  const size_t limit = static_cast<size_t>(std::clamp(userConfig_.data().undoLimit, 20, 500));
  if (redoStack_.size() >= limit) redoStack_.pop_front();
  redoStack_.push_back(cur);
  model_.applyUndoRedoStateJson(prev);
  dirty_ = true;
  return true;
}

bool UiApp::redo() {
  if (redoStack_.empty()) return false;
  pendingDragUndoState_.clear();
  lastWheelUndoId_.clear();
  const std::string cur = model_.exportStateJson();
  const std::string next = redoStack_.back();
  redoStack_.pop_back();
  const size_t limit = static_cast<size_t>(std::clamp(userConfig_.data().undoLimit, 20, 500));
  if (undoStack_.size() >= limit) undoStack_.pop_front();
  undoStack_.push_back(cur);
  model_.applyUndoRedoStateJson(next);
  dirty_ = true;
  return true;
}

void UiApp::beginDrumStepPaint(const std::string& instId, const std::string& voice, bool accent, int step, bool targetOn) {
  pendingDragUndoState_ = model_.exportStateJson();
  stepPaintActive_ = true;
  stepPaintInst_ = instId;
  stepPaintVoice_ = voice;
  stepPaintAccent_ = accent;
  stepPaintTargetState_ = targetOn;
  stepPaintLastStep_ = step;
  if (accent) model_.setDrumAccent(instId, step, targetOn);
  else model_.setDrumStep(instId, voice, step, targetOn);
  dirty_ = true;
}

void UiApp::setSeqRepeatHeld(const std::string& instId, bool held, bool slip) {
  seqRepeatHeld_ = held;
  seqRepeatSlip_ = held && slip;
  // Mouse-up may pass seqRepeatInst_ itself by reference. Send before clearing.
  model_.setSequencerRepeat(instId, held, seqRepeatLen_, seqRepeatSlip_);
  seqRepeatInst_ = held ? instId : "";
  dirty_ = true;
}

void UiApp::simulateMarquee(double x0, double y0, double x1, double y1) {
  multiMode_ = true;
  marqueeActive_ = true;
  marqueeStartX_ = x0;
  marqueeStartY_ = y0;
  marqueeCurX_ = x1;
  marqueeCurY_ = y1;
  dirty_ = true;
}

void UiApp::clearMultiMode() {
  multiMode_ = false;
  marqueeActive_ = false;
  multiSelected_.clear();
  dirty_ = true;
}

std::string UiApp::formatHzRange(double norm, double minHz, double maxHz) {
  const double c = std::clamp(norm, 0.0, 1.0);
  const double hz = minHz * std::pow(maxHz / std::max(0.01, minHz), c);
  char buf[32]{};
  if (hz >= 1000.0) std::snprintf(buf, sizeof(buf), "%.1fk", hz / 1000.0);
  else if (hz >= 100.0) std::snprintf(buf, sizeof(buf), "%.0fHz", hz);
  else if (hz >= 10.0) std::snprintf(buf, sizeof(buf), "%.1fHz", hz);
  else std::snprintf(buf, sizeof(buf), "%.2fHz", hz);
  return buf;
}

std::string UiApp::formatLfoHzRange(double norm, double minHz, double maxHz) {
  if (norm <= 0.001) return "0Hz";
  return formatHzRange(norm, minHz, maxHz);
}

std::string UiApp::formatMsExp(double norm, double minSec, double maxSec, double expPow) {
  const double c = std::clamp(norm, 0.0, 1.0);
  const double sec = minSec + std::pow(c, expPow) * (maxSec - minSec);
  char buf[32]{};
  if (sec >= 10.0) std::snprintf(buf, sizeof(buf), "%.1fs", sec);
  else if (sec >= 1.0) std::snprintf(buf, sizeof(buf), "%.2fs", sec);
  else std::snprintf(buf, sizeof(buf), "%.0fms", sec * 1000.0);
  return buf;
}

std::string UiApp::formatBpmDivision(double norm) {
  const double n = std::isfinite(norm) ? std::clamp(norm, 0.0, 1.0) : 0.0;
  const int count = static_cast<int>(Dsp::RATE_SYNC_DIVISIONS.size());
  const int idx = std::clamp(static_cast<int>(std::floor(n * (static_cast<double>(count) - 0.0001))), 0, count - 1);
  return Dsp::RATE_SYNC_DIVISIONS[static_cast<size_t>(idx)].label;
}

std::string UiApp::formatDelayDivision(double norm) {
  const double n = std::isfinite(norm) ? std::clamp(norm, 0.0, 1.0) : 0.0;
  const int count = static_cast<int>(Dsp::DELAY_SYNC_DIVISIONS.size());
  const int idx = std::clamp(static_cast<int>(std::floor(n * (static_cast<double>(count) - 0.0001))), 0, count - 1);
  return Dsp::DELAY_SYNC_DIVISIONS[static_cast<size_t>(idx)].label;
}

bool UiApp::isTextInputActive() const noexcept {
  return (overlay_ == OverlayKind::PresetBrowser && (savingPresetInputActive_ || presetSearchInputActive_)) ||
         (contextMenuOpen_ && contextInputActive_) ||
         (macroDrawerOpen_ && !editingModSourceId_.empty()) ||
         (dropdownOpen_ && dropdownSearchable_);
}

void UiApp::armVdsVMidiLearn(const std::string& padId) {
  if (vdsvMidiLearnPad_ == padId) {
    vdsvMidiLearnPad_.clear();
  } else {
    vdsvMidiLearnPad_ = padId;
    if (auto tel = bridge_ ? bridge_->getTelemetry() : nullptr) {
      lastSeenMidiSeq_ = tel->lastMidiSeq.load(std::memory_order_acquire);
    }
  }
  dirty_ = true;
}

void UiApp::triggerPreviewNoteOn(int midi) {
  midi = std::clamp(midi, 0, 127);
  heldPreviewKeys_.insert(midi);
  if (model_.activeInstrumentId() == "vdsv" && !vdsvMidiLearnPad_.empty()) {
    const std::string targetPad = vdsvMidiLearnPad_;
    vdsvMidiLearnPad_.clear();
    model_.setVdsVPadMidiNote(targetPad, midi);
    model_.triggerDrumPad("vdsv", targetPad, 1.0);
    if (auto tel = bridge_ ? bridge_->getTelemetry() : nullptr) {
      lastSeenMidiSeq_ = tel->lastMidiSeq.load(std::memory_order_acquire);
    }
    dirty_ = true;
    return;
  }
  model_.noteOn(midi, 0.88);
  // SH-LOL Step REC: record played note directly into current step and advance!
  if (model_.activeInstrumentId() == "shlol" && shlolRecActive_) {
    const std::string beforeRec = model_.exportStateJson();
    model_.setShLolStepNote(shlolRecStep_, std::max(1, midi)); // 0 encodes REST
    shlolRecStep_ = (shlolRecStep_ + 1) % 16;
    pushUndoSnapshotIfChanged(beforeRec);
  }
  dirty_ = true;
}

void UiApp::triggerPreviewNoteOff(int midi) {
  model_.noteOff(midi);
  heldPreviewKeys_.erase(midi);
  dirty_ = true;
}

void UiApp::releaseHeldPreviewKeys() {
  if (dragIsCustom_ && activeCustomUp_) {
    auto up = std::move(activeCustomUp_);
    activeCustomUp_ = nullptr;
    activeCustomDrag_ = nullptr;
    activeDragId_.clear();
    dragIsCustom_ = false;
    up();
    if (!pendingDragUndoState_.empty()) {
      pushUndoSnapshotIfChanged(pendingDragUndoState_);
      pendingDragUndoState_.clear();
    }
  }
  activeDragId_.clear();
  activeDragCanonical_.clear();
  activeDragIsFader_ = false;
  dragShiftFine_ = false;

  if (activePreviewMidi_ >= 0) {
    model_.noteOff(activePreviewMidi_);
    heldPreviewKeys_.erase(activePreviewMidi_);
    activePreviewMidi_ = -1;
  }
  for (int midi : heldPreviewKeys_) {
    model_.noteOff(midi);
  }
  heldPreviewKeys_.clear();
  heldQwertyNotes_.clear();
  dirty_ = true;
}

bool UiApp::tick(double dtSec) {
  totalTimeSec_ += std::max(0.0, dtSec);
  // Grow/shrink the window whenever the MOD panel opens, closes or changes height.
  if (bridge_ && wantedDockH() != dockRequestedH_) {
    dockRequestedH_ = wantedDockH();
    bridge_->requestWindowResize(viewportW_,
        static_cast<int>(std::lround(viewportW_ * desiredDesignHeight() / kDesignW)));
    dirty_ = true;
  }
  if (!macroDrawerOpen_) destPickSource_.clear();
  if (themes_.activePackId() == Nova::kPackId && themes_.novaBank().tick(dtSec, mouseX_, mouseY_, userConfig_.data().novaMotion)) dirty_ = true;
  bool needRepaint = dirty_;

  // Hover tooltip dwell timer (deliberate 750ms pause so tooltips never obscure controls while browsing)
  if (tooltipsEnabled_ && !hoveredId_.empty() && (!hoveredTipTitle_.empty() || !hoveredTipDetail_.empty()) && activeDragId_.empty()) {
    const double prev = hoverTimeSec_;
    hoverTimeSec_ = std::min(1.5, hoverTimeSec_ + dtSec);
    if (prev < 0.75 && hoverTimeSec_ >= 0.75) {
      dirty_ = true;
      needRepaint = true;
    }
  }

  // Check if live audio telemetry is active (VU meters, playhead, oscilloscope, MIDI keys, DSP auto-wake)
  if (auto tel = bridge_ ? bridge_->getTelemetry() : nullptr) {
    for (int i = 0; i < Dsp::UiTelemetry::NUM_CHANNELS; ++i) {
      const bool dspOn = tel->chDspEnabled[static_cast<size_t>(i)].load(std::memory_order_relaxed) != 0;
      if (model_.syncChannelDspEnabledFromTelemetry(i, dspOn)) {
        dirty_ = true;
        needRepaint = true;
      }
    }
    if (!vdsvMidiLearnPad_.empty()) {
      const uint32_t seq = tel->lastMidiSeq.load(std::memory_order_acquire);
      if (seq != lastSeenMidiSeq_) {
        lastSeenMidiSeq_ = seq;
        const int learnedNote = tel->lastMidiNote.load(std::memory_order_relaxed);
        if (learnedNote >= 0 && learnedNote <= 127) {
          const std::string targetPad = vdsvMidiLearnPad_;
          vdsvMidiLearnPad_.clear();
          model_.setVdsVPadMidiNote(targetPad, learnedNote);
          model_.triggerDrumPad("vdsv", targetPad, 1.0);
          dirty_ = true;
          needRepaint = true;
        }
      }
    }
    bool liveAudio =
        tel->masterPeakL.load(std::memory_order_relaxed) > 0.002f ||
        tel->masterPeakR.load(std::memory_order_relaxed) > 0.002f ||
        tel->heldNotesLo.load(std::memory_order_relaxed) != 0 ||
        tel->heldNotesHi.load(std::memory_order_relaxed) != 0;
    if (!liveAudio) {
      for (int i = 0; i < Dsp::UiTelemetry::NUM_CHANNELS; ++i) {
        if (tel->chActive[static_cast<size_t>(i)].load(std::memory_order_relaxed) != 0 ||
            tel->seqStep[static_cast<size_t>(i)].load(std::memory_order_relaxed) >= 0 ||
            tel->peakL[static_cast<size_t>(i)].load(std::memory_order_relaxed) > 0.002f) {
          liveAudio = true;
          break;
        }
      }
    }
    // B6 (v41.5): Pattern Chain runs sample-accurately on DSP thread; UI mirrors live active slot from telemetry
    for (const char* cid : {"d808", "d909", "leandrum", "vdsv", "shlol", "v303"}) {
      const int chIdx = Dsp::telemetryChannelIndex(cid);
      if (chIdx >= 0 && chIdx < Dsp::UiTelemetry::NUM_CHANNELS) {
        const int liveSlot = tel->patternSlot[static_cast<size_t>(chIdx)].load(std::memory_order_relaxed);
        if (model_.syncActivePatternSlotFromTelemetry(cid, liveSlot)) {
          dirty_ = true;
          needRepaint = true;
        }
        const uint8_t livePlay = tel->chSeqPlaying[static_cast<size_t>(chIdx)].load(std::memory_order_relaxed);
        const uint8_t prevPlay = lastSeenSeqPlaying_[static_cast<size_t>(chIdx)];
        if (livePlay != prevPlay) {
          lastSeenSeqPlaying_[static_cast<size_t>(chIdx)] = livePlay;
          if (model_.syncSeqPlayingFromTelemetry(cid, livePlay != 0)) {
            dirty_ = true;
            needRepaint = true;
          }
        }
      }
    }
    const uint32_t mwSeq = tel->modWheelSeq.load(std::memory_order_acquire);
    if (mwSeq != lastSeenModWheelSeq_) {
      lastSeenModWheelSeq_ = mwSeq;
      const double mw = static_cast<double>(tel->modWheel.load(std::memory_order_relaxed));
      if (model_.syncModWheelFromTelemetry(mw)) {
        dirty_ = true;
        needRepaint = true;
      }
    }
    if (macroDrawerOpen_) {
      liveAudio = true;
    } else if (!liveAudio && !model_.modRoutes().empty()) {
      for (const auto& l : model_.modLfos()) {
        if (l.enabled) { liveAudio = true; break; }
      }
      if (!liveAudio) {
        for (const auto& e : model_.modEnvs()) {
          if (e.enabled) { liveAudio = true; break; }
        }
      }
    }
    if (tab_ == WorkspaceTab::Mixer) {
      const auto route = tel->extRoute.load(std::memory_order_relaxed);
      const unsigned status = tel->bridgeSlot.load() +
                              (tel->bridgeReturn.load() ? 16u : 0u) +
                              (tel->bridgePaired.load(std::memory_order_relaxed) ? 32u : 0u);
      liveAudio = liveAudio || status != lastBridgeStatus_ || route != lastExtRoute_ ||
          tel->extPeakL.load(std::memory_order_relaxed) > .002f ||
          tel->extPeakR.load(std::memory_order_relaxed) > .002f;
      lastBridgeStatus_ = status;
      lastExtRoute_ = route;
    }
    if (liveAudio) {
      dirty_ = true;
      needRepaint = true;
    }
  }
  // Smooth damped horizontal scrolling in Mixer SCROLL mode
  if (tab_ == WorkspaceTab::Mixer && mixerScrollMode_) {
    const double diff = mixerScrollTargetX_ - mixerScrollX_;
    if (std::abs(diff) > 0.2) {
      const double alpha = 1.0 - std::exp(-16.0 * std::clamp(dtSec, 0.001, 0.05));
      mixerScrollX_ += diff * alpha;
      dirty_ = true;
      needRepaint = true;
    } else if (diff != 0.0) {
      mixerScrollX_ = mixerScrollTargetX_;
      dirty_ = true;
      needRepaint = true;
    }
  }
  return needRepaint;
}

const UiApp::HitItem* UiApp::hitTest(double lx, double ly) const {
  // Search in reverse draw order so overlays & top controls win
  for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
    if (it->rect.contains(lx, ly)) return &(*it);
  }
  return nullptr;
}

void UiApp::applyScalePreset(float scale) {
  themes_.setUiScale(scale);
  persistUserConfig();
  if (bridge_) {
    int w = static_cast<int>(std::lround(kDesignW * scale));
    int h = static_cast<int>(std::lround(desiredDesignHeight() * scale));
    bridge_->requestWindowResize(w, h);
  }
  dirty_ = true;
}

void UiApp::openParamContextMenu(double lx, double ly, const std::string& canonicalId) {
  contextMenuOpen_ = true;
  contextMenuCanonical_ = canonicalId;
  contextInputActive_ = false;
  const auto* p = model_.findParam(canonicalId);
  const double norm = model_.getCanonicalNormalized(canonicalId);
  const double raw = p ? StudioModel::denormalize(*p, norm).asNumber(0.0) : norm;
  char buf[32]{};
  const bool isFxModRate = p && (p->scope == "globalFx" || p->scope == "channelFx") && p->key == "modRate";
  if (isFxModRate) {
    const std::string scope = (p->scope == "globalFx") ? "global" : p->instrumentId;
    if (!model_.getFxBool(scope, "modRateSync", false)) {
      const double ov = model_.getFxNum(scope, "modRateHzOverride", 0.0);
      const double hz = (ov > 0.0) ? ov : (0.05 * std::pow(400.0, std::clamp(raw, 0.0, 1.0)));
      std::snprintf(buf, sizeof(buf), "%.2f Hz", hz);
    } else {
      std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::llround(raw * 100.0)));
    }
  } else if (p && p->kind == "int") std::snprintf(buf, sizeof(buf), "%d", static_cast<int>(std::llround(raw)));
  else if (p && p->min >= 0.0 && p->max <= 1.001) std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(std::llround(raw * 100.0)));
  else std::snprintf(buf, sizeof(buf), "%.2f", raw);
  contextInputBuf_ = buf;
  contextInputCaret_ = contextInputBuf_.size();
  contextInputSelAnchor_ = 0;

  // Estimate height based on existing routes targeting this parameter
  int routeCnt = 0;
  for (const auto& r : model_.modRoutes()) {
    if (r.target == canonicalId) ++routeCnt;
  }
  const double estH = 152.0 + (routeCnt > 0 ? (18.0 + std::min(routeCnt, 4) * 26.0) : 0.0);
  contextMenuX_ = std::clamp(lx, 8.0, kDesignW - 256.0);
  contextMenuY_ = std::clamp(ly, 8.0, kDesignH - estH - 8.0);
  dirty_ = true;
}

size_t UiApp::contextInputIndexAtX(double lx, const RectF& inpR) const {
  const BLFont f = themes_.makeMonoFont(9.8f, true);
  const double relX = lx - (inpR.x + 8.0);
  if (relX <= 0.0 || contextInputBuf_.empty()) return 0;
  double prevW = 0.0;
  for (size_t i = 1; i <= contextInputBuf_.size(); ++i) {
    const double curW = measureTextWidth(f, contextInputBuf_.substr(0, i));
    if (relX < (prevW + curW) * 0.5) return i - 1;
    prevW = curW;
  }
  return contextInputBuf_.size();
}

void UiApp::contextInputDeleteSelection() {
  const size_t lo = std::min(contextInputCaret_, contextInputSelAnchor_);
  const size_t hi = std::max(contextInputCaret_, contextInputSelAnchor_);
  if (hi > lo && lo <= contextInputBuf_.size()) {
    contextInputBuf_.erase(lo, std::min(hi, contextInputBuf_.size()) - lo);
    contextInputCaret_ = contextInputSelAnchor_ = lo;
  }
}

std::vector<UiApp::ActiveFxBadge> UiApp::activeChannelFxBadges(const std::string& instId) const {
  std::vector<ActiveFxBadge> out;
  if (model_.getFxBool(instId, "fxBypass", false)) return out;
  const std::string pfx = "fx." + instId + ".";
  auto fxOn = [&](const std::string& key, bool fallback = false) {
    const std::string cid = pfx + key;
    return model_.findParam(cid) ? model_.getCanonicalNormalized(cid) >= 0.5
                                 : model_.getFxBool(instId, key, fallback);
  };
  if (fxOn("driveEnabled", false)) out.push_back({"DRV", 0xFFF97316u, "Drive"});
  if (fxOn("modEnabled", false)) out.push_back({"MOD", 0xFF38BDF8u, "Modulation"});
  if (fxOn("delayEnabled", false)) out.push_back({"DLY", 0xFF22D3EEu, "Delay"});
  if (fxOn("reverbEnabled", false)) out.push_back({"REV", 0xFFA855F7u, "Reverb"});
  const bool eqHasGain = std::abs(model_.getFxNum(instId, "eqLowDb", 0.0)) > 0.05 ||
                         std::abs(model_.getFxNum(instId, "eqMidDb", 0.0)) > 0.05 ||
                         std::abs(model_.getFxNum(instId, "eqHighDb", 0.0)) > 0.05;
  if (fxOn("eqEnabled", true) && eqHasGain) out.push_back({"EQ", 0xFF22C55Eu, "EQ"});
  const bool compHasAction = model_.getFxNum(instId, "compRatio", 1.0) > 1.02 ||
                             std::abs(model_.getFxNum(instId, "compMakeup", 1.0) - 1.0) > 0.01;
  if (fxOn("compEnabled", true) && compHasAction) out.push_back({"CMP", 0xFFF59E0Bu, "Compressor"});
  return out;
}

void UiApp::commitContextValueInput() {
  if (contextMenuCanonical_ == "inst.env.tempC") {
    if (!contextInputBuf_.empty()) {
      std::string s = contextInputBuf_;
      for (char& ch : s) if (ch == ',') ch = '.';
      try {
        const double v = std::clamp(std::stod(s), -50.0, 150.0);
        const std::string aid = model_.activeInstrumentId();
        const auto env = model_.instEnvImpact(aid);
        model_.setInstEnvImpact(aid, env.enabled, v, env.humidityPct);
      } catch (...) {}
    }
    contextInputActive_ = false;
    contextMenuOpen_ = false;
    dirty_ = true;
    return;
  }
  const auto* p = model_.findParam(contextMenuCanonical_);
  if (!p || contextInputBuf_.empty()) {
    contextInputActive_ = false;
    return;
  }
  if ((p->scope == "globalFx" || p->scope == "channelFx") && p->key == "modRate") {
    const std::string scope = (p->scope == "globalFx") ? "global" : p->instrumentId;
    if (!model_.getFxBool(scope, "modRateSync", false)) {
      std::string s = contextInputBuf_;
      for (char& ch : s) {
        if (ch == ',') ch = '.';
        else ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
      }
      const bool isKHz = (s.find("khz") != std::string::npos);
      try {
        double hz = std::stod(s) * (isKHz ? 1000.0 : 1.0);
        if (std::isfinite(hz)) {
          hz = std::clamp(hz, 0.01, 500.0);
          const std::string beforeSnap = model_.exportStateJson();
          if (hz >= 0.05 && hz <= 20.0) {
            const double norm = std::clamp(std::log(hz / 0.05) / std::log(400.0), 0.0, 1.0);
            model_.setFxParam(scope, "modRate", Dsp::ParamVal::fromNumber(norm));
          } else {
            const double edgeNorm = (hz > 20.0) ? 1.0 : 0.0;
            model_.setFxParam(scope, "modRate", Dsp::ParamVal::fromNumber(edgeNorm));
            model_.setFxParam(scope, "modRateHzOverride", Dsp::ParamVal::fromNumber(hz));
          }
          pushUndoSnapshotIfChanged(beforeSnap);
        }
      } catch (...) {}
      contextInputActive_ = false;
      dirty_ = true;
      return;
    }
  }
  std::string s = contextInputBuf_;
  bool isPct = false;
  if (!s.empty() && s.back() == '%') {
    isPct = true;
    s.pop_back();
  }
  for (char& ch : s) {
    if (ch == ',') ch = '.';
  }
  try {
    double v = std::stod(s);
    double norm = 0.0;
    if (isPct) {
      norm = std::clamp(v / 100.0, 0.0, 1.0);
    } else if (p->min >= 0.0 && p->max <= 1.001 && v > 1.01) {
      // Allow typing "75" for a 0..1 percentage param without needing "%"
      norm = std::clamp(v / 100.0, 0.0, 1.0);
    } else {
      const double span = p->max - p->min;
      norm = (std::abs(span) > 1e-12) ? std::clamp((v - p->min) / span, 0.0, 1.0) : 0.0;
    }
    const std::string beforeSnap = model_.exportStateJson();
    model_.setCanonicalNormalized(contextMenuCanonical_, norm);
    pushUndoSnapshotIfChanged(beforeSnap);
  } catch (...) {
  }
  contextInputActive_ = false;
  dirty_ = true;
}

// ============================================================================
// Input Events
// ============================================================================

void UiApp::onMouseMove(double physX, double physY, Modifiers mods) {
  double lx = 0.0, ly = 0.0;
  toLogical(physX, physY, lx, ly);
  mouseX_ = lx;
  mouseY_ = ly;
  forceTooltipVisible_ = false;

  // B3: Drum sequencer step drag-paint (paints/erases swept steps to first-clicked state)
  if (stepPaintActive_) {
    const std::string prefix = "drum.st." + stepPaintInst_ + ".";
    for (const auto& h : hits_) {
      if (h.id.rfind(prefix, 0) == 0 && h.rect.contains(lx, ly)) {
        const int st = std::atoi(h.id.c_str() + prefix.size());
        if (st >= 0 && st < 16 && st != stepPaintLastStep_) {
          stepPaintLastStep_ = st;
          if (stepPaintAccent_) model_.setDrumAccent(stepPaintInst_, st, stepPaintTargetState_);
          else model_.setDrumStep(stepPaintInst_, stepPaintVoice_, st, stepPaintTargetState_);
          dirty_ = true;
        }
        break;
      }
    }
    return;
  }

  // E5: MULTI-mode rectangular marquee box drag
  if (marqueeActive_) {
    marqueeCurX_ = lx;
    marqueeCurY_ = ly;
    dirty_ = true;
    return;
  }

  if (!activeDragId_.empty()) {
    if (dragIsCustom_) {
      if (activeCustomDrag_) activeCustomDrag_(lx, ly);
    } else if (!activeDragCanonical_.empty()) {
      auto setFaderPos = [&](double pos) {
        pos = std::clamp(pos, 0.0, 1.0);
        if (activeDragIsLogGain_) {
          model_.setCanonicalNormalized(activeDragCanonical_,
                                        std::clamp(StudioModel::faderPosToMixerGain(pos) / 1.5, 0.0, 1.0));
        } else {
          model_.setCanonicalNormalized(activeDragCanonical_, pos);
        }
      };
      auto getFaderPos = [&]() -> double {
        const double n = model_.getCanonicalNormalized(activeDragCanonical_);
        return activeDragIsLogGain_ ? StudioModel::mixerGainToFaderPos(n * 1.5) : n;
      };
      if (activeDragIsFader_) {
        // Direct 1:1 cursor tracking on fader track; Shift smoothly engages relative fine-tune!
        if (!mods.shift) {
          dragShiftFine_ = false;
          const double span = std::max(1.0, dragTrackEnd_ - dragTrackStart_);
          const double nextPos = dragVertical_
                                     ? std::clamp((dragTrackEnd_ - ly) / span, 0.0, 1.0)
                                     : std::clamp((lx - dragTrackStart_) / span, 0.0, 1.0);
          setFaderPos(nextPos);
          dragStartX_ = lx;
          dragStartY_ = ly;
          dragStartNorm_ = nextPos;
        } else {
          if (!dragShiftFine_) {
            dragShiftFine_ = true;
            dragStartX_ = lx;
            dragStartY_ = ly;
            dragStartNorm_ = getFaderPos();
          }
          const double delta = dragVertical_ ? (dragStartY_ - ly) / 420.0 : (lx - dragStartX_) / 420.0;
          setFaderPos(dragStartNorm_ + delta);
        }
      } else {
        // Knobs: smooth relative drag with jump-free Shift fine-tune toggle
        if (mods.shift != dragShiftFine_) {
          dragShiftFine_ = mods.shift;
          dragStartX_ = lx;
          dragStartY_ = ly;
          dragStartNorm_ = model_.getCanonicalNormalized(activeDragCanonical_);
        }
        const double sens = mods.shift ? 420.0 : 155.0;
        const double delta = dragVertical_ ? (dragStartY_ - ly) / sens : (lx - dragStartX_) / sens;
        model_.setCanonicalNormalized(activeDragCanonical_, std::clamp(dragStartNorm_ + delta, 0.0, 1.0));
      }
    }
    dirty_ = true;
    return;
  }

  if (!mvs20PendingFrom_.empty() || !mvs20PendingTo_.empty() || !topVolHoverInst_.empty()) {
    dirty_ = true;
  }

  const auto* hit = hitTest(lx, ly);
  const std::string nextId = hit ? hit->id : "";
  if (nextId != hoveredId_) {
    hoveredId_ = nextId;
    hoveredTipTitle_ = hit ? hit->tipTitle : "";
    hoveredTipDetail_ = hit ? hit->tipDetail : "";
    hoverTimeSec_ = 0.0;
    dirty_ = true;
  }
}

void UiApp::onMouseDown(double physX, double physY, int button, Modifiers mods) {
  double lx = 0.0, ly = 0.0;
  toLogical(physX, physY, lx, ly);
  mouseX_ = lx;
  mouseY_ = ly;
  forceTooltipVisible_ = false;
  hoverTimeSec_ = 0.0;

  if (button == 1 && (!mvs20PendingFrom_.empty() || !mvs20PendingTo_.empty())) {
    mvs20PendingFrom_.clear();
    mvs20PendingTo_.clear();
    dirty_ = true;
    return;
  }

  const auto* hit = hitTest(lx, ly);

  if (loopMixEditing_ && (!hit || hit->id != "fx.chain.loopmix")) commitLoopMix();

  // Commit pending inline MOD source rename (MACRO / LFO / ENV) if clicking outside its title box
  if (!editingModSourceId_.empty() && (!hit || hit->id != ("mod.title." + editingModSourceId_))) {
    const std::string beforeRename = model_.exportStateJson();
    model_.renameModSource(editingModSourceId_, editingMacroBuf_);
    pushUndoSnapshotIfChanged(beforeRename);
    editingModSourceId_.clear();
    editingMacroId_ = 0;
    editingMacroBuf_.clear();
    dirty_ = true;
  }

  // Clicking outside an active context menu or modal overlay dismisses it cleanly
  if (contextMenuOpen_ && (!hit || !hit->isOverlay)) {
    contextMenuOpen_ = false;
    contextInputActive_ = false;
    dirty_ = true;
    if (!hit) return;
  }
  if (dropdownOpen_ && (!hit || hit->id.rfind("ov.dd.", 0) != 0)) {
    dropdownOpen_ = false;
    dirty_ = true;
    return;
  }
  if (!dropdownOpen_ && overlay_ != OverlayKind::None && (!hit || !hit->isOverlay)) {
    overlay_ = OverlayKind::None;
    savingPresetInputActive_ = false;
    presetTagEditIdx_ = -1;
    presetSearchInputActive_ = false;
    presetTagEditIdx_ = -1;
    dirty_ = true;
    return;
  }

  // Collapse MOD drawer when clicking empty space outside it (keeps open when tweaking knobs/buttons)
  if (macroDrawerOpen_ && !modDocked() && overlay_ == OverlayKind::None && !dropdownOpen_ && !contextMenuOpen_ &&
      !macroDrawerRect_.contains(lx, ly) && !hit) {
    macroDrawerOpen_ = false;
    dirty_ = true;
    return;
  }

  // E5: MULTI-mode rectangular marquee selection when LMB-dragging on empty stage background
  if (button == 0 && multiMode_ && overlay_ == OverlayKind::None && !contextMenuOpen_ &&
      !hit && ly >= 64.0 && ly <= (kDesignH - currentDockHeight())) {
    marqueeActive_ = true;
    marqueeStartX_ = lx;
    marqueeStartY_ = ly;
    marqueeCurX_ = lx;
    marqueeCurY_ = ly;
    dirty_ = true;
    return;
  }

  if (!hit) return;

  // Right-click on any numeric param opens rich Value & Modulation Editor
  if (button == 1 && hit->isNumericParam && !hit->canonicalId.empty()) {
    openParamContextMenu(lx, ly, hit->canonicalId);
    return;
  }

  // Middle-click OR Shift+(Ctrl|Alt)+LMB randomizes any numeric parameter immediately
  if (hit->isNumericParam && !hit->canonicalId.empty() &&
      (button == 2 || (button == 0 && mods.shift && (mods.ctrl || mods.alt)))) {
    pushUndoSnapshot();
    model_.randomizeCanonical(hit->canonicalId);
    dirty_ = true;
    return;
  }

  // DEST pick: the next click on a control becomes the modulation target.
  if (button == 0 && !destPickSource_.empty() && hit->isNumericParam && !hit->canonicalId.empty() &&
      !hit->isOverlay && hit->canonicalId.rfind("mod." + destPickSource_ + ".", 0) != 0) {
    pushUndoSnapshot();
    model_.addModRoute(destPickSource_, hit->canonicalId);
    destPickSource_.clear();
    dirty_ = true;
    return;
  }

  // MULTI mode: clicking numeric controls toggles group membership (no accidental Ctrl+click!)
  if (button == 0 && multiMode_ && hit->isNumericParam && !hit->canonicalId.empty() && !hit->isOverlay) {
    auto it = std::find(multiSelected_.begin(), multiSelected_.end(), hit->canonicalId);
    if (it != multiSelected_.end()) multiSelected_.erase(it);
    else multiSelected_.push_back(hit->canonicalId);
    dirty_ = true;
    return;
  }

  if (hit->onDown) {
    auto fn = hit->onDown;
    auto dragFn = hit->onDrag;
    auto upFn = hit->onUp;
    const std::string hitId = hit->id;
    const std::string cid = hit->canonicalId;
    const bool isNum = hit->isNumericParam;
    const bool vDrag = hit->verticalDrag;
    const bool isFad = hit->isFader;
    const bool isLogGain = hit->isLogGainFader;
    const double tStart = hit->trackStart;
    const double tEnd = hit->trackEnd;

    // E6: Capture pre-edit snapshot for ALL interactive controls (clicks, toggles, selectors, drags, and custom drags)
    const bool isUndoRedoBtn = (hitId == "strip.undo" || hitId == "strip.redo");
    const bool skipAutoUndo = isUndoRedoBtn || (hitId == "kbd.pb") || (hitId.rfind("mix.sb.", 0) == 0);
    std::string beforeDownState;
    if (button == 0 && !skipAutoUndo) {
      beforeDownState = model_.exportStateJson();
      if ((isNum && !cid.empty()) || dragFn || upFn) {
        pendingDragUndoState_ = beforeDownState;
      }
    }
    autoUndoPushedThisAction_ = false;

    fn(lx, ly, button, mods);

    if (button == 0) {
      // CRITICAL: Capture activeCustomUp_ whenever dragFn OR upFn is present (fixes stuck keys & MS-XX TRIG SW!)
      if (dragFn || upFn) {
        activeDragId_ = hitId;
        dragIsCustom_ = true;
        activeDragIsFader_ = false;
        activeDragIsLogGain_ = false;
        activeCustomDrag_ = std::move(dragFn);
        activeCustomUp_ = std::move(upFn);
        dragStartX_ = lx;
        dragStartY_ = ly;
      } else if (isNum && !cid.empty()) {
        activeDragId_ = hitId;
        activeDragCanonical_ = cid;
        dragIsCustom_ = false;
        dragVertical_ = vDrag;
        activeDragIsFader_ = isFad;
        activeDragIsLogGain_ = isLogGain;
        dragTrackStart_ = tStart;
        dragTrackEnd_ = tEnd;
        dragShiftFine_ = mods.shift;
        dragStartX_ = lx;
        dragStartY_ = ly;
        if (isFad && !mods.shift) {
          // Click-to-jump directly to cursor position along fader track!
          const double span = std::max(1.0, tEnd - tStart);
          const double jumped = vDrag
                                    ? std::clamp((tEnd - ly) / span, 0.0, 1.0)
                                    : std::clamp((lx - tStart) / span, 0.0, 1.0);
          if (isLogGain) {
            model_.setCanonicalNormalized(cid, std::clamp(StudioModel::faderPosToMixerGain(jumped) / 1.5, 0.0, 1.0));
          } else {
            model_.setCanonicalNormalized(cid, jumped);
          }
          dragStartNorm_ = jumped;
        } else {
          const double cur = model_.getCanonicalNormalized(cid);
          dragStartNorm_ = isLogGain ? StudioModel::mixerGainToFaderPos(cur * 1.5) : cur;
        }
      }

      // Immediate non-drag clicks (switches, selectors, dropdown picks, preset items, FX toggles, cables, etc.)
      if (activeDragId_.empty() && !stepPaintActive_ && !autoUndoPushedThisAction_ && !skipAutoUndo &&
          !beforeDownState.empty()) {
        pushUndoSnapshotIfChanged(beforeDownState);
      }
    }
    dirty_ = true;
  }
}

void UiApp::onMouseUp(double physX, double physY, int /*button*/, Modifiers mods) {
  double lx = 0.0, ly = 0.0;
  toLogical(physX, physY, lx, ly);
  mouseX_ = lx;
  mouseY_ = ly;

  // B3: Commit coalesced drum step drag-paint undo snapshot
  if (stepPaintActive_) {
    stepPaintActive_ = false;
    stepPaintLastStep_ = -1;
    if (!pendingDragUndoState_.empty()) {
      pushUndoSnapshotIfChanged(pendingDragUndoState_);
      pendingDragUndoState_.clear();
    }
    dirty_ = true;
  }

  // E5: Commit MULTI-mode rectangular marquee box selection
  if (marqueeActive_) {
    marqueeActive_ = false;
    const double x0 = std::min(marqueeStartX_, marqueeCurX_);
    const double y0 = std::min(marqueeStartY_, marqueeCurY_);
    const double x1 = std::max(marqueeStartX_, marqueeCurX_);
    const double y1 = std::max(marqueeStartY_, marqueeCurY_);
    if ((x1 - x0) > 4.0 || (y1 - y0) > 4.0) {
      if (!mods.shift) multiSelected_.clear();
      for (const auto& h : hits_) {
        if (!h.isNumericParam || h.canonicalId.empty() || h.isOverlay) continue;
        const bool intersects = (h.rect.x < x1 && h.rect.right() > x0 && h.rect.y < y1 && h.rect.bottom() > y0);
        if (intersects && std::find(multiSelected_.begin(), multiSelected_.end(), h.canonicalId) == multiSelected_.end()) {
          multiSelected_.push_back(h.canonicalId);
        }
      }
    }
    dirty_ = true;
  }

  // B2: Safety net so momentary REPEAT always releases cleanly on mouse-up
  if (seqRepeatHeld_) {
    setSeqRepeatHeld(seqRepeatInst_, false);
  }

  if (!activeDragId_.empty()) {
    if (dragIsCustom_ && activeCustomUp_) {
      auto up = std::move(activeCustomUp_);
      activeCustomUp_ = nullptr;
      activeCustomDrag_ = nullptr;
      activeDragId_.clear();
      dragIsCustom_ = false;
      activeDragIsFader_ = false;
      activeDragIsLogGain_ = false;
      dragShiftFine_ = false;
      up();
      if (!pendingDragUndoState_.empty()) {
        pushUndoSnapshotIfChanged(pendingDragUndoState_);
        pendingDragUndoState_.clear();
      }
    } else {
      // E4/E6: Commit coalesced knob/fader/custom drag into 1 undo step if value actually changed
      if (!pendingDragUndoState_.empty()) {
        pushUndoSnapshotIfChanged(pendingDragUndoState_);
        pendingDragUndoState_.clear();
      }
      activeDragId_.clear();
      activeDragCanonical_.clear();
      dragIsCustom_ = false;
      activeDragIsFader_ = false;
      activeDragIsLogGain_ = false;
      dragShiftFine_ = false;
      activeCustomDrag_ = nullptr;
      activeCustomUp_ = nullptr;
    }
    dirty_ = true;
  }

  // Extra safety net: guarantee no on-screen piano key ever stays stuck after LMB release
  if (activePreviewMidi_ >= 0) {
    triggerPreviewNoteOff(activePreviewMidi_);
    activePreviewMidi_ = -1;
  }
}

void UiApp::onMouseDoubleClick(double physX, double physY, int button, Modifiers mods) {
  if (button != 0) return;
  double lx = 0.0, ly = 0.0;
  toLogical(physX, physY, lx, ly);
  const auto* hit = hitTest(lx, ly);
  if (!hit) return;
  if (hit->onDoubleClick) {
    const std::string beforeDbl = model_.exportStateJson();
    auto fn = hit->onDoubleClick;
    fn();
    pushUndoSnapshotIfChanged(beforeDbl);
    dirty_ = true;
    return;
  }
  if (hit->isNumericParam && !hit->canonicalId.empty()) {
    const std::string beforeRst = model_.exportStateJson();
    model_.resetParamToDefault(hit->canonicalId);
    pushUndoSnapshotIfChanged(beforeRst);
    dirty_ = true;
    return;
  }
  // CRITICAL: On Windows (CS_DBLCLKS), rapid clicks (<500 ms) arrive as WM_LBUTTONDBLCLK
  // instead of WM_LBUTTONDOWN. Forward drum pads, piano keys, steps, switches, and buttons
  // straight to onMouseDown so rapid-fire triggering has ZERO cooldown!
  onMouseDown(physX, physY, button, mods);
}

void UiApp::onMouseWheel(double physX, double physY, double deltaX, double deltaY, Modifiers mods) {
  double lx = 0.0, ly = 0.0;
  toLogical(physX, physY, lx, ly);
  const bool modalOpen = (overlay_ != OverlayKind::None || contextMenuOpen_);

  // Bubble down through hits containing (lx, ly) so child items inside scrollable lists
  // (Preset Browser, Dropdowns, MOD drawer) cleanly delegate mouse-wheel events to their container!
  for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
    if (!it->rect.contains(lx, ly)) continue;
    if (modalOpen && !it->isOverlay) break;

    if (it->onWheel) {
      const std::string hid = it->id;
      const bool pureUiScroll =
          (hid.rfind("mix.scroll", 0) == 0 || hid.rfind("mix.sb.", 0) == 0);
      auto fn = it->onWheel;
      if (pureUiScroll) {
        // Pure UI scroll containers never mutate DSP/model state; skip heavy JSON undo snapshots for smooth 60 FPS wheel scrolling.
        fn(deltaX, deltaY);
      } else {
        const std::string beforeWheel = model_.exportStateJson();
        fn(deltaX, deltaY);
        const std::string afterWheel = model_.exportStateJson();
        if (undoableStateDiffers(beforeWheel, afterWheel)) {
          if (hid != lastWheelUndoId_ || (totalTimeSec_ - lastWheelUndoTimeSec_) >= 0.65) {
            pushUndoSnapshotIfChanged(beforeWheel);
          }
          lastWheelUndoId_ = hid;
          lastWheelUndoTimeSec_ = totalTimeSec_;
        }
      }
      dirty_ = true;
      return;
    }
    if (it->isNumericParam && !it->canonicalId.empty() && std::abs(deltaY) > 0.001) {
      const std::string hid = it->id;
      const std::string beforeWheel = model_.exportStateJson();
      const double step = mods.shift ? 0.01 : 0.04;
      const double dir = (deltaY > 0.0) ? 1.0 : -1.0;
      if (it->isLogGainFader) {
        const double curPos = StudioModel::mixerGainToFaderPos(model_.getCanonicalNormalized(it->canonicalId) * 1.5);
        const double nextPos = std::clamp(curPos + dir * step, 0.0, 1.0);
        model_.setCanonicalNormalized(it->canonicalId,
                                      std::clamp(StudioModel::faderPosToMixerGain(nextPos) / 1.5, 0.0, 1.0));
      } else {
        const double cur = model_.getCanonicalNormalized(it->canonicalId);
        model_.setCanonicalNormalized(it->canonicalId, std::clamp(cur + dir * step, 0.0, 1.0));
      }
      const std::string afterWheel = model_.exportStateJson();
      if (undoableStateDiffers(beforeWheel, afterWheel)) {
        if (hid != lastWheelUndoId_ || (totalTimeSec_ - lastWheelUndoTimeSec_) >= 0.65) {
          pushUndoSnapshotIfChanged(beforeWheel);
        }
        lastWheelUndoId_ = hid;
        lastWheelUndoTimeSec_ = totalTimeSec_;
      }
      dirty_ = true;
      return;
    }
  }
}

void UiApp::onMouseLeave() {
  if (!hoveredId_.empty() || !hoveredTipTitle_.empty() || forceTooltipVisible_) {
    hoveredId_.clear();
    hoveredTipTitle_.clear();
    hoveredTipDetail_.clear();
    hoverTimeSec_ = 0.0;
    forceTooltipVisible_ = false;
    dirty_ = true;
  }
}

void UiApp::commitLoopMix() {
  if (!loopMixBuf_.empty()) model_.setFxLoopMix(std::stoi(loopMixBuf_) / 100.0);
  loopMixBuf_.clear();
  loopMixEditing_ = false;
  dirty_ = true;
}

bool UiApp::onKeyDown(int keyCode, uint32_t utf32Char, Modifiers mods) {
  // Escape closes inline inputs, overlays, context menus, MOD drawer, EXTENDED views, or MULTI mode
  if (keyCode == 27) {
    if (overlay_ == OverlayKind::PresetBrowser && !presetSearchBuf_.empty()) {
      presetSearchBuf_.clear();
      presetScrollY_ = 0.0;
      dirty_ = true;
      return true;
    }
    if (!mvs20PendingFrom_.empty() || !mvs20PendingTo_.empty()) {
      mvs20PendingFrom_.clear();
      mvs20PendingTo_.clear();
      dirty_ = true;
      return true;
    }
    if (colorPickerMacroId_ > 0) { colorPickerMacroId_ = 0; dirty_ = true; return true; }
    if (loopMixEditing_) { loopMixEditing_ = false; loopMixBuf_.clear(); dirty_ = true; return true; }
    if (!editingModSourceId_.empty()) { editingModSourceId_.clear(); editingMacroId_ = 0; editingMacroBuf_.clear(); dirty_ = true; return true; }
    if (contextInputActive_) { contextInputActive_ = false; dirty_ = true; return true; }
    if (contextMenuOpen_) { contextMenuOpen_ = false; dirty_ = true; return true; }
    if (overlay_ != OverlayKind::None) {
      overlay_ = OverlayKind::None;
      savingPresetInputActive_ = false;
      presetSearchInputActive_ = false;
      presetTagEditIdx_ = -1;
      dirty_ = true;
      return true;
    }
    if (dropdownOpen_) {
      if (dropdownSearchable_ && !dropdownSearchQuery_.empty()) {
        dropdownSearchQuery_.clear();
        dropdownScrollY_ = 0.0;
      } else {
        dropdownOpen_ = false;
      }
      dirty_ = true;
      return true;
    }
    if (!destPickSource_.empty()) { destPickSource_.clear(); dirty_ = true; return true; }
    if (macroDrawerOpen_) { macroDrawerOpen_ = false; dirty_ = true; return true; }
    if (model_.activeInstrumentId() == "vdsv" && vdsvExtendedView_) { vdsvExtendedView_ = false; dirty_ = true; return true; }
    if (model_.activeInstrumentId() == "vuno106" && vunoExtendedView_) { vunoExtendedView_ = false; dirty_ = true; return true; }
    if (multiMode_) { multiMode_ = false; multiSelected_.clear(); dirty_ = true; return true; }
    return false;
  }

  // 0. Searchable dropdown live typing (MOD DEST picker)
  if (dropdownOpen_ && dropdownSearchable_) {
    if (keyCode == 8) { // Backspace
      if (!dropdownSearchQuery_.empty()) {
        dropdownSearchQuery_.pop_back();
        dropdownScrollY_ = 0.0;
        dirty_ = true;
      }
      return true;
    }
    if (keyCode == 13) { // Enter: pick first matching non-header option
      auto toLowerStr = [](std::string s) {
        for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return s;
      };
      const std::string q = toLowerStr(dropdownSearchQuery_);
      auto findMatch = [&](bool ignoreCat) -> std::string {
        for (const auto& opt : dropdownOptions_) {
          if (opt.isHeader) continue;
          if (!ignoreCat && dropdownCatFilter_ != "all" && !opt.category.empty() && opt.category != dropdownCatFilter_) continue;
          if (q.empty() || toLowerStr(opt.label).find(q) != std::string::npos || toLowerStr(opt.value).find(q) != std::string::npos) {
            return opt.value;
          }
        }
        return {};
      };
      std::string picked = findMatch(false);
      if (picked.empty() && !q.empty()) picked = findMatch(true);
      if (!picked.empty()) {
        auto cb = dropdownCallback_;
        dropdownOpen_ = false;
        if (cb) cb(picked);
        dirty_ = true;
      }
      return true;
    }
    if (utf32Char >= 32 && utf32Char < 127 && dropdownSearchQuery_.size() < 28 && !mods.ctrl && !mods.alt) {
      dropdownSearchQuery_.push_back(static_cast<char>(utf32Char));
      dropdownScrollY_ = 0.0;
      dirty_ = true;
      return true;
    }
  }

  // E4/E6: UI Undo / Redo (Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z)
  if (mods.ctrl && !mods.alt && !isTextInputActive()) {
    const bool isZ = (keyCode == 'Z' || keyCode == 'z' || utf32Char == 'z' || utf32Char == 'Z' || utf32Char == 26);
    const bool isY = (keyCode == 'Y' || keyCode == 'y' || utf32Char == 'y' || utf32Char == 'Y' || utf32Char == 25);
    if (isZ && !mods.shift) {
      return undo();
    }
    if (isY || (isZ && mods.shift)) {
      return redo();
    }
  }

  // (v44.0) 'R' key randomization removed — randomization uses Middle-Click / context menu only.

  // XD7 algorithm picker left/right keyboard navigation
  if (overlay_ == OverlayKind::Xd7AlgPicker && (keyCode == 37 || keyCode == 39)) {
    const std::string beforeAlg = model_.exportStateJson();
    int cur = static_cast<int>(std::llround(model_.getNum("xd7", "algorithm", 5.0)));
    int next = (keyCode == 39) ? (cur >= 32 ? 1 : cur + 1) : (cur <= 1 ? 32 : cur - 1);
    model_.setInstrumentParam("xd7", "algorithm", Dsp::ParamVal::fromNumber(next));
    pushUndoSnapshotIfChanged(beforeAlg);
    xd7AlgBank_ = (next > 16) ? 1 : 0;
    dirty_ = true;
    return true;
  }

  if (loopMixEditing_) {
    if (keyCode == 13) { commitLoopMix(); return true; }
    if (keyCode == 8) {
      if (!loopMixBuf_.empty()) loopMixBuf_.pop_back();
      dirty_ = true;
      return true;
    }
    if (utf32Char >= '0' && utf32Char <= '9') {
      if (loopMixBuf_.size() < 3) loopMixBuf_.push_back(static_cast<char>(utf32Char));
      dirty_ = true;
      return true;
    }
  }

  // 1. Inline MOD source Rename input (MACRO / LFO / ENV)
  if (macroDrawerOpen_ && !editingModSourceId_.empty()) {
    if (keyCode == 8) {
      if (!editingMacroBuf_.empty()) editingMacroBuf_.pop_back();
      dirty_ = true;
      return true;
    }
    if (keyCode == 13) {
      const std::string beforeRename = model_.exportStateJson();
      model_.renameModSource(editingModSourceId_, editingMacroBuf_);
      pushUndoSnapshotIfChanged(beforeRename);
      editingModSourceId_.clear();
      editingMacroId_ = 0;
      editingMacroBuf_.clear();
      dirty_ = true;
      return true;
    }
    if (utf32Char >= 32 && utf32Char < 127 && editingMacroBuf_.size() < 20) {
      editingMacroBuf_.push_back(static_cast<char>(utf32Char));
      dirty_ = true;
      return true;
    }
    return false;
  }

  // 2. Rich PPM Value Editor numeric text input (full caret + selection support)
  if (contextMenuOpen_ && contextInputActive_) {
    contextInputCaret_ = std::min(contextInputCaret_, contextInputBuf_.size());
    contextInputSelAnchor_ = std::min(contextInputSelAnchor_, contextInputBuf_.size());
    const bool hasSel = (contextInputCaret_ != contextInputSelAnchor_);
    if (mods.ctrl && !mods.alt &&
        (keyCode == 'A' || keyCode == 'a' || utf32Char == 1 || utf32Char == 'a' || utf32Char == 'A')) {
      contextInputSelAnchor_ = 0;
      contextInputCaret_ = contextInputBuf_.size();
      dirty_ = true;
      return true;
    }
    if (keyCode == 37) { // Left arrow
      if (!mods.shift && hasSel) {
        contextInputCaret_ = std::min(contextInputCaret_, contextInputSelAnchor_);
        contextInputSelAnchor_ = contextInputCaret_;
      } else {
        if (contextInputCaret_ > 0) --contextInputCaret_;
        if (!mods.shift) contextInputSelAnchor_ = contextInputCaret_;
      }
      dirty_ = true;
      return true;
    }
    if (keyCode == 39) { // Right arrow
      if (!mods.shift && hasSel) {
        contextInputCaret_ = std::max(contextInputCaret_, contextInputSelAnchor_);
        contextInputSelAnchor_ = contextInputCaret_;
      } else {
        if (contextInputCaret_ < contextInputBuf_.size()) ++contextInputCaret_;
        if (!mods.shift) contextInputSelAnchor_ = contextInputCaret_;
      }
      dirty_ = true;
      return true;
    }
    if (keyCode == 36) { // Home
      contextInputCaret_ = 0;
      if (!mods.shift) contextInputSelAnchor_ = 0;
      dirty_ = true;
      return true;
    }
    if (keyCode == 35) { // End
      contextInputCaret_ = contextInputBuf_.size();
      if (!mods.shift) contextInputSelAnchor_ = contextInputCaret_;
      dirty_ = true;
      return true;
    }
    if (keyCode == 8) { // Backspace
      if (hasSel) {
        contextInputDeleteSelection();
      } else if (contextInputCaret_ > 0) {
        contextInputBuf_.erase(contextInputCaret_ - 1, 1);
        --contextInputCaret_;
        contextInputSelAnchor_ = contextInputCaret_;
      }
      dirty_ = true;
      return true;
    }
    if (keyCode == 46) { // Delete
      if (hasSel) {
        contextInputDeleteSelection();
      } else if (contextInputCaret_ < contextInputBuf_.size()) {
        contextInputBuf_.erase(contextInputCaret_, 1);
      }
      dirty_ = true;
      return true;
    }
    if (keyCode == 13) {
      commitContextValueInput();
      return true;
    }
    if (!mods.ctrl && !mods.alt && utf32Char >= 32 && utf32Char < 127) {
      const char ch = static_cast<char>(utf32Char);
      const bool valid = (ch >= '0' && ch <= '9') || ch == '.' || ch == ',' || ch == '-' || ch == '+' ||
                         ch == '%' || ch == ' ' || ch == 'h' || ch == 'H' || ch == 'z' || ch == 'Z' ||
                         ch == 'k' || ch == 'K';
      if (valid) {
        contextInputDeleteSelection();
        if (contextInputBuf_.size() < 16) {
          contextInputBuf_.insert(contextInputCaret_, 1, ch);
          ++contextInputCaret_;
          contextInputSelAnchor_ = contextInputCaret_;
        }
        dirty_ = true;
      }
      return true;
    }
    return false;
  }

  // 3. Inline preset name input inside Preset Browser
  if (overlay_ == OverlayKind::PresetBrowser && savingPresetInputActive_) {
    if (keyCode == 8) {
      if (!savePresetNameBuf_.empty()) savePresetNameBuf_.pop_back();
      dirty_ = true;
      return true;
    }
    if (keyCode == 13) {
      if (!savePresetNameBuf_.empty()) {
        model_.saveUserPreset(model_.activeInstrumentId(), savePresetNameBuf_, savePresetCategory_);
        savePresetNameBuf_.clear();
        savingPresetInputActive_ = false;
        dirty_ = true;
      }
      return true;
    }
    if (utf32Char >= 32 && utf32Char < 127 && savePresetNameBuf_.size() < 36) {
      savePresetNameBuf_.push_back(static_cast<char>(utf32Char));
      dirty_ = true;
      return true;
    }
    return false;
  }

  // 3a. Preset browser live search input
  if (overlay_ == OverlayKind::PresetBrowser && presetSearchInputActive_) {
    if (keyCode == 8) {
      if (!presetSearchBuf_.empty()) presetSearchBuf_.pop_back();
      presetTagEditIdx_ = -1;
      presetScrollY_ = 0.0;
      dirty_ = true;
      return true;
    }
    if (keyCode == 13) {
      presetSearchInputActive_ = false;
      dirty_ = true;
      return true;
    }
    if (utf32Char >= 32 && utf32Char < 127 && presetSearchBuf_.size() < 64 && !mods.ctrl && !mods.alt) {
      presetSearchBuf_.push_back(static_cast<char>(utf32Char));
      presetTagEditIdx_ = -1;
      presetScrollY_ = 0.0;
      dirty_ = true;
      return true;
    }
    return false;
  }

  // 4. QWERTY Musical Keyboard Playing (Z–M lower octave, Q–P upper octave; works in all 3 dock modes!)
  if (keyCode != 0 && !mods.ctrl && !mods.alt && overlay_ == OverlayKind::None && !contextMenuOpen_) {
    const int semi = qwertyKeyToSemitone(keyCode);
    if (semi >= 0) {
      if (!heldQwertyNotes_.count(keyCode)) {
        const int midi = std::clamp((kbdOctave_ + 1) * 12 + semi, 0, 127);
        heldQwertyNotes_[keyCode] = midi;
        triggerPreviewNoteOn(midi);
      }
      return true;
    }
  }

  return false;
}

bool UiApp::onKeyUp(int keyCode, Modifiers /*mods*/) {
  auto it = heldQwertyNotes_.find(keyCode);
  if (it != heldQwertyNotes_.end()) {
    const int midi = it->second;
    heldQwertyNotes_.erase(it);
    triggerPreviewNoteOff(midi);
    return true;
  }
  return false;
}

// ============================================================================
// Declarative Widget Registration Helpers
// ============================================================================

void UiApp::drawSectionWithTip(BLContext& ctx,
                               const ResolvedTheme& rt,
                               const RectF& r,
                               const std::string& title,
                               const std::string& circuitTip,
                               uint32_t accentOverride) {
  drawSectionCard(ctx, themes_, rt, r, title, accentOverride);
  if (!title.empty() && !circuitTip.empty()) {
    const RectF hdr{r.x + 2.0, r.y + 1.0, r.w - 4.0, 20.0};
    const std::string hid = "sec." + title + "." + std::to_string(static_cast<int>(r.x)) + "." + std::to_string(static_cast<int>(r.y));
    registerCustomHit(hdr, hid, title, circuitTip, [](double, double, int, Modifiers) {});
  }
}

void UiApp::drawAndRegisterKnob(BLContext& ctx,
                                const ResolvedTheme& rt,
                                const RectF& r,
                                const std::string& canonicalId,
                                const std::string& label,
                                const std::string& tooltipDetail,
                                bool bipolar,
                                uint32_t accentOverride,
                                std::function<std::string(double)> customFmt) {
  const auto* p = model_.findParam(canonicalId);
  const double norm = model_.getCanonicalNormalized(canonicalId);
  const double raw = p ? StudioModel::denormalize(*p, norm).asNumber(0.0) : norm;
  const std::string valTxt = customFmt ? customFmt(raw) : model_.formatParamValue(canonicalId, raw);

  KnobDrawSpec spec;
  spec.rect = r;
  spec.norm = norm;
  spec.bipolar = bipolar;
  spec.label = label;
  spec.valueText = valTxt;
  spec.accent = accentOverride;
  spec.hovered = (hoveredId_ == canonicalId);
  spec.dragging = (activeDragId_ == canonicalId);
  spec.multiSelected = isMultiSelected(canonicalId);
  spec.mod = model_.getModVisualFor(canonicalId);

  drawKnob(ctx, themes_, rt, spec);

  HitItem item;
  item.rect = r;
  item.id = canonicalId;
  item.canonicalId = canonicalId;
  if (tooltipDetail != "-") {
    item.tipTitle = label + "  (" + valTxt + ")";
    item.tipDetail = tooltipDetail.empty() ? tr("Drag · Shift = fine · MMB/R = randomize · DblClick = reset · RMB = editor", "Przeciągnij · Shift = precyzja · ŚPM/R = losuj · Dwuklik = reset · PPM = edytor") : tooltipDetail;
  }
  item.isOverlay = registeringOverlay_;
  item.isNumericParam = true;
  item.verticalDrag = true;
  item.isFader = false;
  item.onDown = [](double, double, int, Modifiers) {};
  hits_.push_back(std::move(item));
}

void UiApp::drawAndRegisterFader(BLContext& ctx,
                                 const ResolvedTheme& rt,
                                 const RectF& r,
                                 const std::string& canonicalId,
                                 const std::string& label,
                                 const std::string& tooltipDetail,
                                 bool vertical,
                                 uint32_t accentOverride,
                                 std::function<std::string(double)> customFmt) {
  const auto* p = model_.findParam(canonicalId);
  const double norm = model_.getCanonicalNormalized(canonicalId);
  const double raw = p ? StudioModel::denormalize(*p, norm).asNumber(0.0) : norm;
  const std::string valTxt = customFmt ? customFmt(raw) : model_.formatParamValue(canonicalId, raw);
  const bool isLogGain = isMixerGainParam(canonicalId);

  FaderDrawSpec spec;
  spec.rect = r;
  spec.norm = isLogGain ? StudioModel::mixerGainToFaderPos(norm * 1.5) : norm;
  spec.vertical = vertical;
  spec.label = label;
  spec.valueText = valTxt;
  spec.accent = accentOverride;
  spec.hovered = (hoveredId_ == canonicalId);
  spec.dragging = (activeDragId_ == canonicalId);
  spec.multiSelected = isMultiSelected(canonicalId);
  spec.mod = model_.getModVisualFor(canonicalId);
  if (isLogGain && spec.mod.active) {
    spec.mod.baseNorm = StudioModel::mixerGainToFaderPos(spec.mod.baseNorm * 1.5);
    spec.mod.minNorm = StudioModel::mixerGainToFaderPos(spec.mod.minNorm * 1.5);
    spec.mod.maxNorm = StudioModel::mixerGainToFaderPos(spec.mod.maxNorm * 1.5);
    spec.mod.currentNorm = StudioModel::mixerGainToFaderPos(spec.mod.currentNorm * 1.5);
  }

  drawFader(ctx, themes_, rt, spec);

  // Compute exact track bounds matching Widgets.cpp::drawFader() pixel-for-pixel for 1:1 cursor tracking!
  double tStart = 0.0;
  double tEnd = 1.0;
  if (vertical) {
    const double valZoneH = spec.showValueAbove ? 15.0 : 0.0;
    const double lblZoneH = (spec.showLabelBelow && !spec.label.empty()) ? 15.0 : 0.0;
    const bool isPbr = (rt.faderStyle == FaderStyle::RecessedPbr3D);
    const bool isConsole = (rt.faderStyle == FaderStyle::VintageConsole);
    const bool isSegVu = (rt.faderStyle == FaderStyle::SegmentedVu);
    const double capH = isPbr ? 16.0 : (isConsole ? 13.0 : (isSegVu ? 5.0 : (rt.faderStyle == FaderStyle::MatteBlock ? 11.0 : 9.0)));
    tStart = r.y + valZoneH + 3.0 + capH * 0.5;
    tEnd = std::max(tStart + 12.0, r.bottom() - lblZoneH - 3.0 - capH * 0.5);
  } else {
    const bool isPbr = (rt.faderStyle == FaderStyle::RecessedPbr3D);
    const double capW = isPbr ? 14.0 : 12.0;
    tStart = r.x + capW * 0.5 + 1.0;
    tEnd = std::max(tStart + 8.0, r.right() - capW * 0.5 - 1.0);
  }

  if (rt.skin) {
    const auto track = rt.skin->faderTrack(spec);
    tStart = track.a;
    tEnd = track.b;
  }

  HitItem item;
  item.rect = r;
  item.id = canonicalId;
  item.canonicalId = canonicalId;
  if (tooltipDetail != "-") {
    item.tipTitle = label + "  (" + valTxt + ")";
    item.tipDetail = tooltipDetail.empty() ? tr("Click or drag 1:1 · Shift = fine · MMB/R = randomize · RMB = editor", "Kliknij lub przeciągnij 1:1 · Shift = precyzja · ŚPM/R = losuj · PPM = edytor") : tooltipDetail;
  }
  item.isOverlay = registeringOverlay_;
  item.isNumericParam = true;
  item.verticalDrag = vertical;
  item.isFader = true;
  item.isLogGainFader = isLogGain;
  item.trackStart = tStart;
  item.trackEnd = tEnd;
  item.onDown = [](double, double, int, Modifiers) {};
  hits_.push_back(std::move(item));
}

void UiApp::drawAndRegisterSwitch(BLContext& ctx,
                                  const ResolvedTheme& rt,
                                  const RectF& r,
                                  const std::string& canonicalId,
                                  const std::string& label,
                                  const std::string& tooltipDetail,
                                  uint32_t activeColor,
                                  const std::string& onText,
                                  const std::string& offText) {
  const bool on = model_.getCanonicalNormalized(canonicalId) >= 0.5;
  SwitchDrawSpec spec;
  spec.rect = r;
  spec.on = on;
  spec.label = label;
  spec.onText = onText;
  spec.offText = offText;
  spec.activeColor = activeColor;
  spec.hovered = (hoveredId_ == canonicalId);

  drawSwitch(ctx, themes_, rt, spec);

  HitItem item;
  item.rect = r;
  item.id = canonicalId;
  item.canonicalId = canonicalId;
  item.tipTitle = label.empty() ? (on ? onText : offText) : (label + ": " + (on ? onText : offText));
  item.tipDetail = tooltipDetail;
  item.isOverlay = registeringOverlay_;
  item.onDown = [this, canonicalId, on](double, double, int btn, Modifiers) {
    if (btn != 0) return;
    model_.setCanonicalNormalized(canonicalId, on ? 0.0 : 1.0);
  };
  hits_.push_back(std::move(item));
}

void UiApp::drawAndRegisterSelector(BLContext& ctx,
                                    const ResolvedTheme& rt,
                                    const RectF& r,
                                    const std::string& canonicalId,
                                    const std::string& label,
                                    const std::vector<DropdownOption>& options,
                                    bool vertical,
                                    const std::string& tooltipDetail,
                                    uint32_t accentOverride,
                                    int columns) {
  if (options.empty()) return;
  const auto* p = model_.findParam(canonicalId);
  int selIdx = 0;
  if (p) {
    const double n = model_.getCanonicalNormalized(canonicalId);
    const Dsp::ParamVal raw = StudioModel::denormalize(*p, n);
    if (p->kind == "enum") {
      const std::string s = raw.asString();
      for (size_t i = 0; i < options.size(); ++i) {
        if (options[i].value == s) { selIdx = static_cast<int>(i); break; }
      }
    } else {
      const int v = static_cast<int>(std::llround(raw.asNumber(0.0)));
      for (size_t i = 0; i < options.size(); ++i) {
        try {
          if (std::stoi(options[i].value) == v) { selIdx = static_cast<int>(i); break; }
        } catch (...) {}
      }
    }
  }

  const double lblH = label.empty() ? 0.0 : 12.0;
  RectF box{r.x + 1.0, r.y + lblH, r.w - 2.0, std::max(16.0, r.h - lblH)};
  const int cols = std::max(1, columns);
  const int nOpts = static_cast<int>(options.size());
  const int rows = (cols > 1) ? ((nOpts + cols - 1) / cols) : (vertical ? nOpts : 1);
  auto indexAtPoint = [box, cols, rows, vertical, nOpts](double px, double py) -> int {
    if (cols > 1) {
      const int c = std::clamp(static_cast<int>(((px - box.x) / std::max(1.0, box.w)) * cols), 0, cols - 1);
      const int rw = std::clamp(static_cast<int>(((py - box.y) / std::max(1.0, box.h)) * rows), 0, rows - 1);
      return std::clamp(rw * cols + c, 0, nOpts - 1);
    }
    if (vertical) return std::clamp(static_cast<int>(((py - box.y) / std::max(1.0, box.h)) * nOpts), 0, nOpts - 1);
    return std::clamp(static_cast<int>(((px - box.x) / std::max(1.0, box.w)) * nOpts), 0, nOpts - 1);
  };
  int hovIdx = -1;
  if (box.contains(mouseX_, mouseY_)) {
    hovIdx = indexAtPoint(mouseX_, mouseY_);
  }

  SelectorDrawSpec spec;
  spec.rect = r;
  spec.label = label;
  spec.selectedIndex = selIdx;
  spec.vertical = vertical;
  spec.columns = cols;
  spec.accent = accentOverride;
  spec.hoveredIndex = hovIdx;
  spec.options.reserve(options.size());
  for (const auto& o : options) spec.options.push_back(o.label);

  drawSelector(ctx, themes_, rt, spec);

  HitItem item;
  item.rect = box;
  item.id = canonicalId;
  item.canonicalId = canonicalId;
  item.tipTitle = label.empty() ? options[static_cast<size_t>(selIdx)].label : (label + ": " + options[static_cast<size_t>(selIdx)].label);
  item.tipDetail = tooltipDetail;
  item.isOverlay = registeringOverlay_;
  item.onDown = [this, canonicalId, options, indexAtPoint](double lx, double ly, int btn, Modifiers) {
    if (btn != 0) return;
    const int idx = indexAtPoint(lx, ly);
    const auto* def = model_.findParam(canonicalId);
    if (!def) return;
    const std::string& val = options[static_cast<size_t>(idx)].value;
    if (def->scope == "instrument") {
      if (def->kind == "enum") model_.setInstrumentParam(def->instrumentId, def->key, Dsp::ParamVal::fromString(val));
      else {
        try { model_.setInstrumentParam(def->instrumentId, def->key, Dsp::ParamVal::fromNumber(std::stod(val))); } catch (...) {}
      }
    } else if (def->scope == "globalFx") {
      model_.setFxParam("global", def->key, Dsp::ParamVal::fromString(val));
    } else if (def->scope == "channelFx") {
      model_.setFxParam(def->instrumentId, def->key, Dsp::ParamVal::fromString(val));
    }
  };
  hits_.push_back(std::move(item));
}

void UiApp::drawAndRegisterDropdown(BLContext& ctx,
                                    const ResolvedTheme& rt,
                                    const RectF& r,
                                    const std::string& canonicalId,
                                    const std::string& label,
                                    const std::vector<DropdownOption>& options,
                                    const std::string& tooltipDetail,
                                    uint32_t accentOverride) {
  const double lblH = label.empty() ? 0.0 : 12.0;
  if (!label.empty()) {
    drawText(ctx, themes_.makeSansFont(8.2f, true), label, r.x + 2.0, r.y + 5.5, r.w - 4.0, rt.colors.dim, TextAlign::Left);
  }
  const RectF box{r.x, r.y + lblH, r.w, std::max(18.0, r.h - lblH)};

  const auto* def = model_.findParam(canonicalId);
  std::string curVal = def ? StudioModel::denormalize(*def, model_.getCanonicalNormalized(canonicalId)).asString() : "";
  // FX-only models need not occupy a legacy host automation slot.
  if (def && def->key == "delayModel" && (def->scope == "globalFx" || def->scope == "channelFx"))
    curVal = model_.getFxStr(def->scope == "globalFx" ? "global" : def->instrumentId, def->key, curVal);
  std::string curLabel = curVal;
  for (const auto& o : options) {
    if (o.value == curVal) { curLabel = o.label; break; }
  }
  drawDropdownTrigger(ctx, themes_, rt, box, curLabel, false, hoveredId_ == canonicalId, accentOverride);

  HitItem item;
  item.rect = box;
  item.id = canonicalId;
  item.canonicalId = canonicalId;
  item.tipTitle = label.empty() ? curLabel : (label + ": " + curLabel);
  item.tipDetail = tooltipDetail;
  item.isOverlay = registeringOverlay_;
  item.onDown = [this, box, options, curVal, canonicalId](double, double, int btn, Modifiers) {
    if (btn != 0) return;
    openDropdown(box, options, curVal, [this, canonicalId](const std::string& picked) {
      const auto* p = model_.findParam(canonicalId);
      if (!p) return;
      if (p->scope == "instrument") {
        if (p->kind == "enum") model_.setInstrumentParam(p->instrumentId, p->key, Dsp::ParamVal::fromString(picked));
        else { try { model_.setInstrumentParam(p->instrumentId, p->key, Dsp::ParamVal::fromNumber(std::stod(picked))); } catch (...) {} }
      } else if (p->scope == "globalFx") {
        model_.setFxParam("global", p->key, Dsp::ParamVal::fromString(picked));
      } else if (p->scope == "channelFx") {
        model_.setFxParam(p->instrumentId, p->key, Dsp::ParamVal::fromString(picked));
      }
    });
  };
  hits_.push_back(std::move(item));
}

void UiApp::drawAndRegisterActionButton(BLContext& ctx,
                                        const ResolvedTheme& rt,
                                        const RectF& r,
                                        const std::string& id,
                                        const std::string& text,
                                        bool active,
                                        uint32_t accent,
                                        const std::string& tipTitle,
                                        const std::string& tipDetail,
                                        std::function<void()> onClick,
                                        float fontSize,
                                        bool mono) {
  ButtonDrawSpec s;
  s.rect = r;
  s.text = text;
  s.active = active;
  s.hovered = (hoveredId_ == id);
  s.accent = accent;
  s.fontSize = fontSize;
  s.mono = mono;
  drawButton(ctx, themes_, rt, s);

  HitItem item;
  item.rect = r;
  item.id = id;
  item.tipTitle = tipTitle;
  item.tipDetail = tipDetail;
  item.isOverlay = registeringOverlay_;
  item.onDown = [cb = std::move(onClick)](double, double, int btn, Modifiers) {
    if (btn == 0 && cb) cb();
  };
  hits_.push_back(std::move(item));
}

void UiApp::registerCustomHit(const RectF& r,
                              const std::string& id,
                              const std::string& tipTitle,
                              const std::string& tipDetail,
                              std::function<void(double, double, int, Modifiers)> onDown,
                              std::function<void(double, double)> onDrag,
                              std::function<void()> onUp,
                              std::function<void()> onDoubleClick,
                              std::function<void(double, double)> onWheel) {
  HitItem item;
  item.rect = r;
  item.id = id;
  item.tipTitle = tipTitle;
  item.tipDetail = tipDetail;
  item.isOverlay = registeringOverlay_;
  item.onDown = std::move(onDown);
  item.onDrag = std::move(onDrag);
  item.onUp = std::move(onUp);
  item.onDoubleClick = std::move(onDoubleClick);
  item.onWheel = std::move(onWheel);
  hits_.push_back(std::move(item));
}

// ============================================================================
// Master Frame Render (Locked 1200x680 Aspect-Ratio Vector Scaling)
// ============================================================================

void UiApp::render(BLImage& target) {
  viewportW_ = std::max(1, target.width());
  viewportH_ = std::max(1, target.height());

  const std::string& instId = model_.activeInstrumentId();
  const ResolvedTheme rt = themes_.resolve(instId);

  // When a crisp pixel theme is active at non-100% scale (75%/85%/125%/150%), render at exact 1:1
  // (1200x718) into our instance-owned offscreen buffer, then copy with pure nearest-neighbor so
  // pixels stretch cleanly with ZERO bilinear blur!
  const int designW = static_cast<int>(kDesignW);
  const double extra = extraH();
  const int designH = static_cast<int>(std::lround(kDesignH + extra));
  const bool usePixelNearestScale =
      rt.pixelNearestFilter && (viewportW_ != designW || viewportH_ != designH);
  if (usePixelNearestScale) {
    if (pixelBackbuf_.width() != designW || pixelBackbuf_.height() != designH) {
      pixelBackbuf_.create(designW, designH, BL_FORMAT_PRGB32);
    }
  }

  BLContext ctx(usePixelNearestScale ? pixelBackbuf_ : target);
  ctx.set_comp_op(BL_COMP_OP_SRC_OVER);

  if (!usePixelNearestScale) {
    const double sx = static_cast<double>(viewportW_) / kDesignW;
    const double sy = static_cast<double>(viewportH_) / (kDesignH + extra);
    ctx.scale(sx, sy);
  }

  hits_.clear();
  registeringOverlay_ = false;

  ForgeNewScope forgeGuard(rt.forgeNew);
  ScopedHardpixelFontMode hpFontGuard(rt.useHardpixelBitmapFont, Bios::active(rt));
  ThemeEngine::SymbolScope symbols(themes_.voltSymbols());
  SkinTone tone(rt.skin ? rt.skin->tone : 0);

  if (extra > 0.0) {
    ctx.set_fill_style(col(rt.colors.panel));
    ctx.fill_rect(0.0, kDesignH, kDesignW, extra);
  }

  // Base background with subtle top-down studio gradient + cached brushed metal / micro-grain
  {
    if (rt.skin) {
      rt.skin->backdrop(ctx, themes_, rt, kDesignW, kDesignH + extra);
    } else if (rt.panelStyle == PanelStyle::Orbit) {
      Orbit::backdrop(ctx, kDesignW, kDesignH + extra, rt.colors.accent);
    } else if (rt.panelStyle == PanelStyle::HardpixelPlate || rt.pbrFinish == PbrFinish::ForgebitHardpixel) {
      // FORGEBIT HI-BIT HARDPIXEL CHASSIS: Seamless Bayer-dithered dark cast-iron structural frame
      BLPattern ironPat(themes_.hardpixelSprites().castIronTile(), BL_EXTEND_MODE_REPEAT);
      ctx.set_fill_style(ironPat);
      ctx.fill_rect(0.0, 0.0, kDesignW, kDesignH);
    } else if (rt.panelStyle == PanelStyle::PixelBios || rt.pbrFinish == PbrFinish::BiosPixelGrid) {
      // BIOS / Pixel-Grid: Pure flat classic BIOS blue background (ZERO gradient, ZERO glow!)
      ctx.set_fill_style(col(rt.colors.panel));
      ctx.fill_rect(0.0, 0.0, kDesignW, kDesignH);
    } else if (rt.panelStyle == PanelStyle::RecessedPbr3D) {
      const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
      const bool isMinimal = (rt.pbrFinish == PbrFinish::MonolithMinimal);
      const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
      BLGradient bgGrad(BLLinearGradientValues(0.0, 0.0, 0.0, kDesignH));
      if (isCryo) {
        bgGrad.add_stop(0.00, col(0xFF0E1D31u));
        bgGrad.add_stop(0.35, col(0xFF0A1525u));
        bgGrad.add_stop(0.85, col(0xFF07101Du));
        bgGrad.add_stop(1.00, col(0xFF050B15u));
      } else if (isGunmetal) {
        bgGrad.add_stop(0.00, col(0xFF47505Eu));
        bgGrad.add_stop(0.25, col(0xFF39414Eu));
        bgGrad.add_stop(0.85, col(0xFF2B323Du));
        bgGrad.add_stop(1.00, col(0xFF20252Eu));
      } else if (isMinimal) {
        bgGrad.add_stop(0.00, col(0xFF22262Fu));
        bgGrad.add_stop(0.35, col(0xFF1B1F27u));
        bgGrad.add_stop(1.00, col(0xFF14171Eu));
      } else {
        bgGrad.add_stop(0.00, col(0xFF272C36u));
        bgGrad.add_stop(0.30, col(0xFF1F242Du));
        bgGrad.add_stop(0.85, col(0xFF171B23u));
        bgGrad.add_stop(1.00, col(0xFF11141Bu));
      }
      ctx.set_fill_style(bgGrad);
      ctx.fill_rect(0.0, 0.0, kDesignW, kDesignH);
      if (isCryo) {
        BLPattern pat(themes_.pbrSprites().cryoFrostTile(), BL_EXTEND_MODE_REPEAT);
        ctx.save();
        ctx.set_global_alpha(0.34);
        ctx.set_fill_style(pat);
        ctx.fill_rect(0.0, 0.0, kDesignW, kDesignH);
        ctx.restore();
      } else {
        drawBrushedMetal(ctx, themes_, {0.0, 0.0, kDesignW, kDesignH}, isGunmetal ? 0.52f : (isMinimal ? 0.24f : 0.44f), isGunmetal);
      }
      BLGradient studioLight(BLRadialGradientValues(kDesignW * 0.5, 40.0, kDesignW * 0.5, 40.0, kDesignW * 0.72));
      studioLight.add_stop(0.0, col(isCryo ? 0x2438E8FFu : (isGunmetal ? 0x26FFFFFFu : ((isMinimal ? 0x10FFFFFFu : 0x16FFFFFFu)))));
      studioLight.add_stop(0.65, col(0x00000000u));
      studioLight.add_stop(1.0, col(0x36000000u));
      ctx.set_fill_style(studioLight);
      ctx.fill_rect(0.0, 0.0, kDesignW, kDesignH);
    } else {
      BLGradient bgGrad(BLLinearGradientValues(0.0, 0.0, 0.0, kDesignH));
      bgGrad.add_stop(0.0, col(ThemeEngine::brighten(rt.colors.bg, 1.08f)));
      bgGrad.add_stop(1.0, col(ThemeEngine::brighten(rt.colors.bg, 0.90f)));
      ctx.set_fill_style(bgGrad);
      ctx.fill_rect(0.0, 0.0, kDesignW, kDesignH);
      drawMicroGrain(ctx, themes_, {0.0, 0.0, kDesignW, kDesignH}, 0.024f);
    }
  }

  // Optional custom background image from User Theme Pack
  if (rt.bgImage && !rt.bgImage->is_empty()) {
    ctx.save();
    ctx.set_global_alpha(0.32);
    ctx.blit_image(BLRect(0.0, 0.0, kDesignW, kDesignH), *rt.bgImage);
    ctx.restore();
  }

  // Vertical layout (FULL=96px 3D keybed / HIDE=26px slim bar on 1200x718 chassis):
  //   0..36             (36px)  TopBar with live Active Instruments (Mute + DSP Power-Off)
  //  36..68             (32px)  Compact Strip (Revision | Preset | Master % [⏻] [🔊] [■])
  //  68..(718-dockH)            Main Stage (622px bottom in FULL, reclaims +70px in HIDE!)
  // (718-dockH)..718            Bottom Dock (Wheels | OCT | PANIC | MULTI | 3D Keybed | MACROS | FULL/HIDE)
  const double dockH = currentDockHeight();
  const double stageBottom = kDesignH - dockH;
  const RectF topBarRect{0.0, 0.0, kDesignW, 36.0};
  const bool hasSide = (themes_.sidebarMode() == SidebarMode::SidePanel);
  const double sideW = hasSide ? 156.0 : 0.0;

  renderTopBar(ctx, rt, topBarRect);

  if (hasSide) {
    renderLeftSidebar(ctx, rt, {0.0, 36.0, sideW, stageBottom - 36.0});
  }

  const RectF stripRect{sideW, 36.0, kDesignW - sideW, 32.0};
  const RectF stageRect{sideW, 68.0, kDesignW - sideW, stageBottom - 68.0};
  const RectF kbdRect{0.0, stageBottom, kDesignW, dockH};

  if (tab_ == WorkspaceTab::Synth) {
    renderCompactStrip(ctx, rt, stripRect);
    renderMainStage(ctx, rt, stageRect);
  } else if (tab_ == WorkspaceTab::FxRack) {
    renderFxRackView(ctx, rt, {sideW, 36.0, kDesignW - sideW, stageBottom - 36.0});
  } else {
    renderMixerView(ctx, rt, {sideW, 36.0, kDesignW - sideW, stageBottom - 36.0});
  }

  renderKeyboardDock(ctx, rt, kbdRect);

  // MULTI floating action strip + E5 translucent blue rectangular marquee box
  if (marqueeActive_) {
    const double mx0 = std::min(marqueeStartX_, marqueeCurX_);
    const double my0 = std::min(marqueeStartY_, marqueeCurY_);
    const double mw = std::abs(marqueeCurX_ - marqueeStartX_);
    const double mh = std::abs(marqueeCurY_ - marqueeStartY_);
    if (mw > 2.0 && mh > 2.0) {
      ctx.set_fill_style(col(0x3338BDF8u));
      ctx.fill_rect(mx0, my0, mw, mh);
      ctx.set_stroke_style(col(0xCC38BDF8u));
      ctx.set_stroke_width(1.2);
      ctx.stroke_rect(mx0 + 0.5, my0 + 0.5, mw - 1.0, mh - 1.0);
    }
  }
  if (multiMode_ || !multiSelected_.empty()) {
    renderMultiActionBar(ctx, rt);
  }

  // Compact foreground MACROS drawer (slides up directly above the bottom MACROS button!)
  if (macroDrawerOpen_) {
    renderMacroDrawer(ctx, rt);
  }
  if (!destPickSource_.empty()) {
    // Outline every control that can receive the pending route.
    ctx.set_stroke_style(col(0xFFFBBF24u));
    ctx.set_stroke_width(1.5);
    for (const auto& h : hits_) {
      if (h.isNumericParam && !h.canonicalId.empty() && !h.isOverlay)
        ctx.stroke_round_rect(h.rect.x, h.rect.y, h.rect.w, h.rect.h, 4.0);
    }
    drawText(ctx, themes_.makeMonoFont(9.2f, true),
             tr("CLICK A CONTROL  -  Esc cancels  -  + DEST again for list",
                "KLIKNIJ REGULATOR  -  Esc anuluje  -  + CEL ponownie = lista"),
             kDesignW * 0.5, 46.0, 600.0, 0xFFFBBF24u, TextAlign::Center);
  }

  // Foreground modal overlays (Picker, Preset Browser, Settings, XD7 4x4, Dropdown, Rich PPM Editor)
  renderOverlays(ctx, rt);
  if (model_.macroCapacityError()) {
    drawAndRegisterActionButton(ctx, rt, {kDesignW / 2 - 210, 44, 420, 30}, "macro.capacity",
        tr("Not enough free macro slots (128 max). Free slots and retry.   [X]",
           "Za mało wolnych makr (limit 128). Zwolnij sloty i spróbuj ponownie.   [X]"),
        true, 0xFFFBBF24u, "", "", [this]() { model_.clearMacroError(); dirty_ = true; }, 9.0f, true);
  }

  // Hover tooltip ("dymek") rendered on top of everything — verified against current frame's hits
  if (tooltipsEnabled_ && topVolHoverInst_.empty() && (hoverTimeSec_ >= 0.75 || forceTooltipVisible_) && activeDragId_.empty() && !hoveredId_.empty()) {
    const auto* curHit = hitTest(mouseX_, mouseY_);
    if (curHit && curHit->id == hoveredId_ && (!curHit->tipTitle.empty() || !curHit->tipDetail.empty())) {
      drawTooltip(ctx, themes_, rt, mouseX_, mouseY_, curHit->tipTitle, curHit->tipDetail);
    } else if (!forceTooltipVisible_) {
      hoveredId_.clear();
      hoveredTipTitle_.clear();
      hoveredTipDetail_.clear();
    }
  }

  ctx.end();
  if (usePixelNearestScale) {
    if (rt.skin && target.width() < pixelBackbuf_.width()) {  // przy zmniejszaniu najbliższy sąsiad gubi kreski liter
      BLContext out(target);
      out.set_comp_op(BL_COMP_OP_SRC_COPY);
      out.set_pattern_quality(BL_PATTERN_QUALITY_BILINEAR);
      out.blit_image(BLRect(0, 0, target.width(), target.height()), pixelBackbuf_);
    } else {
      blitImageNearestCopy(pixelBackbuf_, target);
    }
  }
}

// ============================================================================
// TopBar (36px — Active Playing Pills w/ Mute + DSP Power-Off, BPM Wheel, Settings)
// ============================================================================

void UiApp::renderTopBar(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  BLGradient tbGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  tbGrad.add_stop(0.0, col(ThemeEngine::brighten(rt.colors.header, 1.15f)));
  tbGrad.add_stop(1.0, col(rt.colors.header));
  ctx.set_fill_style(tbGrad);
  ctx.fill_rect(r.x, r.y, r.w, r.h);
  drawMilledGroove(ctx, r.x, r.bottom() - 1.5, r.right());
  if (rt.skin) rt.skin->inset(ctx, rt, r, Skin::Spot::Bar);

  const bool isForgebitBar = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  double x = 10.0;

  // Brand logo (or user pack custom logoImage)
  if (rt.logoImage && !rt.logoImage->is_empty()) {
    ctx.blit_image(BLRect(x, 6.0, 96.0, 24.0), *rt.logoImage);
    x += 104.0;
  } else if (isForgebitBar) {
    // Crisp engraved hardpixel nameplate fitting cleanly before `<` with zero overlap!
    const EnamelRamp brandEnamel = makeIndustrialEnamelRamp(rt.colors.accent);
    drawHardpixelRectBevel(ctx, x - 2.0, 7.0, 82.0, 22.0, 0xFF13171Cu, 0xFF07090Cu, 0xFF3E4652u, 0xFF090B0Eu, false);
    drawHardpixelText(ctx, 10.0f, "VIBEVOLT", x + 5.0, r.cy(), 58.0, brandEnamel.led, 0);
    // Crisp 4x4 square green power LED inside dark bezel
    ctx.set_fill_style(col(0xFF07090Cu));
    ctx.fill_rect(x + 67.0, snapPx(r.cy() - 3.0), 6.0, 6.0);
    ctx.set_fill_style(col(0xFF22C55Eu));
    ctx.fill_rect(x + 68.0, snapPx(r.cy() - 2.0), 4.0, 4.0);
    ctx.set_fill_style(col(0xFFFFFFFFu));
    ctx.fill_rect(x + 68.0, snapPx(r.cy() - 2.0), 1.0, 1.0);
    x += 88.0;
  } else if (rt.skin && rt.useHardpixelBitmapFont) {
    drawHardpixelText(ctx, 10.0f, "VIBEVOLT", x + 8.0, r.cy(), 58.0, rt.colors.accent, 0xFF05080Du);
    ctx.set_fill_style(col(0xFF22C55Eu));
    ctx.fill_rect(x + 67.0, r.cy() - 2.0, 4.0, 4.0);
    x += 88.0;
  } else if (Bios::active(rt)) {
    Bios::box(ctx,{x,7,80,22},rt.colors.lcdBg,rt.colors.border);
    drawHardpixelText(ctx,10,"VIBEVOLT",x+8,r.cy(),52,rt.colors.accent,0);
    ctx.set_fill_style(col(0xff22c55eu));
    ctx.fill_rect(x+63,r.cy()-4,8,8);
    x += 88;
  } else {
    const BLFont brandF = themes_.makeSansFont(13.5f, true);
    drawText(ctx, brandF, "VIBEVOLT", x, r.cy(), 96.0, rt.colors.accent, TextAlign::Left);
    ctx.set_fill_style(col(0xFF22C55Eu));
    ctx.fill_circle(x + 76.0, r.cy(), 3.2);
    x += 88.0;
  }

  // Instrument Picker Pill + Prev/Next (< / >) arrows (when top-retractable)
  const auto* meta = model_.findInstrument(model_.activeInstrumentId());
  if (themes_.sidebarMode() == SidebarMode::TopRetractable && meta) {
    const auto& actCh = model_.channel(meta->id);
    auto stepInstrument = [this](int dir) {
      const auto& insts = model_.instruments();
      if (insts.empty()) return;
      int curIdx = 0;
      for (size_t i = 0; i < insts.size(); ++i) {
        if (insts[i].id == model_.activeInstrumentId()) {
          curIdx = static_cast<int>(i);
          break;
        }
      }
      const int n = static_cast<int>(insts.size());
      const int nextIdx = (curIdx + dir + n) % n;
      model_.setActiveInstrument(insts[static_cast<size_t>(nextIdx)].id);
      if (tab_ == WorkspaceTab::FxRack) setFxMasterMode(false);
      setOverlay(OverlayKind::None);
      dirty_ = true;
    };

    const RectF prevR{x, 5.0, 20.0, 26.0};
    drawAndRegisterActionButton(ctx, rt, prevR, "top.inst.prev", "<", false, rt.colors.accent,
                                tr("Previous Instrument", "Poprzedni instrument"),
                                tr("Switch to previous instrument in rack", "Przełącz na poprzedni instrument w racku"),
                                [stepInstrument]() { stepInstrument(-1); }, 9.5f, true);
    x += 22.0;

    const RectF pickR{x, 5.0, 172.0, 26.0};
    const bool open = (overlay_ == OverlayKind::InstrumentPicker);
    const bool hov = (hoveredId_ == "top.picker");
    if (Bios::active(rt)) {
      Bios::box(ctx,pickR,rt.colors.panel,open || hov ? rt.colors.accent : rt.colors.border);
      ctx.set_fill_style(BLRgba32(actCh.dspEnabled ? meta->accentColor : 0xff55606au));
      ctx.fill_rect(pickR.x+7,pickR.cy()-3,6,6);
    } else if (isForgebitBar) {
      const EnamelRamp pe = makeIndustrialEnamelRamp(actCh.dspEnabled ? meta->accentColor : 0xFF64748Bu);
      drawHardpixelRectBevel(ctx, pickR.x, pickR.y, pickR.w, pickR.h,
                             open ? 0xFF272E38u : (hov ? 0xFF222830u : 0xFF15191Fu),
                             open || hov ? pe.hi : 0xFF47505Cu, 0xFF0C0E12u,
                             !actCh.dspEnabled ? 0xFFEF4444u : (open || hov ? pe.base : 0xFF090B0Eu), false);
      ctx.set_fill_style(col(0xFF07090Cu));
      ctx.fill_rect(snapPx(pickR.x + 8.0), snapPx(pickR.cy() - 3.0), 6.0, 6.0);
      ctx.set_fill_style(col(actCh.dspEnabled ? pe.led : 0xFF525B67u));
      ctx.fill_rect(snapPx(pickR.x + 9.0), snapPx(pickR.cy() - 2.0), 4.0, 4.0);
    } else {
      ctx.set_fill_style(col(open ? 0xFF212736u : (hov ? 0xFF1B202Du : 0xFF131720u)));
      ctx.fill_round_rect(pickR.x, pickR.y, pickR.w, pickR.h, 4.5);
      ctx.set_stroke_style(col(!actCh.dspEnabled ? 0xAAEF4444u : (open || hov ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 180))));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(pickR.x + 0.5, pickR.y + 0.5, pickR.w - 1.0, pickR.h - 1.0, 4.5);
      if (rt.skin) rt.skin->inset(ctx, rt, pickR, Skin::Spot::Pill, open || hov, actCh.dspEnabled ? 0u : 0xFFEF4444u);

      ctx.set_fill_style(col(actCh.dspEnabled ? meta->accentColor : 0xFF64748Bu));
      ctx.fill_circle(pickR.x + 11.0, pickR.cy(), 3.6);
    }
    drawText(ctx, themes_.makeSansFont(10.6f, true), meta->name, pickR.x + 21.0, pickR.cy(), pickR.w - 38.0,
             actCh.dspEnabled ? 0xFFF8FAFCu : 0xFF94A3B8u, TextAlign::Left);
    drawIcon(ctx, IconKind::ChevDown, pickR.right() - 11.0, pickR.cy(), 8.5, open ? rt.colors.accent : rt.colors.dim);

    const std::string tipT = meta->fullBrandModel() + " (" + std::to_string(meta->year) + ") · " + meta->subtitle;
    registerCustomHit(pickR, "top.picker", tipT,
                      meta->circuitTag + (actCh.dspEnabled ? tr(" · Click to switch instrument", " · Kliknij aby zmienić instrument") : tr(" · DSP MODULE POWERED OFF", " · MODUŁ DSP WYŁĄCZONY")),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) setOverlay(overlay_ == OverlayKind::InstrumentPicker ? OverlayKind::None : OverlayKind::InstrumentPicker);
                      });
    x += pickR.w + 2.0;

    const RectF nextR{x, 5.0, 20.0, 26.0};
    drawAndRegisterActionButton(ctx, rt, nextR, "top.inst.next", ">", false, rt.colors.accent,
                                tr("Next Instrument", "Następny instrument"),
                                tr("Switch to next instrument in rack", "Przełącz na następny instrument w racku"),
                                [stepInstrument]() { stepInstrument(+1); }, 9.5f, true);
    x += 28.0;
  }

  // Workspace Tabs: SYNTH | FX RACK | MIXER
  struct TabSpec { WorkspaceTab t; const char* lbl; const char* tip; double w; };
  const TabSpec tabs[3] = {
      {WorkspaceTab::Synth, "SYNTH", tr("Active instrument front panel", "Widok panelu wybranego instrumentu"), 56.0},
      {WorkspaceTab::FxRack, "FX RACK", tr("Global & per-channel FX rack (Drive, Mod, Delay, Reverb, EQ, Comp)", "Globalny i per-kanałowy rack efektów (Drive, Mod, Delay, Reverb, EQ, Comp)"), 66.0},
      {WorkspaceTab::Mixer, "MIXER", tr("Multi-channel mixer, stem outputs & DSP power switches", "Wielokanałowy mikser, wyjścia stem oraz włączniki zasilania DSP"), 58.0},
  };
  for (int i = 0; i < 3; ++i) {
    const RectF tr{x, 6.0, tabs[i].w, 24.0};
    drawAndRegisterActionButton(ctx, rt, tr, std::string("top.tab.") + tabs[i].lbl, tabs[i].lbl,
                                tab_ == tabs[i].t, rt.colors.accent, tabs[i].lbl, tabs[i].tip,
                                [this, t = tabs[i].t]() { setTab(t); }, 9.2f, false);
    x += tabs[i].w + 4.0;
  }

  // RIGHT CLUSTER (Settings, Hover Info [?], BPM pill w/ mouse wheel, Sync-All)
  double rx = r.right() - 10.0;

  // 1. Settings button [⚙ A/B]
  {
    const RectF sr{rx - 48.0, 6.0, 48.0, 24.0};
    const bool open = (overlay_ == OverlayKind::Settings);
    const bool hov = (hoveredId_ == "top.settings");
    const std::string code = (themes_.activeLayoutId().find("dualdeck") != std::string::npos) ? "B" : "A";
    if (Bios::active(rt)) {
      Bios::box(ctx,sr,open ? rt.colors.accent : rt.colors.panel,hov ? rt.colors.accent : rt.colors.border);
      const uint32_t ink = open ? 0xff090c11u : rt.colors.text;
      Bios::icon(ctx,IconKind::Gear,sr.x+15,sr.cy(),2,ink);
      drawText(ctx,themes_.makeMonoFont(9.5f,true),code,sr.x+34,sr.cy(),16,ink,TextAlign::Center);
    } else if (isForgebitBar) {
      const EnamelRamp se = makeIndustrialEnamelRamp(rt.colors.accent);
      if (open) {
        drawHardpixelRectBevel(ctx, sr.x, sr.y + 1.0, sr.w, sr.h, se.base, se.hi, se.dark, 0xFF080A0Du, false);
      } else {
        drawHardpixelRectBevel(ctx, sr.x, sr.y, sr.w, sr.h,
                               hov ? 0xFF343B46u : 0xFF232830u,
                               hov ? 0xFF6A7484u : 0xFF4B5360u,
                               0xFF101318u, 0xFF080A0Du, false);
      }
      drawIcon(ctx, IconKind::Gear, sr.x + 15.0, sr.cy() + (open ? 1.0 : 0.0), 12.0, open ? se.inkOnBase : rt.colors.text);
      drawText(ctx, themes_.makeMonoFont(9.5f, true), code, sr.x + 34.0, sr.cy() + (open ? 1.0 : 0.0), 16.0,
               open ? se.inkOnBase : se.led, TextAlign::Center);
    } else {
      ctx.set_fill_style(col(open ? rt.colors.accent : (hov ? 0xFF252B3Bu : 0xFF171C26u)));
      ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 4.0);
      ctx.set_stroke_style(col(open || hov ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 180)));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0);
      if (rt.skin) rt.skin->inset(ctx, rt, sr, Skin::Spot::Pill, hov, open ? rt.colors.accent : 0u);
      drawIcon(ctx, IconKind::Gear, sr.x + 15.0, sr.cy(), 12.0, open ? 0xFF090C11u : rt.colors.text);
      drawText(ctx, themes_.makeMonoFont(9.5f, true), code, sr.x + 34.0, sr.cy(), 16.0,
               open ? 0xFF090C11u : rt.colors.accent, TextAlign::Center);
    }
    registerCustomHit(sr, "top.settings", std::string(tr("Settings (Theme ", "Ustawienia (Motyw ")) + code + ")",
                      tr("Language ENG/PL, Themes A/B, theme packs, fonts, 1:1 scale, Host Stop Panic", "Język ENG/PL, Motywy A/B, palety, czcionka, skala 1:1, Host Stop Panic"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) setOverlay(overlay_ == OverlayKind::Settings ? OverlayKind::None : OverlayKind::Settings);
                      });
    rx -= 54.0;
  }

  // 2. Standardized Hover Info Blocks toggle [?] (applies to ALL themes; Forgebit styles via drawIconButton)
  {
    const RectF hr{rx - 26.0, 6.0, 26.0, 24.0};
    drawIconButton(ctx, rt, hr, IconKind::Help, tooltipsEnabled_, hoveredId_ == "top.tooltips",
                   rt.colors.accent, tooltipsEnabled_ ? 0xFF090C11u : rt.colors.dim);
    registerCustomHit(hr, "top.tooltips",
                      tooltipsEnabled_ ? tr("Hover Info Blocks: ON", "Podpowiedzi na najechaniu: WŁ")
                                       : tr("Hover Info Blocks: OFF", "Podpowiedzi na najechaniu: WYŁ"),
                      tr("Toggle hover info popups (shown after resting cursor on a control)",
                         "Włącza/wyłącza bloki informacji po dłuższym najechaniu kursorem na element"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn != 0) return;
                        tooltipsEnabled_ = !tooltipsEnabled_;
                        if (!tooltipsEnabled_) {
                          hoverTimeSec_ = 0.0;
                          forceTooltipVisible_ = false;
                        }
                        persistUserConfig();
                        dirty_ = true;
                      });
    rx -= 32.0;
  }

  // 3. Compact DAW BPM pill [● 120] + mouse wheel edit (±1 / Shift ±5) when standalone/manual clock!
  {
    const int synced = model_.countDawSyncedInstruments();
    const int total = StudioModel::sequencerCount();
    char bpmBuf[24]{};
    std::snprintf(bpmBuf, sizeof(bpmBuf), "%.0f", model_.hostBpm());
    const RectF br{rx - 58.0, 6.0, 58.0, 24.0};
    const bool hov = (hoveredId_ == "top.dawbpm");
    const uint32_t syncLed = (synced == total ? 0xFF22C55Eu : (synced > 0 ? 0xFFF59E0Bu : 0xFF475569u));
    if (Bios::active(rt)) {
      Bios::box(ctx,br,rt.colors.lcdBg,hov ? rt.colors.accent : rt.colors.border);
      ctx.set_fill_style(BLRgba32(syncLed));
      ctx.fill_rect(br.x+8,br.cy()-3,6,6);
    } else if (isForgebitBar) {
      drawHardpixelRectBevel(ctx, br.x, br.y, br.w, br.h,
                             hov ? 0xFF262D37u : 0xFF15191Fu,
                             0xFF47505Cu, 0xFF0C0E12u,
                             synced == total ? 0xFF22C55Eu : (synced > 0 ? 0xFFF59E0Bu : 0xFF090B0Eu), false);
      ctx.set_fill_style(col(0xFF07090Cu));
      ctx.fill_rect(snapPx(br.x + 8.0), snapPx(br.cy() - 3.0), 6.0, 6.0);
      ctx.set_fill_style(col(syncLed));
      ctx.fill_rect(snapPx(br.x + 9.0), snapPx(br.cy() - 2.0), 4.0, 4.0);
    } else {
      ctx.set_fill_style(col(hov ? 0xFF222836u : 0xFF12161Eu));
      ctx.fill_round_rect(br.x, br.y, br.w, br.h, 4.0);
      ctx.set_stroke_style(col(synced == total ? 0xFF22C55Eu : (synced > 0 ? 0xFFF59E0Bu : ThemeEngine::withAlpha(rt.colors.border, 150))));
      ctx.set_stroke_width(0.95);
      ctx.stroke_round_rect(br.x + 0.5, br.y + 0.5, br.w - 1.0, br.h - 1.0, 4.0);
      if (rt.skin) rt.skin->inset(ctx, rt, br, Skin::Spot::Pill, hov);
      ctx.set_fill_style(col(syncLed));
      ctx.fill_circle(br.x + 11.0, br.cy(), 3.2);
    }
    drawText(ctx, themes_.makeMonoFont(10.0f, true), bpmBuf, br.x + 18.0 + (br.w - 22.0) * 0.5, br.cy(), br.w - 22.0,
             rt.colors.text, TextAlign::Center);
    const std::string bpmTip = std::string(tr("Click: toggle DAW Sync (", "Kliknij: przełącz DAW Sync (")) +
        std::to_string(synced) + "/" + std::to_string(total) + ")" +
        (model_.hasHostClock() ? "" : tr(" · Mouse wheel: adjust BPM", " · Kółko myszy: zmień BPM"));
    registerCustomHit(br, "top.dawbpm", std::string(tr("Tempo: ", "Tempo: ")) + bpmBuf + " BPM", bpmTip,
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) model_.toggleDawSyncAll();
                      },
                      nullptr, nullptr, nullptr,
                      [this](double, double dy) {
                        if (!model_.hasHostClock()) {
                          const double step = (dy > 0.0) ? 1.0 : -1.0;
                          model_.setManualBpm(model_.hostBpm() + step);
                        }
                      });
    rx -= 64.0;
  }

  // 4. Compact Sync-All BPM icon [⇄]
  {
    const RectF syr{rx - 26.0, 6.0, 26.0, 24.0};
    drawIconButton(ctx, rt, syr, IconKind::Sync, false, hoveredId_ == "top.syncall",
                   rt.colors.accent, hoveredId_ == "top.syncall" ? rt.colors.accent : rt.colors.dim);
    registerCustomHit(syr, "top.syncall", tr("Sync BPM (SYNC→CUR)", "Synchronizuj BPM (SYNC→CUR)"),
                      tr("Copy tempo without moving playheads", "Kopiuj tempo bez zmiany kroku"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) model_.syncAllBpmToActive();
                      });
    rx -= 30.0;
  }

  {
    const RectF step{rx-26.0,6.0,26.0,24.0};
    const bool hover = hoveredId_=="top.syncstep";
    drawIconButton(ctx,rt,step,IconKind::SyncStep,false,hover,rt.colors.accent,
                   hover ? rt.colors.accent : rt.colors.text);
    registerCustomHit(step,"top.syncstep",tr("SYNC STEP","SYNC STEP · Wyrównaj krok"),
                      tr("Align playing sequencers to the current tempo and step. DAW takes priority. Swing is kept.",
                         "Wyrównaj tempo i krok grających sekwencerów. DAW ma pierwszeństwo. Swing pozostaje."),
                      [this](double,double,int btn,Modifiers) {
                        if (btn==0) model_.syncAllBpmToActive(true);
                      });
    rx -= 30.0;
  }

  // MIDDLE ZONE: Active Playing Instruments Pills Bar (with horizontal scrollbar + drag-to-scroll)
  const double midStart = x + 6.0;
  double midEnd = rx - 4.0;

  // Count unloaded (IDLE) DSP modules calmly without red Power alarm
  int dspOffCount = 0;
  for (const auto& ch : model_.channels()) {
    if (!ch.id.empty() && !ch.dspEnabled) ++dspOffCount;
  }
  if (dspOffCount > 0 && midEnd - midStart >= 82.0) {
    const RectF offBadge{midEnd - 76.0, 7.0, 76.0, 22.0};
    const bool hov = (hoveredId_ == "top.dspoff");
    if (isForgebitBar) {
      drawHardpixelRectBevel(ctx, offBadge.x, offBadge.y, offBadge.w, offBadge.h,
                             hov ? 0xFF262D37u : 0xFF161A20u,
                             0xFF47505Cu, 0xFF0C0E12u, 0xFF090B0Eu, false);
    } else {
      ctx.set_fill_style(col(hov ? 0xFF1F2430u : 0xFF141820u));
      ctx.fill_round_rect(offBadge.x, offBadge.y, offBadge.w, offBadge.h, 3.5);
      ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 165)));
      ctx.set_stroke_width(0.9);
      ctx.stroke_round_rect(offBadge.x + 0.5, offBadge.y + 0.5, offBadge.w - 1.0, offBadge.h - 1.0, 3.5);
    }
    drawText(ctx, themes_.makeMonoFont(8.2f, true), std::to_string(dspOffCount) + " IDLE",
             offBadge.cx(), offBadge.cy(), offBadge.w - 8.0, rt.colors.dim, TextAlign::Center);
    registerCustomHit(offBadge, "top.dspoff", std::string(tr("Unloaded DSP modules (", "Wyładowane moduły DSP (")) + std::to_string(dspOffCount) + ")",
                      tr("Modules in 0% CPU IDLE state (auto-wake on note, pad, sequencer or edit)",
                         "Moduły w stanie IDLE 0% CPU (budzą się automatycznie przy nucie, padzie, sekwencerze lub edycji)"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) setTab(WorkspaceTab::Mixer);
                      });
    midEnd -= 82.0;
  }

  // Collect all currently active/playing instruments
  std::vector<const InstrumentMeta*> playingInsts;
  for (const auto& im : model_.instruments()) {
    if (isInstrumentPlayingNow(im.id)) {
      playingInsts.push_back(&im);
    }
  }

  const double availW = std::max(0.0, midEnd - midStart);
  const double pillGap = 5.0;
  double totalPillsW = 0.0;
  for (size_t i = 0; i < playingInsts.size(); ++i) {
    const auto* im = playingInsts[i];
    const bool hasSeq = (im->id == "v303" || im->id == "shlol" || im->id == "d808" || im->id == "d909" ||
                         im->id == "leandrum" || im->id == "vdsv");
    totalPillsW += (hasSeq ? 122.0 : 104.0) + (i + 1 < playingInsts.size() ? pillGap : 0.0);
  }
  const double maxScroll = std::max(0.0, totalPillsW - availW);
  topBarScrollX_ = std::clamp(topBarScrollX_, 0.0, maxScroll);

  // Background drag-to-scroll + wheel-to-scroll hit zone (registered BEFORE pills so pill buttons take priority!)
  if (maxScroll > 0.5 && availW > 20.0) {
    const RectF dragZone{midStart, 2.0, availW, 30.0};
    registerCustomHit(dragZone, "top.pills.drag",
                      tr("Active Instruments Bar", "Pasek aktywnych instrumentów"),
                      tr("Drag empty space or scroll mouse wheel to pan active instruments",
                         "Przeciągnij puste miejsce lub użyj kółka myszy, aby przewinąć aktywne instrumenty"),
                      [this](double mx, double, int btn, Modifiers) {
                        if (btn == 0) {
                          topBarDragStartX_ = mx;
                          topBarDragStartScroll_ = topBarScrollX_;
                        }
                      },
                      [this, maxScroll](double mx, double) {
                        topBarScrollX_ = std::clamp(topBarDragStartScroll_ - (mx - topBarDragStartX_), 0.0, maxScroll);
                        dirty_ = true;
                      },
                      nullptr, nullptr,
                      [this, maxScroll](double, double dy) {
                        topBarScrollX_ = std::clamp(topBarScrollX_ - dy * 28.0, 0.0, maxScroll);
                        dirty_ = true;
                      });
  }

  // Render clipped active instrument pills
  ctx.save();
  ctx.clip_to_rect(midStart, 0.0, availW, 36.0);
  double px = midStart - topBarScrollX_;
  for (const auto* im : playingInsts) {
    const bool hasSeq = (im->id == "v303" || im->id == "shlol" || im->id == "d808" || im->id == "d909" ||
                         im->id == "leandrum" || im->id == "vdsv");
    const double pillW = hasSeq ? 122.0 : 104.0;
    const RectF pr{px, maxScroll > 0.5 ? 4.0 : 6.0, pillW, maxScroll > 0.5 ? 23.0 : 24.0};
    px += pillW + pillGap;
    if (pr.right() < midStart || pr.x > midEnd) continue;

    const auto& ch = model_.channel(im->id);
    const bool isCur = (im->id == model_.activeInstrumentId() && tab_ == WorkspaceTab::Synth);

      if (Bios::active(rt)) {
        Bios::box(ctx,pr,isCur ? ThemeEngine::blendColor(rt.colors.panel,im->accentColor,.2f) : rt.colors.panel,
                  ch.outputEnabled ? im->accentColor : rt.colors.border);
    } else if (isForgebitBar) {
      const EnamelRamp pe = makeIndustrialEnamelRamp(im->accentColor);
      const uint32_t pillFill = isCur ? pe.dark : 0xFF1A1F26u;
      const uint32_t pillBorder = ch.outputEnabled ? pe.base : 0xFF3E4652u;
      drawHardpixelRectBevel(ctx, pr.x, pr.y, pr.w, pr.h,
                             pillFill,
                             ch.outputEnabled ? pe.hi : 0xFF4B5360u,
                             0xFF0C0E12u,
                             pillBorder, false);
    } else {
      ctx.set_fill_style(col(isCur ? ThemeEngine::withAlpha(im->accentColor, 48) : 0xFF151B27u));
      ctx.fill_round_rect(pr.x, pr.y, pr.w, pr.h, 4.5);
      ctx.set_stroke_style(col(ch.outputEnabled ? ThemeEngine::withAlpha(im->accentColor, 185) : 0x6664748Bu));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(pr.x + 0.5, pr.y + 0.5, pr.w - 1.0, pr.h - 1.0, 4.5);
    }

    auto clipHit = [&](const RectF& hr) -> RectF {
      const double x0 = std::max(hr.x, midStart);
      const double x1 = std::min(hr.right(), midEnd);
      return (x1 > x0) ? RectF{x0, hr.y, x1 - x0, hr.h} : RectF{};
    };

    // Live activity pulse dot + short model label (hover reveals Brand · Model!)
    const double btnZoneW = hasSeq ? 60.0 : 40.0;
    const RectF lblR{pr.x, pr.y, pr.w - btnZoneW, pr.h};
    if (isForgebitBar || Bios::active(rt)) {
      ctx.set_fill_style(col(0xFF07090Cu));
      ctx.fill_rect(snapPx(pr.x + 6.0), snapPx(pr.cy() - 3.0), 6.0, 6.0);
      ctx.set_fill_style(col(ch.outputEnabled ? 0xFF4ADE80u : 0xFF525B67u));
      ctx.fill_rect(snapPx(pr.x + 7.0), snapPx(pr.cy() - 2.0), 4.0, 4.0);
    } else {
      ctx.set_fill_style(col(ch.outputEnabled ? 0xFF4ADE80u : 0xFF64748Bu));
      ctx.fill_circle(pr.x + 9.0, pr.cy(), 3.0);
    }
    drawText(ctx, themes_.makeMonoFont(8.2f, true), shortInstrumentLabel(im->id), pr.x + 16.0, pr.cy(),
             lblR.w - 18.0, ch.outputEnabled ? 0xFFF8FAFCu : 0xFF94A3B8u, TextAlign::Left);
    if (const RectF cLbl = clipHit(lblR); cLbl.w > 2.0) {
      registerCustomHit(cLbl, "top.play.go." + im->id, im->fullBrandModel() + tr(" (ACTIVE)", " (AKTYWNY)"),
                        tr("Click to select this instrument in current view", "Kliknij aby wybrać ten instrument w bieżącym widoku"),
                        [this, id = im->id](double, double, int btn, Modifiers) {
                          if (btn == 0) {
                            model_.setActiveInstrument(id);
                            if (tab_ == WorkspaceTab::FxRack) setFxMasterMode(false);
                            dirty_ = true;
                          }
                        });
    }

    // Sequencer Pause / Play toggle (crisp vector Pause/Play icons)
    if (hasSeq) {
      const bool seqOn = model_.getBool(im->id, "seqPlaying", false);
      const RectF seqR{pr.right() - 60.0, pr.y + 2.0, 18.0, pr.h - 4.0};
      drawIconButton(ctx, rt, seqR, seqOn ? IconKind::Pause : IconKind::Play,
                     false, hoveredId_ == "top.play.seq." + im->id,
                     seqOn ? 0xFF1A2820u : 0xFF161C28u,
                     seqOn ? 0xFFFBBF24u : 0xFF4ADE80u, 3.0f);
      if (const RectF cSeq = clipHit(seqR); cSeq.w > 2.0) {
        registerCustomHit(cSeq, "top.play.seq." + im->id, "", "",
                          [this, id = im->id, seqOn](double, double, int btn, Modifiers) {
                            if (btn == 0) {
                              model_.setInstrumentParam(id, "seqPlaying", Dsp::ParamVal::fromBool(!seqOn));
                              dirty_ = true;
                            }
                          });
      }
    }

    // Clean Mute toggle [🔊/🔇] + Hover Channel Volume Fader Popover (controls mixer.<id>.gain)
    const RectF mutR{pr.right() - 40.0, pr.y + 2.0, 18.0, pr.h - 4.0};
    const bool mutHov = (hoveredId_ == "top.play.mute." + im->id) || (topVolHoverInst_ == im->id);
    drawIconButton(ctx, rt, mutR, ch.outputEnabled ? IconKind::SpeakerOn : IconKind::SpeakerOff,
                   false, mutHov,
                   0xFF0E4434u, ch.outputEnabled ? 0xFF34D399u : 0xFF64748Bu, 3.0f);
    if (const RectF cMut = clipHit(mutR); cMut.w > 2.0) {
      if (hoveredId_ == "top.play.mute." + im->id) {
        topVolHoverInst_ = im->id;
        topVolAnchor_ = cMut;
      } else if (topVolHoverInst_ == im->id) {
        topVolAnchor_ = cMut;
      }
      registerCustomHit(cMut, "top.play.mute." + im->id, "", "",
                        [this, id = im->id, en = ch.outputEnabled](double, double, int btn, Modifiers) {
                          if (btn == 0) model_.setChannelOutput(id, !en);
                        },
                        nullptr, nullptr, nullptr,
                        [this, id = im->id](double, double dy) {
                          const std::string cid = "mixer." + id + ".gain";
                          const double cur = model_.getCanonicalNormalized(cid);
                          model_.setCanonicalNormalized(cid, std::clamp(cur + (dy > 0.0 ? 0.04 : -0.04), 0.0, 1.0));
                          dirty_ = true;
                        });
    }

    // Clean crisp square Stop icon
    const RectF stpR{pr.right() - 20.0, pr.y + 2.0, 18.0, pr.h - 4.0};
    drawIconButton(ctx, rt, stpR, IconKind::Stop, false, hoveredId_ == "top.play.stp." + im->id,
                   0xFF7F1D1Du, hoveredId_ == "top.play.stp." + im->id ? 0xFFFCA5A5u : 0xFFF87171u, 3.0f);
    if (const RectF cStp = clipHit(stpR); cStp.w > 2.0) {
      registerCustomHit(cStp, "top.play.stp." + im->id, "", "",
                        [this, id = im->id](double, double, int btn, Modifiers) {
                          if (btn == 0) model_.stopInstrument(id);
                        });
    }
  }
  ctx.restore();

  // Horizontal scrollbar under active instrument pills when overflowing
  if (maxScroll > 0.5 && availW > 24.0) {
    const RectF sbTrack{midStart, 30.0, availW, 4.0};
    ctx.set_fill_style(col(0xFF141822u));
    ctx.fill_round_rect(sbTrack.x, sbTrack.y, sbTrack.w, sbTrack.h, 2.0);
    const double thumbW = std::max(28.0, availW * (availW / totalPillsW));
    const double thumbX = sbTrack.x + (topBarScrollX_ / maxScroll) * (sbTrack.w - thumbW);
    const bool sbHov = (hoveredId_ == "top.pills.sb");
    ctx.set_fill_style(col(sbHov ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.accent, 165)));
    ctx.fill_round_rect(thumbX, sbTrack.y, thumbW, sbTrack.h, 2.0);
    registerCustomHit({sbTrack.x, 28.0, sbTrack.w, 8.0}, "top.pills.sb",
                      tr("Scroll active instruments", "Przewiń aktywne instrumenty"),
                      tr("Drag scrollbar to view more active instruments", "Przeciągnij suwak, aby zobaczyć więcej aktywnych instrumentów"),
                      [this, sbTrack, thumbW, maxScroll](double mx, double, int btn, Modifiers) {
                        if (btn == 0) {
                          const double t = std::clamp((mx - sbTrack.x - thumbW * 0.5) / std::max(1.0, sbTrack.w - thumbW), 0.0, 1.0);
                          topBarScrollX_ = t * maxScroll;
                          dirty_ = true;
                        }
                      },
                      [this, sbTrack, thumbW, maxScroll](double mx, double) {
                        const double t = std::clamp((mx - sbTrack.x - thumbW * 0.5) / std::max(1.0, sbTrack.w - thumbW), 0.0, 1.0);
                        topBarScrollX_ = t * maxScroll;
                        dirty_ = true;
                      });
  }
}

// ============================================================================
// Optional Left Instrument Sidebar (when sidebarMode == SidePanel)
// ============================================================================

// MIDI PIN: the stacked plates stay recognizable even at sidebar size.
static void drawLayerGlyph(BLContext& ctx, const ResolvedTheme& rt, const RectF& r,
                           bool on, bool hover, uint32_t accent) {
  const double x = std::round(r.cx()), y = std::round(r.cy());
  const auto ink = col(hover ? 0xFFFFFFFFu : on ? accent : 0xFF98A6B6u);
  ctx.set_fill_style(ink);
  if (rt.pbrFinish == PbrFinish::ForgebitHardpixel) {
    for (int i = -6; i <= 6; ++i) {
      const int dy = std::abs(i)/2;
      ctx.fill_rect(x+i,y-6+dy,1,on ? 7-2*dy : 1);
      for (int j=0; j<3; ++j) ctx.fill_rect(x+i,y+3*j-dy,1,1);
    }
    return;
  }
  ctx.set_stroke_style(ink);
  ctx.set_stroke_width(on ? 1.65 : 1.25);
  for (int i=0; i<3; ++i) {
    BLPath p;
    p.move_to(x-6,y-3+i*3);
    p.line_to(x,y+i*3);
    p.line_to(x+6,y-3+i*3);
    if (!i) { p.line_to(x,y-6); p.close(); if (on) ctx.fill_path(p); }
    ctx.stroke_path(p);
  }
}

void UiApp::renderLeftSidebar(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  ctx.set_fill_style(col(0xFF0C0E14u));
  ctx.fill_rect(r.x, r.y, r.w, r.h);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 150)));
  ctx.set_stroke_width(1.0);
  ctx.stroke_line(r.right() - 0.5, r.y, r.right() - 0.5, r.bottom());

  const auto& insts = model_.instruments();
  const double rowH = (r.h - 12.0) / std::max<size_t>(1, insts.size());
  for (size_t i = 0; i < insts.size(); ++i) {
    const auto& im = insts[i];
    const RectF rr{r.x + 5.0, r.y + 6.0 + i * rowH, r.w - 10.0, rowH - 3.0};
    const bool active = (im.id == model_.activeInstrumentId());
    const bool hov = (hoveredId_ == "side." + im.id);
    const auto& ch = model_.channel(im.id);
    const bool playing = isInstrumentPlayingNow(im.id);

    ctx.set_fill_style(col(!ch.dspEnabled ? 0xFF0D0F16u
                                          : (active ? ThemeEngine::withAlpha(im.accentColor, 46)
                                                    : (hov ? 0xFF191E2Au : 0xFF11151Eu))));
    ctx.fill_round_rect(rr.x, rr.y, rr.w, rr.h, 4.0);
    ctx.set_stroke_style(col(!ch.dspEnabled ? ThemeEngine::withAlpha(rt.colors.border, 95)
                                            : (active ? im.accentColor : ThemeEngine::withAlpha(rt.colors.border, 90))));
    ctx.set_stroke_width(active ? 1.2 : 0.75);
    ctx.stroke_round_rect(rr.x + 0.5, rr.y + 0.5, rr.w - 1.0, rr.h - 1.0, 4.0);

    // Accent / live activity indicator dot
    ctx.set_fill_style(col(!ch.dspEnabled ? 0xFF475569u : (playing ? 0xFF4ADE80u : im.accentColor)));
    ctx.fill_circle(rr.x + 9.0, rr.cy(), playing ? 3.4 : 2.8);

    const auto fxBadges = activeChannelFxBadges(im.id);
    const bool hasFx = !fxBadges.empty();
    drawText(ctx, themes_.makeSansFont(hasFx ? 8.8f : 9.4f, active), im.name, rr.x + 17.0,
             hasFx ? (rr.y + 8.5) : rr.cy(), rr.w - 58.0,
             !ch.dspEnabled ? 0xFF64748Bu : (active ? 0xFFFFFFFFu : rt.colors.text), TextAlign::Left);
    if (hasFx) {
      double fxX = rr.x + 17.0;
      const double fxY = rr.y + rr.h - 10.5;
      const double fxMaxR = rr.right() - (im.category == "drum" ? 26.0 : 45.0);
      double fxNeed = -2.0;
      for (const auto& fb : fxBadges) fxNeed += (fb.label[2] == '\0' ? 13.0 : 16.5) + 2.0;
      const double fxFit = std::min(1.0, (fxMaxR - fxX) / fxNeed);
      for (const auto& fb : fxBadges) {
        const double pw = ((fb.label[2] == '\0') ? 13.0 : 16.5) * fxFit;
        ctx.set_fill_style(col(ThemeEngine::withAlpha(fb.color, 44)));
        ctx.fill_round_rect(fxX, fxY, pw, 9.0, 2.0);
        ctx.set_stroke_style(col(ThemeEngine::withAlpha(fb.color, 185)));
        ctx.set_stroke_width(0.65);
        ctx.stroke_round_rect(fxX + 0.3, fxY + 0.3, pw - 0.6, 8.4, 2.0);
        drawText(ctx, themes_.makeMonoFont(5.8f, true), fb.label, fxX + pw * 0.5, fxY + 4.5, pw - 1.0,
                 fb.color, TextAlign::Center);
        fxX += pw + 2.0 * fxFit;
      }
    }

    // Compact Mute icon (silent modules auto-sleep at 0% CPU automatically)
    const RectF mr{rr.right() - 22.0, rr.cy() - 9.0, 18.0, 18.0};
    drawIcon(ctx, ch.outputEnabled ? IconKind::SpeakerOn : IconKind::SpeakerOff, mr.cx(), mr.cy(), 9.5,
             ch.outputEnabled ? 0xFF22C55Eu : 0xFF64748Bu);

    std::string sideDetail = im.circuitTag;
    if (hasFx) {
      sideDetail += " · FX: ";
      for (size_t fi = 0; fi < fxBadges.size(); ++fi) {
        if (fi > 0) sideDetail += ", ";
        sideDetail += fxBadges[fi].fullName;
      }
    }
    registerCustomHit(RectF{rr.x, rr.y, rr.w - (im.category == "drum" ? 25.0 : 44.0), rr.h}, "side." + im.id,
                      im.fullBrandModel() + " (" + std::to_string(im.year) + ") · " + im.subtitle,
                      sideDetail,
                      [this, id = im.id](double, double, int btn, Modifiers) {
                        if (btn == 0) {
                          model_.setActiveInstrument(id);
                          if (tab_ == WorkspaceTab::FxRack) {
                            setFxMasterMode(false);
                          }
                          dirty_ = true;
                        }
                      });
    if (im.category != "drum") {
      const RectF pin{rr.right() - 43, rr.cy() - 9, 18, 18};
      const bool on = model_.channel(im.id).midiPin;
      const auto key = "layer." + im.id;
      drawLayerGlyph(ctx, rt, pin, on, hoveredId_ == key, im.accentColor);
      registerCustomHit(pin, key, "LAYER",
          tr("Play MIDI notes alongside the selected instrument. Click to toggle.",
             "Graj nuty MIDI razem z wybranym instrumentem. Kliknij, aby przełączyć."),
          [this, id = im.id, on](double, double, int btn, Modifiers) {
            if (btn == 0) { pushUndoSnapshot(); model_.setMidiPin(id, !on); dirty_ = true; }
          });
    }
    registerCustomHit(mr, "side.mute." + im.id, im.fullBrandModel() + (ch.outputEnabled ? tr(" — Output ON", " — Wyjście WŁ") : tr(" — Muted", " — Wyciszony")),
                      tr("Click to mute/unmute channel", "Kliknij aby włączyć/wyciszyć kanał"),
                      [this, id = im.id, en = ch.outputEnabled](double, double, int btn, Modifiers) {
                        if (btn == 0) model_.setChannelOutput(id, !en);
                      });
  }
}

// ============================================================================
// Ultra-Clean 32px Compact Strip (Revision | Preset | DSP Power | Master % [🔊] [■])
// ============================================================================

void UiApp::renderCompactStrip(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  ctx.set_fill_style(col(0xFF10131Bu));
  ctx.fill_rect(r.x, r.y, r.w, r.h);

  const std::string& instId = model_.activeInstrumentId();
  const auto* meta = model_.findInstrument(instId);
  if (!meta) return;
  const auto& ch = model_.channel(instId);

  // Signature instrument accent hairline separating strip from hardware faceplate
  ctx.set_fill_style(col(ch.dspEnabled ? rt.colors.accent : 0xFF475569u));
  ctx.fill_rect(r.x,r.bottom()-2,r.w,2);
  if (rt.skin) rt.skin->inset(ctx, rt, r, Skin::Spot::Bar);


  double x = r.x + 10.0;
  const double cy = r.cy() - 1.0;

  // 1. Hardware Revision dropdown
  if (!meta->revisions.empty()) {
    const std::string curRev = model_.getStr(instId, "revision", meta->revisions[0].id);
    std::string revLabel = meta->revisions[0].label;
    std::string revNote = trDyn(meta->revisions[0].note);
    std::vector<DropdownOption> opts;
    for (const auto& rv : meta->revisions) {
      opts.push_back({rv.id, rv.label, trDyn(rv.note), false});
      if (rv.id == curRev) { revLabel = rv.label; revNote = trDyn(rv.note); }
    }
    const RectF rr{x, cy - 11.0, 180.0, 22.0};
    drawDropdownTrigger(ctx, themes_, rt, rr, revLabel, false, hoveredId_ == "strip.rev", rt.colors.accent);
    registerCustomHit(rr, "strip.rev", std::string(tr("Circuit revision: ", "Rewizja układu: ")) + revLabel, revNote,
                      [this, rr, opts, curRev, instId](double, double, int btn, Modifiers) {
                        if (btn != 0) return;
                        openDropdown(rr, opts, curRev, [this, instId](const std::string& picked) {
                          model_.setInstrumentParam(instId, "revision", Dsp::ParamVal::fromString(picked));
                        });
                      });
    x += rr.w + 7.0;
  }

  // 2. Preset stepper [<] [Preset Name v] [>] + [Save]
  const auto& presets = model_.presetsFor(instId);
  const int curIdx = model_.activePresetIndex(instId);
  const std::string pName = (curIdx >= 0 && curIdx < static_cast<int>(presets.size()))
                                ? presets[static_cast<size_t>(curIdx)].name
                                : "Init";

  const RectF prevR{x, cy - 11.0, 22.0, 22.0};
  drawIconButton(ctx, rt, prevR, IconKind::ChevLeft, false, hoveredId_ == "strip.prev", rt.colors.accent, rt.colors.text);
  registerCustomHit(prevR, "strip.prev", tr("Previous preset", "Poprzedni preset"), "", [this, instId](double, double, int btn, Modifiers) {
    if (btn == 0) { pushUndoSnapshot(); model_.stepPreset(instId, -1); }
  });
  x += 25.0;

  const RectF nameR{x, cy - 11.0, 218.0, 22.0};
  const bool pbOpen = (overlay_ == OverlayKind::PresetBrowser);
  drawDropdownTrigger(ctx, themes_, rt, nameR, pName, pbOpen, hoveredId_ == "strip.preset", rt.colors.accent, true);
  registerCustomHit(nameR, "strip.preset", "Preset: " + pName,
                    std::string(tr("Click to browse (", "Kliknij aby przeglądać (")) + std::to_string(presets.size()) + std::string(tr(" presets), save or export .vgpreset", " presetów), zapisać lub eksportować .vgpreset")),
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) setOverlay(overlay_ == OverlayKind::PresetBrowser ? OverlayKind::None : OverlayKind::PresetBrowser);
                    });
  x += nameR.w + 3.0;

  const RectF nextR{x, cy - 11.0, 22.0, 22.0};
  drawIconButton(ctx, rt, nextR, IconKind::ChevRight, false, hoveredId_ == "strip.next", rt.colors.accent, rt.colors.text);
  registerCustomHit(nextR, "strip.next", tr("Next preset", "Następny preset"), "", [this, instId](double, double, int btn, Modifiers) {
    if (btn == 0) { pushUndoSnapshot(); model_.stepPreset(instId, +1); }
  });
  x += 26.0;

  const std::string cntTxt = std::to_string(presets.size());
  const RectF saveR{x, cy - 11.0, 24.0, 22.0};
  drawIconButton(ctx, rt, saveR, IconKind::Save, false, hoveredId_ == "strip.save", rt.colors.accent,
                 hoveredId_ == "strip.save" ? rt.colors.accent : rt.colors.dim);
  registerCustomHit(saveR, "strip.save", tr("Save / Export preset (.vgpreset)", "Zapisz / Eksportuj preset (.vgpreset)"),
                    std::string(tr("Open preset browser (", "Otwórz przeglądarkę (")) + cntTxt + std::string(tr(" presets) and save current patch", " presetów) i zapisz bieżące brzmienie")),
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) {
                        setOverlay(OverlayKind::PresetBrowser);
                        savePresetPanelOpen_ = true;
                        presetSearchInputActive_ = false;
                        savingPresetInputActive_ = true;
                        savePresetNameBuf_.clear();
                      }
                    });
  x += 28.0;

  // E3: Randomize Dice button (preserves masterVol, BPM, revision, output & pad routing; Undoable)
  const RectF rndR{x, cy - 11.0, 38.0, 22.0};
  drawAndRegisterActionButton(ctx, rt, rndR, "strip.rnd", "RND", false, rt.colors.accent,
                              tr("Randomize (Dice)", "Losowość (Kostka)"),
                              tr("Randomizes sound-shaping params (skips Volume, BPM, Revision, Routing) · Undoable via Ctrl+Z", "Losuje parametry brzmienia (pomija Głośność, BPM, Rewizję, Routing) · Cofnij: Ctrl+Z"),
                              [this, instId]() {
                                pushUndoSnapshot();
                                model_.randomizeInstrumentSafe(instId);
                              }, 8.3f, true);
  x += 43.0;

  // E4/E6: Curved arrow Undo / Redo buttons (Ctrl+Z / Ctrl+Y)
  const RectF undoR{x, cy - 11.0, 28.0, 22.0};
  drawIconButton(ctx, rt, undoR, IconKind::Undo, false, hoveredId_ == "strip.undo" && canUndo(),
                 rt.colors.accent, canUndo() ? rt.colors.accent : (rt.skin ? rt.skin->idle : 0xFF475569u), 3.5f);
  registerCustomHit(undoR, "strip.undo", tr("Undo (Ctrl+Z)", "Cofnij (Ctrl+Z)"),
                    canUndo() ? tr("Revert last UI edit (Ctrl+Z)", "Cofnij ostatnią zmianę (Ctrl+Z)") : tr("Nothing to undo", "Brak zmian do cofnięcia"),
                    [this](double, double, int btn, Modifiers) { if (btn == 0) undo(); });
  x += 31.0;

  const RectF redoR{x, cy - 11.0, 28.0, 22.0};
  drawIconButton(ctx, rt, redoR, IconKind::Redo, false, hoveredId_ == "strip.redo" && canRedo(),
                 rt.colors.accent, canRedo() ? rt.colors.accent : (rt.skin ? rt.skin->idle : 0xFF475569u), 3.5f);
  registerCustomHit(redoR, "strip.redo", tr("Redo (Ctrl+Y)", "Ponów (Ctrl+Y)"),
                    canRedo() ? tr("Re-apply undone edit (Ctrl+Y)", "Ponów cofniętą zmianę (Ctrl+Y)") : tr("Nothing to redo", "Brak zmian do ponowienia"),
                    [this](double, double, int btn, Modifiers) { if (btn == 0) redo(); });
  x += 34.0;

  // Calm IDLE pill when current module is unloaded from DSP (auto-wakes on note/edit)
  if (!ch.dspEnabled) {
    const RectF idleR{x, cy - 10.0, 124.0, 20.0};
    ctx.set_fill_style(col(0xFF13161Eu));
    ctx.fill_round_rect(idleR.x, idleR.y, idleR.w, idleR.h, 3.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 145)));
    ctx.set_stroke_width(0.85);
    ctx.stroke_round_rect(idleR.x + 0.5, idleR.y + 0.5, idleR.w - 1.0, idleR.h - 1.0, 3.0);
    drawText(ctx, themes_.makeMonoFont(7.8f, true), "DSP IDLE · 0% CPU", idleR.cx(), idleR.cy(), idleR.w - 8.0,
             rt.colors.dim, TextAlign::Center);
    registerCustomHit(idleR, "strip.dsp.idle",
                      tr("DSP IDLE (0% CPU / RAM)", "DSP IDLE (0% CPU / RAM)"),
                      tr("Unloaded from DSP · Plays and wakes automatically on note, pad, sequencer or parameter edit",
                         "Wyładowany z DSP · Budzi się automatycznie przy nucie, padzie, sekwencerze lub edycji parametru"),
                      [](double, double, int, Modifiers) {});
  }

  // 3. RIGHT SIDE: Compact Master Slider + % ONLY + [X] Unload DSP + [🔊] Mute + [■] STOP
  double rx = r.right() - 10.0;

  // Icon-only [■] STOP
  const RectF stopR{rx - 24.0, cy - 11.0, 24.0, 22.0};
  drawIconButton(ctx, rt, stopR, IconKind::Stop, false, hoveredId_ == "strip.stop",
                 0xFF7F1D1Du, hoveredId_ == "strip.stop" ? 0xFFFCA5A5u : 0xFFF87171u);
  registerCustomHit(stopR, "strip.stop", "STOP (" + meta->fullBrandModel() + ")",
                    tr("Stop all notes and sequencer on this instrument", "Zatrzymaj wszystkie nuty i sekwencer tego instrumentu"),
                    [this, instId](double, double, int btn, Modifiers) {
                      if (btn == 0) model_.stopInstrument(instId);
                    });
  rx -= 28.0;

  // Icon-only [🔊] Mute/Unmute
  const RectF outR{rx - 26.0, cy - 11.0, 26.0, 22.0};
  drawIconButton(ctx, rt, outR, ch.outputEnabled ? IconKind::SpeakerOn : IconKind::SpeakerOff,
                 ch.outputEnabled, hoveredId_ == "strip.out",
                 0xFF0E4434u, ch.outputEnabled ? 0xFF34D399u : 0xFF64748Bu);
  registerCustomHit(outR, "strip.out", ch.outputEnabled ? tr("Channel output: ON", "Wyjście kanału: WŁ") : tr("Channel output: OFF (MUTE)", "Wyjście kanału: WYŁ (MUTE)"),
                    tr("Mute / unmute this instrument in main mix and stem output", "Włącz / wycisz audio tego instrumentu w miksie i na wyjściu stem"),
                    [this, instId, en = ch.outputEnabled](double, double, int btn, Modifiers) {
                      if (btn == 0) model_.setChannelOutput(instId, !en);
                    });
  rx -= 30.0;

  // dB readout ("-9.0dB") + compact horizontal slider with perceptual cubic dB taper!
  const std::string gainCid = "mixer." + instId + ".gain";
  char dbBuf[20]{};
  if (ch.gain <= 0.001) {
    std::snprintf(dbBuf, sizeof(dbBuf), "-inf");
  } else {
    const double db = Dsp::linearGainToDb(ch.gain);
    if (db >= 0.05) std::snprintf(dbBuf, sizeof(dbBuf), "+%.1fdB", db);
    else if (db > -0.05) std::snprintf(dbBuf, sizeof(dbBuf), "0.0dB");
    else std::snprintf(dbBuf, sizeof(dbBuf), "%.1fdB", db);
  }
  const RectF pctR{rx - 48.0, cy - 10.0, 48.0, 20.0};
  drawText(ctx, themes_.makeMonoFont(9.4f, true), dbBuf, pctR.right() - 2.0, cy, 46.0,
           hoveredId_ == gainCid ? 0xFFFFFFFFu : rt.colors.text,
           TextAlign::Right);
  const RectF sliderR{pctR.x - 110.0, cy - 8.0, 104.0, 16.0};
  FaderDrawSpec fs;
  fs.rect = sliderR;
  fs.norm = StudioModel::mixerGainToFaderPos(ch.gain);
  fs.accent = meta->accentColor;
  fs.vertical = false;
  fs.hovered = (hoveredId_ == gainCid);
  fs.dragging = (activeDragId_ == gainCid);
  fs.mod = model_.getModVisualFor(gainCid);
  if (fs.mod.active) {
    fs.mod.baseNorm = StudioModel::mixerGainToFaderPos(fs.mod.baseNorm * 1.5);
    fs.mod.minNorm = StudioModel::mixerGainToFaderPos(fs.mod.minNorm * 1.5);
    fs.mod.maxNorm = StudioModel::mixerGainToFaderPos(fs.mod.maxNorm * 1.5);
    fs.mod.currentNorm = StudioModel::mixerGainToFaderPos(fs.mod.currentNorm * 1.5);
  }
  drawFader(ctx, themes_, rt, fs);

  HitItem gainHit;
  gainHit.rect = {sliderR.x, cy - 11.0, sliderR.w + 52.0, 22.0};
  gainHit.id = gainCid;
  gainHit.canonicalId = gainCid;
  gainHit.isNumericParam = true;
  gainHit.verticalDrag = false;
  gainHit.isFader = true;
  gainHit.isLogGainFader = true;
  gainHit.trackStart = sliderR.x + 7.0;
  gainHit.trackEnd = sliderR.right() - 7.0;
  gainHit.onDown = [](double, double, int, Modifiers) {};
  gainHit.onDoubleClick = [this, instId]() { model_.setChannelGain(instId, Dsp::kInternalHeadroomTrim); };
  hits_.push_back(std::move(gainHit));
}

// ============================================================================
// Main Faceplate Stage (ZERO scrollbars, 100% visible)
// ============================================================================

void UiApp::renderMainStage(BLContext& ctx, const ResolvedTheme& theme, const RectF& r) {
  ResolvedTheme rt = theme;
  ctx.set_fill_style(col(rt.colors.panel));
  ctx.fill_rect(r.x,r.y,r.w,r.h);
  if (rt.skin) rt.skin->inset(ctx, rt, r, Skin::Spot::Stage);


  if (rt.panelImage && !rt.panelImage->is_empty()) {
    ctx.save();
    ctx.set_global_alpha(rt.panelOpacity);
    ctx.blit_image(BLRect(r.x, r.y, r.w, r.h), *rt.panelImage);
    ctx.restore();
  }

  RectF inner = r;

  if (rt.showSideCheeks) {
    const double cw = 9.0;
    BLGradient cgL(BLLinearGradientValues(r.x, r.y, r.x + cw, r.y));
    cgL.add_stop(0.0, col(ThemeEngine::brighten(rt.colors.cheek, 0.72f)));
    cgL.add_stop(0.5, col(rt.colors.cheek));
    cgL.add_stop(1.0, col(ThemeEngine::brighten(rt.colors.cheek, 0.60f)));
    ctx.set_fill_style(cgL);
    ctx.fill_rect(r.x, r.y, cw, r.h);
    ctx.fill_rect(r.right() - cw, r.y, cw, r.h);
    inner = {r.x + cw, r.y, r.w - 2.0 * cw, r.h};
  }

  if (rt.showTopVisualizers) {
    const RectF vizR{inner.x + 8.0, inner.y + 6.0, inner.w - 16.0, 78.0};
    renderDualDeckVisualizers(ctx, rt, vizR);
    inner = {inner.x, inner.y + 86.0, inner.w, inner.h - 86.0};
  }

  RectF stage = inner.inset(8.0, 7.0);
  const std::string& id = model_.activeInstrumentId();

  if (rt.skin) {  // wspólna płyta z nadrukiem instrumentu
    rt.plate = id.c_str();
    stage = rt.skin->stage(ctx, themes_, rt, stage, shortInstrumentLabel(id));
  }

  if (id == "modelv") renderModelVPanel(ctx, rt, stage);
  else if (id == "vuno106") renderVuno106Panel(ctx, rt, stage);
  else if (id == "carp2600") renderCcarp2600Panel(ctx, rt, stage);
  else if (id == "profit5") renderProfit5Panel(ctx, rt, stage);
  else if (id == "ovxa") renderOvXaPanel(ctx, rt, stage);
  else if (id == "vp8000") renderVp8000Panel(ctx, rt, stage);
  else if (id == "d808") renderD808Panel(ctx, rt, stage);
  else if (id == "d909") renderD909Panel(ctx, rt, stage);
  else if (id == "leandrum") renderLeanDrumPanel(ctx, rt, stage);
  else if (id == "vdsv") renderVdsVPanel(ctx, rt, stage);
  else if (id == "v303") renderV303Panel(ctx, rt, stage);
  else if (id == "shlol") renderShLolPanel(ctx, rt, stage);
  else if (id == "xd7") renderXd7Panel(ctx, rt, stage);
  else if (id == "mvs20") renderMvs20Panel(ctx, rt, stage);
  else if (id == "xpanda") renderXpandaPanel(ctx, rt, stage);
  else if (id == "strina") renderStrinaPanel(ctx, rt, stage);
  else if (id == "wc259") renderWc259Panel(ctx, rt, stage);
}

// ============================================================================
// Bottom Performance & 3D Analog Chassis Keybed Dock (FULL 96px | HIDE 26px + MOD!)
// ============================================================================

void UiApp::renderKeyboardDock(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  // Recessed chassis base + milled top groove
  const bool isPbr = (rt.panelStyle == PanelStyle::RecessedPbr3D);
  const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
  BLGradient dkGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  if (isPbr) {
    dkGrad.add_stop(0.0, col(isGunmetal ? 0xFF2B323Eu : 0xFF171B23u));
    dkGrad.add_stop(1.0, col(isGunmetal ? 0xFF1A1F28u : 0xFF0C0F15u));
  } else {
    dkGrad.add_stop(0.0, col(ThemeEngine::brighten(rt.colors.header, 0.92f)));
    dkGrad.add_stop(1.0, col(ThemeEngine::brighten(rt.colors.header, 0.72f)));
  }
  ctx.set_fill_style(dkGrad);
  ctx.fill_rect(r.x, r.y, r.w, r.h);
  if (isPbr) {
    drawBrushedMetal(ctx, themes_, r, isGunmetal ? 0.36f : 0.30f, isGunmetal);
  }
  drawMilledGroove(ctx, r.x, r.y, r.right());
  if (rt.skin) rt.skin->inset(ctx, rt, r, Skin::Spot::Bar);

  auto shiftOct = [this](int delta) {
    // Release ONLY manually held preview keys — never call global allNotesOff (keeps SH-LOL running!)
    for (int midi : heldPreviewKeys_) {
      model_.noteOff(midi);
    }
    heldPreviewKeys_.clear();
    heldQwertyNotes_.clear();
    activePreviewMidi_ = -1;
    kbdOctave_ = std::clamp(kbdOctave_ + delta, -1, 7);
    dirty_ = true;
  };

  // RIGHT CLUSTER: [MOD (N)] + [FULL | HIDE]
  const int activeInstRouteCount = [&]() {
    const std::string& aid = model_.activeInstrumentId();
    const std::string pInst = aid + ".";
    const std::string pChFx = "fx." + aid + ".";
    const std::string pMix = "mixer." + aid + ".";
    int cnt = 0;
    for (const auto& rtItem : model_.modRoutes()) {
      const auto& t = rtItem.target;
      if (t.rfind(pInst, 0) == 0 || t.rfind(pChFx, 0) == 0 ||
          t.rfind(pMix, 0) == 0 || t.starts_with("fx.extin.") || t.rfind("fx.global.", 0) == 0 || t.rfind("mod.", 0) == 0) {
        ++cnt;
      }
    }
    return cnt;
  }();
  double rx = r.right() - 8.0;
  const bool isHidden = (kbdMode_ == KeyboardMode::Hidden);

  if (isHidden) {
    const double btnH = 19.0;
    const double btnY = r.cy() - btnH * 0.5;

    // 2-state Keyboard Mode Switcher: FULL | HIDE
    struct KbdModeBtn { KeyboardMode m; const char* lbl; const char* tip; };
    const KbdModeBtn kModes[2] = {
        {KeyboardMode::Hidden, "HIDE", tr("Hide keyboard (QWERTY [Z-M]/[Q-P] and MIDI still active!)", "Schowaj klawiaturę (QWERTY [Z-M]/[Q-P] i MIDI nadal działają!)")},
        {KeyboardMode::Full, "FULL", tr("Show full 3D on-screen keyboard with glissando", "Pokaż pełną klawiaturę ekranową 3D z glissando")},
    };
    for (int i = 0; i < 2; ++i) {
      const RectF mr{rx - 38.0, btnY, 38.0, btnH};
      drawAndRegisterActionButton(ctx, rt, mr, std::string("kbd.mode.") + kModes[i].lbl, kModes[i].lbl,
                                  kbdMode_ == kModes[i].m, rt.colors.accent,
                                  std::string(tr("Keyboard: ", "Klawiatura: ")) + kModes[i].lbl, kModes[i].tip,
                                  [this, m = kModes[i].m]() { setKeyboardMode(m); }, 7.8f, true);
      rx -= 40.0;
    }
    rx -= 6.0;

    // MOD button
    {
      const int rCnt = activeInstRouteCount;
      const std::string mLbl = rCnt > 0 ? ("MOD (" + std::to_string(rCnt) + ")") : "MOD";
      const double mw = rCnt > 0 ? 78.0 : 62.0;
      const RectF mr{rx - mw, btnY, mw, btnH};
      const bool hov = (hoveredId_ == "dock.macros");
      if (Bios::active(rt)) {
        Bios::box(ctx,mr,macroDrawerOpen_ ? rt.colors.accent : rt.colors.panel,
                  hov || macroDrawerOpen_ ? rt.colors.text : rt.colors.accent);
        drawText(ctx,themes_.makeMonoFont(9,true),mLbl,mr.cx(),mr.cy(),mr.w-4,
                 macroDrawerOpen_ ? 0xff090c11u : rt.colors.text,TextAlign::Center);
      } else {
        ButtonDrawSpec mb;
        mb.rect = mr;
        mb.text = mLbl;
        mb.active = macroDrawerOpen_;
        mb.hovered = hov;
        mb.accent = rt.colors.accent;
        mb.fontSize = 8.8f;
        mb.mono = true;
        drawButton(ctx, themes_, rt, mb);
      }
      registerCustomHit(mr, "dock.macros", tr("MOD Panel (Macros, LFO, ENV & Analog)", "Panel MOD (Makra, LFO, ENV i Analog)"),
                        tr("Open MOD drawer: Controls, Macros 1–128, Global LFO 1–16, ENV 1–16 & Per-Synth Analog Drift",
                           "Otwórz panel MOD: Kontrolery, Makra 1–128, Globalne LFO 1–16, ENV 1–16 i Dryf Analogowy"),
                        [this](double, double, int btn, Modifiers) {
                          if (btn == 0) setMacroDrawerOpen(!macroDrawerOpen_);
                        });
      rx -= (mw + 8.0);
    }

    // Slim 26px single-row toolbar on left
    double x = 10.0;
    const RectF octBox{x, btnY, 92.0, btnH};
    ctx.set_fill_style(col(0xFF0B0E14u));
    ctx.fill_round_rect(octBox.x, octBox.y, octBox.w, octBox.h, 3.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 155)));
    if (rt.skin) rt.skin->inset(ctx, rt, octBox, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(octBox.x + 0.5, octBox.y + 0.5, octBox.w - 1.0, octBox.h - 1.0, 3.0);
    drawText(ctx, themes_.makeMonoFont(8.0f, true), "OCT " + std::to_string(kbdOctave_), octBox.x + 24.0, octBox.cy(), 44.0,
             rt.colors.dim, TextAlign::Center);
    drawAndRegisterActionButton(ctx, rt, {octBox.x + 48.0, octBox.y + 1.5, 20.0, btnH - 3.0}, "kbd.oct.dn", "-",
                                false, rt.colors.accent, tr("Octave down", "Oktawa w dół"), tr("Does not stop SH-LOL", "Nie zatrzymuje SH-LOL"),
                                [shiftOct]() { shiftOct(-1); }, 9.0f, true);
    drawAndRegisterActionButton(ctx, rt, {octBox.x + 70.0, octBox.y + 1.5, 20.0, btnH - 3.0}, "kbd.oct.up", "+",
                                false, rt.colors.accent, tr("Octave up", "Oktawa w górę"), tr("Does not stop SH-LOL", "Nie zatrzymuje SH-LOL"),
                                [shiftOct]() { shiftOct(+1); }, 9.0f, true);
    x += 98.0;

    drawAndRegisterActionButton(ctx, rt, {x, btnY, 52.0, btnH}, "kbd.panic", "PANIC", false, 0xFFEF4444u,
                                "All Notes Off (PANIC)", tr("Immediately stop all hung notes", "Natychmiast zatrzymaj wszystkie zawieszone nuty"),
                                [this]() { releaseHeldPreviewKeys(); model_.panicAllNotesOff(); }, 8.0f, true);
    x += 56.0;

    const int mCnt = static_cast<int>(multiSelected_.size());
    drawAndRegisterActionButton(ctx, rt, {x, btnY, 86.0, btnH}, "kbd.multi",
                                mCnt > 0 ? ("MULTI (" + std::to_string(mCnt) + ")") : "MULTISELECT",
                                multiMode_ || mCnt > 0, 0xFF38BDF8u,
                                tr("MULTISELECT mode", "Tryb MULTISELECT"), tr("Select multiple controls to randomize or bind to a Macro", "Zaznacz wiele kontrolek, losuj lub przypisz do Makra"),
                                [this]() {
                                  multiMode_ = !multiMode_;
                                  if (!multiMode_) multiSelected_.clear();
                                  dirty_ = true;
                                }, 7.5f, true);
    x += 92.0;

    drawIcon(ctx, IconKind::Keyboard, x + 8.0, r.cy(), 11.5, rt.colors.dim);
    drawText(ctx, themes_.makeMonoFont(8.2f, false),
             tr("PC keyboard [Z–M] / [Q–P] + MIDI active", "Klawiatura PC [Z–M] / [Q–P] + MIDI aktywne"), x + 22.0, r.cy(), std::max(40.0, rx - x - 26.0),
             rt.colors.dim, TextAlign::Left);
    return;
  }

  // ===========================================================================
  // FULL 96px 3D ANALOG CHASSIS KEYBED
  // ===========================================================================
  // Right stacked control bay (102px wide): [MOD (N)] on top, [FULL | HIDE] below
  const double rightBayW = 102.0;
  const double rightBayX = r.right() - rightBayW - 8.0;
  rx = rightBayX - 8.0;
  {
    const int rCnt = activeInstRouteCount;
    const std::string mLbl = rCnt > 0 ? ("MOD (" + std::to_string(rCnt) + ")") : "MOD";
    const RectF mr{rightBayX, r.y + 14.0, rightBayW, 30.0};
    const bool hov = (hoveredId_ == "dock.macros");
    if (Bios::active(rt)) {
        Bios::box(ctx,mr,macroDrawerOpen_ ? rt.colors.accent : rt.colors.panel,
                  hov || macroDrawerOpen_ ? rt.colors.text : rt.colors.accent);
        drawText(ctx,themes_.makeMonoFont(9,true),mLbl,mr.cx(),mr.cy(),mr.w-4,
                 macroDrawerOpen_ ? 0xff090c11u : rt.colors.text,TextAlign::Center);
    } else {
      ButtonDrawSpec mb;
      mb.rect = mr;
      mb.text = mLbl;
      mb.active = macroDrawerOpen_;
      mb.hovered = hov;
      mb.accent = rt.colors.accent;
      mb.fontSize = 9.6f;
      mb.mono = true;
      drawButton(ctx, themes_, rt, mb);
    }
    registerCustomHit(mr, "dock.macros", tr("MOD Panel (Macros, LFO, ENV & Analog)", "Panel MOD (Makra, LFO, ENV i Analog)"),
                      tr("Open MOD drawer: Controls, Macros 1–128, Global LFO 1–16, ENV 1–16 & Per-Synth Analog Drift",
                         "Otwórz panel MOD: Kontrolery, Makra 1–128, Globalne LFO 1–16, ENV 1–16 i Dryf Analogowy"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) setMacroDrawerOpen(!macroDrawerOpen_);
                      });

    // [FULL | HIDE] 2-state toggle directly below MOD
    const double segW = (rightBayW - 4.0) * 0.5;
    drawAndRegisterActionButton(ctx, rt, {rightBayX, r.y + 52.0, segW, 28.0}, "kbd.mode.FULL", "FULL",
                                true, rt.colors.accent,
                                tr("Keyboard: FULL", "Klawiatura: FULL"),
                                tr("Full 3D on-screen keyboard with glissando", "Pełna klawiatura ekranowa 3D z glissando"),
                                [this]() { setKeyboardMode(KeyboardMode::Full); }, 8.4f, true);
    drawAndRegisterActionButton(ctx, rt, {rightBayX + segW + 4.0, r.y + 52.0, segW, 28.0}, "kbd.mode.HIDE", "HIDE",
                                false, rt.colors.accent,
                                tr("Keyboard: HIDE", "Klawiatura: HIDE"),
                                tr("Hide keyboard (QWERTY [Z-M]/[Q-P] and MIDI still active!)", "Schowaj klawiaturę (QWERTY [Z-M]/[Q-P] i MIDI nadal działają!)"),
                                [this]() { setKeyboardMode(KeyboardMode::Hidden); }, 8.4f, true);
  }

  // Left Performance Bay: 2.5D Pitch Bend & Mod Wheels + OCT / PANIC / MULTI
  double x = 10.0;
  const double wheelW = 28.0;
  auto drawWheel = [&](const char* lbl, const char* id, double val01, bool springCenter,
                       std::function<void(double)> onVal, std::function<void()> onRel, const char* tip) {
    const RectF wr{x, r.y + 8.0, wheelW, r.h - 14.0};
    const double slotH = wr.h - 12.0;
    const RectF drum{wr.x + 3.0, wr.y + 3.0, wr.w - 6.0, slotH - 6.0};
    const double travel = std::max(8.0, drum.h - 8.0);
    if (rt.skin) {
      rt.skin->wheel(ctx, rt, {wr.x, wr.y, wr.w, slotH}, val01, springCenter, hoveredId_ == id);
    } else if (rt.panelStyle == PanelStyle::Orbit) {
      FaderDrawSpec spec;
      spec.rect = {wr.x, wr.y, wr.w, slotH + 2.0};
      spec.norm = val01;
      spec.core = true;
      spec.zero = springCenter ? 0.5 : -1.0;
      spec.showValueAbove = false;
      spec.showLabelBelow = false;
      Orbit::fader(ctx, themes_, spec, rt.colors.accent);
    } else {
    // Recessed wheel well
    ctx.set_fill_style(col(0xFF040508u));
    ctx.fill_round_rect(wr.x, wr.y, wr.w, slotH, 3.0);
    ctx.set_stroke_style(col(hoveredId_ == id ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 145)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(wr.x + 0.5, wr.y + 0.5, wr.w - 1.0, slotH - 1.0, 3.0);

    // 3D cylindrical wheel drum inside well
    BLGradient dg(BLLinearGradientValues(drum.x, drum.y, drum.x, drum.bottom()));
    dg.add_stop(0.0, col(0xFF0A0C10u));
    dg.add_stop(0.35, col(0xFF262B35u));
    dg.add_stop(0.55, col(0xFF1D2129u));
    dg.add_stop(1.0, col(0xFF080A0Eu));
    ctx.set_fill_style(dg);
    ctx.fill_round_rect(drum.x, drum.y, drum.w, drum.h, 2.0);

    // Subtle horizontal grip ridges
    ctx.set_stroke_style(col(0x18FFFFFFu));
    ctx.set_stroke_width(0.75);
    for (double ry = drum.y + 6.0; ry < drum.bottom() - 4.0; ry += 5.0) {
      ctx.stroke_line(drum.x + 2.0, ry, drum.right() - 2.0, ry);
    }

    // Precision thumb notch
    const double ty = drum.y + 4.0 + (1.0 - std::clamp(val01, 0.0, 1.0)) * travel;
    ctx.set_fill_style(col(0xAA000000u));
    ctx.fill_round_rect(drum.x + 1.0, ty - 2.0, drum.w - 2.0, 5.5, 1.5);
    ctx.set_fill_style(col(rt.colors.accent));
    ctx.fill_round_rect(drum.x + 1.5, ty - 2.0, drum.w - 3.0, 4.0, 1.5);

    }
    drawText(ctx, themes_.makeMonoFont(7.4f, true), lbl, wr.cx(), wr.bottom() - 4.5, wr.w, rt.colors.dim, TextAlign::Center);

    registerCustomHit(wr, id, lbl, tip,
                      [drum, travel, onVal](double, double ly, int btn, Modifiers) {
                        if (btn != 0) return;
                        double v = 1.0 - std::clamp((ly - (drum.y + 4.0)) / travel, 0.0, 1.0);
                        onVal(v);
                      },
                      [drum, travel, onVal](double, double ly) {
                        double v = 1.0 - std::clamp((ly - (drum.y + 4.0)) / travel, 0.0, 1.0);
                        onVal(v);
                      },
                      springCenter ? std::move(onRel) : nullptr);
    x += wheelW + 5.0;
  };

  drawWheel("PB", "kbd.pb", pitchWheelVal_ * 0.5 + 0.5, true,
            [this](double v) { pitchWheelVal_ = v * 2.0 - 1.0; model_.setPitchBend(pitchWheelVal_); },
            [this]() { pitchWheelVal_ = 0.0; model_.setPitchBend(0.0); },
            tr("Pitch Bend (springs back to center on release)", "Pitch Bend (wraca do zera po puszczeniu)"));
  drawWheel("MW", "kbd.mw", model_.modWheelValue(), false,
            [this](double v) { model_.setModWheel(v); }, nullptr,
            tr("Modulation Wheel (CC#1 · source in MOD panel)", "Modulation Wheel (CC#1 · źródło w panelu MOD)"));

  x += 4.0;

  // Stacked OCT + PANIC / MULTI neatly centered in 96px dock
  {
    const RectF octBox{x, r.y + 12.0, 74.0, 72.0};
    ctx.set_fill_style(col(0xFF0A0D13u));
    ctx.fill_round_rect(octBox.x, octBox.y, octBox.w, octBox.h, 3.5);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 150)));
    if (rt.skin) rt.skin->inset(ctx, rt, octBox, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(octBox.x + 0.5, octBox.y + 0.5, octBox.w - 1.0, octBox.h - 1.0, 3.5);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), "OCT " + std::to_string(kbdOctave_), octBox.cx(), octBox.y + 11.0, 68.0,
             rt.colors.dim, TextAlign::Center);
    drawAndRegisterActionButton(ctx, rt, {octBox.x + 5.0, octBox.y + 21.0, 30.0, 21.0}, "kbd.oct.dn", "-",
                                false, rt.colors.accent, tr("Octave down", "Oktawa w dół"),
                                tr("PC keyboard [Z–M] / [Q–P] · does not stop sequencer", "Klawiatura PC [Z–M] / [Q–P] · nie zatrzymuje sekwencera"),
                                [shiftOct]() { shiftOct(-1); }, 10.5f, true);
    drawAndRegisterActionButton(ctx, rt, {octBox.x + 39.0, octBox.y + 21.0, 30.0, 21.0}, "kbd.oct.up", "+",
                                false, rt.colors.accent, tr("Octave up", "Oktawa w górę"),
                                tr("PC keyboard [Z–M] / [Q–P] · does not stop sequencer", "Klawiatura PC [Z–M] / [Q–P] · nie zatrzymuje sekwencera"),
                                [shiftOct]() { shiftOct(+1); }, 10.5f, true);
    drawAndRegisterActionButton(ctx, rt, {octBox.x + 5.0, octBox.y + 46.0, 64.0, 21.0}, "kbd.panic", "PANIC", false, 0xFFEF4444u,
                                "All Notes Off (PANIC)", "Natychmiast zatrzymaj wszystkie zawieszone nuty",
                                [this]() { releaseHeldPreviewKeys(); model_.panicAllNotesOff(); }, 8.2f, true);
    x += 79.0;

    const int mCnt = static_cast<int>(multiSelected_.size());
    const RectF multiR{x, r.y + 12.0, 56.0, 72.0};
    drawAndRegisterActionButton(ctx, rt, multiR, "kbd.multi", "",
                                multiMode_ || mCnt > 0, 0xFF38BDF8u,
                                tr("MULTISELECT mode", "Tryb MULTISELECT"),
                                tr("Enable and click params to select a group (randomize / bind to Macro)", "Włącz, klikaj parametry aby zaznaczyć grupę (losuj / przypisz do Makra)"),
                                [this]() {
                                  multiMode_ = !multiMode_;
                                  if (!multiMode_) multiSelected_.clear();
                                  dirty_ = true;
                                }, 8.0f, true);
    {
      const uint32_t mInk = (multiMode_ || mCnt > 0) ? 0xFFF8FAFCu : rt.colors.text;
      const BLFont mf = themes_.makeSansFont(7.6f, true);
      drawText(ctx, mf, "MULTI", multiR.cx(), multiR.cy() - 6.0, multiR.w - 6.0, mInk, TextAlign::Center);
      drawText(ctx, mf, mCnt > 0 ? ("(" + std::to_string(mCnt) + ")") : "SELECT",
               multiR.cx(), multiR.cy() + 6.5, multiR.w - 6.0,
               mCnt > 0 ? 0xFF38BDF8u : mInk, TextAlign::Center);
    }
    x += 62.0;
  }

  // Option 1 Analog Chassis 3D Keybed Well + Side Cheeks (2.5 octaves: 32 semitones)
  const double cheekW = 11.0;
  const RectF bedOuter{x, r.y + 6.0, std::max(140.0, rx - x), r.h - 11.0};

  // Left & Right Chassis / Wood Side Cheeks
  auto drawKeybedCheek = [&](double cx0) {
    const RectF ck{cx0, bedOuter.y, cheekW, bedOuter.h};
    const uint32_t baseCk = rt.showSideCheeks ? rt.colors.cheek : ThemeEngine::brighten(rt.colors.panel, 0.92f);
    BLGradient cg(BLLinearGradientValues(ck.x, ck.y, ck.right(), ck.y));
    cg.add_stop(0.0, col(ThemeEngine::brighten(baseCk, 1.25f)));
    cg.add_stop(0.5, col(baseCk));
    cg.add_stop(1.0, col(ThemeEngine::brighten(baseCk, 0.65f)));
    ctx.set_fill_style(cg);
    ctx.fill_round_rect(ck.x, ck.y, ck.w, ck.h, 2.5);
    ctx.set_stroke_style(col(0x28FFFFFFu));
    ctx.set_stroke_width(0.75);
    ctx.stroke_line(ck.x + 1.0, ck.y + 1.0, ck.right() - 1.0, ck.y + 1.0);
    ctx.set_stroke_style(col(0xAA000000u));
    ctx.stroke_round_rect(ck.x + 0.5, ck.y + 0.5, ck.w - 1.0, ck.h - 1.0, 2.5);
  };
  drawKeybedCheek(bedOuter.x);
  drawKeybedCheek(bedOuter.right() - cheekW);

  // Recessed black keybed trough between cheeks
  const RectF pianoR{bedOuter.x + cheekW + 2.0, bedOuter.y + 2.0,
                     std::max(110.0, bedOuter.w - cheekW * 2.0 - 4.0), bedOuter.h - 4.0};
  ctx.set_fill_style(col(0xFF040507u));
  ctx.fill_round_rect(pianoR.x - 2.0, pianoR.y - 2.0, pianoR.w + 4.0, pianoR.h + 4.0, 2.5);

  const int startMidi = (kbdOctave_ + 1) * 12;
  const int numSemis = 32;

  uint64_t liveLo = 0, liveHi = 0;
  if (auto tel = bridge_ ? bridge_->getTelemetry() : nullptr) {
    liveLo = tel->heldNotesLo.load(std::memory_order_relaxed);
    liveHi = tel->heldNotesHi.load(std::memory_order_relaxed);
  }
  auto isNoteLit = [&](int midi) -> bool {
    if (heldPreviewKeys_.count(midi)) return true;
    if (midi >= 0 && midi < 64) return (liveLo & (1ULL << static_cast<unsigned>(midi))) != 0;
    if (midi >= 64 && midi < 128) return (liveHi & (1ULL << static_cast<unsigned>(midi - 64))) != 0;
    return false;
  };

  auto pressKey = [this](int midi) {
    if (activePreviewMidi_ == midi) return;
    if (activePreviewMidi_ >= 0) {
      triggerPreviewNoteOff(activePreviewMidi_);
    }
    activePreviewMidi_ = midi;
    triggerPreviewNoteOn(midi);
  };
  auto releaseKey = [this]() {
    if (activePreviewMidi_ >= 0) {
      triggerPreviewNoteOff(activePreviewMidi_);
      activePreviewMidi_ = -1;
    }
  };

  const bool useGlow = (rt.keyPressStyle == KeyPressStyle::Glow);
  const uint32_t pressCol = rt.keyPressColor ? rt.keyPressColor : rt.colors.accent;
  const bool isBiosKbd = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
  const bool isForgebitKbd = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  const bool isCryoKbd = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isMatrixKbd = (rt.faderStyle == FaderStyle::SegmentedVu);
  auto snapK = [](double v) noexcept { return std::floor(v * 0.5) * 2.0; };

  int whiteCount = 0;
  for (int i = 0; i < numSemis; ++i) {
    if (!kIsBlackKey[(startMidi + i) % 12]) ++whiteCount;
  }
  const double whiteW = pianoR.w / std::max(1, whiteCount);
  const double biosW = std::max(6.0, snapK(whiteW));
  const double biosStartX = snapK(pianoR.x + std::max(0.0, (pianoR.w - biosW * whiteCount) * 0.5));

  struct KeyBox { RectF r; int midi; };
  std::vector<KeyBox> whiteBoxes;
  std::vector<KeyBox> blackBoxes;
  whiteBoxes.reserve(static_cast<size_t>(whiteCount));

  // 1. Draw White Keys (Bespoke per-theme geometry & materials!)
  int wi = 0;
  for (int i = 0; i < numSemis; ++i) {
    const int midi = startMidi + i;
    if (kIsBlackKey[midi % 12]) continue;
    const RectF hitR = (isBiosKbd || isForgebitKbd)
                           ? RectF{biosStartX + wi * biosW, pianoR.y, biosW, pianoR.h}
                           : false  // całe piksele: każda szpara między klawiszami ma tę samą szerokość
                           ? RectF{std::round(pianoR.x + wi * whiteW), pianoR.y,
                                   std::round(pianoR.x + (wi + 1) * whiteW) - std::round(pianoR.x + wi * whiteW) - 1.0, pianoR.h}
                           : RectF{pianoR.x + wi * whiteW, pianoR.y, whiteW - 1.2, pianoR.h};
    whiteBoxes.push_back({hitR, midi});

    const bool lit = isNoteLit(midi);
    const double dip = lit ? (useGlow ? 1.5 : 2.2) : 0.0;
    const double lipH = lit ? 3.0 : 6.0;
    const RectF kr{hitR.x, hitR.y + dip, hitR.w, hitR.h - dip};

    if (rt.skin) {
      rt.skin->whiteKey(ctx, rt, kr, lit, pressCol);
      if (midi % 12 == 0)
        drawText(ctx, themes_.makeSansFont(8.2f, true), "C" + std::to_string(midi / 12 - 1), kr.cx(), kr.bottom() - 11.0,
                 kr.w, rt.skin->keyInk ? rt.skin->keyInk : !rt.skin->frameless ? 0xFF5C5244u : lit ? 0xFF0B0C0Eu : rt.colors.text, TextAlign::Center);
      ++wi;
      continue;
    }
    if (rt.panelStyle == PanelStyle::Orbit) {
      Orbit::whiteKey(ctx, kr, lit, pressCol);
      if (midi % 12 == 0)
        drawText(ctx, themes_.makeMonoFont(7.8f, true), "C" + std::to_string(midi / 12 - 1), kr.cx(), kr.bottom() - 12.0,
                 kr.w, 0xFF262D45u, TextAlign::Center);
      ++wi;
      continue;
    }
    if (isForgebitKbd) {
      // FORGEBIT HARDPIXEL KEYBED: Shaded ivory UP/DOWN sprites + instrument enamel press rail!
      const double sx = snapPx(hitR.x);
      const double sy = snapPx(hitR.y);
      const double sw = std::max(6.0, snapPx(hitR.w));
      const double sh = std::max(12.0, snapPx(hitR.h));
      themes_.hardpixelSprites().blitNearest(ctx, sx, sy, sw, sh,
                                             themes_.hardpixelSprites().whiteKeySprite(lit), lit ? 40u : 41u);
      if (lit) {
        const EnamelRamp enamel = makeIndustrialEnamelRamp(pressCol);
        ctx.set_fill_style(col(enamel.led));
        ctx.fill_rect(sx + 2.0, sy + sh - 8.0, std::max(2.0, sw - 4.0), 3.0);
      }
      if (midi % 12 == 0) {
        drawHardpixelText(ctx, 8.0f, "C" + std::to_string((midi / 12) - 1),
                          sx + sw * 0.5, sy + sh - 13.0, sw - 2.0, 0xFF282B30u, 1);
      }
      ++wi;
      continue;
    }

    if (isBiosKbd) {
      // PIXEL TERMINAL KEYBED: Uniform 2x2 pixel-grid keys (identical width across every octave!), sharp 2px dividers!
      const double sx = biosStartX + wi * biosW;
      const double sy = snapK(hitR.y);
      const double sw = biosW;
      const double sh = std::max(10.0, snapK(hitR.y + hitR.h) - sy);
      ctx.set_fill_style(col(lit ? pressCol : 0xFFC2CDD9u));
      ctx.fill_rect(sx, sy, sw, sh);
      // Bottom 4px pixel lip
      ctx.set_fill_style(col(lit ? 0xFFFFFFFFu : 0xFF7B8EA8u));
      ctx.fill_rect(sx, sy + sh - 4.0, sw, 4.0);
      // Crisp 2px dark divider border
      ctx.set_fill_style(col(0xFF090C12u));
      ctx.fill_rect(sx, sy, sw, 2.0);
      ctx.fill_rect(sx, sy + sh - 2.0, sw, 2.0);
      ctx.fill_rect(sx, sy, 2.0, sh);
      if (midi % 12 == 0) {
        drawText(ctx, themes_.makeMonoFont(8.0f, true), "C" + std::to_string((midi / 12) - 1),
                 sx + sw * 0.5, sy + sh - 12.0, sw - 2.0, 0xFF090C12u, TextAlign::Center);
      }
      ++wi;
      continue;
    }

    if (isMatrixKbd) {
      // MATRIX LED WHITE KEYS: Clean minimalist dark keys with crisp instrument-accent border & bottom LED edge
      const auto* instM = model_.findInstrument(model_.activeInstrumentId());
      const uint32_t kAcc = instM ? instM->accentColor : rt.colors.accent;
      ctx.set_fill_style(col(lit ? ThemeEngine::blendColor(0xFF0B111Cu, kAcc, 0.45f) : 0xFF0B101Au));
      ctx.fill_round_rect(kr.x, kr.y, kr.w, kr.h, 1.5);
      // Minimalist bottom LED strip
      ctx.set_fill_style(col(lit ? 0xFFFFFFFFu : ThemeEngine::withAlpha(kAcc, 145)));
      ctx.fill_rect(kr.x + 2.0, kr.bottom() - 3.0, std::max(2.0, kr.w - 4.0), 2.0);
      ctx.set_stroke_style(col(lit ? 0xFFFFFFFFu : ThemeEngine::withAlpha(kAcc, 95)));
      ctx.set_stroke_width(lit ? 1.2 : 0.8);
      ctx.stroke_round_rect(kr.x + 0.5, kr.y + 0.5, kr.w - 1.0, kr.h - 1.0, 1.5);
      if (midi % 12 == 0) {
        drawText(ctx, themes_.makeMonoFont(7.8f, true), "C" + std::to_string((midi / 12) - 1),
                 kr.cx(), kr.bottom() - 9.5, kr.w - 2.0,
                 lit ? 0xFFFFFFFFu : ThemeEngine::blendColor(kAcc, 0xFFFFFFFFu, 0.35f), TextAlign::Center);
      }
      ++wi;
      continue;
    }

    if (isCryoKbd) {
      // CRYO GLASS LAB KEYBED: Frosted arctic ice-glass white keys with glacial blue bottom bevel & Fresnel specular!
      BLGradient wg(BLLinearGradientValues(kr.x, kr.y, kr.x, kr.bottom()));
      if (lit) {
        wg.add_stop(0.0, col(0xFF7DF9FFu));
        wg.add_stop(0.55, col(0xFF38E8FFu));
        wg.add_stop(1.0, col(0xFF149BD6u));
      } else {
        wg.add_stop(0.00, col(0xFFC8E7FCu));
        wg.add_stop(0.18, col(0xFFEAF7FFu));
        wg.add_stop(0.82, col(0xFFCDE9FCu));
        wg.add_stop(1.00, col(0xFF9ACCF0u));
      }
      ctx.set_fill_style(wg);
      ctx.fill_round_rect(kr.x, kr.y, kr.w, kr.h, 2.5);
      // Glacial translucent front lip
      const RectF lipR{kr.x + 0.5, kr.bottom() - lipH, kr.w - 1.0, lipH};
      ctx.set_fill_style(col(lit ? 0xFFE6FCFFu : 0xFF5FAAD8u));
      ctx.fill_round_rect(lipR.x, lipR.y, lipR.w, lipR.h, 1.5);
      // Crisp ice-blue refraction hairline
      ctx.set_stroke_style(col(lit ? 0xFFFFFFFFu : 0x991C4A70u));
      ctx.set_stroke_width(0.85);
      ctx.stroke_round_rect(kr.x + 0.4, kr.y + 0.4, kr.w - 0.8, kr.h - 0.8, 2.2);
      if (midi % 12 == 0) {
        drawText(ctx, themes_.makeMonoFont(7.8f, true), "C" + std::to_string((midi / 12) - 1),
                 kr.cx(), kr.bottom() - lipH - 8.0, kr.w - 2.0,
                 lit ? 0xFF050A12u : 0xFF1D4E72u, TextAlign::Center);
      }
      ++wi;
      continue;
    }

    // Main ivory face gradient (default hardware keybed)
    BLGradient wg(BLLinearGradientValues(kr.x, kr.y, kr.x, kr.bottom()));
    if (lit && useGlow) {
      wg.add_stop(0.0, col(ThemeEngine::blendColor(0xFFE6E1D6u, pressCol, 0.35f)));
      wg.add_stop(0.55, col(ThemeEngine::blendColor(0xFFF3EFE6u, pressCol, 0.55f)));
      wg.add_stop(1.0, col(ThemeEngine::blendColor(0xFFDCD6C8u, pressCol, 0.72f)));
    } else if (lit && !useGlow) {
      wg.add_stop(0.0, col(0xFF9C968Au));
      wg.add_stop(0.35, col(0xFFBDB7AAu));
      wg.add_stop(1.0, col(0xFFA9A396u));
    } else {
      wg.add_stop(0.0, col(0xFFE7E2D7u));
      wg.add_stop(0.14, col(0xFFF6F3EBu));
      wg.add_stop(0.84, col(0xFFEAE5DAu));
      wg.add_stop(1.0, col(0xFFD5CFC2u));
    }
    ctx.set_fill_style(wg);
    ctx.fill_round_rect(kr.x, kr.y, kr.w, kr.h, 2.2);

    const RectF lipR{kr.x + 0.5, kr.bottom() - lipH, kr.w - 1.0, lipH};
    ctx.set_fill_style(col((lit && useGlow) ? pressCol : (lit ? 0xFF7D786Cu : 0xFFB8B1A2u)));
    ctx.fill_round_rect(lipR.x, lipR.y, lipR.w, lipR.h, 1.5);

    if (lit && !useGlow) {
      BLGradient topSh(BLLinearGradientValues(kr.x, kr.y, kr.x, kr.y + 18.0));
      topSh.add_stop(0.0, col(0xA8000000u));
      topSh.add_stop(1.0, col(0x00000000u));
      ctx.set_fill_style(topSh);
      ctx.fill_rect(kr.x, kr.y, kr.w, 18.0);
      ctx.set_fill_style(col(0x48000000u));
      ctx.fill_rect(kr.x, kr.y, 2.5, kr.h);
      ctx.fill_rect(kr.right() - 2.5, kr.y, 2.5, kr.h);
    } else if (lit && useGlow) {
      ctx.set_fill_style(col(ThemeEngine::withAlpha(pressCol, 140)));
      ctx.fill_rect(kr.x + 1.5, kr.bottom() - lipH - 3.5, kr.w - 3.0, 3.5);
    } else {
      BLGradient ovSh(BLLinearGradientValues(kr.x, kr.y, kr.x, kr.y + 9.0));
      ovSh.add_stop(0.0, col(0x55000000u));
      ovSh.add_stop(1.0, col(0x00000000u));
      ctx.set_fill_style(ovSh);
      ctx.fill_rect(kr.x, kr.y, kr.w, 9.0);
    }

    ctx.set_stroke_style(col(0xCC0D1016u));
    ctx.set_stroke_width(0.8);
    ctx.stroke_round_rect(kr.x + 0.4, kr.y + 0.4, kr.w - 0.8, kr.h - 0.8, 2.0);

    if (midi % 12 == 0) {
      drawText(ctx, themes_.makeMonoFont(7.8f, true), "C" + std::to_string((midi / 12) - 1),
               kr.cx(), kr.bottom() - lipH - 8.0, kr.w - 2.0,
               (lit && useGlow) ? 0xFF0A0D12u : 0xFF4B5563u, TextAlign::Center);
    }
    ++wi;
  }

  // 2. Draw Black Keys (Bespoke per-theme geometry & materials!)
  wi = 0;
  for (int i = 0; i < numSemis; ++i) {
    const int midi = startMidi + i;
    if (!kIsBlackKey[midi % 12]) { ++wi; continue; }
    const double bw = (isBiosKbd || isForgebitKbd) ? std::max(6.0, snapK(biosW * 0.62)) : (whiteW * 0.62);
    const double bh = pianoR.h * 0.61;
    const RectF hitR = (isBiosKbd || isForgebitKbd)
                           ? RectF{biosStartX + wi * biosW - bw * 0.5, pianoR.y, bw, bh}
                           : RectF{pianoR.x + wi * whiteW - bw * 0.5, pianoR.y, bw, bh};
    blackBoxes.push_back({hitR, midi});

    const bool lit = isNoteLit(midi);
    const double dip = lit ? (useGlow ? 1.5 : 2.2) : 0.0;
    const RectF kr{hitR.x, hitR.y + dip, hitR.w, hitR.h - dip};

    if (rt.skin) {
      rt.skin->blackKey(ctx, rt, kr, lit, pressCol);
      continue;
    }
    if (rt.panelStyle == PanelStyle::Orbit) {
      Orbit::blackKey(ctx, kr, lit, pressCol);
      continue;
    }
    if (isForgebitKbd) {
      // FORGEBIT BLACK KEYS: SEPARATE cast shadow layer + dark steel UP/DOWN sprite + enamel press tip!
      const double sx = snapPx(hitR.x);
      const double sy = snapPx(hitR.y);
      const double sw = std::max(6.0, snapPx(hitR.w));
      const double sh = std::max(10.0, snapPx(hitR.h));
      themes_.hardpixelSprites().blitNearest(ctx, sx + 1.0, sy + 2.0, sw + 2.0, sh + 2.0,
                                             themes_.hardpixelSprites().blackKeyShadow(), 42u);
      themes_.hardpixelSprites().blitNearest(ctx, sx, sy + (lit ? 1.0 : 0.0), sw, sh,
                                             themes_.hardpixelSprites().blackKeySprite(lit), lit ? 43u : 44u);
      if (lit) {
        const EnamelRamp enamel = makeIndustrialEnamelRamp(pressCol);
        ctx.set_fill_style(col(enamel.led));
        ctx.fill_rect(sx + 2.0, sy + sh - 6.0, std::max(2.0, sw - 4.0), 3.0);
      }
      continue;
    }

    if (isBiosKbd) {
      // PIXEL TERMINAL BLACK KEYS: Sharp 2x2 pixel block with uniform octave alignment
      const double sx = snapK(hitR.x), sy = snapK(hitR.y);
      const double sw = bw;
      const double sh = std::max(10.0, snapK(hitR.y + hitR.h) - sy);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(sx + 2.0, sy + 2.0, sw, sh);
      ctx.set_fill_style(col(lit ? pressCol : 0xFF111824u));
      ctx.fill_rect(sx, sy, sw, sh);
      ctx.set_fill_style(col(lit ? 0xFFFFFFFFu : rt.colors.border));
      ctx.fill_rect(sx, sy + sh - 4.0, sw, 2.0);
      ctx.set_fill_style(col(0xFF090C12u));
      ctx.fill_rect(sx, sy, sw, 2.0);
      ctx.fill_rect(sx, sy + sh - 2.0, sw, 2.0);
      ctx.fill_rect(sx, sy, 2.0, sh);
      ctx.fill_rect(sx + sw - 2.0, sy, 2.0, sh);
      continue;
    }

    if (isMatrixKbd) {
      // MATRIX LED BLACK KEYS: Clean minimalist obsidian keys with crisp instrument-accent tip & outline
      const auto* instM = model_.findInstrument(model_.activeInstrumentId());
      const uint32_t kAcc2 = instM ? ThemeEngine::blendColor(instM->accentColor, 0xFFFFFFFFu, 0.24f) : rt.colors.accent2;
      ctx.set_fill_style(col(lit ? ThemeEngine::blendColor(0xFF0A0D16u, kAcc2, 0.55f) : 0xFF04070Du));
      ctx.fill_round_rect(kr.x, kr.y, kr.w, kr.h, 1.5);
      ctx.set_fill_style(col(lit ? 0xFFFFFFFFu : ThemeEngine::withAlpha(kAcc2, 180)));
      ctx.fill_rect(kr.x + 2.0, kr.bottom() - 3.0, std::max(2.0, kr.w - 4.0), 2.0);
      ctx.set_stroke_style(col(lit ? 0xFFFFFFFFu : ThemeEngine::withAlpha(kAcc2, 145)));
      ctx.set_stroke_width(lit ? 1.2 : 0.85);
      ctx.stroke_round_rect(kr.x + 0.5, kr.y + 0.5, kr.w - 1.0, kr.h - 1.0, 1.5);
      continue;
    }

    if (isCryoKbd) {
      // CRYO GLASS LAB BLACK KEYS: Deep frosted sapphire crystal with bright ice-cyan Fresnel bevel!
      ctx.set_fill_style(col(0x66020812u));
      ctx.fill_round_rect(kr.x + 1.4, kr.y + 2.0, kr.w + 0.8, kr.h + 1.2, 2.4);
      BLGradient bg(BLLinearGradientValues(kr.x, kr.y, kr.x, kr.bottom()));
      if (lit) {
        bg.add_stop(0.0, col(0xFF289AD8u));
        bg.add_stop(1.0, col(0xFF38E8FFu));
      } else {
        bg.add_stop(0.0, col(0xFF132E4Du));
        bg.add_stop(0.75, col(0xFF0A1B30u));
        bg.add_stop(1.0, col(0xFF061120u));
      }
      ctx.set_fill_style(bg);
      ctx.fill_round_rect(kr.x, kr.y, kr.w, kr.h, 2.4);
      const RectF innerIce{kr.x + 2.0, kr.y + 1.5, std::max(4.0, kr.w - 4.0), std::max(8.0, kr.h - 8.0)};
      ctx.set_stroke_style(col(lit ? 0xFFFFFFFFu : 0x667DF9FFu));
      ctx.set_stroke_width(0.85);
      ctx.stroke_round_rect(innerIce.x, innerIce.y, innerIce.w, innerIce.h, 1.4);
      ctx.set_stroke_style(col(0xFF040A12u));
      ctx.stroke_round_rect(kr.x + 0.4, kr.y + 0.4, kr.w - 0.8, kr.h - 0.8, 2.2);
      continue;
    }

    // Cast shadow onto underlying white keys (default ebony black keys)
    if (!lit) {
      ctx.set_fill_style(col(0x6E000000u));
      ctx.fill_round_rect(kr.x + 1.8, kr.y + 2.5, kr.w + 1.0, kr.h + 1.5, 2.2);
    } else {
      ctx.set_fill_style(col(0x44000000u));
      ctx.fill_round_rect(kr.x + 0.8, kr.y + 1.0, kr.w, kr.h, 2.0);
    }

    BLGradient bg(BLLinearGradientValues(kr.x, kr.y, kr.x, kr.bottom()));
    if (lit && useGlow) {
      bg.add_stop(0.0, col(ThemeEngine::blendColor(0xFF1F232Bu, pressCol, 0.45f)));
      bg.add_stop(1.0, col(ThemeEngine::blendColor(0xFF0E1015u, pressCol, 0.78f)));
    } else if (lit && !useGlow) {
      bg.add_stop(0.0, col(0xFF090A0Eu));
      bg.add_stop(1.0, col(0xFF15181Fu));
    } else {
      bg.add_stop(0.0, col(0xFF2B2F38u));
      bg.add_stop(0.75, col(0xFF121419u));
      bg.add_stop(1.0, col(0xFF090B0Eu));
    }
    ctx.set_fill_style(bg);
    ctx.fill_round_rect(kr.x, kr.y, kr.w, kr.h, 2.2);

    const double frontBevel = lit ? 4.5 : 8.5;
    const RectF topFace{kr.x + 2.2, kr.y + 1.5, std::max(4.0, kr.w - 4.4), std::max(8.0, kr.h - frontBevel - 2.0)};
    BLGradient tf(BLLinearGradientValues(topFace.x, topFace.y, topFace.x, topFace.bottom()));
    if (lit && useGlow) {
      tf.add_stop(0.0, col(ThemeEngine::blendColor(0xFF2C313Cu, pressCol, 0.35f)));
      tf.add_stop(1.0, col(ThemeEngine::blendColor(0xFF181B22u, pressCol, 0.65f)));
    } else if (lit && !useGlow) {
      tf.add_stop(0.0, col(0xFF0E1015u));
      tf.add_stop(1.0, col(0xFF1A1E26u));
    } else {
      tf.add_stop(0.0, col(0xFF3A404Bu));
      tf.add_stop(0.18, col(0xFF242831u));
      tf.add_stop(1.0, col(0xFF181B22u));
    }
    ctx.set_fill_style(tf);
    ctx.fill_round_rect(topFace.x, topFace.y, topFace.w, topFace.h, 1.4);

    if (lit && useGlow) {
      ctx.set_fill_style(col(pressCol));
      ctx.fill_round_rect(topFace.x, topFace.bottom() + 1.0, topFace.w, 2.5, 1.0);
    } else if (!lit) {
      ctx.set_stroke_style(col(0x2EFFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_line(topFace.x + 1.0, topFace.bottom() - 0.5, topFace.right() - 1.0, topFace.bottom() - 0.5);
    }

    ctx.set_stroke_style(col(0xFF050609u));
    ctx.set_stroke_width(0.85);
    ctx.stroke_round_rect(kr.x + 0.4, kr.y + 0.4, kr.w - 0.8, kr.h - 0.8, 2.2);
  }

  // Deep chassis overhang shadow line across top edge of entire keybed (skipped on Pixel Terminal & Matrix LED)
  if (!isBiosKbd && !isMatrixKbd && !(rt.skin && rt.skin->frameless)) {
    BLGradient topOv(BLLinearGradientValues(pianoR.x, pianoR.y, pianoR.x, pianoR.y + 6.0));
    topOv.add_stop(0.0, col(0x99000000u));
    topOv.add_stop(1.0, col(0x00000000u));
    ctx.set_fill_style(topOv);
    ctx.fill_rect(pianoR.x, pianoR.y, pianoR.w, 6.0);
  }

  auto midiFromFullPt = [blackBoxes, whiteBoxes](double lx, double ly) -> int {
    for (const auto& kb : blackBoxes) {
      if (kb.r.contains(lx, ly)) return kb.midi;
    }
    for (const auto& kb : whiteBoxes) {
      if (kb.r.contains(lx, ly)) return kb.midi;
    }
    return -1;
  };

  registerCustomHit(pianoR, "kbd.full.piano", "", "",
                    [pressKey, midiFromFullPt](double lx, double ly, int btn, Modifiers) {
                      if (btn != 0) return;
                      const int m = midiFromFullPt(lx, ly);
                      if (m >= 0) pressKey(m);
                    },
                    [pressKey, midiFromFullPt](double lx, double ly) {
                      const int m = midiFromFullPt(lx, ly);
                      if (m >= 0) pressKey(m);
                    },
                    releaseKey);
}

// ============================================================================
// Safe MULTI Action Strip (floats cleanly above KeyboardDock)
// ============================================================================

void UiApp::renderMultiActionBar(BLContext& ctx, const ResolvedTheme& rt) {
  const double barY = kDesignH - currentDockHeight() - 38.0;
  const RectF bar{340.0, barY, 520.0, 32.0};
  ctx.set_fill_style(col(0xF20D121Cu));
  ctx.fill_round_rect(bar.x, bar.y, bar.w, bar.h, 6.0);
  ctx.set_stroke_style(col(0xFF38BDF8u));
  ctx.set_stroke_width(1.2);
  ctx.stroke_round_rect(bar.x + 0.5, bar.y + 0.5, bar.w - 1.0, bar.h - 1.0, 6.0);

  const std::string cnt = multiSelected_.empty()
                              ? std::string(tr("MULTI — CLICK OR DRAG BOX", "TRYB MULTI — KLIKAJ / RAMKA"))
                              : (std::string(tr("SELECTED: ", "WYBRANO: ")) + std::to_string(multiSelected_.size()));
  drawText(ctx, themes_.makeMonoFont(9.2f, true), cnt, bar.x + 12.0, bar.cy(), 175.0, 0xFF7DD3FCu, TextAlign::Left);

  double bx = bar.x + 194.0;
  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 5.0, 62.0, 22.0}, "multi.rnd", tr("RAND", "LOSUJ"), false, 0xFFF59E0Bu,
                              tr("Randomize selected", "Losuj zaznaczone"), tr("Randomize values of selected controls", "Wylosuj wartości wybranych kontrolek"),
                              [this]() {
                                if (multiSelected_.empty()) return;
                                pushUndoSnapshot();
                                for (const auto& cid : multiSelected_) model_.randomizeCanonical(cid);
                              }, 8.8f, true);
  bx += 66.0;
  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 5.0, 68.0, 22.0}, "multi.mac", "+ MACRO", false, 0xFFF59E0Bu,
                              tr("Create new Macro", "Utwórz nowe Makro"), tr("Create a new Macro and bind selected controls to it", "Utwórz nowe Makro i przypisz do niego zaznaczone kontrolki"),
                              [this]() {
                                if (multiSelected_.empty()) return;
                                pushUndoSnapshot();
                                const std::string activeInst = model_.activeInstrumentId();
                                // Always allocate a brand-new macro instead of reusing existing ones like CHARACTER
                                const int mid = model_.addNextVisibleMacroForInstrument(activeInst);
                                if (mid < 1) return;
                                const std::string src = "macro" + std::to_string(mid);
                                for (const auto& cid : multiSelected_) model_.addModRoute(src, cid);
                                clearMultiMode();
                                macroDrawerOpen_ = true;
                              }, 8.8f, true);
  bx += 72.0;
  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 5.0, 52.0, 22.0}, "multi.vel", "+ VEL", false, 0xFF38BDF8u,
                              "Przypisz do Velocity", "", [this]() {
                                if (multiSelected_.empty()) return;
                                pushUndoSnapshot();
                                for (const auto& cid : multiSelected_) model_.addModRoute("velocity", cid);
                                clearMultiMode();
                                macroDrawerOpen_ = true;
                              }, 8.8f, true);
  bx += 56.0;
  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 5.0, 52.0, 22.0}, "multi.mw", "+ MW", false, 0xFF38BDF8u,
                              "Przypisz do ModWheel", "", [this]() {
                                if (multiSelected_.empty()) return;
                                pushUndoSnapshot();
                                for (const auto& cid : multiSelected_) model_.addModRoute("modWheel", cid);
                                clearMultiMode();
                                macroDrawerOpen_ = true;
                              }, 8.8f, true);
  bx += 56.0;
  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 5.0, 66.0, 22.0}, "multi.clr", tr("CLOSE", "ZAMKNIJ"), false, 0xFF64748Bu,
                              tr("Exit MULTI mode", "Wyjdź z trybu MULTI"), "", [this]() {
                                multiMode_ = false;
                                multiSelected_.clear();
                                dirty_ = true;
                              }, 8.6f, true);
}

void UiApp::renderModScrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& sb, double viewW, double contentW) {
  const RectF leftBtn{sb.x, sb.y, 20.0, sb.h};
  const RectF rightBtn{sb.right() - 20.0, sb.y, 20.0, sb.h};
  const RectF track{leftBtn.right(), sb.y, sb.w - 40.0, sb.h};
  const double frac = contentW > 1.0 ? std::clamp(viewW / contentW, 0.12, 1.0) : 1.0;
  const double thumbW = std::clamp(track.w * frac, 42.0, track.w);
  const double pos = macroMaxScrollX_ > 0.5 ? macroScrollX_ / macroMaxScrollX_ : 0.0;
  const RectF thumb{track.x + pos * (track.w - thumbW), track.y + 1.0, thumbW, track.h - 2.0};
  drawThemedHScrollbar(ctx, rt, sb, leftBtn, rightBtn, track, thumb, hoveredId_ == "macro.sb.left",
                       hoveredId_ == "macro.sb.right", hoveredId_ == "macro.hscroll");
  auto step = [this](double d) {
    macroScrollX_ = std::clamp(macroScrollX_ + d, 0.0, macroMaxScrollX_);
    dirty_ = true;
  };
  registerCustomHit(leftBtn, "macro.sb.left", "", "",
                    [step](double, double, int btn, Modifiers) { if (btn == 0) step(-140.0); });
  registerCustomHit(rightBtn, "macro.sb.right", "", "",
                    [step](double, double, int btn, Modifiers) { if (btn == 0) step(140.0); });
  auto drag = [this, track, thumbW](double lx) {
    const double f = std::clamp((lx - track.x - thumbW * 0.5) / std::max(1.0, track.w - thumbW), 0.0, 1.0);
    macroScrollX_ = f * macroMaxScrollX_;
    dirty_ = true;
  };
  registerCustomHit(track, "macro.hscroll", "", "",
                    [drag](double lx, double, int btn, Modifiers) { if (btn == 0) drag(lx); },
                    [drag](double lx, double) { drag(lx); });
}

// Compact MOD: one row of small tiles with just the macro name and its knob.
void UiApp::renderMacroStrip(BLContext& ctx, const ResolvedTheme& rt, const RectF& dr) {
  if (rt.nova) rt.nova->endSections();
  const std::string activeInst = model_.activeInstrumentId();
  std::vector<int> ids;
  for (const auto& cid : model_.modCardOrder()) {
    if (cid.rfind("macro", 0) != 0) continue;
    const int id = std::atoi(cid.c_str() + 5);
    if (id < 1 || id > StudioModel::MAX_MACROS) continue;
    const auto& m = model_.macros()[static_cast<size_t>(id - 1)];
    if (modScopeGlobal_ ? m.visible : model_.isMacroRelevantToInstrument(id, activeInst)) ids.push_back(id);
  }

  const double tileW = 64.0, gap = 4.0, pitch = tileW + gap;
  // Tiles start at the left edge; the right margin keeps them clear of the FULL button.
  const double areaX = dr.x + 8.0, areaW = dr.w - 68.0;
  const int fit = std::max(1, static_cast<int>((areaW + gap) / pitch));
  const bool overflow = static_cast<int>(ids.size()) > fit;
  const double rowW = overflow || ids.empty() ? areaW : ids.size() * pitch - gap;
  const double rowY = overflow ? dr.y + 3.0 : dr.y + (dr.h - 74.0) * 0.5;
  const RectF vp{areaX, rowY, rowW, 74.0};
  const double contentW = ids.size() * pitch;
  macroMaxScrollX_ = std::max(0.0, (static_cast<int>(ids.size()) - fit) * pitch);
  macroScrollX_ = std::clamp(macroScrollX_, 0.0, macroMaxScrollX_);
  registerCustomHit(vp, "macro.viewport", "", "", [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                    [this, pitch](double dx, double dy) {
                      const double d = std::abs(dx) > 0.01 ? dx : -dy;
                      macroScrollX_ = std::clamp(macroScrollX_ + (d > 0 ? pitch : -pitch), 0.0, macroMaxScrollX_);
                      dirty_ = true;
                    });

  const size_t first = static_cast<size_t>(std::lround(macroScrollX_ / pitch));
  for (size_t i = first; i < ids.size() && i < first + static_cast<size_t>(fit); ++i) {
    const auto& m = model_.macros()[static_cast<size_t>(ids[i] - 1)];
    const RectF tile{vp.x + (i - first) * pitch, vp.y, tileW, vp.h};
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(m.color, 150)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(tile.x + 0.5, tile.y + 0.5, tile.w - 1.0, tile.h - 1.0, 3.0);
    drawText(ctx, themes_.makeMonoFont(7.4f, true), m.name, tile.cx(), tile.y + 8.0, tile.w - 6.0, m.color, TextAlign::Center);
    drawAndRegisterKnob(ctx, rt, {tile.x + 4.0, tile.y + 15.0, tile.w - 8.0, tile.h - 17.0},
                        "studio.macro" + std::to_string(m.id), "", m.name, false, m.color);
  }
  if (ids.empty()) {
    drawText(ctx, themes_.makeSansFont(9.0f, false),
             tr("No macros for this instrument - add one in FULL", "Brak makr dla tego instrumentu - dodaj w trybie FULL"),
             vp.cx(), vp.cy(), vp.w, rt.colors.dim, TextAlign::Center);
  }
  if (macroMaxScrollX_ > 0.5) renderModScrollbar(ctx, rt, {vp.x, dr.bottom() - 18.0, vp.w, 17.0}, vp.w, contentW);

  // Same screen rect as MINI in the full panel header.
  drawAndRegisterActionButton(ctx, rt, {dr.right() - 54.0, dr.y + 10.0, 44.0, 20.0}, "mod.mini", "FULL", false, rt.colors.accent,
                              tr("Full MOD panel", "Pełny panel MOD"), "",
                              [this]() {
                                modMacrosOnly_ = false;
                                modSectionTab_ = ModSectionTab::All;
                                macroScrollX_ = 0.0;
                                dirty_ = true;
                              }, 8.0f, true);
}

// ============================================================================
// Foreground MOD Drawer (ALL | CTRL & MACROS | LFO | ENV | ANALOG)
// Supports 1-row horizontal scroll <-> multi-row vertical-scroll grid + reorder!
// ============================================================================

void UiApp::renderMacroDrawer(BLContext& ctx, const ResolvedTheme& rt) {
  if (rt.nova) rt.nova->endSections();
  const double dockH = currentDockHeight();
  // Docked: the panel sits below the instrument. Otherwise it overlays it as before.
  const bool docked = modDocked();
  const double drH = docked ? wantedDockH() - 8.0
                            : (modMultiRow_ ? std::min(480.0, kDesignH - dockH - 76.0) : 252.0);
  const double drY = docked ? kDesignH + 4.0 : kDesignH - dockH - drH - 4.0;
  const RectF dr{8.0, drY, kDesignW - 16.0, drH};
  macroDrawerRect_ = dr;

  // Shadow & crisp dark hardware drawer panel (anchors cleanly above bottom MOD button!)
  ctx.set_fill_style(col(0xB4000000u));
  ctx.fill_round_rect(dr.x + 2.0, dr.y + 4.0, dr.w, dr.h, 8.0);
  ctx.set_fill_style(col(0xFA0B0F17u));
  ctx.fill_round_rect(dr.x, dr.y, dr.w, dr.h, 8.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 175)));
  ctx.set_stroke_width(1.2);
  ctx.stroke_round_rect(dr.x + 0.5, dr.y + 0.5, dr.w - 1.0, dr.h - 1.0, 8.0);
  registerCustomHit(dr, "mac.bg", "", "", [](double, double, int, Modifiers) {});

  if (modMacrosOnly_) {
    renderMacroStrip(ctx, rt, dr);
    return;
  }

  // Top-edge centered expand/collapse chevron pill (1-row horizontal <-> multi-row grid)
  if (kModGridEnabled) {
    const RectF expR{dr.cx() - 44.0, dr.y - 10.0, 88.0, 14.0};
    const bool hov = (hoveredId_ == "mod.expand");
    ctx.set_fill_style(col(hov ? 0xFF1F2838u : 0xFF101622u));
    ctx.fill_round_rect(expR.x, expR.y, expR.w, expR.h, 5.0);
    ctx.set_stroke_style(col(hov ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 190)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(expR.x + 0.5, expR.y + 0.5, expR.w - 1.0, expR.h - 1.0, 5.0);
    drawText(ctx, themes_.makeMonoFont(7.4f, true),
             modMultiRow_ ? tr("v 1-ROW", "v 1 RZAD") : tr("^ GRID", "^ SIATKA"),
             expR.cx(), expR.cy(), expR.w - 8.0,
             hov ? 0xFFFFFFFFu : rt.colors.accent, TextAlign::Center);
    registerCustomHit(expR, "mod.expand",
                      modMultiRow_ ? tr("Switch to 1-row horizontal view", "Przełącz na widok 1-rzędowy")
                                   : tr("Expand to multi-row vertical grid", "Rozwiń do wielorzędowej siatki"),
                      tr("Toggle compact 1-row horizontal scroll vs multi-row grid",
                         "Przełącz między 1-rzędowym paskiem a wielorzędową siatką"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) { modMultiRow_ = !modMultiRow_; modScrollY_ = 0.0; dirty_ = true; }
                      });
  }

  const std::string activeInst = model_.activeInstrumentId();
  const auto* activeMeta = model_.findInstrument(activeInst);
  const std::string pInst = activeInst + ".";
  const std::string pChFx = "fx." + activeInst + ".";
  const std::string pMix = "mixer." + activeInst + ".";
  auto routeBelongsToActive = [&](const std::string& target) -> bool {
    if (modScopeGlobal_) return true;
    return target.rfind(pInst, 0) == 0 || target.rfind(pChFx, 0) == 0 ||
           target.rfind(pMix, 0) == 0 || target.starts_with("fx.extin.") || target.rfind("fx.global.", 0) == 0 ||
           target.rfind("mod.", 0) == 0;
  };

  int visMacroCount = 0;
  for (const auto& m : model_.macros()) {
    if (modScopeGlobal_ ? m.visible : model_.isMacroRelevantToInstrument(m.id, activeInst)) ++visMacroCount;
  }
  int visLfoCount = 0;
  for (const auto& l : model_.modLfos()) {
    if (modScopeGlobal_ ? l.visible : model_.isLfoRelevantToInstrument(l.id, activeInst)) ++visLfoCount;
  }
  int visEnvCount = 0;
  for (const auto& e : model_.modEnvs()) {
    if (modScopeGlobal_ ? e.visible : model_.isEnvRelevantToInstrument(e.id, activeInst)) ++visEnvCount;
  }
  const auto activeEnv = model_.instEnvImpact(activeInst);
  const bool supportsAnalog = activeMeta ? activeMeta->supportsEnvImpact : false;

  // Header bar: [MOD] + Subsection Tabs + [MODE: label + neutral toggle] + [+ MACRO/+ LFO/+ ENV] + [X]
  const RectF hdr{dr.x + 10.0, dr.y + 8.0, dr.w - 20.0, 24.0};
  {
    ButtonDrawSpec tag;
    tag.rect = {hdr.x, hdr.y + 2.0, 44.0, 20.0};
    tag.text = "MOD";
    tag.active = true;
    tag.accent = rt.colors.accent;
    tag.fontSize = 9.2f;
    tag.mono = true;
    drawButton(ctx, themes_, rt, tag);
  }

  // Subsection Tabs
  struct ModTabSpec { ModSectionTab t; std::string lbl; uint32_t col; double w; };
  const ModTabSpec modTabs[5] = {
      {ModSectionTab::All, "ALL", rt.colors.accent, 42.0},
      {ModSectionTab::CtrlMacros, "CTRL + MAC (" + std::to_string(visMacroCount) + ")", 0xFF38BDF8u, 118.0},
      {ModSectionTab::Lfo, "LFO (" + std::to_string(visLfoCount) + ")", 0xFF34D399u, 64.0},
      {ModSectionTab::Env, "ENV (" + std::to_string(visEnvCount) + ")", 0xFFFBBF24u, 64.0},
      {ModSectionTab::Analog, (supportsAnalog && activeEnv.enabled) ? "ANALOG *" : "ANALOG", 0xFF4ADE80u, 68.0},
  };
  double tx = hdr.x + 52.0;
  for (int i = 0; i < 5; ++i) {
    const RectF tabRect{tx, hdr.y + 2.0, modTabs[i].w, 20.0};
    drawAndRegisterActionButton(ctx, rt, tabRect, "mod.tab." + std::to_string(i), modTabs[i].lbl,
                                modSectionTab_ == modTabs[i].t, modTabs[i].col,
                                modTabs[i].lbl,
                                tr("Filter modulation sources by category", "Filtruj źródła modulacji według kategorii"),
                                [this, t = modTabs[i].t]() {
                                  modSectionTab_ = t;
                                  macroScrollX_ = 0.0;
                                  modScrollY_ = 0.0;
                                  dirty_ = true;
                                }, 8.0f, true);
    tx += modTabs[i].w + 4.0;
  }

  // (v43.6) Pinned scope switcher: neutral text label "MODE: <scope>" + unlabelled toggle
  // (author: the scope switch must NOT be highlighted — just a plain switch with no caption on it).
  {
    const std::string scopeTxt = std::string(tr("MODE: ", "TRYB: ")) +
        (modScopeGlobal_ ? tr("GLOBAL", "GLOBAL") : tr("CURRENT INSTRUMENT", "AKTYWNY INSTRUMENT"));
    const double scopeLblW = 138.0;
    drawText(ctx, themes_.makeMonoFont(7.4f, true), scopeTxt, tx + 6.0, hdr.cy(), scopeLblW, rt.colors.dim, TextAlign::Left);
    const RectF swR{tx + 6.0 + scopeLblW + 4.0, hdr.y + 4.0, 34.0, 16.0};
    drawButton(ctx, themes_, rt, {swR, "", false, hoveredId_ == "mod.scope", true,
                                  rt.colors.border, 3.0f, 7.0f, true});
    const double markerW = 10.0;
    const double markerX = modScopeGlobal_ ? (swR.right() - markerW - 4.0) : (swR.x + 4.0);
    ctx.set_fill_style(col(modScopeGlobal_ ? 0xFF94A3B8u : 0xFF64748Bu));
    ctx.fill_round_rect(markerX, swR.y + 4.0, markerW, swR.h - 8.0, 1.5);
    registerCustomHit(swR, "mod.scope", scopeTxt,
                      tr("Toggle active-instrument vs global MOD route scope",
                         "Przełącz zakres połączeń MOD: aktywny instrument vs globalny"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) { setModScopeGlobal(!modScopeGlobal_); }
                      });
  }

  const int used = model_.occupiedMacros();
  drawText(ctx, themes_.makeMonoFont(9.2f, true),
           "MACROS  " + std::to_string(used) + " / " + std::to_string(StudioModel::MAX_MACROS),
           tx + 204.0, hdr.cy(), 115.0, used == StudioModel::MAX_MACROS ? 0xFFFBBF24u : rt.colors.text,
           TextAlign::Left);

  // Right header actions
  double rx = hdr.right();

  drawAndRegisterActionButton(ctx, rt, {rx - 44.0, hdr.y + 2.0, 44.0, 20.0}, "mod.mini",
                              "MINI", false, 0xFF94A3B8u,
                              tr("Compact / full MOD panel", "Panel MOD kompaktowy / pełny"),
                              tr("Compact shows only macros and controllers", "Kompakt pokazuje tylko makra i kontrolery"),
                              [this]() {
                                modMacrosOnly_ = !modMacrosOnly_;
                                colorPickerMacroId_ = 0;
                                macroScrollX_ = 0.0;
                                modScrollY_ = 0.0;
                                dirty_ = true;
                              }, 8.0f, true);
  rx -= 48.0;

  if (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::Env) {
    drawAndRegisterActionButton(ctx, rt, {rx - 54.0, hdr.y + 2.0, 54.0, 20.0}, "mod.addenv",
                                "+ ENV", false, 0xFFFBBF24u,
                                tr("Add Global ENV (1–16)", "Dodaj Globalne ENV (1–16)"),
                                tr("Adds another global ADSR / Audio Follower / Transient modulator",
                                   "Dodaje kolejny globalny modulator ADSR / Audio Follower / Transient"),
                                [this, activeInst]() {
                                  int nid = model_.addNextVisibleEnvForInstrument(activeInst);
                                  if (nid > 0) {
                                    if (!modMultiRow_) macroScrollX_ = macroMaxScrollX_ + 340.0;
                                    else modScrollY_ = modMaxScrollY_ + 240.0;
                                  }
                                }, 8.0f, true);
    rx -= 58.0;
  }
  if (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::Lfo) {
    drawAndRegisterActionButton(ctx, rt, {rx - 54.0, hdr.y + 2.0, 54.0, 20.0}, "mod.addlfo",
                                "+ LFO", false, 0xFF34D399u,
                                tr("Add Global LFO (1–16)", "Dodaj Globalne LFO (1–16)"),
                                tr("Adds another global LFO (12 shapes, Sync, Audio-Rate AM)",
                                   "Dodaje kolejne globalne LFO (12 kształtów, Sync, Audio-Rate AM)"),
                                [this, activeInst]() {
                                  int nid = model_.addNextVisibleLfoForInstrument(activeInst);
                                  if (nid > 0) {
                                    if (!modMultiRow_) macroScrollX_ = macroMaxScrollX_ + 340.0;
                                    else modScrollY_ = modMaxScrollY_ + 240.0;
                                  }
                                }, 8.0f, true);
    rx -= 58.0;
  }
  if (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::CtrlMacros) {
    drawAndRegisterActionButton(ctx, rt, {rx - 66.0, hdr.y + 2.0, 66.0, 20.0}, "macro.addslot",
                                "+ MACRO", false, 0xFF38BDF8u,
                                tr("Add Macro (1–128)", "Dodaj Makro (1–128)"),
                                tr("Reveals next unused Macro slot (1–8 DAW automatable)",
                                   "Odsłania kolejny wolny slot Makra (1–8 automatyzowalne w DAW)"),
                                [this, activeInst]() {
                                  int nid = model_.addNextVisibleMacroForInstrument(activeInst);
                                  if (nid > 0) revealMacro_ = nid;
                                }, 8.0f, true);
    rx -= 70.0;
  }

  // Build ordered list of visible cards according to active subsection tab + user card order
  enum class ModCardKind { CtrlMacro, Lfo, Env, Analog };
  struct CardInfo {
    ModCardKind kind = ModCardKind::CtrlMacro;
    std::string sourceId;
    std::string title;
    std::string dawId;
    uint32_t accent = 0xFF38BDF8u;
    double value = 0.0;
    bool enabled = true;
    int slotId = 0; // macro 1..128, lfo 1..16, env 1..16
  };
  std::vector<CardInfo> cards;

  auto appendCardById = [&](const std::string& cid) {
    if (cid == "modWheel") {
      if (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::CtrlMacros) {
        cards.push_back({ModCardKind::CtrlMacro, "modWheel", "MOD WHEEL", "studio.modWheel", 0xFF38BDF8u,
                         model_.modWheelValue(), model_.isModSourceEnabled("modWheel"), 0});
      }
      return;
    }
    if (cid == "velocity") {
      if (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::CtrlMacros) {
        cards.push_back({ModCardKind::CtrlMacro, "velocity", "VELOCITY", "studio.velocity", 0xFF22D3EEu,
                         model_.velocityValue(), model_.isModSourceEnabled("velocity"), 0});
      }
      return;
    }
    if (cid.rfind("macro", 0) == 0 && (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::CtrlMacros)) {
      const int id = std::atoi(cid.c_str() + 5);
      if (id >= 1 && id <= StudioModel::MAX_MACROS) {
        const auto& m = model_.macros()[static_cast<size_t>(id - 1)];
        const bool show = modScopeGlobal_ ? m.visible : model_.isMacroRelevantToInstrument(id, activeInst);
        if (show) {
          cards.push_back({ModCardKind::CtrlMacro, cid, m.name, "studio.macro" + std::to_string(m.id),
                           m.color, m.value, m.enabled, m.id});
        }
      }
      return;
    }
    if (cid.rfind("lfo", 0) == 0 && (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::Lfo)) {
      const int id = std::atoi(cid.c_str() + 3);
      if (id >= 1 && id <= StudioModel::MAX_MOD_LFOS) {
        const auto& l = model_.modLfos()[static_cast<size_t>(id - 1)];
        const bool show = modScopeGlobal_ ? l.visible : model_.isLfoRelevantToInstrument(id, activeInst);
        if (show) {
          cards.push_back({ModCardKind::Lfo, cid, l.name, "", l.color, model_.liveModSourceValue(cid), l.enabled, l.id});
        }
      }
      return;
    }
    if (cid.rfind("env", 0) == 0 && (modSectionTab_ == ModSectionTab::All || modSectionTab_ == ModSectionTab::Env)) {
      const int id = std::atoi(cid.c_str() + 3);
      if (id >= 1 && id <= StudioModel::MAX_MOD_ENVS) {
        const auto& e = model_.modEnvs()[static_cast<size_t>(id - 1)];
        const bool show = modScopeGlobal_ ? e.visible : model_.isEnvRelevantToInstrument(id, activeInst);
        if (show) {
          cards.push_back({ModCardKind::Env, cid, e.name, "", e.color, model_.liveModSourceValue(cid), e.enabled, e.id});
        }
      }
      return;
    }
  };

  for (const auto& cid : model_.modCardOrder()) {
    appendCardById(cid);
  }
  if (modSectionTab_ == ModSectionTab::Analog || (modSectionTab_ == ModSectionTab::All && supportsAnalog)) {
    cards.push_back({ModCardKind::Analog, "analog.env", "REAL ENV", "", 0xFF4ADE80u, 0.0, activeEnv.enabled, 0});
  }

  const bool showVScroll = modMultiRow_;
  const RectF vp{dr.x + 10.0, dr.y + 36.0, dr.w - (showVScroll ? 28.0 : 20.0), dr.h - (showVScroll ? 44.0 : 54.0)};
  const double cardGap = 8.0;
  const int gridCols = modCompact_ ? 4 : 3;
  const double cardW = modMultiRow_
                           ? ((vp.w - cardGap * (gridCols - 1)) / gridCols)
                           : (modCompact_ ? 268.0 : 326.0);
  const double cardH = modMultiRow_ ? 202.0 : vp.h;

  const double contentW = modMultiRow_ ? vp.w : (cards.size() * cardW + std::max<size_t>(0, cards.size() - 1) * cardGap);
  const int gridRows = modMultiRow_ ? static_cast<int>((cards.size() + gridCols - 1) / gridCols) : 1;
  const double contentH = modMultiRow_ ? (gridRows * cardH + std::max(0, gridRows - 1) * cardGap) : vp.h;

  if (revealMacro_ > 0) {
    for (size_t i = 0; i < cards.size(); ++i) {
      if (cards[i].kind != ModCardKind::CtrlMacro || cards[i].slotId != revealMacro_) continue;
      if (modMultiRow_) modScrollY_ = (i / gridCols) * (cardH + cardGap);
      else macroScrollX_ = i * (cardW + cardGap);
      break;
    }
    revealMacro_ = 0;
  }
  macroMaxScrollX_ = modMultiRow_ ? 0.0 : std::max(0.0, contentW - vp.w);
  macroScrollX_ = std::clamp(macroScrollX_, 0.0, macroMaxScrollX_);
  modMaxScrollY_ = modMultiRow_ ? std::max(0.0, contentH - vp.h) : 0.0;
  modScrollY_ = std::clamp(modScrollY_, 0.0, modMaxScrollY_);

  // Wheel-scroll backdrop over entire drawer viewport
  registerCustomHit(vp, "macro.viewport", "", "",
                    [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                    [this](double dx, double dy) {
                      if (modMultiRow_) {
                        modScrollY_ = std::clamp(modScrollY_ - dy * 48.0, 0.0, modMaxScrollY_);
                      } else {
                        double step = (std::abs(dx) > 0.01 ? dx : -dy) * 52.0;
                        macroScrollX_ = std::clamp(macroScrollX_ + step, 0.0, macroMaxScrollX_);
                      }
                    });

  const size_t cardHitsStart = hits_.size();
  modCardRects_.clear();
  ctx.save();
  ctx.clip_to_rect(BLRect(vp.x, vp.y, vp.w, vp.h));

  auto rgbToHsv = [](uint32_t argb, double& outH, double& outS, double& outV) {
    const double r = static_cast<double>((argb >> 16) & 0xFFu) / 255.0;
    const double g = static_cast<double>((argb >> 8) & 0xFFu) / 255.0;
    const double b = static_cast<double>(argb & 0xFFu) / 255.0;
    const double cMax = std::max({r, g, b});
    const double cMin = std::min({r, g, b});
    const double d = cMax - cMin;
    outV = cMax;
    outS = (cMax > 1e-6) ? (d / cMax) : 0.0;
    if (d < 1e-6) outH = 0.0;
    else if (cMax == r) outH = 60.0 * std::fmod((g - b) / d + 6.0, 6.0);
    else if (cMax == g) outH = 60.0 * (((b - r) / d) + 2.0);
    else outH = 60.0 * (((r - g) / d) + 4.0);
  };

  // Shared helper to render routes list on the right portion of any Ctrl/Macro/LFO/ENV card
  auto drawCardRoutes = [&](const CardInfo& c, const RectF& routesVp) {
    std::vector<ModRouteUi> routes;
    for (const auto& rtItem : model_.modRoutes()) {
      if (rtItem.source == c.sourceId && (c.sourceId.starts_with("macro") || routeBelongsToActive(rtItem.target))) routes.push_back(rtItem);
    }
    if (routes.empty()) {
      drawText(ctx, themes_.makeSansFont(8.8f, false), tr("Click + DEST to modulate", "Kliknij + CEL aby zmodulować"),
               routesVp.cx(), routesVp.cy(), routesVp.w - 4.0, rt.colors.dim, TextAlign::Center);
      return;
    }

    const double rowH = 44.0;
    const double rowGap = 3.0;
    const double totalRoutesH = routes.size() * rowH + std::max<size_t>(0, routes.size() - 1) * rowGap;
    const double maxScrollY = std::max(0.0, totalRoutesH - routesVp.h);
    const bool needsVScroll = (maxScrollY > 0.5);
    double& cardScrollY = macroCardScrollY_[c.sourceId];
    cardScrollY = std::clamp(cardScrollY, 0.0, maxScrollY);

    const double sbW = needsVScroll ? 6.0 : 0.0;
    const double sbGap = needsVScroll ? 3.0 : 0.0;
    const double rowW = routesVp.w - sbW - sbGap;

    if (needsVScroll) {
      const std::string srcKey = c.sourceId;
      registerCustomHit(routesVp, "mac.vscroll.vp." + srcKey, "", "",
                        [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                        [this, srcKey, maxScrollY](double, double dy) {
                          double& sy = macroCardScrollY_[srcKey];
                          sy = std::clamp(sy - dy * 34.0, 0.0, maxScrollY);
                        });
    }

    ctx.save();
    ctx.clip_to_rect(BLRect(routesVp.x, routesVp.y, rowW, routesVp.h));

    for (size_t ri = 0; ri < routes.size(); ++ri) {
      const auto& route = routes[ri];
      const RectF rr{routesVp.x, routesVp.y + ri * (rowH + rowGap) - cardScrollY, rowW, rowH};
      if (rr.bottom() < routesVp.y - 2.0 || rr.y > routesVp.bottom() + 2.0) continue;

      ctx.set_fill_style(col(0xFF0A0E16u));
      ctx.fill_round_rect(rr.x, rr.y, rr.w, rr.h, 3.5);
      ctx.set_stroke_style(col(0x28FFFFFFu));
      ctx.stroke_round_rect(rr.x + 0.5, rr.y + 0.5, rr.w - 1.0, rr.h - 1.0, 3.5);

      const auto* pDef = model_.findParam(route.target);
      const std::string tLbl = pDef ? pDef->label : route.target;

      auto clipHit = [&](const RectF& sub) -> RectF {
        const double y0 = std::max(sub.y, routesVp.y);
        const double y1 = std::min(sub.bottom(), routesVp.bottom());
        if (y1 <= y0 + 1.0) return {0.0, 0.0, 0.0, 0.0};
        return {sub.x, y0, sub.w, y1 - y0};
      };

      const RectF tgtR{rr.x + 3.0, rr.y + 2.0, rr.w - 48.0, 15.0};
      const bool tgtHov = (hoveredId_ == "rt.tgt." + route.id);
      if (tgtHov) {
        ctx.set_fill_style(col(0xFF1A2233u));
        ctx.fill_round_rect(tgtR.x, tgtR.y, tgtR.w, tgtR.h, 2.5);
      }
      drawText(ctx, themes_.makeMonoFont(8.0f, true), tLbl, tgtR.x + 3.0, tgtR.cy(), tgtR.w - 14.0,
               tgtHov ? 0xFFFFFFFFu : 0xFFE2E8F0u, TextAlign::Left);
      drawIcon(ctx, IconKind::ChevDown, tgtR.right() - 6.0, tgtR.cy(), 6.5, tgtHov ? c.accent : rt.colors.dim);
      if (const RectF ch = clipHit(tgtR); ch.h > 1.0) {
        registerCustomHit(ch, "rt.tgt." + route.id, std::string(tr("Mod target: ", "Cel modulacji: ")) + tLbl,
                          route.target + std::string(tr(" · Click to change target", " · Kliknij aby zmienić cel")),
                          [this, tgtR, rid = route.id, curTgt = route.target, src = route.source](double, double, int btn, Modifiers) {
                            if (btn != 0) return;
                            openGroupedModTargetDropdown(tgtR, curTgt, [this, rid](const std::string& picked) {
                              model_.setModRouteTarget(rid, picked);
                            }, src);
                          });
      }

      const RectF bpR{rr.right() - 42.0, rr.y + 3.0, 22.0, 13.0};
      drawButton(ctx, themes_, rt, {bpR, "+-", route.bipolar, hoveredId_ == "rt.bp." + route.id, false, 0xFF38BDF8u, 2.5f, 7.2f, true});
      if (const RectF ch = clipHit(bpR); ch.h > 1.0) {
        registerCustomHit(ch, "rt.bp." + route.id, tr("Bipolar mode (+-)", "Tryb Bipolar (+-)"), "",
                          [this, route](double, double, int btn, Modifiers) {
                            if (btn == 0) model_.updateModRoute(route.id, route.min, route.max, route.depth, !route.bipolar);
                          });
      }
      const RectF rmR{rr.right() - 18.0, rr.y + 3.0, 15.0, 13.0};
      drawButton(ctx, themes_, rt, {rmR, "X", false, hoveredId_ == "rt.rm." + route.id, false, 0xFFEF4444u, 2.5f, 7.6f, true});
      if (const RectF ch = clipHit(rmR); ch.h > 1.0) {
        registerCustomHit(ch, "rt.rm." + route.id, tr("Remove route", "Usuń trasę"), "",
                          [this, rid = route.id](double, double, int btn, Modifiers) {
                            if (btn == 0) model_.removeModRoute(rid);
                          });
      }

      auto drawRouteSlider = [&](const std::string& tag, double sx, double sw, double norm01, uint32_t barCol,
                                 const std::string& sid, std::function<void(double)> onSet) {
        const RectF sr{sx, rr.y + 19.0, sw, 22.0};
        drawText(ctx, themes_.makeMonoFont(6.6f, true), tag, sr.cx(), sr.y + 4.5, sw, 0xFFCBD5E1u, TextAlign::Center);
        const RectF trackR{sr.x + 2.0, sr.y + 12.0, sr.w - 4.0, 6.5};
        ctx.set_fill_style(col(0xFF18202Eu));
        ctx.fill_round_rect(trackR.x, trackR.y, trackR.w, trackR.h, 2.2);
        ctx.set_fill_style(col(barCol));
        ctx.fill_round_rect(trackR.x, trackR.y, trackR.w * std::clamp(norm01, 0.0, 1.0), trackR.h, 2.2);
        ctx.set_stroke_style(col(0x55FFFFFFu));
        ctx.set_stroke_width(0.75);
        ctx.stroke_round_rect(trackR.x + 0.5, trackR.y + 0.5, trackR.w - 1.0, trackR.h - 1.0, 2.2);

        if (const RectF ch = clipHit(sr); ch.h > 1.0) {
          auto applyX = [trackR, onSet](double lx) {
            onSet(std::clamp((lx - trackR.x) / std::max(1.0, trackR.w), 0.0, 1.0));
          };
          registerCustomHit(ch, sid, tag + " (" + tLbl + ")", tr("Drag horizontally", "Przeciągnij w poziomie"),
                            [applyX](double lx, double, int btn, Modifiers) { if (btn == 0) applyX(lx); },
                            [applyX](double lx, double) { applyX(lx); });
        }
      };

      char minBuf[24]{}, maxBuf[24]{}, depBuf[24]{};
      std::snprintf(minBuf, sizeof(minBuf), "MIN %d%%", static_cast<int>(std::llround(route.min * 100.0)));
      std::snprintf(maxBuf, sizeof(maxBuf), "MAX %d%%", static_cast<int>(std::llround(route.max * 100.0)));
      std::snprintf(depBuf, sizeof(depBuf), tr("DP %+d%%", "GL %+d%%"), static_cast<int>(std::llround(route.depth * 100.0)));

      const double bw = (rr.w - 12.0) / 3.0;
      drawRouteSlider(minBuf, rr.x + 4.0, bw, route.min, 0xFF38BDF8u, "rt.min." + route.id,
                      [this, route](double v) { model_.updateModRoute(route.id, v, std::max(v, route.max), route.depth, route.bipolar); });
      drawRouteSlider(maxBuf, rr.x + 6.0 + bw, bw, route.max, 0xFF22D3EEu, "rt.max." + route.id,
                      [this, route](double v) { model_.updateModRoute(route.id, std::min(v, route.min), v, route.depth, route.bipolar); });
      drawRouteSlider(depBuf, rr.x + 8.0 + 2.0 * bw, bw, route.depth * 0.5 + 0.5, 0xFFF59E0Bu, "rt.dep." + route.id,
                      [this, route](double v) { model_.updateModRoute(route.id, route.min, route.max, v * 2.0 - 1.0, route.bipolar); });
    }
    ctx.restore();

    if (needsVScroll) {
      const RectF vsb{routesVp.right() - sbW, routesVp.y, sbW, routesVp.h};
      ctx.set_fill_style(col(0xFF070A10u));
      ctx.fill_round_rect(vsb.x, vsb.y, vsb.w, vsb.h, 3.0);
      const double visFrac = std::clamp(routesVp.h / std::max(1.0, totalRoutesH), 0.16, 1.0);
      const double thumbH = std::max(18.0, vsb.h * visFrac);
      const double frac = (maxScrollY > 0.5) ? (cardScrollY / maxScrollY) : 0.0;
      const double thumbY = vsb.y + frac * (vsb.h - thumbH);
      const bool sbHov = (hoveredId_ == "mac.vsb." + c.sourceId);
      ctx.set_fill_style(col(sbHov ? ThemeEngine::brighten(c.accent, 1.2f) : ThemeEngine::withAlpha(c.accent, 210)));
      ctx.fill_round_rect(vsb.x + 0.5, thumbY, vsb.w - 1.0, thumbH, 2.5);

      const std::string srcKey = c.sourceId;
      auto applyVScroll = [this, srcKey, vsb, thumbH, maxScrollY](double ly) {
        double f = std::clamp((ly - vsb.y - thumbH * 0.5) / std::max(1.0, vsb.h - thumbH), 0.0, 1.0);
        macroCardScrollY_[srcKey] = f * maxScrollY;
      };
      registerCustomHit({vsb.x - 3.0, vsb.y, vsb.w + 6.0, vsb.h}, "mac.vsb." + srcKey,
                        tr("Scroll targets", "Przewiń cele"),
                        tr("Drag up/down or use mouse wheel", "Przeciągnij w górę/dół lub użyj kółka myszy"),
                        [applyVScroll](double, double ly, int btn, Modifiers) { if (btn == 0) applyVScroll(ly); },
                        [applyVScroll](double, double ly) { applyVScroll(ly); });
    }
  };

  auto drawMiniHBar = [&](const RectF& barR, const std::string& label, const std::string& valTxt,
                          double norm01, uint32_t barCol, const std::string& hitId,
                          std::function<void(double)> onSet) {
    drawText(ctx, themes_.makeMonoFont(7.0f, true), label, barR.x + 1.0, barR.y + 4.5, barR.w * 0.55, 0xFF94A3B8u, TextAlign::Left);
    drawText(ctx, themes_.makeMonoFont(7.0f, true), valTxt, barR.right() - 1.0, barR.y + 4.5, barR.w * 0.55, 0xFFE2E8F0u, TextAlign::Right);
    const RectF trackRect{barR.x, barR.y + 10.5, barR.w, 7.0};
    if (Bios::active(rt)) {
      Bios::box(ctx,trackRect,rt.colors.lcdBg,rt.colors.border);
      ctx.set_fill_style(col(barCol));
      ctx.fill_rect(std::round(trackRect.x)+1,std::round(trackRect.y)+1,
                    std::round((trackRect.w-2)*std::clamp(norm01,0.,1.)),trackRect.h-2);
    } else {
      ctx.set_fill_style(col(0xFF070A10u));
      ctx.fill_round_rect(trackRect.x, trackRect.y, trackRect.w, trackRect.h, 2.4);
      ctx.set_fill_style(col(barCol));
      ctx.fill_round_rect(trackRect.x, trackRect.y, trackRect.w * std::clamp(norm01, 0.0, 1.0), trackRect.h, 2.4);
      ctx.set_stroke_style(col(0x40FFFFFFu));
      ctx.set_stroke_width(0.75);
      ctx.stroke_round_rect(trackRect.x + 0.5, trackRect.y + 0.5, trackRect.w - 1.0, trackRect.h - 1.0, 2.4);
    }
    auto applyX = [trackRect, onSet](double lx) {
      onSet(std::clamp((lx - trackRect.x) / std::max(1.0, trackRect.w), 0.0, 1.0));
    };
    registerCustomHit(barR, hitId, label + " (" + valTxt + ")", tr("Drag horizontally", "Przeciągnij w poziomie"),
                      [applyX](double lx, double, int btn, Modifiers) { if (btn == 0) applyX(lx); },
                      [applyX](double lx, double) { applyX(lx); });
  };

  for (size_t ci = 0; ci < cards.size(); ++ci) {
    const auto& c = cards[ci];
    RectF cr;
    if (modMultiRow_) {
      const int colI = static_cast<int>(ci) % gridCols;
      const int rowI = static_cast<int>(ci) / gridCols;
      cr = {vp.x + colI * (cardW + cardGap), vp.y + rowI * (cardH + cardGap) - modScrollY_, cardW, cardH};
      if (cr.bottom() < vp.y - 10.0 || cr.y > vp.bottom() + 10.0) continue;
    } else {
      cr = {vp.x + ci * (cardW + cardGap) - macroScrollX_, vp.y, cardW, cardH};
      if (cr.right() < vp.x - 10.0 || cr.x > vp.right() + 10.0) continue;
    }

    if (c.kind != ModCardKind::Analog) {
      modCardRects_.push_back({c.sourceId, cr});
    }

    const bool isDropHover = (!modDragCardId_.empty() && modDragHoverCardId_ == c.sourceId && modDragCardId_ != c.sourceId);
    if (Bios::active(rt)) {
      Bios::box(ctx,cr,rt.colors.sectionBg,isDropHover ? 0xffffffffu : (c.enabled ? c.accent : rt.colors.border),2);
      ctx.set_fill_style(BLRgba32(rt.colors.header));
      ctx.fill_rect(std::round(cr.x)+2,std::round(cr.y)+2,std::round(cr.w)-4,20);
    } else {
      ctx.set_fill_style(col(0xFF111622u));
      ctx.fill_round_rect(cr.x, cr.y, cr.w, cr.h, 6.0);
      ctx.set_stroke_style(col(isDropHover ? 0xFFFFFFFFu : (c.enabled ? ThemeEngine::withAlpha(c.accent, 155) : 0x44475569u)));
      ctx.set_stroke_width(isDropHover ? 1.8 : 1.0);
      ctx.stroke_round_rect(cr.x + 0.5, cr.y + 0.5, cr.w - 1.0, cr.h - 1.0, 6.0);
    }
    // SPECIAL CARD: ANALOG -> PER-SYNTH REAL ENV
    if (c.kind == ModCardKind::Analog) {
      drawText(ctx, themes_.makeMonoFont(9.4f, true), "REAL ENV · " + shortInstrumentLabel(activeInst),
               cr.x + 10.0, cr.y + 13.0, cr.w - 64.0, 0xFF4ADE80u, TextAlign::Left);
      if (supportsAnalog) {
        drawAndRegisterActionButton(ctx, rt, {cr.right() - 48.0, cr.y + 4.0, 42.0, 17.0}, "mod.analog.en",
                                    activeEnv.enabled ? "ON" : "OFF", activeEnv.enabled,
                                    activeEnv.enabled ? 0xFF22C55Eu : 0xFF475569u,
                                    tr("Per-synth REAL ENV", "Per-synth REAL ENV"),
                                    tr("OFF by default = 0.0 drift. Enables analog pitch/filter thermal & humidity drift for this synth.",
                                       "Domyślnie WYŁ = 0.0 dryfu. Włącza termiczny i wilgotnościowy dryf analogowy tylko dla tego syntha."),
                                    [this, activeInst, activeEnv]() {
                                      model_.setInstEnvImpact(activeInst, !activeEnv.enabled, activeEnv.tempC, activeEnv.humidityPct);
                                    }, 8.2f, true);

        char tBuf[24]{}, hBuf[24]{};
        std::snprintf(tBuf, sizeof(tBuf), "%.0f C", activeEnv.tempC);
        std::snprintf(hBuf, sizeof(hBuf), "%.0f%% RH", activeEnv.humidityPct);
        drawMiniHBar({cr.x + 10.0, cr.y + 34.0, cr.w - 20.0, 22.0}, tr("TEMP", "TEMP"), tBuf,
                     std::clamp((activeEnv.tempC - 10.0) / 35.0, 0.0, 1.0), 0xFFF59E0Bu, "mod.analog.temp",
                     [this, activeInst, activeEnv](double v) {
                       model_.setInstEnvImpact(activeInst, activeEnv.enabled, 10.0 + v * 35.0, activeEnv.humidityPct);
                     });
        // RMB on TEMP value opens numeric editor for extreme manual temperatures (-50..150C)
        registerCustomHit({cr.right() - 56.0, cr.y + 32.0, 46.0, 12.0}, "mod.analog.temp.edit",
                          tr("Manual Temperature (-50..150 C)", "Ręczna temperatura (-50..150 C)"),
                          tr("Click to type extreme temperature outside 10-45 C slider", "Kliknij aby wpisać temperaturę poza suwak 10-45 C"),
                          [this, cr, activeEnv](double, double, int btn, Modifiers) {
                            if (btn == 0 || btn == 1) {
                              contextMenuOpen_ = true;
                              contextMenuCanonical_ = "inst.env.tempC";
                              contextMenuX_ = cr.x + 10.0;
                              contextMenuY_ = cr.y + 46.0;
                              contextInputActive_ = true;
                              contextInputBuf_ = std::to_string(static_cast<int>(std::llround(activeEnv.tempC)));
                              contextInputCaret_ = contextInputBuf_.size();
                              contextInputSelAnchor_ = 0;
                              dirty_ = true;
                            }
                          });
        drawMiniHBar({cr.x + 10.0, cr.y + 66.0, cr.w - 20.0, 22.0}, tr("HUMIDITY", "WILGOTNOŚĆ"), hBuf,
                     std::clamp((activeEnv.humidityPct - 15.0) / 75.0, 0.0, 1.0), 0xFF38BDF8u, "mod.analog.hum",
                     [this, activeInst, activeEnv](double v) {
                       model_.setInstEnvImpact(activeInst, activeEnv.enabled, activeEnv.tempC, 15.0 + v * 75.0);
                     });

        // Quick studio environment presets
        const double pw = (cr.w - 28.0) / 3.0;
        drawAndRegisterActionButton(ctx, rt, {cr.x + 10.0, cr.y + 100.0, pw, 19.0}, "mod.analog.cold", "COLD 16C", false, 0xFF38BDF8u,
                                    tr("Cold studio (16C / 35% RH)", "Chłodne studio (16C / 35% RH)"), "",
                                    [this, activeInst]() { model_.setInstEnvImpact(activeInst, true, 16.0, 35.0); }, 7.4f, true);
        drawAndRegisterActionButton(ctx, rt, {cr.x + 14.0 + pw, cr.y + 100.0, pw, 19.0}, "mod.analog.nom", "STD 22C", false, 0xFF4ADE80u,
                                    tr("Nominal room (22C / 45% RH)", "Pokój nominalny (22C / 45% RH)"), "",
                                    [this, activeInst]() { model_.setInstEnvImpact(activeInst, true, 22.0, 45.0); }, 7.4f, true);
        drawAndRegisterActionButton(ctx, rt, {cr.x + 18.0 + 2.0 * pw, cr.y + 100.0, pw, 19.0}, "mod.analog.hot", "STAGE 38C", false, 0xFFF59E0Bu,
                                    tr("Hot stage (38C / 72% RH)", "Gorąca scena (38C / 72% RH)"), "",
                                    [this, activeInst]() { model_.setInstEnvImpact(activeInst, true, 38.0, 72.0); }, 7.4f, true);

        if (Dsp::supportsCircuitArtifacts(activeInst)) {
          const double sepY = cr.y + 125.0;
          ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 120)));
          ctx.set_stroke_width(1.0);
          ctx.stroke_line(cr.x + 10.0, sepY, cr.right() - 10.0, sepY);

          const bool artOn = model_.instArtifactsEnabled(activeInst);
          drawText(ctx, themes_.makeMonoFont(7.8f, true), tr("CIRCUIT ARTIFACTS", "ZAKŁÓCENIA UKŁADU"),
                   cr.x + 10.0, sepY + 13.0, cr.w - 64.0, 0xFFF59E0Bu, TextAlign::Left);
          const char* tipEn = (activeInst == "ovxa")
                                  ? "OFF = ideal logical components. ON = 60 Hz PSU hum, op-amp hiss & dual voice-card crosstalk."
                                  : (activeInst == "vuno106")
                                        ? "OFF = ideal logical components. ON = 50 Hz rail ripple, BBD clock bleed & subtle op-amp hiss."
                                        : (activeInst == "strina")
                                              ? "OFF = ideal logical components. ON = 50 Hz mains hum, triple-BBD clock bleed & divider ripple."
                                              : "OFF = ideal logical components. ON = 60 Hz PSU ripple, SSM/CEM hiss & stereo voice crosstalk.";
          const char* tipPl = (activeInst == "ovxa")
                                  ? "WYŁ = idealna reprodukcja logiczna komponentów. WŁ = przydźwięk 60 Hz PSU, szum op-ampów i przesłuch kart głosów."
                                  : (activeInst == "vuno106")
                                        ? "WYŁ = idealna reprodukcja logiczna komponentów. WŁ = tętnienia zasilania 50 Hz, przesłuch zegara BBD i lekki szum."
                                        : (activeInst == "strina")
                                              ? "WYŁ = idealna reprodukcja logiczna komponentów. WŁ = przydźwięk sieci 50 Hz, zegar potrójnego BBD i tętnienia TOG."
                                              : "WYŁ = idealna reprodukcja logiczna komponentów. WŁ = tętnienia PSU 60 Hz, szum SSM/CEM i przesłuch stereo.";
          drawAndRegisterActionButton(ctx, rt, {cr.right() - 48.0, sepY + 4.0, 42.0, 17.0}, "mod.analog.art",
                                      artOn ? "ON" : "OFF", artOn, artOn ? 0xFFF59E0Bu : 0xFF475569u,
                                      tr("Parasitic Circuit Artifacts", "Pasożytnicze Zakłócenia Układu"),
                                      tr(tipEn, tipPl),
                                      [this, activeInst, artOn]() {
                                        model_.setInstArtifactsEnabled(activeInst, !artOn);
                                      }, 8.0f, true);
        } else {
          drawText(ctx, themes_.makeSansFont(8.4f, false),
                   activeEnv.enabled
                       ? tr("Per-synth thermal VCO/VCF drift ACTIVE", "Dryf termiczny VCO/VCF dla syntha AKTYWNY")
                       : tr("OFF = 0.000 drift (zero CPU overhead)", "WYŁ = 0.000 dryfu (zero obciążenia)"),
                   cr.cx(), cr.bottom() - 22.0, cr.w - 16.0, activeEnv.enabled ? 0xFF4ADE80u : rt.colors.dim, TextAlign::Center);
        }
      } else {
        drawText(ctx, themes_.makeSansFont(9.2f, true),
                 tr("Digital Instrument — Analog Drift N/A", "Instrument Cyfrowy — Dryf Analogowy N/D"),
                 cr.cx(), cr.cy() - 8.0, cr.w - 20.0, rt.colors.dim, TextAlign::Center);
        drawText(ctx, themes_.makeSansFont(8.2f, false),
                 tr("Switch to an analog synth (VU106, MOO-D, Prompt-5, V-Xa, etc.) to enable REAL ENV.",
                    "Przełącz na synth analogowy (VU106, MOO-D, Prompt-5, V-Xa itd.) aby włączyć REAL ENV."),
                 cr.cx(), cr.cy() + 14.0, cr.w - 20.0, 0xFF64748Bu, TextAlign::Center);
      }
      continue;
    }

    // Drag-reorder grip handle on left of card header
    const RectF gripR{cr.x + 4.0, cr.y + 4.0, 12.0, 17.0};
    const bool gripHov = (hoveredId_ == "mod.grip." + c.sourceId);
    drawText(ctx, themes_.makeMonoFont(9.0f, true), "::", gripR.cx(), gripR.cy(), gripR.w,
             gripHov ? 0xFFFFFFFFu : 0xFF64748Bu, TextAlign::Center);
    registerCustomHit(gripR, "mod.grip." + c.sourceId, tr("Drag to reorder card", "Przeciągnij aby zmienić kolejność"), "",
                      [this, src = c.sourceId](double lx, double ly, int btn, Modifiers) {
                        if (btn != 0) return;
                        modDragCardId_ = src;
                        modDragHoverCardId_ = src;
                        modDragStartX_ = lx;
                        modDragStartY_ = ly;
                        modDragCurX_ = lx;
                        modDragCurY_ = ly;
                        modDragMoved_ = false;
                      },
                      [this](double lx, double ly) {
                        modDragCurX_ = lx;
                        modDragCurY_ = ly;
                        if (std::abs(lx - modDragStartX_) > 5.0 || std::abs(ly - modDragStartY_) > 5.0) modDragMoved_ = true;
                        for (const auto& kv : modCardRects_) {
                          if (kv.second.contains(lx, ly)) { modDragHoverCardId_ = kv.first; break; }
                        }
                      },
                      [this]() {
                        if (modDragMoved_ && !modDragCardId_.empty() && !modDragHoverCardId_.empty() &&
                            modDragCardId_ != modDragHoverCardId_) {
                          model_.reorderModCard(modDragCardId_, modDragHoverCardId_);
                        }
                        modDragCardId_.clear();
                        modDragHoverCardId_.clear();
                        modDragMoved_ = false;
                      });

    // Card header controls: [Color Swatch if macro] + Title + [ON/OFF] + [+ DEST] + [X]
    double titleLeft = gripR.right() + 2.0;
    if (c.kind == ModCardKind::CtrlMacro && c.slotId > 0) {
      const RectF swR{titleLeft, cr.y + 5.5, 13.0, 13.0};
      const bool swHov = (hoveredId_ == ("mac.col." + std::to_string(c.slotId)));
      const bool swOpen = (colorPickerMacroId_ == c.slotId);
      ctx.set_fill_style(col(c.accent));
      ctx.fill_circle(swR.cx(), swR.cy(), 5.0);
      ctx.set_stroke_style(col((swHov || swOpen) ? 0xFFFFFFFFu : 0xCCFFFFFFu));
      ctx.set_stroke_width((swHov || swOpen) ? 1.4 : 0.9);
      ctx.stroke_circle(swR.cx(), swR.cy(), 5.0);
      registerCustomHit(swR, "mac.col." + std::to_string(c.slotId),
                        tr("Macro LED Color (HSV Picker)", "Kolor LED Makra (Próbnik HSV)"), "",
                        [this, mid = c.slotId, swR, curCol = c.accent, rgbToHsv](double, double, int btn, Modifiers) {
                          if (btn != 0) return;
                          if (colorPickerMacroId_ == mid) colorPickerMacroId_ = 0;
                          else {
                            colorPickerMacroId_ = mid;
                            colorPickerAnchor_ = swR;
                            rgbToHsv(curCol, colorPickerHue_, colorPickerSat_, colorPickerVal_);
                          }
                          dirty_ = true;
                        });
      titleLeft = swR.right() + 4.0;
    }

    double hx = cr.right() - 5.0;
    const bool canDelete = (c.kind == ModCardKind::CtrlMacro && c.slotId > 0) ||
                           (c.kind == ModCardKind::Lfo && visLfoCount > 1) ||
                           (c.kind == ModCardKind::Env && visEnvCount > 1);
    if (canDelete) {
      const RectF delR{hx - 17.0, cr.y + 4.0, 17.0, 17.0};
      drawIconButton(ctx, rt, delR, IconKind::Close, false, hoveredId_ == "mac.del." + c.sourceId, 0xFF7F1D1Du, rt.colors.dim, 3.0f);
      registerCustomHit(delR, "mac.del." + c.sourceId, std::string(tr("Remove ", "Usuń ")) + c.title, "",
                        [this, kind = c.kind, sid = c.slotId](double, double, int btn, Modifiers) {
                          if (btn != 0) return;
                          if (kind == ModCardKind::CtrlMacro) {
                            if (colorPickerMacroId_ == sid) colorPickerMacroId_ = 0;
                            model_.removeMacroSlot(sid, modScopeGlobal_);
                          } else if (kind == ModCardKind::Lfo) {
                            model_.removeModLfo(sid, modScopeGlobal_);
                          } else if (kind == ModCardKind::Env) {
                            model_.removeModEnv(sid, modScopeGlobal_);
                          }
                        });
      hx -= 19.0;
    }

    const RectF addR{hx - 42.0, cr.y + 4.0, 42.0, 17.0};
    drawAndRegisterActionButton(ctx, rt, addR, "mac.add." + c.sourceId, tr("+ DEST", "+ CEL"), false, c.accent,
                                tr("Add modulation target", "Dodaj cel modulacji"),
                                tr("Pick a parameter from synth, FX, Mixer, or another LFO/ENV",
                                   "Wybierz parametr z syntha, FX, Mixera lub innego LFO/ENV"),
                                [this, addR, src = c.sourceId]() {
                                  // Docked: first click picks on the instrument, second opens the list.
                                  if (modDocked() && destPickSource_ != src) { destPickSource_ = src; dirty_ = true; return; }
                                  destPickSource_.clear();
                                  openGroupedModTargetDropdown(addR, "", [this, src](const std::string& tgt) {
                                    model_.addModRoute(src, tgt);
                                  }, src);
                                }, 7.8f, true);
    hx -= 44.0;

    const bool hasRoutes = c.kind == ModCardKind::CtrlMacro && c.slotId > 0 &&
                           std::any_of(model_.modRoutes().begin(), model_.modRoutes().end(),
                                       [&](const auto& r) { return r.source == c.sourceId; });
    if (hasRoutes) {
      const RectF cpR{hx - 20.0, cr.y + 4.0, 20.0, 17.0};
      drawAndRegisterActionButton(ctx, rt, cpR, "mac.copy." + c.sourceId, "\xC2\xBB", false, c.accent,
                                  tr("Copy or move destinations", "Kopiuj lub przenie\xC5\x9B cele"),
                                  tr("Send this macro's destinations to the mod wheel or another macro",
                                     "Wy\xC5\x9Blij cele tego makra na modwheel lub do innego makra"),
                                  [this, cpR, src = c.sourceId, inst = activeInst]() {
                                    std::vector<DropdownOption> opts;
                                    for (const bool move : {false, true}) {
                                      const std::string verb = move ? "move:" : "copy:";
                                      opts.push_back({"", move ? tr("MOVE TO", "PRZENIE\xC5\x9A DO")
                                                               : tr("COPY TO", "KOPIUJ DO"), "", true});
                                      opts.push_back({verb + "modWheel", "MOD WHEEL"});
                                      for (const auto& m : model_.macros()) {
                                        const std::string id = "macro" + std::to_string(m.id);
                                        if (id == src || !(modScopeGlobal_ ? m.visible : model_.isMacroRelevantToInstrument(m.id, inst)))
                                          continue;
                                        opts.push_back({verb + id, m.name});
                                      }
                                    }
                                    openDropdown(cpR, opts, "", [this, src](const std::string& v) {
                                      if (v.size() > 5) model_.transferModRoutes(src, v.substr(5), v.starts_with("move:"));
                                    });
                                  }, 9.0f, true);
      hx -= 22.0;
    }

    const RectF bypR{hx - 30.0, cr.y + 4.0, 30.0, 17.0};
    drawAndRegisterActionButton(ctx, rt, bypR, "mac.byp." + c.sourceId, c.enabled ? "ON" : "OFF",
                                c.enabled, c.enabled ? 0xFF22C55Eu : 0xFF475569u,
                                c.title + (c.enabled ? tr(": ON", ": WŁ") : tr(": OFF", ": WYŁ")), "",
                                [this, kind = c.kind, src = c.sourceId, sid = c.slotId, en = c.enabled]() {
                                  if (kind == ModCardKind::CtrlMacro) {
                                    model_.setModSourceEnabled(src, !en);
                                  } else if (kind == ModCardKind::Lfo && sid >= 1 && sid <= StudioModel::MAX_MOD_LFOS) {
                                    auto copy = model_.modLfos()[static_cast<size_t>(sid - 1)];
                                    copy.enabled = !en;
                                    model_.updateModLfo(copy);
                                  } else if (kind == ModCardKind::Env && sid >= 1 && sid <= StudioModel::MAX_MOD_ENVS) {
                                    auto copy = model_.modEnvs()[static_cast<size_t>(sid - 1)];
                                    copy.enabled = !en;
                                    model_.updateModEnv(copy);
                                  }
                                }, 7.8f, true);
    hx -= 33.0;

    const bool canRename =
        ((c.kind == ModCardKind::CtrlMacro && c.slotId > 0) ||
         c.kind == ModCardKind::Lfo || c.kind == ModCardKind::Env) &&
        !c.sourceId.empty();
    const bool isRenaming = canRename && (editingModSourceId_ == c.sourceId);
    const RectF titleR{titleLeft, cr.y + 4.0, std::max(36.0, hx - titleLeft), 17.0};
    if (isRenaming) {
      ctx.set_fill_style(col(0xFF090C12u));
      ctx.fill_round_rect(titleR.x, titleR.y, titleR.w, titleR.h, 3.0);
      ctx.set_stroke_style(col(c.accent));
      ctx.stroke_round_rect(titleR.x + 0.5, titleR.y + 0.5, titleR.w - 1.0, titleR.h - 1.0, 3.0);
      drawText(ctx, themes_.makeMonoFont(8.8f, true), editingMacroBuf_ + "|",
               titleR.x + 4.0, titleR.cy(), titleR.w - 8.0, 0xFFFFFFFFu, TextAlign::Left);
    } else {
      drawText(ctx, themes_.makeSansFont(9.2f, true), c.title, titleR.x + 2.0, titleR.cy(), titleR.w - 4.0,
               c.enabled ? c.accent : rt.colors.dim, TextAlign::Left);
    }
    if (canRename) {
      registerCustomHit(titleR, "mod.title." + c.sourceId,
                        std::string(tr("Rename: ", "Zmień nazwę: ")) + c.title,
                        tr("Click, type new name and press Enter", "Kliknij, wpisz nową nazwę i naciśnij Enter"),
                        [this, srcId = c.sourceId, curName = c.title](double, double, int btn, Modifiers) {
                          if (btn == 0) { editingModSourceId_ = srcId; editingMacroBuf_ = curName; dirty_ = true; }
                        });
    }

    // Card Body by Type
    if (c.kind == ModCardKind::CtrlMacro) {
      const bool isVelCard = (c.sourceId == "velocity");
      const double leftW = isVelCard ? (modCompact_ ? 94.0 : 112.0) : (modCompact_ ? 64.0 : 70.0);
      if (isVelCard) {
        const int vCurve = model_.velocityCurve();
        const double dMin = model_.velocityDeadMin();
        const double dMax = model_.velocityDeadMax();
        const double lx0 = cr.x + 6.0;
        const double lw = leftW - 6.0;

        // 1. Graphical Velocity Curve + Dead-Zone OLED Graph
        const RectF gBox{lx0, cr.y + 26.0, lw, 72.0};
        ctx.set_fill_style(col(0xFF070B12u));
        ctx.fill_round_rect(gBox.x, gBox.y, gBox.w, gBox.h, 4.0);
        const double pad = 5.0;
        const double gx = gBox.x + pad;
        const double gy = gBox.y + pad;
        const double gw = std::max(10.0, gBox.w - pad * 2.0);
        const double gh = std::max(10.0, gBox.h - pad * 2.0);

        // Subtle 4x4 grid
        ctx.set_stroke_style(col(0x18FFFFFFu));
        ctx.set_stroke_width(0.65);
        for (int g = 1; g < 4; ++g) {
          const double t = g * 0.25;
          ctx.stroke_line(gx + gw * t, gy, gx + gw * t, gy + gh);
          ctx.stroke_line(gx, gy + gh * t, gx + gw, gy + gh * t);
        }

        // Bottom dead-zone shaded region [0 .. dMin]
        if (dMin > 0.005) {
          const double dw = gw * dMin;
          ctx.set_fill_style(col(0x36F43F5Eu));
          ctx.fill_rect(gx, gy, dw, gh);
          ctx.set_stroke_style(col(0xCCF43F5Eu));
          ctx.set_stroke_width(1.0);
          ctx.stroke_line(gx + dw, gy, gx + dw, gy + gh);
        }
        // Top dead-zone shaded region [dMax .. 1]
        if (dMax < 0.995) {
          const double dx0 = gx + gw * dMax;
          ctx.set_fill_style(col(0x36F59E0Bu));
          ctx.fill_rect(dx0, gy, (gx + gw) - dx0, gh);
          ctx.set_stroke_style(col(0xCCF59E0Bu));
          ctx.set_stroke_width(1.0);
          ctx.stroke_line(dx0, gy, dx0, gy + gh);
        }

        // Transfer curve polyline
        BLPath curvePath;
        constexpr int kSegs = 28;
        for (int s = 0; s <= kSegs; ++s) {
          const double u = static_cast<double>(s) / static_cast<double>(kSegs);
          const double yVal = Dsp::SynthInstrument::shapeVelocity(u, vCurve, dMin, dMax);
          const double px = gx + u * gw;
          const double py = gy + (1.0 - yVal) * gh;
          if (s == 0) curvePath.move_to(px, py);
          else curvePath.line_to(px, py);
        }
        ctx.set_stroke_style(col(c.enabled ? c.accent : 0xFF64748Bu));
        ctx.set_stroke_width(1.7);
        ctx.stroke_path(curvePath);

        // Live velocity indicator dot — reflects the RAW velocity of the most recent MIDI note,
        // plotted ON the transfer curve (X = raw input, Y = shaped output).
        if (c.enabled) {
          float rawVel = 0.0f;
          if (auto tel = bridge_ ? bridge_->getTelemetry() : nullptr) {
            rawVel = tel->lastMidiVelocity.load(std::memory_order_relaxed);
          }
          const double rv = std::clamp(static_cast<double>(rawVel), 0.0, 1.0);
          const double shaped = Dsp::SynthInstrument::shapeVelocity(rv, vCurve, dMin, dMax);
          const double dotX = gx + rv * gw;
          const double dotY = gy + (1.0 - shaped) * gh;
          ctx.set_stroke_style(col(0x66FFFFFFu));
          ctx.set_stroke_width(0.8);
          ctx.stroke_line(dotX, gy + gh, dotX, dotY);
          ctx.set_fill_style(col(0xFFFFFFFFu));
          ctx.fill_circle(dotX, dotY, 2.7);
        }

        ctx.set_stroke_style(col(c.enabled ? ThemeEngine::withAlpha(c.accent, 115) : 0x24FFFFFFu));
        ctx.set_stroke_width(0.9);
        ctx.stroke_round_rect(gBox.x + 0.5, gBox.y + 0.5, gBox.w - 1.0, gBox.h - 1.0, 4.0);

        // 2. Essential Velocity Curve Selector (LIN / SOFT / HARD / S-CRV / DEEP)
        static constexpr const char* kCurveNames[5] = {"LIN", "SOFT", "HARD", "S-CRV", "DEEP"};
        const std::string curName = kCurveNames[std::clamp(vCurve, 0, 4)];
        const RectF crvBtn{lx0, cr.y + 102.0, lw, 18.0};
        drawAndRegisterActionButton(ctx, rt, crvBtn, "vel.curve", "CURVE: " + curName,
                                    vCurve != 0, c.accent,
                                    tr("Velocity Curve: ", "Krzywa Velocity: ") + curName,
                                    tr("Click to cycle: LIN / SOFT / HARD / S-CRV / DEEP (wide piano)",
                                       "Kliknij aby przełączyć: LIN / SOFT / HARD / S-CRV / DEEP (szeroka dynamika pianina)"),
                                    [this, vCurve, dMin, dMax]() {
                                      model_.setVelocityShape((vCurve + 1) % 5, dMin, dMax);
                                    }, 7.4f, true);

        // 3. (v43.6) Unified DEAD-ZONE range slider (LOW–HIGH) with two draggable edges
        // (author: LO CUT / HI CUT were unintuitive — one clear range indicator instead).
        {
          const RectF dzR{lx0, cr.y + 122.0, lw, 34.0};
          drawText(ctx, themes_.makeMonoFont(7.0f, true), tr("DEAD-ZONE", "DEAD-ZONE"),
                   dzR.x + 1.0, dzR.y + 5.0, dzR.w * 0.55, 0xFF94A3B8u, TextAlign::Left);
          char dzBuf[24]{};
          std::snprintf(dzBuf, sizeof(dzBuf), "%.0f-%.0f%%", dMin * 100.0, dMax * 100.0);
          drawText(ctx, themes_.makeMonoFont(7.0f, true), dzBuf,
                   dzR.right() - 1.0, dzR.y + 5.0, dzR.w * 0.55, 0xFFE2E8F0u, TextAlign::Right);
          const RectF dztrack{dzR.x, dzR.y + 12.0, dzR.w, 10.0};
          drawOledWindow(ctx, rt, dztrack, c.accent, 2.5, c.enabled);
          const double loX = dztrack.x + dztrack.w * std::clamp(dMin, 0.0, 1.0);
          const double hiX = dztrack.x + dztrack.w * std::clamp(dMax, 0.0, 1.0);
          // live (playable) band between the two edges
          ctx.set_fill_style(col(ThemeEngine::withAlpha(c.accent, 110)));
          ctx.fill_round_rect(loX, dztrack.y + 1.0, std::max(0.0, hiX - loX), dztrack.h - 2.0, 2.0);
          ctx.set_stroke_style(col(ThemeEngine::withAlpha(c.accent, 210)));
          ctx.set_stroke_width(1.0);
          ctx.stroke_line(loX + 1.0, dztrack.y + 1.5, std::max(loX + 1.0, hiX - 1.0), dztrack.y + 1.5);
          // dead-zone side shading (below LOW = red, above HIGH = amber)
          ctx.set_fill_style(col(0x55F43F5Eu));
          ctx.fill_rect(dztrack.x, dztrack.y, std::max(0.0, loX - dztrack.x), dztrack.h);
          ctx.set_fill_style(col(0x55F59E0Bu));
          ctx.fill_rect(hiX, dztrack.y, std::max(0.0, dztrack.right() - hiX), dztrack.h);
          // draggable edges
          auto drawEdgeCap = [&](double edgeX, uint32_t edgeColor, bool active) {
            const RectF cap{edgeX - 2.5, dztrack.y - 2.0, 5.0, dztrack.h + 4.0};
            ctx.set_fill_style(col(0xFF1E293Bu));
            ctx.fill_round_rect(cap.x, cap.y, cap.w, cap.h, 1.8);
            ctx.set_fill_style(col(edgeColor));
            ctx.fill_round_rect(cap.cx() - 0.75, cap.y + 2.0, 1.5, cap.h - 4.0, 0.6);
            ctx.set_stroke_style(col(active ? 0xAAFFFFFFu : 0x667C8A9Au));
            ctx.set_stroke_width(active ? 1.0 : 0.7);
            ctx.stroke_round_rect(cap.x + 0.5, cap.y + 0.5, cap.w - 1.0, cap.h - 1.0, 1.8);
          };
          drawEdgeCap(loX, 0xFFF43F5Eu, velDeadDragEdge_ == 0);
          drawEdgeCap(hiX, 0xFFF59E0Bu, velDeadDragEdge_ == 1);

          auto pickEdge = [this, dztrack](double mx) -> int {
            const double curMin = model_.velocityDeadMin();
            const double curMax = model_.velocityDeadMax();
            const double loX = dztrack.x + dztrack.w * curMin;
            const double hiX = dztrack.x + dztrack.w * curMax;
            if (std::abs(mx - loX) <= 7.0) return 0;
            if (std::abs(mx - hiX) <= 7.0) return 1;
            if (mx > loX + 7.0 && mx < hiX - 7.0) return 2;
          if (mx < loX - 7.0) return 0;
          if (mx > hiX + 7.0) return 1;
            return (std::abs(mx - loX) <= std::abs(mx - hiX)) ? 0 : 1;
          };
          auto applyEdge = [this, dztrack, vCurve](double mx) {
            const double n = std::clamp((mx - dztrack.x) / std::max(1.0, dztrack.w), 0.0, 1.0);
            const double curMin = model_.velocityDeadMin();
            const double curMax = model_.velocityDeadMax();
            if (velDeadDragEdge_ == 0) model_.setVelocityShape(vCurve, n, curMax);
            else if (velDeadDragEdge_ == 1) model_.setVelocityShape(vCurve, curMin, n);
            else if (velDeadDragEdge_ == 2) {
              const double span = velDeadDragInitMax_ - velDeadDragInitMin_;
              const double delta = (mx - velDeadDragStartX_) / std::max(1.0, dztrack.w);
              const double nextMin = std::clamp(velDeadDragInitMin_ + delta, 0.0, 1.0 - span);
              model_.setVelocityShape(vCurve, nextMin, nextMin + span);
            }
          };
          registerCustomHit(dzR, "vel.deadzone",
                            tr("Velocity Dead-Zone (LOW–HIGH)", "Dead-Zone Velocity (LOW–HIGH)"),
                             tr("Drag LOW/HIGH edges, or drag the active band to move the whole range.",
                                "Przeciągnij brzegi LOW/HIGH albo środek aktywnego pasma, aby przesunąć cały zakres."),
                             [this, pickEdge, applyEdge](double mx, double, int btn, Modifiers) {
                               if (btn == 0) {
                                 velDeadDragEdge_ = pickEdge(mx);
                                 velDeadDragStartX_ = mx;
                                 velDeadDragInitMin_ = model_.velocityDeadMin();
                                 velDeadDragInitMax_ = model_.velocityDeadMax();
                                 applyEdge(mx);
                               }
                            },
                            [applyEdge](double mx, double) { applyEdge(mx); },
                            [this]() { velDeadDragEdge_ = -1; });
        }
      } else {
        const RectF kr{cr.x + 4.0, cr.y + 26.0, leftW - 2.0, 76.0};
        drawAndRegisterKnob(ctx, rt, kr, c.dawId, "", c.title + " (" + c.dawId + ")", false, c.accent);
        const std::string badgeTxt = (c.slotId > 0) ? ("M" + std::to_string(c.slotId) + (c.slotId <= 8 ? " DAW" : "")) : "CC#1";
        drawText(ctx, themes_.makeMonoFont(7.0f, true), badgeTxt, kr.cx(), kr.bottom() + 9.0, kr.w, rt.colors.dim, TextAlign::Center);
        if (modScopeGlobal_ && c.slotId > 0) {
          const auto& owner = model_.macros()[c.slotId - 1].owner;
          const auto* meta = model_.findInstrument(owner);
          drawText(ctx, themes_.makeMonoFont(9.0f, true), owner, kr.cx(), kr.bottom() + 24.0,
                   kr.w, meta ? meta->accentColor : rt.colors.text, TextAlign::Center);
        }
      }
      drawCardRoutes(c, {cr.x + leftW + 4.0, cr.y + 25.0, cr.w - leftW - 10.0, std::max(44.0, cr.h - 30.0)});
    } else if (c.kind == ModCardKind::Lfo) {
      const auto lfo = model_.modLfos()[static_cast<size_t>(c.slotId - 1)];
      const double leftW = modCompact_ ? 92.0 : 108.0;
      const double lx0 = cr.x + 6.0;
      const double lw = leftW - 6.0;

      // Live OLED telemetry meter bar
      const RectF metR{lx0, cr.y + 25.0, lw, 16.0};
      drawOledWindow(ctx, rt, metR, lfo.color, 3.0, lfo.enabled);
      const double liveV = std::clamp(model_.liveModSourceValue(c.sourceId), 0.0, 1.0);
      if (lfo.bipolar) {
        const double midX = metR.cx();
        const double wVal = (liveV - 0.5) * (metR.w - 6.0);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(lfo.color, 210)));
        ctx.fill_round_rect(std::min(midX, midX + wVal), metR.y + 3.5, std::max(2.0, std::abs(wVal)), metR.h - 7.0, 1.5);
      } else {
        ctx.set_fill_style(col(ThemeEngine::withAlpha(lfo.color, 210)));
        ctx.fill_round_rect(metR.x + 3.0, metR.y + 3.5, std::max(2.0, liveV * (metR.w - 6.0)), metR.h - 7.0, 1.5);
      }
      drawText(ctx, themes_.makeMonoFont(6.8f, true), lfo.audioRate ? "AM AUDIO" : (lfo.sync ? "SYNC" : "FREE"),
               metR.cx(), metR.cy(), metR.w - 6.0, 0xFFFFFFFFu, TextAlign::Center);

      // Shape dropdown trigger
      static const std::vector<DropdownOption> kLfoShapes = {
          {"sine", "SINE", "Sine wave"}, {"tri", "TRI", "Triangle"}, {"sawUp", "SAW UP", "Rising Saw"},
          {"sawDown", "SAW DN", "Falling Saw"}, {"square", "SQUARE", "Square"},
          {"sh", "S&H", "Sample & Hold"}, {"smoothRnd", "SMTH RND", "Smooth Random"}, {"expDecay", "EXP DEC", "Exponential Decay"},
          {"step8", "STEP 8", "Eight rising steps"}, {"bounce", "BOUNCE", "Decaying bounces"},
          {"tresillo", "3+3+2", "Three pulses in eight steps"}, {"euclid5", "5 IN 8", "Five pulses in eight steps"},
      };
      std::string shpLbl = lfo.shape;
      for (const auto& o : kLfoShapes) if (o.value == lfo.shape) { shpLbl = o.label; break; }
      const RectF shpR{lx0, cr.y + 45.0, lw, 18.0};
      drawDropdownTrigger(ctx, themes_, rt, shpR, shpLbl, false, hoveredId_ == "lfo.shp." + c.sourceId, lfo.color, true);
      registerCustomHit(shpR, "lfo.shp." + c.sourceId, tr("LFO Waveform", "Kształt LFO"), "",
                        [this, shpR, lfo](double, double, int btn, Modifiers) {
                          if (btn != 0) return;
                          openDropdown(shpR, kLfoShapes, lfo.shape, [this, lfo](const std::string& v) {
                            auto cp = lfo;
                            cp.shape = v;
                            model_.updateModLfo(cp);
                          });
                        });

      // Rate & Depth horizontal sliders
      char rateTxt[24]{};
      if (lfo.audioRate) {
        const double hz = 0.5 * std::pow(480.0, lfo.rate);
        std::snprintf(rateTxt, sizeof(rateTxt), "%.0fHz", hz);
      } else if (lfo.sync) {
        std::snprintf(rateTxt, sizeof(rateTxt), "%s", formatBpmDivision(lfo.rate).c_str());
      } else {
        const double hz = 0.05 * std::pow(400.0, lfo.rate);
        if (hz < 1.0) std::snprintf(rateTxt, sizeof(rateTxt), "%.2fHz", hz);
        else std::snprintf(rateTxt, sizeof(rateTxt), "%.1fHz", hz);
      }
      drawMiniHBar({lx0, cr.y + 68.0, lw, 20.0}, "RATE", rateTxt, lfo.rate, lfo.color, "lfo.rate." + c.sourceId,
                   [this, lfo](double v) { auto cp = lfo; cp.rate = v; model_.updateModLfo(cp); });

      char depTxt[16]{};
      std::snprintf(depTxt, sizeof(depTxt), "%d%%", static_cast<int>(std::llround(lfo.depth * 100.0)));
      drawMiniHBar({lx0, cr.y + 92.0, lw, 20.0}, "DEPTH", depTxt, lfo.depth, 0xFF38BDF8u, "lfo.dep." + c.sourceId,
                   [this, lfo](double v) { auto cp = lfo; cp.depth = v; model_.updateModLfo(cp); });

      // 2x2 quick toggles: SYNC | AM | RTG | +/-
      const double bw = (lw - 3.0) * 0.5;
      drawAndRegisterActionButton(ctx, rt, {lx0, cr.y + 118.0, bw, 17.0}, "lfo.sync." + c.sourceId, "SYNC", lfo.sync, lfo.color,
                                  tr("DAW Tempo Sync", "Synchronizacja z tempem DAW"), "",
                                  [this, lfo]() { auto cp = lfo; cp.sync = !cp.sync; if (cp.sync) cp.audioRate = false; model_.updateModLfo(cp); }, 7.2f, true);
      drawAndRegisterActionButton(ctx, rt, {lx0 + bw + 3.0, cr.y + 118.0, bw, 17.0}, "lfo.am." + c.sourceId, "AM", lfo.audioRate, 0xFFF43F5Eu,
                                  tr("Audio-Rate AM (0.5–240 Hz)", "Audio-Rate AM (0.5–240 Hz)"),
                                  tr("Enables high-speed sub-block modulation for tremolo & ring/AM textures",
                                     "Włącza szybką modulację pod-blokową dla tremolo i efektów AM"),
                                  [this, lfo]() { auto cp = lfo; cp.audioRate = !cp.audioRate; if (cp.audioRate) cp.sync = false; model_.updateModLfo(cp); }, 7.2f, true);
      drawAndRegisterActionButton(ctx, rt, {lx0, cr.y + 138.0, bw, 17.0}, "lfo.rtg." + c.sourceId, "RTG", lfo.retrigger, 0xFF38BDF8u,
                                  tr("Note Retrigger", "Retrigger od nuty"), "",
                                  [this, lfo]() { auto cp = lfo; cp.retrigger = !cp.retrigger; model_.updateModLfo(cp); }, 7.2f, true);
      drawAndRegisterActionButton(ctx, rt, {lx0 + bw + 3.0, cr.y + 138.0, bw, 17.0}, "lfo.bip." + c.sourceId, lfo.bipolar ? "+/-" : "UNI", lfo.bipolar, 0xFF38BDF8u,
                                  tr("Bipolar (+/-) vs Unipolar", "Bipolar (+/-) vs Unipolar"), "",
                                  [this, lfo]() { auto cp = lfo; cp.bipolar = !cp.bipolar; model_.updateModLfo(cp); }, 7.2f, true);

      drawCardRoutes(c, {cr.x + leftW + 4.0, cr.y + 25.0, cr.w - leftW - 10.0, std::max(44.0, cr.h - 30.0)});
    } else if (c.kind == ModCardKind::Env) {
      const auto env = model_.modEnvs()[static_cast<size_t>(c.slotId - 1)];
      const double leftW = modCompact_ ? 92.0 : 108.0;
      const double lx0 = cr.x + 6.0;
      const double lw = leftW - 6.0;

      // Live OLED ENV level meter
      const RectF metR{lx0, cr.y + 25.0, lw, 16.0};
      drawOledWindow(ctx, rt, metR, env.color, 3.0, env.enabled);
      const double liveV = std::clamp(model_.liveModSourceValue(c.sourceId), 0.0, 1.0);
      ctx.set_fill_style(col(ThemeEngine::withAlpha(env.color, 215)));
      ctx.fill_round_rect(metR.x + 3.0, metR.y + 3.5, std::max(2.0, liveV * (metR.w - 6.0)), metR.h - 7.0, 1.5);
      drawText(ctx, themes_.makeMonoFont(6.8f, true), "ENV OUT", metR.cx(), metR.cy(), metR.w - 6.0, 0xFFFFFFFFu, TextAlign::Center);

      // Trigger selector (MIDI | FOLLOW | TRANS | PAD | STEP)
      static const std::vector<DropdownOption> kEnvTrigs = {
          {"midi", "MIDI NOTE", "Triggered by incoming MIDI notes"},
          {"follow", "AUDIO FLW", "Instrument and EXT IN mix before Master FX"},
          {"transient", "TRANSIENT", "Audio transient / onset trigger"},
          {"pad", "DRUM PAD", "Triggered by drum pads / percussion"},
          {"step", "SEQ STEP", "Triggered by sequencer steps"},
      };
      static const auto withExternal = [] {
        auto choices = kEnvTrigs;
        choices.insert(choices.begin()+2, {"extFollow", "EXT FLW", "External input before EXT IN FX and solo"});
        return choices;
      }();
      const auto& triggers = bridge_ && bridge_->supportsExternalInput() ? withExternal : kEnvTrigs;
      std::string trigLbl = env.trigger;
      for (const auto& o : triggers) if (o.value == env.trigger) { trigLbl = o.label; break; }
      const RectF trigR{lx0, cr.y + 45.0, lw, 18.0};
      drawDropdownTrigger(ctx, themes_, rt, trigR, trigLbl, false, hoveredId_ == "env.trg." + c.sourceId, env.color, true);
      registerCustomHit(trigR, "env.trg." + c.sourceId, tr("ENV Trigger Source", "Źródło wyzwalania ENV"), "",
                        [this, trigR, env](double, double, int btn, Modifiers) {
                          if (btn != 0) return;
                          openDropdown(trigR, bridge_ && bridge_->supportsExternalInput() ? withExternal : kEnvTrigs, env.trigger, [this, env](const std::string& v) {
                            auto cp = env;
                            cp.trigger = v;
                            model_.updateModEnv(cp);
                          });
                        });

      // 4 vertical mini ADSR bars
      const double barGap = 3.0;
      const double colW = (lw - 3.0 * barGap) / 4.0;
      const double adsrY = cr.y + 67.0;
      const bool isAudioTrig = (env.trigger == "follow" || env.trigger == "extFollow" || env.trigger == "transient");
      const double adsrH = isAudioTrig ? 36.0 : 56.0;
      const char* adsrNames[4] = {"A", "D", "S", "R"};
      const double adsrVals[4] = {env.attack, env.decay, env.sustain, env.release};
      for (int k = 0; k < 4; ++k) {
        const RectF br{lx0 + k * (colW + barGap), adsrY, colW, adsrH};
        const RectF track{br.x + 2.0, br.y, br.w - 4.0, br.h - 12.0};
        if (Bios::active(rt)) {
          Bios::box(ctx,track,rt.colors.lcdBg,rt.colors.border);
          const double h=std::round((track.h-2)*std::clamp(adsrVals[k],0.,1.));
          ctx.set_fill_style(col(env.color));
          ctx.fill_rect(std::round(track.x)+1,std::round(track.bottom())-1-h,
                        std::round(track.right())-std::round(track.x)-2,h);
        } else {
          ctx.set_fill_style(col(0xFF070A10u));
          ctx.fill_round_rect(track.x, track.y, track.w, track.h, 2.0);
          const double fh = std::max(2.0, std::clamp(adsrVals[k], 0.0, 1.0) * track.h);
          ctx.set_fill_style(col(env.color));
          ctx.fill_round_rect(track.x, track.bottom() - fh, track.w, fh, 2.0);
          ctx.set_stroke_style(col(0x36FFFFFFu));
          ctx.set_stroke_width(0.75);
          ctx.stroke_round_rect(track.x + 0.5, track.y + 0.5, track.w - 1.0, track.h - 1.0, 2.0);
        }
        const std::string barId = "env.adsr." + c.sourceId + "." + adsrNames[k];
        std::string barText = adsrNames[k];
        if (k != 2 && (hoveredId_ == barId || activeDragId_ == barId)) {
          const double v = std::clamp(adsrVals[k], 0.0, 1.0);
          const double sec = k == 0 ? 0.001 * std::pow(2500.0, v) : 0.005 * std::pow(800.0, v);
          barText = formatMsExp(1.0, sec, sec, 1.0);
        }
        drawText(ctx, themes_.makeMonoFont(7.2f, true), barText, br.cx(), br.bottom() - 4.5, br.w + barGap, 0xFFCBD5E1u, TextAlign::Center);
        auto applyY = [this, track, env, k](double ly) {
          const double v = std::clamp((track.bottom() - ly) / std::max(1.0, track.h), 0.0, 1.0);
          auto cp = env;
          if (k == 0) cp.attack = v;
          else if (k == 1) cp.decay = v;
          else if (k == 2) cp.sustain = v;
          else cp.release = v;
          model_.updateModEnv(cp);
        };
        registerCustomHit(br, barId,
                          std::string("ENV ") + adsrNames[k], tr("Drag vertically", "Przeciągnij pionowo"),
                          [applyY](double, double ly, int btn, Modifiers) { if (btn == 0) applyY(ly); },
                          [applyY](double, double ly) { applyY(ly); });
      }

      // Depth / Sensitivity horizontal slider
      char depTxt[16]{};
      const double dVal = isAudioTrig ? env.sensitivity : env.depth;
      std::snprintf(depTxt, sizeof(depTxt), "%d%%", static_cast<int>(std::llround(dVal * 100.0)));
      drawMiniHBar({lx0, cr.y + (isAudioTrig ? 106.0 : 128.0), lw, 20.0}, isAudioTrig ? "SENS" : "DEPTH", depTxt, dVal, 0xFF38BDF8u,
                   "env.dep." + c.sourceId,
                   [this, env, isAudioTrig](double v) {
                     auto cp = env;
                     if (isAudioTrig) cp.sensitivity = v;
                     else cp.depth = v;
                     model_.updateModEnv(cp);
                   });

      if (isAudioTrig) {
        char smoothTxt[16];
        std::snprintf(smoothTxt, sizeof(smoothTxt), "%.0f%%", env.smoothing * 100.0);
        drawMiniHBar({lx0, cr.y + 128.0, lw, 20.0}, "SMOOTH", smoothTxt, env.smoothing, 0xFF38BDF8u,
                     "env.smooth." + c.sourceId, [this, env](double v) {
                       auto cp = env;
                       cp.smoothing = v;
                       model_.updateModEnv(cp);
                     });
      }
      drawCardRoutes(c, {cr.x + leftW + 4.0, cr.y + 25.0, cr.w - leftW - 10.0, std::max(44.0, cr.h - 30.0)});
    }
  }
  ctx.restore();

  // Clamp all drawer child hit rects strictly inside viewport [vp.x, vp.right()] x [vp.y, vp.bottom()]
  size_t writeIdx = cardHitsStart;
  for (size_t hi = cardHitsStart; hi < hits_.size(); ++hi) {
    auto& h = hits_[hi];
    const double x0 = std::max(h.rect.x, vp.x);
    const double x1 = std::min(h.rect.right(), vp.right());
    const double y0 = std::max(h.rect.y, vp.y);
    const double y1 = std::min(h.rect.bottom(), vp.bottom());
    if (x1 <= x0 + 1.0 || y1 <= y0 + 1.0) continue;
    h.rect = {x0, y0, x1 - x0, y1 - y0};
    if (writeIdx != hi) hits_[writeIdx] = std::move(h);
    ++writeIdx;
  }
  hits_.resize(writeIdx);

  // Scrollbar: vertical in Multi-Row Grid mode, horizontal in 1-Row mode
  if (modMultiRow_) {
    const RectF sbTrack{dr.right() - 12.0, vp.y, 7.0, vp.h};
    ctx.set_fill_style(col(0xFF0A0D14u));
    ctx.fill_round_rect(sbTrack.x, sbTrack.y, sbTrack.w, sbTrack.h, 3.5);
    const double visFrac = (contentH > 1.0) ? std::clamp(vp.h / contentH, 0.16, 1.0) : 1.0;
    const double thumbH = sbTrack.h * visFrac;
    const double frac = (modMaxScrollY_ > 0.5) ? (modScrollY_ / modMaxScrollY_) : 0.0;
    const double thumbY = sbTrack.y + frac * (sbTrack.h - thumbH);
    ctx.set_fill_style(col(modMaxScrollY_ > 0.5 ? rt.colors.accent : 0xFF334155u));
    ctx.fill_round_rect(sbTrack.x, thumbY, sbTrack.w, thumbH, 3.5);
    if (modMaxScrollY_ > 0.5) {
      auto applyV = [this, sbTrack, thumbH](double ly) {
        double f = std::clamp((ly - sbTrack.y - thumbH * 0.5) / std::max(1.0, sbTrack.h - thumbH), 0.0, 1.0);
        modScrollY_ = f * modMaxScrollY_;
      };
      registerCustomHit({sbTrack.x - 4.0, sbTrack.y, sbTrack.w + 8.0, sbTrack.h}, "mod.vscroll",
                        tr("Scroll MOD grid", "Przewiń siatkę MOD"), "",
                        [applyV](double, double ly, int btn, Modifiers) { if (btn == 0) applyV(ly); },
                        [applyV](double, double ly) { applyV(ly); });
    }
  } else {
    renderModScrollbar(ctx, rt, {dr.x + 12.0, dr.bottom() - 18.0, dr.w - 24.0, 18.0}, vp.w, contentW);
  }

  // Minimalist Macro HSV Color Picker Popover (Mini SxV Square + Full Hue Strip + #HEX + RND)
  if (colorPickerMacroId_ >= 1 && colorPickerMacroId_ <= StudioModel::MAX_MACROS) {
    auto hsvToArgb = [](double h, double s, double v) -> uint32_t {
      h = std::fmod(std::fmod(h, 360.0) + 360.0, 360.0);
      s = std::clamp(s, 0.0, 1.0);
      v = std::clamp(v, 0.0, 1.0);
      const double c = v * s;
      const double x = c * (1.0 - std::abs(std::fmod(h / 60.0, 2.0) - 1.0));
      const double m = v - c;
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
      return 0xFF000000u | (R << 16) | (G << 8) | B;
    };

    const double popW = 204.0;
    const double popH = 138.0;
    const double px = std::clamp(colorPickerAnchor_.x - 6.0, 14.0, kDesignW - popW - 14.0);
    const double py = std::max(14.0, dr.y - popH + 22.0);
    const RectF pop{px, py, popW, popH};

    // Click outside the color picker popover closes it immediately
    registerCustomHit({0.0, 0.0, kDesignW, kDesignH}, "mac.cp.outside", "", "",
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) {
                          colorPickerMacroId_ = 0;
                          dirty_ = true;
                        }
                      });
    ctx.set_fill_style(col(0xAA000000u));
    ctx.fill_round_rect(pop.x + 2.0, pop.y + 4.0, pop.w, pop.h, 7.0);
    ctx.set_fill_style(col(0xFA10141Eu));
    ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 7.0);
    const uint32_t curArgb = model_.macros()[static_cast<size_t>(colorPickerMacroId_ - 1)].color;
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(curArgb, 200)));
    ctx.set_stroke_width(1.2);
    ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 7.0);

    registerCustomHit(pop, "mac.cp.bg", "", "", [](double, double, int, Modifiers) {});

    // Header
    const std::string hdrTxt = model_.macros()[static_cast<size_t>(colorPickerMacroId_ - 1)].name + " · LED";
    drawText(ctx, themes_.makeMonoFont(8.4f, true), hdrTxt, pop.x + 9.0, pop.y + 12.0, pop.w - 34.0, curArgb, TextAlign::Left);
    const RectF closeR{pop.right() - 20.0, pop.y + 4.0, 16.0, 16.0};
    drawIconButton(ctx, rt, closeR, IconKind::Close, false, hoveredId_ == "mac.cp.close", 0xFF334155u, rt.colors.dim, 3.0f);
    registerCustomHit(closeR, "mac.cp.close", tr("Close color picker", "Zamknij próbnik kolorów"), "",
                      [this](double, double, int btn, Modifiers) { if (btn == 0) { colorPickerMacroId_ = 0; dirty_ = true; } });

    // Mini HSV Square (S horizontal, V vertical)
    const RectF svR{pop.x + 9.0, pop.y + 24.0, 128.0, 76.0};
    const uint32_t pureHue = hsvToArgb(colorPickerHue_, 1.0, 1.0);
    BLGradient satG(BLLinearGradientValues(svR.x, svR.y, svR.right(), svR.y));
    satG.add_stop(0.0, col(0xFFFFFFFFu));
    satG.add_stop(1.0, col(pureHue));
    ctx.set_fill_style(satG);
    ctx.fill_round_rect(svR.x, svR.y, svR.w, svR.h, 3.5);

    BLGradient valG(BLLinearGradientValues(svR.x, svR.y, svR.x, svR.bottom()));
    valG.add_stop(0.0, col(0x00000000u));
    valG.add_stop(1.0, col(0xFF000000u));
    ctx.set_fill_style(valG);
    ctx.fill_round_rect(svR.x, svR.y, svR.w, svR.h, 3.5);

    ctx.set_stroke_style(col(0x44FFFFFFu));
    ctx.set_stroke_width(0.9);
    ctx.stroke_round_rect(svR.x + 0.5, svR.y + 0.5, svR.w - 1.0, svR.h - 1.0, 3.5);

    const double dotX = svR.x + std::clamp(colorPickerSat_, 0.0, 1.0) * svR.w;
    const double dotY = svR.y + (1.0 - std::clamp(colorPickerVal_, 0.0, 1.0)) * svR.h;
    ctx.set_stroke_style(col(0xDD000000u));
    ctx.set_stroke_width(2.6);
    ctx.stroke_circle(dotX, dotY, 4.5);
    ctx.set_stroke_style(col(0xFFFFFFFFu));
    ctx.set_stroke_width(1.4);
    ctx.stroke_circle(dotX, dotY, 4.5);

    auto applySv = [this, svR, hsvToArgb](double lx, double ly) {
      colorPickerSat_ = std::clamp((lx - svR.x) / svR.w, 0.0, 1.0);
      colorPickerVal_ = 1.0 - std::clamp((ly - svR.y) / svR.h, 0.0, 1.0);
      model_.setMacroColor(colorPickerMacroId_, hsvToArgb(colorPickerHue_, colorPickerSat_, std::max(0.28, colorPickerVal_)));
      dirty_ = true;
    };
    registerCustomHit(svR, "mac.cp.sv", tr("Saturation & Brightness", "Nasycenie i jasność"),
                      tr("Click or drag inside square", "Kliknij lub przeciągnij wewnątrz kwadratu"),
                      [applySv](double lx, double ly, int btn, Modifiers) { if (btn == 0) applySv(lx, ly); },
                      [applySv](double lx, double ly) { applySv(lx, ly); });

    // Right info column: preview chip + #HEX + RND button
    const double rx = svR.right() + 7.0;
    const double rw = pop.right() - rx - 8.0;
    const RectF chipR{rx, svR.y, rw, 26.0};
    ctx.set_fill_style(col(curArgb));
    ctx.fill_round_rect(chipR.x, chipR.y, chipR.w, chipR.h, 4.0);
    ctx.set_stroke_style(col(0x66FFFFFFu));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(chipR.x + 0.5, chipR.y + 0.5, chipR.w - 1.0, chipR.h - 1.0, 4.0);

    char hexBuf[16];
    std::snprintf(hexBuf, sizeof(hexBuf), "#%06X", curArgb & 0xFFFFFFu);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), hexBuf, rx + rw * 0.5, chipR.bottom() + 12.0, rw, 0xFFE2E8F0u, TextAlign::Center);

    const RectF popRndR{rx, svR.bottom() - 22.0, rw, 22.0};
    drawAndRegisterActionButton(ctx, rt, popRndR, "mac.cp.rnd", "RND", false, curArgb,
                                tr("Randomize Color", "Losuj kolor"), "",
                                [this, rgbToHsv]() {
                                  model_.randomizeMacroColor(colorPickerMacroId_);
                                  rgbToHsv(model_.macros()[static_cast<size_t>(colorPickerMacroId_ - 1)].color,
                                           colorPickerHue_, colorPickerSat_, colorPickerVal_);
                                  dirty_ = true;
                                }, 8.4f, true);

    // Full Spectrum HUE Strip (0..360 deg)
    const RectF hueR{pop.x + 9.0, svR.bottom() + 10.0, pop.w - 18.0, 14.0};
    BLGradient hueG(BLLinearGradientValues(hueR.x, hueR.y, hueR.right(), hueR.y));
    hueG.add_stop(0.000, col(0xFFFF2A2Au));
    hueG.add_stop(0.166, col(0xFFFFFF2Au));
    hueG.add_stop(0.333, col(0xFF2AFF2Au));
    hueG.add_stop(0.500, col(0xFF2AFFFFu));
    hueG.add_stop(0.666, col(0xFF2A6BFFu));
    hueG.add_stop(0.833, col(0xFFFF2AFFu));
    hueG.add_stop(1.000, col(0xFFFF2A2Au));
    ctx.set_fill_style(hueG);
    ctx.fill_round_rect(hueR.x, hueR.y, hueR.w, hueR.h, 7.0);
    ctx.set_stroke_style(col(0x44FFFFFFu));
    ctx.set_stroke_width(0.9);
    ctx.stroke_round_rect(hueR.x + 0.5, hueR.y + 0.5, hueR.w - 1.0, hueR.h - 1.0, 7.0);

    const double hxPos = hueR.x + std::clamp(colorPickerHue_ / 360.0, 0.0, 1.0) * hueR.w;
    ctx.set_fill_style(col(0xFFFFFFFFu));
    ctx.fill_circle(hxPos, hueR.cy(), 5.5);
    ctx.set_stroke_style(col(0xFF0A0D14u));
    ctx.set_stroke_width(1.6);
    ctx.stroke_circle(hxPos, hueR.cy(), 5.5);

    auto applyHue = [this, hueR, hsvToArgb](double lx) {
      colorPickerHue_ = std::clamp((lx - hueR.x) / hueR.w, 0.0, 1.0) * 359.5;
      model_.setMacroColor(colorPickerMacroId_, hsvToArgb(colorPickerHue_, colorPickerSat_, std::max(0.28, colorPickerVal_)));
      dirty_ = true;
    };
    registerCustomHit(hueR, "mac.cp.hue", tr("Hue (0–360°)", "Barwa (0–360°)"),
                      tr("Click or drag along spectrum", "Kliknij lub przeciągnij po spektrum"),
                      [applyHue](double lx, double, int btn, Modifiers) { if (btn == 0) applyHue(lx); },
                      [applyHue](double lx, double) { applyHue(lx); });
  }
}

// ============================================================================
// Foreground Overlays (Picker, Preset Browser, Settings, Dropdown, Rich PPM Editor)
// ============================================================================

void UiApp::renderOverlays(BLContext& ctx, const ResolvedTheme& rt) {
  if (rt.nova) rt.nova->endSections();
  registeringOverlay_ = true;
  if (overlay_ == OverlayKind::InstrumentPicker) renderInstrumentPickerOverlay(ctx, rt);
  else if (overlay_ == OverlayKind::PresetBrowser) renderPresetBrowserOverlay(ctx, rt);
  else if (overlay_ == OverlayKind::Settings) renderSettingsOverlay(ctx, rt);
  else if (overlay_ == OverlayKind::Xd7AlgPicker) renderXd7AlgPickerOverlay(ctx, rt);

  if (dropdownOpen_) renderDropdownOverlay(ctx, rt);
  if (contextMenuOpen_) renderContextMenuOverlay(ctx, rt);

  // TopBar speaker hover channel-volume popover (controls exact same mixer.<inst>.gain as Mixer 16!)
  if (!topVolHoverInst_.empty() && overlay_ == OverlayKind::None && !dropdownOpen_ && !contextMenuOpen_) {
    const std::string gainCid = "mixer." + topVolHoverInst_ + ".gain";
    const double popW = 46.0;
    const double popH = 128.0;
    const double px = std::clamp(topVolAnchor_.cx() - popW * 0.5, 6.0, kDesignW - popW - 6.0);
    const double py = topVolAnchor_.bottom() + 2.0;
    const RectF pop{px, py, popW, popH};
    const RectF bridgeZone{std::min(topVolAnchor_.x, pop.x) - 6.0,
                           topVolAnchor_.y - 4.0,
                           std::max(topVolAnchor_.right(), pop.right()) - std::min(topVolAnchor_.x, pop.x) + 12.0,
                           pop.bottom() - topVolAnchor_.y + 10.0};
    const bool draggingThis = (activeDragCanonical_ == gainCid);
    const bool cursorInside = bridgeZone.contains(mouseX_, mouseY_);
    if (!cursorInside && !draggingThis) {
      topVolHoverInst_.clear();
    } else {
      const auto* im = model_.findInstrument(topVolHoverInst_);
      const uint32_t acc = im ? im->accentColor : rt.colors.accent;
      ctx.set_fill_style(col(0x99000000u));
      ctx.fill_round_rect(pop.x + 2.0, pop.y + 3.0, pop.w, pop.h, 6.0);
      ctx.set_fill_style(col(0xFA111622u));
      ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 6.0);
      ctx.set_stroke_style(col(ThemeEngine::withAlpha(acc, 195)));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 6.0);

      registerCustomHit(pop, "top.vol.pop.bg", "", "", [](double, double, int, Modifiers) {});

      const RectF faderR{pop.x + 4.0, pop.y + 5.0, pop.w - 8.0, pop.h - 10.0};
      drawAndRegisterFader(ctx, rt, faderR, gainCid, "VOL", "-", true, acc);
    }
  }
  registeringOverlay_ = false;
}

void UiApp::renderInstrumentPickerOverlay(BLContext& ctx, const ResolvedTheme& rt) {
  // Display order is independent of host parameter and bus indices.
  const auto& catalog = model_.instruments();
  std::vector<size_t> synths, drums;
  for (size_t i = 0; i < catalog.size(); ++i)
    (catalog[i].category == "drum" ? drums : synths).push_back(i);
  const auto mono = std::find_if(synths.begin(), synths.end(), [&](size_t i) { return catalog[i].id == "shlol"; });
  const auto acid = std::find_if(synths.begin(), synths.end(), [&](size_t i) { return catalog[i].id == "v303"; });
  if (mono != synths.end() && acid != synths.end() && mono < acid)
    std::rotate(mono + 1, acid, acid + 1);
  auto groupHeight = [](size_t count) { return 20.0 + 38.0 * ((count + 1) / 2); };
  const RectF pop{94.0, 38.0, 620.0, 24.0 + groupHeight(synths.size()) + groupHeight(drums.size())};
  ctx.set_fill_style(col(0x99000000u));
  ctx.fill_round_rect(pop.x + 3.0, pop.y + 5.0, pop.w, pop.h, 8.0);
  ctx.set_fill_style(col(0xFA10141Eu));
  ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 8.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 190)));
  ctx.set_stroke_width(1.2);
  ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 8.0);
  registerCustomHit(pop, "ov.picker.bg", "", "", [](double, double, int, Modifiers) {});

  auto drawGroup = [&](const std::string& hdr, const std::vector<size_t>& indices, double startY) {
    drawText(ctx, themes_.makeMonoFont(9.4f, true), hdr, pop.x + 14.0, startY + 9.0, 420.0, rt.colors.dim, TextAlign::Left);
    int idx = 0;
    const int cols = 2;
    const double cw = (pop.w - 36.0) / cols;
    const double ch = 33.0;
    for (size_t index : indices) {
      const auto& im = catalog[index];
      int colI = idx % cols;
      int rowI = idx / cols;
      const RectF cr{pop.x + 12.0 + colI * (cw + 12.0), startY + 22.0 + rowI * (ch + 5.0), cw, ch};
      const bool active = (im.id == model_.activeInstrumentId());
      const bool hov = (hoveredId_ == "pick." + im.id);
      const auto& chState = model_.channel(im.id);
      const bool playing = isInstrumentPlayingNow(im.id);

      ctx.set_fill_style(col(!chState.dspEnabled ? 0xFF0E1017u
                                                 : (active ? ThemeEngine::withAlpha(im.accentColor, 44)
                                                           : (hov ? 0xFF1D2332u : 0xFF151924u))));
      ctx.fill_round_rect(cr.x, cr.y, cr.w, cr.h, 5.0);
      ctx.set_stroke_style(col(!chState.dspEnabled ? ThemeEngine::withAlpha(rt.colors.border, 95)
                                                   : (active ? im.accentColor : (hov ? ThemeEngine::withAlpha(im.accentColor, 160) : 0x26FFFFFFu))));
      ctx.set_stroke_width(active ? 1.2 : 0.8);
      ctx.stroke_round_rect(cr.x + 0.5, cr.y + 0.5, cr.w - 1.0, cr.h - 1.0, 5.0);

      // Live activity dot (green when playing, gray when DSP OFF, accent otherwise)
      const auto fxBadges = activeChannelFxBadges(im.id);
      const bool hasFx = !fxBadges.empty();
      ctx.set_fill_style(col(!chState.dspEnabled ? 0xFF475569u : (playing ? 0xFF4ADE80u : im.accentColor)));
      ctx.fill_circle(cr.x + 11.0, cr.cy(), playing ? 4.0 : 3.5);
      drawText(ctx, themes_.makeSansFont(hasFx ? 10.0f : 10.8f, true), im.name, cr.x + 21.0,
               hasFx ? (cr.y + 10.5) : cr.cy(), cr.w - 108.0,
               !chState.dspEnabled ? 0xFF64748Bu : (active ? 0xFFFFFFFFu : rt.colors.text), TextAlign::Left);
      if (hasFx) {
        double fxX = cr.x + 21.0;
        const double fxY = cr.y + 19.5;
        const double fxMaxR = cr.right() - (im.category == "drum" ? 64.0 : 82.0);
        double fxNeed = -2.5;
        for (const auto& fb : fxBadges) fxNeed += (fb.label[2] == '\0' ? 17.5 : 22.5) + 2.5;
        const double fxFit = std::min(1.0, (fxMaxR - fxX) / fxNeed);
        for (const auto& fb : fxBadges) {
          const double pw = ((fb.label[2] == '\0') ? 17.5 : 22.5) * fxFit;
          ctx.set_fill_style(col(ThemeEngine::withAlpha(fb.color, 44)));
          ctx.fill_round_rect(fxX, fxY, pw, 10.5, 2.5);
          ctx.set_stroke_style(col(ThemeEngine::withAlpha(fb.color, 195)));
          ctx.set_stroke_width(0.75);
          ctx.stroke_round_rect(fxX + 0.35, fxY + 0.35, pw - 0.7, 9.8, 2.5);
          drawText(ctx, themes_.makeMonoFont(6.6f, true), fb.label, fxX + pw * 0.5, fxY + 5.2, pw - 2.0,
                   fb.color, TextAlign::Center);
          fxX += pw + 2.5 * fxFit;
        }
      }
      drawText(ctx, themes_.makeMonoFont(8.4f, false), std::to_string(im.year), cr.right() - 32.0, cr.cy(), 30.0,
               rt.colors.dim, TextAlign::Right);

      // Clean Mute [🔊/🔇] (silent modules auto-sleep at 0% CPU automatically)
      const RectF mutR{cr.right() - 24.0, cr.cy() - 10.0, 20.0, 20.0};
      drawIconButton(ctx, rt, mutR, chState.outputEnabled ? IconKind::SpeakerOn : IconKind::SpeakerOff,
                     false, hoveredId_ == "pick.mute." + im.id,
                     0xFF0E4434u, chState.outputEnabled ? 0xFF34D399u : 0xFF64748Bu, 3.0f);

      std::string pickDetail = im.circuitTag;
      if (hasFx) {
        pickDetail += " · FX: ";
        for (size_t fi = 0; fi < fxBadges.size(); ++fi) {
          if (fi > 0) pickDetail += ", ";
          pickDetail += fxBadges[fi].fullName;
        }
      }
      registerCustomHit({cr.x, cr.y, cr.w - 28.0, cr.h}, "pick." + im.id,
                        im.fullBrandModel() + " (" + std::to_string(im.year) + ") · " + im.subtitle,
                        pickDetail,
                        [this, id = im.id](double, double, int btn, Modifiers) {
                          if (btn == 0) {
                            model_.setActiveInstrument(id);
                            if (tab_ == WorkspaceTab::FxRack) setFxMasterMode(false);
                            setOverlay(OverlayKind::None);
                            dirty_ = true;
                          }
                        });
    if (im.category != "drum") {
      const RectF pin{cr.right() - 78, cr.cy() - 9, 18, 18};
      const bool on = model_.channel(im.id).midiPin;
      const auto key = "layer." + im.id;
      drawLayerGlyph(ctx, rt, pin, on, hoveredId_ == key, im.accentColor);
      registerCustomHit(pin, key, "LAYER",
          tr("Play MIDI notes alongside the selected instrument. Click to toggle.",
             "Graj nuty MIDI razem z wybranym instrumentem. Kliknij, aby przełączyć."),
          [this, id = im.id, on](double, double, int btn, Modifiers) {
            if (btn == 0) { pushUndoSnapshot(); model_.setMidiPin(id, !on); dirty_ = true; }
          });
    }
      registerCustomHit(mutR, "pick.mute." + im.id, im.fullBrandModel() + (chState.outputEnabled ? tr(" — Mute", " — Wycisz") : tr(" — Unmute", " — Odcisz")),
                        tr("Mute / unmute channel audio output", "Wycisz / włącz wyjście audio kanału"),
                        [this, id = im.id, en = chState.outputEnabled](double, double, int btn, Modifiers) {
                          if (btn == 0) model_.setChannelOutput(id, !en);
                        });
      ++idx;
    }
  };

  drawGroup(std::string(tr("SYNTHESIZERS", "SYNTEZATORY")) + " (" + std::to_string(synths.size()) + ") · MUTE",
            synths, pop.y + 10.0);
  drawGroup(std::string(tr("DRUM MACHINES", "AUTOMATY PERKUSYJNE")) + " (" + std::to_string(drums.size()) + ")",
            drums, pop.y + 10.0 + groupHeight(synths.size()));
}

namespace {
// 8-color preset-tag palette (colored preset dots)
const uint32_t kPresetTagColors[8] = {
    0xFFEF4444u, 0xFFF97316u, 0xFFEAB308u, 0xFF22C55Eu,
    0xFF06B6D4u, 0xFF3B82F6u, 0xFF8B5CF6u, 0xFF94A3B8u,
};
} // namespace

void UiApp::renderPresetBrowserOverlay(BLContext& ctx, const ResolvedTheme& rt) {
  const std::string& instId = model_.activeInstrumentId();
  const auto& presets = model_.presetsFor(instId);
  const int curIdx = model_.activePresetIndex(instId);

  const RectF pop{200.0, 70.0, 424.0, 490.0};
  ctx.set_fill_style(col(0x99000000u));
  ctx.fill_round_rect(pop.x + 3.0, pop.y + 5.0, pop.w, pop.h, 8.0);
  ctx.set_fill_style(col(0xFA10141Eu));
  ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 8.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 190)));
  ctx.set_stroke_width(1.2);
  ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 8.0);
  registerCustomHit(pop, "ov.pb.bg", "", "", [this](double, double, int, Modifiers) { presetTagEditIdx_ = -1; });

  // Row 1: Search presets, with Save controls shown on demand.
  const RectF hdr{pop.x + 10.0, pop.y + 8.0, pop.w - 20.0, 26.0};
  const double catW = 66.0;
  const double saveW = 64.0;
  const double saveToggleW = 58.0;
  const RectF searchR{hdr.x, hdr.y + 1.0, hdr.w - saveToggleW - 6.0, 24.0};
  ctx.set_fill_style(col(0xFF090C12u));
  ctx.fill_round_rect(searchR.x, searchR.y, searchR.w, searchR.h, 4.0);
  ctx.set_stroke_style(col(presetSearchInputActive_ ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 180)));
  ctx.stroke_round_rect(searchR.x + 0.5, searchR.y + 0.5, searchR.w - 1.0, searchR.h - 1.0, 4.0);
  const std::string searchDisp = presetSearchBuf_.empty()
                                     ? tr("SEARCH presets (name/category/tag)...", "SZUKAJ presetów (nazwa/kategoria/tag)...")
                                     : (presetSearchBuf_ + (presetSearchInputActive_ ? "|" : ""));
  const double searchTextW = searchR.w - (presetSearchBuf_.empty() ? 16.0 : 42.0);
  drawText(ctx, themes_.makeMonoFont(8.4f, false), searchDisp, searchR.x + 8.0, searchR.cy(), searchTextW,
           presetSearchBuf_.empty() ? rt.colors.dim : 0xFFFFFFFFu, TextAlign::Left);
  registerCustomHit(searchR, "pb.search", tr("Search presets", "Szukaj presetów"),
                    tr("Type to filter by name, category or pack", "Pisz, aby filtrować po nazwie, kategorii lub paczce"),
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) { presetSearchInputActive_ = true; savingPresetInputActive_ = false; dirty_ = true; }
                    });
  if (!presetSearchBuf_.empty()) {
    const RectF clearR{searchR.right() - 26.0, searchR.y + 3.0, 22.0, searchR.h - 6.0};
    drawIconButton(ctx, rt, clearR, IconKind::Close, false, hoveredId_ == "pb.search.clear",
                   0xFF1E293Bu, rt.colors.dim, 2.5f);
    registerCustomHit(clearR, "pb.search.clear", tr("Clear search", "Wyczyść wyszukiwanie"), "",
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) { presetSearchBuf_.clear(); presetScrollY_ = 0.0; presetSearchInputActive_ = true; dirty_ = true; }
                      });
  }

  drawAndRegisterActionButton(ctx, rt, {searchR.right() + 6.0, hdr.y + 1.0, saveToggleW, 24.0}, "pb.savetoggle",
                              tr("SAVE", "ZAPISZ"), savePresetPanelOpen_, rt.colors.accent,
                              tr("Save current preset", "Zapisz bieżący preset"),
                              tr("Open or close preset save controls", "Pokaż lub ukryj zapis presetu"),
                              [this]() {
                                savePresetPanelOpen_ = !savePresetPanelOpen_;
                                presetSearchInputActive_ = false;
                                savingPresetInputActive_ = savePresetPanelOpen_;
                                dirty_ = true;
                              }, 8.4f, true);

  double toolsY = hdr.bottom() + 5.0;
  if (savePresetPanelOpen_) {
  // Category selector pill (cycles User / Bass / Lead / Pad / Keys / Pluck / Acid / Drums / FX)
  static const char* kCategories[] = {"User", "Bass", "Lead", "Pad", "Keys", "Pluck", "Acid", "Drums", "FX"};
  const RectF inpR{hdr.x, toolsY, hdr.w - catW - saveW - 10.0, 24.0};
  ctx.set_fill_style(col(0xFF090C12u));
  ctx.fill_round_rect(inpR.x, inpR.y, inpR.w, inpR.h, 4.0);
  ctx.set_stroke_style(col(savingPresetInputActive_ ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 180)));
  ctx.stroke_round_rect(inpR.x + 0.5, inpR.y + 0.5, inpR.w - 1.0, inpR.h - 1.0, 4.0);
  const std::string saveDisp = savePresetNameBuf_.empty()
                                   ? (savingPresetInputActive_ ? tr("Type name & Enter...", "Wpisz nazwę i Enter...") : tr("New preset name...", "Nazwa nowego presetu..."))
                                   : (savePresetNameBuf_ + (savingPresetInputActive_ ? "|" : ""));
  drawText(ctx, themes_.makeMonoFont(9.0f, false), saveDisp, inpR.x + 8.0, inpR.cy(), inpR.w - 16.0,
           savePresetNameBuf_.empty() ? rt.colors.dim : 0xFFFFFFFFu, TextAlign::Left);
  registerCustomHit(inpR, "pb.input", tr("New preset name", "Nazwa nowego presetu"),
                    tr("Click, type name and press Enter", "Kliknij, wpisz nazwę i naciśnij Enter"),
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) { savingPresetInputActive_ = true; presetSearchInputActive_ = false; dirty_ = true; }
                    });
  const RectF catR{inpR.right() + 5.0, toolsY, catW, 24.0};
  drawAndRegisterActionButton(ctx, rt, catR, "pb.cat", savePresetCategory_, false, 0xFF38BDF8u,
                              std::string(tr("Preset category: ", "Kategoria presetu: ")) + savePresetCategory_, tr("Click to change category when saving", "Kliknij aby zmienić kategorię przy zapisie"),
                              [this]() {
                                constexpr size_t N = sizeof(kCategories) / sizeof(kCategories[0]);
                                size_t cur = 0;
                                for (size_t i = 0; i < N; ++i) {
                                  if (savePresetCategory_ == kCategories[i]) { cur = i; break; }
                                }
                                savePresetCategory_ = kCategories[(cur + 1) % N];
                                dirty_ = true;
                              }, 8.4f, true);

  drawAndRegisterActionButton(ctx, rt, {catR.right() + 5.0, toolsY, saveW, 24.0}, "pb.savebtn", tr("SAVE", "ZAPISZ"), true,
                              rt.colors.accent, tr("Save as .vgpreset", "Zapisz jako .vgpreset"), "",
                              [this, instId]() {
                                std::string nm = savePresetNameBuf_.empty()
                                                     ? ("User Patch " + std::to_string(model_.presetsFor(instId).size() + 1))
                                                     : savePresetNameBuf_;
                                model_.saveUserPreset(instId, nm, savePresetCategory_);
                                savePresetNameBuf_.clear();
                                savingPresetInputActive_ = false;
                                savePresetPanelOpen_ = false;
                              }, 8.8f, true);
    toolsY = inpR.bottom() + 5.0;
  }

  // Tag color filter: ALL plus the eight user tag colors.
  const double tagY = toolsY;
  drawText(ctx, themes_.makeMonoFont(7.6f, true), tr("TAGS", "TAGI"), hdr.x, tagY + 10.0, 36.0,
           rt.colors.dim, TextAlign::Left);
  drawAndRegisterActionButton(ctx, rt, {hdr.x + 38.0, tagY, 40.0, 20.0}, "pb.tagfilter.all", "ALL",
                              presetTagFilter_ < 0, rt.colors.accent, tr("All tag colors", "Wszystkie kolory tagów"), "",
                              [this]() { presetTagFilter_ = -1; presetTagEditIdx_ = -1; presetScrollY_ = 0.0; dirty_ = true; }, 7.4f, true);
  const double tagFilterW = 22.0;
  for (int c = 0; c < 8; ++c) {
    const RectF fr{hdr.x + 82.0 + c * (tagFilterW + 3.0), tagY, tagFilterW, 20.0};
    drawButton(ctx, themes_, rt, {fr, "", presetTagFilter_ == c, hoveredId_ == ("pb.tagfilter." + std::to_string(c)), false,
                                   kPresetTagColors[c], 3.0f, 7.0f, true});
    ctx.set_fill_style(col(kPresetTagColors[c]));
    ctx.fill_round_rect(fr.cx() - 4.0, fr.cy() - 4.0, 8.0, 8.0, 2.0);
    registerCustomHit(fr, "pb.tagfilter." + std::to_string(c), tr("Filter by tag color", "Filtruj po kolorze tagu"), "",
                      [this, c](double, double, int btn, Modifiers) {
                        if (btn == 0) { presetTagFilter_ = (presetTagFilter_ == c) ? -1 : c; presetTagEditIdx_ = -1; presetScrollY_ = 0.0; dirty_ = true; }
                      });
  }

  // File actions row: Export .vgpreset | Import .vgpreset | [Folder] | [Refresh]
  const double row2Y = tagY + 24.0;
  const double iconBtnW = 26.0;
  const double textBtnW = (hdr.w - 2.0 * iconBtnW - 15.0) * 0.5;
  drawAndRegisterActionButton(ctx, rt, {hdr.x, row2Y, textBtnW, 21.0}, "pb.export", tr("EXPORT .vgpreset", "EKSPORT .vgpreset"), false,
                              rt.colors.accent, tr("Export current preset to file", "Eksportuj bieżący preset do pliku"),
                              tr("Save .vgpreset file anywhere on disk", "Zapisz plik .vgpreset w dowolnym folderze na dysku"),
                              [this, instId]() { model_.exportCurrentPresetToFile(instId); }, 8.0f, true);
  drawAndRegisterActionButton(ctx, rt, {hdr.x + textBtnW + 5.0, row2Y, textBtnW, 21.0}, "pb.import", tr("IMPORT .vgpreset", "IMPORT .vgpreset"), false,
                              0xFF38BDF8u, tr("Import preset from .vgpreset file", "Importuj preset z pliku .vgpreset"),
                              tr("Load an external .vgpreset file from disk and add to library", "Wczytaj zewnętrzny plik .vgpreset z dysku i zapisz w bibliotece"),
                              [this, instId]() {
                                if (model_.importPresetFromFile(instId)) setOverlay(OverlayKind::None);
                              }, 8.0f, true);

  const RectF folderR{hdr.x + 2.0 * textBtnW + 10.0, row2Y, iconBtnW, 21.0};
  const bool folderHov = (hoveredId_ == "pb.folder");
  drawIconButton(ctx, rt, folderR, IconKind::Folder, false, folderHov, 0xFF1E293Bu, 0xFFCBD5E1u, 3.5f);
  registerCustomHit(folderR, "pb.folder",
                    tr("Open external presets folder", "Otwórz folder zewnętrznych presetów"),
                    tr("LMB: Documents/VibeVolt/presets/ · RMB: active instrument subfolder",
                       "LPM: Documents/VibeVolt/presets/ · PPM: podfolder aktywnego instrumentu"),
                    [this, instId](double, double, int btn, Modifiers) {
                      if (auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr) {
                        if (btn == 1) pm->openPresetsFolder(instId);
                        else if (btn == 0) pm->openPresetsFolder("");
                      }
                    });

  const RectF refreshR{folderR.right() + 5.0, row2Y, iconBtnW, 21.0};
  const bool refreshHov = (hoveredId_ == "pb.refresh");
  drawIconButton(ctx, rt, refreshR, IconKind::Refresh, false, refreshHov, 0xFF0F2940u, 0xFF38BDF8u, 3.5f);
  registerCustomHit(refreshR, "pb.refresh",
                    tr("Refresh external presets", "Odśwież zewnętrzne presety"),
                    tr("Rescan Documents/VibeVolt/presets/ and external preset packs",
                       "Przeskanuj ponownie Documents/VibeVolt/presets/ i zewnętrzne paczki presetów"),
                    [this, instId](double, double, int btn, Modifiers) {
                      if (btn == 0) {
                        model_.refreshUserPresets(instId);
                        dirty_ = true;
                      }
                    });

  // Build unified category-grouped visual row list (USER first, then merged baked-in + external presets by category!)
  struct PbRow {
    bool isHeader = false;
    std::string headerTitle;
    int presetIdx = -1;
  };
  std::vector<PbRow> rows;
  std::vector<int> userOnlyIndices;
  std::vector<std::string> catOrder;
  std::map<std::string, std::vector<int>> catBuckets;
  auto lowerPresetText = [](std::string text) {
    for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
  };
  const std::string searchQuery = lowerPresetText(presetSearchBuf_);
  for (int i = 0; i < static_cast<int>(presets.size()); ++i) {
    const auto& p = presets[static_cast<size_t>(i)];
    const std::string cat = p.category.empty() ? (p.isUser ? "User" : "Factory") : p.category;
    if (!searchQuery.empty()) {
      std::string searchableTags;
      const auto tags = model_.effectivePresetTags(instId, i);
      static constexpr const char* kTagNames[8] = {"red", "orange", "yellow", "green", "cyan", "blue", "violet", "gray"};
      for (uint8_t tag : tags) {
        if (tag < 8) searchableTags += std::string(" ") + kTagNames[tag] + " " + std::to_string(tag);
      }
      const std::string haystack = lowerPresetText(p.name + " " + cat + " " + p.packName + searchableTags);
      if (haystack.find(searchQuery) == std::string::npos) continue;
    }
    if (presetTagFilter_ >= 0) {
      const auto tags = model_.effectivePresetTags(instId, i);
      if (std::find(tags.begin(), tags.end(), static_cast<uint8_t>(presetTagFilter_)) == tags.end()) continue;
    }
    if (p.isUser && (cat == "User" || cat == "USER")) {
      userOnlyIndices.push_back(i);
    } else {
      if (!catBuckets.count(cat)) catOrder.push_back(cat);
      catBuckets[cat].push_back(i);
    }
  }
  if (!userOnlyIndices.empty()) {
    rows.push_back({true, "USER (.vgpreset) · " + std::to_string(userOnlyIndices.size()), -1});
    for (int idx : userOnlyIndices) rows.push_back({false, "", idx});
  }
  for (const auto& cat : catOrder) {
    const auto& vec = catBuckets[cat];
    rows.push_back({true, cat + " · " + std::to_string(vec.size()), -1});
    for (int idx : vec) rows.push_back({false, "", idx});
  }

  // Scrollable list area + visible draggable vertical scrollbar
  const RectF listR{pop.x + 10.0, row2Y + 27.0, pop.w - 20.0, pop.bottom() - (row2Y + 27.0) - 10.0};
  const double rowH = 25.0;
  const double contentH = rows.size() * rowH;
  const double maxScroll = std::max(0.0, contentH - listR.h);
  presetScrollY_ = std::clamp(presetScrollY_, 0.0, maxScroll);
  const bool needSb = (maxScroll > 0.5);
  const double sbW = needSb ? 10.0 : 0.0;
  const double itemW = listR.w - (needSb ? (sbW + 4.0) : 0.0);

  registerCustomHit(listR, "pb.list", "", "", [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                    [this, maxScroll](double, double dy) {
                      presetScrollY_ = std::clamp(presetScrollY_ - dy * 42.0, 0.0, maxScroll);
                    });

  ctx.save();
  ctx.clip_to_rect(BLRect(listR.x, listR.y, itemW + 2.0, listR.h));
  for (size_t ri = 0; ri < rows.size(); ++ri) {
    const RectF rr{listR.x, listR.y + ri * rowH - presetScrollY_, itemW, rowH - 2.0};
    if (rr.bottom() < listR.y || rr.y > listR.bottom()) continue;
    const auto& row = rows[ri];
    if (row.isHeader) {
      ctx.set_fill_style(col(0xFF0C101Au));
      ctx.fill_round_rect(rr.x, rr.y + 2.0, rr.w, rr.h - 4.0, 3.0);
      drawText(ctx, themes_.makeMonoFont(7.8f, true), row.headerTitle, rr.x + 8.0, rr.cy(), rr.w - 16.0,
               ThemeEngine::withAlpha(rt.colors.accent, 220), TextAlign::Left);
      continue;
    }

    const int i = row.presetIdx;
    const auto& p = presets[static_cast<size_t>(i)];
    const bool sel = (i == curIdx);
    const std::string itemHitId = "pb.item." + std::to_string(i);
    const std::string tagPrefix = "pb.tag." + std::to_string(i) + ".";
    const bool hov = (hoveredId_ == itemHitId || hoveredId_.rfind(tagPrefix, 0) == 0 ||
                      hoveredId_ == "pb.del." + std::to_string(i));
    ctx.set_fill_style(col(sel ? ThemeEngine::withAlpha(rt.colors.accent, 52) : (hov ? 0xFF1B2130u : 0xFF131722u)));
    ctx.fill_round_rect(rr.x, rr.y, rr.w, rr.h, 3.5);

    char num[24]{};
    std::snprintf(num, sizeof(num), "%02d", i + 1);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), num, rr.x + 8.0, rr.cy(), 22.0,
             sel ? rt.colors.accent : rt.colors.dim, TextAlign::Left);

    const auto rowTags = model_.effectivePresetTags(instId, i);
    const double badgeReserve = p.isUser ? 96.0 : 76.0;
    const double dotsRight = rr.right() - badgeReserve;
    const double dotsWidth = hov ? (8.0 * 11.0 + 4.0) : (rowTags.empty() ? 0.0 : (static_cast<double>(rowTags.size()) * 9.0 + 4.0));
    const double dotsLeft = dotsRight - dotsWidth;
    const double nameX = rr.x + 30.0;
    const double nameMaxW = std::max(40.0, dotsLeft - nameX - 6.0);
    const BLFont nameFont = themes_.makeSansFont(9.8f, sel);
    const double fullNameW = measureTextWidth(nameFont, p.name);

    if (hov && fullNameW > nameMaxW) {
      // Smooth marquee scroll bounded strictly before the tag-dots zone
      const double overflow = fullNameW - nameMaxW + 10.0;
      const double speed = 28.0; // px/sec
      const double cycle = 0.45 + overflow / speed + 0.55;
      const double t = std::fmod(hoverTimeSec_, cycle);
      const double offset = (t < 0.45) ? 0.0 : std::min(overflow, (t - 0.45) * speed);
      ctx.save();
      ctx.clip_to_rect(BLRect(nameX, rr.y, nameMaxW, rr.h));
      drawText(ctx, nameFont, p.name, nameX - offset, rr.cy(), fullNameW + 16.0,
               sel ? 0xFFFFFFFFu : rt.colors.text, TextAlign::Left);
      ctx.restore();
      dirty_ = true;
    } else {
      const std::string nameClipped = truncateText(nameFont, p.name, nameMaxW);
      drawText(ctx, nameFont, nameClipped, nameX, rr.cy(), nameMaxW,
               sel ? 0xFFFFFFFFu : rt.colors.text, TextAlign::Left);
    }

    // Right-aligned tag dots (or inline 8-color picker in the exact same right-side spot on hover)
    if (hov) {
      for (int c = 0; c < 8; ++c) {
        const bool on = std::find(rowTags.begin(), rowTags.end(), static_cast<uint8_t>(c)) != rowTags.end();
        const double cx = dotsRight - 6.0 - static_cast<double>(7 - c) * 11.0;
        const std::string tid = tagPrefix + std::to_string(c);
        const bool cHov = (hoveredId_ == tid);
        const double rad = on ? 3.8 : (cHov ? 3.6 : 2.8);
        ctx.set_fill_style(col(kPresetTagColors[c]));
        ctx.fill_circle(cx, rr.cy(), rad);
        ctx.set_stroke_style(col(on ? 0xFFFFFFFFu : (cHov ? rt.colors.accent : 0x66000000u)));
        ctx.set_stroke_width(on ? 1.2 : 0.7);
        ctx.stroke_circle(cx, rr.cy(), rad);
        registerCustomHit({cx - 5.5, rr.y + 1.0, 11.0, rr.h - 2.0}, tid, "", "",
                          [this, instId, i, c](double, double, int btn, Modifiers) {
                            if (btn == 0) {
                              model_.togglePresetTag(instId, i, c);
                              userConfig_.data().presetTagsJson = model_.presetTagOverridesJson();
                              persistUserConfig();
                              dirty_ = true;
                            }
                          });
      }
    } else {
      for (size_t k = 0; k < rowTags.size(); ++k) {
        const uint8_t c = rowTags[rowTags.size() - 1 - k];
        if (c > 7) continue;
        const double dotX = dotsRight - 5.0 - static_cast<double>(k) * 9.0;
        ctx.set_fill_style(col(kPresetTagColors[c]));
        ctx.fill_circle(dotX, rr.cy(), 3.2);
        ctx.set_stroke_style(col(0x66000000u));
        ctx.set_stroke_width(0.7);
        ctx.stroke_circle(dotX, rr.cy(), 3.2);
      }
    }

    std::string badge = p.category;
    if (p.isUser) {
      badge = !p.packName.empty() ? p.packName : "EXT";
      if (badge.size() > 12) badge = badge.substr(0, 11) + ".";
    }
    drawText(ctx, themes_.makeMonoFont(7.8f, p.isUser), badge,
             rr.right() - (p.isUser ? 26.0 : 8.0), rr.cy(), 74.0,
             p.isUser ? 0xFF38BDF8u : rt.colors.dim, TextAlign::Right);

    const std::string tipDetail = p.isUser
                                      ? (std::string(tr("External preset: ", "Zewnętrzny preset: ")) +
                                         (!p.relPath.empty() ? p.relPath : p.filename))
                                      : (std::string(tr("Category: ", "Kategoria: ")) + p.category);
    registerCustomHit({rr.x, rr.y, dotsLeft - rr.x - 2.0, rr.h}, itemHitId,
                      p.name, tipDetail,
                      [this, instId, i](double, double, int btn, Modifiers) {
                        if (btn == 0) { model_.loadPreset(instId, i); setOverlay(OverlayKind::None); }
                      });
    if (p.isUser) {
      const RectF delR{rr.right() - 20.0, rr.y + 3.0, 18.0, rr.h - 6.0};
      drawIconButton(ctx, rt, delR, IconKind::Trash, false, hoveredId_ == "pb.del." + std::to_string(i), 0xFF7F1D1Du, 0xFFF87171u, 3.0f);
      registerCustomHit(delR, "pb.del." + std::to_string(i), tr("Delete external preset", "Usuń zewnętrzny preset"), "",
                        [this, instId, i](double, double, int btn, Modifiers) {
                          if (btn == 0) model_.deleteUserPreset(instId, i);
                        });
    }
  }
  ctx.restore();

  if (rows.empty()) {
    drawText(ctx, themes_.makeSansFont(9.0f, false), tr("No matching presets", "Brak pasujących presetów"),
             listR.cx(), listR.cy(), listR.w - 20.0, rt.colors.dim, TextAlign::Center);
  }

  // Visible, draggable vertical scrollbar whenever preset list overflows!
  if (needSb) {
    const RectF sbTrack{listR.right() - sbW, listR.y, sbW, listR.h};
    ctx.set_fill_style(col(0xFF0A0D14u));
    ctx.fill_round_rect(sbTrack.x + 1.0, sbTrack.y, sbTrack.w - 2.0, sbTrack.h, 4.0);
    const double visFrac = std::clamp(listR.h / std::max(1.0, contentH), 0.12, 1.0);
    const double thumbH = std::max(24.0, sbTrack.h * visFrac);
    const double frac = presetScrollY_ / maxScroll;
    const double thumbY = sbTrack.y + frac * (sbTrack.h - thumbH);
    ctx.set_fill_style(col(hoveredId_ == "pb.vscroll" || activeDragId_ == "pb.vscroll" ? rt.colors.accent : 0xFF475569u));
    ctx.fill_round_rect(sbTrack.x + 1.5, thumbY, sbTrack.w - 3.0, thumbH, 3.5);

    auto applySb = [this, sbTrack, thumbH, maxScroll](double ly) {
      const double f = std::clamp((ly - sbTrack.y - thumbH * 0.5) / std::max(1.0, sbTrack.h - thumbH), 0.0, 1.0);
      presetScrollY_ = f * maxScroll;
    };
    registerCustomHit({sbTrack.x - 2.0, sbTrack.y, sbTrack.w + 4.0, sbTrack.h}, "pb.vscroll",
                      tr("Scroll preset list", "Przewijanie listy presetów"), tr("Drag up / down or use mouse wheel", "Przeciągnij w górę / w dół lub użyj kółka myszy"),
                      [applySb](double, double ly, int btn, Modifiers) { if (btn == 0) applySb(ly); },
                      [applySb](double, double ly) { applySb(ly); });
  }
}

void UiApp::renderSettingsOverlay(BLContext& ctx, const ResolvedTheme& rt) {
  const double popW = 424.0;
  const double popH = settingsChangelogOpen_ ? 610.0 : (settingsAppearanceOpen_ ? 556.0 : 560.0);
  const RectF pop{kDesignW - popW - 10.0, 38.0, popW, popH};
  ctx.set_fill_style(col(0xB8000000u));
  ctx.fill_round_rect(pop.x + 3.0, pop.y + 5.0, pop.w, pop.h, 6.0);
  BLGradient pBg(BLLinearGradientValues(pop.x, pop.y, pop.x, pop.bottom()));
  pBg.add_stop(0.0, col(0xFA141822u));
  pBg.add_stop(1.0, col(0xFA0C0F16u));
  ctx.set_fill_style(pBg);
  ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 6.0);
  ctx.set_stroke_style(col(0x1EFFFFFFu));
  ctx.set_stroke_width(0.8);
  ctx.stroke_line(pop.x + 6.0, pop.y + 1.0, pop.right() - 6.0, pop.y + 1.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 185)));
  ctx.set_stroke_width(1.1);
  ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 6.0);
  registerCustomHit(pop, "ov.settings.bg", "", "", [](double, double, int, Modifiers) {});

  double y = pop.y + 12.0;
  const double lx = pop.x + 14.0;
  const double lw = pop.w - 28.0;

  // Crisp close [X] button (always visible in Settings, Themes & Changelog views)
  {
    const RectF closeR{pop.right() - 32.0, pop.y + 8.0, 22.0, 20.0};
    drawIconButton(ctx, rt, closeR, IconKind::Close, false, hoveredId_ == "set.close", 0xFF334155u, 0xFFE2E8F0u, 3.5f);
    registerCustomHit(closeR, "set.close", tr("Close Settings", "Zamknij Ustawienia"), "Esc",
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) setOverlay(OverlayKind::None);
                      });
  }

  // Optional QoL Links sub-view inside Settings
  if (QolLinksView::renderIfOpen(*this, ctx, rt, pop)) {
    return;
  }

  // Optional calm monochrome changelog sub-view inside Settings (non-ostentatious)
  if (settingsChangelogOpen_) {
    drawText(ctx, themes_.makeMonoFont(8.8f, true),
             tr("VERSION HISTORY · VIBEVOLT", "HISTORIA WERSJI · VIBEVOLT"),
             lx, y + 6.0, lw - 114.0, rt.colors.dim, TextAlign::Left);
    drawAndRegisterActionButton(ctx, rt, {pop.right() - 114.0, pop.y + 8.5, 76.0, 19.0}, "set.chlog.back",
                                tr("< BACK", "< POWRÓT"), false,
                                0xFF64748Bu, tr("Back to Settings", "Wróć do ustawień"), "",
                                [this]() { settingsChangelogOpen_ = false; dirty_ = true; }, 8.0f, true);
    double cy = pop.y + 38.0;

    struct ReleaseNote {
      const char* ver;
      const char* titleEn;
      const char* titlePl;
      const char* l1En;
      const char* l1Pl;
      const char* l2En;
      const char* l2Pl;
      const char* l3En;
      const char* l3Pl;
    };
    static constexpr ReleaseNote kReleases[] = {
        {"v2.45.0",
         "VOLT Theme, MOD MINI, Orbit Theme & New Factory Sounds",
         "Motyw VOLT, MOD MINI, motyw Orbit i nowe brzmienia",
         "• External audio through the plugin sidechain (EXT IN); compact MINI macro view in MOD.",
         "• Zewnętrzne audio przez sidechain wtyczki (EXT IN); kompaktowy widok makr MINI w MOD.",
         "• New default VOLT theme, plus Cockpit and Orbit (Cockpit replaces Silver Hi-Fi, Titanium, Spectrum and Obsidian). Reworked and extended factory bank (521 presets) with mod wheel on the new patches; SLIP repeat mode.",
         "• Nowy domyślny motyw VOLT oraz Cockpit i Orbit (Cockpit zastępuje Silver Hi-Fi, Titanium, Spectrum i Obsidian). Przerobiony i powiększony bank fabryczny (521 presetów) z modwheelem w nowych brzmieniach; tryb SLIP.",
         "• Fixed: compressor thresholds and OFF state, preset EQ, V-Xa voice panning, preset arrows now follow the list order.",
         "• Poprawki: progi i wyłączanie kompresora, EQ w presetach, panorama głosów V-Xa, strzałki presetów w kolejności listy."},
        {"v44.2",
         "Internal Headroom Audit, MS-XX Patchbay MOD AMT, LeanDrum PAN 0 & Global MOD Isolation",
         "Audyt Headroomu DSP, MS-XX MOD AMT, Centrum LeanDrum PAN 0 i Izolacja Globalnego MOD",
         "• Replaced internal -1.7 dBFS softLimit bottlenecks across all 16 instruments, BBD chorus, Channel/Master FX & mixer summing with linear +18 dBFS headroom (and linear >0 dBFS XD7 DAC headroom).",
         "• Usunięto wewnętrzne progi softLimit (-1.7 dBFS) we wszystkich 16 instrumentach, BBD chorusie, FX i mikserze na rzecz liniowego headroomu +18 dBFS (oraz liniowego headroomu DAC w XD7).",
         "• Scoped MS-XX MOD AMT strictly to patchbay cables (no unpatched filter cutoff shift); centered LeanDrum LM-V default stereo panning at PAN 0.",
         "• Ograniczono MS-XX MOD AMT wyłącznie do kabli patchbaya (brak przesuwania cutoffu bez patchy); wycentrowano domyślne panoramowanie LeanDrum LM-V na PAN 0.",
         "• Isolated MOD Macros (expanded to 24 slots), LFOs & ENVs per instrument across preset loads, quick-bind & CURRENT INSTRUMENT scope so same-named macros never collide.",
         "• Odizolowano makra MOD (24 sloty), LFO i ENV per instrument przy ładowaniu presetów, szybkim bindowaniu i w widoku AKTYWNY INSTRUMENT — makra o tej samej nazwie nigdy się nie łączą."},
        {"v44.1",
         "Master FX/Fader Bus Gating Fix, 8008 CY/OH Split, Drum Self-Cut, MOD MIN/MAX & LFO/ENV Rename",
         "Naprawa Master FX/Suwaka, Rozdzielenie 8008 CY/OH, Self-Cut Perkusji, Zakres MOD MIN/MAX i Nazwy LFO/ENV",
         "• Fixed inactive Aux Multi-Out stem buses leaking dry audio past Master FX & Master Fader; removed forced compressor saturation below 0 dBFS.",
         "• Naprawiono przeciek nieaktywnych szyn Aux Multi-Out omijających Master FX i suwak Master; usunięto wymuszoną saturację kompresorów poniżej 0 dBFS.",
         "• Gave 8008 Cymbal (CY) a dedicated 2.65 kHz mid-band filter with TONE crossfade distinct from OH; added clean hardware-faithful self-cut retrigger on 8008 & HEX-V.",
         "• Rozdzielono 8008 Cymbal (CY) osobnym filtrem pasmowym 2.65 kHz z regulacją TONE (odmiennym od OH); dodano czysty monofoniczny retrigger (self-cut) w 8008 i HEX-V.",
         "• Matched MOD MIN/MAX knob arcs 1:1 with DSP, enabled click-to-rename on LFO & ENV cards, and unified Stereo Delay sync into a single BPM/MS button.",
         "• Dopasowano łuki MOD MIN/MAX na knobach 1:1 z DSP, dodano zmianę nazw kart LFO i ENV oraz uproszczono przełącznik Stereo Delay do jednego przycisku BPM/MS."},
        {"v44.0",
         "Master FX/Compressors Fix, BPM Sync, Drag Card & Preset Calibration",
         "Naprawa Master FX/Kompresorów, Sync BPM, Przeciąganie FX i Kalibracja Presetów",
         "• Fixed Master FX & Compressor threshold curves (VCA/Opto/FET), enforced -inf dB hard mute on Master fader.",
         "• Naprawiono krzywe progu kompresorów (VCA/Opto/FET) oraz twarde wyciszenie -inf dB suwaka Master.",
         "• Defaulted Stereo Delay to linked BPM sync with BPM/HZ & L.BP/R.BP toggles + floating drag card in Signal Chain.",
         "• Domyślny linked BPM sync w Stereo Delay z przełącznikami BPM/HZ i L.BP/R.BP oraz unoszący się kafelek przy przeciąganiu FX.",
         "• Renamed MIXER 16 -> MIXER, removed 'R' randomization shortcut, and calibrated masterVol across all 468 factory presets.",
         "• Zmieniono MIXER 16 -> MIXER, usunięto skrót 'R' do losowania i wyrównano głośność masterVol we wszystkich 468 presetach fabrycznych."},
        {"v43.9",
         "Strina Release Tail Fix, Extreme REAL ENV Input, Musical RND 2.0, Circuit Artifacts (4 Synths), Render 3D Test Theme & 4-Slot Sequencer Presets (468 Total)",
         "Poprawka Wybrzmienia Strina, Ręczne TEMP w REAL ENV, Muzyczne RND 2.0, Zakłócenia Układu (4 Synthy), Motyw Render 3D Test i Presety 4-Slotowe (468 Łącznie)",
         "• Fixed Strina paraphonic note-to-note 14ms cut-off so previous notes ring out naturally; added manual -50..150C text entry for REAL ENV; refined RND 2.0 category bounds across all synths.",
         "• Naprawiono 14ms ucinanie nut w Strina przy grze legato; dodano ręczny wpis temperatury -50..150C w REAL ENV; dostrojono kategorie RND 2.0 dla wszystkich syntezatorów.",
         "• Added modular Circuit Artifacts ON/OFF in MOD -> ANALOG for V-Xa, VU106, Strina & Prompt-5; added Render 3D Test theme pack; tamed MS-XX modulation; added 5 new presets incl. 4-slot A-D patterns (468 total).",
         "• Dodano modularne Zakłócenia Układu WŁ/WYŁ w MOD -> ANALOG dla V-Xa, VU106, Strina i Prompt-5; dodano motyw Render 3D Test; złagodzono modulację MS-XX; dodano 5 nowych presetów w tym 4-slotowe A-D (468 łącznie).",
         "• Total: 468 factory presets.",
         "• Łącznie: 468 presetów fabrycznych."},
        {"v43.8",
         "Drive Auto-Gain, XD7/Strina Polyphony DAC Headroom, Main Out Fix, Per-Instrument CHARACTER, Hover Preset Tags & Marquee, QoL Links (DAW) & Compact RND 2.0",
         "Auto-Gain Drive, Headroom DAC XD7/Strina, Naprawa Main Out, Per-Instrument CHARACTER, Tagi Hover & Przewijanie Nazw, Linki QoL (DAW) i Kompaktowy RND 2.0",
         "• Added Drive RMS auto-gain compensation, XD7 & Strina polyphony headroom before DAC/softLimit, XD7 fast-retrigger phase/env fix, VDSV stereo-center pan fix, and Main Out Master fader fix when FX are bypassed.",
         "• Dodano kompensację RMS w Drive, headroom polifonii XD7 i Strina przed DAC/softLimit, poprawkę retriggera XD7, centrowanie panowania VDSV oraz działanie suwaka Main Out Master przy wyłączonych efektach.",
         "• Separated CHARACTER macro per instrument; replaced 7 redundant presets with 7 curated ones + reworked Island Steelpan & Cyberpunk FM Arpeggio (463 total); inline hover tag picker on the right + marquee scrolling for long preset names.",
         "• Rozdzielono makro CHARACTER per-instrument; zastąpiono 7 redundantnych presetów 7 nowymi + przerobiono Island Steelpan i Cyberpunk FM Arpeggio (463 łącznie); paleta tagów przy hoverze po prawej + przewijanie długich nazw.",
         "• Added stateful QoL Links (DAW/MIDI encoder sync) and compact RND 2.0 default with musical safety bounds.",
         "• Dodano stanowe Linki QoL (synchronizacja enkodera MIDI/DAW) oraz kompaktowy RND 2.0 jako tryb domyślny z muzycznymi granicami."},
        {"v43.7",
         "Preset Browser Search & Tag Filters, Theme-Aligned MOD Controls, XD7 Smart Randomization & 13 New Punchy Presets (463 Total)",
         "Wyszukiwarka i Filtry Tagów, Kontrolki MOD zgodne z Motywem, Inteligentne RND XD7 i 13 Nowych Presetów (463 Łącznie)",
         "• Split preset browsing from saving; added live search, tag filters, long-name hover cards, and fixed right-click tag editing.",
         "• Rozdzielono wyszukiwanie presetów od zapisu; dodano filtry tagów, pełne nazwy po najechaniu i naprawiono edycję tagów PPM.",
         "• Added 13 fast-attack hits and leads across six instruments. No DSP or parameter-registry changes.",
         "• Dodano 13 hitów i leadów z szybkim atakiem do sześciu instrumentów. Bez zmian DSP i rejestru parametrów.",
         "• Total: 463 factory presets.",
         "• Łącznie: 463 presety fabryczne."},
        {"v43.6",
          "Fast Wins (Batch 1+2) + Batch 3: Mixer Solo Fix, Always-Compact MOD, Unified Velocity Dead-Zone Slider, Preset Color Tags, RND/RND 2.0, A-D Patterns, 450 Factory Presets & XD7 Patch Fixes",
          "Szybkie Wygrane (Partia 1+2) + Partia 3: Naprawa Solo w Mikserze, Zawsze Kompaktowy MOD, Suwak Dead-Zone Velocity, Tagi Presetów, RND/RND 2.0, Patterny A-D, 450 Presetów i Poprawki XD7",
         "• Mixer SOLO now also mutes the Multi-Out stems (OUT 1-32); MOD drawer is always compact; scope switch is a neutral unlabelled toggle with a MODE: text label; unified DEAD-ZONE LOW-HIGH slider replaces LO/HI CUT; first-pass XD7 fixes (E.Piano 2 buzz, Church Organ headroom, Solid FM Bass attack pulse, Crystal FM Lead level, Deep Space Glass Pad onset, Island Wood Marimba & Cyberpunk remakes) + X-Panda preset rename.",
         "• Solo w Mikserze wycisza teraz także ścieżki Multi-Out (OUT 1-32); panel MOD zawsze kompaktowy; przełącznik zakresu to neutralny bezopisowy toggle z etykietą TRYB:; jeden suwak DEAD-ZONE LOW-HIGH zastępuje LO/HI CUT; pierwsza porcja poprawek XD7 (buczenie E-Piano 2, headroom Church Organ, puls ataku Solid FM Bass, poziom Crystal FM Lead, start Deep Space Glass Pad, remake Island Wood Marimba i Cyberpunk) oraz zmiana nazwy presetu X-Panda.",
         "• Batch 3: colored preset color-tags (dots right after the name + an 8-color picker on RIGHT-CLICK), RND / RND 2.0 mode switch (full random vs musical ranges), multi-slot A-D patterns with Pattern Chain, musically coherent A-B-C-D chains, new aggressive leads (XD7 x4, X-Panda x2), a reworked Cyberpunk FM Arpeggio and 450 total factory presets.",
         "• Partia 3: kolorowe tagi presetów (kropki tuż po nazwie + paleta 8 kolorów na PRAWY przycisk), przełącznik RND / RND 2.0 (pełna losowość vs muzyczne zakresy), wieloslotowe patterny A-D z Pattern Chain, muzycznie spójne łańcuchy A-B-C-D, nowe agresywne leady (XD7 x4, X-Panda x2), przerobiony Cyberpunk FM Arpeggio oraz 450 presetów fabrycznych.",
         "• The QoL DAW-link parameters and the XD7 polyphony normalization were reverted (core-change caution / stateless-knob bug) and are queued for a later, modular one-step-revertable iteration.",
         "• Parametry QoL (link DAW) oraz normalizacja polifonii XD7 zostały wycofane (ostrożność wobec rdzenia / bug bezstanowego knoba) i są zakolejkowane na późniejszą, modularną iterację usuwalną jednym krokiem."},
        {"v43.5",
         "68 New Factory Presets (439 Total), XD7 Velocity/Slap Bass/Organ Fixes, Linear Velocity Default & Reverb Engine Upgrades",
         "68 Nowych Presetów (439 Łącznie), Poprawki XD7 (Velocity/Slap Bass/Organ), Domyślny Linear Velocity i Poprawki Reverbów",
         "• Added 68 curated factory presets across all 16 instruments (439 total, +12 on XD7), fixed XD7 constant-operator velSens, remade Slap FM Bass & boosted Church Organ volume.",
         "• Dodano 68 nowych presetów dla wszystkich 16 instrumentów (439 łącznie, +12 w XD7), poprawiono velSens w XD7, przerobiono Slap FM Bass i podbito głośność Church Organ.",
         "• All factory presets now default to Linear velocity curve (user-selectable in MOD drawer & applied to XD7 operators); renamed MOD scope button to CURRENT INSTRUMENT | GLOBAL.",
         "• Wszystkie presety startują z liniową krzywą Velocity (wybór krzywej przez użytkownika w MOD działa także na XD7); przycisk zakresu MOD zmieniony na AKTYWNY INSTRUMENT | GLOBAL.",
         "• Registered Ambient Space, Gated 80s & Clean Neutral EQ in param registry, added real 80s gated reverb envelope, boosted Shimmer +12/+24st presence & true 100% wet crossfade.",
         "• Zarejestrowano Ambient Space, Gated 80s i Clean Neutral EQ w rejestrze parametrów, dodano prawdziwą bramkę Gated 80s, wzmocniono Shimmer +12/+24st i prawdziwe 100% wet."},
        {"v43.4",
         "MOD Velocity Curves & Dead-Zones, FX Rack Upgrades (Clean EQ, Ambient/Gated Reverb, Comp ON/OFF), MOD Scope & Theme Polish",
         "Krzywe i Dead-Zony Velocity w MOD, Nowości FX Rack (Czysty EQ, Ambient/Gated Reverb, Comp ON/OFF), Zakres MOD i Motywy",
         "• Graphical MOD Velocity Curves (LIN/SOFT/HARD/S-CRV/DEEP) + LO/HI Dead-Zones wired via MOD voiceAmp on expressive presets, stuck MIDI fix, FX Rack sidebar fix & Booklet West 259 2x4 grid.",
         "• Graficzne krzywe Velocity w MOD (LIN/SOFT/HARD/S-CRV/DEEP) + Dead-Zony LO/HI podpięte przez MOD voiceAmp w presetach, naprawa nut MIDI, FX sidebar oraz siatka 2x4 w West 259.",
         "• Added Clean Neutral EQ (4th console EQ model), Compressor & Limiter Top Bar ON/OFF, 2 new Reverbs (Ambient Space & Gated 80s) & pinned THIS SYNTH | GLOBAL toggle in MOD drawer.",
         "• Dodano Clean Neutral EQ (4. model EQ), przełącznik ON/OFF na Compressor & Limiter, 2 nowe Reverby (Ambient Space i Gated 80s) oraz przypięty przełącznik TEN SYNTH | GLOBAL w panelu MOD.",
         "• Shortened theme names (Titanium, Matrix LED, Pixel Term...), Titanium optical drum triggers, thicker Pixel Term font + keybed/mod range, minimalist Matrix LED & 6 new presets (371).",
         "• Skrócone nazwy motywów (Titanium, Matrix LED, Pixel Term...), optyczne triggery perkusyjne Titanium, grubszy font + równa klawiatura Pixel Term, minimalistyczny Matrix LED i 6 presetów (371)."},
        {"v43.3",
         "Searchable MOD DEST Picker, FX Rack Prev/Next & True BYPASS, TopBar Hover Vol, Cyber Matrix Keybed, Strina Glide & 12 New Leads",
         "Wyszukiwarka DEST w MOD, FX Rack < > i Prawdziwy BYPASS, Suwak Głośności na Głośniczku, Klawiatura Matrix LED, Strina Glide i 12 Leadów",
         "• Searchable categorized MOD DEST picker (live keyboard filter + SYNTH/FX/MOD/MIX/OTHER/ALL tabs), FX Rack < > model prev/next arrows & true non-destructive A/B BYPASS toggle with LED.",
         "• Kategoryzowana wyszukiwarka DEST w MOD (wpisywanie z klawiatury + zakładki SYNTH/FX/MOD/MIX/OTHER/ALL), strzałki < > na modułach FX Rack i prawdziwy przełącznik A/B BYPASS z diodą LED.",
         "• TopBar active-instrument speaker icon now opens a hover channel-volume fader (linked to Mixer 16) while click toggles mute; redesigned Cyber Matrix LED keybed adopts active instrument colors.",
         "• Głośniczek na górnym pasku wysuwa po najechaniu suwak głośności kanału (spięty z Mikserem 16), kliknięcie mutuje; klawiatura Cyber Matrix LED dopasowana do drabinek LED i colorscheme instrumentu.",
         "• Added GLIDE fader to Strina (0% = bit-exact 1974 TOG bypass), accent-tinted Cryo Glass Lab fader caps & 12 new aggressive fast-attack Leads for XD7 and X-Panda (365 factory presets).",
         "• Dodano suwak GLIDE w Strina (0% = czysty układ 1974), główki suwaków Cryo Glass dopasowane do koloru światła oraz 12 nowych agresywnych Leadów do XD7 i X-Panda (365 presetów fabrycznych)."},
        {"v43.2",
         "Pixel Terminal Redesign, Bespoke Theme Keybeds & HEX-V Pads, Smooth 60 FPS MOD & Prompt-5 -5 OCT",
         "Redesign Pixel Terminal, Dedykowane Klawiatury i Pady HEX-V, Płynny MOD 60 FPS i Prompt-5 -5 OCT",
         "• Redesigned Pixel Terminal (formerly BIOS) with dark-slate palette, per-instrument colorschemes, spaced 13-dot 2x2 px knob rings, stepped pixel-art HEX-V hex pads, pixel drum sequencer & strict 2px font grid.",
         "• Redesign Pixel Terminal (dawniej BIOS): stonowana ciemna paleta, zachowane colorschemes każdego instrumentu, 13-punktowy pierścień gałek 2x2 px, schodkowe pikselowe pady HEX-V, pikselowy sekwencer i siatka fontu.",
         "• Added 3 distinct bespoke keybeds (Pixel Terminal 2x2 px grid, Cryo Glass Lab frosted arctic glass, Cyber Matrix LED obsidian neon), frosted sapphire HEX-V hex pads & Cryo drum sequencer styling.",
         "• Dodano 3 unikalne klawiatury (Pixel Terminal 2x2 px, Cryo Glass Lab mrożone szkło, Cyber Matrix LED neonowy obsydian), szronione szafirowe pady HEX-V i sekwencer Cryo Glass.",
         "• Fixed MOD drawer LFO/ENV indicator stutter (smooth 60 FPS repaint), removed manual Typography switch (theme-driven typography) & renamed Prompt-5 LO FRQ switch to -5 OCT.",
         "• Naprawiono zacinanie wskaźnika LFO/ENV w szufladzie MOD (płynne 60 FPS), usunięto przełącznik Typografii (typografia narzucana przez motyw) i zmieniono etykietę LO FRQ w Prompt-5 na -5 OCT."},
        {"v43.1",
         "Cryo Glass Lab 3D, BIOS / Pixel-Grid, Embedded Dosis & 3270 Fonts & FX Rack Top Bar ON/OFF",
         "Cryo Glass Lab 3D, BIOS / Pixel-Grid, Wbudowane Czcionki Dosis & 3270 i Przełącznik ON/OFF w Top Bar FX Rack",
         "• New Cryo Glass Lab 3D PBR theme (frosted sapphire dials, arctic faders, Dosis SIL OFL typography) & pure retro BIOS / Pixel-Grid theme (strict 2x2 pixel grid, Bresenham dials, zero glow/glass, 3270 terminal font).",
         "• Nowy motyw Cryo Glass Lab 3D PBR (szronione szafirowe gałki, arktyczne suwaki, czcionka Dosis SIL OFL) oraz retro BIOS / Pixel-Grid (ścisła siatka 2x2 px, pokrętła Bresenhama, zero blasku/szkła, czcionka 3270).",
         "• Added 3rd & 4th embedded open-source font families (Dosis SIL OFL + 3270 Terminal) with a 4-way Typography selector in Settings (STUDIO | DOSIS | 3270 | SYSTEM).",
         "• Dodano 3. i 4. wbudowaną otwartą rodzinę czcionek (Dosis SIL OFL + 3270 Terminal) wraz z 4-pozycyjnym selektorem Typografii w Ustawieniach (STUDIO | DOSIS | 3270 | SYSTEM).",
         "• FX Rack Top Bar ON/OFF toggle: click any effect card header (Drive, Modulation, Stereo Delay, Reverb) to toggle ON/OFF across all themes, freeing extra width for model dropdowns.",
         "• Przełącznik ON/OFF w górnym pasku kart FX Rack: kliknięcie w nagłówek Drive, Modulation, Stereo Delay lub Reverb natychmiast przełącza efekt we wszystkich motywach, poszerzając listy modeli."},
        {"v43.0",
         "Chroma Studio 3D, Selectable Mod Styles, Wide Pitch Bend, Immediate STOP, Acoustic B20 Cymbals & Flat Presets",
         "Chroma Studio 3D, Wybór Stylu Modulacji, Szeroki Pitch Bend, Natychmiastowy STOP, Talerze B20 i Płaski Folder Presetów",
         "• Fixed Strina release jump, West 259 loudness/click, unmapped ModWheel drift, wide Pitch Bend (±2..±48 st / RPN / NoteExpr) & instant hard-kill STOP (voices + FX).",
         "• Naprawiono puls release Strina, głośność/crackling West 259, dryf ModWheel, szeroki Pitch Bend (±2..±48 st) i natychmiastowy STOP (głosy + pogłosy/delaye).",
         "• New Chroma Studio 3D theme (12-facet dials, prism faders, glass-matte pads), selectable Mod Indicators (A: Slot / B: Ticks / C: Dual-Edge), TopBar < > arrows, live MS-XX cable & fixed X-Panda/HS8000/FX spacing.",
         "• Nowy motyw Chroma Studio 3D (12-fasetowe gałki, pryzmatyczne suwaki), wybór wskaźników MOD (A/B/C), strzałki < > w TopBar, żywy kabel MS-XX i poprawiony układ X-Panda/HS8000/FX.",
         "• Flat single-folder presets/, INIT for all 16 instruments, upgraded HEX-V B20 cymbals (5x16 realistic auditions), clean deep-tom Metal kit & 353 presets (complex pads + non-piano XD7).",
         "• Płaski folder presets/, preset INIT na 16 instrumentach, ulepszone talerze B20 w HEX-V (5x16 realistycznych), czysty zestaw Metal bez saturacji i 353 presety (pady + nowe XD7)."},
        {"v42.0",
         "MOD Engine (LFO 1-16, ENV 1-16, Audio-Rate AM), Titanium OLED 3D, VU106 EXTENDED & Perceptual dB Faders",
         "Silnik MOD (LFO 1-16, ENV 1-16, Audio-Rate AM), Titanium OLED 3D, VU106 EXTENDED i Logarytmiczna Skala dB",
         "• New MOD panel with subsections (ALL | CTRL & MACROS | LFO | ENV | ANALOG), multi-row grid, drag-reorder & modulator-to-modulator routing.",
         "• Nowy panel MOD z podsekcjami (ALL | CTRL & MACROS | LFO | ENV | ANALOG), widokiem siatki, przestawianiem kart i modulacją modulatorów.",
         "• Dead-Front Optical Fiber modulation ranges, Glossy OLED windows, Titanium OLED 3D theme & per-control graphics engine.",
         "• Światłowodowe zakresy modulacji (Dead-Front), połyskliwe okna OLED, motyw Titanium OLED 3D i wsparcie grafik na każdą kontrolkę.",
         "• VU106 EXTENDED (Filter ADSR, Sub Shape, Drive, Spread, Glide, Chorus), perceptual log dB volume faders (-9.0 dB default) & 4-slot Metal drum presets.",
         "• VU106 EXTENDED (Filter ADSR, Sub Shape, Drive, Spread, Glide, Chorus), logarytmiczne suwaki głośności (domyślnie -9.0 dB) i 4-slotowe presety Metal."},
        {"v41.6",
         "Pitch Bend ±2 st, Calibrated dB Gain Staging, MS-XX Patchbay & Theme Polish",
         "Pitch Bend ±2 półtony, Skalibrowana skala dB, Patchbay MS-XX i Motywy",
         "• Unified ±2 semitone (200 ct) Pitch Bend with deadzone & isolation; fixed stuck notes on synth switch.",
         "• Jednolity Pitch Bend ±2 półtony (200 ct) z deadzone i izolacją; naprawa zawieszonych nut przy zmianie synthu.",
         "• Moved -9.0 dB headroom trim into internal bus (0.0 dB nominal master); all volume controls read in dB.",
         "• Przeniesienie tłumienia -9.0 dB na szynę wewnętrzną (0.0 dB nominalnie na masterze); wszystkie suwaki głośności w dB.",
         "• MS-XX click-pair patchbay, West-259 Sun/Moon + theme override, Matrix LED polish & recursive theme packs.",
         "• Patchbay MS-XX kliknięciem pary IN+OUT, West-259 Słońce/Księżyc, dopracowany Matrix LED i rekurencyjne paczki motywów."},
        {"v41.5",
         "DSP Pattern Chain Fix, Per-Voice Velocity Amp & Unified External Preset Packs",
         "Naprawa Pattern Chain w DSP, Per-Voice Velocity Amp i Zewnętrzne Paczki Presetów",
         "• Sample-accurate Pattern Chain slot switching on DSP thread (zero step-0 bleed on A->B wrap).",
         "• Przełączanie slotów Pattern Chain w DSP co do próbki (zero przenikania kroku 0 na granicy A->B).",
         "• Dedicated Per-Voice Voice Amp target in VELOCITY card across all 12 melodic synths.",
         "• Dedykowany cel Per-Voice Voice Amp w karcie VELOCITY na wszystkich 12 syntezatorach.",
         "• Unified .vgpreset format, recursive external preset packs, Folder & Refresh icons in Preset Picker.",
         "• Jednolity format .vgpreset, rekurencyjne paczki zewnętrzne, ikony Folder i Odśwież w Preset Pickerze."},
        {"v41.4",
         "FX Signal Chain, Per-Preset Channel FX, TopBar Seq Pause & 19 Curated Presets",
         "Tor Sygnału FX, Channel FX w Presetach, Pauza w TopBar i 19 Nowych Presetów",
         "• Real-time reorderable 6-stage FX Signal Chain (drag & drop bar above fixed FX Rack panels).",
         "• Przestawialny 6-blokowy Tor Sygnału FX (pasek drag & drop nad stałymi panelami FX Rack).",
         "• Presets now save & restore per-instrument channelFx (including custom Signal Chain order).",
         "• Presety zapisują i przywracają efekty przypisanego kanału (w tym kolejność Signal Chain).",
         "• Added 19 deliberate bonus presets (4 new X-Panda Leads + curated patches) & TopBar Seq Pause.",
         "• Dodano 19 dopracowanych presetów bonusowych (4 nowe Leady X-Panda) i Pauzę sekwencera w TopBar."},
        {"v41.3",
         "Pitch Wheel Fix, Strina Split/Bass Fix, Dual-Track Knobs & Macro HSV Colors",
         "Naprawa Pitch Wheel, Strina Split/Bass, 2-torowe gałki i Kolory Makr HSV",
         "• Fixed VST3 IMidiMapping Pitch Wheel & Mod Wheel + unlocked Strina SPLIT & Contra/Cello stops.",
         "• Naprawiono VST3 Pitch Wheel (IMidiMapping) oraz przełącznik SPLIT i rejestry Contra/Cello w Strina.",
         "• Dual-concentric knob modulation track (zero overlap) + always-visible colored source dots.",
         "• 2 koncentryczne tory na gałkach (zero kolizji z wartością) + zawsze widoczne kropki źródeł.",
         "• Custom Macro HSV color picker + RND button & Appearance option: White LED vs 1/N Split Colors.",
         "• Próbnik kolorów HSV + RND dla każdego Makra oraz wybór w Wyglądzie: Biały LED vs Podział 1/N."},
        {"v41.2",
         "Translucent MIN–MAX Glow, Clean Knobs, MS-XX Spacing & Monolith Matte",
         "Przezroczysta poświata MIN–MAX, Czyste gałki, MS-XX i Monolith Matte",
         "• Soft translucent contrast-aware MIN–MAX LED under-glow on faders & knobs + removed knob tip dot.",
         "• Miękka przezroczysta poświata LED MIN–MAX pod suwakami i gałkami + usunięta kropka na wskazówce.",
         "• Fixed MS-XX knob/header spacing; added minimalist Monolith Matte theme; removed redundant CRT/Obsidian.",
         "• Naprawiono nachodzenie gałek MS-XX; dodano minimalistyczny Monolith Matte; usunięto zbędne CRT/Obsidian.",
         "• Renamed PBR hardware themes honestly (dropped misleading 3D badge -> PBR).",
         "• Uczciwe nazwy motywów sprzętowych (usunięto mylące 3D -> PBR)."},
        {"v41.1",
         "True Baked-In 3D PBR Sprite Engine (Obsidian 3D & Satin Gunmetal 3D)",
         "Prawdziwy silnik wypalanych grafik 3D PBR (Obsidian 3D & Satin Gunmetal 3D)",
         "• 2x2 SSAA ray-shaded 3D PBR sprites: anisotropic brushed knobs, concave fader caps & hex screws.",
         "• Wypalane sprite'y 3D PBR (2x2 SSAA): anizotropowe gałki CNC, wklęsłe suwaki i śruby imbusowe.",
         "• Bold anodized color-zone headers (Obsidian 3D) & bronze-beveled titanium bays (Satin Gunmetal 3D).",
         "• Wyraziste strefy kolorystyczne (Obsidian 3D) i tytanowe wnęki z brązowym frezem (Gunmetal 3D).",
         "• 4-layer soft radial LED bloom, wide carved fader troughs, 16-tick ladders & 3D recessed switches.",
         "• 4-warstwowy miękki bloom LED, szerokie koryta suwaków, skale 16-kreskowe i wpuszczane przełączniki."},
        {"v41",
         "3D PBR Themes, In-Track MIN–MAX, Settings & Strina 1:1",
         "Motywy 3D PBR, Wskaźniki MIN–MAX, Ustawienia i Strina 1:1",
         "• Opt-in 3D PBR themes (Obsidian 3D & Satin Gunmetal 3D) with LED zones & brushed metal.",
         "• Opcjonalne motywy 3D PBR (Obsidian 3D i Satin Gunmetal 3D) ze strefami LED i stalą.",
         "• Centered in-track MIN–MAX modulation bars + categorized Settings & Master Tuning (A4).",
         "• Osiowe wskaźniki MIN–MAX w suwakach/gałkach + kategorie Ustawień i Master Tuning (A4).",
         "• 1:1 1974 Strina: TOG wrap fix, 6 per-stop formants, Bass SPLIT/FULL & Triple-BBD.",
         "• Strina 1:1 (1974): faza TOG, 6 formantów, sekcja Bass SPLIT/FULL i 100% wet BBD."},
        {"v40.1",
         "DAW Reload Stability, West 259 200-Series Redesign, Auto-Saving Seq Slots & Per-Preset Macros",
         "Stabilność przeładowania w DAW, Rework West 259 (seria 200), Auto-zapis slotów i Makra per-preset",
         "• Fixed Win32 DLL HINSTANCE/UnregisterClassW & Blend2D static cleanup on DAW project reload/reinstall.",
         "• Naprawiono HINSTANCE/UnregisterClassW i statyczny Blend2D przy przeładowaniu projektów w DAW.",
         "• 3s DSP tail hysteresis (zero LPG/reverb chop & zero top-bar strobe) + clean voice reset on preset load.",
         "• Histereza 3s DSP (brak ucinania ogonów LPG/Reverb i brak stroboskopu) + czysty reset głosów presetu.",
         "• Auto-saving A–D seq slots (ON/OFF, Swap, Copy menu), per-preset Macros, ADSR in ms/s & authentic West 259 UI.",
         "• Auto-zapis slotów A–D (menu ON/OFF, Swap, Kopiuj), Makra per-preset, ADSR w ms/s i wierny panel West 259."},
        {"v40",
         "16 Instruments: Strina, West 259, X-Panda Deep Rework & -9 dB Headroom",
         "16 Instrumentów: Strina, West 259, Przebudowa X-Panda i Headroom -9 dB",
         "• 2 new synths: Amina Strina (TOG Strings/VP-33V Choir/BBD) & Booklet West 259 (Wavefolder/LPG).",
         "• 2 nowe synthy: Amina Strina (Smyczki TOG/Chór VP-33V/BBD) i West 259 (Wavefolder/LPG).",
         "• X-Panda deep rework: 10-slot Matrix, Tracking Gen, Ramp 2, Lag Src, OTA saturation + 18 presets.",
         "• Głęboka przebudowa X-Panda: Matryca 10-slot, Tracking Gen, Ramp 2, Lag Src, saturacja OTA.",
         "• -9.0 dB master volume headroom (-dB scale), larger UI typography & functional headers + IC tooltips.",
         "• Zapas głośności -9.0 dB (skala -dB na masterze), większe fonty UI i czyste nagłówki z dymkami IC."},
        {"v39",
         "DSP Stability Audit: Pure 0% LFO, Chorus I+II, Auto-Wake & UI Parity",
         "Audyt Stabilności DSP: Czyste LFO 0%, Chorus I+II, Auto-Wake i UI",
         "• Fixed LFO 0% vibrato/drift: REAL ENV OFF = 0 drift, true 0Hz LFO stop, Chorus I+II shimmer.",
         "• Naprawiono vibrato/dryf przy LFO 0%: REAL ENV OFF = 0 dryfu, stop 0Hz LFO, Chorus I+II.",
         "• Global Mod Wheel broadcast across all synths + live MIDI auto-wake sync & route restore.",
         "• Globalny broadcast Mod Wheel + synchronizacja auto-wake z MIDI i odtwarzanie tras makr.",
         "• 1:1 fader hitboxes, refreshed defaults, theme migration & scrollable changelog.",
         "• Geometria suwaków 1:1, odświeżone domyślne presety, migracja motywów i scroll zmian."},
        {"v38",
         "Pro-Plugin 2.5D UI Overhaul, 3D Keybed & Per-Macro Scroll",
         "Przebudowa UI 2.5D, Klawiatura 3D & Scroll Makr",
         "• 2.5D machined knobs, milled fader scales, micro-grain & collapsible Theme Settings.",
         "• Gałki 2.5D, skale suwaków, mikro-ziarno i zwijana sekcja Motywów w Ustawieniach.",
         "• Taller 3D beveled keybed (FULL/HIDE, removed MINI) with theme-aware Glow/Shadow keys.",
         "• Wyższa klawiatura 3D (FULL/HIDE, bez MINI) z podświetleniem lub cieniem wg motywu.",
         "• Independent per-macro scrollbar (>3 targets) + VU Macro Pad & Buzzing Saw Bass.",
         "• Niezależny scrollbar w makrach (>3 cele) + VU Macro Pad i buczący bas piłokształtny."},
        {"v37",
         "VU106 1:1 Signal Chain, Held-Key Fix & Punchy Synth Presets",
         "Tor VU106 1:1, Brak Retriggera & Charakterne Presety",
         "• Fixed held-key retrigger on slider release/OS key repeat + smooth DAW automation.",
         "• Naprawiono retrigger przytrzymanej nuty przy zmianie parametrów + płynna automatyzacja.",
         "• Aligned VU106 1:1 chain: post-VCA 4-pos HPF (+3.8dB), Tri LFO, 7.2-oct ENV, 9.5kHz BBD.",
         "• Zrównano tor VU106 1:1: post-VCA HPF (+3.8dB), Tri LFO, 7.2-okt ENV, BBD 9.5kHz.",
         "• Added 8 punchy bass/lead presets with CHARACTER macros (252 presets total).",
         "• Dodano 8 mocnych presetów bas/lead z makrami CHARACTER (łącznie 252 presety)."},
        {"v36",
         "Full Parameter Undo/Redo, Waveform Fidelity & Pure Velocity",
         "Pełne Cofanie Parametrów, Audyt Fal & Czyste Velocity",
         "• Fixed Undo/Redo across UI, DSP & DAW host with curved arrow buttons (Ctrl+Z/Y).",
         "• Naprawiono Undo/Redo dla parametrów UI, DSP i hosta DAW + przyciski strzałek.",
         "• Audited LFO/oscillator shapes, fixed S&H start, V-Xa PWM & added 6 V-Xa LFO waves.",
         "• Audyt fal LFO/oscylatorów, start S&H, PWM V-Xa oraz 6 kształtów LFO w V-Xa.",
         "• Removed manual Velocity knob (pure note-velocity driven) & updated copy.",
         "• Usunięto ręczne pokrętło Velocity (czyste velocity z nut) i uporządkowano opisy."},
        {"v35",
         "BPM Sync Fix, Mono Legato, Sequencer Workflow, Undo & Cymbals",
         "BPM Sync Fix, Legato Mono, Sekwencer, Undo/Redo i Talerze",
         "• Fixed BPM sync knob direction, mono/unison legato note-return & Host Stop = Panic.",
         "• Naprawiono kierunek BPM sync, powrót nut mono/unison i Host Stop = Panic.",
         "• PLAY ALL, momentary REPEAT, step drag-paint, A–D sequence slots, Pattern Chain.",
         "• PLAY ALL, chwilowy REPEAT, drag-paint kroków, sloty A–D i Pattern Chain.",
         "• UI Undo/Redo (Ctrl+Z/Y), Randomize (RND), MULTI marquee, Brand tooltips & C6 cymbals.",
         "• Undo/Redo (Ctrl+Z/Y), losowanie RND, zaznaczanie MULTI, dymki marek i talerze C6."},
        {"v34",
         "Drum Choke Groups, Cymbal Workshops, FX Toggle & Themes",
         "Grupy Choke, Warsztaty Talerzy, FX Toggle i Motywy",
         "• Click-free 4ms Choke Groups (G1–G4) on all 4 drum machines + HEX-V pad drag-reorder.",
         "• Grupy Choke 4ms (G1–G4) na wszystkich 4 perkusjach + przeciąganie padów HEX-V.",
         "• Rebuilt China, retuned Ride/Splash + 5x16 Cymbal Workshop kits (244 presets).",
         "• Nowa China, przestrojone Ride/Splash + 5x16 warsztatów talerzy (244 presety).",
         "• FX Rack INSTRUMENT|MASTER toggle, Delay L/R LINK, calibrated Mod Hz & 4 theme packs.",
         "• Przełącznik FX INSTRUMENT|MASTER, Delay LINK, skalibrowane Mod Hz i 4 motywy."},
        {"v33",
         "ENG/PL i18n, Persistent userconfig & Public Rebrand",
         "Język ENG/PL, userconfig & Publiczny Rebrand",
         "• Persistent userconfig.json + ENG/PL language switcher (defaults to ENG).",
         "• Plik userconfig.json + wybór języka ENG/PL (domyślny start: ENG).",
         "• Brand-free instrument, FX Rack & preset names + clean open-source codebase.",
         "• Własne nazwy 14 instrumentów, 32 FX Rack, presetów i czysty kod publiczny.",
         "• Bilingual EN/PL README & versioned GitHub build artifacts (v33).",
         "• Dwujęzyczne README (EN/PL) i wersjonowane artefakty GitHub (v33)."},
        {"v32",
         "Hex Drum EXTENDED: BASIC Column, [X] Close & B20 Cymbals",
         "Hex Drum EXTENDED: Sekcja BASIC, [X] Close & Talerze B20",
         "• EXTENDED view: full BASIC knob column + top-right [X] / Esc close.",
         "• Widok EXTENDED: pełna kolumna gałek BASIC + przycisk [X] / Esc.",
         "• 24-mode B20 Bronze / China / 6-Osc XOR cymbal engine (21 kHz range).",
         "• 24-modalny silnik talerzy B20 Bronze / China / 6-Osc XOR (pasmo 21 kHz).",
         "• Studio-tuned all 10 pad templates (Ride, Crash, China, Splash, OH, Clap).",
         "• Doszlifowano wszystkie 10 szablonów padów (Ride, Crash, China, Splash, OH, Clap)."},
        {"v31",
         "Hex Drum 16 Pads + EXTENDED, LM-V & MIDI 1:1",
         "Hex Drum 16 Padów + EXTENDED, LM-V & MIDI 1:1",
         "• Up to 16 dynamic pads (+ clone/templates), MIDI Learn & 6-block EXTENDED.",
         "• Do 16 dynamicznych padów (+ klon/szablony), MIDI Learn i 6-blokowy EXTENDED.",
         "• Acoustic EPROM drum models, AM6070 ZOH, CEM3320 & 1:1 MIDI on 4 drums.",
         "• Modele akustyczne EPROM, AM6070 ZOH, CEM3320 i MIDI 1:1 na 4 perkusjach.",
         nullptr, nullptr},
        {"v30",
         "Velocity/MW Bypass, All-Channel Bitcrusher & Clean Presets",
         "Bypass Velocity, Bitcrusher (All Ch.) & Czyste Presety",
         "• VELOCITY/MOD WHEEL OFF cleanly bypasses MIDI response; 14-ch Bitcrusher.",
         "• VELOCITY/MOD WHEEL OFF blokuje reakcję na MIDI; Bitcrusher na 14 kanałach.",
         "• Full parameter and patchbay cable reset on preset load (zero bleed).",
         "• Pełny reset parametrów i kabli patchbay przy zmianie presetu.",
         nullptr, nullptr},
        {"v29",
         "Zero-Cooldown, 2x OS Drive + Bitcrusher & Step TIE/REST",
         "Zero-Cooldown, Drive 2× OS + Bitcrusher & TIE/REST",
         "• Zero cooldown (DBLCLK + sample-accurate MIDI) & mono sequencer TIE/REST.",
         "• Brak cooldownu (DBLCLK + sample-accurate MIDI), sekwencer TIE/REST.",
         "• Drive circuits (1N914 hard clip, dual SVF), Boost +24dB & Bitcrusher.",
         "• Układy Drive (1N914, podwójny SVF), Boost +24dB i Bitcrusher.",
         nullptr, nullptr},
        {"v28",
         "UI Parity + Physical DSP Power-Off",
         "Parytetowość UI + Fizyczny DSP Power-Off",
         "• Physical DSP Power-Off (0% CPU), active instrument pills & 1:1 faders.",
         "• Fizyczny DSP Power-Off (0% CPU), pigułki aktywnych instrumentów, suwaki 1:1.",
         "• RND/±ST/±OCT/REC sequencer tools, preset scroll & .vgpreset Export/Import.",
         "• RND/±ST/±OCT/REC w sekwencerze, scroll presetów i Eksport/Import .vgpreset.",
         nullptr, nullptr},
    };

    const RectF listVp{lx, pop.y + 38.0, lw, pop.bottom() - 34.0 - (pop.y + 38.0)};
    double totalH = 0.0;
    for (const auto& rn : kReleases) totalH += (rn.l3En ? 60.0 : 48.0) + 5.0;
    const double maxScroll = std::max(0.0, totalH - listVp.h);
    changelogScrollY_ = std::clamp(changelogScrollY_, 0.0, maxScroll);
    const bool needSb = (maxScroll > 0.5);
    const double sbW = needSb ? 8.0 : 0.0;
    const double cardW = listVp.w - (needSb ? (sbW + 4.0) : 0.0);

    registerCustomHit(listVp, "set.chlog.vp", "", "",
                      [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                      [this, maxScroll](double, double dy) {
                        changelogScrollY_ = std::clamp(changelogScrollY_ - dy * 48.0, 0.0, maxScroll);
                      });

    ctx.save();
    ctx.clip_to_rect(BLRect(listVp.x, listVp.y, cardW + 2.0, listVp.h));
    cy = listVp.y - changelogScrollY_;
    for (const auto& rn : kReleases) {
      const double ch = rn.l3En ? 60.0 : 48.0;
      const RectF card{lx, cy, cardW, ch};
      cy += ch + 5.0;
      if (card.bottom() < listVp.y - 2.0 || card.y > listVp.bottom() + 2.0) continue;
      const bool isCur = (std::string(rn.ver) == "v2.45.0");
      ctx.set_fill_style(col(isCur ? 0xFF151B28u : 0xFF111520u));
      ctx.fill_round_rect(card.x, card.y, card.w, card.h, 4.0);
      ctx.set_stroke_style(col(isCur ? ThemeEngine::withAlpha(rt.colors.accent, 115)
                                     : ThemeEngine::withAlpha(rt.colors.border, 100)));
      ctx.stroke_round_rect(card.x + 0.5, card.y + 0.5, card.w - 1.0, card.h - 1.0, 4.0);

      drawText(ctx, themes_.makeMonoFont(8.8f, true), rn.ver, card.x + 10.0, card.y + 11.0, 32.0,
               isCur ? rt.colors.accent : rt.colors.dim, TextAlign::Left);
      drawText(ctx, themes_.makeSansFont(8.6f, true), tr(rn.titleEn, rn.titlePl), card.x + 42.0, card.y + 11.0, card.w - 52.0,
               isCur ? 0xFFE2E8F0u : rt.colors.text, TextAlign::Left);
      drawText(ctx, themes_.makeSansFont(7.6f, false), tr(rn.l1En, rn.l1Pl), card.x + 10.0, card.y + 25.0, card.w - 20.0,
               rt.colors.dim, TextAlign::Left);
      if (rn.l2En) {
        drawText(ctx, themes_.makeSansFont(7.6f, false), tr(rn.l2En, rn.l2Pl), card.x + 10.0, card.y + 38.0, card.w - 20.0,
                 rt.colors.dim, TextAlign::Left);
      }
      if (rn.l3En) {
        drawText(ctx, themes_.makeSansFont(7.6f, false), tr(rn.l3En, rn.l3Pl), card.x + 10.0, card.y + 51.0, card.w - 20.0,
                 rt.colors.dim, TextAlign::Left);
      }
    }
    ctx.restore();

    if (needSb) {
      const RectF sbTrack{listVp.right() - sbW, listVp.y, sbW, listVp.h};
      ctx.set_fill_style(col(0xFF0A0D14u));
      ctx.fill_round_rect(sbTrack.x + 1.0, sbTrack.y, sbTrack.w - 2.0, sbTrack.h, 3.5);
      const double visFrac = std::clamp(listVp.h / std::max(1.0, totalH), 0.14, 1.0);
      const double thumbH = std::max(24.0, sbTrack.h * visFrac);
      const double frac = changelogScrollY_ / maxScroll;
      const double thumbY = sbTrack.y + frac * (sbTrack.h - thumbH);
      ctx.set_fill_style(col(hoveredId_ == "set.chlog.sb" || activeDragId_ == "set.chlog.sb" ? rt.colors.accent : 0xFF475569u));
      ctx.fill_round_rect(sbTrack.x + 1.5, thumbY, sbTrack.w - 3.0, thumbH, 3.0);
      auto applySb = [this, sbTrack, thumbH, maxScroll](double ly) {
        const double f = std::clamp((ly - sbTrack.y - thumbH * 0.5) / std::max(1.0, sbTrack.h - thumbH), 0.0, 1.0);
        changelogScrollY_ = f * maxScroll;
      };
      registerCustomHit({sbTrack.x - 2.0, sbTrack.y, sbTrack.w + 4.0, sbTrack.h}, "set.chlog.sb",
                        tr("Scroll version history", "Przewiń historię zmian"),
                        tr("Drag or use mouse wheel", "Przeciągnij lub użyj kółka myszy"),
                        [applySb](double, double ly, int btn, Modifiers) { if (btn == 0) applySb(ly); },
                        [applySb](double, double ly) { applySb(ly); });
    }

    const double fy = pop.bottom() - 22.0;
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 85)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(lx, fy - 8.0, lx + lw, fy - 8.0);
    drawText(ctx, themes_.makeMonoFont(7.8f, false), "VibeVolt Studio v43.7 · VST3 64-bit · Zero WebView2 / QuickJS",
             pop.cx(), fy + 4.0, lw, ThemeEngine::withAlpha(rt.colors.dim, 165), TextAlign::Center);
    return;
  }

  // Helper to resolve active theme display metadata & swatches
  const auto& packs = themes_.userPacks();
  std::string activeThemeLabel = tr("Default (Per-Synth)", "Domyślny (Per-Synth)");
  uint32_t swBg = rt.colors.bg;
  uint32_t swPanel = rt.colors.panel;
  uint32_t swAcc = rt.colors.accent;
  for (const auto& pk : packs) {
    if (themes_.activePackId() == pk.id) {
      activeThemeLabel = pk.name;
      if (pk.bg) swBg = *pk.bg;
      if (pk.panel) swPanel = *pk.panel;
      if (pk.accent) swAcc = *pk.accent;
      break;
    }
  }

  // =========================================================================
  // SUB-VIEW 2: DEDICATED THEME GALLERY & APPEARANCE STUDIO
  // =========================================================================
  if (settingsAppearanceOpen_) {
    drawText(ctx, themes_.makeSansFont(11.5f, true),
             tr("THEMES & APPEARANCE", "MOTYWY I WYGLĄD"),
             lx, y + 6.0, lw - 114.0, 0xFFF8FAFCu, TextAlign::Left);
    drawAndRegisterActionButton(ctx, rt, {pop.right() - 114.0, pop.y + 8.5, 76.0, 19.0}, "set.themes.back",
                                tr("< BACK", "< POWRÓT"), false,
                                0xFF64748Bu, tr("Back to Settings", "Wróć do ustawień"), "",
                                [this]() { settingsAppearanceOpen_ = false; dirty_ = true; }, 8.0f, true);
    y = pop.y + 36.0;

    struct ThemeCardItem {
      std::string id;
      std::string name;
      std::string sub;
      uint32_t c1, c2, c3;

    };
    std::vector<ThemeCardItem> builtInCards;
    builtInCards.push_back({"", tr("Classic", "Klasyczny"), tr("Per-synth palette", "Paleta instrumentu"),
                            0xFF0E1015u, 0xFF1A202Cu, rt.colors.accent});
    std::vector<DropdownOption> customDiskOpts;
    for (const auto& pk : packs) {
      if (pk.id == "builtin-gunmetal-3d" || pk.id == ForgeNew::kPackId) continue;
      if (pk.id.rfind("builtin-", 0) == 0) {
        builtInCards.push_back({pk.id, pk.name, pk.id == "builtin-volt" ? std::string(tr("Default VibeVolt theme", "Domyślny motyw VibeVolt")) : pk.author,
                                pk.bg.value_or(0xFF0E1117u),
                                pk.panel.value_or(0xFF1B202Au),
                                pk.accent.value_or(rt.colors.accent)});
      } else {
        customDiskOpts.push_back({pk.id, pk.name, pk.author, false});
      }
    }

    // VOLT jest motywem domyślnym: stoi pierwszy, przed paletą klasyczną.
    const auto volt = std::find_if(builtInCards.begin(), builtInCards.end(), [](const ThemeCardItem& c) { return c.id == "builtin-volt"; });
    if (volt != builtInCards.end()) std::rotate(builtInCards.begin(), volt, volt + 1);

    drawText(ctx, themes_.makeMonoFont(8.4f, true),
             tr("BUILTIN THEMES", "WBUDOWANE MOTYWY"),
             lx, y + 5.0, lw, rt.colors.dim, TextAlign::Left);
    y += 15.0;

    const double colGap = 8.0;
    const double cardW = (lw - colGap) * 0.5;
    const double cardH = 31.0;
    const double rowGap = 4.0;
    for (size_t i = 0; i < builtInCards.size(); ++i) {
      ThemeCardItem tc = builtInCards[i];
      // Forgebit ma dwie wersje na jednej karcie; przycisk po prawej przełącza OLD / NEW.
      const bool forge = tc.id == ForgeNew::kOldPackId;
      if (forge && themes_.activePackId() == ForgeNew::kPackId) forgeNewPicked_ = true;
      if (forge && themes_.activePackId() == ForgeNew::kOldPackId) forgeNewPicked_ = false;
      if (forge && forgeNewPicked_) tc.id = ForgeNew::kPackId;
      const int colI = static_cast<int>(i % 2);
      const int rowI = static_cast<int>(i / 2);
      const RectF cr{lx + colI * (cardW + colGap), y + rowI * (cardH + rowGap), cardW, cardH};
      const bool active = (themes_.activePackId() == tc.id);
      const bool hov = (hoveredId_ == "set.thcard." + std::to_string(i));

      BLGradient cg(BLLinearGradientValues(cr.x, cr.y, cr.x, cr.bottom()));
      cg.add_stop(0.0, col(active ? ThemeEngine::blendColor(0xFF1A2232u, tc.c3, 0.20f) : (hov ? 0xFF1E2432u : 0xFF121620u)));
      cg.add_stop(1.0, col(active ? ThemeEngine::blendColor(0xFF111622u, tc.c3, 0.14f) : (hov ? 0xFF151A25u : 0xFF0C0F16u)));
      ctx.set_fill_style(cg);
      ctx.fill_round_rect(cr.x, cr.y, cr.w, cr.h, 4.0);
      ctx.set_stroke_style(col(active ? tc.c3 : (hov ? ThemeEngine::withAlpha(tc.c3, 150) : ThemeEngine::withAlpha(rt.colors.border, 140))));
      ctx.set_stroke_width(active ? 1.5 : 1.0);
      ctx.stroke_round_rect(cr.x + 0.5, cr.y + 0.5, cr.w - 1.0, cr.h - 1.0, 4.0);

      // 3-color live swatch strip on left
      const RectF swR{cr.x + 6.0, cr.y + 4.5, 10.0, cr.h - 9.0};
      ctx.set_fill_style(col(tc.c1));
      ctx.fill_round_rect(swR.x, swR.y, swR.w, swR.h * 0.36, 1.5);
      ctx.set_fill_style(col(tc.c2));
      ctx.fill_rect(swR.x, swR.y + swR.h * 0.34, swR.w, swR.h * 0.34);
      ctx.set_fill_style(col(tc.c3));
      ctx.fill_round_rect(swR.x, swR.y + swR.h * 0.66, swR.w, swR.h * 0.34, 1.5);
      ctx.set_stroke_style(col(0x44FFFFFFu));
      ctx.set_stroke_width(0.6);
      ctx.stroke_round_rect(swR.x, swR.y, swR.w, swR.h, 1.5);

      const double tx = cr.x + 21.0;
      const double nameMaxW = cr.w - 26.0;
      drawText(ctx, themes_.makeSansFont(9.1f, true), forge ? std::string(tc.name) + (forgeNewPicked_ ? " NEW" : " OLD") : std::string(tc.name), tx, cr.y + 10.5, nameMaxW,
               active ? 0xFFFFFFFFu : rt.colors.text, TextAlign::Left);
      drawText(ctx, themes_.makeMonoFont(6.8f, false), tc.sub, tx, cr.y + 22.5, cr.w - (forge || tc.id == Nova::kPackId ? 68.0 : 26.0),
               rt.colors.dim, TextAlign::Left);
      registerCustomHit(cr, "set.thcard." + std::to_string(i), tc.name, tc.sub,
                        [this, id = tc.id](double, double, int btn, Modifiers) {
                          if (btn == 0) {
                            themes_.setActivePack(id);
                            persistUserConfig();
                            dirty_ = true;
                          }
                        });
      if (tc.id == Nova::kPackId) {
        const bool on = userConfig_.data().novaMotion;
        drawAndRegisterActionButton(ctx, rt, {cr.right() - 46.0, cr.y + 6.5, 40.0, 18.0}, "set.nova.motion", "ANIM", on, rt.colors.accent,
                                    tr("Novabit animation", "Animacja Novabit"), on ? tr("Click to stop the moving light", "Kliknij, aby zatrzymać ruchome światło") : tr("Click to start the moving light", "Kliknij, aby włączyć ruchome światło"),
                                    [this]() {
                                      userConfig_.data().novaMotion = !userConfig_.data().novaMotion;
                                      persistUserConfig();
                                      dirty_ = true;
                                    }, 7.8f, true);
      }
      if (forge) {  // przycisk nazywa wersję, która nastanie po kliknięciu; bieżącą podaje nazwa karty
        drawAndRegisterActionButton(ctx, rt, {cr.right() - 42.0, cr.y + 6.5, 36.0, 18.0}, "set.forge.version", forgeNewPicked_ ? "OLD" : "NEW", false,
                                    rt.colors.accent, tr("Forgebit version", "Wersja Forgebita"), forgeNewPicked_ ? tr("Click to switch to OLD", "Kliknij, aby włączyć OLD") : tr("Click to switch to NEW", "Kliknij, aby włączyć NEW"),
                                    [this]() {
                                      forgeNewPicked_ = !forgeNewPicked_;
                                      themes_.setActivePack(forgeNewPicked_ ? ForgeNew::kPackId : ForgeNew::kOldPackId);
                                      persistUserConfig();
                                      dirty_ = true;
                                    }, 7.8f, true);
      }
    }
    const int nRows = static_cast<int>((builtInCards.size() + 1) / 2);
    y += nRows * (cardH + rowGap) + 5.0;

    // Custom disk packs row
    drawText(ctx, themes_.makeMonoFont(8.4f, true),
             std::string(tr("CUSTOM PACKS ON DISK (", "WŁASNE PACZKI NA DYSKU (")) + std::to_string(customDiskOpts.size()) + ")",
             lx, y + 5.0, lw - 86.0, rt.colors.dim, TextAlign::Left);
    drawAndRegisterActionButton(ctx, rt, {lx + lw - 78.0, y - 2.0, 78.0, 17.0}, "set.reloadpacks",
                                tr("REFRESH", "ODŚWIEŻ"), false,
                                rt.colors.accent, tr("Reload themes from disk", "Odśwież motywy z dysku"),
                                "Documents/VibeVolt/themes/packs/",
                                [this]() { themes_.reloadUserPacks(); dirty_ = true; }, 7.8f, true);
    y += 16.0;
    {
      const double halfW = (lw - 6.0) * 0.5;
      const RectF dropR{lx, y, halfW, 21.0};
      std::string customLbl = customDiskOpts.empty() ? tr("None installed", "Brak paczek") : tr("Pick custom pack...", "Wybierz paczkę...");
      for (const auto& opt : customDiskOpts) {
        if (opt.value == themes_.activePackId()) { customLbl = opt.label; break; }
      }
      drawDropdownTrigger(ctx, themes_, rt, dropR, customLbl, false, hoveredId_ == "set.pack.custom", rt.colors.accent, true);
      if (!customDiskOpts.empty()) {
        registerCustomHit(dropR, "set.pack.custom", tr("Custom Theme Packs", "Własne paczki motywów"), "",
                          [this, dropR, customDiskOpts](double, double, int btn, Modifiers) {
                            if (btn != 0) return;
                            openDropdown(dropR, customDiskOpts, themes_.activePackId(), [this](const std::string& picked) {
                              themes_.setActivePack(picked);
                              persistUserConfig();
                              dirty_ = true;
                            });
                          });
      }
      drawAndRegisterActionButton(ctx, rt, {lx + halfW + 6.0, y, halfW, 21.0}, "set.dir.themes",
                                  tr("OPEN THEMES FOLDER", "OTWÓRZ FOLDER MOTYWÓW"), false, rt.colors.accent,
                                  tr("User themes folder", "Folder motywów"), "Documents/VibeVolt/themes/packs/",
                                  [this]() { if (auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr) pm->openThemesFolder(); },
                                  7.8f, true);
    }
    y += 27.0;

    // Base Knob Layout switch removed — permanently default Layout A ("theme-a-hardware")
    const double halfW = (lw - 6.0) * 0.5;

    // Multi-Macro Range Color Mode (WHITE LED | SPLIT 1/N)
    drawText(ctx, themes_.makeMonoFont(8.4f, true), tr("MULTI-MACRO RANGE (2+ SOURCES)", "ZAKRES MULTI-MACRO (2+ ŹRÓDŁA)"),
             lx, y + 5.0, lw, rt.colors.dim, TextAlign::Left);
    y += 14.0;
    drawAndRegisterActionButton(ctx, rt, {lx, y, halfW, 22.0}, "set.mm.white",
                                tr("WHITE LED + DOTS", "BIAŁY LED + KROPKI"),
                                themes_.multiMacroMode() == MultiMacroColorMode::WhiteLed, rt.colors.accent,
                                tr("White LED with colored dots", "Biały LED + kolorowe kropki"),
                                tr("2+ macros turn the range bar clean white; colored micro-dots always show assigned macros", "Przy 2+ makrach zakres świeci na biało; kolorowe kropki pod etykietą zawsze pokazują źródła"),
                                [this]() { themes_.setMultiMacroMode(MultiMacroColorMode::WhiteLed); dirty_ = true; }, 7.9f);
    drawAndRegisterActionButton(ctx, rt, {lx + halfW + 6.0, y, halfW, 22.0}, "set.mm.split",
                                tr("SPLIT COLORS (1/N)", "PODZIAŁ KOLORÓW (1/N)"),
                                themes_.multiMacroMode() == MultiMacroColorMode::SplitColors, rt.colors.accent,
                                tr("Split range into 1/N macro colors", "Podział zakresu na 1/N kolorów makr"),
                                tr("Splits the modulation bar equally into 1/2, 1/3, 1/4... in each macro's custom color", "Dzieli zakres modulacji równo na 1/2, 1/3, 1/4... w kolorach przypisanych makr"),
                                [this]() { themes_.setMultiMacroMode(MultiMacroColorMode::SplitColors); dirty_ = true; }, 7.9f);
    y += 30.0;

    // Selectable Modulation Indicator Style (AUTO | A: OPTICAL SLOT | B: BACKLIT TICKS | C: DUAL-EDGE GLOW)
    drawText(ctx, themes_.makeMonoFont(8.4f, true), tr("MODULATION INDICATOR STYLE", "STYL WSKAŹNIKA MODULACJI"),
             lx, y + 5.0, lw, rt.colors.dim, TextAlign::Left);
    y += 14.0;
    {
      const double qGap = 4.0;
      const double qw = (lw - qGap * 3.0) / 4.0;
      const ModIndicatorStyle curMs = themes_.modIndicatorOverride();
      drawAndRegisterActionButton(ctx, rt, {lx, y, qw, 22.0}, "set.modst.auto", "AUTO",
                                  curMs == ModIndicatorStyle::Adaptive, rt.colors.accent,
                                  tr("Theme default indicator", "Domyślny styl motywu"),
                                  tr("Each theme uses its native modulation indicator style", "Każdy motyw używa swojego własnego stylu wskaźnika modulacji"),
                                  [this]() { themes_.setModIndicatorOverride(ModIndicatorStyle::Adaptive); dirty_ = true; }, 7.8f, true);
      drawAndRegisterActionButton(ctx, rt, {lx + (qw + qGap) * 1.0, y, qw, 22.0}, "set.modst.a", "A: SLOT",
                                  curMs == ModIndicatorStyle::DeadFrontOptical, rt.colors.accent,
                                  tr("Option A: Centered Optical Slot", "Opcja A: Centralny Światłowód"),
                                  tr("Clean centered optical filament inside fader slot & hairline outer knob arc", "Czysty centralny światłowód w szczelinie suwaka i cienki łuk na gałce"),
                                  [this]() { themes_.setModIndicatorOverride(ModIndicatorStyle::DeadFrontOptical); dirty_ = true; }, 7.8f, true);
      drawAndRegisterActionButton(ctx, rt, {lx + (qw + qGap) * 2.0, y, qw, 22.0}, "set.modst.b", "B: TICKS",
                                  curMs == ModIndicatorStyle::MicroTicks, rt.colors.accent,
                                  tr("Option B: Backlit Scale Ticks", "Opcja B: Podświetlane Kreski Skali"),
                                  tr("Precision symmetric backlit calibration ticks along both sides of faders & radial knob dial", "Precyzyjne podświetlane kreski skali po obu stronach suwaków i wokół gałek"),
                                  [this]() { themes_.setModIndicatorOverride(ModIndicatorStyle::MicroTicks); dirty_ = true; }, 7.8f, true);
      drawAndRegisterActionButton(ctx, rt, {lx + (qw + qGap) * 3.0, y, qw, 22.0}, "set.modst.c", "C: DUAL-EDGE",
                                  curMs == ModIndicatorStyle::DualEdgeGlow, rt.colors.accent,
                                  tr("Option C: Dual-Edge CNC Slot Glow", "Opcja C: Podwójna Poświata Krawędzi"),
                                  tr("Twin symmetrical luminous optical rails along both walls of fader slots & twin knob arcs", "Podwójne symetryczne szyny świetlne wzdłuż obu krawędzi szczeliny i podwójny łuk gałki"),
                                  [this]() { themes_.setModIndicatorOverride(ModIndicatorStyle::DualEdgeGlow); dirty_ = true; }, 7.6f, true);
    }

    const double fy = pop.bottom() - 18.0;
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 85)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(lx, fy - 7.0, lx + lw, fy - 7.0);
    drawText(ctx, themes_.makeMonoFont(7.6f, false),
             tr("Tip: Try Vector, Forgebit, Cryo Glass, Rawbit or Orbit", "Wskazówka: Wypróbuj Vector, Forgebit, Cryo Glass, Rawbit lub Orbit"),
             pop.cx(), fy + 3.0, lw, ThemeEngine::withAlpha(rt.colors.dim, 185), TextAlign::Center);
    return;
  }

  // =========================================================================
  // MAIN CATEGORIZED SETTINGS VIEW (4 CLEAN CATEGORIES)
  // =========================================================================
  drawText(ctx, themes_.makeSansFont(11.8f, true), tr("SETTINGS", "USTAWIENIA"),
           lx, y + 6.0, lw - 40.0, 0xFFF8FAFCu, TextAlign::Left);
  y += 28.0;

  auto drawCategoryBox = [&](const RectF& cr, const char* catTitle, uint32_t catAcc) {
    ctx.set_fill_style(col(0xCC0B0E14u));
    ctx.fill_round_rect(cr.x, cr.y, cr.w, cr.h, 5.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 130)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(cr.x + 0.5, cr.y + 0.5, cr.w - 1.0, cr.h - 1.0, 5.0);
    ctx.set_fill_style(col(catAcc));
    ctx.fill_round_rect(cr.x + 8.0, cr.y + 7.5, 2.8, 9.0, 1.0);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), catTitle, cr.x + 15.0, cr.y + 12.0, cr.w - 24.0,
             ThemeEngine::blendColor(catAcc, 0xFFE2E8F0u, 0.55f), TextAlign::Left);
  };

  // --- HERO CARD: HIGH-IMPACT THEMES BUTTON (Minimal text, high visual gravity!) ---
  {
    const RectF hero{lx, y, lw, 46.0};
    const bool hov = (hoveredId_ == "set.appearance.toggle");
    BLGradient hg(BLLinearGradientValues(hero.x, hero.y, hero.right(), hero.bottom()));
    hg.add_stop(0.0, col(ThemeEngine::blendColor(0xFF1A2233u, rt.colors.accent, hov ? 0.30f : 0.22f)));
    hg.add_stop(0.6, col(hov ? 0xFF1C2436u : 0xFF131824u));
    hg.add_stop(1.0, col(ThemeEngine::blendColor(0xFF101520u, rt.colors.accent2, 0.16f)));
    ctx.set_fill_style(hg);
    ctx.fill_round_rect(hero.x, hero.y, hero.w, hero.h, 5.5);
    ctx.save();
    ctx.set_comp_op(BL_COMP_OP_PLUS);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, hov ? 160 : 95)));
    ctx.set_stroke_width(2.0);
    ctx.stroke_round_rect(hero.x + 0.8, hero.y + 0.8, hero.w - 1.6, hero.h - 1.6, 5.5);
    ctx.restore();
    ctx.set_stroke_style(col(hov ? 0xFFFFFFFFu : rt.colors.accent));
    ctx.set_stroke_width(1.2);
    ctx.stroke_round_rect(hero.x + 0.5, hero.y + 0.5, hero.w - 1.0, hero.h - 1.0, 5.5);

    const double sx = hero.x + 11.0;
    const double sy0 = hero.y + 9.0;
    ctx.set_fill_style(col(swBg));
    ctx.fill_round_rect(sx, sy0, 9.0, 28.0, 2.5);
    ctx.set_fill_style(col(swPanel));
    ctx.fill_round_rect(sx + 11.0, sy0, 9.0, 28.0, 2.5);
    ctx.set_fill_style(col(swAcc));
    ctx.fill_round_rect(sx + 22.0, sy0, 9.0, 28.0, 2.5);
    ctx.set_stroke_style(col(0x44FFFFFFu));
    ctx.set_stroke_width(0.7);
    ctx.stroke_round_rect(sx, sy0, 31.0, 28.0, 2.5);

    drawText(ctx, themes_.makeSansFont(11.6f, true), tr("THEMES LIBRARY", "BIBLIOTEKA MOTYWÓW"),
             hero.x + 52.0, hero.y + 16.0, 175.0, 0xFFFFFFFFu, TextAlign::Left);
    const std::string curThemeSub = std::string(tr("ACTIVE: ", "AKTYWNY: ")) + activeThemeLabel;
    drawText(ctx, themes_.makeMonoFont(8.0f, true), curThemeSub,
             hero.x + 52.0, hero.y + 32.5, hero.w - 178.0, rt.colors.accent, TextAlign::Left);

    const RectF openBtn{hero.right() - 108.0, hero.cy() - 12.0, 98.0, 24.0};
    ctx.set_fill_style(col(hov ? ThemeEngine::blendColor(0xFF162032u, rt.colors.accent, 0.35f)
                               : ThemeEngine::blendColor(0xFF0E1420u, rt.colors.accent, 0.16f)));
    ctx.fill_round_rect(openBtn.x, openBtn.y, openBtn.w, openBtn.h, 4.5);
    ctx.set_stroke_style(col(hov ? 0xFFFFFFFFu : rt.colors.accent));
    ctx.set_stroke_width(1.1);
    ctx.stroke_round_rect(openBtn.x + 0.5, openBtn.y + 0.5, openBtn.w - 1.0, openBtn.h - 1.0, 4.5);
    drawText(ctx, themes_.makeMonoFont(8.2f, true), tr("BROWSE", "OTWÓRZ"),
             openBtn.x + 12.0, openBtn.cy(), openBtn.w - 28.0, 0xFFFFFFFFu, TextAlign::Left);
    drawIcon(ctx, IconKind::ChevRight, openBtn.right() - 11.0, openBtn.cy(), 10.0, hov ? 0xFFFFFFFFu : rt.colors.accent);

    registerCustomHit(hero, "set.appearance.toggle", tr("Open Themes Library", "Otwórz Bibliotekę Motywów"),
                      tr("Browse and switch built-in & custom visual themes", "Przeglądaj i przełączaj wbudowane oraz własne motywy"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) { settingsAppearanceOpen_ = true; dirty_ = true; }
                      });
    y += 56.0;
  }

  // --- CATEGORY 1: INTERFACE (Language · Scale 1:1 · Instrument Selector) ---
  {
    const RectF cat{lx, y, lw, 138.0};
    drawCategoryBox(cat, tr("INTERFACE", "INTERFEJS"), rt.colors.accent2);
    const double ix = cat.x + 10.0;
    const double iw = cat.w - 20.0;
    const double halfW = (iw - 6.0) * 0.5;
    double cy = cat.y + 24.0;

    drawAndRegisterActionButton(ctx, rt, {ix, cy, halfW, 24.0}, "set.lang.en", "ENGLISH (DEFAULT)",
                                language() == Language::En, rt.colors.accent,
                                tr("English interface", "Interfejs angielski"), "userconfig.json",
                                [this]() { setLanguage(Language::En, true); }, 8.8f, true);
    drawAndRegisterActionButton(ctx, rt, {ix + halfW + 6.0, cy, halfW, 24.0}, "set.lang.pl", "POLSKI (PL)",
                                language() == Language::Pl, rt.colors.accent,
                                tr("Polish interface", "Interfejs polski"), "userconfig.json",
                                [this]() { setLanguage(Language::Pl, true); }, 8.8f, true);
    cy += 32.0;

    drawText(ctx, themes_.makeMonoFont(7.8f, true), tr("SCALE 1:1", "SKALA 1:1"),
             ix, cy + 11.0, 62.0, rt.colors.dim, TextAlign::Left);
    const float scales[5] = {0.75f, 0.85f, 1.0f, 1.25f, 1.50f};
    const char* sLabels[5] = {"75%", "85%", "100%", "125%", "150%"};
    const double scX0 = ix + 66.0;
    const double sw = (iw - 66.0 - 16.0) / 5.0;
    for (int i = 0; i < 5; ++i) {
      const bool act = std::abs(themes_.uiScale() - scales[i]) < 0.03f;
      drawAndRegisterActionButton(ctx, rt, {scX0 + i * (sw + 4.0), cy, sw, 23.0}, std::string("set.sc.") + sLabels[i],
                                  sLabels[i], act, rt.colors.accent, std::string(tr("Scale ", "Skala ")) + sLabels[i],
                                  std::to_string(static_cast<int>(kDesignW * scales[i])) + "×" + std::to_string(static_cast<int>(kDesignH * scales[i])),
                                  [this, sc = scales[i]]() { applyScalePreset(sc); }, 8.8f, true);
    }
    cy += 31.0;

    drawText(ctx, themes_.makeMonoFont(7.8f, true), tr("SELECTOR", "SELEKTOR"),
             ix, cy + 12.0, 62.0, rt.colors.dim, TextAlign::Left);
    const double selW = (iw - 66.0 - 6.0) * 0.5;
    drawAndRegisterActionButton(ctx, rt, {scX0, cy, selW, 24.0}, "set.sel.top", tr("TOP BAR", "GÓRNY PASEK"),
                                themes_.sidebarMode() == SidebarMode::TopRetractable, rt.colors.accent,
                                tr("Retractable selector in the top bar", "Rozwijany wybierak w górnym pasku"), "",
                                [this]() { themes_.setSidebarMode(SidebarMode::TopRetractable); persistUserConfig(); dirty_ = true; }, 8.6f);
    drawAndRegisterActionButton(ctx, rt, {scX0 + selW + 6.0, cy, selW, 24.0}, "set.sel.side", tr("SIDE PANEL", "PANEL BOCZNY"),
                                themes_.sidebarMode() == SidebarMode::SidePanel, rt.colors.accent,
                                tr("Pinned left bar with all instruments", "Stały lewy pasek instrumentów"), "",
                                [this]() { themes_.setSidebarMode(SidebarMode::SidePanel); persistUserConfig(); dirty_ = true; }, 8.6f);

    y += cat.h + 10.0;
  }

  // --- CATEGORY 2: AUDIO & TUNING (Master Tuning A4 · Pitch Bend Range · Host Stop = Panic · REAL ENV) ---
  {
    const RectF cat{lx, y, lw, 162.0};
    drawCategoryBox(cat, tr("AUDIO & TUNING", "AUDIO I STROJENIE"), rt.colors.accent);
    const double ix = cat.x + 10.0;
    const double iw = cat.w - 20.0;
    double cy = cat.y + 24.0;

    const double curHz = std::clamp(userConfig_.data().masterTuningHz, 415.0, 465.0);
    char hzBuf[24]{};
    std::snprintf(hzBuf, sizeof(hzBuf), "A4 %.1fHz", curHz);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), hzBuf, ix, cy + 10.0, 74.0, 0xFFF8FAFCu, TextAlign::Left);

    const RectF tunSlider{ix + 76.0, cy, iw - 76.0 - 114.0, 20.0};
    FaderDrawSpec tSpec{tunSlider, (curHz - 415.0) / 50.0, false, "", "", rt.colors.accent,
                        hoveredId_ == "set.tuning.slider", false, false, false, false};
    drawFader(ctx, themes_, rt, tSpec);
    auto setTuning = [this](double hz) {
      const double cl = std::clamp(std::round(hz * 10.0) / 10.0, 415.0, 465.0);
      userConfig_.data().masterTuningHz = cl;
      model_.setMasterTuningHz(cl);
      persistUserConfig();
      dirty_ = true;
    };
    auto dragTuning = [setTuning, tunSlider](double mx) {
      const double x0 = tunSlider.x + 7.0;
      const double span = std::max(8.0, tunSlider.w - 14.0);
      const double n = std::clamp((mx - x0) / span, 0.0, 1.0);
      setTuning(415.0 + n * 50.0);
    };
    registerCustomHit(tunSlider, "set.tuning.slider", tr("Master Tuning (A4 Reference)", "Strojenie Główne (Referencja A4)"),
                      tr("415.0 – 465.0 Hz · Double-click = 440.0 Hz · Saved in userconfig.json", "415.0 – 465.0 Hz · Dwuklik = 440.0 Hz · Zapisywane w userconfig.json"),
                      [dragTuning](double mx, double, int b, Modifiers) { if (b == 0) dragTuning(mx); },
                      [dragTuning](double mx, double) { dragTuning(mx); },
                      nullptr,
                      [setTuning]() { setTuning(440.0); },
                      [setTuning, curHz](double, double dy) { setTuning(curHz + (dy > 0.0 ? 1.0 : -1.0)); });

    const double qx = tunSlider.right() + 6.0;
    const double qVals[3] = {432.0, 440.0, 442.0};
    const char* qLbls[3] = {"432", "440", "442"};
    for (int i = 0; i < 3; ++i) {
      const bool qAct = std::abs(curHz - qVals[i]) < 0.08;
      drawAndRegisterActionButton(ctx, rt, {qx + i * 36.0, cy, 34.0, 20.0}, std::string("set.tun.") + qLbls[i],
                                  qLbls[i], qAct, rt.colors.accent,
                                  std::string("A4 = ") + qLbls[i] + " Hz", "",
                                  [setTuning, v = qVals[i]]() { setTuning(v); }, 8.0f, true);
    }
    cy += 30.0;

    // Pitch Bend Range selector (±2 / ±7 / ±12 / ±24 / ±48 semitones) + MIDI RPN 00/00 auto-sync
    const double curPbr = std::clamp(std::round(userConfig_.data().pitchBendRange), 1.0, 48.0);
    drawText(ctx, themes_.makeMonoFont(8.1f, true), tr("PB RANGE", "ZAKRES PB"), ix, cy + 10.0, 74.0, 0xFFE2E8F0u, TextAlign::Left);
    const double pbVals[5] = {2.0, 7.0, 12.0, 24.0, 48.0};
    const char* pbLbls[5] = {"±2 ST", "±7 ST", "±12 ST", "±24 ST", "±48 ST"};
    const double pbStartX = ix + 76.0;
    const double pbBtnW = (iw - 76.0 - 16.0) / 5.0;
    for (int i = 0; i < 5; ++i) {
      const bool act = std::abs(curPbr - pbVals[i]) < 0.5;
      drawAndRegisterActionButton(
          ctx, rt, {pbStartX + i * (pbBtnW + 4.0), cy, pbBtnW, 20.0},
          std::string("set.pbr.") + std::to_string(static_cast<int>(pbVals[i])),
          pbLbls[i], act, rt.colors.accent,
          tr("Pitch bend range. A range sent by the DAW (RPN 0) takes priority",
             "Zakres Pitch Bend. Zakres przysłany przez DAW (RPN 0) ma pierwszeństwo"),
          tr("Saved in userconfig.json · Clicking overrides the DAW until it sends its range again",
             "Zapisywane w userconfig.json · Kliknięcie przebija DAW do czasu, aż znów przyśle zakres"),
          [this, v = pbVals[i]]() {
            userConfig_.data().pitchBendRange = v;
            model_.setPitchBendRange(v, true);
            persistUserConfig();
            dirty_ = true;
          }, 7.6f, true);
    }
    cy += 30.0;

    const bool hsp = userConfig_.data().hostStopPanic;
    drawAndRegisterActionButton(ctx, rt, {ix, cy, iw, 23.0}, "set.hoststop",
                                hsp ? tr("HOST STOP = PANIC: ON (SILENCE ON DAW STOP)", "HOST STOP = PANIC: WŁ (CISZA PO STOP W DAW)")
                                    : tr("HOST STOP = PANIC: OFF", "HOST STOP = PANIC: WYŁ"),
                                hsp, 0xFF38BDF8u,
                                tr("Host Stop = Panic (userconfig.json)", "Host Stop = Panic (userconfig.json)"),
                                tr("Silences synths & synced sequencers on DAW stop while FX tails decay naturally", "Wycisza syntezatory i sekwencery po STOP w DAW (ogony FX wybrzmiewają naturalnie)"),
                                [this, hsp]() {
                                  userConfig_.data().hostStopPanic = !hsp;
                                  model_.setHostStopPanic(!hsp);
                                  persistUserConfig();
                                  dirty_ = true;
                                }, 8.2f, true);
    cy += 30.0;

    drawAndRegisterActionButton(ctx, rt, {ix, cy, iw, 22.0}, "set.env.jump",
                                tr("REAL ENV (ANALOG DRIFT) -> MOVED TO MOD / ANALOG",
                                   "REAL ENV (DRYF ANALOGOWY) -> PRZENIESIONO DO MOD / ANALOG"),
                                false, 0xFF4ADE80u,
                                tr("Open per-synth REAL ENV in MOD -> ANALOG", "Otwórz per-synth REAL ENV w MOD -> ANALOG"),
                                tr("Analog thermal & humidity drift is now configured per-instrument inside MOD -> ANALOG (OFF by default)",
                                   "Dryf termiczny i wilgotnościowy jest teraz ustawiany osobno dla każdego instrumentu w MOD -> ANALOG (domyślnie WYŁ)"),
                                [this]() {
                                  overlay_ = OverlayKind::None;
                                  setMacroDrawerOpen(true);
                                  setModSectionTab(ModSectionTab::Analog);
                                }, 7.8f, true);

    y += cat.h + 10.0;
  }

  // --- CATEGORY 3: RANDOMIZE MODE + QoL LINKS (DAW) (compact 2-column row) ---
  {
    const double halfCatW = (lw - 8.0) * 0.5;
    const RectF catL{lx, y, halfCatW, 44.0};
    drawCategoryBox(catL, tr("RANDOMIZE", "LOSOWANIE"), rt.colors.accent);
    const bool sm = model_.rndSmart();
    drawAndRegisterActionButton(ctx, rt, {catL.x + 10.0, catL.y + 19.0, catL.w - 20.0, 19.0}, "set.rnd.mode",
                                sm ? "RND 2.0" : "RND", sm, rt.colors.accent,
                                tr("Randomization mode", "Tryb losowania"),
                                sm ? tr("Smart musical parameter ranges (default)", "Muzyczne zakresy parametrów (domyślne)")
                                   : tr("Full parameter randomization", "Pełna losowość parametrów"),
                                [this, sm]() {
                                  model_.setRndSmart(!sm);
                                  userConfig_.data().rndSmart = !sm;
                                  persistUserConfig();
                                  dirty_ = true;
                                }, 8.0f, true);

    const RectF catR{lx + halfCatW + 8.0, y, halfCatW, 44.0};
    drawCategoryBox(catR, tr("QoL LINKS (DAW)", "LINKI QoL (DAW)"), rt.colors.accent2);
    drawAndRegisterActionButton(ctx, rt, {catR.x + 10.0, catR.y + 19.0, catR.w - 20.0, 19.0}, "set.qol.open",
                                tr("MIDI / DAW LINKS", "LINKI MIDI / DAW"), false, rt.colors.accent2,
                                tr("DAW QoL Links", "Linki QoL dla DAW"),
                                tr("Map Preset, Synth, Pattern A-D & Theme to MIDI controllers",
                                   "Przypisz wybór Presetu, Synthu, Patternu A-D i Motywu do kontrolera MIDI"),
                                [this]() {
                                  QolLinksView::setOpen(true);
                                  dirty_ = true;
                                }, 8.0f, true);
    y += catL.h + 10.0;
  }

  // --- CATEGORY 4: LIBRARY FOLDERS ---
  {
    const RectF cat{lx, y, lw, 56.0};
    drawCategoryBox(cat, tr("LIBRARY", "BIBLIOTEKA"), 0xFF94A3B8u);
    const double ix = cat.x + 10.0;
    const double iw = cat.w - 20.0;
    const double halfW = (iw - 6.0) * 0.5;
    drawAndRegisterActionButton(ctx, rt, {ix, cat.y + 24.0, halfW, 24.0}, "set.dir.presets",
                                tr("PRESETS FOLDER", "FOLDER PRESETÓW"), false,
                                rt.colors.accent, tr("External presets folder", "Folder zewnętrznych presetów"), "Documents/VibeVolt/presets/",
                                [this]() { if (auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr) pm->openPresetsFolder(""); }, 8.4f, true);
    drawAndRegisterActionButton(ctx, rt, {ix + halfW + 6.0, cat.y + 24.0, halfW, 24.0}, "set.dir.themes2",
                                tr("THEMES FOLDER", "FOLDER MOTYWÓW"), false,
                                rt.colors.accent2, tr("User themes folder", "Folder motywów użytkownika"), "Documents/VibeVolt/themes/packs/",
                                [this]() { if (auto* pm = bridge_ ? bridge_->getPresetManager() : nullptr) pm->openThemesFolder(); }, 8.4f, true);
  }

  // Quiet version footer at bottom of Settings card
  const double fy = pop.bottom() - 26.0;
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 95)));
  ctx.set_stroke_width(1.0);
  ctx.stroke_line(lx, fy - 4.0, lx + lw, fy - 4.0);
  drawText(ctx, themes_.makeMonoFont(8.0f, false), "VibeVolt v2.45.0 · C++20 DSP + Blend2D", lx, fy + 9.0, lw - 96.0,
           ThemeEngine::withAlpha(rt.colors.dim, 185), TextAlign::Left);
  const RectF verBtn{lx + lw - 94.0, fy, 94.0, 18.0};
  const bool verHov = (hoveredId_ == "set.ver.hist");
  ctx.set_fill_style(col(verHov ? 0xFF1A202Eu : 0x00000000u));
  ctx.fill_round_rect(verBtn.x, verBtn.y, verBtn.w, verBtn.h, 3.5);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, verHov ? 180 : 100)));
  ctx.stroke_round_rect(verBtn.x + 0.5, verBtn.y + 0.5, verBtn.w - 1.0, verBtn.h - 1.0, 3.5);
  drawText(ctx, themes_.makeMonoFont(7.8f, false), tr("v2.45.0 · CHANGES", "v2.45.0 · ZMIANY"), verBtn.cx(), verBtn.cy(), verBtn.w - 6.0,
           verHov ? rt.colors.text : ThemeEngine::withAlpha(rt.colors.dim, 200), TextAlign::Center);
  registerCustomHit(verBtn, "set.ver.hist", tr("VibeVolt v45", "Wersja VibeVolt v45"),
                    tr("Click to view version history (v28–v45)", "Kliknij aby zobaczyć skróconą historię zmian (v28–v45)"),
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) { settingsChangelogOpen_ = true; changelogScrollY_ = 0.0; dirty_ = true; }
                    });
}

void UiApp::renderDropdownOverlay(BLContext& ctx, const ResolvedTheme& rt) {
  if (dropdownOptions_.empty()) return;
  const bool searchable = dropdownSearchable_;
  const double rowH = 23.0;
  const double headerH = searchable ? 56.0 : 0.0;

  // Build filtered option list when searchable
  std::vector<const DropdownOption*> visibleOpts;
  visibleOpts.reserve(dropdownOptions_.size());
  bool fellBackToAll = false;
  if (!searchable) {
    for (const auto& o : dropdownOptions_) visibleOpts.push_back(&o);
  } else {
    auto toLowerStr = [](std::string s) {
      for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
      return s;
    };
    const std::string q = toLowerStr(dropdownSearchQuery_);
    auto buildFiltered = [&](bool ignoreCat) {
      visibleOpts.clear();
      const DropdownOption* pendingHeader = nullptr;
      for (const auto& o : dropdownOptions_) {
        if (o.isHeader) {
          if (ignoreCat || dropdownCatFilter_ == "all" || o.category.empty() || o.category == dropdownCatFilter_) {
            pendingHeader = &o;
          } else {
            pendingHeader = nullptr;
          }
          continue;
        }
        if (!ignoreCat && dropdownCatFilter_ != "all" && !o.category.empty() && o.category != dropdownCatFilter_) continue;
        if (!q.empty() && toLowerStr(o.label).find(q) == std::string::npos && toLowerStr(o.value).find(q) == std::string::npos) {
          continue;
        }
        if (pendingHeader) {
          visibleOpts.push_back(pendingHeader);
          pendingHeader = nullptr;
        }
        visibleOpts.push_back(&o);
      }
    };
    buildFiltered(false);
    if (visibleOpts.empty() && !q.empty() && dropdownCatFilter_ != "all") {
      buildFiltered(true);
      fellBackToAll = !visibleOpts.empty();
    }
  }

  const double popW = searchable ? 348.0 : std::clamp(std::max(216.0, dropdownAnchor_.w), 216.0, 320.0);
  const double contentH = std::max(rowH, visibleOpts.size() * rowH);
  const double maxPopH = searchable ? 372.0 : 320.0;
  const double popH = std::min(maxPopH, contentH + headerH + 8.0);
  double px = std::clamp(dropdownAnchor_.x, 6.0, kDesignW - popW - 6.0);
  double py = dropdownAnchor_.bottom() + 3.0;
  if (py + popH > kDesignH - 6.0) py = std::max(6.0, dropdownAnchor_.y - popH - 3.0);

  const RectF pop{px, py, popW, popH};
  ctx.set_fill_style(col(0xAA000000u));
  ctx.fill_round_rect(pop.x + 2.0, pop.y + 4.0, pop.w, pop.h, 6.0);
  ctx.set_fill_style(col(0xFA111622u));
  ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 6.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 190)));
  ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 6.0);

  const double listY = pop.y + 4.0 + headerH;
  const double listH = popH - 8.0 - headerH;
  const double maxScroll = std::max(0.0, contentH - listH);
  dropdownScrollY_ = std::clamp(dropdownScrollY_, 0.0, maxScroll);
  const bool needSb = (maxScroll > 0.5);
  const double sbW = needSb ? 10.0 : 0.0;
  const double itemW = pop.w - 8.0 - (needSb ? (sbW + 3.0) : 0.0);

  registerCustomHit(pop, "ov.dd.bg", "", "", [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                    [this, maxScroll](double, double dy) { dropdownScrollY_ = std::clamp(dropdownScrollY_ - dy * 42.0, 0.0, maxScroll); });

  if (searchable) {
    // 1. Live search bar (type immediately on keyboard!)
    const RectF sr{pop.x + 6.0, pop.y + 6.0, pop.w - 12.0, 22.0};
    ctx.set_fill_style(col(0xFF090D16u));
    ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 4.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, dropdownSearchQuery_.empty() ? 110 : 210)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0);

    const std::string searchDisp = dropdownSearchQuery_.empty()
                                       ? std::string(tr("Type to search parameter (e.g. cutoff, pitch, reverb)...",
                                                        "Wpisz nazwę parametru (np. cutoff, pitch, reverb)..."))
                                       : (dropdownSearchQuery_ + "|");
    drawText(ctx, themes_.makeMonoFont(8.4f, !dropdownSearchQuery_.empty()), searchDisp,
             sr.x + 8.0, sr.cy(), sr.w - 30.0,
             dropdownSearchQuery_.empty() ? ThemeEngine::withAlpha(rt.colors.dim, 180) : 0xFFFFFFFFu,
             TextAlign::Left);

    if (!dropdownSearchQuery_.empty()) {
      const RectF clrR{sr.right() - 20.0, sr.y + 2.0, 18.0, 18.0};
      const bool clrHov = (hoveredId_ == "ov.dd.clr");
      ctx.set_fill_style(col(clrHov ? 0xFF334155u : 0xFF1A2233u));
      ctx.fill_round_rect(clrR.x, clrR.y, clrR.w, clrR.h, 3.0);
      drawText(ctx, themes_.makeMonoFont(8.4f, true), "x", clrR.cx(), clrR.cy(), 14.0, 0xFFE2E8F0u, TextAlign::Center);
      registerCustomHit(clrR, "ov.dd.clr", tr("Clear search", "Wyczyść wyszukiwanie"), "",
                        [this](double, double, int btn, Modifiers) {
                          if (btn == 0) { dropdownSearchQuery_.clear(); dropdownScrollY_ = 0.0; dirty_ = true; }
                        });
    }

    // 2. Category filter tabs: SYNTH | FX | MOD | MIX | OTHER | ALL
    struct CatTab { const char* id; const char* lbl; };
    static constexpr CatTab kCats[] = {
        {"synth", "SYNTH"},
        {"fx", "FX"},
        {"mod", "MOD"},
        {"mix", "MIX"},
        {"other", "OTHER"},
        {"all", "ALL"},
    };
    const double tabY = sr.bottom() + 5.0;
    const double tabGap = 3.0;
    const double tabW = (pop.w - 12.0 - 5.0 * tabGap) / 6.0;
    for (int ci = 0; ci < 6; ++ci) {
      const RectF trR{pop.x + 6.0 + ci * (tabW + tabGap), tabY, tabW, 19.0};
      const bool active = (!fellBackToAll && dropdownCatFilter_ == kCats[ci].id) ||
                          (fellBackToAll && std::string(kCats[ci].id) == "all");
      const bool hov = (hoveredId_ == std::string("ov.dd.cat.") + kCats[ci].id);
      ctx.set_fill_style(col(active ? rt.colors.accent : (hov ? 0xFF222B3Du : 0xFF141A28u)));
      ctx.fill_round_rect(trR.x, trR.y, trR.w, trR.h, 3.0);
      drawText(ctx, themes_.makeMonoFont(7.6f, true), kCats[ci].lbl, trR.cx(), trR.cy(), trR.w - 4.0,
               active ? 0xFF090C11u : (hov ? 0xFFFFFFFFu : rt.colors.dim), TextAlign::Center);
      registerCustomHit(trR, std::string("ov.dd.cat.") + kCats[ci].id,
                        std::string(tr("Filter category: ", "Filtruj kategorię: ")) + kCats[ci].lbl, "",
                        [this, cid = std::string(kCats[ci].id)](double, double, int btn, Modifiers) {
                          if (btn == 0) {
                            dropdownCatFilter_ = cid;
                            dropdownScrollY_ = 0.0;
                            dirty_ = true;
                          }
                        });
    }
  }

  ctx.save();
  ctx.clip_to_rect(BLRect(pop.x + 3.0, listY, itemW + 2.0, listH));
  if (visibleOpts.empty()) {
    drawText(ctx, themes_.makeSansFont(9.2f, false),
             tr("No matching parameters", "Brak pasujących parametrów"),
             pop.x + 4.0 + itemW * 0.5, listY + 14.0, itemW - 12.0, rt.colors.dim, TextAlign::Center);
  }
  for (size_t i = 0; i < visibleOpts.size(); ++i) {
    const auto& opt = *visibleOpts[i];
    const RectF rr{pop.x + 4.0, listY + i * rowH - dropdownScrollY_, itemW, rowH - 1.0};
    if (rr.bottom() < listY || rr.y > pop.bottom()) continue;
    if (opt.isHeader) {
      ctx.set_fill_style(col(0xFF0A0D16u));
      ctx.fill_round_rect(rr.x, rr.y + 2.0, rr.w, rr.h - 4.0, 2.5);
      drawText(ctx, themes_.makeMonoFont(7.6f, true), opt.label, rr.x + 7.0, rr.cy(), rr.w - 14.0,
               ThemeEngine::withAlpha(rt.colors.accent, 225), TextAlign::Left);
      continue;
    }
    const bool sel = (opt.value == dropdownSelected_);
    const bool hov = (hoveredId_ == "ov.dd." + std::to_string(i));
    if (sel || hov) {
      ctx.set_fill_style(col(sel ? ThemeEngine::withAlpha(rt.colors.accent, 55) : 0xFF1F2636u));
      ctx.fill_round_rect(rr.x, rr.y, rr.w, rr.h, 3.0);
    }
    drawText(ctx, themes_.makeSansFont(9.5f, sel), opt.label, rr.x + 8.0, rr.cy(), rr.w - 16.0,
             sel ? 0xFFFFFFFFu : rt.colors.text, TextAlign::Left);
    registerCustomHit(rr, "ov.dd." + std::to_string(i), opt.label, opt.note,
                      [this, val = opt.value](double, double, int btn, Modifiers) {
                        if (btn != 0) return;
                        auto cb = dropdownCallback_;
                        dropdownOpen_ = false;
                        if (cb) cb(val);
                      });
  }
  ctx.restore();

  // Visible, draggable vertical scrollbar whenever dropdown list overflows!
  if (needSb) {
    const RectF sbTrack{pop.right() - sbW - 4.0, listY, sbW, listH};
    ctx.set_fill_style(col(0xFF0A0D14u));
    ctx.fill_round_rect(sbTrack.x + 1.0, sbTrack.y, sbTrack.w - 2.0, sbTrack.h, 4.0);
    const double visFrac = std::clamp(listH / std::max(1.0, contentH), 0.12, 1.0);
    const double thumbH = std::max(22.0, sbTrack.h * visFrac);
    const double thumbY = sbTrack.y + (dropdownScrollY_ / maxScroll) * (sbTrack.h - thumbH);
    ctx.set_fill_style(col(hoveredId_ == "ov.dd.vscroll" || activeDragId_ == "ov.dd.vscroll" ? rt.colors.accent : 0xFF475569u));
    ctx.fill_round_rect(sbTrack.x + 1.5, thumbY, sbTrack.w - 3.0, thumbH, 3.5);

    auto applySb = [this, sbTrack, thumbH, maxScroll](double ly) {
      const double f = std::clamp((ly - sbTrack.y - thumbH * 0.5) / std::max(1.0, sbTrack.h - thumbH), 0.0, 1.0);
      dropdownScrollY_ = f * maxScroll;
    };
    registerCustomHit({sbTrack.x - 2.0, sbTrack.y, sbTrack.w + 4.0, sbTrack.h}, "ov.dd.vscroll",
                      "Przewijanie listy", tr("Drag up / down or use mouse wheel", "Przeciągnij w górę / w dół lub użyj kółka myszy"),
                      [applySb](double, double ly, int btn, Modifiers) { if (btn == 0) applySb(ly); },
                      [applySb](double, double ly) { applySb(ly); });
  }
}

void UiApp::renderContextMenuOverlay(BLContext& ctx, const ResolvedTheme& rt) {
  const auto* p = model_.findParam(contextMenuCanonical_);
  const std::string title = p ? p->label : contextMenuCanonical_;

  std::vector<ModRouteUi> paramRoutes;
  for (const auto& r : model_.modRoutes()) {
    if (r.target == contextMenuCanonical_) paramRoutes.push_back(r);
  }
  const size_t showRoutes = std::min<size_t>(4, paramRoutes.size());

  const double popW = 256.0;
  const double popH = 176.0 + (showRoutes > 0 ? (18.0 + showRoutes * 26.0) : 0.0);
  const double px = std::clamp(contextMenuX_, 6.0, kDesignW - popW - 6.0);
  const double py = std::clamp(contextMenuY_, 6.0, kDesignH - popH - 6.0);
  const RectF pop{px, py, popW, popH};

  ctx.set_fill_style(col(0x99000000u));
  ctx.fill_round_rect(pop.x + 2.0, pop.y + 4.0, pop.w, pop.h, 7.0);
  ctx.set_fill_style(col(0xFA0E121Cu));
  ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 7.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 205)));
  ctx.set_stroke_width(1.2);
  ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 7.0);
  registerCustomHit(pop, "ctx.bg", "", "", [](double, double, int, Modifiers) {});

  double y = pop.y + 8.0;
  const double lx = pop.x + 10.0;
  const double lw = pop.w - 20.0;

  // Header: Param label + DAW canonical ID / VST3 ID badge
  drawText(ctx, themes_.makeSansFont(10.0f, true), title, lx, y + 6.0, lw - 20.0, rt.colors.accent, TextAlign::Left);
  drawIconButton(ctx, rt, {pop.right() - 24.0, pop.y + 6.0, 18.0, 16.0}, IconKind::Close, false,
                 hoveredId_ == "ctx.close", 0xFF334155u, rt.colors.dim, 3.0f);
  registerCustomHit({pop.right() - 24.0, pop.y + 6.0, 18.0, 16.0}, "ctx.close", tr("Close", "Zamknij"), "Esc",
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) { contextMenuOpen_ = false; contextInputActive_ = false; }
                    });
  y += 16.0;

  std::string dawBadge = "DAW: " + contextMenuCanonical_;
  if (p && p->vstId != 0) dawBadge += " · #" + std::to_string(p->vstId);
  drawText(ctx, themes_.makeMonoFont(7.2f, false), dawBadge, lx, y + 4.0, lw, 0xFF64748Bu, TextAlign::Left);
  y += 14.0;

  // Row 1: Editable exact numeric value input box + [OK] (full mouse selection & caret support)
  const RectF inpR{lx, y, lw - 42.0, 24.0};
  ctx.set_fill_style(col(0xFF0A0D13u));
  ctx.fill_round_rect(inpR.x, inpR.y, inpR.w, inpR.h, 3.5);
  ctx.set_stroke_style(col(contextInputActive_ ? rt.colors.accent : ThemeEngine::withAlpha(rt.colors.border, 165)));
  ctx.set_stroke_width(0.95);
  ctx.stroke_round_rect(inpR.x + 0.5, inpR.y + 0.5, inpR.w - 1.0, inpR.h - 1.0, 3.5);
  const BLFont inpFont = themes_.makeMonoFont(9.8f, true);
  const double textX = inpR.x + 8.0;
  const size_t caretClamped = std::min(contextInputCaret_, contextInputBuf_.size());
  const size_t anchorClamped = std::min(contextInputSelAnchor_, contextInputBuf_.size());
  ctx.save();
  ctx.clip_to_rect(BLRect(inpR.x + 3.0, inpR.y + 2.0, inpR.w - 6.0, inpR.h - 4.0));
  if (contextInputActive_ && caretClamped != anchorClamped) {
    const size_t lo = std::min(caretClamped, anchorClamped);
    const size_t hi = std::max(caretClamped, anchorClamped);
    const double sx0 = textX + measureTextWidth(inpFont, contextInputBuf_.substr(0, lo));
    const double sx1 = textX + measureTextWidth(inpFont, contextInputBuf_.substr(0, hi));
    ctx.set_fill_style(col(ThemeEngine::withAlpha(rt.colors.accent, 115)));
    ctx.fill_round_rect(sx0, inpR.y + 4.0, std::max(2.0, sx1 - sx0), inpR.h - 8.0, 2.0);
  }
  drawText(ctx, inpFont, contextInputBuf_, textX, inpR.cy(), inpR.w - 16.0,
           contextInputActive_ ? 0xFFFFFFFFu : 0xFFE2E8F0u, TextAlign::Left);
  if (contextInputActive_) {
    const double cx = textX + measureTextWidth(inpFont, contextInputBuf_.substr(0, caretClamped));
    ctx.set_fill_style(col(0xFFFFFFFFu));
    ctx.fill_rect(cx, inpR.y + 4.5, 1.4, inpR.h - 9.0);
  }
  ctx.restore();
  registerCustomHit(inpR, "ctx.val.inp", tr("Enter exact value", "Wpisz dokładną wartość"),
                    tr("Click/drag to select, double-click to select all, Enter to apply", "Kliknij/przeciągnij aby zaznaczyć, dwuklik zaznacza całość, Enter zatwierdza"),
                    [this, inpR](double clickX, double, int btn, Modifiers mods) {
                      if (btn == 0) {
                        const size_t idx = contextInputIndexAtX(clickX, inpR);
                        contextInputActive_ = true;
                        if (mods.shift) {
                          contextInputCaret_ = idx;
                        } else {
                          contextInputCaret_ = idx;
                          contextInputSelAnchor_ = idx;
                        }
                        dirty_ = true;
                      }
                    },
                    [this, inpR](double dragX, double) {
                      contextInputActive_ = true;
                      contextInputCaret_ = contextInputIndexAtX(dragX, inpR);
                      dirty_ = true;
                    },
                    nullptr,
                    [this]() {
                      contextInputActive_ = true;
                      contextInputSelAnchor_ = 0;
                      contextInputCaret_ = contextInputBuf_.size();
                      dirty_ = true;
                    });
  drawAndRegisterActionButton(ctx, rt, {inpR.right() + 4.0, y, 38.0, 24.0}, "ctx.val.ok", "OK", true,
                              rt.colors.accent, tr("Apply value", "Zastosuj wartość"), "",
                              [this]() { commitContextValueInput(); contextMenuOpen_ = false; }, 8.6f, true);
  y += 30.0;

  // Row 2: [RAND] [RESET] [MOD]
  const double bw3 = (lw - 8.0) / 3.0;
  drawAndRegisterActionButton(ctx, rt, {lx, y, bw3, 22.0}, "ctx.rnd", tr("RAND", "LOSUJ"), false, 0xFFF59E0Bu,
                              tr("Randomize parameter value", "Losuj wartość parametru"), tr("Shortcut: MMB or press R while dragging", "Skrót: ŚPM lub klawisz R podczas przeciągania"),
                              [this]() {
                                model_.randomizeCanonical(contextMenuCanonical_);
                                openParamContextMenu(contextMenuX_, contextMenuY_, contextMenuCanonical_);
                              }, 8.4f, true);
  drawAndRegisterActionButton(ctx, rt, {lx + bw3 + 4.0, y, bw3, 22.0}, "ctx.rst", "RESET", false, 0xFF64748Bu,
                              tr("Reset to default value", "Przywróć wartość domyślną"), tr("Shortcut: LMB Double-Click", "Skrót: Dwuklik LPM"),
                              [this]() {
                                model_.resetParamToDefault(contextMenuCanonical_);
                                contextMenuOpen_ = false;
                                contextInputActive_ = false;
                              }, 8.4f, true);
  drawAndRegisterActionButton(ctx, rt, {lx + 2.0 * (bw3 + 4.0), y, bw3, 22.0}, "ctx.mat", "MOD", false, 0xFF38BDF8u,
                              tr("Open MOD drawer", "Otwórz panel MOD"), tr("Show modulation matrix, LFOs, ENVs and Macros", "Pokaż matrycę modulacji, LFO, ENV i Makra"),
                              [this]() { contextMenuOpen_ = false; contextInputActive_ = false; macroDrawerOpen_ = true; },
                              8.4f, true);
  y += 28.0;

  // Row 3: Quick modulation bindings [+ MW] [+ VEL] [+ MACRO] & [+ LFO] [+ ENV]
  drawText(ctx, themes_.makeMonoFont(7.4f, true), tr("QUICK MODULATION BIND", "SZYBKIE PRZYPISANIE MODULACJI"),
           lx, y + 4.0, lw, rt.colors.dim, TextAlign::Left);
  y += 12.0;
  drawAndRegisterActionButton(ctx, rt, {lx, y, bw3, 22.0}, "ctx.mw", "+ MW", false, 0xFF38BDF8u,
                              tr("Bind to Mod Wheel", "Przypisz do Mod Wheel"), "",
                              [this]() { model_.addModRoute("modWheel", contextMenuCanonical_); macroDrawerOpen_ = true; },
                              8.4f, true);
  drawAndRegisterActionButton(ctx, rt, {lx + bw3 + 4.0, y, bw3, 22.0}, "ctx.vel", "+ VEL", false, 0xFF22D3EEu,
                              tr("Bind to Velocity", "Przypisz do Velocity"), "",
                              [this]() { model_.addModRoute("velocity", contextMenuCanonical_); macroDrawerOpen_ = true; },
                              8.4f, true);
  drawAndRegisterActionButton(ctx, rt, {lx + 2.0 * (bw3 + 4.0), y, bw3, 22.0}, "ctx.mac", tr("+ MACRO", "+ MAKRO"), false, 0xFFF59E0Bu,
                              tr("Bind to Macro", "Przypisz do Makra"), tr("Uses active instrument's Macro (or allocates a new unused Macro)", "Używa Makra aktywnego instrumentu (lub otwiera nowe wolne Makro)"),
                              [this]() {
                                const std::string activeInst = model_.activeInstrumentId();
                                int mid = -1;
                                for (const auto& m : model_.macros()) {
                                  if (model_.isMacroRelevantToInstrument(m.id, activeInst)) { mid = m.id; break; }
                                }
                                if (mid < 1) mid = model_.addNextVisibleMacroForInstrument(activeInst);
                                if (mid < 1) return;
                                model_.addModRoute("macro" + std::to_string(mid), contextMenuCanonical_);
                                macroDrawerOpen_ = true;
                              }, 8.4f, true);
  y += 26.0;

  const double bw2 = (lw - 4.0) * 0.5;
  drawAndRegisterActionButton(ctx, rt, {lx, y, bw2, 22.0}, "ctx.lfo", "+ LFO", false, 0xFF34D399u,
                              tr("Bind to LFO", "Przypisz do LFO"),
                              tr("Binds to an LFO belonging to this instrument (or allocates a free LFO)",
                                 "Przypisuje LFO tego instrumentu (lub otwiera nowe wolne LFO)"),
                              [this]() {
                                const std::string activeInst = model_.activeInstrumentId();
                                int lid = -1;
                                for (const auto& l : model_.modLfos()) {
                                  if (model_.isLfoRelevantToInstrument(l.id, activeInst)) { lid = l.id; break; }
                                }
                                if (lid < 1) lid = model_.addNextVisibleLfoForInstrument(activeInst);
                                if (lid < 1) return;
                                model_.addModRoute("lfo" + std::to_string(lid), contextMenuCanonical_);
                                macroDrawerOpen_ = true;
                                setModSectionTab(ModSectionTab::Lfo);
                              }, 8.4f, true);
  drawAndRegisterActionButton(ctx, rt, {lx + bw2 + 4.0, y, bw2, 22.0}, "ctx.env", "+ ENV", false, 0xFFFBBF24u,
                              tr("Bind to ENV", "Przypisz do ENV"),
                              tr("Binds to an ENV belonging to this instrument (or allocates a free ENV)",
                                 "Przypisuje ENV tego instrumentu (lub otwiera nowe wolne ENV)"),
                              [this]() {
                                const std::string activeInst = model_.activeInstrumentId();
                                int eid = -1;
                                for (const auto& e : model_.modEnvs()) {
                                  if (model_.isEnvRelevantToInstrument(e.id, activeInst)) { eid = e.id; break; }
                                }
                                if (eid < 1) eid = model_.addNextVisibleEnvForInstrument(activeInst);
                                if (eid < 1) return;
                                model_.addModRoute("env" + std::to_string(eid), contextMenuCanonical_);
                                macroDrawerOpen_ = true;
                                setModSectionTab(ModSectionTab::Env);
                              }, 8.4f, true);
  y += 28.0;

  // Row 4: Inline active modulation routes for this parameter (draggable depth bar + delete!)
  if (showRoutes > 0) {
    ctx.set_stroke_style(col(0x22FFFFFFu));
    ctx.stroke_line(lx, y, lx + lw, y);
    y += 5.0;
    drawText(ctx, themes_.makeMonoFont(7.4f, true), std::string(tr("ACTIVE ROUTES (", "AKTYWNE TRASY (")) + std::to_string(paramRoutes.size()) + ")",
             lx, y + 4.0, lw, 0xFF38BDF8u, TextAlign::Left);
    y += 13.0;

    for (size_t i = 0; i < showRoutes; ++i) {
      const auto& r = paramRoutes[i];
      const RectF rr{lx, y, lw, 22.0};
      ctx.set_fill_style(col(0xFF141925u));
      ctx.fill_round_rect(rr.x, rr.y, rr.w, rr.h, 3.5);

      std::string srcTag = r.source;
      uint32_t tagCol = 0xFF7DD3FCu;
      if (srcTag == "modWheel") srcTag = "MW";
      else if (srcTag == "velocity") srcTag = "VEL";
      else if (srcTag.rfind("macro", 0) == 0 && srcTag.size() >= 6) srcTag = "M" + srcTag.substr(5);
      else if (srcTag.rfind("lfo", 0) == 0 && srcTag.size() >= 4) { srcTag = "LFO" + srcTag.substr(3); tagCol = 0xFF34D399u; }
      else if (srcTag.rfind("env", 0) == 0 && srcTag.size() >= 4) { srcTag = "ENV" + srcTag.substr(3); tagCol = 0xFFFBBF24u; }
      drawText(ctx, themes_.makeMonoFont(7.8f, true), srcTag, rr.x + 6.0, rr.cy(), 38.0, tagCol, TextAlign::Left);

      // Draggable inline depth bar (-100%..+100%)
      const RectF barR{rr.x + 46.0, rr.y + 4.0, rr.w - 108.0, rr.h - 8.0};
      ctx.set_fill_style(col(0xFF0A0D14u));
      ctx.fill_round_rect(barR.x, barR.y, barR.w, barR.h, 2.5);
      const double cx0 = barR.x + barR.w * 0.5;
      const double fillW = std::abs(r.depth) * (barR.w * 0.5);
      const double fillX = (r.depth >= 0.0) ? cx0 : (cx0 - fillW);
      ctx.set_fill_style(col(0xFFF59E0Bu));
      ctx.fill_round_rect(fillX, barR.y + 1.0, std::max(1.5, fillW), barR.h - 2.0, 2.0);
      ctx.set_stroke_style(col(0x44FFFFFFu));
      ctx.stroke_line(cx0, barR.y, cx0, barR.bottom());

      char dBuf[16]{};
      std::snprintf(dBuf, sizeof(dBuf), "%+d%%", static_cast<int>(std::llround(r.depth * 100.0)));
      drawText(ctx, themes_.makeMonoFont(7.6f, true), dBuf, barR.right() + 4.0, rr.cy(), 36.0, rt.colors.text, TextAlign::Left);

      auto applyDep = [this, barR, r](double mx) {
        const double n = std::clamp((mx - barR.x) / std::max(1.0, barR.w), 0.0, 1.0);
        model_.updateModRoute(r.id, r.min, r.max, n * 2.0 - 1.0, r.bipolar);
      };
      registerCustomHit(barR, "ctx.rdep." + r.id, std::string(tr("Modulation depth (", "Głębokość modulacji (")) + srcTag + ")", tr("Drag horizontally (-100% .. +100%)", "Przeciągnij w poziomie (-100% .. +100%)"),
                        [applyDep](double mx, double, int b, Modifiers) { if (b == 0) applyDep(mx); },
                        [applyDep](double mx, double) { applyDep(mx); });

      const RectF delR{rr.right() - 18.0, rr.y + 3.0, 16.0, 16.0};
      drawAndRegisterActionButton(ctx, rt, delR, "ctx.rdel." + r.id, "X", false, 0xFFEF4444u,
                                  tr("Remove route", "Usuń trasę"), "", [this, rid = r.id]() { model_.removeModRoute(rid); }, 8.0f, true);
      y += 26.0;
    }
  }
}

} // namespace VibeVolt::Ui
