#include "Widgets.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui {

namespace {

constexpr double kPi = 3.14159265358979323846;

inline BLRgba32 col(uint32_t argb) noexcept {
  return BLRgba32(argb);
}

// ============================================================================
// BIOS / Pixel-Grid 2x2 Logical Pixel Rasterizer (Zero AA, Strict Shared Grid)
// ============================================================================
constexpr double kBiosPx = 2.0;

inline double snapBios(double v) noexcept {
  return std::floor(v / kBiosPx) * kBiosPx;
}

inline int toBiosGrid(double v) noexcept {
  return static_cast<int>(std::floor(v / kBiosPx));
}

inline void fillBiosCell(BLContext& ctx, int gx, int gy, uint32_t argb) {
  ctx.set_fill_style(col(argb));
  ctx.fill_rect(gx * kBiosPx, gy * kBiosPx, kBiosPx, kBiosPx);
}

void drawBiosRectOutline(BLContext& ctx, double x, double y, double w, double h, uint32_t argb) {
  const double sx = snapBios(x);
  const double sy = snapBios(y);
  const double ex = snapBios(x + w);
  const double ey = snapBios(y + h);
  const double sw = std::max(kBiosPx * 2.0, ex - sx);
  const double sh = std::max(kBiosPx * 2.0, ey - sy);
  ctx.set_fill_style(col(argb));
  ctx.fill_rect(sx, sy, sw, kBiosPx);
  ctx.fill_rect(sx, sy + sh - kBiosPx, sw, kBiosPx);
  ctx.fill_rect(sx, sy, kBiosPx, sh);
  ctx.fill_rect(sx + sw - kBiosPx, sy, kBiosPx, sh);
}

void drawBiosLine(BLContext& ctx, double x0, double y0, double x1, double y1, uint32_t argb) {
  int gx0 = toBiosGrid(x0);
  int gy0 = toBiosGrid(y0);
  const int gx1 = toBiosGrid(x1);
  const int gy1 = toBiosGrid(y1);
  const int dx = std::abs(gx1 - gx0);
  const int sx = (gx0 < gx1) ? 1 : -1;
  const int dy = -std::abs(gy1 - gy0);
  const int sy = (gy0 < gy1) ? 1 : -1;
  int err = dx + dy;
  ctx.set_fill_style(col(argb));
  while (true) {
    ctx.fill_rect(gx0 * kBiosPx, gy0 * kBiosPx, kBiosPx, kBiosPx);
    if (gx0 == gx1 && gy0 == gy1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; gx0 += sx; }
    if (e2 <= dx) { err += dx; gy0 += sy; }
  }
}

void drawBiosCircle(BLContext& ctx, double cx, double cy, double r, uint32_t fillCol, uint32_t borderCol) {
  const int gcx = toBiosGrid(cx);
  const int gcy = toBiosGrid(cy);
  const int gr = std::max(2, static_cast<int>(std::lround(r / kBiosPx)));
  const int r2Out = gr * gr + gr;
  const int r2In = std::max(0, (gr - 1) * (gr - 1));
  for (int dy = -gr; dy <= gr; ++dy) {
    for (int dx = -gr; dx <= gr; ++dx) {
      const int d2 = dx * dx + dy * dy;
      if (d2 <= r2Out) {
        fillBiosCell(ctx, gcx + dx, gcy + dy, (d2 >= r2In) ? borderCol : fillCol);
      }
    }
  }
}

void drawBiosArc(BLContext& ctx, double cx, double cy, double r, double a0, double sweep, uint32_t argb) {
  if (std::abs(sweep) < 0.01) return;
  const int steps = std::max(6, static_cast<int>(std::ceil(std::abs(sweep) * r * 0.85)));
  ctx.set_fill_style(col(argb));
  int prevGx = -999999;
  int prevGy = -999999;
  for (int i = 0; i <= steps; ++i) {
    const double a = a0 + (sweep * i) / static_cast<double>(steps);
    const int gx = toBiosGrid(cx + std::cos(a) * r);
    const int gy = toBiosGrid(cy + std::sin(a) * r);
    if (gx != prevGx || gy != prevGy) {
      ctx.fill_rect(gx * kBiosPx, gy * kBiosPx, kBiosPx, kBiosPx);
      prevGx = gx;
      prevGy = gy;
    }
  }
}

void drawCryoKeycap(BLContext& ctx,
                    const RectF& r,
                    double rad,
                    bool active,
                    bool hovered,
                    uint32_t accent,
                    bool showLedBar = true) {
  ctx.set_fill_style(col(0x6402060Cu));
  ctx.fill_round_rect(r.x, r.y + 1.4, r.w, r.h, rad);

  BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  if (active) {
    g.add_stop(0.00, col(ThemeEngine::blendColor(0xFF17314Au, accent, 0.34f)));
    g.add_stop(0.45, col(ThemeEngine::blendColor(0xFF102438u, accent, 0.24f)));
    g.add_stop(1.00, col(ThemeEngine::blendColor(0xFF0A1828u, accent, 0.16f)));
  } else if (hovered) {
    g.add_stop(0.00, col(0xFF1A2F46u));
    g.add_stop(1.00, col(0xFF0F1E30u));
  } else {
    g.add_stop(0.00, col(0xFF122336u));
    g.add_stop(1.00, col(0xFF0B1523u));
  }
  ctx.set_fill_style(g);
  ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);

  // Frosted arctic glass top specular edge
  ctx.set_stroke_style(col(active ? 0x62C8F8FFu : (hovered ? 0x3C9CE8FFu : 0x2486D4FFu)));
  ctx.set_stroke_width(0.85);
  ctx.stroke_line(r.x + rad, r.y + 0.8, r.right() - rad, r.y + 0.8);

  if (active && showLedBar && r.h >= 15.0) {
    const double bw = std::clamp(r.w * 0.48, 8.0, std::max(8.0, r.w - 10.0));
    const double bx = r.cx() - bw * 0.5;
    const double by = r.bottom() - 2.4;
    ctx.save();
    ctx.set_comp_op(BL_COMP_OP_PLUS);
    ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 92)));
    ctx.fill_round_rect(bx - 2.0, by - 0.9, bw + 4.0, 3.2, 1.4);
    ctx.restore();
    ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.40f)));
    ctx.fill_round_rect(bx, by, bw, 1.5, 0.75);
  }

  ctx.set_stroke_style(col(active ? ThemeEngine::withAlpha(accent, 230)
                                  : (hovered ? 0xFF386088u : 0xFF1F3B5Cu)));
  ctx.set_stroke_width(active ? 1.15 : 0.9);
  ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);
}

void drawArcStroke(BLContext& ctx,
                   double cx,
                   double cy,
                   double r,
                   double startRad,
                   double sweepRad,
                   double width,
                   uint32_t argb) {
  if (std::abs(sweepRad) < 0.002) return;
  BLPath path;
  path.arc_to(cx, cy, r, r, startRad, sweepRad, true);
  ctx.set_stroke_style(col(argb));
  ctx.set_stroke_width(width);
  ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
  ctx.stroke_path(path);
}

constexpr uint32_t kMultiMacroWhiteLed = 0xFFEAF2FFu;

void drawArcStrokeButt(BLContext& ctx,
                       double cx,
                       double cy,
                       double r,
                       double startRad,
                       double sweepRad,
                       double width,
                       uint32_t argb) {
  if (std::abs(sweepRad) < 0.002) return;
  BLPath path;
  path.arc_to(cx, cy, r, r, startRad, sweepRad, true);
  ctx.set_stroke_style(col(argb));
  ctx.set_stroke_width(width);
  ctx.set_stroke_caps(BL_STROKE_CAP_BUTT);
  ctx.stroke_path(path);
}

struct ModSegmentColors {
  std::array<uint32_t, 8> cols{};
  int count = 1;
};

ModSegmentColors resolveModSegments(const StudioModel::ModVisualRange& mod,
                                    const ThemeEngine& themes,
                                    uint32_t fallbackCol) noexcept {
  ModSegmentColors out;
  if (mod.sourceCount <= 0) {
    out.cols[0] = fallbackCol;
    out.count = 1;
    return out;
  }
  if (mod.sourceCount == 1) {
    out.cols[0] = mod.sourceColors[0];
    out.count = 1;
    return out;
  }
  if (themes.multiMacroMode() == MultiMacroColorMode::SplitColors) {
    out.count = std::min(mod.sourceCount, 8);
    for (int i = 0; i < out.count; ++i) {
      out.cols[static_cast<size_t>(i)] = mod.sourceColors[static_cast<size_t>(i)];
    }
    return out;
  }
  out.cols[0] = kMultiMacroWhiteLed;
  out.count = 1;
  return out;
}

void drawModSourceDots(BLContext& ctx, double cx, double y, const StudioModel::ModVisualRange& mod) {
  if (!mod.active || mod.sourceCount <= 0) return;
  const int n = std::min(mod.sourceCount, 6);
  if (isHardpixelFontModeActive()) {
    const double spacing = 7.0;
    const double startX = snapPx(cx - (static_cast<double>(n - 1) * spacing) * 0.5);
    const double sy = snapPx(y);
    for (int i = 0; i < n; ++i) {
      const double dx = startX + static_cast<double>(i) * spacing;
      const EnamelRamp r = makeIndustrialEnamelRamp(mod.sourceColors[static_cast<size_t>(i)]);
      ctx.set_fill_style(col(0xFF07090Cu));
      ctx.fill_rect(dx - 3.0, sy - 3.0, 6.0, 6.0);
      ctx.set_fill_style(col(r.led));
      ctx.fill_rect(dx - 2.0, sy - 2.0, 4.0, 4.0);
      ctx.set_fill_style(col(0xEEFFFFFFu));
      ctx.fill_rect(dx - 2.0, sy - 2.0, 1.0, 1.0);
    }
    return;
  }
  const double spacing = 5.8;
  const double startX = cx - (static_cast<double>(n - 1) * spacing) * 0.5;
  for (int i = 0; i < n; ++i) {
    const double dx = startX + static_cast<double>(i) * spacing;
    const uint32_t c = mod.sourceColors[static_cast<size_t>(i)];
    ctx.set_fill_style(col(0xDD04060Au));
    ctx.fill_circle(dx, y, 2.5);
    ctx.set_fill_style(col(c));
    ctx.fill_circle(dx, y, 1.85);
  }
}

} // namespace

double measureTextWidth(const BLFont& font, const std::string& text) {
  if (text.empty()) return 0.0;
  if (isHardpixelFontModeActive()) {
    return measureHardpixelText(font.is_valid() ? font.metrics().size : 9.0f, text);
  }
  if (!font.is_valid()) return 0.0;
  BLGlyphBuffer gb;
  gb.set_utf8_text(text.data(), text.size());
  font.shape(gb);
  BLTextMetrics tm{};
  font.get_text_metrics(gb, tm);
  return tm.advance.x;
}

std::string truncateText(const BLFont& font, const std::string& text, double maxWidth) {
  if (maxWidth <= 4.0 || text.empty()) return {};
  if (measureTextWidth(font, text) <= maxWidth) return text;

  // Binary search UTF-8 codepoint boundaries
  std::vector<size_t> cuts;
  cuts.push_back(0);
  for (size_t i = 0; i < text.size();) {
    unsigned char c = static_cast<unsigned char>(text[i]);
    size_t step = 1;
    if ((c & 0xE0u) == 0xC0u) step = 2;
    else if ((c & 0xF0u) == 0xE0u) step = 3;
    else if ((c & 0xF8u) == 0xF0u) step = 4;
    i = std::min(text.size(), i + step);
    cuts.push_back(i);
  }
  const std::string ell = "…";
  size_t lo = 0;
  size_t hi = cuts.size() - 1;
  while (lo < hi) {
    size_t mid = (lo + hi + 1) / 2;
    std::string cand = text.substr(0, cuts[mid]) + ell;
    if (measureTextWidth(font, cand) <= maxWidth) lo = mid;
    else hi = mid - 1;
  }
  if (lo == 0) return ell;
  return text.substr(0, cuts[lo]) + ell;
}

void drawText(BLContext& ctx,
              const BLFont& font,
              const std::string& text,
              double x,
              double y,
              double maxW,
              uint32_t argb,
              TextAlign align) {
  if (text.empty()) return;
  if (isHardpixelFontModeActive()) {
    const int alignInt = (align == TextAlign::Center) ? 1 : ((align == TextAlign::Right) ? 2 : 0);
    drawHardpixelText(ctx, font.is_valid() ? font.metrics().size : 9.0f, text, x, y, maxW, argb, alignInt);
    return;
  }
  if (!font.is_valid()) return;
  const std::string clipped = (maxW > 0.0) ? truncateText(font, text, maxW) : text;
  if (clipped.empty()) return;

  const double w = measureTextWidth(font, clipped);
  const BLFontMetrics fm = font.metrics();
  const double baseline = y + (fm.ascent - fm.descent) * 0.5;

  double drawX = x;
  if (align == TextAlign::Center) drawX = x - w * 0.5;
  else if (align == TextAlign::Right) drawX = x - w;

  ctx.set_fill_style(col(argb));
  ctx.fill_utf8_text(BLPoint(drawX, baseline), font, clipped.data(), clipped.size());
}

void drawIcon(BLContext& ctx, IconKind kind, double cx, double cy, double s, uint32_t argb) {
  const double h = s * 0.5;
  ctx.set_stroke_style(col(argb));
  ctx.set_fill_style(col(argb));
  ctx.set_stroke_width(std::max(1.2, s * 0.13));
  ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
  ctx.set_stroke_join(BL_STROKE_JOIN_ROUND);

  switch (kind) {
    case IconKind::SpeakerOn:
    case IconKind::SpeakerOff: {
      BLPath p;
      p.move_to(cx - h * 0.85, cy - h * 0.28);
      p.line_to(cx - h * 0.42, cy - h * 0.28);
      p.line_to(cx + h * 0.05, cy - h * 0.72);
      p.line_to(cx + h * 0.05, cy + h * 0.72);
      p.line_to(cx - h * 0.42, cy + h * 0.28);
      p.line_to(cx - h * 0.85, cy + h * 0.28);
      p.close();
      ctx.fill_path(p);
      if (kind == IconKind::SpeakerOn) {
        drawArcStroke(ctx, cx + h * 0.1, cy, h * 0.45, -0.75, 1.5, std::max(1.2, s * 0.12), argb);
        drawArcStroke(ctx, cx + h * 0.1, cy, h * 0.78, -0.82, 1.64, std::max(1.2, s * 0.12), argb);
      } else {
        ctx.stroke_line(cx + h * 0.30, cy - h * 0.35, cx + h * 0.85, cy + h * 0.35);
        ctx.stroke_line(cx + h * 0.85, cy - h * 0.35, cx + h * 0.30, cy + h * 0.35);
      }
      break;
    }
    case IconKind::Stop: {
      const double b = s * 0.64;
      ctx.fill_round_rect(cx - b * 0.5, cy - b * 0.5, b, b, 0.7);
      break;
    }
    case IconKind::Pause: {
      const double barW = std::max(2.0, s * 0.22);
      const double barH = s * 0.66;
      const double gap = std::max(1.8, s * 0.18);
      ctx.fill_round_rect(cx - gap * 0.5 - barW, cy - barH * 0.5, barW, barH, 0.6);
      ctx.fill_round_rect(cx + gap * 0.5, cy - barH * 0.5, barW, barH, 0.6);
      break;
    }
    case IconKind::Play: {
      BLPath p;
      p.move_to(cx - h * 0.45, cy - h * 0.65);
      p.line_to(cx + h * 0.70, cy);
      p.line_to(cx - h * 0.45, cy + h * 0.65);
      p.close();
      ctx.fill_path(p);
      break;
    }
    case IconKind::Gear: {
      ctx.stroke_circle(cx, cy, h * 0.54);
      ctx.fill_circle(cx, cy, h * 0.20);
      for (int i = 0; i < 8; ++i) {
        double a = (i * kPi) / 4.0;
        ctx.stroke_line(cx + std::cos(a) * h * 0.58, cy + std::sin(a) * h * 0.58,
                       cx + std::cos(a) * h * 0.90, cy + std::sin(a) * h * 0.90);
      }
      break;
    }
    case IconKind::Macro: {
      BLPath p;
      p.move_to(cx, cy - h * 0.85);
      p.line_to(cx + h * 0.85, cy);
      p.line_to(cx, cy + h * 0.85);
      p.line_to(cx - h * 0.85, cy);
      p.close();
      ctx.stroke_path(p);
      ctx.fill_circle(cx, cy, h * 0.28);
      break;
    }
    case IconKind::Fx: {
      BLPath p;
      p.move_to(cx - h * 0.85, cy);
      p.quad_to(cx - h * 0.42, cy - h * 0.95, cx, cy);
      p.quad_to(cx + h * 0.42, cy + h * 0.95, cx + h * 0.85, cy);
      ctx.stroke_path(p);
      break;
    }
    case IconKind::Mixer: {
      double xs[3] = {cx - h * 0.58, cx, cx + h * 0.58};
      double ys[3] = {cy - h * 0.25, cy + h * 0.25, cy - h * 0.1};
      for (int i = 0; i < 3; ++i) {
        ctx.stroke_line(xs[i], cy - h * 0.75, xs[i], cy + h * 0.75);
        ctx.fill_round_rect(xs[i] - 2.0, ys[i] - 1.5, 4.0, 3.0, 1.0);
      }
      break;
    }
    case IconKind::ChevDown: {
      BLPath p;
      p.move_to(cx - h * 0.55, cy - h * 0.22);
      p.line_to(cx, cy + h * 0.35);
      p.line_to(cx + h * 0.55, cy - h * 0.22);
      ctx.stroke_path(p);
      break;
    }
    case IconKind::ChevLeft: {
      BLPath p;
      p.move_to(cx + h * 0.25, cy - h * 0.55);
      p.line_to(cx - h * 0.35, cy);
      p.line_to(cx + h * 0.25, cy + h * 0.55);
      ctx.stroke_path(p);
      break;
    }
    case IconKind::ChevRight: {
      BLPath p;
      p.move_to(cx - h * 0.25, cy - h * 0.55);
      p.line_to(cx + h * 0.35, cy);
      p.line_to(cx - h * 0.25, cy + h * 0.55);
      ctx.stroke_path(p);
      break;
    }
    case IconKind::Sync: {
      ctx.stroke_line(cx - h * 0.7, cy - h * 0.32, cx + h * 0.6, cy - h * 0.32);
      ctx.stroke_line(cx + h * 0.3, cy - h * 0.62, cx + h * 0.65, cy - h * 0.32);
      ctx.stroke_line(cx + h * 0.3, cy - h * 0.02, cx + h * 0.65, cy - h * 0.32);
      ctx.stroke_line(cx + h * 0.7, cy + h * 0.32, cx - h * 0.6, cy + h * 0.32);
      ctx.stroke_line(cx - h * 0.3, cy + h * 0.02, cx - h * 0.65, cy + h * 0.32);
      ctx.stroke_line(cx - h * 0.3, cy + h * 0.62, cx - h * 0.65, cy + h * 0.32);
      break;
    }
    case IconKind::Env: {
      ctx.stroke_line(cx, cy - h * 0.75, cx, cy + h * 0.28);
      ctx.fill_circle(cx, cy + h * 0.45, h * 0.34);
      break;
    }
    case IconKind::Close: {
      ctx.stroke_line(cx - h * 0.55, cy - h * 0.55, cx + h * 0.55, cy + h * 0.55);
      ctx.stroke_line(cx + h * 0.55, cy - h * 0.55, cx - h * 0.55, cy + h * 0.55);
      break;
    }
    case IconKind::Plus: {
      ctx.stroke_line(cx - h * 0.6, cy, cx + h * 0.6, cy);
      ctx.stroke_line(cx, cy - h * 0.6, cx, cy + h * 0.6);
      break;
    }
    case IconKind::Trash: {
      ctx.stroke_line(cx - h * 0.6, cy - h * 0.5, cx + h * 0.6, cy - h * 0.5);
      ctx.stroke_round_rect(cx - h * 0.45, cy - h * 0.5, h * 0.9, h * 1.15, 1.2);
      break;
    }
    case IconKind::Panic: {
      ctx.stroke_line(cx, cy - h * 0.65, cx, cy + h * 0.15);
      ctx.fill_circle(cx, cy + h * 0.58, h * 0.16);
      break;
    }
    case IconKind::Keyboard: {
      ctx.stroke_round_rect(cx - h * 0.85, cy - h * 0.5, h * 1.7, h * 1.0, 1.5);
      ctx.fill_rect(cx - h * 0.42, cy - h * 0.5, h * 0.24, h * 0.55);
      ctx.fill_rect(cx + h * 0.18, cy - h * 0.5, h * 0.24, h * 0.55);
      break;
    }
    case IconKind::Folder: {
      BLPath p;
      p.move_to(cx - h * 0.8, cy - h * 0.55);
      p.line_to(cx - h * 0.15, cy - h * 0.55);
      p.line_to(cx + h * 0.05, cy - h * 0.30);
      p.line_to(cx + h * 0.8, cy - h * 0.30);
      p.line_to(cx + h * 0.8, cy + h * 0.60);
      p.line_to(cx - h * 0.8, cy + h * 0.60);
      p.close();
      ctx.stroke_path(p);
      break;
    }
    case IconKind::Save: {
      ctx.stroke_round_rect(cx - h * 0.72, cy - h * 0.72, h * 1.44, h * 1.44, 1.5);
      ctx.fill_rect(cx - h * 0.38, cy - h * 0.72, h * 0.76, h * 0.45);
      ctx.stroke_rect(cx - h * 0.42, cy + h * 0.05, h * 0.84, h * 0.65);
      break;
    }
    case IconKind::Refresh: {
      drawArcStroke(ctx, cx, cy, h * 0.62, -0.5, 4.7, std::max(1.2, s * 0.13), argb);
      ctx.stroke_line(cx + h * 0.35, cy - h * 0.72, cx + h * 0.62, cy - h * 0.28);
      ctx.stroke_line(cx + h * 0.12, cy - h * 0.30, cx + h * 0.62, cy - h * 0.28);
      break;
    }
    case IconKind::Sidebar: {
      ctx.stroke_round_rect(cx - h * 0.78, cy - h * 0.62, h * 1.56, h * 1.24, 1.5);
      ctx.stroke_line(cx - h * 0.25, cy - h * 0.62, cx - h * 0.25, cy + h * 0.62);
      break;
    }
    case IconKind::Power: {
      // Standard IEC 5009 standby/power symbol: vertical stem at top + 270-degree open ring
      drawArcStroke(ctx, cx, cy + h * 0.06, h * 0.64, -0.28 * kPi, 1.56 * kPi, std::max(1.3, s * 0.14), argb);
      ctx.set_stroke_style(col(argb));
      ctx.set_stroke_width(std::max(1.3, s * 0.14));
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.stroke_line(cx, cy - h * 0.80, cx, cy - h * 0.08);
      break;
    }
    case IconKind::Undo: {
      // Curved backward arrow pointing left
      const double w = std::max(1.4, s * 0.15);
      const double acx = cx + h * 0.08;
      const double acy = cy + h * 0.24;
      const double rad = h * 0.66;
      const double startA = -0.82 * kPi;
      drawArcStroke(ctx, acx, acy, rad, startA, 0.96 * kPi, w, argb);
      const double tipX = acx + rad * std::cos(startA);
      const double tipY = acy + rad * std::sin(startA);
      ctx.set_stroke_style(col(argb));
      ctx.set_stroke_width(w);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.set_stroke_join(BL_STROKE_JOIN_ROUND);
      BLPath arrow;
      arrow.move_to(tipX - h * 0.04, tipY - h * 0.44);
      arrow.line_to(tipX - h * 0.06, tipY + h * 0.02);
      arrow.line_to(tipX + h * 0.40, tipY + h * 0.04);
      ctx.stroke_path(arrow);
      break;
    }
    case IconKind::Redo: {
      // Curved forward arrow pointing right (exact mirror of Undo)
      const double w = std::max(1.4, s * 0.15);
      const double acx = cx - h * 0.08;
      const double acy = cy + h * 0.24;
      const double rad = h * 0.66;
      const double startA = -0.18 * kPi;
      drawArcStroke(ctx, acx, acy, rad, startA, -0.96 * kPi, w, argb);
      const double tipX = acx + rad * std::cos(startA);
      const double tipY = acy + rad * std::sin(startA);
      ctx.set_stroke_style(col(argb));
      ctx.set_stroke_width(w);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.set_stroke_join(BL_STROKE_JOIN_ROUND);
      BLPath arrow;
      arrow.move_to(tipX + h * 0.04, tipY - h * 0.44);
      arrow.line_to(tipX + h * 0.06, tipY + h * 0.02);
      arrow.line_to(tipX - h * 0.40, tipY + h * 0.04);
      ctx.stroke_path(arrow);
      break;
    }
    case IconKind::Help: {
      if (isHardpixelFontModeActive()) {
        drawHardpixelText(ctx, 10.0f, "?", cx, cy, 16.0, argb, 1);
      } else {
        const double w = std::max(1.35, s * 0.145);
        BLPath q;
        q.move_to(cx - h * 0.42, cy - h * 0.36);
        q.cubic_to(cx - h * 0.42, cy - h * 0.88, cx + h * 0.46, cy - h * 0.88, cx + h * 0.46, cy - h * 0.34);
        q.cubic_to(cx + h * 0.46, cy + h * 0.02, cx, cy - h * 0.02, cx, cy + h * 0.28);
        ctx.set_stroke_style(col(argb));
        ctx.set_stroke_width(w);
        ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
        ctx.stroke_path(q);
        ctx.set_fill_style(col(argb));
        ctx.fill_circle(cx, cy + h * 0.66, std::max(1.0, w * 0.62));
      }
      break;
    }
  }
}

void drawMicroGrain(BLContext& ctx, const ThemeEngine& themes, const RectF& r, float alpha) {
  if (alpha <= 0.001f || r.w <= 1.0 || r.h <= 1.0) return;
  ctx.save();
  ctx.set_global_alpha(static_cast<double>(alpha));
  BLPattern pat(themes.microGrainTile(), BL_EXTEND_MODE_REPEAT);
  ctx.set_fill_style(pat);
  ctx.fill_rect(r.x, r.y, r.w, r.h);
  ctx.restore();
}

void drawBrushedMetal(BLContext& ctx, const ThemeEngine& themes, const RectF& r, float alpha, bool gunmetal) {
  if (alpha <= 0.001f || r.w <= 1.0 || r.h <= 1.0) return;
  ctx.save();
  ctx.clip_to_rect(BLRect(r.x, r.y, r.w, r.h));
  ctx.set_global_alpha(static_cast<double>(alpha));
  const BLImage& tile = gunmetal ? themes.pbrSprites().brushedGunmetalTile()
                                 : themes.pbrSprites().brushedObsidianTile();
  BLPattern pat(tile, BL_EXTEND_MODE_REPEAT);
  ctx.set_fill_style(pat);
  ctx.fill_rect(r.x, r.y, r.w, r.h);
  ctx.restore();
}

void drawCornerScrew(BLContext& ctx, double cx, double cy, double r) {
  ctx.set_fill_style(col(0xAA030407u));
  ctx.fill_circle(cx, cy + 0.4, r + 1.0);
  ctx.set_stroke_style(col(0x1EFFFFFFu));
  ctx.set_stroke_width(0.65);
  ctx.stroke_circle(cx, cy + 0.3, r + 0.9);
  BLGradient sg(BLLinearGradientValues(cx, cy - r, cx, cy + r));
  sg.add_stop(0.0, col(0xFF475060u));
  sg.add_stop(0.45, col(0xFF232832u));
  sg.add_stop(1.0, col(0xFF101319u));
  ctx.set_fill_style(sg);
  ctx.fill_circle(cx, cy, r);
  ctx.set_stroke_style(col(0xCC05070Au));
  ctx.set_stroke_width(0.85);
  ctx.stroke_line(cx - r * 0.52, cy - r * 0.35, cx + r * 0.52, cy + r * 0.35);
}

void drawPbrHexScrew(BLContext& ctx, const ThemeEngine& themes, double cx, double cy, double radius, bool silver) {
  const BLImage& img = themes.pbrSprites().hexScrew(silver);
  const double d = radius * 2.4;
  ctx.blit_image(BLRect(cx - d * 0.5, cy - d * 0.5, d, d), img);
}

void drawMilledGroove(BLContext& ctx, double x0, double y, double x1) {
  ctx.set_stroke_style(col(0x9A000000u));
  ctx.set_stroke_width(1.1);
  ctx.stroke_line(x0, y, x1, y);
  ctx.set_stroke_style(col(0x1EFFFFFFu));
  ctx.stroke_line(x0, y + 1.1, x1, y + 1.1);
}

