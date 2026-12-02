#if !defined(_WIN32)

#include "VibeVoltEditor.h"
#include "VibeVoltPlugin.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace VibeVolt {

struct VibeVoltEditor::Impl {};

VibeVoltEditor::VibeVoltEditor(VibeVoltController* controller, PresetManager* presets)
    : EditorView(controller), impl_(std::make_shared<Impl>()), presets_(presets) {
  rect = Steinberg::ViewRect(0, 0, static_cast<Steinberg::int32>(Ui::kDesignW),
                             static_cast<Steinberg::int32>(Ui::kDesignH));
}

VibeVoltEditor::~VibeVoltEditor() = default;

Steinberg::tresult PLUGIN_API VibeVoltEditor::isPlatformTypeSupported(Steinberg::FIDString /*type*/) {
  return Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::checkSizeConstraint(Steinberg::ViewRect* r) {
  if (!r) return Steinberg::kInvalidArgument;
  int w = std::clamp(static_cast<int>(r->getWidth()), 800, 2400);
  int h = static_cast<int>(std::lround(static_cast<double>(w) / Ui::kAspectRatio));
  r->right = r->left + w;
  r->bottom = r->top + h;
  return Steinberg::kResultTrue;
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::attached(void* parent, Steinberg::FIDString type) {
  return EditorView::attached(parent, type);
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::removed() {
  return EditorView::removed();
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::onSize(Steinberg::ViewRect* newSize) {
  return EditorView::onSize(newSize);
}

void VibeVoltEditor::requestResizeFromUi(int logicalW, int logicalH) {
  Steinberg::ViewRect next(0, 0, logicalW, logicalH);
  checkSizeConstraint(&next);
  if (plugFrame) plugFrame->resizeView(this, &next);
}

void VibeVoltEditor::pushStudioStateToUi(const std::string& /*stateJson*/) {}
void VibeVoltEditor::pushHostParamToUi(Steinberg::Vst::ParamID /*vstId*/, double /*normalizedValue*/) {}
void VibeVoltEditor::pushHostTempoToUi(double /*bpm*/, bool /*playing*/, bool /*valid*/) {}
void VibeVoltEditor::detachController() {}

} // namespace VibeVolt

#endif
