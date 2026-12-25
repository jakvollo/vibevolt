#include "SkinSurfaces.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace VibeVolt::Ui {
namespace {
constexpr size_t kCacheLimit = 64u << 20;
constexpr double kLx = -0.55, kLy = -0.83;  // światło z lewej góry, jak w sprite'ach

struct PartInfo { const char* name; double w, h; };
constexpr PartInfo kParts[] = {{"knob", 84, 84}, {"fader", 56, 62}, {"slide", 38, 43}, {"black", 47, 72},
                                {"volt_knob", 84, 84}, {"volt_fader", 57, 62}, {"volt_slide", 39, 42}};

uint64_t mixKey(uint64_t h, uint64_t v) { return (h ^ (v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2))) * 0xBF58476D1CE4E5B9ull; }
double smooth(double a, double b, double x) { const double t = std::clamp((x - a) / (b - a), 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

// Odległość od brzegu zaokrąglonego prostokąta (ujemna w środku), razem z kierunkiem na zewnątrz.
struct Sdf { double d, nx, ny; };
Sdf roundRect(double x, double y, double w, double h, double r) {
  const double px = x - w * 0.5, py = y - h * 0.5, sx = px < 0 ? -1.0 : 1.0, sy = py < 0 ? -1.0 : 1.0;
  const double qx = std::abs(px) - w * 0.5 + r, qy = std::abs(py) - h * 0.5 + r;
  if (qx > 0 && qy > 0) { const double l = std::max(1e-6, std::hypot(qx, qy)); return {l - r, sx * qx / l, sy * qy / l}; }
  return qx > qy ? Sdf{qx - r, sx, 0.0} : Sdf{qy - r, 0.0, sy};
}

struct Rgb { double r, g, b; };
Rgb rgb(uint32_t c) { return {double((c >> 16) & 255), double((c >> 8) & 255), double(c & 255)}; }

struct Pixel {  // akumulator: kolejne warstwy "nad" poprzednimi, alfa premultiplikowana
  double r = 0, g = 0, b = 0, a = 0;
  void over(Rgb c, double k) {
    k = std::clamp(k, 0.0, 1.0);
    r = c.r * k + r * (1 - k); g = c.g * k + g * (1 - k); b = c.b * k + b * (1 - k); a = k + a * (1 - k);
  }
  uint32_t pack() const {
    const double top = 255.0 * a;
    auto q = [&](double v) { return uint32_t(std::clamp(v, 0.0, top) + 0.5); };
    return (uint32_t(top + 0.5) << 24) | (q(r) << 16) | (q(g) << 8) | q(b);
  }
};
Rgb scaled(Rgb c, double k) { return {c.r * k, c.g * k, c.b * k}; }

// Wypełnienie wzorem zamiast blit_image: blit przycięty z lewej ułamkowym clipem (listy przewijane) rozjeżdżał wiersze.
void blit(BLContext& ctx, const BLImage& image, double x, double y) {
  ctx.save();
  ctx.reset_transform();
  ctx.set_fill_style(BLPattern(image, BL_EXTEND_MODE_PAD, BLMatrix2D::make_translation(x, y)));
  ctx.fill_rect(x, y, image.width(), image.height());
  ctx.restore();
}
}  // namespace

const BLImage& SkinSurfaces::source(const char* name) const {
  auto [it, fresh] = sources_.try_emplace(name);
  if (fresh)
    for (unsigned i = 0; i < kSkinAssetCount; ++i)
      if (std::strcmp(name, kSkinAssets[i].name) == 0) {
        it->second.read_from_data(kSkinAssets[i].data, kSkinAssets[i].size);
        if (!it->second.is_empty()) it->second.convert(BL_FORMAT_PRGB32);
        break;
      }
  return it->second;
}

SkinSurfaces::Entry& SkinSurfaces::slot(uint64_t key, size_t bytes, bool& fresh) const {
  ++clock_;
  auto it = cache_.find(key);
  fresh = it == cache_.end();
  if (fresh) {
    if (bytes_ + bytes > kCacheLimit) {  // wyrzuca starszą połowę
      std::vector<uint64_t> ages;
      ages.reserve(cache_.size());
      for (const auto& e : cache_) ages.push_back(e.second.used);
      std::nth_element(ages.begin(), ages.begin() + std::ptrdiff_t(ages.size() / 2), ages.end());
      const uint64_t cut = ages.empty() ? 0 : ages[ages.size() / 2];
      for (auto e = cache_.begin(); e != cache_.end();)
        if (e->second.used <= cut) { bytes_ -= size_t(e->second.image.width()) * size_t(e->second.image.height()) * 4; e = cache_.erase(e); }
        else ++e;
    }
    it = cache_.try_emplace(key).first;
  }
  it->second.used = clock_;
  return it->second;
}

// Faktura: płytka ma 2 px na px projektu, więc przy skali 100% uśrednia się 2x2.
double SkinSurfaces::texture(const BLImageData& tile, double x, double y) const {
  const int tw = tile.size.w, th = tile.size.h, u = std::max(0, int(x * 2.0)), v = std::max(0, int(y * 2.0));
  if (tw < 2) return 0.0;
  int sum = 0;
  for (int j = 0; j < 2; ++j) {
    const auto* row = reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(tile.pixel_data) + ((v + j) % th) * tile.stride);
    for (int i = 0; i < 2; ++i) sum += int(row[(u + i) % tw] & 255u);
  }
  return sum / (4.0 * 127.5) - 1.0;
}

