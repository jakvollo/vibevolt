#include "PbrSpriteBank.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace VibeVolt::Ui {
namespace {

constexpr double kPi = 3.14159265358979323846;

inline double clamp01(double v) noexcept { return std::clamp(v, 0.0, 1.0); }

inline double smoothstep(double e0, double e1, double x) noexcept {
  const double t = clamp01((x - e0) / (e1 - e0));
  return t * t * (3.0 - 2.0 * t);
}

inline uint32_t hashU32(uint32_t x) noexcept {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return x;
}

inline double hash01(int x, int y, uint32_t seed = 0u) noexcept {
  const uint32_t h = hashU32(static_cast<uint32_t>(x) * 374761393u +
                             static_cast<uint32_t>(y) * 668265263u + seed * 1442695041u);
  return static_cast<double>(h & 0xFFFFu) / 65535.0;
}

// Pack linear-ish RGB + alpha into premultiplied BL_FORMAT_PRGB32 (0xAARRGGBB).
inline uint32_t packPrgb32(double r, double g, double b, double a) noexcept {
  const double ca = clamp01(a);
  const uint32_t ua = static_cast<uint32_t>(std::lround(ca * 255.0));
  const uint32_t ur = static_cast<uint32_t>(std::lround(clamp01(r) * ca * 255.0));
  const uint32_t ug = static_cast<uint32_t>(std::lround(clamp01(g) * ca * 255.0));
  const uint32_t ub = static_cast<uint32_t>(std::lround(clamp01(b) * ca * 255.0));
  return (ua << 24) | (ur << 16) | (ug << 8) | ub;
}

struct Vec3 {
  double x, y, z;
};

inline Vec3 normalize(Vec3 v) noexcept {
  const double len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  if (len <= 1e-12) return {0.0, 0.0, 1.0};
  const double inv = 1.0 / len;
  return {v.x * inv, v.y * inv, v.z * inv};
}

inline double dot(Vec3 a, Vec3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Separable Gaussian blur on a scalar mask buffer (for authentic soft penumbra cast shadows).
void gaussianBlurMask(std::vector<float>& buf, int w, int h, float sigma) {
  const int rad = std::max(1, static_cast<int>(std::ceil(sigma * 2.5f)));
  std::vector<float> k(static_cast<size_t>(rad * 2 + 1));
  float sum = 0.0f;
  const float inv2s2 = 1.0f / (2.0f * sigma * sigma);
  for (int i = -rad; i <= rad; ++i) {
    const float v = std::exp(-static_cast<float>(i * i) * inv2s2);
    k[static_cast<size_t>(i + rad)] = v;
    sum += v;
  }
  for (float& v : k) v /= sum;

  std::vector<float> tmp(static_cast<size_t>(w * h), 0.0f);
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      float acc = 0.0f;
      for (int i = -rad; i <= rad; ++i) {
        const int sx = std::clamp(x + i, 0, w - 1);
        acc += buf[static_cast<size_t>(y * w + sx)] * k[static_cast<size_t>(i + rad)];
      }
      tmp[static_cast<size_t>(y * w + x)] = acc;
    }
  }
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      float acc = 0.0f;
      for (int i = -rad; i <= rad; ++i) {
        const int sy = std::clamp(y + i, 0, h - 1);
        acc += tmp[static_cast<size_t>(sy * w + x)] * k[static_cast<size_t>(i + rad)];
      }
      buf[static_cast<size_t>(y * w + x)] = acc;
    }
  }
}

// 3-point studio HDRI metal lighting shader (Overhead Softbox + Secondary Rim + Cool Studio Env).
struct ShadeOut {
  double r, g, b;
};

ShadeOut shadeStudioMetal(Vec3 N, double baseR, double baseG, double baseB,
                          double metallic, double rough, double ao) noexcept {
  // Primary overhead studio softbox (slightly upper-left)
  const Vec3 L1 = normalize({-0.16, -0.78, 0.60});
  // Secondary rim/bounce light (lower-right subtle kick so bottom chamfers read cleanly)
  const Vec3 L2 = normalize({0.26, 0.72, 0.64});
  // Top-front view vector (orthographic studio front view)
  const Vec3 V = {0.0, 0.0, 1.0};
  const Vec3 H1 = normalize({L1.x + V.x, L1.y + V.y, L1.z + V.z});
  const Vec3 H2 = normalize({L2.x + V.x, L2.y + V.y, L2.z + V.z});

  const double ndl1 = std::max(0.0, dot(N, L1));
  const double ndl2 = std::max(0.0, dot(N, L2));
  const double ndh1 = std::max(0.0, dot(N, H1));
  const double ndh2 = std::max(0.0, dot(N, H2));
  const double ndv = std::max(0.0, N.z);

  // GGX-inspired tight specular exponent mapped from roughness
  const double exp1 = 4.0 + (1.0 - rough) * (1.0 - rough) * 96.0;
  const double exp2 = 4.0 + (1.0 - rough) * (1.0 - rough) * 42.0;
  const double spec1 = std::pow(ndh1, exp1) * (0.45 + 0.95 * (1.0 - rough));
  const double spec2 = std::pow(ndh2, exp2) * 0.24;

  // Fresnel rim boost at grazing angles (gives metallic edge realism)
  const double fres = std::pow(1.0 - ndv, 3.2) * (0.18 + 0.35 * metallic);

  // Environment vertical studio gradient reflection (bright softbox overhead, dark studio floor below)
  const double envUp = smoothstep(-0.6, 0.85, -N.y * 0.75 + N.z * 0.45);
  const double envLum = (0.12 + 0.42 * envUp) * ao;

  const double diff = (0.20 + 0.78 * ndl1 + 0.18 * ndl2) * (1.0 - 0.55 * metallic) * ao;
  const double specColR = baseR * metallic + (1.0 - metallic);
  const double specColG = baseG * metallic + (1.0 - metallic);
  const double specColB = baseB * metallic + (1.0 - metallic);

  // Overhead light slightly cool-white, secondary rim subtly warm
  const double r = baseR * (diff + envLum * 0.85) + specColR * (spec1 * 0.95 + fres * 0.70) + specColR * spec2 * 1.05;
  const double g = baseG * (diff + envLum * 0.90) + specColG * (spec1 * 0.97 + fres * 0.74) + specColG * spec2 * 0.98;
  const double b = baseB * (diff + envLum * 1.00) + specColB * (spec1 * 1.02 + fres * 0.82) + specColB * spec2 * 0.90;
  return {clamp01(r), clamp01(g), clamp01(b)};
}

// Rounded rectangle signed distance field (centered at 0,0 with half-extents bx,by and corner radius rad).
inline double sdRoundBox(double px, double py, double bx, double by, double rad) noexcept {
  const double qx = std::abs(px) - bx + rad;
  const double qy = std::abs(py) - by + rad;
  const double ox = std::max(qx, 0.0);
  const double oy = std::max(qy, 0.0);
  return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0) - rad;
}

// Regular hexagon signed distance field (circumradius r).
inline double sdHexagon(double px, double py, double r) noexcept {
  constexpr double kx = -0.866025404;
  constexpr double ky = 0.5;
  constexpr double kz = 0.577350269;
  px = std::abs(px);
  py = std::abs(py);
  const double proj = 2.0 * std::min(kx * px + ky * py, 0.0);
  px -= proj * kx;
  py -= proj * ky;
  px -= std::clamp(px, -kz * r, kz * r);
  py -= r;
  const double len = std::sqrt(px * px + py * py);
  return (py < 0.0) ? -len : len;
}

} // namespace

const BLImage& PbrSpriteBank::knobObsidian() const {
  if (!hasKnobObsidian_) {
    bakeKnob(knobObsidian_, false);
    hasKnobObsidian_ = true;
  }
  return knobObsidian_;
}

const BLImage& PbrSpriteBank::knobSilver() const {
  if (!hasKnobSilver_) {
    bakeKnob(knobSilver_, true);
    hasKnobSilver_ = true;
  }
  return knobSilver_;
}

const BLImage& PbrSpriteBank::faderCapVert(bool silver) const {
  if (silver) {
    if (!hasFaderVertSilver_) {
      bakeFaderCapVert(faderVertSilver_, true);
      hasFaderVertSilver_ = true;
    }
    return faderVertSilver_;
  }
  if (!hasFaderVertDark_) {
    bakeFaderCapVert(faderVertDark_, false);
    hasFaderVertDark_ = true;
  }
  return faderVertDark_;
}

const BLImage& PbrSpriteBank::faderCapHoriz(bool silver) const {
  if (silver) {
    if (!hasFaderHorizSilver_) {
      bakeFaderCapHoriz(faderHorizSilver_, true);
      hasFaderHorizSilver_ = true;
    }
    return faderHorizSilver_;
  }
  if (!hasFaderHorizDark_) {
    bakeFaderCapHoriz(faderHorizDark_, false);
    hasFaderHorizDark_ = true;
  }
  return faderHorizDark_;
}

