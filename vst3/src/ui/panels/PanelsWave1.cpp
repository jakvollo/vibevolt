#include "../UiApp.h"
#include "../Skin.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace VibeVolt::Ui {

namespace {

inline BLRgba32 col(uint32_t argb) noexcept { return BLRgba32(SkinTone::map(argb)); }

void drawSyncChip(UiApp& app,
                  BLContext& ctx,
                  const ResolvedTheme& rt,
                  const RectF& r,
                  const std::string& syncCid,
                  uint32_t accent) {
  const bool on = app.model().getCanonicalNormalized(syncCid) >= 0.5;
  app.drawAndRegisterActionButton(ctx, rt, r, syncCid, "SYNC", on, accent,
                                  "BPM Sync", app.tr("Sync LFO/S&H rate to BPM", "Synchronizuj częstotliwość LFO/S&H z tempem BPM"),
                                  [&app, syncCid, on]() {
                                    app.model().setCanonicalNormalized(syncCid, on ? 0.0 : 1.0);
                                  },
                                  7.4f, true);
}

} // namespace

// ============================================================================
// 1. MOO-D — Authentic 5-Column Hardware Console (Zero Wasted Space!)
// ============================================================================

void UiApp::renderModelVPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "modelv";
  const double gap = rt.panelGap;
  const double totalW = r.w - 4.0 * gap;

  const double wCtrl = totalW * 0.155;
  const double wOsc  = totalW * 0.320;
  const double wMix  = totalW * 0.175;
  const double wMod  = totalW * 0.250;
  const double wOut  = totalW - (wCtrl + wOsc + wMix + wMod);

  double x = r.x;
  const RectF cCtrl{x, r.y, wCtrl, r.h}; x += wCtrl + gap;
  const RectF cOsc {x, r.y, wOsc,  r.h}; x += wOsc  + gap;
  const RectF cMix {x, r.y, wMix,  r.h}; x += wMix  + gap;
  const RectF cMod {x, r.y, wMod,  r.h}; x += wMod  + gap;
  const RectF cOut {x, r.y, wOut,  r.h};

  const uint32_t modelVRed  = 0xFFDC3545u;
  const uint32_t modelVBlue = 0xFF3B82F6u;

  auto waveFmt = [](double v) -> std::string {
    static const char* kW[6] = {"TRI", "SHK", "SAW", "SQR", "W-P", "N-P"};
    return kW[std::clamp(static_cast<int>(std::llround(v)), 0, 5)];
  };
  auto detFmt = [](double v) -> std::string {
    char b[20]{};
    std::snprintf(b, sizeof(b), "%+.1fst", v);
    return b;
  };
  auto tuneFmt = [](double v) -> std::string {
    char b[20]{};
    std::snprintf(b, sizeof(b), "%+.2f", v);
    return b;
  };

  // --- COL 1: CONTROLLERS ---
  drawSectionCard(ctx, themes_, rt, cCtrl, "CONTROLLERS");
  {
    const RectF in = cCtrl.inset(8.0, 26.0);
    const double hw = in.w * 0.5;
    const double kh = 88.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 8.0, hw, kh}, id + ".tune", "TUNE",
                        tr("Master fine tune (-1..+1 semitone)", "Strojenie główne (-1..+1 półtonu)"), true, 0, tuneFmt);
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + 8.0, hw, kh}, id + ".glide", "GLIDE",
                        tr("Portamento glide time between notes", "Czas portamento (slajd między nutami)"));

    drawAndRegisterKnob(ctx, rt, {in.x + in.w * 0.15, in.y + 116.0, in.w * 0.70, 92.0}, id + ".modMix", "MOD MIX",
                        tr("Modulation source mix: OSC 3 ↔ Noise", "Miks źródła modulacji: OSC 3 ↔ Szum"));

    const double sy1 = in.y + 236.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, sy1, hw, 42.0}, id + ".glideOn", "GLIDE", tr("Enable portamento glide", "Włącz portamento"), modelVRed);
    drawAndRegisterSwitch(ctx, rt, {in.x + hw, sy1, hw, 42.0}, id + ".osc3Control", "OSC 3 CTRL", tr("OSC 3 keyboard tracking", "Śledzenie klawiatury przez OSC 3"), modelVRed);

    const double sy2 = in.y + 306.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, sy2, hw, 42.0}, id + ".oscModOn", "OSC MOD", tr("VCO pitch modulation", "Modulacja wysokości VCO"), modelVRed);
    drawAndRegisterSwitch(ctx, rt, {in.x + hw, sy2, hw, 42.0}, id + ".filterModOn", "FLT MOD", tr("Filter cutoff modulation", "Modulacja odcięcia filtra"), modelVRed);
  }

  // --- COL 2: OSCILLATOR BANK (3 clean horizontal rows — ZERO wrapped orphans!) ---
  drawSectionCard(ctx, themes_, rt, cOsc, "OSCILLATOR BANK");
  {
    const RectF in = cOsc.inset(8.0, 26.0);
    const double rowGap = 10.0;
    const double rowH = (in.h - 2.0 * rowGap) / 3.0;

    const std::vector<DropdownOption> rng5 = {{"32", "32'"}, {"16", "16'"}, {"8", "8'"}, {"4", "4'"}, {"2", "2'"}};
    const std::vector<DropdownOption> rng6 = {{"LO", "LO"}, {"32", "32'"}, {"16", "16'"}, {"8", "8'"}, {"4", "4'"}, {"2", "2'"}};

    for (int oi = 1; oi <= 3; ++oi) {
      const RectF rr{in.x, in.y + (oi - 1) * (rowH + rowGap), in.w, rowH};
      ctx.set_fill_style(col(0xFF0E1118u));
      ctx.fill_round_rect(rr.x, rr.y, rr.w, rr.h, 5.0);
      ctx.set_stroke_style(col(0x1EFFFFFFu));
      if (rt.skin) rt.skin->inset(ctx, rt, rr, Skin::Spot::Well);
      if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(rr.x + 0.5, rr.y + 0.5, rr.w - 1.0, rr.h - 1.0, 5.0);

      drawText(ctx, themes_.makeMonoFont(9.5f, true), "OSC " + std::to_string(oi),
               rr.x + 10.0, rr.y + 13.0, 60.0, rt.colors.accent, TextAlign::Left);

      const double ky = rr.y + 24.0;
      const double kh = rr.h - 32.0;
      if (oi == 1) {
        drawAndRegisterSelector(ctx, rt, {rr.x + 10.0, ky + 18.0, rr.w * 0.56, 38.0},
                                id + ".osc1Range", "RANGE", rng5, false, tr("Oscillator 1 octave range", "Oktawa oscylatora 1"));
        drawAndRegisterKnob(ctx, rt, {rr.right() - rr.w * 0.34, ky, rr.w * 0.30, kh},
                            id + ".osc1Wave", "WAVEFORM", tr("OSC 1 waveform", "Kształt fali OSC 1"), false, 0, waveFmt);
      } else {
        const std::string p = id + ".osc" + std::to_string(oi);
        drawAndRegisterSelector(ctx, rt, {rr.x + 8.0, ky + 18.0, rr.w * 0.44, 38.0},
                                p + "Range", "RANGE", oi == 3 ? rng6 : rng5, false,
                                std::string(tr("Oscillator octave ", "Oktawa oscylatora ")) + std::to_string(oi));
        drawAndRegisterKnob(ctx, rt, {rr.x + rr.w * 0.46, ky, rr.w * 0.25, kh},
                            p + "Detune", "FREQ", tr("Detune (-7..+7 semitones)", "Odstrojenie (-7..+7 półtonów)"), true, 0, detFmt);
        drawAndRegisterKnob(ctx, rt, {rr.x + rr.w * 0.72, ky, rr.w * 0.26, kh},
                            p + "Wave", "WAVEFORM", std::string(tr("Waveform OSC ", "Kształt fali OSC ")) + std::to_string(oi), false, 0, waveFmt);
      }
    }
  }

  // --- COL 3: MIXER ---
  drawSectionWithTip(ctx, rt, cMix, "MIXER",
                     tr("Discrete CP3-style 3-transistor asymmetric clipping mixer", "Dyskretny mikser CP3 z asymetrycznym nasyceniem 3 tranzystorów"));
  {
    const RectF in = cMix.inset(8.0, 26.0);
    const double hw = in.w * 0.5;
    struct MixCh { const char* vol; const char* on; const char* lbl; };
    const MixCh chs[4] = {
        {"osc1Vol", "osc1On", "OSC 1"},
        {"osc2Vol", "osc2On", "OSC 2"},
        {"osc3Vol", "osc3On", "OSC 3"},
        {"noiseVol", "noiseOn", "NOISE"},
    };
    for (int i = 0; i < 4; ++i) {
      int ci = i % 2;
      int ri = i / 2;
      double bx = in.x + ci * hw;
      double by = in.y + ri * 172.0 + 10.0;
      drawAndRegisterKnob(ctx, rt, {bx, by, hw, 88.0}, id + "." + chs[i].vol, chs[i].lbl,
                          std::string(tr("Level: ", "Poziom ")) + chs[i].lbl + " w mikserze CP3");
      drawAndRegisterSwitch(ctx, rt, {bx + 8.0, by + 94.0, hw - 16.0, 34.0}, id + "." + chs[i].on, "",
                            std::string(tr("Enable ", "Włącz ")) + chs[i].lbl, modelVBlue);
    }
    drawAndRegisterSelector(ctx, rt, {in.x + 8.0, in.bottom() - 56.0, in.w - 16.0, 40.0},
                            id + ".noiseType", "NOISE COLOR", {{"white", "WHITE"}, {"pink", "PINK"}},
                            false, "Barwa generatora szumu");
  }

  // --- COL 4: FILTER & CONTOURS ---
  drawSectionWithTip(ctx, rt, cMod, "FILTER & CONTOURS",
                     tr("24dB/oct discrete transistor ladder low-pass filter & dual contours", "Dyskretny drabinkowy filtr dolnoprzepustowy 24dB/okt i podwójne obwiednie"));
  {
    const RectF in = cMod.inset(8.0, 24.0);
    const double cw3 = in.w / 3.0;
    const bool compact = (in.h < 440.0);
    const double khTop = compact ? 72.0 : 86.0;
    const double khEnv = compact ? 70.0 : 82.0;
    const double swH = compact ? 32.0 : 38.0;

    // Row 1: Filter Main Knobs
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 2.0, cw3, khTop}, id + ".cutoff", "CUTOFF",
                        tr("24dB Ladder filter cutoff frequency", "Częstotliwość odcięcia 24dB Ladder"), false, 0,
                        [](double v) { return formatHzRange(v, 30.0, 16000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, in.y + 2.0, cw3, khTop}, id + ".emphasis", "EMPHASIS",
                        tr("Ladder filter emphasis / resonance", "Rezonans filtra drabinkowego"));
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, in.y + 2.0, cw3, khTop}, id + ".contourAmt", "CONTOUR",
                        tr("Filter contour / envelope amount", "Głębokość obwiedni filtra"));

    // Keyboard Tracking Switches side-by-side
    const double swY = in.y + khTop + (compact ? 6.0 : 12.0);
    drawAndRegisterSwitch(ctx, rt, {in.x + 12.0, swY, in.w * 0.44, swH}, id + ".kbdCtrl1", "KBD 1/3",
                          tr("Keyboard tracking 1/3", "Śledzenie klawiatury 1/3"), modelVRed);
    drawAndRegisterSwitch(ctx, rt, {in.x + in.w * 0.52, swY, in.w * 0.44, swH}, id + ".kbdCtrl2", "KBD 2/3",
                          tr("Keyboard tracking 2/3 (100% combined)", "Śledzenie klawiatury 2/3 (razem 100%)"), modelVRed);

    // Filter Contour (ADS)
    const double fcY = swY + swH + (compact ? 10.0 : 20.0);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), "FILTER CONTOUR", in.x + 4.0, fcY, in.w, rt.colors.dim, TextAlign::Left);
    drawAndRegisterKnob(ctx, rt, {in.x, fcY + 8.0, cw3, khEnv}, id + ".fltAttack", "ATTACK", tr("Filter attack", "Atak filtra"), false, 0,
                        [](double v) { return formatMsExp(v, 0.002, 4.502, 2.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, fcY + 8.0, cw3, khEnv}, id + ".fltDecay", "DECAY", "Opadek filtra", false, 0,
                        [](double v) { return formatMsExp(v, 0.005, 6.005, 2.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, fcY + 8.0, cw3, khEnv}, id + ".fltSustain", "SUSTAIN", tr("Filter sustain", "Podtrzymanie filtra"));

    // Loudness Contour (ADS) + DECAY SW
    const double lcY = fcY + 8.0 + khEnv + (compact ? 10.0 : 24.0);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), "LOUDNESS CONTOUR", in.x + 4.0, lcY, in.w, rt.colors.dim, TextAlign::Left);
    drawAndRegisterKnob(ctx, rt, {in.x, lcY + 8.0, cw3, khEnv}, id + ".ampAttack", "ATTACK", tr("Loudness attack", "Atak wzmacniacza"), false, 0,
                        [](double v) { return formatMsExp(v, 0.002, 4.002, 2.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, lcY + 8.0, cw3, khEnv}, id + ".ampDecay", "DECAY", "Opadek wzmacniacza", false, 0,
                        [](double v) { return formatMsExp(v, 0.006, 6.006, 2.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, lcY + 8.0, cw3, khEnv}, id + ".ampSustain", "SUSTAIN", tr("Loudness sustain", "Podtrzymanie głośności"));

    const double decSwY = std::max(lcY + 8.0 + khEnv + 6.0, in.bottom() - swH - 4.0);
    drawAndRegisterSwitch(ctx, rt, {in.cx() - 52.0, std::min(decSwY, in.bottom() - swH), 104.0, swH}, id + ".decaySwitch", "DECAY RELEASE",
                          tr("Enables Release matching Decay time", "Włącza wybrzmiewanie Release równe Decay"), modelVBlue);
  }

  // --- COL 5: OUTPUT (Authentic Right-Side Column — Eliminates Dead Bottom Row!) ---
  drawSectionCard(ctx, themes_, rt, cOut, "OUTPUT");
  {
    const RectF in = cOut.inset(6.0, 26.0);
    const double knobY = in.y + std::max(12.0, (in.h - 108.0 - 26.0) * 0.5);
    drawAndRegisterKnob(ctx, rt, {in.x, knobY, in.w, 108.0}, id + ".masterVol", "VOLUME",
                        tr("Master output volume", "Główna głośność wyjściowa"));
    // Easter egg: ton kalibracyjny A-440.
    const bool a440 = model_.getBool(id, "a440On", false);
    const auto toggle = [this, id, a440]() { model_.setInstrumentParam(id, "a440On", Dsp::ParamVal::fromBool(!a440)); };
    const std::string tipTitle = tr("A-440 Calibration Tone (Easter Egg)", "Ton kalibracyjny A-440 (Easter Egg)");
    const std::string tipDetail = tr("Classic 1970 440 Hz tuning reference oscillator", "Klasyczny generator referencyjny 440 Hz z 1970 r.");
    const RectF eggR{in.right() - 36.0, in.bottom() - 18.0, 34.0, 16.0};
    drawAndRegisterActionButton(ctx, rt, eggR, id + ".a440On", "440", a440, modelVBlue, tipTitle, tipDetail, toggle, 6.8f, true);
  }
}

