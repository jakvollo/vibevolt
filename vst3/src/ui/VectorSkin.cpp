// Motyw Vector: tylko płaskie kształty. Sekcję wyznacza jedna cienka linia i odstęp, nie ramka.
// Kolor znaczy "wartość" albo "włączone"; wszystko inne jest szarością. Zero cieni, gradientów i bitmap.
#include "Skin.h"

#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui {
namespace {
using namespace SkinKit;
constexpr uint32_t kInk = 0xfff2f4f6u, kDim = 0xff9ba2abu, kBg = 0xff0b0c0eu, kTile = 0xff121417u, kKey = 0xff1b1e22u, kKeyHot = 0xff282c32u,
                   kRail = 0xff2c3036u, kHair = 0xff30343au, kOnInk = 0xff0b0c0eu, kPaleInk = 0xff14161au, kPaleDim = 0xff4d545du;

struct VectorSkin final : Skin {
  VectorSkin() : Skin(kInk, kTile, 0xff24282du, 0xff5b626bu, 0xff3a3f46u, 2, true) { frameless = true; }

  static bool pale(const ResolvedTheme& rt) { return lum(rt.colors.sectionBg) > 0.5; }
  static uint32_t signal(uint32_t accent) {
    Hsv c = toHsv(accent);
    c.v = std::max(c.v, 0.96);
    c.s = std::min(c.s, 0.70);
    return fromHsv(c);
  }
  // Na jasnej płycie ten sam odcień musi być ciemniejszy, żeby cienka linia była widoczna.
  static uint32_t signal(const ResolvedTheme& rt, uint32_t accent) {
    if (!pale(rt)) return signal(accent);
    Hsv c = toHsv(accent);
    if (c.s < 0.12) return 0xff3a3f46u;
    return fromHsv({c.h, std::max(c.s, 0.80), std::min(c.v, 0.72)});
  }
  static uint32_t rail(const ResolvedTheme& rt) { return pale(rt) ? 0xffb9bec5u : kRail; }
  static uint32_t tile(const ResolvedTheme& rt) { return pale(rt) ? 0xffd9dde1u : kKey; }
  static void round(BLContext& ctx, const RectF& r, double rad, uint32_t c) { ctx.fill_round_rect(BLRoundRect(r.x, r.y, r.w, r.h, rad), BLRgba32(c)); }
  static void stroke(BLContext& ctx, double x0, double y0, double x1, double y1, uint32_t c, double w) {
    ctx.set_stroke_width(w);
    ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
    ctx.stroke_line(x0, y0, x1, y1, BLRgba32(c));
    ctx.set_stroke_caps(BL_STROKE_CAP_BUTT);
  }

  void palette(Palette& c) const override {
    c.accent = signal(c.accent);
    c.accent2 = signal(c.accent2);
    c.bg = c.header = c.cheek = kBg;
    c.panel = c.sectionBg = kTile;
    c.border = kHair;
    c.text = kInk;
    c.dim = kDim;
    c.lcdBg = kTile;
    c.lcdText = kInk;
  }
  void lightPlate(Palette& c) const override {
    c.panel = c.sectionBg = 0xffeceef0u;
    c.border = 0xffc3c8ceu;
    c.text = kPaleInk;
    c.dim = kPaleDim;
  }

  Track faderTrack(const FaderDrawSpec& s) const override {
    if (!s.vertical) return {s.rect.x + 4.0, std::max(s.rect.x + 12.0, s.rect.right() - 4.0)};
    const double top = s.rect.y + (s.showValueAbove ? 23.0 : 5.0), bot = s.rect.bottom() - (s.showLabelBelow && !s.label.empty() ? 23.0 : 5.0);
    return {top, std::max(top + 12.0, bot)};
  }

  void backdrop(BLContext& ctx, const ThemeEngine&, const ResolvedTheme&, double w, double h) const override { ctx.fill_rect(0, 0, w, h, BLRgba32(kBg)); }
  void window(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double radius) const override { round(ctx, r, radius, pale(rt) ? 0xff14161au : glass); }
  void tipPlate(BLContext& ctx, const ResolvedTheme&, const RectF& r) const override { round(ctx, r, 5.0, tip); }

