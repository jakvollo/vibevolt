#include "../UiApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>

namespace VibeVolt::Ui {

namespace {

inline BLRgba32 col(uint32_t argb) noexcept {
  return BLRgba32(argb);
}

struct DrumVoiceUi {
  std::string id;
  std::string label;
  uint32_t color;
};

std::string midiNoteToLabel(int midi) {
  static constexpr const char* kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  const int m = std::clamp(midi, 0, 127);
  return std::string(kNotes[m % 12]) + std::to_string((m / 12) - 1);
}

void renderDrumSequencerBar(UiApp& app,
                            BLContext& ctx,
                            const ResolvedTheme& rt,
                            const RectF& r,
                            const std::string& instId,
                            const std::vector<DrumVoiceUi>& voices,
                            const std::string& swingKey,
                            bool d808StepColors) {
  drawSectionCard(ctx, app.themes(), rt, r, "", rt.colors.accent);
  const RectF in = r.inset(8.0, 6.0);

  // Row 1 (24px): PLAY | BPM | DAW | REP | SWING | Tracks (AC + voices) | A B C D | CHN | HIT | CLR
  const double topH = 24.0;
  double x = in.x;
  const bool playing = app.model().getBool(instId, "seqPlaying", false);
  app.drawAndRegisterActionButton(ctx, rt, {x, in.y, 54.0, topH}, instId + ".seq.play",
                                  playing ? "STOP" : "PLAY", playing, playing ? 0xFFEF4444u : 0xFF22C55Eu,
                                  app.tr("Start / Stop sequencer", "Start / Stop sekwencera"), "",
                                  [&app, instId, playing]() {
                                    app.model().setInstrumentParam(instId, "seqPlaying", Dsp::ParamVal::fromBool(!playing));
                                  }, 8.4f, true);
  x += 58.0;

  const bool isBiosSeqTop = (rt.knobStyle == KnobStyle::PixelBios);
  const bool isCryoSeqTop = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isForgebitSeqTop = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);

  // Compact BPM stepper & value
  const int bpm = static_cast<int>(std::llround(app.model().getNum(instId, "bpm", 120.0)));
  const RectF bpmR{x, in.y, 64.0, topH};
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
    ctx.stroke_round_rect(bpmR.x + 0.5, bpmR.y + 0.5, bpmR.w - 1.0, bpmR.h - 1.0, 4.0);
  } else {
    ctx.set_fill_style(col(0xFF0A0D14u));
    ctx.fill_round_rect(bpmR.x, bpmR.y, bpmR.w, bpmR.h, 4.0);
    ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 175)));
    ctx.stroke_round_rect(bpmR.x + 0.5, bpmR.y + 0.5, bpmR.w - 1.0, bpmR.h - 1.0, 4.0);
  }
  drawText(ctx, app.themes().makeMonoFont(8.8f, true), std::to_string(bpm) + " BPM", bpmR.cx(), bpmR.cy(), bpmR.w - 4.0,
           rt.colors.accent, TextAlign::Center);
  app.registerCustomHit(bpmR, instId + ".bpm.drag", std::string(app.tr("Sequencer tempo (", "Tempo sekwencera (")) + std::to_string(bpm) + " BPM)",
                        app.tr("Drag vertically or use mouse wheel", "Przeciągnij pionowo lub użyj kółka myszy"),
                        [](double, double, int, Modifiers) {},
                        [&app, instId, bpm, startY = bpmR.cy()](double, double ly) {
                          int next = std::clamp(bpm + static_cast<int>(std::llround((startY - ly) * 0.6)), 50, 220);
                          app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(next));
                        },
                        nullptr,
                        [&app, instId]() { app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(120)); },
                        [&app, instId, bpm](double, double dy) {
                          int next = std::clamp(bpm + (dy > 0 ? 1 : -1), 50, 220);
                          app.model().setInstrumentParam(instId, "bpm", Dsp::ParamVal::fromNumber(next));
                        });
  x += 68.0;

  const bool dawSync = app.model().getBool(instId, "dawSync", false);
  app.drawAndRegisterActionButton(ctx, rt, {x, in.y, 38.0, topH}, instId + ".dawSync", "DAW", dawSync, 0xFF22C55Eu,
                                  "DAW Tempo Sync", app.tr("Sync tempo and phase to DAW clock", "Synchronizuj tempo i fazę z zegarem DAW"),
                                  [&app, instId, dawSync]() {
                                    app.model().setInstrumentParam(instId, "dawSync", Dsp::ParamVal::fromBool(!dawSync));
                                  }, 8.0f, true);
  x += 42.0;

  // B2: Momentary REPEAT (LMB hold = repeat current slice; RMB or Mouse Wheel = adjust 1/2/4/8 steps!)
  {
    const int repLen = app.seqRepeatLen();
    const bool repHeld = app.isSeqRepeatHeld();
    const RectF repR{x, in.y, 46.0, topH};
    const bool hov = app.isHovered(instId + ".seq.rep");
    if (isForgebitSeqTop) {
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
    drawText(ctx, app.themes().makeMonoFont(8.0f, true), "REP " + std::to_string(repLen), repR.cx(), repR.cy(), repR.w - 4.0,
             repHeld ? 0xFF090C11u : 0xFFF59E0Bu, TextAlign::Center);
    app.registerCustomHit(repR, instId + ".seq.rep",
                          std::string(app.tr("Momentary REPEAT (", "Chwilowy REPEAT (")) + std::to_string(repLen) + app.tr(" steps)", " kroków)"),
                          app.tr("Hold LMB to stutter-repeat · RMB or Mouse Wheel adjusts 1/2/4/8 steps", "Przytrzymaj LPM aby zapętlić · PPM lub kółko myszy zmienia 1/2/4/8 kroków"),
                          [&app, instId](double, double, int btn, Modifiers) {
                            if (btn == 0) {
                              app.setSeqRepeatHeld(instId, true);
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
    x += 50.0;
  }

  // Compact horizontal Swing/Shuffle slider
  const RectF swR{x, in.y + 3.0, 56.0, 18.0};
  const std::string swCid = instId + "." + swingKey;
  app.drawAndRegisterFader(ctx, rt, swR, swCid, "", "Swing / Shuffle (0–35%)", false, rt.colors.accent);
  x += 62.0;

  // Right utility cluster widths: A B C D (4*20 + 6 = 86) + CHN (36) + HIT (32) + CLR (36) + gaps
  const double rightClusterW = 86.0 + 4.0 + 36.0 + 4.0 + 32.0 + 4.0 + 36.0 + 6.0;

  // Track selector buttons (AC + voices)
  std::string& editVoice = app.drumEditVoice(instId);
  bool& editAcc = app.drumEditAccent(instId);
  const int nTracks = static_cast<int>(voices.size()) + 1;
  const double trAvailW = std::max(120.0, in.right() - rightClusterW - x);
  const double trW = std::min(34.0, (trAvailW - (nTracks - 1) * 2.0) / nTracks);

  app.drawAndRegisterActionButton(ctx, rt, {x, in.y, trW, topH}, instId + ".trk.ac", "AC", editAcc, 0xFFF59E0Bu,
                                  app.tr("Accent lane", "Ścieżka Accent"), app.tr("Edit step accents 1–16", "Edytuj akcenty kroków 1–16"),
                                  [&editAcc, &app]() { editAcc = true; app.markDirty(); }, 7.6f, true);
  x += trW + 2.0;

  for (const auto& v : voices) {
    const bool sel = (!editAcc && editVoice == v.id);
    app.drawAndRegisterActionButton(ctx, rt, {x, in.y, trW, topH}, instId + ".trk." + v.id, v.label, sel, v.color,
                                    std::string(app.tr("Track ", "Ścieżka ")) + v.label, app.tr("Click to edit steps and audition voice", "Kliknij aby edytować kroki i odsłuchać głos"),
                                    [&editAcc, &editVoice, &app, instId, vid = std::string(v.id)]() {
                                      editAcc = false;
                                      editVoice = vid;
                                      app.model().triggerDrumPad(instId, vid, 0.95);
                                      app.markDirty();
                                    }, 7.3f, true);
    x += trW + 2.0;
  }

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
  const bool isCryoSeq = (rt.pbrFinish == PbrFinish::CryoGlassLab);
  const bool isTitaniumSeq = (rt.pbrFinish == PbrFinish::TitaniumOled);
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
    drawText(ctx, app.themes().makeMonoFont(7.8f, true), lbl, sr.cx(), sr.cy() - (chain.enabled ? 3.5 : 0.0), sr.w - 2.0,
             isCur ? 0xFF090C11u : (inChain ? (pop ? 0xFFF8FAFCu : rt.colors.dim) : 0xFF64748Bu), TextAlign::Center);
    if (chain.enabled) {
      drawText(ctx, app.themes().makeMonoFont(6.1f, true), inChain ? (std::to_string(bars) + "x") : "OFF",
               sr.cx(), sr.bottom() - 4.3, sr.w - 2.0,
               isCur ? 0xFF090C11u : (inChain ? 0xFF38BDF8u : 0xFF64748Bu), TextAlign::Center);
    }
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

  app.drawAndRegisterActionButton(ctx, rt, {rx, in.y, 32.0, topH}, instId + ".seq.hit", "HIT", false,
                                  rt.colors.accent, std::string(app.tr("Audition selected voice (", "Odsłuchaj wybrany bęben (")) + editVoice + ")",
                                  app.tr("Trigger currently selected drum lane", "Uderz aktualnie wybraną ścieżkę perkusyjną"),
                                  [&app, instId, editVoice]() {
                                    app.model().triggerDrumPad(instId, editVoice, 1.0);
                                  }, 7.8f, true);
  rx += 36.0;

  // B4: Undoable CLEAR (LMB = clear current track, RMB / Shift+LMB = CLEAR ALL tracks!)
  {
    const RectF clrR{rx, in.y, 36.0, topH};
    const bool hov = app.isHovered(instId + ".seq.clr");
    if (isForgebitSeq) {
      drawHardpixelRectBevel(ctx, clrR.x, clrR.y, clrR.w, clrR.h,
                             hov ? 0xFF6B1E1Eu : 0xFF2B1518u,
                             hov ? 0xFFEF4444u : 0xFF8C363Au, 0xFF14090Bu, 0xFF080A0Du, false);
    } else if (isBiosSeq) {
      const double sx = snap2(clrR.x), sy = snap2(clrR.y), sw = snap2(clrR.w), sh = snap2(clrR.h);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(sx + 2.0, sy + 2.0, sw, sh);
      ctx.set_fill_style(col(hov ? 0xFF7F1D1Du : 0xFF28141Au));
      ctx.fill_rect(sx, sy, sw, sh);
      ctx.set_stroke_style(col(0xFFEF4444u));
      ctx.set_stroke_width(1.0);
      ctx.stroke_rect(sx + 0.5, sy + 0.5, sw - 1.0, sh - 1.0);
    } else {
      ctx.set_fill_style(col(hov ? 0xFF7F1D1Du : 0xFF28141Au));
      ctx.fill_round_rect(clrR.x, clrR.y, clrR.w, clrR.h, 4.0);
      ctx.set_stroke_style(col(0xAAEF4444u));
      ctx.stroke_round_rect(clrR.x + 0.5, clrR.y + 0.5, clrR.w - 1.0, clrR.h - 1.0, 4.0);
    }
    drawText(ctx, app.themes().makeMonoFont(7.8f, true), "CLR", clrR.cx(), clrR.cy(), clrR.w - 4.0, 0xFFFCA5A5u, TextAlign::Center);
    app.registerCustomHit(clrR, instId + ".seq.clr",
                          app.tr("Clear Sequence (Undoable)", "Wyczyść sekwencję (Cofnij: Ctrl+Z)"),
                          app.tr("LMB: clear active track · Shift+LMB or RMB: clear ALL tracks", "LPM: wyczyść bieżący tor · Shift+LPM lub PPM: wyczyść WSZYSTKIE tory"),
                          [&app, instId, editVoice, editAcc](double, double, int btn, Modifiers mods) {
                            if (btn == 0 || btn == 1) {
                              app.pushUndoSnapshot();
                              if (btn == 1 || mods.shift) app.model().clearDrumAllPatterns(instId);
                              else app.model().clearDrumVoicePattern(instId, editVoice, editAcc);
                            }
                          });
  }

  // Row 2: 16 Hardware Step Keys + Live Playhead LED + B3 Drag-Paint support!
  const double stepY = in.y + topH + 6.0;
  const double stepH = std::max(28.0, in.bottom() - stepY);
  const double stepGap = 4.0;
  const double stepW = (in.w - 15.0 * stepGap) / 16.0;
  const int liveStep = app.getLiveSeqStep(instId);

  const uint32_t k808Cols[4] = {0xFFDC2626u, 0xFFEA580Cu, 0xFFEAB308u, 0xFFE2E8F0u};

  for (int s = 0; s < 16; ++s) {
    const RectF sr{in.x + s * (stepW + stepGap), stepY, stepW, stepH};
    const bool on = editAcc ? app.model().getDrumAccent(instId, s) : app.model().getDrumStep(instId, editVoice, s);
    const bool isPlay = (playing && liveStep == s);
    const uint32_t beatCol = d808StepColors ? k808Cols[s / 4] : ((s % 4 == 0) ? rt.colors.accent : rt.colors.accent2);

    if (isForgebitSeq) {
      // FORGEBIT HARDPIXEL STEP BLOCK: Chunky industrial steel/enamel keycap + separate shadow + recessed pixel LED bar!
      const EnamelRamp enamel = makeIndustrialEnamelRamp(beatCol);
      const double sx = snapPx(sr.x);
      const double sy = snapPx(sr.y);
      const double sw = std::max(10.0, snapPx(sr.x + sr.w) - sx);
      const double sh = std::max(16.0, snapPx(sr.y + sr.h) - sy);
      if (!on) {
        ctx.set_fill_style(col(0xAA050709u));
        ctx.fill_rect(sx + 1.0, sy + 2.0, sw, sh);
      }
      const double dy = on ? 1.0 : 0.0;
      const uint32_t outerB = isPlay ? 0xFFFFFFFFu : 0xFF080A0Du;
      if (on) {
        drawHardpixelRectBevel(ctx, sx, sy + dy, sw, sh, enamel.base, enamel.hi, enamel.dark, outerB, false);
        ctx.set_fill_style(col(enamel.mid));
        ctx.fill_rect(sx + 2.0, sy + dy + std::floor(sh * 0.56), std::max(1.0, sw - 4.0), std::max(1.0, sh - 3.0 - std::floor(sh * 0.56)));
      } else {
        const uint32_t steelBody = (s % 4 == 0) ? 0xFF282F38u : 0xFF1F242Cu;
        drawHardpixelRectBevel(ctx, sx, sy, sw, sh, steelBody, (s % 4 == 0) ? 0xFF56606Du : 0xFF47505Cu, 0xFF0E1115u, outerB, false);
        // Subtle 1:1 forged steel texture inside step block
        ctx.save();
        ctx.clip_to_rect(BLRect(sx + 2.0, sy + 2.0, std::max(0.0, sw - 4.0), std::max(0.0, sh - 4.0)));
        ctx.set_global_alpha(0.28);
        BLPattern sp(app.themes().hardpixelSprites().forgedSteelTile(), BL_EXTEND_MODE_REPEAT);
        ctx.set_fill_style(sp);
        ctx.fill_rect(sx + 2.0, sy + 2.0, sw - 4.0, sh - 4.0);
        ctx.restore();
      }
      // Recessed top pixel LED slot
      const double ledW = std::max(6.0, sw - 12.0);
      const double ledX = snapPx(sx + (sw - ledW) * 0.5);
      const double ledY = sy + dy + 4.0;
      ctx.set_fill_style(col(0xFF07090Cu));
      ctx.fill_rect(ledX - 1.0, ledY - 1.0, ledW + 2.0, 5.0);
      ctx.set_fill_style(col(isPlay ? 0xFF4ADE80u : (on ? enamel.led : 0xFF14181Eu)));
      ctx.fill_rect(ledX, ledY, ledW, 3.0);
      if (isPlay || on) {
        ctx.set_fill_style(col(0xCCFFFFFFu));
        ctx.fill_rect(ledX, ledY, ledW, 1.0);
      }
      drawHardpixelText(ctx, 8.5f, std::to_string(s + 1), sx + sw * 0.5, sy + dy + sh - 9.0, sw - 4.0,
                        on ? enamel.inkOnBase : (isPlay ? 0xFFFFFFFFu : rt.colors.dim), 1);
      app.registerCustomHit(sr, "drum.st." + instId + "." + std::to_string(s),
                            std::string(app.tr("Step ", "Krok ")) + std::to_string(s + 1) + (editAcc ? " (ACCENT)" : (" (" + editVoice + ")")),
                            app.tr("Click or drag across steps to paint/erase (Undoable via Ctrl+Z)", "Kliknij lub przeciągnij po krokach aby malować/mazać (Cofnij: Ctrl+Z)"),
                            [&app, instId, editAcc, editVoice, s, on](double, double, int btn, Modifiers) {
                              if (btn != 0) return;
                              app.beginDrumStepPaint(instId, editVoice, editAcc, s, !on);
                            });
      continue;
    }

    if (isBiosSeq) {
      // BIOS / Pixel-Grid: crisp 2x2 snapped square step blocks with hard shadow & 4x4 square pixel LED
      const double sx = snap2(sr.x), sy = snap2(sr.y);
      const double sw = std::max(8.0, snap2(sr.x + sr.w) - sx);
      const double sh = std::max(12.0, snap2(sr.y + sr.h) - sy);
      ctx.set_fill_style(col(0xFF000000u));
      ctx.fill_rect(sx + 2.0, sy + 2.0, sw, sh);
      ctx.set_fill_style(col(on ? beatCol : (s % 4 == 0 ? 0xFF151D2Bu : 0xFF0E131Du)));
      ctx.fill_rect(sx, sy, sw, sh);
      ctx.set_fill_style(col(isPlay ? 0xFFFFFFFFu : (on ? 0xFFFFFFFFu : rt.colors.border)));
      ctx.fill_rect(sx, sy, sw, 2.0);
      ctx.fill_rect(sx, sy + sh - 2.0, sw, 2.0);
      ctx.fill_rect(sx, sy, 2.0, sh);
      ctx.fill_rect(sx + sw - 2.0, sy, 2.0, sh);
      // Square 6x4 pixel indicator block at top
      const double lx = snap2(sx + sw * 0.5 - 3.0);
      ctx.set_fill_style(col(isPlay ? 0xFF4ADE80u : (on ? 0xFF090C12u : 0xFF283448u)));
      ctx.fill_rect(lx, sy + 6.0, 6.0, 4.0);
    } else if (isCryoSeq) {
      // Cryo Glass Lab: frosted sapphire glass step keys with top Fresnel specular & luminous crystal bar
      BLGradient sg(BLLinearGradientValues(sr.x, sr.y, sr.x, sr.bottom()));
      if (on) {
        sg.add_stop(0.0, col(ThemeEngine::blendColor(0xFF193550u, beatCol, 0.45f)));
        sg.add_stop(1.0, col(ThemeEngine::blendColor(0xFF0B1929u, beatCol, 0.28f)));
      } else {
        sg.add_stop(0.0, col(s % 4 == 0 ? 0xFF132438u : 0xFF0D1A29u));
        sg.add_stop(1.0, col(s % 4 == 0 ? 0xFF0C1726u : 0xFF08111Du));
      }
      ctx.set_fill_style(sg);
      ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 4.0);
      ctx.set_stroke_style(col(isPlay ? 0xFFFFFFFFu : (on ? ThemeEngine::withAlpha(beatCol, 235) : 0xFF1F3B5Cu)));
      ctx.set_stroke_width(isPlay ? 1.6 : 1.0);
      ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0);
      ctx.set_fill_style(col(isPlay ? 0xFF7DF9FFu : (on ? ThemeEngine::blendColor(beatCol, 0xFFFFFFFFu, 0.35f) : 0xFF1E3754u)));
      ctx.fill_round_rect(sr.x + 6.0, sr.y + 5.0, sr.w - 12.0, 3.0, 1.5);
    } else if (isTitaniumSeq) {
      // Titanium: CNC bead-blasted dark titanium trigger key with recessed bevel & dead-front optical LED light-bar slit
      ctx.set_fill_style(col(0xAA04060Au));
      ctx.fill_round_rect(sr.x + 0.8, sr.y + 1.4, sr.w, sr.h, 3.0);
      BLGradient tg(BLLinearGradientValues(sr.x, sr.y, sr.x, sr.bottom()));
      if (on) {
        tg.add_stop(0.0, col(0xFF232934u));
        tg.add_stop(0.5, col(0xFF1A1F29u));
        tg.add_stop(1.0, col(0xFF131720u));
      } else {
        tg.add_stop(0.0, col(s % 4 == 0 ? 0xFF1B202Au : 0xFF151922u));
        tg.add_stop(1.0, col(s % 4 == 0 ? 0xFF11151Cu : 0xFF0D1017u));
      }
      ctx.set_fill_style(tg);
      ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 3.0);
      // Top machined highlight + recessed border
      ctx.set_stroke_style(col(isPlay ? 0xFFFFFFFFu : (on ? ThemeEngine::withAlpha(beatCol, 195) : 0xFF2B3342u)));
      ctx.set_stroke_width(isPlay ? 1.5 : 0.95);
      ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 3.0);
      // Recessed dead-front optical LED slit bar
      const RectF slitR{sr.x + 5.0, sr.y + 5.0, sr.w - 10.0, 3.6};
      ctx.set_fill_style(col(0xFF05070Bu));
      ctx.fill_round_rect(slitR.x - 0.8, slitR.y - 0.8, slitR.w + 1.6, slitR.h + 1.6, 1.8);
      if (isPlay || on) {
        const uint32_t ledCol = isPlay ? 0xFF38E8FFu : beatCol;
        ctx.set_fill_style(col(ThemeEngine::withAlpha(ledCol, 90)));
        ctx.fill_round_rect(slitR.x - 2.0, slitR.y - 1.5, slitR.w + 4.0, slitR.h + 3.0, 2.5);
        ctx.set_fill_style(col(isPlay ? 0xFFFFFFFFu : ledCol));
        ctx.fill_round_rect(slitR.x, slitR.y, slitR.w, slitR.h, 1.4);
      } else {
        ctx.set_fill_style(col(0xFF1E2532u));
        ctx.fill_round_rect(slitR.x, slitR.y, slitR.w, slitR.h, 1.4);
      }
    } else {
      ctx.set_fill_style(col(on ? ThemeEngine::withAlpha(beatCol, 215) : (s % 4 == 0 ? 0xFF1A202Cu : 0xFF12161Fu)));
      ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 4.0);
      ctx.set_stroke_style(col(isPlay ? 0xFFFFFFFFu : (on ? beatCol : ThemeEngine::withAlpha(rt.colors.border, 160))));
      ctx.set_stroke_width(isPlay ? 1.8 : 1.0);
      ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0);

      // Top step LED
      ctx.set_fill_style(col(isPlay ? 0xFF4ADE80u : (on ? 0xFFFFFFFFu : 0xFF334155u)));
      ctx.fill_circle(sr.cx(), sr.y + 8.0, isPlay ? 3.5 : 2.6);
    }

    drawText(ctx, app.themes().makeMonoFont(9.0f, true), std::to_string(s + 1), sr.cx(), sr.bottom() - 10.0, sr.w - 4.0,
             (on && !isCryoSeq && !isTitaniumSeq) ? 0xFF090C11u : (on ? 0xFFFFFFFFu : rt.colors.dim), TextAlign::Center);

    app.registerCustomHit(sr, "drum.st." + instId + "." + std::to_string(s),
                          std::string(app.tr("Step ", "Krok ")) + std::to_string(s + 1) + (editAcc ? " (ACCENT)" : (" (" + editVoice + ")")),
                          app.tr("Click or drag across steps to paint/erase (Undoable via Ctrl+Z)", "Kliknij lub przeciągnij po krokach aby malować/mazać (Cofnij: Ctrl+Z)"),
                          [&app, instId, editAcc, editVoice, s, on](double, double, int btn, Modifiers) {
                            if (btn != 0) return;
                            app.beginDrumStepPaint(instId, editVoice, editAcc, s, !on);
                          });
  }
}

} // namespace

