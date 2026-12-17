#include "ThemeEngine.h"
#include "../PresetManager.h"
#include "../../generated/vibevolt_assets.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace VibeVolt::Ui {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

std::string trim(std::string s) {
  auto notSpace = [](unsigned char c) { return !std::isspace(c); };
  s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
  s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
  return s;
}

std::string lowerStr(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::string stripQuotes(std::string s) {
  s = trim(std::move(s));
  if (s.size() >= 2 && ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\''))) {
    s = s.substr(1, s.size() - 2);
  }
  return s;
}

bool parseBoolStr(const std::string& raw, bool fallback) {
  const std::string l = lowerStr(trim(raw));
  if (l == "true" || l == "1" || l == "yes" || l == "on") return true;
  if (l == "false" || l == "0" || l == "no" || l == "off") return false;
  return fallback;
}

bool loadFaceFromMemory(BLFontFace& face, const uint8_t* bytes, size_t size) {
  BLFontData data;
  if (data.create_from_data(bytes, size) != BL_SUCCESS) return false;
  return face.create_from_data(data, 0) == BL_SUCCESS;
}

bool loadFaceFromPath(BLFontFace& face, const fs::path& p) {
  std::error_code ec;
  if (p.empty() || !fs::is_regular_file(p, ec)) return false;
  return face.create_from_file(p.string().c_str()) == BL_SUCCESS;
}

} // namespace

uint32_t ThemeEngine::parseColor(const std::string& raw, uint32_t fallback) {
  std::string s = stripQuotes(raw);
  if (s.size() < 4 || s[0] != '#') return fallback;
  std::string hex = s.substr(1);
  if (hex.size() == 3) {
    hex = {hex[0], hex[0], hex[1], hex[1], hex[2], hex[2]};
  }
  try {
    if (hex.size() == 6) {
      return 0xFF000000u | static_cast<uint32_t>(std::stoul(hex, nullptr, 16));
    }
    if (hex.size() == 8) {
      uint32_t rgba = static_cast<uint32_t>(std::stoul(hex, nullptr, 16));
      return ((rgba & 0xFFu) << 24) | (rgba >> 8);
    }
  } catch (...) {
  }
  return fallback;
}

uint32_t ThemeEngine::withAlpha(uint32_t argb, uint8_t alpha) {
  return (static_cast<uint32_t>(alpha) << 24) | (argb & 0x00FFFFFFu);
}

uint32_t ThemeEngine::blendColor(uint32_t a, uint32_t b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  auto lerpCh = [&](int shift) -> uint32_t {
    float ca = static_cast<float>((a >> shift) & 0xFFu);
    float cb = static_cast<float>((b >> shift) & 0xFFu);
    int v = static_cast<int>(std::lround(ca + (cb - ca) * t));
    return static_cast<uint32_t>(std::clamp(v, 0, 255)) << shift;
  };
  return lerpCh(24) | lerpCh(16) | lerpCh(8) | lerpCh(0);
}

uint32_t ThemeEngine::brighten(uint32_t argb, float factor) {
  auto scaleCh = [&](int shift) -> uint32_t {
    float c = static_cast<float>((argb >> shift) & 0xFFu) * factor;
    return static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(c)), 0, 255)) << shift;
  };
  return (argb & 0xFF000000u) | scaleCh(16) | scaleCh(8) | scaleCh(0);
}

ThemeEngine::ThemeEngine() {
  loadEmbeddedFonts();
  loadSystemFonts();
  loadEmbeddedThemes();
  loadBuiltInPacks();
}

void ThemeEngine::attachPresetManager(PresetManager* pm) {
  presetManager_ = pm;
  reloadUserPacks();
  loadSettingsFromDisk();
  loadActivePackResources();
}

void ThemeEngine::loadEmbeddedFonts() {
  loadFaceFromMemory(sansRegular_, Assets::FONT_SPACE_GROTESK_REGULAR_BYTES, Assets::FONT_SPACE_GROTESK_REGULAR_SIZE);
  loadFaceFromMemory(sansMedium_, Assets::FONT_SPACE_GROTESK_MEDIUM_BYTES, Assets::FONT_SPACE_GROTESK_MEDIUM_SIZE);
  loadFaceFromMemory(sansBold_, Assets::FONT_SPACE_GROTESK_BOLD_BYTES, Assets::FONT_SPACE_GROTESK_BOLD_SIZE);
  loadFaceFromMemory(monoRegular_, Assets::FONT_JETBRAINS_MONO_REGULAR_BYTES, Assets::FONT_JETBRAINS_MONO_REGULAR_SIZE);
  loadFaceFromMemory(monoBold_, Assets::FONT_JETBRAINS_MONO_BOLD_BYTES, Assets::FONT_JETBRAINS_MONO_BOLD_SIZE);
  loadFaceFromMemory(dosisMedium_, Assets::FONT_DOSIS_MEDIUM_BYTES, Assets::FONT_DOSIS_MEDIUM_SIZE);
  loadFaceFromMemory(dosisBold_, Assets::FONT_DOSIS_BOLD_BYTES, Assets::FONT_DOSIS_BOLD_SIZE);
  loadFaceFromMemory(term3270_, Assets::FONT_TERMINAL_3270_REGULAR_BYTES, Assets::FONT_TERMINAL_3270_REGULAR_SIZE);
}

