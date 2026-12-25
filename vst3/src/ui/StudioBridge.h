#pragma once
#include "../dsp/SynthV303.h"
#include "../MacroSlots.h"

#include "../dsp/DspCommon.h"
#include "../dsp/UiTelemetry.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace VibeVolt {
class PresetManager;
}

namespace VibeVolt::Ui {

struct ParamInfo {
  uint32_t vstId = 0;
  std::string canonicalId;
  std::string scope;        // "instrument" | "globalFx" | "channelFx" | "mixer" | "studio"
  std::string instrumentId; // optional
  std::string key;
  std::string label;
  std::string kind;         // "float" | "int" | "bool" | "enum"
  double min = 0.0;
  double max = 1.0;
  double step = 0.0;
  double defaultNormalized = 0.0;
  Dsp::ParamVal defaultValue;
  std::vector<std::string> options;
};

struct RevisionMeta {
  std::string id;
  std::string label;
  std::string note;
};

struct InstrumentMeta {
  std::string id;
  std::string brand;
  std::string name;
  std::string subtitle;
  std::string circuitTag;
  std::string category; // "synth" | "drum"
  int year = 1980;
  uint32_t accentColor = 0xFFE08B38u; // ARGB32
  bool supportsEnvImpact = true;
  std::vector<RevisionMeta> revisions;

  std::string fullBrandModel() const {
    return brand.empty() ? name : (brand + " · " + name);
  }
};

struct ModRouteUi {
  std::string id;
  std::string source; // "modWheel" | "velocity" | "macro1".."macro128"
  std::string target; // canonical param ID
  double min = 0.0;
  double max = 1.0;
  double depth = 0.0;
  bool bipolar = false;
};

struct MacroSlotUi {
  int id = 1;
  std::string name = "MACRO 1";
  double value = 0.0;
  bool visible = false;
  bool enabled = true;
  uint32_t color = 0xFF38BDF8u; // ARGB32 custom LED color
  std::string owner; // Empty iff available. Never derive from a new route target.
};

struct ModLfoUi {
  int id = 1;
  std::string name = "LFO 1";
  bool visible = false;
  bool enabled = true;
  double rate = 0.28;
  bool audioRate = false;
  bool sync = false;
  std::string shape = "sine"; // sine|tri|sawUp|sawDown|square|sh|smoothRnd|expDecay
  double depth = 1.0;
  double phaseOffset = 0.0;
  bool retrigger = false;
  bool bipolar = true;
  uint32_t color = 0xFF34D399u;
};

struct ModEnvUi {
  int id = 1;
  std::string name = "ENV 1";
  bool visible = false;
  bool enabled = true;
  std::string trigger = "midi"; // midi|follow|transient|pad|step
  double attack = 0.06;
  double decay = 0.34;
  double sustain = 0.35;
  double release = 0.28;
  double depth = 1.0;
  double sensitivity = 0.55;
  uint32_t color = 0xFFFBBF24u;
  double smoothing = 0.0;
};

struct ChannelUiState {
  std::string id;
  bool dspEnabled = true;
  bool outputEnabled = true;
  bool midiPin = false;
  bool solo = false;
  double gain = 0.35481338923357547; // -9.0 dB default headroom
  double pan = 0.0;
};

struct PresetEntry {
  std::string name;
  std::string category;
  std::string author;
  std::string filename; // non-empty for user .vgpreset files
  std::string packName; // non-empty when loaded from an external pack subfolder
  std::string relPath;  // relative path under Documents/VibeVolt/presets/
  bool isUser = false;
  std::string rawJson;  // JSON payload of preset object
  std::vector<uint8_t> tags; // colored preset-dot tag indices (0..7)
};

// Host abstraction so UI works identically in VST3, CLAP, Standalone, and Headless PNG Tester
class IHostBridge {
public:
  virtual ~IHostBridge() = default;

  virtual void sendDspMessage(const std::string& msgJson) = 0;
  // Structural edits must also reach a suspended processor (no audio blocks).
  virtual void sendModulationMessage(const std::string& msgJson) { sendDspMessage(msgJson); }
  virtual void sendParamEdit(uint32_t vstId, double normalizedValue) = 0;
  virtual void syncStateToHost(const std::string& stateJson) = 0;
  virtual void requestWindowResize(int logicalWidth, int logicalHeight) = 0;