// ============================================================================
// 2. VU106 — Classic Crimson/Blue Stripe + Matte Block Faders (Zero Scroll!)
// ============================================================================

void UiApp::renderVuno106Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "vuno106";
  const uint32_t vunoRed = 0xFFEF476Fu;
  const uint32_t vunoBlue = 0xFF4895EFu;

  if (vunoExtendedView_) {
    renderVuno106ExtendedPanel(ctx, rt, r);
    return;
  }

  const BLRect sheet(r.x - 7.0, r.y - 4.0, r.w + 14.0, r.h + 8.0);

  // Signature VU106 dual horizontal accent stripe (compact 6px!)
  const bool banded = rt.skin && rt.skin->sheet;  // pasy są wtedy w tytułach sekcji
  if (!banded) {
    ctx.set_fill_style(col(vunoRed));
    ctx.fill_round_rect(r.x, r.y, r.w, 2.5, 1.0);
    ctx.set_fill_style(col(vunoBlue));
    ctx.fill_round_rect(r.x, r.y + 4.0, r.w, 2.0, 1.0);
  }

  const double gap = rt.panelGap;
  const double botH = 74.0;
  const double head = banded ? 0.0 : 11.0;
  const double mainY = r.y + head;
  const double mainH = r.h - head - botH - gap;

  const double totalW = r.w - 5.0 * gap;
  const double wLfo = totalW * 0.115;
  const double wDco = totalW * 0.250;
  const double wHpf = totalW * 0.085;
  const double wVcf = totalW * 0.265;
  const double wVca = totalW * 0.115;
  const double wEnv = totalW - (wLfo + wDco + wHpf + wVcf + wVca);

  double x = r.x;
  const RectF cLfo{x, mainY, wLfo, mainH}; x += wLfo + gap;
  const RectF cDco{x, mainY, wDco, mainH}; x += wDco + gap;
  const RectF cHpf{x, mainY, wHpf, mainH}; x += wHpf + gap;
  const RectF cVcf{x, mainY, wVcf, mainH}; x += wVcf + gap;
  const RectF cVca{x, mainY, wVca, mainH}; x += wVca + gap;
  const RectF cEnv{x, mainY, wEnv, mainH};

  // --- LFO ---
  drawSectionCard(ctx, themes_, rt, cLfo, "LFO", vunoBlue);
  {
    const RectF in = cLfo.inset(6.0, 26.0);
    drawSyncChip(*this, ctx, rt, {in.x + 4.0, in.y, in.w - 8.0, 18.0}, id + ".lfoSync", vunoBlue);
    const double fw = in.w * 0.5;
    const bool synced = model_.getBool(id, "lfoSync", false);
    drawAndRegisterFader(ctx, rt, {in.x, in.y + 26.0, fw, in.h - 32.0}, id + ".lfoRate", "RATE",
                         tr("LFO rate", "Częstotliwość LFO"), true, vunoBlue,
                         [synced](double v) { return synced ? formatBpmDivision(v) : formatLfoHzRange(v, 0.2, 16.0); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y + 26.0, fw, in.h - 32.0}, id + ".lfoDelay", "DELAY",
                         tr("LFO fade-in delay", "Opóźnienie narastania LFO"), true, vunoBlue,
                         [](double v) { return v <= 0.005 ? std::string("0ms") : formatMsExp(v, 0.005, 2.505, 2.0); });
  }

  // --- DCO ---
  drawSectionCard(ctx, themes_, rt, cDco, "DCO", vunoBlue);
  {
    const RectF in = cDco.inset(8.0, 24.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".range", "RANGE",
                            {{"16", "16'"}, {"8", "8'"}, {"4", "4'"}}, false, tr("DCO octave range", "Zakres oktawowy DCO"), vunoBlue);

    const double swY = in.y + 42.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, swY, in.w * 0.48, 36.0}, id + ".pulseOn", "PULSE", tr("Enable pulse wave", "Włącz falę prostokątną"), vunoBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + in.w * 0.52, swY, in.w * 0.48, 36.0}, id + ".sawOn", "SAW", tr("Enable sawtooth wave", "Włącz falę piłokształtną"), vunoBlue);

    drawAndRegisterSelector(ctx, rt, {in.x, swY + 42.0, in.w, 34.0}, id + ".pwmMode", "PWM MODE",
                            {{"lfo", "LFO"}, {"man", "MAN"}, {"env", "ENV"}}, false, tr("Pulse width modulation source", "Źródło modulacji szerokości impulsu"), vunoBlue);

    const double fy = swY + 86.0;
    const double fh = in.bottom() - fy - 4.0;
    const double fw = in.w / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".lfoPitchAmt", "LFO", "Vibrato DCO", true, vunoBlue);
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".pwmAmt", "PWM", tr("Pulse width / PWM depth", "Szerokość / głębia PWM"), true, vunoBlue);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".subLevel", "SUB", tr("Sub-oscillator level (-1 oct)", "Poziom sub-oscylatora (-1 okt)"), true, vunoBlue);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, fy, fw, fh}, id + ".noiseLevel", "NOISE", tr("White noise level", "Poziom białego szumu"), true, vunoBlue);
  }

  // --- HPF ---
  drawSectionCard(ctx, themes_, rt, cHpf, "HPF", vunoBlue);
  {
    const RectF in = cHpf.inset(6.0, 26.0);
    drawAndRegisterFader(ctx, rt, {in.x, in.y + 12.0, in.w, in.h - 24.0}, id + ".hpfMode", "FREQ",
                         tr("4-position HPF (pos 0 = +3dB bass boost)", "4-pozycyjny filtr górnoprzepustowy (0 = +3dB basu)"), true, vunoBlue,
                         [](double v) -> std::string {
                           static const char* kH[4] = {"0 (+3dB)", "1 (FLAT)", "2 (240Hz)", "3 (700Hz)"};
                           return kH[std::clamp(static_cast<int>(std::llround(v)), 0, 3)];
                         });
  }

  // --- FILTER ---
  drawSectionWithTip(ctx, rt, cVcf, "FILTER",
                     tr("IR3109 24dB/oct 4-pole OTA resonant low-pass filter", "4-biegunowy rezonansowy filtr dolnoprzepustowy OTA IR3109 24dB/okt"), vunoRed);
  {
    const RectF in = cVcf.inset(8.0, 26.0);
    const double fw = in.w / 5.0;
    const double fh = in.h - 52.0;
    drawAndRegisterFader(ctx, rt, {in.x, in.y, fw, fh}, id + ".cutoff", "FREQ", tr("IR3109 filter cutoff", "Odcięcie filtra IR3109"), true, vunoRed,
                         [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y, fw, fh}, id + ".resonance", "RES", tr("IR3109 resonance", "Rezonans IR3109"), true, vunoRed);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, in.y, fw, fh}, id + ".envAmt", "ENV", tr("Envelope depth to VCF", "Głębokość obwiedni na VCF"), true, vunoRed);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, in.y, fw, fh}, id + ".lfoFilterAmt", "LFO", "Modulacja filtra z LFO", true, vunoRed);
    drawAndRegisterFader(ctx, rt, {in.x + 4.0 * fw, in.y, fw, fh}, id + ".kbdTrack", "KYBD", tr("Keyboard tracking", "Śledzenie klawiatury"), true, vunoRed);

    drawAndRegisterSelector(ctx, rt, {in.cx() - 62.0, in.bottom() - 40.0, 124.0, 34.0},
                            id + ".envPolarity", "ENV POLARITY", {{"1", "+ NORM"}, {"-1", "− INV"}},
                            false, "Polaryzacja obwiedni filtra", vunoRed);
  }

  // --- VCA ---
  drawSectionCard(ctx, themes_, rt, cVca, "VCA", vunoBlue);
  {
    const RectF in = cVca.inset(6.0, 26.0);
    drawAndRegisterSelector(ctx, rt, {in.x + 2.0, in.y, in.w - 4.0, 34.0}, id + ".vcaMode", "MODE",
                            {{"env", "ENV"}, {"gate", "GATE"}}, false, tr("VCA control: Envelope or Gate", "Sterowanie VCA: Obwiednia lub Gate"), vunoBlue);
    drawAndRegisterFader(ctx, rt, {in.cx() - 26.0, in.y + 44.0, 52.0, in.h - 50.0}, id + ".vcaLevel", "LEVEL",
                         tr("VCA output level (-dB headroom)", "Poziom wyjściowy VCA (skala -dB)"), true, vunoBlue);
  }

  // --- ENV (4 side-by-side Matte Block faders — clean, spacious!) ---
  drawSectionCard(ctx, themes_, rt, cEnv, "ENV (ADSR)", vunoBlue);
  {
    const RectF in = cEnv.inset(6.0, 26.0);
    const double fw = in.w / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, in.y + 12.0, fw, in.h - 24.0}, id + ".attack", "A", "Attack", true, vunoBlue,
                         [](double v) { return formatMsExp(v, 0.001, 3.501, 2.5); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y + 12.0, fw, in.h - 24.0}, id + ".decay", "D", "Decay", true, vunoBlue,
                         [](double v) { return formatMsExp(v, 0.005, 5.505, 2.5); });
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, in.y + 12.0, fw, in.h - 24.0}, id + ".sustain", "S", "Sustain", true, vunoBlue);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, in.y + 12.0, fw, in.h - 24.0}, id + ".release", "R", "Release", true, vunoBlue,
                         [](double v) { return formatMsExp(v, 0.005, 5.505, 2.5); });
  }

  // --- BOTTOM DECK: CHORUS & UNISON + [EXT] / [EXTENDED >] ---
  const RectF cBot{r.x, mainY + mainH + gap, r.w, botH};
  drawSectionWithTip(ctx, rt, cBot, "CHORUS & UNISON",
                     tr("MN3009 dual analog Bucket-Brigade Delay (BBD) stereo chorus, unison & EXTENDED mode",
                        "Podwójny analogowy stereo chorus BBD MN3009, tryb Unison oraz moduł EXTENDED"), vunoBlue);
  {
    const RectF in = cBot.inset(10.0, 22.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y + 4.0, 260.0, 36.0}, id + ".chorusMode", "",
                            {{"0", "OFF"}, {"1", "CHORUS I"}, {"2", "CHORUS II"}, {"3", "I + II"}},
                            false, tr("Analog stereo BBD Chorus MN3009", "Analogowy stereo BBD Chorus MN3009"), 0xFFF59E0Bu);
    drawAndRegisterSwitch(ctx, rt, {in.x + 270.0, in.y + 6.0, 96.0, 34.0}, id + ".bbdNoise", "",
                          tr("Authentic BBD MN3009 clock hiss", "Autentyczny szum zegara BBD MN3009"), vunoBlue, "BBD HISS", "CLEAN");
    drawAndRegisterSwitch(ctx, rt, {in.x + 374.0, in.y + 6.0, 86.0, 34.0}, id + ".unison", "",
                          tr("Unison mode (stack all voices)", "Tryb Unison (wszystkie głosy razem)"), vunoRed, "UNISON", "UNISON");
    drawAndRegisterSelector(ctx, rt, {in.x + 468.0, in.y + 4.0, 126.0, 36.0}, id + ".unisonMode", "",
                            {{"mono", "MONO"}, {"poly", "POLY"}}, false, tr("Unison voicing mode", "Zachowanie Unison"), vunoBlue);
    drawAndRegisterFader(ctx, rt, {in.x + 606.0, in.y + 12.0, 150.0, 20.0}, id + ".unisonDetune", "",
                         tr("Unison Detune", "Rozstrojenie Unison (Detune)"), false, vunoBlue);
    char detBuf[24]{};
    std::snprintf(detBuf, sizeof(detBuf), "DET %d%%", static_cast<int>(std::llround(model_.getNum(id, "unisonDetune", 0.25) * 100.0)));
    drawText(ctx, themes_.makeMonoFont(8.8f, true), detBuf, in.x + 762.0, in.y + 22.0, 68.0, rt.colors.text, TextAlign::Left);

    // EXTENDED bypass toggle + [EXTENDED >] full deck button on far right
    const bool extOn = model_.getBool(id, "extEnabled", false);
    drawAndRegisterActionButton(ctx, rt, {in.right() - 178.0, in.y + 8.0, 68.0, 28.0}, "vuno.ext.en",
                                extOn ? "EXT: ON" : "EXT: OFF", extOn, 0xFF38BDF8u,
                                tr("VU106 EXTENDED Master Bypass", "Główny przełącznik VU106 EXTENDED"),
                                tr("OFF = bit-exact classic VU106 DSP · ON = Filter ADSR, Sub Shape, Drive, Spread, Glide & Chorus Mix",
                                   "WYŁ = bitowo identyczny klasyczny VU106 · WŁ = Filter ADSR, Sub Shape, Drive, Spread, Glide i Chorus Mix"),
                                [this, id, extOn]() {
                                  model_.setInstrumentParam(id, "extEnabled", Dsp::ParamVal::fromBool(!extOn));
                                }, 8.2f, true);
    drawAndRegisterActionButton(ctx, rt, {in.right() - 104.0, in.y + 8.0, 104.0, 28.0}, "vuno.ext.open",
                                "EXTENDED >", extOn, vunoRed,
                                tr("Open VU106 EXTENDED Deck", "Otwórz widok VU106 EXTENDED"),
                                tr("Dedicated Filter ADSR, DCO Fatness & Glide, VCF Drive & Bass Comp, Extended BBD Chorus",
                                   "Dedykowany Filter ADSR, DCO Fatness i Glide, VCF Drive i Bass Comp, Rozszerzony BBD Chorus"),
                                [this]() { setVunoExtendedView(true); }, 8.4f, true);
  }
}

