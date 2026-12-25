// Motyw Cockpit: panel przyrządów z lakierowanej blachy. Każdy instrument ma płyty w swoim kolorze,
// kościane nasadki, czarne gałki z aluminiowym wieczkiem i bursztynowe odczyty w okienkach.
// Fale i filtry są rysowane, nie opisywane.
#include "Skin.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui {
namespace {
using namespace SkinKit;
using Shape = SkinSurfaces::Shape;
using Part = SkinSurfaces::Part;
constexpr uint32_t kIvory = 0xffefe6d2u, kInk = 0xff1b1917u, kAmber = 0xffffcf8au, kKeyIvory = 0xffe9dfcau;

bool pale(const ResolvedTheme& rt) { return lum(rt.colors.sectionBg) > 0.5; }
void lamp(BLContext& ctx, double x, double y, double rx, double ry, uint32_t c) {
  BLGradient g(BLRadialGradientValues(0, 0, 0, 0, 1));
  g.add_stop(0.0, BLRgba32(alpha(c, 230)));
  g.add_stop(0.35, BLRgba32(alpha(c, 110)));
  g.add_stop(1.0, BLRgba32(alpha(c, 0)));
  ctx.save();
  ctx.translate(x, y);
  ctx.scale(rx, ry);
  ctx.fill_circle(0, 0, 1, g);
  ctx.restore();
  ctx.fill_ellipse(BLEllipse(x, y, rx * 0.36, ry * 0.42), BLRgba32(0xffffffffu));
}
// Światło w szczelinie suwaka: zakres modulacji i lampka w miejscu, w którym modulacja jest teraz.
void slotLight(BLContext& ctx, bool vertical, double fixed, double lo, double hi, double now, const ModTint& t) {
  BLGradient g(vertical ? BLLinearGradientValues(0, lo, 0, hi) : BLLinearGradientValues(lo, 0, hi, 0));
  for (int i = 0; i < t.n; ++i) {
    g.add_stop((i + 0.02) / t.n, BLRgba32(t.c[i]));
    g.add_stop((i + 0.98) / t.n, BLRgba32(t.c[i]));
  }
  const double a = std::min(lo, hi), len = std::max(2.0, std::abs(hi - lo));
  constexpr double layers[3][2] = {{9.0, 0.16}, {6.0, 0.28}, {3.0, 1.0}};
  for (const auto& layer : layers) {
    const double w = layer[0], grow = (w - 3.0) * 0.5;
    ctx.set_global_alpha(layer[1]);
    if (vertical) ctx.fill_round_rect(BLRoundRect(fixed - w * 0.5, a - grow, w, len + 2.0 * grow, w * 0.5), g);
    else ctx.fill_round_rect(BLRoundRect(a - grow, fixed - w * 0.5, len + 2.0 * grow, w, w * 0.5), g);
  }
  ctx.set_global_alpha(1.0);
  const double f = std::abs(hi - lo) < 1e-6 ? 0.0 : std::clamp((now - lo) / (hi - lo), 0.0, 1.0);
  const uint32_t c = t.c[std::min(t.n - 1, static_cast<int>(f * t.n))];
  if (vertical) lamp(ctx, fixed, now, 7.0, 10.0, c);
  else lamp(ctx, now, fixed, 10.0, 7.0, c);
}

// Kolor kontrolki na lakierze: dość jasny, żeby odcinał się od płyty w tym samym odcieniu.
uint32_t signal(uint32_t accent) {
  Hsv c = toHsv(accent);
  c.v = std::max(c.v, 0.94);
  c.s = std::min(c.s, 0.82);
  return fromHsv(c);
}
uint32_t capColor(const ResolvedTheme& rt) { return pale(rt) ? 0xff57504au : mix(rt.colors.sectionBg, 0xffffffffu, 0.20f); }

struct CockpitSkin final : Skin {
  CockpitSkin() : Skin(kIvory, 0xff12100eu, 0xff262422u, 0xffa9a69du, 0xff3a3733u, 1, false) {}

