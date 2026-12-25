// Motyw NOVABIT: zimna stal, światło w szczelinach ram, animowane podkłady faderów i gniazda z przysłoną.
// Bryły liczy NovaBank; tutaj są kształty i układ. Usunięcie = NovaBank.*, ten plik, gałąź w skinFor(), wpis w loadBuiltInPacks()
// oraz Nova:: w ThemeEngine i UiApp.
#include "NovaBank.h"
#include "Skin.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace VibeVolt::Ui {
namespace {
using namespace SkinKit;
using namespace Nova;
constexpr uint32_t kText = 0xffd7e4eeu, kFaint = 0xff8ba0b3u, kOnLight = 0xff0b1119u, kBack = 0xff070b12u, kPlateC = 0xff172234u, kPaleC = 0xffb8c7d4u;
enum Kind { KPlate = 1, KCap, KShell, KCell, KLcd, KTrack, KGrip, KKnob, KWell, KJack, KWhite, KBlack, KWheel, KRail, KGripH, KStep, KField, KThumb, KPad };

int ri(double v) { return int(std::lround(v)); }
bool pale(const ResolvedTheme& rt) { return lum(rt.colors.sectionBg) > 0.5; }
void put(BLContext& ctx, const Baked& b, int x, int y) { ctx.blit_image(BLPointI(x, y), b.img); }

// ---- pokrętła: układ (u, v) obraca się z wartością, u wskazuje nastawę; wszystko w promieniach
struct KnobAt { float x, y, r, u, v, t, ang; };
float brush(float ang) { const float a = std::cos(2.0f * (ang + 0.86f)), b = std::fabs(std::sin(ang + 0.68f)); return 0.42f * std::pow(std::max(a, 0.0f), 4.0f) + 0.12f * b * b * b - 0.10f; }
float wrap(float t, float period) { return t - period * std::round(t / period); }

Px knobShape(int kind, const KnobAt& g, float n) {
  Px p;
  const float av = std::fabs(g.v);
  if (kind == 0) {  // turbina: 11 prostych łopat, dwunasta to wskaźnik
    p.h = 0.30f * sm(0, 0.09f, 1 - g.r) - 0.24f * sm(0, 0.05f, 0.86f - g.r);
    const float w = wrap(g.t, kTau / 12), side = g.r * std::fabs(std::sin(w)), wd = 0.035f + 0.075f * g.r, bw = 0.05f + 0.105f * g.u;
    if (g.r < 0.83f) {
      if (side < wd) p.h = 0.10f + 0.12f * sm(0, 0.06f, wd - side);
      else { p.dk = 0.8f; if (g.r > 0.28f) p.e = 0.17f + 0.24f * n * (1 - g.r); }
    }
    const float hub = 0.30f - g.r;
    if (av < bw && g.u > 0.18f && g.r < 0.95f) { p.h = 0.20f + 0.14f * sm(0, 0.05f, bw - av); p.e = p.dk = 0; if (hub <= 0) p.m = Enamel; }
    if (hub > 0) { p.h = 0.22f + 0.14f * sm(0, 0.12f, hub); p.e = p.dk = 0; }
    p.k = g.r < 1;
  } else if (kind == 1) {  // działko: wieżyczka z góry, lufa z hamulcem wylotowym, z tyłu przeciwwaga
    p.h = 0.26f * sm(0, 0.08f, 1 - g.r) - 0.24f * sm(0, 0.06f, 0.84f - g.r);
    if (g.r < 0.84f) p.dk = 0.8f;
    if (g.r > 0.86f && std::fabs(wrap(g.t, kTau / 12)) * g.r < 0.03f) p.h -= 0.08f;
    const float back = rr(g.u, g.v, -0.78f, -0.36f, -0.30f, 0.36f, 0.08f), body = rr(g.u, g.v, -0.50f, -0.46f, 0.36f, 0.46f, 0.24f);
    if (back > 0) { p.h = 0.10f + 0.14f * sm(0, 0.06f, back); p.dk = 0; if (std::fabs(g.u + 0.64f) < 0.035f) p.h -= 0.09f; }
    if (body > 0) { p.h = 0.18f + 0.16f * sm(0, 0.12f, body); p.dk = 0; }
    const float tube = rr(g.u, g.v, 0.10f, -0.20f, 0.90f, 0.20f, 0.03f), brake = rr(g.u, g.v, 0.72f, -0.34f, 1.06f, 0.34f, 0.07f), root = rr(g.u, g.v, 0.16f, -0.30f, 0.46f, 0.30f, 0.05f);
    if (root > 0) { p.h = 0.32f + 0.12f * sm(0, 0.08f, root); p.dk = 0; }
    if (tube > 0) { p.h = 0.26f + 0.30f * sm(0, 0.19f, tube); p.dk = 0; if (g.u < 0.72f && g.u > 0.46f && av > 0.15f) p.dk = 0.5f; }
    if (brake > 0) { p.h = 0.30f + 0.24f * sm(0, 0.16f, brake); p.dk = 0; if (std::fabs(g.u - 0.89f) < 0.04f && av > 0.13f) { p.h = 0.10f; p.dk = 0.9f; } }
    if (g.u > 0.42f && g.u < 1.02f && av < 0.075f) p.m = Enamel;
    const float hatch = std::hypot(g.u + 0.12f, g.v);  // właz, jaśnieje z wartością
    if (hatch < 0.21f) { p.h = 0.40f; if (hatch < 0.14f) { p.h = 0.30f; p.e = 0.20f + 0.45f * n; } }
    p.k = g.r < 1 || brake > 0;
  } else if (kind == 2) {  // kapsuła: chwyt z wpuszczonym paskiem
    const float e = 0.94f + 0.06f * (std::clamp(std::cos(20 * g.t) * 2, -1.0f, 1.0f) * 0.5f + 0.5f);
    p.h = 0.16f * sm(0, 0.06f, e - g.r) - 0.08f * sm(0, 0.05f, 0.82f - g.r);
    const float d = rr(g.u, g.v, -0.80f, -0.33f, 0.92f, 0.33f, 0.33f), s = rr(g.u, g.v, 0.12f, -0.105f, 0.80f, 0.105f, 0.105f);
    if (d > 0) {
      p.h = 0.10f + 0.34f * sm(0, 0.20f, d);
      if (std::fabs(std::fabs(g.u + 0.36f) - 0.12f) < 0.035f && d > 0.07f) p.h -= 0.07f;
    } else if (g.r < 0.82f) p.ad = 0.8f * brush(g.ang);
    if (s > 0) p.h -= 0.07f;
    if (s > 0.02f) p.m = Enamel;
    p.k = g.r < e;
  } else if (kind == 3) {  // reaktor: trzy równe klamry, w przedniej świecący rowek
    p.h = 0.16f * sm(0, 0.05f, 0.93f - g.r);
    const float w = std::fabs(wrap(g.t, kTau / 3)), d = std::min(std::min(1 - g.r, g.r - 0.60f), (0.86f - w) * g.r);
    const bool arc = d > 0;
    if (arc) p.h = 0.12f + 0.26f * sm(0, 0.09f, d);
    else if (g.r > 0.60f && g.r < 0.93f) p.dk = 0.9f;
    if (g.r > 0.42f && g.r < 0.54f) p.e = 0.16f + 0.40f * n;
    if (g.r < 0.42f) p.h = 0.14f + 0.20f * sm(0, 0.16f, 0.42f - g.r);
    if (g.r < 0.40f) p.ad = 0.9f * brush(g.ang);
    const float s = rr(g.u, g.v, 0.48f, -0.115f, 0.93f, 0.115f, 0.09f);
    if (s > 0) { p.h = 0.16f; p.dk = 0.8f; p.e = s > 0.03f ? 0.86f : 0.0f; }
    p.k = arc || g.r < 0.93f;
  } else {  // orbita: kula w bieżni
    p.h = 0.32f * sm(0, 0.08f, 1 - g.r) - 0.26f * sm(0, 0.06f, 0.86f - g.r);
    if (g.r < 0.86f && g.r > 0.46f) p.dk = 0.7f;
    if (g.r < 0.50f) p.h = 0.06f + 0.30f * sm(0, 0.30f, 0.50f - g.r);
    if (std::fabs(wrap(g.t, kTau / 12)) * g.r < 0.028f && g.r > 0.60f && g.r < 0.74f) p.e = 0.20f;
    const float q = std::hypot(g.u - 0.68f, g.v);
    if (av < 0.085f && g.u > 0.40f && g.u < 0.60f) { p.h = 0.24f; p.dk = p.e = 0; }
    if (q < 0.215f) { p.h = 0.12f + std::sqrt(0.215f * 0.215f - q * q) * 1.5f; p.dk = p.e = 0; p.m = Enamel; }
    p.k = g.r < 1;
  }
  if (p.m == Enamel) p.ad += 0.24f;
  return p;
}

// ---- pady HEX-V: heks albo ścięty prostokąt, wymiary w pikselach od środka
struct PadGeo {
  bool box;
  float a, b, cut;  // heks: a = apotema; prostokąt: połowy boków i ścięcie
  // Odległość od brzegu; near = o ile bliższy jest najbliższy bok od następnego (mało = narożnik).
  float edge(float x, float y, float& near) const {
    x = std::fabs(x);
    y = std::fabs(y);
    float p[3];
    if (box) { p[0] = a - x; p[1] = b - y; p[2] = (a + b - cut - x - y) * 0.7071f; }
    else { p[0] = a - x; p[1] = a - x * 0.5f - y * 0.866f; p[2] = a - std::fabs(x * 0.5f - y * 0.866f); }
    std::sort(p, p + 3);
    near = p[1] - p[0];
    return p[0];
  }
  float nameHalf() const { return a - 12.0f; }
  float noteY() const { return box ? 14.0f : (a / 0.866f) / 0.97f * 0.34f; }
  float ledY() const { return box ? -(b / 0.92f) * 0.64f : -(a / 0.866f) / 0.97f * 0.56f; }
};
constexpr float kCell = 8.0f;
struct Cell { int q, r; float x, y, in; };  // komórka plastra: numer, środek, odległość od ścianki
Cell cellAt(float x, float y) {
  const float fr = y / (kCell * 0.866f), fq = x / kCell - fr * 0.5f, fs = -fq - fr;
  float q = std::round(fq), r = std::round(fr);
  const float s = std::round(fs), dq = std::fabs(q - fq), dr = std::fabs(r - fr), ds = std::fabs(s - fs);
  if (dq > dr && dq > ds) q = -r - s; else if (dr > ds) r = -q - s;
  Cell c{int(q), int(r), (q + r * 0.5f) * kCell, r * kCell * 0.866f, 0.0f};
  const float dx = std::fabs(x - c.x), dy = std::fabs(y - c.y);
  c.in = kCell * 0.5f - std::max(dx, dx * 0.5f + dy * 0.866f);
  return c;
}
// Rama ze szczeliną i klamrami w narożnikach, w środku membrana: plaster (bębny) albo rowki jak na talerzu (blachy).
Px padShape(const PadGeo& g, float x, float y, bool metal, bool hot) {
  Px p;
  float near = 0.0f;
  const float d = g.edge(x, y, near);
  if (d <= 0) return p;
  p.k = true;
  if (d < 8.5f) {
    p.h = 5.5f * sm(0, 2.6f, d) - 4.6f * sm(0, 1.6f, d - 6.4f);
    if (hot) p.ad = 0.10f;
    const float clamp = std::min(8.0f - near, 8.2f - d);
    if (clamp > 0) { p.h = std::max(p.h, 5.5f * sm(0, 2.0f, d) + 2.4f * sm(0, 1.6f, clamp)); if (std::fabs(near - 5.4f) < 0.6f) p.h -= 1.4f; }
    else if (d > 2.9f && d < 5.1f) { p.h -= 1.4f; p.e = 0.62f; }
    return p;
  }
  p.m = Navy;
  p.h = 0.9f + 1.8f * sm(0, 2.0f, d - 9.0f);
  p.ad = -0.10f - 0.10f * (y / g.a);
  if (d > 11.5f) {
    if (metal) {
      const float t = std::fmod(d - 11.5f, 6.0f);
      if (t < 3.6f) { p.h -= 1.5f; p.e = 0.35f; } else { p.m = Steel; p.ad = -0.16f; }
    } else if (const Cell c = cellAt(x, y); c.in > 0.9f) { p.h -= 1.5f; p.e = 0.35f; }
    else { p.m = Steel; p.ad = -0.16f; }
  }
  // Okienka: nazwa ze ściętymi końcami i mniejsza nuta pod nią; dioda EXT u góry.
  const float ny = std::fabs(y + 4.0f), nx = std::fabs(x), my = std::fabs(y - g.noteY());
  const float name = std::min(9.5f - ny, g.nameHalf() - nx - std::max(0.0f, ny - 3.0f) * 0.7f), note = std::min(7.0f - my, 29.0f - nx - my * 0.7f);
  const float led = 5.0f - std::hypot(x, y - g.ledY()), scr = std::max(name, note);
  if (scr > 0 || led > 0) {
    p.e = 0;
    const float in = std::max(scr, led);
    p.h = 3.4f * sm(0, 1.2f, in) - 3.4f * sm(0, 0.8f, in - 1.7f);
    p.m = in < 2.0f ? Steel : Navy;
    p.ad = in < 2.0f ? 0.0f : -0.24f;
  }
  return p;
}

// ---- podkłady faderów: x w poprzek (0 = oś), y w dół od górnego końca; zwraca światło 0..1
float cells(float up) { return std::fmod(up + 6000.0f, 6.0f); }
float pattern(int kind, float x, float y, float up, float ph) {
  const float p = std::fmod(ph * 3.0f, 1.0f), q = kTau * p;
  switch (kind) {
    case 0: {  // cewka: wyładowanie
      const float a = 2.5f * std::sin(y * 0.30f - 2 * q) * std::cos(y * 0.11f + q) + 1.3f * std::sin(y * 0.71f + 3 * q), b = 3.2f * std::sin(y * 0.19f + q + 2);
      return std::clamp(std::max(0.88f + 0.12f * std::sin(3 * q) - std::fabs(x - a) * 0.21f, 0.46f - std::fabs(x - b) * 0.20f), 0.18f, 1.0f);
    }
    case 1: {  // ogniwa: długa, spokojna fala
      if (cells(up + 4) <= 1.2f) return 0.0f;
      return 0.47f + 0.085f * std::sin(kTau * (std::floor((up + 4) / 6.0f) / 26.0f - ph)) + (std::fabs(x + 1.5f) < 1.8f ? 0.07f : 0.0f);
    }
    case 2: {  // tłok: wrzący płyn
      const float b = std::sin(y * 0.42f + q + 1.6f * std::sin(x * 0.9f + y * 0.13f)) + std::sin(y * 0.23f + x * 1.1f + 2 * q);
      return 0.50f + 0.20f * std::round(b);
    }
    case 3: {  // helisa: dwie nici
      const float f = kTau * (y / 26.0f + p), s = std::sin(f), c = std::cos(f);
      float e = 0.10f;
      for (int k = 0; k < 2; ++k) { const float sg = k ? -1.0f : 1.0f, d = std::fabs(x - 4.6f * s * sg); e = std::max(e, (0.66f + 0.30f * c * sg) * (1.0f - sm(1.2f, 2.3f, d))); }
      if (e < 0.2f && std::fmod((y / 26.0f + p) * 4.0f, 1.0f) < 0.26f && std::fabs(x) < std::fabs(4.6f * s)) e = 0.30f;
      return e;
    }
    case 4: {  // lawa: bąbelki
      float e = 0.30f + 0.12f * std::clamp(0.5f - (x + 3.0f) / 6.0f, 0.0f, 1.0f);
      constexpr float B[3][3] = {{-2.6f, 2.7f, 0.0f}, {2.8f, 1.9f, 11.0f}, {0.4f, 1.3f, 18.0f}};
      for (const auto& b : B) {
        const float v = y + p * 24.0f + b[2], yy = std::fmod(v, 24.0f) - 12.0f, r = std::hypot(x - b[0], yy);
        if (r < b[1]) e = std::hypot(x - b[0] + 0.7f, yy + 0.8f) < b[1] * 0.5f ? 0.97f : 0.72f;
      }
      return e;
    }
    default: {  // strumień: strzałki w górę
      const float g = std::fmod(y - std::fabs(x) * 0.9f + p * 9.0f + 90.0f, 9.0f);
      return g < 3.2f ? 0.78f : g < 5.0f ? 0.42f : 0.17f;
    }
  }
}
constexpr float kBore[6] = {7.0f, 6.4f, 7.4f, 7.0f, 7.0f, 6.6f};

struct NovaSkin final : Skin {
  NovaSkin() : Skin(kText, 0xff0c121du, 0xff111927u, 0xff556b82u, 0xff283648u, 0, false) { frameless = plugOpens = true; keyInk = 0xff1a2431u; }

