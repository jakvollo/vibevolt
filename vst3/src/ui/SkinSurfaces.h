#pragma once
// Materiały motywów ze Skin (Cockpit, VOLT): powierzchnie liczone per piksel (płyty, okienka, nasadki) i kilka
// sprite'ów z Blendera (blender/motywy/render_sprites.py). Wszystko należy do instancji ThemeEngine:
// żadnych statycznych obiektów Blend2D.
#include <blend2d/blend2d.h>

#include <cstdint>
#include <unordered_map>

namespace VibeVolt::Ui {
// Sprite'y wbudowane w binarkę (generuje cmake/PackVoltAssets.cmake).
struct SkinAsset { const char* name; const unsigned char* data; unsigned size; };
extern const SkinAsset kSkinAssets[];
extern const unsigned kSkinAssetCount;

class SkinSurfaces {
public:
  enum class Shape : uint8_t { Plate, Well, Cap, Lit, Chassis, Wheel, Satin, Rubber, Glow, Smooth };
  enum class Part : uint8_t { Knob, Fader, Slide, Black, VoltKnob, VoltFader, VoltSlide };

  // Powierzchnia w kolorze `argb`; rysowana 1:1 w pikselach ekranu, więc jest ostra w każdej skali.
  void surface(BLContext& ctx, Shape shape, const BLRect& r, double radius, uint32_t argb) const;
  // Sprite wyśrodkowany w (cx, cy); sx, sy to skala względem rozmiaru projektowego.
  void part(BLContext& ctx, Part part, double cx, double cy, double sx, double sy) const;
  // Farba nadruku na gumie: ta sama faktura co nasadka zaczynająca się w (x, y), więc litery leżą na materiale.
  // Wzór jest w pikselach ekranu: ustawiać z BL_CONTEXT_STYLE_TRANSFORM_MODE_NONE.
  BLPattern ink(BLContext& ctx, double x, double y, uint32_t argb) const;

  // Pasek LED na dnie szczeliny, liczony jak na zdjęciu: natężenie, rozproszenie i prześwietlenie. Rdzeń bieleje
  // sam tam, gdzie światła jest najwięcej, a kolor zostaje na ściankach i w poświacie na blasze.
  // Współrzędne wzdłuż paska: px projektu; w pierścieniu kąt * promień.
  struct Light {
    enum class Path : uint8_t { Vertical, Horizontal, Ring } path;
    double x, y;          // Vertical: x osi; Horizontal: y osi; Ring: środek
    double radius;        // tylko Ring
    double half;          // połowa szerokości szczeliny
    double lo, hi;        // końce szczeliny
    double from, to;      // świecący odcinek
    double now;           // punkt mocniejszego światła; ujemne natężenie `peak` = brak
    double level, peak;   // jasność paska i punktu
    bool spill, diffuse;  // kolor ucieka za końce zakresu; samo światło rozproszone (pod gumą)
    uint32_t color[6];
    int colors;
  };
  void light(BLContext& ctx, const Light& l) const;

private:
  struct Entry { BLImage image; uint64_t used = 0; };
  const BLImage& source(const char* name) const;
  Entry& slot(uint64_t key, size_t bytes, bool& fresh) const;
  double texture(const BLImageData& tile, double x, double y) const;
  void paint(BLImage& out, Shape shape, double w, double h, double radius, uint32_t argb, double scale, int margin) const;

  mutable std::unordered_map<uint64_t, Entry> cache_;
  mutable std::unordered_map<const char*, BLImage> sources_;
  mutable uint64_t clock_ = 0;
  mutable size_t bytes_ = 0;
};

// Widoki mają zaszyte granatowe czernie. Motyw ze Skin zamienia je na odcień swoich okienek: 1 = ciepły, 2 = obojętny.
struct SkinTone {
  inline static thread_local int active = 0;
  int previous = active;
  explicit SkinTone(int tone) { active = tone; }
  ~SkinTone() { active = previous; }
  static uint32_t map(uint32_t c) {
    const uint32_t r = (c >> 16) & 255u, g = (c >> 8) & 255u, b = c & 255u;
    if (!active || b <= r + 2u || b < g || b > 0x4eu) return c;
    const uint32_t y = (r * 3u + g * 5u + b * 2u) / 10u;
    if (active == 2) return (c & 0xff000000u) | (y << 16) | (y << 8) | (y + 2u);
    return (c & 0xff000000u) | ((y + 2u) << 16) | (y << 8) | (y > 3u ? y - 3u : 0u);
  }
};
} // namespace VibeVolt::Ui
