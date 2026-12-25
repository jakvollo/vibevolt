#pragma once
// Orbit: deep-space instrument bay. Parameter faders are hovering saucers whose tractor beam
// shows the value, level faders are rockets riding their exhaust, envelope
// stages are solar-sail probes, performance wheels are reactor cores, horizontal faders are plasma
// conduits, and knobs are planets with a satellite on a graduated orbit.
// Pure vector drawing, so it stays sharp at every window scale.
#include "Widgets.h"
#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui::Orbit {
constexpr uint32_t ink = 0xffdfe4f2u, dim = 0xff8a93b0u, steel = 0xff3a4362u, voidCol = 0xff05060cu;
constexpr double pi = 3.14159265358979323846;

inline uint32_t alpha(uint32_t c, int a) { return ThemeEngine::withAlpha(c, static_cast<uint8_t>(std::clamp(a, 0, 255))); }
inline uint32_t tint(uint32_t c, float t) { return ThemeEngine::blendColor(c, 0xffffffffu, t); }
inline uint32_t shade(uint32_t c, float t) { return ThemeEngine::blendColor(c, voidCol, t); }

// Stable pseudo random 0..1, so stars and hull details never flicker between frames.
inline double noise(int i) {
  unsigned x = static_cast<unsigned>(i) * 2654435761u;
  x ^= x >> 13; x *= 1274126177u;
  return static_cast<double>(x ^ (x >> 16)) / 4294967295.0;
}

inline BLGradient vertical(double y0, double y1, uint32_t top, uint32_t bottom) {
  BLGradient g(BLLinearGradientValues(0, y0, 0, y1));
  g.add_stop(0.0, BLRgba32(top));
  g.add_stop(1.0, BLRgba32(bottom));
  return g;
}

inline BLGradient glow(double cx, double cy, double r, uint32_t color, int a) {
  BLGradient g(BLRadialGradientValues(cx, cy, cx, cy, r));
  g.add_stop(0.0, BLRgba32(alpha(color, a)));
  g.add_stop(0.45, BLRgba32(alpha(color, a * 2 / 5)));
  g.add_stop(1.0, BLRgba32(alpha(color, 0)));
  return g;
}

inline void line(BLContext& ctx, double x0, double y0, double x1, double y1, uint32_t c, double w = 1.0) {
  ctx.set_stroke_width(w);
  ctx.stroke_line(x0, y0, x1, y1, BLRgba32(c));
}

inline void arc(BLContext& ctx, double cx, double cy, double r, double start, double sweep, double width, uint32_t color) {
  if (sweep <= 0.001 || r <= 0.0) return;
  BLPath p;
  p.arc_to(cx, cy, r, r, start, sweep, true);
  ctx.set_stroke_width(width);
  ctx.set_stroke_caps(BL_STROKE_CAP_BUTT);
  ctx.stroke_path(p, BLRgba32(color));
}

inline void stars(BLContext& ctx, const RectF& r, int seed, int count, int maxAlpha) {
  for (int i = 0; i < count; ++i) {
    const double x = r.x + noise(seed + i * 3) * r.w, y = r.y + noise(seed + i * 3 + 1) * r.h;
    const double b = noise(seed + i * 3 + 2);
    ctx.fill_circle(x, y, b > 0.93 ? 1.1 : 0.6, BLRgba32(alpha(0xffc9d4ffu, static_cast<int>(20 + b * (maxAlpha - 20)))));
  }
}

// Whole-window backdrop: two faint nebulae, a star field and wide orbital traces.
inline void backdrop(BLContext& ctx, double w, double h, uint32_t accent) {
  ctx.fill_rect(0, 0, w, h, vertical(0, h, 0xff070912u, 0xff03040au));
  ctx.fill_rect(0, 0, w, h, glow(w * 0.12, h * 0.05, w * 0.45, accent, 30));
  ctx.fill_rect(0, 0, w, h, glow(w * 0.92, h * 0.82, w * 0.38, 0xff5b6cffu, 22));
  stars(ctx, {0, 0, w, h}, 7, 240, 120);
  ctx.set_stroke_width(1.0);
  for (double rr : {260.0, 430.0, 640.0, 900.0}) ctx.stroke_circle(w * 1.04, -h * 0.12, rr, BLRgba32(alpha(accent, 18)));
}

// Small ringed planet used as the header mark.
inline void emblem(BLContext& ctx, double cx, double cy, uint32_t accent) {
  ctx.fill_circle(cx, cy, 6.5, glow(cx, cy, 6.5, accent, 110));
  ctx.fill_circle(cx, cy, 2.7, vertical(cy - 2.7, cy + 2.7, tint(accent, 0.35f), shade(accent, 0.45f)));
  ctx.save();
  ctx.translate(cx, cy);
  ctx.rotate(-0.42);
  ctx.set_stroke_width(0.8);
  ctx.stroke_ellipse(BLEllipse(0, 0, 5.6, 1.7), BLRgba32(alpha(ink, 170)));
  ctx.restore();
}

inline double spacedText(BLContext& ctx, const BLFont& f, const std::string& s, double x, double y, double maxW,
                         uint32_t color, double gap) {
  std::vector<std::string> glyphs;
  for (size_t i = 0; i < s.size();) {
    size_t n = 1;
    while (i + n < s.size() && (static_cast<unsigned char>(s[i + n]) & 0xc0) == 0x80) ++n;
    glyphs.push_back(s.substr(i, n));
    i += n;
  }
  double natural = 0.0;
  for (const auto& g : glyphs) natural += g == " " ? 4.0 : measureTextWidth(f, g);
  const double count = static_cast<double>(std::max<size_t>(1, glyphs.size()));
  gap = std::clamp((maxW - natural) / count, 0.0, gap);
  if (natural > maxW) {
    drawText(ctx, f, s, x, y, maxW, color, TextAlign::Left);
    return maxW;
  }
  double pen = x;
  for (const auto& g : glyphs) {
    const double gw = g == " " ? 4.0 : measureTextWidth(f, g);
    if (g != " ") drawText(ctx, f, g, pen, y, gw + 3.0, color, TextAlign::Left);
    pen += gw + gap;
  }
  return pen - x;
}

// Palette for the "light" side of the faceplate switch: a pale slate hull that white legends still read on.
template <class Colors> inline void lightHull(Colors& c) {
  c.panel = 0xff3f4966u;
  c.sectionBg = 0xff4b5677u;
  c.border = 0xff94a1c4u;
  c.text = 0xfff4f7ffu;
  c.dim = 0xffd0d8f0u;
}

