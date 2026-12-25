#pragma once

#include "PresetManager.h"
#include "VibeVoltUIDs.h"
#include "dsp/UiTelemetry.h"

#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstnoteexpression.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace VibeVolt {

// Internal non-automatable VST3 parameter IDs reserved strictly for IMidiMapping
// (Pitch Bend, CC#1 Mod Wheel, and MIDI RPN 00/00 Pitch Bend Range CC 101/100/6).
// Preserves all 1500 existing automation parameter IDs untouched.
inline constexpr Steinberg::Vst::ParamID kInternalPitchBendParamId    = 0x7F000001u;
inline constexpr Steinberg::Vst::ParamID kInternalModWheelParamId     = 0x7F000002u;
inline constexpr Steinberg::Vst::ParamID kInternalRpnMsbParamId       = 0x7F000003u;
inline constexpr Steinberg::Vst::ParamID kInternalRpnLsbParamId       = 0x7F000004u;
inline constexpr Steinberg::Vst::ParamID kInternalDataEntryMsbParamId = 0x7F000005u;

namespace Dsp {
class NativeDspHost;
}

class VibeVoltEditor;

class VibeVoltProcessor final : public Steinberg::Vst::AudioEffect {
public:
  VibeVoltProcessor();
  ~VibeVoltProcessor() override;

  static Steinberg::FUnknown* createInstance(void*) {
    return static_cast<Steinberg::Vst::IAudioProcessor*>(new VibeVoltProcessor());
  }

  Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
  Steinberg::tresult PLUGIN_API terminate() override;
  Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) override;
  Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& newSetup) override;
  Steinberg::tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement* inputs,
                                                   Steinberg::int32 numIns,
                                                   Steinberg::Vst::SpeakerArrangement* outputs,
                                                   Steinberg::int32 numOuts) override;
  Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) override;
  Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) override;
  Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) override;

private:
  void initNativeDsp();
  void destroyNativeDsp();
  void sendTelemetryLinkToController();
  std::string exportStateFromDsp();
  void importStateIntoDsp(const std::string& json);

  PresetManager paths_;
  std::unique_ptr<Dsp::NativeDspHost> dsp_;
  uint64_t telemetryToken_ = 0;
  double sampleRate_ = 48000.0;
  std::mutex dspMutex_;
  std::mutex msgMutex_;
  std::mutex stateMutex_;
  std::vector<std::string> pendingUiMessages_;
  std::string cachedStateJson_;
  double lastHostTempo_ = 120.0;
  bool hasHostTempo_ = false;
  bool lastHostPlaying_ = false;
  int rpnMsb_ = 127;
  int rpnLsb_ = 127;
  double expectedHostPpq_ = 0.0;
  bool hasExpectedPpq_ = false;
  uint32_t transportResyncFrames_ = 0;
  std::vector<Steinberg::Vst::Event> sortedEventsBuf_;
};

class VibeVoltController final : public Steinberg::Vst::EditController,
                                 public Steinberg::Vst::IMidiMapping {
public:
  VibeVoltController();
  ~VibeVoltController() override = default;

  static Steinberg::FUnknown* createInstance(void*) {
    return static_cast<Steinberg::Vst::IEditController*>(new VibeVoltController());
  }

  OBJ_METHODS(VibeVoltController, Steinberg::Vst::EditController)
  DEFINE_INTERFACES
    DEF_INTERFACE(Steinberg::Vst::IMidiMapping)
  END_DEFINE_INTERFACES(Steinberg::Vst::EditController)
  DELEGATE_REFCOUNT(Steinberg::Vst::EditController)

  Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) override;
  Steinberg::tresult PLUGIN_API terminate() override;
  Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream* state) override;
  Steinberg::tresult PLUGIN_API setParamNormalized(Steinberg::Vst::ParamID tag,
                                                   Steinberg::Vst::ParamValue value) override;
  Steinberg::tresult PLUGIN_API getMidiControllerAssignment(
      Steinberg::int32 busIndex,
      Steinberg::int16 channel,
      Steinberg::Vst::CtrlNumber midiControllerNumber,
      Steinberg::Vst::ParamID& id) override;
  Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) override;
  Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) override;
  void PLUGIN_API editorDestroyed(Steinberg::Vst::EditorView* editor) override;

  void forwardDspMessage(const std::string& msgJson, bool modulation = false);
  void forwardUiParamEdit(Steinberg::Vst::ParamID vstId, double normalizedValue);
  void updateCachedStateFromUi(const std::string& stateJson);
  const std::string& getCachedStateJson() const { return cachedStateJson_; }
  bool hasHostTempo() const { return hasHostTempo_; }
  double getHostTempo() const { return hostTempo_; }
  bool isHostPlaying() const { return hostPlaying_; }
  std::shared_ptr<Dsp::UiTelemetry> getTelemetry() const { return telemetry_; }
  PresetManager& presetManager() { return presetManager_; }

private:
  void requestTelemetryFromProcessor();

  PresetManager presetManager_;
  VibeVoltEditor* activeEditor_ = nullptr;
  std::shared_ptr<Dsp::UiTelemetry> telemetry_;
  std::string cachedStateJson_;
  bool editingFromUi_ = false;
  double hostTempo_ = 120.0;
  bool hasHostTempo_ = false;
  bool hostPlaying_ = false;
  Steinberg::Vst::ParamID modWheelParamId_ = kInternalModWheelParamId;
};

} // namespace VibeVolt