  void readout(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const std::string& text, double cx, double y, double maxW, bool hot) const {
    if (text.empty()) return;
    const BLFont f = themes.makeMonoFont(9.0f, true);
    const double w = std::min(maxW, std::max(40.0, measureTextWidth(f, text) + 12.0));
    window(ctx, rt, {cx - w * 0.5, y, w, 14.0}, 2.5);
    label(ctx, themes, text, cx, y + 7.0, w - 4.0, 9.0f, hot ? 0xffffffffu : rt.colors.lcdText);
  }

  void palette(Palette& c) const override {
    Hsv k = toHsv(c.accent);
    const bool grey = k.s < 0.12;
    const uint32_t plate = fromHsv({k.h, grey ? 0.10 : 0.52, 0.27});
    c.accent = signal(c.accent);
    c.accent2 = signal(c.accent2);
    c.bg = 0xff17171au;
    c.header = 0xff1b1b1eu;
    c.cheek = 0xff1b1b1eu;
    c.sectionBg = plate;
    c.panel = mix(plate, 0xff000000u, 0.24f);
    c.border = mix(plate, 0xffffffffu, 0.24f);
    c.text = kIvory;
    c.dim = mix(kIvory, plate, 0.22f);
    c.lcdBg = glass;
    c.lcdText = kAmber;
  }

  void lightPlate(Palette& c) const override {
    c.panel = 0xffc3b89eu;
    c.sectionBg = 0xffd3c8aeu;
    c.border = 0xff8d8470u;
    c.text = kInk;
    c.dim = 0xff3d3831u;
  }

  Track faderTrack(const FaderDrawSpec& s) const override {
    if (!s.vertical) return {s.rect.x + 9.0, std::max(s.rect.x + 17.0, s.rect.right() - 9.0)};
    const double top = s.rect.y + (s.showValueAbove ? 18.0 : 3.0), bot = s.rect.bottom() - (s.showLabelBelow && !s.label.empty() ? 17.0 : 3.0);
    const double half = std::min(std::clamp(s.rect.w * 0.6, 12.0, 26.0) * (16.0 / 26.0), std::max(5.0, (bot - top) * 0.15));
    return {top + half, std::max(top + half + 12.0, bot - half)};
  }

  void backdrop(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, double w, double h) const override {
    themes.skinSurfaces().surface(ctx, Shape::Chassis, BLRect(0, 0, w, h), 0, rt.colors.bg);
  }

  void window(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double radius) const override {
    rt.surfaces->surface(ctx, Shape::Well, box(r), radius, glass);
  }

  void panel(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& title, uint32_t) const override {
    themes.skinSurfaces().surface(ctx, Shape::Plate, box(r), 4.5, rt.colors.sectionBg);
    if (title.empty() || r.w < 30.0) return;
    const bool roomy = r.w > 92.0;
    double tx = r.x + 8.0;
    if (roomy) {
      // Kościana tabliczka z rysunkiem funkcji sekcji.
      const RectF tile{r.x + 7.0, r.y + 5.0, 21.0, 14.0};
      ctx.fill_round_rect(BLRoundRect(tile.x + 0.4, tile.y + 1.0, tile.w, tile.h, 2.4), BLRgba32(0x66000000u));
      ctx.fill_round_rect(BLRoundRect(tile.x, tile.y, tile.w, tile.h, 2.4), BLRgba32(rt.colors.text));
      glyph(ctx, sectionGlyph(title), tile.cx(), tile.cy(), 13.0, 7.4, rt.colors.sectionBg, 1.5);
      tx = tile.right() + 7.0;
    }
    label(ctx, themes, title, tx, r.y + 12.0, r.right() - tx - 5.0, 11.0f, rt.colors.text, TextAlign::Left);
  }

