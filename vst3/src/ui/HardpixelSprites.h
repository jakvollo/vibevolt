#pragma once

#include <blend2d/blend2d.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace VibeVolt::Ui {

// ============================================================================
// Hardpixel Industrial Engine ("Forgebit"):
//  1. Zero-aliasing integer-aligned 5x7 / 10x14 bitmap pixel font (UTF-8 + PL)
//  2. 4-step weathered industrial enamel color ramp derived from any instrument
//     accent color (preserves per-instrument identity inside dark steel chassis)
//  3. Pure nearest-neighbor integer scaling (ZERO bilinear blur at 75%-150%!)
//  4. Instance-owned Hi-Bit Hardpixel sprite baker (NEVER static BLImage!):
//     - Separate cast shadow layer (*Shadow) for EVERY hardware sprite!
//     - 5-layer light-locked rotating knurled gear knob (30 pixel-grid frames
//       over 30 deg period = 1 deg/frame exact 1:1 angular sync with pointer!)
//     - Dedicated OFF / HOVER / ON sprite variants for buttons, switches,
//       vertical & horizontal faders, keybed (white/black up/down), pads & jacks
//     - Seamless Bayer-dithered forged steel, cast-iron & hazard stripe tiles
// ============================================================================

struct EnamelRamp {
  uint32_t hi = 0xFFE8B458u;
  uint32_t base = 0xFFC88628u;
  uint32_t mid = 0xFF8C5A18u;
  uint32_t dark = 0xFF3E260Au;
  uint32_t led = 0xFFFFD878u;
  uint32_t inkOnBase = 0xFF0E1012u;
};

// Derives a cohesive matte industrial enamel ramp from any instrument/zone ARGB color.
EnamelRamp makeIndustrialEnamelRamp(uint32_t sourceArgb) noexcept;

// Forgebit NEW: jaśniejsza emalia bez ciemnego dołu, więc napisy na niej są czytelne.
struct ForgeNewScope {
  inline static thread_local bool active = false;
  const bool previous = active;
  explicit ForgeNewScope(bool on) noexcept { active = on; }
  ~ForgeNewScope() noexcept { active = previous; }
};

// Thread-local scope guard enabling zero-aliasing bitmap pixel typography inside
// measureTextWidth / truncateText / drawText without modifying panel call sites.
class ScopedHardpixelFontMode {
public:
  explicit ScopedHardpixelFontMode(bool enabled, bool bios = false) noexcept;
  ~ScopedHardpixelFontMode() noexcept;
  ScopedHardpixelFontMode(const ScopedHardpixelFontMode&) = delete;
  ScopedHardpixelFontMode& operator=(const ScopedHardpixelFontMode&) = delete;

private:
  bool prev_ = false;
  bool prevBios_ = false;
};

bool isHardpixelFontModeActive() noexcept;
bool isBiosBitmapActive() noexcept;

// Zero-aliasing integer-grid bitmap pixel font metrics & renderer (UTF-8 + PL).
int hardpixelFontScaleForSize(float logicalSize) noexcept;
double measureHardpixelText(float logicalSize, const std::string& text) noexcept;
void drawHardpixelText(BLContext& ctx,
                       float logicalSize,
                       const std::string& text,
                       double x,
                       double y,
                       double maxW,
                       uint32_t argb,
                       int alignMode); // 0=Left, 1=Center, 2=Right

// Pure nearest-neighbor integer image blit (for crisp 75%/85%/125%/150% viewport scaling).
void blitImageNearestCopy(const BLImage& src, BLImage& dst) noexcept;

// Crisp integer-aligned drawing helpers (zero anti-aliasing blur)
inline double snapPx(double v) noexcept {
  return std::floor(v + 0.5);
}

void drawHardpixelRectBevel(BLContext& ctx,
                            double x,
                            double y,
                            double w,
                            double h,
                            uint32_t fillCol,
                            uint32_t topLeftBevel,
                            uint32_t botRightBevel,
                            uint32_t outerBorder,
                            bool chamferCorners = false);

void drawHardpixelLine(BLContext& ctx,
                       double x0,
                       double y0,
                       double x1,
                       double y1,
                       uint32_t argb,
                       int thickness = 1);

// Crisp continuous integer-pixel concentric ring arc (2px-3px thick annulus, zero jagged breaks!)
void drawHardpixelRingArc(BLContext& ctx,
                          double cx,
                          double cy,
                          double rInner,
                          double rOuter,
                          double startA,
                          double sweepA,
                          uint32_t argb);

