#pragma once

#include "HardpixelSprites.h"
#include "SkinSurfaces.h"
#include "NovaBank.h"
#include "PbrSpriteBank.h"

#include <blend2d/blend2d.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace VibeVolt {
class PresetManager;
}

namespace VibeVolt::Ui {

enum class KnobStyle { TonalMatte, DualDeckRing, VintageFluted, ChickenHead, BrushedSilver, MachinedPbr3D, PixelBios, HardpixelLayered };
enum class FaderStyle { MatteBlock, LedBar, VintageConsole, SegmentedVu, RecessedPbr3D, PixelBios, HardpixelIndustrial };
enum class PanelStyle { FlatVector, RecessedPbr3D, PixelBios, HardpixelPlate, Volt, Plotter, Orbit, Cockpit, Vector, Nova };
enum class PbrFinish { None, ObsidianZones, SatinGunmetal, MonolithMinimal, CryoGlassLab, BiosPixelGrid, ForgebitHardpixel };
enum class ColorPolicy { Inherit, IndustrialEnamel, ForceTheme };
enum class ModIndicatorStyle { Adaptive, DeadFrontOptical, SideRail, MicroTicks, VintageFilament, DualEdgeGlow };
enum class SidebarMode { TopRetractable, SidePanel };
enum class FontMode { Default, SystemUi, Dosis, Terminal3270 };
enum class KeyPressStyle { Glow, Shadow };

struct Palette {
  uint32_t bg = 0xFF0E1015u;
  uint32_t panel = 0xFF161A22u;
  uint32_t sectionBg = 0xFF12151Cu;
  uint32_t header = 0xFF0B0D12u;
  uint32_t border = 0xFF2B3242u;
  uint32_t cheek = 0xFF2B1D14u;
  uint32_t accent = 0xFFE08B38u;
  uint32_t accent2 = 0xFF38BDF8u;
  uint32_t text = 0xFFF1F5F9u;
  uint32_t dim = 0xFF8B96ABu;
  uint32_t lcdBg = 0xFF080D10u;
  uint32_t lcdText = 0xFF5EEAD4u;
};

struct LayoutSpec {
  std::string id;
  std::string code; // "A" | "B"
  std::string name;
  std::string description;
  KnobStyle knobStyle = KnobStyle::TonalMatte;
  FaderStyle faderStyle = FaderStyle::MatteBlock;
  bool showTopVisualizers = false;
  bool showSideCheeks = true;
  float borderRadius = 6.0f;
  float panelGap = 6.0f;
  float faderRimWidth = 1.5f;
};

struct UserThemePack {
  std::string id;
  std::string name;
  std::string author;
  std::filesystem::path folderPath;
  std::string baseLayout;

  std::optional<uint32_t> bg, panel, sectionBg, header, border, cheek;
  std::optional<uint32_t> accent, accent2, text, dim, lcdBg, lcdText;

  std::optional<float> uiScale;
  std::optional<float> fontScale;
  std::optional<SidebarMode> sidebarMode;
  std::optional<KnobStyle> knobStyle;
  std::optional<FaderStyle> faderStyle;
  std::optional<PanelStyle> panelStyle;
  std::optional<PbrFinish> pbrFinish;
  std::optional<ColorPolicy> colorPolicy;
  std::optional<ModIndicatorStyle> modIndicatorStyle;
  std::optional<bool> oledGlassGloss;
  std::optional<float> faderRimWidth;
  std::optional<float> borderRadius;
  std::optional<float> panelGap;
  std::optional<bool> showSideCheeks;
  std::optional<bool> showTopVisualizers;
  std::optional<KeyPressStyle> keyPressStyle;
  std::optional<uint32_t> keyPressColor;
  std::optional<uint32_t> macroRangeColor;
  std::optional<bool> faderLedStrip;
  std::optional<bool> useMonoUiFont;
  std::optional<bool> useHardpixelBitmapFont;
  std::optional<bool> pixelNearestFilter;
  std::optional<FontMode> preferredFontMode;