static uint32_t chooseModGlowColor(uint32_t baseAccent) noexcept {
  const int r = static_cast<int>((baseAccent >> 16) & 0xFFu);
  const int g = static_cast<int>((baseAccent >> 8) & 0xFFu);
  const int b = static_cast<int>(baseAccent & 0xFFu);
  // If the control itself is already blue/cyan, glow warm luminous amber-gold underneath so it never blends in!
  if (b > r + 35 && g > 105) return 0xFFFBBF24u;
  return 0xFF38BDF8u;
}

void drawSectionCard(BLContext& ctx,
                     const ThemeEngine& themes,
                     const ResolvedTheme& rt,
                     const RectF& r,
                     const std::string& title,
                     uint32_t accentOverride) {
  const bool isMinimal = (rt.pbrFinish == PbrFinish::MonolithMinimal);
  const bool isTitanium = (rt.pbrFinish == PbrFinish::TitaniumOled);
  const bool isChroma = (rt.pbrFinish == PbrFinish::ChromaStudio);
  const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isBios = (rt.panelStyle == PanelStyle::PixelBios || rt.pbrFinish == PbrFinish::BiosPixelGrid);
  const bool isForgebit = (rt.panelStyle == PanelStyle::HardpixelPlate || rt.pbrFinish == PbrFinish::ForgebitHardpixel);
  const uint32_t accent = isMinimal
                              ? rt.colors.accent
                              : (isTitanium
                                     ? (accentOverride ? ThemeEngine::blendColor(accentOverride, rt.colors.accent, 0.32f) : rt.colors.accent)
                                     : (accentOverride ? accentOverride : rt.colors.accent));
  const double rad = std::clamp(static_cast<double>(rt.borderRadius), 2.0, 7.0);

  if (isForgebit) {
    // FORGEBIT HI-BIT HARDPIXEL PLATE: Forged steel armor plate with 45-deg chamfers,
    // Bayer-dithered metal texture, corner hex bolts & weathered enamel instrument-color header!
    const double sx = snapPx(r.x);
    const double sy = snapPx(r.y);
    const double sw = std::max(12.0, snapPx(r.x + r.w) - sx);
    const double sh = std::max(12.0, snapPx(r.y + r.h) - sy);
    const EnamelRamp enamel = makeIndustrialEnamelRamp(accent);

    // Separate hard 2px bottom-right module cast shadow onto chassis iron
    ctx.set_fill_style(col(0xCC06080Au));
    ctx.fill_rect(sx + 2.0, sy + 2.0, sw, sh);

    // Chamfered forged gunmetal armor plate frame
    drawHardpixelRectBevel(ctx, sx, sy, sw, sh, 0xFF21262Cu, 0xFF47505Cu, 0xFF0E1115u, 0xFF090B0Eu, true);

    // Seamless Bayer-dithered forged steel texture inside plate
    ctx.save();
    ctx.clip_to_rect(BLRect(sx + 2.0, sy + 2.0, std::max(0.0, sw - 4.0), std::max(0.0, sh - 4.0)));
    BLPattern platePat(themes.hardpixelSprites().forgedSteelTile(), BL_EXTEND_MODE_REPEAT);
    ctx.set_fill_style(platePat);
    ctx.fill_rect(sx + 2.0, sy + 2.0, sw - 4.0, sh - 4.0);

    // Subtle dark inner recessed bay below header so controls pop with high contrast
    const double hdrH = title.empty() ? 0.0 : 21.0;
    if (!title.empty()) {
      // Riveted painted industrial enamel header plate tinted by instrument/zone color!
      drawHardpixelRectBevel(ctx, sx + 2.0, sy + 2.0, sw - 4.0, hdrH - 1.0,
                             enamel.base, enamel.hi, enamel.dark, 0xFF0A0C0Fu, false);
      // Subtle lower shaded enamel strip (2-step hardpixel shading, zero smooth gradient!)
      ctx.set_fill_style(col(enamel.mid));
      ctx.fill_rect(sx + 3.0, sy + 2.0 + std::floor(hdrH * 0.55), sw - 6.0, std::max(1.0, hdrH - 3.0 - std::floor(hdrH * 0.55)));
      // Bottom milled groove under header
      ctx.set_fill_style(col(0xFF090B0Eu));
      ctx.fill_rect(sx + 2.0, sy + hdrH + 1.0, sw - 4.0, 1.0);
      ctx.set_fill_style(col(0xFF363D46u));
      ctx.fill_rect(sx + 2.0, sy + hdrH + 2.0, sw - 4.0, 1.0);

      drawHardpixelText(ctx, 10.0f, title, sx + sw * 0.5, sy + 2.0 + (hdrH - 1.0) * 0.5,
                        std::max(24.0, sw - 26.0), enamel.inkOnBase, 1);
    }
    ctx.restore();
    return;
  }

  if (isBios) {
    // BIOS / PIXEL-GRID: Zero glow, zero gradients, strict 2x2 pixel-grid aligned frame with per-instrument accents!
    const double sx = snapBios(r.x);
    const double sy = snapBios(r.y);
    const double sw = std::max(8.0, snapBios(r.x + r.w) - sx);
    const double sh = std::max(8.0, snapBios(r.y + r.h) - sy);
    // Hard black BIOS drop shadow (+2px, +2px)
    ctx.set_fill_style(col(0xFF000000u));
    ctx.fill_rect(sx + kBiosPx, sy + kBiosPx, sw, sh);
    // Solid dark BIOS panel background
    ctx.set_fill_style(col(rt.colors.sectionBg));
    ctx.fill_rect(sx, sy, sw, sh);
    // Crisp 2px pixel-grid border
    drawBiosRectOutline(ctx, sx, sy, sw, sh, rt.colors.border);
    if (!title.empty()) {
      const double hdrH = 20.0;
      ctx.set_fill_style(col(rt.colors.header));
      ctx.fill_rect(sx + kBiosPx, sy + kBiosPx, sw - kBiosPx * 2.0, hdrH - kBiosPx);
      // 4px pixel accent block on left of header
      ctx.set_fill_style(col(accent));
      ctx.fill_rect(sx + kBiosPx, sy + kBiosPx, 4.0, hdrH - kBiosPx);
      ctx.set_fill_style(col(rt.colors.border));
      ctx.fill_rect(sx, sy + hdrH, sw, kBiosPx);
      const BLFont f = themes.makeMonoFont(9.6f, true);
      drawText(ctx, f, title, sx + 10.0, sy + hdrH * 0.5 + 0.5, std::max(24.0, sw - 18.0),
               accent, TextAlign::Left);
    }
    return;
  }

  if (rt.panelStyle == PanelStyle::RecessedPbr3D) {
    const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
    const double hdrH = 22.0;

    if (isCryo) {
      // CRYO GLASS LAB: Frosted arctic cryogenic glass card — deep sapphire-ice substrate,
      // frosted crystal texture weave, luminous ice-cyan top refraction edge, crisp glass hairline
      ctx.set_fill_style(col(0x7402060Cu));
      ctx.fill_round_rect(r.x + 0.5, r.y + 1.8, r.w, r.h, rad);

      BLGradient cardBg(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      cardBg.add_stop(0.00, col(0xFF102036u));
      cardBg.add_stop(0.22, col(0xFF0C1829u));
      cardBg.add_stop(0.84, col(0xFF091321u));
      cardBg.add_stop(1.00, col(0xFF070F1Bu));
      ctx.set_fill_style(cardBg);
      ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);

      ctx.save();
      ctx.clip_to_rect(BLRect(r.x + 0.5, r.y + 0.5, std::max(0.0, r.w - 1.0), std::max(0.0, r.h - 1.0)));

      BLPattern pat(themes.pbrSprites().cryoFrostTile(), BL_EXTEND_MODE_REPEAT);
      ctx.save();
      ctx.set_global_alpha(0.28);
      ctx.set_fill_style(pat);
      ctx.fill_rect(r.x, r.y, r.w, r.h);
      ctx.restore();

      if (!title.empty()) {
        BLGradient hdrBg(BLLinearGradientValues(r.x, r.y, r.right(), r.y));
        hdrBg.add_stop(0.00, col(ThemeEngine::withAlpha(accent, 46)));
        hdrBg.add_stop(0.48, col(0x1838E8FFu));
        hdrBg.add_stop(1.00, col(0x16050A14u));
        ctx.set_fill_style(hdrBg);
        ctx.fill_rect(r.x, r.y, r.w, hdrH);

        BLGradient divG(BLLinearGradientValues(r.x, r.y + hdrH, r.right(), r.y + hdrH));
        divG.add_stop(0.00, col(ThemeEngine::withAlpha(accent, 175)));
        divG.add_stop(0.55, col(0x387DF9FFu));
        divG.add_stop(1.00, col(0x1438BDF8u));
        ctx.set_stroke_style(divG);
        ctx.set_stroke_width(0.95);
        ctx.stroke_line(r.x + 2.0, r.y + hdrH, r.right() - 2.0, r.y + hdrH);

        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f)));
        ctx.fill_round_rect(r.x + 2.5, r.y + 4.5, 2.8, hdrH - 9.0, 1.4);
      }

      // Frosted arctic glass upper refraction specular line
      BLGradient topEdge(BLLinearGradientValues(r.x, r.y + 0.9, r.right(), r.y + 0.9));
      topEdge.add_stop(0.00, col(0x887DF9FFu));
      topEdge.add_stop(0.45, col(0x46C8F8FFu));
      topEdge.add_stop(1.00, col(0x227DF9FFu));
      ctx.set_stroke_style(topEdge);
      ctx.set_stroke_width(1.05);
      ctx.stroke_line(r.x + rad, r.y + 0.9, r.right() - rad, r.y + 0.9);
      ctx.restore();

      BLGradient rimGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      rimGrad.add_stop(0.0, col(0xFF2B527Au));
      rimGrad.add_stop(0.5, col(0xFF1B3552u));
      rimGrad.add_stop(1.0, col(0xFF13263Cu));
      ctx.set_stroke_style(rimGrad);
      ctx.set_stroke_width(1.05);
      ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);

      if (!title.empty()) {
        const BLFont f = themes.makeSansFont(10.6f, true);
        drawText(ctx, f, title, r.x + 12.0, r.y + hdrH * 0.5, std::max(24.0, r.w - 22.0),
                 0xFFEFF8FFu, TextAlign::Left);
      }
      return;
    }

    if (isChroma) {
      // CHROMA STUDIO 3D: Architectural precision studio card — deep midnight-slate satin surface,
      // luminous 3.5px left-edge semantic accent spine, gentle header tint wash, crisp hairline frame, ZERO bloat!
      ctx.set_fill_style(col(0x7003060Cu));
      ctx.fill_round_rect(r.x + 0.5, r.y + 1.8, r.w, r.h, rad);

      BLGradient cardBg(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      cardBg.add_stop(0.00, col(0xFF151C2Bu));
      cardBg.add_stop(0.18, col(0xFF121825u));
      cardBg.add_stop(0.85, col(0xFF0F1420u));
      cardBg.add_stop(1.00, col(0xFF0C111Bu));
      ctx.set_fill_style(cardBg);
      ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);

      ctx.save();
      ctx.clip_to_rect(BLRect(r.x + 0.5, r.y + 0.5, std::max(0.0, r.w - 1.0), std::max(0.0, r.h - 1.0)));

      // Subtle diagonal satin ceramic micro-weave
      BLPattern pat(themes.pbrSprites().chromaSatinTile(), BL_EXTEND_MODE_REPEAT);
      ctx.save();
      ctx.set_global_alpha(0.24);
      ctx.set_fill_style(pat);
      ctx.fill_rect(r.x, r.y, r.w, r.h);
      ctx.restore();

      if (!title.empty()) {
        // Gentle vertical ambient wash bleeding subtly from the semantic module header into top of bay
        BLGradient bayWash(BLLinearGradientValues(r.x, r.y + hdrH, r.x, r.y + std::min(r.h, hdrH + 72.0)));
        bayWash.add_stop(0.0, col(ThemeEngine::withAlpha(accent, 18)));
        bayWash.add_stop(1.0, col(0x00000000u));
        ctx.set_fill_style(bayWash);
        ctx.fill_rect(r.x, r.y + hdrH, r.w, std::min(r.h, hdrH + 72.0));

        // Subtle semantic color wash fading gently left-to-right across the module header
        BLGradient hdrBg(BLLinearGradientValues(r.x, r.y, r.right(), r.y));
        hdrBg.add_stop(0.00, col(ThemeEngine::withAlpha(accent, 52)));
        hdrBg.add_stop(0.42, col(ThemeEngine::withAlpha(accent, 18)));
        hdrBg.add_stop(0.84, col(0x14080D18u));
        hdrBg.add_stop(1.00, col(0x18070B14u));
        ctx.set_fill_style(hdrBg);
        ctx.fill_rect(r.x, r.y, r.w, hdrH);

        // Crisp translucent horizontal header divider rule with luminous colored left tail
        BLGradient divG(BLLinearGradientValues(r.x, r.y + hdrH, r.right(), r.y + hdrH));
        divG.add_stop(0.00, col(ThemeEngine::withAlpha(accent, 150)));
        divG.add_stop(0.45, col(0x34FFFFFFu));
        divG.add_stop(1.00, col(0x14FFFFFFu));
        ctx.set_stroke_style(divG);
        ctx.set_stroke_width(0.95);
        ctx.stroke_line(r.x + 2.0, r.y + hdrH, r.right() - 2.0, r.y + hdrH);

        // Luminous 3.5px vertical left-edge semantic accent spine
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 100)));
        ctx.fill_round_rect(r.x + 1.0, r.y + 3.0, 6.0, hdrH - 6.0, 2.5);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.26f)));
        ctx.fill_round_rect(r.x + 2.0, r.y + 4.0, 3.2, hdrH - 8.0, 1.5);
      }

      // Signature chromatic top-edge hairline fading cleanly left-to-right
      BLGradient topEdge(BLLinearGradientValues(r.x, r.y + 0.9, r.right(), r.y + 0.9));
      topEdge.add_stop(0.00, col(ThemeEngine::withAlpha(accent, 165)));
      topEdge.add_stop(0.45, col(0x30FFFFFFu));
      topEdge.add_stop(1.00, col(0x18FFFFFFu));
      ctx.set_stroke_style(topEdge);
      ctx.set_stroke_width(1.05);
      ctx.stroke_line(r.x + rad, r.y + 0.9, r.right() - rad, r.y + 0.9);
      ctx.restore();

      // Clean anodized slate perimeter hairline (zero heavy double borders)
      BLGradient rimGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      rimGrad.add_stop(0.0, col(ThemeEngine::blendColor(0xFF33435Eu, accent, 0.22f)));
      rimGrad.add_stop(0.45, col(0xFF253147u));
      rimGrad.add_stop(1.0, col(0xFF1D2638u));
      ctx.set_stroke_style(rimGrad);
      ctx.set_stroke_width(1.05);
      ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);

      if (!title.empty()) {
        const BLFont f = themes.makeSansFont(10.5f, true);
        drawText(ctx, f, title, r.x + 12.0, r.y + hdrH * 0.5, std::max(24.0, r.w - 22.0),
                 0xFFF4F8FFu, TextAlign::Left);
      }
      return;
    }

    // 1. OUTER MACHINED BEVEL STEP
    ctx.set_fill_style(col(isGunmetal ? 0xFF0A0D12u : 0xFF07090Du));
    ctx.fill_round_rect(r.x - 1.2, r.y - 1.2, r.w + 2.4, r.h + 2.4, rad + 1.2);
    ctx.set_stroke_style(col(isGunmetal ? 0x52FFFFFFu : (isTitanium ? 0x30A5D8FFu : (isMinimal ? 0x22FFFFFFu : 0x2CFFFFFFu))));
    ctx.set_stroke_width(1.1);
    ctx.stroke_line(r.x + rad, r.bottom() + 1.3, r.right() - rad, r.bottom() + 1.3);
    ctx.set_stroke_style(col(isGunmetal ? 0x2EFFFFFFu : 0x16FFFFFFu));
    ctx.stroke_line(r.right() + 1.2, r.y + rad, r.right() + 1.2, r.bottom() - rad);

    // 2. DEEPLY RECESSED ANODIZED BRUSHED-METAL / BEAD-BLASTED TITANIUM WELL
    BLGradient wellBg(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
    if (isGunmetal) {
      wellBg.add_stop(0.00, col(0xFF151A22u));
      wellBg.add_stop(0.18, col(0xFF1D232Cu));
      wellBg.add_stop(0.84, col(0xFF232934u));
      wellBg.add_stop(1.00, col(0xFF2A313Du));
    } else if (isTitanium) {
      wellBg.add_stop(0.00, col(0xFF090C11u));
      wellBg.add_stop(0.18, col(0xFF0F131Au));
      wellBg.add_stop(0.86, col(0xFF131821u));
      wellBg.add_stop(1.00, col(0xFF171D28u));
    } else if (isMinimal) {
      wellBg.add_stop(0.00, col(0xFF101318u));
      wellBg.add_stop(0.20, col(0xFF14181Fu));
      wellBg.add_stop(0.85, col(0xFF171C24u));
      wellBg.add_stop(1.00, col(0xFF1B2029u));
    } else {
      wellBg.add_stop(0.00, col(0xFF0B0E14u));
      wellBg.add_stop(0.16, col(0xFF11151Du));
      wellBg.add_stop(0.86, col(0xFF161B24u));
      wellBg.add_stop(1.00, col(0xFF1B212Cu));
    }
    ctx.set_fill_style(wellBg);
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);

    // 3. CLIPPED INTERIOR: Brushed / Bead-blasted metal + deep carved top/side shadows + header finish
    ctx.save();
    ctx.clip_to_rect(BLRect(r.x + 0.5, r.y + 0.5, std::max(0.0, r.w - 1.0), std::max(0.0, r.h - 1.0)));

    if (isTitanium) {
      BLPattern pat(themes.pbrSprites().microBlastedTitaniumTile(), BL_EXTEND_MODE_REPEAT);
      ctx.save();
      ctx.set_global_alpha(0.32);
      ctx.set_fill_style(pat);
      ctx.fill_rect(r.x, r.y, r.w, r.h);
      ctx.restore();
    } else {
      drawBrushedMetal(ctx, themes, r, isGunmetal ? 0.36f : (isMinimal ? 0.22f : 0.32f), isGunmetal);
    }

    if (!isGunmetal && !isMinimal && !isTitanium) {
      BLGradient wash(BLLinearGradientValues(r.x, r.y + hdrH, r.x, r.bottom()));
      wash.add_stop(0.0, col(ThemeEngine::withAlpha(accent, 34)));
      wash.add_stop(0.35, col(ThemeEngine::withAlpha(accent, 12)));
      wash.add_stop(1.0, col(0x00000000u));
      ctx.set_fill_style(wash);
      ctx.fill_rect(r.x, r.y, r.w, r.h);
    }

    const double shadowStartY = (!isGunmetal && !isMinimal && !isTitanium && !title.empty()) ? (r.y + hdrH) : r.y;
    BLGradient topSh(BLLinearGradientValues(r.x, shadowStartY, r.x, shadowStartY + 15.0));
    topSh.add_stop(0.0, col(isMinimal ? 0x9E000000u : 0xCC000000u));
    topSh.add_stop(0.35, col(isMinimal ? 0x3A000000u : 0x55000000u));
    topSh.add_stop(1.0, col(0x00000000u));
    ctx.set_fill_style(topSh);
    ctx.fill_rect(r.x, shadowStartY, r.w, 15.0);

    BLGradient leftSh(BLLinearGradientValues(r.x, r.y, r.x + 7.0, r.y));
    leftSh.add_stop(0.0, col(isMinimal ? 0x66000000u : 0x88000000u));
    leftSh.add_stop(1.0, col(0x00000000u));
    ctx.set_fill_style(leftSh);
    ctx.fill_rect(r.x, r.y, 7.0, r.h);

    BLGradient rightSh(BLLinearGradientValues(r.right(), r.y, r.right() - 6.0, r.y));
    rightSh.add_stop(0.0, col(isMinimal ? 0x48000000u : 0x66000000u));
    rightSh.add_stop(1.0, col(0x00000000u));
    ctx.set_fill_style(rightSh);
    ctx.fill_rect(r.right() - 6.0, r.y, 6.0, r.h);

    if (!title.empty()) {
      if (isTitanium) {
        // TITANIUM OLED 3D: Dark precision anodized titanium header + top specular catch-light + milled divider
        BLGradient hdrGrad(BLLinearGradientValues(r.x, r.y, r.x, r.y + hdrH));
        hdrGrad.add_stop(0.0, col(0xFF171C25u));
        hdrGrad.add_stop(0.55, col(0xFF11151Cu));
        hdrGrad.add_stop(1.0, col(0xFF0C0F15u));
        ctx.set_fill_style(hdrGrad);
        ctx.fill_rect(r.x, r.y, r.w, hdrH);
        ctx.set_stroke_style(col(0x28FFFFFFu));
        ctx.set_stroke_width(0.8);
        ctx.stroke_line(r.x + rad, r.y + 1.0, r.right() - rad, r.y + 1.0);
        drawMilledGroove(ctx, r.x + 2.0, r.y + hdrH, r.right() - 2.0);
      } else if (isMinimal) {
        // MONOLITH MATTE: Restrained architectural dark monochrome header strip (zero visual color clutter!)
        BLGradient hdrGrad(BLLinearGradientValues(r.x, r.y, r.x, r.y + hdrH));
        hdrGrad.add_stop(0.0, col(0xFF191D25u));
        hdrGrad.add_stop(1.0, col(0xFF13161Du));
        ctx.set_fill_style(hdrGrad);
        ctx.fill_rect(r.x, r.y, r.w, hdrH);
        drawMilledGroove(ctx, r.x + 2.0, r.y + hdrH, r.right() - 2.0);
      } else if (!isGunmetal) {
        // OBSIDIAN STUDIO: Bold solid anodized color-zone header bar
        BLGradient hdrGrad(BLLinearGradientValues(r.x, r.y, r.x, r.y + hdrH));
        hdrGrad.add_stop(0.00, col(ThemeEngine::brighten(accent, 1.18f)));
        hdrGrad.add_stop(0.14, col(ThemeEngine::brighten(accent, 1.02f)));
        hdrGrad.add_stop(0.86, col(ThemeEngine::brighten(accent, 0.78f)));
        hdrGrad.add_stop(1.00, col(ThemeEngine::brighten(accent, 0.64f)));
        ctx.set_fill_style(hdrGrad);
        ctx.fill_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, hdrH, rad - 0.5);
        ctx.fill_rect(r.x + 0.5, r.y + hdrH * 0.5, r.w - 1.0, hdrH * 0.5);
        drawBrushedMetal(ctx, themes, {r.x, r.y, r.w, hdrH}, 0.14f, true);
        ctx.set_stroke_style(col(0x68FFFFFFu));
        ctx.set_stroke_width(1.0);
        ctx.stroke_line(r.x + rad, r.y + 1.2, r.right() - rad, r.y + 1.2);
        ctx.set_fill_style(col(0xCC030508u));
        ctx.fill_rect(r.x, r.y + hdrH, r.w, 1.5);
      } else {
        // SATIN GUNMETAL: Deep recessed dark anodized header strip with subtle bronze rule
        BLGradient hdrGrad(BLLinearGradientValues(r.x, r.y, r.x, r.y + hdrH));
        hdrGrad.add_stop(0.0, col(0xFF0E1218u));
        hdrGrad.add_stop(0.5, col(0xFF151A22u));
        hdrGrad.add_stop(1.0, col(0xFF11151Cu));
        ctx.set_fill_style(hdrGrad);
        ctx.fill_rect(r.x, r.y, r.w, hdrH);
        ctx.set_stroke_style(col(0xAA000000u));
        ctx.set_stroke_width(1.2);
        ctx.stroke_line(r.x + 2.0, r.y + hdrH, r.right() - 2.0, r.y + hdrH);
        ctx.set_stroke_style(col(0x28F59E0Bu));
        ctx.set_stroke_width(0.8);
        ctx.stroke_line(r.x + 2.0, r.y + hdrH + 1.1, r.right() - 2.0, r.y + hdrH + 1.1);
      }
    }
    ctx.restore();

    // 4. SCULPTED PERIMETER BEVEL FRAME
    if (isTitanium) {
      ctx.set_stroke_style(col(0xD804060Au));
      ctx.set_stroke_width(1.8);
      ctx.stroke_round_rect(r.x, r.y, r.w, r.h, rad);
      BLGradient rimGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      rimGrad.add_stop(0.0, col(0xFF475569u));
      rimGrad.add_stop(0.5, col(0xFF283140u));
      rimGrad.add_stop(1.0, col(0xFF3A4658u));
      ctx.set_stroke_style(rimGrad);
      ctx.set_stroke_width(1.1);
      ctx.stroke_round_rect(r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0, std::max(1.5, rad - 0.6));
    } else if (isMinimal) {
      ctx.set_stroke_style(col(0xCC07090Du));
      ctx.set_stroke_width(1.5);
      ctx.stroke_round_rect(r.x, r.y, r.w, r.h, rad);
      ctx.set_stroke_style(col(0xFF313846u));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(r.x + 0.9, r.y + 0.9, r.w - 1.8, r.h - 1.8, std::max(1.5, rad - 0.6));
    } else if (isGunmetal) {
      ctx.set_stroke_style(col(0xD8080B10u));
      ctx.set_stroke_width(2.2);
      ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);
      BLGradient rimGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      rimGrad.add_stop(0.0, col(0xFFD0985Cu));
      rimGrad.add_stop(0.5, col(0xFF8C6B4Au));
      rimGrad.add_stop(1.0, col(0xFFAE8254u));
      ctx.set_stroke_style(rimGrad);
      ctx.set_stroke_width(1.35);
      ctx.stroke_round_rect(r.x + 1.4, r.y + 1.4, r.w - 2.8, r.h - 2.8, std::max(1.5, rad - 1.0));
    } else {
      ctx.set_stroke_style(col(0xCC030508u));
      ctx.set_stroke_width(1.6);
      ctx.stroke_round_rect(r.x, r.y, r.w, r.h, rad);
      ctx.set_stroke_style(col(ThemeEngine::withAlpha(accent, 195)));
      ctx.set_stroke_width(1.25);
      ctx.stroke_round_rect(r.x + 0.9, r.y + 0.9, r.w - 1.8, r.h - 1.8, std::max(1.5, rad - 0.6));
    }

    // 5. BAKED COUNTERSUNK HEX SOCKET SCREWS
    if (!isMinimal && r.w >= 135.0 && r.h >= 96.0) {
      drawPbrHexScrew(ctx, themes, r.x + 9.5, r.bottom() - 9.5, 3.6, isGunmetal);
      drawPbrHexScrew(ctx, themes, r.right() - 9.5, r.bottom() - 9.5, 3.6, isGunmetal);
      if ((isGunmetal || isTitanium) && !title.empty()) {
        drawPbrHexScrew(ctx, themes, r.right() - 9.5, r.y + 11.0, 3.2, isGunmetal);
      }
    }

    // 6. CRISP ENGRAVED HARDWARE TITLE
    if (!title.empty()) {
      const BLFont f = themes.makeSansFont(isMinimal ? 10.2f : 10.6f, true);
      if (isTitanium) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 115)));
        ctx.fill_round_rect(r.x + 6.5, r.y + 5.0, 7.0, 12.0, 3.0);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f)));
        ctx.fill_round_rect(r.x + 8.3, r.y + 6.8, 3.2, 8.4, 1.4);
        const double titleRightPad = (r.w >= 135.0 && r.h >= 96.0) ? 28.0 : 18.0;
        drawText(ctx, f, title, r.x + 17.0, r.y + hdrH * 0.5, std::max(24.0, r.w - titleRightPad),
                 0xFFF2F6FCu, TextAlign::Left);
      } else if (isMinimal) {
        ctx.set_fill_style(col(0xFF5A6475u));
        ctx.fill_round_rect(r.x + 8.5, r.y + 7.5, 2.8, 7.0, 1.2);
        drawText(ctx, f, title, r.x + 16.5, r.y + hdrH * 0.5, std::max(24.0, r.w - 24.0),
                 0xFFD8E0ECu, TextAlign::Left);
      } else if (!isGunmetal) {
        drawText(ctx, f, title, r.cx(), r.y + hdrH * 0.5 + 0.5, std::max(24.0, r.w - 18.0),
                 0x55FFFFFFu, TextAlign::Center);
        drawText(ctx, f, title, r.cx(), r.y + hdrH * 0.5 - 0.3, std::max(24.0, r.w - 18.0),
                 0xFF0A0D13u, TextAlign::Center);
      } else {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 140)));
        ctx.fill_round_rect(r.x + 6.5, r.y + 5.2, 6.5, 11.6, 2.5);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::brighten(accent, 1.35f)));
        ctx.fill_round_rect(r.x + 8.0, r.y + 6.8, 3.4, 8.4, 1.4);

        const double titleRightPad = (r.w >= 135.0 && r.h >= 96.0) ? 30.0 : 18.0;
        drawText(ctx, f, title, r.x + 17.0, r.y + hdrH * 0.5, std::max(24.0, r.w - titleRightPad),
                 0xFFE6ECF5u, TextAlign::Left);
      }
    }
    return;
  }

  // Subtle ambient contact shadow underneath module plate
  ctx.set_fill_style(col(0x48000000u));
  ctx.fill_round_rect(r.x + 0.5, r.y + 1.5, r.w, r.h, rad);

  // Top-down 2.5D anodized metal / matte chassis gradient
  BLGradient bg(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  bg.add_stop(0.0, col(ThemeEngine::brighten(rt.colors.sectionBg, 1.12f)));
  bg.add_stop(0.18, col(ThemeEngine::brighten(rt.colors.sectionBg, 1.03f)));
  bg.add_stop(1.0, col(ThemeEngine::brighten(rt.colors.sectionBg, 0.92f)));
  ctx.set_fill_style(bg);
  ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);

  // Recessed dark header band when titled (studio rack faceplate feel)
  if (!title.empty()) {
    const double hdrH = 21.0;
    ctx.save();
    ctx.clip_to_rect(BLRect(r.x + 1.0, r.y + 1.0, r.w - 2.0, hdrH));
    BLGradient hdrBg(BLLinearGradientValues(r.x, r.y, r.x, r.y + hdrH));
    hdrBg.add_stop(0.0, col(0x36000000u));
    hdrBg.add_stop(1.0, col(0x18000000u));
    ctx.set_fill_style(hdrBg);
    ctx.fill_round_rect(r.x + 1.0, r.y + 1.0, r.w - 2.0, hdrH + 4.0, std::max(1.0, rad - 1.0));
    ctx.restore();
  }

  // Crisp top specular edge (top-down studio light)
  ctx.set_stroke_style(col(0x17FFFFFFu));
  ctx.set_stroke_width(1.0);
  ctx.stroke_line(r.x + rad, r.y + 1.0, r.right() - rad, r.y + 1.0);

  // Outer machined chassis border
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 155)));
  ctx.set_stroke_width(1.0);
  ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);

  if (!title.empty()) {
    const double hdrY = r.y + 21.0;
    drawMilledGroove(ctx, r.x + 2.0, hdrY, r.right() - 2.0);

    // Focused LED status pip with specular core
    ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 75)));
    ctx.fill_round_rect(r.x + 6.5, r.y + 5.8, 5.0, 10.0, 2.0);
    ctx.set_fill_style(col(accent));
    ctx.fill_round_rect(r.x + 7.5, r.y + 7.0, 2.8, 7.6, 1.0);

    const BLFont f = themes.makeSansFont(10.2f, true);
    drawText(ctx, f, title, r.x + 15.0, r.y + 10.8, r.w - 22.0,
             ThemeEngine::blendColor(accent, rt.colors.text, 0.52f), TextAlign::Left);
  }
}