  static Bank& bank(const ResolvedTheme& rt) { return *rt.nova; }
  static uint32_t acc(const ResolvedTheme& rt, uint32_t a) { return a ? a : rt.colors.accent; }

  void palette(Palette& c) const override {
    c.accent = toneOf(c.accent).light;
    c.accent2 = toneOf(c.accent2).light;
    c.bg = c.header = c.cheek = kBack;
    c.panel = c.sectionBg = kPlateC;
    c.border = 0xff3b4d63u;
    c.text = kText;
    c.dim = kFaint;
    c.lcdBg = 0xff0c121du;
    c.lcdText = kText;
  }
  void lightPlate(Palette& c) const override {
    c.panel = c.sectionBg = kPaleC;
    c.border = 0xff64778bu;
    c.text = 0xff101822u;
    c.dim = 0xff33424fu;
  }
  Track faderTrack(const FaderDrawSpec& s) const override {
    if (!s.vertical) return {s.rect.x + 9.0, std::max(s.rect.x + 18.0, s.rect.right() - 9.0)};
    const double top = s.rect.y + (s.showValueAbove ? 30.0 : 16.0), bot = s.rect.bottom() - (s.showLabelBelow && !s.label.empty() ? 31.0 : 16.0);
    return {std::round(top), std::round(std::max(top + 12.0, bot))};
  }