BLPattern SkinSurfaces::ink(BLContext& ctx, double x, double y, uint32_t argb) const {
  const BLMatrix2D m = ctx.user_transform();
  const double scale = std::max(0.25, m.m00);
  const int n = std::max(8, int(std::lround(256.0 * scale)));
  bool fresh = false;
  Entry& e = slot(mixKey(2000 + uint64_t(n), argb), size_t(n) * size_t(n) * 4, fresh);
  if (fresh && e.image.create(n, n, BL_FORMAT_PRGB32) == BL_SUCCESS) {
    bytes_ += size_t(n) * size_t(n) * 4;
    BLImageData to{}, tile{};
    source("tile").get_data(&tile);
    e.image.make_mutable(&to);
    const Rgb c = rgb(argb);
    for (int py = 0; py < n; ++py) {
      auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(to.pixel_data) + py * to.stride);
      for (int px = 0; px < n; ++px) {
        Pixel p;
        p.over(scaled(c, 0.97 + 1.7 * std::min(0.02, texture(tile, px / scale + 37, py / scale + 91))), 1.0);
        row[px] = p.pack();
      }
    }
  }
  return BLPattern(e.image, BL_EXTEND_MODE_REPEAT, BLMatrix2D::make_translation(std::round(x * m.m00 + m.m20), std::round(y * m.m11 + m.m21)));
}

