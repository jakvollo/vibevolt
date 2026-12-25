#include "HardpixelSprites.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace VibeVolt::Ui {

namespace {

constexpr double kPi = 3.14159265358979323846;

thread_local bool g_hardpixelFontMode = false;
thread_local bool g_biosBitmap = false;

inline BLRgba32 col(uint32_t argb) noexcept {
  return BLRgba32(argb);
}

inline double clamp01(double v) noexcept {
  return std::clamp(v, 0.0, 1.0);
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

// 4x4 ordered Bayer dithering matrix normalized to [0..1)
constexpr double kBayer4x4[4][4] = {
    { 0.0 / 16.0,  8.0 / 16.0,  2.0 / 16.0, 10.0 / 16.0},
    {12.0 / 16.0,  4.0 / 16.0, 14.0 / 16.0,  6.0 / 16.0},
    { 3.0 / 16.0, 11.0 / 16.0,  1.0 / 16.0,  9.0 / 16.0},
    {15.0 / 16.0,  7.0 / 16.0, 13.0 / 16.0,  5.0 / 16.0},
};

inline double bayerAt(int x, int y) noexcept {
  return kBayer4x4[y & 3][x & 3];
}

// Pack straight RGB + alpha into premultiplied BL_FORMAT_PRGB32 (0xAARRGGBB).
inline uint32_t packPrgb(uint32_t rgb, double a) noexcept {
  const double ca = clamp01(a);
  const uint32_t ua = static_cast<uint32_t>(std::lround(ca * 255.0));
  const uint32_t ur = static_cast<uint32_t>(std::lround(((rgb >> 16) & 0xFFu) * ca));
  const uint32_t ug = static_cast<uint32_t>(std::lround(((rgb >> 8) & 0xFFu) * ca));
  const uint32_t ub = static_cast<uint32_t>(std::lround((rgb & 0xFFu) * ca));
  return (ua << 24) | (ur << 16) | (ug << 8) | ub;
}

inline uint32_t packRgb(double r, double g, double b, uint8_t a = 255) noexcept {
  const uint32_t ur = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(r * 255.0)), 0, 255));
  const uint32_t ug = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(g * 255.0)), 0, 255));
  const uint32_t ub = static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(b * 255.0)), 0, 255));
  return (static_cast<uint32_t>(a) << 24) | (ur << 16) | (ug << 8) | ub;
}

// 7-stop oiled machined steel palette for hardpixel quantization (zero smooth gradients!)
constexpr uint32_t kSteelRamp[7] = {
    0x0C0E11u, // 0: deep oil crevice
    0x171B20u, // 1: dark cast iron
    0x242A31u, // 2: gunmetal shadow
    0x373F48u, // 3: mid brushed steel
    0x56606Cu, // 4: lit chamfer steel
    0x85909Eu, // 5: bright machined highlight
    0xCBD3DCu, // 6: sharp specular glint
};

inline uint32_t quantizeSteel(double shade01, int x, int y) noexcept {
  const double s = clamp01(shade01) * 6.0;
  const int lo = std::clamp(static_cast<int>(std::floor(s)), 0, 6);
  const int hi = std::min(6, lo + 1);
  const double frac = s - static_cast<double>(lo);
  return (frac > bayerAt(x, y)) ? kSteelRamp[hi] : kSteelRamp[lo];
}

struct Vec3 {
  double x, y, z;
};

inline Vec3 normalize3(Vec3 v) noexcept {
  const double len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  if (len <= 1e-12) return {0.0, 0.0, 1.0};
  const double inv = 1.0 / len;
  return {v.x * inv, v.y * inv, v.z * inv};
}

inline double dot3(Vec3 a, Vec3 b) noexcept {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

// ============================================================================
// Crisp Zero-Aliasing 5x7 Industrial Pixel Font (ASCII 32..126 + Polish UTF-8)
// Each glyph has 7 rows, bit 4 (0x10) = leftmost pixel, bit 0 (0x01) = rightmost.
// ============================================================================
using Glyph5x7 = std::array<uint8_t, 7>;

static constexpr Glyph5x7 kAscii5x7[95] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, // '!'
    {0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00}, // '"'
    {0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00}, // '#'
    {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}, // '$'
    {0x18,0x19,0x02,0x04,0x08,0x13,0x03}, // '%'
    {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}, // '&'
    {0x04,0x04,0x08,0x00,0x00,0x00,0x00}, // '''
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02}, // '('
    {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, // ')'
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}, // '*'
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, // '+'
    {0x00,0x00,0x00,0x00,0x04,0x04,0x08}, // ','
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, // '-'
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, // '.'
    {0x01,0x02,0x02,0x04,0x08,0x08,0x10}, // '/'
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // '0'
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // '1'
    {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, // '2'
    {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}, // '3'
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // '4'
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // '5'
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // '6'
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // '7'
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // '8'
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // '9'
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, // ':'
    {0x00,0x04,0x04,0x00,0x04,0x04,0x08}, // ';'
    {0x02,0x04,0x08,0x10,0x08,0x04,0x02}, // '<'
    {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}, // '='
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, // '>'
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, // '?'
    {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}, // '@'
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'A'
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // 'B'
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // 'C'
    {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, // 'D'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // 'E'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // 'F'
    {0x0E,0x11,0x10,0x13,0x11,0x11,0x0F}, // 'G'
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'H'
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // 'I'
    {0x07,0x02,0x02,0x02,0x12,0x12,0x0C}, // 'J'
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // 'K'
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // 'L'
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // 'M'
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, // 'N'
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'O'
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // 'P'
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // 'Q'
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // 'R'
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // 'S'
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // 'T'
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'U'
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // 'V'
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, // 'W'
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // 'X'
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // 'Y'
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // 'Z'
    {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}, // '['
    {0x10,0x08,0x08,0x04,0x02,0x02,0x01}, // '\'
    {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}, // ']'
    {0x04,0x0A,0x11,0x00,0x00,0x00,0x00}, // '^'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}, // '_'
    {0x08,0x04,0x02,0x00,0x00,0x00,0x00}, // '`'
    {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F}, // 'a'
    {0x10,0x10,0x1E,0x11,0x11,0x11,0x1E}, // 'b'
    {0x00,0x00,0x0E,0x10,0x10,0x10,0x0E}, // 'c'
    {0x01,0x01,0x0F,0x11,0x11,0x11,0x0F}, // 'd'
    {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E}, // 'e'
    {0x06,0x08,0x1C,0x08,0x08,0x08,0x08}, // 'f'
    {0x00,0x00,0x0F,0x11,0x0F,0x01,0x0E}, // 'g'
    {0x10,0x10,0x1E,0x11,0x11,0x11,0x11}, // 'h'
    {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E}, // 'i'
    {0x02,0x00,0x06,0x02,0x02,0x12,0x0C}, // 'j'
    {0x10,0x10,0x12,0x14,0x18,0x14,0x12}, // 'k'
    {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E}, // 'l'
    {0x00,0x00,0x1A,0x15,0x15,0x11,0x11}, // 'm'
    {0x00,0x00,0x1E,0x11,0x11,0x11,0x11}, // 'n'
    {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E}, // 'o'
    {0x00,0x00,0x1E,0x11,0x1E,0x10,0x10}, // 'p'
    {0x00,0x00,0x0F,0x11,0x0F,0x01,0x01}, // 'q'
    {0x00,0x00,0x16,0x19,0x10,0x10,0x10}, // 'r'
    {0x00,0x00,0x0F,0x10,0x0E,0x01,0x1E}, // 's'
    {0x08,0x08,0x1C,0x08,0x08,0x09,0x06}, // 't'
    {0x00,0x00,0x11,0x11,0x11,0x13,0x0D}, // 'u'
    {0x00,0x00,0x11,0x11,0x11,0x0A,0x04}, // 'v'
    {0x00,0x00,0x11,0x11,0x15,0x15,0x0A}, // 'w'
    {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}, // 'x'
    {0x00,0x00,0x11,0x11,0x0F,0x01,0x0E}, // 'y'
    {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F}, // 'z'
    {0x06,0x04,0x04,0x08,0x04,0x04,0x06}, // '{'
    {0x04,0x04,0x04,0x04,0x04,0x04,0x04}, // '|'
    {0x0C,0x04,0x04,0x02,0x04,0x04,0x0C}, // '}'
    {0x00,0x08,0x15,0x02,0x00,0x00,0x00}, // '~'
};

// Decode one UTF-8 codepoint and advance index.
uint32_t nextUtf8(const std::string& s, size_t& i) noexcept {
  const unsigned char c0 = static_cast<unsigned char>(s[i]);
  if (c0 < 0x80u) {
    ++i;
    return c0;
  }
  if ((c0 & 0xE0u) == 0xC0u && i + 1 < s.size()) {
    uint32_t cp = ((c0 & 0x1Fu) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3Fu);
    i += 2;
    return cp;
  }
  if ((c0 & 0xF0u) == 0xE0u && i + 2 < s.size()) {
    uint32_t cp = ((c0 & 0x0Fu) << 12) |
                  ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 6) |
                  (static_cast<unsigned char>(s[i + 2]) & 0x3Fu);
    i += 3;
    return cp;
  }
  if ((c0 & 0xF8u) == 0xF0u && i + 3 < s.size()) {
    uint32_t cp = ((c0 & 0x07u) << 18) |
                  ((static_cast<unsigned char>(s[i + 1]) & 0x3Fu) << 12) |
                  ((static_cast<unsigned char>(s[i + 2]) & 0x3Fu) << 6) |
                  (static_cast<unsigned char>(s[i + 3]) & 0x3Fu);
    i += 4;
    return cp;
  }
  ++i;
  return '?';
}

struct ResolvedGlyph {
  Glyph5x7 rows{};
  uint8_t topMark = 0; // 1 = acute (´), 2 = dot (˙)
  uint8_t botMark = 0; // 1 = ogonek (˛)
  bool slashL = false; // Polish Ł/ł stroke
};

