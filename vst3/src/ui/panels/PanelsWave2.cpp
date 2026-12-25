#include "../UiApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace VibeVolt::Ui {

namespace {

void drawSyncChipW2(UiApp& app,
                    BLContext& ctx,
                    const ResolvedTheme& rt,
                    const RectF& r,
                    const std::string& syncCid,
                    uint32_t accent) {
  const bool on = app.model().getCanonicalNormalized(syncCid) >= 0.5;
  app.drawAndRegisterActionButton(ctx, rt, r, syncCid, "SYNC", on, accent,
                                  "BPM Sync", "Synchronizuj z tempem BPM",
                                  [&app, syncCid, on]() {
                                    app.model().setCanonicalNormalized(syncCid, on ? 0.0 : 1.0);
                                  },
                                  7.4f, true);
}

std::string fmtSemi(double v) {
  char b[16]{};
  std::snprintf(b, sizeof(b), "%+dst", static_cast<int>(std::llround(v)));
  return b;
}

std::string fmtFine(double v) {
  char b[16]{};
  std::snprintf(b, sizeof(b), "%+.2f", v);
  return b;
}

} // namespace

// ============================================================================
// 4. Prompt-5 (5-Voice Poly-Mod + Hard Sync + SSM/CEM)
// ============================================================================

