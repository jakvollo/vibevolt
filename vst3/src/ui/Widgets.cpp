#include "Widgets.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui {

namespace {

constexpr double kPi = 3.14159265358979323846;

inline BLRgba32 col(uint32_t argb) noexcept {
  return BLRgba32(argb);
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

} // namespace

double measureTextWidth(const BLFont& font, const std::string& text) {
  if (text.empty() || !font.is_valid()) return 0.0;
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
  if (text.empty() || !font.is_valid()) return;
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
      const double b = s * 0.56;
      ctx.fill_round_rect(cx - b * 0.5, cy - b * 0.5, b, b, 1.8);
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
  }
}

void drawMicroGrain(BLContext& ctx, const RectF& r, float alpha) {
  if (alpha <= 0.001f || r.w <= 1.0 || r.h <= 1.0) return;
  static BLImage grainTile;
  static bool grainInit = false;
  if (!grainInit) {
    grainInit = true;
    constexpr int kS = 128;
    grainTile.create(kS, kS, BL_FORMAT_PRGB32);
    BLImageData data{};
    if (grainTile.make_mutable(&data) == BL_SUCCESS) {
      uint32_t rng = 0x9E3779B9u;
      for (int y = 0; y < kS; ++y) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
        for (int x = 0; x < kS; ++x) {
          rng = rng * 1664525u + 1013904223u;
          // Subtle fine brushed-metal / matte studio grain
          const uint32_t v = (rng >> 24) & 0xFFu;
          row[x] = 0xFF000000u | (v << 16) | (v << 8) | v;
        }
      }
    }
  }
  ctx.save();
  ctx.set_global_alpha(static_cast<double>(alpha));
  BLPattern pat(grainTile, BL_EXTEND_MODE_REPEAT);
  ctx.set_fill_style(pat);
  ctx.fill_rect(r.x, r.y, r.w, r.h);
  ctx.restore();
}

void drawMilledGroove(BLContext& ctx, double x0, double y, double x1) {
  ctx.set_stroke_style(col(0x8A000000u));
  ctx.set_stroke_width(1.0);
  ctx.stroke_line(x0, y, x1, y);
  ctx.set_stroke_style(col(0x12FFFFFFu));
  ctx.stroke_line(x0, y + 1.0, x1, y + 1.0);
}