  virtual bool supportsExternalInput() const { return false; }
  virtual bool supportsFxLoop() const { return false; }
  virtual std::shared_ptr<Dsp::UiTelemetry> getTelemetry() const { return nullptr; }
  virtual PresetManager* getPresetManager() const { return nullptr; }
};

class StudioModel {
public:
  static constexpr int NUM_CHANNELS = Dsp::UiTelemetry::NUM_CHANNELS;

  explicit StudioModel(IHostBridge* bridge = nullptr);

  void setHostBridge(IHostBridge* bridge);
  IHostBridge* bridge() const noexcept { return bridge_; }

  // Metadata queries
  const std::vector<InstrumentMeta>& instruments() const noexcept { return instruments_; }
  const InstrumentMeta* findInstrument(const std::string& id) const;
  int instrumentIndex(const std::string& id) const;
  const ParamInfo* findParam(const std::string& canonicalId) const;
  const ParamInfo* findParamByVstId(uint32_t vstId) const;
  const std::vector<ParamInfo>& allParams() const noexcept { return params_; }
  std::vector<const ParamInfo*> modulatableParamsFor(const std::string& instId) const;
  std::vector<const ParamInfo*> modulatableParamsAllGrouped(const std::string& activeInstId) const;

  // Presets (242 factory + Documents/VibeVolt/presets/<id>/*.vgpreset)
  void refreshUserPresets(const std::string& instId);
  void refreshAllUserPresets();
  const std::vector<PresetEntry>& presetsFor(const std::string& instId) const;
  int activePresetIndex(const std::string& instId) const;
  bool loadPreset(const std::string& instId, int presetIndex);
  bool loadPresetFromJson(const std::string& instId, const std::string& rawJson, int presetIndexToSet = -1);
  bool stepPreset(const std::string& instId, int delta);
  std::string serializePresetJson(const std::string& instId,
                                  const std::string& presetName,
                                  const std::string& category = "User") const;
  bool saveUserPreset(const std::string& instId,
                      const std::string& presetName,
                      const std::string& category = "User");
  bool deleteUserPreset(const std::string& instId, int presetIndex);
  bool exportCurrentPresetToFile(const std::string& instId) const;
  bool importPresetFromFile(const std::string& instId);

  // Preset color tags (colored preset dots). Effective tags are the preset's
  // own `tags` field, overridden by the user's persistent per-preset tag overrides.
  std::vector<uint8_t> effectivePresetTags(const std::string& instId, int presetIndex) const;
  void togglePresetTag(const std::string& instId, int presetIndex, int colorIdx);
  void setPresetTagOverrides(const std::unordered_map<std::string, std::vector<uint8_t>>& overrides);
  std::string presetTagOverridesJson() const;

  // RND mode: RND 2.0 (smart musical ranges) vs full random
  void setRndSmart(bool smart) noexcept { rndSmart_ = smart; }
  bool rndSmart() const noexcept { return rndSmart_; }

  // Full studio state JSON import/export (compatible 1:1 with vibevolt-studio-state v1)
  void resetToFactoryDefaults();
  bool importStateJson(const std::string& json);
  bool applyUndoRedoStateJson(const std::string& json);
  std::string exportStateJson() const;

  // Incoming updates from DAW host (NEVER echo back to host!)
  void applyHostParamNormalized(uint32_t vstId, double normVal);
  void applyHostTransport(double bpm, bool playing, bool valid);

  // Active instrument & workspace state
  const std::string& activeInstrumentId() const noexcept { return activeId_; }
  void setActiveInstrument(const std::string& id);

  // Instrument params
  double getNum(const std::string& instId, const std::string& key, double fallback = 0.0) const;
  bool getBool(const std::string& instId, const std::string& key, bool fallback = false) const;
  std::string getStr(const std::string& instId, const std::string& key, const std::string& fallback = {}) const;
  void setInstrumentParam(const std::string& instId, const std::string& key, const Dsp::ParamVal& val);
  void resetParamToDefault(const std::string& canonicalId);

