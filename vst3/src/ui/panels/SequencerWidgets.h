#pragma once
#include "../UiApp.h"
#include "../Bios.h"
#include "../Orbit.h"
#include "../Skin.h"

namespace VibeVolt::Ui::SequencerWidgets {

inline BLRgba32 col(uint32_t argb) { return BLRgba32(SkinTone::map(argb)); }
inline constexpr double rightClusterW = 208.0;

// Siatka 16 kolumn pod klawisze kroków 3003.
struct Grid {
  double x0, step, w;
  RectF cell(int col, double y, double h, int half = -1) const {
    const double x = std::round(x0 + col * step), hw = std::floor((w - 2.0) * 0.5);
    return half < 0 ? RectF{x, y, w, h} : RectF{x + half * (w - hw), y, hw, h};
  }
};
// Klawisz motywu dla przycisków sekwencera rysowanych poza drawButton (REP, SLIP, sloty).
inline bool skinKey(BLContext& ctx, const ResolvedTheme& rt, const RectF& r, bool down, bool hover, uint32_t tint) {
  if (rt.skin) {
    rt.skin->cap(ctx, rt, r, down, hover, 0);
    return true;
  }
  return false;
}

// Przesuwanie wzoru o krok: grube rysowane strzałki, bo glif z czcionki ginął na klawiszu.
template<class Rotate>
inline double rotateButtons(UiApp& app, BLContext& ctx, const ResolvedTheme& rt,
                            double tx, double y, const std::string& id, Rotate rotate) {
  for (const int dir : {-1, 1}) {
    const RectF r{tx, y, 32.0, 24.0};
    app.drawAndRegisterActionButton(ctx, rt, r, id + (dir < 0 ? ".left" : ".right"), "", false, rt.colors.accent,
                                    app.tr("Rotate pattern one step", "Przesuń cały wzór o krok, z zawinięciem"), "",
                                    [rotate, dir]() { rotate(dir); }, 8.0f, true);
    const double cx = r.cx(), cy = r.cy(), d = dir;
    BLPath p;
    p.move_to(cx + d * 7.0, cy);
    p.line_to(cx + d * 0.5, cy - 5.5); p.line_to(cx + d * 0.5, cy - 2.3); p.line_to(cx - d * 6.0, cy - 2.3);
    p.line_to(cx - d * 6.0, cy + 2.3); p.line_to(cx + d * 0.5, cy + 2.3); p.line_to(cx + d * 0.5, cy + 5.5);
    p.close();
    ctx.set_fill_style(col(rt.colors.text)); ctx.fill_path(p);
    tx += 35.0;
  }
  return tx + 3.0;
}

template<class Transpose>
inline double transposeButtons(UiApp& app, BLContext& ctx, const ResolvedTheme& rt,
                               const RectF& in, const std::string& id, double tx, double tbH,
                               uint32_t accent, Transpose transposeAll) {
    app.drawAndRegisterActionButton(ctx, rt, {tx, in.y, 54.0, tbH}, id + ".all.stdn", "ALL −ST", false, accent,
                                app.tr("Transpose sequence −1 semitone", "Transponuj sekwencję −1 półton"), "", [transposeAll]() { transposeAll(-1); }, 7.8f, true);
    tx += 57.0;
    app.drawAndRegisterActionButton(ctx, rt, {tx, in.y, 54.0, tbH}, id + ".all.stup", "ALL +ST", false, accent,
                                app.tr("Transpose sequence +1 semitone", "Transponuj sekwencję +1 półton"), "", [transposeAll]() { transposeAll(+1); }, 7.8f, true);
    tx += 57.0;
    app.drawAndRegisterActionButton(ctx, rt, {tx, in.y, 60.0, tbH}, id + ".all.octdn", "ALL −OCT", false, 0xFF38BDF8u,
                                app.tr("Transpose sequence −1 octave", "Transponuj sekwencję −1 oktawę"), "", [transposeAll]() { transposeAll(-12); }, 7.8f, true);
    tx += 63.0;
    app.drawAndRegisterActionButton(ctx, rt, {tx, in.y, 60.0, tbH}, id + ".all.octup", "ALL +OCT", false, 0xFF38BDF8u,
                                app.tr("Transpose sequence +1 octave", "Transponuj sekwencję +1 oktawę"), "", [transposeAll]() { transposeAll(+12); }, 7.8f, true);
    tx += 63.0;
    return tx;
}

inline double transport(UiApp& app, BLContext& ctx, const ResolvedTheme& rt,
                        const RectF& in, const std::string& instId,
                        const std::string& swingKey, bool followHost = false) {
  // Row 1 (24px): PLAY | BPM | DAW | REP | SWING | Tracks (AC + voices) | A B C D | CHN | HIT | CLR
  const double topH = 24.0;
  double x = in.x;
  const bool playing = app.model().getBool(instId, "seqPlaying", false);
  {
  app.drawAndRegisterActionButton(ctx, rt, {x, in.y, 54.0, topH}, instId + ".seq.play",
                                  playing ? "STOP" : "PLAY", playing, playing ? 0xFFEF4444u : 0xFF22C55Eu,
                                  app.tr("Start / Stop sequencer", "Start / Stop sekwencera"), "",
                                  [&app, instId, playing]() {
                                    app.model().setInstrumentParam(instId, "seqPlaying", Dsp::ParamVal::fromBool(!playing));
                                  }, 8.4f, true);
  }
  x += 58.0;

  const bool isBiosSeqTop = (rt.knobStyle == KnobStyle::PixelBios);
  const bool isCryoSeqTop = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isForgebitSeqTop = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);

