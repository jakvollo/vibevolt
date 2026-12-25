#include "ForgeNew.h"

#include "HardpixelSprites.h"
#include "Skin.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace VibeVolt::Ui::ForgeNew {
namespace {
using SkinKit::mix;
constexpr uint32_t kWhite = 0xffffffffu, kBlack = 0xff07090bu;
void px(BLContext& ctx, double x, double y, double w, double h, uint32_t c) { ctx.fill_rect(x, y, w, h, BLRgba32(c)); }

// Stal od krawędzi do krawędzi, w środku ciemny rowek na diodę.
constexpr uint32_t kSteel[16] = {kBlack, 0xffa3aebcu, 0xff7b8695u, 0xff6a7483u, 0xff5b6472u, 0xff4d5562u, kBlack, 0, 0, kBlack, 0xff56606du, 0xff4b535fu, 0xff414954u, 0xff353c46u, 0xff262c34u, kBlack};

// Kilka źródeł naraz daje biel; rdzeń i tak jest biały, więc poświata bierze wtedy kolor kontrolki.
SkinKit::ModTint tintOf(const ThemeEngine& themes, const ResolvedTheme& rt, const StudioModel::ModVisualRange& m, uint32_t own) {
  SkinKit::ModTint t = SkinKit::modTint(themes, m, rt.colors.accent2);
  for (int i = 0; i < t.n; ++i)
    if (SkinKit::toHsv(t.c[i]).s < 0.12) t.c[i] = own;
  return t;
}

// Punkt modulacji: okrągła kropka z białym środkiem i cienkim ciemnym obrysem, bez poświaty.
void lamp(BLContext& ctx, double x, double y, uint32_t c) {
  auto disc = [&](std::initializer_list<int> half, uint32_t color) {
    int dy = -static_cast<int>(half.size()) / 2;
    for (int w : half) px(ctx, x - w, y + dy++, 2 * w + 1, 1, color);
  };
  disc({2, 3, 4, 4, 4, 4, 4, 3, 2}, kBlack);
  disc({1, 2, 3, 3, 3, 2, 1}, c);
  disc({1, 2, 2, 2, 1}, kWhite);
}
}  // namespace

uint32_t valueInk(uint32_t accent) { return mix(makeIndustrialEnamelRamp(accent).led, kWhite, 0.62f); }

void plate(BLContext& ctx, const ThemeEngine& themes, double sx, double sy, double sw, double sh, const std::string& title, uint32_t accent) {
  const EnamelRamp e = makeIndustrialEnamelRamp(accent);
  const auto& bank = themes.hardpixelSprites();
  ctx.save();
  ctx.clip_to_rect(BLRect(sx + 2.0, sy + 2.0, std::max(0.0, sw - 4.0), std::max(0.0, sh - 4.0)));
  ctx.fill_rect(sx, sy, sw, sh, BLPattern(bank.forgedSteelTile(), BL_EXTEND_MODE_REPEAT));
  px(ctx, sx, sy, sw, sh, 0x5c14181du);  // spokojniejsza faktura
  for (int i = 1; i < 8; ++i) {
    const double y0 = sy + std::floor(sh * i / 8.0), y1 = sy + std::floor(sh * (i + 1) / 8.0);
    ctx.fill_rect(sx, y0, sw, y1 - y0, BLPattern(bank.ditherTile(i), BL_EXTEND_MODE_REPEAT));
  }
  if (!title.empty()) {
    const double y = sy + 2.0, h = 19.0, x = sx + 2.0, w = sw - 4.0;
    px(ctx, x, y, w, h, e.base);
    px(ctx, x, y, w, 2, e.hi);
    px(ctx, x, y + h - 3, w, 3, e.mid);
    px(ctx, x, y + h, w, 2, kBlack);
    px(ctx, x, y + h + 2, w, 1, 0xff414a56u);
    if (w > 70.0)
      for (double bx : {x + 5.0, x + w - 10.0}) {  // nity
        px(ctx, bx, y + 7, 5, 5, e.dark);
        px(ctx, bx + 1, y + 8, 3, 3, e.mid);
        px(ctx, bx + 1, y + 8, 2, 1, e.hi);
      }
    drawHardpixelText(ctx, 10.0f, title, sx + sw * 0.5, y + 9.0, std::max(24.0, sw - 32.0), e.inkOnBase, 1);
  }
  ctx.restore();
}