  // Global & Channel FX params
  double getFxNum(const std::string& scopeId, const std::string& key, double fallback = 0.0) const;
  // External FX loop: at most one rack owns it (instrument id, "global" or "extin").
  const std::string& fxLoopRack() const noexcept { return fxLoopRack_; }
  int fxLoopPos() const noexcept { return fxLoopPos_; }
  void setFxLoop(const std::string& rack, int pos);
  double fxLoopMix() const noexcept { return fxLoopMix_; }
  void setFxLoopMix(double mix);
  bool getFxBool(const std::string& scopeId, const std::string& key, bool fallback = false) const;
  std::string getFxStr(const std::string& scopeId, const std::string& key, const std::string& fallback = {}) const;
  void setFxParam(const std::string& scopeId, const std::string& key, const Dsp::ParamVal& val); // scopeId = "global" or instId
  void resetFxScope(const std::string& scopeId);

  // Channels & Mixer (with true per-module DSP Power-Off / Memory Release!)
  const std::array<ChannelUiState, NUM_CHANNELS>& channels() const noexcept { return channels_; }
  const ChannelUiState& channel(const std::string& instId) const;
  void setChannelDspEnabled(const std::string& instId, bool enabled);
  bool syncChannelDspEnabledFromTelemetry(int chIdx, bool enabled);
  bool syncSeqPlayingFromTelemetry(const std::string& instId, bool livePlaying);
  bool syncModWheelFromTelemetry(double mw);
  void setChannelOutput(const std::string& instId, bool enabled);
  void setMidiPin(const std::string& id, bool enabled);
  void setChannelSolo(const std::string& instId, bool solo);
  void setChannelGain(const std::string& instId, double gain);
  void setChannelPan(const std::string& instId, double pan);
  void unmuteAllChannels();
  bool isInstrumentSequencerRunning(const std::string& instId) const;

  // Transport, BPM & REAL ENV
  double hostBpm() const noexcept { return hostBpm_; }
  bool hostPlaying() const noexcept { return hostPlaying_; }
  bool hasHostClock() const noexcept { return hasHostClock_; }
  void setManualBpm(double bpm);
  void syncAllBpmToActive(bool syncSteps = false);
  void toggleDawSyncAll();
  static int sequencerCount();
  int countDawSyncedInstruments() const;

  const Dsp::EnvironmentState& envImpact() const noexcept { return envImpact_; }
  void setEnvImpact(bool enabled, double tempC, double humidityPct);
  const Dsp::EnvironmentState& instEnvImpact(const std::string& instId) const;
  void setInstEnvImpact(const std::string& instId, bool enabled, double tempC, double humidityPct);
  bool instArtifactsEnabled(const std::string& instId) const;
  void setInstArtifactsEnabled(const std::string& instId, bool enabled);
  static double mixerGainToFaderPos(double gain) noexcept;
  static double faderPosToMixerGain(double pos) noexcept;

  // Notes, Wheels, Sequencers, Patchbay
  void noteOn(int midi, double velocity, const std::string& targetId = {});
  void noteOff(int midi, const std::string& targetId = {});
  void panicAllNotesOff();
  void stopInstrument(const std::string& instId);
  void setHostStopPanic(bool enabled);
  void setMasterTuningHz(double hz);
  void setPitchBendRange(double semitones, bool manual = false);
  void playAllSequencers(bool playing);
  bool isAnySequencerPlaying() const;
  void setSequencerRepeat(const std::string& instId, bool active, int lengthSteps, bool slip = false);
  void setPitchBend(double norm);
  void setModWheel(double norm);
  void setVelocity(double norm);
  void setModSourceEnabled(const std::string& source, bool enabled);
  bool isModSourceEnabled(const std::string& source) const;
  double modWheelValue() const noexcept { return modWheelVal_; }
  double velocityValue() const noexcept { return velocityVal_; }
  int velocityCurve() const noexcept { return velocityCurve_; }
  double velocityDeadMin() const noexcept { return velocityDeadMin_; }
  double velocityDeadMax() const noexcept { return velocityDeadMax_; }
  void setVelocityShape(int curve, double deadMin, double deadMax);