inline void panel(BLContext& ctx, const ThemeEngine& themes, const RectF& r, const std::string& title, uint32_t accent,
                  uint32_t hull = 0) {
  ctx.save();
  const BLRoundRect body(r.x, r.y, r.w, r.h, 9.0);
  const bool pale = ((hull >> 8) & 0xffu) > 0x40u; // green channel of the section colour
  ctx.fill_round_rect(body, vertical(r.y, r.bottom(), pale ? tint(hull, 0.07f) : 0xee0d1122u,
                                     pale ? shade(hull, 0.2f) : 0xee080a15u));
  ctx.save();
  ctx.clip_to_rect(BLRect(r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0));
  const int seed = static_cast<int>(r.x * 7.0 + r.y * 13.0);
  ctx.fill_rect(r.x, r.y, r.w, r.h, glow(r.x + r.w * 0.85, r.y, std::max(r.w, r.h) * 0.7, accent, 20));
  stars(ctx, r, seed, std::clamp(static_cast<int>(r.w * r.h / 2600.0), 3, 46), 80);
  // Orbital traces leaving the top right corner, with a tiny body on one of them.
  ctx.set_stroke_width(0.8);
  const double ox = r.right() + 26.0, oy = r.y - 30.0, base = std::clamp(std::min(r.w, r.h) * 0.62, 60.0, 190.0);
  for (int k = 0; k < 3; ++k) ctx.stroke_circle(ox, oy, base + k * 26.0, BLRgba32(alpha(accent, 26 - k * 6)));
  const double pa = pi * 0.70 + noise(seed) * 0.18;
  ctx.fill_circle(ox + std::cos(pa) * base, oy + std::sin(pa) * base, 1.8, BLRgba32(alpha(tint(accent, 0.4f), 150)));
  ctx.restore();

  ctx.set_stroke_width(1.0);
  ctx.stroke_round_rect(BLRoundRect(r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0, 9.0), BLRgba32(0x55515c85u));
  // Docking brackets on the corners.
  const double a = 11.0;
  const uint32_t br = alpha(tint(accent, 0.15f), 170);
  line(ctx, r.x + 0.5, r.y + 9.0, r.x + 0.5, r.y + 9.0 + a, br, 1.4);
  line(ctx, r.right() - 0.5, r.y + 9.0, r.right() - 0.5, r.y + 9.0 + a, br, 1.4);
  line(ctx, r.x + 0.5, r.bottom() - 9.0 - a, r.x + 0.5, r.bottom() - 9.0, br, 1.4);
  line(ctx, r.right() - 0.5, r.bottom() - 9.0 - a, r.right() - 0.5, r.bottom() - 9.0, br, 1.4);
  // Graduation along the lower edge.
  for (int i = 0; r.x + 18.0 + i * 6.0 < r.right() - 18.0 && i < 26; ++i)
    line(ctx, r.x + 18.0 + i * 6.0, r.bottom() - 1.0, r.x + 18.0 + i * 6.0, r.bottom() - (i % 5 == 0 ? 5.0 : 3.0), alpha(dim, 55));

  if (!title.empty() && r.w > 38.0) {
    const bool roomy = r.w > 90.0;
    const double tx = r.x + (roomy ? 22.0 : 7.0);
    if (roomy) emblem(ctx, r.x + 11.0, r.y + 11.5, accent);
    const double used = spacedText(ctx, themes.makeSansFont(9.6f, true), title, tx, r.y + 11.5, r.right() - tx - 8.0, ink, 2.2);
    const double lx = tx + used + 8.0;
    if (lx < r.right() - 30.0) {
      BLGradient g(BLLinearGradientValues(lx, 0, r.right() - 10.0, 0));
      g.add_stop(0.0, BLRgba32(alpha(accent, 170)));
      g.add_stop(1.0, BLRgba32(alpha(accent, 0)));
      ctx.fill_rect(lx, r.y + 11.5, r.right() - 10.0 - lx, 1.0, g);
      for (int k = 0; k < 3; ++k) ctx.fill_rect(r.right() - 24.0 + k * 5.0, r.y + 6.0, 2.0, 3.0, BLRgba32(alpha(dim, 120 - k * 35)));
    }
  }
  ctx.restore();
}

inline void knob(BLContext& ctx, const ThemeEngine& themes, const KnobDrawSpec& s, uint32_t accent) {
  const double norm = std::clamp(s.norm, 0.0, 1.0);
  const bool hot = s.hovered || s.dragging;
  const double labelH = s.label.empty() ? 0.0 : 13.5;
  const double availH = std::max(18.0, s.rect.h - labelH - 14.5 - 8.0);
  const double r = std::clamp(std::min((s.rect.w - 12.0) * 0.43, availH * 0.44), 8.5, 23.0);
  const double cx = s.rect.cx(), cy = s.rect.y + r + 7.0;
  const double a0 = 0.75 * pi, sweep = 1.5 * pi, va = a0 + norm * sweep;
  const double zero = s.bipolar ? a0 + sweep * 0.5 : a0;
  const uint32_t flare = tint(accent, 0.45f);
  const bool big = r >= 15.0;
  ctx.save();

  // Graduated orbit.
  const double orbit = r + 3.2;
  arc(ctx, cx, cy, orbit, a0, sweep, 1.0, alpha(dim, 70));
  const int ticks = big ? 30 : 18;
  for (int i = 0; i <= ticks; ++i) {
    const double t = a0 + sweep * i / ticks, len = (i % (ticks / 6) == 0) ? 3.4 : 1.6;
    const double f = static_cast<double>(i) / ticks;
    const double nz = s.bipolar ? 0.5 : 0.0;
    const bool lit = f >= std::min(norm, nz) - 1e-6 && f <= std::max(norm, nz) + 1e-6;
    line(ctx, cx + std::cos(t) * (orbit + 0.6), cy + std::sin(t) * (orbit + 0.6), cx + std::cos(t) * (orbit + 0.6 + len),
         cy + std::sin(t) * (orbit + 0.6 + len), lit ? alpha(accent, 230) : alpha(dim, 80), 0.9);
  }
  const double lo = std::min(va, zero), span = std::abs(va - zero);
  arc(ctx, cx, cy, orbit, lo, span, 5.0, alpha(accent, hot ? 75 : 40));
  arc(ctx, cx, cy, orbit, lo, span, 1.7, accent);
  if (s.mod.active) {
    const double a = std::clamp(s.mod.minNorm, 0.0, 1.0), b = std::clamp(s.mod.maxNorm, 0.0, 1.0);
    arc(ctx, cx, cy, orbit + 5.4, a0 + std::min(a, b) * sweep, std::abs(b - a) * sweep, 1.5, flare);
  }

  // Planet: lit from the upper left, thin atmosphere on the rim.
  const double p = r * 0.80;
  ctx.fill_circle(cx, cy, p + 4.0, glow(cx, cy, p + 4.0, accent, hot ? 120 : 70));
  BLGradient globe(BLRadialGradientValues(cx - p * 0.38, cy - p * 0.42, cx - p * 0.38, cy - p * 0.42, p * 1.55));
  globe.add_stop(0.0, BLRgba32(hot ? 0xff4a5578u : 0xff39425fu));
  globe.add_stop(0.42, BLRgba32(0xff171c30u));
  globe.add_stop(1.0, BLRgba32(0xff070912u));
  ctx.fill_circle(cx, cy, p, globe);
  // Surface: latitude bands and craters, clipped by their own geometry.
  for (int k = -1; k <= 1; ++k) {
    const double yy = k * p * 0.42, half = std::sqrt(std::max(0.0, p * p - yy * yy)) - 0.8;
    BLPath band;
    band.move_to(cx - half, cy + yy);
    band.quad_to(cx, cy + yy + p * 0.20, cx + half, cy + yy);
    ctx.set_stroke_width(0.7);
    ctx.stroke_path(band, BLRgba32(alpha(accent, 34)));
  }
  if (big) {
    const int seed = static_cast<int>(s.rect.x * 3.0 + s.rect.y * 11.0);
    for (int k = 0; k < 3; ++k) {
      const double ang = noise(seed + k) * 2.0 * pi, d = p * (0.25 + noise(seed + k + 9) * 0.45), cr = 1.0 + noise(seed + k + 17) * 1.4;
      ctx.fill_circle(cx + std::cos(ang) * d, cy + std::sin(ang) * d, cr, BLRgba32(0x50000000u));
      arc(ctx, cx + std::cos(ang) * d, cy + std::sin(ang) * d, cr, 0.1, pi * 0.9, 0.6, 0x30ffffffu);
    }
  }
  arc(ctx, cx, cy, p - 0.5, pi * 0.92, pi * 0.76, 1.1, alpha(flare, 190));
  arc(ctx, cx, cy, p - 0.5, -pi * 0.08, pi * 0.76, 0.9, alpha(accent, 90));
  ctx.set_stroke_width(0.8);
  ctx.stroke_circle(cx, cy, p, BLRgba32(alpha(accent, 80)));

  // Heading index on the planet.
  const double c = std::cos(va), sn = std::sin(va);
  line(ctx, cx + c * p * 0.34, cy + sn * p * 0.34, cx + c * p * 0.90, cy + sn * p * 0.90, hot ? 0xffffffffu : ink,
       std::max(1.4, r * 0.085));
  ctx.fill_circle(cx, cy, std::max(1.0, r * 0.075), BLRgba32(alpha(accent, 200)));

  // Satellite: a hull with two solar wings, turned along the orbit.
  const double sx = cx + c * orbit, sy = cy + sn * orbit;
  ctx.fill_circle(sx, sy, 7.5, glow(sx, sy, 7.5, accent, hot ? 210 : 140));
  ctx.save();
  ctx.translate(sx, sy);
  ctx.rotate(va);
  const double k = big ? 1.0 : 0.75;
  ctx.fill_rect(-1.1 * k, -5.6 * k, 2.2 * k, 3.4 * k, BLRgba32(flare));
  ctx.fill_rect(-1.1 * k, 2.2 * k, 2.2 * k, 3.4 * k, BLRgba32(flare));
  line(ctx, 0, -5.6 * k, 0, 5.6 * k, ink, 0.6);
  ctx.fill_round_rect(BLRoundRect(-2.2 * k, -2.0 * k, 4.4 * k, 4.0 * k, 1.2), BLRgba32(0xffe8ecf8u));
  ctx.restore();

  if (s.multiSelected) {
    ctx.set_stroke_width(1.2);
    ctx.stroke_round_rect(BLRoundRect(s.rect.x + 1.0, s.rect.y + 1.0, s.rect.w - 2.0, s.rect.h - 2.0, 6.0), BLRgba32(0xff38bdf8u));
  }

  const double py = cy + r + 5.0;
  if (!s.valueText.empty()) {
    const BLFont vf = themes.makeMonoFont(9.0f, true);
    const double vw = std::min(s.rect.w - 4.0, std::max(34.0, measureTextWidth(vf, s.valueText) + 10.0));
    const uint32_t br = alpha(accent, hot ? 230 : 90);
    // Readout framed by two brackets.
    for (double side : {-1.0, 1.0}) {
      const double bx = cx + side * vw * 0.5;
      line(ctx, bx, py + 2.0, bx, py + 11.0, br);
      line(ctx, bx, py + 2.0, bx - side * 3.0, py + 2.0, br);
      line(ctx, bx, py + 11.0, bx - side * 3.0, py + 11.0, br);
    }
    drawText(ctx, vf, s.valueText, cx, py + 6.5, vw - 3.0, hot ? 0xffffffffu : flare, TextAlign::Center);
  }
  drawText(ctx, themes.makeSansFont(9.4f, true), s.label, cx, std::min(s.rect.bottom() - 6.0, py + 20.5),
           s.rect.w - 2.0, hot ? 0xffffffffu : ink, TextAlign::Center);
  ctx.restore();
}

