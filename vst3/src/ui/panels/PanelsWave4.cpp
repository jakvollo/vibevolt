#include "../Bios.h"
#include "../Orbit.h"
#include "../Skin.h"
#include "../UiApp.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace VibeVolt::Ui {

namespace {

inline BLRgba32 col(uint32_t argb) noexcept { return BLRgba32(SkinTone::map(argb)); }

// ============================================================================
// Exact 32 Yahaha XD7 YM21280 Operator Topologies (1:1 with xd7Panel.ts)
// ============================================================================

struct Xd7AlgSpec {
  int id;
  std::vector<int> carriers;
  int fbSrc; // 0 = none
  int fbDst;
  std::vector<std::pair<int, int>> edges;
  std::array<std::pair<int, int>, 7> pos; // 1-indexed op -> [col, row]
};

const std::vector<Xd7AlgSpec>& xd7Algorithms() {
  static const std::vector<Xd7AlgSpec> kAlgs = {
      {1,  {3, 1}, 6, 6, {{6, 5}, {5, 4}, {4, 3}, {2, 1}}, {{{0, 0}, {1, 3}, {1, 2}, {0, 3}, {0, 2}, {0, 1}, {0, 0}}}},
      {2,  {3, 1}, 2, 2, {{6, 5}, {5, 4}, {4, 3}, {2, 1}}, {{{0, 0}, {1, 3}, {1, 2}, {0, 3}, {0, 2}, {0, 1}, {0, 0}}}},
      {3,  {4, 1}, 6, 6, {{6, 5}, {5, 4}, {3, 2}, {2, 1}}, {{{0, 0}, {1, 2}, {1, 1}, {1, 0}, {0, 2}, {0, 1}, {0, 0}}}},
      {4,  {4, 1}, 4, 6, {{6, 5}, {5, 4}, {3, 2}, {2, 1}}, {{{0, 0}, {1, 2}, {1, 1}, {1, 0}, {0, 2}, {0, 1}, {0, 0}}}},
      {5,  {5, 3, 1}, 6, 6, {{6, 5}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 1}, {2, 0}, {1, 1}, {1, 0}, {0, 1}, {0, 0}}}},
      {6,  {5, 3, 1}, 5, 6, {{6, 5}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 1}, {2, 0}, {1, 1}, {1, 0}, {0, 1}, {0, 0}}}},
      {7,  {3, 1}, 6, 6, {{6, 5}, {5, 3}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {0, 2}, {1, 1}, {0, 1}, {0, 0}}}},
      {8,  {3, 1}, 4, 4, {{6, 5}, {5, 3}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {0, 2}, {1, 1}, {0, 1}, {0, 0}}}},
      {9,  {3, 1}, 2, 2, {{6, 5}, {5, 3}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {0, 2}, {1, 1}, {0, 1}, {0, 0}}}},
      {10, {4, 1}, 3, 3, {{6, 4}, {5, 4}, {3, 2}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {2, 0}, {0, 2}, {1, 1}, {0, 1}}}},
      {11, {4, 1}, 6, 6, {{6, 4}, {5, 4}, {3, 2}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {2, 0}, {0, 2}, {1, 1}, {0, 1}}}},
      {12, {3, 1}, 2, 2, {{6, 3}, {5, 3}, {4, 3}, {2, 1}}, {{{0, 0}, {3, 1}, {3, 0}, {1, 1}, {2, 0}, {1, 0}, {0, 0}}}},
      {13, {3, 1}, 6, 6, {{6, 3}, {5, 3}, {4, 3}, {2, 1}}, {{{0, 0}, {3, 1}, {3, 0}, {1, 1}, {2, 0}, {1, 0}, {0, 0}}}},
      {14, {3, 1}, 6, 6, {{6, 4}, {5, 4}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {0, 2}, {0, 1}, {1, 0}, {0, 0}}}},
      {15, {3, 1}, 2, 2, {{6, 4}, {5, 4}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {0, 2}, {0, 1}, {1, 0}, {0, 0}}}},
      {16, {1},    6, 6, {{6, 5}, {5, 1}, {4, 3}, {3, 1}, {2, 1}}, {{{0, 0}, {1, 2}, {2, 1}, {1, 1}, {1, 0}, {0, 1}, {0, 0}}}},
      {17, {1},    2, 2, {{6, 5}, {5, 1}, {4, 3}, {3, 1}, {2, 1}}, {{{0, 0}, {1, 2}, {2, 1}, {1, 1}, {1, 0}, {0, 1}, {0, 0}}}},
      {18, {1},    3, 3, {{6, 5}, {5, 4}, {4, 1}, {3, 1}, {2, 1}}, {{{0, 0}, {1, 3}, {2, 2}, {1, 2}, {0, 2}, {0, 1}, {0, 0}}}},
      {19, {5, 4, 1}, 6, 6, {{6, 5}, {6, 4}, {3, 2}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {2, 0}, {1, 2}, {0, 2}, {0, 1}}}},
      {20, {4, 2, 1}, 3, 3, {{6, 4}, {5, 4}, {3, 2}, {3, 1}}, {{{0, 0}, {3, 1}, {2, 1}, {2, 0}, {0, 1}, {1, 0}, {0, 0}}}},
      {21, {5, 4, 2, 1}, 3, 3, {{6, 5}, {6, 4}, {3, 2}, {3, 1}}, {{{0, 0}, {3, 1}, {2, 1}, {2, 0}, {1, 1}, {0, 1}, {0, 0}}}},
      {22, {5, 4, 3, 1}, 6, 6, {{6, 5}, {6, 4}, {6, 3}, {2, 1}}, {{{0, 0}, {3, 1}, {3, 0}, {2, 1}, {1, 1}, {0, 1}, {1, 0}}}},
      {23, {5, 4, 2, 1}, 6, 6, {{6, 5}, {6, 4}, {3, 2}}, {{{0, 0}, {3, 1}, {2, 1}, {2, 0}, {1, 1}, {0, 1}, {0, 0}}}},
      {24, {5, 4, 3, 2, 1}, 6, 6, {{6, 5}, {6, 4}, {6, 3}}, {{{0, 0}, {4, 1}, {3, 1}, {2, 1}, {1, 1}, {0, 1}, {1, 0}}}},
      {25, {5, 4, 3, 2, 1}, 6, 6, {{6, 5}, {6, 4}}, {{{0, 0}, {4, 1}, {3, 1}, {2, 1}, {1, 1}, {0, 1}, {0, 0}}}},
      {26, {4, 2, 1}, 6, 6, {{6, 4}, {5, 4}, {3, 2}}, {{{0, 0}, {3, 1}, {2, 1}, {2, 0}, {0, 1}, {1, 0}, {0, 0}}}},
      {27, {4, 2, 1}, 3, 3, {{6, 4}, {5, 4}, {3, 2}}, {{{0, 0}, {3, 1}, {2, 1}, {2, 0}, {0, 1}, {1, 0}, {0, 0}}}},
      {28, {6, 3, 1}, 5, 5, {{5, 4}, {4, 3}, {2, 1}}, {{{0, 0}, {2, 2}, {2, 1}, {1, 2}, {1, 1}, {1, 0}, {0, 2}}}},
      {29, {5, 3, 2, 1}, 6, 6, {{6, 5}, {4, 3}}, {{{0, 0}, {3, 1}, {2, 1}, {1, 1}, {1, 0}, {0, 1}, {0, 0}}}},
      {30, {6, 3, 2, 1}, 5, 5, {{5, 4}, {4, 3}}, {{{0, 0}, {3, 2}, {2, 2}, {1, 2}, {1, 1}, {1, 0}, {0, 2}}}},
      {31, {5, 4, 3, 2, 1}, 6, 6, {{6, 5}}, {{{0, 0}, {4, 1}, {3, 1}, {2, 1}, {1, 1}, {0, 1}, {0, 0}}}},
      {32, {6, 5, 4, 3, 2, 1}, 6, 6, {}, {{{0, 0}, {5, 0}, {4, 0}, {3, 0}, {2, 0}, {1, 0}, {0, 0}}}},
  };
  return kAlgs;
}

