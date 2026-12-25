#pragma once
// Bitmapy motywu NOVABIT: bryła (wysokość, światło, zagłębienia) liczona raz na rozmiar i kolor, potem tylko kopiowana.
// Obiekt należy do ThemeEngine, żadnych statycznych obiektów Blend2D. Wszystko dzieje się w wątku interfejsu.
#include <blend2d/blend2d.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <string>
#include <unordered_map>
#include <vector>

namespace VibeVolt::Ui::Nova {
constexpr const char* kPackId = "builtin-novabit";
constexpr float kPi = 3.14159265f, kTau = 2.0f * kPi, kA0 = 0.75f * kPi, kSweep = 1.5f * kPi;

enum Mat : uint8_t { Steel, Dark, Navy, Enamel, Pale };
struct Px {  // jedna próbka bryły: h w pikselach, e = światło 0..1, k = należy do kształtu
  float h = 0, e = 0, ad = 0, dk = 0;
  Mat m = Steel;
  bool k = false;
};
struct Tone { uint32_t light, deep; };  // światło instrumentu i jego cień
Tone toneOf(uint32_t accent);
uint32_t steel(int i);
uint32_t inkOf(uint32_t accent, float white = 0.6f);

struct Baked {
  BLImage img;
  int w = 0, h = 0;
  std::vector<uint32_t> base;  // tylko kształty z ruchomym światłem
  std::vector<float> e;
};

inline float sm(float a, float b, float x) { const float t = std::fmin(1.0f, std::fmax(0.0f, (x - a) / (b - a))); return t * t * (3.0f - 2.0f * t); }
// Odległość od brzegu zaokrąglonego prostokąta, dodatnia wewnątrz.
inline float rr(float x, float y, float x0, float y0, float x1, float y1, float rad) {
  const float qx = std::fabs(x - (x0 + x1) * 0.5f) - ((x1 - x0) * 0.5f - rad), qy = std::fabs(y - (y0 + y1) * 0.5f) - ((y1 - y0) * 0.5f - rad);
  const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
  return rad - ((ox > 0.0f && oy > 0.0f ? std::sqrt(ox * ox + oy * oy) : ox + oy) + std::min(std::max(qx, qy), 0.0f));
}
float bayer(int x, int y);
uint32_t emit(const Tone& t, float e, float th);  // kolor światła po ditherze

class Bank {
 public:
  using Shape = std::function<Px(float x, float y)>;
  // q = próbki na bok piksela, shadow = przesunięcie cienia w dół (0 = brak).
  const Baked& get(uint64_t key, int w, int h, int q, uint32_t accent, int shadow, bool live, const Shape& f);
  static uint64_t key(std::initializer_list<int64_t> parts);
  BLImageData scratch(int w, int h);  // wyczyszczony bufor na elementy liczone co klatkę
  void blitScratch(BLContext& ctx, int x, int y, int w, int h) const;

  // Sekcje bieżącej klatki: jedna sekcja ma jeden typ pokrętła i jeden typ fadera, sąsiednie sekcje mają różne.
  // Wyjątek: w wąskich kanałach automatów typ pokrętła zależy od poziomego rzędu, wspólnego dla wszystkich kanałów.
  void beginFrame();
  void beginSection(double x, double y, double w, double h);
  void endSections() { sections_.clear(); }  // to, co leży nad panelem, nie należy do jego sekcji
  int pickKnob(double x, double y, const std::string& label);
  int pickFader(double x, double y, const std::string& label);

  // Zwraca true, gdy trzeba odrysować okno.
  bool tick(double dt, double mouseX, double mouseY, bool animate);
  float phase() const { return phase_; }  // 0..1, jedna pętla = 3,36 s
  float jackOpen(double x, double y, bool plugged);
  float padAge(const std::string& id, const std::array<uint32_t, 3>& hits);  // sekundy od uderzenia, kPadGlow = spokój
  static constexpr float kPadGlow = 0.6f;

 private:
  struct Section { double x, y, w, h; int knob, fader; };  // -1 = jeszcze niewybrany

  struct Jack { double x, y; float open, target; bool plugged; };
  int pick(double x, double y, const std::string& label, bool knob);
  std::unordered_map<uint64_t, Baked> cache_;
  size_t bytes_ = 0;
  struct Work { std::vector<Px> p; std::vector<float> soft, hi, glow, tmp; } work_;  // robocze, zwalniane z początkiem kolejnej klatki
  BLImage scratch_;
  std::vector<Section> sections_;
  std::vector<std::pair<double, int>> rows_;  // wąskie kanały automatów: wysokość rzędu i jego pokrętło
  std::vector<Jack> jacks_;
  struct Pad { std::array<uint32_t, 3> hits; float age; };
  std::unordered_map<std::string, Pad> pads_;
  double clock_ = 0.0, mouseX_ = -1e4, mouseY_ = -1e4;
  int frame_ = 0;
  float phase_ = 0.0f;
};
}  // namespace VibeVolt::Ui::Nova