  void panel(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& title, uint32_t accent) const override {
    const bool light = pale(rt), open = rt.plate && !light;  // open: sekcja na wspólnym tle, bez płytki
    if (!open) round(ctx, r, 5.0, light ? rt.colors.sectionBg : kTile);
    if (title.empty()) {
      // Kanał perkusji: sama linia działowa.
      if (open && r.w < 300.0) ctx.fill_rect(std::round(r.right() + 2.0), r.y + 4.0, 1.0, r.h - 8.0, BLRgba32(kHair));
      return;
    }
    if (open) ctx.fill_rect(r.x + 4.0, std::round(r.y + 1.0), r.w - 8.0, 1.0, BLRgba32(kHair));
    ctx.fill_rect(r.x + (open ? 4.0 : 8.0), std::round(r.y + 1.0), std::min(18.0, r.w * 0.3), open ? 1.0 : 2.0, BLRgba32(signal(rt, accent ? accent : rt.colors.accent)));
    label(ctx, themes, title, r.x + 8.0, r.y + 12.0, r.w - 14.0, 11.2f, rt.colors.text, TextAlign::Left);
  }

  // Biały jest zarezerwowany dla uchwytu i kropki, więc zakres kilku źródeł jest szary.
  static uint32_t span(uint32_t c) { return toHsv(c).s < 0.12 ? 0xff7d858eu : c; }

  void range(BLContext& ctx, double cx, double cy, double r, double a0, double sweep, const StudioModel::ModVisualRange& m, const ModTint& t) const {
    const double lo = std::clamp(std::min(m.minNorm, m.maxNorm), 0.0, 1.0), hi = std::clamp(std::max(m.minNorm, m.maxNorm), 0.0, 1.0);
    for (int i = 0; i < t.n; ++i) arc(ctx, cx, cy, r, a0 + sweep * (lo + (hi - lo) * i / t.n), sweep * (hi - lo) / t.n, 3.0, span(t.c[i]));
    const double na = a0 + sweep * std::clamp(m.currentNorm, lo, hi);
    ctx.fill_circle(cx + std::cos(na) * r, cy + std::sin(na) * r, 4.6, BLRgba32(kBg));
    ctx.fill_circle(cx + std::cos(na) * r, cy + std::sin(na) * r, 3.0, BLRgba32(0xffffffffu));
  }

  void knob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, uint32_t accent) const override {
    const double norm = std::clamp(s.norm, 0.0, 1.0);
    const bool hot = s.hovered || s.dragging;
    accent = signal(rt, accent);
    const double foot = s.label.empty() ? 0.0 : 15.0;
    double r = std::clamp(std::min(s.rect.w * 0.5 - 5.0, (s.rect.h - foot - 6.0) * 0.5), 8.0, 27.0);
    // Wartość mieszka w środku pierścienia; w małym pierścieniu schodzi pod niego.
    const bool inside = r >= 18.0, below = !inside && !s.valueText.empty();
    if (below) r = std::clamp(std::min(s.rect.w * 0.5 - 5.0, (s.rect.h - foot - 19.0) * 0.5), 7.0, 17.0);
    const double used = 2.0 * r + 6.0 + foot + (below ? 13.0 : 0.0);
    const double cx = s.rect.cx(), cy = s.rect.y + 3.0 + r + std::max(0.0, (s.rect.h - used) * 0.4);
    const double a0 = 0.75 * kPi, sweep = 1.5 * kPi, va = a0 + norm * sweep, zero = a0 + (s.bipolar ? 0.5 : 0.0) * sweep;
    ctx.save();
    if (hot) ctx.fill_circle(cx, cy, r - 4.0, BLRgba32(tile(rt)));
    arc(ctx, cx, cy, r, a0, sweep, 2.0, rail(rt));
    if (s.mod.active) range(ctx, cx, cy, r, a0, sweep, s.mod, modTint(themes, s.mod, rt.colors.accent2));
    else arc(ctx, cx, cy, r, std::min(va, zero), std::abs(va - zero), 3.0, accent);
    const double c = std::cos(va), n = std::sin(va);
    stroke(ctx, cx + c * (r - 5.0), cy + n * (r - 5.0), cx + c * (r + 2.0), cy + n * (r + 2.0), rt.colors.text, 2.4);
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    double y = cy + r + 1.0;
    if (const Glyph g = waveOf(s.valueText); inside && g != Glyph::None) glyph(ctx, g, cx, cy, 18.0, 8.5, rt.colors.text, 1.6);
    else if (inside) label(ctx, themes, s.valueText, cx, cy, 2.0 * r - 11.0, r > 23.0 ? 10.4f : 9.2f, rt.colors.text);
    if (below) { label(ctx, themes, s.valueText, cx, y + 6.5, s.rect.w - 2.0, 9.4f, rt.colors.text); y += 13.0; }
    if (!s.label.empty()) label(ctx, themes, s.label, cx, std::min(y + 6.5, s.rect.bottom() - 5.0), s.rect.w - 2.0, 9.4f, hot ? rt.colors.text : rt.colors.dim);
    ctx.restore();
  }