void UiApp::renderProfit5Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "profit5";
  const uint32_t acc = rt.colors.accent;
  const double gap = rt.panelGap;
  const double topH = (r.h - gap) * 0.51;
  const double botH = r.h - gap - topH;

  // TOP ROW: POLY-MOD (22%) | LFO & WHEEL (26%) | OSC A (25%) | OSC B (27%)
  const double tw = r.w - 3.0 * gap;
  const double wPm = tw * 0.22;
  const double wLf = tw * 0.26;
  const double wOa = tw * 0.24;
  const double wOb = tw - wPm - wLf - wOa;

  const RectF cPm{r.x, r.y, wPm, topH};
  const RectF cLf{cPm.right() + gap, r.y, wLf, topH};
  const RectF cOa{cLf.right() + gap, r.y, wOa, topH};
  const RectF cOb{cOa.right() + gap, r.y, wOb, topH};

  // POLY-MOD
  drawSectionCard(ctx, themes_, rt, cPm, "POLY-MOD", acc);
  {
    const RectF in = cPm.inset(8.0, 26.0);
    const double hw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, hw, 86.0}, id + ".polyFltEnvAmt", "FILT ENV", tr("Filter envelope depth in Poly-Mod", "Głębokość obwiedni filtra w Poly-Mod"));
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y, hw, 86.0}, id + ".polyOscBAmt", "OSC B", tr("OSC B modulation depth", "Głębokość modulacji z OSC B"));
    const double sw = in.w / 3.0;
    const double sy = in.y + 106.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, sy, sw, 42.0}, id + ".polyDestFreqA", "FREQ A", tr("Poly-Mod target: OSC A frequency", "Cel Poly-Mod: Częstotliwość OSC A"));
    drawAndRegisterSwitch(ctx, rt, {in.x + sw, sy, sw, 42.0}, id + ".polyDestPwA", "PW A", tr("Poly-Mod target: OSC A pulse width", "Cel Poly-Mod: Szerokość impulsu OSC A"));
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * sw, sy, sw, 42.0}, id + ".polyDestFilter", "FILTER", tr("Poly-Mod target: Filter cutoff", "Cel Poly-Mod: Filtr"));
  }

  // LFO & WHEEL-MOD
  drawSectionCard(ctx, themes_, rt, cLf, "LFO & WHEEL-MOD", acc);
  {
    const RectF in = cLf.inset(8.0, 26.0);
    const bool synced = model_.getBool(id, "lfoSync", false);
    drawSyncChipW2(*this, ctx, rt, {in.right() - 46.0, in.y - 2.0, 46.0, 17.0}, id + ".lfoSync", acc);
    const double kw = in.w * 0.34;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 6.0, kw, 84.0}, id + ".lfoRate", "RATE", tr("LFO rate", "Częstotliwość LFO"), false, 0,
                        [synced](double v) { return synced ? formatBpmDivision(v) : formatLfoHzRange(v, 0.15, 15.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y + 6.0, kw, 84.0}, id + ".lfoInitialAmt", "INIT AMT", tr("Initial LFO modulation depth", "Początkowa głębokość LFO"));
    drawAndRegisterSelector(ctx, rt, {in.x + 2.0 * kw + 4.0, in.y + 22.0, in.w - 2.0 * kw - 4.0, 62.0}, id + ".lfoShape", "SHAPE",
                            {{"saw", "SAW"}, {"tri", "TRI"}, {"square", "SQR"}}, true, tr("LFO waveform", "Kształt fali LFO"));

    const double sw = in.w / 4.0;
    const double sy = in.y + 108.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, sy, sw, 42.0}, id + ".wheelDestFreqA", "FREQ A", "Wheel → Freq A");
    drawAndRegisterSwitch(ctx, rt, {in.x + sw, sy, sw, 42.0}, id + ".wheelDestFreqB", "FREQ B", "Wheel → Freq B");
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * sw, sy, sw, 42.0}, id + ".wheelDestPw", "PW A+B", "Wheel → PW");
    drawAndRegisterSwitch(ctx, rt, {in.x + 3.0 * sw, sy, sw, 42.0}, id + ".wheelDestFilter", "FILTER", "Wheel → Filter");
  }

  // OSC A
  drawSectionCard(ctx, themes_, rt, cOa, "OSCILLATOR A", acc);
  {
    const RectF in = cOa.inset(8.0, 26.0);
    const double hw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, hw, 88.0}, id + ".oscAFreq", "FREQ", tr("OSC A pitch (-24..+24 st)", "Strój OSC A (-24..+24)"), true, 0, fmtSemi);
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y, hw, 88.0}, id + ".oscAPw", "PW", tr("OSC A pulse width", "Szerokość impulsu OSC A"));
    const double sw = in.w / 3.0;
    const double sy = in.y + 108.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, sy, sw, 42.0}, id + ".oscASaw", "SAW", tr("OSC A sawtooth", "Piła OSC A"));
    drawAndRegisterSwitch(ctx, rt, {in.x + sw, sy, sw, 42.0}, id + ".oscAPulse", "PULSE", tr("OSC A pulse", "Prostokąt OSC A"));
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * sw, sy, sw, 42.0}, id + ".oscASync", "SYNC", "Hard Sync OSC A → B", 0xFFF59E0Bu);
  }

  // OSC B
  drawSectionCard(ctx, themes_, rt, cOb, "OSCILLATOR B", acc);
  {
    const RectF in = cOb.inset(8.0, 26.0);
    const double kw = in.w / 3.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, kw, 86.0}, id + ".oscBFreq", "FREQ", tr("OSC B pitch", "Strój OSC B"), true, 0, fmtSemi);
    drawAndRegisterKnob(ctx, rt, {in.x + kw, in.y, kw, 86.0}, id + ".oscBFine", "FINE", "Dostrojenie OSC B", true, 0, fmtFine);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * kw, in.y, kw, 86.0}, id + ".oscBPw", "PW", tr("OSC B pulse width", "Szerokość impulsu OSC B"));
    const double sw = in.w / 5.0;
    const double sy = in.y + 108.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, sy, sw, 42.0}, id + ".oscBSaw", "SAW", tr("OSC B sawtooth", "Piła OSC B"));
    drawAndRegisterSwitch(ctx, rt, {in.x + sw, sy, sw, 42.0}, id + ".oscBTri", "TRI", tr("OSC B triangle", "Trójkąt OSC B"));
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * sw, sy, sw, 42.0}, id + ".oscBPulse", "PULSE", tr("OSC B pulse", "Prostokąt OSC B"));
    drawAndRegisterSwitch(ctx, rt, {in.x + 3.0 * sw, sy, sw, 42.0}, id + ".oscBLowFreq", "-5 OCT", tr("Drops OSC B by 5 octaves (1/32x · LFO range)", "Obniża OSC B o 5 oktaw (1/32× · zakres LFO)"));
    drawAndRegisterSwitch(ctx, rt, {in.x + 4.0 * sw, sy, sw, 42.0}, id + ".oscBKbd", "KBD", tr("OSC B keyboard tracking", "Śledzenie klawiatury OSC B"));
  }

  // BOTTOM ROW: MIXER (19%) | FILTER & ENV (42%) | AMP & UNISON/OUT (39%)
  const double by = r.y + topH + gap;
  const double bw = r.w - 2.0 * gap;
  const double wMx = bw * 0.19;
  const double wFl = bw * 0.42;
  const double wAm = bw - wMx - wFl;
  const RectF cMx{r.x, by, wMx, botH};
  const RectF cFl{cMx.right() + gap, by, wFl, botH};
  const RectF cAm{cFl.right() + gap, by, wAm, botH};

  drawSectionCard(ctx, themes_, rt, cMx, "MIXER", acc);
  {
    const RectF in = cMx.inset(8.0, 26.0);
    const double hw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 6.0, hw, 86.0}, id + ".oscALevel", "OSC A", tr("OSC A level", "Poziom OSC A"));
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + 6.0, hw, 86.0}, id + ".oscBLevel", "OSC B", tr("OSC B level", "Poziom OSC B"));
    drawAndRegisterKnob(ctx, rt, {in.cx() - hw * 0.5, in.y + 106.0, hw, 86.0}, id + ".noiseLevel", "NOISE", tr("Noise level", "Poziom szumu"));
  }

  drawSectionWithTip(ctx, rt, cFl, "FILTER & ENVELOPE",
                     tr("SSM2040 Rev 2 / CEM3320 Rev 3 4-pole resonant filter & ADSR", "4-biegunowy filtr rezonansowy SSM2040 Rev 2 / CEM3320 Rev 3 i obwiednia ADSR"), acc);
  {
    const RectF in = cFl.inset(8.0, 26.0);
    const double cw4 = in.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 4.0, cw4, 86.0}, id + ".cutoff", "CUTOFF", tr("Filter cutoff", "Odcięcie filtra"), false, 0,
                        [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, in.y + 4.0, cw4, 86.0}, id + ".resonance", "RESON", tr("Filter resonance", "Rezonans filtra"));
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, in.y + 4.0, cw4, 86.0}, id + ".fltEnvAmt", "ENV AMT", tr("Filter contour / envelope amount", "Głębokość obwiedni filtra"));
    drawAndRegisterSwitch(ctx, rt, {in.x + 3.0 * cw4 + 8.0, in.y + 22.0, cw4 - 16.0, 42.0}, id + ".kbdTrack", "KEYBD", tr("Keyboard tracking", "Śledzenie klawiatury"));

    const double ry2 = in.y + 106.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ry2, cw4, 86.0}, id + ".fltAttack", "ATK", tr("Filter attack", "Atak filtra"), false, 0, [](double v) { return formatMsExp(v, 0.002, 4.502, 2.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ry2, cw4, 86.0}, id + ".fltDecay", "DEC", "Opadek filtra", false, 0, [](double v) { return formatMsExp(v, 0.006, 6.006, 2.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ry2, cw4, 86.0}, id + ".fltSustain", "SUS", "Sustain filtra");
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ry2, cw4, 86.0}, id + ".fltRelease", "REL", "Release filtra", false, 0, [](double v) { return formatMsExp(v, 0.006, 6.006, 2.4); });
  }

  drawSectionCard(ctx, themes_, rt, cAm, "AMPLIFIER · UNISON · OUTPUT", acc);
  {
    const RectF in = cAm.inset(8.0, 26.0);
    const double cw4 = in.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 4.0, cw4, 86.0}, id + ".ampAttack", "ATK", tr("Loudness attack", "Atak wzmacniacza"), false, 0, [](double v) { return formatMsExp(v, 0.002, 4.002, 2.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, in.y + 4.0, cw4, 86.0}, id + ".ampDecay", "DEC", "Opadek wzmacniacza", false, 0, [](double v) { return formatMsExp(v, 0.006, 6.006, 2.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, in.y + 4.0, cw4, 86.0}, id + ".ampSustain", "SUS", "Sustain wzmacniacza");
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, in.y + 4.0, cw4, 86.0}, id + ".ampRelease", "REL", "Release wzmacniacza", false, 0, [](double v) { return formatMsExp(v, 0.006, 6.006, 2.4); });

    const double ry2 = in.y + 106.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, ry2 + 4.0, cw4 * 0.9, 36.0}, id + ".unison", "UNISON", tr("Unison mode", "Tryb Unison"));
    drawAndRegisterSelector(ctx, rt, {in.x, ry2 + 48.0, cw4 * 0.95, 34.0}, id + ".unisonMode", "",
                            {{"mono", "MONO"}, {"poly", "POLY"}}, false, "Unison Mono/Poly");
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ry2, cw4, 86.0}, id + ".unisonDetune", "DETUNE", "Rozstrojenie Unison");
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ry2, cw4, 86.0}, id + ".glide", "GLIDE", "Portamento");
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ry2, cw4, 86.0}, id + ".masterVol", "VOLUME", tr("Master output level", "Poziom wyjściowy"));
  }
}