  void knob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, uint32_t accent) const override {
    const double norm = std::clamp(s.norm, 0.0, 1.0);
    const bool hot = s.hovered || s.dragging;
    accent = signal(accent);
    const double tail = (s.valueText.empty() ? 0.0 : 16.0) + (s.label.empty() ? 0.0 : 14.0);
    const double r = std::clamp(std::min(s.rect.w * 0.5 - 8.0, (s.rect.h - tail - 9.0) * 0.5), 8.0, 27.0);
    const double used = 2.0 * r + 9.0 + tail;
    const double cx = s.rect.cx(), cy = s.rect.y + 7.0 + r + std::max(0.0, (s.rect.h - used) * 0.4);
    const double a0 = 0.75 * kPi, sweep = 1.5 * kPi, va = a0 + norm * sweep;
    ctx.save();
    // Nadrukowana skala; przebyty odcinek zapala się w kolorze kontrolki.
    const int ticks = r < 13.0 ? 6 : 10;
    const double nz = s.bipolar ? 0.5 : 0.0, t0 = r + 2.4, len = r < 13.0 ? 3.0 : 4.0;
    for (int i = 0; i <= ticks; ++i) {
      const double f = double(i) / ticks, t = a0 + sweep * f;
      const bool major = i == 0 || i == ticks || i * 2 == ticks;
      const bool lit = f >= std::min(norm, nz) - 0.012 && f <= std::max(norm, nz) + 0.012;
      line(ctx, cx + std::cos(t) * t0, cy + std::sin(t) * t0, cx + std::cos(t) * (t0 + len + (major ? 1.4 : 0.0)),
           cy + std::sin(t) * (t0 + len + (major ? 1.4 : 0.0)), lit && !pale(rt) ? accent : alpha(rt.colors.text, major ? 235 : 135), major ? 1.7 : 1.2);
    }
    themes.skinSurfaces().part(ctx, Part::Knob, cx, cy, r / 24.0, r / 24.0);
    if (s.mod.active) {
      const double a = std::clamp(s.mod.minNorm, 0.0, 1.0), b = std::clamp(s.mod.maxNorm, 0.0, 1.0), ar = t0 + len * 0.5, part = std::abs(b - a) * sweep;
      const ModTint tint = modTint(themes, s.mod, rt.colors.accent2);
      arc(ctx, cx, cy, ar, a0, sweep, len + 1.6, 0xff0d0c0bu);  // skala zamienia się w szczelinę ze światłem
      for (int i = 0; i < tint.n; ++i) {
        const double from = a0 + std::min(a, b) * sweep + part * i / tint.n;
        arc(ctx, cx, cy, ar, from, part / tint.n, len + 1.0, alpha(tint.c[i], 60));
        arc(ctx, cx, cy, ar, from, part / tint.n, 2.4, tint.c[i]);
      }
      const double now = std::clamp(s.mod.currentNorm, std::min(a, b), std::max(a, b)), na = a0 + now * sweep;
      const double f = std::abs(b - a) < 1e-6 ? 0.0 : (now - std::min(a, b)) / std::abs(b - a);
      lamp(ctx, cx + std::cos(na) * ar, cy + std::sin(na) * ar, 6.5, 6.5, tint.c[std::min(tint.n - 1, static_cast<int>(f * tint.n))]);
    }
    if (hot) { ctx.set_stroke_width(1.2); ctx.stroke_circle(cx, cy, r - 0.4, BLRgba32(alpha(accent, 200))); }
    // Wskaźnik: kościana kreska przez wieczko, końcówka na kołnierzu w kolorze.
    const double c = std::cos(va), n = std::sin(va), pw = std::max(1.9, r * 0.115);
    line(ctx, cx + c * r * 0.16, cy + n * r * 0.16, cx + c * r * 0.76, cy + n * r * 0.76, 0x80000000u, pw + 1.2);
    line(ctx, cx + c * r * 0.16, cy + n * r * 0.16, cx + c * r * 0.76, cy + n * r * 0.76, 0xfffbf4e4u, pw);
    line(ctx, cx + c * r * 0.76, cy + n * r * 0.76, cx + c * r * 0.99, cy + n * r * 0.99, accent, pw + 0.7);
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    double y = cy + r + 2.0;
    if (!s.valueText.empty()) { readout(ctx, themes, rt, s.valueText, cx, y, s.rect.w - 4.0, hot); y += 16.0; }
    if (!s.label.empty()) label(ctx, themes, s.label, cx, std::min(y + 6.5, s.rect.bottom() - 5.0), s.rect.w - 2.0, 9.4f, rt.colors.text);
    ctx.restore();
  }

