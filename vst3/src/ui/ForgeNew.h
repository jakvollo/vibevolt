#pragma once
// Forgebit NEW: druga wersja motywu Forgebit. Podmienia tylko belki sekcji, światło, nasadki i wskaźniki;
// resztę rysuje wspólny kod Forgebita. Usunięcie = ten moduł, gałęzie rt.forgeNew i wpis w loadBuiltInPacks().
#include "Widgets.h"

namespace VibeVolt::Ui::ForgeNew {
constexpr const char* kPackId = "builtin-forgebit-new";
constexpr const char* kOldPackId = "builtin-forgebit";

uint32_t valueInk(uint32_t accent);
// Cieniowanie płyty ditherem i belka z nitami; (sx, sy) już na siatce pikseli.
void plate(BLContext& ctx, const ThemeEngine& themes, double sx, double sy, double sw, double sh, const std::string& title, uint32_t accent);
// Światło w szczelinie: jedna kolumna segmentów; zakres modulacji to te same segmenty, tylko mocniej rozświetlone.
void slotLight(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const FaderDrawSpec& s, double fixed, double zero, double full, uint32_t accent);
void cap(BLContext& ctx, double cx, double cy, double w, bool vertical, bool active, uint32_t accent);
void ring(BLContext& ctx, const ThemeEngine& themes, const ResolvedTheme& rt, const KnobDrawSpec& s, double cx, double cy, double rIn, double rOut,
          double a0, double sweep, bool active, uint32_t accent);
// Korpus pokrętła liczony w docelowym rozmiarze (bez skalowania bitmapy), z żłobkami i wskaźnikiem; (cx, cy) na siatce pikseli.
void knob(BLContext& ctx, const ThemeEngine& themes, double cx, double cy, double r, double angle, bool active, uint32_t accent);
}  // namespace VibeVolt::Ui::ForgeNew
