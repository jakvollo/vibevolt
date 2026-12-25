#pragma once

#include "I18n.h"
#include "StudioBridge.h"
#include "ThemeEngine.h"
#include "UserConfig.h"
#include "Widgets.h"

#include <blend2d/blend2d.h>

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VibeVolt::Ui {

enum class WorkspaceTab { Synth, FxRack, Mixer };

enum class KeyboardMode { Full, Hidden };

enum class OverlayKind {
  None,
  InstrumentPicker,
  PresetBrowser,
  Settings,
  Dropdown,
  Xd7AlgPicker,
};

struct DropdownOption {
  std::string value;
  std::string label;
  std::string note;
  bool isHeader = false;
  std::string category; // optional filter tag: "synth", "fx", "mod", "mix", "other"
};

struct Modifiers {
  bool shift = false;
  bool ctrl = false;
  bool alt = false;
};

enum class ModSectionTab { All, CtrlMacros, Lfo, Env, Analog };

class UiApp {
public:
  explicit UiApp(IHostBridge* bridge = nullptr);

  StudioModel& model() noexcept { return model_; }
  const StudioModel& model() const noexcept { return model_; }
  ThemeEngine& themes() noexcept { return themes_; }
  const ThemeEngine& themes() const noexcept { return themes_; }
  UserConfig& userConfig() noexcept { return userConfig_; }
  const UserConfig& userConfig() const noexcept { return userConfig_; }

  Language language() const noexcept { return userConfig_.data().language; }
  void setLanguage(Language lang, bool persist = true);
  const char* tr(const char* en, const char* pl) const noexcept { return VibeVolt::Ui::tr(language(), en, pl); }
  std::string trDyn(const std::string& text) const { return translateDynamicText(language(), text); }

  void setHostBridge(IHostBridge* bridge);

  // Rendering into any Blend2D image (physicalWidth x physicalHeight, scaled 1:1 from 1200x680)
  void render(BLImage& target);
  bool consumeDirty() noexcept;
  void markDirty() noexcept { dirty_ = true; }

  // 60 Hz timer tick (updates live VU meters, playheads, oscilloscope, hover tooltip dwell)
  // Returns true if a repaint is needed.
  bool tick(double dtSec);

  // Input events (coordinates in physical pixels of target image; converted automatically to 1200x680)
  void setViewportSize(int physicalW, int physicalH);
  void onMouseMove(double physX, double physY, Modifiers mods);
  void onMouseDown(double physX, double physY, int button, Modifiers mods); // button: 0=L, 1=R, 2=M
  void onMouseUp(double physX, double physY, int button, Modifiers mods);
  void onMouseDoubleClick(double physX, double physY, int button, Modifiers mods);
  void onMouseWheel(double physX, double physY, double deltaX, double deltaY, Modifiers mods);
  void onMouseLeave();
  bool onKeyDown(int keyCode, uint32_t utf32Char, Modifiers mods); // returns true if consumed
  bool onKeyUp(int keyCode, Modifiers mods);
  void releaseHeldPreviewKeys();
  bool isTextInputActive() const noexcept;

  // Programmatic helpers (used by headless snapshot tester & overlays)
  void setTab(WorkspaceTab tab);
  void setKeyboardMode(KeyboardMode mode);
  KeyboardMode keyboardMode() const noexcept { return kbdMode_; }
  void setMacroDrawerOpen(bool open);
  void setModScopeGlobal(bool global) noexcept {
    modScopeGlobal_ = global;
    macroScrollX_ = modScrollY_ = 0.0;
    dirty_ = true;
  }
  void setMixerScrollMode(bool scroll) noexcept {
    mixerScrollMode_ = scroll;
    if (!scroll) { mixerScrollX_ = 0.0; mixerScrollTargetX_ = 0.0; }
    dirty_ = true;
  }
  void setMixerPreviewExtIn(bool show) noexcept {
    mixerForceShowExtIn_ = show;
    dirty_ = true;
  }
  void setPresetSearchQuery(const std::string& query);
  void setModSectionTab(ModSectionTab tab) noexcept { modSectionTab_ = tab; macroScrollX_ = 0.0; modScrollY_ = 0.0; dirty_ = true; }
  void setModMultiRow(bool multi) noexcept { modMultiRow_ = multi && kModGridEnabled; modScrollY_ = 0.0; dirty_ = true; }
  void setOverlay(OverlayKind ov);
  void setSettingsAppearanceOpen(bool open) noexcept { settingsAppearanceOpen_ = open; dirty_ = true; }
  void openParamContextMenu(double lx, double ly, const std::string& canonicalId);
  void openDropdown(const RectF& anchor,
                    const std::vector<DropdownOption>& options,
                    const std::string& selectedValue,
                    std::function<void(const std::string&)> onPick);
  void simulateHover(double logicalX, double logicalY);

  // =========================================================================
  // Declarative widget helpers (used by all 16 instrument panels & views)
  // =========================================================================
  void drawSectionWithTip(BLContext& ctx,
                          const ResolvedTheme& rt,
                          const RectF& r,
                          const std::string& title,
                          const std::string& circuitTip,
                          uint32_t accentOverride = 0);

  void drawAndRegisterKnob(BLContext& ctx,
                           const ResolvedTheme& rt,
                           const RectF& r,
                           const std::string& canonicalId,
                           const std::string& label,
                           const std::string& tooltipDetail = {},
                           bool bipolar = false,
                           uint32_t accentOverride = 0,
                           std::function<std::string(double)> customFmt = nullptr);

  void drawAndRegisterFader(BLContext& ctx,
                            const ResolvedTheme& rt,
                            const RectF& r,
                            const std::string& canonicalId,
                            const std::string& label,
                            const std::string& tooltipDetail = {},
                            bool vertical = true,
                            uint32_t accentOverride = 0,
                            std::function<std::string(double)> customFmt = nullptr);

  void drawAndRegisterSwitch(BLContext& ctx,
                             const ResolvedTheme& rt,
                             const RectF& r,
                             const std::string& canonicalId,
                             const std::string& label,
                             const std::string& tooltipDetail = {},
                             uint32_t activeColor = 0,
                             const std::string& onText = "ON",
                             const std::string& offText = "OFF");

  void drawAndRegisterSelector(BLContext& ctx,
                               const ResolvedTheme& rt,
                               const RectF& r,
                               const std::string& canonicalId,
                               const std::string& label,
                               const std::vector<DropdownOption>& options,
                               bool vertical = false,
                               const std::string& tooltipDetail = {},
                               uint32_t accentOverride = 0,
                               int columns = 1);

  void drawAndRegisterDropdown(BLContext& ctx,
                               const ResolvedTheme& rt,
                               const RectF& r,
                               const std::string& canonicalId,
                               const std::string& label,
                               const std::vector<DropdownOption>& options,
                               const std::string& tooltipDetail = {},
                               uint32_t accentOverride = 0);

  void drawAndRegisterActionButton(BLContext& ctx,
                                   const ResolvedTheme& rt,
                                   const RectF& r,
                                   const std::string& id,
                                   const std::string& text,
                                   bool active,
                                   uint32_t accent,
                                   const std::string& tipTitle,
                                   const std::string& tipDetail,
                                   std::function<void()> onClick,
                                   float fontSize = 9.5f,
                                   bool mono = false);

  void registerCustomHit(const RectF& r,
                         const std::string& id,
                         const std::string& tipTitle,
                         const std::string& tipDetail,
                         std::function<void(double, double, int, Modifiers)> onDown,
                         std::function<void(double, double)> onDrag = nullptr,
                         std::function<void()> onUp = nullptr,
                         std::function<void()> onDoubleClick = nullptr,
                         std::function<void(double, double)> onWheel = nullptr);

  // Per-instrument UI sub-state accessors (used by specialized panels)
  int& xd7SelectedOp() noexcept { return xd7SelectedOp_; }
  int& xd7AlgBank() noexcept { return xd7AlgBank_; }
  double& xpandaMatrixScrollY() noexcept { return xpandaMatrixScrollY_; }
  std::string& drumEditVoice(const std::string& instId);
  bool& drumEditAccent(const std::string& instId);
  std::string& mvs20PendingFrom() noexcept { return mvs20PendingFrom_; }
  std::string activeFxScope() const { return fxExternalMode_ ? std::string("extin") : fxMasterMode_ ? std::string("global") : model_.activeInstrumentId(); }
  bool fxMasterMode() const noexcept { return fxMasterMode_; }
  void setFxMasterMode(bool master) noexcept { fxExternalMode_ = false; fxMasterMode_ = master; dirty_ = true; }
  bool& shlolRecActive() noexcept { return shlolRecActive_; }
  int& shlolRecStep() noexcept { return shlolRecStep_; }
  bool& vdsvExtendedView() noexcept { return vdsvExtendedView_; }
  void setVdsVExtendedView(bool open) noexcept { vdsvExtendedView_ = open; dirty_ = true; }
  bool& vunoExtendedView() noexcept { return vunoExtendedView_; }
  void setVunoExtendedView(bool open) noexcept { vunoExtendedView_ = open; dirty_ = true; }
  std::string& vdsvMidiLearnPad() noexcept { return vdsvMidiLearnPad_; }
  void armVdsVMidiLearn(const std::string& padId);
  bool isHovered(const std::string& id) const noexcept { return hoveredId_ == id; }
  bool isDragging(const std::string& id) const noexcept { return activeDragId_ == id; }
  bool isMultiSelected(const std::string& cid) const;
  bool isMultiMode() const noexcept { return multiMode_; }
  void setMultiMode(bool on) noexcept { multiMode_ = on; if (!on) multiSelected_.clear(); dirty_ = true; }
  void simulateMarquee(double x0, double y0, double x1, double y1);
  void clearMultiMode();

  // E4/E6: UI Undo / Redo (Ctrl+Z / Ctrl+Y)
  void pushUndoSnapshot();
  void pushUndoSnapshotIfChanged(const std::string& beforeSnap);
  bool undo();
  bool redo();
  bool canUndo() const noexcept { return !undoStack_.empty(); }
  bool canRedo() const noexcept { return !redoStack_.empty(); }

  // B2 + B3: Sequencer Drag-Paint & Momentary Repeat accessors
  void beginDrumStepPaint(const std::string& instId, const std::string& voice, bool accent, int step, bool targetOn);
  int& seqRepeatLen() noexcept { return seqRepeatLen_; }
  bool isSeqRepeatHeld() const noexcept { return seqRepeatHeld_; }
  bool isSeqRepeatSlip() const noexcept { return seqRepeatSlip_; }
  void setSeqRepeatHeld(const std::string& instId, bool held, bool slip = false);

  int getLiveSeqStep(const std::string& instId) const;
  void getLiveMeters(const std::string& instId, float& outL, float& outR) const;
  bool isInstrumentPlayingNow(const std::string& instId) const;
  void drawLiveMiniScope(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, uint32_t accent);

  // Helpers shared with Waves 1-4 panels
  static std::string formatHzRange(double norm, double minHz, double maxHz);
  static std::string formatLfoHzRange(double norm, double minHz, double maxHz);
  static std::string formatMsExp(double norm, double minSec, double maxSec, double expPow = 2.2);
  static std::string formatBpmDivision(double norm);
  static std::string formatDelayDivision(double norm);
  static std::string shortInstrumentLabel(const std::string& id);
  static bool isMixerGainParam(const std::string& canonicalId);

public:
  // MOD dock: design height the host window should have (base UI + open MOD panel).
  double desiredDesignHeight() const noexcept { return kDesignH + wantedDockH(); }

private:
  double wantedDockH() const noexcept { return macroDrawerOpen_ ? (modMacrosOnly_ ? 104.0 : (modMultiRow_ ? 488.0 : 260.0)) : 0.0; }
  // Extra design units the window really has below the base UI (0 if the host refused to grow).
  double extraH() const noexcept {
    const double e = viewportH_ * kDesignW / std::max(1, viewportW_) - kDesignH;
    return e >= 60.0 ? e : 0.0;
  }
  bool modDocked() const noexcept { return macroDrawerOpen_ && extraH() >= wantedDockH() - 3.0; }
  double dockRequestedH_ = 0.0;
  bool modMacrosOnly_ = false;     // compact MOD: macros / controllers only
  std::string destPickSource_;     // non-empty while waiting for a click on a target control

  void drawThemedHScrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& sb, const RectF& leftBtn,
                            const RectF& rightBtn, const RectF& track, const RectF& thumb,
                            bool hovLeft, bool hovRight, bool hovTrack);
  void renderModScrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& sb, double viewW, double contentW);
  void renderMacroStrip(BLContext& ctx, const ResolvedTheme& rt, const RectF& dr);
  // GRID layout is parked: the code stays, the toggle is hidden.
  static constexpr bool kModGridEnabled = false;

  struct HitItem {
    RectF rect;
    std::string id;
    std::string canonicalId; // non-empty for VST/studio params
    std::string tipTitle;
    std::string tipDetail;
    bool isOverlay = false;
    bool isNumericParam = false;
    bool verticalDrag = true;
    bool isFader = false;
    bool isLogGainFader = false;
    double trackStart = 0.0;
    double trackEnd = 0.0;
    std::function<void(double, double, int, Modifiers)> onDown;
    std::function<void(double, double)> onDrag;
    std::function<void()> onUp;
    std::function<void()> onDoubleClick;
    std::function<void(double, double)> onWheel;
  };

  void toLogical(double physX, double physY, double& outX, double& outY) const noexcept;
  const HitItem* hitTest(double lx, double ly) const;
  void applyScalePreset(float scale);
  void commitContextValueInput();
  size_t contextInputIndexAtX(double lx, const RectF& inpR) const;
  void contextInputDeleteSelection();
  struct ActiveFxBadge { const char* label; uint32_t color; const char* fullName; };
  std::vector<ActiveFxBadge> activeChannelFxBadges(const std::string& instId) const;
  void triggerPreviewNoteOn(int midi);
  void triggerPreviewNoteOff(int midi);
  void openGroupedModTargetDropdown(const RectF& anchor,
                                    const std::string& selectedValue,
                                    std::function<void(const std::string&)> onPick,
                                    const std::string& sourceId = "");
  double currentDockHeight() const noexcept;

  // Shell rendering
  void renderTopBar(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderLeftSidebar(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderCompactStrip(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderMainStage(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderKeyboardDock(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderMultiActionBar(BLContext& ctx, const ResolvedTheme& rt);
  void renderMacroDrawer(BLContext& ctx, const ResolvedTheme& rt);
  void renderOverlays(BLContext& ctx, const ResolvedTheme& rt);
  void renderInstrumentPickerOverlay(BLContext& ctx, const ResolvedTheme& rt);
  void renderPresetBrowserOverlay(BLContext& ctx, const ResolvedTheme& rt);
  void renderSettingsOverlay(BLContext& ctx, const ResolvedTheme& rt);
  void renderDropdownOverlay(BLContext& ctx, const ResolvedTheme& rt);
  void renderContextMenuOverlay(BLContext& ctx, const ResolvedTheme& rt);

  // Declared in separate modular .cpp files
  void renderDualDeckVisualizers(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderFxRackView(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderMixerView(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);

  // 16 Instrument Panels (Waves 1–5)
  void renderModelVPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderVuno106Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderVuno106ExtendedPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderCcarp2600Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderProfit5Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderOvXaPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderVp8000Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderD808Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderD909Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderLeanDrumPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderVdsVPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderVdsVExtendedDeck(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderShLolPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderV303Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderXd7Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderXd7AlgPickerOverlay(BLContext& ctx, const ResolvedTheme& rt);
  void renderMvs20Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderXpandaPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderStrinaPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);
  void renderWc259Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r);

  void persistUserConfig();

  StudioModel model_;
  ThemeEngine themes_;
  UserConfig userConfig_;
  IHostBridge* bridge_ = nullptr;

  int viewportW_ = static_cast<int>(kDesignW);
  int viewportH_ = static_cast<int>(kDesignH);
  bool dirty_ = true;

  WorkspaceTab tab_ = WorkspaceTab::Synth;
  KeyboardMode kbdMode_ = KeyboardMode::Full;
  OverlayKind overlay_ = OverlayKind::None;
  bool macroDrawerOpen_ = false;
  RectF macroDrawerRect_{};
  ModSectionTab modSectionTab_ = ModSectionTab::All;
  bool modMultiRow_ = false;
  bool modCompact_ = true;  // (v43.6) Compact MOD card width is always ON
  double modScrollY_ = 0.0;
  double modMaxScrollY_ = 0.0;
  std::string modDragCardId_;
  std::string modDragHoverCardId_;
  double modDragStartX_ = 0.0;
  double modDragStartY_ = 0.0;
  double modDragCurX_ = 0.0;
  double modDragCurY_ = 0.0;
  bool modDragMoved_ = false;
  std::vector<std::pair<std::string, RectF>> modCardRects_;
  bool wc259DarkMode_ = false;
  bool v303DarkMode_ = false;
  double topBarScrollX_ = 0.0;
  double topBarDragStartX_ = 0.0;
  double topBarDragStartScroll_ = 0.0;
  std::string mvs20PendingTo_;
  double macroScrollX_ = 0.0;
  double macroMaxScrollX_ = 0.0;
  std::unordered_map<std::string, double> macroCardScrollY_;

  // Pointer & tooltip tracking
  double mouseX_ = -100.0;
  double mouseY_ = -100.0;
  std::string hoveredId_;
  std::string hoveredTipTitle_;
  std::string hoveredTipDetail_;
  double hoverTimeSec_ = 0.0;
  double totalTimeSec_ = 0.0;
  bool forceTooltipVisible_ = false;
  bool tooltipsEnabled_ = true;
  uint32_t lastSeenModWheelSeq_ = 0;
  std::array<uint8_t, Dsp::UiTelemetry::NUM_CHANNELS> lastSeenSeqPlaying_{};
  BLImage pixelBackbuf_; // Instance-owned 1200x718 offscreen buffer for zero-blur nearest-neighbor viewport scaling

  // Active drag state (supports relative knobs AND direct 1:1 click-to-jump faders!)
  std::string activeDragId_;
  std::string activeDragCanonical_;
  double dragStartX_ = 0.0;
  double dragStartY_ = 0.0;
  double dragStartNorm_ = 0.0;
  bool dragVertical_ = true;
  bool dragIsCustom_ = false;
  bool activeDragIsFader_ = false;
  bool activeDragIsLogGain_ = false;
  double dragTrackStart_ = 0.0;
  double dragTrackEnd_ = 0.0;
  bool dragShiftFine_ = false;
  std::function<void(double, double)> activeCustomDrag_;
  std::function<void()> activeCustomUp_;

  // MULTI mode (toggle button + E5 rectangular marquee selection)
  bool multiMode_ = false;
  std::vector<std::string> multiSelected_;
  bool marqueeActive_ = false;
  double marqueeStartX_ = 0.0;
  double marqueeStartY_ = 0.0;
  double marqueeCurX_ = 0.0;
  double marqueeCurY_ = 0.0;

  // E4/E6: UI-thread Undo/Redo stack (synced to StudioModel, DSP, and DAW host)
  std::deque<std::string> undoStack_;
  std::deque<std::string> redoStack_;
  std::string pendingDragUndoState_;
  bool autoUndoPushedThisAction_ = false;
  std::string lastWheelUndoId_;
  double lastWheelUndoTimeSec_ = -10.0;

  // B2 + B3: Sequencer Drag-Paint & Momentary Repeat state
  bool stepPaintActive_ = false;
  std::string stepPaintInst_;
  std::string stepPaintVoice_;
  bool stepPaintAccent_ = false;
  bool stepPaintTargetState_ = true;
  int stepPaintLastStep_ = -1;
  int seqRepeatLen_ = 2; // 1, 2, 4, 8 steps
  bool seqRepeatHeld_ = false;
  bool seqRepeatSlip_ = false;
  std::string seqRepeatInst_;

  // Keyboard dock & QWERTY play state
  int kbdOctave_ = 3; // C3 = 48
  double pitchWheelVal_ = 0.0;
  int activePreviewMidi_ = -1;
  std::unordered_set<int> heldPreviewKeys_;
  std::unordered_map<int, int> heldQwertyNotes_; // keyCode -> midi note
  int revealMacro_ = 0;
  bool modScopeGlobal_ = false; // Pinned MOD drawer scope: false = CURRENT INSTRUMENT, true = GLOBAL
  int velDeadDragEdge_ = -1;    // MOD VELOCITY dead-zone drag: -1 = none, 0 = LOW, 1 = HIGH, 2 = move range
  double velDeadDragStartX_ = 0.0;
  double velDeadDragInitMin_ = 0.0;
  double velDeadDragInitMax_ = 1.0;

  // Dropdown state (independent layer so opening a dropdown inside Settings keeps Settings open!)
  bool dropdownOpen_ = false;
  bool dropdownSearchable_ = false;
  std::string dropdownSearchQuery_;
  std::string dropdownCatFilter_ = "synth";
  RectF dropdownAnchor_{};
  std::vector<DropdownOption> dropdownOptions_;
  std::string dropdownSelected_;
  double dropdownScrollY_ = 0.0;
  std::function<void(const std::string&)> dropdownCallback_;

  // TopBar active-instrument speaker hover volume popover (controls mixer.<inst>.gain)
  std::string topVolHoverInst_;
  RectF topVolAnchor_{};

  // Rich PPM Value & Modulation Editor state
  bool contextMenuOpen_ = false;
  double contextMenuX_ = 0.0;
  double contextMenuY_ = 0.0;
  std::string contextMenuCanonical_;
  bool contextInputActive_ = false;
  std::string contextInputBuf_;
  size_t contextInputCaret_ = 0;
  size_t contextInputSelAnchor_ = 0;

  // Preset browser scroll & inline save input
  double presetScrollY_ = 0.0;
  bool savingPresetInputActive_ = false;
  std::string savePresetNameBuf_;
  std::string savePresetCategory_ = "User";
  bool presetSearchInputActive_ = false;
  std::string presetSearchBuf_;
  int presetTagFilter_ = -1; // -1 = all tags, otherwise color index 0..7
  bool savePresetPanelOpen_ = false;
  int presetTagEditIdx_ = -1;   // open 8-color preset-tag panel for this preset index (-1 = closed)
  RectF presetTagEditRow_{};    // row rect anchoring the tag panel

  // Inline macro rename & HSV color picker state
  int editingMacroId_ = 0;
  std::string editingModSourceId_;
  std::string editingMacroBuf_;
  int colorPickerMacroId_ = 0; // 0 = closed, 1..128 = open for MACRO N
  RectF colorPickerAnchor_{};
  double colorPickerHue_ = 196.0;
  double colorPickerSat_ = 0.85;
  double colorPickerVal_ = 0.95;

  // Specialized panel states
  int xd7SelectedOp_ = 1;
  int xd7AlgBank_ = 0;
  double xpandaMatrixScrollY_ = 0.0;
  bool forgeNewPicked_ = false;  // która wersja Forgebita stoi na karcie motywu
  std::unordered_map<std::string, std::string> drumEditVoices_;
  std::unordered_map<std::string, bool> drumEditAccents_;
  std::string mvs20PendingFrom_;
  bool mixerScrollMode_ = false; // false = FIT ALL, true = SCROLL (wider strips + themed scrollbar)
  double mixerScrollX_ = 0.0;
  double mixerScrollTargetX_ = 0.0;
  bool mixerForceShowExtIn_ = false;
  bool fxExternalMode_ = false;
  bool loopMixEditing_ = false;  // typing into the loop tile's wet/dry window
  std::string loopMixBuf_;
  void commitLoopMix();
  bool fxMasterMode_ = false;
  bool shlolRecActive_ = false;
  int shlolRecStep_ = 0;
  bool vdsvExtendedView_ = false;
  bool vunoExtendedView_ = false;
  std::string vdsvMidiLearnPad_;
  uint32_t lastSeenMidiSeq_ = 0;
  unsigned lastBridgeStatus_ = 0;
  Dsp::UiTelemetry::ExtRoute lastExtRoute_ = Dsp::UiTelemetry::ExtRoute::Off;
  bool settingsChangelogOpen_ = false;
  double changelogScrollY_ = 0.0;
  bool settingsAppearanceOpen_ = false;

  // Lemons HEX-V drag-and-drop pad reordering state (C5)
  std::string vdsvDragPadId_;
  std::string vdsvDragPadName_;
  std::string vdsvDragHoverPadId_;
  double vdsvDragStartX_ = 0.0;
  double vdsvDragStartY_ = 0.0;
  double vdsvDragCurX_ = 0.0;
  double vdsvDragCurY_ = 0.0;
  bool vdsvDragMoved_ = false;
  std::vector<std::pair<std::string, RectF>> vdsvPadRects_;

  // Building overlay flag & hit list rebuilt per frame
  bool registeringOverlay_ = false;
  std::vector<HitItem> hits_;
};

} // namespace VibeVolt::Ui