// ============================================================================
// 5. V-Xa / SVF (Signature Pinstripe + Stereo Voice Pan + SVF Morph)
// ============================================================================

void UiApp::renderOvXaPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "ovxa";
  const uint32_t ovBlue = 0xFF3A86FFu;
  const double gap = rt.panelGap;

  const BLRect sheet(r.x - 7.0, r.y - 4.0, r.w + 14.0, r.h + 8.0);
  const double rowsH = r.h;
  const double topH = (rowsH - gap) * 0.50;
  const double botH = rowsH - gap - topH;

  // TOP ROW: CONTROL & UNISON (28%) | MODULATION LFO (28%) | OSCILLATORS 1 & 2 (44%)
  const double tw = r.w - 2.0 * gap;
  const double wC = tw * 0.27;
  const double wL = tw * 0.27;
  const double wO = tw - wC - wL;
  const RectF cCtrl{r.x, r.y, wC, topH};
  const RectF cLfo{cCtrl.right() + gap, r.y, wL, topH};
  const RectF cOsc{cLfo.right() + gap, r.y, wO, topH};

  drawSectionCard(ctx, themes_, rt, cCtrl, "CONTROL · STEREO · UNISON", ovBlue);
  {
    const RectF in = cCtrl.inset(8.0, 26.0);
    const double cw3 = in.w / 3.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 8.0, cw3, 88.0}, id + ".masterVol", "VOLUME", tr("Master output level", "Poziom wyjściowy"), false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, in.y + 8.0, cw3, 88.0}, id + ".panSpread", "PAN SPREAD", tr("Voice stereo pan spread", "Szerokość panoramy głosów"), false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, in.y + 8.0, cw3, 88.0}, id + ".unisonDetune", "DETUNE", "Rozstrojenie Unison", false, ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + 8.0, in.y + 124.0, in.w * 0.44, 40.0}, id + ".unison", "UNISON", tr("Enable Unison", "Włącz Unison"), ovBlue);
    drawAndRegisterSelector(ctx, rt, {in.x + in.w * 0.50, in.y + 120.0, in.w * 0.48, 38.0}, id + ".unisonMode", "MODE",
                            {{"mono", "MONO"}, {"poly", "POLY"}}, false, "Unison Mono/Poly", ovBlue);
  }

  drawSectionCard(ctx, themes_, rt, cLfo, "MODULATION (LFO)", ovBlue);
  {
    const RectF in = cLfo.inset(8.0, 26.0);
    const bool synced = model_.getBool(id, "lfoSync", false);
    drawSyncChipW2(*this, ctx, rt, {in.right() - 48.0, in.y - 2.0, 48.0, 17.0}, id + ".lfoSync", ovBlue);
    const double hw = in.w * 0.44;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 6.0, hw, 84.0}, id + ".lfoRate", "RATE", tr("LFO rate", "Prędkość LFO"), false, ovBlue,
                        [synced](double v) { return synced ? formatBpmDivision(v) : formatLfoHzRange(v, 0.06, 15.0); });
    drawAndRegisterSelector(ctx, rt, {in.x + hw + 4.0, in.y + 16.0, in.w - hw - 4.0, 74.0}, id + ".lfoShape", "WAVE",
                            {{"sine", "SINE"}, {"tri", "TRI"}, {"saw", "SAW"},
                             {"rev_saw", "R-SAW"}, {"square", "SQR"}, {"sh", "S&H"}},
                            false, tr("LFO waveform (Sine, Tri, Saw, Rev Saw, Square, S&H)", "Kształt LFO (Sine, Tri, Saw, Rev Saw, Square, S&H)"), ovBlue, 2);
    const double cw3 = in.w / 3.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 106.0, cw3, 86.0}, id + ".lfoOscAmt", "OSC MOD", "LFO → Pitch", false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, in.y + 106.0, cw3, 86.0}, id + ".lfoFltAmt", "FLT MOD", "LFO → Cutoff", false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, in.y + 106.0, cw3, 86.0}, id + ".lfoPwmAmt", "PWM MOD", "LFO → PWM", false, ovBlue);
  }

  drawSectionCard(ctx, themes_, rt, cOsc, "OSCILLATORS 1 & 2 · X-MOD", ovBlue);
  {
    const RectF in = cOsc.inset(8.0, 26.0);
    const double cw6 = in.w / 6.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 4.0, cw6, 86.0}, id + ".osc1Pitch", "OSC 1", tr("OSC 1 pitch", "Strój OSC 1"), true, ovBlue, fmtSemi);
    drawAndRegisterKnob(ctx, rt, {in.x + cw6, in.y + 4.0, cw6, 86.0}, id + ".osc2Pitch", "OSC 2", tr("OSC 2 pitch", "Strój OSC 2"), true, ovBlue, fmtSemi);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw6, in.y + 4.0, cw6, 86.0}, id + ".osc2Detune", "DETUNE", "Dostrojenie OSC 2", true, ovBlue, fmtFine);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw6, in.y + 4.0, cw6, 86.0}, id + ".pw", "PW", tr("Pulse width", "Szerokość impulsu"), false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * cw6, in.y + 4.0, cw6, 86.0}, id + ".xmod", "X-MOD", "Cross Modulation FM", false, 0xFFF59E0Bu);
    drawAndRegisterKnob(ctx, rt, {in.x + 5.0 * cw6, in.y + 4.0, cw6, 86.0}, id + ".fEnvOsc2", "F-ENV→O2",
                        tr("Filter envelope to OSC 2 pitch (sync sweep)", "Obwiednia filtra na wysokość OSC 2 (sync sweep)"), false, 0xFFF59E0Bu);

    const double ry2 = in.y + 110.0;
    const double sw = (in.w - cw6) / 6.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, ry2 + 12.0, sw, 40.0}, id + ".osc1Saw", "O1 SAW", "OSC 1 Saw", ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + sw, ry2 + 12.0, sw, 40.0}, id + ".osc1Pulse", "O1 PLS", "OSC 1 Pulse", ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * sw, ry2 + 12.0, sw, 40.0}, id + ".osc2Saw", "O2 SAW", "OSC 2 Saw", ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + 3.0 * sw, ry2 + 12.0, sw, 40.0}, id + ".osc2Pulse", "O2 PLS", "OSC 2 Pulse", ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + 4.0 * sw, ry2 + 12.0, sw, 40.0}, id + ".vco2Half", "O2 HALF",
                          tr("Attenuate OSC 2 level by -6 dB (HALF)", "Osłabienie OSC 2 o -6 dB (HALF)"), ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + 5.0 * sw, ry2 + 12.0, sw, 40.0}, id + ".osc2Sync", "SYNC", "Hard Sync", 0xFFF59E0Bu);
    drawAndRegisterKnob(ctx, rt, {in.right() - cw6, ry2, cw6, 86.0}, id + ".noiseLevel", "NOISE", tr("Noise level", "Poziom szumu"), false, ovBlue);
  }

  // BOTTOM ROW: FILTER (36%) | FILTER ENV (32%) | AMP ENV (32%)
  const double by = r.y + topH + gap;
  const double wF = tw * 0.36;
  const double wFe = tw * 0.32;
  const double wAe = tw - wF - wFe;
  const RectF cF{r.x, by, wF, botH};
  const RectF cFe{cF.right() + gap, by, wFe, botH};
  const RectF cAe{cFe.right() + gap, by, wAe, botH};

  drawSectionWithTip(ctx, rt, cF, "FILTER",
                     tr("CEM3320 24dB/oct / Discrete 12dB/oct State-Variable Filter", "Filtr 24dB/okt CEM3320 / dyskretny 12dB/okt State-Variable Filter"), ovBlue);
  {
    const RectF in = cF.inset(8.0, 26.0);
    const double cw4 = in.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 8.0, cw4, 92.0}, id + ".cutoff", "CUTOFF", tr("Filter cutoff", "Odcięcie filtra"), false, ovBlue,
                        [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, in.y + 8.0, cw4, 92.0}, id + ".resonance", "RESON", tr("Resonance", "Rezonans"), false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, in.y + 8.0, cw4, 92.0}, id + ".fltEnvAmt", "MOD AMT", tr("Envelope to filter", "Obwiednia na filtr"), false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, in.y + 8.0, cw4, 92.0}, id + ".svfMorph", "MORPH", tr("LP / Notch / HP morph (Discrete SVF)", "Morf LP ↔ Notch ↔ HP (tryb SVF)"), false, 0xFF38BDF8u);

    drawAndRegisterSwitch(ctx, rt, {in.x + 18.0, in.y + 124.0, in.w * 0.42, 40.0}, id + ".kbdTrack", "KBD TRACK", tr("Keyboard tracking", "Śledzenie klawiatury"), ovBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + in.w * 0.52, in.y + 124.0, in.w * 0.42, 40.0}, id + ".svfBandpass", "BP", tr("State-variable Bandpass mode", "Tryb Bandpass w filtrze SVF"), 0xFF38BDF8u);
  }

  auto drawAdsrCard = [&](const RectF& cr, const char* title, const std::string& p) {
    drawSectionCard(ctx, themes_, rt, cr, title, ovBlue);
    const RectF in = cr.inset(8.0, 26.0);
    const double cw4 = in.w / 4.0;
    const double ky = in.cy() - 48.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw4, 96.0}, id + "." + p + "Attack", "ATTACK", tr("Attack", "Atak"), false, ovBlue, [p](double v) { return formatMsExp(v, 0.002, p == "flt" ? 4.502 : 4.002, 2.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ky, cw4, 96.0}, id + "." + p + "Decay", "DECAY", "Opadek", false, ovBlue, [](double v) { return formatMsExp(v, 0.006, 6.006, 2.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ky, cw4, 96.0}, id + "." + p + "Sustain", "SUSTAIN", tr("Sustain", "Podtrzymanie"), false, ovBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ky, cw4, 96.0}, id + "." + p + "Release", "RELEASE", "Wybrzmienie", false, ovBlue, [](double v) { return formatMsExp(v, 0.006, 6.006, 2.4); });
  };

  drawAdsrCard(cFe, "FILTER ENVELOPE", "flt");
  drawAdsrCard(cAe, "VOLUME ENVELOPE", "amp");

}