const BLImage& PbrSpriteBank::hexScrew(bool silver) const {
  if (silver) {
    if (!hasScrewSilver_) {
      bakeHexScrew(screwSilver_, true);
      hasScrewSilver_ = true;
    }
    return screwSilver_;
  }
  if (!hasScrewDark_) {
    bakeHexScrew(screwDark_, false);
    hasScrewDark_ = true;
  }
  return screwDark_;
}

const BLImage& PbrSpriteBank::brushedObsidianTile() const {
  if (!hasBrushedObsidian_) {
    bakeBrushedMetalTile(brushedObsidian_, false);
    hasBrushedObsidian_ = true;
  }
  return brushedObsidian_;
}

const BLImage& PbrSpriteBank::brushedGunmetalTile() const {
  if (!hasBrushedGunmetal_) {
    bakeBrushedMetalTile(brushedGunmetal_, true);
    hasBrushedGunmetal_ = true;
  }
  return brushedGunmetal_;
}

const BLImage& PbrSpriteBank::softGlowSprite() const {
  if (!hasSoftGlow_) {
    bakeSoftGlow(softGlow_);
    hasSoftGlow_ = true;
  }
  return softGlow_;
}

// =============================================================================
// 1. BAKED 3D PBR CNC KNOB (160x160, 2x2 SSAA, Anisotropic Radial Sheen + Soft Shadow)
// =============================================================================
void PbrSpriteBank::bakeKnob(BLImage& out, bool silverCap) const {
  constexpr int W = 160;
  constexpr int H = 160;
  constexpr double cx = 80.0;
  constexpr double cy = 74.0;      // Slightly raised inside canvas to give room for soft bottom cast shadow!
  constexpr double outerR = 54.0;  // Outer anodized skirt radius
  constexpr double chamfR = 41.5;  // Machined 45-deg chamfer between skirt & cap
  constexpr double capR = 38.0;    // Lathe-turned brushed top cap radius
  constexpr double wellR = 62.0;   // Subtle recessed circular socket ring around knob

  // First build real Gaussian-blurred downward cast shadow mask (shifted +0, +8.5px)
  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  std::vector<float> aoMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double dx = x + 0.5 - cx;
      const double dySh = y + 0.5 - (cy + 9.5);
      const double dSh = std::sqrt(dx * dx + dySh * dySh);
      if (dSh <= outerR + 1.5) {
        shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 1.5, outerR - 2.0, dSh));
      }
      const double dyAo = y + 0.5 - (cy + 2.0);
      const double dAo = std::sqrt(dx * dx + dyAo * dyAo);
      if (dAo <= outerR + 3.0) {
        aoMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 3.0, outerR - 1.5, dAo));
      }
    }
  }
  gaussianBlurMask(shMask, W, H, 6.8f);
  gaussianBlurMask(aoMask, W, H, 2.4f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.68 +
                                   aoMask[static_cast<size_t>(y * W + x)] * 0.52);

      // 2x2 supersampling for razor-sharp CNC edges & anisotropic rings
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double r = std::sqrt(px * px + py * py);
          const double theta = std::atan2(py, px);
          const double nxDir = (r > 1e-6) ? (px / r) : 0.0;
          const double nyDir = (r > 1e-6) ? (py / r) : 0.0;

          if (r <= outerR) {
            double rCol = 0.0, gCol = 0.0, bCol = 0.0;
            if (r > chamfR) {
              // Tapered dark anodized machined skirt with subtle 36-flute CNC micro-knurling
              const double t = (r - chamfR) / (outerR - chamfR); // 0 at top of skirt, 1 at base
              const double knurl = std::sin(theta * 36.0);
              const double knurlDeriv = std::cos(theta * 36.0) * 0.14;
              // Tangent vector around circumference
              const double tx = -nyDir;
              const double ty = nxDir;
              const double slope = 0.55 + 0.35 * t;
              Vec3 N = normalize({nxDir * slope + tx * knurlDeriv,
                                  nyDir * slope + ty * knurlDeriv,
                                  std::max(0.18, 1.0 - slope * 0.65)});
              const double ao = 1.0 - 0.38 * t * t;
              const double base = silverCap ? (0.19 + 0.025 * knurl) : (0.14 + 0.022 * knurl);
              const auto sh = shadeStudioMetal(N, base * 0.94, base * 0.98, base * 1.08, 0.72, 0.34, ao);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;

              // Outer edge crisp bevel catch-light along top rim
              if (t > 0.86) {
                const double topRim = smoothstep(-0.1, 0.85, -nyDir) * smoothstep(0.86, 0.97, t);
                rCol = clamp01(rCol + topRim * 0.16);
                gCol = clamp01(gCol + topRim * 0.18);
                bCol = clamp01(bCol + topRim * 0.22);
              }
            } else if (r > capR) {
              // Sharp 45-degree bright CNC machined metallic chamfer ring!
              const double t = (r - capR) / (chamfR - capR);
              const double bell = std::sin(t * kPi);
              Vec3 N = normalize({nxDir * 0.72, nyDir * 0.72, 0.68});
              const double base = silverCap ? 0.82 : 0.44;
              const auto sh = shadeStudioMetal(N, base * 0.95, base * 0.98, base * 1.04, 0.92, 0.16, 0.95 + 0.05 * bell);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;
            } else {
              // Lathe-turned brushed anodized / CNC silver top face with ANISOTROPIC RADIAL BOWTIE SHEEN!
              const double rn = r / capR;
              // Fine concentric lathe-turned micro-grooves
              const int ringIdx = static_cast<int>(r * 2.4);
              const double groove = (hash01(ringIdx, 17, 3u) - 0.5) * 0.075;
              const double fineRing = std::sin(r * 3.8) * 0.018;

              // Anisotropic bowtie highlight (peaks along two opposite diagonal lobes like real brushed metal!)
              const double anisoAngle = theta + 0.62; // studio key light diagonal axis
              const double bowtie = std::pow(std::abs(std::cos(anisoAngle)), 2.6);
              const double bowtieSharp = std::pow(std::abs(std::cos(anisoAngle)), 9.5);
              // Slight micro-dome curvature so overhead light grades softly from top to bottom
              Vec3 N = normalize({nxDir * (0.14 * rn), nyDir * (0.14 * rn) - 0.06, 0.985});

              if (silverCap) {
                // Bright CNC raw machined aluminum/titanium cap (matches Gunmetal 3D mockups!)
                const double base = 0.52 + groove + fineRing;
                auto sh = shadeStudioMetal(N, base * 0.95, base * 0.98, base * 1.03, 0.88, 0.26, 0.96);
                const double sheen = (0.16 * bowtie + 0.26 * bowtieSharp) * (0.35 + 0.65 * rn);
                const double edgeDark = 1.0 - 0.18 * smoothstep(0.82, 1.0, rn);
                rCol = clamp01((sh.r + sheen * 0.96) * edgeDark);
                gCol = clamp01((sh.g + sheen * 0.99) * edgeDark);
                bCol = clamp01((sh.b + sheen * 1.04) * edgeDark);
              } else {
                // Deep dark titanium-obsidian brushed cap (matches Obsidian 3D & Vuno-106 3D mockups!)
                const double base = 0.17 + groove * 0.75 + fineRing * 0.7;
                auto sh = shadeStudioMetal(N, base * 0.92, base * 0.97, base * 1.08, 0.82, 0.28, 0.94);
                const double sheen = (0.13 * bowtie + 0.20 * bowtieSharp) * (0.30 + 0.70 * rn);
                const double edgeDark = 1.0 - 0.24 * smoothstep(0.84, 1.0, rn);
                rCol = clamp01((sh.r + sheen * 0.88) * edgeDark);
                gCol = clamp01((sh.g + sheen * 0.94) * edgeDark);
                bCol = clamp01((sh.b + sheen * 1.05) * edgeDark);
              }
            }
            accR += rCol;
            accG += gCol;
            accB += bCol;
            accA += 1.0;
          } else {
            // Outside knob body: recessed socket dark groove + bottom specular catch-light + soft cast shadow
            double outR = 0.0, outG = 0.0, outB = 0.0, outA = castA;
            if (r <= wellR) {
              // Deep countersunk circular socket ring
              const double wt = (r - outerR) / (wellR - outerR);
              const double wellDark = smoothstep(1.0, 0.15, wt) * 0.72;
              outA = clamp01(std::max(outA, wellDark));
              // Subtle bright specular rim on lower edge of circular socket cutout
              if (wt > 0.78) {
                const double botCatch = smoothstep(0.05, 0.85, nyDir) * smoothstep(0.78, 0.94, wt) * smoothstep(1.0, 0.92, wt);
                if (botCatch > 0.01) {
                  const double rimV = silverCap ? 0.55 : 0.34;
                  const double rimA = botCatch * 0.65;
                  outR = rimV * rimA;
                  outG = rimV * 1.03 * rimA;
                  outB = rimV * 1.10 * rimA;
                  outA = clamp01(outA + rimA * (1.0 - outA));
                }
              }
            }
            accR += outR;
            accG += outG;
            accB += outB;
            accA += outA;
          }
        }
      }
      accR *= 0.25; accG *= 0.25; accB *= 0.25; accA *= 0.25;
      // Since accR/G/B inside body are unpremultiplied and outside are already dark/near-0, normalize safely:
      if (accA > 1e-5) {
        const double inv = 1.0 / std::max(accA, 1e-5);
        row[x] = packPrgb32(accR * inv, accG * inv, accB * inv, accA);
      } else {
        row[x] = 0u;
      }
    }
  }
}