void ThemeEngine::loadSystemFonts() {
#ifdef _WIN32
  const fs::path winFonts = "C:\\Windows\\Fonts";
  loadFaceFromPath(sysSansRegular_, winFonts / "segoeui.ttf");
  loadFaceFromPath(sysSansBold_, winFonts / "segoeuib.ttf");
  loadFaceFromPath(sysMonoRegular_, winFonts / "consola.ttf");
  loadFaceFromPath(sysMonoBold_, winFonts / "consolab.ttf");
#elif defined(__APPLE__)
  loadFaceFromPath(sysSansRegular_, "/System/Library/Fonts/Supplemental/Arial.ttf");
  loadFaceFromPath(sysSansBold_, "/System/Library/Fonts/Supplemental/Arial Bold.ttf");
  loadFaceFromPath(sysMonoRegular_, "/System/Library/Fonts/Menlo.ttc");
  loadFaceFromPath(sysMonoBold_, "/System/Library/Fonts/Menlo.ttc");
#else
  loadFaceFromPath(sysSansRegular_, "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
  loadFaceFromPath(sysSansBold_, "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");
  loadFaceFromPath(sysMonoRegular_, "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf");
  loadFaceFromPath(sysMonoBold_, "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf");
#endif
}

void ThemeEngine::loadEmbeddedThemes() {
  layouts_.clear();
  colorThemes_.clear();
  try {
    auto doc = json::parse(Assets::asStringView(Assets::BUILTIN_THEMES_JSON_BYTES, Assets::BUILTIN_THEMES_JSON_SIZE));
    if (doc.contains("layouts") && doc["layouts"].is_array()) {
      for (const auto& l : doc["layouts"]) {
        LayoutSpec spec;
        spec.id = l.value("id", "theme-a-hardware");
        spec.code = l.value("code", spec.id.find("dualdeck") != std::string::npos ? "B" : "A");
        spec.name = l.value("name", spec.id);
        spec.description = l.value("description", "");
        if (l.contains("layout") && l["layout"].is_object()) {
          spec.showTopVisualizers = l["layout"].value("showTopVisualizers", false);
          spec.showSideCheeks = l["layout"].value("showSideCheeks", true);
        }
        if (l.contains("knob") && l["knob"].is_object()) {
          spec.knobStyle = (l["knob"].value("geometry", "skirted-cap-3d") == "flat-vector-ring")
                               ? KnobStyle::DualDeckRing
                               : KnobStyle::TonalMatte;
        }
        if (l.contains("controls") && l["controls"].is_object()) {
          spec.faderStyle = (l["controls"].value("faderStyle", "sculpted-cap") == "led-bar")
                                ? FaderStyle::LedBar
                                : FaderStyle::MatteBlock;
        }
        layouts_.push_back(std::move(spec));
      }
    }
    if (doc.contains("colorthemes") && doc["colorthemes"].is_object()) {
      for (auto it = doc["colorthemes"].begin(); it != doc["colorthemes"].end(); ++it) {
        if (!it.value().is_object()) continue;
        Palette p;
        const auto& c = it.value();
        p.bg = parseColor(c.value("bg", ""), p.bg);
        p.panel = parseColor(c.value("panel", ""), p.panel);
        p.sectionBg = parseColor(c.value("sectionBg", ""), p.sectionBg);
        p.header = parseColor(c.value("header", ""), p.header);
        p.border = parseColor(c.value("border", ""), p.border);
        p.cheek = parseColor(c.value("cheek", ""), p.cheek);
        p.accent = parseColor(c.value("accent", ""), p.accent);
        p.accent2 = parseColor(c.value("accent2", ""), p.accent2);
        p.text = parseColor(c.value("text", ""), p.text);
        p.dim = parseColor(c.value("dim", ""), p.dim);
        p.lcdBg = parseColor(c.value("lcdBg", ""), p.lcdBg);
        p.lcdText = parseColor(c.value("lcdText", ""), p.lcdText);
        colorThemes_[it.key()] = p;
      }
    }
  } catch (...) {
  }
  if (layouts_.empty()) {
    layouts_.push_back(LayoutSpec{"theme-a-hardware", "A", "Theme A: Tonal Matte Studio", "", KnobStyle::TonalMatte, FaderStyle::MatteBlock, false, true});
    layouts_.push_back(LayoutSpec{"theme-c-dualdeck", "B", "Theme B: Dual-Deck Ring", "", KnobStyle::DualDeckRing, FaderStyle::LedBar, true, false});
  }
}

bool ThemeEngine::parsePackConfig(const fs::path& folder, const fs::path& configFile, UserThemePack& out) {
  std::ifstream ifs(configFile);
  if (!ifs) return false;
  std::ostringstream ss;
  ss << ifs.rdbuf();
  const std::string text = ss.str();

  out = UserThemePack{};
  out.folderPath = folder;
  out.id = folder.filename().string();
  out.name = out.id;

  auto applyKV = [&](const std::string& kRaw, const std::string& vRaw) {
    const std::string k = lowerStr(trim(kRaw));
    const std::string v = stripQuotes(vRaw);
    if (v.empty()) return;

    auto setCol = [&](std::optional<uint32_t>& dst) {
      uint32_t parsed = parseColor(v, 0u);
      if (parsed != 0u) dst = parsed;
    };

    if (k == "name") out.name = v;
    else if (k == "author") out.author = v;
    else if (k == "baselayout") out.baseLayout = v;
    else if (k == "bg") setCol(out.bg);
    else if (k == "panel") setCol(out.panel);
    else if (k == "sectionbg") setCol(out.sectionBg);
    else if (k == "header") setCol(out.header);
    else if (k == "border") setCol(out.border);
    else if (k == "cheek") setCol(out.cheek);
    else if (k == "accent") setCol(out.accent);
    else if (k == "accent2") setCol(out.accent2);
    else if (k == "text") setCol(out.text);
    else if (k == "dim") setCol(out.dim);
    else if (k == "lcdbg") setCol(out.lcdBg);
    else if (k == "lcdtext") setCol(out.lcdText);
    else if (k == "font") out.fontPath = folder / v;
    else if (k == "monofont") out.monoFontPath = folder / v;
    else if (k == "backgroundimage") out.backgroundImagePath = folder / v;
    else if (k == "panelimage") out.panelImagePath = folder / v;
    else if (k == "logoimage") out.logoImagePath = folder / v;
    else if (k == "panelopacity") {
      try { out.panelOpacity = std::clamp(std::stof(v), 0.0f, 1.0f); } catch (...) {}
    } else if (k == "uiscale") {
      try { out.uiScale = std::clamp(std::stof(v), 0.75f, 1.50f); } catch (...) {}
    } else if (k == "fontscale") {
      try { out.fontScale = std::clamp(std::stof(v), 0.85f, 1.15f); } catch (...) {}
    } else if (k == "sidebarmode") {
      out.sidebarMode = (lowerStr(v) == "side-panel") ? SidebarMode::SidePanel : SidebarMode::TopRetractable;
    } else if (k == "knobstyle") {
      const std::string lv = lowerStr(v);
      if (lv.find("hardpixel") != std::string::npos || lv.find("forgebit") != std::string::npos || lv.find("layered") != std::string::npos) out.knobStyle = KnobStyle::HardpixelLayered;
      else if (lv.find("pixel") != std::string::npos || lv.find("bios") != std::string::npos) out.knobStyle = KnobStyle::PixelBios;
      else if (lv.find("pbr") != std::string::npos || lv.find("3d") != std::string::npos || lv.find("machined") != std::string::npos) out.knobStyle = KnobStyle::MachinedPbr3D;
      else if (lv.find("flut") != std::string::npos || lv.find("bakelite") != std::string::npos) out.knobStyle = KnobStyle::VintageFluted;
      else if (lv.find("chicken") != std::string::npos || lv.find("pointer") != std::string::npos) out.knobStyle = KnobStyle::ChickenHead;
      else if (lv.find("silver") != std::string::npos || lv.find("alum") != std::string::npos || lv.find("hifi") != std::string::npos) out.knobStyle = KnobStyle::BrushedSilver;
      else if (lv.find("ring") != std::string::npos || lv.find("dual") != std::string::npos) out.knobStyle = KnobStyle::DualDeckRing;
      else out.knobStyle = KnobStyle::TonalMatte;
    } else if (k == "faderstyle") {
      const std::string lv = lowerStr(v);
      if (lv.find("hardpixel") != std::string::npos || lv.find("forgebit") != std::string::npos || lv.find("industrial") != std::string::npos) out.faderStyle = FaderStyle::HardpixelIndustrial;
      else if (lv.find("pixel") != std::string::npos || lv.find("bios") != std::string::npos) out.faderStyle = FaderStyle::PixelBios;
      else if (lv.find("pbr") != std::string::npos || lv.find("3d") != std::string::npos || lv.find("recess") != std::string::npos) out.faderStyle = FaderStyle::RecessedPbr3D;
      else if (lv.find("console") != std::string::npos || lv.find("vintage") != std::string::npos) out.faderStyle = FaderStyle::VintageConsole;
      else if (lv.find("seg") != std::string::npos || lv.find("vu") != std::string::npos || lv.find("ladder") != std::string::npos) out.faderStyle = FaderStyle::SegmentedVu;
      else if (lv.find("led") != std::string::npos) out.faderStyle = FaderStyle::LedBar;
      else out.faderStyle = FaderStyle::MatteBlock;
    } else if (k == "panelstyle") {
      const std::string lv = lowerStr(v);
      if (lv.find("hardpixel") != std::string::npos || lv.find("forgebit") != std::string::npos || lv.find("plate") != std::string::npos) out.panelStyle = PanelStyle::HardpixelPlate;
      else if (lv.find("pixel") != std::string::npos || lv.find("bios") != std::string::npos) out.panelStyle = PanelStyle::PixelBios;
      else if (lv.find("pbr") != std::string::npos || lv.find("3d") != std::string::npos || lv.find("recess") != std::string::npos) out.panelStyle = PanelStyle::RecessedPbr3D;
      else out.panelStyle = PanelStyle::FlatVector;
    } else if (k == "pbrfinish") {
      const std::string lv = lowerStr(v);
      if (lv.find("forgebit") != std::string::npos || lv.find("hardpixel") != std::string::npos || lv.find("iron") != std::string::npos) {
        out.pbrFinish = PbrFinish::ForgebitHardpixel;
      } else if (lv.find("cryo") != std::string::npos || lv.find("frost") != std::string::npos || lv.find("ice") != std::string::npos) {
        out.pbrFinish = PbrFinish::CryoGlassLab;
      } else if (lv.find("bios") != std::string::npos || lv.find("pixel") != std::string::npos) {
        out.pbrFinish = PbrFinish::BiosPixelGrid;
      } else if (lv.find("chroma") != std::string::npos || lv.find("prism") != std::string::npos || lv.find("ceramic") != std::string::npos) {
        out.pbrFinish = PbrFinish::ChromaStudio;
      } else if (lv.find("titanium") != std::string::npos || lv.find("oled") != std::string::npos || lv.find("carbon") != std::string::npos) {
        out.pbrFinish = PbrFinish::TitaniumOled;
      } else if (lv.find("gunmetal") != std::string::npos || lv.find("satin") != std::string::npos || lv.find("silver") != std::string::npos) {
        out.pbrFinish = PbrFinish::SatinGunmetal;
      } else if (lv.find("monolith") != std::string::npos || lv.find("minimal") != std::string::npos || lv.find("matte") != std::string::npos) {
        out.pbrFinish = PbrFinish::MonolithMinimal;
      } else if (lv.find("obsidian") != std::string::npos || lv.find("zone") != std::string::npos || lv.find("dark") != std::string::npos) {
        out.pbrFinish = PbrFinish::ObsidianZones;
      } else {
        out.pbrFinish = PbrFinish::None;
      }
    } else if (k == "colorpolicy") {
      const std::string lv = lowerStr(v);
      if (lv.find("enamel") != std::string::npos || lv.find("industrial") != std::string::npos) out.colorPolicy = ColorPolicy::IndustrialEnamel;
      else if (lv.find("force") != std::string::npos || lv.find("theme") != std::string::npos) out.colorPolicy = ColorPolicy::ForceTheme;
      else out.colorPolicy = ColorPolicy::Inherit;
    } else if (k == "modindicatorstyle") {
      const std::string lv = lowerStr(v);
      if (lv.find("dual") != std::string::npos || lv.find("edge") != std::string::npos) {
        out.modIndicatorStyle = ModIndicatorStyle::DualEdgeGlow;
      } else if (lv.find("optical") != std::string::npos || lv.find("dead") != std::string::npos || lv.find("fiber") != std::string::npos || lv.find("led") != std::string::npos) {
        out.modIndicatorStyle = ModIndicatorStyle::DeadFrontOptical;
      } else if (lv.find("rail") != std::string::npos) {
        out.modIndicatorStyle = ModIndicatorStyle::SideRail;
      } else if (lv.find("tick") != std::string::npos || lv.find("matrix") != std::string::npos) {
        out.modIndicatorStyle = ModIndicatorStyle::MicroTicks;
      } else if (lv.find("vintage") != std::string::npos || lv.find("filament") != std::string::npos) {
        out.modIndicatorStyle = ModIndicatorStyle::VintageFilament;
      } else {
        out.modIndicatorStyle = ModIndicatorStyle::Adaptive;
      }
    } else if (k == "oledglassgloss") {
      out.oledGlassGloss = parseBoolStr(v, true);
    } else if (k == "faderrimwidth") {
      try { out.faderRimWidth = std::clamp(std::stof(v), 0.5f, 3.0f); } catch (...) {}
    } else if (k == "borderradius") {
      try { out.borderRadius = std::clamp(std::stof(v), 0.0f, 14.0f); } catch (...) {}
    } else if (k == "panelgap") {
      try { out.panelGap = std::clamp(std::stof(v), 2.0f, 14.0f); } catch (...) {}
    } else if (k == "showsidecheeks") {
      out.showSideCheeks = parseBoolStr(v, true);
    } else if (k == "showtopvisualizers") {
      out.showTopVisualizers = parseBoolStr(v, false);
    } else if (k == "keypressstyle") {
      const std::string lv = lowerStr(v);
      out.keyPressStyle = (lv.find("shadow") != std::string::npos || lv.find("depress") != std::string::npos || lv.find("minimal") != std::string::npos)
                              ? KeyPressStyle::Shadow
                              : KeyPressStyle::Glow;
    } else if (k == "keypresscolor") {
      setCol(out.keyPressColor);
    } else if (k == "macrorangecolor") {
      setCol(out.macroRangeColor);
    } else if (k == "faderledstrip") {
      out.faderLedStrip = parseBoolStr(v, false);
    } else if (k == "usemonouifont") {
      out.useMonoUiFont = parseBoolStr(v, false);
    } else if (k == "usehardpixelbitmapfont" || k == "pixelfont") {
      out.useHardpixelBitmapFont = parseBoolStr(v, false);
    } else if (k == "pixelnearestfilter" || k == "nearestfilter") {
      out.pixelNearestFilter = parseBoolStr(v, false);
    } else if (k == "macrorangeimage") {
      out.macroRangeImagePath = folder / v;
    } else if (k == "jackimage") {
      out.jackImagePath = folder / v;
    } else if (k == "padimage") {
      out.padImagePath = folder / v;
    } else if (k == "knobimage") {
      out.knobImagePath = folder / v;
    } else if (k == "knobbaseimage") {
      out.knobBaseImagePath = folder / v;
    } else if (k == "knobbodyimage") {
      out.knobBodyImagePath = folder / v;
    } else if (k == "knoblightoverlayimage" || k == "knoblightimage") {
      out.knobLightOverlayImagePath = folder / v;
    } else if (k == "knobpointerimage") {
      out.knobPointerImagePath = folder / v;
    } else if (k == "fadercapimage") {
      out.faderCapImagePath = folder / v;
    } else if (k == "fadertrackimage") {
      out.faderTrackImagePath = folder / v;
    } else if (k == "switchonimage") {
      out.switchOnImagePath = folder / v;
    } else if (k == "switchoffimage") {
      out.switchOffImagePath = folder / v;
    } else if (k == "buttonimage") {
      out.buttonImagePath = folder / v;
    } else if (k == "oledframeimage") {
      out.oledFrameImagePath = folder / v;
    }
  };

  if (lowerStr(configFile.extension().string()) == ".json") {
    try {
      auto j = json::parse(text);
      if (!j.is_object()) return false;
      for (auto it = j.begin(); it != j.end(); ++it) {
        if (it.value().is_string()) applyKV(it.key(), it.value().get<std::string>());
        else if (it.value().is_boolean()) applyKV(it.key(), it.value().get<bool>() ? "true" : "false");
        else if (it.value().is_number()) applyKV(it.key(), std::to_string(it.value().get<double>()));
        else if (it.key() == "colors" && it.value().is_object()) {
          for (auto cit = it.value().begin(); cit != it.value().end(); ++cit) {
            if (cit.value().is_string()) applyKV(cit.key(), cit.value().get<std::string>());
          }
        }
      }
      return true;
    } catch (...) {
      return false;
    }
  }

  std::istringstream lines(text);
  std::string line;
  while (std::getline(lines, line)) {
    std::string t = trim(line);
    if (t.empty() || t[0] == '#' || t[0] == ';' || t.rfind("//", 0) == 0) continue;
    auto eq = t.find('=');
    if (eq == std::string::npos) eq = t.find(':');
    if (eq == std::string::npos) continue;
    applyKV(t.substr(0, eq), t.substr(eq + 1));
  }
  return true;
}

void ThemeEngine::loadBuiltInPacks() {
  userPacks_.clear();

  // 00A. Chroma Studio 3D — Stimulating pro-grade precision studio theme:
  // Deep midnight-slate satin ceramic chassis, 12-facet chamfered dials, frosted-alloy prism faders,
  // luminous semantic multi-color module spines, flush glass-matte buttons, ZERO bloat!
  {
    UserThemePack p;
    p.id = "builtin-chroma-studio";
    p.name = "Chroma 3D";
    p.author = "12-Facet Dials · Prism Faders · Chroma";
    p.bg = 0xFF0E131Du;        // Deep midnight-slate anodized chassis
    p.panel = 0xFF151C2Au;     // Refined slate faceplate with cool depth
    p.sectionBg = 0xFF101622u; // Clean dark-indigo satin module bay
    p.header = 0xFF0A0E17u;    // High-contrast precision top bar
    p.border = 0xFF28354Au;    // Crisp cool-slate hairline frame
    p.cheek = 0xFF131A26u;
    // Intentionally leave accent/accent2 unset? No, give vibrant default cyan + rose,
    // while drawSectionCard & controls preserve vivid per-module semantic accentOverride colors!
    p.accent = 0xFF22D3EEu;    // Vivid electric studio cyan
    p.accent2 = 0xFFF472B6u;   // Luminous studio rose-magenta secondary
    p.text = 0xFFF4F8FFu;      // Crisp high-legibility white-ice text
    p.dim = 0xFF8DA0B8u;       // Clean readable slate-blue secondary text
    p.lcdBg = 0xFF050810u;     // Deep sapphire-black glass OLED substrate
    p.lcdText = 0xFF38BDF8u;   // Electric sky-cyan OLED readout
    p.panelStyle = PanelStyle::RecessedPbr3D;
    p.pbrFinish = PbrFinish::ChromaStudio;
    p.knobStyle = KnobStyle::MachinedPbr3D;
    p.faderStyle = FaderStyle::RecessedPbr3D;
    p.modIndicatorStyle = ModIndicatorStyle::DualEdgeGlow;
    p.oledGlassGloss = true;
    p.borderRadius = 6.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Glow;
    p.keyPressColor = 0xFF22D3EEu;
    userPacks_.push_back(std::move(p));
  }

  // 00B. Titanium — Flagship dark bead-blasted titanium + glossy OLED glass + dead-front optical fiber LED windows
  // Zero white background, zero gold/copper: pure obsidian/graphite/titanium materials + vivid ice-cyan/emerald LEDs!
  {
    UserThemePack p;
    p.id = "builtin-titanium-oled";
    p.name = "Titanium";
    p.author = "Bead-Blasted Titanium · Glossy OLED";
    p.bg = 0xFF0E1116u;        // Deep obsidian titanium chassis outer frame
    p.panel = 0xFF151921u;     // Micro-blasted dark graphite faceplate
    p.sectionBg = 0xFF0B0E13u; // Countersunk dark anodized module bay
    p.header = 0xFF080A0Fu;    // Ultra-clean top bar
    p.border = 0xFF2B3342u;    // Cool machined titanium hairline bevel
    p.cheek = 0xFF12161Du;
    p.accent = 0xFF00D4FFu;    // Vivid optical ice-cyan primary LED
    p.accent2 = 0xFF34D399u;   // Crisp emerald secondary telemetry LED
    p.text = 0xFFF3F7FCu;      // Razor-clear studio legibility
    p.dim = 0xFF8E9BB0u;
    p.lcdBg = 0xFF03050Au;     // True deep OLED black substrate
    p.lcdText = 0xFF38E8FFu;   // Crisp cyan OLED phosphor
    p.panelStyle = PanelStyle::RecessedPbr3D;
    p.pbrFinish = PbrFinish::TitaniumOled;
    p.knobStyle = KnobStyle::MachinedPbr3D;
    p.faderStyle = FaderStyle::RecessedPbr3D;
    p.modIndicatorStyle = ModIndicatorStyle::DeadFrontOptical;
    p.oledGlassGloss = true;
    p.borderRadius = 5.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Glow;
    p.keyPressColor = 0xFF00D4FFu;
    userPacks_.push_back(std::move(p));
  }

  // 0A. Monolith — Minimalist universal architectural studio console (monochrome slate + restrained focus accents)
  {
    UserThemePack p;
    p.id = "builtin-monolith-matte";
    p.name = "Monolith";
    p.author = "Minimal Studio · Focus Accents";
    p.bg = 0xFF1A1D24u;        // Restrained satin matte graphite frame
    p.panel = 0xFF20242Cu;     // Subtle neutral panel chassis
    p.sectionBg = 0xFF12151Bu; // Clean recessed studio module well
    p.header = 0xFF0E1116u;
    p.border = 0xFF2F3643u;
    p.cheek = 0xFF1F232Bu;
    p.accent = 0xFFE8A44Au;    // Restrained warm studio tungsten accent (focus points only)
    p.accent2 = 0xFF67C6E3u;   // Subtle cool ice-blue secondary focus
    p.text = 0xFFEFF3F8u;
    p.dim = 0xFF8C96A6u;
    p.lcdBg = 0xFF090B10u;
    p.lcdText = 0xFFE8A44Au;
    p.panelStyle = PanelStyle::RecessedPbr3D;
    p.pbrFinish = PbrFinish::MonolithMinimal;
    p.knobStyle = KnobStyle::MachinedPbr3D;
    p.faderStyle = FaderStyle::RecessedPbr3D;
    p.modIndicatorStyle = ModIndicatorStyle::SideRail;
    p.oledGlassGloss = true;
    p.borderRadius = 5.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Shadow;
    userPacks_.push_back(std::move(p));
  }

  // 0B. Obsidian 3D — Brushed obsidian anodized steel, bold anodized color-zone headers & baked PBR CNC controls
  {
    UserThemePack p;
    p.id = "builtin-obsidian-3d";
    p.name = "Obsidian 3D";
    p.author = "Brushed Steel · Color Zones";
    p.bg = 0xFF1A1E26u;
    p.panel = 0xFF212630u;
    p.sectionBg = 0xFF101319u;
    p.header = 0xFF0E1117u;
    p.border = 0xFF3A4354u;
    p.cheek = 0xFF222730u;
    // Intentionally leave accent/accent2 unset so each instrument preserves its authentic color zones!
    p.text = 0xFFF3F6FAu;
    p.dim = 0xFF939EB2u;
    p.lcdBg = 0xFF07090Du;
    p.lcdText = 0xFF7DD3FCu;
    p.panelStyle = PanelStyle::RecessedPbr3D;
    p.pbrFinish = PbrFinish::ObsidianZones;
    p.knobStyle = KnobStyle::MachinedPbr3D;
    p.faderStyle = FaderStyle::RecessedPbr3D;
    p.modIndicatorStyle = ModIndicatorStyle::DeadFrontOptical;
    p.oledGlassGloss = true;
    p.borderRadius = 6.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Shadow;
    userPacks_.push_back(std::move(p));
  }

  // 0C. Satin Gunmetal — Brushed titanium-gunmetal chassis, warm bronze bevel frames & CNC silver aluminum knobs (hidden in gallery)
  {
    UserThemePack p;
    p.id = "builtin-gunmetal-3d";
    p.name = "Gunmetal";
    p.author = "Brushed Titanium · CNC Silver";
    p.bg = 0xFF303742u;
    p.panel = 0xFF3A424Fu;
    p.sectionBg = 0xFF1C2129u;
    p.header = 0xFF161B22u;
    p.border = 0xFF636E80u;
    p.cheek = 0xFF2A303Bu;
    p.accent = 0xFFF59E0Bu;
    p.accent2 = 0xFF2DD4BFu;
    p.text = 0xFFF4F7FBu;
    p.dim = 0xFFA5B0C2u;
    p.lcdBg = 0xFF0D1117u;
    p.lcdText = 0xFF5EEAD4u;
    p.panelStyle = PanelStyle::RecessedPbr3D;
    p.pbrFinish = PbrFinish::SatinGunmetal;
    p.knobStyle = KnobStyle::MachinedPbr3D;
    p.faderStyle = FaderStyle::RecessedPbr3D;
    p.modIndicatorStyle = ModIndicatorStyle::DeadFrontOptical;
    p.oledGlassGloss = true;
    p.borderRadius = 6.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Shadow;
    userPacks_.push_back(std::move(p));
  }

  // 1. Bakelite — rich walnut/copper console with 10-flute bakelite knobs, concave console faders & shadow keys
  {
    UserThemePack p;
    p.id = "builtin-bakelite-1974";
    p.name = "Bakelite";
    p.author = "Fluted Knobs · Walnut Console";
    p.bg = 0xFF14110Eu;
    p.panel = 0xFF1F1A15u;
    p.sectionBg = 0xFF181410u;
    p.header = 0xFF0F0C09u;
    p.border = 0xFF473A2Cu;
    p.cheek = 0xFF5C3317u;
    p.accent = 0xFFD97706u;
    p.accent2 = 0xFF38BDF8u;
    p.text = 0xFFFAF3E6u;
    p.dim = 0xFFB8A994u;
    p.lcdBg = 0xFF120E0Au;
    p.lcdText = 0xFFF59E0Bu;
    p.knobStyle = KnobStyle::VintageFluted;
    p.faderStyle = FaderStyle::VintageConsole;
    p.modIndicatorStyle = ModIndicatorStyle::VintageFilament;
    p.oledGlassGloss = true;
    p.borderRadius = 4.0f;
    p.showSideCheeks = true;
    p.keyPressStyle = KeyPressStyle::Shadow;
    userPacks_.push_back(std::move(p));
  }

  // 2. Silver Hi-Fi — industrial CNC machined aluminum knobs, anodized steel chassis, vermilion accents & shadow keys
  {
    UserThemePack p;
    p.id = "builtin-silver-hifi";
    p.name = "Silver Hi-Fi";
    p.author = "CNC Aluminum · Console";
    p.bg = 0xFF15181Du;
    p.panel = 0xFF1F242Cu;
    p.sectionBg = 0xFF191E25u;
    p.header = 0xFF101318u;
    p.border = 0xFF3C4552u;
    p.cheek = 0xFF2B323Du;
    p.accent = 0xFFF97316u;
    p.accent2 = 0xFF94A3B8u;
    p.text = 0xFFF8FAFCu;
    p.dim = 0xFF9CA3AFu;
    p.lcdBg = 0xFF0D1117u;
    p.lcdText = 0xFFFDBA74u;
    p.knobStyle = KnobStyle::BrushedSilver;
    p.faderStyle = FaderStyle::VintageConsole;
    p.modIndicatorStyle = ModIndicatorStyle::DeadFrontOptical;
    p.oledGlassGloss = true;
    p.borderRadius = 3.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Shadow;
    userPacks_.push_back(std::move(p));
  }

  // 3. Matrix LED — modular obsidian rack with OLED rings, LED faders & minimalist glow keybed
  {
    UserThemePack p;
    p.id = "builtin-cyber-matrix";
    p.name = "Matrix LED";
    p.author = "OLED Ring · LED Faders";
    p.bg = 0xFF070A10u;
    p.panel = 0xFF0E1420u;
    p.sectionBg = 0xFF0A0F18u;
    p.header = 0xFF05080Du;
    p.border = 0xFF1E3A5Fu;
    p.cheek = 0xFF0D1B2Au;
    p.accent = 0xFF06B6D4u;
    p.accent2 = 0xFFD946EFu;
    p.text = 0xFFECFEFFu;
    p.dim = 0xFF67A9C2u;
    p.lcdBg = 0xFF04070Cu;
    p.lcdText = 0xFF22D3EEu;
    p.knobStyle = KnobStyle::DualDeckRing;
    p.faderStyle = FaderStyle::SegmentedVu;
    p.modIndicatorStyle = ModIndicatorStyle::MicroTicks;
    p.oledGlassGloss = true;
    p.borderRadius = 2.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Glow;
    p.keyPressColor = 0xFF06B6D4u;
    p.useMonoUiFont = true;
    userPacks_.push_back(std::move(p));
  }

  // 4. Cryo Glass — Arctic frosted sapphire glass 3D PBR + brushed cryo-silver dials + Dosis SIL OFL typography
  {
    UserThemePack p;
    p.id = "builtin-cryo-glass";
    p.name = "Cryo Glass";
    p.author = "Frosted Sapphire 3D · Dosis";
    p.bg = 0xFF070D16u;        // Deep arctic cryogenic chamber frame
    p.panel = 0xFF0C1524u;     // Frosted sapphire-slate faceplate
    p.sectionBg = 0xFF09111Du; // Translucent cryo glass module well
    p.header = 0xFF050A12u;    // Precision cold-lab top bar
    p.border = 0xFF1F3B5Cu;    // Crisp ice-blue glass bevel
    p.cheek = 0xFF0B1626u;
    p.accent = 0xFF38E8FFu;    // Cryogenic ice-cyan primary
    p.accent2 = 0xFFA78BFAu;   // Arctic violet secondary
    p.text = 0xFFEFF8FFu;      // Crystal-clear white-ice text
    p.dim = 0xFF7FA4C4u;       // Cool glacial slate secondary text
    p.lcdBg = 0xFF030810u;     // Sub-zero optical display substrate
    p.lcdText = 0xFF7DF9FFu;   // Luminous arctic readout
    p.panelStyle = PanelStyle::RecessedPbr3D;
    p.pbrFinish = PbrFinish::CryoGlassLab;
    p.knobStyle = KnobStyle::MachinedPbr3D;
    p.faderStyle = FaderStyle::RecessedPbr3D;
    p.modIndicatorStyle = ModIndicatorStyle::DualEdgeGlow;
    p.oledGlassGloss = true;
    p.borderRadius = 6.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Glow;
    p.keyPressColor = 0xFF38E8FFu;
    p.preferredFontMode = FontMode::Dosis;
    userPacks_.push_back(std::move(p));
  }

  // 5. Pixel Term — Refined dark retro BIOS terminal aesthetic: zero OLED glass, zero glow, zero gradients,
  // strict 2x2 pixel-grid aligned Bresenham dials/faders/pads/keybed, 3270 terminal font & per-instrument color accents!
  {
    UserThemePack p;
    p.id = "builtin-bios-pixel";
    p.name = "VibeVOS";
    p.author = "2px Pixel Grid · Per-Synth Colors";
    p.bg = 0xFF090C12u;        // Deep dark-slate BIOS chassis
    p.panel = 0xFF0E131Du;     // Crisp dark terminal faceplate
    p.sectionBg = 0xFF0A0E16u; // Sharp BIOS module box
    p.header = 0xFF141C2Au;    // Distinct dark-steel BIOS header strip
    p.border = 0xFF4A5B78u;    // Clean crisp VGA slate border
    p.cheek = 0xFF090C12u;
    // Intentionally leave accent, accent2 & keyPressColor unset so every instrument keeps its own colorscheme!
    p.text = 0xFFE6EEF8u;      // High-contrast crisp terminal white
    p.dim = 0xFF7B8EA8u;       // Readable cool-slate secondary text
    p.lcdBg = 0xFF04060Au;     // Pure flat CRT black (zero gloss!)
    p.lcdText = 0xFF5EEAD4u;   // Crisp phosphor readout
    p.panelStyle = PanelStyle::PixelBios;
    p.pbrFinish = PbrFinish::BiosPixelGrid;
    p.knobStyle = KnobStyle::PixelBios;
    p.faderStyle = FaderStyle::PixelBios;
    p.modIndicatorStyle = ModIndicatorStyle::MicroTicks;
    p.oledGlassGloss = false;
    p.borderRadius = 0.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Glow;
    p.useMonoUiFont = true;
    p.preferredFontMode = FontMode::Terminal3270;
    userPacks_.push_back(std::move(p));
  }

  // 6. Forgebit — Hi-Bit Hardpixel Industrial flagship: forged dark steel armor plates with 45-deg
  // chamfers & corner hex bolts, Bayer 4x4 ordered dithering, zero-aliasing bitmap pixel font,
  // 5-layer light-locked rotating gear knobs & per-instrument weathered enamel color zones!
  {
    UserThemePack p;
    p.id = "builtin-forgebit";
    p.name = "Forgebit";
    p.author = "Hardpixel Steel · Layered Knobs";
    p.bg = 0xFF13161Au;        // Deep cast-iron structural chassis
    p.panel = 0xFF1E2228u;     // Forged gunmetal main faceplate
    p.sectionBg = 0xFF191D23u; // Weathered dark steel module bay
    p.header = 0xFF121519u;    // Heavy riveted top deck
    p.border = 0xFF424B57u;    // Machined steel bevel frame
    p.cheek = 0xFF15181Cu;
    // Intentionally leave accent, accent2 & keyPressColor unset so every instrument pulls its
    // own default colorscheme and harmonizes it into weathered industrial enamel!
    p.text = 0xFFEAE5D8u;      // High-contrast off-white technical silkscreen ink
    p.dim = 0xFF9098A4u;       // Crisp cool-steel secondary ink
    p.lcdBg = 0xFF0A0D10u;     // Recessed matte CRT display substrate (zero white gloss!)
    p.lcdText = 0xFFF2AE38u;   // Warm industrial amber phosphor readout
    p.panelStyle = PanelStyle::HardpixelPlate;
    p.pbrFinish = PbrFinish::ForgebitHardpixel;
    p.knobStyle = KnobStyle::HardpixelLayered;
    p.faderStyle = FaderStyle::HardpixelIndustrial;
    p.colorPolicy = ColorPolicy::IndustrialEnamel;
    p.modIndicatorStyle = ModIndicatorStyle::MicroTicks;
    p.oledGlassGloss = false;
    p.borderRadius = 0.0f;
    p.panelGap = 6.0f;
    p.showSideCheeks = false;
    p.keyPressStyle = KeyPressStyle::Glow;
    p.useHardpixelBitmapFont = true;
    p.pixelNearestFilter = true;
    userPacks_.push_back(std::move(p));
  }
}

void ThemeEngine::reloadUserPacks() {
  loadBuiltInPacks();
  if (!presetManager_) return;
  std::error_code ec;
  const fs::path themesRoot = presetManager_->getThemesDir();
  if (!fs::is_directory(themesRoot, ec)) {
    loadActivePackResources();
    return;
  }

  std::vector<UserThemePack> diskPacks;
  std::vector<std::string> seenIds;
  auto scanDir = [&](auto&& self, const fs::path& dir, int depth) -> void {
    if (depth > 3) return;
    std::error_code lec;
    fs::path cfg = dir / "theme.json";
    if (!fs::is_regular_file(cfg, lec)) cfg = dir / "theme.txt";
    if (dir != themesRoot && fs::is_regular_file(cfg, lec)) {
      UserThemePack pack;
      if (parsePackConfig(dir, cfg, pack)) {
        if (std::find(seenIds.begin(), seenIds.end(), pack.id) == seenIds.end()) {
          seenIds.push_back(pack.id);
          diskPacks.push_back(std::move(pack));
        }
      }
      return;
    }
    for (const auto& entry : fs::directory_iterator(dir, lec)) {
      if (!entry.is_directory(lec)) continue;
      const std::string fname = lowerStr(entry.path().filename().string());
      if (fname == "colorthemes" || fname == "layouts") continue;
      self(self, entry.path(), depth + 1);
    }
  };
  scanDir(scanDir, themesRoot, 0);

  std::sort(diskPacks.begin(), diskPacks.end(), [](const UserThemePack& a, const UserThemePack& b) {
    return a.name < b.name;
  });
  for (auto& dp : diskPacks) {
    userPacks_.push_back(std::move(dp));
  }
  loadActivePackResources();
}

void ThemeEngine::loadActivePackResources() {
  hasPackSans_ = false;
  hasPackMono_ = false;
  hasPackBg_ = false;
  hasPackPanel_ = false;
  hasPackLogo_ = false;
  hasPackMacroRange_ = false;
  hasPackJack_ = false;
  hasPackPad_ = false;
  hasPackKnob_ = false;
  hasPackKnobBase_ = false;
  hasPackKnobBody_ = false;
  hasPackKnobLightOverlay_ = false;
  hasPackKnobPointer_ = false;
  hasPackFaderCap_ = false;
  hasPackFaderTrack_ = false;
  hasPackSwitchOn_ = false;
  hasPackSwitchOff_ = false;
  hasPackButton_ = false;
  hasPackOledFrame_ = false;
  if (activePackId_.empty()) return;

  for (const auto& p : userPacks_) {
    if (p.id != activePackId_) continue;
    hasPackSans_ = loadFaceFromPath(packSans_, p.fontPath);
    hasPackMono_ = loadFaceFromPath(packMono_, p.monoFontPath);
    std::error_code ec;
    auto tryLoad = [&](const fs::path& fp, BLImage& dst, bool& flag) {
      if (!fp.empty() && fs::is_regular_file(fp, ec)) {
        flag = (dst.read_from_file(fp.string().c_str()) == BL_SUCCESS);
      }
    };
    tryLoad(p.backgroundImagePath, packBgImg_, hasPackBg_);
    tryLoad(p.panelImagePath, packPanelImg_, hasPackPanel_);
    tryLoad(p.logoImagePath, packLogoImg_, hasPackLogo_);
    tryLoad(p.macroRangeImagePath, packMacroRangeImg_, hasPackMacroRange_);
    tryLoad(p.jackImagePath, packJackImg_, hasPackJack_);
    tryLoad(p.padImagePath, packPadImg_, hasPackPad_);
    tryLoad(p.knobImagePath, packKnobImg_, hasPackKnob_);
    tryLoad(p.knobBaseImagePath, packKnobBaseImg_, hasPackKnobBase_);
    tryLoad(p.knobBodyImagePath, packKnobBodyImg_, hasPackKnobBody_);
    tryLoad(p.knobLightOverlayImagePath, packKnobLightOverlayImg_, hasPackKnobLightOverlay_);
    tryLoad(p.knobPointerImagePath, packKnobPointerImg_, hasPackKnobPointer_);
    tryLoad(p.faderCapImagePath, packFaderCapImg_, hasPackFaderCap_);
    tryLoad(p.faderTrackImagePath, packFaderTrackImg_, hasPackFaderTrack_);
    tryLoad(p.switchOnImagePath, packSwitchOnImg_, hasPackSwitchOn_);
    tryLoad(p.switchOffImagePath, packSwitchOffImg_, hasPackSwitchOff_);
    tryLoad(p.buttonImagePath, packButtonImg_, hasPackButton_);
    tryLoad(p.oledFrameImagePath, packOledFrameImg_, hasPackOledFrame_);
    break;
  }
}

void ThemeEngine::setActiveLayout(const std::string& id) {
  activeLayoutId_ = id;
  saveSettingsToDisk();
}

void ThemeEngine::setActivePack(const std::string& packId) {
  std::string normalized = packId;
  if (normalized == "builtin-midnight-amber") normalized = "builtin-obsidian-studio";
  else if (normalized == "builtin-nordic-lab") normalized = "builtin-silver-hifi";
  else if (normalized == "builtin-synthwave-dusk") normalized = "builtin-cyber-matrix";
  else if (normalized == "builtin-tweed-valve") normalized = "builtin-bakelite-1974";

  if (!normalized.empty()) {
    bool found = false;
    for (const auto& p : userPacks_) {
      if (p.id == normalized) {
        found = true;
        break;
      }
    }
    if (!found) normalized.clear();
  }

  activePackId_ = normalized;
  loadActivePackResources();
  for (const auto& p : userPacks_) {
    if (p.id == activePackId_) {
      if (p.uiScale.has_value()) uiScale_ = *p.uiScale;
      if (p.sidebarMode.has_value()) sidebarMode_ = *p.sidebarMode;
      break;
    }
  }
  saveSettingsToDisk();
}

void ThemeEngine::setFontMode(FontMode mode) {
  fontMode_ = mode;
  saveSettingsToDisk();
}

void ThemeEngine::setSidebarMode(SidebarMode mode) {
  sidebarMode_ = mode;
  saveSettingsToDisk();
}

void ThemeEngine::setUiScale(float scale) {
  uiScale_ = std::clamp(scale, 0.75f, 1.50f);
  saveSettingsToDisk();
}

Palette ThemeEngine::basePaletteFor(const std::string& instrumentId) const {
  if (auto it = colorThemes_.find(instrumentId); it != colorThemes_.end()) return it->second;
  if (auto it = colorThemes_.find("modelv"); it != colorThemes_.end()) return it->second;
  return Palette{};
}

ResolvedTheme ThemeEngine::resolve(const std::string& instrumentId) const {
  ResolvedTheme out;
  out.colors = basePaletteFor(instrumentId);

  const LayoutSpec* lay = &layouts_.front();
  for (const auto& l : layouts_) {
    if (l.id == activeLayoutId_) {
      lay = &l;
      break;
    }
  }
  out.knobStyle = lay->knobStyle;
  out.faderStyle = lay->faderStyle;
  out.showTopVisualizers = lay->showTopVisualizers;
  out.showSideCheeks = lay->showSideCheeks;
  out.borderRadius = lay->borderRadius;
  out.panelGap = lay->panelGap;
  out.faderRimWidth = lay->faderRimWidth;

  if (!activePackId_.empty()) {
    for (const auto& p : userPacks_) {
      if (p.id != activePackId_) continue;
      if (p.bg) out.colors.bg = *p.bg;
      if (p.panel) out.colors.panel = *p.panel;
      if (p.sectionBg) out.colors.sectionBg = *p.sectionBg;
      if (p.header) out.colors.header = *p.header;
      if (p.border) out.colors.border = *p.border;
      if (p.cheek) out.colors.cheek = *p.cheek;
      if (p.accent) out.colors.accent = *p.accent;
      if (p.accent2) out.colors.accent2 = *p.accent2;
      if (p.text) out.colors.text = *p.text;
      if (p.dim) out.colors.dim = *p.dim;
      if (p.lcdBg) out.colors.lcdBg = *p.lcdBg;
      if (p.lcdText) out.colors.lcdText = *p.lcdText;
      if (p.knobStyle) out.knobStyle = *p.knobStyle;
      if (p.faderStyle) out.faderStyle = *p.faderStyle;
      if (p.panelStyle) out.panelStyle = *p.panelStyle;
      if (p.pbrFinish) out.pbrFinish = *p.pbrFinish;
      if (p.colorPolicy) out.colorPolicy = *p.colorPolicy;
      if (p.modIndicatorStyle) out.modIndicatorStyle = *p.modIndicatorStyle;
      if (p.oledGlassGloss) out.oledGlassGloss = *p.oledGlassGloss;
      if (p.faderRimWidth) out.faderRimWidth = *p.faderRimWidth;
      if (p.borderRadius) out.borderRadius = *p.borderRadius;
      if (p.panelGap) out.panelGap = *p.panelGap;
      if (p.showSideCheeks) out.showSideCheeks = *p.showSideCheeks;
      if (p.showTopVisualizers) out.showTopVisualizers = *p.showTopVisualizers;
      if (p.fontScale) out.fontScale = *p.fontScale;
      if (p.keyPressStyle) out.keyPressStyle = *p.keyPressStyle;
      if (p.keyPressColor) out.keyPressColor = *p.keyPressColor;
      if (p.macroRangeColor) out.macroRangeColor = *p.macroRangeColor;
      if (p.faderLedStrip) out.faderLedStrip = *p.faderLedStrip;
      if (p.useMonoUiFont) out.useMonoUiFont = *p.useMonoUiFont;
      if (p.useHardpixelBitmapFont) out.useHardpixelBitmapFont = *p.useHardpixelBitmapFont;
      if (p.pixelNearestFilter) out.pixelNearestFilter = *p.pixelNearestFilter;
      out.panelOpacity = p.panelOpacity;
      if (hasPackBg_) out.bgImage = &packBgImg_;
      if (hasPackPanel_) out.panelImage = &packPanelImg_;
      if (hasPackLogo_) out.logoImage = &packLogoImg_;
      if (hasPackMacroRange_) out.macroRangeImage = &packMacroRangeImg_;
      if (hasPackJack_) out.jackImage = &packJackImg_;
      if (hasPackPad_) out.padImage = &packPadImg_;
      if (hasPackKnob_) out.knobImage = &packKnobImg_;
      if (hasPackKnobBase_) out.knobBaseImage = &packKnobBaseImg_;
      if (hasPackKnobBody_) out.knobBodyImage = &packKnobBodyImg_;
      if (hasPackKnobLightOverlay_) out.knobLightOverlayImage = &packKnobLightOverlayImg_;
      if (hasPackKnobPointer_) out.knobPointerImage = &packKnobPointerImg_;
      if (hasPackFaderCap_) out.faderCapImage = &packFaderCapImg_;
      if (hasPackFaderTrack_) out.faderTrackImage = &packFaderTrackImg_;
      if (hasPackSwitchOn_) out.switchOnImage = &packSwitchOnImg_;
      if (hasPackSwitchOff_) out.switchOffImage = &packSwitchOffImg_;
      if (hasPackButton_) out.buttonImage = &packButtonImg_;
      if (hasPackOledFrame_) out.oledFrameImage = &packOledFrameImg_;
      break;
    }
  }
  if (modIndicatorOverride_ != ModIndicatorStyle::Adaptive) {
    out.modIndicatorStyle = modIndicatorOverride_;
  }
  return out;
}

BLFont ThemeEngine::makeSansFont(float logicalSize, bool bold, bool medium) const {
  float scale = 1.0f;
  bool useMono = false;
  FontMode effectiveMode = fontMode_;
  if (!activePackId_.empty()) {
    for (const auto& p : userPacks_) {
      if (p.id != activePackId_) continue;
      if (p.fontScale) scale = *p.fontScale;
      if (p.useMonoUiFont && *p.useMonoUiFont) useMono = true;
      if (p.preferredFontMode) {
        effectiveMode = *p.preferredFontMode;
      }
      break;
    }
  }
  if (effectiveMode == FontMode::Terminal3270 && !hasPackSans_) {
    return makeMonoFont(logicalSize, bold);
  }
  if (useMono && !hasPackSans_ && effectiveMode != FontMode::Dosis) {
    return makeMonoFont(logicalSize * 0.94f, bold);
  }
  const float sz = std::max(6.0f, logicalSize * scale);
  BLFont f;
  if (hasPackSans_) {
    f.create_from_face(packSans_, sz);
    return f;
  }
  if (effectiveMode == FontMode::Dosis) {
    const BLFontFace& face = bold ? (dosisBold_.is_valid() ? dosisBold_ : sansBold_)
                                  : (dosisMedium_.is_valid() ? dosisMedium_ : sansMedium_);
    f.create_from_face(face, sz * 1.08f);
    return f;
  }
  if (effectiveMode == FontMode::SystemUi) {
    const BLFontFace& face = bold ? (sysSansBold_.is_valid() ? sysSansBold_ : sansBold_)
                                  : (sysSansRegular_.is_valid() ? sysSansRegular_ : sansRegular_);
    f.create_from_face(face, sz);
    return f;
  }
  const BLFontFace& face = bold ? sansBold_ : (medium ? sansMedium_ : sansRegular_);
  f.create_from_face(face, sz);
  return f;
}

BLFont ThemeEngine::makeMonoFont(float logicalSize, bool bold) const {
  float scale = 1.0f;
  FontMode effectiveMode = fontMode_;
  if (!activePackId_.empty()) {
    for (const auto& p : userPacks_) {
      if (p.id != activePackId_) continue;
      if (p.fontScale) scale = *p.fontScale;
      if (p.preferredFontMode) {
        effectiveMode = *p.preferredFontMode;
      }
      break;
    }
  }
  const float sz = std::max(6.0f, logicalSize * scale);
  BLFont f;
  if (hasPackMono_) {
    f.create_from_face(packMono_, sz);
    return f;
  }
  if (effectiveMode == FontMode::Terminal3270) {
    const BLFontFace& face = monoBold_.is_valid() ? monoBold_ : (term3270_.is_valid() ? term3270_ : monoRegular_);
    const float snappedSz = std::max(8.0f, std::round(sz * 1.04f * 0.5f) * 2.0f);
    f.create_from_face(face, snappedSz);
    return f;
  }
  if (effectiveMode == FontMode::SystemUi) {
    const BLFontFace& face = bold ? (sysMonoBold_.is_valid() ? sysMonoBold_ : monoBold_)
                                  : (sysMonoRegular_.is_valid() ? sysMonoRegular_ : monoRegular_);
    f.create_from_face(face, sz);
    return f;
  }
  f.create_from_face(bold ? monoBold_ : monoRegular_, sz);
  return f;
}

const BLImage& ThemeEngine::microGrainTile() const {
  if (!hasMicroGrain_) {
    hasMicroGrain_ = true;
    constexpr int kS = 128;
    microGrainTile_.create(kS, kS, BL_FORMAT_PRGB32);
    BLImageData data{};
    if (microGrainTile_.make_mutable(&data) == BL_SUCCESS) {
      uint32_t rng = 0x9E3779B9u;
      for (int y = 0; y < kS; ++y) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
        for (int x = 0; x < kS; ++x) {
          rng = rng * 1664525u + 1013904223u;
          const uint32_t v = (rng >> 24) & 0xFFu;
          row[x] = 0xFF000000u | (v << 16) | (v << 8) | v;
        }
      }
    }
  }
  return microGrainTile_;
}