// ============================================================================
// 7. 808 (11 Classic Bridged-T Channels + 16-Step TR Sequencer)
// ============================================================================

void UiApp::renderD808Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "d808";
  const double gap = rt.panelGap;
  const double seqH = 88.0;
  const double topH = r.h - seqH - gap;

  struct ColDef {
    const char* vid;
    const char* title;
    uint32_t col;
    std::vector<std::pair<const char*, const char*>> knobs;
    const char* switchKey;
    const char* swOn;
    const char* swOff;
  };
  const std::vector<ColDef> cols = {
      {"",   "MSTR", 0xFFF77F00u, {{"accentLevel", "ACC"}, {"masterVol", "VOL"}}, nullptr, "", ""},
      {"bd", "BD",   0xFFDC2626u, {{"bdLevel", "LVL"}, {"bdTone", "TONE"}, {"bdDecay", "DEC"}}, nullptr, "", ""},
      {"sd", "SD",   0xFFEA580Cu, {{"sdLevel", "LVL"}, {"sdTone", "TONE"}, {"sdSnappy", "SNAP"}}, nullptr, "", ""},
      {"lt", "LT",   0xFFF59E0Bu, {{"ltLevel", "LVL"}, {"ltTuning", "TUNE"}}, "ltConga", "LC", "LT"},
      {"mt", "MT",   0xFFF59E0Bu, {{"mtLevel", "LVL"}, {"mtTuning", "TUNE"}}, "mtConga", "MC", "MT"},
      {"ht", "HT",   0xFFF59E0Bu, {{"htLevel", "LVL"}, {"htTuning", "TUNE"}}, "htConga", "HC", "HT"},
      {"rs", "RS",   0xFFEAB308u, {{"rsLevel", "LVL"}}, "rsClaves", "CL", "RS"},
      {"cp", "CP",   0xFFEAB308u, {{"cpLevel", "LVL"}}, nullptr, "", ""},
      {"cb", "CB",   0xFFFDE047u, {{"cbLevel", "LVL"}}, nullptr, "", ""},
      {"cy", "CY",   0xFF94A3B8u, {{"cyLevel", "LVL"}, {"cyTone", "TONE"}, {"cyDecay", "DEC"}}, nullptr, "", ""},
      {"oh", "OH",   0xFF38BDF8u, {{"ohLevel", "LVL"}, {"ohDecay", "DEC"}}, nullptr, "", ""},
      {"ch", "CH",   0xFF38BDF8u, {{"chLevel", "LVL"}}, nullptr, "", ""},
  };

  const double colGap = 4.0;
  const double cw = (r.w - (cols.size() - 1) * colGap) / cols.size();
  for (size_t i = 0; i < cols.size(); ++i) {
    const auto& c = cols[i];
    const RectF cr{r.x + i * (cw + colGap), r.y, cw, topH};
    drawSectionCard(ctx, themes_, rt, cr, "", c.col);

    // Top Hit Pad / Label (LMB: trigger & select lane · RMB: Choke Group G1–G4)
    const RectF padR{cr.x + 5.0, cr.y + 6.0, cr.w - 10.0, 24.0};
    if (c.vid[0] != '\0') {
      const std::string chokeVal = model_.getStr("d808", std::string(c.vid) + "Choke", "off");
      const bool hasChoke = (chokeVal != "off" && !chokeVal.empty());
      std::string padLbl = c.title;
      if (hasChoke) {
        std::string cg = chokeVal;
        for (char& ch : cg) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        padLbl += "·" + cg;
      }
      const std::string hitId = "808.pad." + std::string(c.vid);
      const bool hov = isHovered(hitId);
      const bool isForgebitDrum = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
      if (isForgebitDrum) {
        const EnamelRamp pe = makeIndustrialEnamelRamp(hasChoke ? 0xFF38BDF8u : c.col);
        const bool isSelLane = (!drumEditAccent("d808") && drumEditVoice("d808") == c.vid);
        drawHardpixelRectBevel(ctx, padR.x, padR.y, padR.w, padR.h,
                               isSelLane ? pe.dark : (hov ? 0xFF2D343Fu : 0xFF1A1F26u),
                               hov || isSelLane ? pe.hi : 0xFF4B5360u, 0xFF0C0E12u,
                               hasChoke ? 0xFF38BDF8u : (hov || isSelLane ? pe.base : 0xFF090B0Eu), false);
        ctx.set_fill_style(col(pe.base));
        ctx.fill_rect(snapPx(padR.x) + 2.0, snapPx(padR.y) + 2.0, std::max(2.0, snapPx(padR.w) - 4.0), 2.0);
      } else {
        ctx.set_fill_style(col(hasChoke ? ThemeEngine::withAlpha(0xFF38BDF8u, 44) : (hov ? 0xFF222836u : 0xFF141822u)));
        ctx.fill_round_rect(padR.x, padR.y, padR.w, padR.h, 4.0);
        ctx.set_stroke_style(col(hasChoke ? 0xFF38BDF8u : ThemeEngine::withAlpha(c.col, hov ? 240 : 170)));
        ctx.set_stroke_width(hasChoke ? 1.4 : 1.0);
        ctx.stroke_round_rect(padR.x + 0.5, padR.y + 0.5, padR.w - 1.0, padR.h - 1.0, 4.0);
      }
      drawText(ctx, themes_.makeMonoFont(hasChoke ? 7.8f : 9.0f, true), padLbl, padR.cx(), padR.cy() + (isForgebitDrum ? 1.0 : 0.0), padR.w - 4.0,
               hasChoke ? 0xFF38BDF8u : c.col, TextAlign::Center);
      registerCustomHit(padR, hitId,
                        std::string(tr("808 ", "808 ")) + c.title + (hasChoke ? (" · Choke " + chokeVal) : ""),
                        tr("LMB: trigger & select lane · RMB: Choke Group (OFF / G1–G4)", "LPM: uderz i wybierz ścieżkę · PPM: Grupa Choke (OFF / G1–G4)"),
                        [this, vid = std::string(c.vid), title = std::string(c.title), chokeVal, padR](double, double, int btn, Modifiers) {
                          if (btn == 1) {
                            std::vector<DropdownOption> opts = {
                                {"", "808 " + title + " · CHOKE GROUP", "", true},
                                {"off", tr("OFF (Independent)", "OFF (Niezależny)"), "", false},
                                {"g1", "Group G1", tr("Cuts other G1 voices (4 ms fade)", "Ucina inne głosy G1 (4 ms fade)"), false},
                                {"g2", "Group G2", tr("Cuts other G2 voices (4 ms fade)", "Ucina inne głosy G2 (4 ms fade)"), false},
                                {"g3", "Group G3", tr("Cuts other G3 voices (4 ms fade)", "Ucina inne głosy G3 (4 ms fade)"), false},
                                {"g4", "Group G4", tr("Cuts other G4 voices (4 ms fade)", "Ucina inne głosy G4 (4 ms fade)"), false},
                            };
                            openDropdown(padR, opts, chokeVal, [this, vid](const std::string& pick) {
                              if (!pick.empty()) model_.setInstrumentParam("d808", vid + "Choke", Dsp::ParamVal::fromString(pick));
                            });
                            return;
                          }
                          if (btn != 0) return;
                          drumEditAccent("d808") = false;
                          drumEditVoice("d808") = vid;
                          model_.triggerDrumPad("d808", vid, 1.0);
                        });
    } else {
      drawText(ctx, themes_.makeMonoFont(9.5f, true), c.title, padR.cx(), padR.cy(), padR.w, c.col, TextAlign::Center);
    }

    double ky = cr.y + 38.0;
    const double kh = 84.0;
    for (const auto& [pkey, plbl] : c.knobs) {
      drawAndRegisterKnob(ctx, rt, {cr.x + 4.0, ky, cr.w - 8.0, kh}, id + "." + pkey, plbl, "", false, c.col);
      ky += kh + 10.0;
    }
    if (c.switchKey) {
      drawAndRegisterSwitch(ctx, rt, {cr.x + 6.0, cr.bottom() - 48.0, cr.w - 12.0, 36.0},
                            id + "." + c.switchKey, "", tr("Voice mode switch", "Przełącznik trybu głosu"), c.col, c.swOn, c.swOff);
    }
  }

  const std::vector<DrumVoiceUi> voices = {
      {"bd", "BD", 0xFFDC2626u}, {"sd", "SD", 0xFFEA580Cu}, {"lt", "LT", 0xFFF59E0Bu},
      {"mt", "MT", 0xFFF59E0Bu}, {"ht", "HT", 0xFFF59E0Bu}, {"rs", "RS", 0xFFEAB308u},
      {"cp", "CP", 0xFFEAB308u}, {"cb", "CB", 0xFFFDE047u}, {"cy", "CY", 0xFF94A3B8u},
      {"oh", "OH", 0xFF38BDF8u}, {"ch", "CH", 0xFF38BDF8u},
  };
  renderDrumSequencerBar(*this, ctx, rt, {r.x, r.y + topH + gap, r.w, seqH}, id, voices, "swing", true);
}

// ============================================================================
// 8. 909 (Hybrid Analog + 6-bit PCM Channels + 16-Step Sequencer)
// ============================================================================

