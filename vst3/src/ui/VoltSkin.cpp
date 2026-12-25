// Motyw VOLT: jedna satynowa płyta z grafitu, na niej nadruk nawiązujący do charakteru instrumentu,
// czarna guma i światło jako prąd w szczelinach: bez modulacji świeci wartość, z modulacją jej zakres
// w kolorach źródeł i mocniejszy punkt w miejscu, w którym modulacja jest teraz. Rdzeń światła jest jasny,
// kolor niesie poświata.
#include "Skin.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace VibeVolt::Ui {
namespace {
using namespace SkinKit;
using Shape = SkinSurfaces::Shape;
using Part = SkinSurfaces::Part;
constexpr uint32_t kSheet = 0xff1d1f22u, kInk = 0xffeef0f1u, kDimInk = 0xffa4a9aeu, kDark = 0xff06100fu, kKey = 0xff2d3034u,
                   kSlot = 0xff07080au, kGlass = 0xff050607u, kAmber = 0xffffb02au, kPointer = 0xfff6f8f8u, kIvoryKey = 0xffe4e5e4u;

// ---------------------------------------------------------------- nadruki instrumentów
// Druk na płycie. Każdy instrument ma własny znak graficzny, ale te same miejsca: tytuł sekcji, tło sekcji i dolny pas.
enum class Print { Rule, Bars, Signal, Blocks, Bands, Dividers, Double, Diagram, Tags, Pinstripe, Rings, Registers, Membrane, Orbits, Slab, Belt, Channels, Mesh };
struct Plate {
  std::string_view id;
  Print print;
  uint32_t line;  // farba kresek; 0 = przygaszony akcent
  double wood;    // szerokość drewnianych boków
};
constexpr uint32_t kSilver = 0xffc4c6c8u, kBlue = 0xff3f7fc4u, kRed = 0xffc23b58u;
constexpr Plate kPlates[] = {
    {"shlol", Print::Bars, 0xff4b5056u, 0}, {"xpanda", Print::Signal, 0xff5fa8d8u, 0}, {"d808", Print::Blocks, 0, 0},
    {"modelv", Print::Dividers, kSilver, 12}, {"profit5", Print::Double, kSilver, 13}, {"strina", Print::Registers, 0, 11}, {"leandrum", Print::Channels, 0, 11},
    {"carp2600", Print::Diagram, kSilver, 0}, {"mvs20", Print::Tags, kSilver, 0}, {"v303", Print::Slab, kSilver, 0}, {"d909", Print::Belt, 0, 0},
    {"vp8000", Print::Rings, 0, 0}, {"xd7", Print::Membrane, 0, 0}, {"vuno106", Print::Bands, kBlue, 0}, {"ovxa", Print::Pinstripe, kBlue, 0}, {"vdsv", Print::Mesh, 0, 0}, {"wc259", Print::Orbits, 0, 0}};
const Plate* plateOf(const ResolvedTheme& rt) {
  if (rt.plate)
    for (const Plate& p : kPlates)
      if (p.id == rt.plate) return &p;
  return nullptr;
}
constexpr uint32_t kBeats[4] = {0xffe5402fu, 0xfff0782au, 0xfff3c22eu, 0xffe9ebecu};  // czwórki kroków 8008

bool pale(const ResolvedTheme& rt) { return lum(rt.colors.sectionBg) > 0.5; }

// Kolor światła: nasycony i jasny, bez względu na to, jaki przyszedł z widoku.
uint32_t vivid(uint32_t accent) {
  Hsv c = toHsv(accent);
  if (c.s < 0.15) return 0xfff2f4f5u;
  c.s = std::clamp(c.s, 0.55, 0.84);
  c.v = 1.0;
  return fromHsv(c);
}
uint32_t litInk(uint32_t face) { return lum(face) < 0.56 ? 0xffffffffu : kDark; }
// Klawisze świecą akcentem instrumentu; własny kolor zostaje tylko tam, gdzie coś znaczy (nagrywanie, start, ostrzeżenie).
uint32_t faceColor(const ResolvedTheme& rt, uint32_t accent) {
  const uint32_t own = vivid(rt.colors.accent);
  if (accent == 0 || toHsv(accent).s < 0.45) return own;
  return hueGap(accent, 0xffff0000u) < 0.35 || hueGap(accent, 0xff00ff00u) < 0.60 || hueGap(accent, kAmber) < 0.30 ? vivid(accent) : own;
}

const BLImage& woodTile() {  // ciemny orzech: słoje z kilku nałożonych fal o różnej gęstości
  static thread_local const BLImage tile = [] {
    constexpr int w = 64, h = 512;
    BLImage out(w, h, BL_FORMAT_PRGB32);
    BLImageData to{};
    out.make_mutable(&to);
    const double step = 2.0 * kPi / h;
    uint32_t seed = 11;
    for (int y = 0; y < h; ++y) {
      auto* d = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(to.pixel_data) + y * to.stride);
      for (int x = 0; x < w; ++x) {
        const double warp = 2.6 * std::sin(y * step * 2 + x * .05) + 1.3 * std::sin(y * step * 5 + 1.7);
        const double ring = std::sin((x + warp * 3.1) * .55) * .5 + std::sin((x + warp) * 1.37 + 2.0) * .3 + std::sin((x + warp * 2) * 2.9) * .2;
        seed = 1664525u * seed + 1013904223u;
        const double v = 1.0 + ring * .22 + (int((seed >> 24) % 13) - 6) * .006;
        const auto ch = [v](int base) { return uint32_t(std::clamp(int(std::lround(base * v)), 0, 255)); };
        d[x] = 0xff000000u | (ch(118) << 16) | (ch(74) << 8) | ch(46);
      }
    }
    return out;
  }();
  return tile;
}
void wood(BLContext& ctx, const RectF& r) {
  BLPattern p(woodTile(), BL_EXTEND_MODE_REPEAT);
  p.translate(r.x, r.y);
  ctx.fill_round_rect(BLRoundRect(r.x, r.y, r.w, r.h, 3.0), p);
  BLGradient g(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
  g.add_stop(0.0, BLRgba32(0x26ffffffu));
  g.add_stop(0.04, BLRgba32(0x06ffffffu));
  g.add_stop(1.0, BLRgba32(0x50000000u));
  ctx.fill_round_rect(BLRoundRect(r.x, r.y, r.w, r.h, 3.0), g);
  frame(ctx, r, 3.0, 0x90000000u, 1.0);
}

// ---------------------------------------------------------------- światło w szczelinach
void halo(BLContext& ctx, double x, double y, double rx, double ry, uint32_t c, int a) {
  BLGradient g(BLRadialGradientValues(0, 0, 0, 0, 1));
  g.add_stop(0.0, BLRgba32(alpha(c, a)));
  g.add_stop(0.45, BLRgba32(alpha(c, a / 2)));
  g.add_stop(1.0, BLRgba32(alpha(c, 0)));
  ctx.save();
  ctx.translate(x, y);
  ctx.scale(rx, ry);
  ctx.fill_circle(0, 0, 1, g);
  ctx.restore();
}
// Światło szczeliny: bez modulacji pokazuje wartość, z modulacją jej zakres i mocniejszy punkt tam, gdzie jest teraz.
using Light = SkinSurfaces::Light;
Light glow(Light::Path path, const ModTint& t, bool modulated, bool hot) {
  Light l{};
  l.path = path;
  l.level = modulated ? 0.55 : hot ? 0.95 : 0.70;
  l.peak = modulated ? 2.6 : -1.0;
  l.spill = modulated;
  l.colors = t.n;
  for (int i = 0; i < t.n; ++i) l.color[i] = t.c[i];
  return l;
}

// Kilka źródeł poza trybem SPLIT świeci wspólną bielą, więc ich kolory pokazują kropki pod podpisem.
bool sourceDots(BLContext& ctx, const ThemeEngine& themes, const StudioModel::ModVisualRange& m, double cx, double y) {
  if (!m.active || m.sourceCount < 2 || themes.multiMacroMode() == MultiMacroColorMode::SplitColors) return false;
  const int n = std::min(m.sourceCount, 6);
  for (int i = 0; i < n; ++i) ctx.fill_circle(cx + (i - (n - 1) * 0.5) * 5.5, y, 1.6, BLRgba32(vivid(m.sourceColors[static_cast<size_t>(i)])));
  return true;
}

// Światło kładzione po nasadce, żeby jej cień go nie gasił. Pod samą nasadką guma je rozprasza,
// więc miejsce modulacji widać w każdym położeniu.
template<class Draw>
void shine(BLContext& ctx, const RectF& all, const RectF& cap, bool under, Draw draw) {
  const bool vertical = all.h > all.w;
  const RectF parts[3] = {vertical ? RectF{all.x, all.y, all.w, cap.y - all.y} : RectF{all.x, all.y, cap.x - all.x, all.h},
                          vertical ? RectF{all.x, cap.bottom(), all.w, all.bottom() - cap.bottom()} : RectF{cap.right(), all.y, all.right() - cap.right(), all.h},
                          cap.inset(1.0, 1.0)};
  for (int i = 0; i < 3; ++i) {
    if (parts[i].w < 0.5 || parts[i].h < 0.5 || (i == 2 && !under)) continue;
    ctx.save();
    ctx.clip_to_rect(box(parts[i]));
    draw(i == 2);
    ctx.restore();
  }
}

// Napis dociśnięty do gumy: cień krawędzi wgłębienia i farba z fakturą nasadki.
void stamp(BLContext& ctx, const ThemeEngine& themes, const SkinSurfaces& mat, const RectF& key, const std::string& s, double x, double y, double maxW,
           float size, uint32_t c) {
  if (s.empty()) return;
  BLFont f = themes.makeSansFont(size, true);
  double w = measureTextWidth(f, s);
  if (w > maxW) {
    size *= static_cast<float>(std::max(0.74, (maxW - 0.5) / w));
    f = themes.makeSansFont(size, true);
    w = measureTextWidth(f, s);
  }
  const bool plain = std::all_of(s.begin(), s.end(), [](char ch) { return static_cast<unsigned char>(ch) < 0x80; });
  if (!plain || w > maxW + 1.0) return drawText(ctx, f, s, x, y, maxW, c, TextAlign::Center);
  const BLFontMetrics fm = f.metrics();
  const BLPoint at(x - w * 0.5, y + (fm.ascent - fm.descent) * 0.5);
  if (lum(c) > 0.5) ctx.fill_utf8_text(BLPoint(at.x - 0.35, at.y - 0.75), f, s.data(), s.size(), BLRgba32(0x85000000u));
  ctx.save();
  ctx.set_fill_style(mat.ink(ctx, key.x, key.y, c), BL_CONTEXT_STYLE_TRANSFORM_MODE_NONE);
  ctx.fill_utf8_text(at, f, s.data(), s.size());
  ctx.restore();
}

struct VoltSkin final : Skin {
  VoltSkin() : Skin(kInk, kGlass, 0xff26292du, 0xff80868cu, 0xff43484eu, 2, true) {}

  void palette(Palette& c) const override {
    const uint32_t accent = c.accent;
    c.accent = vivid(accent);
    c.accent2 = hueGap(accent, kAmber) < 0.55 && toHsv(accent).s > 0.15 ? 0xfff2f4f5u : kAmber;
    c.bg = c.header = c.cheek = 0xff15171au;
    c.panel = c.sectionBg = kSheet;
    c.border = 0xff43474du;
    c.text = kInk;
    c.dim = kDimInk;
    c.lcdBg = kGlass;
    c.lcdText = 0xfff4f7f8u;
  }
  void lightPlate(Palette& c) const override {
    c.panel = 0xffb9bdc0u;
    c.sectionBg = 0xffc6c9cbu;
    c.border = 0xff7b8187u;
    c.text = 0xff101214u;
    c.dim = 0xff33383du;
  }
  uint32_t capInk(const ResolvedTheme& rt, bool lit) const override { return lit ? litInk(vivid(rt.colors.accent)) : kInk; }

  Track faderTrack(const FaderDrawSpec& s) const override {
    if (!s.vertical) return {s.rect.x + 9.0, std::max(s.rect.x + 17.0, s.rect.right() - 9.0)};
    const double top = s.rect.y + (s.showValueAbove ? 18.0 : 4.0), bot = s.rect.bottom() - (s.showLabelBelow && !s.label.empty() ? 19.0 : 4.0);
    const double half = std::min(std::clamp(s.rect.w * 0.62, 12.0, 27.0) * (16.0 / 27.0), std::max(5.0, (bot - top) * 0.15));
    return {top + half, std::max(top + half + 12.0, bot - half)};
  }

  void backdrop(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, double w, double h) const override {
    themes.skinSurfaces().surface(ctx, Shape::Chassis, BLRect(0, 0, w, h), 0, rt.colors.bg);
  }
  void window(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double radius = 3.0) const override {
    rt.surfaces->surface(ctx, Shape::Well, box(r), radius, kGlass);
  }

  // ---------------------------------------------------------------- płyta i druk
  static uint32_t lineInk(const ResolvedTheme& rt, const Plate* p, uint32_t accent) {
    return p && p->line ? p->line : mix(vivid(accent ? accent : rt.colors.accent), kSheet, 0.18f);
  }

  RectF stage(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& name) const override {
    const Plate* p = plateOf(rt);
    if (!p) return r;
    const RectF sheet{r.x - 7.0, r.y - 4.0, r.w + 14.0, r.h + 8.0};
    themes.skinSurfaces().surface(ctx, Shape::Satin, box(sheet), 6.0, kSheet);
    double left = r.x, right = r.right();
    if (p->wood > 0.0) {
      wood(ctx, {sheet.x + 1.0, sheet.y + 1.0, p->wood, sheet.h - 2.0});
      wood(ctx, {sheet.right() - 1.0 - p->wood, sheet.y + 1.0, p->wood, sheet.h - 2.0});
      left += p->wood - 4.0;
      right -= p->wood - 4.0;
    }
    // Dolny pas: nazwa instrumentu i jego znak.
    const RectF body{left, r.y, right - left, r.h - 26.0};
    const double y = body.bottom() + 16.0;
    const BLFont big = themes.makeSansFont(21.0f, true);
    const bool drawn = p->print == Print::Blocks;  // napis rysowany, nie z kroju
    const double nameW = drawn ? kNumeralsW : measureTextWidth(big, name), nameX = right - nameW - 10.0, to = nameX - 14.0;
    ctx.save();
    ctx.translate(nameX, y);
    ctx.skew(-0.16, 0.0);
    if (drawn) numerals8008(ctx);
    else drawText(ctx, big, name, 0.0, 0.0, nameW + 20.0, kInk, TextAlign::Left);
    ctx.restore();
    const uint32_t c = lineInk(rt, p, 0);
    if (p->print == Print::Blocks) {
      const double w = (to - left - 4.0) / 4.0;
      for (int i = 0; i < 4; ++i) ctx.fill_rect(left + 4.0 + w * i, y - 3.0, w - 3.0, 6.0, BLRgba32(kBeats[i]));
    } else if (p->print == Print::Bars) {
      const struct { uint32_t c; double w; } bands[] = {{0xff2763a0u, 0.36}, {0xffa83253u, 0.28}, {0xff4b5056u, 0.36}};
      double x = left + 4.0;
      for (const auto& b : bands) { const double w = (to - left - 4.0) * b.w; ctx.fill_rect(x, y - 3.0, w - 3.0, 6.0, BLRgba32(b.c)); x += w; }
    } else if (p->print == Print::Signal) {
      line(ctx, left + 4.0, y, to - 8.0, y, c, 2.0);
      arrow(ctx, to, y, 6.0, c);
    } else {
      footer(ctx, p->print, left + 4.0, to, y, c);
    }
    if (p->print == Print::Rings) {
      // Szeroki łuk przez oscylatory, prawie w kolorze płyty.
      ctx.save();
      ctx.clip_to_rect(BLRect(left, r.y, right - left, body.h));
      for (int i = 0; i < 3; ++i) {
        ctx.set_stroke_width(i ? 2.0 : 30.0);
        ctx.stroke_circle(r.cx(), r.y + 640.0, 540.0 - i * 26.0, BLRgba32(alpha(c, i ? 40 : 20)));
      }
      ctx.restore();
    } else if (p->print == Print::Mesh) {
      mesh(ctx, {left, r.y, right - left, body.h - 94.0}, c);  // do górnej krawędzi sekwencera
    }
    return body;
  }

  // Techniczne cyfry 8008: ósemka ma lewy bok prawie prosty, więc stoi w pół drogi do litery B (życzenie autora).
  static constexpr double kNumeralsW = 4.0 * 14.3 + 3.0 * 2.8;
  static void numerals8008(BLContext& ctx) {
    constexpr double w = 14.3, h = 15.5, t = 3.1, m = h * 0.5, o = t * 0.42, top = -h * 0.5;
    BLPath p;
    // Prostokąt o czterech różnych narożnikach; otwory idą w drugą stronę, więc wycinają się same.
    auto box = [&](double x0, double y0, double x1, double y1, double tl, double tr, double br, double bl, bool hole) {
      const BLPoint c[4][3] = {{{x0, y0 + tl}, {x0, y0}, {x0 + tl, y0}}, {{x1 - tr, y0}, {x1, y0}, {x1, y0 + tr}},
                               {{x1, y1 - br}, {x1, y1}, {x1 - br, y1}}, {{x0 + bl, y1}, {x0, y1}, {x0, y1 - bl}}};
      for (int i = 0; i < 4; ++i) {
        const BLPoint* k = c[hole ? 3 - i : i];
        const BLPoint &a = k[hole ? 2 : 0], &b = k[hole ? 0 : 2];
        if (i) p.line_to(a); else p.move_to(a);
        p.arc_quadrant_to(k[1], b);
      }
      p.close();
    };
    for (int i = 0; i < 4; ++i) {
      const double x = i * (w + 2.8);
      if (i == 1 || i == 2) {
        box(x, top, x + w, top + h, 4.2, 4.2, 4.2, 4.2, false);
        box(x + t, top + t, x + w - t, top + h - t, 1.6, 1.6, 1.6, 1.6, true);
      } else {
        box(x + 0.35, top, x + w - 0.4, top + m + o, 2.0, 3.6, 1.7, 1.0, false);
        box(x, top + m - o, x + w, top + h, 1.0, 1.7, 3.6, 2.0, false);
        box(x + t, top + t, x + w - 0.4 - t, top + m - o, 0.6, 1.2, 0.8, 0.0, true);
        box(x + t, top + m + o, x + w - t, top + h - t, 0.0, 0.8, 1.2, 0.6, true);
      }
    }
    ctx.fill_path(p, BLRgba32(kInk));
  }

  // Dolny pas powtarza znak instrumentu w poziomie.
  static void footer(BLContext& ctx, Print print, double a, double b, double y, uint32_t c) {
    const double w = b - a;
    switch (print) {
      case Print::Bands:
        ctx.fill_rect(a, y - 3.5, w, 4.0, BLRgba32(kBlue));
        ctx.fill_rect(a, y + 2.0, w, 2.0, BLRgba32(kRed));
        break;
      case Print::Double:
        line(ctx, a, y - 1.8, b, y - 1.8, alpha(c, 190), 1.0);
        line(ctx, a, y + 1.8, b, y + 1.8, alpha(c, 110), 1.0);
        break;
      case Print::Dividers:
        line(ctx, a, y, b, y, alpha(c, 200), 1.4);
        for (int i = 0; i <= 40; ++i) line(ctx, a + w * i / 40.0, y - (i % 5 ? 4.0 : 7.0), a + w * i / 40.0, y, alpha(c, i % 5 ? 110 : 190), 1.0);
        break;
      case Print::Diagram:
        for (int i = 0; i < 4; ++i) {
          const double x = a + (w - 34.0) * i / 3.0;
          frame(ctx, {x, y - 5.0, 34.0, 10.0}, 1.5, alpha(c, 190), 1.2);
          if (i < 3) { line(ctx, x + 34.0, y, x + (w - 34.0) / 3.0 - 6.0, y, alpha(c, 150), 1.2); arrow(ctx, x + (w - 34.0) / 3.0, y, 3.6, alpha(c, 190)); }
        }
        break;
      case Print::Tags:
        ctx.fill_rect(a, y - 3.0, 54.0, 6.0, BLRgba32(c));
        line(ctx, a + 54.0, y, b - 6.0, y, alpha(c, 150), 1.2);
        arrow(ctx, b, y, 4.4, c);
        break;
      case Print::Pinstripe:
        for (double d : {-4.0, 0.0, 4.0}) line(ctx, a, y + d, b, y + d, c, 1.4);
        break;
      case Print::Registers:
        for (int i = 0; i < 4; ++i) ctx.fill_rect(a + w * i / 4.0, y - 3.0, w / 4.0 - 3.0, 6.0, BLRgba32(kRegisters[i]));
        break;
      case Print::Orbits:
        line(ctx, a + 8.0, y, b - 8.0, y, alpha(c, 170), 1.2);
        for (double x : {a + 4.0, a + w * 0.33, a + w * 0.66, b - 4.0}) { ctx.fill_circle(x, y, 5.6, BLRgba32(kSheet)); ctx.set_stroke_width(1.4); ctx.stroke_circle(x, y, 4.6, BLRgba32(c)); }
        break;
      case Print::Slab:
        ctx.fill_rect(a, y - 3.5, w, 7.0, BLRgba32(c));
        break;
      case Print::Belt:
        ctx.fill_rect(a, y - 1.5, w, 3.0, BLRgba32(c));
        break;
      case Print::Channels:
        for (int i = 0; i < 6; ++i) ctx.fill_rect(a + w * i / 6.0, y - 3.0, w / 6.0 - 3.0, 6.0, BLRgba32(kGroups[i]));
        break;
      default:
        line(ctx, a, y, b, y, alpha(c, 200), 1.4);
    }
  }
  static constexpr uint32_t kRegisters[4] = {0xffc98a35u, 0xffb5503fu, 0xff3f8f8cu, 0xff8a6aa6u};
  static constexpr uint32_t kGroups[6] = {0xff3fb4c4u, 0xffd08a2eu, 0xff3a86c0u, 0xff8658bcu, 0xff3fa362u, 0xff5a7bc8u};

  // Siatka sześciokątów gaśnie od padów w stronę panelu.
  static void mesh(BLContext& ctx, const RectF& r, uint32_t c) {
    const double s = 22.0, dx = s * 1.7320508, dy = s * 1.5;
    BLPath p;
    for (int j = 0; j * dy < r.h + s; ++j)
      for (int i = 0; i * dx < r.w * 0.62; ++i) {
        const double x = r.x + (i + (j & 1) * 0.5) * dx, y = r.y + j * dy;
        p.move_to(x, y - s);
        p.line_to(x + dx * 0.5, y - s * 0.5);
        p.line_to(x + dx * 0.5, y + s * 0.5);
        p.line_to(x, y + s);
      }
    BLGradient g(BLLinearGradientValues(r.x, 0, r.x + r.w * 0.62, 0));
    g.add_stop(0.0, BLRgba32(alpha(c, 74)));
    g.add_stop(0.6, BLRgba32(alpha(c, 40)));
    g.add_stop(1.0, BLRgba32(alpha(c, 0)));
    ctx.save();
    ctx.clip_to_rect(BLRect(r.x, r.y, r.w, r.h));
    ctx.set_stroke_width(1.0);
    ctx.stroke_path(p, g);
    ctx.restore();
  }

  static void arrow(BLContext& ctx, double x, double y, double s, uint32_t c) {
    BLPath p;
    p.move_to(x, y);
    p.line_to(x - s * 1.6, y - s);
    p.line_to(x - s * 1.6, y + s);
    p.close();
    ctx.fill_path(p, BLRgba32(c));
  }

  void panel(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& title, uint32_t accent) const override {
    const Plate* p = pale(rt) ? nullptr : plateOf(rt);
    if (!p) themes.skinSurfaces().surface(ctx, Shape::Satin, box(r), 4.5, rt.colors.sectionBg);
    const uint32_t c = lineInk(rt, p, accent);
    const Print print = p ? p->print : Print::Rule;
    const double cy = r.y + 12.0;
    if (title.empty() && (print == Print::Blocks || print == Print::Belt || print == Print::Channels)) {
      const uint32_t own = vivid(accent ? accent : rt.colors.accent);
      if (r.w > 300.0) {
        // Jasny pas pod krokami; ciemne klawisze stoją na nim jak na listwie.
        if (print == Print::Belt) {
          ctx.fill_round_rect(BLRoundRect(r.x + 1.0, r.bottom() - 54.0, r.w - 2.0, 54.0, 3.0), BLRgba32(0xffb4b7b9u));
          for (int i = 0; i < 4; ++i) ctx.fill_rect(r.x + 8.0 + (r.w - 16.0) * i / 4.0, r.bottom() - 4.0, (r.w - 16.0) / 16.0 - 4.0, 4.0, BLRgba32(own));
        }
        return;
      }
      if (print == Print::Channels) {
        // Bloki grup bębnów: sąsiednie kanały tej samej grupy zlewają się w jedno pole.
        ctx.fill_rect(r.x - 1.6, r.y, r.w + 3.2, r.h, BLRgba32(alpha(own, 34)));
        ctx.fill_rect(r.x - 1.6, r.y, r.w + 3.2, 4.0, BLRgba32(mix(own, kSheet, 0.25f)));
        return;
      }
      // Kanał perkusyjny: barwny znacznik u góry i cienka linia działowa obok.
      line(ctx, r.right() + 2.0, r.y + 4.0, r.right() + 2.0, r.bottom() - 4.0, alpha(kInk, 46), 1.0);
      ctx.fill_rect(r.x + 5.0, r.y + 2.0, r.w - 10.0, 3.0, BLRgba32(own));
      return;
    }
    if (title.empty()) {
      if (p) line(ctx, r.x + 4.0, r.y + 1.0, r.right() - 4.0, r.y + 1.0, alpha(c, 130), 1.0);
      return;
    }
    if (r.w < 30.0) return;
    const bool roomy = r.w > 92.0;
    double tx = r.x + 8.0;
    uint32_t mark = c;
    if (print == Print::Bars) {
      // Pełna belka i ciemne pole pod sekcją: kolor mówi, co jest w środku.
      const uint32_t zone = title.find("OSC") != std::string::npos ? 0xff2763a0u : title.find("FILTER") != std::string::npos ? 0xffa83253u : 0u;
      ctx.fill_round_rect(BLRoundRect(r.x + 1.0, r.y + 3.5, r.w - 2.0, 17.0, 2.5), BLRgba32(zone ? zone : 0xff4b5056u));
      if (zone) ctx.fill_round_rect(BLRoundRect(r.x + 1.0, r.y + 22.0, r.w - 2.0, r.h - 24.0, 3.0), BLRgba32(alpha(zone, 62)));
      mark = kInk;
    }
    // Tła sekcji kładzione przed tytułem.
    const auto has = [&](const char* s) { return title.find(s) != std::string::npos; };
    if (print == Print::Registers) {
      const uint32_t reg = kRegisters[has("BASS") || has("VIBRATO") ? 0 : has("UPPER") || has("OUTPUT") ? 1 : has("CHOIR") || has("ENSEMBLE") ? 2 : 3];
      BLGradient g(BLLinearGradientValues(0, r.y, 0, r.bottom()));
      g.add_stop(0.0, BLRgba32(alpha(reg, 84)));
      g.add_stop(1.0, BLRgba32(alpha(reg, 26)));
      ctx.fill_rect(BLRect(r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0), g);
      ctx.fill_rect(r.x + 1.0, r.y + 1.0, r.w - 2.0, 3.0, BLRgba32(reg));
      mark = kInk;
    } else if (print == Print::Membrane) {
      ctx.fill_round_rect(BLRoundRect(r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0, 5.0), BLRgba32(0xff16191bu));
      frame(ctx, {r.x + 1.0, r.y + 1.0, r.w - 2.0, r.h - 2.0}, 5.0, alpha(c, 170), 1.3);
    }
    if (print == Print::Tags && roomy) {
      // Biała tabliczka z ciemnym napisem; za nią kreska, a przy torze sygnału grot do następnej sekcji.
      const double w = std::min(measureTextWidth(themes.makeSansFont(11.4f, true), title) + 38.0, r.w - 8.0);
      ctx.fill_round_rect(BLRoundRect(r.x + 4.0, r.y + 4.0, w, 16.0, 1.5), BLRgba32(kSilver));
      glyph(ctx, sectionGlyph(title), r.x + 16.0, cy, 14.0, 7.6, kDark, 1.8);
      label(ctx, themes, title, r.x + 28.0, cy, w - 28.0, 11.4f, kDark, TextAlign::Left);
      const bool flows = has("VCO 1") || has("VCO 2") || has("HIGHPASS"), key = has("LFO") || has("PATCH");
      if (!key && r.x + w + 14.0 < r.right()) line(ctx, r.x + w + 4.0, cy, r.right() - (flows ? 4.0 : 6.0), cy, alpha(c, 150), 1.2);
      if (flows) arrow(ctx, r.right() + 4.0, cy, 4.2, c);
      return;
    }
    if (roomy) {
      glyph(ctx, sectionGlyph(title), r.x + 16.0, cy, 14.0, 7.6, print == Print::Bars ? kInk : pale(rt) ? rt.colors.text : c, 1.8);
      tx = r.x + 29.0;
    }
    label(ctx, themes, title, tx, cy, r.right() - tx - 6.0, 11.4f, print == Print::Bars ? mark : rt.colors.text, TextAlign::Left);
    if (print == Print::Signal) {
      // Tor sygnału: gruba linia z grotem w stronę następnego modułu.
      const bool flows = title.find("OSC") != std::string::npos || title.find("FILTER") != std::string::npos;
      line(ctx, r.x + 4.0, r.y + 20.5, r.right() - (flows ? 2.0 : 4.0), r.y + 20.5, c, 1.8);
      if (flows) arrow(ctx, r.right() + 5.0, r.y + 20.5, 4.6, c);
    } else if (print != Print::Bars && roomy) {
      ornament(ctx, themes, rt, print, r, title, tx, c);
    }
  }

  // Linia tytułu i to, co z niej wyrasta.
  static void ornament(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, Print print, const RectF& r, const std::string& title, double tx, uint32_t c) {
    const auto has = [&](const char* s) { return title.find(s) != std::string::npos; };
    const double y = r.y + 21.0, a = r.x + 6.0, b = r.right() - 6.0;
    const double after = std::min(tx + measureTextWidth(themes.makeSansFont(11.4f, true), title) + 10.0, r.right());
    switch (print) {
      case Print::Bands:  // dwa pasy przez całą szerokość, bez przerw między sekcjami
        ctx.fill_rect(r.x - 4.0, y - 2.0, r.w + 8.0, 2.4, BLRgba32(kBlue));
        ctx.fill_rect(r.x - 4.0, y + 1.4, r.w + 8.0, 1.3, BLRgba32(kRed));
        break;
      case Print::Dividers:  // białe kreski działowe zamiast ramek
        if (!has("OUTPUT")) line(ctx, r.right() + 3.0, r.y + 6.0, r.right() + 3.0, r.bottom() - 8.0, alpha(c, 170), 1.3);
        break;
      case Print::Double: {  // podwójna ramka, w której tytuł robi przerwę
        for (int i = 0; i < 2; ++i) {
          const double d = 1.0 + i * 3.0, top = r.y + 12.0 + i * 3.0, l = r.x + d, rr = r.right() - d, bb = r.bottom() - d, q = 7.0 - i * 2.0;
          BLPath p;
          p.move_to(after, top);
          p.line_to(rr - q, top);
          p.quad_to(rr, top, rr, top + q);
          p.line_to(rr, bb - q);
          p.quad_to(rr, bb, rr - q, bb);
          p.line_to(l + q, bb);
          p.quad_to(l, bb, l, bb - q);
          p.line_to(l, r.y + 24.0);
          ctx.set_stroke_width(1.0);
          ctx.stroke_path(p, BLRgba32(alpha(c, i ? 80 : 150)));
        }
        break;
      }
      case Print::Diagram: {  // schemat blokowy: tytuł w ramce, połączenia do następnych sekcji
        frame(ctx, {r.x + 4.0, r.y + 3.0, after - r.x - 6.0, 18.0}, 2.0, alpha(c, 200), 1.3);
        const bool last = has("VCO 3") || has("ADSR");
        const double cy = r.y + 12.0, bus = r.bottom() - 7.0;
        if (!last) {
          line(ctx, after - 2.0, cy, r.right() + 4.0, cy, alpha(c, 170), 1.2);
          arrow(ctx, r.right() + 9.0, cy, 4.0, c);
        }
        if (has("VCO")) {  // wspólna szyna od oscylatorów do miksera
          const bool first = has("VCO 1");
          line(ctx, first ? r.x + 60.0 : r.x - 4.0, bus, has("VCO 3") ? r.cx() : r.right() + 4.0, bus, alpha(c, 170), 1.2);
          const double x = first ? r.x + r.w * 0.62 : r.cx();
          line(ctx, x, bus - 9.0, x, bus, alpha(c, 170), 1.2);
          ctx.fill_circle(x, bus, 2.6, BLRgba32(c));
        }
        if (has("MIXER")) {
          line(ctx, r.x + 60.0, r.y - 13.5, r.x + 60.0, r.y - 4.0, alpha(c, 170), 1.2);
          BLPath p;
          p.move_to(r.x + 60.0, r.y + 2.0);
          p.line_to(r.x + 56.0, r.y - 5.0);
          p.line_to(r.x + 64.0, r.y - 5.0);
          p.close();
          ctx.fill_path(p, BLRgba32(c));
        }
        break;
      }
      case Print::Pinstripe:  // trzy cienkie linie skręcające w rogu
        for (int i = 0; i < 3; ++i) {
          const double yy = r.y + 8.0 + i * 4.0, x = r.right() - i * 4.0;
          if (after > x - 14.0) break;
          BLPath p;
          p.move_to(after, yy);
          p.line_to(x - 8.0, yy);
          p.line_to(x, yy + 8.0);
          p.line_to(x, r.y + 34.0);
          ctx.set_stroke_width(1.4);
          ctx.stroke_path(p, BLRgba32(c));
        }
        break;
      case Print::Orbits:
        line(ctx, a + 8.0, y, b, y, alpha(c, 170), 1.2);
        ctx.set_stroke_width(1.4);
        ctx.stroke_circle(a + 4.0, y, 3.6, BLRgba32(c));
        orbits(ctx, r, title, c);
        break;
      case Print::Slab:
        ctx.fill_rect(a, r.y + 238.0, b - a, 7.0, BLRgba32(c));
        line(ctx, a, y, b, y, alpha(c, 170), 1.0);
        break;
      case Print::Membrane:
      case Print::Registers:
        break;
      default:
        line(ctx, a, y, b, y, alpha(pale(rt) ? rt.colors.text : c, 170), 1.0);
    }
  }

  // Linie łączą gałki, które na siebie działają; leżą pod nimi, więc widać tylko odcinki między pierścieniami.
  static void orbits(BLContext& ctx, const RectF& r, const std::string& title, uint32_t c) {
    struct Link { std::string_view in; double x0, y0, x1, y1; };
    static constexpr Link kLinks[] = {
        {"MODULATION", 0.24, 150, 0.73, 150}, {"MODULATION", 0.15, 278, 0.82, 278},
        {"PRINCIPAL", 0.24, 66, 0.72, 66}, {"PRINCIPAL", 0.16, 236, 0.80, 236},
        {"GATE", 0.26, 148, 0.71, 148}, {"GATE", 0.71, 237, 0.26, 237},
        {"DUAL", 0.12, 76, 0.74, 76}, {"DUAL", 0.12, 213, 0.74, 213}, {"UNCERTAINTY", 0.12, 89, 0.84, 89}};
    for (const Link& k : kLinks)
      if (title.find(k.in) != std::string::npos) line(ctx, r.x + r.w * k.x0, r.y + k.y0, r.x + r.w * k.x1, r.y + k.y1, alpha(c, 130), 1.3);
  }

  // ---------------------------------------------------------------- gałka i suwak
  static void value(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const std::string& text, double cx, double y, double maxW, bool hot) {
    if (!text.empty()) label(ctx, themes, text, cx, y, maxW, 9.8f, hot ? mix(rt.colors.accent, pale(rt) ? 0xff000000u : 0xffffffffu, 0.45f) : rt.colors.text);
  }

  void knob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, uint32_t accent) const override {
    const double norm = std::clamp(s.norm, 0.0, 1.0);
    const bool hot = s.hovered || s.dragging;
    accent = vivid(accent);
    const double tail = (s.valueText.empty() ? 0.0 : 14.0) + (s.label.empty() ? 0.0 : 13.0);
    const double r = std::clamp(std::min(s.rect.w * 0.5 - 10.0, (s.rect.h - tail - 13.0) * 0.5), 7.0, 25.0);
    const double used = 2.0 * r + 13.0 + tail;
    const double cx = s.rect.cx(), cy = s.rect.y + 10.0 + r + std::max(0.0, (s.rect.h - used) * 0.4);
    const double a0 = 0.75 * kPi, sweep = 1.5 * kPi, va = a0 + norm * sweep, ring = r + (r < 13.0 ? 5.2 : 7.0), groove = r < 13.0 ? 2.8 : 3.4;
    ctx.save();
    if (!pale(rt)) ctx.fill_circle(cx, cy, ring - groove * 0.5 - 0.4, BLRgba32(0x12ffffffu));  // płyta pod gałką minimalnie jaśniejsza, żeby odstęp było widać
    // Rowek stoi osobno: między nim a gałką widać płytę. Dno ciemne, a krawędzie jak we frezie: górna w cieniu, dolna łapie światło.
    const bool onPale = pale(rt);
    arc(ctx, cx + 0.5, cy + 0.8, ring, a0 - 0.05, sweep + 0.10, groove + 0.6, onPale ? 0xb0ffffffu : 0x3cffffffu);
    arc(ctx, cx - 0.2, cy - 0.3, ring, a0 - 0.05, sweep + 0.10, groove + 0.6, onPale ? 0xff55595du : 0xff060708u);
    arc(ctx, cx + 0.2, cy + 0.4, ring, a0 - 0.04, sweep + 0.08, groove - 1.0, onPale ? 0xff34373bu : 0xff101215u);
    for (double f : {0.0, 1.0}) {
      const double t = a0 + sweep * f, k = f > 0.5 ? 1.0 : -1.0;
      line(ctx, cx + std::cos(t + k * 0.05) * (ring + groove * 0.5 + 1.0), cy + std::sin(t + k * 0.05) * (ring + groove * 0.5 + 1.0),
           cx + std::cos(t + k * 0.05) * (ring + groove * 0.5 + 4.0), cy + std::sin(t + k * 0.05) * (ring + groove * 0.5 + 4.0), alpha(rt.colors.text, 210), 1.4);
    }
    const Plate* plate = plateOf(rt);
    if (plate && (plate->print == Print::Dividers || plate->print == Print::Rings) && r > 15.0) {
      // Skala dookoła: kreski albo kropki.
      for (int i = 1; i < 10; ++i) {
        const double t = a0 + sweep * i / 10.0, x = std::cos(t), y = std::sin(t), in = ring + groove * 0.5 + 2.0;
        if (cy + y * (in + 3.0) < s.rect.y + 4.0) continue;  // nad gałką stoi podpis grupy
        if (plate->print == Print::Rings) ctx.fill_circle(cx + x * (in + 1.0), cy + y * (in + 1.0), 0.9, BLRgba32(alpha(rt.colors.text, 190)));
        else line(ctx, cx + x * in, cy + y * in, cx + x * (in + 3.0), cy + y * (in + 3.0), alpha(rt.colors.text, 200), 1.1);
      }
    }
    themes.skinSurfaces().part(ctx, Part::VoltKnob, cx, cy, r / 24.0, r / 24.0);
    const double ma = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), mb = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
    const double zero = s.bipolar ? 0.5 : 0.0;
    auto along = [&](double f) { return (a0 + f * sweep) * ring; };
    Light l = glow(Light::Path::Ring, s.mod.active ? modTint(themes, s.mod, rt.colors.accent2) : ModTint{{accent}, 1}, s.mod.active, hot);
    l.x = cx;
    l.y = cy;
    l.radius = ring;
    l.half = groove * 0.5;
    l.lo = along(0.0) - 1.0;
    l.hi = along(1.0) + 1.0;
    l.from = along(s.mod.active ? ma : zero) - (!s.mod.active && zero == 0.0 ? 1.0 : 0.0);
    l.to = along(s.mod.active ? mb : norm);
    l.now = along(std::clamp(s.mod.currentNorm, ma, mb));
    if (s.mod.active || std::abs(norm - zero) > 0.004) themes.skinSurfaces().light(ctx, l);
    if (s.bipolar && !s.mod.active) line(ctx, cx, cy - ring - groove * 0.5, cx, cy - ring + groove * 0.5, alpha(kPointer, 220), 1.2);
    const double c = std::cos(va), n = std::sin(va), pw = std::max(1.9, r * 0.115);
    line(ctx, cx + c * r * 0.30, cy + n * r * 0.30, cx + c * r * 0.78, cy + n * r * 0.78, 0x90000000u, pw + 1.3);
    line(ctx, cx + c * r * 0.30, cy + n * r * 0.30, cx + c * r * 0.76, cy + n * r * 0.76, hot ? 0xffffffffu : kPointer, pw);
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    double y = cy + r + 9.0;
    if (!s.valueText.empty()) { value(ctx, themes, rt, s.valueText, cx, y, s.rect.w - 3.0, hot); y += 13.0; }
    if (!s.label.empty()) {
      y = std::min(y, s.rect.bottom() - 5.0);
      label(ctx, themes, s.label, cx, y, s.rect.w - 2.0, 9.4f, rt.colors.text);
      sourceDots(ctx, themes, s.mod, cx, y + 7.4);
    }
    ctx.restore();
  }

  void fader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, uint32_t accent) const override {
    const double norm = std::clamp(s.norm, 0.0, 1.0);
    const bool hot = s.hovered || s.dragging;
    // Poziome suwaki leżą w rzędach obok siebie, więc wszystkie świecą akcentem instrumentu.
    accent = vivid(!s.vertical && accent == rt.colors.accent2 ? rt.colors.accent : accent);
    const Track t = faderTrack(s);
    const auto& mat = themes.skinSurfaces();
    const double ma = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), mb = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
    const double now = std::clamp(s.mod.currentNorm, ma, mb);
    const ModTint tint = s.mod.active ? modTint(themes, s.mod, rt.colors.accent2) : ModTint{{hot ? mix(accent, 0xffffffffu, 0.22f) : accent}, 1};
    const uint32_t dash = mix(accent, 0xffffffffu, hot ? 0.75f : 0.45f);
    ctx.save();
    if (s.vertical) {
      const double cx = s.rect.cx(), h = t.b - t.a, y = t.b - norm * h;
      const double half = t.a - s.rect.y - (s.showValueAbove ? 18.0 : 4.0), k = half / 16.0, capW = 27.0 * k, slotW = k > 0.7 ? 8.0 : 6.0;
      const RectF slot{cx - slotW * 0.5, t.a - half * 0.75, slotW, h + half * 1.5};
      const double room = s.rect.w * 0.5 - capW * 0.5 - 2.5;
      if (room >= 3.0) {
        const double len = std::min(room - 0.5, 7.0);
        for (int i = 0; i <= 10; ++i) {
          const double ty = t.b - h * i / 10.0;
          const bool major = i % 5 == 0;
          for (double side : {-1.0, 1.0})
            line(ctx, cx + side * (capW * 0.5 + 2.5), ty, cx + side * (capW * 0.5 + 2.5 + (major ? len : len * 0.6)), ty, alpha(rt.colors.text, major ? 235 : 110), major ? 1.4 : 1.0);
        }
      }
      mat.surface(ctx, Shape::Well, box(slot), slotW * 0.5, kSlot);
      mat.part(ctx, Part::VoltFader, cx, y, k, k);
      Light l = glow(Light::Path::Vertical, tint, s.mod.active, hot);
      l.x = cx;
      l.half = slotW * 0.5;
      l.lo = slot.y;
      l.hi = slot.bottom();
      l.from = s.mod.active ? t.b - ma * h : slot.bottom();
      l.to = s.mod.active ? t.b - mb * h : y;
      l.now = t.b - now * h;
      shine(ctx, {cx - 15.0, slot.y - 15.0, 30.0, slot.h + 30.0}, {cx - capW * 0.5, y - half, capW, half * 2.0}, false, [&](bool under) { l.diffuse = under; mat.light(ctx, l); });
      if (hot) frame(ctx, {cx - capW * 0.5, y - half, capW, half * 2.0}, 1.6, alpha(accent, 200), 1.1);
      ctx.fill_round_rect(BLRoundRect(cx - capW * 0.5 + 1.8, y - 2.8, capW - 3.6, 5.6, 2.8), BLRgba32(alpha(accent, 60)));
      ctx.fill_round_rect(BLRoundRect(cx - capW * 0.5 + 3.0, y - 1.3, capW - 6.0, 2.6, 1.3), BLRgba32(dash));
      if (s.showValueAbove) value(ctx, themes, rt, s.valueText, cx, s.rect.y + 7.0, s.rect.w - 2.0, hot);
      if (s.showLabelBelow && !s.label.empty()) {
        const bool dots = sourceDots(ctx, themes, s.mod, cx, s.rect.bottom() - 1.8);
        label(ctx, themes, s.label, cx, s.rect.bottom() - (dots ? 9.0 : 7.0), s.rect.w - 1.0, 9.8f, rt.colors.text);
      }
    } else {
      const double cy = s.rect.cy(), w = t.b - t.a, x = t.a + norm * w, k = std::clamp(s.rect.h, 12.0, 19.0) / 20.0, slotH = k > 0.75 ? 7.0 : 6.0;
      const RectF slot{t.a - 6.0, cy - slotH * 0.5, w + 12.0, slotH};
      mat.surface(ctx, Shape::Well, box(slot), slotH * 0.5, kSlot);
      mat.part(ctx, Part::VoltSlide, x, cy, k, k);
      Light l = glow(Light::Path::Horizontal, tint, s.mod.active, hot);
      l.y = cy;
      l.half = slotH * 0.5;
      l.lo = slot.x;
      l.hi = slot.right();
      l.from = s.mod.active ? t.a + ma * w : slot.x;
      l.to = s.mod.active ? t.a + mb * w : x;
      l.now = t.a + now * w;
      shine(ctx, {slot.x - 15.0, cy - 15.0, slot.w + 30.0, 30.0}, {x - 7.5 * k, cy - 9.0 * k, 15.0 * k, 18.0 * k}, false, [&](bool under) { l.diffuse = under; mat.light(ctx, l); });
      if (hot) frame(ctx, {x - 7.5 * k, cy - 9.0 * k, 15.0 * k, 18.0 * k}, 1.6, alpha(accent, 200), 1.1);
      ctx.fill_round_rect(BLRoundRect(x - 1.1, cy - 6.0 * k, 2.2, 12.0 * k, 1.1), BLRgba32(dash));
    }
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    ctx.restore();
  }

  void wheel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double norm, bool sprung, bool hot) const override {
    rt.surfaces->surface(ctx, Shape::Well, box(r), 4.0, kSlot);
    const RectF drum = r.inset(3.5, 3.5);
    rt.surfaces->surface(ctx, Shape::Wheel, box(drum), 2.0, 0xff2f3236u);
    if (sprung) for (double x : {r.x + 0.4, r.right() - 3.0}) line(ctx, x, r.cy(), x + 2.6, r.cy(), alpha(kInk, 220), 1.4);
    const double a = (0.5 - std::clamp(norm, 0.0, 1.0)) * 2.5, y = drum.cy() + std::sin(a) * drum.h * 0.5, th = std::max(1.6, 3.2 * std::cos(a));
    halo(ctx, drum.cx(), y, drum.w * 0.55, 9.0, rt.colors.accent, 110);
    ctx.fill_rect(drum.x + 0.5, y - th * 0.5, drum.w - 1.0, th, BLRgba32(hot ? 0xffffffffu : rt.colors.accent));
  }

  // ---------------------------------------------------------------- klawisze
  uint32_t key(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double radius, bool lit, bool hovered, uint32_t face, bool quiet) const {
    const RectF b = r.inset(1.6, 1.6);
    if (lit) {
      rt.surfaces->surface(ctx, Shape::Glow, box(b), radius, hovered ? mix(face, 0xffffffffu, 0.14f) : face);
      return litInk(face);
    }
    uint32_t c = quiet ? 0xff25282cu : kKey;
    if (hovered) c = mix(c, 0xffffffffu, 0.12f);
    rt.surfaces->surface(ctx, Shape::Rubber, box(b), radius, c);
    return kInk;
  }
  uint32_t cap(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool lit, bool hovered, uint32_t accent, bool quiet = false) const override {
    return key(ctx, rt, r, std::min(2.8, r.h * 0.2), lit, hovered, faceColor(rt, accent), quiet);
  }

  void button(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s, uint32_t accent) const override {
    ctx.save();
    const uint32_t c = cap(ctx, rt, s.rect, s.active, s.hovered, accent, s.subtle);
    if (const Glyph g = waveOf(s.text); g != Glyph::None) glyph(ctx, g, s.rect.cx(), s.rect.cy(), std::min(18.0, s.rect.w - 11.0), std::min(8.0, s.rect.h - 10.0), c, 1.7);
    else stamp(ctx, themes, *rt.surfaces, s.rect, s.text, s.rect.cx(), s.rect.cy(), s.rect.w - 8.0, s.fontSize, c);
    ctx.restore();
  }

  void toggle(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s, const RectF& b, uint32_t accent) const override {
    ctx.save();
    std::string name = s.label;
    const std::string& state = s.on ? s.onText : s.offText;
    Glyph g = switchGlyph(state, name);  // rysunek piły na klawiszu, pod nim samo "V1"
    const bool power = g == Glyph::None && (state == "ON" || state == "OFF");
    const uint32_t face = vivid(accent ? accent : rt.colors.accent);
    if (g != Glyph::None || power) {
      const double w = std::min(b.w, power ? 34.0 : 40.0), h = std::min(b.h, power ? 22.0 : b.h);
      const RectF k{b.cx() - w * 0.5, b.cy() - h * 0.5, w, h};
      const uint32_t c = key(ctx, rt, k, 2.8, s.on, s.hovered, face, false);
      if (power) glyph(ctx, Glyph::Power, k.cx(), k.cy(), 9.0, std::min(9.0, h - 8.0), s.on ? c : 0xff8b9197u, 1.6);
      else glyph(ctx, g, k.cx(), k.cy(), std::min(19.0, k.w - 13.0), std::min(8.5, h - 8.0), c, 1.8);
    } else {
      stamp(ctx, themes, *rt.surfaces, b, state, b.cx(), b.cy(), b.w - 8.0, 9.2f, key(ctx, rt, b, 2.8, s.on, s.hovered, face, false));
    }
    if (!name.empty()) label(ctx, themes, name, s.rect.cx(), b.bottom() + 8.0, s.rect.w - 1.0, 9.4f, rt.colors.text);
    ctx.restore();
  }

  void selector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s, const RectF& b) const override {
    const int n = static_cast<int>(s.options.size());
    if (n == 0) return;
    const int cols = s.columns > 1 ? s.columns : (s.vertical ? 1 : n), rows = (n + cols - 1) / cols;
    ctx.save();
    const double cw = b.w / cols, ch = b.h / rows;
    float size = 9.4f;  // jeden stopień pisma dla całego rzędu
    for (const auto& o : s.options)
      if (waveOf(o) == Glyph::None) {
        const double need = measureTextWidth(themes.makeSansFont(9.4f, true), o);
        if (need > cw - 7.0) size = std::min(size, 9.4f * static_cast<float>(std::max(0.74, (cw - 7.5) / need)));
      }
    for (int i = 0; i < n; ++i) {
      const RectF cell{b.x + (i % cols) * cw, b.y + (i / cols) * ch, cw, ch};
      const std::string& text = s.options[static_cast<size_t>(i)];
      const uint32_t c = cap(ctx, rt, cell, i == s.selectedIndex, i == s.hoveredIndex, 0);
      if (const Glyph g = waveOf(text); g != Glyph::None) glyph(ctx, g, cell.cx(), cell.cy(), std::min(18.0, cell.w - 10.0), std::clamp(cell.h - 7.0, 4.0, 8.5), c, cell.h < 13.0 ? 1.3 : 1.7);
      else stamp(ctx, themes, *rt.surfaces, cell, text, cell.cx(), cell.cy(), cell.w - 4.5, size, c);
    }
    ctx.restore();
  }

  void dropdown(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, bool open, bool hovered) const override {
    ctx.save();
    window(ctx, rt, r, 3.0);
    frame(ctx, r, 3.0, open ? vivid(rt.colors.accent) : alpha(kInk, hovered ? 120 : 34), 1.0);
    const bool arrow = r.w > 34.0;
    const uint32_t c = hovered ? 0xffffffffu : rt.colors.lcdText;
    if (const Glyph g = waveOf(text); g != Glyph::None) glyph(ctx, g, r.x + (arrow ? 18.0 : r.w * 0.5), r.cy(), 18.0, std::min(8.5, r.h - 8.0), c, 1.7);
    else label(ctx, themes, text, r.x + 8.0, r.cy(), r.w - (arrow ? 25.0 : 11.0), 10.0f, c, TextAlign::Left);
    if (arrow) drawIcon(ctx, IconKind::ChevDown, r.right() - 10.0, r.cy(), 8.0, c);
    ctx.restore();
  }

  // ---------------------------------------------------------------- klawiatura, sekwencer, pady
  void whiteKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override {
    rt.surfaces->surface(ctx, Shape::Smooth, BLRect(k.x + 0.6, k.y - 3.0, k.w - 1.2, k.h + 1.5), 2.4, lit ? mix(kIvoryKey, vivid(press), 0.62f) : kIvoryKey);
    BLGradient g(BLLinearGradientValues(0, k.y, 0, k.y + 10.0));  // cień listwy nad klawiaturą
    g.add_stop(0.0, BLRgba32(0x90000000u));
    g.add_stop(1.0, BLRgba32(0x00000000u));
    ctx.fill_rect(k.x + 0.6, k.y - 3.0, k.w - 1.2, 13.0, g);
  }
  void blackKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override {
    rt.surfaces->part(ctx, Part::Black, k.cx(), k.cy(), k.w / 27.0, k.h / 52.0);
    if (lit) ctx.fill_round_rect(BLRoundRect(k.x + k.w * 0.10, k.y + 2.0, k.w * 0.80, k.h * 0.82, 2.0), BLRgba32(alpha(vivid(press), 215)));
  }
  void scrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& leftBtn, const RectF& rightBtn, const RectF& track,
                 const RectF& thumb, bool hovLeft, bool hovRight, bool hovTrack) const override {
    rt.surfaces->surface(ctx, Shape::Well, box(track), 4.0, kSlot);
    rt.surfaces->surface(ctx, Shape::Rubber, box(thumb.inset(2.0, 2.0)), 3.0, hovTrack ? 0xff5b6067u : 0xff484d53u);
    for (double d : {-4.0, 0.0, 4.0}) line(ctx, thumb.cx() + d, thumb.y + 5.0, thumb.cx() + d, thumb.bottom() - 5.0, 0x90101214u, 1.0);
    cap(ctx, rt, leftBtn, false, hovLeft, 0);
    cap(ctx, rt, rightBtn, false, hovRight, 0);
    drawIcon(ctx, IconKind::ChevLeft, leftBtn.cx(), leftBtn.cy(), 8.0, kInk);
    drawIcon(ctx, IconKind::ChevRight, rightBtn.cx(), rightBtn.cy(), 8.0, kInk);
  }
  void step(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& number, bool on, bool playing, uint32_t accent) const override {
    const uint32_t face = vivid(accent), c = key(ctx, rt, r, 4.0, on || playing, false, playing ? 0xffffffffu : face, false);
    if (!on && !playing) ctx.fill_round_rect(BLRoundRect(r.cx() - r.w * 0.24, r.y + 7.0, r.w * 0.48, 3.0, 1.5), BLRgba32(mix(face, kKey, 0.35f)));
    stamp(ctx, themes, *rt.surfaces, r, number, r.cx(), r.cy() + (on || playing ? 0.0 : 3.5), r.w - 5.0, 11.5f, c);
  }
  bool channelKey(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, uint32_t color, bool selected, bool hovered) const override {
    const uint32_t c = key(ctx, rt, r, 2.8, selected, hovered, vivid(color), false);
    stamp(ctx, themes, *rt.surfaces, r, text, r.cx(), r.cy(), r.w - 8.0, 10.0f, c);
    return true;
  }
  static bool silverKeys(const ResolvedTheme& rt) { const Plate* p = plateOf(rt); return p && p->print == Print::Slab; }
  uint32_t noteInk(const ResolvedTheme& rt, bool playing, bool rest) const override { return silverKeys(rt) && !playing && !rest ? 0xff17191bu : 0u; }
  void patchField(BLContext& ctx, const RectF& r) const override {
    // Szeroka strzałka od wyjść do wejść, pod kablami.
    const double y = r.cy(), a = r.x + r.w * 0.36, b = r.x + r.w * 0.68;
    BLPath p;
    p.move_to(a, y - 26.0);
    p.line_to(b - 46.0, y - 26.0);
    p.line_to(b - 46.0, y - 54.0);
    p.line_to(b, y);
    p.line_to(b - 46.0, y + 54.0);
    p.line_to(b - 46.0, y + 26.0);
    p.line_to(a, y + 26.0);
    p.close();
    ctx.fill_path(p, BLRgba32(alpha(kSilver, 26)));
    ctx.set_stroke_width(1.3);
    ctx.stroke_path(p, BLRgba32(alpha(kSilver, 92)));
  }
  void noteField(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool playing, bool rest, bool strong, uint32_t accent, uint32_t mark) const override {
    const RectF b = r.inset(1.4, 1.4);
    if (playing) rt.surfaces->surface(ctx, Shape::Glow, box(b), 3.5, mix(vivid(accent), 0xff000000u, 0.45f));
    else if (rest) rt.surfaces->surface(ctx, Shape::Well, box(b), 3.5, kGlass);
    else if (silverKeys(rt)) rt.surfaces->surface(ctx, Shape::Smooth, box(b), 3.5, strong ? 0xffd3d6d9u : 0xffb3b7bbu);
    else rt.surfaces->surface(ctx, Shape::Rubber, box(b), 3.5, strong ? 0xff363a3fu : 0xff272a2eu);
    if (mark) frame(ctx, r.inset(0.8, 0.8), 3.8, mark, 1.6);
  }
  void pad(BLContext& ctx, const BLPath& shape, double cx, double cy, double rad, uint32_t color, bool selected, bool hot) const override {
    const uint32_t s = vivid(color);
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
    ctx.fill_path(shape, BLRgba32(kSlot));
    grown(0.965, 0.0, [&] { ctx.fill_path(shape, BLRgba32(selected ? s : hot ? alpha(s, 210) : mix(s, kSlot, 0.45f))); });  // świecąca szczelina
    BLGradient g(BLLinearGradientValues(cx - rad * 0.4, cy - rad, cx + rad * 0.4, cy + rad));
    g.add_stop(0.0, BLRgba32(selected ? mix(0xff484c52u, s, 0.34f) : hot ? 0xff474b51u : 0xff3a3e43u));
    g.add_stop(1.0, BLRgba32(selected ? mix(0xff25282cu, s, 0.24f) : 0xff222529u));
    grown(0.895, 0.0, [&] { ctx.fill_path(shape, BLRgba32(0xff0b0c0eu)); });
    grown(0.875, 0.0, [&] { ctx.fill_path(shape, g); ctx.set_stroke_width(1.0); ctx.stroke_path(shape, BLRgba32(0x24ffffffu)); });
    ctx.restore();
  }
  void socket(BLContext& ctx, double cx, double cy, uint32_t ring, bool active) const override {
    const uint32_t s = vivid(ring);
    ctx.fill_circle(cx + 0.6, cy + 1.6, 11.6, BLRgba32(0x66000000u));
    if (active) halo(ctx, cx, cy, 17.0, 17.0, s, 150);
    ctx.fill_circle(cx, cy, 11.0, BLRgba32(active ? s : mix(s, kSlot, 0.35f)));
    BLGradient g(BLConicGradientValues(cx, cy, 0.6));
    for (int i = 0; i <= 8; ++i) g.add_stop(i / 8.0, BLRgba32(i % 2 ? 0xff50545au : 0xffb4b9beu));
    ctx.fill_circle(cx, cy, 8.6, g);
    ctx.fill_circle(cx, cy, 5.4, BLRgba32(0xff050607u));
    if (active) ctx.fill_circle(cx, cy, 2.6, BLRgba32(0xffffffffu));
  }
};
}  // namespace

const Skin* voltSkin() {
  static const VoltSkin skin;  // same stałe, bez obiektów Blend2D
  return &skin;
}
} // namespace VibeVolt::Ui