  // Drum & SH-LOL & MS-XX specialized state
  void triggerDrumPad(const std::string& instId, const std::string& voice, double vel = 1.0);
  uint32_t drumTaps(const std::string& voice) const { const auto it = drumTaps_.find(voice); return it == drumTaps_.end() ? 0u : it->second; }
  std::unordered_map<std::string, uint32_t> drumTaps_;  // uderzenia z okna, dla błysku padów
  bool getDrumStep(const std::string& instId, const std::string& voice, int step) const;
  void setDrumStep(const std::string& instId, const std::string& voice, int step, bool on);
  bool getDrumAccent(const std::string& instId, int step) const;
  void setDrumAccent(const std::string& instId, int step, bool on);
  void clearDrumVoicePattern(const std::string& instId, const std::string& voice, bool accent);
  void clearDrumAllPatterns(const std::string& instId);
  void applyVdsVTomFill();

  // B5 + B6: Saved Sequence Snapshots (A/B/C/D) & Minimal Pattern Chain
  struct SequencePadCard {
    std::string padId;
    std::string name;
    int midiNote = 36;
    bool isMetal = false;
  };
  struct SavedSequenceSlot {
    int version = 1;
    bool populated = false;
    std::string label;
    std::unordered_map<std::string, std::array<bool, 16>> drumPattern;
    std::array<bool, 16> drumAccents{};
    Dsp::AcidPattern v303Steps{};
    std::array<int, 16> shlolNotes{};
    std::vector<SequencePadCard> vdsvPadCards;
  };
  struct PatternChainState {
    bool enabled = false;
    std::array<int, 4> repeatCounts = {1, 1, 0, 0}; // 0=skip, 1..8 bars per slot A..D
    int activeSlot = 0;                             // 0..3 (A..D)
    int barsPlayedInSlot = 0;
    int lastObservedStep = -1;
  };
  const std::array<SavedSequenceSlot, 4>& sequenceSlots(const std::string& instId) const;
  const PatternChainState& patternChain(const std::string& instId) const;
  void saveSequenceSlot(const std::string& instId, int slotIdx);
  void autoSaveActiveSequenceSlot(const std::string& instId);
  void selectSequenceSlot(const std::string& instId, int slotIdx);
  bool loadSequenceSlot(const std::string& instId, int slotIdx);
  void clearSequenceSlot(const std::string& instId, int slotIdx);
  void swapSequenceSlots(const std::string& instId, int slotA, int slotB);
  void copySequenceSlot(const std::string& instId, int fromIdx, int toIdx);
  void toggleSequenceSlotInChain(const std::string& instId, int slotIdx);
  void setPatternChainEnabled(const std::string& instId, bool enabled);
  void setPatternChainSlotBars(const std::string& instId, int slotIdx, int bars);
  void syncPatternChainToDsp(const std::string& instId);
  bool syncActivePatternSlotFromTelemetry(const std::string& instId, int liveSlot);
  void advancePatternChainFromStep(const std::string& instId, int liveStep);

  // Per-instrument MOD visibility & exclusive slot allocation helpers (preventing cross-instrument collisions)
  bool isMacroRelevantToInstrument(int macroId, const std::string& instId) const;
  bool isLfoRelevantToInstrument(int lfoId, const std::string& instId) const;
  bool isEnvRelevantToInstrument(int envId, const std::string& instId) const;
  int addNextVisibleMacroForInstrument(const std::string& instId);
  int addNextVisibleLfoForInstrument(const std::string& instId);
  int addNextVisibleEnvForInstrument(const std::string& instId);

  struct VdsVPadUiInfo {
    std::string id;
    std::string name;
    uint32_t color = 0xFFFFBE0Bu;
    bool active = true;
    bool isMetal = false;
    int midiNote = 36;
    bool extOn = false;
    std::string choke = "off";
  };
  std::vector<VdsVPadUiInfo> vdsvActivePads() const;
  VdsVPadUiInfo vdsvPadInfo(const std::string& padId) const;
  std::string addVdsVPadClone(const std::string& sourcePadId);
  std::string addVdsVPadFromTemplate(const std::string& tmplId);
  bool removeVdsVPad(const std::string& padId);
  void setVdsVPadMidiNote(const std::string& padId, int midiNote);
  void setVdsVPadMeta(const std::string& padId, const std::string* name, const uint32_t* color, const bool* isMetal);
  void resetVdsVPadExtended(const std::string& padId);
  void reorderVdsVPad(const std::string& srcPadId, const std::string& dstPadId);
  void resetVdsVPadOrder();
  void resetVunoExtended();