void UiApp::renderD909Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "d909";
  const double gap = rt.panelGap;
  const double seqH = 88.0;
  const double topH = r.h - seqH - gap;

  struct ColDef {
    const char* vid;
    const char* title;
    uint32_t col;
    std::vector<std::pair<const char*, const char*>> knobs;
  };
  const std::vector<ColDef> cols = {
      {"",   "MSTR", 0xFFFF6B35u, {{"accentLevel", "ACC"}, {"masterVol", "VOL"}}},
      {"bd", "BD",   0xFFFF6B35u, {{"bdLevel", "LVL"}, {"bdTune", "TUNE"}, {"bdAttack", "ATK"}, {"bdDecay", "DEC"}}},
      {"sd", "SD",   0xFFF59E0Bu, {{"sdLevel", "LVL"}, {"sdTune", "TUNE"}, {"sdTone", "TONE"}, {"sdSnappy", "SNAP"}}},
      {"lt", "LT",   0xFF38BDF8u, {{"ltLevel", "LVL"}, {"ltTune", "TUNE"}, {"ltDecay", "DEC"}}},
      {"mt", "MT",   0xFF38BDF8u, {{"mtLevel", "LVL"}, {"mtTune", "TUNE"}, {"mtDecay", "DEC"}}},
      {"ht", "HT",   0xFF38BDF8u, {{"htLevel", "LVL"}, {"htTune", "TUNE"}, {"htDecay", "DEC"}}},
      {"rs", "RS",   0xFF94A3B8u, {{"rsLevel", "LVL"}}},
      {"cp", "CP",   0xFF94A3B8u, {{"cpLevel", "LVL"}}},
      {"ch", "CH",   0xFF2EC4B6u, {{"chLevel", "LVL"}, {"chDecay", "DEC"}}},
      {"oh", "OH",   0xFF2EC4B6u, {{"ohLevel", "LVL"}, {"ohDecay", "DEC"}}},
      {"cr", "CR",   0xFFA855F7u, {{"crLevel", "LVL"}, {"crTune", "TUNE"}}},
      {"rd", "RD",   0xFFA855F7u, {{"rdLevel", "LVL"}, {"rdTune", "TUNE"}}},
  };

  const double colGap = 4.0;
  const double cw = (r.w - (cols.size() - 1) * colGap) / cols.size();
  for (size_t i = 0; i < cols.size(); ++i) {
    const auto& c = cols[i];
    const RectF cr{r.x + i * (cw + colGap), r.y, cw, topH};
    drawSectionCard(ctx, themes_, rt, cr, "", c.col);

    const RectF padR{cr.x + 5.0, cr.y + 6.0, cr.w - 10.0, 24.0};
    if (c.vid[0] != '\0') {
      const std::string chokeVal = model_.getStr("d909", std::string(c.vid) + "Choke", "off");
      const bool hasChoke = (chokeVal != "off" && !chokeVal.empty());
      std::string padLbl = c.title;
      if (hasChoke) {
        std::string cg = chokeVal;
        for (char& ch : cg) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        padLbl += "·" + cg;
      }
      const std::string hitId = "909.pad." + std::string(c.vid);
      const bool hov = isHovered(hitId);
      const bool isForgebitDrum = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
      if (isForgebitDrum) {
        const EnamelRamp pe = makeIndustrialEnamelRamp(hasChoke ? 0xFF38BDF8u : c.col);
        const bool isSelLane = (!drumEditAccent("d909") && drumEditVoice("d909") == c.vid);
        drawHardpixelRectBevel(ctx, padR.x, padR.y, padR.w, padR.h,
                               isSelLane ? pe.dark : (hov ? 0xFF2D343Fu : 0xFF1A1F26u),
                               hov || isSelLane ? pe.hi : 0xFF4B5360u, 0xFF0C0E12u,
                               hasChoke ? 0xFF38BDF8u : (hov || isSelLane ? pe.base : 0xFF090B0Eu), false);
        ctx.set_fill_style(col(pe.base));
        ctx.fill_rect(snapPx(padR.x) + 2.0, snapPx(padR.y) + 2.0, std::max(2.0, snapPx(padR.w) - 4.0), 2.0);
      } else {
        ctx.set_fill_style(col(hasChoke ? ThemeEngine::withAlpha(0xFF38BDF8u, 44) : (hov ? 0xFF222836u : 0xFF141822u)));
        ctx.fill_round_rect(padR.x, padR.y, padR.w, padR.h, 4.0);
        ctx.set_stroke_style(col(hasChoke ? 0xFF38BDF8u : ThemeEngine::withAlpha(c.col, hov ? 240 : 170)));
        ctx.set_stroke_width(hasChoke ? 1.4 : 1.0);
        ctx.stroke_round_rect(padR.x + 0.5, padR.y + 0.5, padR.w - 1.0, padR.h - 1.0, 4.0);
      }
      drawText(ctx, themes_.makeMonoFont(hasChoke ? 7.8f : 9.0f, true), padLbl, padR.cx(), padR.cy() + (isForgebitDrum ? 1.0 : 0.0), padR.w - 4.0,
               hasChoke ? 0xFF38BDF8u : c.col, TextAlign::Center);
      registerCustomHit(padR, hitId,
                        std::string("909 ") + c.title + (hasChoke ? (" · Choke " + chokeVal) : ""),
                        tr("LMB: trigger & select lane · RMB: Choke Group (OFF / G1–G4)", "LPM: uderz i wybierz ścieżkę · PPM: Grupa Choke (OFF / G1–G4)"),
                        [this, vid = std::string(c.vid), title = std::string(c.title), chokeVal, padR](double, double, int btn, Modifiers) {
                          if (btn == 1) {
                            std::vector<DropdownOption> opts = {
                                {"", "909 " + title + " · CHOKE GROUP", "", true},
                                {"off", tr("OFF (Independent)", "OFF (Niezależny)"), "", false},
                                {"g1", "Group G1", tr("Cuts other G1 voices (4 ms fade)", "Ucina inne głosy G1 (4 ms fade)"), false},
                                {"g2", "Group G2", tr("Cuts other G2 voices (4 ms fade)", "Ucina inne głosy G2 (4 ms fade)"), false},
                                {"g3", "Group G3", tr("Cuts other G3 voices (4 ms fade)", "Ucina inne głosy G3 (4 ms fade)"), false},
                                {"g4", "Group G4", tr("Cuts other G4 voices (4 ms fade)", "Ucina inne głosy G4 (4 ms fade)"), false},
                            };
                            openDropdown(padR, opts, chokeVal, [this, vid](const std::string& pick) {
                              if (!pick.empty()) model_.setInstrumentParam("d909", vid + "Choke", Dsp::ParamVal::fromString(pick));
                            });
                            return;
                          }
                          if (btn != 0) return;
                          drumEditAccent("d909") = false;
                          drumEditVoice("d909") = vid;
                          model_.triggerDrumPad("d909", vid, 1.0);
                        });
    } else {
      drawText(ctx, themes_.makeMonoFont(9.5f, true), c.title, padR.cx(), padR.cy(), padR.w, c.col, TextAlign::Center);
    }

    const double kh = std::min(96.0, (cr.h - 42.0) / 4.0);
    double ky = cr.y + 36.0;
    for (const auto& [pkey, plbl] : c.knobs) {
      drawAndRegisterKnob(ctx, rt, {cr.x + 3.0, ky, cr.w - 6.0, kh}, id + "." + pkey, plbl, "", false, c.col);
      ky += kh + 2.0;
    }
  }

  const std::vector<DrumVoiceUi> voices = {
      {"bd", "BD", 0xFFFF6B35u}, {"sd", "SD", 0xFFF59E0Bu}, {"lt", "LT", 0xFF38BDF8u},
      {"mt", "MT", 0xFF38BDF8u}, {"ht", "HT", 0xFF38BDF8u}, {"rs", "RS", 0xFF94A3B8u},
      {"cp", "CP", 0xFF94A3B8u}, {"ch", "CH", 0xFF2EC4B6u}, {"oh", "OH", 0xFF2EC4B6u},
      {"cr", "CR", 0xFFA855F7u}, {"rd", "RD", 0xFFA855F7u},
  };
  renderDrumSequencerBar(*this, ctx, rt, {r.x, r.y + topH + gap, r.w, seqH}, id, voices, "shuffle", false);
}

// ============================================================================
// 9. LeanDrum LM-V / LM-V1 (Authentic Hardware Mixer + Tuning Bar + 16-Step Seq)
// ============================================================================

void UiApp::renderLeanDrumPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "leandrum";
  const uint32_t leanCyan = 0xFF56CFE1u;
  const double gap = rt.panelGap;
  const double topBarH = 104.0;
  const double seqH = 88.0;
  const double mixH = r.h - topBarH - seqH - 2.0 * gap;

  // TOP BAR: Authentic Hardware Tuning (Bass, Snare, Tom, Conga) + HiHat Decay + Master
  const RectF cTop{r.x, r.y, r.w, topBarH};
  drawSectionWithTip(ctx, rt, cTop, "TUNING · HI-HAT DECAY · MASTER",
                     tr("AM6070 8-bit μ-Law variable-clock ZOH DAC & CEM3320 4-pole resonant VCF", "Przetwornik DAC 8-bit μ-Law AM6070 o zmiennym zegarze ZOH i 4-biegunowy filtr CEM3320"), leanCyan);
  {
    const RectF in = cTop.inset(10.0, 22.0);
    const double kw = in.w / 6.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw, in.h}, id + ".tuneBass", "BASS TUNE", tr("Kick EPROM clock rate", "Zegar EPROM stopy"), true, leanCyan);
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y, kw, in.h}, id + ".tuneSnare", "SNARE TUNE", tr("Snare EPROM clock rate", "Zegar EPROM werbla"), true, leanCyan);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw, in.y, kw, in.h}, id + ".tuneTom", "TOM TUNE", tr("Toms EPROM clock rate", "Zegar EPROM tomów"), true, leanCyan);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * kw, in.y, kw, in.h}, id + ".tuneConga", "CONGA TUNE", tr("Conga EPROM clock rate", "Zegar EPROM cong"), true, leanCyan);
    drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * kw, in.y, kw, in.h}, id + ".hiHatDecay", "OH DECAY", tr("Natural open hi-hat decay (choked by CH)", "Naturalny decay otwartego hi-hatu (choke przez CH)"), false, 0xFFF59E0Bu);
    drawAndRegisterKnob(ctx, rt, {in.x + 5.0 * kw, in.y, kw, in.h}, id + ".masterVol", "MASTER", tr("Master output level", "Poziom wyjściowy"), false, leanCyan);
  }

  // MIDDLE DECK: 15 Authentic LeanDrum Hardware Mixer Channels (PAN + Matte Block LEVEL + HIT Pad w/ RMB Choke)
  const std::vector<DrumVoiceUi> voices = {
      {"bd", "BD", 0xFF56CFE1u}, {"sd", "SD", 0xFF56CFE1u}, {"ss", "SS", 0xFF56CFE1u},
      {"ch", "CH", 0xFFF59E0Bu}, {"oh", "OH", 0xFFF59E0Bu}, {"lt", "LT", 0xFF38BDF8u},
      {"mt", "MT", 0xFF38BDF8u}, {"ht", "HT", 0xFF38BDF8u}, {"cr", "CR", 0xFFA855F7u},
      {"rd", "RD", 0xFFA855F7u}, {"cb", "CB", 0xFF22C55Eu}, {"cp", "CP", 0xFF22C55Eu},
      {"cab", "CAB", 0xFF94A3B8u}, {"tam", "TAM", 0xFF94A3B8u}, {"cga", "CGA", 0xFFFB8500u},
  };
  const double mixY = r.y + topBarH + gap;
  const double colGap = 3.0;
  const double cw = (r.w - (voices.size() - 1) * colGap) / voices.size();
  auto fmtPct = [](double v) { return std::to_string(static_cast<int>(std::llround(v * 100.0))) + "%"; };
  for (size_t i = 0; i < voices.size(); ++i) {
    const auto& v = voices[i];
    const RectF cr{r.x + i * (cw + colGap), mixY, cw, mixH};
    drawSectionCard(ctx, themes_, rt, cr, "", v.color);

    drawAndRegisterKnob(ctx, rt, {cr.x + 2.0, cr.y + 6.0, cr.w - 4.0, 68.0}, id + ".pan_" + v.id, "PAN",
                        std::string(tr("Pan: ", "Panorama ")) + v.label, true, v.color);
    drawAndRegisterFader(ctx, rt, {cr.x + 4.0, cr.y + 78.0, cr.w - 8.0, mixH - 114.0}, id + ".lvl_" + v.id, "LVL",
                         std::string(tr("Level: ", "Poziom ")) + v.label, true, v.color, fmtPct);
    const RectF padR{cr.x + 4.0, cr.bottom() - 28.0, cr.w - 8.0, 22.0};
    const std::string chokeVal = model_.getStr("leandrum", v.id + "Choke", "off");
    const bool hasChoke = (chokeVal != "off" && !chokeVal.empty());
    std::string padLbl = v.label;
    if (hasChoke) {
      std::string cg = chokeVal;
      for (char& ch : cg) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
      padLbl += "·" + cg;
    }
    const std::string hitId = "LeanDrum.pad." + v.id;
    const bool hov = isHovered(hitId);
    const bool isForgebitDrum = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
    if (isForgebitDrum) {
      const EnamelRamp pe = makeIndustrialEnamelRamp(hasChoke ? 0xFF38BDF8u : v.color);
      const bool isSelLane = (!drumEditAccent("leandrum") && drumEditVoice("leandrum") == v.id);
      drawHardpixelRectBevel(ctx, padR.x, padR.y, padR.w, padR.h,
                             isSelLane ? pe.dark : (hov ? 0xFF2D343Fu : 0xFF1A1F26u),
                             hov || isSelLane ? pe.hi : 0xFF4B5360u, 0xFF0C0E12u,
                             hasChoke ? 0xFF38BDF8u : (hov || isSelLane ? pe.base : 0xFF090B0Eu), false);
      ctx.set_fill_style(col(pe.base));
      ctx.fill_rect(snapPx(padR.x) + 2.0, snapPx(padR.y) + 2.0, std::max(2.0, snapPx(padR.w) - 4.0), 2.0);
    } else {
      ctx.set_fill_style(col(hasChoke ? ThemeEngine::withAlpha(0xFF38BDF8u, 44) : (hov ? 0xFF222836u : 0xFF141822u)));
      ctx.fill_round_rect(padR.x, padR.y, padR.w, padR.h, 4.0);
      ctx.set_stroke_style(col(hasChoke ? 0xFF38BDF8u : ThemeEngine::withAlpha(v.color, hov ? 240 : 170)));
      ctx.set_stroke_width(hasChoke ? 1.4 : 1.0);
      ctx.stroke_round_rect(padR.x + 0.5, padR.y + 0.5, padR.w - 1.0, padR.h - 1.0, 4.0);
    }
    drawText(ctx, themes_.makeMonoFont(hasChoke ? 7.2f : 8.2f, true), padLbl, padR.cx(), padR.cy() + (isForgebitDrum ? 1.0 : 0.0), padR.w - 3.0,
             hasChoke ? 0xFF38BDF8u : v.color, TextAlign::Center);
    registerCustomHit(padR, hitId,
                      std::string("LeanDrum ") + v.label + (hasChoke ? (" · Choke " + chokeVal) : ""),
                      tr("LMB: trigger & select lane · RMB: Choke Group (OFF / G1–G4)", "LPM: uderz i wybierz ścieżkę · PPM: Grupa Choke (OFF / G1–G4)"),
                      [this, vid = v.id, lbl = v.label, chokeVal, padR](double, double, int btn, Modifiers) {
                        if (btn == 1) {
                          std::vector<DropdownOption> opts = {
                              {"", "LM-V " + lbl + " · CHOKE GROUP", "", true},
                              {"off", tr("OFF (Independent)", "OFF (Niezależny)"), "", false},
                              {"g1", "Group G1", tr("Cuts other G1 voices (4 ms fade)", "Ucina inne głosy G1 (4 ms fade)"), false},
                              {"g2", "Group G2", tr("Cuts other G2 voices (4 ms fade)", "Ucina inne głosy G2 (4 ms fade)"), false},
                              {"g3", "Group G3", tr("Cuts other G3 voices (4 ms fade)", "Ucina inne głosy G3 (4 ms fade)"), false},
                              {"g4", "Group G4", tr("Cuts other G4 voices (4 ms fade)", "Ucina inne głosy G4 (4 ms fade)"), false},
                          };
                          openDropdown(padR, opts, chokeVal, [this, vid](const std::string& pick) {
                            if (!pick.empty()) model_.setInstrumentParam("leandrum", vid + "Choke", Dsp::ParamVal::fromString(pick));
                          });
                          return;
                        }
                        if (btn != 0) return;
                        drumEditAccent("leandrum") = false;
                        drumEditVoice("leandrum") = vid;
                        model_.triggerDrumPad("leandrum", vid, 1.0);
                      });
  }

  renderDrumSequencerBar(*this, ctx, rt, {r.x, mixY + mixH + gap, r.w, seqH}, id, voices, "shuffle", false);
}

// ============================================================================
// 10. Lemons VDS-V (Up to 16 Adaptive Pads + 1:1 MIDI Learn + EXTENDED Deck)
// ============================================================================

