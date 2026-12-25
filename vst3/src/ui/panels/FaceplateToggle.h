#pragma once
#include "../Orbit.h"
#include "../Skin.h"
#include "../UiApp.h"
#include <cmath>

namespace VibeVolt::Ui {
// The toggle belongs to the editor instance, outside preset and automation state.
inline void drawFaceplateToggle(UiApp& app, BLContext& ctx, const RectF& r,
                                const std::string& id, bool lightPlate, bool pixel, bool& flipped,
                                uint32_t orbitAccent = 0, const ResolvedTheme* skinned = nullptr) {
    const auto key = id + ".darkmode";
    const RectF dmR{r.right() - 25.0, r.y + 4.0, 20.0, 20.0};
    const bool hov = (app.isHovered(key));
    if (skinned) {
      skinned->skin->faceplateToggle(ctx, *skinned, dmR, lightPlate, hov);
    } else if (orbitAccent) {
      // Orbit: a star lights the hull, a crescent sends it back into shadow.
      Orbit::plate(ctx, dmR, lightPlate, hov, orbitAccent);
      const double cx = dmR.cx(), cy = dmR.cy() - 0.5;
      if (!lightPlate) {
        const uint32_t ray = Orbit::tint(orbitAccent, 0.55f);
        Orbit::line(ctx, cx - 7.0, cy, cx + 7.0, cy, Orbit::alpha(ray, 190));
        Orbit::line(ctx, cx, cy - 7.0, cx, cy + 7.0, Orbit::alpha(ray, 190));
        ctx.fill_circle(cx, cy, 3.2, BLRgba32(Orbit::tint(orbitAccent, 0.8f)));
      } else {
        ctx.fill_circle(cx - 0.5, cy, 5.0, BLRgba32(0xFFDDE4F8u));
        ctx.fill_circle(cx + 2.2, cy - 1.4, 4.4, BLRgba32(0xFF141A2Fu));
        ctx.fill_circle(cx + 4.6, cy - 3.6, 1.1, BLRgba32(Orbit::tint(orbitAccent, 0.5f)));
      }
    } else if (pixel) {
      const double sx = snapPx(dmR.x), sy = snapPx(dmR.y);
      drawHardpixelRectBevel(ctx, sx, sy, 20.0, 20.0,
                             hov ? 0xFF343C47u : 0xFF21262Eu,
                             hov ? 0xFFFBBF24u : 0xFF56606Du,
                             0xFF0E1115u, 0xFF080A0Du, false);
      const double cx = sx + 10.0, cy = sy + 10.0;
      if (!lightPlate) {
        // Crisp 1:1 hardpixel Sun icon
        ctx.set_fill_style(BLRgba32(0xFFFBBF24u));
        ctx.fill_rect(cx - 2.0, cy - 2.0, 4.0, 4.0);
        ctx.set_fill_style(BLRgba32(0xFFFDE68Au));
        ctx.fill_rect(cx - 1.0, cy - 6.0, 2.0, 2.0);
        ctx.fill_rect(cx - 1.0, cy + 4.0, 2.0, 2.0);
        ctx.fill_rect(cx - 6.0, cy - 1.0, 2.0, 2.0);
        ctx.fill_rect(cx + 4.0, cy - 1.0, 2.0, 2.0);
        ctx.fill_rect(cx - 4.0, cy - 4.0, 1.0, 1.0);
        ctx.fill_rect(cx + 3.0, cy - 4.0, 1.0, 1.0);
        ctx.fill_rect(cx - 4.0, cy + 3.0, 1.0, 1.0);
        ctx.fill_rect(cx + 3.0, cy + 3.0, 1.0, 1.0);
      } else {
        // Crisp 1:1 hardpixel Crescent Moon + pixel star
        ctx.set_fill_style(BLRgba32(0xFFF4EFE4u));
        ctx.fill_rect(cx - 4.0, cy - 4.0, 5.0, 2.0);
        ctx.fill_rect(cx - 5.0, cy - 2.0, 3.0, 4.0);
        ctx.fill_rect(cx - 4.0, cy + 2.0, 5.0, 2.0);
        ctx.fill_rect(cx + 1.0, cy + 1.0, 2.0, 2.0);
        ctx.set_fill_style(BLRgba32(0xFFFDE68Au));
        ctx.fill_rect(cx + 3.0, cy - 4.0, 2.0, 2.0);
      }
    } else {
      const uint32_t bgCol = lightPlate ? (hov ? 0xFF334155u : 0xFF1E293Bu) : (hov ? 0xFF283548u : 0xFF0F172Au);
      ctx.set_fill_style(BLRgba32(bgCol));
      ctx.fill_round_rect(dmR.x, dmR.y, dmR.w, dmR.h, 5.0);
      ctx.set_stroke_style(BLRgba32(hov ? 0xFFFBBF24u : (lightPlate ? 0xFF475569u : 0xFF64748Bu)));
      ctx.set_stroke_width(1.0);
      ctx.stroke_round_rect(dmR.x + 0.5, dmR.y + 0.5, dmR.w - 1.0, dmR.h - 1.0, 5.0);
      const double cx = dmR.cx(), cy = dmR.cy();
      if (!lightPlate) {
        // Vector Sun icon (switch to Light aluminum faceplate)
        ctx.set_fill_style(BLRgba32(0xFFFBBF24u));
        ctx.fill_circle(cx, cy, 3.6);
        ctx.set_stroke_style(BLRgba32(0xFFFDE68Au));
        ctx.set_stroke_width(1.25);
        for (int k = 0; k < 8; ++k) {
          const double a = k * 0.7853981633974483;
          ctx.stroke_line(cx + std::cos(a) * 5.2, cy + std::sin(a) * 5.2, cx + std::cos(a) * 7.2, cy + std::sin(a) * 7.2);
        }
      } else {
        // Vector Crescent Moon + star icon (switch to Dark / Theme faceplate)
        ctx.set_fill_style(BLRgba32(0xFFF8FAFCu));
        ctx.fill_circle(cx - 0.8, cy + 0.2, 5.0);
        ctx.set_fill_style(BLRgba32(bgCol));
        ctx.fill_circle(cx + 2.0, cy - 1.4, 4.3);
        ctx.set_fill_style(BLRgba32(0xFFFDE68Au));
        ctx.fill_circle(cx + 4.4, cy - 4.0, 1.1);
      }
    }
    app.registerCustomHit(dmR, key,
        lightPlate ? app.tr("Switch to dark panel / theme", "Przełącz na ciemny panel / motyw")
                   : app.tr("Switch to light aluminum", "Przełącz na jasny panel aluminiowy"),
        "", [&app, &flipped](double, double, int btn, Modifiers) {
          if (btn == 0) { flipped = !flipped; app.markDirty(); }
        });
}
} // namespace VibeVolt::Ui
