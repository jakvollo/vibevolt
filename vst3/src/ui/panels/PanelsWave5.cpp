#include "../UiApp.h"
#include "../I18n.h"
#include "../Widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace VibeVolt::Ui {

namespace {

std::string fmtVowel(double v) {
  if (v < 0.25) return "AAH";
  if (v < 0.55) return "EEH";
  if (v < 0.80) return "OHH";
  return "OOH";
}

std::string fmtWaveMorph(double v) {
  if (v < 0.12) return "SINE";
  if (v < 0.42) return "TRI";
  if (v < 0.74) return "SAW";
  return "SQR";
}

std::string fmtSemiW5(double v) {
  char b[16]{};
  std::snprintf(b, sizeof(b), "%+d st", static_cast<int>(std::llround(v)));
  return b;
}

std::string fmtFineW5(double v) {
  char b[16]{};
  std::snprintf(b, sizeof(b), "%+dc", static_cast<int>(std::llround(v * 100.0)));
  return b;
}

} // namespace

// ============================================================================
// 15. Amina · Strina V (1974 Divide-Down String Machine & Vocal Choir Ensemble)
// ============================================================================

void UiApp::renderStrinaPanel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "strina";
  const uint32_t strAmber = 0xFFE09F3Eu;
  const uint32_t strTeal = 0xFF64DFDFu;
  const uint32_t strRed = 0xFFEF476Fu;
  const double gap = rt.panelGap;
  const double topH = (r.h - gap) * 0.54;
  const double botH = r.h - gap - topH;

  // TOP ROW: STRINGS & BRASS (54%) | VOCAL CHOIR (20%) | ARTICULATION & TONE (26%)
  const double tw = r.w - 2.0 * gap;
  const double wReg = tw * 0.54;
  const double wChr = tw * 0.20;
  const double wArt = tw - wReg - wChr;
  const RectF cReg{r.x, r.y, wReg, topH};
  const RectF cChr{cReg.right() + gap, r.y, wChr, topH};
  const RectF cArt{cChr.right() + gap, r.y, wArt, topH};

  // --- STRINGS & BRASS REGISTRATION (7 Vertical Faders) ---
  drawSectionWithTip(ctx, rt, cReg, "STRINGS & BRASS",
                     tr("12-TOG divide-down 48-voice octave dividers with 6 classic stops & bass balance", "12-TOG dzielnik oktawowy 48-głosowy z 6 klasycznymi rejestrami i balansem basu"), strAmber);
  {
    const RectF in = cReg.inset(8.0, 26.0);
    struct StopF { const char* key; const char* lbl; const char* tip; uint32_t col; };
    const StopF stops[7] = {
        {"contraLevel", "CONTRA", "Contra Bass 16'", strAmber},
        {"celloLevel",  "CELLO",  "Cello 8'",        strAmber},
        {"violaLevel",  "VIOLA",  "Viola 8'",        strAmber},
        {"violinLevel", "VIOLIN", "Violin 4'",       strAmber},
        {"trumpetLevel","TRUMP",  "Trumpet 8'",      strRed},
        {"hornLevel",   "HORN",   "Horn 16'",        strRed},
        {"bassLevel",   "BASS",   "Lower Bass Mix",  strTeal},
    };
    const double fw = in.w / 7.0;
    for (int i = 0; i < 7; ++i) {
      drawAndRegisterFader(ctx, rt, {in.x + i * fw, in.y + 4.0, fw, in.h - 8.0},
                           id + "." + stops[i].key, stops[i].lbl, stops[i].tip, true, stops[i].col);
    }
  }

  // --- VOCAL CHOIR (VP-33V 3-Formant Bank) ---
  drawSectionWithTip(ctx, rt, cChr, "VOCAL CHOIR",
                     tr("VP-33V 3-band parallel formant vocal choir synthesizer (Aah → Eeh → Ooh)", "3-pasmowy równoległy bank formantów chóralnych VP-33V (Aah → Eeh → Ooh)"), strTeal);
  {
    const RectF in = cChr.inset(8.0, 26.0);
    const double fw = in.w * 0.5;
    drawAndRegisterFader(ctx, rt, {in.x, in.y + 4.0, fw, in.h - 8.0}, id + ".choirLevel", "LEVEL",
                         tr("Vocal choir mix level", "Poziom chóru wokalnego"), true, strTeal);
    drawAndRegisterFader(ctx, rt, {in.x + fw, in.y + 4.0, fw, in.h - 8.0}, id + ".choirVowel", "VOWEL",
                         tr("Formant vowel morph (Aah → Eeh → Ooh)", "Morfing samogłosek (Aah → Eeh → Ooh)"), true, strTeal, fmtVowel);
  }

  // --- ARTICULATION & TONE ---
  drawSectionWithTip(ctx, rt, cArt, "ARTICULATION & TONE",
                     tr("Paraphonic shared vs full polyphonic gating, Crescendo, Sustain & Brilliance tilt EQ", "Bramkowanie parafoniczne lub w pełni polifoniczne, Crescendo, Sustain i barwa Brilliance"), strAmber);
  {
    const RectF in = cArt.inset(8.0, 26.0);
    drawAndRegisterSwitch(ctx, rt, {in.x + 4.0, in.y, in.w - 8.0, 34.0}, id + ".paraphonic", "",
                          tr("Paraphonic shared envelope vs per-key polyphonic envelopes", "Wspólna obwiednia parafoniczna vs niezależna polifonia na każdy klawisz"),
                          strAmber, "PARAPHONIC", "POLYPHONIC");
    const double fy = in.y + 40.0;
    const double fh = in.bottom() - fy - 4.0;
    const double fw = in.w / 3.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".crescendo", "CRESC",
                         tr("String attack crescendo time", "Czas narastania (Crescendo)"), true, strAmber,
                         [](double v) { return formatMsExp(v, 0.005, 3.5); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".sustain", "SUSTAIN",
                         tr("String release / sustain tail", "Czas wybrzmienia (Sustain / Release)"), true, strAmber,
                         [](double v) { return formatMsExp(v, 0.015, 6.0); });
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".brilliance", "TONE",
                         tr("Master brilliance filter / top-end tilt", "Jasność i otwarcie góry (Brilliance)"), true, strAmber);
  }

  // BOTTOM ROW: VIBRATO (24%) | ENSEMBLE CHORUS (38%) | PHASER (24%) | OUTPUT (14%)
  const double by = r.y + topH + gap;
  const double bw = r.w - 3.0 * gap;
  const double wVib = bw * 0.24;
  const double wEns = bw * 0.38;
  const double wPhs = bw * 0.24;
  const double wOut = bw - wVib - wEns - wPhs;
  const RectF cVib{r.x, by, wVib, botH};
  const RectF cEns{cVib.right() + gap, by, wEns, botH};
  const RectF cPhs{cEns.right() + gap, by, wPhs, botH};
  const RectF cOut{cPhs.right() + gap, by, wOut, botH};

  // --- VIBRATO ---
  drawSectionWithTip(ctx, rt, cVib, "VIBRATO",
                     tr("Delayed sine pitch vibrato LFO (0% = completely stopped, zero drift)", "Opóźnione vibrato LFO (0% = całkowity stop bez dryfu)"), strAmber);
  {
    const RectF in = cVib.inset(8.0, 26.0);
    const double cw3 = in.w / 3.0;
    const double ky = in.cy() - 48.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw3, 96.0}, id + ".vibRate", "RATE",
                        tr("Vibrato rate (0 Hz – 8 Hz)", "Prędkość vibrato (0 Hz – 8 Hz)"), false, strAmber,
                        [](double v) { return formatLfoHzRange(v, 0.3, 8.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, ky, cw3, 96.0}, id + ".vibDepth", "DEPTH",
                        tr("Vibrato pitch depth", "Głębokość vibrato"), false, strAmber);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, ky, cw3, 96.0}, id + ".vibDelay", "DELAY",
                        tr("Vibrato fade-in delay", "Opóźnienie wejścia vibrato"), false, strAmber);
  }

  // --- ENSEMBLE CHORUS (3-Phase 120° Dual-LFO Triple-BBD) ---
  drawSectionWithTip(ctx, rt, cEns, "ENSEMBLE CHORUS",
                     tr("Classic 3-phase (120°) dual-LFO (0.6Hz + 6.0Hz) Triple-BBD stereo ensemble", "Klasyczny 3-fazowy (120°) Triple-BBD z podwójnym LFO (0.6Hz + 6.0Hz)"), strTeal);
  {
    const RectF in = cEns.inset(8.0, 26.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y + 4.0, in.w, 36.0}, id + ".ensembleMode", "MODE",
                            {{"off", "OFF"}, {"classic", "CLASSIC"}, {"stereo", "STEREO"}, {"choir", "CHOIR"}},
                            false, tr("Triple-BBD ensemble voicing", "Tryb pracy modułu Triple-BBD Ensemble"), strTeal);
    const double cw3 = in.w / 3.0;
    const double ky = in.y + 54.0;
    const double kh = std::min(96.0, in.bottom() - ky);
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw3, kh}, id + ".ensDepth", "DEPTH",
                        tr("Ensemble BBD modulation depth", "Głębokość modulacji BBD Ensemble"), false, strTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + cw3, ky, cw3, kh}, id + ".ensRate", "RATE",
                        tr("Ensemble dual-LFO speed scaling", "Prędkość podwójnego LFO Ensemble"), false, strTeal);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw3, ky, cw3, kh}, id + ".stereoWidth", "WIDTH",
                        tr("Stereo panorama width", "Szerokość sceny stereo"), false, strTeal);
  }

  // --- ANALOG PHASER ---
  drawSectionWithTip(ctx, rt, cPhs, "PHASER",
                     tr("6-stage analog allpass stereo phaser for space-synth string sweeps", "6-stopniowy analogowy phaser allpass do klasycznych kosmicznych smyczków"), strRed);
  {
    const RectF in = cPhs.inset(8.0, 26.0);
    drawAndRegisterSwitch(ctx, rt, {in.x + 6.0, in.y + 4.0, in.w - 12.0, 34.0}, id + ".phaserOn", "",
                          tr("Enable 6-stage analog phaser", "Włącz 6-stopniowy phaser analogowy"), strRed, "PHASER ON", "BYPASS");
    const double hw = in.w * 0.5;
    const double ky = in.y + 52.0;
    const double kh = std::min(96.0, in.bottom() - ky);
    drawAndRegisterKnob(ctx, rt, {in.x, ky, hw, kh}, id + ".phaserRate", "RATE",
                        tr("Phaser sweep speed", "Prędkość przemiatanego phasera"), false, strRed,
                        [](double v) { return formatLfoHzRange(v, 0.06, 4.5); });
    drawAndRegisterKnob(ctx, rt, {in.x + hw, ky, hw, kh}, id + ".phaserDepth", "DEPTH",
                        tr("Phaser resonance & sweep depth", "Głębokość i rezonans phasera"), false, strRed);
  }

  // --- OUTPUT (-dB Headroom) ---
  drawSectionWithTip(ctx, rt, cOut, "OUTPUT",
                     tr("Master output level with -9.0 dB default headroom (-inf to +6.0 dB)", "Poziom wyjściowy z domyślnym zapasem -9.0 dB (od -inf do +6.0 dB)"), strAmber);
  {
    const RectF in = cOut.inset(8.0, 26.0);
    drawAndRegisterFader(ctx, rt, {in.cx() - 32.0, in.y + 4.0, 64.0, in.h - 8.0}, id + ".masterVol", "VOLUME",
                         tr("Master volume (-dB headroom)", "Głośność główna (skala -dB)"), true, strAmber);
  }
}