// =============================================================================
// 2. BAKED 3D SCULPTED CONCAVE VERTICAL FADER CAP (96x72, Soft Shadow + Concave Scoop)
// =============================================================================
void PbrSpriteBank::bakeFaderCapVert(BLImage& out, bool silver) const {
  constexpr int W = 96;
  constexpr int H = 72;
  constexpr double cx = 48.0;
  constexpr double cy = 30.0;
  constexpr double halfW = 35.0;
  constexpr double halfH = 21.0;
  constexpr double rad = 5.5;

  // Soft downward cast shadow
  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundBox(x + 0.5 - cx, y + 0.5 - (cy + 8.5), halfW + 0.5, halfH + 0.5, rad);
      if (d < 1.5) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(1.5, -1.5, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 5.2f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double shA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.78);

      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, halfW, halfH, rad);
          if (d <= 0.0) {
            const double yn = py / halfH; // -1 at top, +1 at bottom
            const double xn = px / halfW; // -1 left, +1 right
            // 3D Concave Thumb-Scoop Profile:
            // Top lip (-1..-0.70): upward bevel facing overhead studio light!
            // Concave valley (-0.70..+0.70): smooth parabolic scoop (dz/dy = +k * yn)
            // Bottom lip (+0.70..+1.0): downward bevel catching subtle rim bounce
            double ny = 0.0;
            double ao = 1.0;
            if (yn < -0.72) {
              const double t = (-yn - 0.72) / 0.28;
              ny = -0.72 * t - 0.25;
            } else if (yn > 0.72) {
              const double t = (yn - 0.72) / 0.28;
              ny = 0.75 * t + 0.22;
              ao = 1.0 - 0.28 * t;
            } else {
              // Deep concave thumb grip scoop: upper half faces DOWN (dark), lower half faces UP (catches studio light!)
              ny = -0.82 * (yn / 0.72);
              ao = 0.78 + 0.22 * std::abs(yn / 0.72);
            }
            // Side bevel chamfers along left/right edges
            double nx = 0.0;
            if (std::abs(xn) > 0.84) {
              const double st = (std::abs(xn) - 0.84) / 0.16;
              nx = (xn > 0.0 ? 1.0 : -1.0) * 0.68 * st;
            }
            // Fine machined horizontal brushing along width
            const double grain = (hash01(static_cast<int>(py * 2.0) + 100, 31, 9u) - 0.5) * 0.055;
            Vec3 N = normalize({nx, ny, 0.76});

            // Engraved narrow groove along center axis for the glowing LED slit
            const double grooveMask = smoothstep(2.6, 0.8, std::abs(py));
            const double baseLum = (silver ? 0.44 : 0.21) + grain;
            auto sh = shadeStudioMetal(N, baseLum * 0.94, baseLum * 0.98, baseLum * 1.06,
                                       silver ? 0.84 : 0.76, silver ? 0.26 : 0.30, ao * (1.0 - 0.65 * grooveMask));

            // Crisp razor top ridge specular highlight at yn ~ -0.74
            const double topRidge = std::exp(-std::pow((yn + 0.74) * 14.0, 2.0)) * (silver ? 0.38 : 0.28);
            const double botRidge = std::exp(-std::pow((yn - 0.74) * 14.0, 2.0)) * (silver ? 0.22 : 0.16);
            accR += clamp01(sh.r + topRidge + botRidge);
            accG += clamp01(sh.g + topRidge * 1.02 + botRidge);
            accB += clamp01(sh.b + topRidge * 1.06 + botRidge * 1.04);
            accA += 1.0;
          } else {
            accA += shA;
          }
        }
      }
      accR *= 0.25; accG *= 0.25; accB *= 0.25; accA *= 0.25;
      if (accA > 1e-5) {
        const double inv = 1.0 / accA;
        row[x] = packPrgb32(accR * inv, accG * inv, accB * inv, accA);
      } else {
        row[x] = 0u;
      }
    }
  }
}

// =============================================================================
// 3. BAKED 3D SCULPTED CONCAVE HORIZONTAL FADER CAP (72x96)
// =============================================================================
void PbrSpriteBank::bakeFaderCapHoriz(BLImage& out, bool silver) const {
  constexpr int W = 72;
  constexpr int H = 96;
  constexpr double cx = 36.0;
  constexpr double cy = 44.0;
  constexpr double halfW = 21.0;
  constexpr double halfH = 35.0;
  constexpr double rad = 5.5;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundBox(x + 0.5 - cx, y + 0.5 - (cy + 7.5), halfW + 0.5, halfH + 0.5, rad);
      if (d < 1.5) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(1.5, -1.5, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 4.8f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double shA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.74);

      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, halfW, halfH, rad);
          if (d <= 0.0) {
            const double xn = px / halfW;
            const double yn = py / halfH;
            double nx = 0.0;
            double ao = 1.0;
            if (xn < -0.72) {
              nx = -0.65 * ((-xn - 0.72) / 0.28) - 0.20;
            } else if (xn > 0.72) {
              nx = 0.65 * ((xn - 0.72) / 0.28) + 0.20;
            } else {
              nx = -0.72 * (xn / 0.72);
              ao = 0.80 + 0.20 * std::abs(xn / 0.72);
            }
            double ny = 0.0;
            if (yn < -0.84) ny = -0.72 * ((-yn - 0.84) / 0.16);
            else if (yn > 0.84) { ny = 0.72 * ((yn - 0.84) / 0.16); ao *= 0.82; }

            const double grooveMask = smoothstep(2.4, 0.7, std::abs(px));
            const double baseLum = (silver ? 0.44 : 0.22);
            Vec3 N = normalize({nx, ny, 0.78});
            auto sh = shadeStudioMetal(N, baseLum * 0.94, baseLum * 0.98, baseLum * 1.06,
                                       silver ? 0.84 : 0.76, 0.28, ao * (1.0 - 0.65 * grooveMask));
            const double topEdge = smoothstep(-0.80, -0.96, yn) * 0.26;
            accR += clamp01(sh.r + topEdge);
            accG += clamp01(sh.g + topEdge * 1.02);
            accB += clamp01(sh.b + topEdge * 1.06);
            accA += 1.0;
          } else {
            accA += shA;
          }
        }
      }
      accR *= 0.25; accG *= 0.25; accB *= 0.25; accA *= 0.25;
      if (accA > 1e-5) {
        const double inv = 1.0 / accA;
        row[x] = packPrgb32(accR * inv, accG * inv, accB * inv, accA);
      } else {
        row[x] = 0u;
      }
    }
  }
}

// =============================================================================
// 4. BAKED 3D COUNTERSUNK HEX SOCKET SCREW (48x48, 2x2 SSAA)
// =============================================================================
void PbrSpriteBank::bakeHexScrew(BLImage& out, bool silver) const {
  constexpr int S = 48;
  constexpr double c = 24.0;
  constexpr double holeR = 20.5;
  constexpr double headR = 16.5;
  constexpr double hexR = 7.2;

  out.create(S, S, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < S; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < S; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - c;
          const double py = y + (sy + 0.5) * 0.5 - c;
          const double r = std::sqrt(px * px + py * py);
          const double nx = (r > 1e-6) ? (px / r) : 0.0;
          const double ny = (r > 1e-6) ? (py / r) : 0.0;

          if (r <= headR) {
            const double dHex = sdHexagon(px, py, hexR);
            if (dHex < 0.0) {
              // Deep recessed Allen hex socket with inner lower-wall catch-light
              const double depth = clamp01(-dHex / hexR);
              const double wallCatch = smoothstep(0.0, 0.85, ny) * smoothstep(0.45, 0.0, depth) * 0.24;
              const double v = 0.03 + wallCatch;
              accR += v; accG += v * 1.02; accB += v * 1.08; accA += 1.0;
            } else {
              // 3D Domed CNC machined screw head
              const double rn = r / headR;
              Vec3 N = normalize({nx * rn * 0.72, ny * rn * 0.72, std::sqrt(std::max(0.1, 1.0 - 0.52 * rn * rn))});
              const double hexEdgeAO = smoothstep(0.0, 2.2, dHex);
              const double base = silver ? 0.56 : 0.26;
              auto sh = shadeStudioMetal(N, base * 0.94, base * 0.98, base * 1.06, 0.88, 0.24, 0.72 + 0.28 * hexEdgeAO);
              accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
            }
          } else if (r <= holeR) {
            // Countersunk dark bezel crater + lower bright machined lip
            const double t = (r - headR) / (holeR - headR);
            const double botLight = smoothstep(0.0, 0.9, ny) * smoothstep(0.55, 0.95, t) * (silver ? 0.45 : 0.26);
            const double a = smoothstep(1.0, 0.15, t) * 0.86;
            accR += botLight * a; accG += botLight * 1.02 * a; accB += botLight * 1.08 * a;
            accA += a;
          }
        }
      }
      accR *= 0.25; accG *= 0.25; accB *= 0.25; accA *= 0.25;
      if (accA > 1e-5) {
        const double inv = 1.0 / accA;
        row[x] = packPrgb32(accR * inv, accG * inv, accB * inv, accA);
      } else {
        row[x] = 0u;
      }
    }
  }
}