void UiApp::renderVuno106ExtendedPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "vuno106";
  const uint32_t vunoRed = 0xFFEF476Fu;
  const uint32_t vunoBlue = 0xFF4895EFu;
  const uint32_t extCyan = 0xFF38BDF8u;
  const double gap = rt.panelGap;
  const bool extOn = model_.getBool(id, "extEnabled", false);

  // Header strip
  const RectF hdr{r.x, r.y, r.w, 30.0};
  ctx.set_fill_style(col(0xFF0E131Du));
  ctx.fill_round_rect(hdr.x, hdr.y, hdr.w, hdr.h, 5.0);
  ctx.set_stroke_style(col(ThemeEngine::withAlpha(extOn ? extCyan : vunoBlue, 180)));
  ctx.set_stroke_width(1.0);
  if (rt.skin) rt.skin->inset(ctx, rt, hdr, Skin::Spot::Well);
  if (!(rt.skin && rt.skin->frameless)) ctx.stroke_round_rect(hdr.x + 0.5, hdr.y + 0.5, hdr.w - 1.0, hdr.h - 1.0, 5.0);
  drawText(ctx, themes_.makeMonoFont(10.0f, true), "VU106  ·  EXTENDED DECK",
           hdr.x + 12.0, hdr.cy(), 260.0, extOn ? extCyan : rt.colors.text, TextAlign::Left);
  drawText(ctx, themes_.makeSansFont(9.0f, false),
           extOn ? tr("Extended DSP ACTIVE — 4 modulation & tone expansion blocks", "Rozszerzone DSP AKTYWNE — 4 bloki brzmieniowe i obwiedni")
                 : tr("BYPASSED (bit-exact classic VU106) — enable EXT: ON to hear changes", "OBEJŚCIE (bitowo klasyczny VU106) — włącz EXT: ON aby usłyszeć zmiany"),
           hdr.x + 250.0, hdr.cy(), hdr.w - 490.0, extOn ? 0xFF7DD3FCu : rt.colors.dim, TextAlign::Left);

  drawAndRegisterActionButton(ctx, rt, {hdr.right() - 224.0, hdr.y + 4.0, 76.0, 22.0}, "vuno.ext.en2",
                              extOn ? "EXT: ON" : "EXT: OFF", extOn, 0xFF22C55Eu,
                              tr("Enable / bypass VU106 EXTENDED DSP", "Włącz / wyłącz DSP VU106 EXTENDED"), "",
                              [this, id, extOn]() { model_.setInstrumentParam(id, "extEnabled", Dsp::ParamVal::fromBool(!extOn)); }, 8.4f, true);
  drawAndRegisterActionButton(ctx, rt, {hdr.right() - 142.0, hdr.y + 4.0, 68.0, 22.0}, "vuno.ext.rst",
                              "RESET", false, 0xFFF59E0Bu,
                              tr("Reset all EXTENDED parameters to neutral defaults", "Przywróć wszystkie parametry EXTENDED do domyślnych"), "",
                              [this]() { pushUndoSnapshot(); model_.resetVunoExtended(); }, 8.2f, true);
  drawAndRegisterActionButton(ctx, rt, {hdr.right() - 68.0, hdr.y + 4.0, 62.0, 22.0}, "vuno.ext.close",
                              "BACK [X]", false, vunoRed,
                              tr("Return to main VU106 faceplate (Esc)", "Wróć do głównego panelu VU106 (Esc)"), "",
                              [this]() { setVunoExtendedView(false); }, 8.2f, true);

  // Body: Left BASIC quick column (25%) + Right 2x2 EXTENDED grid (75%)
  const double bodyY = hdr.bottom() + gap;
  const double bodyH = r.bottom() - bodyY;
  const double leftW = (r.w - gap) * 0.26;
  const double rightW = r.w - gap - leftW;

  const RectF cBasic{r.x, bodyY, leftW, bodyH};
  drawSectionCard(ctx, themes_, rt, cBasic, "BASIC (QUICK)", vunoBlue);
  {
    const RectF in = cBasic.inset(8.0, 26.0);
    const double rowH = (in.h - 46.0) * 0.5;
    const double kw = in.w / 2.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw, rowH}, id + ".cutoff", "FREQ", tr("IR3109 filter cutoff", "Odcięcie filtra IR3109"), false, vunoRed,
                        [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y, kw, rowH}, id + ".resonance", "RES", tr("IR3109 resonance", "Rezonans IR3109"), false, vunoRed);
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + rowH, kw, rowH}, id + ".envAmt", "ENV AMT", tr("Filter envelope amount", "Głębokość obwiedni filtra"), false, vunoRed);
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y + rowH, kw, rowH}, id + ".subLevel", "SUB LVL", tr("Sub-oscillator level", "Poziom sub-oscylatora"), false, vunoBlue);
    drawAndRegisterSelector(ctx, rt, {in.x, in.bottom() - 38.0, in.w, 34.0}, id + ".chorusMode", "CHORUS",
                            {{"0", "OFF"}, {"1", "I"}, {"2", "II"}, {"3", "I+II"}}, false, "BBD Chorus", 0xFFF59E0Bu);
  }

  const double rx0 = cBasic.right() + gap;
  const double colW = (rightW - gap) * 0.5;
  const double rowH = (bodyH - gap) * 0.5;
  const RectF b1{rx0, bodyY, colW, rowH};
  const RectF b2{rx0 + colW + gap, bodyY, colW, rowH};
  const RectF b3{rx0, bodyY + rowH + gap, colW, rowH};
  const RectF b4{rx0 + colW + gap, bodyY + rowH + gap, colW, rowH};

  // Block 1: Dedicated Filter ADSR
  drawSectionWithTip(ctx, rt, b1, "1. DEDICATED FILTER ADSR",
                     tr("Independent 4-stage filter envelope decoupled from VCA ADSR", "Niezależna 4-etapowa obwiednia filtra rozdzielona od obwiedni VCA"), vunoRed);
  {
    const RectF in = b1.inset(8.0, 26.0);
    drawAndRegisterSwitch(ctx, rt, {in.x, in.y, 112.0, 32.0}, id + ".extFltEnvOn", "",
                          tr("Use dedicated Filter ADSR instead of shared VCA ADSR", "Użyj osobnej obwiedni filtra zamiast współdzielonej z VCA"),
                          vunoRed, "FLT ENV ON", "SHARED ENV");
    const double fy = in.y + 36.0;
    const double fh = std::max(80.0, in.bottom() - fy);
    const double fw = in.w / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".extFltAttack", "A", "Filter Attack", true, vunoRed,
                         [](double v) { return formatMsExp(v, 0.001, 3.501, 2.5); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".extFltDecay", "D", "Filter Decay", true, vunoRed,
                         [](double v) { return formatMsExp(v, 0.005, 5.505, 2.5); });
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".extFltSustain", "S", "Filter Sustain", true, vunoRed);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, fy, fw, fh}, id + ".extFltRelease", "R", "Filter Release", true, vunoRed,
                         [](double v) { return formatMsExp(v, 0.005, 5.505, 2.5); });
  }

  // Block 2: DCO Fatness & Glide
  drawSectionWithTip(ctx, rt, b2, "2. DCO FATNESS & GLIDE",
                     tr("Extended sub-oscillator waveshapes, stereo poly voice spread & portamento glide",
                        "Dodatkowe kształty sub-oscylatora, rozrzut stereo głosów i płynne portamento"), extCyan);
  {
    const RectF in = b2.inset(8.0, 26.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 36.0}, id + ".extSubShape", "SUB OSCILLATOR SHAPE",
                            {{"square", "SQR -1"}, {"tri", "TRI -1"}, {"saw", "SAW -1"}, {"sub2", "SUB -2 OCT"}},
                            false, tr("Sub-oscillator waveform", "Kształt sub-oscylatora"), extCyan);
    const double ky = in.y + 46.0;
    const double kh = std::max(72.0, in.bottom() - ky);
    const double kw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, kw, kh}, id + ".extVoiceSpread", "VOICE SPREAD",
                        tr("Stereo voice pan & micro-detune width", "Rozrzut stereo i subtelne rozstrojenie głosów"), false, extCyan);
    drawAndRegisterKnob(ctx, rt, {in.x + kw, ky, kw, kh}, id + ".extGlideMs", "GLIDE",
                        tr("Poly/mono portamento glide time (ms)", "Czas płynnego przejścia wysokości (ms)"), false, extCyan,
                        [](double v) {
                          char b[16]{};
                          std::snprintf(b, sizeof(b), "%.0fms", v);
                          return std::string(b);
                        });
  }

  // Block 3: Filter Drive & Bass Comp
  drawSectionWithTip(ctx, rt, b3, "3. FILTER DRIVE & BASS COMP",
                     tr("Pre-filter OTA analog overdrive and low-end resonance loss compensation",
                        "Przesterowanie wejścia OTA filtra oraz kompensacja ubytku basu przy rezonansie"), 0xFFF59E0Bu);
  {
    const RectF in = b3.inset(12.0, 30.0);
    const double kw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw, in.h}, id + ".extVcfDrive", "VCF DRIVE",
                        tr("Pre-VCF analog OTA saturation", "Nasycenie analogowe przed filtrem VCF"), false, 0xFFF59E0Bu);
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y, kw, in.h}, id + ".extBassComp", "BASS COMP",
                        tr("Restores low-end weight at high filter resonance", "Odzyskuje dół pasma przy wysokim rezonansie filtra"), false, 0xFFF59E0Bu);
  }

  // Block 4: Extended BBD Chorus
  drawSectionWithTip(ctx, rt, b4, "4. EXTENDED BBD CHORUS",
                     tr("Continuous wet/dry blend and stereo width control for the MN3009 BBD chorus",
                        "Płynny balans Wet/Dry oraz szerokość stereo dla analogowego chorusa BBD MN3009"), vunoBlue);
  {
    const RectF in = b4.inset(12.0, 30.0);
    const double kw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw, in.h}, id + ".extChorusMix", "CHORUS MIX",
                        tr("Wet/dry mix of the BBD chorus stage", "Balans sygnału mokrego chorusa BBD"), false, vunoBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y, kw, in.h}, id + ".extChorusWidth", "STEREO WIDTH",
                        tr("Mono-to-ultra-wide stereo spread of BBD chorus", "Szerokość pola stereo chorusa BBD"), false, vunoBlue);
  }
}