  const Dsp::AcidPattern& acidSteps() const { return acidSteps_; }
  void setAcidSteps(const Dsp::AcidPattern& steps);
  const std::array<int, 16>& shlolNotes() const noexcept { return shlolNotes_; }
  void setShLolStepNote(int step, int midi);
  void setShLolNotes(const std::array<int, 16>& notes);
  void clearShLolSequence();

  const std::vector<Dsp::Mvs20PatchCable>& mvs20Cables() const noexcept { return mvs20Cables_; }
  void setMvs20Cables(const std::vector<Dsp::Mvs20PatchCable>& cables);

  // MOD Engine (Macros 1..128, Global LFO 1..16, Global ENV 1..16, Card Order & Mod Routes)
  static constexpr int MAX_MACROS = MacroSlots::capacity;
  static constexpr int MAX_MOD_LFOS = 16;
  static constexpr int MAX_MOD_ENVS = 16;
  const std::array<MacroSlotUi, MAX_MACROS>& macros() const noexcept { return macros_; }
  const std::array<ModLfoUi, MAX_MOD_LFOS>& modLfos() const noexcept { return modLfos_; }
  const std::array<ModEnvUi, MAX_MOD_ENVS>& modEnvs() const noexcept { return modEnvs_; }
  const std::vector<ModRouteUi>& modRoutes() const noexcept { return modRoutes_; }
  const std::vector<std::string>& modCardOrder() const noexcept { return modCardOrder_; }
  void reorderModCard(const std::string& srcId, const std::string& dstId);
  static uint32_t defaultMacroColor(int macroId) noexcept;
  static uint32_t defaultLfoColor(int lfoId) noexcept;
  static uint32_t defaultEnvColor(int envId) noexcept;
  double liveModSourceValue(const std::string& source) const;
  void setMacroValue(int macroId, double norm);
  void setMacroEnabled(int macroId, bool enabled);
  void setMacroColor(int macroId, uint32_t argb);
  void randomizeMacroColor(int macroId);
  void renameMacro(int macroId, const std::string& name);
  void renameModSource(const std::string& sourceId, const std::string& name);
  int addNextVisibleMacro();
  int occupiedMacros() const;
  bool macroCapacityError() const { return macroCapacityError_; }
  void clearMacroError() { macroCapacityError_ = false; }
  void removeMacroSlot(int macroId, bool globalDelete = false);
  int addNextVisibleLfo();
  void removeModLfo(int lfoId, bool globalDelete = false);
  void updateModLfo(const ModLfoUi& updated);
  int addNextVisibleEnv();
  void removeModEnv(int envId, bool globalDelete = false);
  void updateModEnv(const ModEnvUi& updated);
  void addModRoute(const std::string& source, const std::string& targetCanonicalId);
  void updateModRoute(const std::string& routeId, double minV, double maxV, double depth, bool bipolar);
  void setModRouteTarget(const std::string& routeId, const std::string& newTarget);
  void removeModRoute(const std::string& routeId);
  // Copies or moves every destination of one macro onto another macro or the mod wheel.
  void transferModRoutes(const std::string& fromMacro, const std::string& to, bool move);

  struct ModVisualRange {
    bool active = false;
    double baseNorm = 0.0;
    double minNorm = 0.0;
    double maxNorm = 0.0;
    double currentNorm = 0.0;
    std::array<uint32_t, 8> sourceColors{};
    int sourceCount = 0;
  };
  ModVisualRange getModVisualFor(const std::string& canonicalId) const;

  // Normalization & formatting helpers
  static double normalize(const ParamInfo& p, const Dsp::ParamVal& raw);
  static Dsp::ParamVal denormalize(const ParamInfo& p, double norm);
  std::string formatParamValue(const std::string& canonicalId, double rawVal) const;
  double getCanonicalNormalized(const std::string& canonicalId) const;
  void setCanonicalNormalized(const std::string& canonicalId, double norm);
  void randomizeCanonical(const std::string& canonicalId);
  void randomizeInstrumentSafe(const std::string& instId);

  // Sync callback when state changes (triggers UI repaint)
  void setOnStateChanged(std::function<void()> cb) { onStateChanged_ = std::move(cb); }

private:
  void loadEmbeddedCatalog();
  void pushModRoutesToDsp();
  void emitVstParamEditIfMapped(const std::string& canonicalId, const Dsp::ParamVal& rawVal);
  void notifyChanged();
  void syncStateToHostNow();