// =============================================================================
// 5. SEAMLESS HIGH-DEFINITION DIRECTIONAL BRUSHED ANODIZED METAL TILE (512x256)
// =============================================================================
void PbrSpriteBank::bakeBrushedMetalTile(BLImage& out, bool gunmetal) const {
  constexpr int W = 512;
  constexpr int H = 256;
  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  // Precompute seamless horizontal streak harmonics per scanline
  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    const double lineBias = (hash01(y, 3, gunmetal ? 71u : 19u) - 0.5) * 0.14;
    const double lineFine = (hash01(y, 13, gunmetal ? 73u : 23u) - 0.5) * 0.08;
    const double phase1 = hash01(y, 29, 41u) * 2.0 * kPi;
    const double phase2 = hash01(y, 53, 83u) * 2.0 * kPi;
    const double phase3 = hash01(y, 97, 131u) * 2.0 * kPi;

    for (int x = 0; x < W; ++x) {
      const double u = static_cast<double>(x) / static_cast<double>(W);
      // Periodic multi-frequency horizontal brushed-aluminum streaks (100% seamless wrap!)
      const double streak =
          std::sin(u * 2.0 * kPi * 2.0 + phase1) * 0.055 +
          std::sin(u * 2.0 * kPi * 5.0 + phase2) * 0.040 +
          std::sin(u * 2.0 * kPi * 11.0 + phase3) * 0.028;
      // Micro metallic sparkle / grain
      const double micro = (hash01(x, y, gunmetal ? 199u : 107u) - 0.5) * 0.055;

      // Center around neutral 0.50 so alpha-blending or direct tiling produces crisp tactile metal
      const double baseR = gunmetal ? 0.255 : 0.125;
      const double baseG = gunmetal ? 0.285 : 0.140;
      const double baseB = gunmetal ? 0.330 : 0.168;
      const double mod = (lineBias + lineFine + streak + micro) * (gunmetal ? 0.58 : 0.42);
      row[x] = packPrgb32(baseR + mod, baseG + mod * 1.02, baseB + mod * 1.06, 1.0);
    }
  }
}

// =============================================================================
// 6. SOFT GAUSSIAN RADIAL BLOOM SPRITE (128x128)
// =============================================================================
void PbrSpriteBank::bakeSoftGlow(BLImage& out) const {
  constexpr int S = 128;
  constexpr double c = 64.0;
  out.create(S, S, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < S; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < S; ++x) {
      const double dx = (x + 0.5 - c) / c;
      const double dy = (y + 0.5 - c) / c;
      const double r2 = dx * dx + dy * dy;
      const double a = (r2 >= 1.0) ? 0.0 : std::exp(-r2 * 4.5) * (1.0 - r2);
      row[x] = packPrgb32(1.0, 1.0, 1.0, a);
    }
  }
}

// =============================================================================
// 7. TITANIUM OLED 3D SPRITES: KNOB, SCULPTED SWITCH CAP, 3.5MM JACK, MICRO-BLASTED TITANIUM
// =============================================================================

const BLImage& PbrSpriteBank::knobTitanium() const {
  if (!hasKnobTitanium_) {
    bakeKnobTitanium(knobTitanium_);
    hasKnobTitanium_ = true;
  }
  return knobTitanium_;
}

const BLImage& PbrSpriteBank::faderCapTitaniumVert() const {
  if (!hasFaderVertTitanium_) {
    bakeFaderCapTitaniumVert(faderVertTitanium_);
    hasFaderVertTitanium_ = true;
  }
  return faderVertTitanium_;
}

const BLImage& PbrSpriteBank::faderCapTitaniumHoriz() const {
  if (!hasFaderHorizTitanium_) {
    bakeFaderCapTitaniumHoriz(faderHorizTitanium_);
    hasFaderHorizTitanium_ = true;
  }
  return faderHorizTitanium_;
}

const BLImage& PbrSpriteBank::switchCapPbr(bool pressed) const {
  if (pressed) {
    if (!hasSwitchCapDown_) {
      bakeSwitchCap(switchCapDown_, true);
      hasSwitchCapDown_ = true;
    }
    return switchCapDown_;
  }
  if (!hasSwitchCapUp_) {
    bakeSwitchCap(switchCapUp_, false);
    hasSwitchCapUp_ = true;
  }
  return switchCapUp_;
}

const BLImage& PbrSpriteBank::jackSocketPbr() const {
  if (!hasJackSocket_) {
    bakeJackSocket(jackSocket_);
    hasJackSocket_ = true;
  }
  return jackSocket_;
}

const BLImage& PbrSpriteBank::microBlastedTitaniumTile() const {
  if (!hasMicroBlastedTitanium_) {
    bakeMicroBlastedTitaniumTile(microBlastedTitanium_);
    hasMicroBlastedTitanium_ = true;
  }
  return microBlastedTitanium_;
}