void drawSectionCard(BLContext& ctx,
                     const ThemeEngine& themes,
                     const ResolvedTheme& rt,
                     const RectF& r,
                     const std::string& title,
                     uint32_t accentOverride) {
  const uint32_t accent = accentOverride ? accentOverride : rt.colors.accent;
  const double rad = std::clamp(static_cast<double>(rt.borderRadius), 2.0, 5.0);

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

void drawKnob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s) {
  const uint32_t accent = s.accent ? s.accent : rt.colors.accent;
  const double norm = std::clamp(s.norm, 0.0, 1.0);
  const bool active = s.dragging || s.hovered;

  // Deterministic geometry inside rect: knob top/center, pill + label cleanly below
  const bool isRing = (rt.knobStyle == KnobStyle::DualDeckRing);
  const double labelH = s.label.empty() ? 0.0 : 13.5;
  const double pillH = isRing ? 0.0 : 14.5;
  const double availKnobH = std::max(24.0, s.rect.h - labelH - pillH - 4.0);
  const double availKnobW = std::max(24.0, s.rect.w - 6.0);
  const double r = std::clamp(std::min(availKnobW, availKnobH) * 0.40, 10.0, 22.0);
  const double cx = s.rect.cx();
  const double cy = s.rect.y + r + 5.0;

  const double startA = 0.75 * kPi;
  const double sweepA = 1.50 * kPi;
  const double valA = startA + norm * sweepA;
  const double zeroA = s.bipolar ? (startA + 0.5 * sweepA) : startA;

  if (s.multiSelected) {
    ctx.set_stroke_style(col(0xCC38BDF8u));
    ctx.set_stroke_width(1.4);
    ctx.stroke_round_rect(s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0, 4.0);
  }

  if (!isRing) {
    const double trackR = r + 3.6;
    // Recessed channel / calibrated dial ticks
    if (rt.knobStyle == KnobStyle::ChickenHead || rt.knobStyle == KnobStyle::VintageFluted) {
      ctx.set_stroke_style(col(0x48FFFFFFu));
      ctx.set_stroke_width(1.0);
      for (int t = 0; t <= 10; ++t) {
        const double ta = startA + (sweepA * t) / 10.0;
        const double rIn = (t == 0 || t == 5 || t == 10) ? (trackR - 1.6) : (trackR - 0.5);
        ctx.stroke_line(cx + std::cos(ta) * rIn, cy + std::sin(ta) * rIn,
                        cx + std::cos(ta) * (trackR + 1.8), cy + std::sin(ta) * (trackR + 1.8));
      }
    } else {
      // Milled dark channel under value arc + subtle tick marks at min/mid/max
      drawArcStroke(ctx, cx, cy, trackR, startA, sweepA, 3.2, 0x9904060Au);
      drawArcStroke(ctx, cx, cy, trackR, startA, sweepA, 1.8, 0x1EFFFFFFu);
      ctx.set_stroke_style(col(0x38FFFFFFu));
      ctx.set_stroke_width(0.9);
      for (int t : {0, 5, 10}) {
        const double ta = startA + (sweepA * t) / 10.0;
        ctx.stroke_line(cx + std::cos(ta) * (trackR + 1.6), cy + std::sin(ta) * (trackR + 1.6),
                        cx + std::cos(ta) * (trackR + 3.1), cy + std::sin(ta) * (trackR + 3.1));
      }
    }

    // Bipolar center tick & focused active arc (with subtle optical halo when active)
    if (s.bipolar) {
      ctx.set_stroke_style(col(0x66FFFFFFu));
      ctx.set_stroke_width(1.1);
      ctx.stroke_line(cx + std::cos(zeroA) * (trackR - 1.8), cy + std::sin(zeroA) * (trackR - 1.8),
                      cx + std::cos(zeroA) * (trackR + 2.0), cy + std::sin(zeroA) * (trackR + 2.0));
      if (std::abs(valA - zeroA) > 0.02) {
        const double a0 = std::min(zeroA, valA);
        const double sw = std::abs(valA - zeroA);
        if (active) drawArcStroke(ctx, cx, cy, trackR, a0, sw, 4.4, ThemeEngine::withAlpha(accent, 55));
        drawArcStroke(ctx, cx, cy, trackR, a0, sw, 2.3, accent);
      }
    } else if (norm > 0.008) {
      if (active) drawArcStroke(ctx, cx, cy, trackR, startA, valA - startA, 4.4, ThemeEngine::withAlpha(accent, 55));
      drawArcStroke(ctx, cx, cy, trackR, startA, valA - startA, 2.3, accent);
    }

    // Modulation range arc (cyan)
    if (s.mod.active) {
      const double a0 = startA + s.mod.minNorm * sweepA;
      const double a1 = startA + s.mod.maxNorm * sweepA;
      drawArcStroke(ctx, cx, cy, trackR + 2.6, a0, std::max(0.03, a1 - a0), 1.8, 0xDD38BDF8u);
      const double curA = startA + s.mod.currentNorm * sweepA;
      ctx.set_fill_style(col(0xFF7DD3FCu));
      ctx.fill_circle(cx + std::cos(curA) * (trackR + 2.6), cy + std::sin(curA) * (trackR + 2.6), 2.1);
    }

    // Soft top-down directional cast shadow
    ctx.set_fill_style(col(0x52000000u));
    ctx.fill_circle(cx, cy + 3.2, r + 0.6);
    ctx.set_fill_style(col(0x8C000000u));
    ctx.fill_circle(cx, cy + 1.8, r);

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

      // Conical machined metallic crown (Serum / Diva / FabFilter sheen)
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

    // Recessed OLED/LCD value slot strictly below knob
    const double pillY = cy + r + 2.5;
    const double pillW = std::min(s.rect.w - 3.0, std::max(42.0, s.valueText.size() * 6.5 + 10.0));
    const double pillX = cx - pillW * 0.5;
    ctx.set_fill_style(col(0xCC06080Cu));
    ctx.fill_round_rect(pillX, pillY, pillW, pillH, 2.0);
    // Inset top shadow + subtle bottom catch light
    ctx.set_stroke_style(col(0xAA000000u));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(pillX + 2.0, pillY + 0.6, pillX + pillW - 2.0, pillY + 0.6);
    ctx.set_stroke_style(col(active ? accent : (s.mod.active ? 0xAA38BDF8u : 0x18FFFFFFu)));
    ctx.set_stroke_width(active ? 1.0 : 0.75);
    ctx.stroke_round_rect(pillX + 0.5, pillY + 0.5, pillW - 1.0, pillH - 1.0, 2.0);

    const BLFont vf = themes.makeMonoFont(9.4f, false);
    drawText(ctx, vf, s.valueText, cx, pillY + pillH * 0.5, pillW - 4.0,
             active ? 0xFFFFFFFFu : 0xFFC5CFD9u, TextAlign::Center);

    if (!s.label.empty()) {
      const BLFont lf = themes.makeSansFont(9.5f, true);
      drawText(ctx, lf, s.label, cx, pillY + pillH + 7.5, s.rect.w - 2.0,
               active ? accent : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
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
      const double a0 = startA + s.mod.minNorm * sweepA;
      const double a1 = startA + s.mod.maxNorm * sweepA;
      drawArcStroke(ctx, cx, dcy, ringR + 2.6, a0, std::max(0.03, a1 - a0), 1.8, 0xDD38BDF8u);
    }

    ctx.set_fill_style(col(0xFFFFFFFFu));
    ctx.fill_circle(cx + std::cos(valA) * ringR, dcy + std::sin(valA) * ringR, 2.2);

    const BLFont vf = themes.makeMonoFont(s.valueText.size() >= 6 ? 8.6f : 9.4f, true);
    drawText(ctx, vf, s.valueText, cx, dcy, ringR * 1.68, 0xFFF8FAFCu, TextAlign::Center);

    if (!s.label.empty()) {
      const BLFont lf = themes.makeSansFont(9.5f, true);
      drawText(ctx, lf, s.label, cx, dcy + ringR + 9.2, s.rect.w - 2.0,
               active ? accent : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
    }
  }
}

void drawFader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s) {
  const uint32_t accent = s.accent ? s.accent : rt.colors.accent;
  const double norm = std::clamp(s.norm, 0.0, 1.0);
  const bool active = s.dragging || s.hovered;

  if (s.multiSelected) {
    ctx.set_stroke_style(col(0xCC38BDF8u));
    ctx.set_stroke_width(1.4);
    ctx.stroke_round_rect(s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0, 4.0);
  }

  if (s.vertical) {
    // STRICT 3-ZONE NON-OVERLAPPING GEOMETRY:
    // [valueTop 14.5px] -> [trackZone with capH/2 safety margin] -> [labelBot 15px]
    const double valZoneH = s.showValueAbove ? 14.5 : 0.0;
    const double lblZoneH = (s.showLabelBelow && !s.label.empty()) ? 15.0 : 0.0;
    const bool isConsole = (rt.faderStyle == FaderStyle::VintageConsole);
    const bool isSegVu = (rt.faderStyle == FaderStyle::SegmentedVu);
    const double capW = std::min(s.rect.w - 4.0, isConsole ? 24.0 : (isSegVu ? 16.0 : (rt.faderStyle == FaderStyle::MatteBlock ? 22.0 : 18.0)));
    const double capH = isConsole ? 13.0 : (isSegVu ? 5.0 : (rt.faderStyle == FaderStyle::MatteBlock ? 11.0 : 9.0));

    const double trackTop = s.rect.y + valZoneH + 3.0 + capH * 0.5;
    const double trackBot = s.rect.bottom() - lblZoneH - 3.0 - capH * 0.5;
    const double trackH = std::max(12.0, trackBot - trackTop);
    const double cx = s.rect.cx();
    const double thumbY = trackBot - norm * trackH;

    // 1. Value readout strictly above track
    if (s.showValueAbove && !s.valueText.empty()) {
      const BLFont vf = themes.makeMonoFont(9.4f, false);
      drawText(ctx, vf, s.valueText, cx, s.rect.y + 7.2, s.rect.w - 2.0,
               active ? 0xFFFFFFFFu : 0xFFC5CFD9u, TextAlign::Center);
    }

    // 2. Calibrated studio scale ticks along both sides
    const int nTicks = 8;
    for (int t = 0; t <= nTicks; ++t) {
      const bool major = (t == 0 || t == nTicks / 2 || t == nTicks);
      ctx.set_stroke_style(col(major ? 0x42FFFFFFu : 0x20FFFFFFu));
      ctx.set_stroke_width(major ? 1.0 : 0.75);
      const double ty = trackTop + (trackH * t) / static_cast<double>(nTicks);
      const double tickLen = major ? 5.5 : 3.0;
      const double innerOff = 5.2;
      ctx.stroke_line(cx - innerOff - tickLen, ty, cx - innerOff, ty);
      ctx.stroke_line(cx + innerOff, ty, cx + innerOff + tickLen, ty);
    }

    if (isSegVu) {
      // Discrete LED Ladder Fader Bar
      const int segs = 12;
      const double segGap = 1.6;
      const double segH = std::max(1.5, (trackH - segGap * (segs - 1)) / segs);
      for (int k = 0; k < segs; ++k) {
        const double frac = static_cast<double>(k + 1) / static_cast<double>(segs);
        const double sy = trackBot - (k + 1) * segH - k * segGap;
        const bool lit = (norm >= frac - 0.04);
        const uint32_t segCol = (k >= 10) ? rt.colors.accent2 : accent;
        ctx.set_fill_style(col(lit ? ThemeEngine::withAlpha(segCol, 235) : 0x20FFFFFFu));
        ctx.fill_round_rect(cx - 5.5, sy, 11.0, segH, 1.0);
      }
    } else {
      // Deep milled recessed fader trough (outer bevel + dark interior + inset shadow)
      ctx.set_fill_style(col(0xFF040508u));
      ctx.fill_round_rect(cx - 2.8, trackTop - 2.5, 5.6, trackH + 5.0, 2.2);
      ctx.set_stroke_style(col(0xAA000000u));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(cx - 2.3, trackTop - 2.0, 4.6, trackH + 4.0, 1.8);
      // Subtle catch light on right/bottom rim of recessed slot
      ctx.set_stroke_style(col(0x18FFFFFFu));
      ctx.set_stroke_width(0.75);
      ctx.stroke_round_rect(cx - 3.0, trackTop - 2.5, 6.0, trackH + 5.0, 2.4);

      // Active signal fill bar inside trough
      if (norm > 0.005) {
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, rt.faderStyle == FaderStyle::LedBar ? 240 : 185)));
        ctx.fill_round_rect(cx - 1.5, thumbY, 3.0, trackBot - thumbY + 1.0, 1.2);
      }
    }

    // Modulation range bar
    if (s.mod.active) {
      const double yHi = trackBot - s.mod.maxNorm * trackH;
      const double yLo = trackBot - s.mod.minNorm * trackH;
      ctx.set_fill_style(col(0xCC38BDF8u));
      ctx.fill_round_rect(cx + 4.4, yHi, 2.2, std::max(2.0, yLo - yHi), 1.0);
    }

    // Sculpted 2.5D Fader cap
    const double capX = cx - capW * 0.5;
    const double capY = thumbY - capH * 0.5;

    if (isConsole) {
      // Classic mixing-console sculpted concave dual-ridge fader cap
      ctx.set_fill_style(col(0xAA000000u));
      ctx.fill_round_rect(capX, capY + 2.4, capW, capH, 2.2);
      BLGradient cGrad(BLLinearGradientValues(capX, capY, capX, capY + capH));
      cGrad.add_stop(0.0, col(active ? 0xFF4B5361u : 0xFF3A414Du));
      cGrad.add_stop(0.28, col(0xFF14171Eu));
      cGrad.add_stop(0.72, col(0xFF12151Bu));
      cGrad.add_stop(1.0, col(active ? 0xFF454D5Au : 0xFF2D333Eu));
      ctx.set_fill_style(cGrad);
      ctx.fill_round_rect(capX, capY, capW, capH, 2.0);
      // Top specular edge
      ctx.set_stroke_style(col(0x36FFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_line(capX + 2.0, capY + 0.8, capX + capW - 2.0, capY + 0.8);
      ctx.set_stroke_style(col(active ? accent : 0x44FFFFFFu));
      ctx.set_stroke_width(active ? 1.2 : 0.85);
      ctx.stroke_round_rect(capX + 0.5, capY + 0.5, capW - 1.0, capH - 1.0, 2.0);
      // Ivory console pointer line
      ctx.set_fill_style(col(active ? accent : 0xFFF8FAFCu));
      ctx.fill_rect(capX + 2.0, thumbY - 0.9, capW - 4.0, 1.8);
    } else if (isSegVu) {
      // Ultra-slim glowing hairline slider handle
      ctx.set_fill_style(col(0x88000000u));
      ctx.fill_round_rect(capX, capY + 1.4, capW, capH, 2.0);
      ctx.set_fill_style(col(active ? 0xFFFFFFFFu : accent));
      ctx.fill_round_rect(capX, capY, capW, capH, 2.0);
      ctx.set_fill_style(col(0xFF090C11u));
      ctx.fill_rect(capX + 2.5, thumbY - 0.6, capW - 5.0, 1.2);
    } else {
      // Pro-VST sculpted concave anodized cap with cast shadow + specular top lip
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

      // Top 1px specular catch-light
      ctx.set_stroke_style(col(0x32FFFFFFu));
      ctx.set_stroke_width(0.8);
      ctx.stroke_line(capX + 2.0, capY + 1.0, capX + capW - 2.0, capY + 1.0);

      // Colored precision rim border
      const uint32_t rimCol = active ? ThemeEngine::brighten(accent, 1.22f)
                                     : (s.mod.active ? 0xFF38BDF8u : ThemeEngine::withAlpha(accent, 195));
      ctx.set_stroke_style(col(rimCol));
      ctx.set_stroke_width(active ? rt.faderRimWidth + 0.25 : std::max(1.0f, rt.faderRimWidth - 0.2f));
      ctx.stroke_round_rect(capX + 0.5, capY + 0.5, capW - 1.0, capH - 1.0, 2.0);

      // Center indicator hairline across concave grip
      ctx.set_fill_style(col(active ? 0xFFFFFFFFu : 0xFFE6ECF4u));
      ctx.fill_round_rect(capX + 3.0, thumbY - 0.8, capW - 6.0, 1.6, 0.75);
    }

    // 3. Label strictly below track
    if (s.showLabelBelow && !s.label.empty()) {
      const BLFont lf = themes.makeSansFont(9.4f, true);
      drawText(ctx, lf, s.label, cx, s.rect.bottom() - 7.2, s.rect.w - 1.0,
               active ? accent : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
    }
  } else {
    // Horizontal 2.5D Milled Fader
    const double capW = 12.0;
    const double capH = std::min(s.rect.h - 2.0, 13.0);
    const double cy = s.rect.cy();
    const double x0 = s.rect.x + capW * 0.5 + 1.0;
    const double x1 = s.rect.right() - capW * 0.5 - 1.0;
    const double span = std::max(8.0, x1 - x0);
    const double thumbX = x0 + norm * span;

    // Recessed trough
    ctx.set_fill_style(col(0xFF05070Au));
    ctx.fill_round_rect(x0 - 2.0, cy - 2.6, span + 4.0, 5.2, 2.4);
    ctx.set_stroke_style(col(0x20FFFFFFu));
    ctx.set_stroke_width(0.75);
    ctx.stroke_round_rect(x0 - 2.0, cy - 2.6, span + 4.0, 5.2, 2.4);

    // Active fill
    if (norm > 0.005) {
      ctx.set_fill_style(col(accent));
      ctx.fill_round_rect(x0 - 1.5, cy - 1.8, (thumbX - x0) + 1.5, 3.6, 1.8);
    }

    // Sculpted 2.5D thumb
    const double cx0 = thumbX - capW * 0.5;
    const double cy0 = cy - capH * 0.5;
    ctx.set_fill_style(col(0x88000000u));
    ctx.fill_round_rect(cx0, cy0 + 1.4, capW, capH, 2.0);
    BLGradient tg(BLLinearGradientValues(cx0, cy0, cx0, cy0 + capH));
    tg.add_stop(0.0, col(0xFF333944u));
    tg.add_stop(1.0, col(0xFF171B22u));
    ctx.set_fill_style(tg);
    ctx.fill_round_rect(cx0, cy0, capW, capH, 2.0);
    ctx.set_stroke_style(col(active ? 0xFFFFFFFFu : accent));
    ctx.set_stroke_width(1.2);
    ctx.stroke_round_rect(cx0 + 0.5, cy0 + 0.5, capW - 1.0, capH - 1.0, 2.0);
    ctx.set_fill_style(col(0xFFE6ECF4u));
    ctx.fill_rect(thumbX - 0.6, cy0 + 2.5, 1.2, capH - 5.0);
  }
}

void drawSwitch(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s) {
  const uint32_t activeCol = s.activeColor ? s.activeColor : rt.colors.accent;
  const double lblH = s.label.empty() ? 0.0 : 14.0;
  const double btnH = std::min(22.0, std::max(16.0, s.rect.h - lblH - 2.0));
  const size_t maxChars = std::max(s.onText.size(), s.offText.size());
  const double desiredW = std::max(54.0, static_cast<double>(maxChars) * 7.8 + (s.ledStyle ? 26.0 : 16.0));
  const double btnW = std::min(s.rect.w - 4.0, desiredW);
  const RectF b{s.rect.cx() - btnW * 0.5, s.rect.y + 2.0, btnW, btnH};

  // Contact drop shadow
  ctx.set_fill_style(col(0x66000000u));
  ctx.fill_round_rect(b.x, b.y + 1.4, b.w, b.h, 3.0);

  if (s.on) {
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
  } else {
    BLGradient g(BLLinearGradientValues(b.x, b.y, b.x, b.bottom()));
    g.add_stop(0.0, col(s.hovered ? 0xFF282E3Au : 0xFF1E232Cu));
    g.add_stop(1.0, col(s.hovered ? 0xFF1D222Bu : 0xFF13161Du));
    ctx.set_fill_style(g);
    ctx.fill_round_rect(b.x, b.y, b.w, b.h, 3.0);
    ctx.set_stroke_style(col(0x1CFFFFFFu));
    ctx.set_stroke_width(0.8);
    ctx.stroke_line(b.x + 2.5, b.y + 0.9, b.right() - 2.5, b.y + 0.9);
    ctx.set_stroke_style(col(s.hovered ? ThemeEngine::withAlpha(activeCol, 175) : ThemeEngine::withAlpha(rt.colors.border, 175)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(b.x + 0.5, b.y + 0.5, b.w - 1.0, b.h - 1.0, 3.0);
  }

  double textCenterX = b.cx();
  double textMaxW = b.w - 10.0;
  if (s.ledStyle && b.w >= 42.0) {
    const double ledX = b.x + 9.0;
    if (s.on) {
      ctx.set_fill_style(col(0x66FFFFFFu));
      ctx.fill_circle(ledX, b.cy(), 3.6);
      ctx.set_fill_style(col(0xFFFFFFFFu));
      ctx.fill_circle(ledX, b.cy(), 2.1);
    } else {
      ctx.set_fill_style(col(0xFF0B0D12u));
      ctx.fill_circle(ledX, b.cy(), 2.6);
      ctx.set_fill_style(col(0xFF3E4756u));
      ctx.fill_circle(ledX, b.cy(), 1.8);
    }
    textCenterX = b.x + 15.0 + (b.w - 19.0) * 0.5;
    textMaxW = b.w - 20.0;
  }

  const BLFont f = themes.makeSansFont(9.6f, true);
  drawText(ctx, f, s.on ? s.onText : s.offText, textCenterX, b.cy(), textMaxW,
           s.on ? 0xFF0A0D12u : rt.colors.dim, TextAlign::Center);

  if (!s.label.empty()) {
    const BLFont lf = themes.makeSansFont(9.4f, true);
    drawText(ctx, lf, s.label, s.rect.cx(), b.bottom() + 7.5, s.rect.w - 2.0,
             s.hovered ? activeCol : ThemeEngine::blendColor(rt.colors.text, rt.colors.dim, 0.24f), TextAlign::Center);
  }
}

void drawSelector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s) {
  const uint32_t accent = s.accent ? s.accent : rt.colors.accent;
  const int n = static_cast<int>(s.options.size());
  if (n <= 0) return;

  const double lblH = s.label.empty() ? 0.0 : 13.5;
  RectF box{s.rect.x + 1.0, s.rect.y + lblH, s.rect.w - 2.0, std::max(16.0, s.rect.h - lblH)};

  if (!s.label.empty()) {
    const BLFont lf = themes.makeSansFont(9.3f, true);
    drawText(ctx, lf, s.label, s.rect.cx(), s.rect.y + 6.5, s.rect.w - 2.0, rt.colors.dim, TextAlign::Center);
  }

  // Deep recessed selector well
  ctx.set_fill_style(col(0xFF080A0Fu));
  ctx.fill_round_rect(box.x, box.y, box.w, box.h, 3.0);
  // Top inset shadow + bottom rim
  ctx.set_stroke_style(col(0xAA000000u));
  ctx.set_stroke_width(1.0);
  ctx.stroke_line(box.x + 2.0, box.y + 0.8, box.right() - 2.0, box.y + 0.8);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 155)));
  ctx.set_stroke_width(1.0);
  ctx.stroke_round_rect(box.x + 0.5, box.y + 0.5, box.w - 1.0, box.h - 1.0, 3.0);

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
    const bool sel = (i == s.selectedIndex);
    const bool hov = (i == s.hoveredIndex);
    if (sel) {
      BLGradient sg(BLLinearGradientValues(cell.x, cell.y, cell.x, cell.bottom()));
      sg.add_stop(0.0, col(ThemeEngine::brighten(accent, 1.12f)));
      sg.add_stop(1.0, col(ThemeEngine::brighten(accent, 0.85f)));
      ctx.set_fill_style(sg);
      ctx.fill_round_rect(cell.x + 0.5, cell.y + 0.5, cell.w - 1.0, cell.h - 1.0, 2.0);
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
  // Recessed LCD-style selector slot
  BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  g.add_stop(0.0, col(open ? 0xFF171C26u : (hovered ? 0xFF151922u : 0xFF0B0D13u)));
  g.add_stop(1.0, col(open ? 0xFF202633u : (hovered ? 0xFF1C212Bu : 0xFF13161Fu)));
  ctx.set_fill_style(g);
  ctx.fill_round_rect(r.x, r.y, r.w, r.h, 3.0);
  ctx.set_stroke_style(col(0x99000000u));
  ctx.set_stroke_width(0.9);
  ctx.stroke_line(r.x + 2.0, r.y + 0.8, r.right() - 2.0, r.y + 0.8);
  ctx.set_stroke_style(col(open || hovered ? ThemeEngine::withAlpha(ac, 200) : ThemeEngine::withAlpha(rt.colors.border, 170)));
  ctx.set_stroke_width(1.0);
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