  void fader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, uint32_t accent) const override {
    const double norm = std::clamp(s.norm, 0.0, 1.0);
    const bool hot = s.hovered || s.dragging, v = s.vertical;
    accent = signal(rt, accent);
    const Track t = faderTrack(s);
    const double fixed = v ? std::round(s.rect.cx()) : std::round(s.rect.cy());
    const double lo = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), hi = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
    auto at = [&](double f) { return v ? t.b - f * (t.b - t.a) : t.a + f * (t.b - t.a); };
    auto run = [&](double a, double b, double w, uint32_t c) {
      const double from = std::min(a, b), len = std::abs(b - a);
      if (len < 0.3) return;
      if (v) round(ctx, {fixed - w * 0.5, from, w, len}, std::min(w, len) * 0.5, c);
      else round(ctx, {from, fixed - w * 0.5, len, w}, std::min(w, len) * 0.5, c);
    };
    ctx.save();
    run(t.a, t.b, 2.0, rail(rt));
    if (s.mod.active) {
      const ModTint tint = modTint(themes, s.mod, rt.colors.accent2);
      for (int i = 0; i < tint.n; ++i) run(at(lo + (hi - lo) * i / tint.n), at(lo + (hi - lo) * (i + 1) / tint.n), 4.0, span(tint.c[i]));
    } else {
      run(at(0.0), at(norm), 4.0, accent);
    }
    // Uchwyt: jedna kreska w poprzek toru.
    const double half = (v ? std::clamp(s.rect.w * 0.26, 6.0, 11.0) : std::clamp(s.rect.h * 0.32, 5.0, 8.0)) + (hot ? 1.5 : 0.0), p = at(norm);
    const RectF grip = v ? RectF{fixed - half, p - 2.0, half * 2.0, 4.0} : RectF{p - 2.0, fixed - half, 4.0, half * 2.0};
    round(ctx, grip.inset(-2.0, -2.0), 3.5, pale(rt) ? rt.colors.sectionBg : rt.plate ? kBg : kTile);
    round(ctx, grip, 2.0, hot ? accent : rt.colors.text);
    if (s.mod.active) {
      const double m = at(std::clamp(s.mod.currentNorm, lo, hi));
      ctx.fill_circle(v ? fixed : m, v ? m : fixed, 5.0, BLRgba32(kBg));
      ctx.fill_circle(v ? fixed : m, v ? m : fixed, 3.3, BLRgba32(0xffffffffu));
    }
    if (v && s.showValueAbove) label(ctx, themes, s.valueText, s.rect.cx(), s.rect.y + 7.0, s.rect.w - 1.0, 9.8f, rt.colors.text);
    if (v && s.showLabelBelow && !s.label.empty()) label(ctx, themes, s.label, s.rect.cx(), s.rect.bottom() - 7.0, s.rect.w - 1.0, 9.6f, hot ? rt.colors.text : rt.colors.dim);
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    ctx.restore();
  }

  void wheel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double norm, bool sprung, bool hot) const override {
    round(ctx, r, 5.0, hot ? kKeyHot : kKey);
    if (sprung) ctx.fill_rect(r.x + 5.0, r.cy() - 0.5, r.w - 10.0, 1.0, BLRgba32(0xff4a5058u));
    const double y = r.bottom() - 6.0 - std::clamp(norm, 0.0, 1.0) * (r.h - 12.0);
    round(ctx, {r.x + 4.0, y - 2.0, r.w - 8.0, 4.0}, 2.0, rt.colors.accent);
  }

  // Jedna reguła dla wszystkich klawiszy: szara płytka = można kliknąć, pełny kolor = włączone.
  uint32_t cap(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool lit, bool hovered, uint32_t accent, bool quiet = false) const override {
    const RectF b = r.inset(0.5, 0.5);
    const double rad = std::min(4.0, b.h * 0.25);
    if (lit) {
      const uint32_t c = signal(accent ? accent : rt.colors.accent);
      round(ctx, b, rad, hovered ? mix(c, 0xffffffffu, 0.25f) : c);
      return kOnInk;
    }
    const bool light = pale(rt);
    if (light) round(ctx, b, rad, hovered ? 0xffc9ced4u : 0xffd9dde1u);
    else if (!quiet || hovered) round(ctx, b, rad, hovered ? kKeyHot : kKey);
    return light ? kPaleInk : quiet && !hovered ? kDim : kInk;
  }

  void button(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s, uint32_t accent) const override {
    ctx.save();
    const uint32_t c = cap(ctx, rt, s.rect, s.active, s.hovered, accent, s.subtle);
    if (const Glyph g = waveOf(s.text); g != Glyph::None) glyph(ctx, g, s.rect.cx(), s.rect.cy(), std::min(17.0, s.rect.w - 10.0), std::min(7.5, s.rect.h - 9.0), c, 1.5);
    else label(ctx, themes, s.text, s.rect.cx(), s.rect.cy(), s.rect.w - 7.0, s.fontSize, c);
    ctx.restore();
  }

  void toggle(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s, const RectF& b, uint32_t accent) const override {
    ctx.save();
    if (rt.plate) accent = rt.colors.accent;  // na instrumencie jeden akcent
    std::string name = s.label;
    const std::string& state = s.on ? s.onText : s.offText;
    if (const Glyph g = switchGlyph(state, name); g != Glyph::None) {
      const RectF k{b.cx() - std::min(b.w, 40.0) * 0.5, b.y, std::min(b.w, 40.0), b.h};
      glyph(ctx, g, k.cx(), k.cy(), std::min(18.0, k.w - 12.0), 8.0, cap(ctx, rt, k, s.on, s.hovered, accent), 1.5);
    } else if (state == "ON" || state == "OFF") {
      const double h = std::min(b.h, 14.0), w = h * 1.9;
      const RectF pill{b.cx() - w * 0.5, b.cy() - h * 0.5, w, h};
      round(ctx, pill, h * 0.5, s.on ? signal(accent) : pale(rt) ? 0xffaab0b8u : s.hovered ? 0xff4a5058u : 0xff363b42u);
      ctx.fill_circle(s.on ? pill.right() - h * 0.5 : pill.x + h * 0.5, pill.cy(), h * 0.5 - 2.4, BLRgba32(s.on ? kOnInk : pale(rt) ? 0xffffffffu : 0xffc3c8ceu));
    } else {
      label(ctx, themes, state, b.cx(), b.cy(), b.w - 6.0, 9.4f, cap(ctx, rt, b, s.on, s.hovered, accent));
    }
    if (!name.empty()) label(ctx, themes, name, s.rect.cx(), b.bottom() + 8.0, s.rect.w - 1.0, 9.4f, rt.colors.dim);
    ctx.restore();
  }

  void selector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s, const RectF& b) const override {
    const int n = static_cast<int>(s.options.size());
    if (n == 0) return;
    const int cols = s.columns > 1 ? s.columns : (s.vertical ? 1 : n), rows = (n + cols - 1) / cols;
    ctx.save();
    round(ctx, b, 4.0, tile(rt));
    const double cw = b.w / cols, ch = b.h / rows;
    float size = 9.6f;  // jeden stopień pisma dla całego rzędu
    for (const auto& o : s.options)
      if (waveOf(o) == Glyph::None) {
        const double need = measureTextWidth(themes.makeSansFont(9.6f, true), o);
        if (need > cw - 5.0) size = std::min(size, 9.6f * static_cast<float>(std::max(0.74, (cw - 5.5) / need)));
      }
    for (int i = 0; i < n; ++i) {
      const RectF cell{b.x + (i % cols) * cw, b.y + (i / cols) * ch, cw, ch};
      const std::string& text = s.options[static_cast<size_t>(i)];
      uint32_t c = pale(rt) ? (i == s.hoveredIndex ? kPaleInk : kPaleDim) : i == s.hoveredIndex ? kInk : kDim;
      if (i == s.selectedIndex) { round(ctx, cell, 4.0, signal(s.accent ? s.accent : rt.colors.accent)); c = kOnInk; }
      if (const Glyph g = waveOf(text); g != Glyph::None) glyph(ctx, g, cell.cx(), cell.cy(), std::min(17.0, cell.w - 9.0), std::clamp(cell.h - 7.0, 4.0, 8.0), c, cell.h < 13.0 ? 1.3 : 1.5);
      else label(ctx, themes, text, cell.cx(), cell.cy(), cell.w - 3.0, size, c);
    }
    ctx.restore();
  }

  void dropdown(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, bool open, bool hovered) const override {
    ctx.save();
    round(ctx, r, std::min(4.0, r.h * 0.25), pale(rt) ? 0xffd9dde1u : open || hovered ? kKeyHot : kKey);
    const bool arrow = r.w > 34.0;
    label(ctx, themes, text, r.x + 8.0, r.cy(), r.w - (arrow ? 25.0 : 11.0), 10.2f, pale(rt) ? kPaleInk : kInk, TextAlign::Left);
    if (arrow) drawIcon(ctx, IconKind::ChevDown, r.right() - 10.0, r.cy(), 7.0, open ? rt.colors.accent : rt.colors.dim);
    ctx.restore();
  }

  // Ciemna klawiatura: cienki kontur w kolorze instrumentu i linia przy krawędzi, wciśnięty klawisz świeci cały.
  static void darkKey(BLContext& ctx, const RectF& k, uint32_t body, uint32_t lit, uint32_t accent) {
    round(ctx, k, 2.0, lit ? lit : mix(body, accent, 0.42f));
    if (lit) return;
    round(ctx, k.inset(1.0, 1.0), 1.4, body);
    round(ctx, {k.x + 3.0, k.bottom() - 4.0, k.w - 6.0, 2.0}, 1.0, accent);
  }
  void whiteKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override {
    darkKey(ctx, {k.x + 0.5, k.y, k.w - 1.0, k.h - 1.0}, 0xff101216u, lit ? signal(press) : 0, signal(rt.colors.accent));
  }
  void blackKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override {
    darkKey(ctx, k, 0xff050607u, lit ? signal(press) : 0, signal(rt.colors.accent));
  }

  void scrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& leftBtn, const RectF& rightBtn, const RectF& track,
                 const RectF& thumb, bool hovLeft, bool hovRight, bool hovTrack) const override {
    round(ctx, {track.x, track.cy() - 1.0, track.w, 2.0}, 1.0, kRail);
    round(ctx, {thumb.x, thumb.cy() - 3.0, thumb.w, 6.0}, 3.0, hovTrack ? kInk : 0xff7b838cu);
    drawIcon(ctx, IconKind::ChevLeft, leftBtn.cx(), leftBtn.cy(), 8.0, cap(ctx, rt, leftBtn, false, hovLeft, 0));
    drawIcon(ctx, IconKind::ChevRight, rightBtn.cx(), rightBtn.cy(), 8.0, cap(ctx, rt, rightBtn, false, hovRight, 0));
  }

  void step(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme&, const RectF& r, const std::string& number, bool on, bool playing, uint32_t accent) const override {
    round(ctx, r.inset(0.5, 0.5), 4.0, playing ? 0xffffffffu : on ? signal(accent) : kKey);
    label(ctx, themes, number, r.cx(), r.cy(), r.w - 4.0, 10.5f, on || playing ? kOnInk : kDim);
  }

  bool channelKey(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, uint32_t color, bool selected, bool hovered) const override {
    const uint32_t c = cap(ctx, rt, r, selected, hovered, color);
    label(ctx, themes, text, r.cx(), r.cy(), r.w - 6.0, 10.0f, selected ? c : signal(rt, color));
    return true;
  }

  void pad(BLContext& ctx, const BLPath& shape, double cx, double cy, double, uint32_t color, bool selected, bool hot) const override {
    const uint32_t s = signal(color);
    ctx.save();
    ctx.translate(cx, cy);
    ctx.scale(0.97);
    ctx.translate(-cx, -cy);
    ctx.fill_path(shape, BLRgba32(selected ? mix(kKey, s, 0.22f) : hot ? kKeyHot : kKey));
    ctx.set_stroke_width(selected ? 2.5 : 1.5);
    ctx.stroke_path(shape, BLRgba32(selected || hot ? s : alpha(s, 150)));
    ctx.restore();
  }

  void socket(BLContext& ctx, double cx, double cy, uint32_t ring, bool active) const override {
    const uint32_t s = signal(ring);
    ctx.fill_circle(cx, cy, 9.5, BLRgba32(kBg));
    ctx.set_stroke_width(2.0);
    ctx.stroke_circle(cx, cy, 8.5, BLRgba32(active ? s : alpha(s, 170)));
    ctx.fill_circle(cx, cy, active ? 4.5 : 2.0, BLRgba32(active ? s : 0xff5b626bu));
  }

  void noteField(BLContext& ctx, const ResolvedTheme&, const RectF& r, bool playing, bool rest, bool strong, uint32_t accent, uint32_t mark) const override {
    round(ctx, r.inset(0.5, 0.5), 4.0, playing ? mix(signal(accent), kBg, 0.55f) : rest ? 0xff0f1113u : strong ? 0xff24282du : kKey);
    if (mark) frame(ctx, r.inset(0.5, 0.5), 4.0, mark, 1.5);
  }

  uint32_t capInk(const ResolvedTheme&, bool lit) const override { return lit ? kOnInk : kInk; }
};
}  // namespace

const Skin* vectorSkin() {
  static const VectorSkin skin;  // same stałe, bez obiektów Blend2D
  return &skin;
}
}  // namespace VibeVolt::Ui
