#include "PresetManager.h"
#include "../generated/vibevolt_config.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <fstream>
#include <sstream>
#include <tuple>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#endif

namespace VibeVolt {

namespace fs = std::filesystem;

PresetManager::PresetManager() {
  baseDir_ = resolveDocumentsDir() / "VibeVolt";
  appDir_ = baseDir_ / VibeVolt::Config::APP_FOLDER_NAME;
  rootDir_ = baseDir_ / VibeVolt::Config::PRESETS_FOLDER_NAME;
  themesDir_ = baseDir_ / "themes";
  colorThemesDir_ = themesDir_ / "colorthemes";
  layoutThemesDir_ = themesDir_ / "layouts";
  packsDir_ = themesDir_ / "packs";
  ensureDirectories();
}

fs::path PresetManager::resolveDocumentsDir() const {
#ifdef _WIN32
  PWSTR rawPath = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, KF_FLAG_CREATE, nullptr, &rawPath)) && rawPath) {
    fs::path p(rawPath);
    CoTaskMemFree(rawPath);
    return p;
  }
  if (const char* up = std::getenv("USERPROFILE")) {
    return fs::path(up) / "Documents";
  }
  return fs::current_path();
#else
  if (const char* xdg = std::getenv("XDG_DOCUMENTS_DIR")) {
    if (*xdg) return fs::path(xdg);
  }
  if (const char* home = std::getenv("HOME")) {
    return fs::path(home) / "Documents";
  }
  return fs::current_path();
#endif
}

std::string PresetManager::pathToUtf8(const fs::path& p) {
  auto u8 = p.u8string();
  return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

std::string PresetManager::getBaseDirUtf8() const {
  return pathToUtf8(baseDir_);
}

std::string PresetManager::getAppDirUtf8() const {
  return pathToUtf8(appDir_);
}

std::string PresetManager::getRootDirUtf8() const {
  return pathToUtf8(rootDir_);
}

std::string PresetManager::getThemesDirUtf8() const {
  return pathToUtf8(themesDir_);
}

fs::path PresetManager::getAppFilePath(const std::string& filename) const {
  return appDir_ / fs::path(filename).filename();
}

bool PresetManager::hasRequiredAppFiles() const {
  std::error_code ec;
  return fs::is_regular_file(getAppFilePath("ui.html"), ec) &&
         fs::is_regular_file(getAppFilePath("param-map.json"), ec);
}

std::string PresetManager::readAppFile(const std::string& filename) const {
  const fs::path p = getAppFilePath(filename);
  std::ifstream ifs(p, std::ios::binary);
  if (!ifs) return {};
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return ss.str();
}

std::string PresetManager::sanitizeSegment(const std::string& raw) {
  std::string out;
  out.reserve(raw.size());
  for (unsigned char ch : raw) {
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') || ch == '_' || ch == '-') {
      out.push_back(static_cast<char>(ch));
    }
  }
  return out.empty() ? "modelv" : out;
}

std::string PresetManager::sanitizeFilename(const std::string& raw) {
  std::string base = fs::path(raw).filename().string();
  std::string out;
  out.reserve(base.size() + 10);
  for (unsigned char ch : base) {
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.') {
      out.push_back(static_cast<char>(ch));
    } else if (ch == ' ') {
      out.push_back('_');
    }
  }
  if (out.empty() || out == "." || out == "..") {
    out = "custom_patch.vgpreset";
  }
  const std::string ext = ".vgpreset";
  if (out.size() < ext.size() ||
      out.compare(out.size() - ext.size(), ext.size(), ext) != 0) {
    out += ext;
  }
  return out;
}

fs::path PresetManager::getInstrumentDir(const std::string& instrumentId) const {
  return rootDir_ / sanitizeSegment(instrumentId);
}