namespace {
ModIndicatorStyle resolveEffectiveModStyle(const ResolvedTheme& rt) {
  if (rt.modIndicatorStyle != ModIndicatorStyle::Adaptive) {
    return rt.modIndicatorStyle;
  }
  if (rt.pbrFinish == PbrFinish::BiosPixelGrid) {
    return ModIndicatorStyle::MicroTicks;
  }
  if (rt.faderStyle == FaderStyle::SegmentedVu) {
    return ModIndicatorStyle::SideRail;
  }
  if (rt.pbrFinish == PbrFinish::ChromaStudio || rt.pbrFinish == PbrFinish::CryoGlassLab) {
    return ModIndicatorStyle::DualEdgeGlow;
  }
  if (rt.pbrFinish == PbrFinish::MonolithMinimal) {
    return ModIndicatorStyle::MicroTicks;
  }
  if (rt.knobStyle == KnobStyle::VintageFluted || rt.knobStyle == KnobStyle::ChickenHead) {
    return ModIndicatorStyle::VintageFilament;
  }
  return ModIndicatorStyle::DeadFrontOptical;
}
} // namespace

void drawOledWindow(BLContext& ctx,
                    const ResolvedTheme& rt,
                    const RectF& r,
                    uint32_t accent,
                    double radius,
                    bool active) {
  const uint32_t ac = accent ? accent : rt.colors.accent;
  if (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate) {
    // FORGEBIT DISPLAY: Recessed matte bolted industrial CRT/phosphor window — ZERO OLED glass gloss!
    const double sx = snapPx(r.x);
    const double sy = snapPx(r.y);
    const double sw = std::max(8.0, snapPx(r.x + r.w) - sx);
    const double sh = std::max(8.0, snapPx(r.y + r.h) - sy);
    const EnamelRamp enamel = makeIndustrialEnamelRamp(ac);
    // Inverted bevel (recessed cavity: dark top-left, lit bottom-right steel lip)
    drawHardpixelRectBevel(ctx, sx, sy, sw, sh, rt.colors.lcdBg,
                           0xFF06080Au, 0xFF3A424Du, active ? enamel.base : 0xFF0A0C0Fu, false);
    // Subtle 2px horizontal phosphor scanline grid inside matte substrate (zero glossy sheen)
    ctx.set_fill_style(col(0x16FFFFFFu));
    for (double yLine = sy + 3.0; yLine < sy + sh - 2.0; yLine += 3.0) {
      ctx.fill_rect(sx + 2.0, yLine, std::max(0.0, sw - 4.0), 1.0);
    }
    return;
  }
  if (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios) {
    // BIOS / Pixel-Grid: Pure flat CRT terminal window — ZERO OLED glass, ZERO gloss, ZERO glow!
    const double sx = snapBios(r.x);
    const double sy = snapBios(r.y);
    const double sw = std::max(8.0, snapBios(r.x + r.w) - sx);
    const double sh = std::max(8.0, snapBios(r.y + r.h) - sy);
    ctx.set_fill_style(col(0xFF000000u));
    ctx.fill_rect(sx, sy, sw, sh);
    drawBiosRectOutline(ctx, sx, sy, sw, sh, active ? ac : rt.colors.border);
    return;
  }
  const double rad = std::clamp(radius, 2.0, std::min(r.w, r.h) * 0.42);
  const bool glossy = rt.oledGlassGloss || rt.pbrFinish == PbrFinish::TitaniumOled ||
                      rt.pbrFinish == PbrFinish::ChromaStudio || rt.pbrFinish == PbrFinish::CryoGlassLab;

  // Soft recessed housing cavity shadow (ZERO 1px digital border!)
  ctx.set_fill_style(col(0xAA020306u));
  ctx.fill_round_rect(r.x - 1.2, r.y - 1.2, r.w + 2.4, r.h + 2.4, rad + 1.2);

  // Deep jet OLED glass substrate
  const uint32_t oledTop = ThemeEngine::brighten(rt.colors.lcdBg, 0.72f);
  const uint32_t oledBot = ThemeEngine::brighten(rt.colors.lcdBg, 1.06f);
  BLGradient bg(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  bg.add_stop(0.00, col(oledTop));
  bg.add_stop(0.55, col(rt.colors.lcdBg));
  bg.add_stop(1.00, col(oledBot));
  ctx.set_fill_style(bg);
  ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);

  // Clip all interior glass shading & reflection cleanly to the rounded OLED aperture
  ctx.save();
  BLPath clipP;
  clipP.add_round_rect(BLRoundRect(r.x, r.y, r.w, r.h, rad));
  ctx.clip_to_rect(BLRect(r.x, r.y, r.w, r.h));

  // Optional custom OLED frame/glass artwork from theme pack
  if (rt.oledFrameImage) {
    ctx.blit_image(BLRect(r.x, r.y, r.w, r.h), *rt.oledFrameImage);
  }

  // Subtle ambient OLED phosphor bloom inside deep black glass
  if (active || glossy) {
    BLGradient glow(BLRadialGradientValues(r.cx(), r.cy(), r.cx(), r.cy(), std::max(r.w, r.h) * 0.65));
    glow.add_stop(0.0, col(ThemeEngine::withAlpha(ac, active ? 26 : 12)));
    glow.add_stop(1.0, col(0x00000000u));
    ctx.set_fill_style(glow);
    ctx.fill_path(clipP);
  }

  // Natural smooth diagonal sapphire glass sheen (NO hard pixel lines!)
  if (glossy) {
    BLPath gloss;
    const double yMidL = r.y + r.h * 0.50;
    const double yMidR = r.y + r.h * 0.20;
    gloss.move_to(r.x, r.y);
    gloss.line_to(r.right(), r.y);
    gloss.line_to(r.right(), yMidR);
    gloss.quad_to(r.cx(), r.y + r.h * 0.40, r.x, yMidL);
    gloss.close();
    BLGradient gl(BLLinearGradientValues(r.x, r.y, r.x, r.y + r.h * 0.52));
    gl.add_stop(0.00, col(0x22FFFFFFu));
    gl.add_stop(0.45, col(0x0DFFFFFFu));
    gl.add_stop(1.00, col(0x00FFFFFFu));
    ctx.set_fill_style(gl);
    ctx.fill_path(gloss);
  }

  // Multi-sided soft recessed inner bezel shadows (makes glass sit physically inside the metal panel without any 1px pixel stroke!)
  const double shTop = std::min(9.0, r.h * 0.24);
  BLGradient topSh(BLLinearGradientValues(r.x, r.y, r.x, r.y + shTop));
  topSh.add_stop(0.0, col(0xC8000000u));
  topSh.add_stop(0.45, col(0x48000000u));
  topSh.add_stop(1.0, col(0x00000000u));
  ctx.set_fill_style(topSh);
  ctx.fill_rect(r.x, r.y, r.w, shTop);

  const double shSide = std::min(6.0, r.w * 0.08);
  BLGradient leftSh(BLLinearGradientValues(r.x, r.y, r.x + shSide, r.y));
  leftSh.add_stop(0.0, col(0x78000000u));
  leftSh.add_stop(1.0, col(0x00000000u));
  ctx.set_fill_style(leftSh);
  ctx.fill_rect(r.x, r.y, shSide, r.h);

  BLGradient rightSh(BLLinearGradientValues(r.right() - shSide, r.y, r.right(), r.y));
  rightSh.add_stop(0.0, col(0x00000000u));
  rightSh.add_stop(1.0, col(0x78000000u));
  ctx.set_fill_style(rightSh);
  ctx.fill_rect(r.right() - shSide, r.y, shSide, r.h);

  const double shBot = std::min(5.0, r.h * 0.14);
  BLGradient botSh(BLLinearGradientValues(r.x, r.bottom() - shBot, r.x, r.bottom()));
  botSh.add_stop(0.0, col(0x00000000u));
  botSh.add_stop(1.0, col(0x64000000u));
  ctx.set_fill_style(botSh);
  ctx.fill_rect(r.x, r.bottom() - shBot, r.w, shBot);

  ctx.restore();
}

namespace {
// Pixel-exact recessed sculpted titanium keycap for Titanium OLED 3D buttons & switches.
// Adapts seamlessly to ANY aspect ratio (square MULTI, wide ALG 05/32, narrow <, OP 1..6, UNISON)
// with zero stretched corners, zero outer gaps, and a clean recessed micro-slit LED bar.
void drawTitaniumKeycap(BLContext& ctx,
                        const ThemeEngine& themes,
                        const RectF& r,
                        double rad,
                        bool active,
                        bool hovered,
                        uint32_t accent,
                        bool drawLedSlit) {
  const double rr = std::clamp(rad, 2.0, std::min(r.w, r.h) * 0.35);

  // 1. Tight machined dark recess cavity (exact 1.0px fit around keycap, zero loose gap!)
  ctx.set_fill_style(col(0xF005070Bu));
  ctx.fill_round_rect(r.x - 1.0, r.y - 1.0, r.w + 2.0, r.h + 2.0, rr + 0.8);

  // 2. Keycap body fills 100% of r (depressed slightly +0.6px when active)
  const double dy = active ? 0.6 : 0.0;
  const RectF cap{r.x + 0.4, r.y + 0.4 + dy, std::max(2.0, r.w - 0.8), std::max(2.0, r.h - 0.8 - dy)};

  // Subtle downward shadow inside cavity when unpressed
  if (!active) {
    ctx.set_fill_style(col(0xAA000000u));
    ctx.fill_round_rect(cap.x, cap.y + 1.0, cap.w, cap.h, rr);
  }

  // Sculpted titanium metallic gradient
  BLGradient g(BLLinearGradientValues(cap.x, cap.y, cap.x, cap.bottom()));
  if (active) {
    g.add_stop(0.00, col(ThemeEngine::blendColor(0xFF282F3Bu, accent, 0.18f)));
    g.add_stop(0.35, col(ThemeEngine::blendColor(0xFF1D222Bu, accent, 0.14f)));
    g.add_stop(1.00, col(ThemeEngine::blendColor(0xFF141820u, accent, 0.10f)));
  } else {
    g.add_stop(0.00, col(hovered ? 0xFF394252u : 0xFF2E3542u));
    g.add_stop(0.22, col(hovered ? 0xFF262D39u : 0xFF1F2530u));
    g.add_stop(0.85, col(hovered ? 0xFF1B2029u : 0xFF161A22u));
    g.add_stop(1.00, col(0xFF11141Bu));
  }
  ctx.set_fill_style(g);
  ctx.fill_round_rect(cap.x, cap.y, cap.w, cap.h, rr);

  // Micro-blasted titanium texture overlay (tiled at native 1:1 scale — ZERO stretching!)
  ctx.save();
  ctx.clip_to_rect(BLRect(cap.x, cap.y, cap.w, cap.h));
  BLPattern tex(themes.pbrSprites().microBlastedTitaniumTile());
  tex.set_extend_mode(BL_EXTEND_MODE_REPEAT);
  ctx.set_comp_op(BL_COMP_OP_SRC_OVER);
  ctx.set_global_alpha(0.16);
  ctx.set_fill_style(tex);
  ctx.fill_round_rect(cap.x, cap.y, cap.w, cap.h, rr);
  ctx.set_global_alpha(1.0);
  ctx.restore();

  // Soft overhead titanium bevel catch-light (subtle, zero pixel border!)
  ctx.set_stroke_style(col(active ? 0x26FFFFFFu : (hovered ? 0x42FFFFFFu : 0x2EFFFFFFu)));
  ctx.set_stroke_width(0.85);
  ctx.stroke_line(cap.x + rr, cap.y + 0.7, cap.right() - rr, cap.y + 0.7);

  // Subtle recessed laser-slit LED bar (along bottom edge on active keycaps, clean & hardware-authentic)
  if (drawLedSlit && active && cap.w >= 18.0) {
    const double slitW = std::clamp(cap.w * 0.48, 10.0, std::max(10.0, cap.w - 10.0));
    const double sx = cap.cx() - slitW * 0.5;
    const double sy = cap.bottom() - 2.6;
    ctx.save();
    ctx.set_comp_op(BL_COMP_OP_PLUS);
    ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 95)));
    ctx.fill_round_rect(sx - 2.0, sy - 1.2, slitW + 4.0, 4.0, 1.8);
    ctx.restore();
    ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f)));
    ctx.fill_round_rect(sx, sy, slitW, 1.6, 0.8);
  }
}

// Brand-new flush architectural glass-matte button/pad for Chroma Studio 3D.
// Completely distinct from Titanium raised keycaps & flat bars:
// satin midnight-slate glass pad, tinted translucent active wash, razor hairline top bevel,
// crisp luminous bottom accent edge & left micro status indicator when active.
void drawChromaKeycap(BLContext& ctx,
                      const RectF& r,
                      double rad,
                      bool active,
                      bool hovered,
                      uint32_t accent,
                      bool drawBottomBar) {
  const double rr = std::clamp(rad, 3.0, std::min(r.w, r.h) * 0.42);
  // Subtle ambient contact lift
  ctx.set_fill_style(col(0x6604070Eu));
  ctx.fill_round_rect(r.x, r.y + 1.0, r.w, r.h, rr);

  // Flush satin glass-slate body with translucent accent tint when active
  BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  if (active) {
    g.add_stop(0.00, col(ThemeEngine::blendColor(0xFF1D283Du, accent, 0.34f)));
    g.add_stop(0.55, col(ThemeEngine::blendColor(0xFF141D2Eu, accent, 0.24f)));
    g.add_stop(1.00, col(ThemeEngine::blendColor(0xFF101725u, accent, 0.18f)));
  } else {
    g.add_stop(0.00, col(hovered ? 0xFF243046u : 0xFF1A2233u));
    g.add_stop(1.00, col(hovered ? 0xFF192234u : 0xFF121826u));
  }
  ctx.set_fill_style(g);
  ctx.fill_round_rect(r.x, r.y, r.w, r.h, rr);

  // Top edge specular glass sheen
  ctx.set_stroke_style(col(active ? 0x44FFFFFFu : (hovered ? 0x30FFFFFFu : 0x1AFFFFFFu)));
  ctx.set_stroke_width(0.8);
  ctx.stroke_line(r.x + rr, r.y + 0.75, r.right() - rr, r.y + 0.75);

  // Clean hairline architectural border (single crisp stroke, zero loose gaps)
  ctx.set_stroke_style(col(active ? ThemeEngine::withAlpha(accent, 225)
                                  : (hovered ? ThemeEngine::withAlpha(accent, 145) : 0xFF2A3750u)));
  ctx.set_stroke_width(active ? 1.05 : 0.9);
  ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rr);

  // Luminous full-width bottom accent rail on active state
  if (drawBottomBar && active && r.w >= 14.0) {
    const double bw = std::max(6.0, r.w - 8.0);
    const double bx = r.cx() - bw * 0.5;
    const double by = r.bottom() - 2.3;
    ctx.save();
    ctx.set_comp_op(BL_COMP_OP_PLUS);
    ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 92)));
    ctx.fill_round_rect(bx - 1.5, by - 1.0, bw + 3.0, 3.4, 1.5);
    ctx.restore();
    ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.32f)));
    ctx.fill_round_rect(bx, by, bw, 1.5, 0.75);
  }
}
} // namespace