// Hovering saucer centred on (cx, cy): dark plated hull, smoked canopy, running lights.
inline void saucer(BLContext& ctx, double cx, double cy, double w, bool hot, bool lit, uint32_t accent) {
  const double a = w * 0.5;
  const uint32_t flare = tint(accent, 0.55f);
  ctx.fill_ellipse(BLEllipse(cx, cy + w * 0.06, a * 1.25, w * 0.30), glow(cx, cy + w * 0.06, a * 1.25, accent, hot ? 130 : 70));

  // Canopy.
  BLPath dome;
  const double dr = w * 0.20, dh = w * 0.21, base = cy - w * 0.07;
  dome.move_to(cx - dr, base);
  dome.cubic_to(cx - dr, base - dh, cx + dr, base - dh, cx + dr, base);
  dome.close();
  ctx.fill_path(dome, vertical(base - dh, base, 0xffaeb9d6u, 0xff1b2138u));
  ctx.set_stroke_width(0.7);
  ctx.stroke_path(dome, BLRgba32(alpha(flare, 200)));
  line(ctx, cx - dr * 0.45, base - dh * 0.55, cx - dr * 0.10, base - dh * 0.70, 0xccffffffu, 0.8);
  // Antenna.
  line(ctx, cx, base - dh * 0.76, cx, base - dh * 1.30, alpha(ink, 190), 0.7);
  ctx.fill_circle(cx, base - dh * 1.34, 0.9, BLRgba32(flare));

  // Belly, then the plated upper hull that overlaps it.
  BLPath belly;
  belly.move_to(cx - a * 0.86, cy);
  belly.cubic_to(cx - a * 0.55, cy + w * 0.19, cx + a * 0.55, cy + w * 0.19, cx + a * 0.86, cy);
  belly.close();
  ctx.fill_path(belly, vertical(cy, cy + w * 0.15, 0xff333b58u, 0xff0b0d18u));
  BLPath hull;
  hull.move_to(cx - a, cy);
  hull.cubic_to(cx - a * 0.60, cy - w * 0.13, cx - a * 0.35, cy - w * 0.12, cx, cy - w * 0.12);
  hull.cubic_to(cx + a * 0.35, cy - w * 0.12, cx + a * 0.60, cy - w * 0.13, cx + a, cy);
  hull.cubic_to(cx + a * 0.55, cy + w * 0.075, cx - a * 0.55, cy + w * 0.075, cx - a, cy);
  hull.close();
  ctx.fill_path(hull, vertical(cy - w * 0.12, cy + w * 0.06, hot ? 0xffd5ddf2u : 0xffaab4d2u, 0xff333c5cu));
  ctx.set_stroke_width(0.7);
  ctx.stroke_path(hull, BLRgba32(0xee04050bu));
  line(ctx, cx - a * 0.88, cy - 0.3, cx + a * 0.88, cy - 0.3, alpha(0xffffffffu, 110), 0.6);
  for (double f : {-0.62, -0.30, 0.30, 0.62}) line(ctx, cx + a * f * 0.55, cy - w * 0.11, cx + a * f, cy + w * 0.035, 0x66050712u, 0.6);
  // Running lights along the rim.
  const int lights = w >= 24.0 ? 5 : 3;
  for (int i = 0; i < lights; ++i) {
    const double f = -0.72 + 1.44 * i / (lights - 1);
    const double ly = cy + w * 0.035 * (1.0 - f * f) + 0.6;
    ctx.fill_circle(cx + a * f, ly, 1.0, BLRgba32((i % 2 == 0 || hot) ? flare : alpha(accent, 170)));
  }
  // Emitter.
  if (lit) {
    ctx.fill_ellipse(BLEllipse(cx, cy + w * 0.135, w * 0.17, w * 0.06), glow(cx, cy + w * 0.135, w * 0.22, accent, 255));
    ctx.fill_ellipse(BLEllipse(cx, cy + w * 0.135, w * 0.11, w * 0.028), BLRgba32(flare));
  }
}