  float panelOpacity = 0.22f;
  std::filesystem::path fontPath;
  std::filesystem::path monoFontPath;
  std::filesystem::path backgroundImagePath;
  std::filesystem::path panelImagePath;
  std::filesystem::path logoImagePath;
  std::filesystem::path macroRangeImagePath;
  std::filesystem::path jackImagePath;
  std::filesystem::path padImagePath;
  std::filesystem::path knobImagePath;
  std::filesystem::path knobBaseImagePath;
  std::filesystem::path knobBodyImagePath;
  std::filesystem::path knobLightOverlayImagePath;
  std::filesystem::path knobPointerImagePath;
  std::filesystem::path faderCapImagePath;
  std::filesystem::path faderTrackImagePath;
  std::filesystem::path switchOnImagePath;
  std::filesystem::path switchOffImagePath;
  std::filesystem::path buttonImagePath;
  std::filesystem::path oledFrameImagePath;
};

enum class MultiMacroColorMode {
  WhiteLed,
  SplitColors,
};

struct ResolvedTheme {
  Palette colors;
  const SkinSurfaces* surfaces = nullptr;
  Nova::Bank* nova = nullptr;  // bitmapy NOVABIT
  const char* plate = nullptr;  // instrument, którego płyta jest właśnie rysowana (tylko główna scena)
  const struct Skin* skin = nullptr;  // motyw z własnym rysowaniem kontrolek
  KnobStyle knobStyle = KnobStyle::TonalMatte;
  FaderStyle faderStyle = FaderStyle::MatteBlock;
  PanelStyle panelStyle = PanelStyle::FlatVector;
  bool forgeNew = false;  // druga wersja Forgebita (ForgeNew.cpp)
  PbrFinish pbrFinish = PbrFinish::None;
  ColorPolicy colorPolicy = ColorPolicy::Inherit;
  ModIndicatorStyle modIndicatorStyle = ModIndicatorStyle::Adaptive;
  bool oledGlassGloss = false;
  bool showTopVisualizers = false;
  bool showSideCheeks = true;
  float borderRadius = 6.0f;
  float panelGap = 6.0f;
  float faderRimWidth = 1.5f;
  float fontScale = 1.0f;
  float panelOpacity = 0.22f;
  KeyPressStyle keyPressStyle = KeyPressStyle::Glow;
  uint32_t keyPressColor = 0; // 0 -> use colors.accent when Glow
  uint32_t macroRangeColor = 0; // 0 -> default macro/accent color
  bool faderLedStrip = false;
  bool useMonoUiFont = false;
  bool useHardpixelBitmapFont = false;
  bool pixelNearestFilter = false;
  const BLImage* bgImage = nullptr;
  const BLImage* panelImage = nullptr;
  const BLImage* logoImage = nullptr;
  const BLImage* macroRangeImage = nullptr;
  const BLImage* jackImage = nullptr;
  const BLImage* padImage = nullptr;
  const BLImage* knobImage = nullptr;
  const BLImage* knobBaseImage = nullptr;
  const BLImage* knobBodyImage = nullptr;
  const BLImage* knobLightOverlayImage = nullptr;
  const BLImage* knobPointerImage = nullptr;
  const BLImage* faderCapImage = nullptr;
  const BLImage* faderTrackImage = nullptr;
  const BLImage* switchOnImage = nullptr;
  const BLImage* switchOffImage = nullptr;
  const BLImage* buttonImage = nullptr;
  const BLImage* oledFrameImage = nullptr;
};

class ThemeEngine {
public:
  ThemeEngine();

  void attachPresetManager(PresetManager* pm);
  void reloadUserPacks();

  const std::vector<LayoutSpec>& layouts() const noexcept { return layouts_; }
  const std::vector<UserThemePack>& userPacks() const noexcept { return userPacks_; }

  const std::string& activeLayoutId() const noexcept { return activeLayoutId_; }
  const std::string& activePackId() const noexcept { return activePackId_; }
  FontMode fontMode() const noexcept { return fontMode_; }
  SidebarMode sidebarMode() const noexcept { return sidebarMode_; }
  MultiMacroColorMode multiMacroMode() const noexcept { return multiMacroMode_; }
  ModIndicatorStyle modIndicatorOverride() const noexcept { return modIndicatorOverride_; }
  float uiScale() const noexcept { return uiScale_; }

  void setActiveLayout(const std::string& id);
  void setActivePack(const std::string& packId); // empty = default
  void setFontMode(FontMode mode);
  void setSidebarMode(SidebarMode mode);
  void setMultiMacroMode(MultiMacroColorMode mode);
  void setModIndicatorOverride(ModIndicatorStyle style);
  void setUiScale(float scale);

  ResolvedTheme resolve(const std::string& instrumentId) const;
  Palette basePaletteFor(const std::string& instrumentId) const;

  // Blend2D fonts (logical pixel size; automatically applies active fontScale)
  BLFont makeSansFont(float logicalSize, bool bold = false, bool medium = false) const;
  BLFont makeMonoFont(float logicalSize, bool bold = false) const;
  // Borrow the editor's existing symbol face only during this render pass.
  struct SymbolScope {
    inline static thread_local const BLFontFace* current = nullptr;
    const BLFontFace* previous = current;
    explicit SymbolScope(const BLFontFace* face) { current = face; }
    ~SymbolScope() { current = previous; }
  };
  bool usesDisplayFace() const noexcept { return activePackId_ == "builtin-volt" || activePackId_ == "builtin-cockpit"; }
  bool usesSingleFace() const noexcept { return activePackId_ == "builtin-cyber-matrix"; }
  const BLFontFace* voltSymbols() const noexcept {
    return usesDisplayFace() ? &monoBold_ : nullptr;
  }
  const BLImage& microGrainTile() const;
  const BLImage& brushedMetalTile() const;
  const PbrSpriteBank& pbrSprites() const noexcept { return pbrSprites_; }
  const HardpixelSpriteBank& hardpixelSprites() const noexcept { return hardpixelSprites_; }
  const SkinSurfaces& skinSurfaces() const noexcept { return skinSurfaces_; }
  Nova::Bank& novaBank() const noexcept { return *nova_; }

