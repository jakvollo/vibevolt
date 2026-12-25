#pragma once
#include "SynthV303.h"
#include "../MacroSlots.h"

#include "DspCommon.h"
#include "CircuitArtifacts.h"
#include "Drums.h"
#include "MasterFxRack.h"
#include "SynthsPart1.h"
#include "SynthsPart2.h"
#include "SynthsPart3.h"
#include "UiTelemetry.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace VibeVolt::Dsp {

struct ParamDef {
  uint32_t vstId = 0;
  std::string canonicalId;
  std::string scope;        // "instrument" | "globalFx" | "channelFx" | "mixer" | "studio" | "env"
  std::string instrumentId; // optional
  std::string key;
  std::string kind;         // "float" | "int" | "bool" | "enum"
  double min = 0.0;
  double max = 1.0;
  double step = 0.0;
  double defaultNormalized = 0.0;
  ParamVal defaultValue;
  std::vector<std::string> options;
};

struct MacroSlotState {
  int id = 1;
  std::string name = "MACRO 1";
  double value = 0.0;
  bool visible = false;
  bool enabled = true;
  std::string owner;
  uint32_t color = 0;
};

enum class ModLfoShape : uint8_t {
  Sine = 0,
  Tri,
  SawUp,
  SawDown,
  Square,
  SampleHold,
  SmoothRnd,
  ExpDecay,
  Step8,
  Bounce,
  Tresillo,
  Euclid5
};

struct ModLfoState {
  int id = 1;
  std::string name = "LFO 1";
  bool visible = false;
  bool enabled = true;
  double rate = 0.28;       // 0..1 (0.05..20 Hz normal, or 0.5..240 Hz audioRate AM/tremolo)
  bool audioRate = false;
  bool sync = false;
  ModLfoShape shape = ModLfoShape::Sine;
  double depth = 1.0;       // 0..1 overall output scale
  double phaseOffset = 0.0; // 0..1
  bool retrigger = false;
  bool bipolar = true;
  // Runtime RT state
  double phase = 0.0;
  double shVal = 0.5;
  double shPrev = 0.5;
  double outVal = 0.5;      // 0..1 normalized output
  uint32_t rng = 0x12345678u;
};

enum class ModEnvTrigger : uint8_t {
  Midi = 0,
  Follow,
  Transient,
  Pad,
  Step,
  ExternalFollow
};

struct ModEnvState {
  int id = 1;
  std::string name = "ENV 1";
  bool visible = false;
  bool enabled = true;
  ModEnvTrigger trigger = ModEnvTrigger::Midi;
  double attack = 0.06;      // 0..1 -> 1ms..2.5s
  double decay = 0.34;       // 0..1 -> 5ms..4.0s
  double sustain = 0.35;     // 0..1
  double release = 0.28;     // 0..1 -> 5ms..4.0s
  double depth = 1.0;        // 0..1 overall scale
  double sensitivity = 0.55; // 0..1 for Follow / Transient
  // Runtime RT state
  AnalogEnvelope env{};
  double followLevel = 0.0;
  double smoothing = 0.0;
  bool transientArmed = true;
  double fastEnv = 0.0;
  double slowEnv = 0.0;
  int trigHoldFrames = 0;
  double outVal = 0.0; // 0..1 normalized output
};

struct ModRoute {
  std::string id;
  std::string source; // "modWheel" | "velocity" | "macro1".."macro128" | "lfo1".."lfo16" | "env1".."env16"
  std::string target; // canonical param ID OR "mod.lfo1.rate" | "mod.lfo1.depth" | "mod.env1.depth" ...
  double min = 0.0;
  double max = 1.0;
  double depth = 0.0;
  bool bipolar = false;
};

class NativeDspHost {
public:
  static constexpr int NUM_CHANNELS = 17;
  static constexpr int NUM_BUSES = 18; // Bus 0 = Main Mix, Bus 1..17 = Individual stems
  static constexpr int MAX_MACROS = MacroSlots::capacity;
  static constexpr int MAX_MOD_LFOS = 16;
  static constexpr int MAX_MOD_ENVS = 16;
  static constexpr int SRC_IDX_MW = 0;
  static constexpr int SRC_IDX_VEL = 1;
  static constexpr int SRC_IDX_MACRO_BASE = 2;
  static constexpr int SRC_IDX_LFO_BASE = SRC_IDX_MACRO_BASE + MAX_MACROS;
  static constexpr int SRC_IDX_ENV_BASE = SRC_IDX_LFO_BASE + MAX_MOD_LFOS;
  static constexpr int MAX_MOD_SOURCES = SRC_IDX_ENV_BASE + MAX_MOD_ENVS;