void SkinSurfaces::paint(BLImage& out, Shape shape, double w, double h, double radius, uint32_t argb, double scale, int margin) const {
  BLImageData to{}, tile{};
  if (out.make_mutable(&to) != BL_SUCCESS) return;
  const BLImage& grainImage = source("tile");
  const bool grain = grainImage.get_data(&tile) == BL_SUCCESS && tile.size.w > 1;
  auto texture = [&](double x, double y) { return grain ? this->texture(tile, x, y) : 0.0; };
  const Rgb base = rgb(argb), black{0, 0, 0}, white{255, 255, 255}, warm{255, 214, 140};
  const double lum = (0.3 * base.r + 0.59 * base.g + 0.11 * base.b) / 255.0;
  radius = std::min({radius, w * 0.5, h * 0.5});
  auto cover = [&](double d) { return std::clamp(0.5 - d * scale, 0.0, 1.0); };

  for (int py = 0; py < to.size.h; ++py) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(to.pixel_data) + py * to.stride);
    const double y = (py + 0.5 - margin) / scale;
    for (int px = 0; px < to.size.w; ++px) {
      const double x = (px + 0.5 - margin) / scale;
      const Sdf s = roundRect(x, y, w, h, radius);
      const double face = s.nx * kLx + s.ny * kLy;  // +1: krawędź zwrócona do światła
      const double inside = cover(s.d);
      Pixel p;
      switch (shape) {
        case Shape::Chassis: {
          const double v = 1.12 - 0.30 * (y / h) + texture(x, y) * 0.55;
          p.over(scaled(base, v), 1.0);
          break;
        }
        case Shape::Plate: {
          const double sh = roundRect(x - 0.8, y - 1.8, w, h, radius).d;
          p.over(black, 0.62 * (1.0 - smooth(-0.5, 3.2, sh)));
          const double lift = smooth(-2.4, -0.2, s.d);  // ścięta krawędź
          double v = 1.07 - 0.15 * (y / h) + texture(x, y) * 1.25;
          v *= 1.0 + lift * (face > 0 ? 0.55 : 0.42) * face;
          p.over(scaled(base, v), inside);
          p.over(white, inside * 0.10 * std::max(0.0, face) * smooth(-1.5, -0.9, s.d) * (1.0 - smooth(-0.9, -0.2, s.d)));
          break;
        }
        case Shape::Well: {
          // Obrzeże wycięcia: górna krawędź w cieniu, dolna łapie światło.
          const double rim = cover(s.d - 1.3) * (1.0 - inside);
          p.over(face > 0 ? black : white, rim * (face > 0 ? 0.42 * face : -0.24 * face));
          const double sh = roundRect(x - 1.2, y - 2.2, w, h, radius).d;
          const double depth = smooth(-4.5, 0.6, sh);
          double v = (1.10 + 0.25 * (y / h)) * (1.0 - 0.72 * depth);
          p.over(scaled(base, v), inside);
          p.over(white, inside * 0.030 * (1.0 - smooth(0.42, 0.50, y / h)) * (1.0 - depth));  // odbicie na szybce
          break;
        }
        case Shape::Smooth:
        case Shape::Cap: {
          const double sh = roundRect(x - 0.6, y - 1.7, w, h, radius).d;
          p.over(black, 0.55 * (1.0 - smooth(-0.8, 2.6, sh)));
          p.over(black, 0.60 * cover(s.d - 0.8));  // szczelina wokół nasadki
          const double lift = smooth(-2.0, -0.2, s.d);
          double v = 1.12 - 0.24 * (y / h) + (shape == Shape::Cap ? texture(x + 37, y + 91) * 0.7 : 0.0);
          v *= 1.0 + lift * (lum > 0.6 ? 0.30 : 0.60) * face;
          p.over(scaled(base, v), inside);
          break;
        }
        case Shape::Lit: {
          p.over(warm, 0.34 * (1.0 - smooth(-0.5, 4.6, s.d)));
          p.over(black, 0.45 * cover(s.d - 0.8));
          const double ex = (x - w * 0.5) / (w * 0.62), ey = (y - h * 0.5) / (h * 0.75);
          const double core = 1.0 - smooth(0.0, 1.0, std::sqrt(ex * ex + ey * ey));
          p.over(scaled(base, 0.90 + 0.14 * core), inside);
          p.over(black, inside * 0.20 * smooth(-1.6, 0.0, s.d) * std::max(0.0, face));
          break;
        }
        case Shape::Satin: {  // satynowa blacha VOLTA: bez połysku, jedna cienka faza
          const double sh = roundRect(x - 0.8, y - 1.8, w, h, radius).d;
          p.over(black, 0.60 * (1.0 - smooth(-0.5, 3.2, sh)));
          double v = 1.06 - 0.10 * (y / h) + texture(x, y) * 0.62;
          v *= 1.0 + smooth(-1.6, -0.2, s.d) * (face > 0 ? 1.0 : 0.55) * face;
          p.over(scaled(base, v), inside);
          break;
        }
        case Shape::Rubber: {  // klawisz siedzi w czarnym otworze i ma miękko zaoblony brzeg
          p.over(white, 0.10 * cover(s.d - 1.9) * std::max(0.0, -face));
          p.over(black, 0.86 * cover(s.d - 1.2));
          const double lift = smooth(-3.0, -0.2, s.d);
          double v = 1.10 - 0.20 * (y / h) + texture(x + 37, y + 91) * 1.0;
          v *= 1.0 + lift * (face > 0 ? 0.62 : 0.50) * face;
          p.over(scaled(base, v), inside);
          break;
        }
        case Shape::Glow: {  // ten sam klawisz podświetlony od spodu na cały kolor
          p.over(base, 0.36 * (1.0 - smooth(-0.5, 4.8, s.d)));
          p.over(black, 0.70 * cover(s.d - 1.0) * (1.0 - inside));
          const double ex = (x - w * 0.5) / (w * 0.66), ey = (y - h * 0.5) / (h * 0.85);
          const double core = 1.0 - smooth(0.0, 1.0, std::sqrt(ex * ex + ey * ey));
          double v = 0.86 + 0.15 * core + texture(x + 37, y + 91) * 0.28;
          v *= 1.0 + smooth(-2.2, -0.2, s.d) * 0.22 * face;
          p.over(scaled(base, v), inside);
          p.over(white, inside * 0.10 * core);
          break;
        }
        case Shape::Wheel: {
          // Walec: 13 żeber równo rozłożonych na obwodzie, więc przy krawędziach się zagęszczają.
          const double t = std::clamp(y / h * 2.0 - 1.0, -0.999, 0.999), a = std::asin(t);
          const double rib = 0.5 + 0.5 * std::cos(a * 26.0);
          const double slope = -std::sin(a * 26.0);
          const double lit = std::pow(std::max(0.0, std::cos(a + 0.55)), 1.4);
          double v = 0.20 + 1.5 * lit * (0.45 + 0.55 * rib) - 0.35 * slope * lit;
          v *= 1.0 - 0.55 * smooth(-2.5, 0.0, s.d) * std::abs(s.nx);
          p.over(scaled(base, std::max(0.05, v)), inside);
          break;
        }
      }
      row[px] = p.pack();
    }
  }
}

