#include "UserConfig.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#endif

namespace VibeVolt::Ui {

namespace fs = std::filesystem;
using json = nlohmann::json;

fs::path UserConfig::resolveConfigPath() {
  if (const char* overridePath = std::getenv("VIBEVOLT_CONFIG_PATH")) {
    if (*overridePath) {
      return fs::path(overridePath);
    }
  }
#ifdef _WIN32
  PWSTR rawPath = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_CREATE, nullptr, &rawPath)) && rawPath) {
    fs::path p(rawPath);
    CoTaskMemFree(rawPath);
    return p / "VibeVolt" / "userconfig.json";
  }
  if (const char* appData = std::getenv("APPDATA"); appData && *appData) {
    return fs::path(appData) / "VibeVolt" / "userconfig.json";
  }
  if (const char* up = std::getenv("USERPROFILE"); up && *up) {
    return fs::path(up) / ".vibevolt" / "userconfig.json";
  }
  return fs::current_path() / "userconfig.json";
#elif defined(__APPLE__)
  if (const char* home = std::getenv("HOME"); home && *home) {
    return fs::path(home) / "Library" / "Application Support" / "VibeVolt" / "userconfig.json";
  }
  return fs::current_path() / "userconfig.json";
#else
  if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && *xdg) {
    return fs::path(xdg) / "vibevolt" / "userconfig.json";
  }
  if (const char* home = std::getenv("HOME"); home && *home) {
    return fs::path(home) / ".config" / "vibevolt" / "userconfig.json";
  }
  return fs::current_path() / "userconfig.json";
#endif
}

bool UserConfig::load() {
  return loadFrom(resolveConfigPath());
}

bool UserConfig::loadFrom(const fs::path& filePath) {
  path_ = filePath;
  data_ = UserConfigData{}; // Always start from clean English defaults

  std::error_code ec;
  if (!fs::is_regular_file(filePath, ec)) {
    return false;
  }

  try {
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    auto doc = json::parse(ss.str());
    if (!doc.is_object()) return false;

    if (doc.contains("version") && doc["version"].is_number_integer()) {
      data_.version = std::max(1, doc["version"].get<int>());
    }
    if (doc.contains("language") && doc["language"].is_string()) {
      data_.language = languageFromCode(doc["language"].get<std::string>());
    }
    if (doc.contains("layoutId") && doc["layoutId"].is_string()) {
      data_.layoutId = doc["layoutId"].get<std::string>();
    }
    if (doc.contains("packId") && doc["packId"].is_string()) {
      data_.packId = doc["packId"].get<std::string>();
    }
    if (doc.contains("fontMode") && doc["fontMode"].is_string()) {
      const std::string fm = doc["fontMode"].get<std::string>();
      if (fm == "system" || fm == "dosis" || fm == "terminal3270") data_.fontMode = fm;
      else data_.fontMode = "default";
    }
    if (doc.contains("sidebarMode") && doc["sidebarMode"].is_string()) {
      const std::string sm = doc["sidebarMode"].get<std::string>();
      data_.sidebarMode = (sm == "side") ? "side" : "top";
    }
    if (doc.contains("uiScale") && doc["uiScale"].is_number()) {
      const double sc = doc["uiScale"].get<double>();
      if (std::isfinite(sc)) {
        data_.uiScale = static_cast<float>(std::clamp(sc, 0.75, 1.50));
      }
    }
    if (doc.contains("hostStopPanic") && doc["hostStopPanic"].is_boolean()) {
      data_.hostStopPanic = doc["hostStopPanic"].get<bool>();
    }
    if (doc.contains("undoLimit") && doc["undoLimit"].is_number_integer()) {
      data_.undoLimit = std::clamp(doc["undoLimit"].get<int>(), 10, 500);
    }
    if (doc.contains("masterTuningHz") && doc["masterTuningHz"].is_number()) {
      const double hz = doc["masterTuningHz"].get<double>();
      if (std::isfinite(hz)) {
        data_.masterTuningHz = std::clamp(std::round(hz * 10.0) / 10.0, 415.0, 465.0);
      }
    }
    if (doc.contains("pitchBendRange") && doc["pitchBendRange"].is_number()) {
      const double pbr = doc["pitchBendRange"].get<double>();
      if (std::isfinite(pbr)) {
        data_.pitchBendRange = std::clamp(std::round(pbr), 1.0, 48.0);
      }
    }
    if (doc.contains("rndSmart") && doc["rndSmart"].is_boolean()) {
      data_.rndSmart = doc["rndSmart"].get<bool>();
    }
    if (doc.contains("novaMotion") && doc["novaMotion"].is_boolean()) data_.novaMotion = doc["novaMotion"].get<bool>();
    if (doc.contains("tooltipsEnabled") && doc["tooltipsEnabled"].is_boolean()) {
      data_.tooltipsEnabled = doc["tooltipsEnabled"].get<bool>();
    }
    if (doc.contains("presetTags") && doc["presetTags"].is_object()) {
      data_.presetTagsJson = doc["presetTags"].dump();
    }
    return true;
  } catch (...) {
    // Corrupt JSON or unexpected schema: never fail or block plugin startup
    data_ = UserConfigData{};
    return false;
  }
}

bool UserConfig::save() const {
  return saveTo(path_.empty() ? resolveConfigPath() : path_);
}

bool UserConfig::saveTo(const fs::path& filePath) const {
  try {
    std::error_code ec;
    if (filePath.has_parent_path()) {
      fs::create_directories(filePath.parent_path(), ec);
    }

    json tagsObj = json::object();
    try {
      json parsedTags = json::parse(data_.presetTagsJson);
      if (parsedTags.is_object()) tagsObj = std::move(parsedTags);
    } catch (...) {
    }
    json doc = {
        {"version", 1},
        {"language", languageCode(data_.language)},
        {"layoutId", data_.layoutId},
        {"packId", data_.packId},
        {"fontMode", data_.fontMode},
        {"sidebarMode", data_.sidebarMode},
        {"uiScale", std::round(static_cast<double>(data_.uiScale) * 100.0) / 100.0},
        {"hostStopPanic", data_.hostStopPanic},
        {"undoLimit", data_.undoLimit},
        {"masterTuningHz", std::round(std::clamp(data_.masterTuningHz, 415.0, 465.0) * 10.0) / 10.0},
        {"pitchBendRange", std::round(std::clamp(data_.pitchBendRange, 1.0, 48.0))},
        {"rndSmart", data_.rndSmart},
        {"tooltipsEnabled", data_.tooltipsEnabled},
        {"novaMotion", data_.novaMotion},
        {"presetTags", tagsObj},
    };
    const std::string payload = doc.dump(2) + "\n";

    fs::path tmpPath = filePath;
    tmpPath += ".tmp";
    {
      std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
      if (!ofs) return false;
      ofs.write(payload.data(), static_cast<std::streamsize>(payload.size()));
      ofs.flush();
      if (!ofs.good()) return false;
    }

    ec.clear();
    fs::rename(tmpPath, filePath, ec);
    if (ec) {
      // Fallback on Windows when target already exists and rename fails
      fs::remove(filePath, ec);
      ec.clear();
      fs::rename(tmpPath, filePath, ec);
      if (ec) {
        std::ofstream ofs(filePath, std::ios::binary | std::ios::trunc);
        if (!ofs) return false;
        ofs.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        fs::remove(tmpPath, ec);
        return ofs.good();
      }
    }
    return true;
  } catch (...) {
    return false;
  }
}

} // namespace VibeVolt::Ui