void drawXd7Topology(BLContext& ctx, const ThemeEngine& themes, int algNum, const RectF& r, bool isMini) {
  const auto& algs = xd7Algorithms();
  const auto& alg = algs[static_cast<size_t>(std::clamp(algNum - 1, 0, 31))];

  int maxC = 0, maxR = 0;
  for (int op = 1; op <= 6; ++op) {
    maxC = std::max(maxC, alg.pos[static_cast<size_t>(op)].first);
    maxR = std::max(maxR, alg.pos[static_cast<size_t>(op)].second);
  }
  const double padL = isMini ? 5.0 : 10.0;
  const double padR = isMini ? 9.0 : 14.0;
  const double padT = isMini ? 5.0 : 8.0;
  const double padB = isMini ? 5.0 : 7.0;
  const double busReserve = isMini ? 4.5 : 6.5;
  const double availW = std::max(10.0, r.w - padL - padR);
  const double availH = std::max(10.0, r.h - padT - padB - busReserve);

  const double bh = std::clamp((availH - maxR * 4.0) / (maxR + 1), 8.5, isMini ? 14.0 : 18.0);
  const double bw = std::clamp((availW - maxC * 5.0) / (maxC + 1), 12.0, isMini ? 22.0 : 28.0);
  const double xStep = (maxC == 0) ? 0.0 : std::min(bw * 1.55, (availW - bw) / maxC);
  const double yStep = (maxR == 0) ? 0.0 : std::min(bh * 1.50, (availH - bh) / maxR);
  const double usedW = maxC * xStep + bw;
  const double usedH = maxR * yStep + bh;
  const double cx0 = r.x + padL + (availW - usedW) * 0.5 + bw * 0.5;
  // Center the operator topology vertically inside the display (including carrier bus allowance)
  const double cy0 = r.y + padT + (availH - usedH) * 0.5 + bh * 0.5;
  const double centeredBusY = std::min(r.bottom() - (isMini ? 2.5 : 3.5),
                                       cy0 + maxR * yStep + bh * 0.5 + (isMini ? 3.5 : 5.0));

  auto pt = [&](int op) -> std::pair<double, double> {
    const auto [c, rw] = alg.pos[static_cast<size_t>(op)];
    return {cx0 + c * xStep, cy0 + rw * yStep};
  };

  const bool isForgebitAlg = isHardpixelFontModeActive();
  if (isForgebitAlg) {
    const double sbh = std::max(9.0, std::floor(bh));
    const double sbw = std::max(12.0, std::floor(bw));
    auto ptPix = [&](int op) -> std::pair<double, double> {
      const auto [c, rw] = alg.pos[static_cast<size_t>(op)];
      return {snapPx(cx0 + c * xStep), snapPx(cy0 + rw * yStep)};
    };
    const double busY = snapPx(centeredBusY);
    const EnamelRamp carEnamel = makeIndustrialEnamelRamp(0xFF10B981u);
    const EnamelRamp modEdgeEnamel = makeIndustrialEnamelRamp(0xFF5EEAD4u);
    const EnamelRamp fbEnamel = makeIndustrialEnamelRamp(0xFFF59E0Bu);
    const double lineT = isMini ? 1.0 : 2.0;
    const double halfT = std::floor(lineT * 0.5);

    // Carrier bus lines (crisp orthogonal integer rectangles)
    double minCx = 1e9, maxCx = -1e9;
    ctx.set_fill_style(col(carEnamel.base));
    for (int c : alg.carriers) {
      auto [px, py] = ptPix(c);
      minCx = std::min(minCx, px);
      maxCx = std::max(maxCx, px);
      const double y0 = snapPx(py + sbh * 0.5);
      ctx.fill_rect(px - halfT, y0, lineT, std::max(1.0, busY - y0 + lineT));
    }
    if (alg.carriers.size() > 1) {
      ctx.fill_rect(minCx - halfT, busY, std::max(lineT, maxCx - minCx + lineT), lineT);
    }

    // Modulation edges (orthogonal pixel routing buses)
    ctx.set_fill_style(col(modEdgeEnamel.led));
    for (const auto& [src, dst] : alg.edges) {
      auto [x1, y1] = ptPix(src);
      auto [x2, y2] = ptPix(dst);
      const double sy = snapPx(y1 + sbh * 0.5);
      const double dy = snapPx(y2 - sbh * 0.5);
      if (std::abs(x1 - x2) <= 1.0) {
        ctx.fill_rect(x1 - halfT, std::min(sy, dy), lineT, std::max(1.0, std::abs(dy - sy)));
      } else {
        const double my = snapPx((sy + dy) * 0.5);
        ctx.fill_rect(x1 - halfT, std::min(sy, my), lineT, std::max(1.0, std::abs(my - sy) + lineT));
        ctx.fill_rect(std::min(x1, x2) - halfT, my - halfT, std::max(lineT, std::abs(x2 - x1) + lineT), lineT);
        ctx.fill_rect(x2 - halfT, std::min(my, dy), lineT, std::max(1.0, std::abs(dy - my) + lineT));
      }
    }

    // Feedback loop (amber pixel bus)
    if (alg.fbSrc > 0) {
      auto [x1, y1] = ptPix(alg.fbSrc);
      auto [x2, y2] = ptPix(alg.fbDst);
      const double sx = snapPx(x1 + sbw * 0.5);
      const double rx = snapPx(std::max(x1, x2) + sbw * 0.5 + (isMini ? 4.0 : 6.0));
      const double ty = snapPx(y2 - sbh * 0.5 - (isMini ? 3.0 : 4.0));
      const double topDst = snapPx(y2 - sbh * 0.5);
      ctx.set_fill_style(col(fbEnamel.led));
      ctx.fill_rect(std::min(sx, rx), y1 - halfT, std::max(lineT, std::abs(rx - sx) + lineT), lineT);
      ctx.fill_rect(rx - halfT, std::min(ty, y1), lineT, std::max(1.0, std::abs(y1 - ty) + lineT));
      ctx.fill_rect(std::min(x2, rx) - halfT, ty - halfT, std::max(lineT, std::abs(rx - x2) + lineT), lineT);
      ctx.fill_rect(x2 - halfT, std::min(ty, topDst), lineT, std::max(1.0, std::abs(topDst - ty)));
    }

    // 6 Hardpixel Beveled Steel/Enamel Operator Boxes
    for (int op = 1; op <= 6; ++op) {
      auto [px, py] = ptPix(op);
      const bool isC = std::find(alg.carriers.begin(), alg.carriers.end(), op) != alg.carriers.end();
      const double rx = snapPx(px - sbw * 0.5);
      const double ry = snapPx(py - sbh * 0.5);
      if (isC) {
        drawHardpixelRectBevel(ctx, rx, ry, sbw, sbh, carEnamel.base, carEnamel.hi, carEnamel.dark, 0xFF07090Cu, false);
      } else {
        drawHardpixelRectBevel(ctx, rx, ry, sbw, sbh, 0xFF172622u, 0xFF3E6A5Cu, 0xFF0B1412u, 0xFF07090Cu, false);
      }
      drawHardpixelText(ctx, 8.0f, std::to_string(op), rx + sbw * 0.5, ry + sbh * 0.5, sbw - 2.0,
                        isC ? carEnamel.inkOnBase : 0xFFEAF6F2u, 1);
    }
    return;
  }

  // Carrier bus line (emerald)
  const double busY = centeredBusY;
  double minCx = 1e9, maxCx = -1e9;
  ctx.set_stroke_style(col(0xFF10B981u));
  ctx.set_stroke_width(isMini ? 1.3 : 1.7);
  for (int c : alg.carriers) {
    auto [px, py] = pt(c);
    minCx = std::min(minCx, px);
    maxCx = std::max(maxCx, px);
    ctx.stroke_line(px, py + bh * 0.5, px, busY);
  }
  if (alg.carriers.size() > 1) {
    ctx.stroke_line(minCx, busY, maxCx, busY);
  }

  // Modulation edges (bright cyan-teal)
  ctx.set_stroke_style(col(0xFF5EEAD4u));
  ctx.set_stroke_width(isMini ? 1.3 : 1.6);
  for (const auto& [src, dst] : alg.edges) {
    auto [x1, y1] = pt(src);
    auto [x2, y2] = pt(dst);
    const double sy = y1 + bh * 0.5;
    const double dy = y2 - bh * 0.5;
    if (std::abs(x1 - x2) <= 1.0) {
      ctx.stroke_line(x1, sy, x2, dy);
    } else {
      const double my = (sy + dy) * 0.5;
      BLPath p;
      p.move_to(x1, sy);
      p.line_to(x1, my);
      p.line_to(x2, my);
      p.line_to(x2, dy);
      ctx.stroke_path(p);
    }
  }

  // Feedback loop (amber)
  if (alg.fbSrc > 0) {
    auto [x1, y1] = pt(alg.fbSrc);
    auto [x2, y2] = pt(alg.fbDst);
    const double sx = x1 + bw * 0.5;
    const double rx = std::max(x1, x2) + bw * 0.5 + (isMini ? 4.5 : 6.0);
    const double ty = y2 - bh * 0.5 - (isMini ? 3.0 : 4.0);
    BLPath fb;
    fb.move_to(sx, y1);
    fb.line_to(rx, y1);
    fb.line_to(rx, ty);
    fb.line_to(x2, ty);
    fb.line_to(x2, y2 - bh * 0.5);
    ctx.set_stroke_style(col(0xFFF59E0Bu));
    ctx.set_stroke_width(isMini ? 1.25 : 1.55);
    ctx.stroke_path(fb);
  }

  // 6 Operator Boxes
  const BLFont f = themes.makeMonoFont(static_cast<float>(std::clamp(bh - 2.0, 7.5, 11.0)), true);
  for (int op = 1; op <= 6; ++op) {
    auto [px, py] = pt(op);
    const bool isC = std::find(alg.carriers.begin(), alg.carriers.end(), op) != alg.carriers.end();
    const double rx = px - bw * 0.5;
    const double ry = py - bh * 0.5;
    ctx.set_fill_style(col(isC ? 0xFF10B981u : 0xFF0F2B23u));
    ctx.fill_round_rect(rx, ry, bw, bh, 2.2);
    ctx.set_stroke_style(col(isC ? 0xFFA7F3D0u : 0xFF34D399u));
    ctx.set_stroke_width(isMini ? 1.0 : 1.3);
    ctx.stroke_round_rect(rx + 0.5, ry + 0.5, bw - 1.0, bh - 1.0, 2.2);
    drawText(ctx, f, std::to_string(op), px, py, bw, isC ? 0xFF021C12u : 0xFFFFFFFFu, TextAlign::Center);
  }
}

} // namespace

// ============================================================================
// 12. Yahaha XD7 (16x2 LCD + OLED Alg + 4x4 Foreground Picker + Interactive EG Curve)
// ============================================================================