void SkinSurfaces::surface(BLContext& ctx, Shape shape, const BLRect& r, double radius, uint32_t argb) const {
  const BLMatrix2D m = ctx.user_transform();
  const double scale = std::max(0.25, m.m00);
  const double x0 = std::round(r.x * m.m00 + m.m20), y0 = std::round(r.y * m.m11 + m.m21);
  const double x1 = std::round((r.x + r.w) * m.m00 + m.m20), y1 = std::round((r.y + r.h) * m.m11 + m.m21);
  const int w = int(x1 - x0), h = int(y1 - y0);
  if (w < 2 || h < 2 || w > 8192 || h > 8192) return;
  const int margin = shape == Shape::Chassis || shape == Shape::Wheel ? 0 : int(std::ceil((shape == Shape::Lit ? 5.0 : 4.0) * scale));
  uint64_t key = mixKey(uint64_t(shape), uint64_t(w) << 32 | uint64_t(h));
  key = mixKey(key, uint64_t(argb) << 32 | uint64_t(std::lround(radius * 16)));
  key = mixKey(key, uint64_t(std::lround(scale * 4096)));
  const int iw = w + 2 * margin, ih = h + 2 * margin;
  const size_t bytes = size_t(iw) * size_t(ih) * 4;
  bool fresh = false;
  Entry& e = slot(key, bytes, fresh);
  if (fresh) {
    if (e.image.create(iw, ih, BL_FORMAT_PRGB32) != BL_SUCCESS) return;
    bytes_ += bytes;
    paint(e.image, shape, w / scale, h / scale, radius, argb, scale, margin);
  }
  blit(ctx, e.image, x0 - margin, y0 - margin);
}

