#include "../UiApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace VibeVolt::Ui {

namespace {

inline BLRgba32 col(uint32_t argb) noexcept {
  return BLRgba32(argb);
}

enum class FxChainStage : uint8_t { Drive = 0, Mod = 1, Delay = 2, Reverb = 3, Eq = 4, Comp = 5 };

std::array<FxChainStage, 6> parseFxChainOrder(std::string_view csv) noexcept {
  std::array<FxChainStage, 6> out = {
      FxChainStage::Drive, FxChainStage::Mod, FxChainStage::Delay,
      FxChainStage::Reverb, FxChainStage::Eq, FxChainStage::Comp};
  if (csv.empty()) return out;
  std::array<bool, 6> used{};
  int count = 0;
  size_t pos = 0;
  while (pos < csv.size() && count < 6) {
    size_t comma = csv.find(',', pos);
    std::string_view tok = (comma == std::string_view::npos) ? csv.substr(pos) : csv.substr(pos, comma - pos);
    pos = (comma == std::string_view::npos) ? csv.size() : (comma + 1);
    while (!tok.empty() && tok.front() == ' ') tok.remove_prefix(1);
    while (!tok.empty() && tok.back() == ' ') tok.remove_suffix(1);
    int id = -1;
    if (tok == "drive") id = 0;
    else if (tok == "mod") id = 1;
    else if (tok == "delay") id = 2;
    else if (tok == "reverb") id = 3;
    else if (tok == "eq") id = 4;
    else if (tok == "comp") id = 5;
    if (id >= 0 && !used[static_cast<size_t>(id)]) {
      used[static_cast<size_t>(id)] = true;
      out[static_cast<size_t>(count++)] = static_cast<FxChainStage>(id);
    }
  }
  for (int id = 0; id < 6 && count < 6; ++id) {
    if (!used[static_cast<size_t>(id)]) out[static_cast<size_t>(count++)] = static_cast<FxChainStage>(id);
  }
  return out;
}

std::string formatFxChainOrder(const std::array<FxChainStage, 6>& order) {
  static constexpr const char* kNames[6] = {"drive", "mod", "delay", "reverb", "eq", "comp"};
  std::string s;
  s.reserve(40);
  for (size_t i = 0; i < 6; ++i) {
    if (i > 0) s.push_back(',');
    s += kNames[static_cast<size_t>(order[i]) % 6];
  }
  return s;
}

void drawSyncMiniBtn(UiApp& app,
                     BLContext& ctx,
                     const ResolvedTheme& rt,
                     const RectF& r,
                     const std::string& syncCanonicalId,
                     uint32_t accent,
                     const char* label = "SYNC") {
  const bool on = app.model().getCanonicalNormalized(syncCanonicalId) >= 0.5;
  app.drawAndRegisterActionButton(ctx, rt, r, syncCanonicalId, label, on, accent,
                                  std::string("BPM ") + label, "Synchronizuj czas/tempo z zegarem BPM",
                                  [&app, syncCanonicalId, on]() {
                                    app.model().setCanonicalNormalized(syncCanonicalId, on ? 0.0 : 1.0);
                                  },
                                  7.6f, true);
}

} // namespace

// ============================================================================
// Dual-Deck Live Top Visualizers (Oscilloscope, Filter Curve, Envelope Curve)
// ============================================================================

void UiApp::renderDualDeckVisualizers(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const double gap = 8.0;
  const double w = (r.w - 2.0 * gap) / 3.0;
  const std::string& id = model_.activeInstrumentId();

  auto drawScreen = [&](const RectF& sr, const char* title) {
    drawOledWindow(ctx, rt, sr, rt.colors.accent, 5.0, false);

    // Subtle oscilloscope grid
    ctx.set_stroke_style(col(0x16FFFFFFu));
    ctx.set_stroke_width(0.75);
    ctx.stroke_line(sr.x + 4.0, sr.cy(), sr.right() - 4.0, sr.cy());
    for (int g = 1; g < 4; ++g) {
      double gx = sr.x + (sr.w * g) / 4.0;
      ctx.stroke_line(gx, sr.y + 14.0, gx, sr.bottom() - 4.0);
    }
    drawText(ctx, themes_.makeMonoFont(7.8f, true), title, sr.x + 8.0, sr.y + 8.5, sr.w - 16.0,
             ThemeEngine::withAlpha(rt.colors.lcdText, 210), TextAlign::Left);
  };

  // 1. Live Oscilloscope (lock-free UiTelemetry ring buffer)
  const RectF s1{r.x, r.y, w, r.h};
  drawScreen(s1, "OSCILLOSCOPE · LIVE");
  {
    const RectF plot{s1.x + 6.0, s1.y + 16.0, s1.w - 12.0, s1.h - 22.0};
    BLPath wave;
    auto tel = bridge_ ? bridge_->getTelemetry() : nullptr;
    constexpr int N = 128;
    uint32_t wpos = tel ? tel->scopeWritePos.load(std::memory_order_acquire) : 0u;
    for (int i = 0; i < N; ++i) {
      float samp = 0.0f;
      if (tel) {
        uint32_t idx = (wpos - N + static_cast<uint32_t>(i)) & (Dsp::UiTelemetry::SCOPE_SIZE - 1u);
        samp = std::clamp(tel->scopeRing[idx].load(std::memory_order_relaxed), -1.0f, 1.0f);
      }
      double px = plot.x + (plot.w * i) / (N - 1);
      double py = plot.cy() - samp * (plot.h * 0.44);
      if (i == 0) wave.move_to(px, py);
      else wave.line_to(px, py);
    }
    ctx.set_stroke_style(col(rt.colors.lcdText));
    ctx.set_stroke_width(1.6);
    ctx.stroke_path(wave);
  }

  // 2. Filter Transfer Curve (interactive drag adjusts cutoff & resonance!)
  const RectF s2{r.x + w + gap, r.y, w, r.h};
  drawScreen(s2, "FILTER RESPONSE");
  {
    const std::string cutKey = (id == "mvs20") ? "lpfCutoff" : "cutoff";
    const std::string resKey = (id == "mvs20") ? "lpfPeak" : (id == "modelv" ? "emphasis" : "resonance");
    const double cut = std::clamp(model_.getNum(id, cutKey, 0.55), 0.0, 1.0);
    const double res = std::clamp(model_.getNum(id, resKey, 0.28), 0.0, 1.0);
    const RectF plot{s2.x + 8.0, s2.y + 18.0, s2.w - 16.0, s2.h - 24.0};

    BLPath curve;
    BLPath fill;
    constexpr int N = 64;
    for (int i = 0; i < N; ++i) {
      double xNorm = static_cast<double>(i) / (N - 1);
      double ratio = std::pow(2.0, (xNorm - cut) * 6.5);
      double mag = 1.0 / std::sqrt(1.0 + std::pow(ratio, 4.0));
      double bump = res * 0.85 * std::exp(-std::pow((xNorm - cut) / 0.075, 2.0));
      double yNorm = std::clamp(mag * 0.62 + bump * 0.36, 0.02, 0.96);
      double px = plot.x + xNorm * plot.w;
      double py = plot.bottom() - yNorm * plot.h;
      if (i == 0) {
        curve.move_to(px, py);
        fill.move_to(px, plot.bottom());
        fill.line_to(px, py);
      } else {
        curve.line_to(px, py);
        fill.line_to(px, py);
      }
    }
    fill.line_to(plot.right(), plot.bottom());
    fill.close();
    ctx.set_fill_style(col(ThemeEngine::withAlpha(rt.colors.accent, 38)));
    ctx.fill_path(fill);
    ctx.set_stroke_style(col(rt.colors.accent));
    ctx.set_stroke_width(1.8);
    ctx.stroke_path(curve);

    // Cutoff node dot
    const double dotX = plot.x + cut * plot.w;
    const double dotY = plot.bottom() - std::clamp(0.45 + res * 0.48, 0.1, 0.94) * plot.h;
    ctx.set_fill_style(col(0xFFFFFFFFu));
    ctx.fill_circle(dotX, dotY, 3.0);
  }

  // 3. Envelope Contour Curve (ADSR)
  const RectF s3{r.x + 2.0 * (w + gap), r.y, w, r.h};
  drawScreen(s3, "ENVELOPE CONTOUR");
  {
    const double a = std::clamp(model_.getNum(id, "attack", model_.getNum(id, "ampAttack", model_.getNum(id, "adsrAttack", 0.08))), 0.0, 1.0);
    const double d = std::clamp(model_.getNum(id, "decay", model_.getNum(id, "ampDecay", model_.getNum(id, "adsrDecay", 0.35))), 0.0, 1.0);
    const double su = std::clamp(model_.getNum(id, "sustain", model_.getNum(id, "ampSustain", model_.getNum(id, "adsrSustain", 0.65))), 0.0, 1.0);
    const double rl = std::clamp(model_.getNum(id, "release", model_.getNum(id, "ampRelease", model_.getNum(id, "adsrRelease", 0.30))), 0.0, 1.0);
    const RectF plot{s3.x + 8.0, s3.y + 18.0, s3.w - 16.0, s3.h - 24.0};

    const double x0 = plot.x;
    const double x1 = x0 + (0.04 + a * 0.24) * plot.w;
    const double x2 = x1 + (0.06 + d * 0.24) * plot.w;
    const double x3 = plot.x + 0.72 * plot.w;
    const double x4 = std::min(plot.right(), x3 + (0.05 + rl * 0.23) * plot.w);
    const double yTop = plot.y + 3.0;
    const double ySus = plot.bottom() - su * (plot.h - 4.0);

    BLPath envP;
    envP.move_to(x0, plot.bottom());
    envP.line_to(x1, yTop);
    envP.line_to(x2, ySus);
    envP.line_to(x3, ySus);
    envP.line_to(x4, plot.bottom());

    BLPath envFill = envP;
    envFill.close();
    ctx.set_fill_style(col(ThemeEngine::withAlpha(rt.colors.accent2, 34)));
    ctx.fill_path(envFill);
    ctx.set_stroke_style(col(rt.colors.accent2));
    ctx.set_stroke_width(1.8);
    ctx.stroke_path(envP);
  }
}

