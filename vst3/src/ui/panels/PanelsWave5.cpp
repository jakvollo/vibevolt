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

  // TOP ROW: LOWER BASS (24%) | UPPER STRINGS & BRASS (32%) | VOCAL CHOIR (18%) | ARTICULATION & TONE (26%)
  const double tw = r.w - 3.0 * gap;
  const double wBass = tw * 0.24;
  const double wUpp  = tw * 0.32;
  const double wChr  = tw * 0.18;
  const double wArt  = tw - wBass - wUpp - wChr;
  const RectF cBass{r.x, r.y, wBass, topH};
  const RectF cUpp{cBass.right() + gap, r.y, wUpp, topH};
  const RectF cChr{cUpp.right() + gap, r.y, wChr, topH};
  const RectF cArt{cChr.right() + gap, r.y, wArt, topH};

  // --- LOWER BASS SECTION (Authentic 1974 C2–G3 Mono Split or Full Keyboard) ---
  drawSectionWithTip(ctx, rt, cBass, "LOWER BASS",
                     tr("1974 lower 20-key mono bass section (C2–G3, lowest-note priority) bypassing Triple-BBD; switchable to FULL range", "Sekcja basowa 1974 (dolne 20 klawiszy C2–G3, mono z priorytetem najniższej nuty, omija chór BBD); opcjonalnie pełny zakres FULL"), strTeal);
  {
    const RectF in = cBass.inset(8.0, 26.0);
    drawAndRegisterSwitch(ctx, rt, {in.x + 2.0, in.y, in.w - 4.0, 24.0}, id + ".bassSplit", "",
                          tr("SPLIT: authentic 1974 lower 20 keys (C2–G3, mono) | FULL: full keyboard bass", "SPLIT: autentyczne dolne 20 klawiszy 1974 (C2–G3, mono) | FULL: bas na całej klawiaturze"),
                          strTeal, "SPLIT C2–G3", "FULL RANGE");
    const double fy = in.y + 30.0;
    const double fh = in.bottom() - fy - 4.0;
    const double fw = in.w / 3.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".contraLevel", "CONTRA",
                         tr("Contra Bass 16' upright resonator", "Kontrabas 16' (rezonator dolny)"), true, strAmber);
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".celloLevel", "CELLO",
                         tr("Cello 8' woody string bass", "Wiolonczela 8' (bas smyczkowy)"), true, strAmber);
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".bassLevel", "BASS",
                         tr("Lower Bass section output level", "Poziom sekcji Lower Bass"), true, strTeal);
  }

  // --- UPPER STRINGS & BRASS (4 Dedicated 1974 Formant Stops) ---
  drawSectionWithTip(ctx, rt, cUpp, "UPPER STRINGS & BRASS",
                     tr("12-TOG divide-down 49+ voice upper section with dedicated per-stop analog formant filters", "12-TOG dzielnik oktawowy sekcji górnej z dedykowanymi analogowymi filtrami formantowymi per rejestr"), strAmber);
  {
    const RectF in = cUpp.inset(8.0, 26.0);
    struct StopF { const char* key; const char* lbl; const char* tip; uint32_t col; };
    const StopF stops[4] = {
        {"violaLevel",   "VIOLA",  "Viola 8' warm body formant",     strAmber},
        {"violinLevel",  "VIOLIN", "Violin 4' bright bow formant",   strAmber},
        {"trumpetLevel", "TRUMP",  "Trumpet 8' nasal brass formant", strRed},
        {"hornLevel",    "HORN",   "Horn 16' mellow brass formant",  strRed},
    };
    const double fw = in.w / 4.0;
    for (int i = 0; i < 4; ++i) {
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
    const double fw = in.w / 4.0;
    drawAndRegisterFader(ctx, rt, {in.x, fy, fw, fh}, id + ".crescendo", "CRESC",
                         tr("String attack crescendo time", "Czas narastania (Crescendo)"), true, strAmber,
                         [](double v) { return formatMsExp(v, 0.005, 3.5); });
    drawAndRegisterFader(ctx, rt, {in.x + fw, fy, fw, fh}, id + ".sustain", "SUSTAIN",
                         tr("String release / sustain tail", "Czas wybrzmienia (Sustain / Release)"), true, strAmber,
                         [](double v) { return formatMsExp(v, 0.015, 6.0); });
    drawAndRegisterFader(ctx, rt, {in.x + 2.0 * fw, fy, fw, fh}, id + ".brilliance", "TONE",
                         tr("Master brilliance filter / top-end tilt", "Jasność i otwarcie góry (Brilliance)"), true, strAmber);
    drawAndRegisterFader(ctx, rt, {in.x + 3.0 * fw, fy, fw, fh}, id + ".glide", "GLIDE",
                         tr("Portamento / glide between notes (0% = pure 1974 divide-down bypass)", "Portamento / płynne przejście między nutami (0% = czysty układ 1974)"),
                         true, strTeal,
                         [](double v) { return v <= 0.001 ? std::string("OFF") : formatMsExp(v, 0.012, 1.4); });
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
                        tr("Vibrato fade-in delay", "Opóźnienie wejścia vibrato"), false, strAmber,
                        [](double v) { return v <= 0.005 ? std::string("0ms") : formatMsExp(v, 0.0, 2.5); });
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
// 16. Bucha · West 259 (1975 200-Series Aluminum Modular Skiff: 259 · 292 · 281 · 266)
// ============================================================================

void UiApp::renderWc259Panel(BLContext& ctx, const ResolvedTheme& rt, const RectF& r) {
  const std::string id = "wc259";

  // Authentic 1975 200-Series color-coded skirted knob caps
  const uint32_t capBlue   = 0xFF2563EBu; // Pitch / Frequency / Wave Morph
  const uint32_t capRed    = 0xFFDC2626u; // Wavefolder Timbre / Symmetry / FM / Strike
  const uint32_t capTeal   = 0xFF0D9488u; // 292 Low-Pass Gate
  const uint32_t capYellow = 0xFFD97706u; // 281 Function & 266 Uncertainty
  const uint32_t capDark   = 0xFF334155u; // Utility / Output

  // West-259 default instrument palette is 100% overridable by active global themes!
  // Sun/Moon toggle in the panel corner switches between light brushed-aluminum and dark/themed faceplate.
  const bool themeOverride = !themes_.activePackId().empty();
  const bool lightPlate = themeOverride ? wc259DarkMode_ : !wc259DarkMode_;
  const bool isForgebit259 = (rt.pbrFinish == PbrFinish::ForgebitHardpixel || rt.panelStyle == PanelStyle::HardpixelPlate);

  ResolvedTheme alRt = rt;
  if (lightPlate) {
    if (isForgebit259) {
      // Muted weathered light-steel industrial plate for Forgebit (calm contrast, zero eye-burn!)
      alRt.colors.panel     = 0xFF6E7782u;
      alRt.colors.sectionBg = 0xFF7A838Fu;
      alRt.colors.border    = 0xFF282F38u;
      alRt.colors.text      = 0xFF0E1115u;
      alRt.colors.dim       = 0xFF1E242Cu;
      alRt.colors.lcdBg     = 0xFF0C1014u;
      alRt.colors.lcdText   = 0xFFF59E0Bu;
      // Preserve Forgebit's hardpixel gear knobs & industrial enamel!
    } else {
      alRt.colors.panel     = 0xFFC5CCD6u;
      alRt.colors.sectionBg = 0xFFD2D8E0u;
      alRt.colors.border    = 0xFF7A8596u;
      alRt.colors.text      = 0xFF141B26u;
      alRt.colors.dim       = 0xFF334155u;
      alRt.colors.lcdBg     = 0xFF0C121Cu;
      alRt.colors.lcdText   = 0xFFF59E0Bu;
      alRt.knobStyle        = KnobStyle::BrushedSilver;
    }
  } else if (!themeOverride) {
    alRt.colors.panel     = 0xFF1A202Cu;
    alRt.colors.sectionBg = 0xFF141923u;
    alRt.colors.border    = 0xFF334155u;
    alRt.colors.text      = 0xFFE2E8F0u;
    alRt.colors.dim       = 0xFF94A3B8u;
    alRt.colors.lcdBg     = 0xFF080C14u;
    alRt.colors.lcdText   = 0xFFF59E0Bu;
  }

  ResolvedTheme darkCtlRt = alRt;
  if (lightPlate) {
    darkCtlRt.colors.text = 0xFFF8FAFCu;
    darkCtlRt.colors.dim  = 0xFFCBD5E1u;
  }
  const uint32_t lblCol = lightPlate ? (isForgebit259 ? 0xFF14181Eu : 0xFF334155u) : alRt.colors.dim;
  const uint32_t headingCol = lightPlate ? (isForgebit259 ? 0xFF0E1115u : 0xFF141B26u) : alRt.colors.text;

  auto draw200Selector = [&](const RectF& sr, const std::string& paramId, const char* title,
                             const std::vector<DropdownOption>& opts,
                             const char* tip, uint32_t acc) {
    drawText(ctx, themes_.makeMonoFont(8.4f, true), title, sr.cx(), sr.y + 5.0, sr.w, lblCol, TextAlign::Center);
    drawAndRegisterSelector(ctx, darkCtlRt, {sr.x, sr.y + 11.0, sr.w, sr.h - 11.0}, paramId, "", opts, false, tip, acc);
  };
  auto draw200Switch = [&](const RectF& sr, const std::string& paramId, const char* title,
                           const char* tip, uint32_t acc, const char* onLbl, const char* offLbl) {
    drawAndRegisterSwitch(ctx, darkCtlRt, {sr.x, sr.y, sr.w, sr.h - 12.0}, paramId, "", tip, acc, onLbl, offLbl);
    drawText(ctx, themes_.makeMonoFont(8.4f, true), title, sr.cx(), sr.bottom() - 4.0, sr.w, lblCol, TextAlign::Center);
  };

  if (lightPlate) {
    if (isForgebit259) {
      drawHardpixelRectBevel(ctx, r.x, r.y, r.w, r.h, 0xFF66707Cu, 0xFF8C97A6u, 0xFF3A424Du, 0xFF090B0Eu, false);
    } else {
      BLGradient plateGrad(BLLinearGradientValues(r.x, r.y, r.x, r.bottom()));
      plateGrad.add_stop(0.0, BLRgba32(0xFFD5DCE4u));
      plateGrad.add_stop(0.5, BLRgba32(0xFFC5CDD7u));
      plateGrad.add_stop(1.0, BLRgba32(0xFFB5BECAu));
      ctx.set_fill_style(plateGrad);
      ctx.fill_round_rect(r.x, r.y, r.w, r.h, 5.0);
      drawMicroGrain(ctx, themes_, r, 0.032f);
      ctx.set_stroke_style(BLRgba32(0xFF5D6778u));
      ctx.set_stroke_width(1.2);
      ctx.stroke_round_rect(r.x + 0.6, r.y + 0.6, r.w - 1.2, r.h - 1.2, 5.0);
    }
  } else if (isForgebit259) {
    drawHardpixelRectBevel(ctx, r.x, r.y, r.w, r.h, 0xFF15191Eu, 0xFF3A424Du, 0xFF0A0C0Fu, 0xFF080A0Du, false);
  } else {
    ctx.set_fill_style(BLRgba32(ThemeEngine::withAlpha(alRt.colors.panel, 225)));
    ctx.fill_round_rect(r.x, r.y, r.w, r.h, 5.0);
    ctx.set_stroke_style(BLRgba32(alRt.colors.border));
    ctx.set_stroke_width(1.1);
    ctx.stroke_round_rect(r.x + 0.6, r.y + 0.6, r.w - 1.2, r.h - 1.2, 5.0);
  }

  auto draw200Module = [&](const RectF& mr, const char* modCode, const char* title, const char* tip, uint32_t stripeCol) {
    if (isForgebit259) {
      const EnamelRamp se = makeIndustrialEnamelRamp(stripeCol);
      if (lightPlate) {
        drawHardpixelRectBevel(ctx, mr.x, mr.y, mr.w, mr.h, 0xFF7B8490u, 0xFFA2ACB8u, 0xFF47505Cu, 0xFF090B0Eu, true);
        ctx.save();
        ctx.clip_to_rect(BLRect(snapPx(mr.x) + 2.0, snapPx(mr.y) + 2.0, std::max(0.0, snapPx(mr.w) - 4.0), std::max(0.0, snapPx(mr.h) - 4.0)));
        ctx.set_global_alpha(0.18);
        BLPattern platePat(themes_.hardpixelSprites().forgedSteelTile(), BL_EXTEND_MODE_REPEAT);
        ctx.set_fill_style(platePat);
        ctx.fill_rect(mr.x, mr.y, mr.w, mr.h);
        ctx.restore();
      } else {
        drawSectionCard(ctx, themes_, alRt, mr, "", stripeCol);
      }
      const double hdrH = 22.0;
      const double sx = snapPx(mr.x), sy = snapPx(mr.y), sw = snapPx(mr.w);
      drawHardpixelRectBevel(ctx, sx + 2.0, sy + 2.0, sw - 4.0, hdrH - 1.0, 0xFF1A2027u, 0xFF3E4652u, 0xFF0B0E12u, 0xFF080A0Du, false);
      ctx.set_fill_style(BLRgba32(se.base));
      ctx.fill_rect(sx + 3.0, sy + hdrH - 1.0, sw - 6.0, 2.0);
      drawHardpixelText(ctx, 9.0f, modCode, sx + 10.0, sy + 11.5, 34.0, se.led, 0);
      drawHardpixelText(ctx, 9.0f, title, sx + 38.0, sy + 11.5, sw - 48.0, 0xFFF1F5F9u, 0);
      registerCustomHit({mr.x, mr.y, mr.w, hdrH + 2.0}, std::string("wc.hdr.") + modCode + "." + title,
                        std::string(modCode) + " · " + title, tip, [](double, double, int, Modifiers) {});
      return;
    }

    if (lightPlate) {
      BLGradient mg(BLLinearGradientValues(mr.x, mr.y, mr.x, mr.bottom()));
      mg.add_stop(0.0, BLRgba32(0xFFDCE2E9u));
      mg.add_stop(1.0, BLRgba32(0xFFC7CFD9u));
      ctx.set_fill_style(mg);
      ctx.fill_round_rect(mr.x, mr.y, mr.w, mr.h, 3.0);
      ctx.set_stroke_style(BLRgba32(0xFF697485u));
      ctx.set_stroke_width(1.1);
      ctx.stroke_round_rect(mr.x + 0.5, mr.y + 0.5, mr.w - 1.0, mr.h - 1.0, 3.0);
    } else {
      drawSectionCard(ctx, themes_, alRt, mr, "", stripeCol);
    }

    // Top anodized header band + color stripe
    const double hdrH = 22.0;
    ctx.set_fill_style(BLRgba32(0xFF1D2430u));
    ctx.fill_round_rect(mr.x + 1.0, mr.y + 1.0, mr.w - 2.0, hdrH, 2.0);
    ctx.set_fill_style(BLRgba32(stripeCol));
    ctx.fill_rect(mr.x + 1.0, mr.y + hdrH - 1.5, mr.w - 2.0, 2.5);

    auto drawScrew = [&](double sx, double sy) {
      ctx.set_fill_style(BLRgba32(0xFF8C97A8u));
      ctx.fill_circle(sx, sy, 3.0);
      ctx.set_stroke_style(BLRgba32(0xFF3A4352u));
      ctx.set_stroke_width(0.8);
      ctx.stroke_circle(sx, sy, 3.0);
      ctx.stroke_line(sx - 1.8, sy - 1.0, sx + 1.8, sy + 1.0);
    };
    drawScrew(mr.x + 8.0, mr.y + 11.5);
    drawScrew(mr.right() - 8.0, mr.y + 11.5);
    drawScrew(mr.x + 8.0, mr.bottom() - 7.5);
    drawScrew(mr.right() - 8.0, mr.bottom() - 7.5);

    drawText(ctx, themes_.makeMonoFont(9.2f, true), modCode, mr.x + 17.0, mr.y + 11.5, 36.0, stripeCol, TextAlign::Left);
    drawText(ctx, themes_.makeSansFont(9.6f, true), title, mr.x + 48.0, mr.y + 11.5, mr.w - 66.0, 0xFFF1F5F9u, TextAlign::Left);

    registerCustomHit({mr.x, mr.y, mr.w, hdrH + 2.0}, std::string("wc.hdr.") + modCode + "." + title,
                      std::string(modCode) + " · " + title, tip, [](double, double, int, Modifiers) {});
  };

  // Authentic 4-column vertical 200-Series Skiff Layout:
  // [259 MODULATION OSC (23.5%)] | [259 PRINCIPAL & TIMBRE (27%)] | [292 LOW-PASS GATE & OUT (21.5%)] | [281 FUNC / 266 RANDOM (28%)]
  const double pad = 5.0;
  const double mGap = 5.0;
  const RectF inner = r.inset(pad, pad);
  const double availW = inner.w - 3.0 * mGap;
  const double wMod = availW * 0.235;
  const double wPri = availW * 0.270;
  const double wLpg = availW * 0.215;
  const double wRgt = availW - wMod - wPri - wLpg;

  const RectF mMod{inner.x, inner.y, wMod, inner.h};
  const RectF mPri{mMod.right() + mGap, inner.y, wPri, inner.h};
  const RectF mLpg{mPri.right() + mGap, inner.y, wLpg, inner.h};
  const double h281 = (inner.h - mGap) * 0.62;
  const double h266 = inner.h - mGap - h281;
  const RectF m281{mLpg.right() + mGap, inner.y, wRgt, h281};
  const RectF m266{m281.x, m281.bottom() + mGap, wRgt, h266};

  // === MODULE 1: 259 · MODULATION OSCILLATOR (Left Half of Real 259!) ===
  draw200Module(mMod, "259", "MODULATION OSC",
                tr("259 Left Section: Modulation Oscillator with Track/Audio/LO modes, Thru-Zero Linear FM, AM/Ring & Mod→Timbre bus",
                   "Lewa sekcja 259: Oscylator modulujący (Track/Audio/LO), Thru-Zero Linear FM, AM/Ring i modulacja Timbre"),
                capBlue);
  {
    const RectF in{mMod.x + 8.0, mMod.y + 28.0, mMod.w - 16.0, mMod.h - 42.0};
    draw200Selector({in.x, in.y, in.w, 34.0}, id + ".modMode", "FREQ MODE",
                    {{"track", "TRACK"}, {"audio", "AUDIO"}, {"lo", "LO (LFO)"}},
                    tr("Modulator frequency tracking mode", "Tryb śledzenia częstotliwości modulatora"), capBlue);
    draw200Selector({in.x, in.y + 42.0, in.w, 34.0}, id + ".modWave", "WAVEFORM",
                    {{"sine", "SIN"}, {"tri", "TRI"}, {"saw", "SAW"}, {"square", "SQR"}},
                    tr("Modulator waveform", "Kształt fali modulatora"), capBlue);

    // Big Blue Pitch knobs (Coarse + Fine)
    const double yPitch = in.y + 88.0;
    const double hw = in.w * 0.5;
    drawAndRegisterKnob(ctx, alRt, {in.x, yPitch, hw, 94.0}, id + ".modCoarse", "PITCH",
                        tr("Modulator pitch offset (-24..+24 st)", "Przesunięcie stroju modulatora (-24..+24 st)"), true, capBlue, fmtSemiW5);
    drawAndRegisterKnob(ctx, alRt, {in.x + hw, yPitch, hw, 94.0}, id + ".modFine", "FINE",
                        tr("Modulator fine tune / detune", "Precyzyjne strojenie modulatora"), true, capBlue, fmtFineW5);

    // Hairline silkscreen divider: MODULATION INDEX BUS (high contrast on BOTH light and dark plates!)
    const double divY = yPitch + 104.0;
    ctx.set_stroke_style(BLRgba32(lightPlate ? (isForgebit259 ? 0xFF3E4652u : 0xFF7D8899u) : 0xFF475569u));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(in.x + 4.0, divY, in.right() - 4.0, divY);
    drawText(ctx, themes_.makeMonoFont(8.2f, true), "MODULATION INDEX", in.cx(), divY + 11.0, in.w, headingCol, TextAlign::Center);

    // Red Modulation Depth knobs (TZ FM, AM/RING, MOD→FOLD)
    const double yMod = divY + 20.0;
    const double cw3 = in.w / 3.0;
    const double khMod = std::min(104.0, in.bottom() - yMod);
    drawAndRegisterKnob(ctx, alRt, {in.x, yMod, cw3, khMod}, id + ".fmIndex", "TZ FM",
                        tr("Thru-Zero Linear FM depth (true zero-crossing phase reversal)", "Głębokość Thru-Zero Linear FM"), false, capRed);
    drawAndRegisterKnob(ctx, alRt, {in.x + cw3, yMod, cw3, khMod}, id + ".amAmt", "AM/RNG",
                        tr("Balanced amplitude / ring modulation", "Modulacja amplitudy / Ring Mod"), false, capRed);
    drawAndRegisterKnob(ctx, alRt, {in.x + 2.0 * cw3, yMod, cw3, khMod}, id + ".modToFold", "→FOLD",
                        tr("Modulator directly drives wavefolder timbre", "Bezpośrednia modulacja Wavefolder Timbre"), false, capRed);
  }

  // === MODULE 2: 259 · PRINCIPAL OSCILLATOR & WAVEFOLDER (Right Half of Real 259!) ===
  draw200Module(mPri, "259", "PRINCIPAL · TIMBRE",
                tr("259 Right Section: Principal Complex Oscillator with 2× oversampled 5/7-stage analog diode Wavefolder & Symmetry",
                   "Prawa sekcja 259: Główny oscylator złożony z 2× nadpróbkowanym 5/7-stopniowym diodowym Wavefolderem i Symetrią"),
                capRed);
  {
    const RectF in{mPri.x + 8.0, mPri.y + 28.0, mPri.w - 16.0, mPri.h - 42.0};
    const double hw = in.w * 0.5;

    // Hero Red Wavefolder knobs at top (just like the iconic 259 Timbre & Symmetry!)
    drawAndRegisterKnob(ctx, alRt, {in.x, in.y, hw, 102.0}, id + ".foldTimbre", "TIMBRE",
                        tr("Analog diode wavefolder harmonic drive", "Nasycenie i składanie fali (Wavefolder Timbre)"), false, capRed);
    drawAndRegisterKnob(ctx, alRt, {in.x + hw, in.y, hw, 102.0}, id + ".foldSymmetry", "SYMMETRY",
                        tr("Wavefolder DC bias symmetry (even vs odd harmonics)", "Symetria DC wavefoldera (parzyste vs nieparzyste harmoniczne)"), true, capRed);

    // Recessed oscilloscope transfer preview directly beneath Timbre & Symmetry
    const RectF viz{in.x + 4.0, in.y + 108.0, in.w - 8.0, 56.0};
    if (isForgebit259) {
      drawOledWindow(ctx, alRt, viz, 0xFFF59E0Bu, 0.0, false);
    } else {
      ctx.set_fill_style(BLRgba32(0xFF0B111Bu));
      ctx.fill_round_rect(viz.x, viz.y, viz.w, viz.h, 4.0);
      ctx.set_stroke_style(BLRgba32(0xFF475569u));
      ctx.set_stroke_width(1.2);
      ctx.stroke_round_rect(viz.x + 0.5, viz.y + 0.5, viz.w - 1.0, viz.h - 1.0, 4.0);
    }
    const double traceCy = viz.y + 33.0;
    ctx.set_stroke_style(BLRgba32(0x2894A3B8u));
    ctx.set_stroke_width(0.8);
    ctx.stroke_line(viz.x + 4.0, traceCy, viz.right() - 4.0, traceCy);
    ctx.stroke_line(viz.cx(), viz.y + 14.0, viz.cx(), viz.bottom() - 4.0);

    const double foldAmt = model_.getNum(id, "foldTimbre", 0.42);
    const double sym = (model_.getNum(id, "foldSymmetry", 0.5) - 0.5) * 0.9;
    const double gain = 1.0 + foldAmt * 4.5;
    if (isForgebit259) {
      const int pts = 48;
      double prevX = 0.0, prevY = 0.0;
      for (int i = 0; i <= pts; ++i) {
        const double t = static_cast<double>(i) / pts;
        double s = std::sin(t * 6.28318530718 * 2.0);
        double v = std::sin((s * gain + sym) * 1.57079632679) * 0.85;
        const double px = snapPx(viz.x + 6.0 + t * (viz.w - 12.0));
        const double py = snapPx(traceCy - v * 17.5);
        if (i > 0) drawHardpixelLine(ctx, prevX, prevY, px, py, 0xFFF59E0Bu, 2);
        prevX = px;
        prevY = py;
      }
    } else {
      BLPath wp;
      const int pts = 84;
      for (int i = 0; i <= pts; ++i) {
        const double t = static_cast<double>(i) / pts;
        double s = std::sin(t * 6.28318530718 * 2.0);
        double v = std::sin((s * gain + sym) * 1.57079632679) * 0.85;
        const double px = viz.x + 6.0 + t * (viz.w - 12.0);
        const double py = traceCy - v * 17.5;
        if (i == 0) wp.move_to(px, py);
        else wp.line_to(px, py);
      }
      ctx.set_stroke_style(BLRgba32(0xFFF59E0Bu));
      ctx.set_stroke_width(1.7);
      ctx.stroke_path(wp);
    }
    drawText(ctx, themes_.makeMonoFont(7.2f, true), "2x OS WAVEFOLDER", viz.x + 7.0, viz.y + 8.5, 130.0, 0xCCF59E0Bu, TextAlign::Left);

    // Lower Principal Oscillator Core (Blue Morph, Sub Sine, Glide + Poly Mode)
    const double yCore = viz.bottom() + 10.0;
    const double cw3 = in.w / 3.0;
    drawAndRegisterKnob(ctx, alRt, {in.x, yCore, cw3, 94.0}, id + ".waveMorph", "MORPH",
                        tr("Principal waveform morph: Sine → Tri → Saw → Square", "Morfing fali głównej: Sinus → Tri → Piła → Kwadrat"), false, capBlue, fmtWaveMorph);
    drawAndRegisterKnob(ctx, alRt, {in.x + cw3, yCore, cw3, 94.0}, id + ".subLevel", "SUB SINE",
                        tr("Clean sub-octave sine oscillator (-1 oct)", "Czysty sub-oscylator sinusoidalny (-1 okt)"), false, capBlue);
    drawAndRegisterKnob(ctx, alRt, {in.x + 2.0 * cw3, yCore, cw3, 94.0}, id + ".glide", "GLIDE",
                        tr("Portamento / pitch slew time", "Czas portamento / glide"), false, capBlue,
                        [](double v) { return v <= 0.01 ? std::string("0ms") : formatMsExp(v, 0.004, 0.8, 2.0); });

    draw200Selector({in.x, in.bottom() - 36.0, in.w, 34.0}, id + ".polyMode", "VOICE ASSIGN",
                    {{"poly", "POLY 4"}, {"mono", "MONO"}, {"unison", "UNISON"}},
                    tr("Voice allocation mode", "Tryb przydziału głosów"), capBlue);
  }

  // === MODULE 3: 292 · LOW-PASS GATE & MASTER OUTPUT ===
  draw200Module(mLpg, "292", "LOW-PASS GATE",
                tr("292 Organic CdS Vactrol Low-Pass Gate (BOTH / LPF / VCA) with woody decay, strike transient & -dB master",
                   "292 Organiczny CdS Vactrol Low-Pass Gate (BOTH / LPF / VCA) z drewnianym ogonem, impulsem Strike i masterem -dB"),
                capTeal);
  {
    const RectF in{mLpg.x + 8.0, mLpg.y + 28.0, mLpg.w - 16.0, mLpg.h - 42.0};
    draw200Selector({in.x, in.y, in.w, 34.0}, id + ".lpgMode", "GATE MODE",
                    {{"both", "BOTH"}, {"lpf", "LPF"}, {"vca", "VCA"}},
                    tr("LPG Mode: BOTH (Filter+VCA), LPF, or VCA", "Tryb LPG: BOTH (Filtr+VCA), LPF lub VCA"), capTeal);
    draw200Selector({in.x, in.y + 42.0, in.w, 34.0}, id + ".lpgSpeed", "VACTROL CELL",
                    {{"fast", "FAST"}, {"med", "MED"}, {"slow", "SLOW"}},
                    tr("CdS Vactrol photocell response speed", "Szybkość fotokomórki CdS Vactrol"), capTeal);

    const double hw = in.w * 0.5;
    const double yK1 = in.y + 86.0;
    drawAndRegisterKnob(ctx, alRt, {in.x, yK1, hw, 88.0}, id + ".lpgOffset", "OFFSET",
                        tr("LPG standing level / drone bias", "Otwarcie bazowe LPG (Drone / Bias)"), false, capTeal);
    drawAndRegisterKnob(ctx, alRt, {in.x + hw, yK1, hw, 88.0}, id + ".lpgRes", "RESON",
                        tr("LPG 12dB filter resonance", "Rezonans 12dB filtra LPG"), false, capTeal);

    const double yK2 = yK1 + 90.0;
    drawAndRegisterKnob(ctx, alRt, {in.x, yK2, hw, 88.0}, id + ".lpgDecay", "DECAY",
                        tr("Vactrol organic ring-out tail (ms/s)", "Organiczny ogon zaniku Vactrol (ms/s)"), false, capTeal,
                        [](double v) { return formatMsExp(v, 0.025, 2.4, 2.1); });
    drawAndRegisterKnob(ctx, alRt, {in.x + hw, yK2, hw, 88.0}, id + ".strikeAmt", "STRIKE",
                        tr("Percussive bongo/mallet strike transient", "Perkusyjny impuls ataku (Strike / Bongo)"), false, capRed);

    // Calibrated -dB Master Volume horizontal fader with crisp legible readout in BOTH light & dark modes!
    const double yOut = in.bottom() - 40.0;
    ctx.set_stroke_style(BLRgba32(lightPlate ? (isForgebit259 ? 0xFF3E4652u : 0xFF7D8899u) : 0xFF475569u));
    ctx.set_stroke_width(1.0);
    ctx.stroke_line(in.x + 4.0, yOut - 6.0, in.right() - 4.0, yOut - 6.0);
    const std::string volTxt = model_.formatParamValue(id + ".masterVol", model_.getNum(id, "masterVol", 0.65));
    drawText(ctx, themes_.makeMonoFont(8.4f, true), "OUTPUT · " + volTxt, in.cx(), yOut + 4.0, in.w, headingCol, TextAlign::Center);
    drawAndRegisterFader(ctx, alRt, {in.x + 2.0, yOut + 14.0, in.w - 4.0, 24.0}, id + ".masterVol", "",
                         tr("Instrument master output level", "Poziom wyjściowy instrumentu"), false, capDark);
  }

  // === MODULE 4A (Top-Right): 281 · DUAL FUNCTION GENERATOR (strictly ms/s!) ===
  draw200Module(m281, "281", "DUAL FUNCTION",
                tr("281 Dual West-Coast Function Generators (F1 → LPG, F2 → Timbre/FM/Pitch) with Cycle/Loop mode",
                   "281 Podwójne generatory funkcji West-Coast (F1 → LPG, F2 → Timbre/FM/Pitch) z trybem Loop"),
                capYellow);
  {
    const RectF in{m281.x + 7.0, m281.y + 26.0, m281.w - 14.0, m281.h - 38.0};
    const double rh = in.h * 0.5;
    const double swW = 54.0;
    const double knobAreaW = in.w - swW - 4.0;

    // Row 1 (4 equal columns): F1 ATK | F1 DEC | CURVE | →FOLD  + [F1 LOOP]
    const double w4 = knobAreaW / 4.0;
    drawAndRegisterKnob(ctx, alRt, {in.x, in.y, w4, rh}, id + ".f1Attack", "F1 ATK",
                        tr("Function 1 rise time", "Czas narastania F1"), false, capYellow,
                        [](double v) { return formatMsExp(v, 0.001, 2.2, 2.2); });
    drawAndRegisterKnob(ctx, alRt, {in.x + w4, in.y, w4, rh}, id + ".f1Decay", "F1 DEC",
                        tr("Function 1 fall time", "Czas opadania F1"), false, capYellow,
                        [](double v) { return formatMsExp(v, 0.025, 3.8, 2.2); });
    drawAndRegisterKnob(ctx, alRt, {in.x + 2.0 * w4, in.y, w4, rh}, id + ".f1Curve", "CURVE",
                        tr("Log / Exp slope curve", "Krzywa opadania Log/Exp"), false, capYellow);
    drawAndRegisterKnob(ctx, alRt, {in.x + 3.0 * w4, in.y, w4, rh}, id + ".f2ToFold", "F2→FLD",
                        tr("Function 2 to Wavefolder Timbre", "F2 → Wavefolder Timbre"), true, capRed);
    draw200Switch({in.right() - swW, in.y + (rh - 38.0) * 0.5, swW, 38.0}, id + ".f1Loop", "F1",
                  tr("Cycle/Loop Function 1 continuously", "Ciągłe zapętlenie generatora F1"), capYellow, "LOOP", "1-SH");

    // Row 2 (4 equal columns): F2 ATK | F2 DEC | →FM | →PIT  + [F2 LOOP]
    const double y2 = in.y + rh;
    drawAndRegisterKnob(ctx, alRt, {in.x, y2, w4, rh}, id + ".f2Attack", "F2 ATK",
                        tr("Function 2 rise time", "Czas narastania F2"), false, capYellow,
                        [](double v) { return formatMsExp(v, 0.001, 2.2, 2.2); });
    drawAndRegisterKnob(ctx, alRt, {in.x + w4, y2, w4, rh}, id + ".f2Decay", "F2 DEC",
                        tr("Function 2 fall time", "Czas opadania F2"), false, capYellow,
                        [](double v) { return formatMsExp(v, 0.020, 3.5, 2.2); });
    drawAndRegisterKnob(ctx, alRt, {in.x + 2.0 * w4, y2, w4, rh}, id + ".f2ToFm", "F2→FM",
                        tr("Function 2 to TZ-FM Index", "F2 → Indeks TZ-FM"), true, capRed);
    drawAndRegisterKnob(ctx, alRt, {in.x + 3.0 * w4, y2, w4, rh}, id + ".f2ToPitch", "F2→PIT",
                        tr("Function 2 to Principal Pitch", "F2 → Strój oscylatora"), true, capBlue);
    draw200Switch({in.right() - swW, y2 + (rh - 38.0) * 0.5, swW, 38.0}, id + ".f2Loop", "F2",
                  tr("Cycle/Loop Function 2 continuously", "Ciągłe zapętlenie generatora F2"), capYellow, "LOOP", "1-SH");
  }

  // === MODULE 4B (Bottom-Right): 266 · SOURCE OF UNCERTAINTY ===
  draw200Module(m266, "266", "UNCERTAINTY",
                tr("266 Fluctuating & quantized West-Coast random voltage source (0% = true stop)",
                   "266 Źródło losowych napięć West-Coast (0% = całkowity stop)"),
                capYellow);
  {
    const RectF in{m266.x + 7.0, m266.y + 26.0, m266.w - 14.0, m266.h - 38.0};
    const double cw4 = in.w / 4.0;
    const double kh = std::min(96.0, in.h);
    const double ky = in.cy() - kh * 0.5;
    drawAndRegisterKnob(ctx, alRt, {in.x, ky, cw4, kh}, id + ".rndRate", "RATE",
                        tr("Random clock rate (0% = stopped)", "Prędkość zegara losowego (0% = stop)"), false, capYellow,
                        [](double v) { return formatLfoHzRange(v, 0.15, 16.0); });
    drawAndRegisterKnob(ctx, alRt, {in.x + cw4, ky, cw4, kh}, id + ".rndSmooth", "SMOOTH",
                        tr("Fluctuating slew vs stepped quantized random", "Płynny dryf vs schodkowe napięcie losowe"), false, capYellow);
    drawAndRegisterKnob(ctx, alRt, {in.x + 2.0 * cw4, ky, cw4, kh}, id + ".rndToFold", "→FOLD",
                        tr("Random voltage to Wavefolder Timbre", "Losowe napięcie → Wavefolder Timbre"), false, capRed);
    drawAndRegisterKnob(ctx, alRt, {in.x + 3.0 * cw4, ky, cw4, kh}, id + ".rndToPitch", "→PITCH",
                        tr("Random voltage to Principal Pitch", "Losowe napięcie → Strój oscylatora"), false, capBlue);
  }

  // Dedicated Sun / Moon faceplate light/dark toggle in the top-right panel margin (outside audio modules)
  {
    const RectF dmR{r.right() - 25.0, r.y + 4.0, 20.0, 20.0};
    const bool hov = (hoveredId_ == "wc259.darkmode");
    if (isForgebit259) {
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
    registerCustomHit(dmR, "wc259.darkmode",
                      lightPlate ? tr("Switch West 259 to Dark / Theme Mode", "Przełącz West 259 na tryb ciemny / motyw")
                                 : tr("Switch West 259 to Light Aluminum Mode", "Przełącz West 259 na jasny panel aluminiowy"),
                      tr("Toggles West 259 faceplate between brushed aluminum and dark/themed mode",
                         "Przełącza panel West 259 między jasnym aluminium a trybem ciemnym / motywem"),
                      [this](double, double, int btn, Modifiers) {
                        if (btn == 0) { wc259DarkMode_ = !wc259DarkMode_; dirty_ = true; }
                      });
  }
}
} // namespace VibeVolt::Ui