void slotLight(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, double fixed, double zero, double full, uint32_t accent) {
  const EnamelRamp e = makeIndustrialEnamelRamp(accent);
  const bool v = s.vertical;
  auto at = [&](double f) { return snapPx(zero + std::clamp(f, 0.0, 1.0) * (full - zero)); };
  auto bar = [&](double a, double b, double w, uint32_t c) {
    const double lo = std::min(a, b), len = std::abs(b - a), o = fixed - std::floor(w * 0.5);
    if (len < 1.0) return;
    if (v) px(ctx, o, lo, w, len, c); else px(ctx, lo, o, len, w, c);
  };
  // Szczelina.
  const double end = full > zero ? 4.0 : -4.0;
  bar(zero - end, full + end, 11, kBlack);
  bar(zero - end, full + end, 9, 0xff0f1216u);
  if (v) px(ctx, fixed + 5, std::min(zero, full) - 4, 1, std::abs(full - zero) + 8, 0xff454e5au);
  else px(ctx, std::min(zero, full) - 4, fixed + 5, std::abs(full - zero) + 8, 1, 0xff454e5au);
  const double value = at(s.norm);
  // Siatka segmentów liczona od zera jest wspólna dla wartości i zakresu, więc przejście między nimi nie łamie rytmu.
  auto gaps = [&](double a, double b, double w, uint32_t c) {
    const double from = std::min(std::abs(a - zero), std::abs(b - zero)), to = std::max(std::abs(a - zero), std::abs(b - zero)), o = std::floor(w * 0.5);
    for (double d = 3.0; d < to; d += 4.0) {
      if (d < from) continue;
      const double q = full > zero ? zero + d : zero - d - 1.0;
      if (v) px(ctx, fixed - o, q, w, 1, c); else px(ctx, q, fixed - o, 1, w, c);
    }
  };
  bar(zero, value, 5, e.mid);
  bar(zero, value, 3, e.led);
  bar(zero, value, 1, mix(e.led, kWhite, 0.6f));
  gaps(zero, value, 5, 0xff0f1216u);
  if (!s.mod.active) return;
  const double lo = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), hi = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
  const SkinKit::ModTint t = tintOf(themes, rt, s.mod, e.led);
  for (int i = 0; i < t.n; ++i) {
    const double a = at(lo + (hi - lo) * i / t.n), b = at(lo + (hi - lo) * (i + 1) / t.n);
    bar(a, b, 5, t.c[i]);
    bar(a, b, 3, mix(t.c[i], kWhite, 0.70f));
    gaps(a, b, 5, 0xff0f1216u);
  }
  const double now = std::clamp(s.mod.currentNorm, lo, hi), f = hi - lo < 1e-6 ? 0.0 : (now - lo) / (hi - lo);
  const uint32_t c = t.c[std::min(t.n - 1, static_cast<int>(f * t.n))];
  if (v) lamp(ctx, fixed, at(now), c); else lamp(ctx, at(now), fixed, c);
}