// Instance-owned procedural Hi-Bit Hardpixel sprite bank (lives inside ThemeEngine).
class HardpixelSpriteBank {
public:
  // 12 gear teeth -> 30 deg symmetry period -> 30 frames = exact 1 deg/frame angular sync!
  static constexpr int kKnobGearFrames = 30;

  HardpixelSpriteBank() = default;

  // Blit any baked sprite at exact integer size using cached nearest-neighbor resampling (ZERO bilinear blur!)
  void blitNearest(BLContext& ctx, double x, double y, double w, double h,
                   const BLImage& src, uint32_t spriteTag) const;

  // Seamless dark forged gunmetal plate & cast-iron chassis tiles
  const BLImage& forgedSteelTile() const;
  const BLImage& castIronTile() const;
  BLImage& forgeNewKnob(uint32_t key) const { return forgeNewKnobs_[key]; }  // wypełnia ForgeNew::knob()
  const BLImage& ditherTile(int level) const;  // 0..7: gęstość ciemnych pikseli
  const BLImage& hazardStripeTile() const;
  const BLImage& hexBolt() const;

  // Knobs: SEPARATE cast shadow layer + stationary housing + 30-frame 1:1 rotating gear + static lighting overlay
  const BLImage& knobShadow() const;
  const BLImage& knobHousing() const;
  const BLImage& knobGearFrame(int phaseIndex) const;
  const BLImage& knobLightOverlay() const;

  // Vertical & Horizontal Faders: SEPARATE cast shadow + Normal / Active variants
  const BLImage& faderCapVertShadow() const;
  const BLImage& faderCapVert(bool active) const;
  const BLImage& faderCapHorizShadow() const;
  const BLImage& faderCapHoriz(bool active) const;

  // Switches: SEPARATE cast shadow + OFF / HOVER / ON variants (64x24)
  const BLImage& switchShadow() const;
  const BLImage& switchSprite(bool on, bool hovered) const;

  // Buttons: SEPARATE cast shadow + OFF / HOVER / ON variants (64x24)
  const BLImage& buttonShadow() const;
  const BLImage& buttonSprite(bool active, bool hovered) const;

  // Keybed: White UP / DOWN (24x72) + Black SEPARATE cast shadow + Black UP / DOWN (16x44)
  const BLImage& whiteKeySprite(bool pressed) const;
  const BLImage& blackKeyShadow() const;
  const BLImage& blackKeySprite(bool pressed) const;

  // Drum Pads & Patch Jacks: SEPARATE cast shadow + OFF / HOVER / ON variants + intricate bolted hex jack
  const BLImage& padShadow() const;
  const BLImage& padSprite(bool active, bool hovered) const;
  const BLImage& jackSocket() const;

  // Industrial Horizontal Scrollbar Sprites (Forgebit): recessed riveted rail, arrow end-caps, knurled thumb
  const BLImage& scrollTrackTile() const;
  const BLImage& scrollArrowButton(bool right, bool hovered) const;
  const BLImage& scrollThumbCap(bool right, bool hovered) const;
  const BLImage& scrollThumbMid(bool hovered) const;

private:
  void bakeForgedSteelTile(BLImage& out) const;
  void bakeCastIronTile(BLImage& out) const;
  void bakeHazardStripeTile(BLImage& out) const;
  void bakeHexBolt(BLImage& out) const;
  void bakeKnobShadow(BLImage& out) const;
  void bakeKnobHousing(BLImage& out) const;
  void bakeKnobGearFrame(BLImage& out, int phaseIndex) const;
  void bakeKnobLightOverlay(BLImage& out) const;
  void bakeFaderCapVertShadow(BLImage& out) const;
  void bakeFaderCapVert(BLImage& out, bool active) const;
  void bakeFaderCapHorizShadow(BLImage& out) const;
  void bakeFaderCapHoriz(BLImage& out, bool active) const;
  void bakeBoxShadow(BLImage& out, int w, int h) const;
  void bakeSwitchSprite(BLImage& out, bool on, bool hovered) const;
  void bakeButtonSprite(BLImage& out, bool active, bool hovered) const;
  void bakeWhiteKey(BLImage& out, bool pressed) const;
  void bakeBlackKeyShadow(BLImage& out) const;
  void bakeBlackKey(BLImage& out, bool pressed) const;
  void bakePadSprite(BLImage& out, bool active, bool hovered) const;
  void bakeJackSocket(BLImage& out) const;
  void bakeScrollTrackTile(BLImage& out) const;
  void bakeScrollArrowButton(BLImage& out, bool right, bool hovered) const;
  void bakeScrollThumbCap(BLImage& out, bool right, bool hovered) const;
  void bakeScrollThumbMid(BLImage& out, bool hovered) const;