  NativeDspHost();
  ~NativeDspHost() = default;

  void loadParamMapJson(const std::string& rawJson);
  void initDefaultPresets();

  void setHostTransport(double bpm, bool playing, bool hasPpq, double ppq, bool hasHostClock);
  void noteOn(int midi, double velocity, const std::string& targetId = {});
  void noteOff(int midi, const std::string& targetId = {});
  void allNotesOff(const std::string& targetId = {});
  void pitchBend(double norm, const std::string& targetId = {});
  void pitchBendSemitones(double semitones, const std::string& targetId = {});
  // The range the DAW announces (RPN 0) wins over the one saved in the plugin settings.
  // `manual` marks an explicit click in the settings, which takes over until the DAW announces again.
  void setPitchBendRange(double semitones, bool manual = false);
  void setDawPitchBendRange(double semitones);
  double pitchBendRange() const noexcept { return pitchBendRangeSemitones_; }
  void modWheel(double norm, const std::string& targetId = {});
  void setVelocity(double value);
  void setMacro(int index, double value, const std::string* name = nullptr,
                const bool* visible = nullptr, const bool* enabled = nullptr);
  void setModSourceEnabled(const std::string& source, bool enabled);

  bool setParamByVstId(uint32_t vstId, double normValue);
  void handleMessageJson(const std::string& json);

  std::string exportStateJson() const;
  bool importStateJson(const std::string& json);

  // Renders Main Mix (bus 0) + individual active stems (bus 1..17).
  // busL[b] / busR[b] may be null for disabled/unconnected buses.
  // Returns 18-bit activeBusMask (bit b == 1 means bus b has active non-silent audio).
  // Borrowed stereo sidechain for one render call. Null lanes are silent.
  // FX loop buffers for one render call; all null while no Bridge loop pair is connected.
  struct LoopIo {
    float* sendL = nullptr;
    float* sendR = nullptr;
    const float* retL = nullptr;
    const float* retR = nullptr;
  };
  struct ExternalInput {
    const float* left;
    const float* right;
    bool busActive; // active stereo bus can have two silent lanes
    LoopIo loop{};
    ExternalInput slice(int offset) const noexcept {
      LoopIo io = loop;
      if (io.sendL) { io.sendL += offset; io.sendR += offset; io.retL += offset; io.retR += offset; }
      return {left ? left + offset : nullptr, right ? right + offset : nullptr, busActive, io};
    }
  };
  uint32_t processMultiBus(float* const* busL, float* const* busR, int numBuses, int numSamples, double sampleRate, ExternalInput ext = {});

  double getHostBpm() const noexcept { return hostBpm_; }
  const std::string& getActiveId() const noexcept { return activeId_; }
  void setHostStopPanic(bool enabled) noexcept { hostStopPanic_ = enabled; }
  bool hostStopPanic() const noexcept { return hostStopPanic_; }
  std::shared_ptr<UiTelemetry> telemetry() const noexcept { return telemetry_; }

private:
  struct ChannelSlot {
    std::string id;
    int busIndex = 1;
    bool dspEnabled = true;
    bool outputEnabled = true;
    bool midiPin = false;
    bool solo = false;
    double gain = kInternalHeadroomTrim; // -9.0 dB default headroom
    double pan = 0.0;
    double baseGain = kInternalHeadroomTrim;
    double basePan = 0.0;
    double peakL = 0.0;
    double peakR = 0.0;
    bool seqActive = false;
    int lastSeqStep = -1;
    int awakeFrames = 0;
    int uiActiveHoldFrames = 0;
    EnvironmentState envImpact{}; // Per-synth REAL ENV (default enabled = false -> 0.0 drift)
    CircuitArtifactsState artifacts{}; // Per-synth parasitic circuit artifacts (OFF by default)
    // MIDI note range is fixed. A chord played on many pinned synths must
    // never allocate per note in the audio callback.
    struct HeldNotes {
      uint64_t bits[2]{};
      void clear() noexcept { bits[0] = bits[1] = 0; }
      bool empty() const noexcept { return (bits[0] | bits[1]) == 0; }
      void insert(int note) noexcept {
        if (unsigned(note) < 128) bits[note >> 6] |= 1ULL << (note & 63);
      }
      int erase(int note) noexcept {
        if (unsigned(note) >= 128) return 0;
        auto& word = bits[note >> 6];
        const auto mask = 1ULL << (note & 63);
        const bool held = (word & mask) != 0;
        word &= ~mask;
        return held ? 1 : 0;
      }
    } heldNotes;
    MasterFxRack fx;
    ParamMap paramMirror;
    ParamMap channelFxMirror;
    SynthInstrument* synth = nullptr;
    DrumInstrument* drum = nullptr;
  };