  // Compact BPM stepper & value
  const bool dawSync = app.model().getBool(instId, "dawSync", false);
  const bool locked = followHost && dawSync;
  const int bpm = static_cast<int>(std::llround(locked ? app.model().hostBpm() : app.model().getNum(instId, "bpm", 120.0)));
  const int minBpm = followHost ? 40 : 50, maxBpm = followHost ? 240 : 220;
  const RectF bpmR = {x, in.y, 64.0, topH};
  if (isForgebitSeqTop) {
    drawHardpixelRectBevel(ctx, bpmR.x, bpmR.y, bpmR.w, bpmR.h, 0xFF0C1014u, 0xFF050709u, 0xFF3E4652u, 0xFF090B0Eu, false);
  } else if (isBiosSeqTop) {
    const double bx = std::floor(bpmR.x * 0.5) * 2.0, by = std::floor(bpmR.y * 0.5) * 2.0;
    const double bw = std::floor(bpmR.w * 0.5) * 2.0, bh = std::floor(bpmR.h * 0.5) * 2.0;
    ctx.set_fill_style(col(0xFF04060Au));
    ctx.fill_rect(bx, by, bw, bh);
    ctx.set_fill_style(col(rt.colors.border));
    ctx.fill_rect(bx, by, bw, 2.0);
    ctx.fill_rect(bx, by + bh - 2.0, bw, 2.0);
    ctx.fill_rect(bx, by, 2.0, bh);
    ctx.fill_rect(bx + bw - 2.0, by, 2.0, bh);
  } else if (isCryoSeqTop) {
    ctx.set_fill_style(col(0xFF081424u));
    ctx.fill_round_rect(bpmR.x, bpmR.y, bpmR.w, bpmR.h, 4.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(0xFF7DD3FCu, 150)));
    if (rt.skin) rt.skin->inset(ctx, rt, bpmR, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(bpmR.x+0.5, bpmR.y + 0.5, bpmR.w - 1.0, bpmR.h - 1.0, 4.0);
  } else {
    ctx.set_fill_style(col(0xFF0A0D14u));
    ctx.fill_round_rect(bpmR.x, bpmR.y, bpmR.w, bpmR.h, 4.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 175)));
    if (rt.skin) rt.skin->inset(ctx, rt, bpmR, Skin::Spot::Well);
    if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(bpmR.x+0.5, bpmR.y + 0.5, bpmR.w - 1.0, bpmR.h - 1.0, 4.0);
  }
  drawText(ctx, app.themes().makeMonoFont(8.8f, true), std::to_string(bpm) + " BPM", bpmR.cx(), bpmR.cy(), bpmR.w - 4.0,
           rt.colors.accent, TextAlign::Center);
  if (!locked) app.registerCustomHit(bpmR, instId + ".bpm.drag", std::string(app.tr("Sequencer tempo (", "Tempo sekwencera (")) + std::to_string(bpm) + " BPM)",
                        app.tr("Drag vertically or use mouse wheel", "Przeciągnij pionowo lub użyj kółka myszy"),
                        [](double, double, int, Modifiers) {},
                        [&app, instId, bpm, minBpm, maxBpm, startY = bpmR.cy()](double, double ly) {
                          int next = std::clamp(bpm + static_cast<int>(std::llround((startY - ly) * 0.6)), minBpm, maxBpm);
                          app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(next));
                        },
                        nullptr,
                        [&app, instId]() { app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(120)); },
                        [&app, instId, bpm, minBpm, maxBpm](double, double dy) {
                          int next = std::clamp(bpm + (dy > 0 ? 1 : -1), minBpm, maxBpm);
                          app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(next));
                        });
  x += 68.0;


  app.drawAndRegisterActionButton(ctx, rt, {x, in.y, 38.0, topH}, instId + ".dawSync", "DAW", dawSync, 0xFF22C55Eu,
                                  "DAW Tempo Sync", app.tr("Sync tempo and phase to DAW clock", "Synchronizuj tempo i fazę z zegarem DAW"),
                                  [&app, instId, dawSync, followHost]() {
                                    app.model().setInstrumentParam(instId, "dawSync", Dsp::ParamVal::fromBool(!dawSync));
                                    if (followHost && dawSync)
                                      app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(app.model().getNum(instId, "bpm", 124)));
                                  }, 8.0f, true);
  x += 42.0;

  // B2: Momentary REPEAT and SLIP (LMB hold; RMB or wheel = 1/2/4/8 steps). REP continues from the
  // repeated step on release, SLIP jumps to where the playhead would have been.
  for (const bool slip : {false, true}) {
    const int repLen = app.seqRepeatLen();
    const bool repHeld = app.isSeqRepeatHeld() && app.isSeqRepeatSlip() == slip;
    const std::string repId = instId + (slip ? ".seq.slip" : ".seq.rep");
    const RectF repR{x, in.y, 42.0, topH};
    const bool hov = app.isHovered(repId);
    if (skinKey(ctx, rt, repR, repHeld, hov, 0xFFD8942Cu)) {
    } else if (isForgebitSeqTop) {
      const EnamelRamp re = makeIndustrialEnamelRamp(0xFFF59E0Bu);
      const double dy = repHeld ? 1.0 : 0.0;
      if (repHeld) {
        drawHardpixelRectBevel(ctx, repR.x, repR.y + dy, repR.w, repR.h, re.base, re.hi, re.dark, 0xFF080A0Du, false);
      } else {
        drawHardpixelRectBevel(ctx, repR.x, repR.y, repR.w, repR.h,
                               hov ? 0xFF333B46u : 0xFF21262Eu,
                               hov ? re.hi : 0xFF56606Du, 0xFF101318u, re.mid, false);
      }
    } else if (isBiosSeqTop) {
      const double rx = std::floor(repR.x * 0.5) * 2.0, ry = std::floor(repR.y * 0.5) * 2.0;
      const double rw = std::floor(repR.w * 0.5) * 2.0, rh = std::floor(repR.h * 0.5) * 2.0;
      ctx.set_fill_style(col(repHeld ? 0xFFF59E0Bu : (hov ? 0xFF1E293Bu : 0xFF111824u)));
      ctx.fill_rect(rx, ry, rw, rh);
      ctx.set_fill_style(col(repHeld ? 0xFFFFFFFFu : 0xFFF59E0Bu));
      ctx.fill_rect(rx, ry, rw, 2.0);
      ctx.fill_rect(rx, ry + rh - 2.0, rw, 2.0);
      ctx.fill_rect(rx, ry, 2.0, rh);
      ctx.fill_rect(rx + rw - 2.0, ry, 2.0, rh);
    } else if (isCryoSeqTop) {
      ctx.set_fill_style(col(repHeld ? 0xFFF59E0Bu : (hov ? 0xFF16324Fu : 0xFF0C2038u)));
      ctx.fill_round_rect(repR.x, repR.y, repR.w, repR.h, 4.0);
      ctx.set_stroke_style(col(repHeld ? 0xFFFFFFFFu : ThemeEngine::withAlpha(0xFFF59E0Bu, 185)));
      ctx.stroke_round_rect(repR.x + 0.5, repR.y + 0.5, repR.w - 1.0, repR.h - 1.0, 4.0);
    } else {
      ctx.set_fill_style(col(repHeld ? 0xFFF59E0Bu : (hov ? 0xFF252D3Fu : 0xFF151924u)));
      ctx.fill_round_rect(repR.x, repR.y, repR.w, repR.h, 4.0);
      ctx.set_stroke_style(col(repHeld ? 0xFFFFFFFFu : ThemeEngine::withAlpha(0xFFF59E0Bu, 165)));
      ctx.stroke_round_rect(repR.x + 0.5, repR.y + 0.5, repR.w - 1.0, repR.h - 1.0, 4.0);
    }
    drawText(ctx, app.themes().makeMonoFont(8.0f, true), (slip ? "SLIP " : "REP ") + std::to_string(repLen), repR.cx(), repR.cy(), repR.w - 4.0,
             rt.skin ? rt.skin->capInk(rt, repHeld) : repHeld ? 0xFF090C11u : 0xFFF59E0Bu, TextAlign::Center);
    app.registerCustomHit(repR, repId,
                          std::string(slip ? app.tr("Momentary SLIP (", "Chwilowy SLIP (") : app.tr("Momentary REPEAT (", "Chwilowy REPEAT (")) + std::to_string(repLen) + app.tr(" steps)", " kroków)"),
                          slip ? app.tr("Hold to repeat; release returns to the running position · RMB/wheel: 1/2/4/8 steps", "Przytrzymaj aby zapętlić; po puszczeniu wraca do biegnącej pozycji · PPM/kółko: 1/2/4/8 kroków")
                               : app.tr("Hold to repeat; release continues from the repeated step · RMB/wheel: 1/2/4/8 steps", "Przytrzymaj aby zapętlić; po puszczeniu gra dalej od powtarzanego kroku · PPM/kółko: 1/2/4/8 kroków"),
                          [&app, instId, slip](double, double, int btn, Modifiers) {
                            if (btn == 0) {
                              app.setSeqRepeatHeld(instId, true, slip);
                            } else if (btn == 1) {
                              int& len = app.seqRepeatLen();
                              len = (len == 1) ? 2 : (len == 2 ? 4 : (len == 4 ? 8 : 1));
                              app.markDirty();
                            }
                          },
                          nullptr,
                          [&app, instId]() { app.setSeqRepeatHeld(instId, false); },
                          nullptr,
                          [&app](double, double dy) {
                            static constexpr int kRepVals[4] = {1, 2, 4, 8};
                            int& len = app.seqRepeatLen();
                            int idx = (len <= 1) ? 0 : (len <= 2 ? 1 : (len <= 4 ? 2 : 3));
                            idx = std::clamp(idx + (dy > 0.0 ? 1 : -1), 0, 3);
                            len = kRepVals[idx];
                            app.markDirty();
                          });
    x += 45.0;
  }
  x += 3.0;

  // Compact horizontal Swing/Shuffle slider
  const RectF swR = RectF{x, in.y + 3.0, 56.0, 18.0};
  const std::string swCid = instId + "." + swingKey;
  if (!swingKey.empty()) app.drawAndRegisterFader(ctx, rt, swR, swCid, "", "Swing / Shuffle", false, rt.colors.accent);
  x += 62.0;

  return x;
}