void drawKnob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s) {
  const bool isMinimal = (rt.pbrFinish == PbrFinish::MonolithMinimal);
  const uint32_t accent = isMinimal ? rt.colors.accent : (s.accent ? s.accent : rt.colors.accent);
  const double norm = std::clamp(s.norm, 0.0, 1.0);
  const bool active = s.dragging || s.hovered;

  // Deterministic non-clipping geometry inside rect (guarantees PBR socket never touches headers/edges!)
  const bool isRing = (rt.knobStyle == KnobStyle::DualDeckRing);
  const bool isPbr = (!isRing && rt.knobStyle == KnobStyle::MachinedPbr3D);
  const double labelH = s.label.empty() ? 0.0 : 13.5;
  const double pillH = isRing ? 0.0 : 14.5;
  const double padTop = isPbr ? (s.mod.active ? 9.5 : 8.0) : (s.mod.active ? 7.5 : 4.5);
  const double availKnobH = std::max(18.0, s.rect.h - labelH - pillH - padTop - 2.0);
  const double availKnobW = std::max(18.0, s.rect.w - (isPbr ? 16.0 : 8.0));
  const double maxRFromH = std::max(8.5, availKnobH * 0.44);
  const double maxRFromW = std::max(8.5, availKnobW * 0.44);
  const double r = std::clamp(std::min(maxRFromW, maxRFromH), 8.5, 21.5);
  const double cx = s.rect.cx();
  const double cy = s.rect.y + r + padTop;

  const double startA = 0.75 * kPi;
  const double sweepA = 1.50 * kPi;
  const double valA = startA + norm * sweepA;
  const double zeroA = s.bipolar ? (startA + 0.5 * sweepA) : startA;

  if (rt.knobStyle == KnobStyle::HardpixelLayered || rt.pbrFinish == PbrFinish::ForgebitHardpixel) {
    // FORGEBIT 5-LAYER LIGHT-LOCKED HARDPIXEL KNOB:
    //  Shadow Layer -> L0 Stationary Bolted Housing -> L1 Continuous 2.5px Pixel Ring Arc ->
    //  L2 30-Frame Pixel-Grid Rotating 12-Tooth Gear (exact 1:1 angular sync with pointer!) ->
    //  L3 Stationary Top-Left Bayer Light Overlay -> L4 Machined Milled-Slot Pointer + Axle Rivet!
    const EnamelRamp enamel = makeIndustrialEnamelRamp(accent);
    const double scx = snapPx(cx);
    const double scy = snapPx(cy);
    const double dialR = std::max(10.0, std::floor(r));
    const double houseD = std::floor(dialR * 2.36);
    const double gearD = std::floor(dialR * 1.94);

    if (s.multiSelected) {
      drawHardpixelRectBevel(ctx, s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0,
                             0x00000000u, 0xFF38BDF8u, 0xFF38BDF8u, 0xFF38BDF8u, false);
    }

    const double houseX = snapPx(scx - houseD * 0.5);
    const double houseY = snapPx(scy - houseD * 0.48);

    // 1. Separate directional bottom-right cast shadow sprite (nearest-neighbor crisp!)
    themes.hardpixelSprites().blitNearest(ctx, houseX, houseY, houseD, houseD,
                                          themes.hardpixelSprites().knobShadow(), 1u);

    // 2. L0: Stationary bolted cast-iron housing & recessed well
    themes.hardpixelSprites().blitNearest(ctx, houseX, houseY, houseD, houseD,
                                          themes.hardpixelSprites().knobHousing(), 2u);

    // 3. L1: Clean continuous 2.5px circular pixel-grid ring arc (zero broken/jagged segments!)
    const double qNorm = std::round(norm * 27.0) / 27.0;
    const double qValA = startA + qNorm * sweepA;
    const double rRingIn = dialR + 1.6;
    const double rRingOut = dialR + 4.2;

    // Dark recessed ring channel + subtle steel inactive track
    drawHardpixelRingArc(ctx, scx, scy, rRingIn - 0.6, rRingOut + 0.6, startA, sweepA, 0xFF090B0Eu);
    drawHardpixelRingArc(ctx, scx, scy, rRingIn, rRingOut, startA, sweepA, 0xFF28303Au);

    // Crisp continuous active value ring
    if (s.bipolar) {
      if (std::abs(qValA - zeroA) > 0.02) {
        drawHardpixelRingArc(ctx, scx, scy, rRingIn, rRingOut,
                             std::min(zeroA, qValA), std::abs(qValA - zeroA),
                             active ? 0xFFF8F4ECu : enamel.led);
      }
    } else if (qNorm > 0.008) {
      drawHardpixelRingArc(ctx, scx, scy, rRingIn, rRingOut,
                           startA, qValA - startA,
                           active ? 0xFFF8F4ECu : enamel.led);
    }

    // Crisp outer modulation range ring when modulated
    if (s.mod.active) {
      const double mA0 = startA + std::clamp(s.mod.minNorm, 0.0, 1.0) * sweepA;
      const double mA1 = startA + std::clamp(s.mod.maxNorm, 0.0, 1.0) * sweepA;
      if (std::abs(mA1 - mA0) > 0.02) {
        drawHardpixelRingArc(ctx, scx, scy, rRingOut + 0.5, rRingOut + 2.0,
                             std::min(mA0, mA1), std::abs(mA1 - mA0), rt.colors.accent2);
      }
    }

    // Minimal machined cardinal calibration pips (min / center / max)
    const double pipR = rRingOut + 2.4;
    for (int ci = 0; ci < 3; ++ci) {
      const double ca = startA + (static_cast<double>(ci) * 0.5) * sweepA;
      const double px = snapPx(scx + std::cos(ca) * pipR);
      const double py = snapPx(scy + std::sin(ca) * pipR);
      ctx.set_fill_style(col(0xFF7B8594u));
      ctx.fill_rect(px - 1.0, py - 1.0, 2.0, 2.0);
    }

    // 4. L2: Rotating 12-tooth knurled gear frame — EXACT 1:1 angular sync with qValA!
    const double toothPeriod = (2.0 * kPi) / 12.0;
    double toothAngle = std::fmod(qValA, toothPeriod);
    if (toothAngle < 0.0) toothAngle += toothPeriod;
    const int gearPhase = static_cast<int>(std::lround((toothAngle / toothPeriod) *
                                                       static_cast<double>(HardpixelSpriteBank::kKnobGearFrames))) %
                          HardpixelSpriteBank::kKnobGearFrames;
    const double gearX = snapPx(scx - gearD * 0.5);
    const double gearY = snapPx(scy - gearD * 0.5);
    themes.hardpixelSprites().blitNearest(ctx, gearX, gearY, gearD, gearD,
                                          themes.hardpixelSprites().knobGearFrame(gearPhase),
                                          100u + static_cast<uint32_t>(gearPhase));

    // 5. L3: Stationary Bayer-dithered top-left highlight & bottom-right shadow overlay
    themes.hardpixelSprites().blitNearest(ctx, gearX, gearY, gearD, gearD,
                                          themes.hardpixelSprites().knobLightOverlay(), 3u);

    // 6. L4: Cohesive machined milled-slot pointer recessed into the steel cap + center pivot hub
    const double cosA = std::cos(qValA);
    const double sinA = std::sin(qValA);
    const double p0x = scx + cosA * (dialR * 0.14);
    const double p0y = scy + sinA * (dialR * 0.14);
    const double p1x = scx + cosA * (dialR * 0.72);
    const double p1y = scy + sinA * (dialR * 0.72);
    // Subtle steel rim bevel along the bottom-right edge of the milled groove
    drawHardpixelLine(ctx, p0x + 1.0, p0y + 1.0, p1x + 1.0, p1y + 1.0, 0xFF6B7685u, 1);
    // Deep recessed milled dark channel carved into the knob face
    drawHardpixelLine(ctx, p0x, p0y, p1x, p1y, 0xFF0A0C0Fu, 3);
    // Painted enamel inlay core inside the milled channel
    const double i0x = scx + cosA * (dialR * 0.24);
    const double i0y = scy + sinA * (dialR * 0.24);
    const double i1x = scx + cosA * (dialR * 0.68);
    const double i1y = scy + sinA * (dialR * 0.68);
    drawHardpixelLine(ctx, i0x, i0y, i1x, i1y, active ? 0xFFFFFFFFu : enamel.base, (dialR >= 15.0) ? 2 : 1);
    // Bright tip pixel + machined steel center axle rivet boss
    ctx.set_fill_style(col(active ? 0xFFFFFFFFu : enamel.led));
    ctx.fill_rect(snapPx(i1x) - 1.0, snapPx(i1y) - 1.0, 2.0, 2.0);
    // Center steel axle cap (integrates pointer naturally into knob geometry)
    ctx.set_fill_style(col(0xFF0A0C0Fu));
    ctx.fill_rect(scx - 2.0, scy - 2.0, 5.0, 5.0);
    ctx.set_fill_style(col(0xFF56606Cu));
    ctx.fill_rect(scx - 1.0, scy - 1.0, 2.0, 2.0);
    ctx.set_fill_style(col(0xFF28303Au));
    ctx.fill_rect(scx, scy, 2.0, 2.0);

    // 7. Recessed matte industrial value readout & crisp hardpixel label below
    double curY = snapPx(scy + dialR + 3.0);
    if (!s.valueText.empty()) {
      const double vw = std::min(s.rect.w - 4.0, std::max(40.0, measureHardpixelText(8.0f, s.valueText) + 8.0));
      const double vx = snapPx(scx - vw * 0.5);
      drawHardpixelRectBevel(ctx, vx, curY, vw, 13.0,
                             active ? enamel.dark : 0xFF0A0D10u,
                             0xFF050709u, 0xFF353D47u,
                             active ? enamel.led : 0xFF0A0C0Fu, false);
      drawHardpixelText(ctx, 8.0f, s.valueText, scx, curY + 6.5, vw - 4.0,
                        active ? 0xFFFFFFFFu : rt.colors.lcdText, 1);
      curY += 14.0;
    }
    if (!s.label.empty()) {
      drawHardpixelText(ctx, 8.0f, s.label, scx, curY + 5.5, s.rect.w - 2.0,
                        active ? enamel.led : rt.colors.text, 1);
    }
    if (s.mod.active) {
      drawModSourceDots(ctx, scx, std::min(s.rect.bottom() - 1.0, curY + 14.5), s.mod);
    }
    return;
  }

  if (rt.knobStyle == KnobStyle::PixelBios || rt.pbrFinish == PbrFinish::BiosPixelGrid) {
    // BIOS / PIXEL-GRID KNOB: Strict 2x2 shared pixel grid, 21 discrete pointer angles,
    // cleanly spaced 13-dot discrete pixel range scale (zero jagged touching arc!), ZERO glow/gradients!
    const double dialR = std::max(7.0, r - 1.5);
    const double scx = snapBios(cx) + 1.0;
    const double scy = snapBios(cy) + 1.0;
    const double ringR = dialR + 4.8;

    // Quantize pointer angle to 21 discrete pixel-art steps so pixels align consistently at every stop
    const double qNorm = std::round(norm * 20.0) / 20.0;
    const double qValA = startA + qNorm * sweepA;

    // Clean 13-tick discrete 2x2 pixel ring around knob with breathing room
    constexpr int kTicks = 12;
    for (int t = 0; t <= kTicks; ++t) {
      const double tn = static_cast<double>(t) / static_cast<double>(kTicks);
      const double ta = startA + tn * sweepA;
      const int gx = toBiosGrid(scx + std::cos(ta) * ringR);
      const int gy = toBiosGrid(scy + std::sin(ta) * ringR);
      bool lit = false;
      if (s.bipolar) {
        const double lo = std::min(0.5, qNorm);
        const double hi = std::max(0.5, qNorm);
        lit = (tn >= lo - 0.04 && tn <= hi + 0.04);
      } else {
        lit = (tn <= qNorm + 0.035 && qNorm > 0.01);
      }
      uint32_t dotCol = lit ? (active ? 0xFFFFFFFFu : accent) : 0xFF283448u;
      if (s.mod.active && tn >= s.mod.minNorm - 0.04 && tn <= s.mod.maxNorm + 0.04) {
        dotCol = rt.colors.accent2;
      }
      fillBiosCell(ctx, gx, gy, dotCol);
    }

    // Hard black pixel offset shadow (+2, +2)
    drawBiosCircle(ctx, scx + kBiosPx, scy + kBiosPx, dialR, 0xFF000000u, 0xFF000000u);
    // Solid dark-slate pixel-grid dial body
    drawBiosCircle(ctx, scx, scy, dialR, active ? 0xFF1A2538u : 0xFF111824u,
                   active ? accent : rt.colors.border);

    // Bresenham pixel pointer line snapped to the exact same 2x2 grid
    drawBiosLine(ctx,
                 scx + std::cos(qValA) * 2.0, scy + std::sin(qValA) * 2.0,
                 scx + std::cos(qValA) * (dialR - 2.0), scy + std::sin(qValA) * (dialR - 2.0),
                 active ? 0xFFFFFFFFu : accent);
    // Center pixel pivot dot
    fillBiosCell(ctx, toBiosGrid(scx), toBiosGrid(scy), rt.colors.border);

    // Crisp BIOS value & label below knob
    double curY = cy + r + 5.5;
    if (!s.valueText.empty()) {
      const double vw = std::min(s.rect.w - 4.0, 56.0);
      const double vx = snapBios(cx - vw * 0.5);
      const double vy = snapBios(curY);
      ctx.set_fill_style(col(active ? accent : 0xFF05070Bu));
      ctx.fill_rect(vx, vy, snapBios(vw), 12.0);
      drawText(ctx, themes.makeMonoFont(8.0f, true), s.valueText, cx, vy + 6.0, vw - 2.0,
               active ? 0xFF090C12u : rt.colors.lcdText, TextAlign::Center);
      curY += 13.0;
    }
    if (!s.label.empty()) {
      drawText(ctx, themes.makeMonoFont(8.0f, true), s.label, cx, curY + 5.5, s.rect.w - 2.0,
               active ? accent : rt.colors.text, TextAlign::Center);
    }
    return;
  }

  if (s.multiSelected) {
    ctx.set_stroke_style(col(0xCC38BDF8u));
    ctx.set_stroke_width(1.4);
    ctx.stroke_round_rect(s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0, 4.0);
  }

  if (!isRing) {
    const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
    const bool isTitanium = (rt.pbrFinish == PbrFinish::TitaniumOled);
    const bool isChroma = (rt.pbrFinish == PbrFinish::ChromaStudio);
    const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
    const ModIndicatorStyle modStyle = resolveEffectiveModStyle(rt);
    const double trackR = r + (isPbr ? 3.8 : 3.4);
    const double modR = trackR + 4.1;

    // Recessed circular LED channel ring for Obsidian/Gunmetal PBR styles;
    // Titanium, Chroma Studio and Cryo Glass Lab let the chassis background show cleanly beneath the knob (ZERO black hole!).
    if (isPbr && !isTitanium && !isChroma && !isCryo) {
      const double outerWellR = (s.mod.active && modStyle != ModIndicatorStyle::MicroTicks) ? (modR + 2.3) : (trackR + 2.3);
      ctx.set_fill_style(col(0xDD04060Au));
      ctx.fill_circle(cx, cy, outerWellR);
      drawArcStroke(ctx, cx, cy, outerWellR + 0.25, 0.14 * kPi, 0.72 * kPi, 0.95,
                    isGunmetal ? 0x46FFFFFFu : 0x24FFFFFFu);
      ctx.set_stroke_style(col(0xCC000000u));
      ctx.set_stroke_width(1.1);
      ctx.stroke_circle(cx, cy, outerWellR - 0.4);
    }

    // Recessed inner value channel / calibrated dial ticks
    if (rt.knobStyle == KnobStyle::ChickenHead || rt.knobStyle == KnobStyle::VintageFluted) {
      ctx.set_stroke_style(col(0x48FFFFFFu));
      ctx.set_stroke_width(1.0);
      for (int t = 0; t <= 10; ++t) {
        const double ta = startA + (sweepA * t) / 10.0;
        const double rIn = (t == 0 || t == 5 || t == 10) ? (trackR - 1.6) : (trackR - 0.5);
        ctx.stroke_line(cx + std::cos(ta) * rIn, cy + std::sin(ta) * rIn,
                        cx + std::cos(ta) * (trackR + 1.8), cy + std::sin(ta) * (trackR + 1.8));
      }
    } else if (isChroma || isCryo) {
      // Chroma Studio: Crisp thin dark track groove + subtle outer micro dots (airy & stimulating)
      drawArcStroke(ctx, cx, cy, trackR, startA, sweepA, 2.4, 0x88060A12u);
      drawArcStroke(ctx, cx, cy, trackR, startA, sweepA, 1.0, 0x26FFFFFFu);
      if (!s.mod.active) {
        for (int t = 0; t <= 10; ++t) {
          const double ta = startA + (sweepA * t) / 10.0;
          const bool maj = (t == 0 || t == 5 || t == 10);
          ctx.set_fill_style(col(maj ? ThemeEngine::withAlpha(accent, 170) : 0x36FFFFFFu));
          ctx.fill_circle(cx + std::cos(ta) * (trackR + 3.0), cy + std::sin(ta) * (trackR + 3.0), maj ? 1.15 : 0.7);
        }
      }
    } else {
      drawArcStroke(ctx, cx, cy, trackR, startA, sweepA, isPbr ? 3.4 : 3.0, 0xCC020407u);
      drawArcStroke(ctx, cx, cy, trackR, startA, sweepA, 1.5, isPbr ? 0x18FFFFFFu : 0x1EFFFFFFu);
      if (!s.mod.active) {
        if (isPbr) {
          for (int t = 0; t <= 10; ++t) {
            const double ta = startA + (sweepA * t) / 10.0;
            const bool maj = (t == 0 || t == 5 || t == 10);
            ctx.set_stroke_style(col(maj ? (isTitanium ? 0x72FFFFFFu : 0x58FFFFFFu) : 0x24FFFFFFu));
            ctx.set_stroke_width(maj ? 0.95 : 0.7);
            ctx.stroke_line(cx + std::cos(ta) * (trackR + 2.0), cy + std::sin(ta) * (trackR + 2.0),
                            cx + std::cos(ta) * (trackR + (maj ? 3.6 : 2.8)), cy + std::sin(ta) * (trackR + (maj ? 3.6 : 2.8)));
          }
        } else {
          ctx.set_stroke_style(col(0x38FFFFFFu));
          ctx.set_stroke_width(0.9);
          for (int t : {0, 5, 10}) {
            const double ta = startA + (sweepA * t) / 10.0;
            ctx.stroke_line(cx + std::cos(ta) * (trackR + 1.6), cy + std::sin(ta) * (trackR + 1.6),
                            cx + std::cos(ta) * (trackR + 3.1), cy + std::sin(ta) * (trackR + 3.1));
          }
        }
      }
    }

    // Bipolar center tick & focused INNER active value arc
    auto drawValueArc = [&](double a0, double sw) {
      if (isChroma) {
        // Vivid clean studio arc with subtle bloom + crisp jewel tip dot at valA
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, active ? 5.6 : 4.5, ThemeEngine::withAlpha(accent, active ? 56 : 36));
        ctx.restore();
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, 2.15, ThemeEngine::blendColor(accent, 0xFFFFFFFFu, active ? 0.34f : 0.14f));
        const double tx = cx + std::cos(valA) * trackR;
        const double ty = cy + std::sin(valA) * trackR;
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_circle(tx, ty, 1.55);
      } else if (isTitanium) {
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, 1.55, ThemeEngine::withAlpha(accent, active ? 240 : 180));
      } else if (isPbr) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, active ? 6.2 : 5.0, ThemeEngine::withAlpha(accent, active ? 28 : 18));
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, 2.6, ThemeEngine::withAlpha(accent, active ? 125 : 95));
        ctx.restore();
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, 1.8, ThemeEngine::blendColor(accent, 0xFFFFFFFFu, active ? 0.48f : 0.28f));
      } else {
        if (active) drawArcStroke(ctx, cx, cy, trackR, a0, sw, 4.0, ThemeEngine::withAlpha(accent, 55));
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, 2.1, accent);
      }
    };
    if (s.bipolar) {
      ctx.set_stroke_style(col(0x66FFFFFFu));
      ctx.set_stroke_width(1.1);
      ctx.stroke_line(cx + std::cos(zeroA) * (trackR - 1.6), cy + std::sin(zeroA) * (trackR - 1.6),
                      cx + std::cos(zeroA) * (trackR + 1.8), cy + std::sin(zeroA) * (trackR + 1.8));
      if (std::abs(valA - zeroA) > 0.02) {
        drawValueArc(std::min(zeroA, valA), std::abs(valA - zeroA));
      }
    } else if (norm > 0.008) {
      drawValueArc(startA, valA - startA);
    }

    // OUTER CONCENTRIC MODULATION CHANNEL (User-selectable: Option A Optical Slot | Option B Backlit Ticks | Option C Dual-Edge Glow)
    if (s.mod.active) {
      const auto segs = resolveModSegments(s.mod, themes, rt.macroRangeColor ? rt.macroRangeColor : chooseModGlowColor(accent));
      const double a0 = startA + s.mod.minNorm * sweepA;
      const double a1 = startA + s.mod.maxNorm * sweepA;
      const double swMod = std::max(0.04, a1 - a0);
      const double segSw = swMod / static_cast<double>(segs.count);
      const double cleanR = (modStyle == ModIndicatorStyle::MicroTicks) ? (modR - 0.5) : (modR - 0.4);

      if (modStyle == ModIndicatorStyle::MicroTicks) {
        // OPTION B — BACKLIT SCALE TICKS: Precision radial calibrated tick marks strictly across [a0, a1]
        const int nTicks = std::clamp(static_cast<int>(std::lround(swMod / 0.115)), 4, 36);
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int ti = 0; ti <= nTicks; ++ti) {
          const double frac = static_cast<double>(ti) / static_cast<double>(nTicks);
          const double ta = a0 + frac * swMod;
          const int segIdx = std::min(segs.count - 1, static_cast<int>(frac * segs.count));
          const uint32_t sc = segs.cols[static_cast<size_t>(segIdx)];
          const bool endCap = (ti == 0 || ti == nTicks);
          ctx.set_stroke_style(col(ThemeEngine::withAlpha(sc, endCap ? 95 : 46)));
          ctx.set_stroke_width(endCap ? 2.6 : 2.0);
          ctx.stroke_line(cx + std::cos(ta) * (cleanR - 1.5), cy + std::sin(ta) * (cleanR - 1.5),
                          cx + std::cos(ta) * (cleanR + 1.5), cy + std::sin(ta) * (cleanR + 1.5));
        }
        ctx.restore();
        for (int ti = 0; ti <= nTicks; ++ti) {
          const double frac = static_cast<double>(ti) / static_cast<double>(nTicks);
          const double ta = a0 + frac * swMod;
          const int segIdx = std::min(segs.count - 1, static_cast<int>(frac * segs.count));
          const uint32_t sc = segs.cols[static_cast<size_t>(segIdx)];
          const bool endCap = (ti == 0 || ti == nTicks);
          ctx.set_stroke_style(col(endCap ? ThemeEngine::blendColor(sc, 0xFFFFFFFFu, 0.40f)
                                          : ThemeEngine::withAlpha(sc, 230)));
          ctx.set_stroke_width(endCap ? 1.35 : 1.0);
          ctx.stroke_line(cx + std::cos(ta) * (cleanR - (endCap ? 1.8 : 1.2)),
                          cy + std::sin(ta) * (cleanR - (endCap ? 1.8 : 1.2)),
                          cx + std::cos(ta) * (cleanR + (endCap ? 1.8 : 1.2)),
                          cy + std::sin(ta) * (cleanR + (endCap ? 1.8 : 1.2)));
        }
      } else if (modStyle == ModIndicatorStyle::DualEdgeGlow) {
        // OPTION C — DUAL-EDGE CNC SLOT GLOW: Twin concentric hairline optical rails framing soft ambient band
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < segs.count; ++k) {
          const double sa = a0 + segSw * static_cast<double>(k);
          const uint32_t sc = segs.cols[static_cast<size_t>(k)];
          drawArcStrokeButt(ctx, cx, cy, cleanR, sa, segSw, 3.6, ThemeEngine::withAlpha(sc, 32));
        }
        ctx.restore();
        for (int k = 0; k < segs.count; ++k) {
          const double sa = a0 + segSw * static_cast<double>(k);
          const uint32_t sc = segs.cols[static_cast<size_t>(k)];
          drawArcStrokeButt(ctx, cx, cy, cleanR - 1.25, sa, segSw, 0.95, ThemeEngine::withAlpha(sc, 225));
          drawArcStrokeButt(ctx, cx, cy, cleanR + 1.15, sa, segSw, 0.95, ThemeEngine::withAlpha(sc, 225));
        }
        // Crisp end-cap ticks bridging inner & outer rail
        const double bAs[2] = {a0, a1};
        const uint32_t bCols[2] = {segs.cols[0], segs.cols[static_cast<size_t>(segs.count - 1)]};
        for (int bi = 0; bi < 2; ++bi) {
          ctx.set_stroke_style(col(ThemeEngine::blendColor(bCols[bi], 0xFFFFFFFFu, 0.45f)));
          ctx.set_stroke_width(1.1);
          ctx.stroke_line(cx + std::cos(bAs[bi]) * (cleanR - 1.4), cy + std::sin(bAs[bi]) * (cleanR - 1.4),
                          cx + std::cos(bAs[bi]) * (cleanR + 1.3), cy + std::sin(bAs[bi]) * (cleanR + 1.3));
        }
      } else if (modStyle == ModIndicatorStyle::VintageFilament) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < segs.count; ++k) {
          const uint32_t warm = ThemeEngine::blendColor(segs.cols[static_cast<size_t>(k)], 0xFFFFB454u, 0.35f);
          drawArcStrokeButt(ctx, cx, cy, cleanR, a0 + segSw * static_cast<double>(k), segSw, 3.6, ThemeEngine::withAlpha(warm, 30));
          drawArcStrokeButt(ctx, cx, cy, cleanR, a0 + segSw * static_cast<double>(k), segSw, 1.8, ThemeEngine::withAlpha(warm, 175));
        }
        ctx.restore();
      } else if (modStyle == ModIndicatorStyle::SideRail) {
        drawArcStroke(ctx, cx, cy, cleanR, startA, sweepA, 2.0, 0x88040812u);
        for (int k = 0; k < segs.count; ++k) {
          const uint32_t sc = segs.cols[static_cast<size_t>(k)];
          drawArcStrokeButt(ctx, cx, cy, cleanR, a0 + segSw * static_cast<double>(k), segSw, 2.0, ThemeEngine::withAlpha(sc, 225));
        }
      } else {
        // OPTION A — CENTERED OPTICAL SLOT: Single thin crisp semi-translucent arc on outer dial
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < segs.count; ++k) {
          const double sa = a0 + segSw * static_cast<double>(k);
          const uint32_t sc = segs.cols[static_cast<size_t>(k)];
          drawArcStrokeButt(ctx, cx, cy, cleanR, sa, segSw, 4.0, ThemeEngine::withAlpha(sc, 26));
        }
        ctx.restore();
        for (int k = 0; k < segs.count; ++k) {
          const double sa = a0 + segSw * static_cast<double>(k);
          const uint32_t sc = segs.cols[static_cast<size_t>(k)];
          drawArcStrokeButt(ctx, cx, cy, cleanR, sa, segSw, 1.9, ThemeEngine::withAlpha(sc, 210));
        }
      }

      // Clean razor-fine live position dot clamped strictly inside [minNorm, maxNorm]
      const double curClamped = std::clamp(s.mod.currentNorm, s.mod.minNorm, s.mod.maxNorm);
      const double curA = startA + curClamped * sweepA;
      const double bx = cx + std::cos(curA) * cleanR;
      const double by = cy + std::sin(curA) * cleanR;
      ctx.set_fill_style(col(0xF8FFFFFFu));
      ctx.fill_circle(bx, by, 1.65);
    }

    if (rt.knobBaseImage != nullptr || rt.knobBodyImage != nullptr ||
        rt.knobLightOverlayImage != nullptr || rt.knobPointerImage != nullptr) {
      // Multi-layer custom theme-pack knob: static base/shadow -> rotating body ->
      // STATIC lighting overlay (never rotates!) -> rotating pointer
      const BLRect kBox(cx - r * 1.15, cy - r * 1.15, r * 2.3, r * 2.3);
      if (rt.knobBaseImage != nullptr) {
        ctx.blit_image(kBox, *rt.knobBaseImage);
      }
      if (rt.knobBodyImage != nullptr) {
        ctx.save();
        ctx.translate(cx, cy);
        ctx.rotate(valA + kPi * 0.5);
        ctx.blit_image(BLRect(-r * 1.15, -r * 1.15, r * 2.3, r * 2.3), *rt.knobBodyImage);
        ctx.restore();
      }
      if (rt.knobLightOverlayImage != nullptr) {
        ctx.blit_image(kBox, *rt.knobLightOverlayImage);
      }
      if (rt.knobPointerImage != nullptr) {
        ctx.save();
        ctx.translate(cx, cy);
        ctx.rotate(valA + kPi * 0.5);
        ctx.blit_image(BLRect(-r * 1.15, -r * 1.15, r * 2.3, r * 2.3), *rt.knobPointerImage);
        ctx.restore();
      }
    } else if (rt.knobImage != nullptr) {
      // Custom theme-pack knob image sprite rotated to current value angle
      ctx.save();
      ctx.translate(cx, cy);
      ctx.rotate(valA + kPi * 0.5);
      ctx.blit_image(BLRect(-r * 1.15, -r * 1.15, r * 2.3, r * 2.3), *rt.knobImage);
      ctx.restore();
    } else if (rt.knobStyle == KnobStyle::MachinedPbr3D) {
      // BAKED 160x160 PBR RAY-SHADED CNC KNOB SPRITE (2x2 SSAA, Anisotropic Radial Sheen, Real Gaussian Shadow)
      const BLImage& knobImg = isCryo ? themes.pbrSprites().knobCryo()
                                      : (isChroma ? themes.pbrSprites().knobChroma()
                                                  : (isTitanium ? themes.pbrSprites().knobTitanium()
                                                                : (isGunmetal ? themes.pbrSprites().knobSilver()
                                                                              : themes.pbrSprites().knobObsidian())));
      const double sc = r / 54.0;
      ctx.blit_image(BLRect(cx - 80.0 * sc, cy - 74.0 * sc, 160.0 * sc, 160.0 * sc), knobImg);

      if (active) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_stroke_style(col(ThemeEngine::withAlpha(accent, 145)));
        ctx.set_stroke_width(1.35);
        ctx.stroke_circle(cx, cy, r - 0.3);
        ctx.restore();
      }

      // Clean engraved pointer needle (Chroma & Cryo feature luminous slot pointer + bright tip jewel!)
      const double p0 = r * ((isChroma || isCryo) ? 0.16 : 0.24);
      const double p1 = r * ((isChroma || isCryo) ? 0.72 : 0.78);
      ctx.set_stroke_style(col(0xD804060Au));
      ctx.set_stroke_width((isChroma || isCryo) ? 3.2 : 3.0);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.stroke_line(cx + std::cos(valA) * p0, cy + std::sin(valA) * p0,
                      cx + std::cos(valA) * p1, cy + std::sin(valA) * p1);

      if (isTitanium || isChroma || isCryo) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_stroke_style(col(ThemeEngine::withAlpha(accent, active ? 185 : ((isChroma || isCryo) ? 135 : 90))));
        ctx.set_stroke_width((isChroma || isCryo) ? 3.4 : 3.2);
        ctx.stroke_line(cx + std::cos(valA) * (r * ((isChroma || isCryo) ? 0.22 : 0.30)),
                        cy + std::sin(valA) * (r * ((isChroma || isCryo) ? 0.22 : 0.30)),
                        cx + std::cos(valA) * p1, cy + std::sin(valA) * p1);
        ctx.restore();
      }

      const uint32_t ptrCol = active ? ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.58f)
                                     : (isCryo ? 0xFFE6FCFFu
                                               : (isChroma ? ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.42f)
                                                           : (isTitanium ? ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.72f)
                                                                         : (isGunmetal ? 0xFF0E131Cu : 0xFFF1F5F9u))));
      ctx.set_stroke_style(col(ptrCol));
      ctx.set_stroke_width((isChroma || isCryo) ? 2.0 : 1.8);
      ctx.stroke_line(cx + std::cos(valA) * (r * ((isChroma || isCryo) ? 0.20 : 0.27)),
                      cy + std::sin(valA) * (r * ((isChroma || isCryo) ? 0.20 : 0.27)),
                      cx + std::cos(valA) * (r * ((isChroma || isCryo) ? 0.70 : 0.76)),
                      cy + std::sin(valA) * (r * ((isChroma || isCryo) ? 0.70 : 0.76)));
      if (isChroma || isCryo) {
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_circle(cx + std::cos(valA) * (r * 0.68), cy + std::sin(valA) * (r * 0.68), 1.15);
      }
    } else {
      // Soft top-down directional cast shadow for non-PBR 2.5D styles
      ctx.set_fill_style(col(0x52000000u));
      ctx.fill_circle(cx, cy + 3.2, r + 0.6);
      ctx.set_fill_style(col(0x8C000000u));
      ctx.fill_circle(cx, cy + 1.9, r);

    if (rt.knobStyle == KnobStyle::VintageFluted) {
      // Classic 10-flute dark bakelite skirt + conical machined aluminum insert
      BLPath flute;
      const int lobes = 10;
      for (int i = 0; i < lobes * 2; ++i) {
        const double ang = valA + (2.0 * kPi * i) / (lobes * 2);
        const double rad = (i & 1) ? (r * 0.87) : (r * 1.02);
        const double px = cx + std::cos(ang) * rad;
        const double py = cy + std::sin(ang) * rad;
        if (i == 0) flute.move_to(px, py);
        else flute.line_to(px, py);
      }
      flute.close();
      BLGradient bak(BLLinearGradientValues(cx, cy - r, cx, cy + r));
      bak.add_stop(0.0, col(0xFF2E2924u));
      bak.add_stop(0.55, col(0xFF15120Fu));
      bak.add_stop(1.0, col(0xFF090706u));
      ctx.set_fill_style(bak);
      ctx.fill_path(flute);
      ctx.set_stroke_style(col(active ? accent : 0x36FFFFFFu));
      ctx.set_stroke_width(active ? 1.15 : 0.75);
      ctx.stroke_path(flute);

      const double discR = r * 0.62;
      BLGradient alum(BLConicGradientValues(cx, cy, -0.7));
      alum.add_stop(0.0, col(0xFF8C97A8u));
      alum.add_stop(0.22, col(0xFFE5EAF0u));
      alum.add_stop(0.50, col(0xFF5D6778u));
      alum.add_stop(0.75, col(0xFFD8E0EBu));
      alum.add_stop(1.0, col(0xFF8C97A8u));
      ctx.set_fill_style(alum);
      ctx.fill_circle(cx, cy, discR);
      ctx.set_stroke_style(col(0x44FFFFFFu));
      ctx.set_stroke_width(0.7);
      ctx.stroke_circle(cx, cy, discR);

      ctx.set_stroke_style(col(active ? accent : 0xFF0F172Au));
      ctx.set_stroke_width(2.2);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.stroke_line(cx + std::cos(valA) * (r * 0.14), cy + std::sin(valA) * (r * 0.14),
                      cx + std::cos(valA) * (r * 0.94), cy + std::sin(valA) * (r * 0.94));
    } else if (rt.knobStyle == KnobStyle::ChickenHead) {
      // Vintage pointed studio/valve-amp chicken-head pointer cap
      const double perp = valA + kPi * 0.5;
      BLPath beak;
      beak.move_to(cx + std::cos(valA) * (r * 1.06), cy + std::sin(valA) * (r * 1.06));
      beak.line_to(cx + std::cos(perp) * (r * 0.56) - std::cos(valA) * (r * 0.25),
                   cy + std::sin(perp) * (r * 0.56) - std::sin(valA) * (r * 0.25));
      beak.line_to(cx - std::cos(valA) * (r * 0.78), cy - std::sin(valA) * (r * 0.78));
      beak.line_to(cx - std::cos(perp) * (r * 0.56) - std::cos(valA) * (r * 0.25),
                   cy - std::sin(perp) * (r * 0.56) - std::sin(valA) * (r * 0.25));
      beak.close();
      BLGradient chGrad(BLLinearGradientValues(cx - r, cy - r, cx + r, cy + r));
      chGrad.add_stop(0.0, col(0xFFF7F2E4u));
      chGrad.add_stop(0.55, col(0xFFD6C9A8u));
      chGrad.add_stop(1.0, col(0xFF8C7D5Eu));
      ctx.set_fill_style(chGrad);
      ctx.fill_circle(cx, cy, r * 0.54);
      ctx.fill_path(beak);
      ctx.set_stroke_style(col(active ? accent : 0xAA292218u));
      ctx.set_stroke_width(active ? 1.25 : 0.85);
      ctx.stroke_path(beak);

      ctx.set_stroke_style(col(active ? accent : 0xFF1F1912u));
      ctx.set_stroke_width(2.0);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.stroke_line(cx - std::cos(valA) * (r * 0.42), cy - std::sin(valA) * (r * 0.42),
                      cx + std::cos(valA) * (r * 0.92), cy + std::sin(valA) * (r * 0.92));
    } else if (rt.knobStyle == KnobStyle::BrushedSilver) {
      // CNC machined aluminum Hi-Fi knob with conical metallic sheen
      BLGradient outer(BLLinearGradientValues(cx, cy - r, cx, cy + r));
      outer.add_stop(0.0, col(0xFFECEFF3u));
      outer.add_stop(0.50, col(0xFF8B94A3u));
      outer.add_stop(1.0, col(0xFF3E4552u));
      ctx.set_fill_style(outer);
      ctx.fill_circle(cx, cy, r);
      ctx.set_stroke_style(col(active ? accent : 0x60FFFFFFu));
      ctx.set_stroke_width(active ? 1.25 : 0.85);
      ctx.stroke_circle(cx, cy, r);

      const double innerR = r * 0.78;
      BLGradient face(BLConicGradientValues(cx, cy, -0.5));
      face.add_stop(0.0, col(0xFFA8B1BEu));
      face.add_stop(0.24, col(0xFFF3F6FAu));
      face.add_stop(0.50, col(0xFF7B8596u));
      face.add_stop(0.76, col(0xFFE5EAF2u));
      face.add_stop(1.0, col(0xFFA8B1BEu));
      ctx.set_fill_style(face);
      ctx.fill_circle(cx, cy, innerR);
      ctx.set_stroke_style(col(0x38000000u));
      ctx.set_stroke_width(0.8);
      ctx.stroke_circle(cx, cy, innerR);

      ctx.set_stroke_style(col(active ? accent : 0xFF0E131Cu));
      ctx.set_stroke_width(2.2);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.stroke_line(cx + std::cos(valA) * (r * 0.28), cy + std::sin(valA) * (r * 0.28),
                      cx + std::cos(valA) * (r * 0.84), cy + std::sin(valA) * (r * 0.84));
    } else {
      // Default TonalMatte (Pro-VST 2.5D): beveled anodized skirt + conical brushed metallic crown
      BLGradient skirt(BLLinearGradientValues(cx, cy - r, cx, cy + r));
      skirt.add_stop(0.0, col(0xFF363C46u));
      skirt.add_stop(0.48, col(0xFF1B1E24u));
      skirt.add_stop(1.0, col(0xFF0C0E12u));
      ctx.set_fill_style(skirt);
      ctx.fill_circle(cx, cy, r);

      // Subtle outer rim specular & active highlight
      ctx.set_stroke_style(col(active ? accent : (s.mod.active ? 0xFF38BDF8u : 0x2EFFFFFFu)));
      ctx.set_stroke_width(active || s.mod.active ? 1.2 : 0.85);
      ctx.stroke_circle(cx, cy, r - 0.3);

      // Conical machined metallic crown (high-end studio hardware sheen)
      const double capR = r * 0.72;
      BLGradient crown(BLConicGradientValues(cx, cy, -0.6));
      crown.add_stop(0.0, col(0xFF22262Eu));
      crown.add_stop(0.22, col(0xFF3A404Bu));
      crown.add_stop(0.50, col(0xFF171A20u));
      crown.add_stop(0.75, col(0xFF343A44u));
      crown.add_stop(1.0, col(0xFF22262Eu));
      ctx.set_fill_style(crown);
      ctx.fill_circle(cx, cy, capR);

      // Crisp beveled inner ring
      ctx.set_stroke_style(col(0x28FFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_circle(cx, cy, capR);
      ctx.set_stroke_style(col(0x66000000u));
      ctx.set_stroke_width(0.8);
      ctx.stroke_circle(cx, cy, capR + 0.8);

      // Engraved pointer groove + bright indicator line
      ctx.set_stroke_style(col(0xAA000000u));
      ctx.set_stroke_width(3.0);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      ctx.stroke_line(cx + std::cos(valA) * (r * 0.24), cy + std::sin(valA) * (r * 0.24),
                      cx + std::cos(valA) * (r * 0.86), cy + std::sin(valA) * (r * 0.86));
      ctx.set_stroke_style(col(active ? accent : 0xFFF3F6FAu));
      ctx.set_stroke_width(1.9);
      ctx.stroke_line(cx + std::cos(valA) * (r * 0.24), cy + std::sin(valA) * (r * 0.24),
                      cx + std::cos(valA) * (r * 0.86), cy + std::sin(valA) * (r * 0.86));
    }
    }

    // Clean matte value readout strictly below knob (NO OLED glass box on parameter readouts!)
    const double pillY = cy + r + 2.5;
    const double pillW = std::min(s.rect.w - 3.0, std::max(42.0, s.valueText.size() * 6.5 + 10.0));
    const double pillX = cx - pillW * 0.5;
    if (!isTitanium) {
      ctx.set_fill_style(col(isPbr ? 0xD405070Bu : 0xCC06080Cu));
      ctx.fill_round_rect(pillX, pillY, pillW, pillH, 2.0);
      ctx.set_stroke_style(col(active ? accent : (s.mod.active ? 0x6638BDF8u : 0x16FFFFFFu)));
      ctx.set_stroke_width(active ? 0.95 : 0.7);
      ctx.stroke_round_rect(pillX + 0.5, pillY + 0.5, pillW - 1.0, pillH - 1.0, 2.0);
    }

    const BLFont vf = themes.makeMonoFont(9.4f, active);
    const uint32_t valCol = active ? 0xFFFFFFFFu : (isTitanium ? 0xFFD4DEEBu : 0xFFC5CFD9u);
    drawText(ctx, vf, s.valueText, cx, pillY + pillH * 0.5, pillW - 2.0, valCol, TextAlign::Center);

    if (!s.label.empty()) {
      const BLFont lf = themes.makeSansFont(9.5f, true);
      const double lblY = pillY + pillH + (s.mod.active ? 6.2 : 7.5);
      drawText(ctx, lf, s.label, cx, lblY, s.rect.w - 2.0,
               active ? accent : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
      if (s.mod.active) {
        drawModSourceDots(ctx, cx, std::min(s.rect.bottom() - 2.0, lblY + 6.8), s.mod);
      }
    } else if (s.mod.active) {
      drawModSourceDots(ctx, cx, s.rect.bottom() - 2.5, s.mod);
    }
  } else {
    // Motyw B: Pro Dual-Deck Recessed OLED Ring + Value Centered Inside
    const double ringR = std::min(availKnobW, availKnobH) * 0.44;
    const double dcy = s.rect.y + ringR + 4.0;

    // Recessed OLED well with top inner shadow
    BLGradient well(BLLinearGradientValues(cx, dcy - ringR, cx, dcy + ringR));
    well.add_stop(0.0, col(ThemeEngine::brighten(rt.colors.lcdBg, 0.72f)));
    well.add_stop(1.0, col(ThemeEngine::brighten(rt.colors.lcdBg, 1.18f)));
    ctx.set_fill_style(well);
    ctx.fill_circle(cx, dcy, ringR);
    ctx.set_stroke_style(col(0x18FFFFFFu));
    ctx.set_stroke_width(0.8);
    ctx.stroke_circle(cx, dcy, ringR);

    drawArcStroke(ctx, cx, dcy, ringR, startA, sweepA, 3.0, 0x24FFFFFFu);

    if (s.bipolar) {
      const double a0 = std::min(zeroA, valA);
      const double sw = std::abs(valA - zeroA);
      if (active) drawArcStroke(ctx, cx, dcy, ringR, a0, sw, 5.2, ThemeEngine::withAlpha(rt.colors.accent2, 55));
      drawArcStroke(ctx, cx, dcy, ringR, a0, sw, 3.0, active ? rt.colors.accent2 : accent);
    } else if (norm > 0.008) {
      if (active) drawArcStroke(ctx, cx, dcy, ringR, startA, valA - startA, 5.2, ThemeEngine::withAlpha(rt.colors.accent2, 55));
      drawArcStroke(ctx, cx, dcy, ringR, startA, valA - startA, 3.0, active ? rt.colors.accent2 : accent);
    }

    if (s.mod.active) {
      const auto segs = resolveModSegments(s.mod, themes, chooseModGlowColor(accent));
      const double a0 = startA + s.mod.minNorm * sweepA;
      const double a1 = startA + s.mod.maxNorm * sweepA;
      const double swMod = std::max(0.03, a1 - a0);
      const double modR = ringR + 3.8;
      const double segSw = swMod / static_cast<double>(segs.count);
      for (int k = 0; k < segs.count; ++k) {
        drawArcStrokeButt(ctx, cx, dcy, modR, a0 + segSw * static_cast<double>(k), segSw, 2.2,
                          ThemeEngine::withAlpha(segs.cols[static_cast<size_t>(k)], 225));
      }
      const double bAngs[2] = {a0, a1};
      const uint32_t bCols[2] = {
          ThemeEngine::blendColor(segs.cols[0], 0xFFFFFFFFu, 0.55f),
          ThemeEngine::blendColor(segs.cols[static_cast<size_t>(segs.count - 1)], 0xFFFFFFFFu, 0.55f)};
      for (int bi = 0; bi < 2; ++bi) {
        ctx.set_stroke_style(col(bCols[bi]));
        ctx.set_stroke_width(1.4);
        ctx.stroke_line(cx + std::cos(bAngs[bi]) * (modR - 2.0), dcy + std::sin(bAngs[bi]) * (modR - 2.0),
                        cx + std::cos(bAngs[bi]) * (modR + 2.2), dcy + std::sin(bAngs[bi]) * (modR + 2.2));
      }
      const double curA = startA + s.mod.currentNorm * sweepA;
      ctx.set_fill_style(col(0xFFFFFFFFu));
      ctx.fill_circle(cx + std::cos(curA) * modR, dcy + std::sin(curA) * modR, 1.8);
    }

    ctx.set_fill_style(col(0xFFFFFFFFu));
    ctx.fill_circle(cx + std::cos(valA) * ringR, dcy + std::sin(valA) * ringR, 2.2);

    const BLFont vf = themes.makeMonoFont(s.valueText.size() >= 6 ? 8.6f : 9.4f, true);
    drawText(ctx, vf, s.valueText, cx, dcy, ringR * 1.68, 0xFFF8FAFCu, TextAlign::Center);

    if (!s.label.empty()) {
      const BLFont lf = themes.makeSansFont(9.5f, true);
      drawText(ctx, lf, s.label, cx, dcy + ringR + 8.6, s.rect.w - 2.0,
               active ? accent : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
      if (s.mod.active) {
        drawModSourceDots(ctx, cx, std::min(s.rect.bottom() - 2.0, dcy + ringR + 15.2), s.mod);
      }
    }
  }
}

void drawFader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s) {
  const bool isMinimal = (rt.pbrFinish == PbrFinish::MonolithMinimal);
  const bool isTitanium = (rt.pbrFinish == PbrFinish::TitaniumOled);
  const bool isChroma = (rt.pbrFinish == PbrFinish::ChromaStudio);
  const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isBios = (rt.faderStyle == FaderStyle::PixelBios || rt.pbrFinish == PbrFinish::BiosPixelGrid);
  const bool isForgebit = (rt.faderStyle == FaderStyle::HardpixelIndustrial || rt.pbrFinish == PbrFinish::ForgebitHardpixel);
  const ModIndicatorStyle modStyle = resolveEffectiveModStyle(rt);
  const uint32_t accent = isMinimal ? rt.colors.accent : (s.accent ? s.accent : rt.colors.accent);
  const uint32_t modGlowCol = chooseModGlowColor(accent);
  const double norm = std::clamp(s.norm, 0.0, 1.0);
  const bool active = s.dragging || s.hovered;

  if (isForgebit) {
    // FORGEBIT HARDPIXEL INDUSTRIAL FADER: Milled recessed track, etched side scale ruler,
    // glowing enamel gauge bar, SEPARATE cast shadow layer & corrugated brushed-steel cap!
    const EnamelRamp enamel = makeIndustrialEnamelRamp(accent);
    if (s.multiSelected) {
      drawHardpixelRectBevel(ctx, s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0,
                             0x00000000u, 0xFF38BDF8u, 0xFF38BDF8u, 0xFF38BDF8u, false);
    }
    if (s.vertical) {
      const double valZoneH = s.showValueAbove ? 15.0 : 0.0;
      const double lblZoneH = (s.showLabelBelow && !s.label.empty()) ? 15.0 : 0.0;
      const double capW = std::min(s.rect.w - 3.0, 24.0);
      const double capH = 14.0;
      const double trackTop = snapPx(s.rect.y + valZoneH + 3.0 + capH * 0.5);
      const double trackBot = snapPx(s.rect.bottom() - lblZoneH - 3.0 - capH * 0.5);
      const double trackH = std::max(12.0, trackBot - trackTop);
      const double cx = snapPx(s.rect.cx());
      const double thumbY = snapPx(trackBot - norm * trackH);

      if (s.showValueAbove && !s.valueText.empty()) {
        drawHardpixelText(ctx, 8.0f, s.valueText, cx, snapPx(s.rect.y + 7.0), s.rect.w - 2.0,
                          active ? 0xFFFFFFFFu : rt.colors.lcdText, 1);
      }

      // Crisp etched side ruler ticks
      for (int t = 0; t <= 10; ++t) {
        const double ty = snapPx(trackTop + (trackH * static_cast<double>(t)) / 10.0);
        const bool maj = (t == 0 || t == 5 || t == 10);
        const double len = maj ? 5.0 : 3.0;
        ctx.set_fill_style(col(maj ? 0xFF8B95A3u : 0xFF47505Cu));
        ctx.fill_rect(cx - 7.0 - len, ty, len, 1.0);
        ctx.fill_rect(cx + 8.0, ty, len, 1.0);
      }

      // Recessed milled steel trough
      drawHardpixelRectBevel(ctx, cx - 4.0, trackTop - 3.0, 9.0, trackH + 6.0,
                             0xFF0A0C0Fu, 0xFF050608u, 0xFF3E4652u, 0xFF090B0Eu, false);

      // Stepped instrument-enamel active level bar inside trough
      const double fillH = std::max(0.0, trackBot - thumbY);
      if (fillH >= 2.0) {
        ctx.set_fill_style(col(enamel.mid));
        ctx.fill_rect(cx - 2.0, thumbY, 5.0, fillH);
        ctx.set_fill_style(col(enamel.led));
        ctx.fill_rect(cx - 1.0, thumbY, 3.0, fillH);
        // Subtle 3px horizontal segment notches
        ctx.set_fill_style(col(0x66080A0Du));
        for (double sy = trackBot - 3.0; sy > thumbY; sy -= 3.0) {
          ctx.fill_rect(cx - 2.0, sy, 5.0, 1.0);
        }
      }

      // Crisp pixel-grid [MIN, MAX] modulation rail
      if (s.mod.active) {
        const double yLo = snapPx(trackBot - std::clamp(s.mod.minNorm, 0.0, 1.0) * trackH);
        const double yHi = snapPx(trackBot - std::clamp(s.mod.maxNorm, 0.0, 1.0) * trackH);
        const double topY = std::min(yLo, yHi);
        const double rngH = std::max(2.0, std::abs(yHi - yLo));
        ctx.set_fill_style(col(rt.colors.accent2));
        ctx.fill_rect(cx + 6.0, topY, 2.0, rngH);
        const double liveY = snapPx(trackBot - std::clamp(s.mod.currentNorm, 0.0, 1.0) * trackH);
        ctx.set_fill_style(col(0xFFFFFFFFu));
        ctx.fill_rect(cx + 5.0, liveY - 1.0, 4.0, 2.0);
      }

      // SEPARATE cast shadow layer + corrugated steel vertical fader cap (nearest-neighbor crisp!)
      const double capX = snapPx(cx - capW * 0.5);
      const double capY = snapPx(thumbY - capH * 0.5);
      themes.hardpixelSprites().blitNearest(ctx, capX + 1.0, capY + 2.0, capW + 2.0, capH + 2.0,
                                            themes.hardpixelSprites().faderCapVertShadow(), 20u);
      themes.hardpixelSprites().blitNearest(ctx, capX, capY, capW, capH,
                                            themes.hardpixelSprites().faderCapVert(active), active ? 21u : 22u);
      // Glowing enamel center hairline inside corrugated cap slot
      ctx.set_fill_style(col(active ? 0xFFFFFFFFu : enamel.led));
      ctx.fill_rect(capX + 3.0, capY + std::floor(capH * 0.5) - 1.0, std::max(4.0, capW - 6.0), 2.0);

      if (s.showLabelBelow && !s.label.empty()) {
        drawHardpixelText(ctx, 8.0f, s.label, cx, snapPx(s.rect.bottom() - 8.5), s.rect.w - 2.0,
                          active ? enamel.led : rt.colors.text, 1);
      }
      if (s.mod.active) {
        drawModSourceDots(ctx, cx, snapPx(s.rect.bottom() - 1.5), s.mod);
      }
    } else {
      const double capW = 14.0;
      const double capH = std::min(s.rect.h - 2.0, 22.0);
      const double trackL = snapPx(s.rect.x + 2.0 + capW * 0.5);
      const double trackR = snapPx(s.rect.right() - 2.0 - capW * 0.5);
      const double trackW = std::max(12.0, trackR - trackL);
      const double cy = snapPx(s.rect.cy());
      const double thumbX = snapPx(trackL + norm * trackW);

      drawHardpixelRectBevel(ctx, trackL - 3.0, cy - 4.0, trackW + 6.0, 8.0,
                             0xFF0A0C0Fu, 0xFF050608u, 0xFF3E4652u, 0xFF090B0Eu, false);
      const double fillW = std::max(0.0, thumbX - trackL);
      if (fillW >= 2.0) {
        ctx.set_fill_style(col(enamel.mid));
        ctx.fill_rect(trackL, cy - 2.0, fillW, 4.0);
        ctx.set_fill_style(col(enamel.led));
        ctx.fill_rect(trackL, cy - 1.0, fillW, 2.0);
      }
      if (s.mod.active) {
        const double xLo = snapPx(trackL + std::clamp(s.mod.minNorm, 0.0, 1.0) * trackW);
        const double xHi = snapPx(trackL + std::clamp(s.mod.maxNorm, 0.0, 1.0) * trackW);
        ctx.set_fill_style(col(rt.colors.accent2));
        ctx.fill_rect(std::min(xLo, xHi), cy - 7.0, std::max(2.0, std::abs(xHi - xLo)), 2.0);
      }

      const double capX = snapPx(thumbX - capW * 0.5);
      const double capY = snapPx(cy - capH * 0.5);
      themes.hardpixelSprites().blitNearest(ctx, capX + 2.0, capY + 1.0, capW + 2.0, capH + 2.0,
                                            themes.hardpixelSprites().faderCapHorizShadow(), 23u);
      themes.hardpixelSprites().blitNearest(ctx, capX, capY, capW, capH,
                                            themes.hardpixelSprites().faderCapHoriz(active), active ? 24u : 25u);
      ctx.set_fill_style(col(active ? 0xFFFFFFFFu : enamel.led));
      ctx.fill_rect(capX + std::floor(capW * 0.5) - 1.0, capY + 3.0, 2.0, std::max(4.0, capH - 6.0));
    }
    return;
  }

  if (isBios) {
    // BIOS / PIXEL-GRID FADER: Strict 2x2 pixel grid, quantized block slider, ZERO glow/gradient!
    if (s.vertical) {
      const double valZoneH = s.showValueAbove ? 14.0 : 0.0;
      const double lblZoneH = (s.showLabelBelow && !s.label.empty()) ? 14.0 : 0.0;
      const double capW = snapBios(std::min(s.rect.w - 4.0, 20.0));
      const double capH = 10.0;
      const double trackTop = snapBios(s.rect.y + valZoneH + 4.0 + capH * 0.5);
      const double trackBot = snapBios(s.rect.bottom() - lblZoneH - 4.0 - capH * 0.5);
      const double trackH = std::max(12.0, trackBot - trackTop);
      const double scx = snapBios(s.rect.cx());
      const double thumbY = snapBios(trackBot - norm * trackH);

      if (s.showValueAbove && !s.valueText.empty()) {
        drawText(ctx, themes.makeMonoFont(8.4f, true), s.valueText, s.rect.cx(), s.rect.y + 6.5, s.rect.w - 2.0,
                 active ? rt.colors.accent : rt.colors.lcdText, TextAlign::Center);
      }
      // Track slot (black recessed bar + active cyan fill)
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(scx - 2.0, trackTop, 6.0, trackH);
      drawBiosRectOutline(ctx, scx - 2.0, trackTop, 6.0, trackH, 0xFF555555u);
      const double fillH = std::max(0.0, trackBot - thumbY);
      if (fillH >= kBiosPx) {
        ctx.set_fill_style(col(rt.colors.accent2));
        ctx.fill_rect(scx, thumbY, 2.0, fillH);
      }
      // Pixel-grid [MIN, MAX] modulation range indicator + live cursor
      if (s.mod.active) {
        const double mMinY = snapBios(trackBot - std::clamp(s.mod.minNorm, 0.0, 1.0) * trackH);
        const double mMaxY = snapBios(trackBot - std::clamp(s.mod.maxNorm, 0.0, 1.0) * trackH);
        const double topY = std::min(mMinY, mMaxY);
        const double rngH = std::max(kBiosPx, std::abs(mMaxY - mMinY));
        ctx.set_fill_style(col(rt.colors.accent));
        ctx.fill_rect(scx + 6.0, topY, 2.0, rngH);
        const double liveY = snapBios(trackBot - std::clamp(s.mod.currentNorm, 0.0, 1.0) * trackH);
        ctx.set_fill_style(col(0xFFFFFFFFu));
        ctx.fill_rect(scx + 5.0, liveY - 1.0, 4.0, 2.0);
      }
      // Hard black drop shadow + BIOS block cap
      const double capX = snapBios(scx - capW * 0.5 + 1.0);
      const double capY = snapBios(thumbY - capH * 0.5);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(capX + kBiosPx, capY + kBiosPx, capW, capH);
      ctx.set_fill_style(col(active ? rt.colors.accent : 0xFFAAAAAAu));
      ctx.fill_rect(capX, capY, capW, capH);
      drawBiosRectOutline(ctx, capX, capY, capW, capH, active ? 0xFFFFFFFFu : 0xFF555555u);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(capX + 2.0, capY + 4.0, capW - 4.0, 2.0);
      if (s.showLabelBelow && !s.label.empty()) {
        drawText(ctx, themes.makeMonoFont(8.2f, true), s.label, s.rect.cx(), s.rect.bottom() - 6.5, s.rect.w - 2.0,
                 active ? rt.colors.accent : rt.colors.text, TextAlign::Center);
      }
    } else {
      const double capW = 10.0;
      const double capH = snapBios(std::min(s.rect.h - 2.0, 14.0));
      const double trackL = snapBios(s.rect.x + 2.0 + capW * 0.5);
      const double trackR = snapBios(s.rect.right() - 2.0 - capW * 0.5);
      const double trackW = std::max(12.0, trackR - trackL);
      const double scy = snapBios(s.rect.cy());
      const double thumbX = snapBios(trackL + norm * trackW);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(trackL, scy - 2.0, trackW, 6.0);
      const double fillW = std::max(0.0, thumbX - trackL);
      if (fillW >= kBiosPx) {
        ctx.set_fill_style(col(rt.colors.accent2));
        ctx.fill_rect(trackL, scy, fillW, 2.0);
      }
      const double capX = snapBios(thumbX - capW * 0.5);
      const double capY = snapBios(scy - capH * 0.5 + 1.0);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(capX + kBiosPx, capY + kBiosPx, capW, capH);
      ctx.set_fill_style(col(active ? rt.colors.accent : 0xFFAAAAAAu));
      ctx.fill_rect(capX, capY, capW, capH);
      drawBiosRectOutline(ctx, capX, capY, capW, capH, active ? 0xFFFFFFFFu : 0xFF555555u);
    }
    return;
  }

  if (s.multiSelected) {
    ctx.set_stroke_style(col(0xCC38BDF8u));
    ctx.set_stroke_width(1.4);
    ctx.stroke_round_rect(s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0, 4.0);
  }

  if (s.vertical) {
    const double valZoneH = s.showValueAbove ? 15.0 : 0.0;
    const double lblZoneH = (s.showLabelBelow && !s.label.empty()) ? 15.0 : 0.0;
    const bool isConsole = (rt.faderStyle == FaderStyle::VintageConsole);
    const bool isSegVu = (rt.faderStyle == FaderStyle::SegmentedVu);
    const bool isPbr = (rt.faderStyle == FaderStyle::RecessedPbr3D);
    const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
    const double capW = std::min(s.rect.w - 3.0, isPbr ? (isChroma ? 22.0 : 24.0) : (isConsole ? 23.0 : (isSegVu ? 16.0 : (rt.faderStyle == FaderStyle::MatteBlock ? 22.0 : 18.0))));
    const double capH = isPbr ? (isChroma ? 14.5 : 16.0) : (isConsole ? 13.0 : (isSegVu ? 5.0 : (rt.faderStyle == FaderStyle::MatteBlock ? 11.0 : 9.0)));

    const double trackTop = s.rect.y + valZoneH + 3.0 + capH * 0.5;
    const double trackBot = s.rect.bottom() - lblZoneH - 3.0 - capH * 0.5;
    const double trackH = std::max(12.0, trackBot - trackTop);
    const double cx = s.rect.cx();
    const double thumbY = trackBot - norm * trackH;

    // 1. Clean matte value readout strictly above track (NO OLED glass box on parameter labels!)
    if (s.showValueAbove && !s.valueText.empty()) {
      const BLFont vf = themes.makeMonoFont(9.2f, active);
      const uint32_t vCol = active ? 0xFFFFFFFFu : ((isTitanium || isChroma) ? 0xFFD8E4F2u : 0xFFC5CFD9u);
      drawText(ctx, vf, s.valueText, cx, s.rect.y + 7.2, s.rect.w - 3.0, vCol, TextAlign::Center);
    }

    // 2. Symmetrical studio scale ruler ticks along BOTH sides of fader well
    const bool hideRightTicksForMod = (rt.faderLedStrip != false);
    if (isPbr) {
      const int nTicks = 16;
      const double innerOff = isChroma ? 8.0 : 9.0;
      for (int t = 0; t <= nTicks; ++t) {
        const bool major = (t == 0 || t == nTicks / 2 || t == nTicks);
        const bool mid = (!major && (t % 4 == 0));
        ctx.set_stroke_style(col(major ? (isChroma ? ThemeEngine::withAlpha(accent, 145)
                                                   : (isMinimal ? 0x58FFFFFFu : (isTitanium ? 0x62FFFFFFu : 0x78FFFFFFu)))
                                       : (mid ? 0x38FFFFFFu : 0x1AFFFFFFu)));
        ctx.set_stroke_width(major ? 1.0 : 0.72);
        const double ty = trackTop + (trackH * t) / static_cast<double>(nTicks);
        const double tickLen = major ? 5.2 : (mid ? 3.5 : 2.0);
        ctx.stroke_line(cx - innerOff - tickLen, ty, cx - innerOff, ty);
        if (!hideRightTicksForMod) {
          ctx.stroke_line(cx + innerOff, ty, cx + innerOff + tickLen, ty);
        }
      }
    } else {
      const int nTicks = 8;
      for (int t = 0; t <= nTicks; ++t) {
        const bool major = (t == 0 || t == nTicks / 2 || t == nTicks);
        ctx.set_stroke_style(col(major ? 0x42FFFFFFu : 0x20FFFFFFu));
        ctx.set_stroke_width(major ? 1.0 : 0.75);
        const double ty = trackTop + (trackH * t) / static_cast<double>(nTicks);
        const double tickLen = major ? 5.2 : 2.8;
        const double innerOff = 5.2;
        ctx.stroke_line(cx - innerOff - tickLen, ty, cx - innerOff, ty);
        if (!hideRightTicksForMod) {
          ctx.stroke_line(cx + innerOff, ty, cx + innerOff + tickLen, ty);
        }
      }
    }

    // 3. Fader track well (custom theme track sprite or built-in 3D milled trough)
    if (rt.faderTrackImage != nullptr) {
      const double tw = isPbr ? 16.0 : 12.0;
      ctx.blit_image(BLRect(cx - tw * 0.5, trackTop - 5.0, tw, trackH + 10.0), *rt.faderTrackImage);
    } else if (isSegVu) {
      // Cyber Matrix LED: subtle recessed track + smooth LED bar reaching right up to fader cap
      ctx.set_fill_style(col(0x1CFFFFFFu));
      ctx.fill_round_rect(cx - 4.0, trackTop, 8.0, trackH, 1.5);
      const double litTop = std::clamp(thumbY, trackTop, trackBot);
      const double litH = std::max(0.0, trackBot - litTop);
      if (litH > 0.5) {
        BLGradient ledGrad(BLLinearGradientValues(cx, trackBot, cx, trackTop));
        ledGrad.add_stop(0.0, col(ThemeEngine::withAlpha(accent, 225)));
        ledGrad.add_stop(0.80, col(ThemeEngine::withAlpha(accent, 245)));
        ledGrad.add_stop(1.0, col(ThemeEngine::withAlpha(rt.colors.accent2, 245)));
        ctx.set_fill_style(ledGrad);
        ctx.fill_round_rect(cx - 4.0, litTop, 8.0, litH, 1.5);
      }
      // Subtle horizontal scanlines for LED matrix texture
      ctx.set_fill_style(col(0x5504060Cu));
      for (double sy = trackTop + 3.0; sy < trackBot; sy += 4.5) {
        ctx.fill_rect(cx - 4.0, sy, 8.0, 1.0);
      }
    } else if (isPbr) {
      const double wellW = isChroma ? 11.6 : 13.6;
      const double wellX = cx - wellW * 0.5;
      const double wellY = trackTop - 5.0;
      const double wellH = trackH + 10.0;
      const double wellR = isChroma ? 4.4 : 5.2;

      ctx.set_stroke_style(col(isChroma ? 0x26A8D8FFu : (isGunmetal ? 0x4EFFFFFFu : (isTitanium ? 0x3AFFFFFFu : (isMinimal ? 0x20FFFFFFu : 0x2AFFFFFFu)))));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(wellX + 0.5, wellY + 1.0, wellW - 0.5, wellH - 0.5, wellR);

      BLGradient troughBg(BLLinearGradientValues(wellX, wellY, wellX + wellW, wellY));
      if (isChroma) {
        troughBg.add_stop(0.00, col(0xFF060911u));
        troughBg.add_stop(0.32, col(0xFF0C1220u));
        troughBg.add_stop(0.50, col(0xFF101829u));
        troughBg.add_stop(0.68, col(0xFF0C1220u));
        troughBg.add_stop(1.00, col(0xFF060911u));
      } else if (isTitanium) {
        troughBg.add_stop(0.00, col(0xFF040609u));
        troughBg.add_stop(0.28, col(0xFF0B0F16u));
        troughBg.add_stop(0.50, col(0xFF10151Eu));
        troughBg.add_stop(0.76, col(0xFF090D13u));
        troughBg.add_stop(1.00, col(0xFF040609u));
      } else if (!isGunmetal && !isMinimal) {
        const uint32_t tintDark = ThemeEngine::blendColor(0xFF04060Au, accent, 0.24f);
        const uint32_t tintMid = ThemeEngine::blendColor(0xFF0A0E16u, accent, 0.30f);
        troughBg.add_stop(0.00, col(0xFF030407u));
        troughBg.add_stop(0.24, col(tintDark));
        troughBg.add_stop(0.50, col(tintMid));
        troughBg.add_stop(0.80, col(tintDark));
        troughBg.add_stop(1.00, col(0xFF06080Du));
      } else {
        troughBg.add_stop(0.00, col(0xFF05070Au));
        troughBg.add_stop(0.30, col(0xFF0D1016u));
        troughBg.add_stop(0.65, col(0xFF12161Eu));
        troughBg.add_stop(1.00, col(0xFF090C11u));
      }
      ctx.set_fill_style(troughBg);
      ctx.fill_round_rect(wellX, wellY, wellW, wellH, wellR);

      ctx.save();
      ctx.clip_to_rect(BLRect(wellX, wellY, wellW, wellH));
      BLGradient tSh(BLLinearGradientValues(wellX, wellY, wellX, wellY + 9.0));
      tSh.add_stop(0.0, col(0xDD000000u));
      tSh.add_stop(1.0, col(0x00000000u));
      ctx.set_fill_style(tSh);
      ctx.fill_rect(wellX, wellY, wellW, 9.0);
      ctx.restore();

      ctx.set_stroke_style(col(0xE0020306u));
      ctx.set_stroke_width(1.2);
      ctx.stroke_round_rect(wellX + 0.5, wellY + 0.5, wellW - 1.0, wellH - 1.0, wellR);

      ctx.set_fill_style(col(0xFF010204u));
      ctx.fill_round_rect(cx - 1.9, trackTop - 2.0, 3.8, trackH + 4.0, 1.8);
    } else {
      ctx.set_fill_style(col(0xFF040508u));
      ctx.fill_round_rect(cx - 2.8, trackTop - 2.5, 5.6, trackH + 5.0, 2.2);
      ctx.set_stroke_style(col(0xAA000000u));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(cx - 2.3, trackTop - 2.0, 4.6, trackH + 4.0, 1.8);
      ctx.set_stroke_style(col(0x18FFFFFFu));
      ctx.set_stroke_width(0.75);
      ctx.stroke_round_rect(cx - 3.0, trackTop - 2.5, 6.0, trackH + 5.0, 2.4);
    }

    // Optional natural-glow LED meter strip right beside vertical faders (custom theme feature!)
    if (rt.faderLedStrip && !isSegVu) {
      const int nLeds = 10;
      const double ledGap = 2.0;
      const double ledH = std::max(2.0, (trackH - ledGap * (nLeds - 1)) / nLeds);
      const double stripX = cx + (isPbr ? 11.5 : 8.5);
      for (int k = 0; k < nLeds; ++k) {
        const double frac = static_cast<double>(k + 1) / static_cast<double>(nLeds);
        const double ly = trackBot - (k + 1) * ledH - k * ledGap;
        const bool lit = (norm >= frac - 0.05);
        const uint32_t lc = (k >= 8) ? rt.colors.accent2 : accent;
        if (lit) {
          ctx.save();
          ctx.set_comp_op(BL_COMP_OP_PLUS);
          ctx.set_fill_style(col(ThemeEngine::withAlpha(lc, 56)));
          ctx.fill_round_rect(stripX - 2.0, ly - 1.5, 7.5, ledH + 3.0, 2.5);
          ctx.restore();
          ctx.set_fill_style(col(ThemeEngine::withAlpha(lc, 240)));
        } else {
          ctx.set_fill_style(col(0x22FFFFFFu));
        }
        ctx.fill_round_rect(stripX, ly, 3.5, ledH, 1.0);
      }
    }

    // Main active LED value fill inside the fader slot:
    if (!isSegVu && !isTitanium && norm > 0.005) {
      if (isChroma) {
        BLGradient vg(BLLinearGradientValues(cx, thumbY, cx, trackBot));
        vg.add_stop(0.0, col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.25f)));
        vg.add_stop(1.0, col(ThemeEngine::withAlpha(accent, 115)));
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 52)));
        ctx.fill_round_rect(cx - 2.6, thumbY, 5.2, trackBot - thumbY + 1.0, 1.6);
        ctx.restore();
        ctx.set_fill_style(vg);
        ctx.fill_round_rect(cx - 1.4, thumbY, 2.8, trackBot - thumbY + 1.0, 1.2);
      } else if (isPbr) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 64)));
        ctx.fill_round_rect(cx - 2.6, thumbY, 5.2, trackBot - thumbY + 1.2, 1.8);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.22f)));
        ctx.fill_round_rect(cx - 1.2, thumbY, 2.4, trackBot - thumbY + 1.0, 1.0);
      } else {
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, rt.faderStyle == FaderStyle::LedBar ? 235 : 175)));
        ctx.fill_round_rect(cx - 1.4, thumbY, 2.8, trackBot - thumbY + 1.0, 1.2);
      }
    }

    // 3. SELECTABLE SYMMETRICAL FADER MODULATION INDICATOR (Option A: Optical Slot | Option B: Backlit Ticks | Option C: Dual-Edge Glow)
    const auto faderModSegs = s.mod.active ? resolveModSegments(s.mod, themes, rt.macroRangeColor ? rt.macroRangeColor : modGlowCol) : ModSegmentColors{};
    if (s.mod.active) {
      const double yHi = trackBot - s.mod.maxNorm * trackH;
      const double yLo = trackBot - s.mod.minNorm * trackH;
      const double rangeH = std::max(3.0, yLo - yHi);
      const double curClamped = std::clamp(s.mod.currentNorm, s.mod.minNorm, s.mod.maxNorm);
      const double curY = trackBot - curClamped * trackH;
      const double segH = rangeH / static_cast<double>(faderModSegs.count);

      if (rt.macroRangeImage) {
        ctx.blit_image(BLRect(cx - 3.0, yHi, 6.0, rangeH), *rt.macroRangeImage);
      } else if (modStyle == ModIndicatorStyle::MicroTicks) {
        // OPTION B — BACKLIT SCALE TICKS: Precision symmetric dual calibration ticks flanking BOTH sides of fader slot
        const int nTicks = std::clamp(static_cast<int>(std::lround(rangeH / 4.2)), 3, 28);
        const double tickIn = isPbr ? 4.2 : 3.2;
        const double tickOut = isPbr ? 8.2 : 6.6;
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int ti = 0; ti <= nTicks; ++ti) {
          const double frac = static_cast<double>(ti) / static_cast<double>(nTicks);
          const double ty = yLo - frac * rangeH;
          const int segIdx = std::min(faderModSegs.count - 1, static_cast<int>(frac * faderModSegs.count));
          const uint32_t sc = faderModSegs.cols[static_cast<size_t>(segIdx)];
          ctx.set_stroke_style(col(ThemeEngine::withAlpha(sc, 65)));
          ctx.set_stroke_width(2.2);
          ctx.stroke_line(cx - tickOut, ty, cx - tickIn, ty);
          ctx.stroke_line(cx + tickIn, ty, cx + tickOut, ty);
        }
        ctx.restore();
        for (int ti = 0; ti <= nTicks; ++ti) {
          const double frac = static_cast<double>(ti) / static_cast<double>(nTicks);
          const double ty = yLo - frac * rangeH;
          const int segIdx = std::min(faderModSegs.count - 1, static_cast<int>(frac * faderModSegs.count));
          const uint32_t sc = faderModSegs.cols[static_cast<size_t>(segIdx)];
          const bool endCap = (ti == 0 || ti == nTicks);
          ctx.set_stroke_style(col(endCap ? ThemeEngine::blendColor(sc, 0xFFFFFFFFu, 0.45f)
                                          : ThemeEngine::withAlpha(sc, 235)));
          ctx.set_stroke_width(endCap ? 1.35 : 1.0);
          const double outE = endCap ? (tickOut + 1.0) : tickOut;
          ctx.stroke_line(cx - outE, ty, cx - tickIn, ty);
          ctx.stroke_line(cx + tickIn, ty, cx + outE, ty);
        }
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_rect(cx - 3.6, curY - 0.9, 7.2, 1.8);
      } else if (modStyle == ModIndicatorStyle::DualEdgeGlow) {
        // OPTION C — DUAL-EDGE CNC SLOT GLOW: Twin glowing optical rails lining BOTH inner walls of fader slot
        const double railOff = isPbr ? 3.5 : 2.6;
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < faderModSegs.count; ++k) {
          const double syBot = yLo - segH * static_cast<double>(k);
          const double syTop = syBot - segH;
          const uint32_t sc = faderModSegs.cols[static_cast<size_t>(k)];
          ctx.set_fill_style(col(ThemeEngine::withAlpha(sc, 30)));
          ctx.fill_round_rect(cx - railOff - 1.2, syTop, (railOff + 1.2) * 2.0, segH + 0.4, 1.6);
        }
        ctx.restore();
        for (int k = 0; k < faderModSegs.count; ++k) {
          const double syBot = yLo - segH * static_cast<double>(k);
          const double syTop = syBot - segH;
          const uint32_t sc = faderModSegs.cols[static_cast<size_t>(k)];
          ctx.set_fill_style(col(ThemeEngine::withAlpha(sc, 230)));
          ctx.fill_round_rect(cx - railOff - 0.65, syTop, 1.3, segH + 0.3, 0.6);
          ctx.fill_round_rect(cx + railOff - 0.65, syTop, 1.3, segH + 0.3, 0.6);
        }
        const double bYs[2] = {yLo, yHi};
        const uint32_t bCols[2] = {
            ThemeEngine::blendColor(faderModSegs.cols[0], 0xFFFFFFFFu, 0.45f),
            ThemeEngine::blendColor(faderModSegs.cols[static_cast<size_t>(faderModSegs.count - 1)], 0xFFFFFFFFu, 0.45f)};
        for (int bi = 0; bi < 2; ++bi) {
          ctx.set_fill_style(col(ThemeEngine::withAlpha(bCols[bi], 240)));
          ctx.fill_rect(cx - railOff - 0.5, bYs[bi] - 0.55, (railOff + 0.5) * 2.0, 1.1);
        }
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_rect(cx - railOff, curY - 0.9, railOff * 2.0, 1.8);
      } else {
        // OPTION A — CENTERED OPTICAL SLOT: Subtle inner-wall glow + crisp 2.2px centered optical filament
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < faderModSegs.count; ++k) {
          const double syBot = yLo - segH * static_cast<double>(k);
          const double syTop = syBot - segH;
          const uint32_t sc = faderModSegs.cols[static_cast<size_t>(k)];
          const uint32_t useCol = (modStyle == ModIndicatorStyle::VintageFilament)
                                      ? ThemeEngine::blendColor(sc, 0xFFFFB454u, 0.35f)
                                      : sc;
          ctx.set_fill_style(col(ThemeEngine::withAlpha(useCol, 34)));
          ctx.fill_round_rect(cx - 3.2, syTop, 6.4, segH + 0.4, 1.6);
        }
        ctx.restore();

        for (int k = 0; k < faderModSegs.count; ++k) {
          const double syBot = yLo - segH * static_cast<double>(k);
          const double syTop = syBot - segH;
          const uint32_t sc = faderModSegs.cols[static_cast<size_t>(k)];
          const uint32_t useCol = (modStyle == ModIndicatorStyle::VintageFilament)
                                      ? ThemeEngine::blendColor(sc, 0xFFFFB454u, 0.35f)
                                      : sc;
          ctx.set_fill_style(col(ThemeEngine::withAlpha(useCol, 195)));
          ctx.fill_round_rect(cx - 1.1, syTop, 2.2, segH + 0.3, 0.9);
        }

        const double bYs[2] = {yLo, yHi};
        const uint32_t bCols[2] = {
            ThemeEngine::blendColor(faderModSegs.cols[0], 0xFFFFFFFFu, 0.45f),
            ThemeEngine::blendColor(faderModSegs.cols[static_cast<size_t>(faderModSegs.count - 1)], 0xFFFFFFFFu, 0.45f)};
        for (int bi = 0; bi < 2; ++bi) {
          ctx.set_fill_style(col(ThemeEngine::withAlpha(bCols[bi], 235)));
          ctx.fill_rect(cx - 3.0, bYs[bi] - 0.55, 6.0, 1.1);
        }

        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_rect(cx - 2.6, curY - 0.9, 5.2, 1.8);
      }
    }

    // 4. Sculpted 2.5D / Baked-In PBR Fader Cap (drawn strictly ON TOP, never obscured!)
    const double capX = cx - capW * 0.5;
    const double capY = thumbY - capH * 0.5;

    if (rt.faderCapImage != nullptr) {
      ctx.blit_image(BLRect(capX - 1.5, capY - 1.5, capW + 3.0, capH + 3.0), *rt.faderCapImage);
    } else if (isPbr) {
      const BLImage& capImg = isCryo ? themes.pbrSprites().faderCapCryoVert()
                                     : (isChroma ? themes.pbrSprites().faderCapChromaVert()
                                                 : (isTitanium ? themes.pbrSprites().faderCapTitaniumVert()
                                                               : themes.pbrSprites().faderCapVert(isGunmetal)));
      const double sx = capW / ((isChroma || isCryo) ? 72.0 : (isTitanium ? 74.0 : 70.0));
      const double sy = capH / ((isChroma || isCryo) ? 41.0 : (isTitanium ? 44.0 : 42.0));
      ctx.blit_image(BLRect(cx - 48.0 * sx, thumbY - 30.0 * sy, 96.0 * sx, 72.0 * sy), capImg);

      if (isCryo) {
        // Cryo Glass Lab: tint the frosted crystal cap to match the fader's own light color
        const double cw = 60.0 * sx;
        const double ch = 38.0 * sy;
        const double gx = cx - cw * 0.5;
        const double gy = thumbY - ch * 0.5;
        const double gr = 5.0 * std::min(sx, sy);
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_SRC_OVER);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, active ? 76 : 54)));
        ctx.fill_round_rect(gx, gy, cw, ch, gr);
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_stroke_style(col(ThemeEngine::withAlpha(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f), active ? 165 : 115)));
        ctx.set_stroke_width(1.0);
        ctx.stroke_round_rect(gx + 0.5, gy + 0.5, cw - 1.0, ch - 1.0, gr);
        ctx.restore();
      }

      if (active && !isTitanium && !isChroma && !isCryo) {
        ctx.set_stroke_style(col(ThemeEngine::brighten(accent, 1.25f)));
        ctx.set_stroke_width(1.1);
        ctx.stroke_round_rect(capX + 0.4, capY + 0.4, capW - 0.8, capH - 0.8, 2.0);
      }

      // Crisp laser LED indicator light-pipe nestled along the prism crest / concave saddle
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, active ? 140 : (isChroma ? 108 : (isCryo ? 115 : (isTitanium ? 72 : 60))))));
      ctx.fill_round_rect(capX + (isChroma ? 2.5 : (isCryo ? 3.0 : 3.5)), thumbY - 2.3, capW - (isChroma ? 5.0 : (isCryo ? 6.0 : 7.0)), 4.6, 1.6);
      ctx.restore();
      ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, active ? 0.68f : (isChroma ? 0.50f : 0.48f))));
      ctx.fill_round_rect(capX + (isChroma ? 3.5 : (isCryo ? 3.5 : 4.5)), thumbY - 0.85, capW - (isChroma ? 7.0 : (isCryo ? 7.0 : 9.0)), 1.7, 0.75);
    } else if (isConsole) {
      ctx.set_fill_style(col(0xAA000000u));
      ctx.fill_round_rect(capX, capY + 2.4, capW, capH, 2.2);
      BLGradient cGrad(BLLinearGradientValues(capX, capY, capX, capY + capH));
      cGrad.add_stop(0.0, col(active ? 0xFF4B5361u : 0xFF3A414Du));
      cGrad.add_stop(0.28, col(0xFF14171Eu));
      cGrad.add_stop(0.72, col(0xFF12151Bu));
      cGrad.add_stop(1.0, col(active ? 0xFF454D5Au : 0xFF2D333Eu));
      ctx.set_fill_style(cGrad);
      ctx.fill_round_rect(capX, capY, capW, capH, 2.0);
      ctx.set_stroke_style(col(0x36FFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_line(capX + 2.0, capY + 0.8, capX + capW - 2.0, capY + 0.8);
      ctx.set_stroke_style(col(active ? accent : 0x44FFFFFFu));
      ctx.set_stroke_width(active ? 1.2 : 0.85);
      ctx.stroke_round_rect(capX + 0.5, capY + 0.5, capW - 1.0, capH - 1.0, 2.0);
      ctx.set_fill_style(col(active ? accent : 0xFFF8FAFCu));
      ctx.fill_rect(capX + 2.0, thumbY - 0.9, capW - 4.0, 1.8);
    } else if (isSegVu) {
      ctx.set_fill_style(col(0x88000000u));
      ctx.fill_round_rect(capX, capY + 1.4, capW, capH, 2.0);
      ctx.set_fill_style(col(active ? 0xFFFFFFFFu : accent));
      ctx.fill_round_rect(capX, capY, capW, capH, 2.0);
      ctx.set_fill_style(col(0xFF090C11u));
      ctx.fill_rect(capX + 2.5, thumbY - 0.6, capW - 5.0, 1.2);
    } else {
      ctx.set_fill_style(col(0x55000000u));
      ctx.fill_round_rect(capX, capY + 3.0, capW, capH, 2.2);
      ctx.set_fill_style(col(0x99000000u));
      ctx.fill_round_rect(capX, capY + 1.6, capW, capH, 2.2);

      BLGradient capGrad(BLLinearGradientValues(capX, capY, capX, capY + capH));
      capGrad.add_stop(0.0, col(active ? 0xFF424A57u : 0xFF353B45u));
      capGrad.add_stop(0.35, col(0xFF1D2129u));
      capGrad.add_stop(0.65, col(0xFF171A21u));
      capGrad.add_stop(1.0, col(0xFF282D36u));
      ctx.set_fill_style(capGrad);
      ctx.fill_round_rect(capX, capY, capW, capH, 2.0);

      ctx.set_stroke_style(col(0x32FFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_line(capX + 2.0, capY + 1.0, capX + capW - 2.0, capY + 1.0);

      const uint32_t rimCol = active ? ThemeEngine::brighten(accent, 1.22f)
                                     : ThemeEngine::withAlpha(accent, 195);
      ctx.set_stroke_style(col(rimCol));
      ctx.set_stroke_width(active ? rt.faderRimWidth + 0.25 : std::max(1.0f, rt.faderRimWidth - 0.2f));
      ctx.stroke_round_rect(capX + 0.5, capY + 0.5, capW - 1.0, capH - 1.0, 2.0);

      ctx.set_fill_style(col(active ? 0xFFFFFFFFu : 0xFFE6ECF4u));
      ctx.fill_round_rect(capX + 3.0, thumbY - 0.8, capW - 6.0, 1.6, 0.75);
    }

    // 5. Label strictly below track + always-visible colored source dots when modulated
    if (s.showLabelBelow && !s.label.empty()) {
      const BLFont lf = themes.makeSansFont(9.4f, true);
      const double lblY = s.rect.bottom() - (s.mod.active ? 8.8 : 7.2);
      drawText(ctx, lf, s.label, cx, lblY, s.rect.w - 1.0,
               active ? accent : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
      if (s.mod.active) {
        drawModSourceDots(ctx, cx, s.rect.bottom() - 2.2, s.mod);
      }
    } else if (s.mod.active) {
      drawModSourceDots(ctx, cx, s.rect.bottom() - 2.4, s.mod);
    }
  } else {
    // Horizontal 2.5D / Baked-In PBR Milled Fader
    const bool isPbr = (rt.faderStyle == FaderStyle::RecessedPbr3D);
    const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
    const double capW = isPbr ? (isChroma ? 13.5 : 14.0) : 12.0;
    const double capH = std::min(s.rect.h - 2.0, isPbr ? (isChroma ? 15.0 : 16.0) : 13.0);
    const double cy = s.rect.cy();
    const double x0 = s.rect.x + capW * 0.5 + 1.0;
    const double x1 = s.rect.right() - capW * 0.5 - 1.0;
    const double span = std::max(8.0, x1 - x0);
    const double thumbX = x0 + norm * span;

    // Wide recessed trough
    if (rt.faderTrackImage != nullptr) {
      ctx.blit_image(BLRect(x0 - 3.5, cy - 4.5, span + 7.0, 9.0), *rt.faderTrackImage);
    } else if (isPbr) {
      ctx.set_stroke_style(col(isChroma ? 0x26A8D8FFu : (isGunmetal ? 0x46FFFFFFu : (isTitanium ? 0x38FFFFFFu : (isMinimal ? 0x20FFFFFFu : 0x28FFFFFFu)))));
      ctx.set_stroke_width(0.9);
      ctx.stroke_round_rect(x0 - 3.5, cy - 3.5, span + 7.0, 8.0, 3.6);
      ctx.set_fill_style(col(isChroma ? 0xFF070B14u : 0xFF04060Au));
      ctx.fill_round_rect(x0 - 3.5, cy - 4.0, span + 7.0, 8.0, 3.6);
      ctx.set_stroke_style(col(0xCC000000u));
      ctx.set_stroke_width(1.1);
      ctx.stroke_round_rect(x0 - 3.0, cy - 3.5, span + 6.0, 7.0, 3.2);
    } else {
      ctx.set_fill_style(col(0xFF05070Au));
      ctx.fill_round_rect(x0 - 2.5, cy - 2.6, span + 5.0, 5.2, 2.6);
      ctx.set_stroke_style(col(0x20FFFFFFu));
      ctx.set_stroke_width(0.75);
      ctx.stroke_round_rect(x0 - 2.5, cy - 2.6, span + 5.0, 5.2, 2.6);
    }

    // Active fill (skipped on TitaniumOled when modulated so centered optical range stays crystal clear)
    if (norm > 0.005 && !(isTitanium && s.mod.active)) {
      if (isPbr) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, isTitanium ? 52 : (isChroma ? 68 : 85))));
        ctx.fill_round_rect(x0 - 1.5, cy - 2.2, (thumbX - x0) + 1.5, 4.4, 1.8);
        ctx.restore();
      }
      ctx.set_fill_style(col(isTitanium ? ThemeEngine::withAlpha(accent, 190) : accent));
      ctx.fill_round_rect(x0 - 1.5, cy - 1.4, (thumbX - x0) + 1.5, 2.8, 1.4);
    }

    // Selectable horizontal modulation indicator (Option A: Optical Slot | Option B: Backlit Ticks | Option C: Dual-Edge Glow)
    const auto hSegs = s.mod.active ? resolveModSegments(s.mod, themes, rt.macroRangeColor ? rt.macroRangeColor : modGlowCol) : ModSegmentColors{};
    if (s.mod.active) {
      const double xLo = x0 + s.mod.minNorm * span;
      const double xHi = x0 + s.mod.maxNorm * span;
      const double rangeW = std::max(2.5, xHi - xLo);
      const double segW = rangeW / static_cast<double>(hSegs.count);
      const double curClamped = std::clamp(s.mod.currentNorm, s.mod.minNorm, s.mod.maxNorm);
      const double curX = x0 + curClamped * span;

      if (modStyle == ModIndicatorStyle::MicroTicks) {
        const int nTicks = std::clamp(static_cast<int>(std::lround(rangeW / 4.2)), 3, 28);
        for (int ti = 0; ti <= nTicks; ++ti) {
          const double frac = static_cast<double>(ti) / static_cast<double>(nTicks);
          const double tx = xLo + frac * rangeW;
          const int segIdx = std::min(hSegs.count - 1, static_cast<int>(frac * hSegs.count));
          const uint32_t sc = hSegs.cols[static_cast<size_t>(segIdx)];
          const bool endCap = (ti == 0 || ti == nTicks);
          ctx.set_stroke_style(col(endCap ? ThemeEngine::blendColor(sc, 0xFFFFFFFFu, 0.45f)
                                          : ThemeEngine::withAlpha(sc, 235)));
          ctx.set_stroke_width(endCap ? 1.3 : 1.0);
          ctx.stroke_line(tx, cy - (endCap ? 5.6 : 4.8), tx, cy - 2.2);
          ctx.stroke_line(tx, cy + 2.2, tx, cy + (endCap ? 5.6 : 4.8));
        }
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_rect(curX - 0.9, cy - 3.0, 1.8, 6.0);
      } else if (modStyle == ModIndicatorStyle::DualEdgeGlow) {
        const double railOff = 2.6;
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < hSegs.count; ++k) {
          const double sx = xLo + segW * static_cast<double>(k);
          const uint32_t sc = hSegs.cols[static_cast<size_t>(k)];
          ctx.set_fill_style(col(ThemeEngine::withAlpha(sc, 30)));
          ctx.fill_round_rect(sx, cy - railOff - 1.0, segW + 0.3, (railOff + 1.0) * 2.0, 1.4);
        }
        ctx.restore();
        for (int k = 0; k < hSegs.count; ++k) {
          const double sx = xLo + segW * static_cast<double>(k);
          const uint32_t sc = hSegs.cols[static_cast<size_t>(k)];
          ctx.set_fill_style(col(ThemeEngine::withAlpha(sc, 230)));
          ctx.fill_round_rect(sx, cy - railOff - 0.6, segW + 0.3, 1.2, 0.5);
          ctx.fill_round_rect(sx, cy + railOff - 0.6, segW + 0.3, 1.2, 0.5);
        }
        const double bXs[2] = {xLo, xHi};
        const uint32_t bCols[2] = {
            ThemeEngine::blendColor(hSegs.cols[0], 0xFFFFFFFFu, 0.45f),
            ThemeEngine::blendColor(hSegs.cols[static_cast<size_t>(hSegs.count - 1)], 0xFFFFFFFFu, 0.45f)};
        for (int bi = 0; bi < 2; ++bi) {
          ctx.set_fill_style(col(ThemeEngine::withAlpha(bCols[bi], 240)));
          ctx.fill_rect(bXs[bi] - 0.55, cy - railOff - 0.5, 1.1, (railOff + 0.5) * 2.0);
        }
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_rect(curX - 0.9, cy - railOff, 1.8, railOff * 2.0);
      } else {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        for (int k = 0; k < hSegs.count; ++k) {
          const double sx = xLo + segW * static_cast<double>(k);
          const uint32_t sc = hSegs.cols[static_cast<size_t>(k)];
          ctx.set_fill_style(col(ThemeEngine::withAlpha(sc, 34)));
          ctx.fill_round_rect(sx, cy - 2.6, segW + 0.3, 5.2, 1.4);
        }
        ctx.restore();
        for (int k = 0; k < hSegs.count; ++k) {
          const double sx = xLo + segW * static_cast<double>(k);
          const uint32_t sc = hSegs.cols[static_cast<size_t>(k)];
          ctx.set_fill_style(col(ThemeEngine::withAlpha(sc, 195)));
          ctx.fill_round_rect(sx, cy - 1.0, segW + 0.3, 2.0, 0.8);
        }
        const double bXs[2] = {xLo, xHi};
        const uint32_t bCols[2] = {
            ThemeEngine::blendColor(hSegs.cols[0], 0xFFFFFFFFu, 0.45f),
            ThemeEngine::blendColor(hSegs.cols[static_cast<size_t>(hSegs.count - 1)], 0xFFFFFFFFu, 0.45f)};
        for (int bi = 0; bi < 2; ++bi) {
          ctx.set_fill_style(col(ThemeEngine::withAlpha(bCols[bi], 235)));
          ctx.fill_rect(bXs[bi] - 0.55, cy - 2.8, 1.1, 5.6);
        }
        ctx.set_fill_style(col(0xF8FFFFFFu));
        ctx.fill_rect(curX - 0.9, cy - 2.4, 1.8, 4.8);
      }
    }

    // Sculpted 2.5D / Baked-In PBR horizontal thumb
    const double cx0 = thumbX - capW * 0.5;
    const double cy0 = cy - capH * 0.5;
    if (rt.faderCapImage != nullptr) {
      ctx.blit_image(BLRect(cx0 - 1.0, cy0 - 1.0, capW + 2.0, capH + 2.0), *rt.faderCapImage);
    } else if (isPbr) {
      const BLImage& capImg = isCryo ? themes.pbrSprites().faderCapCryoHoriz()
                                     : (isChroma ? themes.pbrSprites().faderCapChromaHoriz()
                                                 : (isTitanium ? themes.pbrSprites().faderCapTitaniumHoriz()
                                                               : themes.pbrSprites().faderCapHoriz(isGunmetal)));
      const double sx = capW / ((isChroma || isCryo) ? 41.0 : (isTitanium ? 44.0 : 42.0));
      const double sy = capH / ((isChroma || isCryo) ? 72.0 : (isTitanium ? 74.0 : 70.0));
      ctx.blit_image(BLRect(thumbX - 36.0 * sx, cy - 44.0 * sy, 72.0 * sx, 96.0 * sy), capImg);
      if (isCryo) {
        const double cw = 38.0 * sx;
        const double ch = 60.0 * sy;
        const double gx = thumbX - cw * 0.5;
        const double gy = cy - ch * 0.5;
        const double gr = 5.0 * std::min(sx, sy);
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_SRC_OVER);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, active ? 76 : 54)));
        ctx.fill_round_rect(gx, gy, cw, ch, gr);
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_stroke_style(col(ThemeEngine::withAlpha(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f), active ? 165 : 115)));
        ctx.set_stroke_width(1.0);
        ctx.stroke_round_rect(gx + 0.5, gy + 0.5, cw - 1.0, ch - 1.0, gr);
        ctx.restore();
      }
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, active ? 145 : (isChroma ? 110 : (isCryo ? 115 : 85)))));
      ctx.fill_round_rect(thumbX - 1.8, cy0 + 2.2, 3.6, capH - 4.4, 1.4);
      ctx.restore();
      ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.52f)));
      ctx.fill_round_rect(thumbX - 0.8, cy0 + 2.8, 1.6, capH - 5.6, 0.7);
    } else {
      ctx.set_fill_style(col(0x88000000u));
      ctx.fill_round_rect(cx0, cy0 + 1.4, capW, capH, 2.2);
      BLGradient tg(BLLinearGradientValues(cx0, cy0, cx0, cy0 + capH));
      tg.add_stop(0.0, col(0xFF333944u));
      tg.add_stop(0.5, col(0xFF222730u));
      tg.add_stop(1.0, col(0xFF171B22u));
      ctx.set_fill_style(tg);
      ctx.fill_round_rect(cx0, cy0, capW, capH, 2.2);
      ctx.set_stroke_style(col(active ? 0xFFFFFFFFu : accent));
      ctx.set_stroke_width(1.15);
      ctx.stroke_round_rect(cx0 + 0.5, cy0 + 0.5, capW - 1.0, capH - 1.0, 2.2);
      ctx.set_fill_style(col(0xFFE6ECF4u));
      ctx.fill_rect(thumbX - 0.7, cy0 + 2.5, 1.4, capH - 5.0);
    }
  }
}

