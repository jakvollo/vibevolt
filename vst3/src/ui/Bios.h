#pragma once
#include "Widgets.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace VibeVolt::Ui::Bios {
inline bool active(const ResolvedTheme& rt) {
  return rt.panelStyle == PanelStyle::PixelBios || rt.pbrFinish == PbrFinish::BiosPixelGrid;
}

inline void box(BLContext& ctx, RectF r, uint32_t fill, uint32_t edge, int width = 1) {
  const double x = std::round(r.x), y = std::round(r.y);
  const double w = std::round(r.right()) - x, h = std::round(r.bottom()) - y;
  ctx.set_fill_style(BLRgba32(edge));
  ctx.fill_rect(x,y,w,h);
  ctx.set_fill_style(BLRgba32(fill));
  ctx.fill_rect(x+width,y+width,w-2*width,h-2*width);
}

// Small controls share a seven-row bitmap grid with the text.
inline void icon(BLContext& ctx, IconKind kind, double cx, double cy, int scale, uint32_t ink) {
  std::array<unsigned,7> rows{};
  switch (kind) {
    case IconKind::Play:       rows={32,48,60,63,60,48,32}; break;
    case IconKind::Stop:       rows={127,127,127,127,127,127,127}; break;
    case IconKind::Pause:      rows.fill(54); break;
    case IconKind::SpeakerOn:  rows={8,25,58,122,58,25,8}; break;
    case IconKind::SpeakerOff: rows={8,24,61,122,61,24,8}; break;
    case IconKind::Help:       rows={62,65,1,6,8,0,8}; break;
    case IconKind::Gear:       rows={8,62,54,99,54,62,8}; break;
    case IconKind::SyncStep:  rows={8,93,93,8,93,93,8}; break;
    case IconKind::Sync:       rows={2,63,66,0,33,126,32}; break;
    case IconKind::Macro:      rows={34,42,106,42,46,58,34}; break;
    case IconKind::ChevLeft:   rows={4,8,16,32,16,8,4}; break;
    case IconKind::ChevRight:  rows={16,8,4,2,4,8,16}; break;
    case IconKind::ChevDown:   rows={0,65,34,20,8,0,0}; break;
    case IconKind::Save:       rows={126,82,83,65,93,93,127}; break;
    case IconKind::Undo:       rows={16,32,126,33,17,1,14}; break;
    case IconKind::Redo:       rows={4,2,63,66,68,64,56}; break;
    default: drawIcon(ctx,kind,cx,cy,7*scale,ink); return;
  }
  ctx.set_fill_style(BLRgba32(ink));
  for (int y=0;y<7;++y)
    for (int x=0;x<7;++x)
      if (rows[y] & (64u>>x))
        ctx.fill_rect(std::round(cx-3.5*scale)+x*scale,std::round(cy-3.5*scale)+y*scale,scale,scale);
}

inline void socket(BLContext& ctx,double x,double y,uint32_t ring,bool plugged) {
  const int cx = int(std::round(x)), cy = int(std::round(y));
  for (int j=-5;j<=5;++j) for (int i=-5;i<=5;++i) {
    const int d=i*i+j*j;
    if (d>28) continue;
    const uint32_t color=d>=21 ? 0xff526078u : d>=13 ? ring :
                         (plugged && d<=5 ? ring : 0xff04060au);
    ctx.set_fill_style(BLRgba32(color));
    ctx.fill_rect(cx+2*i-1,cy+2*j-1,2,2);
  }
}
} // namespace VibeVolt::Ui::Bios