  IHostBridge* bridge_ = nullptr;
  std::function<void()> onStateChanged_;

  std::vector<InstrumentMeta> instruments_;
  std::unordered_map<std::string, int> instIndexById_;

  std::vector<ParamInfo> params_;
  std::unordered_map<std::string, size_t> paramIdxByCanonical_;
  std::unordered_map<uint32_t, size_t> paramIdxByVstId_;

  std::unordered_map<std::string, std::vector<PresetEntry>> factoryPresets_;
  std::unordered_map<std::string, std::vector<PresetEntry>> combinedPresets_;
  std::unordered_map<std::string, int> activePresetIdx_;
  std::unordered_map<std::string, std::vector<uint8_t>> presetTagOverrides_; // key = instId + "|" + presetName
  bool rndSmart_ = true; // RND 2.0 (smart) vs full random
  std::unordered_map<std::string, double> qolValues_;
  std::function<void(int)> themeCycleCb_;

public:
  void setThemeCycleCallback(std::function<void(int)> cb) { themeCycleCb_ = std::move(cb); }
  void cycleTheme(int delta) { if (themeCycleCb_) themeCycleCb_(delta); }

private:

  std::string fxLoopRack_;
  int fxLoopPos_ = 2;
  double fxLoopMix_ = 1.0;
  std::string activeId_ = "vuno106";
  double hostBpm_ = 120.0;
  bool hostPlaying_ = false;
  bool hasHostClock_ = false;
  Dsp::EnvironmentState envImpact_{};
  std::unordered_map<std::string, Dsp::EnvironmentState> instEnvImpact_;
  std::unordered_map<std::string, bool> instArtifacts_;

  std::unordered_map<std::string, Dsp::ParamMap> instParams_;
  Dsp::ParamMap globalFx_;
  std::unordered_map<std::string, Dsp::ParamMap> channelFx_;
  std::array<ChannelUiState, NUM_CHANNELS> channels_;
  ChannelUiState extChannel_{"extin", true, true, false, false, 1.0, 0.0};

  std::vector<Dsp::Mvs20PatchCable> mvs20Cables_;
  Dsp::AcidPattern acidSteps_ = Dsp::silverSteps;
  void sendAcidSteps();
  std::array<int, 16> shlolNotes_{36, 48, 36, 43, 48, 39, 43, 48, 36, 48, 46, 43, 39, 43, 41, 39};
  std::unordered_map<std::string, std::unordered_map<std::string, std::array<bool, 16>>> drumPatterns_;
  std::unordered_map<std::string, std::array<bool, 16>> drumAccents_;
  std::unordered_map<std::string, std::array<SavedSequenceSlot, 4>> sequenceSlots_;
  std::unordered_map<std::string, PatternChainState> patternChains_;
  std::vector<std::string> vdsvPadOrder_{
      "bd", "sd", "lt", "mt", "ht", "hh", "cy",
      "p8", "p9", "p10", "p11", "p12", "p13", "p14", "p15", "p16"};

  double modWheelVal_ = 0.0;
  bool modWheelEnabled_ = true;
  double velocityVal_ = 0.88;
  bool velocityEnabled_ = true;
  int velocityCurve_ = 0;       // 0=LIN, 1=SOFT, 2=HARD, 3=S-CRV, 4=DEEP
  double velocityDeadMin_ = 0.0; // Bottom dead-zone [0.0..0.95]
  double velocityDeadMax_ = 1.0; // Top dead-zone [0.05..1.0]
  std::array<MacroSlotUi, MAX_MACROS> macros_;
  std::array<ModLfoUi, MAX_MOD_LFOS> modLfos_;
  std::array<ModEnvUi, MAX_MOD_ENVS> modEnvs_;
  std::vector<std::string> modCardOrder_;
  MacroSlots::Plan macroPlan(const std::string& replacing = {}) const;
  bool macroCapacityError_ = false;
  std::unordered_map<std::string, uint32_t> userAddedLfosByInst_;
  std::unordered_map<std::string, uint32_t> userAddedEnvsByInst_;
  std::vector<ModRouteUi> modRoutes_;
  uint64_t nextRouteSeq_ = 1;
};

} // namespace VibeVolt::Ui