void UiApp::renderVdsVPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "vdsv";
  const double gap = rt.panelGap;
  const double seqH = 88.0;
  const double topH = r.h - seqH - gap;

  const auto pads = model_.vdsvActivePads();
  std::vector<DrumVoiceUi> voices;
  voices.reserve(pads.size());
  for (const auto& p : pads) {
    voices.push_back(DrumVoiceUi{p.id, p.name, p.color});
  }

  std::string& selVoice = drumEditVoice(id);
  const StudioModel::VdsVPadUiInfo* selPad = &pads[0];
  bool foundSel = false;
  for (const auto& p : pads) {
    if (p.id == selVoice) { selPad = &p; foundSel = true; break; }
  }
  if (!foundSel) {
    selVoice = pads[0].id;
    selPad = &pads[0];
  }

  // If user opened full-width EXTENDED Deck, render it cleanly above the 16-step sequencer!
  if (vdsvExtendedView_) {
    renderVdsVExtendedDeck(ctx, rt, {r.x, r.y, r.w, topH});
    renderDrumSequencerBar(*this, ctx, rt, {r.x, r.y + topH + gap, r.w, seqH}, id, voices, "shuffle", false);
    return;
  }

  const double wPads = (r.w - gap) * 0.44;
  const double wEdit = r.w - gap - wPads;
  const RectF cPads{r.x, r.y, wPads, topH};
  const RectF cEdit{cPads.right() + gap, r.y, wEdit, topH};

  auto openAddPadMenu = [this, selId = selPad->id, selName = selPad->name](const RectF& anchor) {
    std::vector<DropdownOption> opts = {
        {"", tr("ADD / CLONE PAD (MAX 16)", "DODAJ / KLONUJ PAD (MAX 16)"), "", true},
        {"clone", std::string(tr("Clone: ", "Klonuj: ")) + selName, tr("Copies Basic + EXTENDED parameters", "Kopiuje parametry bazowe + EXTENDED"), false},
        {"", tr("DRUM & CYMBAL TEMPLATES (EXTENDED)", "SZABLONY PERKUSJI & TALERZY (EXTENDED)"), "", true},
        {"oh", "Open Hi-Hat", "Choke Group G1 · HI-HAT", false},
        {"ride", "Ride Cymbal", "Modal Bronze + Cymbal Bell", false},
        {"crash", "Crash Cymbal", "Natural Bloom + Shimmer + Wide", false},
        {"china", "China Cymbal", "Oriental Conical China + Wash", false},
        {"splash", "Splash Cymbal", "Fast Bright Accent Bronze", false},
        {"clap", "Multi-Clap", "4-burst Studio Clap + Wide", false},
        {"rim", "Rim Crack", "FM + High-Q Rim Exciter", false},
        {"snare", "Snare 2 (Wire)", "Bessel Head + Snare Wire Comb", false},
        {"kick", "Sub Kick", "Sub -1 Oct + Felt Beater + Snap", false},
        {"tom", "Floor Tom", "Low Bessel Tom + Sub Weight", false},
    };
    openDropdown(anchor, opts, "", [this, selId](const std::string& pick) {
      std::string newId;
      if (pick == "clone") newId = model_.addVdsVPadClone(selId);
      else if (!pick.empty()) newId = model_.addVdsVPadFromTemplate(pick);
      if (!newId.empty()) {
        drumEditAccent("vdsv") = false;
        drumEditVoice("vdsv") = newId;
        model_.triggerDrumPad("vdsv", newId, 1.0);
        dirty_ = true;
      }
    });
  };

  auto openPadContextMenu = [this, nPads = pads.size()](const RectF& anchor, const StudioModel::VdsVPadUiInfo& pad) {
    const bool canRemove = (pad.id.size() >= 2 && pad.id[0] == 'p');
    std::vector<DropdownOption> opts = {
        {"", "PAD: " + pad.name + " · MIDI " + midiNoteToLabel(pad.midiNote), "", true},
        {"midi_learn", tr("MIDI Learn (assign key)", "MIDI Learn (przypisz klawisz)"), tr("Press any MIDI key", "Naciśnij dowolny klawisz MIDI"), false},
        {"midi_down", tr("MIDI Note −1 semitone", "MIDI Nuta −1 półton"), midiNoteToLabel(std::max(0, pad.midiNote - 1)), false},
        {"midi_up", tr("MIDI Note +1 semitone", "MIDI Nuta +1 półton"), midiNoteToLabel(std::min(127, pad.midiNote + 1)), false},
        {"toggle_ext", pad.extOn ? tr("Disable EXTENDED (Classic Bypass)", "Wyłącz EXTENDED (1981 Bypass)") : tr("Enable EXTENDED", "Włącz EXTENDED"), "", false},
        {"open_ext", tr("Open EXTENDED panel", "Otwórz panel EXTENDED"), tr("Full 6-block sound editor", "Pełna edycja 6 bloków"), false},
        {"toggle_card", pad.isMetal ? tr("Switch card: CYMBAL -> DRUM", "Zmień kartę: CYMBAL -> DRUM") : tr("Switch card: DRUM -> CYMBAL", "Zmień kartę: DRUM -> CYMBAL"), "", false},
        {"", tr("CHOKE GROUP (4 MS FADE)", "GRUPA CHOKE (4 MS FADE)"), "", true},
        {"choke:off", std::string(pad.choke == "off" ? "● " : "") + "Choke: OFF", "", false},
        {"choke:g1", std::string(pad.choke == "g1" ? "● " : "") + "Choke: G1", "", false},
        {"choke:g2", std::string(pad.choke == "g2" ? "● " : "") + "Choke: G2", "", false},
        {"choke:g3", std::string(pad.choke == "g3" ? "● " : "") + "Choke: G3", "", false},
        {"choke:g4", std::string(pad.choke == "g4" ? "● " : "") + "Choke: G4", "", false},
    };
    if (nPads < 16) {
      opts.push_back({"clone", tr("Duplicate this pad (+)", "Duplikuj ten pad (+)"), "", false});
    }
    opts.push_back({"", tr("QUICK RENAME", "SZYBKA NAZWA"), "", true});
    for (const char* nm : {"KICK", "SNARE", "TOM", "CLAP", "RIM", "CH", "OH", "CRASH", "RIDE", "CHINA", "SPLASH", "PERC"}) {
      opts.push_back({std::string("rename:") + nm, nm, "", false});
    }
    opts.push_back({"reset_ext", tr("Reset EXTENDED parameters", "Resetuj parametry EXTENDED"), "", false});
    if (canRemove) {
      opts.push_back({"remove", tr("Remove pad", "Usuń pad"), tr("Frees pad slot and MIDI note", "Zwalnia slot i nutę MIDI"), false});
    }
    openDropdown(anchor, opts, "", [this, pad](const std::string& pick) {
      if (pick == "midi_learn") {
        armVdsVMidiLearn(pad.id);
      } else if (pick == "midi_down") {
        model_.setVdsVPadMidiNote(pad.id, std::max(0, pad.midiNote - 1));
      } else if (pick == "midi_up") {
        model_.setVdsVPadMidiNote(pad.id, std::min(127, pad.midiNote + 1));
      } else if (pick == "toggle_ext") {
        model_.setInstrumentParam("vdsv", pad.id + "ExtOn", Dsp::ParamVal::fromBool(!pad.extOn));
      } else if (pick == "open_ext") {
        drumEditVoice("vdsv") = pad.id;
        vdsvExtendedView_ = true;
        dirty_ = true;
      } else if (pick == "toggle_card") {
        bool nextM = !pad.isMetal;
        model_.setVdsVPadMeta(pad.id, nullptr, nullptr, &nextM);
      } else if (pick.rfind("choke:", 0) == 0) {
        model_.setInstrumentParam("vdsv", pad.id + "ExtChoke", Dsp::ParamVal::fromString(pick.substr(6)));
      } else if (pick == "clone") {
        std::string nid = model_.addVdsVPadClone(pad.id);
        if (!nid.empty()) {
          drumEditVoice("vdsv") = nid;
          model_.triggerDrumPad("vdsv", nid, 1.0);
        }
      } else if (pick.rfind("rename:", 0) == 0) {
        std::string nm = pick.substr(7);
        model_.setVdsVPadMeta(pad.id, &nm, nullptr, nullptr);
      } else if (pick == "reset_ext") {
        model_.resetVdsVPadExtended(pad.id);
      } else if (pick == "remove") {
        if (model_.removeVdsVPad(pad.id)) {
          drumEditVoice("vdsv") = "bd";
        }
      }
      dirty_ = true;
    });
  };

  // LEFT: Adaptive Lemons Pads (1–7 Large Hex -> 8–12 Compact Hex 3x4 -> 13–16 Crisp 4x4 Octagons)
  const std::string padsHeader = "HEX PADS · " + std::to_string(pads.size()) + std::string(tr("/16 (DRAG: REORDER · RMB: OPT)", "/16 (PRZECIĄGNIJ · PPM: OPCJE)"));
  drawSectionCard(ctx, themes_, rt, cPads, padsHeader, 0xFFFFBE0Bu);
  {
    // [+ ADD] button in top-right of pad card header
    const RectF addBtn{cPads.right() - 62.0, cPads.y + 4.0, 56.0, 17.0};
    const bool canAdd = (pads.size() < 16);
    drawAndRegisterActionButton(ctx, rt, addBtn, "vdsv.pad.add", canAdd ? "+ PAD" : "16/16", false,
                                canAdd ? 0xFF22C55Eu : 0xFF64748Bu,
                                canAdd ? tr("Add / clone pad (max 16)", "Dodaj / klonuj pad (max 16)") : tr("16-pad limit reached", "Osiągnięto limit 16 padów"),
                                tr("Clones active pad or creates from template (Ride, Crash, China, Open HH...)", "Klonuje aktywny pad lub tworzy z szablonu (Ride, Crash, China, Open HH...)"),
                                [canAdd, openAddPadMenu, addBtn]() {
                                  if (canAdd) openAddPadMenu(addBtn);
                                }, 7.8f, true);

    const RectF in = cPads.inset(10.0, 26.0);
    const size_t n = pads.size();
    vdsvPadRects_.clear();
    vdsvPadRects_.reserve(n);

    auto drawSinglePad = [&](const StudioModel::VdsVPadUiInfo& pad, double cx, double cy,
                             double radX, double radY, bool octagonBox) {
      const bool sel = (pad.id == selVoice);
      const bool learning = (vdsvMidiLearnPad_ == pad.id);
      const bool isDragSrc = (vdsvDragMoved_ && vdsvDragPadId_ == pad.id);
      const bool isDropTarget = (vdsvDragMoved_ && vdsvDragHoverPadId_ == pad.id && vdsvDragPadId_ != pad.id);
      const std::string hitId = "vdsv.hex." + pad.id;
      const bool hov = isHovered(hitId);

      BLPath shape;
      if (!octagonBox) {
        const double rad = std::min(radX, radY);
        for (int k = 0; k < 6; ++k) {
          const double a = (k * 60.0 - 30.0) * 3.14159265358979 / 180.0;
          const double hx = cx + std::cos(a) * rad;
          const double hy = cy + std::sin(a) * rad;
          if (k == 0) shape.move_to(hx, hy);
          else shape.line_to(hx, hy);
        }
        shape.close();
      } else {
        // Chamfered Lemons-style octagon pad for dense 13–16 pad kits
        const double hw = radX * 0.94;
        const double hh = radY * 0.92;
        const double ch = std::min(hw, hh) * 0.28;
        shape.move_to(cx - hw + ch, cy - hh);
        shape.line_to(cx + hw - ch, cy - hh);
        shape.line_to(cx + hw, cy - hh + ch);
        shape.line_to(cx + hw, cy + hh - ch);
        shape.line_to(cx + hw - ch, cy + hh);
        shape.line_to(cx - hw + ch, cy + hh);
        shape.line_to(cx - hw, cy + hh - ch);
        shape.line_to(cx - hw, cy - hh + ch);
        shape.close();
      }

      const uint32_t strokeCol = isDropTarget ? 0xFF38BDF8u
                                              : (learning ? 0xFFF59E0Bu
                                                          : (isDragSrc ? ThemeEngine::withAlpha(pad.color, 120)
                                                                       : (sel ? pad.color : (hov ? ThemeEngine::brighten(pad.color, 1.15f)
                                                                                                 : ThemeEngine::withAlpha(pad.color, 150)))));
      const uint32_t fillCol = isDropTarget ? 0x4438BDF8u
                                            : (learning ? 0x55F59E0Bu
                                                        : (isDragSrc ? 0xFF0E121Au
                                                                     : (sel ? ThemeEngine::withAlpha(pad.color, 65)
                                                                            : (hov ? 0xFF222836u : 0xFF141822u))));
      const bool isBiosPad = (rt.pbrFinish == PbrFinish::BiosPixelGrid || rt.panelStyle == PanelStyle::PixelBios);
      const bool isForgebitPad = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);
      const bool isCryoPad = (rt.pbrFinish == PbrFinish::CryoGlassLab);

      if (rt.padImage) {
        const double padSize = std::min(radX, radY) * 1.92;
        ctx.blit_image(BLRect(cx - padSize * 0.5, cy - padSize * 0.5, padSize, padSize), *rt.padImage);
        if (sel || hov || learning || isDropTarget) {
          ctx.set_fill_style(col(ThemeEngine::withAlpha(strokeCol, sel ? 58 : 34)));
          ctx.fill_path(shape);
        }
        ctx.set_stroke_style(col(strokeCol));
        ctx.set_stroke_width((sel || learning || isDropTarget) ? 2.4 : 1.3);
        ctx.stroke_path(shape);
      } else if (isForgebitPad) {
        // FORGEBIT HARDPIXEL PAD: Crisp 1:1 native-pixel forged steel pad (ZERO stretched/blurred dithering!)
        const EnamelRamp enamel = makeIndustrialEnamelRamp(strokeCol);
        const double pw = std::floor(radX * 1.88);
        const double ph = std::floor(radY * 1.76);
        const double px0 = snapPx(cx - pw * 0.5);
        const double py0 = snapPx(cy - ph * 0.5);
        if (!sel) {
          ctx.set_fill_style(col(0xBB050709u));
          ctx.fill_rect(px0 + 2.0, py0 + 3.0, pw, ph);
        }
        const double dy = sel ? 1.0 : 0.0;
        const uint32_t bodyCol = sel ? 0xFF2B333Du : (hov ? 0xFF2D3540u : 0xFF21262Eu);
        const uint32_t tlCol = sel ? 0xFF14181Eu : (hov ? 0xFF7A8696u : 0xFF56606Du);
        const uint32_t brCol = sel ? 0xFF56606Eu : 0xFF101318u;
        drawHardpixelRectBevel(ctx, px0, py0 + dy, pw, ph, bodyCol, tlCol, brCol,
                               sel || learning || isDropTarget ? enamel.led : 0xFF090B0Eu, true);
        // 1:1 tiled forged steel micro-texture + recessed inner rubberized tread frame (100% razor-sharp!)
        if (pw >= 24.0 && ph >= 24.0) {
          ctx.save();
          ctx.clip_to_rect(BLRect(px0 + 3.0, py0 + dy + 3.0, pw - 6.0, ph - 6.0));
          ctx.set_global_alpha(0.30);
          BLPattern platePat(themes_.hardpixelSprites().forgedSteelTile(), BL_EXTEND_MODE_REPEAT);
          ctx.set_fill_style(platePat);
          ctx.fill_rect(px0 + 3.0, py0 + dy + 3.0, pw - 6.0, ph - 6.0);
          ctx.restore();
          // Recessed inner perimeter groove
          drawHardpixelRectBevel(ctx, px0 + 4.0, py0 + dy + 7.0, pw - 8.0, ph - 11.0,
                                 0x00000000u, 0xFF11151Au, 0xFF3E4652u, 0xFF15191Fu, false);
          // Crisp 1:1 industrial knurled tread dots (4px pitch, zero anti-aliasing!)
          ctx.set_fill_style(col(0xFF15191Fu));
          for (double ty = py0 + dy + 11.0; ty < py0 + dy + ph - 8.0; ty += 4.0) {
            for (double tx = px0 + 8.0; tx < px0 + pw - 8.0; tx += 4.0) {
              ctx.fill_rect(tx, ty, 1.0, 1.0);
            }
          }
        }
        // Enamel color band along top rim of pad
        ctx.set_fill_style(col(sel ? enamel.led : enamel.base));
        ctx.fill_rect(px0 + 4.0, py0 + dy + 3.0, std::max(4.0, pw - 8.0), 3.0);
      } else if (isBiosPad) {
        // BIOS / PIXEL-GRID: 100% stepped 2x2 pixel-art hexagon / octagon pad (ZERO vector smoothing!)
        constexpr double px = 2.0;
        const double scx = std::floor(cx / px) * px;
        const double scy = std::floor(cy / px) * px;
        const double rPix = std::floor(std::min(radX, radY) / px) * px;
        const double hw = octagonBox ? (std::floor((radX * 0.94) / px) * px) : rPix;
        const double hh = octagonBox ? (std::floor((radY * 0.92) / px) * px) : rPix;
        const uint32_t biosFill = sel ? ThemeEngine::blendColor(0xFF0E131Du, pad.color, 0.30f)
                                      : (hov ? 0xFF1A2436u : 0xFF0E131Du);
        const uint32_t biosRim = sel ? pad.color : (hov ? ThemeEngine::brighten(pad.color, 1.1f) : rt.colors.border);

        auto halfWidthAtY = [&](double dy) -> double {
          const double ay = std::abs(dy);
          if (ay > hh) return -1.0;
          if (!octagonBox) {
            // Pointy-top hexagon scanline half-width
            const double flatH = hh * 0.50;
            const double maxW = hh * 0.866;
            if (ay <= flatH) return std::floor(maxW / px) * px;
            const double t = (ay - flatH) / std::max(1.0, hh - flatH);
            return std::floor((maxW * (1.0 - t)) / px) * px;
          } else {
            const double ch = std::min(hw, hh) * 0.30;
            if (ay <= hh - ch) return hw;
            const double t = (ay - (hh - ch)) / std::max(1.0, ch);
            return std::floor((hw - ch * t) / px) * px;
          }
        };

        // Pass 1: Hard black drop shadow (+2px, +2px)
        ctx.set_fill_style(col(0xFF000000u));
        for (double dy = -hh; dy <= hh; dy += px) {
          const double w = halfWidthAtY(dy);
          if (w >= 0.0) ctx.fill_rect(scx - w + px, scy + dy + px, std::max(px, w * 2.0 + px), px);
        }
        // Pass 2: Solid stepped pixel fill + crisp 2px stepped border
        for (double dy = -hh; dy <= hh; dy += px) {
          const double w = halfWidthAtY(dy);
          if (w < 0.0) continue;
          const bool isTopOrBot = (halfWidthAtY(dy - px) < 0.0 || halfWidthAtY(dy + px) < 0.0);
          if (isTopOrBot) {
            ctx.set_fill_style(col(biosRim));
            ctx.fill_rect(scx - w, scy + dy, std::max(px, w * 2.0 + px), px);
          } else {
            ctx.set_fill_style(col(biosFill));
            ctx.fill_rect(scx - w, scy + dy, std::max(px, w * 2.0 + px), px);
            ctx.set_fill_style(col(biosRim));
            ctx.fill_rect(scx - w, scy + dy, px, px);
            ctx.fill_rect(scx + w, scy + dy, px, px);
          }
        }
      } else if (isCryoPad) {
        // CRYO GLASS LAB: Frosted sapphire-ice 3D crystal hex pad with Fresnel bevel & frosted substrate!
        ctx.set_fill_style(col(0x7002060Cu));
        ctx.save();
        ctx.translate(0.0, 2.2);
        ctx.fill_path(shape);
        ctx.restore();

        BLGradient pg(BLLinearGradientValues(cx, cy - radY, cx, cy + radY));
        if (sel) {
          pg.add_stop(0.00, col(ThemeEngine::blendColor(0xFF1A3A58u, pad.color, 0.34f)));
          pg.add_stop(0.55, col(ThemeEngine::blendColor(0xFF10253Cu, pad.color, 0.24f)));
          pg.add_stop(1.00, col(ThemeEngine::blendColor(0xFF081424u, pad.color, 0.16f)));
        } else {
          pg.add_stop(0.00, col(hov ? 0xFF18314Au : 0xFF112336u));
          pg.add_stop(0.55, col(hov ? 0xFF102236u : 0xFF0C1828u));
          pg.add_stop(1.00, col(0xFF07101Cu));
        }
        ctx.set_fill_style(pg);
        ctx.fill_path(shape);

        // Inner frosted crystal bevel ring
        ctx.save();
        ctx.translate(cx, cy);
        ctx.scale(0.84, 0.84);
        ctx.translate(-cx, -cy);
        ctx.set_stroke_style(col(sel ? 0x66C8F8FFu : 0x267DF9FFu));
        ctx.set_stroke_width(1.1);
        ctx.stroke_path(shape);
        ctx.restore();

        // Outer Fresnel ice refraction rim
        if (sel || learning || isDropTarget) {
          ctx.save();
          ctx.set_comp_op(BL_COMP_OP_PLUS);
          ctx.set_stroke_style(col(ThemeEngine::withAlpha(strokeCol, 115)));
          ctx.set_stroke_width(3.6);
          ctx.stroke_path(shape);
          ctx.restore();
        }
        ctx.set_stroke_style(col(sel ? ThemeEngine::blendColor(strokeCol, 0xFF7DF9FFu, 0.45f)
                                     : (hov ? 0xFF56B4E0u : 0xFF264D73u)));
        ctx.set_stroke_width((sel || learning || isDropTarget) ? 2.0 : 1.35);
        ctx.stroke_path(shape);
      } else {
        ctx.set_fill_style(col(fillCol));
        ctx.fill_path(shape);
        ctx.set_stroke_style(col(strokeCol));
        ctx.set_stroke_width((sel || learning || isDropTarget) ? 2.4 : 1.5);
        ctx.stroke_path(shape);
      }

      // EXT active indicator dot at top of pad
      if (pad.extOn) {
        ctx.set_fill_style(col(0xFF38BDF8u));
        if (isBiosPad) {
          ctx.fill_rect(std::floor((cx - 2.0) * 0.5) * 2.0, std::floor((cy - radY * (octagonBox ? 0.64 : 0.56) - 2.0) * 0.5) * 2.0, 4.0, 4.0);
        } else {
          ctx.fill_circle(cx, cy - radY * (octagonBox ? 0.64 : 0.56), 2.8);
        }
      }

      // Pad label
      const float lblSz = (n <= 7) ? 9.4f : (n <= 12 ? 8.2f : 7.8f);
      drawText(ctx, themes_.makeMonoFont(lblSz, true), pad.name, cx, cy - 4.0, radX * 1.55,
               sel ? 0xFFFFFFFFu : pad.color, TextAlign::Center);

      // 1:1 MIDI Note pill + optional choke group
      std::string subTxt = learning ? "LEARN..." : midiNoteToLabel(pad.midiNote);
      if (!learning && pad.choke != "off") {
        std::string cg = pad.choke;
        for (char& c : cg) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        subTxt += "·" + cg;
      }
      drawText(ctx, themes_.makeMonoFont(n <= 7 ? 7.6f : 6.8f, learning), subTxt,
               cx, cy + (octagonBox ? 14.0 : radY * 0.34), radX * 1.5,
               learning ? 0xFFFBBF24u : ThemeEngine::withAlpha(rt.colors.dim, 220), TextAlign::Center);

      const RectF hitR{cx - radX * 0.88, cy - radY * 0.88, radX * 1.76, radY * 1.76};
      vdsvPadRects_.push_back({pad.id, hitR});
      registerCustomHit(hitR, hitId,
                        pad.name + " (MIDI " + midiNoteToLabel(pad.midiNote) + (pad.extOn ? " · EXTENDED" : " · 1981") + ")",
                        tr("LMB: hit & edit · Drag: reorder pads (keeps MIDI note) · RMB: Choke, MIDI Learn, options",
                           "LPM: uderz i edytuj · Przeciągnij: zamień miejsca (zachowuje nutę MIDI) · PPM: Choke, MIDI Learn, opcje"),
                        [this, pad, hitR, openPadContextMenu](double mx, double my, int btn, Modifiers) {
                          if (btn == 1) {
                            drumEditAccent("vdsv") = false;
                            drumEditVoice("vdsv") = pad.id;
                            openPadContextMenu(hitR, pad);
                            return;
                          }
                          if (btn != 0) return;
                          drumEditAccent("vdsv") = false;
                          drumEditVoice("vdsv") = pad.id;
                          model_.triggerDrumPad("vdsv", pad.id, 1.0);
                          vdsvDragPadId_ = pad.id;
                          vdsvDragPadName_ = pad.name;
                          vdsvDragHoverPadId_.clear();
                          vdsvDragStartX_ = mx;
                          vdsvDragStartY_ = my;
                          vdsvDragCurX_ = mx;
                          vdsvDragCurY_ = my;
                          vdsvDragMoved_ = false;
                        },
                        [this](double mx, double my) {
                          if (vdsvDragPadId_.empty()) return;
                          vdsvDragCurX_ = mx;
                          vdsvDragCurY_ = my;
                          const double dx = mx - vdsvDragStartX_;
                          const double dy = my - vdsvDragStartY_;
                          if (!vdsvDragMoved_ && (dx * dx + dy * dy) > 81.0) {
                            vdsvDragMoved_ = true;
                          }
                          if (vdsvDragMoved_) {
                            std::string hoverId;
                            for (const auto& [pid, pr] : vdsvPadRects_) {
                              if (pr.contains(mx, my)) { hoverId = pid; break; }
                            }
                            vdsvDragHoverPadId_ = hoverId;
                            dirty_ = true;
                          }
                        },
                        [this]() {
                          if (vdsvDragMoved_ && !vdsvDragPadId_.empty() &&
                              !vdsvDragHoverPadId_.empty() && vdsvDragHoverPadId_ != vdsvDragPadId_) {
                            model_.reorderVdsVPad(vdsvDragPadId_, vdsvDragHoverPadId_);
                          }
                          vdsvDragPadId_.clear();
                          vdsvDragPadName_.clear();
                          vdsvDragHoverPadId_.clear();
                          vdsvDragMoved_ = false;
                          dirty_ = true;
                        });
    };

    if (n <= 7) {
      // Classic 1–7 large Lemons hexagonal layout
      const double rad = std::min(in.w / 8.0, in.h / 4.2);
      struct PadPos { double fx; double fy; };
      static constexpr PadPos layout7[7] = {
          {0.24, 0.29}, {0.50, 0.29}, {0.76, 0.29},
          {0.16, 0.72}, {0.39, 0.72}, {0.61, 0.72}, {0.84, 0.72},
      };
      for (size_t i = 0; i < n; ++i) {
        drawSinglePad(pads[i], in.x + layout7[i].fx * in.w, in.y + layout7[i].fy * in.h, rad, rad, false);
      }
    } else if (n <= 12) {
      // 8–12 compact honeycomb hexagonal grid (3 rows x 4 cols)
      const int cols = 4;
      const int rows = 3;
      const double cellW = in.w / cols;
      const double cellH = in.h / rows;
      const double rad = std::min(cellW * 0.50, cellH * 0.50);
      for (size_t i = 0; i < n; ++i) {
        const int row = static_cast<int>(i) / cols;
        const int colIdx = static_cast<int>(i) % cols;
        const double stagger = (row == 1) ? (cellW * 0.08) : 0.0;
        const double cx = in.x + (colIdx + 0.5) * cellW + stagger - (row == 1 ? cellW * 0.04 : 0.0);
        const double cy = in.y + (row + 0.5) * cellH;
        drawSinglePad(pads[i], cx, cy, rad, rad, false);
      }
    } else {
      // 13–16 dense 4x4 chamfered Lemons octagon pad grid
      const int cols = 4;
      const int rows = 4;
      const double cellW = in.w / cols;
      const double cellH = in.h / rows;
      for (size_t i = 0; i < n; ++i) {
        const int row = static_cast<int>(i) / cols;
        const int colIdx = static_cast<int>(i) % cols;
        const double cx = in.x + (colIdx + 0.5) * cellW;
        const double cy = in.y + (row + 0.5) * cellH;
        drawSinglePad(pads[i], cx, cy, cellW * 0.48, cellH * 0.46, true);
      }
    }

    // Floating drag indicator pill when reordering pads
    if (vdsvDragMoved_ && !vdsvDragPadId_.empty()) {
      const RectF ghost{vdsvDragCurX_ - 46.0, vdsvDragCurY_ - 13.0, 92.0, 24.0};
      ctx.set_fill_style(col(0xDD0F172Au));
      ctx.fill_round_rect(ghost.x, ghost.y, ghost.w, ghost.h, 5.0);
      ctx.set_stroke_style(col(0xFF38BDF8u));
      ctx.set_stroke_width(1.5);
      ctx.stroke_round_rect(ghost.x + 0.5, ghost.y + 0.5, ghost.w - 1.0, ghost.h - 1.0, 5.0);
      drawText(ctx, themes_.makeMonoFont(8.2f, true), "↔ " + vdsvDragPadName_, ghost.cx(), ghost.cy(), ghost.w - 8.0,
               0xFF38BDF8u, TextAlign::Center);
    }
  }

  // RIGHT: Dedicated 8-Knob Lemons Brain Module Editor + EXTENDED controls + MIDI Learn
  const std::string editTitle = "MODULE: " + selPad->name + (selPad->isMetal ? " [METAL]" : " [DRUM]") +
                                " · MIDI " + midiNoteToLabel(selPad->midiNote);
  drawSectionCard(ctx, themes_, rt, cEdit, editTitle, selPad->color);
  {
    // Header toggles: [EXT: ON/OFF] + [EXTENDED DECK ->]
    const bool extOn = selPad->extOn;
    const RectF deckBtn{cEdit.right() - 102.0, cEdit.y + 4.0, 96.0, 17.0};
    const RectF extBtn{deckBtn.x - 84.0, cEdit.y + 4.0, 78.0, 17.0};
    drawAndRegisterActionButton(ctx, rt, extBtn, "vdsv.ext.toggle",
                                extOn ? "EXT: ON" : "EXT: OFF", extOn,
                                extOn ? 0xFF38BDF8u : 0xFF64748Bu,
                                tr("EXTENDED mode for this pad", "Tryb EXTENDED dla tego padu"),
                                tr("OFF = 100% classic hex circuit (bit-exact bypass) · ON = extended engine", "OFF = 100% klasyczny układ hex (bit-exact bypass) · ON = silnik rozszerzony"),
                                [this, pid = selPad->id, extOn]() {
                                  model_.setInstrumentParam("vdsv", pid + "ExtOn", Dsp::ParamVal::fromBool(!extOn));
                                }, 7.6f, true);
    drawAndRegisterActionButton(ctx, rt, deckBtn, "vdsv.ext.open",
                                "EXTENDED >", extOn, 0xFF38BDF8u,
                                tr("Open full EXTENDED panel", "Otwórz pełny panel EXTENDED"),
                                tr("6 editing blocks: Tone/FM, Noise/Wire, Transient, Filter/EQ, Drive/Width, Articulation", "6 bloków edycji: Tone/FM, Noise/Wire, Transient, Filter/EQ, Drive/Width, Articulation"),
                                [this]() {
                                  vdsvExtendedView_ = true;
                                  dirty_ = true;
                                }, 7.8f, true);

    const RectF in = cEdit.inset(10.0, 26.0);
    const std::string p = id + "." + selPad->id;
    const bool isMetal = selPad->isMetal;
    const double cw4 = in.w / 4.0;
    const double kh = std::min(100.0, (in.h - 104.0) * 0.5);
    const double ry1 = in.y + 6.0;
    const double ry2 = ry1 + kh + 6.0;

    drawAndRegisterKnob(ctx, rt, {in.x, ry1, cw4, kh}, p + "Pitch", isMetal ? "555 CLK" : "PITCH", tr("Oscillator / EPROM clock frequency", "Częstotliwość oscylatora / zegara EPROM"), false, selPad->color);
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ry1, cw4, kh}, p + "Bend", "SWEEP", tr("Pitch Bend (down / up)", "Pitch Bend (w dół / w górę)"), true, selPad->color);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ry1, cw4, kh}, p + "Decay", "DECAY", tr("Decay time", "Czas wybrzmienia"), false, selPad->color,
                        [](double v) { return formatMsExp(v, 0.02, 2.6, 2.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ry1, cw4, kh}, p + "Tone", "FILTER", tr("SSM2044 filter cutoff", "Odcięcie filtra SSM2044"), false, selPad->color);

    drawAndRegisterKnob(ctx, rt, {in.x, ry2, cw4, kh}, p + "Balance", isMetal ? "ROM/NSE" : "NOISE MIX", "Proporcja tonu i szumu", false, selPad->color);
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ry2, cw4, kh}, p + "Click", isMetal ? "BELL" : "CLICK", "Impuls ataku (Click / Bell)", false, selPad->color);
    auto fmtPctVds = [](double v) { return std::to_string(static_cast<int>(std::llround(v * 100.0))) + "%"; };
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ry2, cw4, kh}, p + "Level", "LEVEL", tr("Channel level", "Poziom kanału"), false, selPad->color, fmtPctVds);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ry2, cw4, kh}, id + ".pan_" + selPad->id, "PAN", tr("Channel pan", "Panorama kanału"), true, selPad->color);

    // Bottom Utility Row: MASTER + PSU SAG + HIT / TOM FILL / MIDI LEARN / EXTENDED DECK
    const double botY = in.bottom() - 90.0;
    const double knobW = 92.0;
    drawAndRegisterKnob(ctx, rt, {in.x, botY, knobW, 88.0}, id + ".masterVol", "MASTER", tr("Master volume (-dB headroom)", "Głośność główna (skala -dB)"), false, 0xFFFFBE0Bu);
    drawAndRegisterKnob(ctx, rt, {in.x + knobW + 4.0, botY, knobW, 88.0}, id + ".psuSag", "PSU SAG",
                        tr("Shared PSU rail sag across the whole kit under heavy kick hits (0% = pure bypass)", "Przysiadanie wspólnego zasilacza całego zestawu pod ciężką stopą (0% = czysty bypass)"),
                        false, 0xFFF97316u, fmtPctVds);

    const double bx = in.x + 2.0 * knobW + 14.0;
    const double bw = std::max(100.0, (in.right() - bx - 8.0) * 0.5);
    const double rowA = botY + 12.0;
    const double rowB = botY + 48.0;
    drawAndRegisterActionButton(ctx, rt, {bx, rowA, bw, 28.0}, "vdsv.trig",
                                "HIT " + selPad->name, false, selPad->color,
                                tr("Trigger selected pad", "Uderz wybrany pad"), "",
                                [this, pid = selPad->id]() { model_.triggerDrumPad("vdsv", pid, 1.0); }, 9.0f, true);
    drawAndRegisterActionButton(ctx, rt, {bx + bw + 8.0, rowA, bw, 28.0}, "vdsv.tomfill",
                                "TOM FILL", false, 0xFF3A86FFu,
                                tr("Classic descending tom fill", "Klasyczne przejście na tomach"), tr("Inserts HT → MT → LT tom fill on steps 11–16", "Wstawia zejście HT → MT → LT na krokach 11–16"),
                                [this]() { model_.applyVdsVTomFill(); }, 9.0f, true);

    const bool isLearning = (vdsvMidiLearnPad_ == selPad->id);
    drawAndRegisterActionButton(ctx, rt, {bx, rowB, bw, 28.0}, "vdsv.midilearn",
                                isLearning ? "HIT MIDI KEY..." : ("MIDI: " + midiNoteToLabel(selPad->midiNote)),
                                isLearning, 0xFFF59E0Bu,
                                tr("MIDI Learn (1:1 key mapping, no octave wrap)", "MIDI Learn (mapowanie 1:1 bez powtarzania co oktawę)"),
                                tr("Click and press any MIDI or on-screen key to assign pad", "Kliknij i uderz klawisz na klawiaturze MIDI lub ekranowej aby przypisać pad"),
                                [this, pid = selPad->id]() { armVdsVMidiLearn(pid); }, 8.6f, true);
    drawAndRegisterActionButton(ctx, rt, {bx + bw + 8.0, rowB, bw, 28.0}, "vdsv.ext.deckbtn",
                                extOn ? "EXTENDED (ON) >" : "OPEN EXTENDED >",
                                extOn, 0xFF38BDF8u,
                                tr("EXTENDED mode — end-game drum & cymbal engine", "Tryb EXTENDED — silnik end-game dla perkusji i talerzy"),
                                tr("Full 6-block view (FM, Bronze/China, Snare Wire, SVF, Drive+Bias, Choke, Roll)", "Pełny widok 6 sekcji (FM, Bronze/China, Snare Wire, SVF, Drive+Bias, Choke, Roll)"),
                                [this]() {
                                  vdsvExtendedView_ = true;
                                  dirty_ = true;
                                }, 8.4f, true);
  }

  renderDrumSequencerBar(*this, ctx, rt, {r.x, r.y + topH + gap, r.w, seqH}, id, voices, "shuffle", false);
}