void UiApp::renderXd7Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "xd7";
  const bool sheet = rt.skin && rt.skin->sheet;
  const uint32_t xdTeal = 0xFF2EC4B6u;
  const double gap = rt.panelGap;
  const double topH = 148.0;
  const double botH = r.h - topH - gap;

  const int curAlg = std::clamp(static_cast<int>(std::llround(model_.getNum(id, "algorithm", 5.0))), 1, 32);
  const int fb = static_cast<int>(std::llround(model_.getNum(id, "feedback", 6.0)));
  const std::string rev = model_.getStr(id, "revision", "mk1_12bit");
  const std::string opPfx = "op" + std::to_string(xd7SelectedOp_) + ".";

  // TOP DECK: LCD (24%) | GLOBAL FM CONTROLS (48%) | OLED ALGORITHM UNIT (28%)
  const double tw = r.w - 2.0 * gap;
  const double wLcd = tw * 0.24;
  const double wGlb = tw * 0.48;
  const double wAlg = tw - wLcd - wGlb;
  const RectF cLcd{r.x, r.y, wLcd, topH};
  const RectF cGlb{cLcd.right() + gap, r.y, wGlb, topH};
  const RectF cAlg{cGlb.right() + gap, r.y, wAlg, topH};

  // 16×2 Backlit Green LCD / Glossy OLED
  drawSectionWithTip(ctx, rt, cLcd, "6-OP FM · DISPLAY",
                     tr("YM21280 6-operator phase-modulation FM engine & patch display", "6-operatorowy silnik FM z modulacją fazy YM21280 i wyświetlaczem patcha"), xdTeal);
  {
    const RectF lcd{cLcd.x + 10.0, cLcd.y + 28.0, cLcd.w - 20.0, cLcd.h - 38.0};
    drawOledWindow(ctx, rt, lcd, xdTeal, 5.0, false);

    const int opLvl = static_cast<int>(std::llround(model_.getNum(id, opPfx + "level", 99.0)));
    const double opRat = model_.getNum(id, opPfx + "ratio", 1.0);
    char l1[64]{}, l2[64]{};
    std::snprintf(l1, sizeof(l1), "ALG:%02d  FB:%d  %s", curAlg, fb, rev == "mk1_12bit" ? "12-BIT" : "16-BIT");
    std::snprintf(l2, sizeof(l2), "OP%d  LVL:%02d  RATIO:%.2f", xd7SelectedOp_, opLvl, opRat);
    drawText(ctx, themes_.makeMonoFont(11.5f, true), l1, lcd.x + 12.0, lcd.y + 34.0, lcd.w - 24.0, 0xFF6EE7B7u, TextAlign::Left);
    drawText(ctx, themes_.makeMonoFont(11.5f, true), l2, lcd.x + 12.0, lcd.y + 68.0, lcd.w - 24.0, 0xFFA7F3D0u, TextAlign::Left);
  }

  // GLOBAL FM CONTROLS
  drawSectionCard(ctx, themes_, rt, cGlb, "GLOBAL FM & LFO", xdTeal);
  {
    const RectF in = cGlb.inset(8.0, 26.0);
    const bool synced = model_.getBool(id, "lfoSync", false);
    drawAndRegisterActionButton(ctx, rt, {in.right() - 52.0, in.y - 2.0, 52.0, 16.0}, id + ".lfoSync", "SYNC", synced, xdTeal,
                                "LFO BPM Sync", "", [this, synced]() { model_.setInstrumentParam("xd7", "lfoSync", Dsp::ParamVal::fromBool(!synced)); }, 7.4f, true);
    const double cw5 = (in.w - 108.0) / 5.0;
    const double ky = in.y + 16.0;
    const double kh = in.h - 18.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw5, kh}, id + ".feedback", "FEEDBACK", tr("Modulator feedback (0–7)", "Sprzężenie zwrotne modulatora (0–7)"), false, xdTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + cw5, ky, cw5, kh}, id + ".transpose", "TRANSPOSE", "Transpozycja (-24..+24)", true, xdTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw5, ky, cw5, kh}, id + ".lfoSpeed", "LFO SPD", tr("LFO rate", "Prędkość LFO"), false, xdTeal,
                        [synced](double v) { return synced ? formatBpmDivision(v / 99.0) : formatLfoHzRange(v / 99.0, 0.08, 28.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw5, ky, cw5, kh}, id + ".lfoPmd", "PITCH MOD", tr("Vibrato depth (LFO PMD)", "Głębokość vibrato (LFO PMD)"), false, xdTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * cw5, ky, cw5, kh}, id + ".lfoAmd", "AMP MOD", tr("Tremolo depth (LFO AMD)", "Głębokość tremolo (LFO AMD)"), false, xdTeal);
    drawAndRegisterSelector(ctx, rt, {in.right() - 102.0, in.y + 20.0, 102.0, in.h - 24.0}, id + ".lfoWave", "LFO WAVE",
                            {{"tri", "TRI"}, {"sine", "SIN"}, {"saw", "SAW"}, {"square", "SQR"}, {"sh", "S&H"}},
                            !sheet, tr("LFO waveform", "Kształt LFO"), xdTeal, sheet ? 2 : 1);
  }

  // INTEGRATED OLED ALGORITHM UNIT + PREV / 4×4 PICKER TRIGGER / NEXT
  drawSectionCard(ctx, themes_, rt, cAlg, "FM ALGORITHM TOPOLOGY (32)", xdTeal);
  {
    const RectF oled{cAlg.x + 10.0, cAlg.y + 24.0, cAlg.w - 20.0, cAlg.h - 56.0};
    drawOledWindow(ctx, rt, oled, xdTeal, 5.0, hoveredId_ == "xd7.alg.open");
    drawXd7Topology(ctx, themes_, curAlg, oled, false);
    registerCustomHit(oled, "xd7.alg.open", "Algorytm FM #" + std::to_string(curAlg),
                      tr("Click to open 4×4 visual picker for all 32 algorithms", "Kliknij aby otworzyć graficzny wybierak 4×4 wszystkich 32 algorytmów"),
                      [this, curAlg](double, double, int btn, Modifiers) {
                        if (btn == 0) {
                          xd7AlgBank_ = (curAlg > 16) ? 1 : 0;
                          setOverlay(overlay_ == OverlayKind::Xd7AlgPicker ? OverlayKind::None : OverlayKind::Xd7AlgPicker);
                        }
                      });

    const double by = oled.bottom() + 5.0;
    drawAndRegisterActionButton(ctx, rt, {oled.x, by, 30.0, 22.0}, "xd7.alg.prev", "<", false, xdTeal,
                                "Poprzedni algorytm (-1)", "", [this, curAlg]() {
                                  model_.setInstrumentParam("xd7", "algorithm", Dsp::ParamVal::fromNumber(curAlg <= 1 ? 32 : curAlg - 1));
                                }, 9.0f, true);
    char aLbl[32]{};
    std::snprintf(aLbl, sizeof(aLbl), "ALG %02d / 32", curAlg);
    drawAndRegisterActionButton(ctx, rt, {oled.x + 34.0, by, oled.w - 68.0, 22.0}, "xd7.alg.pick", aLbl,
                                overlay_ == OverlayKind::Xd7AlgPicker, xdTeal,
                                tr("Select FM algorithm (4×4 grid)", "Wybierz algorytm FM (siatka 4×4)"), tr("Opens full 4×4 algorithm overlay", "Otwiera nakładkę 4×4 na pierwszym planie"),
                                [this, curAlg]() {
                                  xd7AlgBank_ = (curAlg > 16) ? 1 : 0;
                                  setOverlay(overlay_ == OverlayKind::Xd7AlgPicker ? OverlayKind::None : OverlayKind::Xd7AlgPicker);
                                }, 9.2f, true);
    drawAndRegisterActionButton(ctx, rt, {oled.right() - 30.0, by, 30.0, 22.0}, "xd7.alg.next", ">", false, xdTeal,
                                tr("Next algorithm (+1)", "Następny algorytm (+1)"), "", [this, curAlg]() {
                                  model_.setInstrumentParam("xd7", "algorithm", Dsp::ParamVal::fromNumber(curAlg >= 32 ? 1 : curAlg + 1));
                                }, 9.0f, true);
  }

  // BOTTOM DECK: 6 Membrane Operator Tabs + Per-Operator Editor + Live EG Curve + Master Fader
  const double botY = r.y + topH + gap;
  const double wMaster = 76.0;
  const RectF cOpDeck{r.x, botY, r.w - wMaster - gap, botH};
  const RectF cMaster{cOpDeck.right() + gap, botY, wMaster, botH};

  drawSectionCard(ctx, themes_, rt, cOpDeck, "6-OPERATOR FM EDITOR & LIVE ENVELOPE GENERATOR", xdTeal);
  {
    const RectF in = cOpDeck.inset(10.0, 24.0);
    const auto& alg = xd7Algorithms()[static_cast<size_t>(curAlg - 1)];

    // 6 Operator Tabs with CARRIER / MODULATOR badge
    const double tabGap = 6.0;
    const double tabW = (in.w - 5.0 * tabGap) / 6.0;
    for (int op = 1; op <= 6; ++op) {
      const bool isC = std::find(alg.carriers.begin(), alg.carriers.end(), op) != alg.carriers.end();
      const bool on = model_.getBool(id, "op" + std::to_string(op) + ".on", true);
      const std::string tLbl = "OP " + std::to_string(op) + (isC ? " · CAR" : " · MOD") + (on ? "" : " (OFF)");
      drawAndRegisterActionButton(ctx, rt, {in.x + (op - 1) * (tabW + tabGap), in.y, tabW, 28.0},
                                  "xd7.optab." + std::to_string(op), tLbl, xd7SelectedOp_ == op,
                                  isC ? 0xFF10B981u : xdTeal,
                                  "Operator " + std::to_string(op) + (isC ? tr(" (CARRIER — audio output)", " (CARRIER — sygnał wyjściowy)") : tr(" (MODULATOR — shapes timbre)", " (MODULATOR — kształtuje barwę)")),
                                  tr("Click to edit this operator's params and envelope", "Kliknij aby edytować parametry i obwiednię tego operatora"),
                                  [this, op]() { xd7SelectedOp_ = op; dirty_ = true; }, 9.2f, true);
    }

    // Left Column (36%): Operator Pitch/Level/Velocity/Enable
    const double edY = in.y + 38.0;
    const double edH = in.bottom() - edY;
    const double leftW = in.w * 0.36;
    const RectF opLeft{in.x, edY, leftW, edH};
    const RectF opRight{opLeft.right() + 10.0, edY, in.w - leftW - 10.0, edH};

    ctx.set_fill_style(col(0xFF0E121Au));
    ctx.fill_round_rect(opLeft.x, opLeft.y, opLeft.w, opLeft.h, 5.0);
    ctx.set_stroke_style(col(0x22FFFFFFu));
    if (rt.skin) rt.skin->inset(ctx, rt, opLeft, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(opLeft.x + 0.5, opLeft.y + 0.5, opLeft.w - 1.0, opLeft.h - 1.0, 5.0);

    drawAndRegisterSwitch(ctx, rt, {opLeft.x + 12.0, opLeft.y + 12.0, opLeft.w - 24.0, 32.0},
                          id + "." + opPfx + "on", "", std::string(tr("Enable / mute operator ", "Włącz / wycisz operator ")) + std::to_string(xd7SelectedOp_),
                          xdTeal, "OPERATOR " + std::to_string(xd7SelectedOp_) + " ON", "MUTED");

    const double kw2 = (opLeft.w - 16.0) * 0.5;
    const double opTop = sheet ? 50.0 : 56.0, opLow = sheet ? 158.0 : 178.0, opH = sheet ? 104.0 : 108.0;
    drawAndRegisterKnob(ctx, rt, {opLeft.x + 8.0, opLeft.y + opTop, kw2, opH}, id + "." + opPfx + "level", "OUTPUT LVL",
                        tr("Operator output level (0–99)", "Poziom wyjściowy operatora (0–99)"), false, 0xFF10B981u);
    drawAndRegisterKnob(ctx, rt, {opLeft.x + 8.0 + kw2, opLeft.y + opTop, kw2, opH}, id + "." + opPfx + "ratio", "FREQ RATIO",
                        tr("Harmonic frequency ratio (0.50–16.00)", "Stosunek częstotliwości harmonicznej (0.50–16.00)"), false, xdTeal);
    drawAndRegisterKnob(ctx, rt, {opLeft.x + 8.0, opLeft.y + opLow, kw2, opH}, id + "." + opPfx + "detune", "DETUNE",
                        "Mikro-odstrojenie (-7..+7)", true, xdTeal);
    drawAndRegisterKnob(ctx, rt, {opLeft.x + 8.0 + kw2, opLeft.y + opLow, kw2, opH}, id + "." + opPfx + "velSens", "VEL SENS",
                        tr("Velocity sensitivity (0–7)", "Wrażliwość na dynamikę (0–7)"), false, 0xFFF59E0Bu);

    // Right Column (64%): LIVE INTERACTIVE EG CURVE + 4×2 Intuitive Rate/Level Knobs
    ctx.set_fill_style(col(0xFF0E121Au));
    ctx.fill_round_rect(opRight.x, opRight.y, opRight.w, opRight.h, 5.0);
    ctx.set_stroke_style(col(0x22FFFFFFu));
    if (rt.skin) rt.skin->inset(ctx, rt, opRight, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(opRight.x + 0.5, opRight.y + 0.5, opRight.w - 1.0, opRight.h - 1.0, 5.0);

    // Live EG Curve Canvas (top 94px)
    const RectF egR{opRight.x + 10.0, opRight.y + (sheet ? 7.0 : 10.0), opRight.w - 20.0, sheet ? 72.0 : 96.0};
    drawOledWindow(ctx, rt, egR, xdTeal, 5.0, false);

    const double r1 = std::clamp(model_.getNum(id, opPfx + "r1", 95.0), 0.0, 99.0);
    const double r2 = std::clamp(model_.getNum(id, opPfx + "r2", 55.0), 0.0, 99.0);
    const double r3 = std::clamp(model_.getNum(id, opPfx + "r3", 35.0), 0.0, 99.0);
    const double r4 = std::clamp(model_.getNum(id, opPfx + "r4", 65.0), 0.0, 99.0);
    const double l1 = std::clamp(model_.getNum(id, opPfx + "l1", 99.0), 0.0, 99.0);
    const double l2 = std::clamp(model_.getNum(id, opPfx + "l2", 85.0), 0.0, 99.0);
    const double l3 = std::clamp(model_.getNum(id, opPfx + "l3", 60.0), 0.0, 99.0);
    const double l4 = std::clamp(model_.getNum(id, opPfx + "l4", 0.0),  0.0, 99.0);

    auto segLen = [](double rv) { return 8.0 + ((99.0 - rv) / 99.0) * 44.0; };
    const double s1 = segLen(r1), s2 = segLen(r2), s3 = segLen(r3);
    const double preSpan = (egR.w - 28.0) * 0.62;
    const double sc = preSpan / std::max(1.0, s1 + s2 + s3);
    const double x0 = egR.x + 12.0;
    const double x1 = x0 + s1 * sc;
    const double x2 = x1 + s2 * sc;
    const double x3 = x2 + s3 * sc;
    const double xHold = egR.x + 12.0 + (egR.w - 28.0) * 0.76;
    const double x4 = std::min(egR.right() - 10.0, xHold + (segLen(r4) / 52.0) * (egR.w - 28.0) * 0.24);

    auto toY = [&](double lvl) { return egR.bottom() - 12.0 - (lvl / 99.0) * (egR.h - 26.0); };
    const double y0 = toY(l4), y1 = toY(l1), y2 = toY(l2), y3 = toY(l3), y4 = toY(l4);

    // Sustain release guide line
    ctx.set_stroke_style(col(0x88F59E0Bu));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(xHold, egR.y + 8.0, xHold, egR.bottom() - 8.0);
    drawText(ctx, themes_.makeMonoFont(7.6f, true), "KEY OFF", xHold + 4.0, egR.y + 14.0, 56.0, 0xFFF59E0Bu, TextAlign::Left);

    BLPath curve, fill;
    curve.move_to(x0, y0); curve.line_to(x1, y1); curve.line_to(x2, y2); curve.line_to(x3, y3); curve.line_to(xHold, y3); curve.line_to(x4, y4);
    fill.move_to(x0, egR.bottom() - 10.0); fill.line_to(x0, y0); fill.line_to(x1, y1); fill.line_to(x2, y2); fill.line_to(x3, y3); fill.line_to(xHold, y3); fill.line_to(x4, y4); fill.line_to(x4, egR.bottom() - 10.0); fill.close();
    ctx.set_fill_style(col(0x2A2EC4B6u));
    ctx.fill_path(fill);
    ctx.set_stroke_style(col(xdTeal));
    ctx.set_stroke_width(2.2);
    ctx.stroke_path(curve);

    const std::pair<double, double> pts[4] = {{x1, y1}, {x2, y2}, {x3, y3}, {x4, y4}};
    const uint32_t ptCols[4] = {0xFF5EEAD4u, 0xFF5EEAD4u, 0xFFFDE047u, 0xFFF97316u};
    for (int i = 0; i < 4; ++i) {
      ctx.set_fill_style(col(ptCols[i]));
      ctx.fill_circle(pts[i].first, pts[i].second, 3.2);
    }

    // Same law as the engine (Xd7Synth::stepOpEnv): rising segments run 1.4x, falling ones 0.55x.
    auto egTime = [](double from, double to) {
      return [from, to](double rate) {
        const double speed = 2.2 * std::pow(2.0, rate / 99.0 * 15.0950673977) * (to > from ? 1.4 : 0.55);
        const double sec = std::abs(to - from) / speed;
        char buf[16]{};
        if (sec >= 10.0) std::snprintf(buf, sizeof(buf), "%.0fs", sec);
        else if (sec >= 1.0) std::snprintf(buf, sizeof(buf), "%.2fs", sec);
        else std::snprintf(buf, sizeof(buf), "%.0fms", sec * 1000.0);
        return std::string(buf);
      };
    };
    // Intuitive 4×2 Rate & Level Knobs
    const double kw4 = (opRight.w - 16.0) / 4.0;
    const double rRow = egR.bottom() + (sheet ? 5.0 : 10.0);
    const double lRow = rRow + (sheet ? 85.0 : 94.0);
    const double egH = sheet ? 80.0 : 88.0;
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0, rRow, kw4, egH}, id + "." + opPfx + "r1", "ATK (R1)", tr("Attack rate (99 = instant)", "Szybkość ataku (99 = natychmiast)"), false, xdTeal, egTime(l4, l1));
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0 + kw4, rRow, kw4, egH}, id + "." + opPfx + "r2", "DEC1 (R2)", tr("First decay rate", "Szybkość pierwszego opadania"), false, xdTeal, egTime(l1, l2));
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0 + 2.0 * kw4, rRow, kw4, egH}, id + "." + opPfx + "r3", "DEC2 (R3)", tr("Second decay rate to Sustain", "Szybkość dojścia do Sustain"), false, xdTeal, egTime(l2, l3));
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0 + 3.0 * kw4, rRow, kw4, egH}, id + "." + opPfx + "r4", "REL (R4)", tr("Release rate after note-off", "Szybkość wybrzmienia po puszczeniu"), false, 0xFFF97316u, egTime(l3, l4));

    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0, lRow, kw4, egH}, id + "." + opPfx + "l1", "PEAK LVL (L1)", tr("Attack peak level", "Poziom szczytu ataku"), false, 0xFF5EEAD4u);
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0 + kw4, lRow, kw4, egH}, id + "." + opPfx + "l2", "MID LVL (L2)", tr("Intermediate decay level", "Poziom pośredni"), false, 0xFF5EEAD4u);
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0 + 2.0 * kw4, lRow, kw4, egH}, id + "." + opPfx + "l3", "SUSTAIN (L3)", tr("Sustain level", "Poziom podtrzymania nuty"), false, 0xFFFDE047u);
    drawAndRegisterKnob(ctx, rt, {opRight.x + 8.0 + 3.0 * kw4, lRow, kw4, egH}, id + "." + opPfx + "l4", "BASE LVL (L4)", tr("Final release level", "Poziom końcowy / spoczynkowy"), false, 0xFFF97316u);
  }

  // Right Master Fader Column
  drawSectionCard(ctx, themes_, rt, cMaster, "OUT", xdTeal);
  drawAndRegisterFader(ctx, rt, {cMaster.x + 8.0, cMaster.y + 30.0, cMaster.w - 16.0, cMaster.h - 40.0},
                       id + ".masterVol", "VOLUME", tr("Master output level", "Główny poziom wyjściowy"), true, xdTeal);
}