// Tractor beam from the emitter at y0 down to the pad at y1.
inline void beam(BLContext& ctx, double cx, double y0, double y1, double topHalf, double bottomHalf, bool hot, uint32_t accent) {
  if (y1 <= y0 + 0.5) return;
  auto cone = [&](double t, double b, int aTop, int aBottom, uint32_t c) {
    BLPath p;
    p.move_to(cx - t, y0);
    p.line_to(cx + t, y0);
    p.line_to(cx + b, y1);
    p.line_to(cx - b, y1);
    p.close();
    ctx.fill_path(p, vertical(y0, y1, alpha(c, aTop), alpha(c, aBottom)));
  };
  cone(topHalf, bottomHalf, hot ? 150 : 115, hot ? 55 : 38, accent);
  cone(topHalf * 0.45, bottomHalf * 0.40, hot ? 210 : 165, 30, tint(accent, 0.4f));
  line(ctx, cx - topHalf, y0, cx - bottomHalf, y1, alpha(accent, 130), 0.6);
  line(ctx, cx + topHalf, y0, cx + bottomHalf, y1, alpha(accent, 130), 0.6);
  // Field rings climbing the beam.
  for (double y = y1 - 6.0; y > y0 + 4.0; y -= 8.0) {
    const double half = topHalf + (bottomHalf - topHalf) * (y - y0) / (y1 - y0);
    BLPath ring;
    ring.move_to(cx - half, y);
    ring.quad_to(cx, y + 3.2, cx + half, y);
    ctx.set_stroke_width(0.7);
    ctx.stroke_path(ring, BLRgba32(alpha(tint(accent, 0.3f), 62)));
  }
}

// Level-type faders: how loud something is, rather than how it sounds.
inline bool isLevel(const std::string& label) {
  return label == "GAIN" || label == "OUTPUT" || label == "LEVEL" || label == "VOL" || label == "VOLUME" || label == "MASTER";
}

// Rocket whose engine bell sits at (cx, cy + 7): a slim pointed hull on swept delta fins.
inline void rocket(BLContext& ctx, double cx, double cy, double w, bool hot, uint32_t accent) {
  const double h = std::clamp(w * 0.22, 4.4, 7.0); // drives the fin span and hull width
  const uint32_t flare = tint(accent, 0.55f);
  for (double side : {-1.0, 1.0}) {
    BLPath fin;
    fin.move_to(cx + side * h * 0.4, cy - 6.0);
    fin.line_to(cx + side * h * 1.6, cy + 5.0);
    fin.line_to(cx + side * h * 1.6, cy + 8.0);
    fin.line_to(cx + side * h * 0.45, cy + 4.5);
    fin.close();
    ctx.fill_path(fin, vertical(cy - 6.0, cy + 8.0, shade(accent, 0.1f), shade(accent, 0.65f)));
    line(ctx, cx + side * h * 0.4, cy - 6.0, cx + side * h * 1.6, cy + 5.0, alpha(flare, 225), 0.8);
    line(ctx, cx + side * h * 1.6, cy + 3.0, cx + side * h * 1.6, cy + 9.0, 0xffaeb8dau, 0.9); // tip rail
  }
  const double half = h * 0.56;
  BLPath hull;
  hull.move_to(cx, cy - 15.5);
  hull.cubic_to(cx + half * 0.6, cy - 11.5, cx + half, cy - 7.0, cx + half, cy - 2.0);
  hull.line_to(cx + half * 0.8, cy + 5.0);
  hull.line_to(cx - half * 0.8, cy + 5.0);
  hull.line_to(cx - half, cy - 2.0);
  hull.cubic_to(cx - half, cy - 7.0, cx - half * 0.6, cy - 11.5, cx, cy - 15.5);
  hull.close();
  BLGradient metal(BLLinearGradientValues(cx - half, 0, cx + half, 0));
  metal.add_stop(0.0, BLRgba32(0xff3a4364u));
  metal.add_stop(0.34, BLRgba32(hot ? 0xfff2f5ffu : 0xffccd4eeu));
  metal.add_stop(1.0, BLRgba32(0xff222944u));
  ctx.fill_path(hull, metal);
  ctx.set_stroke_width(0.6);
  ctx.stroke_path(hull, BLRgba32(0xee04050bu));
  BLPath canopy; // narrow cockpit slit
  canopy.move_to(cx, cy - 9.0);
  canopy.line_to(cx + half * 0.42, cy - 4.5);
  canopy.line_to(cx, cy - 1.5);
  canopy.line_to(cx - half * 0.42, cy - 4.5);
  canopy.close();
  ctx.fill_path(canopy, BLRgba32(0xff070a15u));
  line(ctx, cx - half * 0.42, cy - 4.5, cx, cy - 9.0, flare, 0.7);
  line(ctx, cx - half * 0.85, cy + 1.8, cx + half * 0.85, cy + 1.8, alpha(accent, 225), 1.0);
  ctx.fill_rect(cx - half * 0.66, cy + 5.0, half * 1.32, 2.2, vertical(cy + 5.0, cy + 7.2, 0xff59617fu, 0xff121628u));
}

// Exhaust from the nozzle at y0 down to the pad at y1: white-hot core with shock diamonds,
// a turbulent sheath and smoke billowing off the pad.
inline void exhaust(BLContext& ctx, double cx, double y0, double y1, double half, bool hot, uint32_t accent) {
  if (y1 <= y0 + 0.5) return;
  const double len = y1 - y0;
  BLPath sheath;
  sheath.move_to(cx - 2.6, y0);
  const int seg = std::max(2, static_cast<int>(len / 7.0));
  for (int side : {1, -1}) {
    for (int i = 0; i <= seg; ++i) {
      const int k = side > 0 ? i : seg - i;
      const double f = static_cast<double>(k) / seg;
      const double wob = 0.90 + noise(k * 7 + (side > 0 ? 3 : 41)) * 0.20;
      sheath.line_to(cx + side * (2.6 + (half - 2.6) * std::pow(f, 1.6)) * wob, y0 + len * f);
    }
  }
  sheath.close();
  ctx.fill_path(sheath, vertical(y0, y1, alpha(accent, hot ? 215 : 175), alpha(accent, hot ? 80 : 55)));
  BLPath core;
  core.move_to(cx - 2.2, y0);
  core.line_to(cx + 2.2, y0);
  core.line_to(cx + 0.7, y1);
  core.line_to(cx - 0.7, y1);
  core.close();
  ctx.fill_path(core, vertical(y0, y0 + std::max(len, 24.0), 0xffffffffu, alpha(tint(accent, 0.5f), 110)));
  int n = 0;
  for (double y = y0 + 5.0; y < std::min(y1 - 3.0, y0 + 46.0); y += 8.0, ++n) {
    const double rx = std::max(1.0, 3.2 - n * 0.4), ry = 3.0;
    BLPath d;
    d.move_to(cx, y - ry);
    d.line_to(cx + rx, y);
    d.line_to(cx, y + ry);
    d.line_to(cx - rx, y);
    d.close();
    ctx.fill_path(d, BLRgba32(alpha(0xffffffffu, 225 - n * 32)));
  }
  // Embers peeling off the column.
  for (int i = 0; i < static_cast<int>(len / 9.0); ++i) {
    const double f = noise(i * 5 + 11), ex = cx + (noise(i * 5 + 12) - 0.5) * half * 2.3 * (0.35 + f * 0.65);
    ctx.fill_circle(ex, y0 + len * f, 0.7, BLRgba32(alpha(tint(accent, 0.6f), 190)));
  }
  // Smoke rolling out across the pad.
  for (int i = -2; i <= 2; ++i) {
    const double rr = 4.6 - std::abs(i) * 0.9;
    ctx.fill_circle(cx + i * half * 0.42, y1 - rr * 0.35, rr, BLRgba32(alpha(shade(tint(accent, 0.35f), 0.35f), 120 - std::abs(i) * 22)));
  }
}