const BLImage& ThemeEngine::brushedMetalTile() const {
  if (!hasBrushedMetal_) {
    hasBrushedMetal_ = true;
    constexpr int kW = 256;
    constexpr int kH = 128;
    brushedMetalTile_.create(kW, kH, BL_FORMAT_PRGB32);
    BLImageData data{};
    if (brushedMetalTile_.make_mutable(&data) == BL_SUCCESS) {
      uint32_t rng = 0xB7E15163u;
      for (int y = 0; y < kH; ++y) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
        rng = rng * 1664525u + 1013904223u;
        const float lineBase = 96.0f + static_cast<float>((rng >> 24) & 0x7Fu);
        float streak = lineBase;
        for (int x = 0; x < kW; ++x) {
          rng = rng * 1664525u + 1013904223u;
          const float jitter = static_cast<float>((rng >> 24) & 0xFFu);
          // Long horizontal brushed anodized metal streaks (92% coherence along X)
          streak = streak * 0.92f + (lineBase * 0.72f + jitter * 0.28f) * 0.08f;
          const uint32_t v = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(streak)), 0, 255));
          row[x] = 0xFF000000u | (v << 16) | (v << 8) | v;
        }
      }
    }
  }
  return brushedMetalTile_;
}

void ThemeEngine::loadSettingsFromDisk() {
  if (!presetManager_) return;
  const fs::path p = presetManager_->getBaseDir() / "ui-settings.json";
  std::ifstream ifs(p);
  if (!ifs) return;
  try {
    json j = json::parse(ifs);
    activeLayoutId_ = j.value("layout", activeLayoutId_);
    activePackId_ = j.value("pack", activePackId_);
    if (activePackId_ == "builtin-midnight-amber" || activePackId_ == "builtin-obsidian-studio") activePackId_ = "builtin-obsidian-3d";
    else if (activePackId_ == "builtin-nordic-lab") activePackId_ = "builtin-silver-hifi";
    else if (activePackId_ == "builtin-synthwave-dusk" || activePackId_ == "builtin-phosphor-crt") activePackId_ = "builtin-cyber-matrix";
    else if (activePackId_ == "builtin-tweed-valve") activePackId_ = "builtin-bakelite-1974";
    if (!activePackId_.empty()) {
      bool found = false;
      for (const auto& pk : userPacks_) {
        if (pk.id == activePackId_) { found = true; break; }
      }
      if (!found) activePackId_.clear();
    }
    const std::string fm = j.value("fontMode", "default");
    if (fm == "system-ui" || fm == "system") fontMode_ = FontMode::SystemUi;
    else if (fm == "dosis") fontMode_ = FontMode::Dosis;
    else if (fm == "terminal3270" || fm == "3270") fontMode_ = FontMode::Terminal3270;
    else fontMode_ = FontMode::Default;
    sidebarMode_ = (j.value("sidebarMode", "top-retractable") == "side-panel") ? SidebarMode::SidePanel : SidebarMode::TopRetractable;
    multiMacroMode_ = (j.value("multiMacroMode", "white") == "split") ? MultiMacroColorMode::SplitColors : MultiMacroColorMode::WhiteLed;
    const std::string ms = j.value("modIndicatorStyle", "auto");
    if (ms == "optical-slot") modIndicatorOverride_ = ModIndicatorStyle::DeadFrontOptical;
    else if (ms == "backlit-ticks") modIndicatorOverride_ = ModIndicatorStyle::MicroTicks;
    else if (ms == "dual-edge") modIndicatorOverride_ = ModIndicatorStyle::DualEdgeGlow;
    else modIndicatorOverride_ = ModIndicatorStyle::Adaptive;
    uiScale_ = std::clamp(j.value("uiScale", 1.0f), 0.75f, 1.50f);
  } catch (...) {
  }
}