void PresetManager::ensureDirectories() const {
  std::error_code ec;
  fs::create_directories(baseDir_, ec);
  fs::create_directories(appDir_, ec);
  fs::create_directories(rootDir_, ec);
  fs::create_directories(themesDir_, ec);
  fs::create_directories(colorThemesDir_, ec);
  fs::create_directories(layoutThemesDir_, ec);
  fs::create_directories(packsDir_, ec);
  // Single flat presets/ folder: instrument ownership is stored in each .vgpreset JSON ("instrument" field).
  // Legacy presets/<instId>/ subfolders remain transparently readable by listUserPresetsJson().
  createStarterThemePackFiles();
}

void PresetManager::createStarterThemePackFiles() const {
  std::error_code ec;
  const fs::path readmePath = themesDir_ / "README.txt";
  if (!fs::exists(readmePath, ec)) {
    std::ofstream ofs(readmePath, std::ios::binary | std::ios::trunc);
    if (ofs) {
      ofs << "VibeVolt Modular Theme Folders\n"
          << "==============================\n\n"
          << "Create a subfolder inside themes/packs/<YourThemeName>/ containing:\n"
          << "  1. theme.txt  (or theme.json) with theme colors, font refs, and image paths\n"
          << "  2. Custom font files: .ttf, .otf, .woff, .woff2\n"
          << "  3. Custom image files: .png, .jpg, .jpeg, .webp, .svg\n\n"
          << "Copy packs/Starter-Template/ to build your own custom theme pack,\n"
          << "or load a folder directly in VibeVolt Settings -> + WCZYTAJ FOLDER THEME.\n";
    }
  }

  const fs::path starterDir = packsDir_ / "Starter-Template";
  fs::create_directories(starterDir, ec);
  const fs::path starterConfig = starterDir / "theme.txt";
  if (!fs::exists(starterConfig, ec)) {
    std::ofstream ofs(starterConfig, std::ios::binary | std::ios::trunc);
    if (ofs) {
      ofs << "# VibeVolt Modular User Theme Config (copy Starter-Template to your own folder)\n"
          << "name = Starter Studio\n"
          << "author = VibeVolt\n"
          << "baseLayout = theme-a-hardware\n"
          << "bg = #101319\n"
          << "panel = #171b23\n"
          << "sectionBg = #1e242f\n"
          << "header = #11151d\n"
          << "border = #334155\n"
          << "cheek = #281b14\n"
          << "accent = #e89b3c\n"
          << "accent2 = #38bdf8\n"
          << "text = #f1f5f9\n"
          << "dim = #94a3b8\n"
          << "lcdBg = #081512\n"
          << "lcdText = #6ee7b7\n"
          << "# Optional files inside this folder (uncomment after adding files):\n"
          << "# font = ./YourSans.ttf\n"
          << "# monoFont = ./YourMono.ttf\n"
          << "# backgroundImage = ./bg.jpg\n"
          << "# panelImage = ./panel.png\n"
          << "# logoImage = ./logo.png\n"
          << "panelOpacity = 0.22\n"
          << "# Optional scaling & layout overrides (v27 native Blend2D UI):\n"
          << "# uiScale = 1.00                # 0.75 - 1.50\n"
          << "# fontScale = 1.00              # 0.85 - 1.15\n"
          << "# sidebarMode = top-retractable # top-retractable | side-panel\n"
          << "# knobStyle = tonal-matte       # tonal-matte | dual-deck-ring\n"
          << "# faderStyle = matte-block      # matte-block | led-bar\n"
          << "# faderRimWidth = 1.6           # 0.5 - 3.0\n"
          << "# borderRadius = 5              # 0 - 14\n"
          << "# panelGap = 6                  # 2 - 14\n"
          << "# showSideCheeks = true         # true | false\n"
          << "# showTopVisualizers = false    # true | false\n";
    }
  }
}

static std::string toLowerAscii(std::string s) {
  for (char& ch : s) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return s;
}

static bool isPathInside(const fs::path& child, const fs::path& parent) {
  auto pit = parent.begin();
  auto cit = child.begin();
  for (; pit != parent.end(); ++pit, ++cit) {
    if (cit == child.end() || *pit != *cit) return false;
  }
  return true;
}