// Envelope stages fly as a formation of their own.
inline bool isEnvelope(const std::string& label) {
  for (const char* l : {"A", "D", "S", "R", "ATK", "DEC", "SUS", "REL", "ATTACK", "DECAY", "SUSTAIN", "RELEASE"})
    if (label == l) return true;
  return false;
}

// Deep-space probe with solar sails, used by envelope faders.
inline void probe(BLContext& ctx, double cx, double cy, double w, bool hot, uint32_t accent) {
  const double span = std::clamp(w * 0.5, 10.0, 17.0), body = 5.6;
  const uint32_t flare = tint(accent, 0.5f);
  for (double side : {-1.0, 1.0}) {
    const double x0 = cx + side * (body + 1.5), x1 = cx + side * span;
    line(ctx, cx + side * body, cy, x0, cy, 0xff8b95bbu, 1.4);
    const double left = std::min(x0, x1), width = std::abs(x1 - x0);
    ctx.fill_rect(left, cy - 4.5, width, 9.0, vertical(cy - 4.5, cy + 4.5, 0xff23305eu, 0xff0c1230u));
    for (int k = 1; k < 3; ++k) line(ctx, left + width * k / 3.0, cy - 4.5, left + width * k / 3.0, cy + 4.5, 0x887f95d6u, 0.6);
    ctx.set_stroke_width(0.7);
    ctx.stroke_rect(left + 0.3, cy - 4.2, width - 0.6, 8.4, BLRgba32(0xcc7f95d6u));
  }
  line(ctx, cx, cy - body, cx, cy - body - 5.0, 0xffaeb8dau, 0.9);
  ctx.fill_circle(cx, cy - body - 5.5, 1.1, BLRgba32(flare));
  ctx.fill_circle(cx, cy, body, vertical(cy - body, cy + body, hot ? 0xff555f88u : 0xff3a4366u, 0xff121629u));
  ctx.set_stroke_width(0.9);
  ctx.stroke_circle(cx, cy, body, BLRgba32(0xffaeb8dau));
  ctx.fill_circle(cx, cy, 2.2, BLRgba32(tint(accent, hot ? 0.6f : 0.25f)));
}

// Comet tail from the pad up to the probe.
inline void probeTrace(BLContext& ctx, double cx, double padY, double y, bool hot, uint32_t accent) {
  if (padY - y < 1.0) return;
  BLPath trail;
  trail.move_to(cx - 3.2, y);
  trail.line_to(cx + 3.2, y);
  trail.line_to(cx + 0.8, padY);
  trail.line_to(cx - 0.8, padY);
  trail.close();
  ctx.fill_path(trail, vertical(y, padY, alpha(accent, hot ? 245 : 215), alpha(accent, 70)));
  for (int k = 1; y + k * 11.0 < padY - 2.0; ++k)
    ctx.fill_circle(cx, y + k * 11.0, std::max(0.8, 3.2 - k * 0.3), BLRgba32(alpha(tint(accent, 0.55f), std::max(60, 230 - k * 24))));
}

// Reactor core for the performance wheels: a stack of charge cells under a machined cap.
inline void reactor(BLContext& ctx, const RectF& r, double norm, double zero, bool hot, uint32_t accent) {
  const double cx = r.cx(), hw = std::min(9.0, r.w * 0.34), capH = 8.0;
  const double top = r.y + capH, bot = r.bottom() - 3.0, h = std::max(12.0, bot - top);
  const double y = top + (1.0 - norm) * h, zy = zero < 0.0 ? bot : top + (1.0 - zero) * h;
  ctx.fill_round_rect(BLRoundRect(cx - hw, top - 3.0, hw * 2.0, h + 6.0, 3.0), vertical(top, bot, 0xff05060cu, 0xff10152au));
  ctx.set_stroke_width(0.8);
  ctx.stroke_round_rect(BLRoundRect(cx - hw + 0.4, top - 2.6, hw * 2.0 - 0.8, h + 5.2, 3.0), BLRgba32(0xaa4a5480u));
  const int cells = std::max(4, static_cast<int>(h / 6.0));
  const double step = h / cells, lo = std::min(y, zy), hi = std::max(y, zy);
  for (int i = 0; i < cells; ++i) {
    const double cy0 = bot - (i + 1) * step + 1.0, mid = cy0 + (step - 2.0) * 0.5;
    const bool lit = mid >= lo && mid <= hi;
    ctx.fill_round_rect(BLRoundRect(cx - hw + 2.5, cy0, hw * 2.0 - 5.0, step - 2.0, 1.2),
                        BLRgba32(lit ? alpha(accent, hot ? 255 : 220) : alpha(dim, 34)));
    if (lit) line(ctx, cx - hw + 4.0, cy0 + 0.6, cx + hw - 4.0, cy0 + 0.6, alpha(0xffffffffu, 150), 0.7);
  }
  if (zero >= 0.0) // rest position of a sprung wheel
    for (double side : {-1.0, 1.0}) line(ctx, cx + side * (hw + 1.0), zy, cx + side * (hw + 4.0), zy, alpha(dim, 220), 1.0);
  ctx.fill_circle(cx, y, hw + 5.0, glow(cx, y, hw + 5.0, accent, hot ? 190 : 120));
  BLPath cap;
  cap.move_to(cx - hw - 3.0, y - capH * 0.5);
  cap.line_to(cx + hw + 3.0, y - capH * 0.5);
  cap.line_to(cx + hw, y + capH * 0.5);
  cap.line_to(cx - hw, y + capH * 0.5);
  cap.close();
  ctx.fill_path(cap, vertical(y - capH * 0.5, y + capH * 0.5, hot ? 0xffe8ecffu : 0xffaab4d6u, 0xff262d4au));
  ctx.set_stroke_width(0.7);
  ctx.stroke_path(cap, BLRgba32(0xee04050bu));
  ctx.fill_rect(cx - hw + 1.0, y - 1.0, hw * 2.0 - 2.0, 2.0, BLRgba32(tint(accent, 0.3f)));
}