  mutable BLImage forgedSteel_;
  mutable bool hasForgedSteel_ = false;
  mutable std::array<BLImage, 8> dither_{};
  mutable std::unordered_map<uint32_t, BLImage> forgeNewKnobs_;
  mutable BLImage castIron_;
  mutable bool hasCastIron_ = false;
  mutable BLImage hazardStripe_;
  mutable bool hasHazardStripe_ = false;
  mutable BLImage hexBolt_;
  mutable bool hasHexBolt_ = false;

  mutable BLImage knobShadow_;
  mutable bool hasKnobShadow_ = false;
  mutable BLImage knobHousing_;
  mutable bool hasKnobHousing_ = false;
  mutable std::array<BLImage, kKnobGearFrames> knobGearFrames_{};
  mutable std::array<bool, kKnobGearFrames> hasKnobGearFrame_{};
  mutable BLImage knobLightOverlay_;
  mutable bool hasKnobLightOverlay_ = false;

  mutable BLImage faderCapVertShadow_;
  mutable bool hasFaderCapVertShadow_ = false;
  mutable BLImage faderCapVertNorm_;
  mutable bool hasFaderCapVertNorm_ = false;
  mutable BLImage faderCapVertAct_;
  mutable bool hasFaderCapVertAct_ = false;
  mutable BLImage faderCapHorizShadow_;
  mutable bool hasFaderCapHorizShadow_ = false;
  mutable BLImage faderCapHorizNorm_;
  mutable bool hasFaderCapHorizNorm_ = false;
  mutable BLImage faderCapHorizAct_;
  mutable bool hasFaderCapHorizAct_ = false;

  mutable BLImage switchShadow_;
  mutable bool hasSwitchShadow_ = false;
  mutable BLImage switchOff_;
  mutable bool hasSwitchOff_ = false;
  mutable BLImage switchHover_;
  mutable bool hasSwitchHover_ = false;
  mutable BLImage switchOn_;
  mutable bool hasSwitchOn_ = false;

  mutable BLImage buttonShadow_;
  mutable bool hasButtonShadow_ = false;
  mutable BLImage buttonOff_;
  mutable bool hasButtonOff_ = false;
  mutable BLImage buttonHover_;
  mutable bool hasButtonHover_ = false;
  mutable BLImage buttonOn_;
  mutable bool hasButtonOn_ = false;

  mutable BLImage whiteKeyUp_;
  mutable bool hasWhiteKeyUp_ = false;
  mutable BLImage whiteKeyDown_;
  mutable bool hasWhiteKeyDown_ = false;
  mutable BLImage blackKeyShadow_;
  mutable bool hasBlackKeyShadow_ = false;
  mutable BLImage blackKeyUp_;
  mutable bool hasBlackKeyUp_ = false;
  mutable BLImage blackKeyDown_;
  mutable bool hasBlackKeyDown_ = false;

  mutable BLImage padShadow_;
  mutable bool hasPadShadow_ = false;
  mutable BLImage padOff_;
  mutable bool hasPadOff_ = false;
  mutable BLImage padHover_;
  mutable bool hasPadHover_ = false;
  mutable BLImage padOn_;
  mutable bool hasPadOn_ = false;
  mutable BLImage jackSocket_;
  mutable bool hasJackSocket_ = false;

  mutable BLImage scrollTrack_;
  mutable bool hasScrollTrack_ = false;
  mutable std::array<BLImage, 4> scrollArrow_{};
  mutable std::array<bool, 4> hasScrollArrow_{};
  mutable std::array<BLImage, 4> scrollThumbCap_{};
  mutable std::array<bool, 4> hasScrollThumbCap_{};
  mutable std::array<BLImage, 2> scrollThumbMid_{};
  mutable std::array<bool, 2> hasScrollThumbMid_{};

  // Instance-owned nearest-neighbor scaled sprite cache (keyed by tag + dstW + dstH, NEVER static!)
  mutable std::unordered_map<uint64_t, BLImage> nearestCache_;
};

} // namespace VibeVolt::Ui