  void backdrop(BLContext& ctx, const ThemeEngine&, const ResolvedTheme& rt, double w, double h) const override {
    Bank& b = bank(rt);
    b.beginFrame();
    hex(ctx, rt, {0, 0, w, h});
  }
  static void hex(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
    ctx.fill_rect(r.x, r.y, r.w, r.h, BLRgba32(kBack));
    const Baked& t = bank(rt).get(Bank::key({KField, 0}), 64, 72, 1, 0, 0, false, [](float x, float y) {
      const int xi = int(x), yi = int(y), row = yi / 9, col = (xi + (row % 2) * 8) % 16;
      Px p;
      p.k = (col == 0 && yi % 9 < 6) || (yi % 9 == 7 && col < 9);
      p.dk = 1.6f;
      p.m = Navy;
      return p;
    });
    ctx.fill_rect(r.x, r.y, r.w, r.h, BLPattern(t.img, BL_EXTEND_MODE_REPEAT));
  }
  void inset(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, Spot spot, bool hot, uint32_t accent) const override {
    switch (spot) {
      case Spot::Stage: hex(ctx, rt, r); break;
      case Spot::Bar: hex(ctx, rt, r); plate(ctx, rt, ri(r.x) + 4, ri(r.y) + 2, ri(r.w) - 8, ri(r.h) + (r.h > 60.0 ? 10 : -4), 0, rt.colors.accent); break;  // wysoki pas klawiatury schodzi pod krawędź okna
      case Spot::Well: window(ctx, rt, r, 6.0); break;
      case Spot::Pill: lamp(ctx, rt, r, accent != 0, hot, accent, false); break;
      case Spot::Strip:
        plate(ctx, rt, ri(r.x), ri(r.y), ri(r.w), ri(r.h), 0, accent);
        if (hot) frame(ctx, r.inset(1.0, 1.0), 11.0, toneOf(accent).light, 2.0);
        break;
    }
  }

  // Płyta sekcji: stalowa rama ze szczeliną światła; `title` = szerokość napisu, 0 = bez nagłówka.
  static void plate(BLContext& ctx, const ResolvedTheme& rt, int x, int y, int w, int h, int title, uint32_t accent) {
    const bool light = pale(rt);
    const float W = float(w), H = float(h), rad = std::min(13.0f, std::min(W, H) * 0.4f), vw = std::min(W - 40.0f, std::max(float(title) + 22.0f, W * 0.46f));
    put(ctx, bank(rt).get(Bank::key({KPlate, w, h, title, accent, light}), w, h, w * h > 30000 ? 2 : 3, accent, 3, false, [=](float X, float Y) {
      Px p;
      const float d = rr(X, Y, 0, 0, W, H, rad);
      if (d <= 0) return p;
      p.k = true;
      p.h = 5 * sm(0, 2.6f, d) - 4.4f * sm(0, 1.4f, d - 6.2f);
      if (d > 2.6f && d < 4.4f) {
        p.h -= 1.3f;
        const float per = std::fabs(Y - H / 2) > H / 2 - 7 ? X : Y;
        if (d > 2.7f && d < 4.3f && std::fmod(per, 46.0f) < 40 && (!title || std::fabs(X - W / 2) > W * 0.16f)) p.e = 0.40f;
      }
      if (d >= 7) { p.m = light ? Pale : Navy; p.ad = (light ? 0.02f : -0.06f) - 0.16f * std::clamp((Y - 20) / H, 0.0f, 1.0f); }
      if (title && d > 7.5f) {
        for (float a : {-1.0f, 1.0f}) if (std::fabs(X - W / 2 - a * W * 0.30f - a * std::clamp(Y - H * 0.62f, 0.0f, 10.0f)) < 0.55f) p.h -= 0.9f;
        if (std::fabs(Y - H + 13) < 0.55f) p.h -= 0.9f;
      }
      if (title) {
        const float i = rr(X, Y, 12, 2, W - 12, 20, 8), v = rr(X, Y, W / 2 - vw / 2, 4, W / 2 + vw / 2, 18, 7);
        if (i > 0) { p.h = 5.6f * sm(0, 2, i) + 1; p.m = Steel; p.ad = p.e = 0; }
        if (i > 3 && v < -2.5f) { p.h = 3.5f; p.ad = -0.34f + 0.62f * std::fmod(std::fabs(X - W / 2) + Y * 0.8f, 7.0f) / 7.0f; }
        if (v > 0) { p.h = 1.2f; p.m = Navy; p.ad = -0.12f; p.e = v < 1.3f ? 0.42f : std::fabs(Y - 11) < 6 ? 0.15f : 0.0f; }
      }
      return p;
    }), x, y);
  }

  void panel(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& title, uint32_t accent) const override {
    accent = acc(rt, accent);
    const int x = ri(r.x), y = ri(r.y), w = ri(r.right()) - x, h = ri(r.bottom()) - y;
    if (w < 8 || h < 8) return;
    bank(rt).beginSection(r.x, r.y, r.w, r.h);
    const int tw = title.empty() ? 0 : std::max(1, ri(measureTextWidth(themes.makeSansFont(9.6f, true), title)));
    plate(ctx, rt, x, y, w, h, tw, accent);
    if (tw) label(ctx, themes, title, x + w * 0.5, y + 11.0, w - 50.0, 9.6f, inkOf(accent));
  }

