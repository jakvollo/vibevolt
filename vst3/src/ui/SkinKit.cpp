#include "Skin.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui {
const Skin* skinFor(PanelStyle style) {
  return style == PanelStyle::Cockpit ? cockpitSkin() : style == PanelStyle::Volt ? voltSkin() : style == PanelStyle::Vector ? vectorSkin() : style == PanelStyle::Nova ? novaSkin() : nullptr;
}

namespace SkinKit {
uint32_t alpha(uint32_t c, int a) { return ThemeEngine::withAlpha(c, static_cast<uint8_t>(std::clamp(a, 0, 255))); }
double lum(uint32_t c) { return (0.30 * ((c >> 16) & 255) + 0.59 * ((c >> 8) & 255) + 0.11 * (c & 255)) / 255.0; }

Hsv toHsv(uint32_t c) {
  const double r = ((c >> 16) & 255) / 255.0, g = ((c >> 8) & 255) / 255.0, b = (c & 255) / 255.0;
  const double hi = std::max({r, g, b}), lo = std::min({r, g, b}), d = hi - lo;
  double h = 0;
  if (d > 1e-6) h = hi == r ? std::fmod((g - b) / d + 6.0, 6.0) : hi == g ? (b - r) / d + 2.0 : (r - g) / d + 4.0;
  return {h, hi > 0 ? d / hi : 0.0, hi};
}
double hueGap(uint32_t a, uint32_t b) {
  const double d = std::abs(toHsv(a).h - toHsv(b).h);
  return std::min(d, 6.0 - d);
}
uint32_t fromHsv(Hsv c) {
  auto f = [&](double n) {
    const double k = std::fmod(n + c.h, 6.0);
    return static_cast<uint32_t>(std::lround(255.0 * (c.v - c.v * c.s * std::max(0.0, std::min({k, 4.0 - k, 1.0})))));
  };
  return 0xff000000u | (f(5) << 16) | (f(3) << 8) | f(1);
}

void line(BLContext& ctx, double x0, double y0, double x1, double y1, uint32_t c, double w) {
  ctx.set_stroke_width(w);
  ctx.set_stroke_caps(BL_STROKE_CAP_BUTT);
  ctx.stroke_line(x0, y0, x1, y1, BLRgba32(c));
}
void arc(BLContext& ctx, double cx, double cy, double r, double start, double sweep, double width, uint32_t c) {
  if (sweep < 1e-3) return;
  BLPath p;
  p.arc_to(cx, cy, r, r, start, sweep, true);
  ctx.set_stroke_width(width);
  ctx.set_stroke_caps(BL_STROKE_CAP_BUTT);
  ctx.stroke_path(p, BLRgba32(c));
}
void frame(BLContext& ctx, const RectF& r, double radius, uint32_t c, double w) {
  ctx.set_stroke_width(w);
  ctx.stroke_round_rect(BLRoundRect(r.x + w * 0.5, r.y + w * 0.5, r.w - w, r.h - w, radius), BLRgba32(c));
}

// Napis dopasowany do miejsca: najpierw mniejszy stopień, dopiero potem skrót.
void label(BLContext& ctx, const ThemeEngine& themes, const std::string& s, double x, double y, double maxW, float size, uint32_t c,
           TextAlign align) {
  BLFont f = themes.makeSansFont(size, true);
  const double need = measureTextWidth(f, s);
  if (need > maxW) f = themes.makeSansFont(size * static_cast<float>(std::max(0.74, (maxW - 0.5) / need)), true);
  drawText(ctx, f, s, x, y, maxW, c, align);
}

// ---------------------------------------------------------------- piktogramy
Glyph waveOf(const std::string& s) {
  static constexpr struct { const char* text; Glyph g; } table[] = {
      {"SAW", Glyph::Saw}, {"R-SAW", Glyph::RampDown}, {"TRI", Glyph::Tri}, {"\xCE\x94", Glyph::Tri}, {"SQR", Glyph::Square}, {"SIN", Glyph::Sine},
      {"SINE", Glyph::Sine}, {"PLS", Glyph::Pulse}, {"PULSE", Glyph::Pulse}, {"S&H", Glyph::Steps}, {"NOISE", Glyph::Noise},
      {"HYPERSAW", Glyph::SuperSaw}, {"LPF", Glyph::Low}, {"HPF", Glyph::High}, {"BPF", Glyph::Band}};
  for (const auto& e : table)
    if (s == e.text) return e.g;
  return Glyph::None;
}

Glyph sectionGlyph(const std::string& t) {
  static constexpr struct { const char* word; Glyph g; } table[] = {
      {"HIGHPASS", Glyph::High}, {"HPF", Glyph::High}, {"MATRIX", Glyph::Pad}, {"PATCH", Glyph::Plug}, {"POLY-MOD", Glyph::Plug}, {"SEQ", Glyph::Pad}, {"PAD", Glyph::Pad},
      {"STEP", Glyph::Pad}, {"MIXER", Glyph::Mix}, {"MIX &", Glyph::Mix}, {"VCO MIX", Glyph::Mix}, {"FILTER ENV", Glyph::Env}, {"VOLUME ENV", Glyph::Env}, {"AMP ENV", Glyph::Env},
      {"ADSR", Glyph::Env}, {"FILTER", Glyph::Low}, {"LOW-PASS", Glyph::Low}, {"ENV", Glyph::Env}, {"DUAL FUNCTION", Glyph::Env}, {"LFO", Glyph::Sine}, {"MODULAT", Glyph::Sine},
      {"VIBRATO", Glyph::Sine}, {"UNCERTAINTY", Glyph::Steps}, {"DELAY", Glyph::Echo}, {"REVERB", Glyph::Hall}, {"CHORUS", Glyph::Wave2}, {"PHASER", Glyph::Wave2}, {"ENSEMBLE", Glyph::Wave2},
      {"DRIVE", Glyph::Curve}, {"COMPRESSOR", Glyph::Curve}, {"EQ", Glyph::Band}, {"TONE", Glyph::Band}, {"OSC", Glyph::Saw}, {"VCO", Glyph::Saw}, {"DCO", Glyph::Saw},
      {"STRINGS", Glyph::SuperSaw}, {"BASS", Glyph::Square}, {"CHOIR", Glyph::Sine}, {"PRINCIPAL", Glyph::Sine}, {"FM", Glyph::Wave2}, {"VOICE", Glyph::Mix}, {"VCA", Glyph::Out}, {"OUT", Glyph::Out}, {"AMPLIFIER", Glyph::Out},
      {"CONTROL", Glyph::Knob}, {"MASTER", Glyph::Knob}};
  for (const auto& e : table)
    if (t.find(e.word) != std::string::npos) return e.g;
  return Glyph::Knob;
}

// Rysunek w polu w×h wokół (cx, cy).
void glyph(BLContext& ctx, Glyph g, double cx, double cy, double w, double h, uint32_t c, double sw) {
  const double l = cx - w * 0.5, r = cx + w * 0.5, t = cy - h * 0.5, b = cy + h * 0.5;
  BLPath p;
  auto poly = [&](std::initializer_list<BLPoint> pts) {
    bool first = true;
    for (const BLPoint& q : pts) {
      const BLPoint at(l + q.x * w, t + q.y * h);
      if (first) p.move_to(at); else p.line_to(at);
      first = false;
    }
  };
  auto wave = [&](double phase, double amp, double cycles) {
    for (int i = 0; i <= 28; ++i) {
      const double f = i / 28.0, yy = cy - std::sin(f * cycles * 2.0 * kPi + phase) * h * 0.5 * amp;
      if (i == 0) p.move_to(l, yy); else p.line_to(l + f * w, yy);
    }
  };
  switch (g) {
    case Glyph::None: return;
    case Glyph::Saw: poly({{0, 1}, {.5, 0}, {.5, 1}, {1, 0}, {1, 1}}); break;
    case Glyph::RampDown: poly({{0, 1}, {0, 0}, {.5, 1}, {.5, 0}, {1, 1}}); break;
    case Glyph::Tri: poly({{0, 1}, {.25, 0}, {.75, 1}, {1, 0}}); break;
    case Glyph::Square: poly({{0, 1}, {0, 0}, {.5, 0}, {.5, 1}, {1, 1}, {1, 0}}); break;
    case Glyph::Pulse: poly({{0, 1}, {.22, 1}, {.22, 0}, {.42, 0}, {.42, 1}, {.80, 1}, {.80, 0}, {1, 0}, {1, 1}}); break;
    case Glyph::Sine: wave(0, 1, 1); break;
    case Glyph::Steps: poly({{0, .65}, {.2, .65}, {.2, .1}, {.4, .1}, {.4, .9}, {.6, .9}, {.6, .35}, {.8, .35}, {.8, .7}, {1, .7}}); break;
    case Glyph::Noise: poly({{0, .5}, {.09, .15}, {.18, .8}, {.27, .3}, {.36, 1}, {.46, 0}, {.55, .7}, {.64, .25}, {.73, .95}, {.82, .1}, {.91, .75}, {1, .45}}); break;
    case Glyph::SuperSaw: poly({{0, 1}, {.44, 0}, {.44, 1}}); poly({{.28, 1}, {.72, 0}, {.72, 1}}); poly({{.56, 1}, {1, 0}, {1, 1}}); break;
    case Glyph::Low: poly({{0, .32}, {.42, .32}, {.58, .05}, {1, 1}}); break;
    case Glyph::High: poly({{0, 1}, {.42, .05}, {.58, .32}, {1, .32}}); break;
    case Glyph::Band: poly({{0, 1}, {.36, .12}, {.64, .12}, {1, 1}}); break;
    case Glyph::Env: poly({{0, 1}, {.24, 0}, {.42, .45}, {.72, .45}, {1, 1}}); break;
    case Glyph::Curve: p.move_to(l, b); p.cubic_to(l + w * .55, b, l + w * .45, t, r, t); break;
    case Glyph::Gate: poly({{0, 1}, {.25, 1}, {.25, 0}, {.75, 0}, {.75, 1}, {1, 1}}); break;
    case Glyph::Wave2: wave(0, .95, 1); wave(kPi * .55, .95, 1); break;
    case Glyph::Mix:
      for (int i = 0; i < 3; ++i) {
        const double x = l + w * (.14 + .36 * i), k = t + h * (i == 1 ? .3 : .66);
        p.move_to(x, t); p.line_to(x, b);
        ctx.fill_rect(x - w * .11, k - sw * .9, w * .22, sw * 1.8, BLRgba32(c));
      }
      break;
    case Glyph::Echo:
      for (int i = 0; i < 4; ++i) { const double x = l + w * (.08 + .28 * i), k = h * (.5 - i * .11); p.move_to(x, cy - k); p.line_to(x, cy + k); }
      break;
    case Glyph::Hall:
      for (int i = 0; i < 3; ++i) { const double k = h * (.22 + .28 * i); p.arc_to(l + w * .12, cy, k, k, -.95, 1.9, true); }
      break;
    case Glyph::Knob: p.add_circle(BLCircle(cx, cy, h * .46)); p.move_to(cx, cy); p.line_to(cx + h * .32, cy - h * .32); break;
    case Glyph::Out: poly({{0, .5}, {.86, .5}}); poly({{.56, .08}, {.96, .5}, {.56, .92}}); break;
    case Glyph::Plug: p.add_circle(BLCircle(l + w * .16, b - h * .2, h * .18)); p.add_circle(BLCircle(r - w * .16, t + h * .2, h * .18));
      p.move_to(l + w * .28, b - h * .2); p.cubic_to(cx + w * .1, b, cx - w * .1, t, r - w * .28, t + h * .2); break;
    case Glyph::Keys: case Glyph::Pad:
      for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 4; ++i)
          ctx.fill_rect(l + w * .27 * i, t + h * .56 * j, w * .19, h * .44, BLRgba32((i + j * 3) % 4 == 0 ? c : alpha(c, 120)));
      return;
    case Glyph::Power: p.arc_to(cx, cy + h * .05, h * .46, h * .46, -.28 * kPi, 1.56 * kPi, true); p.move_to(cx, t - h * .06); p.line_to(cx, cy + h * .06); break;
  }
  ctx.set_stroke_width(sw);
  ctx.set_stroke_caps(BL_STROKE_CAP_BUTT);
  ctx.set_stroke_join(BL_STROKE_JOIN_MITER_BEVEL);
  ctx.stroke_path(p, BLRgba32(c));
}

