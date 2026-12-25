#pragma once
// Wspólny punkt wyboru stylu. Motyw z własnym rysowaniem kontrolek (VOLT, Cockpit) to jedna klasa Skin;
// widoki pytają tylko o rt.skin i nie wiedzą, który motyw rysują. Usunięcie motywu = usunięcie jego pliku
// i wpisu w skinFor().
#include "Widgets.h"

#include <array>
#include <initializer_list>

namespace VibeVolt::Ui {
struct Skin {
  struct Track { double a, b; };  // skrajne położenia nasadki suwaka; to samo liczy mapowanie myszy

  uint32_t ink;    // napis na zwykłej nasadce
  uint32_t glass;  // tło okienek
  uint32_t tip;    // płytka podpowiedzi
  uint32_t idle;   // ikona nieczynnego przycisku
  uint32_t off;    // zgaszona dioda
  int tone;        // SkinTone: odcień zaszytych w widokach czerni
  bool frameless = false;  // motyw bez ramek: widoki nie obrysowują swoich pól
  bool plugOpens = false;  // gniazdo z wpiętym kablem rysuje się jako czynne
  uint32_t keyInk = 0;     // napis oktawy na białym klawiszu; 0 = jak dotąd
  bool sheet;      // jedna wspólna płyta z dolnym pasem: niższa scena, jeden akcent na instrument

  virtual ~Skin() = default;
  virtual void palette(Palette& c) const = 0;     // paleta instrumentu -> kolory motywu
  virtual void lightPlate(Palette& c) const = 0;  // jasna strona przełącznika płyty
  virtual uint32_t capInk(const ResolvedTheme& rt, bool lit) const = 0;
  virtual Track faderTrack(const FaderDrawSpec& s) const = 0;

  virtual void backdrop(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, double w, double h) const = 0;
  // Wspólna płyta instrumentu z nadrukami; zwraca miejsce na kontrolki.
  virtual RectF stage(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& name) const { (void)ctx; (void)themes; (void)rt; (void)name; return r; }
  virtual void panel(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& title, uint32_t accent) const = 0;
  // Miejsca, które widoki malują same: paski, wnęki, kapsuły wyboru, kanały miksera, tło sceny. Motyw może je zamalować po swojemu.
  enum class Spot { Bar, Well, Pill, Strip, Stage };
  virtual void inset(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, Spot spot, bool hot = false, uint32_t accent = 0) const { (void)ctx; (void)rt; (void)r; (void)spot; (void)hot; (void)accent; }
  // Płytka pod podpowiedzią.
  virtual void tipPlate(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) const { rt.surfaces->surface(ctx, SkinSurfaces::Shape::Plate, BLRect(r.x, r.y, r.w, r.h), 4.0, tip); }
  virtual void window(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double radius = 3.0) const = 0;
  virtual void knob(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, uint32_t accent) const = 0;
  virtual void fader(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, uint32_t accent) const = 0;
  virtual void wheel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, double norm, bool sprung, bool hot) const = 0;
  // Nasadka klawisza: `lit` podświetla ją od spodu. Zwraca kolor napisu.
  virtual uint32_t cap(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool lit, bool hovered, uint32_t accent, bool quiet = false) const = 0;
  virtual void button(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const ButtonDrawSpec& s, uint32_t accent) const = 0;
  virtual void toggle(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SwitchDrawSpec& s, const RectF& b, uint32_t accent) const = 0;
  virtual void selector(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const SelectorDrawSpec& s, const RectF& box) const = 0;
  virtual void dropdown(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, bool open, bool hovered) const = 0;
  virtual void whiteKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const = 0;
  virtual void blackKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& k, bool lit, uint32_t press) const = 0;
  virtual void scrollbar(BLContext& ctx, const ResolvedTheme& rt, const RectF& leftBtn, const RectF& rightBtn, const RectF& track,
                         const RectF& thumb, bool hovLeft, bool hovRight, bool hovTrack) const = 0;
  virtual void step(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& number, bool on, bool playing, uint32_t accent) const = 0;
  // Nagłówek kanału perkusji; false = motyw zostawia go widokowi.
  virtual bool channelKey(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const RectF& r, const std::string& text, uint32_t color, bool selected, bool hovered) const { (void)ctx; (void)themes; (void)rt; (void)r; (void)text; (void)color; (void)selected; (void)hovered; return false; }
  // Pole nuty w sekwencerze: strong = pierwszy krok czwórki, mark = kolor ramki albo 0.
  virtual uint32_t noteInk(const ResolvedTheme&, bool /*playing*/, bool /*rest*/) const { return 0; }  // 0 = napis taki jak zwykle
  virtual void patchField(BLContext&, const RectF&) const {}  // druk na polu krosowniczym, pod kablami
  virtual void noteField(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool playing, bool rest, bool strong, uint32_t accent, uint32_t mark) const = 0;
  virtual void pad(BLContext& ctx, const BLPath& shape, double cx, double cy, double rad, uint32_t color, bool selected, bool hot) const = 0;
  struct PadSpec {  // pad HEX-V: heks albo ścięty prostokąt; hits = znaczniki uderzeń (krok sekwencera, MIDI, okno), 0 = cisza
    double cx, cy, radX, radY;
    bool box, metal, selected, hot;
    uint32_t color;
    const std::string& id;
    std::array<uint32_t, 3> hits;
  };
  virtual bool padAt(BLContext&, const ResolvedTheme&, const PadSpec&) const { return false; }  // false = motyw rysuje zwykły pad()
  virtual void socket(BLContext& ctx, double cx, double cy, uint32_t ring, bool active) const = 0;
  virtual void socketAt(BLContext& ctx, const ResolvedTheme&, double cx, double cy, uint32_t ring, bool active) const { socket(ctx, cx, cy, ring, active); }
  void faceplateToggle(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool light, bool hovered) const;