  static bool isClockInstrument(const std::string& id) noexcept;
  static int getSourceCacheIdx(const std::string& source) noexcept;
  static double normalizeParamValue(const ParamDef& def, const ParamVal& raw);
  static ParamVal denormalizeParamValue(const ParamDef& def, double norm);
  static ModLfoShape parseLfoShape(const std::string& s) noexcept;
  static std::string lfoShapeToString(ModLfoShape s);
  static ModEnvTrigger parseEnvTrigger(const std::string& s) noexcept;
  static std::string envTriggerToString(ModEnvTrigger t);

  ChannelSlot* findChannel(const std::string& id);
  const ChannelSlot* findChannel(const std::string& id) const;
  bool isModSourceEnabled(const std::string& source) const noexcept;
  double getModSourceValue(const std::string& source) const noexcept;
  double computeModulatedNumericValue(double baseVal, double pMin, double pMax, double step,
                                      const std::string& targetId) const noexcept;
  double computeModulatedModParam(double baseVal, const std::string& targetId) const noexcept;

  void setChannelDspEnabled(ChannelSlot& ch, bool enabled);
  void clearDrumMachinePattern(ChannelSlot& ch);
  void wakeChannel(ChannelSlot& ch, int frames);
  bool checkContinuousDrone(const ChannelSlot& ch) const noexcept;
  void propagateEnvironment();
  void propagateEnvironmentForChannel(ChannelSlot& ch);
  void propagateSyncBpm(double bpm);
  void setInstrumentBpmDirect(ChannelSlot& ch, double bpm);
  static double circularStepDistance(int aStep, double aFrac, int bStep, double bFrac) noexcept;
  bool getClockPos(const ChannelSlot& ch, double sr, SequencerClockPosition& out) const;
  void alignClockPos(ChannelSlot& ch, int step, double frac, double sr);
  void alignSyncedToReference(ChannelSlot& ch, const std::string& refId = {});
  void applyDawBpmToSynced(double bpm, bool hasPpq, double ppq, bool playing);
  void applyVelocityForNoteOn(double velocity);
  void triggerModEnvs(ModEnvTrigger trigKind, double vel = 1.0);
  void releaseModEnvs(ModEnvTrigger trigKind);
  void retriggerModLfos();
  void processDynamicModulators(int numSamples, double sampleRate, double audioRms, double audioPeak);
  void rebuildModCaches(const std::unordered_set<std::string>& prevTargets);
  void syncVoiceAmpVelModForChannel(ChannelSlot& ch);
  void syncVoiceAmpVelModAll();
  void applyPatternChainMirrorToChannel(ChannelSlot& ch);
  void applyEffectiveValueForTarget(const std::string& targetId);
  void setInstrumentParamInternal(ChannelSlot& ch, const std::string& key, const ParamVal& value);
  void syncHeldNotesTelemetry() noexcept;

  struct PatternChainMirror {
    bool enabled = false;
    int activeSlot = 0;
    std::array<bool, 4> populated{true, false, false, false};
    std::array<int, 4> repeatCounts{1, 0, 0, 0};
    std::array<std::array<int, 16>, 4> melodicSlots{};
    std::array<std::unordered_map<std::string, std::array<bool, 16>>, 4> drumSlots{};
    std::array<std::array<bool, 16>, 4> drumAccentSlots{};
  };

  // Owned instruments
  std::unique_ptr<ModelVSynth> modelv_;
  std::unique_ptr<Vp8000Synth> vp8000_;
  std::unique_ptr<Mvs20Synth> mvs20_;
  std::unique_ptr<Profit5Synth> profit5_;
  std::unique_ptr<Vuno106Synth> vuno106_;
  std::unique_ptr<OvXaSynth> ovxa_;
  std::unique_ptr<ShLolSynth> shlol_;
  std::unique_ptr<Xd7Synth> xd7_;
  std::unique_ptr<Carp2600Synth> carp2600_;
  std::unique_ptr<XpandaSynth> xpanda_;
  std::unique_ptr<D808DrumMachine> d808_;
  std::unique_ptr<D909DrumMachine> d909_;
  std::unique_ptr<LeanDrumMachine> leandrum_;
  std::unique_ptr<VdsVDrumMachine> vdsv_;
  std::unique_ptr<StrinaVSynth> strina_;
  std::unique_ptr<West259Synth> wc259_;
  std::unique_ptr<V303Synth> acid_;
  AcidPattern acidMirror_ = silverSteps;

