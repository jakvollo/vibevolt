#pragma once
#include "Widgets.h"
#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui::Plotter {
constexpr uint32_t paper = 0xffefe7cdu, ink = 0xff0a2427u, rule = 0xff50706bu;

inline void panel(BLContext& ctx, const ThemeEngine& themes, const RectF& r,
                  const std::string& title, uint32_t accent) {
  ctx.save();
  ctx.set_fill_style(BLRgba32(0xff102d30u));
  ctx.fill_rect(r.x,r.y,r.w,r.h);
  ctx.set_stroke_style(BLRgba32(rule));
  ctx.set_stroke_width(1);
  ctx.stroke_rect(r.x+.5,r.y+.5,r.w-1,r.h-1);
  // One continuous drafting grid across adjacent panel surfaces.
  ctx.set_fill_style(BLRgba32(0x28598980u));
  for (double y=std::ceil((r.y+6)/16)*16;y<r.bottom()-3;y+=16)
    for (double x=std::ceil((r.x+3)/16)*16;x<r.right()-3;x+=16)
      ctx.fill_rect(x,y,1.5,1.5);
  if (!title.empty() && r.w>38) {
    const auto face=themes.makeMonoFont(9.4f,true);
    const double tip=r.x+std::min(r.w-14,measureTextWidth(face,title)+20);
    BLPath tab;
    tab.move_to(r.x,r.y); tab.line_to(tip+12,r.y);
    tab.line_to(tip,r.y+19); tab.line_to(r.x,r.y+19); tab.close();
    ctx.set_fill_style(BLRgba32(paper));
    ctx.fill_path(tab);
    drawText(ctx,face,title,r.x+8,r.y+9.5,tip-r.x-10,ink,TextAlign::Left);
    ctx.set_stroke_style(BLRgba32(accent));
    ctx.set_stroke_width(2);
    for (double x=tip+4;x+10<r.right()-3 && x<=tip+14;x+=5)
      ctx.stroke_line(x,r.y+18,x+10,r.y+2);
  }
  ctx.set_stroke_style(BLRgba32(0xff93b3a5u));
  ctx.stroke_line(r.right()-10,r.bottom()-6,r.right()-2,r.bottom()-6);
  ctx.stroke_line(r.right()-6,r.bottom()-10,r.right()-6,r.bottom()-2);
  ctx.restore();
}

inline void dial(BLContext& ctx,double cx,double cy,double r,double angle,bool active) {
  ctx.save();
  ctx.translate(cx,cy);
  ctx.rotate(angle);
  ctx.set_fill_style(BLRgba32(active ? 0xffffffffu : paper));
  ctx.fill_circle(0,0,r*.91);
  ctx.set_fill_style(BLRgba32(ink));
  BLPath needle;
  needle.move_to(r*.94,0);needle.line_to(-r*.48,r*.30);
  needle.line_to(-r*.26,0);needle.line_to(-r*.48,-r*.30);needle.close();
  ctx.fill_path(needle);
  ctx.set_fill_style(BLRgba32(0xffef633eu));
  ctx.fill_circle(0,0,r*.13);
  ctx.restore();
}

inline void slider(BLContext& ctx,double x,double y,double w,double h) {
  ctx.set_fill_style(BLRgba32(paper));
  ctx.fill_rect(x,y,w,h);
  ctx.set_fill_style(BLRgba32(ink));
  ctx.fill_rect(x+3,y+h*.5-1,w-6,2);
  ctx.set_fill_style(BLRgba32(0xffef633eu));
  ctx.fill_rect(x+w*.5-2,y,4,h);
}

inline void button(BLContext& ctx,const ThemeEngine& themes,const ButtonDrawSpec& s,uint32_t accent) {
  const auto& r=s.rect;
  const uint32_t fill=s.active ? ThemeEngine::blendColor(paper,accent,.30f) : ink;
  ctx.set_fill_style(BLRgba32(fill));
  ctx.fill_rect(r.x,r.y,r.w,r.h);
  ctx.set_stroke_style(BLRgba32(s.hovered ? paper : s.active ? accent : rule));
  ctx.set_stroke_width(1);
  ctx.stroke_rect(r.x+.5,r.y+.5,r.w-1,r.h-1);
  drawText(ctx,themes.makeMonoFont(s.fontSize,true),s.text,r.cx(),r.cy(),r.w-4,
           s.active ? ink : paper,TextAlign::Center);
}
} // namespace VibeVolt::Ui::Plotter