void cap(BLContext& ctx, double cx, double cy, double w, bool vertical, bool active, uint32_t accent) {
  const EnamelRamp e = makeIndustrialEnamelRamp(accent);
  const double x = snapPx(cx - w * 0.5), y = snapPx(cy - 8.0);
  auto row = [&](double along, double from, double len, double thick, uint32_t c) {
    if (vertical) px(ctx, x + from, y + along, len, thick, c);
    else px(ctx, snapPx(cx - 8.0) + along, snapPx(cy - w * 0.5) + from, thick, len, c);
  };
  if (vertical) px(ctx, x + 2, y + 3, w, 16, 0xa6050709u);
  else px(ctx, snapPx(cx - 8.0) + 3, snapPx(cy - w * 0.5) + 2, 16, w, 0xa6050709u);
  for (int i = 0; i < 16; ++i) {
    uint32_t c = kSteel[i];
    if (!c) continue;
    if (active && c != kBlack) c = mix(c, kWhite, 0.18f);
    row(i, i == 0 || i == 15 ? 1 : 0, i == 0 || i == 15 ? w - 2 : w, 1, c);
  }
  for (double g : {3.0, 12.0}) row(g, 4, w - 8, 1, 0xff2a3038u);  // karb pod palec
  row(0, 0, 1, 16, kBlack);
  row(0, 0, 1, 1, 0x00000000u);
  row(1, w - 1, 1, 14, kBlack);
  row(1, 0, 1, 14, kBlack);
  row(7, 1, w - 2, 2, active ? kWhite : e.led);
  row(7, 4, w - 8, 1, active ? kWhite : mix(e.led, kWhite, 0.65f));
}

void ring(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, double cx, double cy, double rIn, double rOut,
          double a0, double sweep, bool active, uint32_t accent) {
  const EnamelRamp e = makeIndustrialEnamelRamp(accent);
  const double norm = std::clamp(s.norm, 0.0, 1.0), nz = s.bipolar ? 0.5 : 0.0, mid = (rIn + rOut) * 0.5;
  drawHardpixelRingArc(ctx, cx, cy, rIn - 0.8, rOut + 1.2, a0, sweep, kBlack);
  drawHardpixelRingArc(ctx, cx, cy, rIn, rOut, a0, sweep, 0xff20262eu);
  const double from = a0 + std::min(norm, nz) * sweep, len = std::abs(norm - nz) * sweep;
  drawHardpixelRingArc(ctx, cx, cy, rIn, rOut, from, len, active ? kWhite : e.led);
  drawHardpixelRingArc(ctx, cx, cy, rIn, rIn + 1.0, from, len, active ? kWhite : e.mid);
  if (!s.mod.active) return;
  const double lo = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), hi = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
  const SkinKit::ModTint t = tintOf(themes, rt, s.mod, e.led);
  for (int i = 0; i < t.n; ++i) {
    const double a = a0 + (lo + (hi - lo) * i / t.n) * sweep, part = (hi - lo) * sweep / t.n;
    drawHardpixelRingArc(ctx, cx, cy, rIn, rOut, a, part, t.c[i]);
    drawHardpixelRingArc(ctx, cx, cy, rIn + 0.8, rOut - 0.6, a, part, mix(t.c[i], kWhite, 0.75f));
  }
  const double now = std::clamp(s.mod.currentNorm, lo, hi), na = a0 + now * sweep, f = hi - lo < 1e-6 ? 0.0 : (now - lo) / (hi - lo);
  lamp(ctx, snapPx(cx + std::cos(na) * mid), snapPx(cy + std::sin(na) * mid), t.c[std::min(t.n - 1, static_cast<int>(f * t.n))]);
}

