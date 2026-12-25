#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace VibeVolt {

class PresetManager {
public:
  PresetManager();

  // Base directory: <Documents>/VibeVolt
  const std::filesystem::path& getBaseDir() const { return baseDir_; }
  std::string getBaseDirUtf8() const;

  // External runtime code folder: <Documents>/VibeVolt/app
  const std::filesystem::path& getAppDir() const { return appDir_; }
  std::string getAppDirUtf8() const;
  std::filesystem::path getAppFilePath(const std::string& filename) const;
  bool hasRequiredAppFiles() const;
  std::string readAppFile(const std::string& filename) const;

  // External preset folder: <Documents>/VibeVolt/presets
  const std::filesystem::path& getRootDir() const { return rootDir_; }
  std::string getRootDirUtf8() const;

  // External themes folder: <Documents>/VibeVolt/themes/{colorthemes,layouts,packs}
  const std::filesystem::path& getThemesDir() const { return themesDir_; }
  std::string getThemesDirUtf8() const;
  std::string listColorThemesJson() const;
  std::string listLayoutThemesJson() const;
  std::string listThemePacksJson() const;

  // Ensures <Documents>/VibeVolt/{app,presets,themes/...} exist
  void ensureDirectories() const;

  // Returns JSON array of raw .vgpreset strings in <Documents>/VibeVolt/presets/<instrumentId>/
  std::string listUserPresetsJson(const std::string& instrumentId) const;

  // Saves <filename>.vgpreset under <Documents>/VibeVolt/presets/<instrumentId>/
  bool saveUserPreset(const std::string& instrumentId,
                      const std::string& filename,
                      const std::string& rawJson) const;

  // Deletes <filename>.vgpreset under <Documents>/VibeVolt/presets/<instrumentId>/
  bool deleteUserPreset(const std::string& instrumentId,
                        const std::string& filename) const;

  // Opens <Documents>/VibeVolt/presets/<instrumentId>/, app, or themes in OS file manager
  void openPresetsFolder(const std::string& instrumentId) const;
  void openAppFolder() const;
  void openThemesFolder() const;

  // Native OS file dialogs for .vgpreset export / import (Win32 GetSaveFileNameW / GetOpenFileNameW)
  bool exportPresetDialog(const std::string& suggestedFilename, const std::string& rawJson) const;
  std::string importPresetDialog(std::string& outFilename) const;

private:
  std::filesystem::path resolveDocumentsDir() const;
  std::filesystem::path getInstrumentDir(const std::string& instrumentId) const;
  void createStarterThemePackFiles() const;
  static std::string listJsonFilesInDir(const std::filesystem::path& dir);
  static std::string pathToUtf8(const std::filesystem::path& p);
  static std::string sanitizeSegment(const std::string& raw);
  static std::string sanitizeFilename(const std::string& raw);

  std::filesystem::path baseDir_;
  std::filesystem::path appDir_;
  std::filesystem::path rootDir_;
  std::filesystem::path themesDir_;
  std::filesystem::path colorThemesDir_;
  std::filesystem::path layoutThemesDir_;
  std::filesystem::path packsDir_;
};

} // namespace VibeVolt