void UiApp::renderVdsVExtendedDeck(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "vdsv";
  const auto pads = model_.vdsvActivePads();
  std::string& selVoice = drumEditVoice(id);
  const StudioModel::VdsVPadUiInfo* selPad = &pads[0];
  for (const auto& p : pads) {
    if (p.id == selVoice) { selPad = &p; break; }
  }
  const std::string pid = selPad->id;
  const std::string pre = id + "." + pid;
  const uint32_t acc = selPad->color;
  const bool extOn = selPad->extOn;
  const bool isMetal = selPad->isMetal;

  // 1. TOP COMPACT STRIP (26 px): [< PADS] | Active Pads (1..16) + [+] | [EXTENDED: ON] | [CARD] | [RESET] | [✕]
  const double barH = 26.0;
  double x = r.x;
  drawAndRegisterActionButton(ctx, rt, {x, r.y, 62.0, barH}, "vdsv.ext.back", "< PADS", false, 0xFFFFBE0Bu,
                              tr("Back to hex pad view (Esc)", "Powrót do widoku padów (Esc)"), "",
                              [this]() { vdsvExtendedView_ = false; dirty_ = true; }, 8.2f, true);
  x += 66.0;

  const double rightControlsW = 272.0;
  const double addW = (pads.size() < 16) ? 24.0 : 0.0;
  const double stripAvail = std::max(110.0, r.right() - rightControlsW - addW - 8.0 - x);
  const double padTabW = std::min(66.0, (stripAvail - static_cast<double>(pads.size() - 1) * 2.0) /
                                            static_cast<double>(pads.size()));

  for (const auto& p : pads) {
    const bool sel = (p.id == pid);
    const std::string lbl = (p.extOn ? "•" : "") + p.name;
    drawAndRegisterActionButton(ctx, rt, {x, r.y, padTabW, barH}, "vdsv.ext.tab." + p.id, lbl, sel, p.color,
                                p.name + " (MIDI " + midiNoteToLabel(p.midiNote) + ")",
                                tr("Click to trigger and edit pad in EXTENDED mode", "Kliknij aby uderzyć i edytować pad w trybie EXTENDED"),
                                [this, targetId = p.id]() {
                                  drumEditAccent("vdsv") = false;
                                  drumEditVoice("vdsv") = targetId;
                                  model_.triggerDrumPad("vdsv", targetId, 1.0);
                                  dirty_ = true;
                                }, pads.size() > 10 ? 6.8f : 7.6f, true);
    x += padTabW + 2.0;
  }

  if (pads.size() < 16) {
    drawAndRegisterActionButton(ctx, rt, {x + 1.0, r.y, 24.0, barH}, "vdsv.ext.add", "+", false, 0xFF22C55Eu,
                                tr("Clone active pad (+)", "Klonuj aktywny pad (+)"), std::string(tr("Adds a copy of ", "Dodaje kopię ")) + selPad->name + std::string(tr(" on the next free MIDI note", " na kolejną wolną nutę MIDI")),
                                [this, pid]() {
                                  std::string nid = model_.addVdsVPadClone(pid);
                                  if (!nid.empty()) {
                                    drumEditVoice("vdsv") = nid;
                                    model_.triggerDrumPad("vdsv", nid, 1.0);
                                  }
                                }, 10.5f, true);
  }

  double rx = r.right() - rightControlsW;
  drawAndRegisterActionButton(ctx, rt, {rx, r.y, 98.0, barH}, "vdsv.ext.engage",
                              extOn ? "EXTENDED: ON" : "EXT: OFF (1981)", extOn,
                              extOn ? 0xFF22C55Eu : 0xFFF59E0Bu,
                              std::string(tr("Toggle EXTENDED mode for pad ", "Włącz / Wyłącz tryb EXTENDED dla padu ")) + selPad->name,
                              tr("OFF = 100% bit-exact bypass of classic hex drum circuit", "OFF = 100% bit-exact bypass klasycznego układu hex"),
                              [this, pid, extOn]() {
                                model_.setInstrumentParam("vdsv", pid + "ExtOn", Dsp::ParamVal::fromBool(!extOn));
                              }, 7.8f, true);
  rx += 102.0;
  drawAndRegisterActionButton(ctx, rt, {rx, r.y, 78.0, barH}, "vdsv.ext.card",
                              isMetal ? "CARD: METAL" : "CARD: DRUM", isMetal, 0xFFA855F7u,
                              "Typ karty brzmieniowej padu",
                              "DRUM (VCO + Bessel + Sub) vs METAL (EPROM / 6-Osc / B20 Bronze / China)",
                              [this, pid, isMetal]() {
                                bool nextM = !isMetal;
                                model_.setVdsVPadMeta(pid, nullptr, nullptr, &nextM);
                              }, 7.5f, true);
  rx += 82.0;
  drawAndRegisterActionButton(ctx, rt, {rx, r.y, 54.0, barH}, "vdsv.ext.reset", "RESET", false, 0xFFEF4444u,
                              tr("Reset EXTENDED knobs for this pad", "Resetuj gałki EXTENDED dla tego padu"), "",
                              [this, pid]() { model_.resetVdsVPadExtended(pid); }, 7.6f, true);
  rx += 58.0;

  // Intuitive [✕] Close button at top-right of EXTENDED view
  const RectF closeR{rx, r.y, r.right() - rx, barH};
  const bool closeHov = (hoveredId_ == "vdsv.ext.close");
  drawIconButton(ctx, rt, closeR, IconKind::Close, closeHov, closeHov,
                 0xFF7F1D1Du, closeHov ? 0xFFFCA5A5u : 0xFFE2E8F0u, 4.0f);
  registerCustomHit(closeR, "vdsv.ext.close", tr("Close EXTENDED mode (Esc)", "Zamknij tryb EXTENDED (Esc)"),
                    tr("Return to hex pad grid view", "Powrót do widoku padów heksagonalnych"),
                    [this](double, double, int btn, Modifiers) {
                      if (btn == 0) {
                        vdsvExtendedView_ = false;
                        dirty_ = true;
                      }
                    });

  // 2. MAIN WORKSPACE: Dedicated Left BASIC Card (all 10 Basic knobs!) + Right 3x2 EXTENDED Cards
  const double gridY = r.y + barH + 5.0;
  const double gridH = r.bottom() - gridY;
  const double gGap = 6.0;
  const double basicW = std::clamp(r.w * 0.185, 196.0, 224.0);
  const double extStartX = r.x + basicW + gGap;
  const double cw = (r.right() - extStartX - 2.0 * gGap) / 3.0;
  const double ch = (gridH - gGap) * 0.5;

  auto fmtPct = [](double v) { return std::to_string(static_cast<int>(std::llround(v * 100.0))) + "%"; };
  auto fmtDb12 = [](double v) {
    char b[24];
    std::snprintf(b, sizeof(b), "%+.1fdB", v * 12.0);
    return std::string(b);
  };
  auto fmtWave = [isMetal](double v) {
    if (isMetal) {
      if (v < 0.17) return std::string("EPROM");
      if (v < 0.50) return std::string("6-OSC");
      if (v < 0.83) return std::string("BRONZE");
      return std::string("CHINA");
    }
    if (v < 0.17) return std::string("SINE");
    if (v < 0.50) return std::string("TRI");
    if (v < 0.83) return std::string("SAW");
    return std::string("PULSE");
  };
  auto fmtFmRatio = [](double v) {
    char b[24];
    std::snprintf(b, sizeof(b), "%.2fx", 0.5 + v * 7.5);
    return std::string(b);
  };

  // --- LEFT COLUMN: BASIC MODULE CONTROLS (All 8 Channel Knobs + MASTER + PSU SAG) ---
  const RectF cBasic{r.x, gridY, basicW, gridH};
  drawSectionCard(ctx, themes_, rt, cBasic, "BASIC · " + selPad->name, acc);
  {
    const RectF in = cBasic.inset(5.0, 21.0);
    const double kw2 = in.w * 0.5;
    const double rh5 = (in.h - 8.0) / 5.0;
    const double y0 = in.y;
    const double y1 = y0 + rh5 + 2.0;
    const double y2 = y1 + rh5 + 2.0;
    const double y3 = y2 + rh5 + 2.0;
    const double y4 = y3 + rh5 + 2.0;

    drawAndRegisterKnob(ctx, rt, {in.x, y0, kw2, rh5}, pre + "Pitch", isMetal ? "555 CLK" : "PITCH",
                        tr("Base oscillator / clock frequency (Basic)", "Częstotliwość oscylatora / zegara bazowego (Basic)"), false, acc);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, y0, kw2, rh5}, pre + "Bend", "SWEEP",
                        tr("Pitch bend depth and direction (Basic)", "Głębokość i kierunek przemiatanego Pitch Bend (Basic)"), true, acc);

    drawAndRegisterKnob(ctx, rt, {in.x, y1, kw2, rh5}, pre + "Decay", "DECAY",
                        tr("Shell / cymbal decay time (Basic)", "Czas wybrzmienia korpusu / talerza (Basic)"), false, acc,
                        [](double v) { return formatMsExp(v, 0.02, 2.6, 2.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, y1, kw2, rh5}, pre + "Tone", "SSM2044",
                        tr("Channel filter cutoff frequency (Basic)", "Częstotliwość odcięcia filtra kanałowego (Basic)"), false, acc);

    drawAndRegisterKnob(ctx, rt, {in.x, y2, kw2, rh5}, pre + "Balance", isMetal ? "ROM/NSE" : "NOISE MIX",
                        "Proporcja korpusu i szumu (Basic)", false, acc, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, y2, kw2, rh5}, pre + "Click", isMetal ? "BELL" : "CLICK",
                        tr("Attack click / Ride bell level (Basic)", "Poziom impulsu ataku / kopułki Bell (Basic)"), false, acc, fmtPct);

    drawAndRegisterKnob(ctx, rt, {in.x, y3, kw2, rh5}, pre + "Level", "LEVEL",
                        tr("Pad channel volume (Basic)", "Głośność kanału padu (Basic)"), false, acc, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, y3, kw2, rh5}, id + ".pan_" + pid, "PAN",
                        tr("Pad channel pan (Basic)", "Panorama kanału padu (Basic)"), true, acc);

    drawAndRegisterKnob(ctx, rt, {in.x, y4, kw2, rh5}, id + ".masterVol", "MASTER",
                        tr("Drum machine master volume (-dB headroom)", "Głośność główna automatu (skala -dB)"), false, 0xFFFFBE0Bu);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, y4, kw2, rh5}, id + ".psuSag", "PSU SAG",
                        tr("Shared PSU rail sag under kick load", "Przysiadanie wspólnego zasilacza pod obciążeniem stopy"), false, 0xFFF97316u, fmtPct);
  }

  // --- CARD 1 (Row 1, Col 1): 1. TONE & HARMONICS ---
  const RectF c1{extStartX, gridY, cw, ch};
  drawSectionCard(ctx, themes_, rt, c1, isMetal ? "1. METALLIC ALLOY & FM" : "1. TONE & HARMONICS", acc);
  {
    const RectF in = c1.inset(5.0, 21.0);
    const double kw4 = in.w / 4.0;
    const double rh = (in.h - 4.0) * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw4, rh}, pre + "ExtWave", isMetal ? "ALLOY" : "WAVE",
                        isMetal ? "Stop metalu: EPROM → 6-Osc XOR → Modal B20 Bronze → Oriental China"
                                : tr("VCO waveform: Sine → Tri → Saw → Pulse", "Kształt fali VCO: Sine → Tri → Saw → Pulse"), false, acc, fmtWave);
    drawAndRegisterKnob(ctx, rt, {in.x + kw4, in.y, kw4, rh}, pre + "ExtSub", "SUB OCT",
                        "Sub-oscylator (-1 okt) / niska waga dzwonu", false, acc, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw4, in.y, kw4, rh}, pre + "ExtFmDepth", "FM DEPTH",
                        tr("Exponential FM depth (wood, rim, gong, metal)", "Głębokość wykładniczego FM (drewno, rim, gong, metal)"), false, acc, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * kw4, in.y, kw4, rh}, pre + "ExtFmRatio", "FM RATIO",
                        tr("FM modulator frequency ratio (0.50x–8.00x)", "Stosunek częstotliwości modulatora FM (0.50x–8.00x)"), false, acc, fmtFmRatio);

    const double y2 = in.y + rh + 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, y2, kw4, rh}, pre + "ExtFmDecay", "FM DECAY",
                        tr("FM decay time (5–800 ms)", "Czas wygaszania FM (5–800 ms)"), false, acc,
                        [](double v) { return formatMsExp(v, 0.005, 0.80, 2.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw4, y2, kw4, rh}, pre + "ExtHarm", isMetal ? "SPREAD" : "HARMONICS",
                        isMetal ? tr("24-mode B20 bronze dispersion (Ride / Crash / China)", "Rozproszenie 24 modów brązu B20 (Ride / Crash / China)")
                                : tr("Circular Bessel drumhead overtones (1.59x / 2.14x)", "Mody kołowe membrany Bessela (1.59x / 2.14x)"), false, acc, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw4, y2, kw4, rh}, pre + "ExtSweepTime", "SWEEP MS",
                        tr("Independent Pitch Sweep time (5–600 ms)", "Niezależny czas przemiatanego Pitch Sweep (5–600 ms)"), false, acc,
                        [](double v) { return formatMsExp(v, 0.005, 0.60, 2.0); });
    drawAndRegisterSelector(ctx, rt, {in.x + 3.0 * kw4 + 2.0, y2 + 4.0, kw4 - 4.0, rh - 8.0},
                            pre + "ExtSweepCurve", "CURVE",
                            {{"exp", "EXP"}, {"lin", "LIN"}, {"snap", "SNAP"}}, true,
                            "Krzywa przemiatanego Pitch Bend", acc);
  }

  // --- CARD 2 (Row 1, Col 2): 2. NOISE, SNARE WIRE & WASH ---
  const RectF c2{extStartX + cw + gGap, gridY, cw, ch};
  drawSectionCard(ctx, themes_, rt, c2, "2. NOISE, SNARE WIRE & WASH", 0xFF38BDF8u);
  {
    const RectF in = c2.inset(5.0, 21.0);
    const double selH = 21.0;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, selH}, pre + "ExtNoiseType", "",
                            {{"white", "WHITE"}, {"pink", "PINK"}, {"banded", "BAND"}, {"grain", "GRAIN"}, {"metal", "METAL"}},
                            false, "Charakter generatora szumu / ogona", 0xFF38BDF8u);
    const double ky1 = in.y + selH + 3.0;
    const double rh = (in.bottom() - ky1 - 2.0) * 0.5;
    const double kw3 = in.w / 3.0;
    const double kw2 = in.w * 0.5;

    drawAndRegisterKnob(ctx, rt, {in.x, ky1, kw3, rh}, pre + "ExtNoiseDecay", "NOISE DEC",
                        tr("Independent noise & cymbal tail decay (15 ms – 3.5 s)", "Niezależny decay szumu i ogona talerza (15 ms – 3.5 s)"), false, 0xFF38BDF8u,
                        [](double v) { return formatMsExp(v, 0.015, 3.5, 2.2); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw3, ky1, kw3, rh}, pre + "ExtNoiseHpf", "NOISE HPF",
                        tr("Noise high-pass filter (80 Hz – 10 kHz)", "Filtr górnoprzepustowy szumu (80 Hz – 10 kHz)"), false, 0xFF38BDF8u,
                        [](double v) { return formatHzRange(v, 80.0, 10000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw3, ky1, kw3, rh}, pre + "ExtNoiseLpf", "NOISE LPF",
                        tr("Noise low-pass filter (800 Hz – 18 kHz)", "Filtr dolnoprzepustowy szumu (800 Hz – 18 kHz)"), false, 0xFF38BDF8u,
                        [](double v) { return formatHzRange(v, 800.0, 18000.0); });

    const double ky2 = ky1 + rh + 2.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky2, kw2, rh}, pre + "ExtWire", "SNARE WIRE",
                        tr("Snare wire resonator (1.4 ms bottom-head delay comb)", "Rezonator sprężyn werbla (opóźniona dolna membrana 1.4 ms)"), false, 0xFF38BDF8u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, ky2, kw2, rh}, pre + "ExtShimmer", "SHIMMER",
                        "Organiczne falowanie blachy i ogona talerza", false, 0xFF38BDF8u, fmtPct);
  }

  // --- CARD 3 (Row 1, Col 3): 3. TRANSIENT & EXCITER ---
  const RectF c3{extStartX + 2.0 * (cw + gGap), gridY, cw, ch};
  drawSectionCard(ctx, themes_, rt, c3, "3. TRANSIENT & EXCITER", 0xFFF59E0Bu);
  {
    const RectF in = c3.inset(5.0, 21.0);
    const double selH = 21.0;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, selH}, pre + "ExtTransMode", "",
                            {{"click", "CLK"}, {"stick", "STK"}, {"beater", "BTR"}, {"rim", "RIM"}, {"bell", "BELL"}, {"clap", "CLAP"}},
                            false, "Charakter ataku: Click / Stick / Beater / Rim / Cast Bell / Studio Clap", 0xFFF59E0Bu);
    const double botBtnH = 22.0;
    const double ky1 = in.y + selH + 4.0;
    const double rh = in.bottom() - botBtnH - 4.0 - ky1;
    const double kw3 = in.w / 3.0;
    const bool isBellMode = (model_.getStr("vdsv", pid + "ExtTransMode", "click") == "bell");

    drawAndRegisterKnob(ctx, rt, {in.x, ky1, kw3, rh}, pre + "ExtTransTone", "TR TONE",
                        tr("Exciter tone / frequency (300 Hz – 10 kHz)", "Barwa/częstotliwość wzbudzenia (300 Hz – 10 kHz)"), false, 0xFFF59E0Bu,
                        [](double v) { return formatHzRange(v, 300.0, 10000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw3, ky1, kw3, rh}, pre + "ExtTransDecay", isBellMode ? "BELL DEC" : "TR DECAY",
                        tr("Attack burst (1–80 ms) or Ride Bell ring (25–380 ms)", "Czas ataku (1–80 ms) lub wybrzmienia kopułki Ride Bell (25–380 ms)"), false, 0xFFF59E0Bu,
                        [isBellMode](double v) {
                          return isBellMode ? formatMsExp(v, 0.025, 0.38, 1.7) : formatMsExp(v, 0.001, 0.08, 2.0);
                        });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw3, ky1, kw3, rh}, pre + "ExtClapSpread", "SPREAD",
                        tr("Multi-Clap spread & Flam/Drag spacing", "Szerokość rozstrzału Multi-Clap oraz odstęp Flam/Drag"), false, 0xFFF59E0Bu,
                        [](double v) { return formatMsExp(v, 0.006, 0.042, 1.0); });

    const double by = in.bottom() - botBtnH;
    const double bw2 = (in.w - 6.0) * 0.5;
    drawAndRegisterActionButton(ctx, rt, {in.x, by, bw2, botBtnH}, "vdsv.ext.hit",
                                "HIT " + selPad->name, false, acc,
                                tr("Trigger selected pad to audition", "Uderz wybrany pad do odsłuchu"), "",
                                [this, pid]() { model_.triggerDrumPad("vdsv", pid, 1.0); }, 7.8f, true);
    const bool isLearning = (vdsvMidiLearnPad_ == pid);
    drawAndRegisterActionButton(ctx, rt, {in.x + bw2 + 6.0, by, bw2, botBtnH}, "vdsv.ext.learn",
                                isLearning ? "HIT MIDI..." : ("MIDI: " + midiNoteToLabel(selPad->midiNote)),
                                isLearning, 0xFFF59E0Bu,
                                "MIDI Learn 1:1 dla aktywnego padu", "",
                                [this, pid]() { armVdsVMidiLearn(pid); }, 7.8f, true);
  }

  // --- CARD 4 (Row 2, Col 1): 4. FILTER & EQ ---
  const double row2Y = gridY + ch + gGap;
  const RectF c4{extStartX, row2Y, cw, ch};
  drawSectionWithTip(ctx, rt, c4, "4. FILTER & EQ",
                     tr("SSM2044 4-pole / State-Variable Filter & 2-band tone EQ", "4-biegunowy filtr SSM2044 / State-Variable Filter i 2-pasmowy EQ"), 0xFFA855F7u);
  {
    const RectF in = c4.inset(5.0, 21.0);
    const double selH = 21.0;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, selH}, pre + "ExtFltMode", "",
                            {{"lpf", "SSM LPF"}, {"bpf", "BPF 12"}, {"hpf", "HPF 12"}, {"notch", "NOTCH"}},
                            false, tr("Channel filter mode (Cutoff = SSM2044 knob on the left)", "Tryb filtra kanałowego (Częstotliwość główna = gałka SSM2044 po lewej)"), 0xFFA855F7u);
    const double ky1 = in.y + selH + 3.0;
    const double rh = (in.bottom() - ky1 - 2.0) * 0.5;
    const double kw3 = in.w / 3.0;
    const double kw2 = in.w * 0.5;

    drawAndRegisterKnob(ctx, rt, {in.x, ky1, kw3, rh}, pre + "ExtRes", "RESONANCE",
                        "Odblokowany rezonans filtra (0–95%)", false, 0xFFA855F7u, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + kw3, ky1, kw3, rh}, pre + "ExtFltEnv", "FLT ENV",
                        "Bipolarna obwiednia filtra", true, 0xFFA855F7u);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw3, ky1, kw3, rh}, pre + "ExtFltDecay", "FLT DECAY",
                        tr("Filter envelope decay time (15 ms – 2.0 s)", "Czas obwiedni filtra (15 ms – 2.0 s)"), false, 0xFFA855F7u,
                        [](double v) { return formatMsExp(v, 0.015, 2.0, 2.0); });

    const double ky2 = ky1 + rh + 2.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky2, kw2, rh}, pre + "ExtLowEq", "LOW EQ",
                        tr("Low-shelf EQ @ 160 Hz (±12 dB)", "Półka niskich tonów @ 160 Hz (±12 dB)"), true, 0xFFA855F7u, fmtDb12);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, ky2, kw2, rh}, pre + "ExtHighEq", "HIGH EQ",
                        tr("High-shelf EQ @ 4.8 kHz (±12 dB)", "Półka wysokich tonów @ 4.8 kHz (±12 dB)"), true, 0xFFA855F7u, fmtDb12);
  }

  // --- CARD 5 (Row 2, Col 2): 5. DRIVE, DYNAMICS & STEREO ---
  const RectF c5{extStartX + cw + gGap, row2Y, cw, ch};
  drawSectionCard(ctx, themes_, rt, c5, "5. DRIVE, DYNAMICS & STEREO", 0xFFEF476Fu);
  {
    const RectF in = c5.inset(5.0, 21.0);
    const double kw3 = in.w / 3.0;
    const double kw2 = in.w * 0.5;
    const double rh = (in.h - 4.0) * 0.5;

    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw3, rh}, pre + "ExtDrive", "DRIVE",
                        tr("Channel saturation drive (1x–14x)", "Nasycenie kanałowe (1x–14x)"), false, 0xFFEF476Fu, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + kw3, in.y, kw3, rh}, pre + "ExtBias", "DRIVE BIAS",
                        tr("Pre-drive bias asymmetry (warm 2nd harmonic + DC blocker)", "Asymetria polaryzacji przed przesterem (ciepła 2. harmoniczna + DC blocker)"), true, 0xFFEF476Fu);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw3, in.y, kw3, rh}, pre + "ExtPunch", "PUNCH",
                        tr("Attack transient shaper (−100% soft · +100% snappy punch)", "Transient Shaper ataku (−100% miękko · +100% mocny strzał)"), true, 0xFFEF476Fu);

    const double ky2 = in.y + rh + 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky2, kw2, rh}, pre + "ExtBitClk", "BIT/CLOCK",
                        tr("Bit depth (12→3b) and sample-rate crunch", "Redukcja bitów (12→3b) i zegara próbkowania"), false, 0xFFEF476Fu, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + kw2, ky2, kw2, rh}, pre + "ExtWidth", "WIDTH",
                        tr("Stereo width (0% Mono for kick → 100% Wide for Crash / Clap)", "Szerokość stereo (0% Mono dla stopy → 100% Wide dla Crash / Clap)"), false, 0xFFEF476Fu, fmtPct);
  }

  // --- CARD 6 (Row 2, Col 3): 6. ARTICULATION & KIT FEEL ---
  const RectF c6{extStartX + 2.0 * (cw + gGap), row2Y, cw, ch};
  drawSectionCard(ctx, themes_, rt, c6, "6. ARTICULATION & KIT FEEL", 0xFF22C55Eu);
  {
    const RectF in = c6.inset(5.0, 21.0);
    const double rowH = 21.0;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, rowH}, pre + "ExtChoke", "",
                            {{"off", "CHOKE OFF"}, {"g1", "G1"}, {"g2", "G2"}, {"g3", "G3"}, {"g4", "G4"}},
                            false, "Grupa wyciszania (np. Closed Hat G1 ucina Open Hat G1)", 0xFF22C55Eu);

    const double r2y = in.y + rowH + 4.0;
    const double halfW = (in.w - 4.0) * 0.5;
    drawAndRegisterSelector(ctx, rt, {in.x, r2y, halfW, rowH}, pre + "ExtDecCurve", "",
                            {{"exp", "EXP"}, {"punch", "PUNCH"}, {"gated", "GATED"}},
                            false, tr("Decay envelope shape (GATED = 80s gated snare/tom)", "Kształt wybrzmienia (GATED = bramkowany werbel/tom lat 80.)"), 0xFF22C55Eu);
    drawAndRegisterDropdown(ctx, rt, {in.x + halfW + 4.0, r2y, halfW, rowH}, pre + "ExtRoll", "",
                            {{"off", "ROLL: OFF", "", false}, {"flam", "FLAM", "", false},
                             {"drag", "DRAG (2x)", "", false}, {"roll2", "2x ROLL", "", false},
                             {"roll3", "3x ROLL", "", false}, {"roll4", "4x ROLL", "", false}},
                            "Automatyczny Flam / Drag / Roll zsynchronizowany z tempem", 0xFF22C55Eu);

    const double ky = r2y + rowH + 5.0;
    const double kh = in.bottom() - ky;
    const double kw3 = in.w / 3.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, kw3, kh}, pre + "ExtAttack", "ATTACK",
                        tr("Soft attack 0–150 ms (cymbal swell / reverse)", "Miękki atak 0–150 ms (swell / odwrócony najazd talerza)"), false, 0xFF22C55Eu,
                        [](double v) { return formatMsExp(v, 0.0, 0.15, 1.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw3, ky, kw3, kh}, pre + "ExtVelTimbre", "VEL→TMBR",
                        tr("Hit velocity opens filter, FM depth & decay", "Dynamika uderzenia otwiera filtr, głębokość FM i decay"), false, 0xFF22C55Eu, fmtPct);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw3, ky, kw3, kh}, pre + "ExtHuman", "HUMANIZE",
                        tr("Per-hit pitch/filter/phase micro-variation (zero machine-gunning)", "Mikrowariacja wysokości/filtru/fazy per uderzenie (zero efektu karabinu)"), false, 0xFF22C55Eu, fmtPct);
  }
}

