#pragma once

#include "I18n.h"

#include <filesystem>
#include <string>

namespace VibeVolt::Ui {

struct UserConfigData {
  int version = 1;
  Language language = Language::En;
  std::string layoutId;
  std::string packId;
  std::string fontMode = "default";
  std::string sidebarMode = "top";
  float uiScale = 1.0f;
  bool hostStopPanic = true;
  int undoLimit = 100;
  double masterTuningHz = 440.0;
  double pitchBendRange = 2.0;
  bool rndSmart = true;               // RND 2.0 (smart musical ranges) vs full random
  bool novaMotion = true;             // NOVABIT: animowane podkłady
  bool tooltipsEnabled = true;        // Standardized hover info blocks ON/OFF toggle
  std::string presetTagsJson = "{}";  // preset color-tag overrides: { "<instId>|<presetName>": [0..7] }
};

// Persistent, versioned per-user global settings stored outside DAW projects/presets.
// Corrupt or missing config files safely fall back to English defaults without throwing.
class UserConfig {
public:
  UserConfig() = default;

  static std::filesystem::path resolveConfigPath();

  bool load();
  bool loadFrom(const std::filesystem::path& filePath);
  bool save() const;
  bool saveTo(const std::filesystem::path& filePath) const;

  UserConfigData& data() noexcept { return data_; }
  const UserConfigData& data() const noexcept { return data_; }

  const std::filesystem::path& lastPath() const noexcept { return path_; }

private:
  UserConfigData data_{};
  std::filesystem::path path_;
};

} // namespace VibeVolt::Ui