void ThemeEngine::setMultiMacroMode(MultiMacroColorMode mode) {
  multiMacroMode_ = mode;
  saveSettingsToDisk();
}

void ThemeEngine::setModIndicatorOverride(ModIndicatorStyle style) {
  modIndicatorOverride_ = style;
  saveSettingsToDisk();
}

void ThemeEngine::saveSettingsToDisk() const {
  if (!presetManager_) return;
  const fs::path p = presetManager_->getBaseDir() / "ui-settings.json";
  std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
  if (!ofs) return;
  const char* msStr = "auto";
  if (modIndicatorOverride_ == ModIndicatorStyle::DeadFrontOptical) msStr = "optical-slot";
  else if (modIndicatorOverride_ == ModIndicatorStyle::MicroTicks) msStr = "backlit-ticks";
  else if (modIndicatorOverride_ == ModIndicatorStyle::DualEdgeGlow) msStr = "dual-edge";
  const char* fmStr = "default";
  if (fontMode_ == FontMode::SystemUi) fmStr = "system-ui";
  else if (fontMode_ == FontMode::Dosis) fmStr = "dosis";
  else if (fontMode_ == FontMode::Terminal3270) fmStr = "terminal3270";
  json j = {
      {"layout", activeLayoutId_},
      {"pack", activePackId_},
      {"fontMode", fmStr},
      {"sidebarMode", sidebarMode_ == SidebarMode::SidePanel ? "side-panel" : "top-retractable"},
      {"multiMacroMode", multiMacroMode_ == MultiMacroColorMode::SplitColors ? "split" : "white"},
      {"modIndicatorStyle", msStr},
      {"uiScale", uiScale_},
  };
  ofs << j.dump(2);
}

} // namespace VibeVolt::Ui