  void fader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, uint32_t accent) const override {
    const double norm = std::clamp(s.norm, 0.0, 1.0);
    const bool hot = s.hovered || s.dragging;
    accent = signal(accent);
    const Track t = faderTrack(s);
    const auto& mat = themes.skinSurfaces();
    const double ma = std::clamp(s.mod.minNorm, 0.0, 1.0), mb = std::clamp(s.mod.maxNorm, 0.0, 1.0);
    ctx.save();
    if (s.vertical) {
      const double cx = s.rect.cx(), h = t.b - t.a, y = t.b - norm * h;
      const double half = t.a - s.rect.y - (s.showValueAbove ? 18.0 : 3.0), k = half / 16.0, capW = 26.0 * k;
      const RectF slot{cx - 3.5, t.a - half * 0.7, 7.0, h + half * 1.4};
      // Skala po obu stronach, jeśli mieści się obok nasadki.
      const double room = s.rect.w * 0.5 - capW * 0.5 - 3.0;
      if (room >= 3.0) {
        const double len = std::min(room, 6.0);
        for (int i = 0; i <= 10; ++i) {
          const double ty = t.b - h * i / 10.0;
          const bool major = i % 5 == 0;
          const uint32_t c = alpha(rt.colors.text, major ? 225 : 105);
          for (double side : {-1.0, 1.0})
            line(ctx, cx + side * (capW * 0.5 + 3.0), ty, cx + side * (capW * 0.5 + 3.0 + (major ? len : len * 0.6)), ty, c, major ? 1.5 : 1.0);
        }
      }
      mat.surface(ctx, Shape::Well, box(slot), 3.0, 0xff0d0c0bu);
      if (s.mod.active) slotLight(ctx, true, cx, t.b - ma * h, t.b - mb * h, t.b - std::clamp(s.mod.currentNorm, std::min(ma, mb), std::max(ma, mb)) * h, modTint(themes, s.mod, rt.colors.accent2));
      else if (slot.bottom() - y > 3.0) ctx.fill_round_rect(BLRoundRect(cx - 1.4, y, 2.8, slot.bottom() - 2.0 - y, 1.4), BLRgba32(alpha(accent, hot ? 255 : 225)));
      mat.part(ctx, Part::Fader, cx, y, k, k);
      if (hot) frame(ctx, {cx - capW * 0.5, y - half, capW, half * 2.0}, 1.0, alpha(accent, 210), 1.2);
      ctx.fill_rect(cx - capW * 0.5, y - 1.7, capW, 3.4, BLRgba32(0x59000000u));
      ctx.fill_rect(cx - capW * 0.5, y - 1.1, capW, 2.2, BLRgba32(accent));
      if (s.showValueAbove) readout(ctx, themes, rt, s.valueText, cx, s.rect.y + 0.5, s.rect.w - 3.0, hot);
      if (s.showLabelBelow && !s.label.empty()) label(ctx, themes, s.label, cx, s.rect.bottom() - 6.5, s.rect.w - 1.0, 9.6f, rt.colors.text);
    } else {
      const double cy = s.rect.cy(), x = t.a + norm * (t.b - t.a), k = std::clamp(s.rect.h, 13.0, 20.0) / 21.0;
      const RectF slot{t.a - 6.0, cy - 3.0, t.b - t.a + 12.0, 6.0};
      mat.surface(ctx, Shape::Well, box(slot), 3.0, 0xff0d0c0bu);
      if (s.mod.active) slotLight(ctx, false, cy, t.a + ma * (t.b - t.a), t.a + mb * (t.b - t.a), t.a + std::clamp(s.mod.currentNorm, std::min(ma, mb), std::max(ma, mb)) * (t.b - t.a), modTint(themes, s.mod, rt.colors.accent2));
      else if (x - slot.x > 3.0) ctx.fill_round_rect(BLRoundRect(slot.x + 2.0, cy - 1.3, x - slot.x - 2.0, 2.6, 1.3), BLRgba32(alpha(accent, hot ? 255 : 225)));
      mat.part(ctx, Part::Slide, x, cy, k, k);
      if (hot) frame(ctx, {x - 7.0 * k, cy - 9.5 * k, 14.0 * k, 19.0 * k}, 1.0, alpha(accent, 210), 1.2);
      ctx.fill_rect(x - 1.0, cy - 7.0 * k, 2.0, 14.0 * k, BLRgba32(accent));
    }
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    ctx.restore();
  }

  void wheel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double norm, bool sprung, bool hot) const override {
    rt.surfaces->surface(ctx, Shape::Well, box(r), 4.0, 0xff0a0908u);
    const RectF drum = r.inset(3.5, 3.5);
    rt.surfaces->surface(ctx, Shape::Wheel, box(drum), 2.0, 0xff4a4744u);
    if (sprung) for (double x : {r.x + 0.4, r.right() - 3.0}) line(ctx, x, r.cy(), x + 2.6, r.cy(), alpha(kIvory, 220), 1.4);
    // Kreska jedzie po walcu, więc przy krawędzi się spłaszcza.
    const double a = (0.5 - std::clamp(norm, 0.0, 1.0)) * 2.5, y = drum.cy() + std::sin(a) * drum.h * 0.5, th = std::max(1.6, 3.6 * std::cos(a));
    ctx.fill_rect(drum.x, y - th * 0.5 - 0.9, drum.w, th + 1.8, BLRgba32(0xb0000000u));
    ctx.fill_rect(drum.x, y - th * 0.5, drum.w, th, BLRgba32(hot ? 0xffffffffu : rt.colors.accent));
  }

  uint32_t cap(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool lit, bool hovered, uint32_t accent, bool quiet = false) const override {
    const RectF b = r.inset(1.0, 1.0);
    const double rad = std::min(3.0, b.h * 0.22);
    if (lit) {
      // Zwykły stan "włączone" świeci na kościano; kolor zostaje dla klawiszy o własnym znaczeniu (nagrywanie, wyciszenie).
      const uint32_t s = signal(accent);
      auto near = [&](uint32_t other) { return hueGap(s, other) < 0.45; };
      rt.surfaces->surface(ctx, Shape::Lit, box(b), rad, accent == 0 || toHsv(accent).s < 0.15 || near(rt.colors.accent) || near(rt.colors.accent2) ? 0xfff6e8c9u : mix(s, 0xfffff6e2u, 0.22f));
      return kInk;
    }
    uint32_t c = capColor(rt);
    if (quiet) c = mix(c, 0xff131212u, 0.35f);
    if (hovered) c = mix(c, 0xffffffffu, 0.14f);
    rt.surfaces->surface(ctx, Shape::Cap, box(b), rad, c);
    return kIvory;
  }

  void button(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s, uint32_t accent) const override {
    ctx.save();
    const uint32_t c = cap(ctx, rt, s.rect, s.active, s.hovered, accent, s.subtle);
    if (const Glyph g = waveOf(s.text); g != Glyph::None) glyph(ctx, g, s.rect.cx(), s.rect.cy(), std::min(18.0, s.rect.w - 10.0), std::min(8.0, s.rect.h - 9.0), c, 1.6);
    else label(ctx, themes, s.text, s.rect.cx(), s.rect.cy(), s.rect.w - 7.0, s.fontSize, c);
    ctx.restore();
  }

  void toggle(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s, const RectF& b, uint32_t accent) const override {
    ctx.save();
    std::string name = s.label;
    const std::string& state = s.on ? s.onText : s.offText;
    const Glyph g = switchGlyph(state, name);  // rysunek piły na klawiszu, pod nim samo "V1"
    if (g != Glyph::None) {
      const RectF k{b.cx() - std::min(b.w, 40.0) * 0.5, b.y, std::min(b.w, 40.0), b.h};
      glyph(ctx, g, k.cx(), k.cy(), std::min(19.0, k.w - 12.0), 8.5, cap(ctx, rt, k, s.on, s.hovered, 0), 1.7);
    } else if (state == "ON" || state == "OFF") {
      // Suwak: położenie i światło mówią to samo co dawny napis ON/OFF.
      const double w = std::min(b.w, 38.0), h = std::min(b.h, 17.0);
      const RectF slot{b.cx() - w * 0.5, b.cy() - h * 0.5, w, h};
      rt.surfaces->surface(ctx, Shape::Well, box(slot), 4.0, 0xff0d0c0bu);
      if (s.on) ctx.fill_round_rect(BLRoundRect(slot.x + 3.0, slot.y + 3.0, w * 0.5, h - 6.0, 2.0), BLRgba32(signal(accent)));
      else { ctx.set_stroke_width(1.3); ctx.stroke_circle(slot.right() - w * 0.27, slot.cy(), 2.4, BLRgba32(0xff6f6a62u)); }
      const RectF lever{s.on ? slot.right() - w * 0.5 - 1.0 : slot.x + 1.0, slot.y + 1.0, w * 0.5, h - 2.0};
      rt.surfaces->surface(ctx, Shape::Cap, box(lever), 2.6, s.hovered ? 0xfffaf2e0u : s.on ? 0xffeee3cbu : 0xffa39a88u);
      for (double d : {-2.6, 0.0, 2.6}) line(ctx, lever.cx() + d, lever.y + 4.0, lever.cx() + d, lever.bottom() - 4.0, 0x70201c16u, 1.0);
    } else {
      label(ctx, themes, state, b.cx(), b.cy(), b.w - 7.0, 9.2f, cap(ctx, rt, b, s.on, s.hovered, 0));
    }
    if (!name.empty()) label(ctx, themes, name, s.rect.cx(), b.bottom() + 8.0, s.rect.w - 1.0, 9.4f, rt.colors.text);
    ctx.restore();
  }

  void selector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s, const RectF& b) const override {
    const int n = static_cast<int>(s.options.size());
    if (n == 0) return;
    const int cols = s.columns > 1 ? s.columns : (s.vertical ? 1 : n), rows = (n + cols - 1) / cols;
    ctx.save();
    rt.surfaces->surface(ctx, Shape::Well, box(b), 4.0, 0xff0d0c0bu);
    const RectF in = b.inset(1.5, 1.5);
    const double cw = in.w / cols, ch = in.h / rows;
    // Jeden stopień pisma dla całego rzędu.
    float size = 9.4f;
    for (const auto& o : s.options)
      if (waveOf(o) == Glyph::None) {
        const double need = measureTextWidth(themes.makeSansFont(9.4f, true), o);
        if (need > cw - 5.0) size = std::min(size, 9.4f * static_cast<float>(std::max(0.74, (cw - 5.5) / need)));
      }
    for (int i = 0; i < n; ++i) {
      const RectF cell{in.x + (i % cols) * cw, in.y + (i / cols) * ch, cw, ch};
      const std::string& text = s.options[static_cast<size_t>(i)];
      const uint32_t c = cap(ctx, rt, cell, i == s.selectedIndex, i == s.hoveredIndex, 0);
      if (const Glyph g = waveOf(text); g != Glyph::None) glyph(ctx, g, cell.cx(), cell.cy(), std::min(18.0, cell.w - 9.0), std::clamp(cell.h - 6.0, 4.0, 8.5), c, cell.h < 13.0 ? 1.3 : 1.6);
      else label(ctx, themes, text, cell.cx(), cell.cy(), cell.w - 3.0, size, c);
    }
    ctx.restore();
  }

  void dropdown(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, bool open, bool hovered) const override {
    ctx.save();
    window(ctx, rt, r, 3.0);
    if (open || hovered) frame(ctx, r, 3.0, alpha(rt.colors.lcdText, open ? 230 : 130), 1.0);
    const bool arrow = r.w > 34.0;
    label(ctx, themes, text, r.x + 7.0, r.cy(), r.w - (arrow ? 24.0 : 10.0), 10.0f, hovered ? 0xffffffffu : rt.colors.lcdText, TextAlign::Left);
    if (arrow) drawIcon(ctx, IconKind::ChevDown, r.right() - 10.0, r.cy(), 8.0, rt.colors.lcdText);
    ctx.restore();
  }

  void whiteKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override {
    rt.surfaces->surface(ctx, Shape::Cap, BLRect(k.x + 0.6, k.y - 3.0, k.w - 1.2, k.h + 1.5), 2.4, lit ? mix(kKeyIvory, signal(press), 0.62f) : kKeyIvory);
    BLGradient g(BLLinearGradientValues(0, k.y, 0, k.y + 10.0));  // cień listwy nad klawiaturą
    g.add_stop(0.0, BLRgba32(0x90000000u));
    g.add_stop(1.0, BLRgba32(0x00000000u));
    ctx.fill_rect(k.x + 0.6, k.y - 3.0, k.w - 1.2, 13.0, g);
  }

  void blackKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override {
    rt.surfaces->part(ctx, Part::Black, k.cx(), k.cy(), k.w / 27.0, k.h / 52.0);
    if (lit) ctx.fill_round_rect(BLRoundRect(k.x + k.w * 0.10, k.y + 2.0, k.w * 0.80, k.h * 0.82, 2.0), BLRgba32(alpha(signal(press), 215)));
  }

  void scrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& leftBtn, const RectF& rightBtn, const RectF& track,
                 const RectF& thumb, bool hovLeft, bool hovRight, bool hovTrack) const override {
    rt.surfaces->surface(ctx, Shape::Well, box(track), 4.0, 0xff0d0c0bu);
    rt.surfaces->surface(ctx, Shape::Cap, box(thumb.inset(1.5, 1.5)), 3.0, hovTrack ? 0xfff6eddbu : 0xffd9ceb6u);
    for (double d : {-4.0, 0.0, 4.0}) line(ctx, thumb.cx() + d, thumb.y + 4.0, thumb.cx() + d, thumb.bottom() - 4.0, 0x70201c16u, 1.0);
    cap(ctx, rt, leftBtn, false, hovLeft, 0);
    cap(ctx, rt, rightBtn, false, hovRight, 0);
    drawIcon(ctx, IconKind::ChevLeft, leftBtn.cx(), leftBtn.cy(), 8.0, kIvory);
    drawIcon(ctx, IconKind::ChevRight, rightBtn.cx(), rightBtn.cy(), 8.0, kIvory);
  }

  void step(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& number, bool on, bool playing, uint32_t accent) const override {
    const RectF b = r.inset(1.0, 1.0);
    const uint32_t s = signal(accent);
    if (on || playing) rt.surfaces->surface(ctx, Shape::Lit, box(b), 3.5, playing ? 0xfffffaf0u : mix(s, 0xfffff6e2u, 0.12f));
    else rt.surfaces->surface(ctx, Shape::Cap, box(b), 3.5, mix(capColor(rt), s, 0.10f));
    if (!on && !playing) ctx.fill_round_rect(BLRoundRect(b.cx() - b.w * 0.22, b.y + 5.0, b.w * 0.44, 2.6, 1.3), BLRgba32(s));
    label(ctx, themes, number, b.cx(), on || playing ? b.cy() : b.cy() + 3.0, b.w - 3.0, 10.5f, on || playing ? kInk : kIvory);
  }

  void pad(BLContext& ctx, const BLPath& shape, double cx, double cy, double rad, uint32_t color, bool selected, bool hot) const override {
    const uint32_t s = signal(color);
    auto grown = [&](double k, double dy, auto fill) {
      ctx.save();
      ctx.translate(cx, cy + dy);
      ctx.scale(k);
      ctx.translate(-cx, -cy);
      fill();
      ctx.restore();
    };
    ctx.save();
    grown(1.0, 2.2, [&] { ctx.fill_path(shape, BLRgba32(0x73000000u)); });
    ctx.fill_path(shape, BLRgba32(0xff0d0c0bu));
    grown(0.965, 0.0, [&] { ctx.fill_path(shape, BLRgba32(selected ? s : hot ? alpha(s, 210) : mix(s, 0xff14110fu, 0.45f))); });  // świecąca szczelina
    BLGradient g(BLLinearGradientValues(cx - rad * 0.4, cy - rad, cx + rad * 0.4, cy + rad));
    g.add_stop(0.0, BLRgba32(selected ? mix(0xff56504au, s, 0.32f) : hot ? 0xff57524cu : 0xff48443fu));
    g.add_stop(1.0, BLRgba32(selected ? mix(0xff2b2825u, s, 0.22f) : 0xff262320u));
    grown(0.895, 0.0, [&] { ctx.fill_path(shape, BLRgba32(0xff100e0du)); });
    grown(0.875, 0.0, [&] { ctx.fill_path(shape, g); ctx.set_stroke_width(1.0); ctx.stroke_path(shape, BLRgba32(0x26ffffffu)); });
    ctx.restore();
  }

  void socket(BLContext& ctx, double cx, double cy, uint32_t ring, bool active) const override {
    const uint32_t s = signal(ring);
    ctx.fill_circle(cx + 0.6, cy + 1.6, 11.6, BLRgba32(0x66000000u));
    ctx.fill_circle(cx, cy, 11.0, BLRgba32(active ? s : mix(s, 0xff14110fu, 0.25f)));
    BLGradient g(BLConicGradientValues(cx, cy, 0.6));
    for (int i = 0; i <= 8; ++i) g.add_stop(i / 8.0, BLRgba32(i % 2 ? 0xff7d776cu : 0xffd8d1c2u));
    ctx.fill_circle(cx, cy, 8.6, g);
    ctx.fill_circle(cx, cy, 5.4, BLRgba32(0xff080706u));
    ctx.set_stroke_width(0.8);
    ctx.stroke_circle(cx, cy, 5.4, BLRgba32(0x99201c16u));
    if (active) ctx.fill_circle(cx, cy, 2.6, BLRgba32(s));
  }

  void noteField(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool playing, bool rest, bool strong, uint32_t accent, uint32_t mark) const override {
    // Ciemne okienko, akcentowane co cztery kroki; bieg sekwencji podświetla je od spodu.
    rt.surfaces->surface(ctx, playing ? Shape::Lit : Shape::Well, {r.x + 0.5, r.y + 0.5, r.w - 1.0, r.h - 1.0}, 3.5,
                         playing ? mix(accent, 0xff000000u, 0.35f) : rest ? glass : mix(rt.colors.sectionBg, 0xff000000u, strong ? 0.12f : 0.40f));
    if (!mark) return;
    ctx.set_stroke_width(1.6);
    ctx.stroke_round_rect(BLRoundRect(r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0, 3.5), BLRgba32(mark));
  }

  uint32_t capInk(const ResolvedTheme&, bool lit) const override { return lit ? kInk : kIvory; }
};
}  // namespace

const Skin* cockpitSkin() {
  static const CockpitSkin skin;  // same stałe, bez obiektów Blend2D
  return &skin;
}
} // namespace VibeVolt::Ui