void drawSwitch(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s) {
  const bool isMinimal = (rt.pbrFinish == PbrFinish::MonolithMinimal);
  const uint32_t activeCol = isMinimal ? rt.colors.accent : (s.activeColor ? s.activeColor : rt.colors.accent);
  const double lblH = s.label.empty() ? 0.0 : 14.0;
  const double btnH = std::min(22.0, std::max(16.0, s.rect.h - lblH - 2.0));
  const size_t maxChars = std::max(s.onText.size(), s.offText.size());
  const double desiredW = std::max(54.0, static_cast<double>(maxChars) * 7.8 + (s.ledStyle ? 26.0 : 16.0));
  const double btnW = std::min(s.rect.w - 4.0, desiredW);
  const RectF b{s.rect.cx() - btnW * 0.5, s.rect.y + 2.0, btnW, btnH};

  const bool isPbr = (rt.panelStyle == PanelStyle::RecessedPbr3D);
  const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
  const bool isTitanium = (rt.pbrFinish == PbrFinish::TitaniumOled);
  const bool isChroma = (rt.pbrFinish == PbrFinish::ChromaStudio);
  const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isBios = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
  const bool isForgebit = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  const bool isMatrixLed = (rt.faderStyle == FaderStyle::SegmentedVu);
  if (s.on && rt.switchOnImage != nullptr) {
    ctx.blit_image(BLRect(b.x, b.y, b.w, b.h), *rt.switchOnImage);
  } else if (!s.on && rt.switchOffImage != nullptr) {
    ctx.blit_image(BLRect(b.x, b.y, b.w, b.h), *rt.switchOffImage);
  } else if (isForgebit) {
    // FORGEBIT MECHANICAL SWITCH: 1:1 native-pixel forged steel housing (ZERO sprite stretching/blur at any width!)
    const EnamelRamp enamel = makeIndustrialEnamelRamp(activeCol);
    const double sx = snapPx(b.x);
    const double sy = snapPx(b.y);
    const double sw = std::max(10.0, snapPx(b.x + b.w) - sx);
    const double sh = std::max(10.0, snapPx(b.y + b.h) - sy);
    if (!s.on && sh > 18.0) {
      ctx.set_fill_style(col(0xAA050709u));
      ctx.fill_rect(sx + 1.0, sy + 2.0, sw, sh);
    }
    const double dy = s.on ? 1.0 : 0.0;
    const uint32_t bodyCol = s.on ? 0xFF282F38u : (s.hovered ? 0xFF333B46u : 0xFF232830u);
    const uint32_t tlCol = s.on ? 0xFF14181Eu : (s.hovered ? 0xFF6B7686u : 0xFF4C5562u);
    const uint32_t brCol = s.on ? 0xFF56606Eu : 0xFF101318u;
    drawHardpixelRectBevel(ctx, sx, sy + dy, sw, sh, bodyCol, tlCol, brCol, 0xFF090B0Eu, false);
    // 1:1 forged steel micro-texture overlay inside button face (never stretched!)
    if (sw >= 16.0 && sh >= 12.0) {
      ctx.save();
      ctx.clip_to_rect(BLRect(sx + 2.0, sy + dy + 2.0, sw - 4.0, sh - 4.0));
      ctx.set_global_alpha(0.32);
      BLPattern steelPat(themes.hardpixelSprites().forgedSteelTile(), BL_EXTEND_MODE_REPEAT);
      ctx.set_fill_style(steelPat);
      ctx.fill_rect(sx + 2.0, sy + dy + 2.0, sw - 4.0, sh - 4.0);
      ctx.restore();
      // Subtle 1px dark grip notch lines at left & right edges
      if (sw >= 34.0 && sh >= 14.0) {
        ctx.set_fill_style(col(0x88090B0Eu));
        ctx.fill_rect(sx + 3.0, sy + dy + 3.0, 1.0, sh - 6.0);
        ctx.fill_rect(sx + sw - 4.0, sy + dy + 3.0, 1.0, sh - 6.0);
      }
    }
    if (s.on) {
      ctx.set_fill_style(col(enamel.base));
      ctx.fill_rect(sx + 2.0, sy + dy + sh - 3.0, std::max(2.0, sw - 4.0), 2.0);
    }
    double textCenterX = sx + sw * 0.5;
    double textMaxW = sw - 8.0;
    if (s.ledStyle && sw >= 38.0) {
      const double lx = sx + 6.0;
      const double ly = snapPx(sy + dy + sh * 0.5 - 2.0);
      ctx.set_fill_style(col(0xFF07090Cu));
      ctx.fill_rect(lx - 1.0, ly - 1.0, 6.0, 6.0);
      ctx.set_fill_style(col(s.on ? enamel.led : 0xFF282E36u));
      ctx.fill_rect(lx, ly, 4.0, 4.0);
      if (s.on) {
        ctx.set_fill_style(col(0xFFFFFFFFu));
        ctx.fill_rect(lx, ly, 2.0, 2.0);
      }
      textCenterX = sx + 13.0 + (sw - 16.0) * 0.5;
      textMaxW = sw - 18.0;
    }
    drawHardpixelText(ctx, 8.0f, s.on ? s.onText : s.offText, textCenterX, sy + dy + sh * 0.5, textMaxW,
                      s.on ? enamel.hi : (s.hovered ? rt.colors.text : rt.colors.dim), 1);
    if (!s.label.empty()) {
      drawHardpixelText(ctx, 8.0f, s.label, snapPx(s.rect.cx()), snapPx(b.bottom() + 7.5), s.rect.w - 2.0,
                        s.hovered ? enamel.led : rt.colors.dim, 1);
    }
    return;
  } else if (isBios) {
    const double sx = snapBios(b.x);
    const double sy = snapBios(b.y);
    const double sw = std::max(8.0, snapBios(b.x + b.w) - sx);
    const double sh = std::max(8.0, snapBios(b.y + b.h) - sy);
    ctx.set_fill_style(col(0xFF000000u));
    ctx.fill_rect(sx + kBiosPx, sy + kBiosPx, sw, sh);
    ctx.set_fill_style(col(s.on ? activeCol : 0xFF111824u));
    ctx.fill_rect(sx, sy, sw, sh);
    drawBiosRectOutline(ctx, sx, sy, sw, sh, s.on ? 0xFFFFFFFFu : (s.hovered ? activeCol : rt.colors.border));
    const std::string txt = s.on ? s.onText : s.offText;
    drawText(ctx, themes.makeMonoFont(9.2f, true), txt, sx + sw * 0.5, sy + sh * 0.5, sw - 6.0,
             s.on ? 0xFF000000u : rt.colors.text, TextAlign::Center);
    if (!s.label.empty()) {
      drawText(ctx, themes.makeMonoFont(8.2f, true), s.label, s.rect.cx(), b.bottom() + 7.5, s.rect.w - 2.0,
               s.hovered ? rt.colors.accent : rt.colors.dim, TextAlign::Center);
    }
    return;
  } else if (isCryo) {
    drawCryoKeycap(ctx, b, 3.5, s.on, s.hovered, activeCol, true);
  } else if (isMatrixLed) {
    // Dedicated Cyber Matrix LED segmented switch (e.g. PARAPHONIC in Strina-V, SYNC, etc.)
    ctx.set_fill_style(col(0xFF060A12u));
    ctx.fill_round_rect(b.x, b.y, b.w, b.h, 2.0);
    if (s.on) {
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_fill_style(col(ThemeEngine::withAlpha(activeCol, 68)));
      ctx.fill_round_rect(b.x - 1.5, b.y - 1.5, b.w + 3.0, b.h + 3.0, 3.0);
      ctx.restore();
    }
    ctx.set_stroke_style(col(s.on ? activeCol : (s.hovered ? rt.colors.accent : rt.colors.border)));
    ctx.set_stroke_width(s.on ? 1.4 : 1.0);
    ctx.stroke_round_rect(b.x + 0.5, b.y + 0.5, b.w - 1.0, b.h - 1.0, 2.0);
    const int nSeg = 4;
    const double segW = (b.w - 10.0 - (nSeg - 1) * 2.0) / nSeg;
    for (int k = 0; k < nSeg; ++k) {
      ctx.set_fill_style(col(s.on ? activeCol : 0x26FFFFFFu));
      ctx.fill_rect(b.x + 5.0 + k * (segW + 2.0), b.y + 2.5, segW, 2.2);
    }
    const std::string& txt = s.on ? s.onText : s.offText;
    drawText(ctx, themes.makeMonoFont(8.4f, true), txt, b.cx(), b.cy() + 2.0, b.w - 6.0,
             s.on ? 0xFFFFFFFFu : rt.colors.dim, TextAlign::Center);
    if (!s.label.empty()) {
      drawText(ctx, themes.makeMonoFont(8.0f, true), s.label, s.rect.cx(), s.rect.bottom() - 5.5,
               s.rect.w, rt.colors.dim, TextAlign::Center);
    }
    return;
  } else {
  if (isChroma) {
    drawChromaKeycap(ctx, b, 4.0, s.on, s.hovered, activeCol, !s.ledStyle);
  } else if (isTitanium) {
    // Pixel-exact sculpted titanium keycap (100% fitted to b, zero outer gap, zero stray bottom line!)
    drawTitaniumKeycap(ctx, themes, b, 3.0, s.on, s.hovered, activeCol, !s.ledStyle);
  } else {
  if (isPbr) {
    // Deep countersunk machined switch bezel housing + bottom specular rim
    ctx.set_fill_style(col(0xEE04060Au));
    ctx.fill_round_rect(b.x - 1.4, b.y - 1.4, b.w + 2.8, b.h + 2.8, 4.2);
    ctx.set_stroke_style(col(isGunmetal ? 0x38FFFFFFu : 0x22FFFFFFu));
    ctx.set_stroke_width(0.85);
    ctx.stroke_line(b.x + 1.5, b.bottom() + 1.5, b.right() - 1.5, b.bottom() + 1.5);
    // Raised 3D keycap cast drop shadow inside recess
    ctx.set_fill_style(col(0xCC000000u));
    ctx.fill_round_rect(b.x, b.y + 1.6, b.w, b.h, 3.2);
  } else {
    ctx.set_fill_style(col(0x66000000u));
    ctx.fill_round_rect(b.x, b.y + 1.4, b.w, b.h, 3.0);
  }

  if (s.on) {
    if (isPbr) {
      // Sculpted 3D anodized push-button cap with overhead specular bevel & glowing internal LED spill
      BLGradient g(BLLinearGradientValues(b.x, b.y, b.x, b.bottom()));
      g.add_stop(0.00, col(ThemeEngine::blendColor(isGunmetal ? 0xFF475160u : 0xFF343D4Du, activeCol, 0.30f)));
      g.add_stop(0.18, col(ThemeEngine::blendColor(isGunmetal ? 0xFF2D3542u : 0xFF202631u, activeCol, 0.25f)));
      g.add_stop(0.85, col(ThemeEngine::blendColor(0xFF141820u, activeCol, 0.20f)));
      g.add_stop(1.00, col(ThemeEngine::blendColor(0xFF0C0F15u, activeCol, 0.16f)));
      ctx.set_fill_style(g);
      ctx.fill_round_rect(b.x, b.y, b.w, b.h, 3.2);
      // Bright overhead chamfer catch-light
      ctx.set_stroke_style(col(0x5EFFFFFFu));
      ctx.set_stroke_width(0.9);
      ctx.stroke_line(b.x + 3.0, b.y + 1.0, b.right() - 3.0, b.y + 1.0);
      // Additive LED edge bloom
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_stroke_style(col(ThemeEngine::withAlpha(activeCol, 130)));
      ctx.set_stroke_width(2.4);
      ctx.stroke_round_rect(b.x + 0.6, b.y + 0.6, b.w - 1.2, b.h - 1.2, 3.2);
      ctx.restore();
      ctx.set_stroke_style(col(s.hovered ? 0xFFFFFFFFu : ThemeEngine::brighten(activeCol, 1.25f)));
      ctx.set_stroke_width(1.05);
      ctx.stroke_round_rect(b.x + 0.5, b.y + 0.5, b.w - 1.0, b.h - 1.0, 3.2);
    } else {
      BLGradient g(BLLinearGradientValues(b.x, b.y, b.x, b.bottom()));
      g.add_stop(0.0, col(ThemeEngine::brighten(activeCol, 1.15f)));
      g.add_stop(1.0, col(ThemeEngine::brighten(activeCol, 0.80f)));
      ctx.set_fill_style(g);
      ctx.fill_round_rect(b.x, b.y, b.w, b.h, 3.0);
      ctx.set_stroke_style(col(0x44FFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_line(b.x + 2.5, b.y + 0.9, b.right() - 2.5, b.y + 0.9);
      ctx.set_stroke_style(col(s.hovered ? 0xFFFFFFFFu : ThemeEngine::brighten(activeCol, 1.25f)));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(b.x + 0.5, b.y + 0.5, b.w - 1.0, b.h - 1.0, 3.0);
    }
  } else {
    BLGradient g(BLLinearGradientValues(b.x, b.y, b.x, b.bottom()));
    g.add_stop(0.00, col(s.hovered ? 0xFF394252u : (isPbr ? (isGunmetal ? 0xFF424B5Au : 0xFF303746u) : 0xFF1E232Cu)));
    g.add_stop(0.22, col(s.hovered ? 0xFF282F3Bu : (isPbr ? (isGunmetal ? 0xFF2B323Eu : 0xFF1F242Eu) : 0xFF191D25u)));
    g.add_stop(1.00, col(s.hovered ? 0xFF1A1F28u : (isPbr ? 0xFF12161Eu : 0xFF13161Du)));
    ctx.set_fill_style(g);
    ctx.fill_round_rect(b.x, b.y, b.w, b.h, 3.2);
    ctx.set_stroke_style(col(isPbr ? 0x42FFFFFFu : 0x1CFFFFFFu));
    ctx.set_stroke_width(0.85);
    ctx.stroke_line(b.x + 2.8, b.y + 1.0, b.right() - 2.8, b.y + 1.0);
    ctx.set_stroke_style(col(s.hovered ? ThemeEngine::withAlpha(activeCol, 185) : (isPbr ? 0xCC06080Du : ThemeEngine::withAlpha(rt.colors.border, 175))));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(b.x + 0.5, b.y + 0.5, b.w - 1.0, b.h - 1.0, 3.2);
  }
  }
  }

  double textCenterX = b.cx();
  double textMaxW = b.w - 10.0;
  if (s.ledStyle && b.w >= 42.0) {
    const double ledX = b.x + 9.5;
    if (s.on) {
      if (isPbr) {
        // 4-layer recessed glowing LED jewel (spills light onto surrounding machined cap!)
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(activeCol, 42)));
        ctx.fill_circle(ledX, b.cy(), 8.0);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(activeCol, 115)));
        ctx.fill_circle(ledX, b.cy(), 5.0);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(activeCol, 200)));
        ctx.fill_circle(ledX, b.cy(), 2.8);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::blendColor(activeCol, 0xFFFFFFFFu, 0.70f)));
        ctx.fill_circle(ledX, b.cy(), 1.6);
      } else {
        ctx.set_fill_style(col(0x66FFFFFFu));
        ctx.fill_circle(ledX, b.cy(), 3.6);
        ctx.set_fill_style(col(0xFFFFFFFFu));
        ctx.fill_circle(ledX, b.cy(), 2.1);
      }
    } else {
      ctx.set_fill_style(col(0xFF07090Du));
      ctx.fill_circle(ledX, b.cy(), 2.8);
      ctx.set_fill_style(col(0xFF3E4756u));
      ctx.fill_circle(ledX, b.cy(), 1.7);
    }
    textCenterX = b.x + 15.5 + (b.w - 19.5) * 0.5;
    textMaxW = b.w - 20.5;
  }

  const BLFont f = themes.makeSansFont(9.6f, true);
  drawText(ctx, f, s.on ? s.onText : s.offText, textCenterX, b.cy(), textMaxW,
           s.on ? (isPbr ? 0xFFF8FAFCu : 0xFF0A0D12u) : rt.colors.dim, TextAlign::Center);

  if (!s.label.empty()) {
    const BLFont lf = themes.makeSansFont(9.4f, true);
    drawText(ctx, lf, s.label, s.rect.cx(), b.bottom() + 7.5, s.rect.w - 2.0,
             s.hovered ? activeCol : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
  }
}