  std::array<ChannelSlot, NUM_CHANNELS> channels_;
  std::unordered_map<std::string, int> channelIndexById_;

  MasterFxRack extFx_;
  ParamMap extFxMirror_ = externalFxDefaults();
  bool extOutputEnabled_ = true;
  bool extSolo_ = false;
  // Which rack owns the FX loop ("", instrument id, "global", "extin") and before which stage.
  std::string fxLoopRack_;
  int fxLoopPos_ = 2;
  double fxLoopMix_ = 1.0;
  double extGain_ = 1.0;
  double extBaseGain_ = 1.0;
  double extPan_ = 0.0;
  double extBasePan_ = 0.0;
  MasterFxRack globalFx_;
  ParamMap globalFxMirror_;

  EnvironmentState envImpact_{}; // Legacy fallback mirror
  std::string activeId_ = "modelv";
  double hostBpm_ = 120.0;
  bool hasHostClock_ = false;
  bool hostPlaying_ = false;
  bool hostStopPanic_ = true;
  double lastHostPpq_ = 0.0;
  double lastSampleRate_ = 48000.0;

  std::vector<Mvs20PatchCable> mvs20CablesMirror_;
  std::array<int, 16> shlolNotesMirror_{36, 48, 36, 43, 48, 39, 43, 48, 36, 48, 46, 43, 39, 43, 41, 39};
  std::unordered_map<std::string, std::unordered_map<std::string, std::array<bool, 16>>> drumPatternsMirror_;
  std::unordered_map<std::string, std::array<bool, 16>> drumAccentsMirror_;
  std::unordered_map<std::string, PatternChainMirror> patternChainMirrors_;

  double modWheelVal_ = 0.0;
  double pitchBendVal_ = 0.0;
  double pitchBendRangeSemitones_ = 2.0;  // the one in use
  double userPitchBendRange_ = 2.0;
  double dawPitchBendRange_ = 0.0;         // 0 = the DAW has not announced one
  bool modWheelEnabled_ = true;
  double velocityVal_ = 0.88;
  double velocityRaw_ = 0.88;
  bool velocityEnabled_ = true;
  int velocityCurve_ = 0;       // 0=LIN, 1=SOFT, 2=HARD, 3=S-CRV, 4=DEEP
  double velocityDeadMin_ = 0.0; // Bottom dead-zone [0.0..0.95]
  double velocityDeadMax_ = 1.0; // Top dead-zone [0.05..1.0]
  std::array<double, MAX_MACROS> macroValues_{};
  std::array<MacroSlotState, MAX_MACROS> macroStates_{};
  std::array<ModLfoState, MAX_MOD_LFOS> modLfos_{};
  std::array<ModEnvState, MAX_MOD_ENVS> modEnvs_{};
  bool hasDynamicModRoutes_ = false;
  bool hasAudioRateModLfo_ = false;
  double lastExternalRms_ = 0.0;
  double lastBlockAudioRms_ = 0.0;
  double lastBlockAudioPeak_ = 0.0;
  std::vector<ModRoute> modRoutes_;
  std::unordered_set<std::string> modulatedTargets_;
  std::array<std::vector<std::string>, MAX_MOD_SOURCES> sourceTargetCache_{};
  std::vector<std::string> dynamicModTargets_;

  std::unordered_map<uint32_t, ParamDef> paramByVstId_;
  std::unordered_map<std::string, uint32_t> vstIdByCanonical_;
  std::unordered_map<uint32_t, double> normalizedCache_;

  uint32_t stemDirtyMask_ = 0x7fffu;
  std::vector<float> mixL_;
  std::vector<float> mixR_;
  std::vector<float> chL_;
  std::vector<float> chR_;

  std::shared_ptr<UiTelemetry> telemetry_;
  double masterPeakL_ = 0.0;
  double masterPeakR_ = 0.0;
  uint32_t scopeDecimCounter_ = 0;
};

} // namespace VibeVolt::Dsp