// XD7 4×4 Foreground Floating Algorithm Picker Overlay (ALG 01–16 / ALG 17–32)
void UiApp::renderXd7AlgPickerOverlay(BLContext& ctx, const ResolvedTheme& rt) {
  const uint32_t xdTeal = 0xFF2EC4B6u;
  const int curAlg = std::clamp(static_cast<int>(std::llround(model_.getNum("xd7", "algorithm", 5.0))), 1, 32);

  const RectF pop{kDesignW - 504.0, 96.0, 490.0, 430.0};
  ctx.set_fill_style(col(0xB8000000u));
  ctx.fill_round_rect(pop.x + 4.0, pop.y + 6.0, pop.w, pop.h, 8.0);
  ctx.set_fill_style(col(0xFA0A1412u));
  ctx.fill_round_rect(pop.x, pop.y, pop.w, pop.h, 8.0);
  ctx.set_stroke_style(col(xdTeal));
  ctx.set_stroke_width(1.4);
  ctx.stroke_round_rect(pop.x + 0.5, pop.y + 0.5, pop.w - 1.0, pop.h - 1.0, 8.0);
  registerCustomHit(pop, "xd7.pop.bg", "", "", [](double, double, int, Modifiers) {});

  // Header + Bank Tabs (ALG 01-16 | ALG 17-32) + Close
  drawText(ctx, themes_.makeMonoFont(10.0f, true), "FM TOPOLOGY (32 ALGORITHMS)", pop.x + 12.0, pop.y + 18.0, 220.0, xdTeal, TextAlign::Left);
  drawAndRegisterActionButton(ctx, rt, {pop.right() - 208.0, pop.y + 8.0, 84.0, 22.0}, "xd7.b0", "ALG 01–16",
                              xd7AlgBank_ == 0, xdTeal, "Algorytmy 01–16", "", [this]() { xd7AlgBank_ = 0; dirty_ = true; }, 8.6f, true);
  drawAndRegisterActionButton(ctx, rt, {pop.right() - 118.0, pop.y + 8.0, 84.0, 22.0}, "xd7.b1", "ALG 17–32",
                              xd7AlgBank_ == 1, xdTeal, "Algorytmy 17–32", "", [this]() { xd7AlgBank_ = 1; dirty_ = true; }, 8.6f, true);
  drawIconButton(ctx, rt, {pop.right() - 28.0, pop.y + 8.0, 20.0, 22.0}, IconKind::Close, false, hoveredId_ == "xd7.pop.x", 0xFF334155u, rt.colors.text);
  registerCustomHit({pop.right() - 28.0, pop.y + 8.0, 20.0, 22.0}, "xd7.pop.x", tr("Close", "Zamknij"), "",
                    [this](double, double, int b, Modifiers) { if (b == 0) setOverlay(OverlayKind::None); });

  // 4×4 Tile Grid maximizing tile space for crisp diagrams + numbering
  const RectF grid{pop.x + 10.0, pop.y + 38.0, pop.w - 20.0, pop.h - 48.0};
  const double g = 6.0;
  const double tw = (grid.w - 3.0 * g) / 4.0;
  const double th = (grid.h - 3.0 * g) / 4.0;
  const int startId = (xd7AlgBank_ == 0) ? 1 : 17;

  for (int i = 0; i < 16; ++i) {
    const int aid = startId + i;
    const int c = i % 4;
    const int rw = i / 4;
    const RectF tileR{grid.x + c * (tw + g), grid.y + rw * (th + g), tw, th};
    const bool sel = (aid == curAlg);
    const bool hov = isHovered("xd7.tile." + std::to_string(aid));

    ctx.set_fill_style(col(sel ? 0xFF10342Bu : (hov ? 0xFF0E2620u : 0xFF071612u)));
    ctx.fill_round_rect(tileR.x, tileR.y, tileR.w, tileR.h, 5.0);
    ctx.set_stroke_style(col(sel ? 0xFF5EEAD4u : (hov ? xdTeal : 0x442EC4B6u)));
    ctx.set_stroke_width(sel ? 1.8 : 1.0);
    ctx.stroke_round_rect(tileR.x + 0.5, tileR.y + 0.5, tileR.w - 1.0, tileR.h - 1.0, 5.0);

    char nBuf[8]{};
    std::snprintf(nBuf, sizeof(nBuf), "%02d", aid);
    drawText(ctx, themes_.makeMonoFont(9.0f, true), nBuf, tileR.x + 6.0, tileR.y + 10.0, 20.0,
             sel ? 0xFFFFFFFFu : xdTeal, TextAlign::Left);
    drawXd7Topology(ctx, themes_, aid, {tileR.x + 2.0, tileR.y + 12.0, tileR.w - 4.0, tileR.h - 14.0}, true);

    registerCustomHit(tileR, "xd7.tile." + std::to_string(aid),
                      std::string(tr("FM Algorithm #", "Algorytm FM #")) + std::to_string(aid),
                      tr("Click to select FM topology", "Kliknij aby wybrać topologię FM"),
                      [this, aid](double, double, int btn, Modifiers) {
                        if (btn == 0) {
                          model_.setInstrumentParam("xd7", "algorithm", Dsp::ParamVal::fromNumber(aid));
                          setOverlay(OverlayKind::None);
                        }
                      });
  }
}

// ============================================================================
// 13. MS-XX (Dual Sallen-Key Filters + Interactive Vector Bezier Patchbay)
// ============================================================================