void drawSelector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s) {
  const bool isMinimal = (rt.pbrFinish == PbrFinish::MonolithMinimal);
  const uint32_t accent = isMinimal ? rt.colors.accent : (s.accent ? s.accent : rt.colors.accent);
  const int n = static_cast<int>(s.options.size());
  if (n <= 0) return;

  const bool isPbr = (rt.panelStyle == PanelStyle::RecessedPbr3D);
  const bool isGunmetal = (rt.pbrFinish == PbrFinish::SatinGunmetal);
  const bool isForgebit = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  const double lblH = s.label.empty() ? 0.0 : 13.5;
  RectF box{s.rect.x + 1.0, s.rect.y + lblH, s.rect.w - 2.0, std::max(16.0, s.rect.h - lblH)};

  if (!s.label.empty()) {
    const BLFont lf = themes.makeSansFont(9.3f, true);
    drawText(ctx, lf, s.label, s.rect.cx(), s.rect.y + 6.5, s.rect.w - 2.0, rt.colors.dim, TextAlign::Center);
  }

  if (isForgebit) {
    // FORGEBIT SELECTOR BANK: Deep recessed cast-iron bay + riveted enamel active cell!
    const EnamelRamp enamel = makeIndustrialEnamelRamp(accent);
    const double bx = snapPx(box.x);
    const double by = snapPx(box.y);
    const double bw = std::max(10.0, snapPx(box.x + box.w) - bx);
    const double bh = std::max(12.0, snapPx(box.y + box.h) - by);
    drawHardpixelRectBevel(ctx, bx, by, bw, bh, 0xFF0A0C0Fu, 0xFF050709u, 0xFF3E4652u, 0xFF090B0Eu, false);

    const int cols = std::max(1, s.columns);
    const int rows = (cols > 1) ? ((n + cols - 1) / cols) : (s.vertical ? n : 1);
    for (int i = 0; i < n; ++i) {
      RectF cell;
      if (cols > 1) {
        const int colI = i % cols;
        const int rowI = i / cols;
        const double cw = (bw - 4.0) / cols;
        const double ch = (bh - 4.0) / std::max(1, rows);
        cell = {bx + 2.0 + colI * cw, by + 2.0 + rowI * ch, cw, ch};
      } else if (s.vertical) {
        const double ch = (bh - 4.0) / n;
        cell = {bx + 2.0, by + 2.0 + i * ch, bw - 4.0, ch};
      } else {
        const double cw = (bw - 4.0) / n;
        cell = {bx + 2.0 + i * cw, by + 2.0, cw, bh - 4.0};
      }
      const bool sel = (i == s.selectedIndex);
      const bool hov = (i == s.hoveredIndex);
      const double cx0 = snapPx(cell.x);
      const double cy0 = snapPx(cell.y);
      const double cw0 = std::max(4.0, snapPx(cell.x + cell.w) - cx0);
      const double ch0 = std::max(4.0, snapPx(cell.y + cell.h) - cy0);
      if (sel) {
        drawHardpixelRectBevel(ctx, cx0, cy0, cw0, ch0, enamel.base, enamel.hi, enamel.dark, 0xFF080A0Du, false);
        ctx.set_fill_style(col(enamel.mid));
        ctx.fill_rect(cx0 + 1.0, cy0 + std::floor(ch0 * 0.55), std::max(0.0, cw0 - 2.0), std::max(1.0, ch0 - 2.0 - std::floor(ch0 * 0.55)));
      } else {
        drawHardpixelRectBevel(ctx, cx0, cy0, cw0, ch0,
                               hov ? 0xFF2E343Du : 0xFF1C2026u,
                               hov ? 0xFF56606Cu : 0xFF343B44u,
                               0xFF0E1115u, 0xFF080A0Du, false);
      }
      drawHardpixelText(ctx, 8.0f, s.options[static_cast<size_t>(i)], cx0 + cw0 * 0.5, cy0 + ch0 * 0.5, cw0 - 3.0,
                        sel ? enamel.inkOnBase : (hov ? rt.colors.text : rt.colors.dim), 1);
    }
    return;
  }

  // Deep recessed selector well
  if (isPbr) {
    // Countersunk machined cutout + bottom specular catch-light
    ctx.set_fill_style(col(0xEE04060Au));
    ctx.fill_round_rect(box.x - 1.0, box.y - 1.0, box.w + 2.0, box.h + 2.0, 4.0);
    ctx.set_stroke_style(col(isGunmetal ? 0x42FFFFFFu : 0x26FFFFFFu));
    ctx.set_stroke_width(0.9);
    ctx.stroke_line(box.x + 2.0, box.bottom() + 1.1, box.right() - 2.0, box.bottom() + 1.1);
    ctx.set_stroke_style(col(0xCC000000u));
    ctx.set_stroke_width(1.1);
    ctx.stroke_round_rect(box.x + 0.5, box.y + 0.5, box.w - 1.0, box.h - 1.0, 3.2);
  } else {
    ctx.set_fill_style(col(0xFF080A0Fu));
    ctx.fill_round_rect(box.x, box.y, box.w, box.h, 3.0);
    ctx.set_stroke_style(col(0xAA000000u));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(box.x + 2.0, box.y + 0.8, box.right() - 2.0, box.y + 0.8);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 155)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(box.x + 0.5, box.y + 0.5, box.w - 1.0, box.h - 1.0, 3.0);
  }

  const int cols = std::max(1, s.columns);
  const int rows = (cols > 1) ? ((n + cols - 1) / cols) : (s.vertical ? n : 1);
  const BLFont f = themes.makeMonoFont(cols > 1 ? 8.9f : 9.4f, true);
  for (int i = 0; i < n; ++i) {
    RectF cell;
    if (cols > 1) {
      const int colI = i % cols;
      const int rowI = i / cols;
      const double cw = (box.w - 4.0) / cols;
      const double ch = (box.h - 4.0) / std::max(1, rows);
      cell = {box.x + 2.0 + colI * cw, box.y + 2.0 + rowI * ch, cw, ch};
    } else if (s.vertical) {
      double ch = (box.h - 4.0) / n;
      cell = {box.x + 2.0, box.y + 2.0 + i * ch, box.w - 4.0, ch};
    } else {
      double cw = (box.w - 4.0) / n;
      cell = {box.x + 2.0 + i * cw, box.y + 2.0, cw, box.h - 4.0};
    }
    const bool isTitanium = (rt.pbrFinish == PbrFinish::TitaniumOled);
    const bool isChroma = (rt.pbrFinish == PbrFinish::ChromaStudio);
    const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
    const bool isBios = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
    const bool sel = (i == s.selectedIndex);
    const bool hov = (i == s.hoveredIndex);
    if (isBios) {
      const double sx = snapBios(cell.x);
      const double sy = snapBios(cell.y);
      const double sw = std::max(4.0, snapBios(cell.x + cell.w) - sx);
      const double sh = std::max(4.0, snapBios(cell.y + cell.h) - sy);
      ctx.set_fill_style(col(sel ? accent : (hov ? 0xFF1E293Bu : 0xFF111824u)));
      ctx.fill_rect(sx, sy, sw, sh);
      drawBiosRectOutline(ctx, sx, sy, sw, sh, sel ? 0xFFFFFFFFu : rt.colors.border);
      drawText(ctx, f, s.options[static_cast<size_t>(i)], cell.cx(), cell.cy(), cell.w - 3.0,
               sel ? 0xFF000000u : rt.colors.text, TextAlign::Center);
      continue;
    }
    if (isCryo) {
      const bool ultraCompact = (cell.h < 15.5);
      const double pad = ultraCompact ? 0.5 : 1.0;
      const RectF sc{cell.x + pad, cell.y + pad, std::max(2.0, cell.w - pad * 2.0), std::max(2.0, cell.h - pad * 2.0)};
      drawCryoKeycap(ctx, sc, ultraCompact ? 2.0 : 3.0, sel, hov, accent, !ultraCompact);
      drawText(ctx, f, s.options[static_cast<size_t>(i)], cell.cx(), cell.cy() - (sel && !ultraCompact ? 0.5 : 0.0), cell.w - 3.0,
               sel ? 0xFFFFFFFFu : (hov ? 0xFFE6F6FFu : rt.colors.dim), TextAlign::Center);
      continue;
    }
    if (isChroma) {
      const bool ultraCompact = (cell.h < 15.5);
      const double pad = ultraCompact ? 0.5 : 1.0;
      const RectF sc{cell.x + pad, cell.y + pad, std::max(2.0, cell.w - pad * 2.0), std::max(2.0, cell.h - pad * 2.0)};
      drawChromaKeycap(ctx, sc, ultraCompact ? 2.0 : 3.0, sel, hov, accent, !ultraCompact);
      if (ultraCompact && sel) {
        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f)));
        ctx.fill_round_rect(sc.x + 1.5, sc.y + 1.5, 2.2, std::max(2.0, sc.h - 3.0), 1.0);
      }
      drawText(ctx, f, s.options[static_cast<size_t>(i)], cell.cx(), cell.cy() - (sel && !ultraCompact ? 0.5 : 0.0), cell.w - 3.0,
               sel ? 0xFFFFFFFFu : (hov ? 0xFFE2ECFAu : rt.colors.dim), TextAlign::Center);
      continue;
    }
    if (isTitanium) {
      const RectF sc{cell.x + 0.8, cell.y + 0.8, std::max(2.0, cell.w - 1.6), std::max(2.0, cell.h - 1.6)};
      BLGradient tg(BLLinearGradientValues(sc.x, sc.y, sc.x, sc.bottom()));
      if (sel) {
        tg.add_stop(0.0, col(ThemeEngine::blendColor(0xFF28303Du, accent, 0.20f)));
        tg.add_stop(1.0, col(ThemeEngine::blendColor(0xFF151A22u, accent, 0.14f)));
      } else {
        tg.add_stop(0.0, col(hov ? 0xFF2B3240u : 0xFF1B202Au));
        tg.add_stop(1.0, col(hov ? 0xFF1B2029u : 0xFF10141Bu));
      }
      ctx.set_fill_style(tg);
      ctx.fill_round_rect(sc.x, sc.y, sc.w, sc.h, 2.2);
      ctx.set_stroke_style(col(sel ? 0x2EFFFFFFu : (hov ? 0x26FFFFFFu : 0x14FFFFFFu)));
      ctx.set_stroke_width(0.75);
      ctx.stroke_line(sc.x + 2.0, sc.y + 0.7, sc.right() - 2.0, sc.y + 0.7);
      if (sel) {
        const double sw = std::clamp(sc.w * 0.50, 8.0, std::max(8.0, sc.w - 8.0));
        const double sx = sc.cx() - sw * 0.5;
        const double sy = sc.bottom() - 2.3;
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 95)));
        ctx.fill_round_rect(sx - 1.5, sy - 1.0, sw + 3.0, 3.4, 1.4);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.35f)));
        ctx.fill_round_rect(sx, sy, sw, 1.5, 0.75);
      }
      drawText(ctx, f, s.options[static_cast<size_t>(i)], cell.cx(), cell.cy() - (sel ? 0.6 : 0.0), cell.w - 3.0,
               sel ? 0xFFFFFFFFu : (hov ? rt.colors.text : rt.colors.dim), TextAlign::Center);
      continue;
    }
    if (sel) {
      if (isPbr) {
        // Raised 3D beveled illuminated hardware segment cap with additive LED halo
        ctx.set_fill_style(col(0xAA000000u));
        ctx.fill_round_rect(cell.x + 0.5, cell.y + 1.5, cell.w - 1.0, cell.h - 0.5, 2.4);
        BLGradient sg(BLLinearGradientValues(cell.x, cell.y, cell.x, cell.bottom()));
        sg.add_stop(0.00, col(ThemeEngine::brighten(accent, 1.24f)));
        sg.add_stop(0.22, col(ThemeEngine::brighten(accent, 1.04f)));
        sg.add_stop(0.85, col(ThemeEngine::brighten(accent, 0.80f)));
        sg.add_stop(1.00, col(ThemeEngine::brighten(accent, 0.66f)));
        ctx.set_fill_style(sg);
        ctx.fill_round_rect(cell.x + 0.6, cell.y + 0.5, cell.w - 1.2, cell.h - 1.2, 2.4);
        ctx.set_stroke_style(col(0x66FFFFFFu));
        ctx.set_stroke_width(0.85);
        ctx.stroke_line(cell.x + 2.2, cell.y + 1.1, cell.right() - 2.2, cell.y + 1.1);
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_stroke_style(col(ThemeEngine::withAlpha(accent, 125)));
        ctx.set_stroke_width(1.6);
        ctx.stroke_round_rect(cell.x + 0.6, cell.y + 0.5, cell.w - 1.2, cell.h - 1.2, 2.4);
        ctx.restore();
      } else {
        BLGradient sg(BLLinearGradientValues(cell.x, cell.y, cell.x, cell.bottom()));
        sg.add_stop(0.0, col(ThemeEngine::brighten(accent, 1.12f)));
        sg.add_stop(1.0, col(ThemeEngine::brighten(accent, 0.85f)));
        ctx.set_fill_style(sg);
        ctx.fill_round_rect(cell.x + 0.5, cell.y + 0.5, cell.w - 1.0, cell.h - 1.0, 2.0);
      }
    } else if (isPbr) {
      // Unselected dark machined keycap sitting cleanly inside recess
      BLGradient ug(BLLinearGradientValues(cell.x, cell.y, cell.x, cell.bottom()));
      ug.add_stop(0.0, col(hov ? 0xFF2D3544u : (isGunmetal ? 0xFF252B36u : 0xFF1A1F29u)));
      ug.add_stop(1.0, col(hov ? 0xFF1A1F28u : 0xFF0E1219u));
      ctx.set_fill_style(ug);
      ctx.fill_round_rect(cell.x + 0.8, cell.y + 0.8, cell.w - 1.6, cell.h - 1.6, 2.0);
      ctx.set_stroke_style(col(hov ? 0x32FFFFFFu : 0x18FFFFFFu));
      ctx.set_stroke_width(0.75);
      ctx.stroke_line(cell.x + 2.2, cell.y + 1.2, cell.right() - 2.2, cell.y + 1.2);
    } else if (hov) {
      ctx.set_fill_style(col(0x1EFFFFFFu));
      ctx.fill_round_rect(cell.x + 0.5, cell.y + 0.5, cell.w - 1.0, cell.h - 1.0, 2.0);
    }
    drawText(ctx, f, s.options[static_cast<size_t>(i)], cell.cx(), cell.cy(), cell.w - 3.0,
             sel ? 0xFF090C11u : (hov ? rt.colors.text : rt.colors.dim), TextAlign::Center);
  }
}