inline double slots(UiApp& app, BLContext& ctx, const ResolvedTheme& rt,
                    const RectF& in, const std::string& instId) {
  constexpr double topH = 24.0;
  // B5 + B6: Auto-Saving Sequence Slots (A / B / C / D) + ON/OFF Chain LED + RMB Menu (Toggle, Swap, Copy, Clear)
  auto openSlotMenu = [&app, instId](const RectF& anchor, int si) {
    const auto& ch = app.model().patternChain(instId);
    const int curBars = ch.repeatCounts[static_cast<size_t>(si)];
    const bool inChain = (curBars > 0);
    const char lbl = static_cast<char>('A' + si);
    std::string hdr = std::string(app.tr("SLOT ", "SLOT ")) + lbl +
                      (inChain ? (" · " + std::to_string(curBars) + "x") : app.tr(" · OFF", " · WYŁ."));
    std::vector<DropdownOption> opts = {
        {"", hdr, "", true},
        {"toggle_chain",
         inChain ? app.tr("Exclude from Chain (OFF)", "Wyłącz z obiegu Chain (OFF)")
                 : app.tr("Include in Chain (ON · 1x)", "Włącz do obiegu Chain (ON · 1x)"),
         inChain ? "OFF" : "ON", false},
        {"bars_1", app.tr("Chain length: 1 bar", "Długość w Chain: 1 takt"), "1x", false},
        {"bars_2", app.tr("Chain length: 2 bars", "Długość w Chain: 2 takty"), "2x", false},
        {"bars_4", app.tr("Chain length: 4 bars", "Długość w Chain: 4 takty"), "4x", false},
        {"", app.tr("SWAP SLOT WITH...", "ZAMIEŃ SLOT Z..."), "", true},
    };
    for (int t = 0; t < 4; ++t) {
      if (t == si) continue;
      const char tl = static_cast<char>('A' + t);
      opts.push_back({"swap_" + std::to_string(t),
                      std::string(app.tr("Swap Slot ", "Zamień Slot ")) + lbl + " ↔ " + tl,
                      std::string(1, lbl) + "↔" + tl, false});
    }
    opts.push_back({"", app.tr("COPY SLOT TO...", "SKOPIUJ SLOT DO..."), "", true});
    for (int t = 0; t < 4; ++t) {
      if (t == si) continue;
      const char tl = static_cast<char>('A' + t);
      opts.push_back({"copy_" + std::to_string(t),
                      std::string(app.tr("Copy Slot ", "Kopiuj Slot ")) + lbl + " → " + tl,
                      std::string(1, lbl) + "→" + tl, false});
    }
    opts.push_back({"clear", app.tr("Clear Slot ", "Wyczyść Slot ") + std::string(1, lbl), "CLR", false});

    app.openDropdown(anchor, opts, "", [&app, instId, si](const std::string& act) {
      app.pushUndoSnapshot();
      if (act == "toggle_chain") {
        app.model().toggleSequenceSlotInChain(instId, si);
      } else if (act == "bars_1") {
        app.model().setPatternChainSlotBars(instId, si, 1);
      } else if (act == "bars_2") {
        app.model().setPatternChainSlotBars(instId, si, 2);
      } else if (act == "bars_4") {
        app.model().setPatternChainSlotBars(instId, si, 4);
      } else if (act.rfind("swap_", 0) == 0) {
        app.model().swapSequenceSlots(instId, si, act[5] - '0');
      } else if (act.rfind("copy_", 0) == 0) {
        app.model().copySequenceSlot(instId, si, act[5] - '0');
      } else if (act == "clear") {
        app.model().clearSequenceSlot(instId, si);
      }
      app.markDirty();
    });
  };

  const bool isBiosSeq = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
  const bool isForgebitSeq = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  auto snap2 = [](double v) noexcept { return std::floor(v * 0.5) * 2.0; };

  double rx = in.right() - rightClusterW + 6.0;
  const auto& slots = app.model().sequenceSlots(instId);
  const auto& chain = app.model().patternChain(instId);
  for (int si = 0; si < 4; ++si) {
    const RectF sr{rx, in.y, 20.0, topH};
    const bool pop = slots[static_cast<size_t>(si)].populated;
    const bool isCur = (chain.activeSlot == si);
    const int bars = chain.repeatCounts[static_cast<size_t>(si)];
    const bool inChain = (bars > 0);
    const char lbl[2] = {static_cast<char>('A' + si), '\0'};
    const bool hov = app.isHovered(instId + ".seq.slot." + std::to_string(si));
    if (isForgebitSeq) {
      const EnamelRamp se = makeIndustrialEnamelRamp(rt.colors.accent);
      if (isCur) {
        drawHardpixelRectBevel(ctx, sr.x, sr.y + 1.0, sr.w, sr.h, se.base, se.hi, se.dark, 0xFF080A0Du, false);
      } else {
        drawHardpixelRectBevel(ctx, sr.x, sr.y, sr.w, sr.h,
                               pop ? (inChain ? 0xFF28303Au : 0xFF1B2027u) : (hov ? 0xFF2C333Eu : 0xFF171B21u),
                               hov ? 0xFF6A7484u : 0xFF47505Cu, 0xFF0E1115u,
                               pop && inChain ? se.mid : 0xFF080A0Du, false);
      }
      ctx.set_fill_style(col(inChain ? (isCur ? 0xFF090C12u : 0xFF4ADE80u) : 0xFF475569u));
      ctx.fill_rect(snapPx(sr.right() - 5.0), snapPx(sr.y + 2.0), 3.0, 3.0);
    } else if (rt.skin) {
      rt.skin->cap(ctx, rt, sr, isCur, hov, 0, !pop);
      ctx.fill_circle(sr.right() - 5.0, sr.y + 5.0, 1.7, inChain ? col(0xFF4ADE80u) : BLRgba32(rt.skin->off));
    } else if (rt.panelStyle == PanelStyle::Orbit) {
      Orbit::plate(ctx, sr, pop && inChain, hov, rt.colors.accent);
      if (isCur) {
        ctx.fill_round_rect(BLRoundRect(sr.x + 1.0, sr.y + 1.0, sr.w - 2.0, sr.h - 4.0, 3.0), col(rt.colors.accent));
      }
      ctx.fill_circle(sr.right() - 4.0, sr.y + 4.0, 1.6, col(inChain ? 0xFF4ADE80u : 0xFF475569u));
    } else if (isBiosSeq) {
      const double sx = snap2(sr.x), sy = snap2(sr.y), sw = snap2(sr.w), sh = snap2(sr.h);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(sx + 2.0, sy + 2.0, sw, sh);
      ctx.set_fill_style(col(isCur ? rt.colors.accent : (pop ? 0xFF182234u : (hov ? 0xFF1E293Bu : 0xFF0E131Du))));
      ctx.fill_rect(sx, sy, sw, sh);
      ctx.set_stroke_style(col(isCur ? 0xFFFFFFFFu : (pop ? rt.colors.accent : rt.colors.border)));
      ctx.set_stroke_width(1.0);
      ctx.stroke_rect(sx + 0.5, sy + 0.5, sw - 1.0, sh - 1.0);
      ctx.set_fill_style(col(inChain ? (isCur ? 0xFF090C12u : 0xFF4ADE80u) : 0xFF475569u));
      ctx.fill_rect(sx + sw - 5.0, sy + 2.0, 3.0, 3.0);
    } else {
      ctx.set_fill_style(col(isCur ? rt.colors.accent : (pop ? (inChain ? 0xFF1E293Bu : 0xFF141821u) : (hov ? 0xFF1A202Cu : 0xFF10131Bu))));
      ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 3.5);
      ctx.set_stroke_style(col(isCur ? 0xFFFFFFFFu : (pop ? ThemeEngine::withAlpha(inChain ? rt.colors.accent : 0xFF64748Bu, 175) : ThemeEngine::withAlpha(rt.colors.border, 120))));
      ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 3.5);
      ctx.set_fill_style(col(inChain ? (isCur ? 0xFF065F46u : 0xFF22C55Eu) : 0xFF475569u));
      ctx.fill_circle(sr.right() - 3.6, sr.y + 3.6, 1.8);
    }
    auto label = [&](float size, const std::string& text, double cy, uint32_t argb) {
      const BLFont font = app.themes().makeMonoFont(size, true);
      drawText(ctx, font, text, sr.cx(), cy, sr.w - 2.0, argb, TextAlign::Center); return;
      ctx.set_fill_style(col(inChain && pop ? 0xFF121316u : 0xFF55534Cu));  // ciemny nadruk wprost na kości słoniowej
      ctx.fill_utf8_text(BLPoint(sr.cx() - measureTextWidth(font, text) * 0.5, cy + size * 0.36), font, text.c_str(), text.size());
    };
    const uint32_t onKey = 0xFF090C11u;
    label(7.8f, lbl, sr.cy() - (chain.enabled ? 4.0 : 0.0),
          isCur ? onKey : (inChain ? (pop ? 0xFFF8FAFCu : rt.colors.dim) : 0xFF64748Bu));
    if (chain.enabled)
      label(6.1f, inChain ? (std::to_string(bars) + "x") : "OFF", sr.bottom() - 5.0,
            isCur ? onKey : (inChain ? 0xFF38BDF8u : 0xFF64748Bu));
    app.registerCustomHit(sr, instId + ".seq.slot." + std::to_string(si),
                          std::string(app.tr("Pattern Slot ", "Slot sekwencji ")) + lbl +
                              (inChain ? (" · " + std::to_string(bars) + "x") : app.tr(" · OFF in Chain", " · WYŁ. w Chain")),
                          app.tr("Auto-saves edits · LMB: switch slot · RMB: menu (ON/OFF, Swap, Copy, Clear) · Wheel: bars",
                                 "Auto-zapis zmian · LPM: przełącz slot · PPM: menu (ON/OFF, Swap, Kopiuj, Wyczyść) · Kółko: takty"),
                          [&app, instId, si, sr, openSlotMenu](double, double, int btn, Modifiers) {
                            if (btn == 0) {
                              app.pushUndoSnapshot();
                              app.model().selectSequenceSlot(instId, si);
                            } else if (btn == 1) {
                              openSlotMenu(sr, si);
                            }
                          },
                          nullptr, nullptr, nullptr,
                          [&app, instId, si, bars](double, double dy) {
                            app.model().setPatternChainSlotBars(instId, si, bars + (dy > 0 ? 1 : -1));
                          });
    rx += 22.0;
  }
  rx += 2.0;

  app.drawAndRegisterActionButton(ctx, rt, {rx, in.y, 36.0, topH}, instId + ".seq.chn", "CHN", chain.enabled, 0xFF38BDF8u,
                                  app.tr("Pattern Chain (A→B→C→D)", "Łańcuch Pattern Chain (A→B→C→D)"),
                                  app.tr("Automatically cycles enabled A–D slots at bar boundaries (RMB any slot for ON/OFF & Swap)",
                                         "Automatycznie przełącza włączone sloty A–D na granicy taktu (PPM na slocie: ON/OFF i Swap)"),
                                  [&app, instId, en = chain.enabled]() { app.model().setPatternChainEnabled(instId, !en); }, 7.8f, true);
  rx += 40.0;
  return rx;
}