void UiApp::renderMvs20Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "mvs20";
  const uint32_t mvsGold = 0xFFE2B640u;
  const double gap = rt.panelGap;
  const double leftW = (r.w - gap) * 0.675;
  const double rightW = r.w - gap - leftW;
  const RectF leftArea{r.x, r.y, leftW, r.h};
  const RectF patchArea{leftArea.right() + gap, r.y, rightW, r.h};

  const double rowH = (leftArea.h - 2.0 * gap) / 3.0;
  auto w1Fmt = [](double v) -> std::string { static const char* k[4] = {"TRI", "SAW", "PW", "NSE"}; return k[std::clamp(static_cast<int>(std::llround(v)), 0, 3)]; };
  auto w2Fmt = [](double v) -> std::string { static const char* k[4] = {"SAW", "SQR", "PLS", "RING"}; return k[std::clamp(static_cast<int>(std::llround(v)), 0, 3)]; };

  // ROW 1: VCO 1 | VCO 2 | VCO MIX & PORTA
  {
    const double y = leftArea.y;
    const double w = (leftArea.w - 2.0 * gap) / 3.0;
    const RectF b1{leftArea.x, y, w, rowH};
    const RectF b2{b1.right() + gap, y, w, rowH};
    const RectF b3{b2.right() + gap, y, w, rowH};

    auto cardInner = [](const RectF& c) -> RectF {
      return {c.x + 6.0, c.y + 25.0, std::max(10.0, c.w - 12.0), std::max(10.0, c.h - 31.0)};
    };

    drawSectionCard(ctx, themes_, rt, b1, "VCO 1", mvsGold);
    {
      const RectF in = cardInner(b1);
      drawAndRegisterKnob(ctx, rt, {in.x, in.y, in.w * 0.5, 86.0}, id + ".vco1Wave", "WAVE", "Fala VCO 1", false, mvsGold, w1Fmt);
      drawAndRegisterKnob(ctx, rt, {in.x + in.w * 0.5, in.y, in.w * 0.5, 86.0}, id + ".vco1Pw", "PW", tr("Pulse width", "Szerokość impulsu"), false, mvsGold);
      drawAndRegisterSelector(ctx, rt, {in.x + 2.0, in.bottom() - 36.0, in.w - 4.0, 34.0}, id + ".vco1Scale", "SCALE",
                              {{"32", "32'"}, {"16", "16'"}, {"8", "8'"}, {"4", "4'"}}, false, tr("VCO 1 octave", "Oktawa VCO 1"), mvsGold);
    }

    drawSectionCard(ctx, themes_, rt, b2, "VCO 2", mvsGold);
    {
      const RectF in = cardInner(b2);
      drawAndRegisterKnob(ctx, rt, {in.x, in.y, in.w * 0.5, 86.0}, id + ".vco2Wave", "WAVE", "Fala VCO 2 (w tym RING)", false, mvsGold, w2Fmt);
      drawAndRegisterKnob(ctx, rt, {in.x + in.w * 0.5, in.y, in.w * 0.5, 86.0}, id + ".vco2Pitch", "PITCH", tr("VCO 2 pitch (-12..+12 st)", "Strój VCO 2 (-12..+12)"), true, mvsGold);
      drawAndRegisterSelector(ctx, rt, {in.x + 2.0, in.bottom() - 36.0, in.w - 4.0, 34.0}, id + ".vco2Scale", "SCALE",
                              {{"16", "16'"}, {"8", "8'"}, {"4", "4'"}, {"2", "2'"}}, false, tr("VCO 2 octave", "Oktawa VCO 2"), mvsGold);
    }

    drawSectionCard(ctx, themes_, rt, b3, "VCO MIX & PORTA", mvsGold);
    {
      const RectF in = cardInner(b3);
      const double hw = in.w * 0.5;
      const double kh = (in.h - 2.0) * 0.5;
      drawAndRegisterKnob(ctx, rt, {in.x, in.y, hw, kh}, id + ".vco1Level", "VCO 1", "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y, hw, kh}, id + ".vco2Level", "VCO 2", "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x, in.y + kh, hw, kh}, id + ".portamento", "PORTA", "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + kh, hw, kh}, id + ".masterTune", "TUNE", "", true, mvsGold);
    }
  }

  // ROW 2: HPF SALLEN-KEY | LPF SALLEN-KEY | MODULATION GENERATOR
  {
    const double y = leftArea.y + rowH + gap;
    const double w = (leftArea.w - 2.0 * gap) / 3.0;
    const RectF b1{leftArea.x, y, w, rowH};
    const RectF b2{b1.right() + gap, y, w, rowH};
    const RectF b3{b2.right() + gap, y, w, rowH};

    auto draw4 = [&](const RectF& cr, const char* title, const char* k1, const char* l1,
                     const char* k2, const char* l2, const char* k3, const char* l3, const char* k4, const char* l4) {
      drawSectionCard(ctx, themes_, rt, cr, title, mvsGold);
      const RectF in{cr.x + 6.0, cr.y + 25.0, std::max(10.0, cr.w - 12.0), std::max(10.0, cr.h - 31.0)};
      const double hw = in.w * 0.5;
      const double kh = in.h * 0.5;
      drawAndRegisterKnob(ctx, rt, {in.x, in.y, hw, kh}, id + "." + k1, l1, "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y, hw, kh}, id + "." + k2, l2, "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x, in.y + kh, hw, kh}, id + "." + k3, l3, "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + kh, hw, kh}, id + "." + k4, l4, "", false, mvsGold);
    };
    draw4(b1, "HIGHPASS FILTER", "hpfCutoff", "CUTOFF", "hpfPeak", "PEAK", "hpfMgAmt", "LFO→HPF", "hpfEg2Amt", "ENV2→HPF");
    draw4(b2, "LOWPASS FILTER", "lpfCutoff", "CUTOFF", "lpfPeak", "PEAK", "mgFilterAmt", "LFO→LPF", "eg2FilterAmt", "ENV2→LPF");

    drawSectionCard(ctx, themes_, rt, b3, "LFO", mvsGold);
    const RectF in{b3.x + 6.0, b3.y + 25.0, std::max(10.0, b3.w - 12.0), std::max(10.0, b3.h - 31.0)};
    const bool s = model_.getBool(id, "mgSync", false);
    drawAndRegisterActionButton(ctx, rt, {b3.right() - 48.0, b3.y + 3.0, 42.0, 14.0}, id + ".mgSync", "SYNC", s, mvsGold,
                                "LFO BPM Sync", "", [this, s]() { model_.setInstrumentParam("mvs20", "mgSync", Dsp::ParamVal::fromBool(!s)); }, 7.0f, true);
    const double hw = in.w * 0.5;
    const double kh = in.h * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, hw, kh}, id + ".mgRate", "FREQ", tr("LFO modulation rate", "Częstotliwość LFO"), false, mvsGold,
                        [s](double v) { return s ? formatBpmDivision(v) : formatLfoHzRange(v, 0.15, 24.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y, hw, kh}, id + ".mgShape", "WAVE", tr("LFO waveform", "Kształt LFO"), false, mvsGold);
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + kh, hw, kh}, id + ".modAmt", "MOD AMT", tr("Patchbay cable modulation depth", "Głębokość modulacji kabli patchbaya"), false, mvsGold);
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + kh, hw, kh}, id + ".mgPitchAmt", "LFO→PIT", tr("LFO to pitch", "LFO na wysokość"), false, mvsGold);
  }

  // ROW 3: EG 1 (DAR) | EG 2 (HADSR) | OUTPUT & MOMENTARY TRIG SW
  {
    const double y = leftArea.y + 2.0 * (rowH + gap);
    const double w1 = (leftArea.w - 2.0 * gap) * 0.34;
    const double w2 = (leftArea.w - 2.0 * gap) * 0.45;
    const double w3 = leftArea.w - 2.0 * gap - w1 - w2;
    const RectF b1{leftArea.x, y, w1, rowH};
    const RectF b2{b1.right() + gap, y, w2, rowH};
    const RectF b3{b2.right() + gap, y, w3, rowH};

    drawSectionCard(ctx, themes_, rt, b1, "ENV 1", mvsGold);
    {
      const RectF in = b1.inset(6.0, 26.0);
      const double cw4 = in.w / 4.0;
      const double ky = in.cy() - 44.0;
      drawAndRegisterKnob(ctx, rt, {in.x, ky, cw4, 88.0}, id + ".eg1Delay", "DLY",
                          tr("EG 1 pre-attack delay time", "Czas opóźnienia startu obwiedni EG 1"), false, mvsGold,
                          [](double v) { return v <= 0.005 ? std::string("0ms") : formatMsExp(v, 0.0, 3.0); });
      drawAndRegisterKnob(ctx, rt, {in.x + cw4, ky, cw4, 88.0}, id + ".eg1Attack", "ATK", "", false, mvsGold, [](double v) { return formatMsExp(v, 0.002, 3.002, 2.3); });
      drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ky, cw4, 88.0}, id + ".eg1Release", "REL", "", false, mvsGold, [](double v) { return formatMsExp(v, 0.005, 4.005, 2.3); });
      drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ky, cw4, 88.0}, id + ".eg1PitchAmt", "→PIT", "", false, mvsGold);
    }

    drawSectionCard(ctx, themes_, rt, b2, "ENV 2", mvsGold);
    {
      const RectF in = b2.inset(6.0, 26.0);
      const double cw5 = in.w / 5.0;
      const double ky = in.cy() - 44.0;
      drawAndRegisterKnob(ctx, rt, {in.x, ky, cw5, 88.0}, id + ".eg2Attack", "ATK", "", false, mvsGold, [](double v) { return formatMsExp(v, 0.002, 3.002, 2.3); });
      drawAndRegisterKnob(ctx, rt, {in.x + cw5, ky, cw5, 88.0}, id + ".eg2Hold", "HOLD", "", false, mvsGold,
                          [](double v) { return v <= 0.005 ? std::string("0ms") : formatMsExp(v, 0.0, 0.85, 1.0); });
      drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw5, ky, cw5, 88.0}, id + ".eg2Decay", "DEC", "", false, mvsGold, [](double v) { return formatMsExp(v, 0.005, 4.505, 2.3); });
      drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw5, ky, cw5, 88.0}, id + ".eg2Sustain", "SUS", "", false, mvsGold);
      drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * cw5, ky, cw5, 88.0}, id + ".eg2Release", "REL", "", false, mvsGold, [](double v) { return formatMsExp(v, 0.005, 4.505, 2.3); });
    }

    drawSectionCard(ctx, themes_, rt, b3, "OUT & TRIG SW", mvsGold);
    {
      const RectF in = b3.inset(6.0, 26.0);
      drawAndRegisterKnob(ctx, rt, {in.x, in.y - 2.0, in.w, 74.0}, id + ".masterVol", "VOLUME", tr("Master output level", "Poziom wyjściowy"), false, mvsGold);
      const bool mom = model_.getBool(id, "momentaryPressed", false);
      const RectF trigR{in.x + 8.0, in.bottom() - 32.0, in.w - 16.0, 26.0};
      drawButton(ctx, themes_, rt, {trigR, "TRIG SW", mom, hoveredId_ == "mvs20.mom", false, 0xFFEF476Fu, 4.0f, 9.0f, true});
      registerCustomHit(trigR, "mvs20.mom", "Momentary Trigger Switch", tr("Hold button — sends gate signal to MOM SW output in patchbay", "Przytrzymaj przycisk — wysyła sygnał na wyjście MOM SW w patchbayu"),
                        [this](double, double, int btn, Modifiers) {
                          if (btn == 0) model_.setInstrumentParam("mvs20", "momentaryPressed", Dsp::ParamVal::fromBool(true));
                        },
                        [](double, double) {},
                        [this]() { model_.setInstrumentParam("mvs20", "momentaryPressed", Dsp::ParamVal::fromBool(false)); });
    }
  }

  // RIGHT SIDE: INTERACTIVE VECTOR PATCHBAY (8 Outputs × 6 Inputs + Toggle-Unplug + Hanging Bezier Cables)
  drawSectionCard(ctx, themes_, rt, patchArea, "PATCHBAY", mvsGold);
  {
    const RectF in = patchArea.inset(10.0, 26.0);
    drawAndRegisterActionButton(ctx, rt, {patchArea.right() - 88.0, patchArea.y + 3.0, 80.0, 15.0}, "mvs20.clr",
                                tr("UNPLUG ALL", "WYPNIJ KABLE"), false, 0xFFEF4444u, tr("Clear all patch cables", "Usuń wszystkie kable"), "",
                                [this]() { model_.setMvs20Cables({}); mvs20PendingFrom_.clear(); mvs20PendingTo_.clear(); }, 7.2f, true);

    static const std::pair<const char*, const char*> kSrcs[8] = {
        {"mg_tri", "LFO TRI"}, {"mg_sq", "LFO SQR"}, {"eg1", "ENV1 OUT"}, {"eg2", "ENV2 REV"},
        {"kbd_cv", "KBD CV"}, {"noise", "PINK NSE"}, {"wheel", "WHEEL"}, {"button", "MOM SW"},
    };
    static const std::pair<const char*, const char*> kDsts[6] = {
        {"total", "TOTAL IN"}, {"vco_freq", "VCO 1+2"}, {"vco2_freq", "VCO 2"},
        {"hpf_cut", "HPF CUT"}, {"lpf_cut", "LPF CUT"}, {"vca_gain", "VCA GAIN"},
    };
    static const uint32_t kCableCols[6] = {0xFFEF476Fu, 0xFFFFD166u, 0xFF06D6A0u, 0xFF4CC9F0u, 0xFFF77F00u, 0xFFE0AAFFu};

    auto toggleCablePair = [this](const std::string& fromId, const std::string& toId) {
      auto c = model_.mvs20Cables();
      auto it = std::find_if(c.begin(), c.end(), [&](const Dsp::Mvs20PatchCable& pc) {
        return pc.from == fromId && pc.to == toId;
      });
      if (it != c.end()) {
        c.erase(it); // Clicking an already-connected IN+OUT pair removes that cable!
      } else if (c.size() < 12) {
        c.push_back({fromId, toId});
      }
      model_.setMvs20Cables(c);
      mvs20PendingFrom_.clear();
      mvs20PendingTo_.clear();
      dirty_ = true;
    };

    // Full-height patchbay stage (bottom modulation list removed — click IN+OUT pair to plug/unplug!)
    const RectF pbStage{in.x, in.y, in.w, in.h};
    ctx.set_fill_style(col(ThemeEngine::blendColor(rt.colors.sectionBg, 0xFF080B10u, 0.72f)));
    ctx.fill_round_rect(pbStage.x, pbStage.y, pbStage.w, pbStage.h, 5.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 150)));
    if (rt.skin) rt.skin->inset(ctx, rt, pbStage, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(pbStage.x + 0.5, pbStage.y + 0.5, pbStage.w - 1.0, pbStage.h - 1.0, 5.0);

    if (rt.skin) rt.skin->patchField(ctx, pbStage);
    drawText(ctx, themes_.makeMonoFont(8.2f, true), "OUTPUTS (MOD)", pbStage.x + 12.0, pbStage.y + 13.0, 120.0, mvsGold, TextAlign::Left);
    drawText(ctx, themes_.makeMonoFont(8.2f, true), "INPUTS (DEST)", pbStage.right() - 12.0, pbStage.y + 13.0, 120.0, 0xFF38BDF8u, TextAlign::Right);

    auto drawJack = [&](double jx, double cy, bool active, uint32_t ringCol) {
      if (Bios::active(rt)) return Bios::socket(ctx,jx,cy,ringCol,active);
      if (rt.skin) return rt.skin->socketAt(ctx, rt, jx, cy, ringCol, active);
      if (rt.panelStyle == PanelStyle::Orbit) return Orbit::socket(ctx, jx, cy, ringCol, active);
      if (rt.jackImage) {
        ctx.blit_image(BLRect(jx - 12.0, cy - 12.0, 24.0, 24.0), *rt.jackImage);
        if (active) {
          ctx.set_stroke_style(col(0xFFFFFFFFu));
          ctx.set_stroke_width(1.6);
          ctx.stroke_circle(jx, cy, 11.5);
        }
        return;
      }
      if (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate) {
        const EnamelRamp enamel = makeIndustrialEnamelRamp(ringCol);
        // Hard 2px bottom-right bulkhead shadow + intricate 28x28 bolted steel/hex/brass jack (1:1 nearest!)
        ctx.set_fill_style(col(0x99050709u));
        ctx.fill_rect(snapPx(jx - 12.0), snapPx(cy - 12.0), 26.0, 26.0);
        themes_.hardpixelSprites().blitNearest(ctx, snapPx(jx - 14.0), snapPx(cy - 14.0), 28.0, 28.0,
                                               themes_.hardpixelSprites().jackSocket(), 60u);
        // Active / role enamel indicator pip along top rim of flange
        ctx.set_fill_style(col(0xFF07090Cu));
        ctx.fill_rect(snapPx(jx - 4.0), snapPx(cy - 14.0), 8.0, 3.0);
        ctx.set_fill_style(col(active ? 0xFFFFFFFFu : enamel.led));
        ctx.fill_rect(snapPx(jx - 3.0), snapPx(cy - 13.0), 6.0, 2.0);
        return;
      }
      // 3D hex-nut audio jack graphic matching hardware & PBR themes
      ctx.set_fill_style(col(0xAA000000u));
      ctx.fill_circle(jx, cy + 1.4, 11.2);
      BLGradient nut(BLLinearGradientValues(jx - 10.0, cy - 10.0, jx + 10.0, cy + 10.0));
      nut.add_stop(0.0, col(active ? ThemeEngine::brighten(ringCol, 1.15f) : 0xFF6B7280u));
      nut.add_stop(0.5, col(active ? ringCol : 0xFF374151u));
      nut.add_stop(1.0, col(0xFF1A1F2Bu));
      ctx.set_fill_style(nut);
      ctx.fill_circle(jx, cy, 10.8);
      ctx.set_fill_style(col(0xFF141820u));
      ctx.fill_circle(jx, cy, 7.2);
      ctx.set_fill_style(col(0xFF040609u));
      ctx.fill_circle(jx, cy, 5.0);
      ctx.set_stroke_style(col(active ? 0xFFFFFFFFu : ThemeEngine::withAlpha(ringCol, 190)));
      ctx.set_stroke_width(active ? 1.8 : 1.0);
      ctx.stroke_circle(jx, cy, 10.8);
    };

    std::unordered_map<std::string, std::pair<double, double>> jackPos;
    const double jTop = pbStage.y + 30.0;
    const double jSpan = pbStage.h - 46.0;

    auto plugged = [&](const std::string& jid, bool out) {
      if (!(rt.skin && rt.skin->plugOpens)) return false;
      const auto cables = model_.mvs20Cables();
      return std::any_of(cables.begin(), cables.end(), [&](const Dsp::Mvs20PatchCable& c) { return (out ? c.from : c.to) == jid; });
    };

    // Output jacks (left column)
    for (int i = 0; i < 8; ++i) {
      const double cy = jTop + (jSpan * (i + 0.5)) / 8.0;
      const double jx = pbStage.x + 92.0;
      const std::string jid = kSrcs[i].first;
      jackPos["s:" + jid] = {jx, cy};
      const bool pending = (mvs20PendingFrom_ == jid);

      drawText(ctx, themes_.makeMonoFont(8.4f, true), kSrcs[i].second, jx - 18.0, cy, 74.0,
               pending ? 0xFFFFFFFFu : rt.colors.text, TextAlign::Right);
      drawJack(jx, cy, pending || plugged(jid, true), mvsGold);

      registerCustomHit({pbStage.x + 8.0, cy - 15.0, 106.0, 30.0}, "mvs20.src." + jid,
                        std::string(tr("Output: ", "Wyjście: ")) + kSrcs[i].second,
                        tr("Click OUT + IN to connect or disconnect cable", "Kliknij OUT + IN aby podłączyć lub odłączyć kabel"),
                        [this, jid, toggleCablePair](double, double, int btn, Modifiers) {
                          if (btn != 0) return;
                          if (!mvs20PendingTo_.empty()) {
                            toggleCablePair(jid, mvs20PendingTo_);
                          } else {
                            mvs20PendingFrom_ = (mvs20PendingFrom_ == jid) ? "" : jid;
                            dirty_ = true;
                          }
                        });
    }

    // Input jacks (right column)
    for (int i = 0; i < 6; ++i) {
      const double cy = jTop + (jSpan * (i + 0.5)) / 6.0;
      const double jx = pbStage.right() - 92.0;
      const std::string jid = kDsts[i].first;
      jackPos["d:" + jid] = {jx, cy};
      const bool pending = (mvs20PendingTo_ == jid);

      drawText(ctx, themes_.makeMonoFont(8.4f, true), kDsts[i].second, jx + 18.0, cy, 74.0,
               pending ? 0xFFFFFFFFu : rt.colors.text, TextAlign::Left);
      drawJack(jx, cy, pending || !mvs20PendingFrom_.empty() || plugged(jid, false), 0xFF38BDF8u);

      registerCustomHit({jx - 16.0, cy - 16.0, 106.0, 32.0}, "mvs20.dst." + jid,
                        std::string(tr("Input: ", "Wejście: ")) + kDsts[i].second,
                        tr("Click IN + OUT to connect or disconnect cable", "Kliknij IN + OUT aby podłączyć lub odłączyć kabel"),
                        [this, jid, toggleCablePair](double, double, int btn, Modifiers) {
                          if (btn != 0) return;
                          if (!mvs20PendingFrom_.empty()) {
                            toggleCablePair(mvs20PendingFrom_, jid);
                          } else {
                            mvs20PendingTo_ = (mvs20PendingTo_ == jid) ? "" : jid;
                            dirty_ = true;
                          }
                        });
    }

    const bool isForgebitPatch = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
    auto drawHardpixelPatchCable = [&](double x1, double y1, double cx, double cy, double x2, double y2, uint32_t cCol, bool liveTip) {
      constexpr int kSegs = 26;
      std::array<double, kSegs + 1> px{};
      std::array<double, kSegs + 1> py{};
      for (int k = 0; k <= kSegs; ++k) {
        const double t = static_cast<double>(k) / static_cast<double>(kSegs);
        const double mt = 1.0 - t;
        px[static_cast<size_t>(k)] = snapPx(mt * mt * x1 + 2.0 * mt * t * cx + t * t * x2);
        py[static_cast<size_t>(k)] = snapPx(mt * mt * y1 + 2.0 * mt * t * cy + t * t * y2);
      }
      if (Bios::active(rt)) {
        for (int k=0;k<=kSegs;++k) {
          px[k]=std::round(px[k]/2);
          py[k]=std::round(py[k]/2);
        }
        ctx.save();
        ctx.scale(2.0);
        for (int k=0;k<kSegs;++k)
          drawHardpixelLine(ctx,px[k],py[k],px[k+1],py[k+1],0xff020409u,3);
        for (int k=0;k<kSegs;++k)
          drawHardpixelLine(ctx,px[k],py[k],px[k+1],py[k+1],cCol,1);
        ctx.restore();
        Bios::socket(ctx,x1,y1,cCol,true);
        Bios::socket(ctx,x2,y2,liveTip ? 0xffffffffu : cCol,true);
        return;
      }
      const EnamelRamp enamel = makeIndustrialEnamelRamp(cCol);
      // 1. Hardpixel cast shadow (+2, +2)
      for (int k = 0; k < kSegs; ++k) {
        drawHardpixelLine(ctx, px[static_cast<size_t>(k)] + 2.0, py[static_cast<size_t>(k)] + 2.0,
                          px[static_cast<size_t>(k + 1)] + 2.0, py[static_cast<size_t>(k + 1)] + 2.0, 0x99050709u, 4);
      }
      // 2. Dark rubberized cable jacket outline
      for (int k = 0; k < kSegs; ++k) {
        drawHardpixelLine(ctx, px[static_cast<size_t>(k)], py[static_cast<size_t>(k)],
                          px[static_cast<size_t>(k + 1)], py[static_cast<size_t>(k + 1)], 0xFF0A0C0Fu, 5);
      }
      // 3. Industrial enamel cable core
      for (int k = 0; k < kSegs; ++k) {
        drawHardpixelLine(ctx, px[static_cast<size_t>(k)], py[static_cast<size_t>(k)],
                          px[static_cast<size_t>(k + 1)], py[static_cast<size_t>(k + 1)], enamel.base, 3);
      }
      // 4. Crisp 1px upper-left pixel sheen highlight
      for (int k = 0; k < kSegs; ++k) {
        drawHardpixelLine(ctx, px[static_cast<size_t>(k)] - 1.0, py[static_cast<size_t>(k)] - 1.0,
                          px[static_cast<size_t>(k + 1)] - 1.0, py[static_cast<size_t>(k + 1)] - 1.0, enamel.hi, 1);
      }
      // 5. Chunky beveled hardpixel 3.5mm plug barrels at connectors
      auto drawPlug = [&](double bx, double by, bool tip) {
        const double sz = tip ? 12.0 : 10.0;
        const double sx = snapPx(bx - sz * 0.5);
        const double sy = snapPx(by - sz * 0.5);
        drawHardpixelRectBevel(ctx, sx, sy, sz, sz, enamel.base, enamel.hi, enamel.dark, 0xFF080A0Du, true);
        ctx.set_fill_style(col(tip ? 0xFFE2E8F0u : 0xFF14181Eu));
        ctx.fill_rect(snapPx(bx - 2.0), snapPx(by - 2.0), 4.0, 4.0);
        if (!tip) {
          ctx.set_fill_style(col(enamel.led));
          ctx.fill_rect(snapPx(bx - 1.0), snapPx(by - 1.0), 2.0, 2.0);
        }
      };
      drawPlug(x1, y1, false);
      drawPlug(x2, y2, liveTip);
    };

    // Hanging colored quadratic Bezier patch cables with subtle wire sway physics & specular highlight
    const auto& cables = model_.mvs20Cables();
    for (size_t idx = 0; idx < cables.size(); ++idx) {
      auto sit = jackPos.find("s:" + cables[idx].from);
      auto dit = jackPos.find("d:" + cables[idx].to);
      if (sit == jackPos.end() || dit == jackPos.end()) continue;
      const auto [x1, y1] = sit->second;
      const auto [x2, y2] = dit->second;
      const double swayX = std::sin(totalTimeSec_ * 1.45 + static_cast<double>(idx) * 1.37) * 3.8;
      const double swayY = std::cos(totalTimeSec_ * 1.15 + static_cast<double>(idx) * 0.91) * 2.2;
      const double cx = (x1 + x2) * 0.5 + swayX;
      const double cy = std::max(y1, y2) + 34.0 + (idx % 3) * 18.0 + swayY;
      const uint32_t cCol = kCableCols[idx % 6];

      if (isForgebitPatch || Bios::active(rt)) {
        drawHardpixelPatchCable(x1, y1, cx, cy, x2, y2, cCol, false);
        continue;
      }

      BLPath p;
      p.move_to(x1, y1);
      p.quad_to(cx, cy, x2, y2);
      ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
      // Soft drop shadow
      ctx.set_stroke_style(col(0x77000000u));
      ctx.set_stroke_width(6.2);
      ctx.stroke_path(p);
      // Main insulated rubber jacket
      ctx.set_stroke_style(col(cCol));
      ctx.set_stroke_width(3.8);
      ctx.stroke_path(p);
      // Specular cable sheen
      ctx.set_stroke_style(col(0x55FFFFFFu));
      ctx.set_stroke_width(1.1);
      ctx.stroke_path(p);
      // Fixed 3.5mm plug barrels at connectors (connectors stay anchored!)
      ctx.set_fill_style(col(0xFF101319u));
      ctx.fill_circle(x1, y1, 5.4);
      ctx.fill_circle(x2, y2, 5.4);
      ctx.set_fill_style(col(cCol));
      ctx.fill_circle(x1, y1, 3.8);
      ctx.fill_circle(x2, y2, 3.8);
    }

    // Global live hanging patch cable attached to cursor until connected or canceled (RMB / Esc)
    if (!mvs20PendingFrom_.empty() || !mvs20PendingTo_.empty()) {
      const std::string key = !mvs20PendingFrom_.empty() ? ("s:" + mvs20PendingFrom_) : ("d:" + mvs20PendingTo_);
      auto it = jackPos.find(key);
      if (it != jackPos.end()) {
        const auto [x1, y1] = it->second;
        const double x2 = std::clamp(mouseX_, pbStage.x + 4.0, pbStage.right() - 4.0);
        const double y2 = std::clamp(mouseY_, pbStage.y + 4.0, pbStage.bottom() - 4.0);
        const double dist = std::hypot(x2 - x1, y2 - y1);
        const double sag = std::clamp(22.0 + dist * 0.16, 20.0, 68.0);
        const double cx = (x1 + x2) * 0.5;
        const double cy = std::max(y1, y2) + sag;
        const uint32_t liveCol = kCableCols[cables.size() % 6];

        if (isForgebitPatch || Bios::active(rt)) {
          drawHardpixelPatchCable(x1, y1, cx, cy, x2, y2, liveCol, true);
        } else {
          BLPath liveP;
          liveP.move_to(x1, y1);
          liveP.quad_to(cx, cy, x2, y2);
          ctx.set_stroke_caps(BL_STROKE_CAP_ROUND);
          // Drop shadow
          ctx.set_stroke_style(col(0x66000000u));
          ctx.set_stroke_width(6.4);
          ctx.stroke_path(liveP);
          // Main rubber jacket
          ctx.set_stroke_style(col(liveCol));
          ctx.set_stroke_width(3.8);
          ctx.stroke_path(liveP);
          // Specular highlight
          ctx.set_stroke_style(col(0x78FFFFFFu));
          ctx.set_stroke_width(1.2);
          ctx.stroke_path(liveP);
          // Anchored source/dest plug barrel
          ctx.set_fill_style(col(0xFF101319u));
          ctx.fill_circle(x1, y1, 5.6);
          ctx.set_fill_style(col(liveCol));
          ctx.fill_circle(x1, y1, 4.0);
          // Floating 3.5mm plug tip following cursor
          ctx.set_fill_style(col(0xFF101319u));
          ctx.fill_circle(x2, y2, 6.2);
          ctx.set_fill_style(col(liveCol));
          ctx.fill_circle(x2, y2, 4.4);
          ctx.set_fill_style(col(0xFFE2E8F0u));
          ctx.fill_circle(x2, y2, 2.0);
        }
      }
    }

    // Subtle footer hint inside patchbay
    drawText(ctx, themes_.makeMonoFont(7.6f, false),
             (!mvs20PendingFrom_.empty() || !mvs20PendingTo_.empty())
                 ? tr("CLICK TARGET JACK TO CONNECT · RIGHT-CLICK OR ESC TO CANCEL", "KLIKNIJ DOCELOWE GNIAZDO ABY PODŁĄCZYĆ · PPM LUB ESC ANULUJE")
                 : tr("CLICK PAIR TO PLUG / UNPLUG · DEPTH VIA MOD AMT", "KLIKNIJ PARĘ ABY PODŁĄCZYĆ / ODŁĄCZYĆ · GŁĘBOKOŚĆ: MOD AMT"),
             pbStage.cx(), pbStage.bottom() - 8.0, pbStage.w - 16.0, ThemeEngine::withAlpha(rt.colors.dim, 185), TextAlign::Center);
  }
}