void drawButton(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s) {
  const uint32_t accent = s.accent ? s.accent : rt.colors.accent;
  const RectF& r = s.rect;
  const double rad = std::min(static_cast<double>(s.radius), 3.5);
  const bool isPbr = (rt.panelStyle == PanelStyle::RecessedPbr3D || rt.knobStyle == KnobStyle::MachinedPbr3D);
  const bool isTitanium = (rt.pbrFinish == PbrFinish::TitaniumOled);
  const bool isChroma = (rt.pbrFinish == PbrFinish::ChromaStudio);
  const bool isCryo = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isBios = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
  const bool isForgebit = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  const bool isMatrixLed = (rt.faderStyle == FaderStyle::SegmentedVu);

  if (rt.buttonImage != nullptr) {
    ctx.blit_image(BLRect(r.x, r.y, r.w, r.h), *rt.buttonImage);
    if (s.active) {
      ctx.set_stroke_style(col(ThemeEngine::brighten(accent, 1.15f)));
      ctx.set_stroke_width(1.25);
      ctx.stroke_round_rect(r.x + 0.6, r.y + 0.6, r.w - 1.2, r.h - 1.2, rad);
    }
    const BLFont f = s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true);
    drawText(ctx, f, s.text, r.cx(), r.cy(), r.w - 8.0,
             s.active ? 0xFFFFFFFFu : (s.hovered ? 0xFFFFFFFFu : rt.colors.text), TextAlign::Center);
    return;
  }

  if (isForgebit) {
    // FORGEBIT MECHANICAL PUSH-BUTTON: 1:1 native-pixel forged steel cap (ZERO sprite stretching/blur at any width!)
    const EnamelRamp enamel = makeIndustrialEnamelRamp(accent);
    const double sx = snapPx(r.x);
    const double sy = snapPx(r.y);
    const double sw = std::max(8.0, snapPx(r.x + r.w) - sx);
    const double sh = std::max(8.0, snapPx(r.y + r.h) - sy);
    if (!s.active && sh > 18.0) {
      ctx.set_fill_style(col(0xAA050709u));
      ctx.fill_rect(sx + 1.0, sy + 2.0, sw, sh);
    }
    const double dy = s.active ? 1.0 : 0.0;
    if (s.active && !s.subtle) {
      drawHardpixelRectBevel(ctx, sx, sy + dy, sw, sh, enamel.base, enamel.hi, enamel.dark, 0xFF080A0Du, false);
      ctx.set_fill_style(col(enamel.mid));
      ctx.fill_rect(sx + 1.0, sy + dy + std::floor(sh * 0.55), std::max(0.0, sw - 2.0), std::max(1.0, sh - 2.0 - std::floor(sh * 0.55)));
    } else {
      const uint32_t bodyCol = s.active ? 0xFF282F38u : (s.hovered ? 0xFF343C47u : (s.subtle ? 0xFF1C2026u : 0xFF242A32u));
      const uint32_t tlCol = s.active ? 0xFF14181Eu : (s.hovered ? 0xFF727E8Eu : 0xFF535C69u);
      const uint32_t brCol = s.active ? 0xFF525B68u : 0xFF11151Au;
      drawHardpixelRectBevel(ctx, sx, sy + dy, sw, sh, bodyCol, tlCol, brCol, 0xFF090B0Eu, false);
      // 1:1 forged steel micro-texture + two-tone lower step (never stretched!)
      if (sw >= 12.0 && sh >= 10.0) {
        ctx.save();
        ctx.clip_to_rect(BLRect(sx + 2.0, sy + dy + 2.0, sw - 4.0, sh - 4.0));
        ctx.set_global_alpha(0.32);
        BLPattern steelPat(themes.hardpixelSprites().forgedSteelTile(), BL_EXTEND_MODE_REPEAT);
        ctx.set_fill_style(steelPat);
        ctx.fill_rect(sx + 2.0, sy + dy + 2.0, sw - 4.0, sh - 4.0);
        ctx.restore();
        if (!s.active) {
          ctx.set_fill_style(col(0x28050709u));
          ctx.fill_rect(sx + 2.0, sy + dy + std::floor(sh * 0.55), sw - 4.0, std::max(1.0, sh - 3.0 - std::floor(sh * 0.55)));
        }
      }
      if (s.active) {
        ctx.set_fill_style(col(enamel.led));
        ctx.fill_rect(sx + 2.0, sy + dy + sh - 3.0, std::max(2.0, sw - 4.0), 2.0);
      }
    }
    drawHardpixelText(ctx, s.fontSize, s.text, sx + sw * 0.5, sy + dy + sh * 0.5, std::max(4.0, sw - 6.0),
                      (s.active && !s.subtle) ? enamel.inkOnBase : (s.active ? enamel.hi : (s.hovered ? 0xFFFFFFFFu : rt.colors.text)), 1);
    return;
  }

  if (isBios) {
    const double sx = snapBios(r.x);
    const double sy = snapBios(r.y);
    const double sw = std::max(6.0, snapBios(r.x + r.w) - sx);
    const double sh = std::max(6.0, snapBios(r.y + r.h) - sy);
    ctx.set_fill_style(col(0xFF000000u));
    ctx.fill_rect(sx + kBiosPx, sy + kBiosPx, sw, sh);
    ctx.set_fill_style(col(s.active ? accent : (s.hovered ? 0xFF1E293Bu : 0xFF111824u)));
    ctx.fill_rect(sx, sy, sw, sh);
    drawBiosRectOutline(ctx, sx, sy, sw, sh, s.active ? 0xFFFFFFFFu : (s.hovered ? accent : rt.colors.border));
    const BLFont f = themes.makeMonoFont(s.fontSize, true);
    drawText(ctx, f, s.text, sx + sw * 0.5, sy + sh * 0.5, sw - 6.0,
             s.active ? 0xFF000000u : rt.colors.text, TextAlign::Center);
    return;
  }

  if (isCryo) {
    drawCryoKeycap(ctx, r, std::max(rad, 3.5), s.active, s.hovered, accent, true);
    const BLFont f = s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true);
    drawText(ctx, f, s.text, r.cx(), r.cy() - (s.active ? 0.5 : 0.0), r.w - 8.0,
             s.active ? 0xFFFFFFFFu : (s.hovered ? 0xFFEFF8FFu : 0xFFBED8ECu), TextAlign::Center);
    return;
  }

  if (isMatrixLed) {
    ctx.set_fill_style(col(s.active ? ThemeEngine::withAlpha(accent, 42) : 0xFF070C14u));
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, 2.0);
    if (s.active) {
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_stroke_style(col(ThemeEngine::withAlpha(accent, 110)));
      ctx.set_stroke_width(2.2);
      ctx.stroke_round_rect(r.x, r.y, r.w, r.h, 2.0);
      ctx.restore();
    }
    ctx.set_stroke_style(col(s.active ? accent : (s.hovered ? ThemeEngine::brighten(accent, 1.1f) : ThemeEngine::withAlpha(rt.colors.border, 195))));
    ctx.set_stroke_width(s.active ? 1.3 : 0.95);
    ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, 2.0);
    ctx.set_fill_style(col(s.active ? accent : 0x30FFFFFFu));
    ctx.fill_rect(r.x + 2.5, r.y + 2.5, 3.0, 3.0);
    const BLFont f = themes.makeMonoFont(s.fontSize, true);
    drawText(ctx, f, s.text, r.cx(), r.cy(), r.w - 8.0,
             s.active ? 0xFFFFFFFFu : (s.hovered ? 0xFFFFFFFFu : rt.colors.text), TextAlign::Center);
    return;
  }

  if (isChroma) {
    drawChromaKeycap(ctx, r, std::max(rad, 3.5), s.active, s.hovered, accent, true);
    const BLFont f = s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true);
    drawText(ctx, f, s.text, r.cx(), r.cy() - (s.active ? 0.5 : 0.0), r.w - 8.0,
             s.active ? 0xFFFFFFFFu : (s.hovered ? 0xFFF4F8FFu : 0xFFC5D2E4u), TextAlign::Center);
    return;
  }

  if (isTitanium) {
    drawTitaniumKeycap(ctx, themes, r, rad, s.active, s.hovered, accent, true);
    const BLFont f = s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true);
    drawText(ctx, f, s.text, r.cx(), r.cy() - (s.active ? 0.6 : 0.0), r.w - 8.0,
             s.active ? 0xFFFFFFFFu : (s.hovered ? 0xFFF1F5F9u : 0xFFB8C4D4u), TextAlign::Center);
    return;
  }

  if (isPbr) {
    ctx.set_fill_style(col(0xCC030508u));
    ctx.fill_round_rect(r.x - 1.0, r.y - 1.0, r.w + 2.0, r.h + 2.5, rad + 1.0);
    BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
    if (s.active) {
      g.add_stop(0.0, col(ThemeEngine::blendColor(0xFF343D4Du, accent, 0.36f)));
      g.add_stop(0.5, col(ThemeEngine::blendColor(0xFF1F2530u, accent, 0.28f)));
      g.add_stop(1.0, col(ThemeEngine::blendColor(0xFF101319u, accent, 0.20f)));
    } else {
      g.add_stop(0.0, col(s.hovered ? 0xFF353D4Cu : 0xFF282E3Au));
      g.add_stop(0.5, col(s.hovered ? 0xFF222833u : 0xFF1A1E27u));
      g.add_stop(1.0, col(0xFF10131Au));
    }
    ctx.set_fill_style(g);
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);
    ctx.set_stroke_style(col(s.active ? 0x58FFFFFFu : 0x26FFFFFFu));
    ctx.set_stroke_width(0.85);
    ctx.stroke_line(r.x + rad, r.y + 0.9, r.right() - rad, r.y + 0.9);
    if (s.active) {
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 65)));
      ctx.fill_round_rect(r.x + 2.0, r.bottom() - 3.6, r.w - 4.0, 3.4, 1.4);
      ctx.restore();
      ctx.set_fill_style(col(accent));
      ctx.fill_round_rect(r.x + 3.0, r.bottom() - 2.6, r.w - 6.0, 1.8, 0.9);
    }
    ctx.set_stroke_style(col(s.active ? ThemeEngine::brighten(accent, 1.15f) : (s.hovered ? ThemeEngine::withAlpha(accent, 195) : ThemeEngine::withAlpha(rt.colors.border, 175))));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);
    const BLFont f = s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true);
    drawText(ctx, f, s.text, r.cx(), r.cy() - (s.active ? 0.5 : 0.0), r.w - 8.0,
             s.active ? 0xFFFFFFFFu : (s.hovered ? 0xFFFFFFFFu : rt.colors.text), TextAlign::Center);
    return;
  }

  if (s.active) {
    BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
    g.add_stop(0.0, col(ThemeEngine::brighten(accent, 1.12f)));
    g.add_stop(1.0, col(ThemeEngine::brighten(accent, 0.84f)));
    ctx.set_fill_style(g);
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);
    ctx.set_stroke_style(col(0x38FFFFFFu));
    ctx.set_stroke_width(0.8);
    ctx.stroke_line(r.x + rad, r.y + 0.8, r.right() - rad, r.y + 0.8);
  } else {
    ctx.set_fill_style(col(0x44000000u));
    ctx.fill_round_rect(r.x, r.y + 1.0, r.w, r.h, rad);
    BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
    if (s.hovered) {
      g.add_stop(0.0, col(0xFF2B313Du));
      g.add_stop(1.0, col(0xFF1D222Bu));
    } else if (s.subtle) {
      g.add_stop(0.0, col(0xFF181C24u));
      g.add_stop(1.0, col(0xFF11141Bu));
    } else {
      g.add_stop(0.0, col(0xFF212630u));
      g.add_stop(1.0, col(0xFF151921u));
    }
    ctx.set_fill_style(g);
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);
    ctx.set_stroke_style(col(0x16FFFFFFu));
    ctx.set_stroke_width(0.8);
    ctx.stroke_line(r.x + rad, r.y + 0.8, r.right() - rad, r.y + 0.8);
    ctx.set_stroke_style(col(s.hovered ? ThemeEngine::withAlpha(accent, 195) : ThemeEngine::withAlpha(rt.colors.border, 160)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);
  }

  const BLFont f = s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true);
  drawText(ctx, f, s.text, r.cx(), r.cy(), r.w - 8.0,
           s.active ? 0xFF090C11u : (s.hovered ? 0xFFFFFFFFu : rt.colors.text), TextAlign::Center);
}

