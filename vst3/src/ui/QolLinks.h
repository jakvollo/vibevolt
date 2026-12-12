#pragma once

#include <string>

namespace VibeVolt::Ui {

class StudioModel;

class QolLinks {
public:
  // Handles studio.qol* parameter changes from DAW automation/MIDI links or UI.
  // Returns true if `key` is a QoL Link parameter.
  static bool handle(StudioModel& model, const std::string& key, double prevNorm, double norm);
};

} // namespace VibeVolt::Ui