inline void fader(BLContext& ctx, const ThemeEngine& themes, const FaderDrawSpec& s, uint32_t accent) {
  const double norm = std::clamp(s.norm, 0.0, 1.0);
  const bool hot = s.hovered || s.dragging;
  const double modA = std::clamp(s.mod.minNorm, 0.0, 1.0), modB = std::clamp(s.mod.maxNorm, 0.0, 1.0);
  const uint32_t flare = tint(accent, 0.45f);
  ctx.save();
  if (s.vertical && s.core) {
    reactor(ctx, s.rect, norm, s.zero, hot, accent);
  } else if (s.vertical) {
    const double valH = s.showValueAbove ? 15.0 : 0.0;
    const double lblH = (s.showLabelBelow && !s.label.empty()) ? 15.0 : 0.0;
    const double w = std::clamp(s.rect.w, 18.0, 36.0), ch = 16.0;
    const double top = s.rect.y + valH + 3.0 + ch * 0.5;
    const double bot = s.rect.bottom() - lblH - 3.0 - ch * 0.5;
    const double h = std::max(12.0, bot - top), cx = s.rect.cx(), y = top + (1.0 - norm) * h;
    const bool thrust = isLevel(s.label), formation = isEnvelope(s.label);
    const double pad = bot + (thrust ? 9.0 : 8.0), padHalf = std::min(w * 0.50, s.rect.w * 0.48);

    // Flight corridor: a faint plumb line with altitude marks.
    for (double yy = top - 4.0; yy < y - w * 0.3; yy += 4.0) ctx.fill_rect(cx - 0.5, yy, 1.0, 1.5, BLRgba32(alpha(dim, 75)));
    if (s.rect.w >= 24.0)
      for (int i = 0; i <= 10; ++i) {
        const double ty = top + h * i / 10.0, len = (i % 5 == 0) ? 4.0 : 2.0;
        const uint32_t c = ty > y ? alpha(accent, 190) : alpha(dim, (i % 5 == 0) ? 140 : 80);
        line(ctx, cx - padHalf - 1.0, ty, cx - padHalf - 1.0 + len, ty, c, 0.9);
      }

    // Landing pad: two rings and the light pool.
    ctx.fill_ellipse(BLEllipse(cx, pad, padHalf * 1.1, 4.2), glow(cx, pad, padHalf * 1.1, accent, hot ? 190 : 140));
    ctx.set_stroke_width(0.8);
    ctx.stroke_ellipse(BLEllipse(cx, pad, padHalf * 0.92, 2.8), BLRgba32(alpha(accent, 150)));
    ctx.stroke_ellipse(BLEllipse(cx, pad, padHalf * 0.45, 1.3), BLRgba32(alpha(flare, 120)));

    if (thrust) {
      line(ctx, cx - padHalf, pad + 2.0, cx + padHalf, pad + 2.0, alpha(dim, 170), 1.2);
      exhaust(ctx, cx, y + 7.0, pad, padHalf * 0.80, hot, accent);
    } else if (formation) {
      probeTrace(ctx, cx, pad, y, hot, accent);
    } else {
      beam(ctx, cx, y + w * 0.14, pad, w * 0.11, padHalf * 0.88, hot, accent);
    }
    if (s.mod.active) {
      const double mx = std::min(s.rect.right() - 1.5, cx + padHalf + 1.5);
      const double y0 = top + (1.0 - std::max(modA, modB)) * h, y1 = top + (1.0 - std::min(modA, modB)) * h;
      line(ctx, mx, y0, mx, y1, flare, 1.4);
      line(ctx, mx - 3.0, y0, mx, y0, flare, 1.0);
      line(ctx, mx - 3.0, y1, mx, y1, flare, 1.0);
    }
    if (thrust) rocket(ctx, cx, y, w, hot, accent);
    else if (formation) probe(ctx, cx, y, w, hot, accent);
    else saucer(ctx, cx, y, w, hot, true, accent);

    if (s.showValueAbove && !s.valueText.empty())
      drawText(ctx, themes.makeMonoFont(9.0f, true), s.valueText, cx, s.rect.y + 7.0, s.rect.w, hot ? 0xffffffffu : flare,
               TextAlign::Center);
    if (lblH > 0.0)
      drawText(ctx, themes.makeSansFont(9.4f, true), s.label, cx, s.rect.bottom() - 6.5, s.rect.w, hot ? 0xffffffffu : ink,
               TextAlign::Center);
  } else {
    // Horizontal: a plasma conduit charged up to a magnetic containment ring.
    const double th = std::clamp(s.rect.h * 0.52, 6.0, 10.0), cy = s.rect.cy();
    const double x0 = s.rect.x + 4.0, x1 = s.rect.right() - 4.0, span = std::max(12.0, x1 - x0 - 8.0);
    const double x = x0 + 4.0 + norm * span, ty = cy - th * 0.5;
    ctx.fill_round_rect(BLRoundRect(x0, ty, x1 - x0, th, th * 0.5), vertical(ty, ty + th, 0xff05060cu, 0xff171d35u));
    if (x - x0 > 2.0) {
      BLGradient plasma(BLLinearGradientValues(x0, 0, x, 0));
      plasma.add_stop(0.0, BLRgba32(alpha(accent, 70)));
      plasma.add_stop(1.0, BLRgba32(alpha(accent, hot ? 245 : 210)));
      ctx.fill_round_rect(BLRoundRect(x0 + 1.0, ty + 1.0, x - x0 - 1.0, th - 2.0, th * 0.4), plasma);
      // Two braided filaments.
      for (int phase = 0; phase < 2; ++phase) {
        BLPath wave;
        for (double px = x0 + 2.0; px <= x - 1.0; px += 1.5) {
          const double yy = cy + std::sin((px - x0) * 0.42 + phase * pi) * (th * 0.27);
          if (px == x0 + 2.0) wave.move_to(px, yy);
          else wave.line_to(px, yy);
        }
        ctx.set_stroke_width(0.8);
        ctx.stroke_path(wave, BLRgba32(alpha(phase ? tint(accent, 0.45f) : 0xffffffffu, phase ? 210 : 150)));
      }
    }
    ctx.set_stroke_width(0.8);
    ctx.stroke_round_rect(BLRoundRect(x0 + 0.4, ty + 0.4, x1 - x0 - 0.8, th - 0.8, th * 0.5), BLRgba32(0xaa4a5480u));
    line(ctx, x0 + 3.0, ty + 1.6, x1 - 3.0, ty + 1.6, 0x2effffffu, 0.7);
    // Bolted end caps and graduation.
    for (double ex : {x0 - 2.0, x1 - 2.0}) {
      ctx.fill_rect(ex, ty - 1.5, 4.0, th + 3.0, vertical(ty - 1.5, ty + th + 1.5, 0xff6d769au, 0xff1b2038u));
      ctx.fill_circle(ex + 2.0, cy, 0.8, BLRgba32(0xff05060cu));
    }
    for (int i = 1; i < 10; ++i) {
      const double gx = x0 + 4.0 + span * i / 10.0;
      line(ctx, gx, ty + th + 1.0, gx, ty + th + (i == 5 ? 3.5 : 2.2), alpha(dim, 110), 0.8);
    }
    if (s.mod.active) line(ctx, x0 + 4.0 + std::min(modA, modB) * span, ty - 2.5, x0 + 4.0 + std::max(modA, modB) * span, ty - 2.5, flare, 1.5);
    // Containment ring: two machined collars around a bright lens.
    const double rh = std::min(s.rect.h, th + 9.0), ry = cy - rh * 0.5;
    ctx.fill_circle(x, cy, rh * 0.62, glow(x, cy, rh * 0.62, accent, hot ? 210 : 140));
    ctx.fill_rect(x - 1.5, ty, 3.0, th, BLRgba32(0xffffffffu));
    for (double side : {-1.0, 1.0}) {
      const double cxr = side < 0 ? x - 4.6 : x + 1.4;
      ctx.fill_round_rect(BLRoundRect(cxr, ry, 3.2, rh, 1.2), vertical(ry, ry + rh, hot ? 0xfff2f5ffu : 0xffbcc5e0u, 0xff2a3150u));
      line(ctx, cxr + 0.6, cy, cxr + 2.6, cy, alpha(accent, 255), 1.2);
    }
  }
  if (s.multiSelected) {
    ctx.set_stroke_width(1.2);
    ctx.stroke_round_rect(BLRoundRect(s.rect.x + 0.6, s.rect.y + 0.6, s.rect.w - 1.2, s.rect.h - 1.2, 5.0), BLRgba32(0xff38bdf8u));
  }
  ctx.restore();
}