ResolvedGlyph resolvePixelGlyph(uint32_t cp) noexcept {
  ResolvedGlyph out{};
  if (cp >= 32u && cp <= 126u) {
    out.rows = kAscii5x7[cp - 32u];
    return out;
  }
  // Polish diacritics & common audio/UI Unicode symbols
  switch (cp) {
    case 0x0104u: out.rows = kAscii5x7['A' - 32]; out.botMark = 1; return out; // Ą
    case 0x0105u: out.rows = kAscii5x7['a' - 32]; out.botMark = 1; return out; // ą
    case 0x0106u: out.rows = kAscii5x7['C' - 32]; out.topMark = 1; return out; // Ć
    case 0x0107u: out.rows = kAscii5x7['c' - 32]; out.topMark = 1; return out; // ć
    case 0x0118u: out.rows = kAscii5x7['E' - 32]; out.botMark = 1; return out; // Ę
    case 0x0119u: out.rows = kAscii5x7['e' - 32]; out.botMark = 1; return out; // ę
    case 0x0141u: out.rows = kAscii5x7['L' - 32]; out.slashL = true; return out; // Ł
    case 0x0142u: out.rows = kAscii5x7['l' - 32]; out.slashL = true; return out; // ł
    case 0x0143u: out.rows = kAscii5x7['N' - 32]; out.topMark = 1; return out; // Ń
    case 0x0144u: out.rows = kAscii5x7['n' - 32]; out.topMark = 1; return out; // ń
    case 0x00D3u: out.rows = kAscii5x7['O' - 32]; out.topMark = 1; return out; // Ó
    case 0x00F3u: out.rows = kAscii5x7['o' - 32]; out.topMark = 1; return out; // ó
    case 0x015Au: out.rows = kAscii5x7['S' - 32]; out.topMark = 1; return out; // Ś
    case 0x015Bu: out.rows = kAscii5x7['s' - 32]; out.topMark = 1; return out; // ś
    case 0x0179u: out.rows = kAscii5x7['Z' - 32]; out.topMark = 1; return out; // Ź
    case 0x017Au: out.rows = kAscii5x7['z' - 32]; out.topMark = 1; return out; // ź
    case 0x017Bu: out.rows = kAscii5x7['Z' - 32]; out.topMark = 2; return out; // Ż
    case 0x017Cu: out.rows = kAscii5x7['z' - 32]; out.topMark = 2; return out; // ż
    case 0x00A0u: out.rows = kAscii5x7[0]; return out;                            // NBSP
    case 0x00B7u: out.rows = {0x00,0x00,0x00,0x04,0x00,0x00,0x00}; return out; // ·
    case 0x2022u: out.rows = {0x00,0x00,0x0E,0x0E,0x0E,0x00,0x00}; return out; // •
    case 0x2026u: out.rows = {0x00,0x00,0x00,0x00,0x00,0x15,0x00}; return out; // …
    case 0x00B1u: out.rows = {0x04,0x04,0x1F,0x04,0x04,0x00,0x1F}; return out; // ±
    case 0x00D7u:
    case 0x2715u: out.rows = {0x00,0x11,0x0A,0x04,0x0A,0x11,0x00}; return out; // × / ✕
    case 0x00B5u: // µ
    case 0x03BCu: out.rows = {0x00,0x00,0x11,0x11,0x1E,0x10,0x10}; return out; // μ
    case 0x0394u: out.rows = {0x04,0x0A,0x0A,0x11,0x11,0x1F,0x00}; return out; // Δ
    case 0x00B0u: out.rows = {0x06,0x09,0x06,0x00,0x00,0x00,0x00}; return out; // °
    case 0x2010u:
    case 0x2011u:
    case 0x2013u: // –
    case 0x2014u: // —
    case 0x2212u: out.rows = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return out; // − (mathematical minus)
    case 0x2018u:
    case 0x2019u: out.rows = kAscii5x7['\'' - 32]; return out;                  // ‘ ’
    case 0x201Cu:
    case 0x201Du: out.rows = kAscii5x7['"' - 32]; return out;                   // “ ”
    case 0x2192u: out.rows = {0x00,0x04,0x02,0x1F,0x02,0x04,0x00}; return out; // →
    case 0x2190u: out.rows = {0x00,0x04,0x08,0x1F,0x08,0x04,0x00}; return out; // ←
    case 0x2191u: out.rows = {0x04,0x0E,0x15,0x04,0x04,0x04,0x00}; return out; // ↑
    case 0x2193u: out.rows = {0x04,0x04,0x04,0x15,0x0E,0x04,0x00}; return out; // ↓
    case 0x2194u:
    case 0x21C4u: out.rows = {0x00,0x0A,0x1F,0x0A,0x00,0x00,0x00}; return out; // ↔ / ⇄
    case 0x221Eu: out.rows = {0x00,0x0A,0x15,0x15,0x0A,0x00,0x00}; return out; // ∞
    case 0x223Fu: out.rows = {0x00,0x0C,0x12,0x04,0x09,0x06,0x00}; return out; // ∿
    case 0x25A0u: out.rows = {0x00,0x1F,0x1F,0x1F,0x1F,0x1F,0x00}; return out; // ■
    case 0x25B3u: out.rows = {0x04,0x0A,0x0A,0x11,0x11,0x1F,0x00}; return out; // △
    case 0x25CFu: out.rows = {0x00,0x0E,0x1F,0x1F,0x1F,0x0E,0x00}; return out; // ●
    case 0x266Fu: out.rows = kAscii5x7['#' - 32]; return out;                  // ♯
    case 0x266Du: out.rows = kAscii5x7['b' - 32]; return out;                  // ♭
    default: out.rows = kAscii5x7['?' - 32]; return out;
  }
}

void drawSingleGlyph(BLContext& ctx, const ResolvedGlyph& g, double ox, double oy, int s) {
  const double sd = static_cast<double>(s);
  for (int row = 0; row < 7; ++row) {
    const uint8_t bits = g.rows[static_cast<size_t>(row)];
    if (bits == 0) continue;
    for (int colI = 0; colI < 5; ++colI) {
      if (bits & (0x10u >> colI)) {
        ctx.fill_rect(ox + colI * sd, oy + row * sd, sd, sd);
      }
    }
  }
  if (g.topMark == 1) {
    ctx.fill_rect(ox + 3.0 * sd, oy - 2.0 * sd, sd, sd);
    ctx.fill_rect(ox + 2.0 * sd, oy - 1.0 * sd, sd, sd);
  } else if (g.topMark == 2) {
    ctx.fill_rect(ox + 2.0 * sd, oy - 2.0 * sd, sd, sd);
  }
  if (g.botMark == 1) {
    ctx.fill_rect(ox + 3.0 * sd, oy + 7.0 * sd, sd, sd);
    ctx.fill_rect(ox + 4.0 * sd, oy + 7.0 * sd, sd, sd);
  }
  if (g.slashL) {
    ctx.fill_rect(ox + 0.0 * sd, oy + 4.0 * sd, sd, sd);
    ctx.fill_rect(ox + 1.0 * sd, oy + 3.0 * sd, sd, sd);
    ctx.fill_rect(ox + 2.0 * sd, oy + 2.0 * sd, sd, sd);
  }
}

// ============================================================================
// Uniform 5x10 MS-DOS / BIOS Bitmap Font (Rawbit only)
// Rows 0..7 = cap height / baseline (8px), rows 8..9 = descenders (2px).
// Fixed 1:1 square pixels, uniform 1px stroke, 6px horizontal advance.
// ============================================================================
using Glyph5x10 = std::array<uint8_t, 10>;