protected:
  Skin(uint32_t inkC, uint32_t glassC, uint32_t tipC, uint32_t idleC, uint32_t offC, int toneC, bool sheetC)
      : ink(inkC), glass(glassC), tip(tipC), idle(idleC), off(offC), tone(toneC), sheet(sheetC) {}
};

const Skin* skinFor(PanelStyle style);  // nullptr: motyw rysowany po staremu w Widgets.cpp
const Skin* cockpitSkin();
const Skin* voltSkin();
const Skin* vectorSkin();
const Skin* novaSkin();

// Rysunki i drobne narzędzia wspólne dla motywów.
namespace SkinKit {
constexpr double kPi = 3.14159265358979323846;
constexpr uint32_t kSelect = 0xff38bdf8u;  // ramka zaznaczenia wielu kontrolek

inline uint32_t mix(uint32_t a, uint32_t b, float t) { return ThemeEngine::blendColor(a, b, t); }
uint32_t alpha(uint32_t c, int a);
double lum(uint32_t c);
inline BLRect box(const RectF& r) { return BLRect(r.x, r.y, r.w, r.h); }
struct Hsv { double h, s, v; };
Hsv toHsv(uint32_t c);
uint32_t fromHsv(Hsv c);
double hueGap(uint32_t a, uint32_t b);

void line(BLContext& ctx, double x0, double y0, double x1, double y1, uint32_t c, double w);
void arc(BLContext& ctx, double cx, double cy, double r, double start, double sweep, double width, uint32_t c);
void frame(BLContext& ctx, const RectF& r, double radius, uint32_t c, double w);
void label(BLContext& ctx, const ThemeEngine& themes, const std::string& s, double x, double y, double maxW, float size, uint32_t c,
           TextAlign align = TextAlign::Center);

enum class Glyph { None, Saw, RampDown, Tri, Square, Sine, Pulse, Steps, Noise, SuperSaw, Low, High, Band, Env, Mix, Knob, Out, Echo, Hall, Wave2, Curve, Keys, Gate, Plug, Pad, Power };
Glyph waveOf(const std::string& s);
Glyph sectionGlyph(const std::string& title);
void glyph(BLContext& ctx, Glyph g, double cx, double cy, double w, double h, uint32_t c, double sw);
// "V1 SAW" -> rysunek piły; w `name` zostaje samo "V1".
Glyph switchGlyph(const std::string& state, std::string& name);

// Zakres modulacji: w trybie SPLIT kolejne odcinki mają kolory źródeł, inaczej jeden kolor (biały przy kilku źródłach).
struct ModTint {
  uint32_t c[6];
  int n;
  uint32_t at(double f) const;
};
ModTint modTint(const ThemeEngine& themes, const StudioModel::ModVisualRange& m, uint32_t fallback);
}  // namespace SkinKit
}  // namespace VibeVolt::Ui