// ============================================================================
// 3. CARP 26 — Balanced 2-Row Semi-Modular Console (All 27 Faders, Zero Overlap!)
// ============================================================================

void UiApp::renderCcarp2600Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "carp2600";
  const uint32_t carpOrange = 0xFFFB8500u;
  const double gap = rt.panelGap;
  const double topH = (r.h - gap) * 0.49;
  const double botH = r.h - gap - topH;

  // TOP ROW: VCO 1 (22%) | VCO 2 (31%) | VCO 3 & S&H / NOISE (47%)
  const double topW = r.w - 2.0 * gap;
  const double w1 = topW * 0.22;
  const double w2 = topW * 0.31;
  const double w3 = topW - w1 - w2;

  const RectF cV1{r.x, r.y, w1, topH};
  const RectF cV2{cV1.right() + gap, r.y, w2, topH};
  const RectF cV3{cV2.right() + gap, r.y, w3, topH};

  auto coarseFmt = [](double v) -> std::string {
    char b[16]{};
    std::snprintf(b, sizeof(b), "%+d", static_cast<int>(std::llround(v)));
    return b;
  };
  auto fineFmt = [](double v) -> std::string {
    char b[16]{};
    std::snprintf(b, sizeof(b), "%+.2f", v);
    return b;
  };

  // --- VCO 1 ---
  drawSectionCard(ctx, themes_, rt, cV1, "VCO 1", carpOrange);
  {
    const RectF in = cV1.inset(8.0, 26.0);
    const double fw = 48.0;
    drawAndRegisterFader(ctx, rt, {in.x, in.y, fw, in.h}, id + ".vco1Coarse", "COARSE", tr("VCO 1 pitch (-24..+24 st)", "Strój VCO 1 (-24..+24)"), true, carpOrange, coarseFmt);
    drawAndRegisterFader(ctx, rt, {in.x + fw + 2.0, in.y, fw, in.h}, id + ".vco1Fine", "FINE", "Dostrojenie VCO 1", true, carpOrange, fineFmt);
    const double rx = in.x + 2.0 * fw + 10.0;
    const double rw = std::max(54.0, in.right() - rx);
    drawAndRegisterSelector(ctx, rt, {rx, in.y + 10.0, rw, 94.0}, id + ".vco1Wave", "WAVE",
                            {{"0", "SAW"}, {"1", "SQR"}, {"2", "PLS"}}, true, tr("VCO 1 waveform", "Kształt fali VCO 1"), carpOrange);
    drawAndRegisterSwitch(ctx, rt, {rx, in.y + 124.0, rw, 40.0}, id + ".vco1LfMode", "LF MODE",
                          tr("Low-frequency mode (LFO)", "Tryb niskich częstotliwości (LFO)"), carpOrange);
  }

  // --- VCO 2 (FM / PWM / SYNC) ---
  drawSectionCard(ctx, themes_, rt, cV2, "VCO 2 (FM / PWM / SYNC)", carpOrange);
  {
    const RectF in = cV2.inset(8.0, 26.0);
    const double rightW = 84.0;
    const double fw = (in.w - rightW - 8.0) / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, in.y, fw, in.h}, id + ".vco2Coarse", "COARSE", tr("VCO 2 pitch", "Strój VCO 2"), true, carpOrange, coarseFmt);
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y, fw, in.h}, id + ".vco2Fine", "FINE", "Dostrojenie VCO 2", true, carpOrange, fineFmt);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, in.y, fw, in.h}, id + ".vco2Pw", "PW", tr("VCO 2 pulse width", "Szerokość impulsu VCO 2"), true, carpOrange);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, in.y, fw, in.h}, id + ".vco2FmAmt", "ADSR FM", "Modulacja FM z ADSR", true, carpOrange);
    const double rx = in.right() - rightW;
    drawAndRegisterSelector(ctx, rt, {rx, in.y + 6.0, rightW, 114.0}, id + ".vco2Wave", "WAVE",
                            {{"0", "SAW"}, {"1", "TRI"}, {"2", "PLS"}, {"3", "SQR"}}, true, tr("VCO 2 waveform", "Kształt fali VCO 2"), carpOrange);
    drawAndRegisterSwitch(ctx, rt, {rx, in.y + 132.0, rightW, 40.0}, id + ".vco2Sync", "SYNC", "Hard Sync VCO 2 → VCO 1", carpOrange);
  }

  // --- VCO 3 & S&H / NOISE (All 5 faders on ONE clean horizontal row — zero orphan!) ---
  drawSectionCard(ctx, themes_, rt, cV3, "VCO 3 · SAMPLE & HOLD · NOISE", carpOrange);
  {
    const RectF in = cV3.inset(8.0, 26.0);
    const double ctrlColW = 148.0;
    const double fw = (in.w - ctrlColW - 10.0) / 5.0;
    const bool shSynced = model_.getBool(id, "shSync", false);

    drawAndRegisterFader(ctx, rt, {in.x, in.y, fw, in.h}, id + ".vco3Coarse", "VCO3", tr("VCO 3 pitch", "Strój VCO 3"), true, carpOrange, coarseFmt);
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y, fw, in.h}, id + ".vco3Fine", "FINE", "Dostrojenie VCO 3", true, carpOrange, fineFmt);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, in.y, fw, in.h}, id + ".shRate", "S&H CLK", tr("Sample & Hold clock rate", "Zegar Sample & Hold"), true, carpOrange,
                         [shSynced](double v) { return shSynced ? formatBpmDivision(v) : formatLfoHzRange(v, 0.25, 20.0); });
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, in.y, fw, in.h}, id + ".shVcoMod", "S&H→VCO", "Modulacja S&H na VCO", true, carpOrange);
    drawAndRegisterFader(ctx, rt, {in.x + 4.0 * fw, in.y, fw, in.h}, id + ".shFilterMod", "S&H→VCF", "Modulacja S&H na filtr", true, carpOrange);

    const double rx = in.right() - ctrlColW;
    drawAndRegisterSelector(ctx, rt, {rx, in.y + 4.0, ctrlColW, 40.0}, id + ".vco3Wave", "VCO 3 WAVE",
                            {{"0", "SAW"}, {"1", "PLS"}, {"2", "TRI"}}, false, tr("VCO 3 waveform", "Kształt fali VCO 3"), carpOrange);
    drawAndRegisterSwitch(ctx, rt, {rx, in.y + 56.0, ctrlColW * 0.48, 38.0}, id + ".vco3LfMode", "LF/CLK",
                          tr("VCO 3 LFO / Clock mode", "Tryb LFO / Zegar VCO 3"), carpOrange);
    drawSyncChip(*this, ctx, rt, {rx + ctrlColW * 0.52, in.y + 58.0, ctrlColW * 0.48, 22.0}, id + ".shSync", carpOrange);
    drawAndRegisterSelector(ctx, rt, {rx, in.y + 114.0, ctrlColW, 42.0}, id + ".noiseColor", "NOISE COLOR",
                            {{"white", "WHITE"}, {"pink", "PINK"}}, false, "Barwa generatora szumu", carpOrange);
  }

  // BOTTOM ROW: MIXER & VCF (52%) | ADSR · AR · VCA · SPRING (48%)
  const double botY = r.y + topH + gap;
  const double wMix = (r.w - gap) * 0.52;
  const double wEnv = r.w - gap - wMix;
  const RectF cBotL{r.x, botY, wMix, botH};
  const RectF cBotR{cBotL.right() + gap, botY, wEnv, botH};

  // --- MIXER & FILTER ---
  drawSectionWithTip(ctx, rt, cBotL, "AUDIO MIXER & FILTER",
                     tr("4012 discrete ladder / 4072 24dB/oct resonant VCF & 5-input mixer", "Dyskretny drabinkowy 4012 / 24dB/okt rezonansowy VCF 4072 i 5-wejściowy mikser"), carpOrange);
  {
    const RectF in = cBotL.inset(8.0, 26.0);
    struct FSpec { const char* key; const char* lbl; const char* tip; };
    const FSpec fs[10] = {
        {"vco1Level", "VCO 1", tr("VCO 1 level", "Poziom VCO 1")},
        {"vco2Level", "VCO 2", tr("VCO 2 level", "Poziom VCO 2")},
        {"vco3Level", "VCO 3", tr("VCO 3 level", "Poziom VCO 3")},
        {"ringModLevel", "RING", tr("Ring modulator VCO1×VCO2", "Modulator pierścieniowy VCO1×VCO2")},
        {"noiseLevel", "NOISE", tr("Noise level", "Poziom szumu")},
        {"cutoff", "FREQ", tr("4012/4072 filter cutoff", "Odcięcie filtra 4012/4072")},
        {"resonance", "RES", tr("Filter resonance", "Rezonans filtra")},
        {"vcfAdsrAmt", "ADSR", tr("ADSR envelope depth to VCF", "Głębokość obwiedni ADSR na filtr")},
        {"vcfVco2Fm", "VCO2 FM", "Audio-rate FM filtra z VCO 2"},
        {"kbdTrack", "KBD", tr("Filter keyboard tracking", "Śledzenie klawiatury na filtrze")},
    };
    const double fw = in.w / 10.0;
    for (int i = 0; i < 10; ++i) {
      std::function<std::string(double)> fmt = nullptr;
      if (i == 5) fmt = [](double v) { return formatHzRange(v, 30.0, 16000.0); };
      drawAndRegisterFader(ctx, rt, {in.x + i * fw, in.y, fw, in.h}, id + "." + fs[i].key, fs[i].lbl,
                           fs[i].tip, true, carpOrange, fmt);
    }
  }

  // --- ADSR · AR · VCA · SPRING ---
  drawSectionCard(ctx, themes_, rt, cBotR, "ADSR · AR ENVELOPES · VCA · SPRING TANK", carpOrange);
  {
    const RectF in = cBotR.inset(8.0, 26.0);
    const double rightSideW = 190.0;
    const double fw = (in.w - rightSideW - 10.0) / 6.0;
    const char* eKeys[6] = {"adsrAttack", "adsrDecay", "adsrSustain", "adsrRelease", "arAttack", "arRelease"};
    const char* eLbls[6] = {"A", "D", "S", "R", "AR A", "AR R"};
    for (int i = 0; i < 6; ++i) {
      std::function<std::string(double)> fmt = nullptr;
      if (i == 0) fmt = [](double v) { return formatMsExp(v, 0.002, 3.502, 2.4); };
      else if (i == 1 || i == 3) fmt = [](double v) { return formatMsExp(v, 0.006, 5.006, 2.4); };
      else if (i == 4) fmt = [](double v) { return formatMsExp(v, 0.002, 3.002, 2.3); };
      else if (i == 5) fmt = [](double v) { return formatMsExp(v, 0.006, 4.506, 2.3); };
      drawAndRegisterFader(ctx, rt, {in.x + i * fw, in.y, fw, in.h}, id + "." + eKeys[i], eLbls[i],
                           std::string(tr("Envelope ", "Obwiednia ")) + eLbls[i], true, carpOrange, fmt);
    }

    const double rx = in.right() - rightSideW;
    drawAndRegisterSelector(ctx, rt, {rx, in.y + 4.0, rightSideW, 38.0}, id + ".vcaSource", "VCA ENVELOPE",
                            {{"adsr", "ADSR"}, {"ar", "AR"}}, false, tr("Select VCA controlling envelope", "Wybór obwiedni sterującej VCA"), carpOrange);

    const double kw = rightSideW / 2.0;
    drawAndRegisterKnob(ctx, rt, {rx, in.y + 52.0, kw, 84.0}, id + ".portamento", "PORTA", tr("Portamento time", "Czas portamento"), false, carpOrange);
    drawAndRegisterKnob(ctx, rt, {rx + kw, in.y + 52.0, kw, 84.0}, id + ".springMix", "SPRING", tr("3-spring mechanical reverb tank", "3-sprężynowy pogłos mechaniczny"), false, carpOrange);
    drawAndRegisterKnob(ctx, rt, {rx, in.y + 142.0, kw, 82.0}, id + ".vcfDirect", "VCF DIR",
                        tr("Parallel direct VCF to Output Mixer & Spring (bypassing VCA)", "Równoległy sygnał VCF do miksera i sprężyny (z pominięciem VCA)"), false, carpOrange);
    drawAndRegisterKnob(ctx, rt, {rx + kw, in.y + 142.0, kw, 82.0}, id + ".masterVol", "VOLUME", tr("Master output level", "Poziom wyjściowy"), false, carpOrange);
  }
}

} // namespace VibeVolt::Ui