// ============================================================================
// 6. HS8000 / VP-8080 (HyperSaw 7×Saw, Feedback Osc, 35 Knobs — Zero Scroll!)
// ============================================================================

void UiApp::renderVp8000Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "vp8000";
  const uint32_t vpBlue = 0xFF3B9EFFu;
  const uint32_t vpAmber = 0xFFF59E0Bu;
  const double gap = rt.panelGap;
  const double topH = (r.h - gap) * 0.51;
  const double botH = r.h - gap - topH;

  const double tw = r.w - 2.0 * gap;
  const double wL = tw * 0.25;
  const double wO1 = tw * 0.36;
  const double wO2 = tw - wL - wO1;
  const RectF cL{r.x, r.y, wL, topH};
  const RectF cO1{cL.right() + gap, r.y, wO1, topH};
  const RectF cO2{cO1.right() + gap, r.y, wO2, topH};

  // --- LFO 1 & 2 ---
  drawSectionCard(ctx, themes_, rt, cL, "LFO 1 & LFO 2", vpBlue);
  {
    const RectF in = cL.inset(8.0, 24.0);
    const bool s1 = model_.getBool(id, "lfo1Sync", false);
    const bool s2 = model_.getBool(id, "lfo2Sync", false);
    drawSyncChipW2(*this, ctx, rt, {in.x, in.y, 46.0, 16.0}, id + ".lfo1Sync", vpBlue);
    drawSyncChipW2(*this, ctx, rt, {in.right() - 46.0, in.y, 46.0, 16.0}, id + ".lfo2Sync", vpBlue);

    const double hw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 18.0, hw, 82.0}, id + ".lfo1Rate", "LFO1 RATE", tr("LFO 1 rate", "Prędkość LFO 1"), false, vpBlue,
                        [s1](double v) { return s1 ? formatBpmDivision(v) : formatLfoHzRange(v, 0.15, 13.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + 18.0, hw, 82.0}, id + ".lfo1PitchAmt", "LFO1→PIT", "Vibrato LFO 1", false, vpBlue);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y + 104.0, in.w, 30.0}, id + ".lfo1Shape", "",
                            {{"tri", "TRI"}, {"saw", "SAW"}, {"square", "SQR"}, {"sh", "S&H"}}, false, tr("LFO 1 waveform", "Kształt LFO 1"), vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 140.0, hw, 82.0}, id + ".lfo2Rate", "LFO2 RATE", tr("LFO 2 rate", "Prędkość LFO 2"), false, vpBlue,
                        [s2](double v) { return s2 ? formatBpmDivision(v) : formatLfoHzRange(v, 0.12, 8.4); });
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + 140.0, hw, 82.0}, id + ".lfo2CtrlAmt", "LFO2→CTL", "LFO 2 → OSC1 CTRL", false, vpBlue);
  }

  // --- OSC 1 (HYPERSAW / FEEDBACK / TRI-MOD) & COMMON ---
  drawSectionCard(ctx, themes_, rt, cO1, "OSC 1 (HYPERSAW · FEEDBACK · TRI-MOD) & MIX", vpBlue);
  {
    const RectF in = cO1.inset(8.0, 24.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".osc1Wave", "OSC 1 WAVEFORM",
                            {{"hypersaw", "HYPERSAW"}, {"feedback", "FEEDBACK"}, {"tri_mod", "TRI-MOD"},
                             {"saw", "SAW"}, {"square", "SQR"}, {"noise", "NOISE"}},
                            false, tr("Oscillator 1 algorithm", "Algorytm oscylatora 1"), vpBlue);
    const double cw3 = in.w / 3.0;
    const double ry1 = in.y + 42.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ry1, cw3, 86.0}, id + ".osc1Ctrl1", "CTRL 1 (DET)", tr("HyperSaw detune / Feedback harmonics", "Detune HyperSaw / Harmonics Feedback"), false, vpAmber);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, ry1, cw3, 86.0}, id + ".osc1Ctrl2", "CTRL 2 (MIX)", tr("HyperSaw side mix / Feedback amount", "Mix boków HyperSaw / Feedback Amt"), false, vpAmber);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, ry1, cw3, 86.0}, id + ".oscBalance", "OSC BAL", tr("OSC 1 / OSC 2 balance", "Balans OSC 1 ↔ OSC 2"), false, vpBlue);

    const double ry2 = in.y + 136.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ry2, cw3, 84.0}, id + ".xmod", "X-MOD", "Cross-Modulation OSC2→OSC1", false, vpAmber);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, ry2, cw3, 84.0}, id + ".pitchEnvDepth", "P-ENV AMT", tr("Pitch envelope depth", "Głębokość obwiedni pitch"), true, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, ry2, cw3, 84.0}, id + ".pitchEnvDecay", "P-ENV DEC", tr("Pitch envelope time", "Czas obwiedni pitch"), false, vpBlue,
                        [](double v) { return formatMsExp(v, 0.008, 2.408, 2.2); });
  }

  // --- OSC 2 & UNISON / PORTA ---
  drawSectionCard(ctx, themes_, rt, cO2, "OSC 2 · RING · UNISON", vpBlue);
  {
    const RectF in = cO2.inset(8.0, 24.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".osc2Wave", "OSC 2 WAVEFORM",
                            {{"saw", "SAW"}, {"square", "SQR"}, {"tri", "TRI"}, {"noise", "NOISE"}}, false, tr("OSC 2 waveform", "Kształt fali OSC 2"), vpBlue);
    const double cw3 = in.w / 3.0;
    const double ry1 = in.y + 42.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ry1, cw3, 84.0}, id + ".osc2Range", "RANGE", tr("OSC 2 semitones (-24..+24)", "Półtony OSC 2 (-24..+24)"), true, vpBlue, fmtSemi);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, ry1, cw3, 84.0}, id + ".osc2Fine", "FINE", "Dostrojenie OSC 2", true, vpBlue, fmtFine);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, ry1, cw3, 84.0}, id + ".osc2Pw", "PW", tr("OSC 2 pulse width", "Szerokość impulsu OSC 2"), false, vpBlue);

    const double ry2 = in.y + 134.0;
    const double cw4 = in.w / 4.0;
    drawAndRegisterSwitch(ctx, rt, {in.x, ry2, cw4, 38.0}, id + ".osc2Sync", "SYNC", "Hard Sync", vpAmber);
    drawAndRegisterSwitch(ctx, rt, {in.x + cw4, ry2, cw4, 38.0}, id + ".ringMod", "RING", "Ring Modulator", vpAmber);
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0 * cw4, ry2, cw4, 38.0}, id + ".unison", "UNISON", tr("Unison mode", "Tryb Unison"), vpBlue);
    drawAndRegisterSelector(ctx, rt, {in.x + 3.0 * cw4, ry2 + 2.0, cw4, 34.0}, id + ".unisonMode", "",
                            {{"mono", "M"}, {"poly", "P"}}, false, "Unison Mono/Poly", vpBlue);

    const double ry3 = in.y + 178.0;
    drawAndRegisterFader(ctx, rt, {in.x, ry3 + 8.0, in.w * 0.47, 18.0}, id + ".unisonDetune", "", "Unison Detune", false, vpBlue);
    drawAndRegisterFader(ctx, rt, {in.x + in.w * 0.53, ry3 + 8.0, in.w * 0.47, 18.0}, id + ".portamento", "", "Portamento", false, vpBlue);
    drawText(ctx, themes_.makeMonoFont(7.8f, true), "DETUNE", in.x + in.w * 0.23, ry3 + 31.0, 90.0, rt.colors.dim, TextAlign::Center);
    drawText(ctx, themes_.makeMonoFont(7.8f, true), "PORTA", in.x + in.w * 0.76, ry3 + 31.0, 90.0, rt.colors.dim, TextAlign::Center);
  }

  // BOTTOM ROW: FILTER SVF (34%) | ENVELOPES (38%) | TONE & FX (28%)
  const double by = r.y + topH + gap;
  const double wF = tw * 0.34;
  const double wE = tw * 0.38;
  const double wFx = tw - wF - wE;
  const RectF cF{r.x, by, wF, botH};
  const RectF cE{cF.right() + gap, by, wE, botH};
  const RectF cFx{cE.right() + gap, by, wFx, botH};

  drawSectionWithTip(ctx, rt, cF, "FILTER",
                     tr("12/24dB/oct multimode LP/BP/HP State-Variable Filter", "Wielomodowy filtr State-Variable 12/24dB/okt (LP/BP/HP)"), vpBlue);
  {
    const RectF in{cF.x + 8.0, cF.y + 28.0, cF.w - 16.0, cF.h - 34.0};
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w * 0.65, 28.0}, id + ".filterType", "",
                            {{"lpf", "LPF"}, {"bpf", "BPF"}, {"hpf", "HPF"}}, false, tr("Filter mode", "Tryb filtra"), vpBlue);
    drawAndRegisterSwitch(ctx, rt, {in.x + in.w * 0.68, in.y, in.w * 0.32, 28.0}, id + ".slope24", "",
                          "Nachylenie 24dB / 12dB", vpAmber, "24dB", "12dB");

    const double cw3 = in.w / 3.0;
    const double remH = std::max(110.0, in.h - 36.0);
    const double kh = std::min(88.0, remH * 0.49);
    const double row1Y = in.y + 36.0;
    const double row2Y = row1Y + kh + 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, row1Y, cw3, kh}, id + ".cutoff", "CUTOFF", tr("Filter cutoff", "Odcięcie filtra"), false, vpBlue,
                        [](double v) { return formatHzRange(v, 30.0, 18000.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, row1Y, cw3, kh}, id + ".resonance", "RESON", tr("Resonance", "Rezonans"), false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, row1Y, cw3, kh}, id + ".fltEnvAmt", "ENV AMT", tr("Filter envelope (±)", "Obwiednia filtra (±)"), true, vpBlue);

    drawAndRegisterKnob(ctx, rt, {in.x + cw3 * 0.3, row2Y, cw3, kh}, id + ".keyFollow", "KEY FLW", tr("Keyboard tracking", "Śledzenie klawiatury"), false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3 * 1.6, row2Y, cw3, kh}, id + ".fltLfoAmt", "LFO AMT", "LFO na filtr", false, vpBlue);
  }

  drawSectionCard(ctx, themes_, rt, cE, "FILTER & AMP ENVELOPES", vpBlue);
  {
    const RectF in{cE.x + 8.0, cE.y + 28.0, cE.w - 16.0, cE.h - 34.0};
    const double cw4 = in.w / 4.0;
    const double halfH = in.h * 0.5;
    const double kh = std::min(86.0, halfH - 14.0);
    drawText(ctx, themes_.makeMonoFont(8.0f, true), "FILTER ENV", in.x + 2.0, in.y + 5.0, 120.0, rt.colors.dim, TextAlign::Left);
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 13.0, cw4, kh}, id + ".fltAttack", "ATK", tr("Filter attack", "Atak filtra"), false, vpBlue, [](double v) { return formatMsExp(v, 0.002, 4.202, 2.3); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, in.y + 13.0, cw4, kh}, id + ".fltDecay", "DEC", "Opadek filtra", false, vpBlue, [](double v) { return formatMsExp(v, 0.006, 5.806, 2.3); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, in.y + 13.0, cw4, kh}, id + ".fltSustain", "SUS", "Sustain filtra", false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, in.y + 13.0, cw4, kh}, id + ".fltRelease", "REL", "Release filtra", false, vpBlue, [](double v) { return formatMsExp(v, 0.006, 5.806, 2.3); });

    const double ry2 = in.y + halfH;
    drawText(ctx, themes_.makeMonoFont(8.0f, true), "AMP ENV", in.x + 2.0, ry2 + 5.0, 120.0, rt.colors.dim, TextAlign::Left);
    drawAndRegisterKnob(ctx, rt, {in.x, ry2 + 13.0, cw4, kh}, id + ".ampAttack", "ATK", tr("Amp attack", "Atak amp"), false, vpBlue, [](double v) { return formatMsExp(v, 0.002, 3.802, 2.3); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ry2 + 13.0, cw4, kh}, id + ".ampDecay", "DEC", "Opadek amp", false, vpBlue, [](double v) { return formatMsExp(v, 0.006, 5.606, 2.3); });
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ry2 + 13.0, cw4, kh}, id + ".ampSustain", "SUS", "Sustain amp", false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ry2 + 13.0, cw4, kh}, id + ".ampRelease", "REL", "Release amp", false, vpBlue, [](double v) { return formatMsExp(v, 0.006, 5.806, 2.3); });
  }

  drawSectionCard(ctx, themes_, rt, cFx, "TONE · CHORUS · DELAY · OUT", vpBlue);
  {
    const RectF in = cFx.inset(8.0, 24.0);
    const bool ds = model_.getBool(id, "delaySync", false);
    drawSyncChipW2(*this, ctx, rt, {in.right() - 46.0, in.y - 2.0, 46.0, 16.0}, id + ".delaySync", vpBlue);
    const double cw3 = in.w / 3.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + 16.0, cw3, 86.0}, id + ".toneBass", "BASS", tr("Low-shelf EQ", "Korekcja dołu"), false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, in.y + 16.0, cw3, 86.0}, id + ".toneTreble", "TREBLE", tr("High-shelf EQ", "Korekcja góry"), false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, in.y + 16.0, cw3, 86.0}, id + ".chorusMix", "CHORUS", "Wbudowany Vintage Chorus", false, vpBlue);

    const double ry2 = in.y + 114.0;
    const double cw4 = in.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ry2, cw4, 86.0}, id + ".delayTime", "DLY TIME", tr("Built-in delay time", "Czas wbudowanego delaya"), false, vpBlue,
                        [ds](double v) { return ds ? formatDelayDivision(v) : formatMsExp(v, 0.015, 0.9, 1.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ry2, cw4, 86.0}, id + ".delayFeedback", "FDBK", tr("Delay feedback", "Sprzężenie delaya"), false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ry2, cw4, 86.0}, id + ".delayMix", "DLY MIX", tr("Delay mix level", "Poziom delaya"), false, vpBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ry2, cw4, 86.0}, id + ".masterVol", "VOLUME", tr("Master output level", "Poziom wyjściowy"), false, vpAmber);
  }
}

} // namespace VibeVolt::Ui