inline void noteCell(BLContext& ctx, const ResolvedTheme& rt, const RectF& sr,
                     int s, uint32_t accent, bool isPlay, bool isRest,
                     bool isTie = false, bool isRecTarget = false) {
  const bool isForgebitSh = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
  if (Bios::active(rt)) {
    Bios::box(ctx,sr,isPlay ? accent : (isRest ? rt.colors.lcdBg : (s%4 ? rt.colors.panel : rt.colors.header)),
              isRecTarget ? 0xffef4444u : isTie ? 0xfffbbf24u : isPlay ? 0xffffffffu : rt.colors.border,2);
    } else if (isForgebitSh) {
    const EnamelRamp se = makeIndustrialEnamelRamp(accent);
    const uint32_t cellFill = isPlay ? se.base
                                     : (isRecTarget ? 0xFF3A1820u
                                                    : (isTie ? 0xFF282418u
                                                             : (isRest ? 0xFF14181Eu
                                                                       : (s % 4 == 0 ? 0xFF242A33u : 0xFF1B2027u))));
    const uint32_t cellTl = isPlay ? se.hi : (isRecTarget ? 0xFFEF4444u : (isTie ? 0xFFC88628u : 0xFF47505Cu));
    const uint32_t cellBorder = isRecTarget ? 0xFFEF4444u : (isPlay ? 0xFFFFFFFFu : (isTie ? 0xFFC88628u : 0xFF090B0Eu));
    drawHardpixelRectBevel(ctx, sr.x, sr.y, sr.w, sr.h, cellFill, cellTl, 0xFF0E1115u, cellBorder, false);
  } else {
    const uint32_t cellFill = isPlay ? ThemeEngine::withAlpha(accent, 195)
                                     : (isRecTarget ? 0xFF33151Eu
                                                    : (isTie ? 0xFF1F1D14u
                                                             : (isRest ? 0xFF0D1017u
                                                                       : (s % 4 == 0 ? 0xFF1A202Cu : 0xFF12161Fu))));
    if (rt.skin) {
      rt.skin->noteField(ctx, rt, sr, isPlay, isRest, s % 4 == 0, accent, isRecTarget ? 0xFFEF4444u : isTie ? 0xFFF2B04Au : 0u);
    } else if (rt.panelStyle == PanelStyle::Orbit) {
      Orbit::plate(ctx, sr, isPlay || (!isRest && !isTie && s % 4 == 0), false, accent);
      if (isPlay) ctx.fill_round_rect(BLRoundRect(sr.x + 1.0, sr.y + 1.0, sr.w - 2.0, sr.h - 4.0, 3.0), col(cellFill));
      if (isRecTarget || isTie) {
        ctx.set_stroke_width(isRecTarget ? 1.6 : 1.0);
        ctx.stroke_round_rect(BLRoundRect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0), col(isRecTarget ? 0xFFEF4444u : 0xAAF59E0Bu));
      }
    } else {
    ctx.set_fill_style(col(cellFill));
    ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 4.0);
    ctx.set_stroke_style(col(isRecTarget ? 0xFFEF4444u
                                         : (isPlay ? 0xFFFFFFFFu
                                                   : (isTie ? 0xAAF59E0Bu : ThemeEngine::withAlpha(rt.colors.border, 165)))));
    ctx.set_stroke_width((isPlay || isRecTarget) ? 1.6 : 1.0);
    ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0);
    }
  }

}
} // namespace VibeVolt::Ui::SequencerWidgets