// ============================================================================
// 11. SH LOL (17 Matte Block Faders + Arp + Full 16-Step Melodic Seq)
// ============================================================================

void UiApp::renderShLolPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "shlol";
  const uint32_t shLolRed = 0xFFEF476Fu;
  const double gap = rt.panelGap;
  const double seqH = 148.0;
  const double topH = r.h - seqH - gap;

  const double tw = r.w - 4.0 * gap;
  const double wMod = tw * 0.14;
  const double wVco = tw * 0.24;
  const double wMix = tw * 0.21;
  const double wVcf = tw * 0.23;
  const double wEnv = tw - wMod - wVco - wMix - wVcf;

  double x = r.x;
  const RectF cMod{x, r.y, wMod, topH}; x += wMod + gap;
  const RectF cVco{x, r.y, wVco, topH}; x += wVco + gap;
  const RectF cMix{x, r.y, wMix, topH}; x += wMix + gap;
  const RectF cVcf{x, r.y, wVcf, topH}; x += wVcf + gap;
  const RectF cEnv{x, r.y, wEnv, topH};

  // --- MODULATOR ---
  drawSectionCard(ctx, themes_, rt, cMod, "MODULATOR (LFO)", shLolRed);
  {
    const RectF in = cMod.inset(8.0, 26.0);
    const bool synced = model_.getBool(id, "lfoSync", false);
    drawAndRegisterActionButton(ctx, rt, {in.x, in.y, in.w, 18.0}, id + ".lfoSync", "BPM SYNC", synced, shLolRed,
                                "LFO Sync", "", [this, synced]() { model_.setInstrumentParam("shlol", "lfoSync", Dsp::ParamVal::fromBool(!synced)); }, 7.6f, true);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y + 24.0, in.w, 34.0}, id + ".lfoShape", "",
                            {{"tri", "TRI"}, {"square", "SQR"}, {"sh", "S&H"}, {"saw", "SAW"}}, false, tr("LFO waveform", "Kształt LFO"), shLolRed);
    drawAndRegisterFader(ctx, rt, {in.cx() - 28.0, in.y + 66.0, 56.0, in.h - 70.0}, id + ".lfoRate", "RATE",
                         tr("LFO rate", "Częstotliwość LFO"), true, shLolRed,
                         [synced](double v) { return synced ? formatBpmDivision(v) : formatLfoHzRange(v, 0.15, 18.0); });
  }

  // --- OSCILLATOR ---
  drawSectionWithTip(ctx, rt, cVco, "OSCILLATOR",
                     tr("CEM3340 discrete sawtooth/pulse VCO with sub-octave divider", "Dyskretny oscylator CEM3340 (piła/impuls) z dzielnikiem sub-oktawowym"), shLolRed);
  {
    const RectF in = cVco.inset(8.0, 26.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".range", "RANGE",
                            {{"16", "16'"}, {"8", "8'"}, {"4", "4'"}, {"2", "2'"}}, false, tr("Octave range", "Zakres oktawowy"), shLolRed);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y + 42.0, in.w, 34.0}, id + ".pwmSource", "PWM SRC",
                            {{"man", "MAN"}, {"lfo", "LFO"}, {"env", "ENV"}}, false, tr("PWM source", "Źródło PWM"), shLolRed);
    const double fy = in.y + 82.0;
    const double fh = in.bottom() - fy - 2.0;
    const double fw = in.w / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".vcoMod", "MOD", "LFO → VCO Pitch", true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".pwmAmt", "PW", tr("Pulse width", "Szerokość impulsu"), true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".tune", "TUNE", "Dostrojenie", true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, fy, fw, fh}, id + ".portamento", "PORTA", "Portamento", true, shLolRed);
  }

  // --- SOURCE MIXER ---
  drawSectionCard(ctx, themes_, rt, cMix, "SOURCE MIXER", shLolRed);
  {
    const RectF in = cMix.inset(8.0, 26.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 36.0}, id + ".subMode", "SUB OCTAVE",
                            {{"1oct", "-1 OCT"}, {"2oct_sq", "-2 SQ"}, {"2oct_pulse", "-2 PLS"}}, false, tr("CD4013 sub-oscillator divider mode", "Tryb sub-oscylatora CD4013"), shLolRed);
    const double fy = in.y + 44.0;
    const double fh = in.bottom() - fy - 2.0;
    const double fw = in.w / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".pulseLevel", "PULSE", tr("Pulse level", "Poziom Pulse"), true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".sawLevel", "SAW", tr("Saw level", "Poziom Saw"), true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".subLevel", "SUB", tr("Sub level", "Poziom Sub"), true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, fy, fw, fh}, id + ".noiseLevel", "NOISE", tr("Noise level", "Poziom Szumu"), true, shLolRed);
  }

  // --- FILTER ---
  drawSectionWithTip(ctx, rt, cVcf, "FILTER",
                     tr("IR3109 24dB/oct 4-pole resonant low-pass filter", "4-biegunowy rezonansowy filtr dolnoprzepustowy IR3109 24dB/okt"), shLolRed);
  {
    const RectF in = cVcf.inset(8.0, 26.0);
    const double fw = in.w / 5.0;
    drawAndRegisterFader(ctx, rt, {in.x, in.y + 6.0, fw, in.h - 10.0}, id + ".cutoff", "FREQ", tr("IR3109 filter cutoff", "Odcięcie filtra IR3109"), true, shLolRed,
                         [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y + 6.0, fw, in.h - 10.0}, id + ".resonance", "RES", tr("Resonance", "Rezonans"), true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, in.y + 6.0, fw, in.h - 10.0}, id + ".envAmt", "ENV", tr("Envelope to filter", "Obwiednia na filtr"), true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, in.y + 6.0, fw, in.h - 10.0}, id + ".modAmt", "MOD", "LFO na filtr", true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 4.0 * fw, in.y + 6.0, fw, in.h - 10.0}, id + ".kbdTrack", "KYBD", tr("Keyboard tracking", "Śledzenie klawiatury"), true, shLolRed);
  }

  // --- VCA & ENV ---
  drawSectionCard(ctx, themes_, rt, cEnv, "VCA & ENV", shLolRed);
  {
    const RectF in = cEnv.inset(8.0, 26.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".vcaMode", "VCA MODE",
                            {{"env", "ENV"}, {"gate", "GATE"}}, false, "Sterowanie VCA", shLolRed);
    const double fy = in.y + 42.0;
    const double fh = in.bottom() - fy - 2.0;
    const double fw = in.w / 5.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".attack", "A", "Attack", true, shLolRed, [](double v) { return formatMsExp(v, 0.002, 3.5); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".decay", "D", "Decay", true, shLolRed, [](double v) { return formatMsExp(v, 0.005, 5.0); });
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".sustain", "S", "Sustain", true, shLolRed);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, fy, fw, fh}, id + ".release", "R", "Release", true, shLolRed, [](double v) { return formatMsExp(v, 0.005, 5.0); });
    drawAndRegisterFader(ctx, rt, {in.x + 4.0 * fw, fy, fw, fh}, id + ".masterVol", "VOL", tr("Master output level", "Poziom wyjściowy"), true, 0xFFF59E0Bu);
  }

  // --- BOTTOM DECK: ARPEGGIATOR & FULL 16-STEP MELODIC SEQUENCER ---
  const RectF cSeq{r.x, r.y + topH + gap, r.w, seqH};
  drawSectionCard(ctx, themes_, rt, cSeq, "ARPEGGIATOR & 16-STEP NOTE SEQUENCER", shLolRed);
  {
    const RectF in{cSeq.x + 8.0, cSeq.y + 22.0, cSeq.w - 16.0, cSeq.h - 28.0};
    double tx = in.x;
    const double tbH = 22.0;

    // 1. PLAY / STOP
    const bool playing = model_.getBool(id, "seqPlaying", false);
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 58.0, tbH}, "shlol.seq.play",
                                playing ? "STOP" : "PLAY", playing, playing ? 0xFFEF4444u : 0xFF22C55Eu,
                                tr("Start / Stop sequencer", "Start / Stop sekwencera"), "",
                                [this, playing]() { model_.setInstrumentParam("shlol", "seqPlaying", Dsp::ParamVal::fromBool(!playing)); }, 8.4f, true);
    tx += 62.0;

    // 2. ● REC (Step Record from piano / QWERTY / MIDI!)
    const std::string recLbl = shlolRecActive_ ? ("● REC " + std::to_string(shlolRecStep_ + 1)) : "● REC";
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 64.0, tbH}, "shlol.seq.rec", recLbl, shlolRecActive_, 0xFFDC2626u,
                                "Step Record (● REC)",
                                tr("Enable and play on-screen or PC [Z–M]/[Q–P] keys to record notes step by step", "Włącz i graj na klawiaturze ekranowej lub PC [Z–M]/[Q–P] aby wpisywać nuty krok po kroku"),
                                [this]() {
                                  shlolRecActive_ = !shlolRecActive_;
                                  if (shlolRecActive_) shlolRecStep_ = 0;
                                  dirty_ = true;
                                }, 8.2f, true);
    tx += 68.0;

    // 3. Global Transpose & Acid Randomizer: ALL −ST | ALL +ST | ALL −OCT | ALL +OCT | RND
    auto transposeAll = [this](int delta) {
      auto arr = model_.shlolNotes();
      for (int& n : arr) {
        if (n > 0) n = std::clamp(n + delta, 24, 84);
      }
      model_.setShLolNotes(arr);
    };
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 54.0, tbH}, "shlol.all.stdn", "ALL −ST", false, shLolRed,
                                tr("Transpose sequence −1 semitone", "Transponuj sekwencję −1 półton"), "", [transposeAll]() { transposeAll(-1); }, 7.8f, true);
    tx += 57.0;
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 54.0, tbH}, "shlol.all.stup", "ALL +ST", false, shLolRed,
                                tr("Transpose sequence +1 semitone", "Transponuj sekwencję +1 półton"), "", [transposeAll]() { transposeAll(+1); }, 7.8f, true);
    tx += 57.0;
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 60.0, tbH}, "shlol.all.octdn", "ALL −OCT", false, 0xFF38BDF8u,
                                tr("Transpose sequence −1 octave", "Transponuj sekwencję −1 oktawę"), "", [transposeAll]() { transposeAll(-12); }, 7.8f, true);
    tx += 63.0;
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 60.0, tbH}, "shlol.all.octup", "ALL +OCT", false, 0xFF38BDF8u,
                                tr("Transpose sequence +1 octave", "Transponuj sekwencję +1 oktawę"), "", [transposeAll]() { transposeAll(+12); }, 7.8f, true);
    tx += 63.0;
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 44.0, tbH}, "shlol.all.rnd", "RND", false, 0xFFF59E0Bu,
                                tr("Randomize acid bassline", "Wylosuj motyw acid"), tr("Generates a 16-step acid bassline (C minor + octaves)", "Generuje 16-krokową linię basu w skali acid (C minor + oktawy)"),
                                [this]() {
                                  static thread_local std::mt19937 rng(0x101A303u);
                                  static constexpr int kAcidScale[9] = {0, 0, 3, 5, 7, 10, 12, 12, 15};
                                  std::uniform_int_distribution<int> noteDist(0, 8);
                                  std::uniform_int_distribution<int> octDist(0, 3);
                                  std::array<int, 16> arr{};
                                  for (size_t k = 0; k < 16; ++k) {
                                    int iv = kAcidScale[noteDist(rng)];
                                    int oct = (octDist(rng) == 0) ? 12 : 0;
                                    arr[k] = 36 + iv + oct;
                                  }
                                  model_.setShLolNotes(arr);
                                }, 8.2f, true);
    tx += 50.0;

    const bool isForgebitSh = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);

    // 4. BPM + DAW SYNC
    const int bpm = static_cast<int>(std::llround(model_.getNum(id, "bpm", 126.0)));
    const RectF bpmR{tx, in.y, 68.0, tbH};
    if (isForgebitSh) {
      drawHardpixelRectBevel(ctx, bpmR.x, bpmR.y, bpmR.w, bpmR.h, 0xFF0C1014u, 0xFF050709u, 0xFF3E4652u, 0xFF090B0Eu, false);
    } else {
      ctx.set_fill_style(col(0xFF0A0D14u));
      ctx.fill_round_rect(bpmR.x, bpmR.y, bpmR.w, bpmR.h, 4.0);
      ctx.set_stroke_style(col(ThemeEngine::withAlpha(rt.colors.border, 170)));
      ctx.stroke_round_rect(bpmR.x + 0.5, bpmR.y + 0.5, bpmR.w - 1.0, bpmR.h - 1.0, 4.0);
    }
    drawText(ctx, themes_.makeMonoFont(8.8f, true), std::to_string(bpm) + " BPM", bpmR.cx(), bpmR.cy(), bpmR.w - 4.0, shLolRed, TextAlign::Center);
    registerCustomHit(bpmR, "shlol.bpm.drag", std::string(tr("Sequencer tempo (", "Tempo sekwencera (")) + std::to_string(bpm) + " BPM)", tr("Mouse wheel or drag vertically", "Kółko myszy lub przeciągnij pionowo"),
                      [](double, double, int, Modifiers) {},
                      [this, bpm, sy = bpmR.cy()](double, double ly) {
                        model_.setInstrumentParam("shlol", "bpm", Dsp::ParamVal::fromNumber(std::clamp(bpm + static_cast<int>(std::llround((sy - ly) * 0.6)), 40, 240)));
                      }, nullptr, nullptr,
                      [this, bpm](double, double dy) {
                        model_.setInstrumentParam("shlol", "bpm", Dsp::ParamVal::fromNumber(std::clamp(bpm + (dy > 0 ? 1 : -1), 40, 240)));
                      });
    tx += 72.0;

    const bool dawSync = model_.getBool(id, "dawSync", false);
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 40.0, tbH}, "shlol.dawSync", "DAW", dawSync, 0xFF22C55Eu,
                                "DAW Tempo Sync", "", [this, dawSync]() { model_.setInstrumentParam("shlol", "dawSync", Dsp::ParamVal::fromBool(!dawSync)); }, 8.0f, true);
    tx += 44.0;

    // B2: Momentary REPEAT (LMB hold, RMB or Mouse Wheel adjusts 1/2/4/8 steps!)
    {
      const int repLen = seqRepeatLen_;
      const bool repHeld = seqRepeatHeld_;
      const RectF repR{tx, in.y, 46.0, tbH};
      const bool hov = isHovered("shlol.seq.rep");
      if (isForgebitSh) {
        const EnamelRamp re = makeIndustrialEnamelRamp(0xFFF59E0Bu);
        if (repHeld) {
          drawHardpixelRectBevel(ctx, repR.x, repR.y + 1.0, repR.w, repR.h, re.base, re.hi, re.dark, 0xFF080A0Du, false);
        } else {
          drawHardpixelRectBevel(ctx, repR.x, repR.y, repR.w, repR.h,
                                 hov ? 0xFF333B46u : 0xFF21262Eu,
                                 hov ? re.hi : 0xFF56606Du, 0xFF101318u, re.mid, false);
        }
      } else {
        ctx.set_fill_style(col(repHeld ? 0xFFF59E0Bu : (hov ? 0xFF252D3Fu : 0xFF151924u)));
        ctx.fill_round_rect(repR.x, repR.y, repR.w, repR.h, 4.0);
        ctx.set_stroke_style(col(repHeld ? 0xFFFFFFFFu : ThemeEngine::withAlpha(0xFFF59E0Bu, 165)));
        ctx.stroke_round_rect(repR.x + 0.5, repR.y + 0.5, repR.w - 1.0, repR.h - 1.0, 4.0);
      }
      drawText(ctx, themes_.makeMonoFont(7.8f, true), "REP " + std::to_string(repLen), repR.cx(), repR.cy(), repR.w - 4.0,
               repHeld ? 0xFF090C11u : 0xFFF59E0Bu, TextAlign::Center);
      registerCustomHit(repR, "shlol.seq.rep",
                        std::string(tr("Momentary REPEAT (", "Chwilowy REPEAT (")) + std::to_string(repLen) + tr(" steps)", " kroków)"),
                        tr("Hold LMB to repeat slice · RMB or Mouse Wheel adjusts 1/2/4/8 steps", "Przytrzymaj LPM aby zapętlić · PPM lub kółko myszy zmienia 1/2/4/8 kroków"),
                        [this](double, double, int btn, Modifiers) {
                          if (btn == 0) setSeqRepeatHeld("shlol", true);
                          else if (btn == 1) {
                            seqRepeatLen_ = (seqRepeatLen_ == 1) ? 2 : (seqRepeatLen_ == 2 ? 4 : (seqRepeatLen_ == 4 ? 8 : 1));
                            dirty_ = true;
                          }
                        },
                        nullptr,
                        [this]() { setSeqRepeatHeld("shlol", false); },
                        nullptr,
                        [this](double, double dy) {
                          static constexpr int kRepVals[4] = {1, 2, 4, 8};
                          int idx = (seqRepeatLen_ <= 1) ? 0 : (seqRepeatLen_ <= 2 ? 1 : (seqRepeatLen_ <= 4 ? 2 : 3));
                          idx = std::clamp(idx + (dy > 0.0 ? 1 : -1), 0, 3);
                          seqRepeatLen_ = kRepVals[idx];
                          dirty_ = true;
                        });
      tx += 50.0;
    }

    // B4: Undoable CLEAR sequence (sets all 16 steps to REST)
    drawAndRegisterActionButton(ctx, rt, {tx, in.y, 38.0, tbH}, "shlol.seq.clr", "CLR", false, 0xFFEF4444u,
                                tr("Clear SH LOL sequence (Undoable)", "Wyczyść sekwencję SH LOL (Cofnij: Ctrl+Z)"),
                                tr("Resets all 16 steps to REST", "Ustawia wszystkie 16 kroków na REST"),
                                [this]() { pushUndoSnapshot(); model_.clearShLolSequence(); }, 7.8f, true);
    tx += 42.0;

    // B5 + B6: Auto-Saving Sequence Slots (A / B / C / D) + ON/OFF Chain LED + RMB Menu (Toggle, Swap, Copy, Clear)
    auto openShSlotMenu = [this](const RectF& anchor, int si) {
      const auto& ch = model_.patternChain("shlol");
      const int curBars = ch.repeatCounts[static_cast<size_t>(si)];
      const bool inChain = (curBars > 0);
      const char lbl = static_cast<char>('A' + si);
      std::string hdr = std::string(tr("SLOT ", "SLOT ")) + lbl +
                        (inChain ? (" · " + std::to_string(curBars) + "x") : tr(" · OFF", " · WYŁ."));
      std::vector<DropdownOption> opts = {
          {"", hdr, "", true},
          {"toggle_chain",
           inChain ? tr("Exclude from Chain (OFF)", "Wyłącz z obiegu Chain (OFF)")
                   : tr("Include in Chain (ON · 1x)", "Włącz do obiegu Chain (ON · 1x)"),
           inChain ? "OFF" : "ON", false},
          {"bars_1", tr("Chain length: 1 bar", "Długość w Chain: 1 takt"), "1x", false},
          {"bars_2", tr("Chain length: 2 bars", "Długość w Chain: 2 takty"), "2x", false},
          {"bars_4", tr("Chain length: 4 bars", "Długość w Chain: 4 takty"), "4x", false},
          {"", tr("SWAP SLOT WITH...", "ZAMIEŃ SLOT Z..."), "", true},
      };
      for (int t = 0; t < 4; ++t) {
        if (t == si) continue;
        const char tl = static_cast<char>('A' + t);
        opts.push_back({"swap_" + std::to_string(t),
                        std::string(tr("Swap Slot ", "Zamień Slot ")) + lbl + " ↔ " + tl,
                        std::string(1, lbl) + "↔" + tl, false});
      }
      opts.push_back({"", tr("COPY SLOT TO...", "SKOPIUJ SLOT DO..."), "", true});
      for (int t = 0; t < 4; ++t) {
        if (t == si) continue;
        const char tl = static_cast<char>('A' + t);
        opts.push_back({"copy_" + std::to_string(t),
                        std::string(tr("Copy Slot ", "Kopiuj Slot ")) + lbl + " → " + tl,
                        std::string(1, lbl) + "→" + tl, false});
      }
      opts.push_back({"clear", std::string(tr("Clear Slot ", "Wyczyść Slot ")) + lbl, "CLR", false});

      openDropdown(anchor, opts, "", [this, si](const std::string& act) {
        pushUndoSnapshot();
        if (act == "toggle_chain") {
          model_.toggleSequenceSlotInChain("shlol", si);
        } else if (act == "bars_1") {
          model_.setPatternChainSlotBars("shlol", si, 1);
        } else if (act == "bars_2") {
          model_.setPatternChainSlotBars("shlol", si, 2);
        } else if (act == "bars_4") {
          model_.setPatternChainSlotBars("shlol", si, 4);
        } else if (act.rfind("swap_", 0) == 0) {
          model_.swapSequenceSlots("shlol", si, act[5] - '0');
        } else if (act.rfind("copy_", 0) == 0) {
          model_.copySequenceSlot("shlol", si, act[5] - '0');
        } else if (act == "clear") {
          model_.clearSequenceSlot("shlol", si);
        }
        markDirty();
      });
    };

    const auto& slots = model_.sequenceSlots("shlol");
    const auto& chain = model_.patternChain("shlol");
    for (int si = 0; si < 4; ++si) {
      const RectF sr{tx, in.y, 22.0, tbH};
      const bool pop = slots[static_cast<size_t>(si)].populated;
      const bool isCur = (chain.activeSlot == si);
      const int bars = chain.repeatCounts[static_cast<size_t>(si)];
      const bool inChain = (bars > 0);
      const char lbl[2] = {static_cast<char>('A' + si), '\0'};
      const bool hov = isHovered("shlol.seq.slot." + std::to_string(si));
      if (isForgebitSh) {
        const EnamelRamp se = makeIndustrialEnamelRamp(shLolRed);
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
      } else {
        ctx.set_fill_style(col(isCur ? shLolRed : (pop ? (inChain ? 0xFF1E293Bu : 0xFF141821u) : (hov ? 0xFF1A202Cu : 0xFF10131Bu))));
        ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 3.5);
        ctx.set_stroke_style(col(isCur ? 0xFFFFFFFFu : (pop ? ThemeEngine::withAlpha(inChain ? shLolRed : 0xFF64748Bu, 175) : ThemeEngine::withAlpha(rt.colors.border, 120))));
        ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 3.5);
        ctx.set_fill_style(col(inChain ? (isCur ? 0xFF065F46u : 0xFF22C55Eu) : 0xFF475569u));
        ctx.fill_circle(sr.right() - 3.6, sr.y + 3.6, 1.8);
      }
      drawText(ctx, themes_.makeMonoFont(7.8f, true), lbl, sr.cx(), sr.cy() - (chain.enabled ? 3.5 : 0.0), sr.w - 2.0,
               isCur ? 0xFF090C11u : (inChain ? (pop ? 0xFFF8FAFCu : rt.colors.dim) : 0xFF64748Bu), TextAlign::Center);
      if (chain.enabled) {
        drawText(ctx, themes_.makeMonoFont(6.1f, true), inChain ? (std::to_string(bars) + "x") : "OFF",
                 sr.cx(), sr.bottom() - 4.3, sr.w - 2.0,
                 isCur ? 0xFF090C11u : (inChain ? 0xFF38BDF8u : 0xFF64748Bu), TextAlign::Center);
      }
      registerCustomHit(sr, "shlol.seq.slot." + std::to_string(si),
                        std::string(tr("Sequence Slot ", "Slot sekwencji ")) + lbl +
                            (inChain ? (" · " + std::to_string(bars) + "x") : tr(" · OFF in Chain", " · WYŁ. w Chain")),
                        tr("Auto-saves edits · LMB: switch slot · RMB: menu (ON/OFF, Swap, Copy, Clear) · Wheel: bars",
                           "Auto-zapis zmian · LPM: przełącz slot · PPM: menu (ON/OFF, Swap, Kopiuj, Wyczyść) · Kółko: takty"),
                        [this, si, sr, openShSlotMenu](double, double, int btn, Modifiers) {
                          if (btn == 0) {
                            pushUndoSnapshot();
                            model_.selectSequenceSlot("shlol", si);
                          } else if (btn == 1) {
                            openShSlotMenu(sr, si);
                          }
                        },
                        nullptr, nullptr, nullptr,
                        [this, si, bars](double, double dy) { model_.setPatternChainSlotBars("shlol", si, bars + (dy > 0 ? 1 : -1)); });
      tx += 24.0;
    }
    drawAndRegisterActionButton(ctx, rt, {tx + 2.0, in.y, 36.0, tbH}, "shlol.seq.chn", "CHN", chain.enabled, 0xFF38BDF8u,
                                tr("Pattern Chain (A→B→C→D)", "Łańcuch Pattern Chain (A→B→C→D)"),
                                tr("Cycles enabled A–D slots at bar boundaries (RMB any slot for ON/OFF & Swap)",
                                   "Przełącza włączone sloty A–D na granicy taktu (PPM na slocie: ON/OFF i Swap)"),
                                [this, en = chain.enabled]() { model_.setPatternChainEnabled("shlol", !en); }, 7.8f, true);
    tx += 42.0;

    // 5. ARPEGGIATOR selector right-aligned cleanly
    const double arpW = std::min(196.0, std::max(140.0, in.right() - (tx + 6.0)));
    drawAndRegisterSelector(ctx, rt, {in.right() - arpW, in.y - 1.0, arpW, tbH + 2.0}, id + ".arpMode", "",
                            {{"off", "ARP OFF"}, {"up", "UP"}, {"down", "DOWN"}, {"updown", "U/D"}}, false, tr("Arpeggiator mode", "Tryb Arpeggiatora"), shLolRed);

    // 6. 16 Melodic Note Cells with TIE/REST support + per-step [−1][+1] & [−O][+O] mini buttons!
    static const char* kNotes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const double sy = in.y + tbH + 5.0;
    const double sh = std::max(64.0, in.bottom() - sy);
    const double sGap = 3.5;
    const double sw = (in.w - 15.0 * sGap) / 16.0;
    const int liveStep = getLiveSeqStep(id);
    const auto& notes = model_.shlolNotes();

    for (int s = 0; s < 16; ++s) {
      const RectF sr{in.x + s * (sw + sGap), sy, sw, sh};
      const int midi = notes[static_cast<size_t>(s)];
      const bool isTie = (midi < 0);
      const bool isRest = (midi == 0);
      const bool isPlay = (playing && liveStep == s);
      const bool isRecTarget = (shlolRecActive_ && shlolRecStep_ == s);
      const std::string nTxt = isTie
                                   ? "TIE"
                                   : (isRest ? "REST"
                                             : (std::string(kNotes[((midi % 12) + 12) % 12]) +
                                                std::to_string((midi / 12) - 1)));

      if (isForgebitSh) {
        const EnamelRamp se = makeIndustrialEnamelRamp(shLolRed);
        const uint32_t cellFill = isPlay ? se.base
                                         : (isRecTarget ? 0xFF3A1820u
                                                        : (isTie ? 0xFF282418u
                                                                 : (isRest ? 0xFF14181Eu
                                                                           : (s % 4 == 0 ? 0xFF242A33u : 0xFF1B2027u))));
        const uint32_t cellTl = isPlay ? se.hi : (isRecTarget ? 0xFFEF4444u : (isTie ? 0xFFC88628u : 0xFF47505Cu));
        const uint32_t cellBorder = isRecTarget ? 0xFFEF4444u : (isPlay ? 0xFFFFFFFFu : (isTie ? 0xFFC88628u : 0xFF090B0Eu));
        drawHardpixelRectBevel(ctx, sr.x, sr.y, sr.w, sr.h, cellFill, cellTl, 0xFF0E1115u, cellBorder, false);
      } else {
        const uint32_t cellFill = isPlay ? ThemeEngine::withAlpha(shLolRed, 195)
                                         : (isRecTarget ? 0xFF33151Eu
                                                        : (isTie ? 0xFF1F1D14u
                                                                 : (isRest ? 0xFF0D1017u
                                                                           : (s % 4 == 0 ? 0xFF1A202Cu : 0xFF12161Fu))));
        ctx.set_fill_style(col(cellFill));
        ctx.fill_round_rect(sr.x, sr.y, sr.w, sr.h, 4.0);
        ctx.set_stroke_style(col(isRecTarget ? 0xFFEF4444u
                                             : (isPlay ? 0xFFFFFFFFu
                                                       : (isTie ? 0xAAF59E0Bu : ThemeEngine::withAlpha(rt.colors.border, 165)))));
        ctx.set_stroke_width((isPlay || isRecTarget) ? 1.6 : 1.0);
        ctx.stroke_round_rect(sr.x + 0.5, sr.y + 0.5, sr.w - 1.0, sr.h - 1.0, 4.0);
      }

      // Top note display area (drag vertically, wheel, PPM = TIE/REST, or LMB in REC mode)
      const double miniH = 15.0;
      const double btnsTotalH = miniH * 2.0 + 4.0;
      const RectF noteArea{sr.x, sr.y, sr.w, std::max(24.0, sr.h - btnsTotalH - 2.0)};

      drawText(ctx, themes_.makeMonoFont(7.2f, false), std::to_string(s + 1), noteArea.cx(), noteArea.y + 7.5, noteArea.w - 2.0,
               isPlay ? 0xFF090C11u : (isRecTarget ? 0xFFFCA5A5u : rt.colors.dim), TextAlign::Center);
      const uint32_t txtCol = isPlay ? 0xFF090C11u
                                     : (isTie ? 0xFFF59E0Bu : (isRest ? rt.colors.dim : 0xFFF8FAFCu));
      drawText(ctx, themes_.makeMonoFont(isRest ? 8.0f : 9.4f, true), nTxt, noteArea.cx(), noteArea.y + noteArea.h * 0.68, noteArea.w - 2.0,
               txtCol, TextAlign::Center);

      const int baseEditMidi = (midi > 0) ? midi : 60;
      registerCustomHit(noteArea, "shlol.sn." + std::to_string(s),
                        std::string(tr("Step ", "Krok ")) + std::to_string(s + 1) + ": " + nTxt,
                        tr("Drag vertically / wheel = note · RMB = toggle NOTE / TIE / REST", "Przeciągnij pionowo / kółko myszy = nuta · PPM = przełącz NUTA / TIE / REST"),
                        [this, s, midi](double, double, int btn, Modifiers) {
                          if (btn == 0 && shlolRecActive_) {
                            shlolRecStep_ = s;
                            dirty_ = true;
                          } else if (btn == 1) {
                            // Right-click cycles NOTE -> TIE (-1) -> REST (0) -> NOTE (60)
                            const int next = (midi > 0) ? -1 : ((midi < 0) ? 0 : 60);
                            model_.setShLolStepNote(s, next);
                          }
                        },
                        [this, s, baseEditMidi, cy = noteArea.cy()](double, double ly) {
                          model_.setShLolStepNote(s, std::clamp(baseEditMidi + static_cast<int>(std::llround((cy - ly) * 0.25)), 24, 84));
                        },
                        nullptr, nullptr,
                        [this, s, baseEditMidi](double, double dy) {
                          model_.setShLolStepNote(s, std::clamp(baseEditMidi + (dy > 0 ? 1 : -1), 24, 84));
                        });

      // Bottom 2 rows of crisp mini buttons: [−1] [+1] and [−O] [+O]
      const double bw = (sr.w - 6.0) * 0.5;
      const double row1Y = sr.bottom() - btnsTotalH;
      const double row2Y = sr.bottom() - miniH - 2.0;

      drawAndRegisterActionButton(ctx, rt, {sr.x + 2.0, row1Y, bw, miniH}, "shlol.s." + std::to_string(s) + ".m1",
                                  "−1", false, shLolRed, std::string(tr("Step ", "Krok ")) + std::to_string(s + 1) + std::string(tr(" (−1 semitone)", " (−1 półton)")), "",
                                  [this, s, baseEditMidi, midi]() { model_.setShLolStepNote(s, midi > 0 ? (midi - 1) : baseEditMidi); }, 7.0f, true);
      drawAndRegisterActionButton(ctx, rt, {sr.x + 4.0 + bw, row1Y, bw, miniH}, "shlol.s." + std::to_string(s) + ".p1",
                                  "+1", false, shLolRed, std::string(tr("Step ", "Krok ")) + std::to_string(s + 1) + std::string(tr(" (+1 semitone)", " (+1 półton)")), "",
                                  [this, s, baseEditMidi, midi]() { model_.setShLolStepNote(s, midi > 0 ? (midi + 1) : baseEditMidi); }, 7.0f, true);
      drawAndRegisterActionButton(ctx, rt, {sr.x + 2.0, row2Y, bw, miniH}, "shlol.s." + std::to_string(s) + ".mo",
                                  "−O", false, 0xFF38BDF8u, std::string(tr("Step ", "Krok ")) + std::to_string(s + 1) + " (−1 oktawa)", "",
                                  [this, s, baseEditMidi, midi]() { model_.setShLolStepNote(s, midi > 0 ? (midi - 12) : baseEditMidi); }, 7.0f, true);
      drawAndRegisterActionButton(ctx, rt, {sr.x + 4.0 + bw, row2Y, bw, miniH}, "shlol.s." + std::to_string(s) + ".po",
                                  "+O", false, 0xFF38BDF8u, std::string(tr("Step ", "Krok ")) + std::to_string(s + 1) + " (+1 oktawa)", "",
                                  [this, s, baseEditMidi, midi]() { model_.setShLolStepNote(s, midi > 0 ? (midi + 12) : baseEditMidi); }, 7.0f, true);
    }
  }
}

} // namespace VibeVolt::Ui