// Console key: chamfered plate with a status strip along the bottom edge.
inline void plate(BLContext& ctx, const RectF& r, bool active, bool hovered, uint32_t accent) {
  const double c = std::min(6.0, r.h * 0.28);
  BLPath p;
  p.move_to(r.x + c, r.y + 0.5);
  p.line_to(r.right() - 0.5, r.y + 0.5);
  p.line_to(r.right() - 0.5, r.bottom() - c);
  p.line_to(r.right() - c, r.bottom() - 0.5);
  p.line_to(r.x + 0.5, r.bottom() - 0.5);
  p.line_to(r.x + 0.5, r.y + c);
  p.close();
  ctx.fill_path(p, vertical(r.y, r.bottom(), hovered ? 0xff1d2440u : 0xff141a2fu, 0xff0a0d1au));
  if (active) ctx.fill_path(p, vertical(r.y, r.bottom(), alpha(accent, 40), alpha(accent, 125)));
  ctx.set_stroke_width(1.0);
  ctx.stroke_path(p, BLRgba32(active ? alpha(accent, 235) : hovered ? alpha(tint(accent, 0.3f), 170) : 0xff2b3350u));
  line(ctx, r.x + c + 1.0, r.y + 2.0, r.right() - 3.0, r.y + 2.0, 0x1cffffffu);
  const double sw = std::max(6.0, std::min(r.w * 0.45, 40.0));
  if (active) {
    ctx.fill_rect(r.cx() - sw * 0.5 - 2.0, r.bottom() - 4.0, sw + 4.0, 4.0, BLRgba32(alpha(accent, 90)));
    ctx.fill_rect(r.cx() - sw * 0.5, r.bottom() - 2.5, sw, 1.5, BLRgba32(tint(accent, 0.6f)));
  } else {
    ctx.fill_rect(r.cx() - sw * 0.5, r.bottom() - 2.5, sw, 1.0, BLRgba32(alpha(dim, hovered ? 140 : 70)));
  }
}

inline void button(BLContext& ctx, const ThemeEngine& themes, const ButtonDrawSpec& s, uint32_t accent) {
  ctx.save();
  plate(ctx, s.rect, s.active, s.hovered, accent);
  drawText(ctx, s.mono ? themes.makeMonoFont(s.fontSize, true) : themes.makeSansFont(s.fontSize, true), s.text, s.rect.cx(),
           s.rect.cy() - 0.5, s.rect.w - 5.0, s.active ? 0xffffffffu : s.hovered ? ink : 0xffb3bbd4u, TextAlign::Center);
  ctx.restore();
}

inline void toggle(BLContext& ctx, const ThemeEngine& themes, const SwitchDrawSpec& s, const RectF& b, uint32_t accent) {
  ctx.save();
  plate(ctx, b, s.on, s.hovered, accent);
  const double lx = b.x + 8.5;
  if (s.ledStyle && b.w >= 40.0) {
    ctx.fill_circle(lx, b.cy() - 1.0, 5.0, glow(lx, b.cy() - 1.0, 5.0, accent, s.on ? 200 : 0));
    ctx.fill_circle(lx, b.cy() - 1.0, 2.0, BLRgba32(s.on ? tint(accent, 0.6f) : 0xff333c5cu));
  }
  const double inset = (s.ledStyle && b.w >= 40.0) ? 14.0 : 0.0;
  drawText(ctx, themes.makeSansFont(9.2f, true), s.on ? s.onText : s.offText, b.x + inset + (b.w - inset) * 0.5, b.cy() - 0.5,
           b.w - inset - 4.0, s.on ? 0xffffffffu : 0xffb3bbd4u, TextAlign::Center);
  if (!s.label.empty())
    drawText(ctx, themes.makeSansFont(9.3f, true), s.label, s.rect.cx(), b.bottom() + 9.0, s.rect.w - 2.0, ink, TextAlign::Center);
  ctx.restore();
}

inline void selector(BLContext& ctx, const ThemeEngine& themes, const SelectorDrawSpec& s, const RectF& box, uint32_t accent) {
  const int n = static_cast<int>(s.options.size());
  const int cols = s.columns > 1 ? s.columns : (s.vertical ? 1 : n);
  const int rows = s.columns > 1 ? (n + s.columns - 1) / s.columns : (s.vertical ? n : 1);
  const double cw = box.w / std::max(1, cols), ch = box.h / std::max(1, rows);
  const BLFont f = themes.makeMonoFont(s.columns > 1 ? 8.9f : 9.4f, true);
  ctx.save();
  for (int i = 0; i < n; ++i) {
    const RectF cell{box.x + (i % cols) * cw + 1.0, box.y + (i / cols) * ch + 1.0, cw - 2.0, ch - 2.0};
    const bool on = i == s.selectedIndex;
    plate(ctx, cell, on, i == s.hoveredIndex, accent);
    drawText(ctx, f, s.options[static_cast<size_t>(i)], cell.cx(), cell.cy() - 0.5, cell.w - 3.0,
             on ? 0xffffffffu : 0xffa7b0ccu, TextAlign::Center);
  }
  ctx.restore();
}
// Dropdown field: chamfered console slot with a lit leading edge.
inline void dropdown(BLContext& ctx, const ThemeEngine& themes, const RectF& r, const std::string& text, bool open,
                     bool hovered, uint32_t accent, bool mono) {
  ctx.save();
  plate(ctx, r, false, hovered || open, accent);
  ctx.fill_rect(r.x + 2.0, r.y + 6.0, 1.5, std::max(2.0, r.h - 12.0), BLRgba32(alpha(accent, 220)));
  drawText(ctx, mono ? themes.makeMonoFont(9.8f, true) : themes.makeSansFont(10.0f, true), text, r.x + 8.0, r.cy() - 0.5,
           r.w - 24.0, hovered ? 0xffffffffu : ink, TextAlign::Left);
  drawIcon(ctx, IconKind::ChevDown, r.right() - 9.0, r.cy() - 0.5, 8.0, open ? tint(accent, 0.5f) : dim);
  ctx.restore();
}