namespace {
constexpr double kTurn = 6.28318530717958647692;
double smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

// Bryła zębatki: wysokość w jednostkach promienia. Zwraca false poza obrysem.
bool gearHeight(double x, double y, double phase, double& h) {
  const double r = std::hypot(x, y);
  const double edge = 0.93 + 0.07 * std::clamp(std::cos(12.0 * (std::atan2(y, x) - phase)) * 3.4, -1.0, 1.0);
  h = 0.24 * smooth(0.0, 0.07, edge - r);
  h -= 0.10 * smooth(0.57, 0.63, r) * (1.0 - smooth(0.69, 0.75, r));                    // rowek wokół czaszy
  h += 0.05 * smooth(0.0, 0.09, 0.58 - r) - 0.10 * (1.0 - smooth(0.10, 0.14, r));       // czasza i gniazdo osi
  return edge > r;
}

// Światło, cień rzucany i zagłębienia liczone z bryły w docelowym rozmiarze, na końcu dithering do palety stali.
void bakeGear(BLImage& out, int R, double phase) {
  constexpr int Q = 4;
  constexpr uint32_t kRamp[10] = {0xff07090bu, 0xff12161au, 0xff1e242bu, 0xff2c343du, 0xff3e4853u, 0xff56626fu, 0xff74818fu, 0xff9aa7b5u, 0xffc6d0dbu, 0xffeef3f8u};
  constexpr int kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  const int side = 2 * R + 4, n = side * Q;
  out.create(side, side + 2, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;
  const double unit = R * Q;
  std::vector<float> H(static_cast<size_t>(n) * n), low;
  std::vector<uint8_t> in(H.size());
  auto pos = [&](int i) { return (i + 0.5 - n * 0.5) / unit; };
  auto at = [&](const std::vector<float>& m, int x, int y) { return m[static_cast<size_t>(std::clamp(y, 0, n - 1)) * n + std::clamp(x, 0, n - 1)]; };
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) {
      double h = 0.0;
      in[static_cast<size_t>(y) * n + x] = gearHeight(pos(x), pos(y), phase, h);
      H[static_cast<size_t>(y) * n + x] = static_cast<float>(h);
    }
  low = H;  // rozmyta wysokość: zagłębienia ciemnieją
  const int k = std::max(1, static_cast<int>(0.09 * unit));
  std::vector<float> tmp(H.size());
  for (int pass = 0; pass < 4; ++pass) {
    for (int a = 0; a < n; ++a) {
      double sum = 0.0;
      auto v = [&](int b) { return pass % 2 ? at(low, a, b) : at(low, b, a); };
      for (int b = -k; b <= k; ++b) sum += v(b);
      for (int b = 0; b < n; ++b) {
        tmp[pass % 2 ? static_cast<size_t>(b) * n + a : static_cast<size_t>(a) * n + b] = static_cast<float>(sum / (2 * k + 1));
        sum += v(b + k + 1) - v(b - k);
      }
    }
    low.swap(tmp);
  }
  std::vector<float> shade(static_cast<size_t>(side) * side), cover(shade.size());
  for (int y = 0; y < n; ++y)
    for (int x = 0; x < n; ++x) {
      const double h = at(H, x, y), gx = (at(H, x + 1, y) - at(H, x - 1, y)) * unit * 0.5, gy = (at(H, x, y + 1) - at(H, x, y - 1)) * unit * 0.5;
      const double nz = 1.0 / std::sqrt(1.0 + gx * gx + gy * gy), nx = -gx * nz, ny = -gy * nz;
      const double key = std::max(0.0, -0.519 * nx - 0.679 * ny + 0.519 * nz), fill = std::max(0.0, 0.373 * nx + 0.692 * ny + 0.618 * nz);
      const double spec = std::pow(std::max(0.0, -0.298 * nx - 0.390 * ny + 0.871 * nz), 16.0);
      double dark = 0.0;
      for (int s = 1; s < 9; ++s) {
        const double o = s * 0.035;
        dark = std::max(dark, smooth(0.0, 0.05, at(H, x - static_cast<int>(std::lround(o * 0.61 * unit)), y - static_cast<int>(std::lround(o * 0.79 * unit))) - h - o * 0.62));
      }
      const double px0 = pos(x), py0 = pos(y), ang = std::atan2(py0, px0), sheen = std::pow(std::max(0.0, std::cos(2.0 * (ang + 0.86))), 4.0);
      const double brush = std::hypot(px0, py0) < 0.57 ? 0.42 * sheen + 0.12 * std::pow(std::abs(std::sin(ang + 0.68)), 3.0) - 0.10 : 0.0;
      double v = 0.10 + 0.60 * key * (1.0 - 0.72 * dark) + 0.13 * fill + 0.85 * spec * (1.0 - 0.8 * dark) + brush - 0.34 * std::clamp((at(low, x, y) - h) * 4.0, 0.0, 1.0);
      const size_t i = static_cast<size_t>(y / Q) * side + x / Q;
      shade[i] += static_cast<float>(std::clamp(0.46 + (v - 0.46) * 1.22, 0.0, 1.0) / (Q * Q));
      cover[i] += in[static_cast<size_t>(y) * n + x] ? 1.0f / (Q * Q) : 0.0f;
    }
  auto solid = [&](int x, int y) { return x >= 0 && y >= 0 && x < side && y < side && cover[static_cast<size_t>(y) * side + x] >= 0.5f; };
  for (int y = 0; y < side + 2; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < side; ++x) {
      const double dx = x + 0.5 - side * 0.5, dy = y + 0.5 - side * 0.5;
      if (solid(x, y)) {
        const bool rim = !solid(x - 1, y) || !solid(x + 1, y) || !solid(x, y - 1) || !solid(x, y + 1);
        const double q = shade[static_cast<size_t>(y) * side + x] * 9.0 + (kBayer[(y % 4) * 4 + x % 4] + 0.5) / 16.0;
        row[x] = rim ? kRamp[0] : kRamp[std::clamp(static_cast<int>(q), 0, 9)];
      } else {
        row[x] = std::hypot(dx, dy) <= R + 0.6 ? 0xff0c0f12u : std::hypot(dx - 1.0, dy - 3.0) <= R ? 0x8c000000u : 0u;
      }
    }
  }
}
}  // namespace

