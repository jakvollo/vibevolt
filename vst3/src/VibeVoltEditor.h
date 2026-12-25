#pragma once

#include "PresetManager.h"
#include "ui/UiApp.h"
#include "public.sdk/source/vst/vsteditcontroller.h"

#include <memory>
#include <string>

namespace VibeVolt {

class VibeVoltController;

class VibeVoltEditor final : public Steinberg::Vst::EditorView {
public:
  explicit VibeVoltEditor(VibeVoltController* controller, PresetManager* presets);
  ~VibeVoltEditor() override;

  Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString type) override;
  Steinberg::tresult PLUGIN_API attached(void* parent, Steinberg::FIDString type) override;
  Steinberg::tresult PLUGIN_API removed() override;
  Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect* newSize) override;
  Steinberg::tresult PLUGIN_API canResize() override { return Steinberg::kResultTrue; }
  Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* rect) override;

  void pushStudioStateToUi(const std::string& stateJson);
  void pushHostParamToUi(Steinberg::Vst::ParamID vstId, double normalizedValue);
  void pushHostTempoToUi(double bpm, bool playing, bool valid);
  void requestResizeFromUi(int logicalW, int logicalH);
  void detachController();

private:
  struct Impl;
  std::shared_ptr<Impl> impl_;
  std::unique_ptr<Ui::IHostBridge> hostBridge_;
  std::unique_ptr<Ui::UiApp> uiApp_;
  PresetManager* presets_ = nullptr;
};

} // namespace VibeVolt