void PbrSpriteBank::bakeKnobTitanium(BLImage& out) const {
  // 160x160 2x2 SSAA Boldly Machined 18-Flute CNC Titanium Knob:
  // Deep sculptural 18-lobe milled grip rim (clearly legible even at 40px!),
  // bright raw diamond-cut titanium 45-deg bevel ring, and deep concave matte-graphite dish!
  constexpr int W = 160;
  constexpr int H = 160;
  constexpr double cx = 80.0;
  constexpr double cy = 74.0;
  constexpr double outerR = 54.0;
  constexpr double chamfR = 45.5;
  constexpr double capR = 39.0;
  constexpr double dishR = 29.0;
  constexpr double wellR = 57.5;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  std::vector<float> aoMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double dx = (x + 0.5) - cx;
      const double dy = (y + 0.5) - (cy + 10.0);
      const double dSh = std::sqrt(dx * dx + dy * dy);
      if (dSh < outerR + 3.0) {
        shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 3.0, outerR - 4.0, dSh));
      }
      const double dAo = std::sqrt(dx * dx + ((y + 0.5) - cy) * ((y + 0.5) - cy));
      if (dAo < outerR + 3.0) {
        aoMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 3.0, outerR - 1.5, dAo));
      }
    }
  }
  gaussianBlurMask(shMask, W, H, 6.4f);
  gaussianBlurMask(aoMask, W, H, 2.0f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.56 +
                                   aoMask[static_cast<size_t>(y * W + x)] * 0.24);
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double r = std::sqrt(px * px + py * py);
          const double theta = std::atan2(py, px);
          const double nxDir = (r > 1e-6) ? (px / r) : 0.0;
          const double nyDir = (r > 1e-6) ? (py / r) : 0.0;

          // Distinct scalloped 18-flute CNC silhouette (visible at native 44px!)
          const double fluteProfile = std::sin(theta * 18.0);
          const double scallopedOuter = outerR - 1.4 + 1.8 * fluteProfile;

          if (r <= scallopedOuter) {
            double rCol = 0.0, gCol = 0.0, bCol = 0.0;
            if (r > chamfR) {
              // Deeply milled 18-flute CNC dark-steel knurled skirt
              const double t = clamp01((r - chamfR) / std::max(1.0, scallopedOuter - chamfR));
              const double knurlDeriv = std::cos(theta * 18.0) * 0.42;
              const double tx = -nyDir;
              const double ty = nxDir;
              const double slope = 0.54 + 0.36 * t;
              Vec3 N = normalize({nxDir * slope + tx * knurlDeriv,
                                  nyDir * slope + ty * knurlDeriv,
                                  std::max(0.18, 1.0 - slope * 0.62)});
              const double ao = (0.76 + 0.24 * (0.5 + 0.5 * fluteProfile)) * (1.0 - 0.34 * t * t);
              const double base = 0.19 + 0.065 * fluteProfile;
              const auto sh = shadeStudioMetal(N, base * 0.94, base * 0.98, base * 1.06, 0.84, 0.26, ao);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;
            } else if (r > capR) {
              // High-contrast bright diamond-cut raw titanium 45-degree chamfer ring!
              const double t = (r - capR) / (chamfR - capR);
              const double bell = std::sin(t * kPi);
              Vec3 N = normalize({nxDir * 0.72, nyDir * 0.72, 0.69});
              const auto sh = shadeStudioMetal(N, 0.72, 0.76, 0.82, 0.96, 0.13, 0.94 + 0.06 * bell);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;
            } else {
              // Deep matte satin carbon-graphite recessed dish cap (strong visual contrast against bright titanium ring!)
              const double rn = r / capR;
              const double grain = (hash01(static_cast<int>(px * 2.0 + 200), static_cast<int>(py * 2.0 + 200), 41u) - 0.5) * 0.038;
              const double dishSlope = (r < dishR) ? (-0.18 * (r / dishR)) : (0.14 * smoothstep(dishR, capR, r));
              Vec3 N = normalize({nxDir * dishSlope, nyDir * dishSlope - 0.04, 0.985});
              const double aniso = std::pow(std::abs(std::cos(theta + 0.55)), 3.2) * 0.08 * rn;
              const double base = 0.115 + grain;
              const auto sh = shadeStudioMetal(N, base * 0.94, base * 0.97, base * 1.05, 0.68, 0.38, 0.95);
              const double rimDark = 1.0 - 0.22 * smoothstep(0.84, 1.0, rn);
              rCol = clamp01((sh.r + aniso * 0.92) * rimDark);
              gCol = clamp01((sh.g + aniso * 0.97) * rimDark);
              bCol = clamp01((sh.b + aniso * 1.06) * rimDark);
            }
            accR += rCol; accG += gCol; accB += bCol; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeFaderCapTitaniumVert(BLImage& out) const {
  // 96x72 2x2 SSAA Sculpted Titanium Console Bridge Fader Cap:
  // Distinct wide brushed-titanium upper/lower wedge slopes, deep concave finger saddle,
  // milled side grip notches, and crisp diamond-cut top/bottom chamfers!
  constexpr int W = 96;
  constexpr int H = 72;
  constexpr double cx = 48.0;
  constexpr double cy = 30.0;
  constexpr double bx = 37.0;
  constexpr double by = 22.0;
  constexpr double rad = 5.5;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundBox((x + 0.5) - cx, (y + 0.5) - (cy + 8.5), bx + 1.0, by + 0.5, rad);
      if (d < 4.0) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(4.0, -3.0, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 5.2f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = shMask[static_cast<size_t>(y * W + x)] * 0.72;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, bx, by, rad);
          if (d <= 0.0) {
            const double edgeDist = -d;
            const double uy = py / by; // -1 top, 0 center saddle, +1 bottom
            const double ux = px / bx;
            // Pronounced concave console saddle with sharp machined ridges at |uy| ~ 0.72
            const double saddleSlopeY = (std::abs(uy) < 0.74)
                                            ? (-std::sin(uy * kPi * 1.15) * 0.62)
                                            : ((uy > 0 ? 1.0 : -1.0) * 0.78);
            // Machined grip grooves near left/right shoulders
            const double grip = (std::abs(ux) > 0.68 && std::abs(uy) < 0.72) ? (std::sin(px * 1.9) * 0.22) : 0.0;
            const double sideSlopeX = (std::abs(ux) > 0.84) ? ((ux > 0 ? 1.0 : -1.0) * 0.65) : (ux * 0.12 + grip);
            Vec3 N = normalize({sideSlopeX, saddleSlopeY, 0.76});

            const double brush = (hash01(static_cast<int>(px * 0.5 + 100), static_cast<int>(py * 2.0 + 100), 89u) - 0.5) * 0.045;
            // Bright machined titanium shoulders, dark carbon-graphite center valley
            const double ridgeBright = smoothstep(0.45, 0.78, std::abs(uy)) * 0.26;
            const double bevelBright = smoothstep(3.2, 0.3, edgeDist) * 0.16;
            const double base = 0.18 + ridgeBright + bevelBright + brush;
            const double ao = 0.80 + 0.20 * smoothstep(0.0, 0.55, std::abs(uy));
            const auto sh = shadeStudioMetal(N, base * 0.94, base * 0.98, base * 1.06, 0.86, 0.24, ao);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeFaderCapTitaniumHoriz(BLImage& out) const {
  // 72x96 2x2 SSAA Sculpted Titanium Console Horizontal Fader Cap
  constexpr int W = 72;
  constexpr int H = 96;
  constexpr double cx = 36.0;
  constexpr double cy = 44.0;
  constexpr double bx = 22.0;
  constexpr double by = 37.0;
  constexpr double rad = 5.5;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundBox((x + 0.5) - cx, (y + 0.5) - (cy + 7.5), bx + 0.5, by + 1.0, rad);
      if (d < 4.0) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(4.0, -3.0, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 5.0f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = shMask[static_cast<size_t>(y * W + x)] * 0.70;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, bx, by, rad);
          if (d <= 0.0) {
            const double edgeDist = -d;
            const double ux = px / bx;
            const double uy = py / by;
            const double saddleSlopeX = (std::abs(ux) < 0.74)
                                            ? (-std::sin(ux * kPi * 1.15) * 0.62)
                                            : ((ux > 0 ? 1.0 : -1.0) * 0.78);
            const double sideSlopeY = (std::abs(uy) > 0.84) ? ((uy > 0 ? 1.0 : -1.0) * 0.65) : (uy * 0.12);
            Vec3 N = normalize({saddleSlopeX, sideSlopeY, 0.76});
            const double brush = (hash01(static_cast<int>(px * 2.0 + 100), static_cast<int>(py * 0.5 + 100), 91u) - 0.5) * 0.045;
            const double ridgeBright = smoothstep(0.45, 0.78, std::abs(ux)) * 0.26;
            const double bevelBright = smoothstep(3.2, 0.3, edgeDist) * 0.16;
            const double base = 0.18 + ridgeBright + bevelBright + brush;
            const double ao = 0.80 + 0.20 * smoothstep(0.0, 0.55, std::abs(ux));
            const auto sh = shadeStudioMetal(N, base * 0.94, base * 0.98, base * 1.06, 0.86, 0.24, ao);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeSwitchCap(BLImage& out, bool pressed) const {
  // 128x64 full-bleed 2x2 SSAA sculpted anodized titanium-graphite hardware keycap (ZERO wasted outer padding!)
  constexpr int W = 128;
  constexpr int H = 64;
  constexpr double cx = 64.0;
  constexpr double cy = 32.0;
  constexpr double bx = 63.0;
  constexpr double by = 31.0;
  constexpr double rad = 6.0;

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, bx, by, rad);
          if (d <= 0.0) {
            const double edgeDist = -d;
            const double bevelW = 4.2;
            const double ux = px / bx;
            const double uy = py / by;
            Vec3 N{0.0, 0.0, 1.0};
            if (edgeDist < bevelW) {
              const double eps = 0.6;
              const double gx = sdRoundBox(px + eps, py, bx, by, rad) - sdRoundBox(px - eps, py, bx, by, rad);
              const double gy = sdRoundBox(px, py + eps, bx, by, rad) - sdRoundBox(px, py - eps, bx, by, rad);
              const double bt = 1.0 - edgeDist / bevelW;
              N = normalize({gx * bt * 0.62, gy * bt * 0.62, 0.76});
            } else {
              N = normalize({-ux * 0.08, -uy * 0.12, 0.988});
            }
            const double grain = (hash01(x, y, pressed ? 77u : 53u) - 0.5) * 0.025;
            const double base = (pressed ? 0.155 : 0.205) + grain;
            const auto sh = shadeStudioMetal(N, base * 0.93, base * 0.97, base * 1.06, 0.70, 0.34, pressed ? 0.90 : 1.0);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeJackSocket(BLImage& out) const {
  // 64x64 baked 3D machined 3.5mm modular patch jack with hexagonal nut & countersunk dark sleeve
  constexpr int S = 64;
  constexpr double c = 32.0;
  out.create(S, S, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < S; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < S; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - c;
          const double py = y + (sy + 0.5) * 0.5 - c;
          const double r = std::sqrt(px * px + py * py);
          const double dHex = sdHexagon(px, py, 24.5);
          if (r < 10.5) {
            // Deep hollow jack bore
            const double shade = 0.015 + 0.03 * smoothstep(7.0, 10.5, r);
            accR += shade; accG += shade; accB += shade * 1.1; accA += 1.0;
          } else if (r < 17.5) {
            // Chamfered steel inner bushing
            const double t = (r - 10.5) / 7.0;
            const double nx = px / std::max(1e-6, r);
            const double ny = py / std::max(1e-6, r);
            const double slope = (t < 0.35) ? -0.65 : (t > 0.72 ? 0.55 : 0.05);
            Vec3 N = normalize({nx * slope, ny * slope, 0.82});
            const auto sh = shadeStudioMetal(N, 0.42, 0.46, 0.52, 0.90, 0.22, 0.95);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          } else if (dHex <= 0.0) {
            // Hexagonal anodized steel mounting nut
            const double edge = -dHex;
            const double eps = 0.5;
            const double gx = sdHexagon(px + eps, py, 24.5) - sdHexagon(px - eps, py, 24.5);
            const double gy = sdHexagon(px, py + eps, 24.5) - sdHexagon(px, py - eps, 24.5);
            const double bt = smoothstep(3.0, 0.0, edge);
            Vec3 N = normalize({gx * bt * 0.65, gy * bt * 0.65, 0.78});
            const auto sh = shadeStudioMetal(N, 0.24, 0.27, 0.31, 0.84, 0.28, 0.94);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          } else if (dHex < 5.0) {
            const double dSh = sdHexagon(px, py - 2.2, 24.5);
            const double sa = smoothstep(4.5, -0.5, dSh) * 0.58;
            accA += sa;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeMicroBlastedTitaniumTile(BLImage& out) const {
  // 512x256 seamless ultra-fine bead-blasted dark titanium / anodized graphite surface
  constexpr int W = 512;
  constexpr int H = 256;
  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    const double v = static_cast<double>(y) / static_cast<double>(H);
    for (int x = 0; x < W; ++x) {
      const double u = static_cast<double>(x) / static_cast<double>(W);
      // Subtle broad satin tonal clouding + fine isotropic bead-blasted mineral sparkle (100% seamless)
      const double cloud =
          std::sin(u * 2.0 * kPi * 2.0 + v * 2.0 * kPi * 1.0) * 0.012 +
          std::cos(u * 2.0 * kPi * 3.0 - v * 2.0 * kPi * 2.0) * 0.009;
      const double fine1 = (hash01(x, y, 311u) - 0.5) * 0.048;
      const double fine2 = (hash01(x >> 1, y >> 1, 521u) - 0.5) * 0.022;
      const double lum = 0.118 + cloud + fine1 + fine2;
      row[x] = packPrgb32(lum * 0.94, lum * 0.98, lum * 1.05, 1.0);
    }
  }
}

// =============================================================================
// CHROMA STUDIO 3D — 100% BRAND-NEW BAKED PBR SPRITES (v43.0)
// =============================================================================
const BLImage& PbrSpriteBank::knobChroma() const {
  if (!hasKnobChroma_) {
    bakeKnobChroma(knobChroma_);
    hasKnobChroma_ = true;
  }
  return knobChroma_;
}

const BLImage& PbrSpriteBank::faderCapChromaVert() const {
  if (!hasFaderVertChroma_) {
    bakeFaderCapChromaVert(faderVertChroma_);
    hasFaderVertChroma_ = true;
  }
  return faderVertChroma_;
}

const BLImage& PbrSpriteBank::faderCapChromaHoriz() const {
  if (!hasFaderHorizChroma_) {
    bakeFaderCapChromaHoriz(faderHorizChroma_);
    hasFaderHorizChroma_ = true;
  }
  return faderHorizChroma_;
}

const BLImage& PbrSpriteBank::chromaSatinTile() const {
  if (!hasChromaSatin_) {
    bakeChromaSatinTile(chromaSatin_);
    hasChromaSatin_ = true;
  }
  return chromaSatin_;
}

void PbrSpriteBank::bakeKnobChroma(BLImage& out) const {
  // 160x160 2x2 SSAA Sculpted 12-Facet Chamfered Platinum-Ceramic Precision Studio Dial (Round 2 Polish):
  // - Boldly legible 12-sided precision-milled chamfered satin-platinum collar (distinct at 32–44px!)
  // - Deep dark anodized precision channel separating collar from ceramic cap
  // - Deep midnight-indigo velvety ceramic convex dome for razor-clear pointer contrast
  // - Soft transparent contact shadow directly over panel background (ZERO black hole!)
  constexpr int W = 160;
  constexpr int H = 160;
  constexpr double cx = 80.0;
  constexpr double cy = 74.0;
  constexpr double outerR = 54.0;
  constexpr double rimInnerR = 41.0;
  constexpr double grooveR = 37.5;
  constexpr double capR = 36.2;

  // Pronounced 12-sided architectural polygon radius (distinct scalloped-hex/dodecagon bevels!)
  auto dodecRadius = [](double theta, double baseR) -> double {
    constexpr double sector = kPi / 6.0; // 30 deg per facet (12 facets)
    double a = std::fmod(theta + kPi * 2.0 + sector * 0.5, sector) - sector * 0.5;
    const double polyR = baseR * std::cos(sector * 0.5) / std::max(0.84, std::cos(a));
    // Slight concave flute-dip at center of each flat facet for crisp tactile grip read at small sizes
    const double facetGrip = -1.15 * std::cos(a * 6.0);
    return polyR + facetGrip;
  };

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  std::vector<float> aoMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double dx = x + 0.5 - cx;
      const double dySh = y + 0.5 - (cy + 7.5);
      const double dSh = std::sqrt(dx * dx + dySh * dySh);
      if (dSh <= outerR + 1.0) {
        shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 1.0, outerR - 4.0, dSh));
      }
      const double dyAo = y + 0.5 - cy;
      const double dAo = std::sqrt(dx * dx + dyAo * dyAo);
      if (dAo <= outerR + 3.0) {
        aoMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 3.0, outerR - 1.5, dAo));
      }
    }
  }
  gaussianBlurMask(shMask, W, H, 6.2f);
  gaussianBlurMask(aoMask, W, H, 2.2f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.48 +
                                   aoMask[static_cast<size_t>(y * W + x)] * 0.22);
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double r = std::sqrt(px * px + py * py);
          const double theta = std::atan2(py, px);
          const double nxDir = (r > 1e-6) ? (px / r) : 0.0;
          const double nyDir = (r > 1e-6) ? (py / r) : 0.0;

          const double facetOuter = dodecRadius(theta, outerR);
          if (r <= facetOuter) {
            double rCol = 0.0, gCol = 0.0, bCol = 0.0;
            if (r > rimInnerR) {
              // Sculpted 12-facet chamfered satin-platinum alloy collar (strong geometric facet stepping!)
              constexpr double sector = kPi / 6.0;
              const double facetIdx = std::floor((theta + kPi * 2.0 + sector * 0.5) / sector);
              const double facetAngle = facetIdx * sector;
              const double localA = std::fmod(theta + kPi * 2.0 + sector * 0.5, sector) - sector * 0.5;
              const double fx = std::cos(facetAngle);
              const double fy = std::sin(facetAngle);
              const double tx = -fy;
              const double ty = fx;
              const double t = clamp01((r - rimInnerR) / std::max(1.0, facetOuter - rimInnerR));
              const double slope = 0.52 + 0.36 * t;
              const double tangBump = std::sin(localA * 6.0) * 0.28;
              Vec3 N = normalize({fx * slope + tx * tangBump,
                                  fy * slope + ty * tangBump,
                                  std::max(0.22, 1.0 - slope * 0.56)});
              // Bright machined top ridge on inner bevel edge + crisp dark falloff on outer skirt
              const double ridgeHi = smoothstep(0.32, 0.0, t) * 0.24;
              const double ao = 0.80 + 0.20 * (1.0 - t * 0.55);
              const double base = 0.38 + ridgeHi;
              const auto sh = shadeStudioMetal(N, base * 0.90, base * 0.97, base * 1.12, 0.94, 0.16, ao);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;
            } else if (r > grooveR) {
              // Deep precision-milled recess groove creating bold contrast between bright collar & dark ceramic cap
              const double t = (r - grooveR) / (rimInnerR - grooveR);
              const double bevel = (t > 0.60) ? 0.65 : -0.55;
              Vec3 N = normalize({nxDir * bevel, nyDir * bevel, 0.78});
              const auto sh = shadeStudioMetal(N, 0.07, 0.09, 0.13, 0.72, 0.35, 0.62);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;
            } else {
              // Deep midnight-indigo velvety ceramic crowned cap with subtle radial sheen
              const double rn = r / capR;
              const double domeSlope = 0.19 * rn;
              const double micro = (hash01(static_cast<int>(px * 2.0 + 300), static_cast<int>(py * 2.0 + 300), 67u) - 0.5) * 0.020;
              Vec3 N = normalize({nxDir * domeSlope, nyDir * domeSlope - 0.06, 0.98});
              const double rimSheen = smoothstep(0.72, 0.98, rn) * 0.09;
              const double base = 0.125 + micro + rimSheen;
              const auto sh = shadeStudioMetal(N, base * 0.80, base * 0.92, base * 1.20, 0.56, 0.38, 0.97);
              rCol = clamp01(sh.r);
              gCol = clamp01(sh.g);
              bCol = clamp01(sh.b);
            }
            accR += rCol; accG += gCol; accB += bCol; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeFaderCapChromaVert(BLImage& out) const {
  // 96x72 2x2 SSAA High-Contrast Dual-Bevel Frosted-Platinum Roof-Prism Vertical Fader Cap (Round 2 Polish)
  constexpr int W = 96;
  constexpr int H = 72;
  constexpr double cx = 48.0;
  constexpr double cy = 30.0;
  constexpr double bx = 36.0;
  constexpr double by = 20.5;
  constexpr double rad = 3.5;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundBox((x + 0.5) - cx, (y + 0.5) - (cy + 7.5), bx + 0.5, by + 0.5, rad);
      if (d < 4.0) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(4.0, -3.0, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 4.8f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = shMask[static_cast<size_t>(y * W + x)] * 0.64;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, bx, by, rad);
          if (d <= 0.0) {
            const double edgeDist = -d;
            const double uy = py / by;
            const double ux = px / bx;
            const bool sideCheek = (std::abs(ux) > 0.78);
            // Bold, razor-crisp twin-slope roof-prism planes meeting at uy = 0
            const double prismSlopeY = (std::abs(uy) < 0.08)
                                           ? (uy * 1.6)
                                           : ((uy < 0.0 ? -0.68 : 0.72) * (sideCheek ? 0.42 : 1.0));
            const double sideSlopeX = sideCheek ? ((ux > 0.0 ? 1.0 : -1.0) * 0.62) : (ux * 0.05);
            Vec3 N = normalize({sideSlopeX, prismSlopeY, 0.72});
            const double frost = (hash01(static_cast<int>(px * 1.5 + 150), static_cast<int>(py * 1.5 + 150), 113u) - 0.5) * 0.024;
            // Bright frosted-platinum upper prism face vs deep cool-indigo shaded lower slope
            const double faceBoost = (!sideCheek && uy < 0.0) ? 0.16 : 0.0;
            const double crestHi = smoothstep(0.24, 0.0, std::abs(uy)) * 0.18;
            const double bevelHi = smoothstep(2.6, 0.2, edgeDist) * 0.12;
            const double base = (sideCheek ? 0.14 : 0.34) + faceBoost + crestHi + bevelHi + frost;
            const double ao = sideCheek ? 0.84 : 0.98;
            const auto sh = shadeStudioMetal(N, base * 0.88, base * 0.96, base * 1.12, sideCheek ? 0.70 : 0.92, 0.18, ao);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeFaderCapChromaHoriz(BLImage& out) const {
  // 72x96 2x2 SSAA High-Contrast Dual-Bevel Frosted-Platinum Roof-Prism Horizontal Fader Cap (Round 2 Polish)
  constexpr int W = 72;
  constexpr int H = 96;
  constexpr double cx = 36.0;
  constexpr double cy = 44.0;
  constexpr double bx = 20.5;
  constexpr double by = 36.0;
  constexpr double rad = 3.5;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundBox((x + 0.5) - cx, (y + 0.5) - (cy + 6.5), bx + 0.5, by + 0.5, rad);
      if (d < 4.0) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(4.0, -3.0, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 4.6f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = shMask[static_cast<size_t>(y * W + x)] * 0.62;
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundBox(px, py, bx, by, rad);
          if (d <= 0.0) {
            const double edgeDist = -d;
            const double ux = px / bx;
            const double uy = py / by;
            const bool sideCheek = (std::abs(uy) > 0.78);
            const double prismSlopeX = (std::abs(ux) < 0.08)
                                           ? (ux * 1.6)
                                           : ((ux < 0.0 ? -0.68 : 0.72) * (sideCheek ? 0.42 : 1.0));
            const double sideSlopeY = sideCheek ? ((uy > 0.0 ? 1.0 : -1.0) * 0.62) : (uy * 0.05);
            Vec3 N = normalize({prismSlopeX, sideSlopeY, 0.72});
            const double frost = (hash01(static_cast<int>(px * 1.5 + 150), static_cast<int>(py * 1.5 + 150), 127u) - 0.5) * 0.024;
            const double faceBoost = (!sideCheek && ux < 0.0) ? 0.16 : 0.0;
            const double crestHi = smoothstep(0.24, 0.0, std::abs(ux)) * 0.18;
            const double bevelHi = smoothstep(2.6, 0.2, edgeDist) * 0.12;
            const double base = (sideCheek ? 0.14 : 0.34) + faceBoost + crestHi + bevelHi + frost;
            const double ao = sideCheek ? 0.84 : 0.98;
            const auto sh = shadeStudioMetal(N, base * 0.88, base * 0.96, base * 1.12, sideCheek ? 0.70 : 0.92, 0.18, ao);
            accR += sh.r; accG += sh.g; accB += sh.b; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeChromaSatinTile(BLImage& out) const {
  // 512x256 seamless ultra-refined diagonal micro-satin ceramic-slate panel finish
  constexpr int W = 512;
  constexpr int H = 256;
  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    const double v = static_cast<double>(y) / static_cast<double>(H);
    for (int x = 0; x < W; ++x) {
      const double u = static_cast<double>(x) / static_cast<double>(W);
      // Subtle diagonal architectural satin sheen + fine isotropic ceramic grain (100% seamless)
      const double diag = std::sin((u * 4.0 + v * 2.0) * 2.0 * kPi) * 0.008 +
                          std::cos((u * 2.0 - v * 2.0) * 2.0 * kPi) * 0.006;
      const double microWeave = (((x + y) & 3) == 0 ? 0.009 : -0.003);
      const double grain = (hash01(x, y, 719u) - 0.5) * 0.026;
      const double lum = 0.112 + diag + microWeave + grain;
      row[x] = packPrgb32(lum * 0.84, lum * 0.96, lum * 1.24, 1.0);
    }
  }
}

// ============================================================================
// Cryo Glass Lab 3D PBR Sprites (Frosted Arctic Sapphire + Brushed Cryo Alloy)
// ============================================================================

const BLImage& PbrSpriteBank::knobCryo() const {
  if (!hasKnobCryo_) {
    hasKnobCryo_ = true;
    bakeKnobCryo(knobCryo_);
  }
  return knobCryo_;
}

const BLImage& PbrSpriteBank::faderCapCryoVert() const {
  if (!hasFaderVertCryo_) {
    hasFaderVertCryo_ = true;
    bakeFaderCapCryoVert(faderVertCryo_);
  }
  return faderVertCryo_;
}

const BLImage& PbrSpriteBank::faderCapCryoHoriz() const {
  if (!hasFaderHorizCryo_) {
    hasFaderHorizCryo_ = true;
    bakeFaderCapCryoHoriz(faderHorizCryo_);
  }
  return faderHorizCryo_;
}

const BLImage& PbrSpriteBank::cryoFrostTile() const {
  if (!hasCryoFrost_) {
    hasCryoFrost_ = true;
    bakeCryoFrostTile(cryoFrost_);
  }
  return cryoFrost_;
}

void PbrSpriteBank::bakeKnobCryo(BLImage& out) const {
  // 160x160 2x2 SSAA Frosted Cryo-Glass & Arctic Silver Bezel Precision Dial:
  // - Smooth machined cryo-silver chamfered outer ring with ice-cyan Fresnel rim refraction
  // - Deep frosted sapphire-glass convex dome with crisp specular crescent
  // - Soft downward cast shadow directly over panel background (ZERO black hole!)
  constexpr int W = 160;
  constexpr int H = 160;
  constexpr double cx = 80.0;
  constexpr double cy = 74.0;
  constexpr double outerR = 54.0;
  constexpr double bezelInnerR = 43.0;
  constexpr double glassR = 41.2;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  std::vector<float> aoMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double dx = x + 0.5 - cx;
      const double dySh = y + 0.5 - (cy + 7.0);
      const double dSh = std::sqrt(dx * dx + dySh * dySh);
      if (dSh <= outerR + 1.0) {
        shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 1.0, outerR - 4.0, dSh));
      }
      const double dyAo = y + 0.5 - cy;
      const double dAo = std::sqrt(dx * dx + dyAo * dyAo);
      if (dAo <= outerR + 3.0) {
        aoMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(outerR + 3.0, outerR - 1.5, dAo));
      }
    }
  }
  gaussianBlurMask(shMask, W, H, 6.0f);
  gaussianBlurMask(aoMask, W, H, 2.0f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.44 +
                                   aoMask[static_cast<size_t>(y * W + x)] * 0.20);
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double r = std::sqrt(px * px + py * py);
          const double theta = std::atan2(py, px);
          const double nxDir = (r > 1e-6) ? (px / r) : 0.0;
          const double nyDir = (r > 1e-6) ? (py / r) : 0.0;

          if (r <= outerR) {
            double rCol = 0.0, gCol = 0.0, bCol = 0.0;
            if (r > bezelInnerR) {
              // Precision-milled brushed cryo-aluminum chamfered collar with subtle 36-groove micro-knurl
              const double t = clamp01((r - bezelInnerR) / (outerR - bezelInnerR));
              const double knurl = std::sin(theta * 36.0) * 0.12 * smoothstep(0.15, 0.85, t);
              const double slope = 0.44 + 0.40 * t;
              Vec3 N = normalize({nxDir * slope - nyDir * knurl,
                                  nyDir * slope + nxDir * knurl,
                                  std::max(0.24, 1.0 - slope * 0.58)});
              const double ridge = smoothstep(0.30, 0.0, t) * 0.26;
              const double ao = 0.82 + 0.18 * (1.0 - t * 0.5);
              const double base = 0.42 + ridge;
              const auto sh = shadeStudioMetal(N, base * 0.82, base * 0.98, base * 1.18, 0.92, 0.15, ao);
              rCol = sh.r; gCol = sh.g; bCol = sh.b;
            } else if (r > glassR) {
              // Crisp luminous optical refraction ring sealing the frosted sapphire lens
              const double topLight = clamp01(0.55 - nyDir * 0.45);
              rCol = 0.22 + 0.30 * topLight;
              gCol = 0.62 + 0.30 * topLight;
              bCol = 0.80 + 0.18 * topLight;
            } else {
              // Deep frosted cryo-sapphire glass dome with Fresnel ice-cyan edge glow
              const double rn = r / glassR;
              const double domeSlope = 0.34 * rn;
              const double frost = (hash01(static_cast<int>(px * 2.0 + 400), static_cast<int>(py * 2.0 + 400), 193u) - 0.5) * 0.028;
              Vec3 N = normalize({nxDir * domeSlope, nyDir * domeSlope - 0.08, std::sqrt(std::max(0.08, 1.0 - domeSlope * domeSlope))});
              const double fresnel = std::pow(clamp01(rn), 3.0) * 0.42;
              const double specTop = std::pow(clamp01(1.0 - std::hypot(px / glassR + 0.18, py / glassR + 0.34)), 3.2) * 0.36;
              const double base = 0.115 + frost;
              const auto sh = shadeStudioMetal(N, base * 0.65, base * 1.08, base * 1.55, 0.48, 0.22, 0.96);
              rCol = clamp01(sh.r + fresnel * 0.24 + specTop * 0.72);
              gCol = clamp01(sh.g + fresnel * 0.74 + specTop * 0.92);
              bCol = clamp01(sh.b + fresnel * 0.96 + specTop * 1.00);
            }
            accR += rCol; accG += gCol; accB += bCol; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

namespace {
inline double sdRoundedBoxCryo(double px, double py, double bx, double by, double r) noexcept {
  const double qx = std::abs(px) - bx + r;
  const double qy = std::abs(py) - by + r;
  return std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0) - r;
}
} // namespace

void PbrSpriteBank::bakeFaderCapCryoVert(BLImage& out) const {
  // 96x72 2x2 SSAA Frosted Cryo-Glass & Brushed Ice-Alloy Vertical Fader Cap
  constexpr int W = 96;
  constexpr int H = 72;
  constexpr double cx = 48.0;
  constexpr double cy = 30.0;
  constexpr double hw = 30.0;
  constexpr double hh = 19.0;
  constexpr double rad = 5.0;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundedBoxCryo(x + 0.5 - cx, y + 0.5 - (cy + 5.5), hw, hh, rad);
      if (d <= 1.0) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(1.0, -2.5, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 4.4f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.54);
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundedBoxCryo(px, py, hw, hh, rad);
          if (d <= 0.0) {
            const double edgeT = smoothstep(-5.0, 0.0, d);
            const double frost = (hash01(x * 2 + sx, y * 2 + sy, 509u) - 0.5) * 0.026;
            double nySlope = (py / hh) * 0.36;
            if (std::abs(py) < 2.4) nySlope = (py / 2.4) * -0.55;
            const double nxSlope = (px / hw) * 0.22;
            Vec3 N = normalize({nxSlope, nySlope, 0.90});
            const double base = 0.28 + 0.16 * (1.0 - edgeT * 0.45) + frost;
            auto sh = shadeStudioMetal(N, base * 0.72, base * 1.02, base * 1.28, 0.78, 0.22, 0.95);
            const double rimCyan = edgeT * 0.22;
            double rC = clamp01(sh.r + rimCyan * 0.25);
            double gC = clamp01(sh.g + rimCyan * 0.85);
            double bC = clamp01(sh.b + rimCyan * 1.00);
            if (std::abs(py) < 1.35) {
              // Glowing arctic ice-cyan center index line
              rC = 0.62; gC = 0.95; bC = 1.00;
            }
            accR += rC; accG += gC; accB += bC; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeFaderCapCryoHoriz(BLImage& out) const {
  // 72x96 2x2 SSAA Frosted Cryo-Glass Horizontal Fader Cap
  constexpr int W = 72;
  constexpr int H = 96;
  constexpr double cx = 36.0;
  constexpr double cy = 44.0;
  constexpr double hw = 19.0;
  constexpr double hh = 30.0;
  constexpr double rad = 5.0;

  std::vector<float> shMask(static_cast<size_t>(W * H), 0.0f);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const double d = sdRoundedBoxCryo(x + 0.5 - cx, y + 0.5 - (cy + 5.5), hw, hh, rad);
      if (d <= 1.0) shMask[static_cast<size_t>(y * W + x)] = static_cast<float>(smoothstep(1.0, -2.5, d));
    }
  }
  gaussianBlurMask(shMask, W, H, 4.4f);

  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < W; ++x) {
      double accR = 0.0, accG = 0.0, accB = 0.0, accA = 0.0;
      const double castA = clamp01(shMask[static_cast<size_t>(y * W + x)] * 0.54);
      for (int sy = 0; sy < 2; ++sy) {
        for (int sx = 0; sx < 2; ++sx) {
          const double px = x + (sx + 0.5) * 0.5 - cx;
          const double py = y + (sy + 0.5) * 0.5 - cy;
          const double d = sdRoundedBoxCryo(px, py, hw, hh, rad);
          if (d <= 0.0) {
            const double edgeT = smoothstep(-5.0, 0.0, d);
            const double frost = (hash01(x * 2 + sx, y * 2 + sy, 521u) - 0.5) * 0.026;
            double nxSlope = (px / hw) * 0.36;
            if (std::abs(px) < 2.4) nxSlope = (px / 2.4) * -0.55;
            const double nySlope = (py / hh) * 0.22;
            Vec3 N = normalize({nxSlope, nySlope, 0.90});
            const double base = 0.28 + 0.16 * (1.0 - edgeT * 0.45) + frost;
            auto sh = shadeStudioMetal(N, base * 0.72, base * 1.02, base * 1.28, 0.78, 0.22, 0.95);
            const double rimCyan = edgeT * 0.22;
            double rC = clamp01(sh.r + rimCyan * 0.25);
            double gC = clamp01(sh.g + rimCyan * 0.85);
            double bC = clamp01(sh.b + rimCyan * 1.00);
            if (std::abs(px) < 1.35) {
              rC = 0.62; gC = 0.95; bC = 1.00;
            }
            accR += rC; accG += gC; accB += bC; accA += 1.0;
          } else {
            accA += castA;
          }
        }
      }
      const double a = accA * 0.25;
      if (a > 1e-5) row[x] = packPrgb32((accR * 0.25) / a, (accG * 0.25) / a, (accB * 0.25) / a, a);
      else row[x] = 0u;
    }
  }
}

void PbrSpriteBank::bakeCryoFrostTile(BLImage& out) const {
  // 512x256 seamless frosted cryogenic glass laboratory substrate
  constexpr int W = 512;
  constexpr int H = 256;
  out.create(W, H, BL_FORMAT_PRGB32);
  BLImageData data{};
  out.make_mutable(&data);

  for (int y = 0; y < H; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    const double v = static_cast<double>(y) / static_cast<double>(H);
    for (int x = 0; x < W; ++x) {
      const double u = static_cast<double>(x) / static_cast<double>(W);
      // Fine isotropic frost crystals + subtle arctic shimmer wave (100% seamless)
      const double shimmer = std::sin((u * 3.0 + v * 2.0) * 2.0 * kPi) * 0.010 +
                             std::cos((u * 5.0 - v * 3.0) * 2.0 * kPi) * 0.006;
      const double frost = (hash01(x, y, 911u) - 0.5) * 0.036;
      const double sparkle = (hash01(x, y, 977u) > 0.985) ? 0.045 : 0.0;
      const double lum = 0.118 + shimmer + frost + sparkle;
      row[x] = packPrgb32(lum * 0.62, lum * 1.02, lum * 1.38, 1.0);
    }
  }
}

} // namespace VibeVolt::Ui
