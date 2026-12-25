#pragma once

#include "StudioBridge.h"
#include "ThemeEngine.h"

#include <blend2d/blend2d.h>

#include <string>
#include <vector>

namespace VibeVolt::Ui {

constexpr double kDesignW = 1200.0;
constexpr double kDesignH = 718.0;
constexpr double kAspectRatio = kDesignW / kDesignH;

struct RectF {
  double x = 0.0;
  double y = 0.0;
  double w = 0.0;
  double h = 0.0;

  bool contains(double px, double py) const noexcept {
    return px >= x && px <= (x + w) && py >= y && py <= (y + h);
  }
  double right() const noexcept { return x + w; }
  double bottom() const noexcept { return y + h; }
  double cx() const noexcept { return x + w * 0.5; }
  double cy() const noexcept { return y + h * 0.5; }

  RectF inset(double dx, double dy) const noexcept {
    return {x + dx, y + dy, std::max(0.0, w - 2.0 * dx), std::max(0.0, h - 2.0 * dy)};
  }
  RectF inset(double d) const noexcept { return inset(d, d); }
};

enum class TextAlign { Left, Center, Right };

enum class IconKind {
  SpeakerOn,
  SpeakerOff,
  Stop,
  Pause,
  Gear,
  Macro,
  Fx,
  Mixer,
  ChevDown,
  ChevLeft,
  ChevRight,
  Sync,
  Env,
  Close,
  Plus,
  Trash,
  Panic,
  Keyboard,
  Folder,
  Save,
  Refresh,
  Play,
  Sidebar,
  Power,
  Undo,
  Redo,
  Help,
  SyncStep,
};

struct KnobDrawSpec {
  RectF rect;
  double norm = 0.5;       // 0..1
  bool bipolar = false;
  std::string label;
  std::string valueText;
  uint32_t accent = 0;     // 0 -> theme.colors.accent
  bool hovered = false;
  bool dragging = false;
  bool multiSelected = false;
  StudioModel::ModVisualRange mod{};
};

struct FaderDrawSpec {
  RectF rect;
  double norm = 0.5;       // 0..1
  bool vertical = true;
  std::string label;
  std::string valueText;
  uint32_t accent = 0;     // 0 -> theme.colors.accent
  bool hovered = false;
  bool dragging = false;
  bool multiSelected = false;
  bool showValueAbove = true;
  bool showLabelBelow = true;
  bool core = false;   // performance wheel (Orbit draws it as a reactor core)
  double zero = -1.0;  // rest position of a sprung wheel (reactor core), < 0 when it has none
  StudioModel::ModVisualRange mod{};
};

struct SwitchDrawSpec {
  RectF rect;
  bool on = false;
  std::string label;       // label shown below (optional)
  std::string onText = "ON";
  std::string offText = "OFF";
  uint32_t activeColor = 0; // 0 -> theme.colors.accent
  bool hovered = false;
  bool ledStyle = true;
};

struct SelectorDrawSpec {
  RectF rect;
  std::string label;
  std::vector<std::string> options;
  int selectedIndex = 0;
  bool vertical = false;
  int columns = 1;
  uint32_t accent = 0;
  int hoveredIndex = -1;
};

struct ButtonDrawSpec {
  RectF rect;
  std::string text;
  bool active = false;
  bool hovered = false;
  bool subtle = false;
  uint32_t accent = 0;
  float radius = 4.0f;
  float fontSize = 10.5f;
  bool mono = false;
};

// Typography helpers
double measureTextWidth(const BLFont& font, const std::string& text);
std::string truncateText(const BLFont& font, const std::string& text, double maxWidth);
void drawText(BLContext& ctx,
              const BLFont& font,
              const std::string& text,
              double x,
              double y,
              double maxW,
              uint32_t argb,
              TextAlign align = TextAlign::Left);

// Vector primitives & widgets
void drawMicroGrain(BLContext& ctx, const ThemeEngine& themes, const RectF& r, float alpha = 0.025f);
void drawBrushedMetal(BLContext& ctx, const ThemeEngine& themes, const RectF& r, float alpha = 0.35f, bool gunmetal = false);
void drawCornerScrew(BLContext& ctx, double cx, double cy, double r = 2.6);
void drawPbrHexScrew(BLContext& ctx, const ThemeEngine& themes, double cx, double cy, double radius = 4.2, bool silver = false);
void drawMilledGroove(BLContext& ctx, double x0, double y, double x1);
void drawIcon(BLContext& ctx, IconKind kind, double cx, double cy, double size, uint32_t argb);
void drawSectionCard(BLContext& ctx,
                     const ThemeEngine& themes,
                     const ResolvedTheme& rt,
                     const RectF& r,
                     const std::string& title,
                     uint32_t accentOverride = 0);
void drawOledWindow(BLContext& ctx,
                    const ResolvedTheme& rt,
                    const RectF& r,
                    uint32_t accent = 0,
                    double radius = 3.5,
                    bool active = false);

void drawKnob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s);
void drawFader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s);
void drawSwitch(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s);
void drawSelector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s);
void drawButton(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s);
void drawIconButton(BLContext& ctx,
                    const ResolvedTheme& rt,
                    const RectF& r,
                    IconKind icon,
                    bool active,
                    bool hovered,
                    uint32_t activeBg,
                    uint32_t iconColor,
                    float radius = 4.0f);
void drawDropdownTrigger(BLContext& ctx,
                         const ThemeEngine& themes,
                         const ResolvedTheme& rt,
                         const RectF& r,
                         const std::string& text,
                         bool open,
                         bool hovered,
                         uint32_t accent = 0,
                         bool mono = false);

void drawVuMeter(BLContext& ctx, const RectF& r, float peakL, float peakR, uint32_t accent);
void drawTooltip(BLContext& ctx,
                 const ThemeEngine& themes,
                 const ResolvedTheme& rt,
                 double anchorX,
                 double anchorY,
                 const std::string& title,
                 const std::string& detail);

} // namespace VibeVolt::Ui