void SkinSurfaces::light(BLContext& ctx, const Light& l) const {
  using Path = Light::Path;
  const BLMatrix2D m = ctx.user_transform();
  const double scale = std::max(0.25, m.m00), reach = 15.0;
  const bool ring = l.path == Path::Ring, vertical = l.path == Path::Vertical;
  BLRect r = ring ? BLRect(l.x - l.radius - reach, l.y - l.radius - reach, 2.0 * (l.radius + reach), 2.0 * (l.radius + reach))
                  : vertical ? BLRect(l.x - reach, l.lo - reach, 2.0 * reach, l.hi - l.lo + 2.0 * reach) : BLRect(l.lo - reach, l.y - reach, l.hi - l.lo + 2.0 * reach, 2.0 * reach);
  const double dx = std::floor(r.x * m.m00 + m.m20), dy = std::floor(r.y * m.m11 + m.m21);
  const int w = int(std::ceil(r.w * m.m00)) + 1, h = int(std::ceil(r.h * m.m11)) + 1;
  if (w < 2 || h < 2 || w > 4096 || h > 4096) return;

  // Klucz w ćwiartkach piksela: nieruchome kontrolki biorą gotowy obraz, liczą się tylko poruszające.
  auto q = [&](double v) { return uint64_t(int64_t(std::lround(v * scale * 4.0))); };
  uint64_t key = mixKey(3000 + uint64_t(l.path), uint64_t(w) << 32 | uint64_t(h));
  for (double v : {l.lo, l.hi, l.from, l.to, l.peak > 0.0 ? l.now : 0.0, l.half, l.radius, l.x - (dx - m.m20) / m.m00, l.y - (dy - m.m21) / m.m11, l.level * 16.0, l.peak * 16.0}) key = mixKey(key, q(v));
  key = mixKey(key, uint64_t(l.spill) << 1 | uint64_t(l.diffuse));
  for (int i = 0; i < l.colors; ++i) key = mixKey(key, l.color[i]);
  bool fresh = false;
  Entry& e = slot(key, size_t(w) * size_t(h) * 4, fresh);
  if (fresh) {
    if (e.image.create(w, h, BL_FORMAT_PRGB32) != BL_SUCCESS) return;
    bytes_ += size_t(w) * size_t(h) * 4;
    // Krzywa filmu: wykładnicze prześwietlenie i gamma. Światło pada na blachę, która sama ma jasność `base`,
    // więc słaby blask gaśnie płynnie, bez obrysu.
    static const std::vector<float> film = [] {
      constexpr double base = 0.011;
      const double dark = std::pow(base, 1.0 / 2.2);
      std::vector<float> t(4097);
      for (int i = 0; i <= 4096; ++i) t[size_t(i)] = float((std::pow(base + (1.0 - base) * (1.0 - std::exp(-i / 512.0)), 1.0 / 2.2) - dark) / (1.0 - dark) * 255.0);
      return t;
    }();
    auto expose = [&](double v) { return film[size_t(std::clamp(v * 512.0, 0.0, 4096.0))]; };
    // Natężenie wzdłuż paska: osobno światło bezpośrednie i rozproszone (gładsze).
    struct Sample { float tight, wide, c[3]; };
    constexpr double step = 0.25;
    const double s0 = l.lo - reach, a = std::min(l.from, l.to), b = std::max(l.from, l.to), len = b - a;
    std::vector<Sample> along(size_t((l.hi - l.lo + 2.0 * reach) / step) + 2);
    double lin[6][3];
    for (int i = 0; i < l.colors; ++i) {
      const Rgb c = rgb(l.color[i]);
      const double v[3] = {c.r, c.g, c.b};
      for (int k = 0; k < 3; ++k) lin[i][k] = std::pow(v[k] / 255.0, 2.2) + 0.11;  // odrobina bieli w każdej diodzie
    }
    const double k = l.half / 4.0;
    for (size_t i = 0; i < along.size(); ++i) {
      const double s = s0 + i * step, d = std::max(a - s, s - b), ds = s - l.now, end = std::max(l.lo - s, s - l.hi);
      double tight = l.level * (1.0 - smooth(-0.9, 0.9, d)), wide = l.level / (1.0 + std::exp(d / 2.4));
      if (len < 1.0 && l.peak <= 0.0) tight = wide = 0.0;
      if (l.spill && d > 0.0) tight += l.level * 0.10 * std::exp(-d / 6.0);
      if (l.peak > 0.0) {
        tight += l.peak * std::exp(-ds * ds / (2.0 * 3.4 * 3.4 * k * k));
        wide += l.peak * 1.15 * std::exp(-ds * ds / (2.0 * 5.6 * 5.6 * k * k));
      }
      tight *= 1.0 - smooth(-1.6, 0.0, end);
      wide *= 1.0 - smooth(-1.0, 9.0, end);
      Sample& o = along[i];
      o.tight = float(tight);
      o.wide = float(wide);
      const double f = len > 1e-6 ? std::clamp((s - l.from) / (l.to - l.from), 0.0, 1.0) * l.colors - 0.5 : 0.0;
      const int c0 = std::clamp(int(std::floor(f)), 0, l.colors - 1), c1 = std::min(c0 + 1, l.colors - 1);
      const double soft = std::min(0.5, 3.0 * l.colors / std::max(len, 1.0)), t = smooth(0.5 - soft, 0.5 + soft, f - c0);  // sąsiednie diody mieszają się na granicy
      for (int n = 0; n < 3; ++n) o.c[n] = float(lin[c0][n] + (lin[c1][n] - lin[c0][n]) * t);
    }
    // Rozkład w poprzek: włókno, ścianki szczeliny, jej warga i blask na płycie.
    std::vector<std::pair<float, float>> across(size_t(reach / step * 1.5) + 2);
    for (size_t i = 0; i < across.size(); ++i) {
      const double x = i * step, in = 1.0 - smooth(l.half - 0.7, l.half + 0.1, x);
      const double fibre = 10.0 * std::exp(-x * x / (2.0 * 0.66 * 0.66 * k * k)) + 0.55 * std::exp(-x * x / (2.0 * 1.9 * 1.9 * k * k));
      const double lip = 0.10 * std::exp(-(x - l.half - 0.5) * (x - l.half - 0.5) / 0.5);
      const double fade = 1.0 - smooth(reach * 0.55, reach * 0.97, x);
      across[i] = {float(l.diffuse ? 0.0 : fibre * in), float((l.diffuse ? 0.30 * std::exp(-x * x / 16.0) : 0.22 * std::exp(-x / (2.6 * k)) + 0.045 * std::exp(-x / 5.0) + lip * 0.8) * fade)};
    }
    BLImageData to{};
    e.image.make_mutable(&to);
    const double mid = 0.5 * (l.lo + l.hi) / (ring ? l.radius : 1.0);
    for (int py = 0; py < h; ++py) {
      auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(to.pixel_data) + py * to.stride);
      const double y = (dy + py + 0.5 - m.m21) / m.m11;
      for (int px = 0; px < w; ++px) {
        const double x = (dx + px + 0.5 - m.m20) / m.m00;
        double s, d;
        if (ring) {
          const double rr = std::hypot(x - l.x, y - l.y);
          d = std::abs(rr - l.radius);
          if (d >= reach) { row[px] = 0; continue; }
          s = (mid + std::remainder(std::atan2(y - l.y, x - l.x) - mid, 6.283185307179586)) * l.radius;
        } else {
          s = vertical ? y : x;
          d = std::abs(vertical ? x - l.x : y - l.y);
        }
        const double at = (s - s0) / step;
        const size_t ai = size_t(d / step);
        if (at < 0.0 || at >= double(along.size()) - 1.0 || ai + 1 >= across.size()) { row[px] = 0; continue; }
        const Sample& o = along[size_t(at)];
        const float t = float(d / step) - float(ai);
        const float direct = across[ai].first + (across[ai + 1].first - across[ai].first) * t, soft = across[ai].second + (across[ai + 1].second - across[ai].second) * t;
        const float power = o.tight * direct + o.wide * soft;
        const float cr = expose(power * o.c[0]), cg = expose(power * o.c[1]), cb = expose(power * o.c[2]);
        const uint32_t R = uint32_t(cr + 0.5f), G = uint32_t(cg + 0.5f), B = uint32_t(cb + 0.5f);
        row[px] = std::max({R, G, B}) << 24 | R << 16 | G << 8 | B;  // światło dodaje się do tego, co pod spodem
      }
    }
  }
  blit(ctx, e.image, dx, dy);
}

void SkinSurfaces::part(BLContext& ctx, Part which, double cx, double cy, double sx, double sy) const {
  const PartInfo& info = kParts[size_t(which)];
  const BLImage& src = source(info.name);
  if (src.is_empty()) return;
  const BLMatrix2D m = ctx.user_transform();
  const int w = std::max(2, int(std::lround(info.w * sx * m.m00))), h = std::max(2, int(std::lround(info.h * sy * m.m11)));
  if (w > 4096 || h > 4096) return;
  bool fresh = false;
  Entry& e = slot(mixKey(1000 + uint64_t(which), uint64_t(w) << 32 | uint64_t(h)), size_t(w) * size_t(h) * 4, fresh);
  if (fresh) {
    if (BLImage::scale(e.image, src, BLSizeI(w, h), BL_IMAGE_SCALE_FILTER_LANCZOS) != BL_SUCCESS) return;
    bytes_ += size_t(w) * size_t(h) * 4;
  }
  const double x = std::round(cx * m.m00 + m.m20 - w * 0.5), y = std::round(cy * m.m11 + m.m21 - h * 0.5);
  blit(ctx, e.image, x, y);
}
} // namespace VibeVolt::Ui