// White keys are pale hull alloy, black keys obsidian; a pressed key lights up from below.
inline void whiteKey(BLContext& ctx, const RectF& k, bool lit, uint32_t press) {
  const double c = std::min(4.0, k.w * 0.18);
  BLPath p;
  p.move_to(k.x + 0.8, k.y);
  p.line_to(k.right() - 0.8, k.y);
  p.line_to(k.right() - 0.8, k.bottom() - c);
  p.line_to(k.right() - 0.8 - c, k.bottom());
  p.line_to(k.x + 0.8 + c, k.bottom());
  p.line_to(k.x + 0.8, k.bottom() - c);
  p.close();
  ctx.fill_path(p, vertical(k.y, k.bottom(), 0xff6d7694u, 0xffdde2f0u));
  ctx.fill_rect(k.x + 0.8, k.y, k.w - 1.6, 9.0, vertical(k.y, k.y + 9.0, 0x99000000u, 0x00000000u));
  if (lit) ctx.fill_path(p, vertical(k.y + k.h * 0.25, k.bottom(), alpha(press, 40), alpha(press, 235)));
  line(ctx, k.x + 2.0, k.y + 2.0, k.x + 2.0, k.bottom() - c - 1.0, 0x55ffffffu);
  ctx.fill_rect(k.cx() - k.w * 0.18, k.bottom() - 4.0, k.w * 0.36, 1.2, BLRgba32(lit ? 0xffffffffu : 0x662b3350u));
}

inline void blackKey(BLContext& ctx, const RectF& k, bool lit, uint32_t press) {
  ctx.fill_rect(k.x + 2.0, k.y, k.w, k.h + 3.0, BLRgba32(0x44000000u));
  const double c = std::min(4.0, k.w * 0.28);
  BLPath p;
  p.move_to(k.x, k.y);
  p.line_to(k.right(), k.y);
  p.line_to(k.right(), k.bottom() - c);
  p.line_to(k.right() - c, k.bottom());
  p.line_to(k.x + c, k.bottom());
  p.line_to(k.x, k.bottom() - c);
  p.close();
  ctx.fill_path(p, vertical(k.y, k.bottom(), 0xff05060cu, 0xff252c47u));
  if (lit) ctx.fill_path(p, vertical(k.y, k.bottom(), alpha(press, 40), alpha(press, 220)));
  ctx.set_stroke_width(0.8);
  ctx.stroke_path(p, BLRgba32(alpha(press, lit ? 255 : 90)));
  line(ctx, k.x + 2.5, k.y + 2.0, k.x + 2.5, k.bottom() - c - 2.0, 0x33ffffffu);
  ctx.fill_rect(k.x + c, k.bottom() - 4.0, k.w - 2.0 * c, 1.4, BLRgba32(lit ? 0xffffffffu : alpha(press, 190)));
}

// Scroll thumb and arrows built from the same console plates.
inline void scrollbar(BLContext& ctx, const RectF& leftBtn, const RectF& rightBtn, const RectF& track, const RectF& thumb,
                      bool hovLeft, bool hovRight, bool hovTrack, uint32_t accent) {
  for (double x = track.x + 2.0; x < track.right() - 2.0; x += 6.0)
    ctx.fill_rect(x, track.cy() - 0.5, 2.0, 1.0, BLRgba32(alpha(dim, 90)));
  plate(ctx, thumb, true, hovTrack, accent);
  plate(ctx, leftBtn, false, hovLeft, accent);
  plate(ctx, rightBtn, false, hovRight, accent);
  drawIcon(ctx, IconKind::ChevLeft, leftBtn.cx(), leftBtn.cy(), 8.0, hovLeft ? 0xffffffffu : dim);
  drawIcon(ctx, IconKind::ChevRight, rightBtn.cx(), rightBtn.cy(), 8.0, hovRight ? 0xffffffffu : dim);
}
// Drum step: a launch cell with a reactor light on top.
inline void step(BLContext& ctx, const RectF& r, bool on, bool playing, uint32_t accent) {
  plate(ctx, r, on, playing, accent);
  const double cx = r.cx(), ly = r.y + std::min(9.0, r.h * 0.24);
  if (on) ctx.fill_rect(r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0, glow(cx, ly, r.w * 0.75, accent, 120));
  ctx.set_stroke_width(0.8);
  ctx.stroke_circle(cx, ly, 4.6, BLRgba32(alpha(on ? tint(accent, 0.4f) : dim, on ? 190 : 80)));
  ctx.fill_circle(cx, ly, 2.0, BLRgba32(on ? 0xffffffffu : 0xff333c5cu));
  if (playing) {
    ctx.set_stroke_width(1.4);
    ctx.stroke_round_rect(BLRoundRect(r.x + 0.7, r.y + 0.7, r.w - 1.4, r.h - 1.4, 4.0), BLRgba32(0xffffffffu));
  }
}

// Performance pad: hexagonal hatch with an inner frame, orbit ring and a parked satellite.
inline void pad(BLContext& ctx, const BLPath& shape, double cx, double cy, double rad, uint32_t color, bool selected, bool hot) {
  ctx.save();
  ctx.fill_path(shape, vertical(cy - rad, cy + rad, 0xff151b31u, 0xff070912u));
  ctx.fill_path(shape, glow(cx, cy, rad * 1.1, color, selected ? 150 : hot ? 95 : 40));
  ctx.set_stroke_width(selected || hot ? 2.0 : 1.1);
  ctx.stroke_path(shape, BLRgba32(alpha(color, selected || hot ? 255 : 170)));
  ctx.save();
  ctx.translate(cx, cy);
  ctx.scale(0.86);
  ctx.translate(-cx, -cy);
  ctx.set_stroke_width(0.8);
  ctx.stroke_path(shape, BLRgba32(alpha(color, selected ? 150 : 70)));
  ctx.restore();
  const double orbit = rad * 0.62;
  for (int k = 0; k < 6; ++k)
    arc(ctx, cx, cy, orbit, pi / 3.0 * k + 0.12, pi / 3.0 - 0.24, 0.8, alpha(color, selected ? 130 : 60));
  const double a = noise(static_cast<int>(cx + cy * 3.0)) * 2.0 * pi;
  ctx.fill_circle(cx + std::cos(a) * orbit, cy + std::sin(a) * orbit, 2.2, BLRgba32(tint(color, 0.45f)));
  ctx.restore();
}

// Patch point drawn as a docking port.
inline void socket(BLContext& ctx, double cx, double cy, uint32_t ring, bool active) {
  ctx.fill_circle(cx, cy, 15.0, glow(cx, cy, 15.0, ring, active ? 190 : 45));
  ctx.fill_circle(cx, cy, 11.0, vertical(cy - 11.0, cy + 11.0, 0xff4a5478u, 0xff10142au));
  for (int k = 0; k < 8; ++k) {
    const double a = pi / 4.0 * k + pi / 8.0;
    line(ctx, cx + std::cos(a) * 8.0, cy + std::sin(a) * 8.0, cx + std::cos(a) * 10.6, cy + std::sin(a) * 10.6, 0x99050712u, 1.2);
  }
  ctx.set_stroke_width(1.3);
  ctx.stroke_circle(cx, cy, 7.0, BLRgba32(active ? tint(ring, 0.5f) : alpha(ring, 190)));
  ctx.fill_circle(cx, cy, 5.0, BLRgba32(0xff020308u));
  if (active) ctx.fill_circle(cx, cy, 2.2, BLRgba32(0xffffffffu));
}
} // namespace VibeVolt::Ui::Orbit