void drawIconButton(BLContext& ctx,
                    const ResolvedTheme& rt,
                    const RectF& r,
                    IconKind icon,
                    bool active,
                    bool hovered,
                    uint32_t activeBg,
                    uint32_t iconColor,
                    float radius) {
  if (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate) {
    const double sx = snapPx(r.x);
    const double sy = snapPx(r.y);
    const double sw = std::max(8.0, snapPx(r.x + r.w) - sx);
    const double sh = std::max(8.0, snapPx(r.y + r.h) - sy);
    const EnamelRamp enamel = makeIndustrialEnamelRamp(activeBg);
    // Compact inline icon buttons (e.g. inside TopBar active instrument pills) skip outer shadow so parent borders stay crisp!
    if (!active && sh > 22.0) {
      ctx.set_fill_style(col(0xAA050709u));
      ctx.fill_rect(sx + 1.0, sy + 2.0, sw, sh);
    }
    const double dy = (active && sh > 22.0) ? 1.0 : 0.0;
    if (active) {
      drawHardpixelRectBevel(ctx, sx, sy + dy, sw, sh, enamel.base, enamel.hi, enamel.dark, 0xFF080A0Du, false);
    } else {
      drawHardpixelRectBevel(ctx, sx, sy, sw, sh,
                             hovered ? 0xFF343B46u : 0xFF232830u,
                             hovered ? 0xFF6A7484u : 0xFF4B5360u,
                             0xFF101318u, 0xFF080A0Du, false);
    }
    drawIcon(ctx, icon, sx + sw * 0.5, sy + dy + sh * 0.5, std::min(sw, sh) * 0.52,
             active ? enamel.inkOnBase : iconColor);
    return;
  }
  const double rad = std::min(static_cast<double>(radius), 3.5);
  if (active) {
    BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
    g.add_stop(0.0, col(ThemeEngine::brighten(activeBg, 1.12f)));
    g.add_stop(1.0, col(ThemeEngine::brighten(activeBg, 0.85f)));
    ctx.set_fill_style(g);
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);
    ctx.set_stroke_style(col(ThemeEngine::brighten(activeBg, 1.25f)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);
  } else {
    BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
    g.add_stop(0.0, col(hovered ? 0xFF2B313Du : 0xFF1E222Cu));
    g.add_stop(1.0, col(hovered ? 0xFF1D212Au : 0xFF13161Du));
    ctx.set_fill_style(g);
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, rad);
    ctx.set_stroke_style(col(0x16FFFFFFu));
    ctx.set_stroke_width(0.8);
    ctx.stroke_line(r.x + rad, r.y + 0.8, r.right() - rad, r.y + 0.8);
    ctx.set_stroke_style(col(hovered ? ThemeEngine::withAlpha(iconColor, 185) : ThemeEngine::withAlpha(rt.colors.border, 160)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, rad);
  }
  drawIcon(ctx, icon, r.cx(), r.cy(), std::min(r.w, r.h) * 0.52, iconColor);
}

void drawDropdownTrigger(BLContext& ctx,
                         const ThemeEngine& themes,
                         const ResolvedTheme& rt,
                         const RectF& r,
                         const std::string& text,
                         bool open,
                         bool hovered,
                         uint32_t accent,
                         bool mono) {
  const uint32_t ac = accent ? accent : rt.colors.accent;
  if (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate) {
    // FORGEBIT RECESSED MATTE DROPDOWN SLOT (ZERO OLED glass!)
    const double sx = snapPx(r.x);
    const double sy = snapPx(r.y);
    const double sw = std::max(10.0, snapPx(r.x + r.w) - sx);
    const double sh = std::max(10.0, snapPx(r.y + r.h) - sy);
    const EnamelRamp enamel = makeIndustrialEnamelRamp(ac);
    drawHardpixelRectBevel(ctx, sx, sy, sw, sh,
                           open ? 0xFF14181Eu : (hovered ? 0xFF101318u : 0xFF0A0D10u),
                           0xFF050709u, 0xFF3E4652u,
                           (open || hovered) ? enamel.led : 0xFF090B0Eu, false);
    drawHardpixelText(ctx, 9.0f, text, sx + 8.0, sy + sh * 0.5, std::max(8.0, sw - 24.0),
                      open ? enamel.hi : rt.colors.lcdText, 0);
    // Crisp right selector button well
    drawHardpixelRectBevel(ctx, sx + sw - 16.0, sy + 2.0, 14.0, std::max(6.0, sh - 4.0),
                           open ? enamel.base : 0xFF252B33u,
                           open ? enamel.hi : 0xFF4D5663u,
                           0xFF101318u, 0xFF090B0Eu, false);
    drawHardpixelText(ctx, 8.0f, "v", sx + sw - 9.0, sy + sh * 0.5, 10.0,
                      open ? enamel.inkOnBase : rt.colors.text, 1);
    return;
  }
  if (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios) {
    const double sx = snapBios(r.x);
    const double sy = snapBios(r.y);
    const double sw = std::max(8.0, snapBios(r.x + r.w) - sx);
    const double sh = std::max(8.0, snapBios(r.y + r.h) - sy);
    ctx.set_fill_style(col(open ? rt.colors.accent : 0xFF000000u));
    ctx.fill_rect(sx, sy, sw, sh);
    drawBiosRectOutline(ctx, sx, sy, sw, sh, (open || hovered) ? rt.colors.accent : rt.colors.border);
    const BLFont f = themes.makeMonoFont(9.8f, true);
    drawText(ctx, f, text, sx + 8.0, sy + sh * 0.5, sw - 22.0, open ? 0xFF000000u : rt.colors.lcdText, TextAlign::Left);
    drawText(ctx, f, "v", sx + sw - 10.0, sy + sh * 0.5, 12.0, open ? 0xFF000000u : rt.colors.accent, TextAlign::Center);
    return;
  }
  // Clean matte recessed selector slot (NEVER glossy OLED glass on Preset Picker / Revision Picker / dropdowns!)
  BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  g.add_stop(0.0, col(open ? 0xFF171C26u : (hovered ? 0xFF151922u : 0xFF0C0E14u)));
  g.add_stop(1.0, col(open ? 0xFF202633u : (hovered ? 0xFF1C212Bu : 0xFF131720u)));
  ctx.set_fill_style(g);
  ctx.fill_round_rect(r.x, r.y, r.w, r.h, 3.0);
  ctx.set_stroke_style(col(0x88000000u));
  ctx.set_stroke_width(0.9);
  ctx.stroke_line(r.x + 2.0, r.y + 0.8, r.right() - 2.0, r.y + 0.8);
  ctx.set_stroke_style(col(open || hovered ? ThemeEngine::withAlpha(ac, 185) : ThemeEngine::withAlpha(rt.colors.border, 145)));
  ctx.set_stroke_width(0.95);
  ctx.stroke_round_rect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, 3.0);

  const BLFont f = mono ? themes.makeMonoFont(10.2f, false) : themes.makeSansFont(10.6f, false, true);
  drawText(ctx, f, text, r.x + 9.0, r.cy(), r.w - 26.0, rt.colors.text, TextAlign::Left);
  drawIcon(ctx, IconKind::ChevDown, r.right() - 11.0, r.cy(), 8.5, open ? ac : rt.colors.dim);
}

void drawVuMeter(BLContext& ctx, const RectF& r, float peakL, float peakR, uint32_t accent) {
  const double gap = 2.0;
  const double colW = std::max(3.0, (r.w - gap) * 0.5);
  float peaks[2] = {std::clamp(peakL, 0.0f, 1.0f), std::clamp(peakR, 0.0f, 1.0f)};
  for (int i = 0; i < 2; ++i) {
    const double x = r.x + i * (colW + gap);
    ctx.set_fill_style(col(0xFF06080Cu));
    ctx.fill_round_rect(x, r.y, colW, r.h, 1.5);
    ctx.set_stroke_style(col(0x22FFFFFFu));
    ctx.set_stroke_width(0.6);
    ctx.stroke_round_rect(x + 0.3, r.y + 0.3, colW - 0.6, r.h - 0.6, 1.5);
    const double fillH = r.h * peaks[i];
    if (fillH > 0.5) {
      const uint32_t c = (peaks[i] > 0.88f) ? 0xFFEF4444u : (peaks[i] > 0.70f ? 0xFFF59E0Bu : accent);
      ctx.set_fill_style(col(c));
      ctx.fill_round_rect(x + 0.5, r.bottom() - fillH, std::max(1.0, colW - 1.0), fillH, 1.0);
    }
  }
}

void drawTooltip(BLContext& ctx,
                 const ThemeEngine& themes,
                 const ResolvedTheme& rt,
                 double anchorX,
                 double anchorY,
                 const std::string& title,
                 const std::string& detail) {
  if (title.empty() && detail.empty()) return;

  const BLFont tf = themes.makeSansFont(11.0f, true);
  const BLFont df = themes.makeSansFont(10.0f, false);
  const double tw = measureTextWidth(tf, title);
  const double dw = measureTextWidth(df, detail);
  const double boxW = std::clamp(std::max(tw, dw) + 22.0, 96.0, 440.0);
  const bool hasBoth = !title.empty() && !detail.empty();
  const double boxH = hasBoth ? 42.0 : 26.0;

  double bx = anchorX - boxW * 0.5;
  double by = anchorY - boxH - 10.0;
  if (by < 6.0) by = anchorY + 18.0;
  bx = std::clamp(bx, 6.0, kDesignW - boxW - 6.0);
  by = std::clamp(by, 6.0, kDesignH - boxH - 6.0);

  if (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate) {
    const EnamelRamp enamel = makeIndustrialEnamelRamp(rt.colors.accent);
    const double sx = snapPx(bx);
    const double sy = snapPx(by);
    ctx.set_fill_style(col(0xCC050709u));
    ctx.fill_rect(sx + 2.0, sy + 2.0, snapPx(boxW), snapPx(boxH));
    drawHardpixelRectBevel(ctx, sx, sy, snapPx(boxW), snapPx(boxH),
                           0xFF14181Eu, enamel.base, 0xFF0A0C0Fu, 0xFF07090Cu, true);
    if (hasBoth) {
      drawHardpixelText(ctx, 10.0f, title, sx + 10.0, sy + 13.0, boxW - 20.0, enamel.hi, 0);
      drawHardpixelText(ctx, 9.0f, detail, sx + 10.0, sy + 29.0, boxW - 20.0, rt.colors.text, 0);
    } else {
      const std::string& single = title.empty() ? detail : title;
      drawHardpixelText(ctx, 10.0f, single, sx + 10.0, sy + boxH * 0.5, boxW - 20.0, enamel.hi, 0);
    }
    return;
  }

  // Drop shadow
  ctx.set_fill_style(col(0x99000000u));
  ctx.fill_round_rect(bx + 2.0, by + 3.0, boxW, boxH, 5.0);

  // Calm matte bubble
  ctx.set_fill_style(col(0xF50A0E16u));
  ctx.fill_round_rect(bx, by, boxW, boxH, 5.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 185)));
  ctx.set_stroke_width(1.0);
  ctx.stroke_round_rect(bx + 0.5, by + 0.5, boxW - 1.0, boxH - 1.0, 5.0);

  if (hasBoth) {
    drawText(ctx, tf, title, bx + 10.0, by + 13.0, boxW - 20.0, 0xFFF8FAFCu, TextAlign::Left);
    drawText(ctx, df, detail, bx + 10.0, by + 29.0, boxW - 20.0, 0xFF94A3B8u, TextAlign::Left);
  } else {
    const std::string& single = title.empty() ? detail : title;
    drawText(ctx, tf, single, bx + 10.0, by + boxH * 0.5, boxW - 20.0, 0xFFF8FAFCu, TextAlign::Left);
  }
}

} // namespace VibeVolt::Ui