static std::string base64EncodeBytes(const std::string& data) {
  static constexpr char kTable[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string out;
  out.reserve(((data.size() + 2) / 3) * 4);
  size_t i = 0;
  while (i + 2 < data.size()) {
    unsigned int n = (static_cast<unsigned char>(data[i]) << 16) |
                     (static_cast<unsigned char>(data[i + 1]) << 8) |
                     static_cast<unsigned char>(data[i + 2]);
    out.push_back(kTable[(n >> 18) & 0x3F]);
    out.push_back(kTable[(n >> 12) & 0x3F]);
    out.push_back(kTable[(n >> 6) & 0x3F]);
    out.push_back(kTable[n & 0x3F]);
    i += 3;
  }
  if (i < data.size()) {
    unsigned int n = static_cast<unsigned char>(data[i]) << 16;
    if (i + 1 < data.size()) n |= static_cast<unsigned char>(data[i + 1]) << 8;
    out.push_back(kTable[(n >> 18) & 0x3F]);
    out.push_back(kTable[(n >> 12) & 0x3F]);
    out.push_back(i + 1 < data.size() ? kTable[(n >> 6) & 0x3F] : '=');
    out.push_back('=');
  }
  return out;
}

static const char* mimeForPackAssetExt(const std::string& lowerExt) {
  if (lowerExt == ".ttf") return "font/ttf";
  if (lowerExt == ".otf") return "font/otf";
  if (lowerExt == ".woff") return "font/woff";
  if (lowerExt == ".woff2") return "font/woff2";
  if (lowerExt == ".png") return "image/png";
  if (lowerExt == ".jpg" || lowerExt == ".jpeg") return "image/jpeg";
  if (lowerExt == ".webp") return "image/webp";
  if (lowerExt == ".svg") return "image/svg+xml";
  return nullptr;
}

static int configFilePriority(const std::string& lowerName) {
  if (lowerName == "theme.json") return 1;
  if (lowerName == "theme.txt") return 2;
  if (lowerName == "pack.json") return 3;
  if (lowerName == "pack.txt") return 4;
  if (lowerName == "readme.txt") return 99;
  const auto dot = lowerName.rfind('.');
  if (dot != std::string::npos) {
    const std::string ext = lowerName.substr(dot);
    if (ext == ".json" || ext == ".txt") return 10;
  }
  return 99;
}

static std::string jsonEscape(const std::string& s) {
  std::string out;
  out.reserve(s.size() + 8);
  out.push_back('"');
  for (unsigned char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof(buf), "\\u%04x", c);
          out += buf;
        } else {
          out.push_back(static_cast<char>(c));
        }
    }
  }
  out.push_back('"');
  return out;
}

std::string PresetManager::listJsonFilesInDir(const fs::path& dir) {
  std::error_code ec;
  if (!fs::exists(dir, ec)) return "[]";

  std::vector<fs::path> files;
  for (const auto& entry : fs::directory_iterator(dir, ec)) {
    if (!entry.is_regular_file(ec)) continue;
    if (entry.path().extension() == ".json") {
      files.push_back(entry.path());
    }
  }
  std::sort(files.begin(), files.end());

  std::string out = "[";
  bool first = true;
  for (const auto& p : files) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) continue;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    if (!first) out.push_back(',');
    first = false;
    out += jsonEscape(ss.str());
  }
  out.push_back(']');
  return out;
}

std::string PresetManager::listColorThemesJson() const {
  return listJsonFilesInDir(colorThemesDir_);
}

std::string PresetManager::listLayoutThemesJson() const {
  return listJsonFilesInDir(layoutThemesDir_);
}