// ============================================================================
// 16. Bucha · West 259 (1975 Complex Oscillator + Wavefolder + Vactrol LPG)
// ============================================================================

void UiApp::renderWc259Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "wc259";
  const uint32_t wcBlue = 0xFF38BDF8u;
  const uint32_t wcGold = 0xFFFACC15u;
  const uint32_t wcCoral = 0xFFFB7185u;
  const double gap = rt.panelGap;
  const double topH = (r.h - gap) * 0.48;
  const double botH = r.h - gap - topH;

  // TOP ROW: PRINCIPAL OSC & WAVEFOLDER (44%) | MODULATION OSC & TZ-FM (56%)
  const double tw = r.w - gap;
  const double wPri = tw * 0.44;
  const double wMod = tw - wPri;
  const RectF cPri{r.x, r.y, wPri, topH};
  const RectF cMod{cPri.right() + gap, r.y, wMod, topH};

  // --- PRINCIPAL OSCILLATOR & WAVEFOLDER ---
  drawSectionWithTip(ctx, rt, cPri, "PRINCIPAL OSC & WAVEFOLDER",
                     tr("West-Coast complex oscillator core with 2× oversampled 5/7-stage analog diode wavefolder", "Główny oscylator West-Coast z 2× nadpróbkowanym diodowym wavefolderem 5/7-stopniowym"), wcBlue);
  {
    const RectF in = cPri.inset(8.0, 26.0);
    const double cw4 = in.w / 4.0;
    const double ky = in.y + 8.0;
    const double kh = std::min(104.0, in.h - 46.0);
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw4, kh}, id + ".waveMorph", "MORPH",
                        tr("Principal waveform morph: Sine → Tri → Saw → Square", "Morfing fali głównej: Sinus → Tri → Piła → Kwadrat"), false, wcBlue, fmtWaveMorph);
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ky, cw4, kh}, id + ".foldTimbre", "TIMBRE",
                        tr("Analog diode wavefolder harmonic drive", "Nasycenie i składanie fali (Wavefolder Timbre)"), false, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ky, cw4, kh}, id + ".foldSymmetry", "SYMMETRY",
                        tr("Wavefolder DC bias symmetry (even vs odd harmonics)", "Symetria DC wavefoldera (parzyste vs nieparzyste harmoniczne)"), true, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ky, cw4, kh}, id + ".subLevel", "SUB SINE",
                        tr("Clean sub-octave sine oscillator (-1 oct)", "Czysty sub-oscylator sinusoidalny (-1 okt)"), false, wcBlue);

    // Compact live wavefolder transfer preview strip at bottom of card
    const RectF viz{in.x + 4.0, in.bottom() - 30.0, in.w - 8.0, 26.0};
    ctx.set_fill_style(BLRgba32(0xFF070D17u));
    ctx.fill_round_rect(viz.x, viz.y, viz.w, viz.h, 4.0);
    ctx.set_stroke_style(BLRgba32(ThemeEngine::withAlpha(wcBlue, 90)));
    ctx.set_stroke_width(1.0);
    ctx.stroke_round_rect(viz.x + 0.5, viz.y + 0.5, viz.w - 1.0, viz.h - 1.0, 4.0);

    const double foldAmt = model_.getNum(id, "foldTimbre", 0.42);
    const double sym = (model_.getNum(id, "foldSymmetry", 0.5) - 0.5) * 0.9;
    const double gain = 1.0 + foldAmt * 4.5;
    BLPath wp;
    const int pts = 72;
    for (int i = 0; i <= pts; ++i) {
      const double t = static_cast<double>(i) / pts;
      double s = std::sin(t * 6.28318530718 * 2.0);
      double v = s * gain + sym;
      v = std::sin(v * 1.57079632679) * 0.85;
      const double px = viz.x + 4.0 + t * (viz.w - 8.0);
      const double py = viz.cy() - v * (viz.h * 0.38);
      if (i == 0) wp.move_to(px, py);
      else wp.line_to(px, py);
    }
    ctx.set_stroke_style(BLRgba32(wcGold));
    ctx.set_stroke_width(1.4);
    ctx.stroke_path(wp);
  }

  // --- MODULATION OSCILLATOR & THRU-ZERO FM ---
  drawSectionWithTip(ctx, rt, cMod, "MODULATION OSCILLATOR · THRU-ZERO FM",
                     tr("Dedicated complex modulator with Thru-Zero Linear FM, AM/Ring Mod & Mod→Timbre bus", "Dedykowany modulator z liniowym Thru-Zero FM, AM/Ring Mod i modulacją Timbre"), wcBlue);
  {
    const RectF in = cMod.inset(8.0, 26.0);
    const double hw = (in.w - 10.0) * 0.5;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, hw, 36.0}, id + ".modMode", "MODE",
                            {{"track", "TRACK"}, {"audio", "AUDIO"}, {"lo", "LO (LFO)"}},
                            false, tr("Modulator frequency tracking mode", "Tryb śledzenia częstotliwości modulatora"), wcBlue);
    drawAndRegisterSelector(ctx, rt, {in.x + hw + 10.0, in.y, hw, 36.0}, id + ".modWave", "WAVE",
                            {{"sine", "SIN"}, {"tri", "TRI"}, {"saw", "SAW"}, {"square", "SQR"}},
                            false, tr("Modulator waveform", "Kształt fali modulatora"), wcBlue);

    const double ky = in.y + 48.0;
    const double kh = std::min(100.0, in.bottom() - ky);
    const double cw5 = in.w / 5.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw5, kh}, id + ".modCoarse", "COARSE",
                        tr("Modulator pitch offset (-24..+24 st)", "Przesunięcie stroju modulatora (-24..+24 st)"), true, wcBlue, fmtSemiW5);
    drawAndRegisterKnob(ctx, rt, {in.x + cw5, ky, cw5, kh}, id + ".modFine", "FINE",
                        tr("Modulator fine tune / detune", "Precyzyjne strojenie modulatora"), true, wcBlue, fmtFineW5);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw5, ky, cw5, kh}, id + ".fmIndex", "TZ FM",
                        tr("Thru-Zero Linear FM depth (true zero-crossing phase reversal)", "Głębokość Thru-Zero Linear FM"), false, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw5, ky, cw5, kh}, id + ".amAmt", "AM / RING",
                        tr("Balanced amplitude / ring modulation", "Modulacja amplitudy / Ring Mod"), false, wcCoral);
    drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * cw5, ky, cw5, kh}, id + ".modToFold", "MOD→FOLD",
                        tr("Modulator directly drives wavefolder timbre", "Bezpośrednia modulacja Wavefolder Timbre"), false, wcGold);
  }

  // BOTTOM ROW: LOW-PASS GATE (30%) | FUNCTION GENS (36%) | RANDOM SOURCE (18%) | VOICE & OUTPUT (16%)
  const double by = r.y + topH + gap;
  const double bw = r.w - 3.0 * gap;
  const double wLpg = bw * 0.30;
  const double wFnc = bw * 0.36;
  const double wRnd = bw * 0.18;
  const double wOut = bw - wLpg - wFnc - wRnd;
  const RectF cLpg{r.x, by, wLpg, botH};
  const RectF cFnc{cLpg.right() + gap, by, wFnc, botH};
  const RectF cRnd{cFnc.right() + gap, by, wRnd, botH};
  const RectF cOut{cRnd.right() + gap, by, wOut, botH};

  // --- VACTROL LOW-PASS GATE ---
  drawSectionWithTip(ctx, rt, cLpg, "LOW-PASS GATE",
                     tr("Organic CdS Vactrol Low-Pass Gate with dual-time-constant woody tail & strike impulse", "Organiczny vactrolowy Low-Pass Gate (CdS) z podwójną stałą zaniku i impulsem Strike"), wcCoral);
  {
    const RectF in = cLpg.inset(8.0, 26.0);
    const double hw = (in.w - 6.0) * 0.5;
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, hw, 36.0}, id + ".lpgMode", "MODE",
                            {{"both", "BOTH"}, {"lpf", "LPF"}, {"vca", "VCA"}},
                            false, tr("LPG Mode: BOTH (Filter+VCA), LPF, or VCA", "Tryb LPG: BOTH (Filtr+VCA), LPF lub VCA"), wcCoral);
    drawAndRegisterSelector(ctx, rt, {in.x + hw + 6.0, in.y, hw, 36.0}, id + ".lpgSpeed", "VACTROL",
                            {{"fast", "FAST"}, {"med", "MED"}, {"slow", "SLOW"}},
                            false, tr("CdS Vactrol photocell response speed", "Szybkość fotokomórki CdS Vactrol"), wcCoral);

    const double ky = in.y + 46.0;
    const double kh = std::min(98.0, in.bottom() - ky);
    const double cw4 = in.w / 4.0;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, cw4, kh}, id + ".lpgOffset", "OFFSET",
                        tr("LPG standing level / drone bias", "Otwarcie bazowe LPG (Drone / Bias)"), false, wcCoral);
    drawAndRegisterKnob(ctx, rt, {in.x + cw4, ky, cw4, kh}, id + ".lpgRes", "RESON",
                        tr("LPG 12dB filter resonance", "Rezonans 12dB filtra LPG"), false, wcCoral);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * cw4, ky, cw4, kh}, id + ".lpgDecay", "DECAY",
                        tr("Vactrol organic ring-out tail", "Organiczny ogon zaniku Vactrol"), false, wcCoral);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * cw4, ky, cw4, kh}, id + ".strikeAmt", "STRIKE",
                        tr("Percussive bongo/mallet strike transient", "Perkusyjny impuls ataku (Strike / Bongo)"), false, wcGold);
  }

  // --- DUAL FUNCTION GENERATORS ---
  drawSectionWithTip(ctx, rt, cFnc, "FUNCTION GENERATORS (F1 · F2)",
                     tr("Dual West-Coast slope generators with Loop mode & bipolar routing to Timbre, FM and Pitch", "Podwójne generatory funkcji West-Coast z trybem Loop i trasowaniem na Timbre, FM i Pitch"), wcBlue);
  {
    const RectF in = cFnc.inset(6.0, 24.0);
    const double rh = in.h * 0.5;

    // Row 1: Function 1 (drives LPG)
    const double w1 = (in.w - 64.0) / 3.0;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, w1, rh}, id + ".f1Attack", "F1 ATK", tr("Function 1 rise time", "Czas narastania F1"), false, wcBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + w1, in.y, w1, rh}, id + ".f1Decay", "F1 DEC", tr("Function 1 fall time", "Czas opadania F1"), false, wcBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * w1, in.y, w1, rh}, id + ".f1Curve", "CURVE", tr("Log / Exp slope curve", "Krzywa opadania Log/Exp"), false, wcBlue);
    drawAndRegisterSwitch(ctx, rt, {in.right() - 60.0, in.y + (rh - 38.0) * 0.5, 58.0, 38.0}, id + ".f1Loop", "F1",
                          tr("Loop Function 1 continuously", "Zapętlenie generatora F1"), wcGold, "LOOP", "1-SH");

    // Row 2: Function 2 (modulates Timbre / FM / Pitch)
    const double y2 = in.y + rh;
    const double w2 = (in.w - 64.0) / 5.0;
    drawAndRegisterKnob(ctx, rt, {in.x, y2, w2, rh}, id + ".f2Attack", "F2 ATK", tr("Function 2 rise time", "Czas narastania F2"), false, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + w2, y2, w2, rh}, id + ".f2Decay", "F2 DEC", tr("Function 2 fall time", "Czas opadania F2"), false, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + 2.0 * w2, y2, w2, rh}, id + ".f2ToFold", "→FOLD", tr("Function 2 to Wavefolder Timbre", "F2 → Wavefolder Timbre"), true, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + 3.0 * w2, y2, w2, rh}, id + ".f2ToFm", "→FM", tr("Function 2 to TZ-FM Index", "F2 → Indeks TZ-FM"), true, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + 4.0 * w2, y2, w2, rh}, id + ".f2ToPitch", "→PIT", tr("Function 2 to Principal Pitch", "F2 → Strój oscylatora"), true, wcCoral);
    drawAndRegisterSwitch(ctx, rt, {in.right() - 60.0, y2 + (rh - 38.0) * 0.5, 58.0, 38.0}, id + ".f2Loop", "F2",
                          tr("Loop Function 2 continuously", "Zapętlenie generatora F2"), wcGold, "LOOP", "1-SH");
  }

  // --- RANDOM SOURCE (Source of Uncertainty) ---
  drawSectionWithTip(ctx, rt, cRnd, "RANDOM SOURCE",
                     tr("Fluctuating & quantized West-Coast random voltage source (0% = true stop)", "Źródło losowych napięć West-Coast (0% = całkowity stop)"), wcGold);
  {
    const RectF in = cRnd.inset(6.0, 24.0);
    const double hw = in.w * 0.5;
    const double rh = in.h * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, in.y, hw, rh}, id + ".rndRate", "RATE",
                        tr("Random clock rate (0% = stopped)", "Prędkość zegara losowego (0% = stop)"), false, wcGold,
                        [](double v) { return formatLfoHzRange(v, 0.15, 16.0); });
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y, hw, rh}, id + ".rndSmooth", "SMOOTH",
                        tr("0% = stepped S&H · 100% = fluctuating smooth voltage", "0% = skokowe S&H · 100% = płynne napięcie"), false, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x, in.y + rh, hw, rh}, id + ".rndToFold", "→FOLD",
                        tr("Random voltage to Wavefolder Timbre", "Napięcie losowe → Wavefolder Timbre"), false, wcGold);
    drawAndRegisterKnob(ctx, rt, {in.x + hw, in.y + rh, hw, rh}, id + ".rndToPitch", "→PIT",
                        tr("Random voltage to quantized Pitch", "Napięcie losowe → Strój"), false, wcCoral);
  }

  // --- VOICE & OUTPUT (-dB Headroom) ---
  drawSectionWithTip(ctx, rt, cOut, "VOICE & OUTPUT",
                     tr("Poly/Mono/Unison assignment, glide & calibrated -9.0 dB headroom output", "Przydział głosów Poly/Mono/Unison, glide i wyjście z zapasem -9.0 dB"), wcBlue);
  {
    const RectF in = cOut.inset(6.0, 24.0);
    drawAndRegisterSelector(ctx, rt, {in.x, in.y, in.w, 34.0}, id + ".polyMode", "ASSIGN",
                            {{"poly", "POLY"}, {"mono", "MONO"}, {"unison", "UNI"}},
                            false, tr("Voice allocation mode", "Tryb polifonii"), wcBlue);
    const double ky = in.y + 44.0;
    const double kh = std::min(100.0, in.bottom() - ky);
    const double hw = in.w * 0.5;
    drawAndRegisterKnob(ctx, rt, {in.x, ky, hw, kh}, id + ".glide", "GLIDE",
                        tr("Portamento glide time", "Czas portamento"), false, wcBlue);
    drawAndRegisterKnob(ctx, rt, {in.x + hw, ky, hw, kh}, id + ".masterVol", "VOLUME",
                        tr("Master volume (-dB headroom)", "Głośność główna (skala -dB)"), false, wcGold);
  }
}

} // namespace VibeVolt::Ui