// ============================================================================
// FX Rack View (Global Master + 14 Per-Channel Racks — 6 Modules, Zero Scroll!)
// ============================================================================

void UiApp::renderFxRackView(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  ctx.set_fill_style(col(rt.colors.panel));
  ctx.fill_rect(r.x, r.y, r.w, r.h);

  const std::string scope = activeFxScope();
  const auto* activeIm = model_.findInstrument(model_.activeInstrumentId());
  const std::string activeName = activeIm ? activeIm->name : model_.activeInstrumentId();
  const uint32_t activeAcc = activeIm ? activeIm->accentColor : rt.colors.accent;

  const bool isBiosFx = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);

  // Compact Header Bar: INSTRUMENT (<Active>) | MASTER toggle + Active FX Summary + DRY/BYPASS + Live Mini Oscilloscope
  const RectF bar{r.x + 10.0, r.y + 8.0, r.w - 20.0, 30.0};
  ctx.set_fill_style(col(isBiosFx ? rt.colors.header : 0xFF10131Bu));
  ctx.fill_round_rect(bar.x, bar.y, bar.w, bar.h, isBiosFx ? 0.0 : 5.0);
  ctx.set_stroke_style(col(isBiosFx ? rt.colors.border : ThemeEngine::withAlpha(rt.colors.border, 160)));
  ctx.stroke_round_rect(bar.x + 0.5, bar.y + 0.5, bar.w - 1.0, bar.h - 1.0, isBiosFx ? 0.0 : 5.0);

  // Right side of header bar: Live Mini Oscilloscope + DRY / BYPASS reset button
  const double scopeW = 132.0;
  const double resetW = 92.0;
  const RectF scopeR{bar.right() - scopeW - 5.0, bar.y + 3.0, scopeW, 24.0};
  drawLiveMiniScope(ctx, rt, scopeR, fxMasterMode_ ? 0xFFF59E0Bu : activeAcc);

  const bool isFxBypassed = model_.getFxBool(scope, "fxBypass", false);
  const uint32_t bypassCol = fxMasterMode_ ? 0xFFF59E0Bu : activeAcc;
  const RectF bypassR{scopeR.x - resetW - 6.0, bar.y + 4.0, resetW, 22.0};
  const bool bypHov = (hoveredId_ == "fx.bypass.toggle");
  if (isBiosFx) {
    ctx.set_fill_style(col(isFxBypassed ? bypassCol : (bypHov ? 0xFF1E293Bu : 0xFF111824u)));
    ctx.fill_rect(bypassR.x, bypassR.y, bypassR.w, bypassR.h);
    ctx.set_stroke_style(col(isFxBypassed ? 0xFFFFFFFFu : rt.colors.border));
    ctx.set_stroke_width(1.0);
    ctx.stroke_rect(bypassR.x + 0.5, bypassR.y + 0.5, bypassR.w - 1.0, bypassR.h - 1.0);
    ctx.set_fill_style(col(isFxBypassed ? 0xFF090C12u : 0xFF334155u));
    ctx.fill_rect(bypassR.x + 7.0, bypassR.cy() - 2.0, 4.0, 4.0);
    drawText(ctx, themes_.makeMonoFont(7.8f, true), "BYPASS", bypassR.x + 14.0 + (bypassR.w - 18.0) * 0.5, bypassR.cy(), bypassR.w - 18.0,
             isFxBypassed ? 0xFF090C12u : rt.colors.text, TextAlign::Center);
  } else {
    ctx.set_fill_style(col(isFxBypassed ? ThemeEngine::blendColor(0xFF111622u, bypassCol, 0.28f)
                                        : (bypHov ? 0xFF1D2434u : 0xFF131824u)));
    ctx.fill_round_rect(bypassR.x, bypassR.y, bypassR.w, bypassR.h, 4.0);
    ctx.set_stroke_style(col(isFxBypassed ? ThemeEngine::withAlpha(bypassCol, 235)
                                          : ThemeEngine::withAlpha(rt.colors.border, bypHov ? 200 : 130)));
    ctx.set_stroke_width(isFxBypassed ? 1.15 : 0.9);
    ctx.stroke_round_rect(bypassR.x + 0.5, bypassR.y + 0.5, bypassR.w - 1.0, bypassR.h - 1.0, 4.0);
    // Instrument-colored status LED dot (lit when BYPASS is active)
    const double dotX = bypassR.x + 12.0;
    if (isFxBypassed) {
      ctx.save();
      ctx.set_comp_op(BL_COMP_OP_PLUS);
      ctx.set_fill_style(col(ThemeEngine::withAlpha(bypassCol, 145)));
      ctx.fill_circle(dotX, bypassR.cy(), 5.2);
      ctx.restore();
      ctx.set_fill_style(col(ThemeEngine::blendColor(bypassCol, 0xFFFFFFFFu, 0.25f)));
      ctx.fill_circle(dotX, bypassR.cy(), 2.8);
    } else {
      ctx.set_fill_style(col(0xFF2B3444u));
      ctx.fill_circle(dotX, bypassR.cy(), 2.5);
    }
    drawText(ctx, themes_.makeMonoFont(7.8f, true), "BYPASS", bypassR.x + 18.0 + (bypassR.w - 22.0) * 0.5, bypassR.cy(), bypassR.w - 22.0,
             isFxBypassed ? 0xFFFFFFFFu : ThemeEngine::withAlpha(rt.colors.text, 210), TextAlign::Center);
  }
  registerCustomHit(bypassR, "fx.bypass.toggle",
                    std::string(tr("FX Rack A/B Bypass (", "A/B Bypass racka FX (")) +
                        (fxMasterMode_ ? std::string("MASTER") : activeName) + ")",
                    tr("LMB: Toggle full rack bypass without losing settings · RMB: Reset rack to defaults",
                       "LPM: Omiń cały rack bez utraty ustawień · PPM: Wyzeruj rack do ustawień domyślnych"),
                    [this, scope, isFxBypassed](double, double, int btn, Modifiers) {
                      if (btn == 0) {
                        model_.setFxParam(scope, "fxBypass", Dsp::ParamVal::fromBool(!isFxBypassed));
                        dirty_ = true;
                      } else if (btn == 1) {
                        model_.resetFxScope(scope);
                        model_.setFxParam(scope, "fxBypass", Dsp::ParamVal::fromBool(false));
                        dirty_ = true;
                      }
                    });

  // Left side: Segmented [ INSTRUMENT · <Active> ] | [ MASTER ] toggle (FX Rack follows left module selector!)
  double bx = bar.x + 6.0;
  const std::string instToggleLbl = std::string("INSTRUMENT · ") + activeName;
  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 4.0, 224.0, 22.0}, "fx.scope.instrument", instToggleLbl,
                              !fxMasterMode_, activeAcc,
                              std::string(tr("Channel FX Insert: ", "Tor Channel FX: ")) + activeName,
                              tr("Automatically follows the instrument selected in the top/left module selector", "Automatycznie podąża za instrumentem wybranym w lewym/górnym selektorze"),
                              [this]() { setFxMasterMode(false); }, 8.4f, true);
  bx += 229.0;

  drawAndRegisterActionButton(ctx, rt, {bx, bar.y + 4.0, 126.0, 22.0}, "fx.scope.global",
                              tr("MASTER (MIX)", "MASTER (SUMA)"),
                              fxMasterMode_, 0xFFF59E0Bu, "Master FX Rack",
                              tr("Global master bus effects (Main Mix 1-2)", "Globalne efekty na głównej szynie sumy (Main Mix 1-2)"),
                              [this]() { setFxMasterMode(true); }, 8.4f, true);
  bx += 136.0;

  // Routing hint & active FX count in center of header
  int onSlots = 0;
  if (model_.getFxBool(scope, "driveEnabled", false)) ++onSlots;
  if (model_.getFxBool(scope, "modEnabled", false)) ++onSlots;
  if (model_.getFxBool(scope, "delayEnabled", false)) ++onSlots;
  if (model_.getFxBool(scope, "reverbEnabled", false)) ++onSlots;
  const std::string hintTxt = fxMasterMode_
                                  ? (std::string(tr("GLOBAL MAIN BUS · ACTIVE FX: ", "GLOBALNA SZYNA MASTER · AKTYWNE FX: ")) + std::to_string(onSlots) + "/4")
                                  : (std::string(tr("FOLLOWS SELECTOR (", "PODĄŻA ZA SELEKTOREM (")) + shortInstrumentLabel(scope) +
                                     tr(") · ACTIVE FX: ", ") · AKTYWNE FX: ") + std::to_string(onSlots) + "/4");
  const double hintW = std::max(60.0, bypassR.x - 10.0 - bx);
  drawText(ctx, themes_.makeMonoFont(8.0f, false), hintTxt, bx, bar.cy(), hintW,
           ThemeEngine::withAlpha(rt.colors.dim, 220), TextAlign::Left);

  // CRITICAL: Channel FX canonical prefix in PARAM_MAP_JSON is "fx.<instId>." (NOT "fx.ch.<instId>.")!
  const std::string pfx = (scope == "global") ? "fx.global." : ("fx." + scope + ".");

  // Compact Interactive Signal Chain Bar (Drag & drop stages to reorder DSP routing while keeping panels fixed!)
  const RectF chainBar{r.x + 10.0, bar.bottom() + 5.0, r.w - 20.0, 26.0};
  {
    ctx.set_fill_style(col(isBiosFx ? rt.colors.sectionBg : 0xFF0D1119u));
    ctx.fill_round_rect(chainBar.x, chainBar.y, chainBar.w, chainBar.h, isBiosFx ? 0.0 : 4.5);
    ctx.set_stroke_style(col(isBiosFx ? rt.colors.border : ThemeEngine::withAlpha(rt.colors.border, 145)));
    ctx.set_stroke_width(isBiosFx ? 1.0 : 0.9);
    ctx.stroke_round_rect(chainBar.x + 0.5, chainBar.y + 0.5, chainBar.w - 1.0, chainBar.h - 1.0, isBiosFx ? 0.0 : 4.5);

    const std::string curChainCsv = model_.getFxStr(scope, "chainOrder", "drive,mod,delay,reverb,eq,comp");
    auto order = parseFxChainOrder(curChainCsv);

    drawText(ctx, themes_.makeMonoFont(7.8f, true), tr("SIGNAL CHAIN", "TOR SYGNAŁU"),
             chainBar.x + 8.0, chainBar.cy(), 84.0, rt.colors.dim, TextAlign::Left);
    drawText(ctx, themes_.makeMonoFont(7.6f, true), "IN →",
             chainBar.x + 96.0, chainBar.cy(), 26.0, ThemeEngine::withAlpha(rt.colors.text, 160), TextAlign::Left);

    const double rstW = 42.0;
    const RectF rstR{chainBar.right() - rstW - 5.0, chainBar.y + 4.0, rstW, 18.0};
    const bool isDefaultOrder = (curChainCsv == "drive,mod,delay,reverb,eq,comp");
    drawAndRegisterActionButton(ctx, rt, rstR, "fx.chain.rst", "RST", false,
                                isDefaultOrder ? rt.colors.dim : rt.colors.accent,
                                tr("Reset Signal Chain order", "Przywróć domyślną kolejność toru"),
                                "DRIVE → MOD → DELAY → REVERB → EQ → COMP",
                                [this, scope]() {
                                  model_.setFxParam(scope, "chainOrder",
                                                    Dsp::ParamVal::fromString("drive,mod,delay,reverb,eq,comp"));
                                }, 7.5f, true);

    drawText(ctx, themes_.makeMonoFont(7.6f, true), "→ OUT",
             rstR.x - 6.0, chainBar.cy(), 36.0, ThemeEngine::withAlpha(rt.colors.text, 160), TextAlign::Right);

    const double slotsX = chainBar.x + 126.0;
    const double slotsRight = rstR.x - 46.0;
    const double slotsW = std::max(240.0, slotsRight - slotsX);
    const double arrowW = 14.0;
    const double tileW = (slotsW - 5.0 * arrowW) / 6.0;

    auto stageMeta = [&](FxChainStage st, const char*& lbl, uint32_t& acc, bool& isOn) {
      switch (st) {
        case FxChainStage::Drive:
          lbl = "DRIVE"; acc = 0xFFEF4444u;
          isOn = model_.getFxBool(scope, "driveEnabled", false);
          break;
        case FxChainStage::Mod:
          lbl = "MOD"; acc = 0xFF38BDF8u;
          isOn = model_.getFxBool(scope, "modEnabled", false);
          break;
        case FxChainStage::Delay:
          lbl = "DELAY"; acc = 0xFF22C55Eu;
          isOn = model_.getFxBool(scope, "delayEnabled", false);
          break;
        case FxChainStage::Reverb:
          lbl = "REVERB"; acc = 0xFFA855F7u;
          isOn = model_.getFxBool(scope, "reverbEnabled", false);
          break;
        case FxChainStage::Eq:
          lbl = "EQ"; acc = 0xFFF59E0Bu;
          isOn = (std::abs(model_.getFxNum(scope, "eqLowDb", 0.0)) > 0.05 ||
                  std::abs(model_.getFxNum(scope, "eqMidDb", 0.0)) > 0.05 ||
                  std::abs(model_.getFxNum(scope, "eqHighDb", 0.0)) > 0.05);
          break;
        case FxChainStage::Comp:
          lbl = "COMP"; acc = 0xFF14B8A6u;
          isOn = (model_.getFxNum(scope, "compRatio", 1.0) > 1.05 ||
                  std::abs(model_.getFxNum(scope, "compMakeup", 1.0) - 1.0) > 0.03);
          break;
      }
    };

    int draggedIdx = -1;
    for (int i = 0; i < 6; ++i) {
      const auto st = order[static_cast<size_t>(i)];
      const char* lbl = "";
      uint32_t acc = rt.colors.accent;
      bool isOn = false;
      stageMeta(st, lbl, acc, isOn);

      const RectF trR{slotsX + i * (tileW + arrowW), chainBar.y + 3.5, tileW, 19.0};
      const std::string hitId = "fx.chain.st." + std::to_string(static_cast<int>(st));
      const bool draggingThis = (activeDragId_ == hitId);
      const bool hov = (hoveredId_ == hitId) || draggingThis;
      if (draggingThis) draggedIdx = i;

      ctx.set_fill_style(col(draggingThis ? 0x33141924u
                                          : (isOn ? ThemeEngine::blendColor(0xFF141924u, acc, hov ? 0.34f : 0.22f)
                                                  : (hov ? 0xFF1B2230u : 0xFF121620u))));
      ctx.fill_round_rect(trR.x, trR.y, trR.w, trR.h, 3.5);
      ctx.set_stroke_style(col(draggingThis ? ThemeEngine::withAlpha(acc, 90)
                                            : (isOn ? ThemeEngine::withAlpha(acc, hov ? 245 : 185)
                                                    : ThemeEngine::withAlpha(rt.colors.border, hov ? 200 : 120))));
      ctx.set_stroke_width(isOn ? 1.1 : 0.85);
      ctx.stroke_round_rect(trR.x + 0.5, trR.y + 0.5, trR.w - 1.0, trR.h - 1.0, 3.5);

      if (!draggingThis) {
        ctx.set_fill_style(col(isOn ? acc : 0x4464748Bu));
        ctx.fill_circle(trR.x + 8.0, trR.cy(), 2.4);
        drawText(ctx, themes_.makeMonoFont(7.8f, true), std::to_string(i + 1) + ". " + lbl,
                 trR.x + 14.0, trR.cy(), trR.w - 18.0,
                 isOn ? 0xFFF8FAFCu : ThemeEngine::withAlpha(rt.colors.dim, 220), TextAlign::Left);
      }

      registerCustomHit(trR, hitId,
                        std::string(tr("Signal Chain Stage: ", "Blok toru sygnału: ")) + lbl,
                        tr("Grab & drag left/right to reorder this FX stage", "Chwyć i przeciągnij w lewo/prawo, aby zmienić kolejność bloku FX"),
                        [](double, double, int, Modifiers) {},
                        [this, scope, st, slotsX, tileW, arrowW](double lx, double) {
                          const int targetPos = std::clamp(
                              static_cast<int>(std::floor((lx - slotsX) / (tileW + arrowW))), 0, 5);
                          auto cur = parseFxChainOrder(
                              model_.getFxStr(scope, "chainOrder", "drive,mod,delay,reverb,eq,comp"));
                          int curPos = -1;
                          for (int k = 0; k < 6; ++k) {
                            if (cur[static_cast<size_t>(k)] == st) { curPos = k; break; }
                          }
                          if (curPos >= 0 && curPos != targetPos) {
                            if (curPos < targetPos) {
                              for (int k = curPos; k < targetPos; ++k) cur[static_cast<size_t>(k)] = cur[static_cast<size_t>(k + 1)];
                            } else {
                              for (int k = curPos; k > targetPos; --k) cur[static_cast<size_t>(k)] = cur[static_cast<size_t>(k - 1)];
                            }
                            cur[static_cast<size_t>(targetPos)] = st;
                            model_.setFxParam(scope, "chainOrder",
                                              Dsp::ParamVal::fromString(formatFxChainOrder(cur)));
                            dirty_ = true;
                          }
                        });

      if (i < 5) {
        drawText(ctx, themes_.makeMonoFont(8.4f, true), "→",
                 trR.right() + arrowW * 0.5, chainBar.cy(), arrowW,
                 ThemeEngine::withAlpha(rt.colors.dim, 180), TextAlign::Center);
      }
    }

    if (draggedIdx >= 0) {
      const auto st = order[static_cast<size_t>(draggedIdx)];
      const char* lbl = "";
      uint32_t acc = rt.colors.accent;
      bool isOn = false;
      stageMeta(st, lbl, acc, isOn);
      const double fx = std::clamp(mouseX_ - tileW * 0.5, slotsX - 4.0, slotsRight - tileW + 4.0);
      const RectF flR{fx, chainBar.y + 1.5, tileW, 21.0};
      ctx.set_fill_style(col(0x90000000u));
      ctx.fill_round_rect(flR.x + 2.0, flR.y + 3.0, flR.w, flR.h, 4.0);
      ctx.set_fill_style(col(ThemeEngine::blendColor(0xFF1A2232u, acc, 0.35f)));
      ctx.fill_round_rect(flR.x, flR.y, flR.w, flR.h, 4.0);
      ctx.set_stroke_style(col(acc));
      ctx.set_stroke_width(1.5);
      ctx.stroke_round_rect(flR.x + 0.5, flR.y + 0.5, flR.w - 1.0, flR.h - 1.0, 4.0);
      drawText(ctx, themes_.makeMonoFont(7.8f, true), std::string(":: ") + lbl,
               flR.x + 8.0, flR.cy(), flR.w - 14.0, 0xFFFFFFFFu, TextAlign::Left);
    }
  }

  const RectF grid{r.x + 10.0, chainBar.bottom() + 6.0, r.w - 20.0, r.bottom() - chainBar.bottom() - 14.0};
  const double gap = 8.0;
  const double colW = (grid.w - 2.0 * gap) / 3.0;
  const double rowH = (grid.h - gap) * 0.5;

  auto cardRect = [&](int c, int row) -> RectF {
    return {grid.x + c * (colW + gap), grid.y + row * (rowH + gap), colW, rowH};
  };

  auto fmtPct = [](double v) -> std::string {
    return std::to_string(static_cast<int>(std::llround(v * 100.0))) + "%";
  };

  // Universal theme-consistent FX Card Top Bar ON/OFF toggle (click anywhere on card header to toggle!)
  auto drawFxToggleCard = [&](const RectF& cr,
                              const std::string& title,
                              const std::string& enabledParamKey,
                              const std::string& tipTitle,
                              uint32_t accent,
                              bool defaultOn = false) {
    const std::string canonId = pfx + enabledParamKey;
    const bool isOn = model_.findParam(canonId)
                          ? (model_.getCanonicalNormalized(canonId) >= 0.5)
                          : model_.getFxBool(scope, enabledParamKey, defaultOn);
    const std::string hitId = "fx.hdr." + enabledParamKey;
    const bool hov = (hoveredId_ == hitId);
    const bool isBios = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
    const bool isForgebit = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);

    const uint32_t cardAcc = isOn ? accent : ThemeEngine::blendColor(accent, rt.colors.dim, 0.62f);
    drawSectionCard(ctx, themes_, rt, cr, title, cardAcc);

    const double hdrH = isBios ? 20.0 : 22.0;
    const RectF hdrR{cr.x + 1.0, cr.y + 1.0, cr.w - 2.0, hdrH};
    if (hov) {
      ctx.set_fill_style(col(isBios ? 0x33FFFFFFu : ThemeEngine::withAlpha(accent, isOn ? 28 : 20)));
      ctx.fill_rect(hdrR.x + 1.0, hdrR.y + 1.0, hdrR.w - 2.0, hdrR.h - 2.0);
    }

    // Crisp right-aligned ON/OFF status badge inside the card Top Bar (vector-pure, works on all themes!)
    const double badgeW = 46.0;
    const double badgeH = 14.0;
    const RectF badge{cr.right() - badgeW - 6.0, cr.y + (hdrH - badgeH) * 0.5 + 0.5, badgeW, badgeH};
    if (isForgebit) {
      const EnamelRamp enamel = makeIndustrialEnamelRamp(accent);
      drawHardpixelRectBevel(ctx, snapPx(badge.x), snapPx(badge.y), 46.0, 14.0,
                             isOn ? 0xFF0A0D10u : 0xFF1A1E24u,
                             0xFF050709u, 0xFF3E4652u,
                             isOn ? enamel.led : 0xFF0A0C0Fu, false);
      drawHardpixelText(ctx, 8.0f, isOn ? "ON" : "OFF", snapPx(badge.cx()), snapPx(badge.cy()), 40.0,
                        isOn ? enamel.led : rt.colors.dim, 1);
    } else if (isBios) {
      ctx.set_fill_style(col(isOn ? accent : 0xFF111824u));
      ctx.fill_rect(std::floor(badge.x / 2.0) * 2.0, std::floor(badge.y / 2.0) * 2.0, 46.0, 14.0);
      ctx.set_stroke_style(col(isOn ? 0xFFFFFFFFu : rt.colors.border));
      ctx.set_stroke_width(1.0);
      ctx.stroke_rect(std::floor(badge.x / 2.0) * 2.0 + 0.5, std::floor(badge.y / 2.0) * 2.0 + 0.5, 45.0, 13.0);
      drawText(ctx, themes_.makeMonoFont(7.8f, true), isOn ? "ON" : "OFF", badge.cx(), badge.cy(), badge.w - 4.0,
               isOn ? 0xFF090C12u : rt.colors.dim, TextAlign::Center);
    } else {
      ctx.set_fill_style(col(isOn ? ThemeEngine::blendColor(0xFF0B1018u, accent, 0.30f)
                                  : (hov ? 0xCC1A2130u : 0xAA0B0E15u)));
      ctx.fill_round_rect(badge.x, badge.y, badge.w, badge.h, 3.0);
      ctx.set_stroke_style(col(isOn ? ThemeEngine::withAlpha(accent, 225)
                                    : ThemeEngine::withAlpha(rt.colors.border, hov ? 200 : 120)));
      ctx.set_stroke_width(0.9);
      ctx.stroke_round_rect(badge.x + 0.45, badge.y + 0.45, badge.w - 0.9, badge.h - 0.9, 3.0);
      // Status LED dot
      const double dotX = badge.x + 8.5;
      if (isOn) {
        ctx.save();
        ctx.set_comp_op(BL_COMP_OP_PLUS);
        ctx.set_fill_style(col(ThemeEngine::withAlpha(accent, 120)));
        ctx.fill_circle(dotX, badge.cy(), 4.2);
        ctx.restore();
        ctx.set_fill_style(col(ThemeEngine::blendColor(accent, 0xFFFFFFFFu, 0.32f)));
        ctx.fill_circle(dotX, badge.cy(), 2.3);
      } else {
        ctx.set_fill_style(col(0xFF3A4454u));
        ctx.fill_circle(dotX, badge.cy(), 2.1);
      }
      drawText(ctx, themes_.makeMonoFont(7.6f, true), isOn ? "ON" : "OFF",
               badge.x + 15.0, badge.cy(), badge.w - 17.0,
               isOn ? 0xFFFFFFFFu : ThemeEngine::withAlpha(rt.colors.dim, 210), TextAlign::Left);
    }

    registerCustomHit(hdrR, hitId, tipTitle,
                      tr("Click module top bar to toggle ON / OFF", "Kliknij górny pasek modułu, aby włączyć / wyłączyć efekt"),
                      [this, scope, canonId, enabledParamKey, isOn](double, double, int btn, Modifiers) {
                        if (btn == 0) {
                          if (model_.findParam(canonId)) {
                            model_.setCanonicalNormalized(canonId, isOn ? 0.0 : 1.0);
                          } else {
                            model_.setFxParam(scope, enabledParamKey, Dsp::ParamVal::fromBool(!isOn));
                          }
                          dirty_ = true;
                        }
                      });
  };

  // Compact [<] [Model Dropdown] [>] selector for all 6 FX Rack modules
  auto drawFxModelSelector = [&](const RectF& box,
                                 const std::string& paramKey,
                                 const std::vector<DropdownOption>& opts,
                                 const std::string& tip,
                                 uint32_t acc) {
    const double btnW = 18.0;
    const double gapX = 2.0;
    const RectF prevR{box.x, box.y, btnW, box.h};
    const RectF ddR{box.x + btnW + gapX, box.y, std::max(40.0, box.w - 2.0 * (btnW + gapX)), box.h};
    const RectF nextR{ddR.right() + gapX, box.y, btnW, box.h};
    const std::string canonId = pfx + paramKey;

    auto stepModel = [this, scope, paramKey, opts](int delta) {
      if (opts.empty()) return;
      const std::string cur = model_.getFxStr(scope, paramKey, opts[0].value);
      int idx = 0;
      for (int i = 0; i < static_cast<int>(opts.size()); ++i) {
        if (opts[static_cast<size_t>(i)].value == cur) { idx = i; break; }
      }
      const int n = static_cast<int>(opts.size());
      const int next = (idx + delta + n) % n;
      const std::string before = model_.exportStateJson();
      model_.setFxParam(scope, paramKey, Dsp::ParamVal::fromString(opts[static_cast<size_t>(next)].value));
      pushUndoSnapshotIfChanged(before);
      dirty_ = true;
    };

    drawAndRegisterActionButton(ctx, rt, prevR, "fx.prev." + paramKey, "<", false, acc,
                                tr("Previous FX model", "Poprzedni model FX"), tip,
                                [stepModel]() { stepModel(-1); }, 8.6f, true);
    drawAndRegisterDropdown(ctx, rt, ddR, canonId, "", opts, tip, acc);
    drawAndRegisterActionButton(ctx, rt, nextR, "fx.next." + paramKey, ">", false, acc,
                                tr("Next FX model", "Następny model FX"), tip,
                                [stepModel]() { stepModel(1); }, 8.6f, true);
  };

  // 1. DRIVE / SATURATION (12 authentic circuits with dynamic per-model knob labels & formatters!)
  {
    const RectF cr = cardRect(0, 0);
    const std::string curDrv = model_.getFxStr(scope, "driveModel", "tape_1073");

    struct DriveSpec {
      const char* amtLbl;
      const char* toneLbl;
      const char* biasLbl;
      const char* subnote;
      bool biasBipolar = false;
      std::function<std::string(double)> amtFmt = nullptr;
      std::function<std::string(double)> toneFmt = nullptr;
      std::function<std::string(double)> biasFmt = nullptr;
    };
    auto fmtBipPct = [](double v) -> std::string {
      int p = static_cast<int>(std::llround((v - 0.5) * 200.0));
      char b[20]{};
      std::snprintf(b, sizeof(b), "%+d%%", p);
      return b;
    };
    DriveSpec ds{"SAT", "SILK HI", "HEAD BMP", "1073 Inductor + Reel Flux"};
    if (curDrv == "tar_dist") {
      ds = {"DIST", "FILTER", "RUETZ", "LM308 + 1N914 Si + Ruetz", false, nullptr,
            [](double v) { return std::to_string(static_cast<int>(std::llround(480.0 + std::pow(1.0 - v, 1.7) * 15520.0))) + "Hz"; }, nullptr};
    } else if (curDrv == "ivanez_808") {
      ds = {"DRIVE", "TONE", "CLEAN", "720Hz Mid Split + 1S1588"};
    } else if (curDrv == "big_muv") {
      ds = {"SUSTAIN", "TONE", "MIDS", "4-Stage 2N5088 + Tilt Stack"};
    } else if (curDrv == "gross_dsv") {
      ds = {"DIST", "TONE", "ASYM", "TA7136 + Si/LED Asym Hard Clip"};
    } else if (curDrv == "alone_ventaur") {
      ds = {"GAIN", "TREBLE", "HEADRM", "Dual-Gang Clean + 1N34A Ge"};
    } else if (curDrv == "vuzz_face") {
      ds = {"FUZZ", "HI-CUT", "BATT V", "Dual AC128 + Voltage Starve", false, nullptr, nullptr,
            [](double v) {
              char b[16]{};
              std::snprintf(b, sizeof(b), "%.1fV", 2.0 + v * 7.0);
              return std::string(b);
            }};
    } else if (curDrv == "gross_hmv") {
      ds = {"DIST", "CHNSAW", "LOW EQ", "87Hz + 1.24kHz SVF Gyrators"};
    } else if (curDrv == "tube_amp") {
      ds = {"PREAMP", "WARMTH", "BIAS", "Dual 12AX7 Triode + Sag", true, nullptr, nullptr, fmtBipPct};
    } else if (curDrv == "west_fold") {
      ds = {"FOLDS", "LPF", "SYMM", "259-Style Multi-Wavefolder", true,
            [](double v) {
              char b[16]{};
              std::snprintf(b, sizeof(b), "%.1fx", 1.5 + std::pow(v, 1.15) * 10.5);
              return std::string(b);
            },
            nullptr, fmtBipPct};
    } else if (curDrv == "vpc60_12") {
      ds = {"BITS", "CLOCK", "JITTER", "12-Bit ADC + Clock Jitter", false,
            [](double v) { return std::to_string(std::max(5, static_cast<int>(std::llround(16.0 - v * 11.0)))) + "b"; },
            nullptr, nullptr};
    } else if (curDrv == "bitcrusher") {
      ds = {"BITS", "DOWNSAMP", "CRUSH", "Bitcrusher 1–12b + ZOH SRR", false,
            [](double v) {
              const double bits = 12.0 * std::pow(1.0 / 12.0, v);
              char b[16]{};
              std::snprintf(b, sizeof(b), bits >= 10.0 ? "%.0fb" : "%.1fb", bits);
              return std::string(b);
            },
            [](double v) {
              const double hz = 48000.0 * std::pow(300.0 / 48000.0, v);
              char b[20]{};
              if (hz >= 1000.0) std::snprintf(b, sizeof(b), "%.1fk", hz / 1000.0);
              else std::snprintf(b, sizeof(b), "%.0fHz", hz);
              return std::string(b);
            },
            nullptr};
    }

    drawFxToggleCard(cr, std::string("DRIVE · ") + ds.subnote, "driveEnabled",
                     tr("Toggle Drive ON / OFF", "Włącz / Wyłącz Drive"), 0xFFF97316u);
    const double curBoostDb = model_.getFxNum(scope, "driveBoost", 0.0);
    const int boostInt = static_cast<int>(std::llround(curBoostDb));
    const std::string boostLbl = boostInt > 0 ? ("+" + std::to_string(boostInt) + "dB") : "0dB";
    const RectF boostR{cr.right() - 54.0, cr.y + 27.0, 44.0, 24.0};
    drawAndRegisterActionButton(ctx, rt, boostR, "fx.drv.boost", boostLbl, boostInt > 0,
                                boostInt >= 18 ? 0xFFEF4444u : 0xFFF59E0Bu,
                                std::string(tr("Input Pre-Gain Boost: +", "Pre-Gain Boost wejścia: +")) + std::to_string(boostInt) + " dB",
                                tr("Click to toggle 0 / +12 / +24 dB · Mouse wheel: 2 dB steps", "Kliknij aby przełączyć 0 / +12 / +24 dB · Kółko myszy: co 2 dB"),
                                [this, scope, boostInt]() {
                                  const double next = (boostInt < 6) ? 12.0 : ((boostInt < 18) ? 24.0 : 0.0);
                                  model_.setFxParam(scope, "driveBoost", Dsp::ParamVal::fromNumber(next));
                                }, 7.8f, true);
    registerCustomHit(boostR, "fx.drv.boost.whl",
                      std::string(tr("Input Pre-Gain Boost: +", "Pre-Gain Boost wejścia: +")) + std::to_string(boostInt) + " dB",
                      tr("Click: 0 / +12 / +24 dB · Mouse wheel: smooth 2 dB steps", "Kliknij: 0 / +12 / +24 dB · Kółko myszy: płynnie co 2 dB"),
                      [this, scope, boostInt](double, double, int btn, Modifiers) {
                        if (btn == 0) {
                          const double next = (boostInt < 6) ? 12.0 : ((boostInt < 18) ? 24.0 : 0.0);
                          model_.setFxParam(scope, "driveBoost", Dsp::ParamVal::fromNumber(next));
                        } else if (btn == 1) {
                          model_.setFxParam(scope, "driveBoost", Dsp::ParamVal::fromNumber(0.0));
                        }
                      },
                      nullptr, nullptr, nullptr,
                      [this, scope, curBoostDb](double, double dy) {
                        const double next = std::clamp(std::round(curBoostDb + (dy > 0.0 ? 2.0 : -2.0)), 0.0, 24.0);
                        model_.setFxParam(scope, "driveBoost", Dsp::ParamVal::fromNumber(next));
                      });

    drawFxModelSelector({cr.x + 10.0, cr.y + 27.0, cr.w - 70.0, 24.0}, "driveModel",
                        {{"tape_1073", "1073 Vape", "1073 Inductor + V-Reel Flux"},
                         {"tar_dist", "TAR", "LM308 + 1N914 Si + Ruetz"},
                         {"ivanez_808", "Ivanez VS-808", "720Hz Mid Split + 1S1588"},
                         {"big_muv", "Big Muv", "4-Stage 2N5088 + Tilt Stack"},
                         {"gross_dsv", "GROSS DS-V", "TA7136 + Si/LED Asym Hard Clip"},
                         {"alone_ventaur", "ALONE Ventaur", "Dual-Gang Clean + 1N34A Ge"},
                         {"vuzz_face", "Vuzz Face Ge", "Dual AC128 + Voltage Starve"},
                         {"gross_hmv", "GROSS HM-V", "87Hz + 1.24kHz SVF Gyrators"},
                         {"tube_amp", "12AX7 Tube", "Dual 12AX7 Triode + Sag"},
                         {"west_fold", "Wavefolder", "259-Style Multi-Wavefolder"},
                         {"vpc60_12", "VPC60 12-Bit", "12-Bit ADC + Clock Jitter"},
                         {"bitcrusher", "Bitcrusher 1–12b", "1–12 Bit + 48kHz→300Hz ZOH SRR"}},
                        tr("Drive / saturation / bitcrusher circuit", "Model przesteru / saturacji / bitcrushera"), 0xFFF97316u);
    const RectF inner{cr.x + 8.0, cr.y + 62.0, cr.w - 16.0, cr.h - 68.0};
    const double cw = inner.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y, cw, inner.h}, pfx + "driveAmount", ds.amtLbl, "", false, 0xFFF97316u, ds.amtFmt);
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y, cw, inner.h}, pfx + "driveTone", ds.toneLbl, "", false, 0xFFF97316u, ds.toneFmt);
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y, cw, inner.h}, pfx + "driveBias", ds.biasLbl, "", ds.biasBipolar, 0xFFF97316u, ds.biasFmt);
    drawAndRegisterKnob(ctx, rt, {inner.x + 3.0 * cw, inner.y, cw, inner.h}, pfx + "driveMix", "MIX", "", false, 0xFFF97316u, fmtPct);
  }

  // 2. MODULATION (6 models + BPM Sync)
  {
    const RectF cr = cardRect(1, 0);
    drawFxToggleCard(cr, "MODULATION (6)", "modEnabled",
                     tr("Toggle Modulation ON / OFF", "Włącz / Wyłącz Modulację"), 0xFF38BDF8u);
    drawFxModelSelector({cr.x + 10.0, cr.y + 27.0, cr.w - 70.0, 24.0}, "modMode",
                        {{"chorus", "GROSS CE-V Chorus", "MN3009 Analog BBD"},
                         {"dimension_v", "Dimension V", "VDD-320 Spatial Matrix"},
                         {"ensemble", "Volina Ensemble", "3-Phase 120° BBD"},
                         {"vutron_2phase", "Vutron 2Phase", "6+6 Opto Phaser"},
                         {"small_stone_vaser", "Small Stone Vaser", "4-Stage OTA Phaser"},
                         {"flanger", "VXR V117 Flanger", "BBD Jet Flanger"}},
                        tr("Modulation circuit type", "Typ efektu modulacyjnego"), 0xFF38BDF8u);
    const bool mSync = model_.getCanonicalNormalized(pfx + "modRateSync") >= 0.5;
    drawSyncMiniBtn(*this, ctx, rt, {cr.right() - 54.0, cr.y + 29.0, 44.0, 20.0}, pfx + "modRateSync", 0xFF38BDF8u, mSync ? "BPM" : "HZ");
    const RectF inner{cr.x + 8.0, cr.y + 62.0, cr.w - 16.0, cr.h - 68.0};
    const double cw = inner.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y, cw, inner.h}, pfx + "modRate", "RATE", tr("Modulation rate (calibrated 0.06–6.6 Hz)", "Szybkość modulacji (kalibrowane 0.06–6.6 Hz)"), false, 0xFF38BDF8u,
                        [mSync](double v) { return mSync ? formatBpmDivision(v) : formatHzRange(v, 0.06, 6.6); });
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y, cw, inner.h}, pfx + "modDepth", "DEPTH", tr("Modulation depth", "Głębokość modulacji"), false, 0xFF38BDF8u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y, cw, inner.h}, pfx + "modFeedback", "RES/FB", tr("Feedback", "Sprzężenie zwrotne"), false, 0xFF38BDF8u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + 3.0 * cw, inner.y, cw, inner.h}, pfx + "modMix", "MIX", tr("Wet/dry mix", "Proporcja efektu"), false, 0xFF38BDF8u, fmtPct);
  }

  // 3. DELAY (5 models + Independent L/R BPM Sync + LINK L/R + PONG Ping-Pong + 2290 DUCK)
  {
    const RectF cr = cardRect(2, 0);
    const std::string curDly = model_.getFxStr(scope, "delayModel", "space_vibe_201");
    drawFxToggleCard(cr, "STEREO DELAY (5)", "delayEnabled",
                     tr("Toggle Stereo Delay ON / OFF", "Włącz / Wyłącz Stereo Delay"), 0xFF2EC4B6u);
    drawSyncMiniBtn(*this, ctx, rt, {cr.right() - 49.0, cr.y + 29.0, 39.0, 20.0}, pfx + "delayPingPong", 0xFFF59E0Bu, "PONG");
    const bool dlyLinked = model_.getFxBool(scope, "delayLink", true);
    drawAndRegisterActionButton(ctx, rt, {cr.right() - 88.0, cr.y + 29.0, 36.0, 20.0}, pfx + "delayLink", "LINK",
                                dlyLinked, 0xFF38BDF8u,
                                tr("Link Delay Time L & R", "Połącz czas Delay L i R"),
                                tr("Locks TIME L = TIME R (and BPM sync) for exact simultaneous stereo echoes without buffer reset", "Blokuje TIME L = TIME R (oraz sync BPM) dla równych powtórzeń stereo bez resetu bufora"),
                                [this, scope, dlyLinked]() {
                                  model_.setFxParam(scope, "delayLink", Dsp::ParamVal::fromBool(!dlyLinked));
                                }, 7.4f, true);
    const bool dlySync = (model_.getCanonicalNormalized(pfx + "delayTimeLSync") >= 0.5) ||
                         (model_.getCanonicalNormalized(pfx + "delayTimeRSync") >= 0.5);
    drawAndRegisterActionButton(ctx, rt, {cr.right() - 134.0, cr.y + 29.0, 42.0, 20.0}, pfx + "delaySyncAll",
                                dlySync ? "BPM" : "MS", dlySync, 0xFF2EC4B6u,
                                tr("Delay Tempo Sync (BPM / MS)", "Synchronizacja Delay (BPM / MS)"),
                                tr("Switch Stereo Delay between DAW BPM sync and milliseconds", "Przełącza Stereo Delay między synchronizacją BPM a milisekundami"),
                                [this, pfx, dlySync]() {
                                  const double next = dlySync ? 0.0 : 1.0;
                                  model_.setCanonicalNormalized(pfx + "delayTimeLSync", next);
                                  model_.setCanonicalNormalized(pfx + "delayTimeRSync", next);
                                }, 7.6f, true);
    drawFxModelSelector({cr.x + 10.0, cr.y + 27.0, cr.w - 148.0, 24.0}, "delayModel",
                        {{"space_vibe_201", "Space Vibe 201", "3-Head Tape Echo"},
                         {"memory_van_vvd", "Memory Van VVD", "MN3005 Analog BBD"},
                         {"p3_evoplex", "P3 Evoplex", "JFET Tape Preamp"},
                         {"duck_2290", "2290 Duck Delay", "Dynamic Ducking Delay"},
                         {"oil_container", "Oil Container", "Rotating Oil Container"}},
                        tr("Delay circuit model", "Model linii opóźniającej"), 0xFF2EC4B6u);

    const bool syncL = model_.getCanonicalNormalized(pfx + "delayTimeLSync") >= 0.5;
    const bool syncR = model_.getCanonicalNormalized(pfx + "delayTimeRSync") >= 0.5;
    auto fmtSec = [](double v) -> std::string {
      char buf[24]{};
      if (v >= 1.0) std::snprintf(buf, sizeof(buf), "%.2fs", v);
      else std::snprintf(buf, sizeof(buf), "%.0fms", v * 1000.0);
      return buf;
    };
    const RectF inner{cr.x + 8.0, cr.y + 57.0, cr.w - 16.0, cr.h - 62.0};
    const double cw = inner.w / 3.0;
    const double ch = inner.h * 0.5;
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y, cw, ch}, pfx + "delayTimeL", "TIME L", tr("Left channel delay time", "Czas opóźnienia lewego kanału"), false, 0xFF2EC4B6u,
                        [syncL, fmtSec](double v) { return syncL ? formatDelayDivision((v - 0.01) / 1.49) : fmtSec(v); });
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y, cw, ch}, pfx + "delayTimeR", "TIME R", tr("Right channel delay time", "Czas opóźnienia prawego kanału"), false, 0xFF2EC4B6u,
                        [syncR, fmtSec](double v) { return syncR ? formatDelayDivision((v - 0.01) / 1.49) : fmtSec(v); });
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y, cw, ch}, pfx + "delayFeedback", "FDBK", tr("Delay feedback", "Sprzężenie zwrotne Delay"), false, 0xFF2EC4B6u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y + ch, cw, ch}, pfx + "delayDamp", "HI-CUT", tr("High-frequency damping", "Tłumienie góry"), false, 0xFF2EC4B6u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y + ch, cw, ch}, pfx + "delayFlutter",
                        curDly == "duck_2290" ? "DUCK" : "WOW/FLT",
                        curDly == "duck_2290" ? tr("Dynamic ducking depth", "Głębokość dynamicznego duckingu 2290") : tr("Tape / BBD wow & flutter", "Kołysanie taśmy / BBD"),
                        false, 0xFF2EC4B6u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y + ch, cw, ch}, pfx + "delayMix", "MIX", tr("Delay wet/dry mix", "Proporcja efektu Delay"), false, 0xFF2EC4B6u, fmtPct);
  }

  // 4. REVERB (7 models)
  {
    const RectF cr = cardRect(0, 1);
    drawFxToggleCard(cr, "REVERB (7)", "reverbEnabled",
                     tr("Toggle Reverb ON / OFF", "Włącz / Wyłącz Reverb"), 0xFFA855F7u);
    drawFxModelSelector({cr.x + 10.0, cr.y + 27.0, cr.w - 20.0, 24.0}, "reverbModel",
                        {{"hall_224", "224 Concert Hall", "Hall + 8-Tap Early Reflections"},
                         {"plate_140", "140 Steel Plate", "Steel Plate"},
                         {"spring_tank_3", "3-Spring Tank", "3-Spring Mechanical Tank"},
                         {"vrs_room", "VRS Wood Room", "Wood Room"},
                         {"shimmer_verb", "Shimmer", "+12st Shimmer"},
                         {"ambient_space", "Ambient Space", "Wide Room-to-Cathedral Modulated FDN"},
                         {"gated_80s", "Gated 80s", "Dense 80s Drum Gated Chamber"}},
                        tr("Reverb algorithm", "Algorytm pogłosu"), 0xFFA855F7u);
    const RectF inner{cr.x + 8.0, cr.y + 57.0, cr.w - 16.0, cr.h - 62.0};
    const double cw = inner.w / 3.0;
    const double ch = inner.h * 0.5;
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y, cw, ch}, pfx + "reverbPreDelay", "PRE-DLY", tr("Reverb pre-delay", "Pre-delay pogłosu"), false, 0xFFA855F7u,
                        [](double v) { return std::to_string(static_cast<int>(std::llround(v * 1000.0))) + "ms"; });
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y, cw, ch}, pfx + "reverbSize", "SIZE", tr("Room size", "Wielkość pomieszczenia"), false, 0xFFA855F7u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y, cw, ch}, pfx + "reverbDecay", "DECAY", tr("Decay time", "Czas wybrzmienia"), false, 0xFFA855F7u,
                        [](double v) {
                          char buf[20]{};
                          std::snprintf(buf, sizeof(buf), "%.1fs", 0.35 + std::pow(std::clamp(v, 0.0, 1.0), 2.1) * 18.0);
                          return std::string(buf);
                        });
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y + ch, cw, ch}, pfx + "reverbDamp", "DAMP", tr("High-frequency damping", "Tłumienie wysokich tonów"), false, 0xFFA855F7u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y + ch, cw, ch}, pfx + "reverbWidth", "WIDTH", tr("Stereo width", "Szerokość stereo"), false, 0xFFA855F7u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y + ch, cw, ch}, pfx + "reverbMix", "MIX", tr("Reverb level", "Poziom pogłosu"), false, 0xFFA855F7u, fmtPct);
  }

  // 5. CONSOLE EQ (4 models)
  {
    const RectF cr = cardRect(1, 1);
    drawSectionCard(ctx, themes_, rt, cr, "CONSOLE EQ (4)", 0xFF22C55Eu);
    drawFxModelSelector({cr.x + 10.0, cr.y + 27.0, cr.w - 20.0, 24.0}, "eqModel",
                        {{"console_4000v", "4000V Console EQ", ""}, {"vqp1a_tube", "VQP1A Tube", ""},
                         {"eq_550v", "550 Proportion V", ""}, {"clean_eq", "Clean Neutral EQ", "Transparent 3-Band Digital EQ"}},
                        tr("EQ topology", "Topologia korektora"), 0xFF22C55Eu);
    auto fmtDb = [](double v) -> std::string {
      char buf[24]{};
      std::snprintf(buf, sizeof(buf), "%+.1fdB", v);
      return buf;
    };
    const RectF inner{cr.x + 10.0, cr.y + 64.0, cr.w - 20.0, cr.h - 72.0};
    const double cw = inner.w / 3.0;
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y, cw, inner.h}, pfx + "eqLowDb", "LOW", tr("Low band (±12 dB)", "Pasmo niskie (±12 dB)"), true, 0xFF22C55Eu, fmtDb);
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y, cw, inner.h}, pfx + "eqMidDb", "MID", tr("Mid band (±12 dB)", "Pasmo średnie (±12 dB)"), true, 0xFF22C55Eu, fmtDb);
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y, cw, inner.h}, pfx + "eqHighDb", "HIGH", tr("High band (±12 dB)", "Pasmo wysokie (±12 dB)"), true, 0xFF22C55Eu, fmtDb);
  }

  // 6. BUS COMPRESSOR & OUTPUT (3 models + Top Bar ON/OFF bypass)
  {
    const RectF cr = cardRect(2, 1);
    drawFxToggleCard(cr, "COMPRESSOR & LIMITER (3)", "compEnabled",
                     tr("Toggle Compressor ON / OFF", "Włącz / Wyłącz Kompresor"), 0xFFF59E0Bu, true);
    drawFxModelSelector({cr.x + 10.0, cr.y + 27.0, cr.w - 20.0, 24.0}, "compModel",
                        {{"vbus_vca", "V-Bus VCA", ""}, {"lava_opto", "LA-VA Opto Tube", ""},
                         {"v176_fet", "V176 FET Limiter", ""}},
                        tr("Compressor circuit", "Model kompresora"), 0xFFF59E0Bu);
    const RectF inner{cr.x + 8.0, cr.y + 64.0, cr.w - 16.0, cr.h - 72.0};
    const double cw = inner.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {inner.x, inner.y, cw, inner.h}, pfx + "compThreshold", "THRESH", tr("Compressor threshold", "Próg kompresji"), false, 0xFFF59E0Bu, fmtPct);
    drawAndRegisterKnob(ctx, rt, {inner.x + cw, inner.y, cw, inner.h}, pfx + "compRatio", "RATIO", tr("Compression ratio (1:1 – 12:1)", "Stopień kompresji (1:1 – 12:1)"), false, 0xFFF59E0Bu,
                        [](double v) {
                          char buf[24]{};
                          std::snprintf(buf, sizeof(buf), "%.1f:1", v);
                          return std::string(buf);
                        });
    drawAndRegisterKnob(ctx, rt, {inner.x + 2.0 * cw, inner.y, cw, inner.h}, pfx + "compMakeup", "MAKEUP", tr("Compressor makeup gain", "Wzmocnienie wyjściowe kompresora"), false, 0xFFF59E0Bu,
                        [](double v) {
                          char buf[24]{};
                          std::snprintf(buf, sizeof(buf), "%.1fx", v);
                          return std::string(buf);
                        });
    auto fmtGainDb = [](double v) -> std::string {
      if (v <= 0.001) return "-inf";
      const double db = Dsp::linearGainToDb(v);
      char b[20]{};
      if (db >= 0.05) std::snprintf(b, sizeof(b), "+%.1fdB", db);
      else if (db > -0.05) std::snprintf(b, sizeof(b), "0.0dB");
      else std::snprintf(b, sizeof(b), "%.1fdB", db);
      return b;
    };
    drawAndRegisterKnob(ctx, rt, {inner.x + 3.0 * cw, inner.y, cw, inner.h}, pfx + "masterGain", "OUTPUT", tr("FX output level (dB)", "Poziom wyjściowy FX (dB)"), false, 0xFFF59E0Bu, fmtGainDb);
  }
}