static constexpr Glyph5x10 kBios5x10[95] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
    {0x04,0x04,0x04,0x04,0x04,0x00,0x00,0x04,0x00,0x00}, // '!'
    {0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '"'
    {0x0A,0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x0A,0x00,0x00}, // '#'
    {0x04,0x0F,0x14,0x14,0x0E,0x05,0x05,0x1E,0x04,0x00}, // '$'
    {0x18,0x19,0x02,0x04,0x04,0x08,0x13,0x03,0x00,0x00}, // '%'
    {0x0C,0x12,0x12,0x0C,0x15,0x12,0x12,0x0D,0x00,0x00}, // '&'
    {0x04,0x04,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '''
    {0x02,0x04,0x08,0x08,0x08,0x08,0x04,0x02,0x00,0x00}, // '('
    {0x08,0x04,0x02,0x02,0x02,0x02,0x04,0x08,0x00,0x00}, // ')'
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00,0x00,0x00,0x00}, // '*'
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00,0x00,0x00,0x00}, // '+'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x04,0x08,0x00}, // ','
    {0x00,0x00,0x00,0x00,0x1F,0x00,0x00,0x00,0x00,0x00}, // '-'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x0C,0x0C,0x00,0x00}, // '.'
    {0x01,0x01,0x02,0x04,0x04,0x08,0x10,0x10,0x00,0x00}, // '/'
    {0x0E,0x11,0x13,0x15,0x15,0x19,0x11,0x0E,0x00,0x00}, // '0'
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x04,0x0E,0x00,0x00}, // '1'
    {0x0E,0x11,0x01,0x02,0x04,0x08,0x10,0x1F,0x00,0x00}, // '2'
    {0x0E,0x11,0x01,0x06,0x01,0x01,0x11,0x0E,0x00,0x00}, // '3'
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02,0x02,0x00,0x00}, // '4'
    {0x1F,0x10,0x10,0x1E,0x01,0x01,0x11,0x0E,0x00,0x00}, // '5'
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x11,0x0E,0x00,0x00}, // '6'
    {0x1F,0x01,0x02,0x02,0x04,0x04,0x08,0x08,0x00,0x00}, // '7'
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x11,0x0E,0x00,0x00}, // '8'
    {0x0E,0x11,0x11,0x11,0x0F,0x01,0x02,0x0C,0x00,0x00}, // '9'
    {0x00,0x0C,0x0C,0x00,0x00,0x0C,0x0C,0x00,0x00,0x00}, // ':'
    {0x00,0x04,0x04,0x00,0x00,0x04,0x04,0x08,0x00,0x00}, // ';'
    {0x02,0x04,0x08,0x10,0x08,0x04,0x02,0x00,0x00,0x00}, // '<'
    {0x00,0x00,0x1F,0x00,0x00,0x1F,0x00,0x00,0x00,0x00}, // '='
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08,0x00,0x00,0x00}, // '>'
    {0x0E,0x11,0x01,0x02,0x04,0x04,0x00,0x04,0x00,0x00}, // '?'
    {0x0E,0x11,0x17,0x15,0x17,0x10,0x11,0x0E,0x00,0x00}, // '@'
    {0x0E,0x11,0x11,0x11,0x1F,0x11,0x11,0x11,0x00,0x00}, // 'A'
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x11,0x1E,0x00,0x00}, // 'B'
    {0x0E,0x11,0x10,0x10,0x10,0x10,0x11,0x0E,0x00,0x00}, // 'C'
    {0x1C,0x12,0x11,0x11,0x11,0x11,0x12,0x1C,0x00,0x00}, // 'D'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10,0x1F,0x00,0x00}, // 'E'
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10,0x10,0x00,0x00}, // 'F'
    {0x0E,0x11,0x10,0x10,0x13,0x11,0x11,0x0F,0x00,0x00}, // 'G'
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11,0x11,0x00,0x00}, // 'H'
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x04,0x0E,0x00,0x00}, // 'I'
    {0x07,0x02,0x02,0x02,0x02,0x12,0x12,0x0C,0x00,0x00}, // 'J'
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11,0x11,0x00,0x00}, // 'K'
    {0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x1F,0x00,0x00}, // 'L'
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11,0x11,0x00,0x00}, // 'M'
    {0x11,0x19,0x19,0x15,0x13,0x13,0x11,0x11,0x00,0x00}, // 'N'
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x11,0x0E,0x00,0x00}, // 'O'
    {0x1E,0x11,0x11,0x11,0x1E,0x10,0x10,0x10,0x00,0x00}, // 'P'
    {0x0E,0x11,0x11,0x11,0x11,0x15,0x12,0x0D,0x00,0x00}, // 'Q'
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11,0x11,0x00,0x00}, // 'R'
    {0x0E,0x11,0x10,0x0E,0x01,0x01,0x11,0x0E,0x00,0x00}, // 'S'
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04,0x04,0x00,0x00}, // 'T'
    {0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x0E,0x00,0x00}, // 'U'
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x0A,0x04,0x00,0x00}, // 'V'
    {0x11,0x11,0x11,0x11,0x15,0x15,0x1B,0x11,0x00,0x00}, // 'W'
    {0x11,0x11,0x0A,0x04,0x04,0x0A,0x11,0x11,0x00,0x00}, // 'X'
    {0x11,0x11,0x11,0x0A,0x04,0x04,0x04,0x04,0x00,0x00}, // 'Y'
    {0x1F,0x01,0x02,0x04,0x04,0x08,0x10,0x1F,0x00,0x00}, // 'Z'
    {0x0E,0x08,0x08,0x08,0x08,0x08,0x08,0x0E,0x00,0x00}, // '['
    {0x10,0x10,0x08,0x04,0x04,0x02,0x01,0x01,0x00,0x00}, // '\'
    {0x0E,0x02,0x02,0x02,0x02,0x02,0x02,0x0E,0x00,0x00}, // ']'
    {0x04,0x0A,0x11,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '^'
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x1F,0x00,0x00}, // '_'
    {0x08,0x04,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // '`'
    {0x00,0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F,0x00,0x00}, // 'a'
    {0x10,0x10,0x10,0x1E,0x11,0x11,0x11,0x1E,0x00,0x00}, // 'b'
    {0x00,0x00,0x00,0x0E,0x10,0x10,0x10,0x0E,0x00,0x00}, // 'c'
    {0x01,0x01,0x01,0x0F,0x11,0x11,0x11,0x0F,0x00,0x00}, // 'd'
    {0x00,0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E,0x00,0x00}, // 'e'
    {0x06,0x08,0x08,0x1C,0x08,0x08,0x08,0x08,0x00,0x00}, // 'f'
    {0x00,0x00,0x00,0x0F,0x11,0x11,0x0F,0x01,0x01,0x0E}, // 'g'
    {0x10,0x10,0x10,0x1E,0x11,0x11,0x11,0x11,0x00,0x00}, // 'h'
    {0x04,0x00,0x00,0x0C,0x04,0x04,0x04,0x0E,0x00,0x00}, // 'i'
    {0x02,0x00,0x00,0x06,0x02,0x02,0x02,0x02,0x12,0x0C}, // 'j'
    {0x10,0x10,0x10,0x12,0x14,0x18,0x14,0x12,0x00,0x00}, // 'k'
    {0x0C,0x04,0x04,0x04,0x04,0x04,0x04,0x0E,0x00,0x00}, // 'l'
    {0x00,0x00,0x00,0x1A,0x15,0x15,0x11,0x11,0x00,0x00}, // 'm'
    {0x00,0x00,0x00,0x1E,0x11,0x11,0x11,0x11,0x00,0x00}, // 'n'
    {0x00,0x00,0x00,0x0E,0x11,0x11,0x11,0x0E,0x00,0x00}, // 'o'
    {0x00,0x00,0x00,0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // 'p'
    {0x00,0x00,0x00,0x0F,0x11,0x11,0x0F,0x01,0x01,0x01}, // 'q'
    {0x00,0x00,0x00,0x16,0x19,0x10,0x10,0x10,0x00,0x00}, // 'r'
    {0x00,0x00,0x00,0x0F,0x10,0x0E,0x01,0x1E,0x00,0x00}, // 's'
    {0x08,0x08,0x08,0x1C,0x08,0x08,0x09,0x06,0x00,0x00}, // 't'
    {0x00,0x00,0x00,0x11,0x11,0x11,0x13,0x0D,0x00,0x00}, // 'u'
    {0x00,0x00,0x00,0x11,0x11,0x11,0x0A,0x04,0x00,0x00}, // 'v'
    {0x00,0x00,0x00,0x11,0x11,0x15,0x15,0x0A,0x00,0x00}, // 'w'
    {0x00,0x00,0x00,0x11,0x0A,0x04,0x0A,0x11,0x00,0x00}, // 'x'
    {0x00,0x00,0x00,0x11,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 'y'
    {0x00,0x00,0x00,0x1F,0x02,0x04,0x08,0x1F,0x00,0x00}, // 'z'
    {0x06,0x04,0x04,0x08,0x08,0x04,0x04,0x06,0x00,0x00}, // '{'
    {0x04,0x04,0x04,0x04,0x04,0x04,0x04,0x04,0x00,0x00}, // '|'
    {0x0C,0x04,0x04,0x02,0x02,0x04,0x04,0x0C,0x00,0x00}, // '}'
    {0x00,0x08,0x15,0x02,0x00,0x00,0x00,0x00,0x00,0x00}, // '~'
};

struct ResolvedBiosGlyph {
  Glyph5x10 rows{};
  uint8_t topMark = 0; // 1 = upper acute, 2 = lower acute (rows 0..1), 3 = upper dot, 4 = lower dot (row 1)
  uint8_t botMark = 0; // 1 = ogonek (rows 8..9)
  bool slashL = false; // Polish Ł/ł stroke
};

ResolvedBiosGlyph resolveBiosGlyph(uint32_t cp) noexcept {
  ResolvedBiosGlyph out{};
  if (cp >= 32u && cp <= 126u) {
    out.rows = kBios5x10[cp - 32u];
    return out;
  }
  switch (cp) {
    case 0x0104u: out.rows = kBios5x10['A' - 32]; out.botMark = 1; return out; // Ą
    case 0x0105u: out.rows = kBios5x10['a' - 32]; out.botMark = 1; return out; // ą
    case 0x0106u: out.rows = kBios5x10['C' - 32]; out.topMark = 1; return out; // Ć
    case 0x0107u: out.rows = kBios5x10['c' - 32]; out.topMark = 2; return out; // ć
    case 0x0118u: out.rows = kBios5x10['E' - 32]; out.botMark = 1; return out; // Ę
    case 0x0119u: out.rows = kBios5x10['e' - 32]; out.botMark = 1; return out; // ę
    case 0x0141u: out.rows = kBios5x10['L' - 32]; out.slashL = true; return out; // Ł
    case 0x0142u: out.rows = kBios5x10['l' - 32]; out.slashL = true; return out; // ł
    case 0x0143u: out.rows = kBios5x10['N' - 32]; out.topMark = 1; return out; // Ń
    case 0x0144u: out.rows = kBios5x10['n' - 32]; out.topMark = 2; return out; // ń
    case 0x00D3u: out.rows = kBios5x10['O' - 32]; out.topMark = 1; return out; // Ó
    case 0x00F3u: out.rows = kBios5x10['o' - 32]; out.topMark = 2; return out; // ó
    case 0x015Au: out.rows = kBios5x10['S' - 32]; out.topMark = 1; return out; // Ś
    case 0x015Bu: out.rows = kBios5x10['s' - 32]; out.topMark = 2; return out; // ś
    case 0x0179u: out.rows = kBios5x10['Z' - 32]; out.topMark = 1; return out; // Ź
    case 0x017Au: out.rows = kBios5x10['z' - 32]; out.topMark = 2; return out; // ź
    case 0x017Bu: out.rows = kBios5x10['Z' - 32]; out.topMark = 3; return out; // Ż
    case 0x017Cu: out.rows = kBios5x10['z' - 32]; out.topMark = 4; return out; // ż
    case 0x00A0u: out.rows = kBios5x10[0]; return out;                                         // NBSP
    case 0x00B7u: out.rows = {0x00,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00}; return out; // ·
    case 0x2022u: out.rows = {0x00,0x00,0x0E,0x0E,0x0E,0x00,0x00,0x00,0x00,0x00}; return out; // •
    case 0x2026u: out.rows = {0x00,0x00,0x00,0x00,0x00,0x00,0x15,0x00,0x00,0x00}; return out; // …
    case 0x00B1u: out.rows = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00,0x1F,0x00,0x00}; return out; // ±
    case 0x00D7u:
    case 0x2715u: out.rows = {0x00,0x11,0x0A,0x04,0x04,0x0A,0x11,0x00,0x00,0x00}; return out; // × / ✕
    case 0x00B5u:
    case 0x03BCu: out.rows = {0x00,0x00,0x00,0x11,0x11,0x11,0x1E,0x10,0x10,0x10}; return out; // µ / μ
    case 0x0394u: out.rows = {0x04,0x04,0x0A,0x0A,0x11,0x11,0x1F,0x00,0x00,0x00}; return out; // Δ
    case 0x00B0u: out.rows = {0x06,0x09,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x00}; return out; // °
    case 0x2010u:
    case 0x2011u:
    case 0x2013u:
    case 0x2014u:
    case 0x2212u: out.rows = {0x00,0x00,0x00,0x00,0x1F,0x00,0x00,0x00,0x00,0x00}; return out; // − / – / —
    case 0x2018u:
    case 0x2019u: out.rows = kBios5x10['\'' - 32]; return out;                                // ‘ ’
    case 0x201Cu:
    case 0x201Du: out.rows = kBios5x10['"' - 32]; return out;                                 // “ ”
    case 0x2192u: out.rows = {0x00,0x00,0x04,0x02,0x1F,0x02,0x04,0x00,0x00,0x00}; return out; // →
    case 0x2190u: out.rows = {0x00,0x00,0x04,0x08,0x1F,0x08,0x04,0x00,0x00,0x00}; return out; // ←
    case 0x2191u: out.rows = {0x04,0x0E,0x15,0x04,0x04,0x04,0x04,0x00,0x00,0x00}; return out; // ↑
    case 0x2193u: out.rows = {0x00,0x04,0x04,0x04,0x04,0x15,0x0E,0x04,0x00,0x00}; return out; // ↓
    case 0x2194u:
    case 0x21C4u: out.rows = {0x00,0x00,0x0A,0x1F,0x0A,0x00,0x00,0x00,0x00,0x00}; return out; // ↔ / ⇄
    case 0x221Eu: out.rows = {0x00,0x00,0x0A,0x15,0x15,0x0A,0x00,0x00,0x00,0x00}; return out; // ∞
    case 0x223Fu: out.rows = {0x00,0x00,0x0C,0x12,0x04,0x09,0x06,0x00,0x00,0x00}; return out; // ∿
    case 0x25A0u: out.rows = {0x00,0x1F,0x1F,0x1F,0x1F,0x1F,0x00,0x00,0x00,0x00}; return out; // ■
    case 0x25B3u: out.rows = {0x04,0x04,0x0A,0x0A,0x11,0x11,0x1F,0x00,0x00,0x00}; return out; // △
    case 0x25CFu: out.rows = {0x00,0x0E,0x1F,0x1F,0x1F,0x0E,0x00,0x00,0x00,0x00}; return out; // ●
    case 0x266Fu: out.rows = kBios5x10['#' - 32]; return out;                                 // ♯
    case 0x266Du: out.rows = kBios5x10['b' - 32]; return out;                                 // ♭
    default: out.rows = kBios5x10['?' - 32]; return out;
  }
}

void drawBiosGlyph(BLContext& ctx, const ResolvedBiosGlyph& g, double ox, double oy) {
  for (int row = 0; row < 10; ++row) {
    const uint8_t bits = g.rows[static_cast<size_t>(row)];
    if (bits == 0) continue;
    int colI = 0;
    while (colI < 5) {
      if ((bits & (0x10u >> colI)) == 0) {
        ++colI;
        continue;
      }
      int run = 1;
      while (colI + run < 5 && (bits & (0x10u >> (colI + run))) != 0) ++run;
      ctx.fill_rect(ox + colI, oy + row, run, 1.0);
      colI += run;
    }
  }
  if (g.topMark == 1) {
    ctx.fill_rect(ox + 3.0, oy - 2.0, 1.0, 1.0);
    ctx.fill_rect(ox + 2.0, oy - 1.0, 1.0, 1.0);
  } else if (g.topMark == 2) {
    ctx.fill_rect(ox + 3.0, oy + 0.0, 1.0, 1.0);
    ctx.fill_rect(ox + 2.0, oy + 1.0, 1.0, 1.0);
  } else if (g.topMark == 3) {
    ctx.fill_rect(ox + 2.0, oy - 2.0, 1.0, 1.0);
  } else if (g.topMark == 4) {
    ctx.fill_rect(ox + 2.0, oy + 1.0, 1.0, 1.0);
  }
  if (g.botMark == 1) {
    ctx.fill_rect(ox + 3.0, oy + 8.0, 1.0, 1.0);
    ctx.fill_rect(ox + 4.0, oy + 9.0, 1.0, 1.0);
  }
  if (g.slashL) {
    ctx.fill_rect(ox + 0.0, oy + 5.0, 1.0, 1.0);
    ctx.fill_rect(ox + 1.0, oy + 4.0, 1.0, 1.0);
    ctx.fill_rect(ox + 2.0, oy + 3.0, 1.0, 1.0);
  }
}

} // namespace

// ============================================================================
// Industrial Enamel Color Ramp Generator
// ============================================================================

EnamelRamp makeIndustrialEnamelRamp(uint32_t sourceArgb) noexcept {
  const double sr = static_cast<double>((sourceArgb >> 16) & 0xFFu) / 255.0;
  const double sg = static_cast<double>((sourceArgb >> 8) & 0xFFu) / 255.0;
  const double sb = static_cast<double>(sourceArgb & 0xFFu) / 255.0;
  const double lum = 0.299 * sr + 0.587 * sg + 0.114 * sb;

  // Gently harmonize neon saturation toward painted factory enamel while keeping unmistakable instrument hue!
  const double desat = 0.18;
  const double er = clamp01(sr * (1.0 - desat) + lum * desat * 0.92 + 0.02);
  const double eg = clamp01(sg * (1.0 - desat) + lum * desat * 0.90 + 0.015);
  const double eb = clamp01(sb * (1.0 - desat) + lum * desat * 0.86 + 0.01);

  EnamelRamp ramp{};
  ramp.hi = packRgb(clamp01(er * 1.24 + 0.10), clamp01(eg * 1.22 + 0.09), clamp01(eb * 1.18 + 0.07));
  ramp.base = packRgb(clamp01(er * 0.86), clamp01(eg * 0.85), clamp01(eb * 0.84));
  ramp.mid = packRgb(clamp01(er * 0.58), clamp01(eg * 0.56), clamp01(eb * 0.55));
  ramp.dark = packRgb(clamp01(er * 0.28 + 0.03), clamp01(eg * 0.27 + 0.03), clamp01(eb * 0.26 + 0.03));
  ramp.led = packRgb(clamp01(sr * 0.82 + 0.26), clamp01(sg * 0.82 + 0.24), clamp01(sb * 0.78 + 0.20));

  if (ForgeNewScope::active) {
    const double k = 0.87 / std::max(0.05, std::max({er, eg, eb}));
    const double r = clamp01(er * k), g = clamp01(eg * k), b = clamp01(eb * k);
    ramp.hi = packRgb(clamp01(r * 0.6 + 0.4), clamp01(g * 0.6 + 0.4), clamp01(b * 0.6 + 0.4));
    ramp.base = packRgb(r, g, b);
    ramp.mid = packRgb(r * 0.80, g * 0.80, b * 0.80);
    ramp.inkOnBase = (0.299 * r + 0.587 * g + 0.114 * b > 0.48) ? 0xFF0B0D10u : 0xFFFFFFFFu;
    return ramp;
  }

  const double baseLum = 0.299 * (er * 0.86) + 0.587 * (eg * 0.85) + 0.114 * (eb * 0.84);
  ramp.inkOnBase = (baseLum > 0.44) ? 0xFF0E1013u : 0xFFF2EFE6u;
  return ramp;
}

// ============================================================================
// Scoped Hardpixel Bitmap Font Mode
// ============================================================================

ScopedHardpixelFontMode::ScopedHardpixelFontMode(bool enabled, bool bios) noexcept
    : prev_(g_hardpixelFontMode), prevBios_(g_biosBitmap) {
  g_biosBitmap = bios;
  g_hardpixelFontMode = enabled;
}

ScopedHardpixelFontMode::~ScopedHardpixelFontMode() noexcept {
  g_hardpixelFontMode = prev_;
  g_biosBitmap = prevBios_;
}

bool isBiosBitmapActive() noexcept { return g_biosBitmap; }

bool isHardpixelFontModeActive() noexcept {
  return g_hardpixelFontMode;
}

int hardpixelFontScaleForSize(float logicalSize) noexcept {
  if (g_biosBitmap) return 1;
  return (logicalSize >= 13.5f) ? 2 : 1;
}

double measureHardpixelText(float logicalSize, const std::string& text) noexcept {
  if (text.empty()) return 0.0;
  const int s = hardpixelFontScaleForSize(logicalSize);
  size_t count = 0;
  for (size_t i = 0; i < text.size();) {
    (void)nextUtf8(text, i);
    ++count;
  }
  if (count == 0) return 0.0;
  return static_cast<double>(count * 6u - 1u) * static_cast<double>(s);
}

void drawHardpixelText(BLContext& ctx,
                       float logicalSize,
                       const std::string& text,
                       double x,
                       double y,
                       double maxW,
                       uint32_t argb,
                       int alignMode) {
  if (text.empty()) return;
  int s = hardpixelFontScaleForSize(logicalSize);

  std::vector<uint32_t> cps;
  cps.reserve(text.size());
  for (size_t i = 0; i < text.size();) {
    cps.push_back(nextUtf8(text, i));
  }
  if (cps.empty()) return;

  // If 2x pixel font would overflow a tight maxW box (e.g. VIBEVOLT top-bar logo),
  // step cleanly down to crisp 1x pixel font instead of clipping/overlapping!
  if (s == 2 && maxW > 4.0) {
    const double w2x = static_cast<double>(cps.size() * 6u - 1u) * 2.0;
    if (w2x > maxW) {
      s = 1;
    }
  }
  const int stepX = 6 * s;

  if (maxW > 4.0) {
    const int maxChars = std::max(1, static_cast<int>(std::floor((maxW + s) / static_cast<double>(stepX))));
    if (static_cast<int>(cps.size()) > maxChars) {
      if (maxChars >= 2) {
        cps.resize(static_cast<size_t>(maxChars - 1));
        cps.push_back(0x2026u); // …
      } else {
        cps.resize(1);
      }
    }
  }
  if (cps.empty()) return;

  const double totalW = static_cast<double>(cps.size() * 6u - 1u) * static_cast<double>(s);
  const double totalH = g_biosBitmap ? 8.0 : 7.0 * s;

  double ox = x;
  if (alignMode == 1) ox = x - totalW * 0.5;
  else if (alignMode == 2) ox = x - totalW;
  double oy = y - totalH * 0.5;

  // Snap strictly to integer pixel coordinates -> ZERO anti-aliasing blur!
  ox = std::floor(ox + 0.5);
  oy = std::floor(oy + 0.5);

  if (g_biosBitmap) {
    ctx.set_fill_style(col(argb));
    double cx = ox;
    for (uint32_t cp : cps) {
      drawBiosGlyph(ctx, resolveBiosGlyph(cp), cx, oy);
      cx += stepX;
    }
    return;
  }

  const uint32_t r = (argb >> 16) & 0xFFu;
  const uint32_t g = (argb >> 8) & 0xFFu;
  const uint32_t b = argb & 0xFFu;
  const double lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;

  // Crisp 1px hardware pixel drop shadow for bright inks on dark forged metal
  if (lum > 0.36 && ((argb >> 24) & 0xFFu) > 120u) {
    ctx.set_fill_style(col(0xCC07090Cu));
    double cx = ox + s;
    for (uint32_t cp : cps) {
      drawSingleGlyph(ctx, resolvePixelGlyph(cp), cx, oy + s, s);
      cx += stepX;
    }
  }

  ctx.set_fill_style(col(argb));
  double cx = ox;
  for (uint32_t cp : cps) {
    drawSingleGlyph(ctx, resolvePixelGlyph(cp), cx, oy, s);
    cx += stepX;
  }
}

void blitImageNearestCopy(const BLImage& src, BLImage& dst) noexcept {
  BLImageData sd{};
  BLImageData dd{};
  if (src.get_data(&sd) != BL_SUCCESS) return;
  if (dst.make_mutable(&dd) != BL_SUCCESS) return;
  const int sw = sd.size.w;
  const int sh = sd.size.h;
  const int dw = dd.size.w;
  const int dh = dd.size.h;
  if (sw <= 0 || sh <= 0 || dw <= 0 || dh <= 0) return;

  const auto* srcBase = static_cast<const uint8_t*>(sd.pixel_data);
  auto* dstBase = static_cast<uint8_t*>(dd.pixel_data);

  if (sw == dw && sh == dh) {
    for (int y = 0; y < dh; ++y) {
      const auto* srow = reinterpret_cast<const uint32_t*>(srcBase + static_cast<intptr_t>(y) * sd.stride);
      auto* drow = reinterpret_cast<uint32_t*>(dstBase + static_cast<intptr_t>(y) * dd.stride);
      std::copy(srow, srow + dw, drow);
    }
    return;
  }

  const uint64_t stepX = (static_cast<uint64_t>(sw) << 16) / static_cast<uint64_t>(dw);
  const uint64_t stepY = (static_cast<uint64_t>(sh) << 16) / static_cast<uint64_t>(dh);
  uint64_t accY = 0;
  for (int dy = 0; dy < dh; ++dy) {
    const int sy = std::min(sh - 1, static_cast<int>(accY >> 16));
    accY += stepY;
    const auto* srow = reinterpret_cast<const uint32_t*>(srcBase + static_cast<intptr_t>(sy) * sd.stride);
    auto* drow = reinterpret_cast<uint32_t*>(dstBase + static_cast<intptr_t>(dy) * dd.stride);
    uint64_t accX = 0;
    for (int dx = 0; dx < dw; ++dx) {
      const int sx = std::min(sw - 1, static_cast<int>(accX >> 16));
      accX += stepX;
      drow[dx] = srow[sx];
    }
  }
}

void HardpixelSpriteBank::blitNearest(BLContext& ctx,
                                      double x,
                                      double y,
                                      double w,
                                      double h,
                                      const BLImage& src,
                                      uint32_t spriteTag) const {
  if (src.is_empty() || w < 1.0 || h < 1.0) return;
  const int ix = static_cast<int>(std::floor(x + 0.5));
  const int iy = static_cast<int>(std::floor(y + 0.5));
  const int iw = std::max(1, static_cast<int>(std::floor(x + w + 0.5)) - ix);
  const int ih = std::max(1, static_cast<int>(std::floor(y + h + 0.5)) - iy);

  if (src.width() == iw && src.height() == ih) {
    ctx.blit_image(BLPointI(ix, iy), src);
    return;
  }

  const uint64_t key = (static_cast<uint64_t>(spriteTag) << 32) |
                       (static_cast<uint64_t>(iw & 0xFFFF) << 16) |
                       static_cast<uint64_t>(ih & 0xFFFF);
  auto it = nearestCache_.find(key);
  if (it == nearestCache_.end()) {
    if (nearestCache_.size() >= 256u) {
      nearestCache_.clear();
    }
    BLImage scaled;
    scaled.create(iw, ih, BL_FORMAT_PRGB32);
    blitImageNearestCopy(src, scaled);
    it = nearestCache_.emplace(key, std::move(scaled)).first;
  }
  ctx.blit_image(BLPointI(ix, iy), it->second);
}

// ============================================================================
// Integer-Snapped Hardpixel Geometric Primitives
// ============================================================================

void drawHardpixelRectBevel(BLContext& ctx,
                            double x,
                            double y,
                            double w,
                            double h,
                            uint32_t fillCol,
                            uint32_t topLeftBevel,
                            uint32_t botRightBevel,
                            uint32_t outerBorder,
                            bool chamferCorners) {
  const double sx = snapPx(x);
  const double sy = snapPx(y);
  const double sw = std::max(4.0, snapPx(x + w) - sx);
  const double sh = std::max(4.0, snapPx(y + h) - sy);

  // Fill body (with optional 2px stepped 45-deg industrial armor corner chamfers)
  ctx.set_fill_style(col(fillCol));
  if (chamferCorners && sw >= 10.0 && sh >= 10.0) {
    ctx.fill_rect(sx + 2.0, sy + 1.0, sw - 4.0, sh - 2.0);
    ctx.fill_rect(sx + 1.0, sy + 2.0, sw - 2.0, sh - 4.0);
  } else {
    ctx.fill_rect(sx + 1.0, sy + 1.0, sw - 2.0, sh - 2.0);
  }

  // Inner 1px crisp top-left highlight bevel (fixed upper-left industrial lamp)
  ctx.set_fill_style(col(topLeftBevel));
  if (chamferCorners && sw >= 10.0 && sh >= 10.0) {
    ctx.fill_rect(sx + 2.0, sy + 1.0, sw - 4.0, 1.0);
    ctx.fill_rect(sx + 1.0, sy + 2.0, 1.0, sh - 4.0);
  } else {
    ctx.fill_rect(sx + 1.0, sy + 1.0, sw - 2.0, 1.0);
    ctx.fill_rect(sx + 1.0, sy + 1.0, 1.0, sh - 2.0);
  }

  // Inner 1px deep bottom-right shadow bevel
  ctx.set_fill_style(col(botRightBevel));
  if (chamferCorners && sw >= 10.0 && sh >= 10.0) {
    ctx.fill_rect(sx + 2.0, sy + sh - 2.0, sw - 4.0, 1.0);
    ctx.fill_rect(sx + sw - 2.0, sy + 2.0, 1.0, sh - 4.0);
  } else {
    ctx.fill_rect(sx + 1.0, sy + sh - 2.0, sw - 2.0, 1.0);
    ctx.fill_rect(sx + sw - 2.0, sy + 1.0, 1.0, sh - 2.0);
  }

  // Outer 1px hard dark outline
  ctx.set_fill_style(col(outerBorder));
  if (chamferCorners && sw >= 10.0 && sh >= 10.0) {
    ctx.fill_rect(sx + 2.0, sy, sw - 4.0, 1.0);
    ctx.fill_rect(sx + 2.0, sy + sh - 1.0, sw - 4.0, 1.0);
    ctx.fill_rect(sx, sy + 2.0, 1.0, sh - 4.0);
    ctx.fill_rect(sx + sw - 1.0, sy + 2.0, 1.0, sh - 4.0);
    // 45-degree corner chamfer pixels
    ctx.fill_rect(sx + 1.0, sy + 1.0, 1.0, 1.0);
    ctx.fill_rect(sx + sw - 2.0, sy + 1.0, 1.0, 1.0);
    ctx.fill_rect(sx + 1.0, sy + sh - 2.0, 1.0, 1.0);
    ctx.fill_rect(sx + sw - 2.0, sy + sh - 2.0, 1.0, 1.0);
  } else {
    ctx.fill_rect(sx, sy, sw, 1.0);
    ctx.fill_rect(sx, sy + sh - 1.0, sw, 1.0);
    ctx.fill_rect(sx, sy, 1.0, sh);
    ctx.fill_rect(sx + sw - 1.0, sy, 1.0, sh);
  }
}

void drawHardpixelLine(BLContext& ctx,
                       double x0,
                       double y0,
                       double x1,
                       double y1,
                       uint32_t argb,
                       int thickness) {
  int ix0 = static_cast<int>(std::lround(x0));
  int iy0 = static_cast<int>(std::lround(y0));
  const int ix1 = static_cast<int>(std::lround(x1));
  const int iy1 = static_cast<int>(std::lround(y1));
  const int dx = std::abs(ix1 - ix0);
  const int sx = (ix0 < ix1) ? 1 : -1;
  const int dy = -std::abs(iy1 - iy0);
  const int sy = (iy0 < iy1) ? 1 : -1;
  int err = dx + dy;
  const double t = static_cast<double>(std::max(1, thickness));
  const double off = (thickness > 1) ? -std::floor(t * 0.5) : 0.0;
  ctx.set_fill_style(col(argb));
  while (true) {
    ctx.fill_rect(static_cast<double>(ix0) + off, static_cast<double>(iy0) + off, t, t);
    if (ix0 == ix1 && iy0 == iy1) break;
    const int e2 = 2 * err;
    if (e2 >= dy) { err += dy; ix0 += sx; }
    if (e2 <= dx) { err += dx; iy0 += sy; }
  }
}

void drawHardpixelRingArc(BLContext& ctx,
                          double cx,
                          double cy,
                          double rInner,
                          double rOuter,
                          double startA,
                          double sweepA,
                          uint32_t argb) {
  if (std::abs(sweepA) < 0.005 || rOuter <= rInner) return;
  const double twoPi = 2.0 * kPi;
  const double aSpan = std::min(twoPi, std::abs(sweepA));
  double aMin = (sweepA >= 0.0) ? startA : (startA + sweepA);
  aMin = std::fmod(aMin, twoPi);
  if (aMin < 0.0) aMin += twoPi;

  const double rIn2 = rInner * rInner;
  const double rOut2 = rOuter * rOuter;
  const int minX = static_cast<int>(std::floor(cx - rOuter)) - 1;
  const int maxX = static_cast<int>(std::ceil(cx + rOuter)) + 1;
  const int minY = static_cast<int>(std::floor(cy - rOuter)) - 1;
  const int maxY = static_cast<int>(std::ceil(cy + rOuter)) + 1;

  ctx.set_fill_style(col(argb));
  for (int py = minY; py <= maxY; ++py) {
    const double dy = (static_cast<double>(py) + 0.5) - cy;
    const double dy2 = dy * dy;
    if (dy2 > rOut2) continue;
    int runStart = -999999;
    int runLen = 0;
    for (int px = minX; px <= maxX; ++px) {
      const double dx = (static_cast<double>(px) + 0.5) - cx;
      const double d2 = dx * dx + dy2;
      bool hit = false;
      if (d2 >= rIn2 && d2 <= rOut2) {
        if (aSpan >= twoPi - 0.001) {
          hit = true;
        } else {
          double ang = std::atan2(dy, dx);
          if (ang < 0.0) ang += twoPi;
          double rel = ang - aMin;
          if (rel < 0.0) rel += twoPi;
          if (rel <= aSpan + 0.001) {
            hit = true;
          }
        }
      }
      if (hit) {
        if (runLen == 0) runStart = px;
        ++runLen;
      } else if (runLen > 0) {
        ctx.fill_rect(static_cast<double>(runStart), static_cast<double>(py),
                      static_cast<double>(runLen), 1.0);
        runLen = 0;
      }
    }
    if (runLen > 0) {
      ctx.fill_rect(static_cast<double>(runStart), static_cast<double>(py),
                    static_cast<double>(runLen), 1.0);
    }
  }
}

// ============================================================================
// HardpixelSpriteBank Lazy Accessors
// ============================================================================

const BLImage& HardpixelSpriteBank::forgedSteelTile() const {
  if (!hasForgedSteel_) { bakeForgedSteelTile(forgedSteel_); hasForgedSteel_ = true; }
  return forgedSteel_;
}

const BLImage& HardpixelSpriteBank::ditherTile(int level) const {
  BLImage& out = dither_[static_cast<size_t>(std::clamp(level, 0, 7))];
  if (!out.is_empty()) return out;
  out.create(4, 4, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return out;
  for (int y = 0; y < 4; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < 4; ++x) row[x] = bayerAt(x, y) < level / 8.0 ? 0x4C000000u : 0u;
  }
  return out;
}

const BLImage& HardpixelSpriteBank::castIronTile() const {
  if (!hasCastIron_) { bakeCastIronTile(castIron_); hasCastIron_ = true; }
  return castIron_;
}

const BLImage& HardpixelSpriteBank::hazardStripeTile() const {
  if (!hasHazardStripe_) { bakeHazardStripeTile(hazardStripe_); hasHazardStripe_ = true; }
  return hazardStripe_;
}

const BLImage& HardpixelSpriteBank::hexBolt() const {
  if (!hasHexBolt_) { bakeHexBolt(hexBolt_); hasHexBolt_ = true; }
  return hexBolt_;
}

const BLImage& HardpixelSpriteBank::knobShadow() const {
  if (!hasKnobShadow_) { bakeKnobShadow(knobShadow_); hasKnobShadow_ = true; }
  return knobShadow_;
}

const BLImage& HardpixelSpriteBank::knobHousing() const {
  if (!hasKnobHousing_) { bakeKnobHousing(knobHousing_); hasKnobHousing_ = true; }
  return knobHousing_;
}

const BLImage& HardpixelSpriteBank::knobGearFrame(int phaseIndex) const {
  const int idx = ((phaseIndex % kKnobGearFrames) + kKnobGearFrames) % kKnobGearFrames;
  if (!hasKnobGearFrame_[static_cast<size_t>(idx)]) {
    bakeKnobGearFrame(knobGearFrames_[static_cast<size_t>(idx)], idx);
    hasKnobGearFrame_[static_cast<size_t>(idx)] = true;
  }
  return knobGearFrames_[static_cast<size_t>(idx)];
}

const BLImage& HardpixelSpriteBank::knobLightOverlay() const {
  if (!hasKnobLightOverlay_) { bakeKnobLightOverlay(knobLightOverlay_); hasKnobLightOverlay_ = true; }
  return knobLightOverlay_;
}

const BLImage& HardpixelSpriteBank::faderCapVertShadow() const {
  if (!hasFaderCapVertShadow_) { bakeFaderCapVertShadow(faderCapVertShadow_); hasFaderCapVertShadow_ = true; }
  return faderCapVertShadow_;
}

const BLImage& HardpixelSpriteBank::faderCapVert(bool active) const {
  if (active) {
    if (!hasFaderCapVertAct_) { bakeFaderCapVert(faderCapVertAct_, true); hasFaderCapVertAct_ = true; }
    return faderCapVertAct_;
  }
  if (!hasFaderCapVertNorm_) { bakeFaderCapVert(faderCapVertNorm_, false); hasFaderCapVertNorm_ = true; }
  return faderCapVertNorm_;
}

const BLImage& HardpixelSpriteBank::faderCapHorizShadow() const {
  if (!hasFaderCapHorizShadow_) { bakeFaderCapHorizShadow(faderCapHorizShadow_); hasFaderCapHorizShadow_ = true; }
  return faderCapHorizShadow_;
}

const BLImage& HardpixelSpriteBank::faderCapHoriz(bool active) const {
  if (active) {
    if (!hasFaderCapHorizAct_) { bakeFaderCapHoriz(faderCapHorizAct_, true); hasFaderCapHorizAct_ = true; }
    return faderCapHorizAct_;
  }
  if (!hasFaderCapHorizNorm_) { bakeFaderCapHoriz(faderCapHorizNorm_, false); hasFaderCapHorizNorm_ = true; }
  return faderCapHorizNorm_;
}

const BLImage& HardpixelSpriteBank::switchShadow() const {
  if (!hasSwitchShadow_) { bakeBoxShadow(switchShadow_, 64, 24); hasSwitchShadow_ = true; }
  return switchShadow_;
}

const BLImage& HardpixelSpriteBank::switchSprite(bool on, bool hovered) const {
  if (on) {
    if (!hasSwitchOn_) { bakeSwitchSprite(switchOn_, true, false); hasSwitchOn_ = true; }
    return switchOn_;
  }
  if (hovered) {
    if (!hasSwitchHover_) { bakeSwitchSprite(switchHover_, false, true); hasSwitchHover_ = true; }
    return switchHover_;
  }
  if (!hasSwitchOff_) { bakeSwitchSprite(switchOff_, false, false); hasSwitchOff_ = true; }
  return switchOff_;
}

const BLImage& HardpixelSpriteBank::buttonShadow() const {
  if (!hasButtonShadow_) { bakeBoxShadow(buttonShadow_, 64, 24); hasButtonShadow_ = true; }
  return buttonShadow_;
}

const BLImage& HardpixelSpriteBank::buttonSprite(bool active, bool hovered) const {
  if (active) {
    if (!hasButtonOn_) { bakeButtonSprite(buttonOn_, true, false); hasButtonOn_ = true; }
    return buttonOn_;
  }
  if (hovered) {
    if (!hasButtonHover_) { bakeButtonSprite(buttonHover_, false, true); hasButtonHover_ = true; }
    return buttonHover_;
  }
  if (!hasButtonOff_) { bakeButtonSprite(buttonOff_, false, false); hasButtonOff_ = true; }
  return buttonOff_;
}

const BLImage& HardpixelSpriteBank::whiteKeySprite(bool pressed) const {
  if (pressed) {
    if (!hasWhiteKeyDown_) { bakeWhiteKey(whiteKeyDown_, true); hasWhiteKeyDown_ = true; }
    return whiteKeyDown_;
  }
  if (!hasWhiteKeyUp_) { bakeWhiteKey(whiteKeyUp_, false); hasWhiteKeyUp_ = true; }
  return whiteKeyUp_;
}

const BLImage& HardpixelSpriteBank::blackKeyShadow() const {
  if (!hasBlackKeyShadow_) { bakeBlackKeyShadow(blackKeyShadow_); hasBlackKeyShadow_ = true; }
  return blackKeyShadow_;
}

const BLImage& HardpixelSpriteBank::blackKeySprite(bool pressed) const {
  if (pressed) {
    if (!hasBlackKeyDown_) { bakeBlackKey(blackKeyDown_, true); hasBlackKeyDown_ = true; }
    return blackKeyDown_;
  }
  if (!hasBlackKeyUp_) { bakeBlackKey(blackKeyUp_, false); hasBlackKeyUp_ = true; }
  return blackKeyUp_;
}

const BLImage& HardpixelSpriteBank::padShadow() const {
  if (!hasPadShadow_) { bakeBoxShadow(padShadow_, 56, 48); hasPadShadow_ = true; }
  return padShadow_;
}

const BLImage& HardpixelSpriteBank::padSprite(bool active, bool hovered) const {
  if (active) {
    if (!hasPadOn_) { bakePadSprite(padOn_, true, false); hasPadOn_ = true; }
    return padOn_;
  }
  if (hovered) {
    if (!hasPadHover_) { bakePadSprite(padHover_, false, true); hasPadHover_ = true; }
    return padHover_;
  }
  if (!hasPadOff_) { bakePadSprite(padOff_, false, false); hasPadOff_ = true; }
  return padOff_;
}

const BLImage& HardpixelSpriteBank::jackSocket() const {
  if (!hasJackSocket_) { bakeJackSocket(jackSocket_); hasJackSocket_ = true; }
  return jackSocket_;
}

// ============================================================================
// Hardpixel Procedural Bakers (Bayer 4x4 Ordered Dithering + Fixed Top-Left L)
// ============================================================================

void HardpixelSpriteBank::bakeForgedSteelTile(BLImage& out) const {
  constexpr int kS = 128;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  constexpr uint32_t kPlatePalette[4] = {
      0xFF1C2025u,
      0xFF21262Cu,
      0xFF262B32u,
      0xFF2C323Au,
  };
  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    const double rowBias = (hash01(0, y, 71u) - 0.5) * 0.22;
    for (int x = 0; x < kS; ++x) {
      const double fx = static_cast<double>(x) * (2.0 * kPi / kS);
      const double fy = static_cast<double>(y) * (2.0 * kPi / kS);
      const double wave = 0.50 + 0.14 * std::sin(fx + 0.5 * fy) + 0.10 * std::cos(2.0 * fy - fx);
      const double streak = (hash01(x >> 2, y, 91u) - 0.5) * 0.18 + rowBias;
      const double speck = (hash01(x, y, 131u) > 0.992) ? 0.28 : 0.0;
      const double v = clamp01(wave + streak + speck) * 3.0;
      const int lo = std::clamp(static_cast<int>(std::floor(v)), 0, 3);
      const int hi = std::min(3, lo + 1);
      const double frac = v - static_cast<double>(lo);
      row[x] = (frac > bayerAt(x, y)) ? kPlatePalette[hi] : kPlatePalette[lo];
    }
  }
}

void HardpixelSpriteBank::bakeCastIronTile(BLImage& out) const {
  constexpr int kS = 64;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  constexpr uint32_t kIron[3] = {0xFF111417u, 0xFF15191Du, 0xFF1A1E23u};
  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double n = 0.45 + (hash01(x >> 1, y >> 1, 17u) - 0.5) * 0.35;
      const double v = clamp01(n) * 2.0;
      const int lo = std::clamp(static_cast<int>(std::floor(v)), 0, 2);
      const int hi = std::min(2, lo + 1);
      row[x] = ((v - lo) > bayerAt(x, y)) ? kIron[hi] : kIron[lo];
    }
  }
}

void HardpixelSpriteBank::bakeHazardStripeTile(BLImage& out) const {
  constexpr int kS = 32;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const int band = (x + y) & 7;
      const bool yellow = (band < 4);
      const bool wear = (hash01(x, y, 55u) > 0.88);
      if (yellow) {
        row[x] = wear ? 0xFFB07B1Cu : ((band == 0) ? 0xFFE5AF3Au : 0xFFD09424u);
      } else {
        row[x] = wear ? 0xFF24282Du : 0xFF15181Bu;
      }
    }
  }
}

void HardpixelSpriteBank::bakeHexBolt(BLImage& out) const {
  constexpr int kS = 12;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double cx = 5.5, cy = 5.5;
  const Vec3 L = normalize3({-0.52, -0.68, 0.52});
  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double dx = x - cx;
      const double dy = y - cy;
      const double d = std::sqrt(dx * dx + dy * dy);
      if (d > 4.9) {
        row[x] = 0x00000000u;
        continue;
      }
      if (d > 4.0) {
        row[x] = (dx + dy > 0.0) ? 0xFF3E4650u : 0xFF0A0C0Fu;
        continue;
      }
      if (std::abs(dx * 0.72 + dy * 0.69) < 0.75 && d < 2.6) {
        row[x] = 0xFF0C0E11u;
        continue;
      }
      const Vec3 N = normalize3({dx * 0.22, dy * 0.22, 1.0});
      const double ndl = clamp01(dot3(N, L));
      const uint32_t rgb = quantizeSteel(0.28 + 0.62 * ndl, x, y);
      row[x] = 0xFF000000u | rgb;
    }
  }
}

// Separate Layer: Stationary Bayer-dithered directional cast shadow for knobs (bottom-right)
void HardpixelSpriteBank::bakeKnobShadow(BLImage& out) const {
  constexpr int kS = 64;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double scx = 33.8;
  const double scy = 33.4;
  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double dx = x - scx;
      const double dy = y - scy;
      const double sr = std::sqrt(dx * dx + dy * dy);
      if (sr <= 26.2) {
        row[x] = packPrgb(0x050709u, 0.78);
      } else if (sr <= 29.8) {
        const double falloff = clamp01((29.8 - sr) / 3.6);
        row[x] = (falloff > bayerAt(x, y)) ? packPrgb(0x050709u, 0.62) : 0x00000000u;
      } else {
        row[x] = 0x00000000u;
      }
    }
  }
}

// L0: Stationary bolted cast-iron collar + recessed well (cast shadow is separate in knobShadow()!)
void HardpixelSpriteBank::bakeKnobHousing(BLImage& out) const {
  constexpr int kS = 64;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double cx = 31.5;
  const double cy = 30.5;
  const Vec3 L = normalize3({-0.52, -0.68, 0.52});

  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double dx = x - cx;
      const double dy = y - cy;
      const double r = std::sqrt(dx * dx + dy * dy);

      if (r > 27.5) {
        row[x] = 0x00000000u;
        continue;
      }
      if (r >= 26.5) {
        row[x] = 0xFF090B0Eu;
        continue;
      }
      if (r >= 20.5) {
        const double ringT = (r - 20.5) / 6.0;
        const double ang = std::atan2(dy, dx);
        double slope = 0.0;
        if (ringT > 0.78) slope = 0.65;
        else if (ringT < 0.22) slope = -0.65;
        const Vec3 N = normalize3({std::cos(ang) * slope, std::sin(ang) * slope, 1.0});
        const double ndl = clamp01(dot3(N, L));
        double shade = 0.22 + 0.52 * ndl + (hash01(x, y, 404u) - 0.5) * 0.06;

        for (int bi = 0; bi < 4; ++bi) {
          const double ba = (0.25 + 0.5 * bi) * kPi;
          const double bx = cx + std::cos(ba) * 23.5;
          const double by = cy + std::sin(ba) * 23.5;
          const double bd = std::sqrt((x - bx) * (x - bx) + (y - by) * (y - by));
          if (bd < 1.9) {
            shade = (bd < 0.95) ? 0.06 : ((x - bx + y - by < 0.0) ? 0.78 : 0.14);
          }
        }
        row[x] = 0xFF000000u | quantizeSteel(shade, x, y);
        continue;
      }
      const double bdx = x - (cx + 1.8);
      const double bdy = y - (cy + 2.2);
      const double br = std::sqrt(bdx * bdx + bdy * bdy);
      if (r >= 19.3) {
        row[x] = (dx + dy > 0.0) ? 0xFF282E36u : 0xFF06070Au;
      } else if (br < 19.8) {
        row[x] = 0xFF080A0Du;
      } else {
        row[x] = 0xFF101318u;
      }
    }
  }
}

// L2: Rotating 12-tooth knurled gear dial body shaded with FIXED top-left lamp!
// Pre-rasterized directly on the integer pixel grid -> ZERO rotated-pixel anti-aliasing!
void HardpixelSpriteBank::bakeKnobGearFrame(BLImage& out, int phaseIndex) const {
  constexpr int kS = 52;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double cx = 25.5;
  const double cy = 25.5;
  const double phaseRad = (static_cast<double>(phaseIndex) / static_cast<double>(kKnobGearFrames)) * (2.0 * kPi / 12.0);
  const Vec3 L1 = normalize3({-0.52, -0.68, 0.52});
  const Vec3 L2 = normalize3({0.35, 0.65, 0.58});
  const Vec3 V{0.0, 0.0, 1.0};
  const Vec3 H1 = normalize3({L1.x + V.x, L1.y + V.y, L1.z + V.z});

  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double dx = x - cx;
      const double dy = y - cy;
      const double r = std::sqrt(dx * dx + dy * dy);
      const double ang = std::atan2(dy, dx);

      const double toothWave = std::cos(12.0 * (ang - phaseRad));
      const double toothProfile = std::clamp(toothWave * 1.85, -1.0, 1.0);
      const double outerR = 20.8 + 2.1 * toothProfile;

      if (r > outerR + 0.7) {
        row[x] = 0x00000000u;
        continue;
      }
      if (r > outerR - 0.5) {
        row[x] = 0xFF0A0C0Fu;
        continue;
      }

      Vec3 N{0.0, 0.0, 1.0};
      double baseBias = 0.0;
      if (r >= 16.5) {
        const double toothDeriv = -std::sin(12.0 * (ang - phaseRad));
        const double radSlope = (r > outerR - 2.2) ? 0.78 : 0.35;
        const double tangSlope = toothDeriv * 0.55;
        const double nx = std::cos(ang) * radSlope - std::sin(ang) * tangSlope;
        const double ny = std::sin(ang) * radSlope + std::cos(ang) * tangSlope;
        N = normalize3({nx, ny, 0.85});
        baseBias = (toothProfile > 0.0) ? 0.08 : -0.10;
      } else if (r >= 13.6) {
        const double t = (r - 13.6) / 2.9;
        const double slope = (t > 0.55) ? 0.58 : -0.45;
        N = normalize3({std::cos(ang) * slope, std::sin(ang) * slope, 0.90});
        baseBias = 0.05;
      } else {
        const double slope = -(r / 13.6) * 0.16;
        N = normalize3({std::cos(ang) * slope, std::sin(ang) * slope, 1.0});
        const double aniso = std::pow(std::abs(std::sin(ang + 0.68)), 3.0) * 0.22;
        baseBias = 0.04 + aniso;
      }

      const double ndl1 = std::max(0.0, dot3(N, L1));
      const double ndl2 = std::max(0.0, dot3(N, L2));
      const double ndh1 = std::max(0.0, dot3(N, H1));
      const double spec = std::pow(ndh1, 18.0) * 0.58;
      const double shade = clamp01(0.14 + 0.56 * ndl1 + 0.14 * ndl2 + spec + baseBias);

      row[x] = 0xFF000000u | quantizeSteel(shade, x, y);
    }
  }
}

// L3: Stationary Bayer-dithered specular highlight (top-left) & crescent shadow (bottom-right)
void HardpixelSpriteBank::bakeKnobLightOverlay(BLImage& out) const {
  constexpr int kS = 52;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double cx = 25.5;
  const double cy = 25.5;
  const Vec3 L = normalize3({-0.58, -0.74, 0.34});

  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double dx = x - cx;
      const double dy = y - cy;
      const double r = std::sqrt(dx * dx + dy * dy);
      if (r < 12.2 || r > 20.5) {
        row[x] = 0x00000000u;
        continue;
      }
      const double ang = std::atan2(dy, dx);
      const double align = std::cos(ang) * L.x + std::sin(ang) * L.y;
      const double radialBand = 1.0 - std::abs(r - 16.0) / 4.2;
      if (radialBand <= 0.0) {
        row[x] = 0x00000000u;
        continue;
      }
      if (align > 0.32) {
        const double strength = clamp01((align - 0.32) * 1.45) * radialBand;
        row[x] = (strength > bayerAt(x, y)) ? packPrgb(0xE8F0FAu, strength > 0.65 ? 0.52 : 0.28) : 0x00000000u;
      } else if (align < -0.25) {
        const double strength = clamp01((-align - 0.25) * 1.35) * radialBand;
        row[x] = (strength > bayerAt(x, y)) ? packPrgb(0x05070Au, strength > 0.60 ? 0.52 : 0.30) : 0x00000000u;
      } else {
        row[x] = 0x00000000u;
      }
    }
  }
}

void HardpixelSpriteBank::bakeBoxShadow(BLImage& out, int w, int h) const {
  out.create(w, h, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  for (int y = 0; y < h; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < w; ++x) {
      const bool core = (x >= 2 && x <= w - 3 && y >= 2 && y <= h - 3);
      const bool fringe = (x >= 1 && x <= w - 2 && y >= 1 && y <= h - 2);
      if (core) {
        row[x] = packPrgb(0x050709u, 0.78);
      } else if (fringe) {
        row[x] = (0.55 > bayerAt(x, y)) ? packPrgb(0x050709u, 0.58) : 0x00000000u;
      } else {
        row[x] = 0x00000000u;
      }
    }
  }
}

void HardpixelSpriteBank::bakeFaderCapVertShadow(BLImage& out) const {
  bakeBoxShadow(out, 26, 16);
}

void HardpixelSpriteBank::bakeFaderCapVert(BLImage& out, bool active) const {
  constexpr int kW = 24;
  constexpr int kH = 14;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double boost = active ? 0.14 : 0.0;
  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      if (x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF0A0C0Fu;
      } else if (y == 1 || x == 1) {
        row[x] = active ? 0xFFD4DCE6u : 0xFF9EA8B5u;
      } else if (y == kH - 2 || x == kW - 2) {
        row[x] = 0xFF1A1E24u;
      } else if (y == 6 || y == 7) {
        row[x] = 0xFF0E1116u; // Center recessed slot
      } else if (y == 3 || y == 9) {
        row[x] = 0xFF282E36u;
      } else if (y == 4 || y == 10) {
        row[x] = active ? 0xFF8C97A6u : 0xFF6B7582u;
      } else {
        const double shade = 0.54 + boost - (static_cast<double>(y) / kH) * 0.26 + ((x < 9) ? 0.08 : -0.05);
        row[x] = 0xFF000000u | quantizeSteel(shade, x, y);
      }
    }
  }
}

void HardpixelSpriteBank::bakeFaderCapHorizShadow(BLImage& out) const {
  bakeBoxShadow(out, 16, 26);
}

void HardpixelSpriteBank::bakeFaderCapHoriz(BLImage& out, bool active) const {
  constexpr int kW = 14;
  constexpr int kH = 24;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double boost = active ? 0.14 : 0.0;
  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      if (x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF0A0C0Fu;
      } else if (y == 1 || x == 1) {
        row[x] = active ? 0xFFD4DCE6u : 0xFF9EA8B5u;
      } else if (y == kH - 2 || x == kW - 2) {
        row[x] = 0xFF1A1E24u;
      } else if (x == 6 || x == 7) {
        row[x] = 0xFF0E1116u;
      } else if (x == 3 || x == 9) {
        row[x] = 0xFF282E36u;
      } else if (x == 4 || x == 10) {
        row[x] = active ? 0xFF8C97A6u : 0xFF6B7582u;
      } else {
        const double shade = 0.54 + boost - (static_cast<double>(x) / kW) * 0.26 + ((y < 9) ? 0.08 : -0.05);
        row[x] = 0xFF000000u | quantizeSteel(shade, x, y);
      }
    }
  }
}

void HardpixelSpriteBank::bakeSwitchSprite(BLImage& out, bool on, bool hovered) const {
  constexpr int kW = 64;
  constexpr int kH = 24;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      const bool cornerCut = ((x == 0 || x == kW - 1) && (y == 0 || y == kH - 1));
      if (cornerCut) { row[x] = 0x00000000u; continue; }
      if (x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF090B0Eu;
        continue;
      }
      if (y == 1 || x == 1) {
        row[x] = on ? 0xFF707B8Au : (hovered ? 0xFF646E7Cu : 0xFF474F5Au);
        continue;
      }
      if (y == kH - 2 || x == kW - 2) {
        row[x] = 0xFF101318u;
        continue;
      }
      // Subtle vertical steel gradient quantized with Bayer 4x4 (depressed when ON)
      const double baseS = on ? 0.38 : (hovered ? 0.34 : 0.25);
      const double grad = on ? ((static_cast<double>(y) / kH) * 0.14) : ((1.0 - static_cast<double>(y) / kH) * 0.18);
      const double grip = ((x == 3 || x == kW - 4) && (y >= 4 && y <= kH - 5)) ? -0.09 : 0.0;
      row[x] = 0xFF000000u | quantizeSteel(baseS + grad + grip, x, y);
    }
  }
}

void HardpixelSpriteBank::bakeButtonSprite(BLImage& out, bool active, bool hovered) const {
  constexpr int kW = 64;
  constexpr int kH = 24;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      const bool cornerCut = ((x == 0 || x == kW - 1) && (y == 0 || y == kH - 1));
      if (cornerCut) { row[x] = 0x00000000u; continue; }
      if (x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF090B0Eu;
        continue;
      }
      if (y == 1 || x == 1) {
        // Pressed button inverts bevel (dark top-left recess, subtle bottom-right lip)
        row[x] = active ? 0xFF14181Eu : (hovered ? 0xFF747F8Eu : 0xFF555E6Bu);
        continue;
      }
      if (y == kH - 2 || x == kW - 2) {
        row[x] = active ? 0xFF525B68u : 0xFF12151Au;
        continue;
      }
      const double baseS = active ? 0.34 : (hovered ? 0.37 : 0.28);
      const double grad = active ? ((static_cast<double>(y) / kH) * 0.12) : ((1.0 - static_cast<double>(y) / kH) * 0.16);
      row[x] = 0xFF000000u | quantizeSteel(baseS + grad, x, y);
    }
  }
}

void HardpixelSpriteBank::bakeWhiteKey(BLImage& out, bool pressed) const {
  constexpr int kW = 24;
  constexpr int kH = 72;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  constexpr uint32_t kIvoryRamp[5] = {
      0xFF8C8678u, // 0: deep lip shadow
      0xFFB2ABA0u, // 1: shaded ivory
      0xFFCFC8B8u, // 2: mid industrial ivory
      0xFFE3DDD0u, // 3: lit ivory face
      0xFFF4EFE4u, // 4: top-left highlight edge
  };
  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      if (x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF0D0F13u;
        continue;
      }
      if (y >= kH - 5) {
        // Bottom beveled front lip
        row[x] = (y == kH - 5) ? 0xFF6B6559u : kIvoryRamp[pressed ? 0 : 1];
        continue;
      }
      if (x == 1 && !pressed) {
        row[x] = kIvoryRamp[4];
        continue;
      }
      if (x == kW - 2) {
        row[x] = kIvoryRamp[1];
        continue;
      }
      double shade = pressed ? 0.44 : 0.72;
      if (y < (pressed ? 14 : 7)) shade -= (1.0 - static_cast<double>(y) / (pressed ? 14.0 : 7.0)) * (pressed ? 0.36 : 0.24);
      shade += (static_cast<double>(kW - x) / kW) * 0.08;
      const double s = clamp01(shade) * 4.0;
      const int lo = std::clamp(static_cast<int>(std::floor(s)), 0, 4);
      const int hi = std::min(4, lo + 1);
      row[x] = ((s - lo) > bayerAt(x, y)) ? kIvoryRamp[hi] : kIvoryRamp[lo];
    }
  }
}

void HardpixelSpriteBank::bakeBlackKeyShadow(BLImage& out) const {
  // A stippled one-texel fringe turns into stray dots at keybed scales.
  // Keep the 18x46 sprite and nearest-neighbour blit, with two solid pixel bands.
  constexpr int w = 18, h = 46;
  if (out.create(w, h, BL_FORMAT_PRGB32) != BL_SUCCESS) return;
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;
  const auto core = packPrgb(0x050709u, 0.78);
  const auto edge = packPrgb(0x050709u, 0.32);
  for (int y = 0; y < h; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < w; ++x) {
      const int inset = std::min({x, y, w - 1 - x, h - 1 - y});
      row[x] = inset == 0 ? 0u : (inset == 1 ? edge : core);
    }
  }
}

void HardpixelSpriteBank::bakeBlackKey(BLImage& out, bool pressed) const {
  constexpr int kW = 16;
  constexpr int kH = 44;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      if (x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF07080Au;
        continue;
      }
      if (y >= kH - 5) {
        row[x] = (y == kH - 5) ? 0xFF47505Cu : 0xFF14181Du;
        continue;
      }
      if (x == 2 && y >= 2 && y <= kH - 6 && !pressed) {
        row[x] = 0xFF4E5764u; // Machined top-left ridge
        continue;
      }
      if (x >= kW - 3) {
        row[x] = 0xFF0E1115u;
        continue;
      }
      const double shade = (pressed ? 0.14 : 0.24) + (1.0 - static_cast<double>(y) / kH) * 0.12;
      row[x] = 0xFF000000u | quantizeSteel(shade, x, y);
    }
  }
}

void HardpixelSpriteBank::bakePadSprite(BLImage& out, bool active, bool hovered) const {
  constexpr int kW = 112;
  constexpr int kH = 96;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  for (int y = 0; y < kH; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kW; ++x) {
      const int cx = std::min(x, kW - 1 - x);
      const int cy = std::min(y, kH - 1 - y);
      if (cx + cy < 4) { row[x] = 0x00000000u; continue; }
      if (cx + cy == 4 || x == 0 || x == kW - 1 || y == 0 || y == kH - 1) {
        row[x] = 0xFF090B0Eu;
        continue;
      }
      if (y == 1 || x == 1) {
        row[x] = active ? 0xFF20262Eu : (hovered ? 0xFF7A8696u : 0xFF56606Du);
        continue;
      }
      if (y == kH - 2 || x == kW - 2) {
        row[x] = active ? 0xFF56606Eu : 0xFF101318u;
        continue;
      }
      // Recessed inner grip groove frame
      if (x == 4 || x == kW - 5 || y == 4 || y == kH - 5) {
        if (x >= 4 && x <= kW - 5 && y >= 4 && y <= kH - 5) {
          row[x] = (y == 4 || x == 4) ? 0xFF14181Eu : 0xFF3E4652u;
          continue;
        }
      }
      // Crisp 1:1 industrial rubberized steel micro-tread (no blurry scaling!)
      double shade = (active ? 0.34 : (hovered ? 0.33 : 0.24)) + (1.0 - static_cast<double>(y) / kH) * 0.10;
      if (x > 6 && x < kW - 7 && y > 6 && y < kH - 7) {
        const int gx = x & 3;
        const int gy = y & 3;
        if (gx == 1 && gy == 1) shade += 0.06;
        else if (gx == 2 && gy == 2) shade -= 0.07;
      }
      row[x] = 0xFF000000u | quantizeSteel(shade, x, y);
    }
  }
}

void HardpixelSpriteBank::bakeJackSocket(BLImage& out) const {
  // Intricate 28x28 industrial modular bulkhead 3.5mm jack:
  // bolted chamfered steel flange + 4 micro-rivets + washer ring + shaded machined hex nut +
  // stepped threaded collar + bronze contact ring + deep bore with inner highlight.
  constexpr int kS = 28;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;

  const double cx = 13.5, cy = 13.5;
  const Vec3 L = normalize3({-0.52, -0.68, 0.52});
  for (int y = 0; y < kS; ++y) {
    auto* row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(data.pixel_data) + y * data.stride);
    for (int x = 0; x < kS; ++x) {
      const double dx = x - cx;
      const double dy = y - cy;
      const double r = std::sqrt(dx * dx + dy * dy);
      const double ax = std::abs(dx), ay = std::abs(dy);
      const double hexR = std::max(ay, ax * 0.866025 + ay * 0.5);

      // 1. Deep dark socket bore (inner hole)
      if (r < 4.3) {
        if (r < 3.4) {
          row[x] = 0xFF040507u;
        } else {
          // Subtle inner metallic sleeve reflection on bottom-right inside bore
          row[x] = (dx + dy > 0.6) ? 0xFF282E36u : 0xFF07090Cu;
        }
        continue;
      }

      // 2. Warm brass/copper internal contact sleeve ring
      if (r < 5.6) {
        const bool lit = (dx + dy < 0.0);
        row[x] = lit ? 0xFF9C7638u : 0xFF4D3718u;
        continue;
      }

      // 3. Stepped threaded inner steel bushing collar
      if (r < 7.2) {
        const double ang = std::atan2(dy, dx);
        const Vec3 N = normalize3({std::cos(ang) * 0.45, std::sin(ang) * 0.45, 0.90});
        const double ndl = clamp01(dot3(N, L));
        row[x] = 0xFF000000u | quantizeSteel(0.32 + 0.58 * ndl, x, y);
        continue;
      }

      // 4. Recessed dark crevice between bushing and hex nut
      if (r < 7.9) {
        row[x] = 0xFF0C0E12u;
        continue;
      }

      // 5. Machined 6-sided hex nut with flat directional bevels
      if (hexR <= 10.2) {
        if (hexR > 9.4) {
          row[x] = 0xFF090B0Eu; // Crisp outer hex nut outline
        } else {
          // Compute discrete hex facet normal for crisp metallic faces
          double nx = 0.0, ny = 0.0;
          if (hexR > 8.1) {
            if (ay >= ax * 0.866025 + ay * 0.5 - 0.15) {
              ny = (dy > 0.0) ? 0.65 : -0.65;
            } else {
              nx = (dx > 0.0) ? 0.58 : -0.58;
              ny = (dy > 0.0) ? 0.34 : -0.34;
            }
          } else {
            nx = dx * 0.04;
            ny = dy * 0.04;
          }
          const Vec3 N = normalize3({nx, ny, 0.92});
          const double ndl = clamp01(dot3(N, L));
          row[x] = 0xFF000000u | quantizeSteel(0.24 + 0.64 * ndl, x, y);
        }
        continue;
      }

      // 6. Knurled round washer ring underneath the hex nut
      if (r <= 11.7) {
        const double ang = std::atan2(dy, dx);
        const bool notch = (std::cos(ang * 16.0) > 0.25);
        row[x] = notch ? ((dx + dy < 0.0) ? 0xFF47505Cu : 0xFF1F242Bu) : 0xFF0F1216u;
        continue;
      }

      // 7. Bolted chamfered square steel bulkhead backplate with 4 corner micro-rivets
      const int ex = std::min(x, kS - 1 - x);
      const int ey = std::min(y, kS - 1 - y);
      if (ex + ey < 3) {
        row[x] = 0x00000000u;
        continue;
      }
      if (ex + ey == 3 || x == 0 || x == kS - 1 || y == 0 || y == kS - 1) {
        row[x] = 0xFF080A0Du;
        continue;
      }
      // 4 corner micro-rivets at (3,3), (kS-4,3), (3,kS-4), (kS-4,kS-4)
      const bool rivetCore = ((x == 3 || x == kS - 4) && (y == 3 || y == kS - 4));
      const bool rivetRing = ((std::abs(x - 3) <= 1 || std::abs(x - (kS - 4)) <= 1) &&
                              (std::abs(y - 3) <= 1 || std::abs(y - (kS - 4)) <= 1));
      if (rivetCore) {
        row[x] = 0xFF8C97A6u;
        continue;
      }
      if (rivetRing) {
        row[x] = 0xFF101318u;
        continue;
      }
      if (x == 1 || y == 1) {
        row[x] = 0xFF4A5360u; // Top-left chamfer highlight
        continue;
      }
      if (x == kS - 2 || y == kS - 2) {
        row[x] = 0xFF11151Au; // Bottom-right bevel shadow
        continue;
      }
      row[x] = 0xFF000000u | quantizeSteel(0.18 + ((dx + dy < 0.0) ? 0.08 : -0.04), x, y);
    }
  }
}

// ============================================================================
// Forgebit Industrial Horizontal Scrollbar Sprites (Riveted Rail + Knurled Thumb)
// ============================================================================

const BLImage& HardpixelSpriteBank::scrollTrackTile() const {
  if (!hasScrollTrack_) { bakeScrollTrackTile(scrollTrack_); hasScrollTrack_ = true; }
  return scrollTrack_;
}

const BLImage& HardpixelSpriteBank::scrollArrowButton(bool right, bool hovered) const {
  const size_t idx = (right ? 2u : 0u) | (hovered ? 1u : 0u);
  if (!hasScrollArrow_[idx]) { bakeScrollArrowButton(scrollArrow_[idx], right, hovered); hasScrollArrow_[idx] = true; }
  return scrollArrow_[idx];
}

const BLImage& HardpixelSpriteBank::scrollThumbCap(bool right, bool hovered) const {
  const size_t idx = (right ? 2u : 0u) | (hovered ? 1u : 0u);
  if (!hasScrollThumbCap_[idx]) { bakeScrollThumbCap(scrollThumbCap_[idx], right, hovered); hasScrollThumbCap_[idx] = true; }
  return scrollThumbCap_[idx];
}

const BLImage& HardpixelSpriteBank::scrollThumbMid(bool hovered) const {
  const size_t idx = hovered ? 1u : 0u;
  if (!hasScrollThumbMid_[idx]) { bakeScrollThumbMid(scrollThumbMid_[idx], hovered); hasScrollThumbMid_[idx] = true; }
  return scrollThumbMid_[idx];
}

void HardpixelSpriteBank::bakeScrollTrackTile(BLImage& out) const {
  constexpr int kW = 32;
  constexpr int kH = 16;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;
  auto* px = static_cast<uint32_t*>(data.pixel_data);
  const int stride = static_cast<int>(data.stride / 4);

  for (int y = 0; y < kH; ++y) {
    uint32_t* row = px + y * stride;
    for (int x = 0; x < kW; ++x) {
      if (y == 0) { row[x] = 0xFF060709u; continue; }
      if (y == 1) { row[x] = 0xFF0C0F14u; continue; }
      if (y == kH - 1) { row[x] = 0xFF39414Du; continue; }
      if (y == kH - 2) { row[x] = 0xFF1A1E25u; continue; }

      // Central milled steel guide rail with subtle cross-slots every 8px
      if (y == 6 || y == 9) {
        row[x] = (y == 6) ? 0xFF090B0Eu : 0xFF282E38u;
      } else if (y == 7 || y == 8) {
        const bool notch = (x % 8 == 0);
        row[x] = notch ? 0xFF0A0C10u : ((y == 7) ? 0xFF1E232Cu : 0xFF151920u);
      } else {
        // Recessed cast-iron trough with subtle Bayer dither & diagonal micro-rivet pits
        const bool tick = ((x % 16 == 4) && (y == 3 || y == kH - 4));
        if (tick) {
          row[x] = 0xFF2B323Cu;
        } else {
          const double v = (y < 6) ? (0.09 + 0.02 * (y - 2)) : (0.11 + 0.015 * (y - 10));
          row[x] = 0xFF000000u | quantizeSteel(v, x, y);
        }
      }
    }
  }
}

void HardpixelSpriteBank::bakeScrollArrowButton(BLImage& out, bool right, bool hovered) const {
  constexpr int kS = 16;
  out.create(kS, kS, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;
  auto* px = static_cast<uint32_t*>(data.pixel_data);
  const int stride = static_cast<int>(data.stride / 4);

  const double boost = hovered ? 0.10 : 0.0;
  for (int y = 0; y < kS; ++y) {
    uint32_t* row = px + y * stride;
    for (int x = 0; x < kS; ++x) {
      if (x == 0 || y == 0 || x == kS - 1 || y == kS - 1) {
        row[x] = 0xFF07090Cu;
        continue;
      }
      if (x == 1 || y == 1) {
        row[x] = hovered ? 0xFF7B8797u : 0xFF5D6776u;
        continue;
      }
      if (x == kS - 2 || y == kS - 2) {
        row[x] = 0xFF11151Bu;
        continue;
      }
      // Corner micro-rivets
      if ((x == 3 || x == kS - 4) && (y == 3 || y == kS - 4)) {
        row[x] = 0xFF12161Cu;
        continue;
      }
      // Crisp 5px-tall pixel-art directional arrow chevron in center
      const int dy = std::abs(y - 7);
      const int ax = right ? (10 - x) : (x - 5);
      const bool inArrow = (dy <= 3 && ax >= dy && ax <= 4);
      const bool arrowShadow = (dy <= 3 && ax == dy + 1 && y >= 7);
      if (inArrow) {
        row[x] = hovered ? 0xFFF2F5F9u : 0xFFC5CEDCu;
        continue;
      }
      if (arrowShadow && y < kS - 3) {
        row[x] = 0xFF0E1217u;
        continue;
      }
      const double grad = 0.34 - 0.14 * (static_cast<double>(y) / kS) + boost;
      row[x] = 0xFF000000u | quantizeSteel(grad, x, y);
    }
  }
}

void HardpixelSpriteBank::bakeScrollThumbCap(BLImage& out, bool right, bool hovered) const {
  constexpr int kW = 10;
  constexpr int kH = 16;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;
  auto* px = static_cast<uint32_t*>(data.pixel_data);
  const int stride = static_cast<int>(data.stride / 4);

  const double boost = hovered ? 0.11 : 0.0;
  for (int y = 0; y < kH; ++y) {
    uint32_t* row = px + y * stride;
    for (int x = 0; x < kW; ++x) {
      const int outerX = right ? (kW - 1 - x) : x;
      // 1px outer chamfered corners
      if ((outerX == 0 && (y <= 1 || y >= kH - 2)) || (outerX == 1 && (y == 0 || y == kH - 1))) {
        row[x] = 0x00000000u;
        continue;
      }
      if (y == 0 || y == kH - 1 || outerX == 0 || (outerX == 1 && (y == 1 || y == kH - 2))) {
        row[x] = 0xFF06080Au;
        continue;
      }
      // Subtle cast shadow along bottom edge
      if (y == kH - 2) {
        row[x] = 0xFF101318u;
        continue;
      }
      if (y == 1 || (!right && outerX == 1)) {
        row[x] = hovered ? 0xFF939FB0u : 0xFF727D8Du;
        continue;
      }
      if (right && outerX == 1) {
        row[x] = 0xFF1A1F27u;
        continue;
      }
      // Inner bolted steel collar seam + dual micro-rivets
      if (outerX == kW - 1) {
        row[x] = 0xFF11151Bu;
        continue;
      }
      if (outerX == 4 && (y == 4 || y == kH - 5)) {
        row[x] = 0xFF0C0F14u;
        continue;
      }
      if (outerX == 3 && (y == 4 || y == kH - 5)) {
        row[x] = 0xFF8C97A7u;
        continue;
      }
      const double v = 0.42 - 0.18 * (static_cast<double>(y) / kH) + boost;
      row[x] = 0xFF000000u | quantizeSteel(v, x, y);
    }
  }
}

void HardpixelSpriteBank::bakeScrollThumbMid(BLImage& out, bool hovered) const {
  constexpr int kW = 16;
  constexpr int kH = 16;
  out.create(kW, kH, BL_FORMAT_PRGB32);
  BLImageData data{};
  if (out.make_mutable(&data) != BL_SUCCESS) return;
  auto* px = static_cast<uint32_t*>(data.pixel_data);
  const int stride = static_cast<int>(data.stride / 4);

  const double boost = hovered ? 0.11 : 0.0;
  for (int y = 0; y < kH; ++y) {
    uint32_t* row = px + y * stride;
    for (int x = 0; x < kW; ++x) {
      if (y == 0 || y == kH - 1) { row[x] = 0xFF06080Au; continue; }
      if (y == 1) { row[x] = hovered ? 0xFF939FB0u : 0xFF737E8Eu; continue; }
      if (y == kH - 2) { row[x] = 0xFF12161Cu; continue; }
      if (y == 2) { row[x] = hovered ? 0xFF5D6878u : 0xFF47515Fu; continue; }
      if (y == kH - 3) { row[x] = 0xFF1D222Bu; continue; }

      // Knurled machined grip ribs across central carriage
      if (y >= 4 && y <= kH - 5) {
        const int m = x % 4;
        if (m == 0) row[x] = 0xFF0F1318u;
        else if (m == 1) row[x] = hovered ? 0xFF6B7686u : 0xFF535D6Bu;
        else row[x] = 0xFF000000u | quantizeSteel(0.28 + boost - 0.08 * (static_cast<double>(y) / kH), x, y);
      } else {
        const double v = 0.36 - 0.14 * (static_cast<double>(y) / kH) + boost;
        row[x] = 0xFF000000u | quantizeSteel(v, x, y);
      }
    }
  }
}

} // namespace VibeVolt::Ui