  void window(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double) const override {
    const int x = ri(r.x), y = ri(r.y), w = ri(r.right()) - x, h = ri(r.bottom()) - y;
    const float W = float(w), H = float(h), rad = std::min(8.0f, std::min(W, H) * 0.4f);
    put(ctx, bank(rt).get(Bank::key({KLcd, w, h}), w, h, w * h > 30000 ? 2 : 4, 0, 0, false, [=](float X, float Y) {
      Px p;
      const float d = rr(X, Y, 0, 0, W, H, rad);
      p.k = d > 0;
      p.h = 2.4f * sm(0, 1.2f, d) - 3 * sm(0, 0.8f, d - 1.8f);
      p.m = d < 2 ? Steel : Navy;
      p.ad = d > 2 ? -0.22f : -0.1f;
      return p;
    }), x, y);
  }
  void tipPlate(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) const override { plate(ctx, rt, ri(r.x), ri(r.y), ri(r.w), ri(r.h), 0, rt.colors.accent); }

  void lcd(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const std::string& s, double cx, double cy, double maxW, uint32_t ink) const {
    const double w = std::min(maxW, std::max(38.0, measureTextWidth(themes.makeSansFont(9.0f, true), s) + 12.0));
    window(ctx, rt, {std::round(cx - w * 0.5), std::round(cy - 6.0), std::round(w), 13.0}, 5.0);
    label(ctx, themes, s, cx, cy + 0.5, w - 6.0, 9.0f, ink);
  }

