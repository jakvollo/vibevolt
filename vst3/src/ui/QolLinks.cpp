#include "QolLinks.h"
#include "StudioBridge.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui {

bool QolLinks::handle(StudioModel& model, const std::string& key, double prevNorm, double norm) {
  if (key.rfind("qol", 0) != 0) return false;

  const double n = std::clamp(norm, 0.0, 1.0);
  const double prev = std::clamp(prevNorm, 0.0, 1.0);
  const std::string instId = model.activeInstrumentId();

  if (key == "qolPreset") {
    const auto& presets = model.presetsFor(instId);
    if (!presets.empty()) {
      const int maxIdx = static_cast<int>(presets.size()) - 1;
      const int idx = std::clamp(static_cast<int>(std::llround(n * static_cast<double>(maxIdx))), 0, maxIdx);
      const int prevIdx = std::clamp(static_cast<int>(std::llround(prev * static_cast<double>(maxIdx))), 0, maxIdx);
      if (idx != prevIdx || model.activePresetIndex(instId) != idx) {
        model.loadPreset(instId, idx);
      }
    }
    return true;
  }

  if (key == "qolInstrument") {
    const auto& insts = model.instruments();
    if (!insts.empty()) {
      const int maxIdx = static_cast<int>(insts.size()) - 1;
      const int idx = std::clamp(static_cast<int>(std::llround(n * static_cast<double>(maxIdx))), 0, maxIdx);
      const int prevIdx = std::clamp(static_cast<int>(std::llround(prev * static_cast<double>(maxIdx))), 0, maxIdx);
      const std::string& targetId = insts[static_cast<size_t>(idx)].id;
      if (idx != prevIdx || targetId != instId) {
        model.setActiveInstrument(targetId);
      }
    }
    return true;
  }

  if (key == "qolPatternSlot") {
    const int slot = std::clamp(static_cast<int>(std::llround(n * 3.0)), 0, 3);
    const int prevSlot = std::clamp(static_cast<int>(std::llround(prev * 3.0)), 0, 3);
    if (slot != prevSlot || model.patternChain(instId).activeSlot != slot) {
      model.selectSequenceSlot(instId, slot);
    }
    return true;
  }

  if (key == "qolPatternChain") {
    const bool en = n >= 0.5;
    const bool prevEn = prev >= 0.5;
    if (en != prevEn || model.patternChain(instId).enabled != en) {
      model.setPatternChainEnabled(instId, en);
    }
    return true;
  }

  if (key == "qolThemeNext") {
    if (prev < 0.5 && n >= 0.5) {
      model.cycleTheme(+1);
    }
    return true;
  }

  if (key == "qolThemePrev") {
    if (prev < 0.5 && n >= 0.5) {
      model.cycleTheme(-1);
    }
    return true;
  }

  return false;
}

} // namespace VibeVolt::Ui