Glyph switchGlyph(const std::string& state, std::string& name) {
  Glyph g = waveOf(state);
  if (g == Glyph::None) {
    const size_t cut = name.rfind(' ');
    g = waveOf(cut == std::string::npos ? name : name.substr(cut + 1));
    if (g != Glyph::None) name = cut == std::string::npos ? std::string() : name.substr(0, cut);
  }
  return g;
}

ModTint modTint(const ThemeEngine& themes, const StudioModel::ModVisualRange& m, uint32_t fallback) {
  if (m.sourceCount <= 0) return {{fallback}, 1};
  if (m.sourceCount == 1) return {{m.sourceColors[0]}, 1};
  if (themes.multiMacroMode() != MultiMacroColorMode::SplitColors) return {{0xfffffaf0u}, 1};
  ModTint t{{}, std::min(m.sourceCount, 6)};
  for (int i = 0; i < t.n; ++i) t.c[i] = m.sourceColors[static_cast<size_t>(i)];
  return t;
}
uint32_t ModTint::at(double f) const { return c[std::clamp(static_cast<int>(f * n), 0, n - 1)]; }
}  // namespace SkinKit

void Skin::faceplateToggle(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool light, bool hovered) const {
  using namespace SkinKit;
  const uint32_t c = cap(ctx, rt, r, false, hovered, 0);
  const double x = r.cx(), y = r.cy();
  if (light) {  // księżyc: wróć do ciemnej płyty
    BLPath p;
    p.move_to(x + 1.6, y - 5.0);
    p.cubic_to(x - 6.6, y - 5.2, x - 6.6, y + 5.2, x + 1.6, y + 5.0);
    p.cubic_to(x - 2.0, y + 2.6, x - 2.0, y - 2.6, x + 1.6, y - 5.0);
    ctx.fill_path(p, BLRgba32(c));
    return;
  }
  ctx.fill_circle(x, y, 2.6, BLRgba32(c));
  for (int i = 0; i < 8; ++i) {
    const double a = i * kPi / 4.0;
    line(ctx, x + std::cos(a) * 4.0, y + std::sin(a) * 4.0, x + std::cos(a) * 6.2, y + std::sin(a) * 6.2, c, 1.2);
  }
}
} // namespace VibeVolt::Ui