// ============================================================================
// 16-Channel Multi-Bus Mixer (All 16 Strips + DSP Power-Off + WŁĄCZ WSZYSTKIE!)
// ============================================================================

void UiApp::renderMixerView(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  ctx.set_fill_style(col(rt.colors.panel));
  ctx.fill_rect(r.x, r.y, r.w, r.h);

  // Top Mixer Bar (28px): DSP power count + WŁĄCZ WSZYSTKIE (Unmute/Unsolo) + WŁĄCZ DSP
  const RectF bar{r.x + 8.0, r.y + 7.0, r.w - 16.0, 28.0};
  ctx.set_fill_style(col(0xFF10131Bu));
  ctx.fill_round_rect(bar.x, bar.y, bar.w, bar.h, 5.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 160)));
  ctx.stroke_round_rect(bar.x + 0.5, bar.y + 0.5, bar.w - 1.0, bar.h - 1.0, 5.0);

  int dspOnCnt = 0;
  for (const auto& ch : model_.channels()) {
    if (!ch.id.empty() && ch.dspEnabled) ++dspOnCnt;
  }
  drawText(ctx, themes_.makeMonoFont(9.2f, true),
           std::string(tr("MIXER · STEM OUTPUTS (OUT 1–32) · ACTIVE DSP MODULES: ", "MIXER · WYJŚCIA STEM (OUT 1–32) · AKTYWNE MODUŁY DSP: ")) + std::to_string(dspOnCnt) + "/16",
           bar.x + 10.0, bar.cy(), bar.w - 280.0, rt.colors.text, TextAlign::Left);

  drawAndRegisterActionButton(ctx, rt, {bar.right() - 126.0, bar.y + 3.0, 120.0, 22.0}, "mix.unmuteall",
                              tr("UNMUTE ALL", "WŁĄCZ WSZYSTKIE"), false, 0xFF10B981u,
                              tr("Unmute all channels", "Odcisz wszystkie kanały"), tr("Enables all 16 channel outputs and clears SOLO", "Włącza wyjścia wszystkich 16 kanałów i zdejmuje SOLO"),
                              [this]() { model_.unmuteAllChannels(); }, 8.4f, true);

  if (dspOnCnt < StudioModel::NUM_CHANNELS) {
    drawAndRegisterActionButton(ctx, rt, {bar.right() - 252.0, bar.y + 3.0, 120.0, 22.0}, "mix.dspallon",
                                tr("WAKE ALL DSP", "OBUDŹ WSZYSTKIE DSP"), false, rt.colors.accent,
                                tr("Wake all IDLE DSP modules", "Obudź wszystkie uśpione moduły DSP"),
                                tr("Restores all unloaded synthesizers and drum machines to the audio engine", "Przywraca wszystkie wyładowane syntezatory i automaty do silnika audio"),
                                [this]() {
                                  for (const auto& im : model_.instruments()) {
                                    if (!model_.channel(im.id).dspEnabled) model_.setChannelDspEnabled(im.id, true);
                                  }
                                }, 8.2f, true);
  }

  const RectF area{r.x + 8.0, bar.bottom() + 7.0, r.w - 16.0, r.bottom() - bar.bottom() - 15.0};
  const auto& insts = model_.instruments();
  const int n = static_cast<int>(insts.size());
  const double gap = 3.0;
  const double masterW = 86.0;
  const double masterGap = 6.0;
  const double chAreaW = area.w - masterW - masterGap;
  const double stripW = (chAreaW - (n - 1) * gap) / std::max(1, n);

  auto fmtPan = [](double v) -> std::string {
    int p = static_cast<int>(std::llround(v * 100.0));
    if (std::abs(p) <= 1) return "C";
    return (p < 0 ? "L" : "R") + std::to_string(std::abs(p));
  };

  auto fmtGainDb = [](double v) -> std::string {
    if (v <= 0.001) return "-inf";
    const double db = Dsp::linearGainToDb(v);
    char b[20]{};
    if (db >= 0.05) std::snprintf(b, sizeof(b), "+%.1fdB", db);
    else if (db > -0.05) std::snprintf(b, sizeof(b), "0.0dB");
    else std::snprintf(b, sizeof(b), "%.1fdB", db);
    return b;
  };

  for (int i = 0; i < n; ++i) {
    const auto& im = insts[static_cast<size_t>(i)];
    const auto& ch = model_.channel(im.id);
    const RectF sr{area.x + i * (stripW + gap), area.y, stripW, area.h};
    const bool isActive = (im.id == model_.activeInstrumentId());
    const bool dspOn = ch.dspEnabled;
    const bool hasSeq = (im.id == "shlol" || im.id == "d808" || im.id == "d909" ||
                         im.id == "leandrum" || im.id == "vdsv");

    ctx.set_fill_style(col(!dspOn ? 0xFF0C0E14u : (isActive ? 0xFF171D29u : 0xFF11151Eu)));
    ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 5.0);
    ctx.set_stroke_style(col(!dspOn ? ThemeEngine::withAlpha(rt.colors.border, 105)
                                    : (isActive ? im.accentColor : ThemeEngine::withAlpha(rt.colors.border, 150))));
    ctx.set_stroke_width(isActive ? 1.3 : 0.9);
    ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 5.0);

    // Top accent cap + bus index
    ctx.set_fill_style(col(dspOn ? im.accentColor : 0xFF475569u));
    ctx.fill_round_rect(sr.x + 3.0, sr.y + 3.0, sr.w - 6.0, 3.0, 1.5);
    drawText(ctx, themes_.makeMonoFont(7.4f, true), "OUT " + std::to_string(i * 2 + 1) + "-" + std::to_string(i * 2 + 2),
             sr.cx(), sr.y + 14.0, sr.w - 4.0, rt.colors.dim, TextAlign::Center);

    // Clickable instrument name -> jumps directly to Synth tab
    std::string shortName = shortInstrumentLabel(im.id);
    const RectF nmR{sr.x + 3.0, sr.y + 21.0, sr.w - 6.0, 21.0};
    drawAndRegisterActionButton(ctx, rt, nmR, "mix.go." + im.id, shortName, isActive, dspOn ? im.accentColor : 0xFF64748Bu,
                                im.name, std::string(tr("Click to open panel: ", "Kliknij aby przejść do panelu ")) + im.name,
                                [this, id = im.id]() { model_.setActiveInstrument(id); setTab(WorkspaceTab::Synth); },
                                7.8f, false);

    // Pan knob (formatted cleanly as C / L50 / R50!)
    drawAndRegisterKnob(ctx, rt, {sr.x + 3.0, sr.y + 46.0, sr.w - 6.0, 68.0},
                        "mixer." + im.id + ".pan", "PAN", std::string(tr("Stereo pan: ", "Panorama stereo: ")) + im.name, true,
                        dspOn ? im.accentColor : 0xFF475569u, fmtPan);

    // Live Stereo VU Meter + Matte Block Gain Fader side-by-side
    const double midY = sr.y + 118.0;
    const double botY = sr.bottom() - 88.0;
    const double midH = std::max(96.0, botY - midY - 2.0);
    float pL = 0.0f, pR = 0.0f;
    getLiveMeters(im.id, pL, pR);
    drawVuMeter(ctx, {sr.x + 6.0, midY + 14.0, 10.0, midH - 28.0}, pL, pR, dspOn ? im.accentColor : 0xFF475569u);
    drawAndRegisterFader(ctx, rt, {sr.x + 18.0, midY, sr.w - 21.0, midH},
                         "mixer." + im.id + ".gain", "GAIN", std::string(tr("Channel level (dB): ", "Poziom kanału (dB): ")) + im.name, true,
                         dspOn ? im.accentColor : 0xFF475569u, fmtGainDb);

    // Optional Sequencer Pause / Play button (for SH LOL, D-808, D-909, LeanDrum, VDS-V)
    if (hasSeq) {
      const bool seqOn = model_.getBool(im.id, "seqPlaying", false);
      const RectF seqR{sr.x + 4.0, botY, sr.w - 8.0, 18.0};
      drawIconButton(ctx, rt, seqR, seqOn ? IconKind::Pause : IconKind::Play,
                     seqOn, hoveredId_ == "mix.seq." + im.id,
                     seqOn ? 0xFF1A2820u : 0xFF161C28u,
                     seqOn ? 0xFFFBBF24u : 0xFF4ADE80u, 3.0f);
      registerCustomHit(seqR, "mix.seq." + im.id,
                        im.name + (seqOn ? tr(" — Pause Sequencer", " — Pauza sekwencera")
                                         : tr(" — Play Sequencer", " — Start sekwencera")),
                        tr("Pauses or resumes this instrument's built-in sequencer", "Wstrzymuje lub wznawia wbudowany sekwencer tego instrumentu"),
                        [this, id = im.id, seqOn](double, double, int btn, Modifiers) {
                          if (btn == 0) {
                            model_.setInstrumentParam(id, "seqPlaying", Dsp::ParamVal::fromBool(!seqOn));
                            dirty_ = true;
                          }
                        });
    }

    // Bottom 3 quick controls: OUT ON/MUTE | SOLO | CH FX (silent modules auto-sleep at 0% CPU)
    drawAndRegisterActionButton(ctx, rt, {sr.x + 4.0, botY + 21.0, sr.w - 8.0, 19.0}, "mix.out." + im.id,
                                ch.outputEnabled ? "OUT ON" : "MUTE", ch.outputEnabled && dspOn, 0xFF10B981u,
                                im.name + " Output", tr("Mute / unmute channel", "Włącz / wycisz kanał"),
                                [this, id = im.id, en = ch.outputEnabled]() { model_.setChannelOutput(id, !en); },
                                7.4f, true);
    drawAndRegisterActionButton(ctx, rt, {sr.x + 4.0, botY + 42.0, sr.w - 8.0, 19.0}, "mix.solo." + im.id,
                                "SOLO", ch.solo, 0xFFF59E0Bu,
                                im.name + " Solo", tr("Solo this channel", "Odsłuch solo tego kanału"),
                                [this, id = im.id, s = ch.solo]() { model_.setChannelSolo(id, !s); },
                                7.4f, true);
    drawAndRegisterActionButton(ctx, rt, {sr.x + 4.0, botY + 63.0, sr.w - 8.0, 19.0}, "mix.fx." + im.id,
                                "CH FX", false, im.accentColor,
                                std::string(tr("Open Channel FX: ", "Otwórz Channel FX: ")) + im.name, "",
                                [this, id = im.id]() { model_.setActiveInstrument(id); setFxMasterMode(false); setTab(WorkspaceTab::FxRack); },
                                7.4f, true);
  }

  // Dedicated MASTER Channel Strip on the right
  {
    const RectF mr{area.x + chAreaW + masterGap, area.y, masterW, area.h};
    ctx.set_fill_style(col(0xFF151926u));
    ctx.fill_round_rect(mr.x, mr.y, mr.w, mr.h, 5.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.accent, 195)));
    ctx.set_stroke_width(1.3);
    ctx.stroke_round_rect(mr.x + 0.5, mr.y + 0.5, mr.w - 1.0, mr.h - 1.0, 5.0);

    // Top accent cap + MAIN OUT label
    ctx.set_fill_style(col(rt.colors.accent));
    ctx.fill_round_rect(mr.x + 3.0, mr.y + 3.0, mr.w - 6.0, 3.5, 1.5);
    drawText(ctx, themes_.makeMonoFont(7.6f, true), "MAIN OUT", mr.cx(), mr.y + 14.0, mr.w - 6.0, rt.colors.accent, TextAlign::Center);

    // MASTER title badge
    const RectF titleR{mr.x + 5.0, mr.y + 21.0, mr.w - 10.0, 21.0};
    ctx.set_fill_style(col(ThemeEngine::withAlpha(rt.colors.accent, 38)));
    ctx.fill_round_rect(titleR.x, titleR.y, titleR.w, titleR.h, 3.5);
    drawText(ctx, themes_.makeMonoFont(9.0f, true), "MASTER", titleR.cx(), titleR.cy(), titleR.w - 4.0, 0xFFF8FAFCu, TextAlign::Center);

    // Master Stereo VU Meter + Master Output Fader
    const double midY = mr.y + 52.0;
    const double botY = mr.bottom() - 68.0;
    const double midH = std::max(120.0, botY - midY - 6.0);
    float mL = 0.0f, mR = 0.0f;
    if (auto tel = bridge_ ? bridge_->getTelemetry() : nullptr) {
      mL = tel->masterPeakL.load(std::memory_order_relaxed);
      mR = tel->masterPeakR.load(std::memory_order_relaxed);
    }
    drawVuMeter(ctx, {mr.x + 10.0, midY + 14.0, 14.0, midH - 28.0}, mL, mR, rt.colors.accent);
    drawAndRegisterFader(ctx, rt, {mr.x + 28.0, midY, mr.w - 34.0, midH},
                         "fx.global.masterGain", "OUTPUT",
                         tr("Master bus output level (dB)", "Poziom wyjściowy szyny Master (dB)"),
                         true, rt.colors.accent, fmtGainDb);

    // Bottom Master controls: MSTR FX | STOP ALL
    drawAndRegisterActionButton(ctx, rt, {mr.x + 6.0, botY + 14.0, mr.w - 12.0, 22.0}, "mix.master.fx",
                                "MSTR FX", false, rt.colors.accent,
                                tr("Open Master FX Rack", "Otwórz Master FX Rack"), "",
                                [this]() { setFxMasterMode(true); setTab(WorkspaceTab::FxRack); },
                                8.0f, true);
    drawAndRegisterActionButton(ctx, rt, {mr.x + 6.0, botY + 40.0, mr.w - 12.0, 22.0}, "mix.master.stop",
                                "STOP ALL", false, 0xFFEF4444u,
                                tr("Stop all instruments and sequencers", "Zatrzymaj wszystkie instrumenty i sekwencery"), "",
                                [this]() {
                                  for (const auto& im : model_.instruments()) model_.stopInstrument(im.id);
                                },
                                7.8f, true);
  }
}

} // namespace VibeVolt::Ui