  void knob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, uint32_t accent) const override {
    Bank& b = bank(rt);
    accent = acc(rt, accent);
    const float norm = float(std::clamp(s.norm, 0.0, 1.0));
    const bool hot = s.hovered || s.dragging, light = pale(rt);
    const double foot = (s.valueText.empty() ? 0.0 : 14.0) + (s.label.empty() ? 0.0 : 12.0);
    const int R = std::clamp(int(std::min(s.rect.w * 0.5 - 7.0, (s.rect.h - foot - 13.0) * 0.5)), 8, 24), S = 2 * R + 20;
    const int cx = ri(s.rect.cx()), cy = ri(s.rect.y + 7.0 + R + std::max(0.0, (s.rect.h - foot - 13.0 - 2.0 * R) * 0.35)), x0 = cx - S / 2, y0 = cy - S / 2;
    const int kind = b.pickKnob(s.rect.cx(), s.rect.cy(), s.label), step = ri(norm * 160.0);
    const float n = float(step) / 160.0f, a = kA0 + n * kSweep, ca = std::cos(a), sa = std::sin(a), fr = float(R), half = float(S) * 0.5f;
    ctx.save();
    // Gniazdo pokrętła i tor pierścienia.
    put(ctx, b.get(Bank::key({KWell, R}), S, S, 3, 0, 0, false, [=](float X, float Y) {
      Px p;
      p.k = std::hypot(X - half - 1.0f, Y - half - 2.0f) <= fr + 4.0f;
      p.dk = 6.0f;
      return p;
    }), x0, y0);
    const Tone tone = toneOf(accent), hi = {inkOf(accent, 0.3f), tone.light};
    {
      const BLImageData d = b.scratch(S, S);
      const double lo = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), up = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
      const ModTint tint = s.mod.active ? tinted(themes, rt, s.mod, accent) : ModTint{{0}, 1};
      const float zero = s.bipolar ? 0.5f : 0.0f, from = std::min(zero, norm), to = std::max(zero, norm);
      for (int y = 0; y < S; ++y) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(d.pixel_data) + intptr_t(y) * d.stride);
        for (int x = 0; x < S; ++x) {
          const float dx = float(x) + 0.5f - half, dy = float(y) + 0.5f - half, q = std::hypot(dx, dy) - fr;
          if (q < 0.8f || q > 5.4f) continue;
          const float t = std::fmod(std::atan2(dy, dx) - kA0 + 2.0f * kTau, kTau) / kSweep;
          if (t > 1.0f) continue;
          if (q < 1.6f || q > 4.4f) { row[x] = steel(0); continue; }
          row[x] = s.mod.active && t >= lo && t <= up ? inkOf(tint.at((t - lo) / std::max(1e-4, up - lo)), 0.5f)
                   : t >= from && t <= to             ? (q > 2.4f ? (hot ? hi.light : tone.light) : mix(tone.deep, tone.light, 0.5f))
                                                      : light ? 0xff445466u : 0xff1a2238u;
        }
      }
      b.blitScratch(ctx, x0, y0, S, S);
    }
    const bool live = kind == 0 || kind == 3;
    const Baked& k = b.get(Bank::key({KKnob, kind, R, step, accent}), S, S, 4, accent, 0, live, [=](float X, float Y) {
      KnobAt g;
      g.x = (X - half) / fr;
      g.y = (Y - half) / fr;
      g.r = std::hypot(g.x, g.y);
      g.ang = std::atan2(g.y, g.x);
      g.t = g.ang - a;
      g.u = g.x * ca + g.y * sa;
      g.v = -g.x * sa + g.y * ca;
      if (g.r > 1.1f) return Px{};
      Px p = knobShape(kind, g, n);
      p.h *= fr;
      return p;
    });
    put(ctx, k, x0, y0);
    if (live) {  // światło pod łopatami krąży, pierścień reaktora mruga; bryła i wskaźnik stoją
      const float ph = b.phase();
      const BLImageData d = b.scratch(S, S);
      const float pulse = kind == 3 ? 0.055f * std::sin(kTau * 2 * ph) + 0.035f * std::sin(kTau * 5 * ph) : 0.0f;
      for (int y = 0; y < S; ++y) {
        auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(d.pixel_data) + intptr_t(y) * d.stride);
        for (int x = 0; x < S; ++x) {
          const size_t i = size_t(y) * size_t(S) + size_t(x);
          if (!k.base[i] || k.e[i] < 0.06f) continue;
          const float e = kind == 3 ? k.e[i] + pulse : k.e[i] * (1.0f + 0.42f * std::cos(2.0f * std::atan2(float(y) + 0.5f - half, float(x) + 0.5f - half) - kTau * ph));
          row[x] = e > 0.13f ? emit(tone, e, bayer(x, y)) : k.base[i];
        }
      }
      b.blitScratch(ctx, x0, y0, S, S);
    }
    if (s.mod.active) {
      const float na = kA0 + kSweep * float(std::clamp(s.mod.currentNorm, 0.0, 1.0));
      dot(ctx, cx + std::cos(na) * (fr + 3.0f), cy + std::sin(na) * (fr + 3.0f), accent);
    }
    double y = cy + R + 11.0;
    if (!s.valueText.empty()) { lcd(ctx, themes, rt, s.valueText, cx, y, s.rect.w - 1.0, inkOf(accent, 0.62f)); y += 13.0; }
    if (!s.label.empty()) label(ctx, themes, s.label, cx, y, s.rect.w - 1.0, 9.0f, hot ? (light ? 0xff000000u : 0xffffffffu) : rt.colors.text);
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    ctx.restore();
  }
  // Zakres kilku źródeł jest w innych motywach biały; tutaj bierze kolor kontrolki, tylko jaśniejszy.
  static ModTint tinted(const ThemeEngine& themes, const ResolvedTheme& rt, const StudioModel::ModVisualRange& m, uint32_t accent) {
    ModTint t = modTint(themes, m, rt.colors.accent2);
    for (int i = 0; i < t.n; ++i) if (toHsv(t.c[i]).s < 0.12) t.c[i] = accent;
    return t;
  }
  static void dot(BLContext& ctx, double x, double y, uint32_t accent) {
    x = std::floor(x) + 0.5;
    y = std::floor(y) + 0.5;
    ctx.fill_circle(x, y, 4.6, BLRgba32(steel(0)));
    ctx.fill_circle(x, y, 3.5, BLRgba32(toneOf(accent).light));
    ctx.fill_circle(x, y, 2.5, BLRgba32(0xffffffffu));
  }

  void fader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, uint32_t accent) const override {
    Bank& b = bank(rt);
    accent = acc(rt, accent);
    const bool v = s.vertical, hot = s.hovered || s.dragging, light = pale(rt);
    const float norm = float(std::clamp(s.norm, 0.0, 1.0));
    const Track t = faderTrack(s);
    const int kind = b.pickFader(s.rect.cx(), s.rect.cy(), s.label);
    const int over = v ? 16 : 8, L = ri(t.b - t.a) + 2 * over, along0 = ri(t.a) - over, axis = ri(v ? s.rect.cx() : s.rect.cy());
    const float bore = v ? kBore[kind] : 3.2f, handle = v ? float(over) + (1.0f - norm) * float(t.b - t.a) : float(over) + norm * float(t.b - t.a);
    ctx.save();
    if (v && s.rect.w >= 46.0)
      for (int k = 0; k <= 10; ++k) {
        const int len = k % 5 ? 3 : 5, y = ri(t.a + (t.b - t.a) * k / 10.0);
        const BLRgba32 c(k % 5 ? steel(light ? 6 : 3) : steel(light ? 4 : 5));
        ctx.fill_rect(axis - 17 - len, y, len, 1, c);
        ctx.fill_rect(axis + 17, y, len, 1, c);
      }
    // Obudowa prowadnicy ze skuwkami.
    const int half = v ? 18 : 8, A = 2 * half;
    put(ctx, b.get(Bank::key({KTrack, kind, L, v, accent}), v ? A : L, v ? L : A, 3, accent, 2, false, [=](float X, float Y) {
      const float x = (v ? X : Y) - float(half), y = v ? Y : X, len = float(L);
      Px p;
      if (!v) {
        const float d = rr(x, y, -6, 0, 6, len, 6);
        p.k = d > 0;
        p.h = 3.5f * sm(0, 1.6f, d) - 4 * sm(0, 0.8f, d - 2.2f);
        p.dk = d > 2.6f ? 1.4f : 0.0f;
        return p;
      }
      if (kind != 0) {
        const float wall = kind == 2 ? 3.4f : kind == 1 ? 3.6f : 3.0f, d = rr(x, y, -bore - wall, 5, bore + wall, len - 5, std::min(bore + wall, kind == 1 ? 10.0f : 6.0f));
        if (d > 0) { p.k = true; p.h = 4 * sm(0, 2.2f, d); }
      }
      const float in = rr(x, y, -bore, 9, bore, len - 9, kind == 1 || kind == 0 ? bore : 3.0f);
      if (in > 0) { p.k = true; p.h = -1; p.dk = 1.5f; }
      if (kind == 0) {  // pierścienie cewki
        const int rings = std::max(2, int((len - 32) / 20));
        for (int i = 1; i < rings; ++i) {
          const float y0 = 16 + float(i) * (len - 32) / float(rings), d = rr(x, y, -9.5f, y0 - 2, 9.5f, y0 + 2, 2);
          if (d > 0) { p.k = true; p.h = 5 * sm(0, 1.4f, d); p.dk = 0; }
        }
      }
      const float ew = kind == 2 ? 13.0f : 11.0f;
      for (float y0 : {1.0f, len - 13.0f}) {
        const float d = rr(x, y, -ew, y0, ew, y0 + 12, 6);
        if (d > 0) { p.k = true; p.dk = 0; p.h = 6 * sm(0, 2.4f, d) - (d > 2.6f && d < 4 ? 1.6f : 0.0f); p.e = d > 2.7f && d < 3.9f ? 0.40f : 0.0f; }
      }
      return p;
    }), v ? axis - half : along0, v ? along0 : axis - half);
    channel(ctx, b, themes, rt, s, kind, v, axis, along0, L, over, bore, handle, accent);
    // Uchwyt.
    const int gw = v ? int(std::clamp(s.rect.w * 0.5 - 1.0, 9.0, 15.0)) : 0;
    const int GW = v ? 2 * gw + 2 : 16, GH = v ? 24 : 20;
    const Baked& grip = b.get(Bank::key({KGrip, v ? kind : 9, gw, hot, accent}), GW, GH, 5, accent, 2, false, [=](float X, float Y) { return gripShape(v ? kind : 9, X - float(GW) * 0.5f, Y - float(GH) * 0.5f, float(gw), hot); });
    const int at = along0 + ri(handle);
    put(ctx, grip, (v ? axis : at) - GW / 2, (v ? at : axis) - GH / 2);
    if (s.mod.active) {
      const double m = std::clamp(s.mod.currentNorm, 0.0, 1.0), pos = v ? t.b - m * (t.b - t.a) : t.a + m * (t.b - t.a);
      dot(ctx, v ? axis : pos, v ? pos : axis, accent);
    }
    if (v && s.showValueAbove) label(ctx, themes, s.valueText, s.rect.cx(), s.rect.y + 7.0, s.rect.w - 1.0, 9.0f, light ? rt.colors.text : inkOf(accent, 0.62f));
    if (v && s.showLabelBelow && !s.label.empty()) label(ctx, themes, s.label, s.rect.cx(), s.rect.bottom() - 7.0, s.rect.w - 1.0, 9.0f, hot ? (light ? 0xff000000u : 0xffffffffu) : rt.colors.text);
    if (s.multiSelected) frame(ctx, s.rect, 5.0, kSelect, 1.2);
    ctx.restore();
  }

  // Wnętrze prowadnicy liczone co klatkę: wartość = wzór, zakres modulacji = ten sam wzór jaśniej.
  static void channel(BLContext& ctx, Bank& b, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, int kind, bool v, int axis, int along0, int L, int over, float bore, float handle, uint32_t accent) {
    const int half = int(std::ceil(bore)), A = 2 * half, w = v ? A : L, h = v ? L : A;
    const double lo = std::clamp(std::min(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0), up = std::clamp(std::max(s.mod.minNorm, s.mod.maxNorm), 0.0, 1.0);
    const bool mod = s.mod.active && up > lo;
    const float run = float(L - 2 * over), ph = b.phase(), edge = v ? 9.0f : 2.6f, rad = !v || kind < 2 ? bore : 3.0f;
    const Tone tone = toneOf(accent);
    ModTint tint{{accent}, 1};
    if (mod) tint = tinted(themes, rt, s.mod, accent);
    Tone tints[6];
    for (int i = 0; i < tint.n; ++i) tints[i] = toneOf(tint.c[i]);
    const int rings = std::max(2, int((float(L) - 32) / 20));
    const BLImageData d = b.scratch(w, h);
    for (int j = 0; j < L; ++j) {
      const float y = float(j) + 0.5f, up01 = v ? 1.0f - (y - float(over)) / run : (y - float(over)) / run;
      const bool inMod = mod && up01 >= float(lo) && up01 <= float(up), lit = v ? y > handle : y < handle;
      if (v && kind == 0 && y > 14 && y < float(L) - 14) {  // pierścienie zostają na wierzchu
        const float step = (float(L) - 32) / float(rings), r = y - 16, k = std::round(r / step);
        if (k >= 1 && k < float(rings) && std::fabs(r - k * step) <= 2.0f) continue;
      }
      if (v && (j < 13 || j >= L - 13)) continue;
      const Tone& c = inMod ? tints[std::clamp(int((up01 - float(lo)) / float(up - lo) * float(tint.n)), 0, tint.n - 1)] : tone;
      const float upPx = v ? float(L - over) - y : y - float(over);
      for (int i = 0; i < A; ++i) {
        const float x = float(i) + 0.5f - float(half);
        if (rr(x, y, -bore, edge, bore, float(L) - edge, rad) <= 0.5f) continue;
        const int X = v ? i : j, Y = v ? j : i;
        auto& out = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(d.pixel_data) + intptr_t(Y) * d.stride)[X];
        const float th = bayer(X, Y), dome = std::sqrt(std::max(0.0f, 1.0f - x * x / (bore * bore)));
        if (v && kind == 2 && lit && std::fabs(x) < 2.6f) { out = steel(int(3.0f + 5.0f * std::sqrt(1.0f - x * x / 6.8f) - (x > 0 ? 1.5f : 0.0f) + th)); continue; }
        if (!v && std::fmod(y, 4.0f) < 1.0f) { out = steel(0); continue; }
        const float pat = v ? pattern(kind, x, y, upPx, ph) : 0.50f + 0.09f * std::sin(kTau * (std::floor(y / 4.0f) / 26.0f - ph));
        const bool cell = kind == 1 || !v;
        float e = pat;
        if (inMod) e = pat <= 0 ? 0.0f : cell ? 0.93f + (pat - 0.47f) * 0.5f : std::min(1.0f, pat * 0.72f + 0.27f);
        else if (!lit) {
          if (kind == 0 && v) { out = steel(int(0.8f + 1.9f * dome + th)); continue; }
          e = pat <= 0 ? 0.0f : cell ? 0.13f : pat > 0.45f ? 0.15f : 0.06f;
        }
        out = e > 0.12f ? emit(c, e, th) : steel(th > 0.75f ? 1 : 0);
      }
    }
    b.blitScratch(ctx, v ? axis - half : along0, v ? along0 : axis - half, w, h);
  }

  static Px gripShape(int kind, float x, float y, float hw, bool hot) {
    Px p;
    const float ax = std::fabs(x), ay = std::fabs(y), hv = hot ? 0.10f : 0.0f;
    auto body = [&](float w, float h, float rad, float H = 9.0f) { const float d = rr(x, y, -w, -h, w, h, rad); p.k = d > 0; p.h = H * sm(0, 2.8f, d); p.ad = hv; return d; };
    auto bar = [&](float w, float t) { if (ay < t && ax < w) p.e = 1.0f; };
    switch (kind) {
      case 0: { body(hw, 9, 9); const float r = std::hypot(x, y); if (r < 6) p.h -= 3; if (r < 5) p.e = std::clamp(1.05f - r * 0.13f, 0.0f, 1.0f); break; }
      case 1: { const float d = body(hw, 8, 8); if (d > 4.2f) { p.h -= 3; p.m = Navy; } if (d > 4.4f) p.e = 0.5f; bar(hw - 6, 1.4f); break; }
      case 2: body(hw, 10, 5); if (std::fabs(ay - 6) < 0.9f) p.h -= 2; if (ay < 2.6f && ax < hw - 4) p.h -= 2; bar(hw - 5, 1.6f); break;
      case 3: body(hw - 1, 9, 2.5f); for (float g : {-4.6f, 0.0f, 4.6f}) { if (std::fabs(y - g) < 1.2f && ax < hw - 5) p.h -= 1.8f; if (std::fabs(y - g) < 0.8f && ax < hw - 5.5f) p.e = g == 0 ? 1.0f : 0.42f; } break;
      case 4: { body(hw - 0.5f, 8.5f, 8.5f); const float w = rr(x, y, -hw + 6, -3.6f, hw - 6, 3.6f, 3.6f); if (w > 0) p.h -= 4; if (w > 0.3f) p.e = 0.5f; bar(hw - 7, 0.9f); break; }
      case 5: body(hw, 7, 7); for (float g : {6.0f, 10.0f}) if (std::fabs(ax - g) < 0.9f && ay < 4.6f) p.h -= 2; if (ax < 3.4f && ay < 4.4f) p.h -= 2; if (ax < 2.6f && ay < 1.5f) p.e = 1; if (ax > 10.9f && ax < hw - 1 && ay < 1.2f) p.e = 0.8f; break;
      default: { const float d = rr(x, y, -7, -9.5f, 7, 9.5f, 6); p.k = d > 0; p.h = 8 * sm(0, 2.4f, d); p.ad = hv; if (ax < 1.2f && ay < 6) p.e = 1; }
    }
    return p;
  }

  void wheel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double norm, bool, bool hot) const override {
    const int x = ri(r.x), y = ri(r.y), w = ri(r.w), h = ri(r.h), at = ri((1.0 - std::clamp(norm, 0.0, 1.0)) * 40.0);
    const float W = float(w), H = float(h), py = 9 + (H - 18) * float(at) / 40.0f;
    put(ctx, bank(rt).get(Bank::key({KWheel, w, h, at, hot, rt.colors.accent}), w, h, 3, rt.colors.accent, 1, false, [=](float X, float Y) {
      Px p;
      const float d = rr(X, Y, 0, 0, W, H, 8), v = (Y - H / 2) / (H / 2);
      p.k = d > 0;
      p.h = 4 * sm(0, 2, d) - 3 * sm(0, 1, d - 3);
      if (d > 4) { p.h = 3 * std::sqrt(std::max(0.0f, 1 - v * v)) + (std::fmod(Y, 7.0f) > 2 ? 0.8f : 0.0f); p.ad = hot ? 0.06f : 0.0f; if (std::fabs(Y - py) < 1.8f) p.e = 0.9f; }
      return p;
    }), x, y);
  }

  uint32_t cap(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool lit, bool hovered, uint32_t accent, bool = false) const override { return lamp(ctx, rt, r, lit, hovered, accent, false); }
  // Kapsuła klawisza: cała świeci albo ma tylko lampkę po lewej.
  static uint32_t lamp(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool lit, bool hovered, uint32_t accent, bool dotOnly) {
    accent = acc(rt, accent);
    const int x = ri(r.x), y = ri(r.y), w = std::max(4, ri(r.right()) - x), h = std::max(4, ri(r.bottom()) - y);
    const float W = float(w), H = float(h), rad = std::min(h > 44 ? 9.0f : 12.0f, std::min(W, H) * 0.5f);
    const uint32_t key = lit || dotOnly ? accent : 0u;
    put(ctx, bank(rt).get(Bank::key({KCap, w, h, lit, hovered, dotOnly, key}), w, h, 4, accent, 1, false, [=](float X, float Y) {
      Px p;
      const float d = rr(X, Y, 0, 0, W, H, rad);
      p.k = d > 0;
      p.h = 4 * sm(0, 1.8f, d) - 2.4f * sm(0, 1, d - 2.8f);
      p.m = d < 3.2f ? Steel : Navy;
      p.ad = (d < 3.2f ? -0.05f : 0.06f) + (hovered ? 0.12f : 0.0f);
      if (dotOnly) {
        const float q = std::hypot(X - 9, Y - H / 2);
        if (q < 2.4f) p.e = lit ? 1.0f : 0.16f;
        else if (lit && d > 3.3f && d < 4.4f) p.e = 0.42f;
      } else if (lit && d > 3.4f) p.e = (hovered ? 0.66f : 0.60f) + 0.075f * sm(0, H * 0.5f, d - 3);
      return p;
    }), x, y);
    return lit && !dotOnly ? kOnLight : lit ? inkOf(accent) : kText;
  }

  void button(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s, uint32_t accent) const override {
    ctx.save();
    const uint32_t c = cap(ctx, rt, s.rect, s.active, s.hovered, accent);
    if (const Glyph g = waveOf(s.text); g != Glyph::None) glyph(ctx, g, s.rect.cx(), s.rect.cy(), std::min(17.0, s.rect.w - 12.0), std::min(7.5, s.rect.h - 10.0), c, 1.5);
    else label(ctx, themes, s.text, s.rect.cx(), s.rect.cy(), s.rect.w - 4.0, std::min(9.6f, s.fontSize), c);
    ctx.restore();
  }

  void toggle(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s, const RectF& b, uint32_t accent) const override {
    ctx.save();
    std::string name = s.label;
    const std::string& state = s.on ? s.onText : s.offText;
    if (const Glyph g = switchGlyph(state, name); g != Glyph::None) glyph(ctx, g, b.cx(), b.cy(), std::min(18.0, b.w - 12.0), 8.0, lamp(ctx, rt, b, s.on, s.hovered, accent, false), 1.5);
    else {
      const bool dotted = b.w >= 44.0 && b.h >= 13.0;
      label(ctx, themes, state, b.cx() + (dotted ? 4.0 : 0.0), b.cy(), b.w - (dotted ? 20.0 : 6.0), 9.0f, lamp(ctx, rt, b, s.on, s.hovered, accent, dotted));
    }
    if (!name.empty()) label(ctx, themes, name, s.rect.cx(), b.bottom() + 8.0, s.rect.w - 1.0, 9.0f, rt.colors.text);
    ctx.restore();
  }

  void selector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s, const RectF& b) const override {
    const int n = int(s.options.size());
    if (n == 0) return;
    const int cols = s.columns > 1 ? s.columns : (s.vertical ? 1 : n), rows = (n + cols - 1) / cols;
    const int x = ri(b.x), y = ri(b.y), w = ri(b.right()) - x, h = ri(b.bottom()) - y;
    const float W = float(w), H = float(h), cw = (W - 6) / float(cols), ch = (H - 6) / float(rows);
    const uint32_t accent = acc(rt, s.accent);
    ctx.save();
    put(ctx, bank(rt).get(Bank::key({KShell, w, h, cols}), w, h, 3, 0, 1, false, [=](float X, float Y) {
      Px p;
      const float d = rr(X, Y, 0, 0, W, H, std::min(8.0f, H / 2));
      p.k = d > 0;
      p.h = 4 * sm(0, 1.8f, d) - 2.8f * sm(0, 1, d - 2.6f);
      p.m = d < 3 ? Steel : Navy;
      p.ad = d < 3 ? -0.05f : -0.10f;
      if (d > 3 && X > 6 && X < W - 6 && std::fmod(X - 3, cw) < 0.9f) p.h -= 1.2f;
      return p;
    }), x, y);
    for (int i = 0; i < n; ++i) {
      const RectF cell{x + 3.0 + (i % cols) * cw, y + 3.0 + (i / cols) * ch, cw, ch};
      const std::string& text = s.options[size_t(i)];
      uint32_t c = i == s.hoveredIndex ? 0xffffffffu : 0xff9eb3c4u;
      if (i == s.selectedIndex) {
        const int cx = ri(cell.x), cy = ri(cell.y), pw = ri(cell.right()) - cx, phh = ri(cell.bottom()) - cy;
        const float PW = float(pw), PH = float(phh);
        put(ctx, bank(rt).get(Bank::key({KCell, pw, phh, accent}), pw, phh, 4, accent, 0, false, [=](float X, float Y) {
          Px p;
          const float d = rr(X, Y, 0.5f, 0.3f, PW - 0.5f, PH - 0.3f, std::min(5.0f, PH / 2));
          p.k = d > 0;
          p.e = d > 0 ? 0.60f + 0.075f * sm(0, 4.0f, d) : 0.0f;
          return p;
        }), cx, cy);
        c = kOnLight;
      }
      if (const Glyph g = waveOf(text); g != Glyph::None) glyph(ctx, g, cell.cx(), cell.cy(), std::min(17.0, cell.w - 9.0), std::clamp(cell.h - 6.0, 4.0, 8.0), c, 1.4);
      else label(ctx, themes, text, cell.cx(), cell.cy(), cell.w - 2.0, 9.0f, c);
    }
    ctx.restore();
  }

  void dropdown(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, bool open, bool hovered) const override {
    ctx.save();
    cap(ctx, rt, r, false, open || hovered, 0);
    const bool arrow = r.w > 34.0;
    label(ctx, themes, text, r.x + 10.0, r.cy(), r.w - (arrow ? 29.0 : 14.0), 9.6f, inkOf(rt.colors.accent, 0.7f), TextAlign::Left);
    if (arrow) drawIcon(ctx, IconKind::ChevDown, r.right() - 12.0, r.cy(), 7.0, open ? rt.colors.accent : kFaint);
    ctx.restore();
  }

  void whiteKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override { key(ctx, rt, k, lit, press, true); }
  void blackKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const override { key(ctx, rt, k, lit, press, false); }
  static void key(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press, bool white) {
    const int x = ri(k.x), y = ri(k.y), w = ri(k.right()) - x, h = ri(k.bottom()) - y;
    const float W = float(w), H = float(h);
    const uint32_t accent = lit ? acc(rt, press) : rt.colors.accent;
    put(ctx, bank(rt).get(Bank::key({white ? KWhite : KBlack, w, h, lit, accent}), w, h, 4, accent, white ? 0 : 2, false, [=](float X, float Y) {
      Px p;
      if (white) {
        const float d = rr(X, Y, 0, -10, W, H - 1, 6);
        p.k = d > 0;
        p.h = 5 * sm(0, 2.2f, d);
        p.ad = 0.20f - 0.10f * Y / H;
        if (rr(X, Y, 9, H - 25, W - 9, H - 21, 2) > 0) p.e = 0.50f;
      } else {
        const float d = rr(X, Y, 0, -10, W, H, 6);
        p.k = d > 0;
        p.m = Dark;
        p.h = 7 * sm(0, 3, d) - (rr(X, Y, 6, -8, W - 6, H - 12, 4) > 0 ? 1.6f : 0.0f);
        p.ad = -0.10f;
        if (rr(X, Y, W * 0.32f, H - 9, W * 0.68f, H - 6, 1.5f) > 0) p.e = 0.60f;
      }
      if (lit && p.h > 3.4f && Y > 1) p.e = 0.40f + 0.30f * Y / H;
      return p;
    }), x, y);
  }

  void scrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& leftBtn, const RectF& rightBtn, const RectF& track, const RectF& thumb, bool hovLeft, bool hovRight, bool hovTrack) const override {
    window(ctx, rt, {track.x, track.cy() - 5.0, track.w, 10.0}, 5.0);
    cap(ctx, rt, {thumb.x, thumb.cy() - 6.0, thumb.w, 12.0}, false, hovTrack, 0);
    drawIcon(ctx, IconKind::ChevLeft, leftBtn.cx(), leftBtn.cy(), 8.0, cap(ctx, rt, leftBtn, false, hovLeft, 0));
    drawIcon(ctx, IconKind::ChevRight, rightBtn.cx(), rightBtn.cy(), 8.0, cap(ctx, rt, rightBtn, false, hovRight, 0));
  }

  void step(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& number, bool on, bool playing, uint32_t accent) const override {
    accent = acc(rt, accent);
    const int x = ri(r.x), y = ri(r.y), w = ri(r.right()) - x, h = ri(r.bottom()) - y;
    const float W = float(w), H = float(h);
    put(ctx, bank(rt).get(Bank::key({KStep, w, h, on, playing, accent}), w, h, 3, accent, 1, false, [=](float X, float Y) {
      Px p;
      const float d = rr(X, Y, 0, 0, W, H, 7);
      p.k = d > 0;
      p.h = 5 * sm(0, 2.5f, d) - 1.6f * sm(0, 1, d - 3);
      p.m = d < 3.4f ? Steel : Navy;
      p.ad = d < 3.4f ? -0.05f : 0.04f;
      if (on && d > 3.6f) p.e = 0.46f + 0.22f * sm(0, H * 0.5f, d);
      if (rr(X, Y, 8, 6, W - 8, 10, 2) > 0) p.e = playing ? 1.0f : on ? 0.95f : 0.15f;
      if (playing && d > 1.2f && d < 3.2f) p.e = 0.95f;
      return p;
    }), x, y);
    label(ctx, themes, number, r.cx(), r.cy() + 5.0, r.w - 6.0, 9.6f, on ? kOnLight : kFaint);
  }
  bool channelKey(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, uint32_t color, bool selected, bool hovered) const override {
    const uint32_t c = cap(ctx, rt, r, selected, hovered, color);
    label(ctx, themes, text, r.cx(), r.cy(), r.w - 8.0, 9.6f, selected ? c : inkOf(color, 0.35f));
    return true;
  }
  void pad(BLContext& ctx, const BLPath& shape, double cx, double cy, double, uint32_t color, bool selected, bool hot) const override {
    const Tone t = toneOf(color);
    ctx.save();
    ctx.translate(cx, cy);
    ctx.scale(0.97);
    ctx.translate(-cx, -cy);
    ctx.fill_path(shape, BLRgba32(selected ? mix(kPlateC, t.deep, 0.65f) : hot ? 0xff283648u : kPlateC));
    ctx.set_stroke_width(5.0);
    ctx.stroke_path(shape, BLRgba32(steel(1)));
    ctx.set_stroke_width(3.4);
    ctx.stroke_path(shape, BLRgba32(steel(hot || selected ? 7 : 5)));
    ctx.set_stroke_width(1.2);
    ctx.stroke_path(shape, BLRgba32(selected || hot ? t.light : t.deep));
    ctx.restore();
  }

  bool padAt(BLContext& ctx, const ResolvedTheme& rt, const PadSpec& s) const override {
    Bank& b = bank(rt);
    const PadGeo g = s.box ? PadGeo{true, float(ri(s.radX * 0.94)), float(ri(s.radY * 0.92)), float(ri(std::min(s.radX * 0.94, s.radY * 0.92) * 0.28))}
                           : PadGeo{false, float(ri(std::min(s.radX, s.radY) * 0.97 * 0.866)), 0.0f, 0.0f};
    const int hw = int(g.a) + 1, hh = s.box ? int(g.b) + 1 : int(std::ceil(g.a / 0.866f)) + 1, W = 2 * hw, H = 2 * hh;
    const uint32_t color = s.color | 0xff000000u;
    const Baked& k = b.get(Bank::key({KPad, s.box, W, H, s.metal, s.hot || s.selected, color}), W, H, 3, color, 3, true, [=](float X, float Y) {
      return padShape(g, X - float(hw), Y - float(hh), s.metal, s.hot || s.selected);
    });
    const int x0 = ri(s.cx) - hw, y0 = ri(s.cy) - hh;
    put(ctx, k, x0, y0);

    // Światło: spokojny oddech, u wybranego obieg po ramie, po uderzeniu fala od środka do ramy.
    const float ph = b.phase(), t = b.padAge(s.id, s.hits) / Bank::kPadGlow, hit = (1.0f - t) * (1.0f - t), front = t * 1.5f, size = s.box ? g.a : g.a * 1.1f;
    const float idle = s.selected ? 0.34f : s.hot ? 0.28f : 0.17f, swing = s.selected ? 0.09f : 0.045f;
    float level[65];  // jasność membrany według odległości od środka
    for (int i = 0; i < 65; ++i) {
      const float r = float(i) / 40.0f, w = (r - front) / 0.20f;
      level[i] = idle + swing * std::sin(kTau * (2.0f * ph - r)) + hit * (0.75f * std::exp(-w * w) + (r < front ? 0.22f : 0.0f));
    }
    const Tone tone = toneOf(color);
    const BLImageData d = b.scratch(W, H);
    for (int y = 0; y < H; ++y) {
      auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(d.pixel_data) + intptr_t(y) * d.stride);
      for (int x = 0; x < W; ++x) {
        const size_t i = size_t(y) * size_t(k.w) + size_t(x);
        const float e0 = k.e[i];
        if (!k.base[i] || e0 < 0.06f) continue;
        const float px = float(x - hw) + 0.5f, py = float(y - hh) + 0.5f;
        float near = 0.0f, e;
        const float edge = g.edge(px, py, near);
        if (edge < 8.5f) {
          const float run = s.selected ? 0.5f + 0.5f * std::cos(3.0f * std::atan2(py, px) - kTau * 2.0f * ph) : 0.0f;
          e = e0 / 0.62f * ((s.selected ? 0.50f + 0.34f * run * run : s.hot ? 0.56f : 0.38f) + 0.5f * hit * sm(0.5f, 1.0f, front));
        } else {
          float r;
          if (s.metal) r = 1.0f - (std::floor((edge - 11.5f) / 6.0f) * 6.0f + 13.0f) / size;
          else { const Cell c = cellAt(px, py); r = std::sqrt(c.x * c.x + c.y * c.y) / size; }
          e = e0 / 0.35f * level[std::clamp(int(r * 40.0f), 0, 64)];
        }
        row[x] = e > 0.10f ? emit(tone, std::min(e, 0.98f), bayer(x, y)) : k.base[i];
      }
    }
    b.blitScratch(ctx, x0, y0, W, H);
    return true;
  }

  // Gniazdo: przysłona z ośmiu listków, otwiera się przy kursorze i zostaje otwarta pod wtyczką.
  void socket(BLContext& ctx, double cx, double cy, uint32_t ring, bool active) const override {
    (void)ctx; (void)cx; (void)cy; (void)ring; (void)active;
  }
  void socketAt(BLContext& ctx, const ResolvedTheme& rt, double cx, double cy, uint32_t ring, bool active) const override {
    Bank& b = bank(rt);
    const int st = ri(b.jackOpen(cx, cy, active) * 14.0f);
    const float op = float(st) / 14.0f, o = 0.035f + 0.50f * op, phi = op * 1.1f;
    constexpr int R = 14, S = 2 * R + 8;
    put(ctx, b.get(Bank::key({KJack, st, ring}), S, S, 5, ring, 2, false, [=](float X, float Y) {
      Px p;
      const float x = (X - S * 0.5f) / R, y = (Y - S * 0.5f) / R, r = std::hypot(x, y), ang = std::atan2(y, x);
      const float e = 0.93f + 0.07f * (std::clamp(std::cos(8 * ang) * 3, -1.0f, 1.0f) * 0.5f + 0.5f);
      p.k = r < e;
      if (!p.k) return p;
      p.h = 0.30f * sm(0, 0.08f, e - r) - 0.20f * sm(0, 0.05f, 0.72f - r);
      if (r > 0.72f && r < 0.79f) p.e = 0.30f + 0.45f * op;
      if (r < 0.70f) {
        float a[8], top = -9;
        for (int k = 0; k < 8; ++k) { const float f = phi + float(k) * kTau / 8; a[k] = x * std::cos(f) + y * std::sin(f); top = std::max(top, a[k]); }
        if (top <= o) {
          p.h = -0.2f;
          p.dk = 6;
          if (r < 0.10f) p.e = 0.45f + 0.4f * op;
          else if (std::fabs(r - 0.36f) < 0.055f) p.e = 0.80f;
        } else {
          float d1 = 9, d2 = 9;
          for (int k = 0; k < 8; ++k) if (a[k] > o && a[(k + 1) % 8] <= o) { d1 = a[k] - o; d2 = o - a[(k + 1) % 8]; }
          p.h = 0.08f;
          p.ad = d1 < 0.05f ? 0.42f : 0.20f - 0.30f * sm(0, 0.42f, d1) - 0.42f * (1 - sm(0, 0.16f, d2));
          if (d2 < 0.04f) p.dk = 1.6f;
        }
      }
      p.h *= R;
      return p;
    }), ri(cx) - S / 2, ri(cy) - S / 2);
  }

  void noteField(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool playing, bool rest, bool strong, uint32_t accent, uint32_t mark) const override {
    window(ctx, rt, r, 5.0);
    const RectF in = r.inset(2.5, 2.5);
    if (playing || strong || !rest) ctx.fill_round_rect(BLRoundRect(in.x, in.y, in.w, in.h, 5.0), BLRgba32(playing ? mix(toneOf(accent).deep, kBack, 0.25f) : rest ? 0xff131b27u : strong ? 0xff283648u : 0xff1a2431u));
    if (mark) frame(ctx, r.inset(1.0, 1.0), 6.0, mark, 1.5);
  }
  uint32_t capInk(const ResolvedTheme&, bool lit) const override { return lit ? kOnLight : kText; }
};
}  // namespace

const Skin* novaSkin() {
  static const NovaSkin skin;  // same stałe; bitmapy trzyma ThemeEngine
  return &skin;
}
}  // namespace VibeVolt::Ui