std::string PresetManager::listThemePacksJson() const {
  std::error_code ec;
  if (!fs::exists(packsDir_, ec)) return "[]";

  const fs::path canonPacksRoot = fs::weakly_canonical(packsDir_, ec);
  if (ec) return "[]";

  std::vector<fs::path> packDirs;
  for (const auto& entry : fs::directory_iterator(packsDir_, ec)) {
    if (entry.is_symlink(ec) || !entry.is_directory(ec)) continue;
    const std::string name = pathToUtf8(entry.path().filename());
    if (name.empty() || name[0] == '.') continue;
    const fs::path canonPack = fs::weakly_canonical(entry.path(), ec);
    if (ec || !isPathInside(canonPack, canonPacksRoot)) continue;
    packDirs.push_back(entry.path());
  }
  std::sort(packDirs.begin(), packDirs.end());

  std::string out = "[";
  bool firstPack = true;
  constexpr std::uintmax_t kMaxConfigBytes = 256u * 1024u;
  constexpr std::uintmax_t kMaxAssetBytes = 4u * 1024u * 1024u;
  constexpr std::uintmax_t kMaxPackTotalBytes = 16u * 1024u * 1024u;

  for (const auto& packDir : packDirs) {
    const fs::path canonPack = fs::weakly_canonical(packDir, ec);
    if (ec) continue;

    int bestConfigPri = 99;
    fs::path bestConfigPath;
    std::string bestConfigRel;
    std::vector<std::tuple<std::string, fs::path, const char*>> assetEntries;

    for (auto it = fs::recursive_directory_iterator(packDir, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator(); it.increment(ec)) {
      if (ec) {
        ec.clear();
        continue;
      }
      if (it->is_symlink(ec)) {
        if (it->is_directory(ec)) it.disable_recursion_pending();
        continue;
      }
      const std::string fname = pathToUtf8(it->path().filename());
      if (!fname.empty() && fname[0] == '.') {
        if (it->is_directory(ec)) it.disable_recursion_pending();
        continue;
      }
      if (!it->is_regular_file(ec)) continue;

      const fs::path canonFile = fs::weakly_canonical(it->path(), ec);
      if (ec || !isPathInside(canonFile, canonPack)) continue;

      std::string rel = pathToUtf8(fs::relative(it->path(), packDir, ec));
      if (ec || rel.empty()) continue;
      std::replace(rel.begin(), rel.end(), '\\', '/');

      const bool isTopLevel = (rel.find('/') == std::string::npos);
      if (isTopLevel) {
        const int pri = configFilePriority(toLowerAscii(fname));
        if (pri < bestConfigPri) {
          const auto sz = fs::file_size(it->path(), ec);
          if (!ec && sz > 0 && sz <= kMaxConfigBytes) {
            bestConfigPri = pri;
            bestConfigPath = it->path();
            bestConfigRel = rel;
          }
        }
      }

      const std::string lowerExt = toLowerAscii(pathToUtf8(it->path().extension()));
      if (const char* mime = mimeForPackAssetExt(lowerExt)) {
        const auto sz = fs::file_size(it->path(), ec);
        if (!ec && sz > 0 && sz <= kMaxAssetBytes) {
          assetEntries.emplace_back(rel, it->path(), mime);
        }
      }
    }

    if (bestConfigPath.empty()) continue;
    std::ifstream cfgIfs(bestConfigPath, std::ios::binary);
    if (!cfgIfs) continue;
    std::ostringstream cfgSs;
    cfgSs << cfgIfs.rdbuf();
    const std::string configText = cfgSs.str();
    if (configText.empty()) continue;

    std::sort(assetEntries.begin(), assetEntries.end(),
              [](const auto& a, const auto& b) { return std::get<0>(a) < std::get<0>(b); });

    if (!firstPack) out.push_back(',');
    firstPack = false;

    const std::string folderName = pathToUtf8(packDir.filename());
    out += "{\"folderName\":";
    out += jsonEscape(folderName);
    out += ",\"configFile\":";
    out += jsonEscape(bestConfigRel);
    out += ",\"configText\":";
    out += jsonEscape(configText);
    out += ",\"assets\":{";

    bool firstAsset = true;
    std::uintmax_t packBytes = 0;
    for (const auto& item : assetEntries) {
      const auto sz = fs::file_size(std::get<1>(item), ec);
      if (ec || packBytes + sz > kMaxPackTotalBytes) continue;
      std::ifstream aIfs(std::get<1>(item), std::ios::binary);
      if (!aIfs) continue;
      std::ostringstream aSs;
      aSs << aIfs.rdbuf();
      const std::string bytes = aSs.str();
      if (bytes.empty()) continue;
      packBytes += bytes.size();
      if (!firstAsset) out.push_back(',');
      firstAsset = false;
      out += jsonEscape(std::get<0>(item));
      out.push_back(':');
      out += jsonEscape(std::string("data:") + std::get<2>(item) + ";base64," + base64EncodeBytes(bytes));
    }
    out += "}}";
  }

  out.push_back(']');
  return out;
}

static bool isKnownInstrumentId(const std::string& seg) {
  for (size_t i = 0; i < VibeVolt::Config::INSTRUMENT_COUNT; ++i) {
    if (seg == VibeVolt::Config::INSTRUMENT_IDS[i]) return true;
  }
  return false;
}

static std::string extractJsonStringField(const std::string& raw, const char* fieldName) {
  const std::string needle = std::string("\"") + fieldName + "\"";
  size_t pos = 0;
  while ((pos = raw.find(needle, pos)) != std::string::npos) {
    size_t i = pos + needle.size();
    while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t' || raw[i] == '\r' || raw[i] == '\n')) ++i;
    if (i < raw.size() && raw[i] == ':') {
      ++i;
      while (i < raw.size() && (raw[i] == ' ' || raw[i] == '\t' || raw[i] == '\r' || raw[i] == '\n')) ++i;
      if (i < raw.size() && raw[i] == '"') {
        ++i;
        std::string val;
        while (i < raw.size() && raw[i] != '"') {
          if (raw[i] == '\\' && i + 1 < raw.size()) {
            val.push_back(raw[++i]);
          } else {
            val.push_back(raw[i]);
          }
          ++i;
        }
        return val;
      }
    }
    pos += needle.size();
  }
  return {};
}

std::string PresetManager::listUserPresetsJson(const std::string& instrumentId) const {
  std::error_code ec;
  if (!fs::exists(rootDir_, ec)) return "[]";

  const fs::path canonRoot = fs::weakly_canonical(rootDir_, ec);
  if (ec) return "[]";

  const std::string targetInst = sanitizeSegment(instrumentId);
  struct FoundPreset {
    std::string relPath;
    std::string packName;
    fs::path fullPath;
  };
  std::vector<FoundPreset> found;

  for (auto it = fs::recursive_directory_iterator(rootDir_, fs::directory_options::skip_permission_denied, ec);
       it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if (ec) {
      ec.clear();
      continue;
    }
    if (it->is_symlink(ec)) {
      if (it->is_directory(ec)) it.disable_recursion_pending();
      continue;
    }
    const std::string fname = pathToUtf8(it->path().filename());
    if (!fname.empty() && fname[0] == '.') {
      if (it->is_directory(ec)) it.disable_recursion_pending();
      continue;
    }
    if (!it->is_regular_file(ec)) continue;
    if (toLowerAscii(pathToUtf8(it->path().extension())) != ".vgpreset") continue;

    const fs::path canonFile = fs::weakly_canonical(it->path(), ec);
    if (ec || !isPathInside(canonFile, canonRoot)) continue;

    std::string rel = pathToUtf8(fs::relative(it->path(), rootDir_, ec));
    if (ec || rel.empty()) continue;
    std::replace(rel.begin(), rel.end(), '\\', '/');

    // Parse path segments to determine whether this file lives in:
    //  1) presets/<instId>/file.vgpreset                      (direct user preset)
    //  2) presets/<instId>/<PackName>/file.vgpreset           (per-instrument pack)
    //  3) presets/<PackName>/<instId>/file.vgpreset           (multi-instrument pack)
    //  4) presets/<PackName>/file.vgpreset or presets/file    (flat pack matched by JSON "instrument")
    std::vector<std::string> segs;
    size_t start = 0;
    while (start < rel.size()) {
      const size_t slash = rel.find('/', start);
      if (slash == std::string::npos) {
        segs.push_back(rel.substr(start));
        break;
      }
      segs.push_back(rel.substr(start, slash - start));
      start = slash + 1;
    }

    std::string dirInst;
    std::string packName;
    if (segs.size() >= 2 && isKnownInstrumentId(segs[0])) {
      dirInst = segs[0];
      if (segs.size() >= 3) packName = segs[1];
    } else if (segs.size() >= 3 && isKnownInstrumentId(segs[1])) {
      packName = segs[0];
      dirInst = segs[1];
    } else if (segs.size() >= 2) {
      packName = segs[0];
    }

    // Fast skip when folder clearly belongs to another instrument
    if (!dirInst.empty() && dirInst != targetInst) continue;

    found.push_back({std::move(rel), std::move(packName), it->path()});
  }

  std::sort(found.begin(), found.end(),
            [](const FoundPreset& a, const FoundPreset& b) { return a.relPath < b.relPath; });

  std::string out = "[";
  bool first = true;
  for (const auto& item : found) {
    std::ifstream ifs(item.fullPath, std::ios::binary);
    if (!ifs) continue;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    const std::string raw = ss.str();
    if (raw.empty()) continue;

    const std::string jsonInst = extractJsonStringField(raw, "instrument");
    if (!jsonInst.empty() && sanitizeSegment(jsonInst) != targetInst) {
      continue;
    }
    if (jsonInst.empty()) {
      // Flat file without explicit instrument field only matches if it sits inside <targetInst>/
      const std::string prefix = targetInst + "/";
      if (item.relPath.compare(0, prefix.size(), prefix) != 0) continue;
    }

    if (!first) out.push_back(',');
    first = false;
    out += "{\"relPath\":";
    out += jsonEscape(item.relPath);
    out += ",\"packName\":";
    out += jsonEscape(item.packName);
    out += ",\"raw\":";
    out += jsonEscape(raw);
    out += "}";
  }
  out.push_back(']');
  return out;
}

bool PresetManager::saveUserPreset(const std::string& instrumentId,
                                   const std::string& filename,
                                   const std::string& rawJson) const {
  std::error_code ec;
  fs::create_directories(rootDir_, ec);
  if (ec) return false;

  const std::string safeInst = sanitizeSegment(instrumentId);
  std::string safeFile = sanitizeFilename(filename);
  const std::string prefix = safeInst + "_";
  if (!safeInst.empty() && safeFile.compare(0, prefix.size(), prefix) != 0) {
    safeFile = prefix + safeFile;
  }

  const fs::path target = rootDir_ / safeFile;
  std::ofstream ofs(target, std::ios::binary | std::ios::trunc);
  if (!ofs) return false;
  ofs.write(rawJson.data(), static_cast<std::streamsize>(rawJson.size()));
  return ofs.good();
}

bool PresetManager::deleteUserPreset(const std::string& instrumentId,
                                     const std::string& filename) const {
  std::error_code ec;
  if (filename.find('/') != std::string::npos || filename.find('\\') != std::string::npos) {
    const fs::path canonRoot = fs::weakly_canonical(rootDir_, ec);
    if (ec) return false;
    const fs::path candidate = rootDir_ / fs::path(filename);
    const fs::path canonTarget = fs::weakly_canonical(candidate, ec);
    if (ec || !isPathInside(canonTarget, canonRoot)) return false;
    return fs::remove(canonTarget, ec);
  }
  const std::string safeFile = sanitizeFilename(filename);
  const fs::path flatTarget = rootDir_ / safeFile;
  if (fs::exists(flatTarget, ec) && fs::remove(flatTarget, ec)) return true;

  const std::string safeInst = sanitizeSegment(instrumentId);
  if (!safeInst.empty()) {
    const fs::path prefixedFlat = rootDir_ / (safeInst + "_" + safeFile);
    if (fs::exists(prefixedFlat, ec) && fs::remove(prefixedFlat, ec)) return true;
  }
  // Backward-compatible fallback for legacy presets/<instId>/ subfolders
  const fs::path legacyTarget = getInstrumentDir(instrumentId) / safeFile;
  return fs::remove(legacyTarget, ec);
}

static void openDirInOs(const fs::path& dir) {
  std::error_code ec;
  fs::create_directories(dir, ec);
#ifdef _WIN32
  ShellExecuteW(nullptr, L"open", dir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
  std::string cmd = "open \"" + dir.string() + "\" &";
  std::ignore = std::system(cmd.c_str());
#else
  std::string cmd = "xdg-open \"" + dir.string() + "\" >/dev/null 2>&1 &";
  std::ignore = std::system(cmd.c_str());
#endif
}

void PresetManager::openPresetsFolder(const std::string& /*instrumentId*/) const {
  openDirInOs(rootDir_);
}

void PresetManager::openAppFolder() const {
  openDirInOs(appDir_);
}

void PresetManager::openThemesFolder() const {
  openDirInOs(themesDir_);
}

bool PresetManager::exportPresetDialog(const std::string& suggestedFilename, const std::string& rawJson) const {
#ifdef _WIN32
  std::wstring initDir = rootDir_.wstring();
  std::string safeName = sanitizeFilename(suggestedFilename);
  wchar_t fileBuf[1024]{};
  int wlen = MultiByteToWideChar(CP_UTF8, 0, safeName.c_str(), -1, fileBuf, 1020);
  if (wlen <= 0) {
    wcsncpy(fileBuf, L"preset.vgpreset", 1020);
  }

  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = GetActiveWindow();
  ofn.lpstrFilter = L"VibeVolt Preset (*.vgpreset)\0*.vgpreset\0JSON (*.json)\0*.json\0All Files (*.*)\0*.*\0";
  ofn.lpstrFile = fileBuf;
  ofn.nMaxFile = 1020;
  ofn.lpstrInitialDir = initDir.c_str();
  ofn.lpstrDefExt = L"vgpreset";
  ofn.lpstrTitle = L"Eksportuj preset VibeVolt (.vgpreset)";
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

  if (!GetSaveFileNameW(&ofn)) return false;
  fs::path outPath(fileBuf);
  std::ofstream ofs(outPath, std::ios::binary | std::ios::trunc);
  if (!ofs) return false;
  ofs.write(rawJson.data(), static_cast<std::streamsize>(rawJson.size()));
  return ofs.good();
#else
  (void)suggestedFilename;
  (void)rawJson;
  return false;
#endif
}

std::string PresetManager::importPresetDialog(std::string& outFilename) const {
  outFilename.clear();
#ifdef _WIN32
  std::wstring initDir = rootDir_.wstring();
  wchar_t fileBuf[1024]{};

  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = GetActiveWindow();
  ofn.lpstrFilter = L"VibeVolt Preset (*.vgpreset;*.json)\0*.vgpreset;*.json\0All Files (*.*)\0*.*\0";
  ofn.lpstrFile = fileBuf;
  ofn.nMaxFile = 1020;
  ofn.lpstrInitialDir = initDir.c_str();
  ofn.lpstrTitle = L"Importuj preset VibeVolt (.vgpreset)";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

  if (!GetOpenFileNameW(&ofn)) return {};
  fs::path inPath(fileBuf);
  outFilename = pathToUtf8(inPath.filename());
  std::ifstream ifs(inPath, std::ios::binary);
  if (!ifs) return {};
  std::ostringstream ss;
  ss << ifs.rdbuf();
  return ss.str();
#else
  return {};
#endif
}

} // namespace VibeVolt