void knob(BLContext& ctx, const ThemeEngine& themes, double cx, double cy, double r, double angle, bool active, uint32_t accent) {
  constexpr int kPhases = 10;  // 12 zębów, więc obraz powtarza się co 30 stopni
  const int R = static_cast<int>(r), side = 2 * R + 4;
  double turn = std::fmod(angle * 12.0 / kTurn, 1.0);
  if (turn < 0.0) turn += 1.0;
  const int phase = static_cast<int>(turn * kPhases + 0.5) % kPhases;
  BLImage& body = themes.hardpixelSprites().forgeNewKnob(static_cast<uint32_t>(R * 16 + phase));
  if (body.is_empty()) bakeGear(body, R, phase * kTurn / (12.0 * kPhases));
  ctx.blit_image(BLPoint(cx - side * 0.5, cy - side * 0.5), body);

  // Wskaźnik: farba w wyfrezowanym rowku, bez poświaty. Szerokość liczona od osi, więc równa pod każdym kątem.
  const EnamelRamp e = makeIndustrialEnamelRamp(accent);
  const double ux = std::cos(angle), uy = std::sin(angle);
  auto stroke = [&](double a, double b, double half, double shift, uint32_t c) {
    for (int y = -R; y < R; ++y) {
      int start = R;
      for (int x = -R; x <= R; ++x) {
        const double dx = x + 0.5 - shift, dy = y + 0.5 - shift, along = dx * ux + dy * uy;
        const bool in = x < R && along >= a && along <= b && std::abs(dy * ux - dx * uy) <= half;
        if (in && start == R) start = x;
        if (!in && start != R) { px(ctx, cx + start, cy + y, x - start, 1, c); start = R; }
      }
    }
  };
  const double from = r * 0.16, to = r * 0.84;
  stroke(from, to, 2.0, 1.0, 0xff8793a2u);  // oświetlona krawędź rowka
  stroke(from, to, 2.0, 0.0, kBlack);
  stroke(from + 1.0, to - 1.0, 1.0, 0.0, active ? kWhite : mix(e.base, e.led, 0.35f));
}
}  // namespace VibeVolt::Ui::ForgeNew