  static uint32_t parseColor(const std::string& raw, uint32_t fallback);
  static uint32_t withAlpha(uint32_t argb, uint8_t alpha);
  static uint32_t blendColor(uint32_t a, uint32_t b, float t);
  static uint32_t brighten(uint32_t argb, float factor);

private:
  void loadEmbeddedFonts();
  void loadSystemFonts();
  void loadEmbeddedThemes();
  void loadBuiltInPacks();
  void loadActivePackResources();
  void loadSettingsFromDisk();
  void saveSettingsToDisk() const;
  static bool parsePackConfig(const std::filesystem::path& folder,
                              const std::filesystem::path& configFile,
                              UserThemePack& out);

  PresetManager* presetManager_ = nullptr;

  std::vector<LayoutSpec> layouts_;
  std::unordered_map<std::string, Palette> colorThemes_;
  std::vector<UserThemePack> userPacks_;

  std::string activeLayoutId_ = "theme-a-hardware";
  std::string activePackId_ = "builtin-volt";  // motyw domyślny; "" = paleta instrumentu (wybór użytkownika)
  FontMode fontMode_ = FontMode::Default;
  SidebarMode sidebarMode_ = SidebarMode::TopRetractable;
  MultiMacroColorMode multiMacroMode_ = MultiMacroColorMode::WhiteLed;
  ModIndicatorStyle modIndicatorOverride_ = ModIndicatorStyle::Adaptive;
  float uiScale_ = 1.0f;

  // Embedded Space Grotesk, JetBrains Mono, Dosis & 3270 Terminal
  BLFontFace voltFace_;
  BLFontFace sansRegular_;
  BLFontFace sansMedium_;
  BLFontFace sansBold_;
  BLFontFace monoRegular_;
  BLFontFace monoBold_;
  BLFontFace dosisMedium_;
  BLFontFace dosisBold_;
  BLFontFace term3270_;

  // SYSTEM UI fallback faces
  BLFontFace sysSansRegular_;
  BLFontFace sysSansBold_;
  BLFontFace sysMonoRegular_;
  BLFontFace sysMonoBold_;

  // Active user pack optional resources
  BLFontFace packSans_;
  BLFontFace packMono_;
  BLImage packBgImg_;
  BLImage packPanelImg_;
  BLImage packLogoImg_;
  BLImage packMacroRangeImg_;
  BLImage packJackImg_;
  BLImage packPadImg_;
  BLImage packKnobImg_;
  BLImage packKnobBaseImg_;
  BLImage packKnobBodyImg_;
  BLImage packKnobLightOverlayImg_;
  BLImage packKnobPointerImg_;
  BLImage packFaderCapImg_;
  BLImage packFaderTrackImg_;
  BLImage packSwitchOnImg_;
  BLImage packSwitchOffImg_;
  BLImage packButtonImg_;
  BLImage packOledFrameImg_;
  bool hasPackSans_ = false;
  bool hasPackMono_ = false;
  bool hasPackBg_ = false;
  bool hasPackPanel_ = false;
  bool hasPackLogo_ = false;
  bool hasPackMacroRange_ = false;
  bool hasPackJack_ = false;
  bool hasPackPad_ = false;
  bool hasPackKnob_ = false;
  bool hasPackKnobBase_ = false;
  bool hasPackKnobBody_ = false;
  bool hasPackKnobLightOverlay_ = false;
  bool hasPackKnobPointer_ = false;
  bool hasPackFaderCap_ = false;
  bool hasPackFaderTrack_ = false;
  bool hasPackSwitchOn_ = false;
  bool hasPackSwitchOff_ = false;
  bool hasPackButton_ = false;
  bool hasPackOledFrame_ = false;

  // Instance-owned procedural surface tiles & baked 3D PBR / Hardpixel sprites (never static BLImage!)
  mutable BLImage microGrainTile_;
  mutable bool hasMicroGrain_ = false;
  mutable BLImage brushedMetalTile_;
  mutable bool hasBrushedMetal_ = false;
  PbrSpriteBank pbrSprites_;
  HardpixelSpriteBank hardpixelSprites_;
  SkinSurfaces skinSurfaces_;
  std::shared_ptr<Nova::Bank> nova_ = std::make_shared<Nova::Bank>();
};

} // namespace VibeVolt::Ui