// ============================================================================
// 14. X-Panda / Vatrix-12 (15-Mode Filter + 3×DADSR + 3×LFO + Tracking + 10-Slot Matrix)
// ============================================================================

void UiApp::renderXpandaPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "xpanda";
  const bool oneAccent = rt.skin && rt.skin->sheet;
  const uint32_t xpTeal = oneAccent ? rt.colors.accent : 0xFF2EC4B6u;
  const uint32_t xpGold = oneAccent ? rt.colors.accent : 0xFFFFBE0Bu;
  const double gap = rt.panelGap;
  const double topH = (r.h - gap) * 0.46;
  const double botH = r.h - gap - topH;

  // TOP ROW: OSCILLATORS (47%) | 15-MODE FILTER (31%) | VOICE, LAG & OUT (22%)
  const double tw = r.w - 2.0 * gap;
  const double wVco = tw * 0.47;
  const double wFlt = tw * 0.31;
  const double wOut = tw - wVco - wFlt;
  const RectF cVco{r.x, r.y, wVco, topH};
  const RectF cFlt{cVco.right() + gap, r.y, wFlt, topH};
  const RectF cOut{cFlt.right() + gap, r.y, wOut, topH};

  // --- VCO 1 & VCO 2 + LINEAR FM ---
  drawSectionWithTip(ctx, rt, cVco, "OSCILLATORS 1 & 2 · LINEAR FM",
                     tr("Dual CEM3374 VCOs with simultaneous Tri/Saw/Pulse, Hard Sync & Linear FM", "Podwójne VCO CEM3374 z jednoczesnymi falami Tri/Saw/Pulse, Hard Sync i Linear FM"), xpTeal);
  {
    const RectF in{cVco.x + 8.0, cVco.y + 28.0, cVco.w - 16.0, cVco.h - 34.0};
    const double cw7 = in.w / 7.0;
    const double r1H = std::clamp(in.h * 0.49, 68.0, 84.0);
    const double ry1 = in.y;
    drawAndRegisterKnob(ctx, rt, {in.x, ry1, cw7, r1H}, id + ".vco1Pitch", "V1 PIT", "", true, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + cw7, ry1, cw7, r1H}, id + ".vco1Pw", "V1 PW", "", false, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw7, ry1, cw7, r1H}, id + ".vco1Level", "V1 LVL", "", false, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw7, ry1, cw7, r1H}, id + ".vco2Pitch", "V2 PIT", "", true, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * cw7, ry1, cw7, r1H}, id + ".vco2Fine", "V2 FINE", "", true, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 5.0 * cw7, ry1, cw7, r1H}, id + ".vco2Pw", "V2 PW", "", false, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 6.0 * cw7, ry1, cw7, r1H}, id + ".vco2Level", "V2 LVL", "", false, xpTeal);

    const double ry2 = ry1 + r1H + 4.0;
    const double r2H = std::max(64.0, in.bottom() - ry2);
    const double swAreaW = std::max(140.0, in.w - 226.0);
    const double sw = swAreaW / 7.0;
    const double swY = ry2 + std::max(4.0, (r2H - 36.0) * 0.42);
    drawAndRegisterSwitch(ctx, rt, {in.x, swY, sw, 36.0}, id + ".vco1Tri", "V1 Δ", "", xpTeal);
    drawAndRegisterSwitch(ctx, rt, {in.x + sw, swY, sw, 36.0}, id + ".vco1Saw", "V1 SAW", "", xpTeal);
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * sw, swY, sw, 36.0}, id + ".vco1Pulse", "V1 PLS", "", xpTeal);
    drawAndRegisterSwitch(ctx, rt, {in.x + 3.0 * sw, swY, sw, 36.0}, id + ".vco2Tri", "V2 Δ", "", xpTeal);
    drawAndRegisterSwitch(ctx, rt, {in.x + 4.0 * sw, swY, sw, 36.0}, id + ".vco2Saw", "V2 SAW", "", xpTeal);
    drawAndRegisterSwitch(ctx, rt, {in.x + 5.0 * sw, swY, sw, 36.0}, id + ".vco2Pulse", "V2 PLS", "", xpTeal);
    drawAndRegisterSwitch(ctx, rt, {in.x + 6.0 * sw, swY, sw, 36.0}, id + ".vco2Sync", "SYNC", "", xpGold);

    const double fx = in.right() - 220.0;
    drawAndRegisterKnob(ctx, rt, {fx, ry2, 66.0, r2H}, id + ".fmAmt", "LIN FM", tr("Linear FM amount", "Liniowa modulacja FM"), false, xpGold);
    drawAndRegisterSelector(ctx, rt, {fx + 70.0, swY, 78.0, 36.0}, id + ".fmDest", "FM DEST",
                            {{"vco1", "VCO1"}, {"vcf", "VCF"}}, false, tr("Linear FM destination", "Cel Linear FM"), xpGold);
    drawAndRegisterKnob(ctx, rt, {fx + 152.0, ry2, 68.0, r2H}, id + ".noiseLevel", "NOISE", "", false, xpTeal);
  }

  // --- 15-MODE MULTIMODE FILTER ---
  drawSectionWithTip(ctx, rt, cFlt, "15-MODE MULTIMODE FILTER",
                     tr("CEM3372 4-pole OTA pole-mixing VCF with per-stage saturation & bass-retaining resonance", "4-biegunowy filtr pole-mixing CEM3372 z nasyceniem każdego stopnia OTA i kompensacją basu"), xpTeal);
  {
    const RectF in{cFlt.x + 8.0, cFlt.y + 28.0, cFlt.w - 16.0, cFlt.h - 34.0};
    drawAndRegisterDropdown(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".filterMode", "FILTER TOPOLOGY (15 MODES)",
                            {{"lp4", "1: 4-Pole Lowpass (24dB)"}, {"lp3", "2: 3-Pole Lowpass (18dB)"},
                             {"lp2", "3: 2-Pole Lowpass (12dB)"}, {"lp1", "4: 1-Pole Lowpass (6dB)"},
                             {"hp3", "5: 3-Pole Highpass (18dB)"}, {"hp2", "6: 2-Pole Highpass (12dB)"},
                             {"hp1", "7: 1-Pole Highpass (6dB)"}, {"bp4", "8: 4-Pole Bandpass"},
                             {"bp2", "9: 2-Pole Bandpass"}, {"notch2", "10: 2-Pole Notch"},
                             {"ap3", "11: 3-Pole Allpass / Phase"}, {"ph3_lp1", "12: 3P Phase + 1P Lowpass"},
                             {"hp2_lp1", "13: 2P Highpass + 1P LP"}, {"hp3_lp1", "14: 3P Highpass + 1P LP"},
                             {"notch_lp1", "15: 2P Notch + 1P LP"}},
                            tr("15 analog CEM3372 pole-mix filter modes", "15 analogowych kombinacji biegunów CEM3372"), xpTeal);
    const double cw4 = in.w / 4.0;
    const double kh = std::clamp(in.h - 52.0, 74.0, 96.0);
    const double ky = in.y + 48.0 + std::max(0.0, (in.h - 48.0 - kh) * 0.45);
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw4, kh}, id + ".cutoff", "CUTOFF", "", false, xpTeal,
                        [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ky, cw4, kh}, id + ".resonance", "RESON", "", false, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ky, cw4, kh}, id + ".fltEnvAmt", "ENV AMT", "", true, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ky, cw4, kh}, id + ".kbdTrack", "KBD TRK", "", false, xpTeal);
  }

  // --- VOICE / LAG PROCESSOR / OUTPUT ---
  drawSectionWithTip(ctx, rt, cOut, "VOICE · LAG · OUTPUT",
                     tr("6-voice assignment, stereo pan spread, Lag Processor & calibrated -dB master", "Przydział 6 głosów, panorama stereo, procesor Lag i kalibrowany master -dB"), xpGold);
  {
    const RectF in{cOut.x + 8.0, cOut.y + 28.0, cOut.w - 16.0, cOut.h - 34.0};
    const double hw = in.w * 0.5;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, hw - 3.0, 32.0}, id + ".polyMode", "ASSIGN",
                            {{"poly", "POLY"}, {"unison", "UNI"}}, false, tr("Polyphony mode", "Tryb polifonii"), xpGold);
    drawAndRegisterDropdown(ctx, rt, {in.x + hw + 3.0, in.y, hw - 3.0, 32.0}, id + ".lagSrc", "LAG SRC",
                            {{"kbd", "KBD"}, {"lfo1", "LFO 1"}, {"env1", "ENV 1"}, {"wheel", "WHEEL"}, {"vel", "VEL"}},
                            tr("Lag Processor input source (route via LAG in Matrix)", "Źródło wejściowe procesora Lag (trasa LAG w matrycy)"), xpTeal);
    const double remH = std::max(108.0, in.h - 38.0);
    const double kh = (remH - 4.0) * 0.5;
    const double kr1 = in.y + 38.0;
    const double kr2 = kr1 + kh + 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, kr1, hw, kh}, id + ".unisonDetune", "DETUNE", "", false, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + hw, kr1, hw, kh}, id + ".panSpread", "SPREAD", "", false, xpTeal);
    drawAndRegisterKnob(ctx, rt, {in.x, kr2, hw, kh}, id + ".lagRate", "LAG", tr("Lag slew / portamento time", "Czas wygładzania Lag / Portamento"), false, xpTeal,
                        [](double v) { return formatMsExp(v, 0.001, 1.15, 2.2); });
    drawAndRegisterKnob(ctx, rt, {in.x + hw, kr2, hw, kh}, id + ".masterVol", "VOLUME", tr("Master volume (-dB headroom)", "Głośność główna (skala -dB)"), false, rt.skin && rt.skin->frameless ? rt.colors.accent : oneAccent ? rt.colors.accent2 : xpGold);
  }

  // BOTTOM ROW: 3× ENVELOPES (32%) | LFO 1-3 · RAMPS · TRACKING (30%) | 10-SLOT MATRIX (38%)
  const double by = r.y + topH + gap;
  const double wEnv = tw * 0.32;
  const double wLfo = tw * 0.30;
  const double wMat = tw - wEnv - wLfo;
  const RectF cEnv{r.x, by, wEnv, botH};
  const RectF cLfo{cEnv.right() + gap, by, wLfo, botH};
  const RectF cMat{cLfo.right() + gap, by, wMat, botH};

  // --- 3× ENVELOPES (ENV1, ENV2, ENV3 DADSR — strictly in ms/s matching SynthsPart2 DSP!) ---
  drawSectionWithTip(ctx, rt, cEnv, "ENVELOPES (1 · 2 · 3 DADSR)",
                     tr("3 per-voice envelopes: ENV 1 (Filter), ENV 2 (VCA), ENV 3 (Delayed Matrix DADSR)", "3 obwiednie na głos: ENV 1 (Filtr), ENV 2 (VCA), ENV 3 (Opóźniona DADSR do matrycy)"), xpTeal);
  {
    const RectF in{cEnv.x + 6.0, cEnv.y + 27.0, cEnv.w - 12.0, cEnv.h - 32.0};
    const double rowGap = 3.0;
    const double rh = (in.h - 2.0 * rowGap) / 3.0;
    auto drawEnvRow = [&](int row, const char* tag, const std::string& p, bool hasDelay, double maxAtk, double maxDec) {
      const double y = in.y + row * (rh + rowGap);
      drawText(ctx, themes_.makeMonoFont(8.4f, true), tag, in.x + 2.0, y + rh * 0.5, 30.0, xpTeal, TextAlign::Left);
      const double rx = in.x + 32.0;
      const int cols = hasDelay ? 5 : 4;
      const double kw = (in.w - 32.0) / cols;
      int idx = 0;
      if (hasDelay) {
        drawAndRegisterKnob(ctx, rt, {rx + (idx++) * kw, y, kw, rh}, id + "." + p + "Delay", "DLY",
                            tr("Envelope delay time", "Opóźnienie startu obwiedni"), false, xpTeal,
                            [](double v) { return v <= 0.01 ? std::string("0ms") : formatMsExp(v, 0.0, 2.5, 2.0); });
      }
      drawAndRegisterKnob(ctx, rt, {rx + (idx++) * kw, y, kw, rh}, id + "." + p + "Attack", "ATK",
                          tr("Attack time", "Czas ataku"), false, xpTeal,
                          [maxAtk](double v) { return formatMsExp(v, 0.002, maxAtk, 2.3); });
      drawAndRegisterKnob(ctx, rt, {rx + (idx++) * kw, y, kw, rh}, id + "." + p + "Decay", "DEC",
                          tr("Decay time", "Czas opadania"), false, xpTeal,
                          [maxDec](double v) { return formatMsExp(v, 0.006, maxDec, 2.3); });
      drawAndRegisterKnob(ctx, rt, {rx + (idx++) * kw, y, kw, rh}, id + "." + p + "Sustain", "SUS",
                          tr("Sustain level", "Poziom podtrzymania"), false, xpTeal);
      drawAndRegisterKnob(ctx, rt, {rx + (idx++) * kw, y, kw, rh}, id + "." + p + "Release", "REL",
                          tr("Release time", "Czas wybrzmienia"), false, xpTeal,
                          [](double v) { return formatMsExp(v, 0.006, 6.0, 2.3); });
    };
    drawEnvRow(0, "ENV1", "env1", false, 4.5, 6.0);
    drawEnvRow(1, "ENV2", "env2", false, 4.0, 5.8);
    drawEnvRow(2, "ENV3", "env3", true, 4.5, 6.0);
  }

  // --- LFO 1–3 · RAMP 1–2 · TRACKING GENERATOR ---
  drawSectionWithTip(ctx, rt, cLfo, "LFO 1–3 · RAMPS · TRACKING",
                     tr("3 multi-wave LFOs, Dual Ramp Generators & 6-Curve Tracking Shaper", "3 wielofalowe LFO, 2 generatory Ramp oraz 6-krzywowy Tracking Generator"), xpTeal);
  {
    const RectF in{cLfo.x + 8.0, cLfo.y + 27.0, cLfo.w - 16.0, cLfo.h - 32.0};
    const double lfoH = 31.0;
    const std::vector<DropdownOption> shapes = {{"tri", "TRI"}, {"saw", "SAW"}, {"square", "SQR"}, {"sh", "S&H"}, {"sine", "SIN"}};
    for (int i = 1; i <= 3; ++i) {
      const double y = in.y + (i - 1) * (lfoH + 3.0);
      const std::string lp = id + ".lfo" + std::to_string(i);
      const bool s = model_.getBool(id, "lfo" + std::to_string(i) + "Sync", false);
      const double rateV = model_.getNum(id, "lfo" + std::to_string(i) + "Rate", 0.3);
      const std::string rTxt = s ? formatBpmDivision(rateV) : formatLfoHzRange(rateV, 0.08, 12.8);
      drawText(ctx, themes_.makeMonoFont(8.4f, true), "L" + std::to_string(i), in.x + 1.0, y + lfoH * 0.5, 18.0, xpTeal, TextAlign::Left);
      const double fadW = std::max(56.0, in.w - 196.0);
      drawAndRegisterFader(ctx, rt, {in.x + 20.0, y + 7.0, fadW, 17.0}, lp + "Rate", "",
                           "LFO " + std::to_string(i) + " Rate (" + rTxt + ")", false, xpTeal,
                           [s](double v) { return s ? formatBpmDivision(v) : formatLfoHzRange(v, 0.08, 12.8); });
      drawText(ctx, themes_.makeMonoFont(8.0f, false), rTxt, in.x + 22.0 + fadW, y + lfoH * 0.5, 44.0, rt.colors.dim, TextAlign::Left);
      drawAndRegisterDropdown(ctx, rt, {in.right() - 122.0, y + 3.0, 74.0, 24.0}, lp + "Shape", "", shapes, tr("LFO waveform", "Kształt LFO"), xpTeal);
      drawAndRegisterActionButton(ctx, rt, {in.right() - 44.0, y + 4.0, 44.0, 22.0}, lp + "Sync", "SYNC", s, xpTeal,
                                  "LFO Sync", "", [this, i, s]() {
                                    model_.setInstrumentParam("xpanda", "lfo" + std::to_string(i) + "Sync", Dsp::ParamVal::fromBool(!s));
                                  }, 8.0f, true);
    }

    // Dual Ramp Generators (RAMP 1 & RAMP 2 — time in ms/s!)
    const double rmpY = in.y + 106.0;
    const double hw = (in.w - 10.0) * 0.5;
    const std::string r1Txt = formatMsExp(model_.getNum(id, "rampTime", 0.35), 0.008, 4.2, 2.2);
    const std::string r2Txt = formatMsExp(model_.getNum(id, "ramp2Time", 0.55), 0.008, 4.2, 2.2);
    drawText(ctx, themes_.makeMonoFont(8.2f, true), "RAMP 1 · " + r1Txt, in.x + hw * 0.5, rmpY + 6.0, hw, rt.colors.dim, TextAlign::Center);
    drawAndRegisterFader(ctx, rt, {in.x, rmpY + 14.0, hw, 18.0}, id + ".rampTime", "", tr("Ramp 1 attack ramp time", "Czas narastania Ramp 1"), false, xpGold,
                         [](double v) { return formatMsExp(v, 0.008, 4.2, 2.2); });
    drawText(ctx, themes_.makeMonoFont(8.2f, true), "RAMP 2 · " + r2Txt, in.x + hw + 10.0 + hw * 0.5, rmpY + 6.0, hw, rt.colors.dim, TextAlign::Center);
    drawAndRegisterFader(ctx, rt, {in.x + hw + 10.0, rmpY + 14.0, hw, 18.0}, id + ".ramp2Time", "", tr("Ramp 2 attack ramp time", "Czas narastania Ramp 2"), false, xpGold,
                         [](double v) { return formatMsExp(v, 0.008, 4.2, 2.2); });

    // Tracking Generator (TRK SRC · TRK CURVE · TRK DEPTH)
    const double trkY = in.bottom() - 48.0;
    const double ddW = (in.w - 76.0) * 0.5;
    drawAndRegisterDropdown(ctx, rt, {in.x, trkY + 8.0, ddW - 3.0, 36.0}, id + ".trkSrc", "TRK SRC",
                            {{"kbd", "KBD"}, {"vel", "VEL"}, {"lfo1", "LFO1"}, {"env1", "ENV1"}, {"wheel", "WHL"}},
                            tr("Tracking Generator input source", "Źródło wejściowe Tracking Generatora"), xpGold);
    drawAndRegisterDropdown(ctx, rt, {in.x + ddW + 3.0, trkY + 8.0, ddW - 3.0, 36.0}, id + ".trkShape", "CURVE",
                            {{"linear", "LIN"}, {"exp", "EXP"}, {"s_curve", "S-CRV"}, {"bell", "BELL"}, {"inv_v", "INV-V"}, {"step", "STEP"}},
                            tr("Non-linear Tracking Generator shaper curve", "Nieliniowa krzywa kształtująca Tracking Generatora"), xpGold);
    drawText(ctx, themes_.makeMonoFont(8.2f, true), "TRK DEPTH", in.right() - 34.0, trkY + 14.0, 68.0, rt.colors.dim, TextAlign::Center);
    drawAndRegisterFader(ctx, rt, {in.right() - 68.0, trkY + 24.0, 68.0, 18.0}, id + ".trkDepth", "",
                         tr("Tracking Generator depth (-100%..+100%)", "Głębokość Tracking Generatora (-100%..+100%)"), false, xpGold);
  }

  // --- 10-SLOT MODULATION MATRIX (SCROLLABLE 1..10 WITH PER-SLOT ON/OFF) ---
  drawSectionWithTip(ctx, rt, cMat, "10-SLOT MODULATION MATRIX",
                     tr("10-slot scrollable Matrix with per-slot ON/OFF, 14 sources (incl. TRK, LAG, RAMP 2) & 16 destinations", "10-slotowa przewijana matryca z włącznikami ON/OFF, 14 źródłami (m.in. TRK, LAG, RAMP 2) i 16 celami"), xpGold);
  {
    int activeSlotCount = 0;
    for (int m = 1; m <= 10; ++m) {
      const bool on = model_.getBool(id, "mod" + std::to_string(m) + "On", true);
      const std::string src = model_.getStr(id, "mod" + std::to_string(m) + "Src", "none");
      const double amt = model_.getNum(id, "mod" + std::to_string(m) + "Amt", 0.0);
      if (on && src != "none" && std::abs(amt) > 0.002) ++activeSlotCount;
    }
    if (rt.skin) rt.skin->inset(ctx, rt, {cMat.right() - 92.0, cMat.y + 3.0, 78.0, 16.0}, Skin::Spot::Pill);
    drawText(ctx, themes_.makeMonoFont(7.8f, true),
             std::to_string(activeSlotCount) + "/10 ACTIVE",
             cMat.right() - (rt.forgeNew ? 18.0 : rt.skin && rt.skin->plugOpens ? 20.0 : 10.0), cMat.y + 10.5, 90.0,
             rt.forgeNew ? makeIndustrialEnamelRamp(xpGold).inkOnBase : activeSlotCount > 0 ? xpGold : rt.colors.dim, TextAlign::Right);

    const RectF in = cMat.inset(8.0, 24.0);
    const std::vector<DropdownOption> srcs = {
        {"none", "OFF"}, {"env1", "ENV 1"}, {"env2", "ENV 2"}, {"env3", "ENV 3"},
        {"lfo1", "LFO 1"}, {"lfo2", "LFO 2"}, {"lfo3", "LFO 3"},
        {"ramp", "RAMP 1"}, {"ramp2", "RAMP 2"}, {"vel", "VEL"}, {"kbd", "KBD"},
        {"wheel", "WHEEL"}, {"trk", "TRK GEN"}, {"lag", "LAG"},
    };
    const std::vector<DropdownOption> dsts = {
        {"vco1Pitch", "VCO1 PIT"}, {"vco2Pitch", "VCO2 PIT"}, {"vco12Pitch", "VCO1+2"},
        {"vco1Pw", "VCO1 PW"}, {"vco2Pw", "VCO2 PW"}, {"fmAmt", "LIN FM"},
        {"cutoff", "CUTOFF"}, {"resonance", "RESON"}, {"vca", "VCA"},
        {"lfo1Rate", "LFO1 RT"}, {"lfo2Rate", "LFO2 RT"}, {"pan", "PAN"},
        {"vco1Lvl", "VCO1 LVL"}, {"vco2Lvl", "VCO2 LVL"}, {"noiseLvl", "NOISE"}, {"fltEnvAmt", "FLT ENV"},
    };

    const double sbW = 7.0;
    const double sbGap = 5.0;
    const RectF listVp{in.x, in.y, in.w - sbW - sbGap, in.h};
    const double rh = listVp.h / 5.0;
    const double totalH = rh * 10.0;
    const double maxScrollY = std::max(0.0, totalH - listVp.h);
    xpandaMatrixScrollY_ = std::clamp(xpandaMatrixScrollY_, 0.0, maxScrollY);

    // Wheel scrolling over the entire 10-slot matrix viewport
    registerCustomHit(listVp, "xp.mat.wheel", "", "",
                      [](double, double, int, Modifiers) {}, nullptr, nullptr, nullptr,
                      [this, maxScrollY](double, double dy) {
                        xpandaMatrixScrollY_ = std::clamp(xpandaMatrixScrollY_ - dy * 36.0, 0.0, maxScrollY);
                        dirty_ = true;
                      });

    ctx.save();
    ctx.clip_to_rect(BLRect(listVp.x, listVp.y, listVp.w, listVp.h));
    for (int row = 0; row < 10; ++row) {
      const int m = row + 1;
      const double y = listVp.y + row * rh - xpandaMatrixScrollY_;
      if (y + rh < listVp.y - 2.0 || y > listVp.bottom() + 2.0) continue;

      const std::string mp = id + ".mod" + std::to_string(m);
      const std::string onKey = "mod" + std::to_string(m) + "On";
      const bool slotOn = model_.getBool(id, onKey, true);
      const double rowRight = listVp.right();

      // Per-slot ON/OFF button
      const RectF onR{listVp.x, y + (rh - 20.0) * 0.5, 30.0, 20.0};
      drawAndRegisterActionButton(
          ctx, rt, onR, "xp.mat.on." + std::to_string(m), slotOn ? "ON" : "OFF", slotOn,
          slotOn ? xpGold : rt.colors.dim,
          std::string(tr("Toggle Matrix Slot M", "Włącz/wyłącz slot matrycy M")) + std::to_string(m),
          tr("Bypasses this modulation slot without clearing its routing", "Wyłącza ten slot modulacji bez kasowania jego ustawień"),
          [this, id, onKey, slotOn]() {
            model_.setInstrumentParam(id, onKey, Dsp::ParamVal::fromBool(!slotOn));
            dirty_ = true;
          },
          7.4f, true);

      const uint32_t lblCol = slotOn ? xpGold : ThemeEngine::withAlpha(rt.colors.dim, 160);
      drawText(ctx, themes_.makeMonoFont(8.8f, true), "M" + std::to_string(m),
               onR.right() + 4.0, y + rh * 0.5, 24.0, lblCol, TextAlign::Left);

      const double ddStart = onR.right() + 29.0;
      const double rightClusterW = 104.0;
      const double arrowGap = 14.0;
      const double ddW = std::max(54.0, (rowRight - rightClusterW - ddStart - arrowGap) * 0.5);
      const uint32_t ddAcc = slotOn ? xpTeal : ThemeEngine::withAlpha(rt.colors.dim, 140);
      drawAndRegisterDropdown(ctx, rt, {ddStart, y + (rh - 24.0) * 0.5, ddW, 24.0}, mp + "Src", "", srcs,
                              std::string(tr("Matrix slot source M", "Źródło slotu M")) + std::to_string(m), ddAcc);
      drawText(ctx, themes_.makeMonoFont(9.2f, true), "→", ddStart + ddW + 2.0, y + rh * 0.5, 10.0,
               rt.colors.dim, TextAlign::Center);
      drawAndRegisterDropdown(ctx, rt, {ddStart + ddW + arrowGap, y + (rh - 24.0) * 0.5, ddW, 24.0}, mp + "Dst", "", dsts,
                              std::string(tr("Matrix slot destination M", "Cel slotu M")) + std::to_string(m), ddAcc);

      const double amt = model_.getNum(id, "mod" + std::to_string(m) + "Amt", 0.0);
      const RectF ar{rowRight - 98.0, y + (rh - 18.0) * 0.5, 62.0, 18.0};
      drawAndRegisterFader(ctx, rt, ar, mp + "Amt", "",
                           std::string(tr("Matrix modulation depth M", "Głębokość modulacji M")) + std::to_string(m) + " (-100%..+100%)",
                           false, slotOn ? xpGold : ThemeEngine::withAlpha(rt.colors.dim, 150));
      char aBuf[16]{};
      std::snprintf(aBuf, sizeof(aBuf), "%+d%%", static_cast<int>(std::llround(amt * 100.0)));
      drawText(ctx, themes_.makeMonoFont(8.2f, true), aBuf, rowRight - 1.0, y + rh * 0.5, 34.0,
               slotOn ? rt.colors.text : ThemeEngine::withAlpha(rt.colors.dim, 160), TextAlign::Right);
    }
    ctx.restore();

    // Vertical scrollbar track + draggable thumb (replaces 1-5 | 6-10 switcher)
    const RectF vsb{in.right() - sbW, listVp.y, sbW, listVp.h};
    ctx.set_fill_style(col(0xFF070A10u));
    ctx.fill_round_rect(vsb.x, vsb.y, vsb.w, vsb.h, 3.5);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 120)));
    ctx.set_stroke_width(0.8);
    ctx.stroke_round_rect(vsb.x + 0.5, vsb.y + 0.5, vsb.w - 1.0, vsb.h - 1.0, 3.5);
    const double thumbH = std::max(28.0, vsb.h * (listVp.h / totalH));
    const double frac = (maxScrollY > 0.5) ? (xpandaMatrixScrollY_ / maxScrollY) : 0.0;
    const double thumbY = vsb.y + frac * (vsb.h - thumbH);
    const bool sbHov = (hoveredId_ == "xp.mat.vsb");
    ctx.set_fill_style(col(sbHov ? ThemeEngine::brighten(xpGold, 1.2f) : ThemeEngine::withAlpha(xpGold, 220)));
    ctx.fill_round_rect(vsb.x + 1.0, thumbY + 1.0, vsb.w - 2.0, thumbH - 2.0, 2.5);

    auto applyVScroll = [this, vsb, thumbH, maxScrollY](double ly) {
      double f = std::clamp((ly - vsb.y - thumbH * 0.5) / std::max(1.0, vsb.h - thumbH), 0.0, 1.0);
      xpandaMatrixScrollY_ = f * maxScrollY;
      dirty_ = true;
    };
    registerCustomHit({vsb.x - 4.0, vsb.y, vsb.w + 8.0, vsb.h}, "xp.mat.vsb",
                      tr("Scroll 10-Slot Modulation Matrix", "Przewiń 10-slotową matrycę modulacji"),
                      tr("Drag up/down or use mouse wheel to access slots M1–M10", "Przeciągnij w górę/dół lub użyj kółka myszy (sloty M1–M10)"),
                      [applyVScroll](double, double ly, int btn, Modifiers) { if (btn == 0) applyVScroll(ly); },
                      [applyVScroll](double, double ly) { applyVScroll(ly); });
  }
}

} // namespace VibeVolt::Ui
