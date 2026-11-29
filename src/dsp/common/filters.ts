import { asymSat, clamp, diodeClip, fastTanh } from './math.ts';

/**
 * Helper for differential transistor pair nonlinearity: linear across normal levels,
 * smoothly saturates above +/-SAT threshold like real BJT/OTA differential pairs.
 */
function satScale(x: number, satThreshold: number): number {
  return fastTanh(x / satThreshold) * satThreshold;
}

/**
 * 1. Minimooo Model V 4-Pole Transistor Ladder Filter (24 dB/oct).
 * 2x oversampled ZDF ladder with accurate CA3046/uA726 transistor headroom (~2.1)
 * so normal play stays clean & punchy while hot CP3 Mixer input warms naturally.
 */
export class Ladder24Filter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private thermal = 1e-6;
  private cSr = -1;
  private cFc = -1;
  private cG = 0;
  private cOneMinusG = 1;
  private cG2 = 0;
  private cG3 = 0;
  private cG4 = 0;

  reset(): void {
    this.s1 = this.s2 = this.s3 = this.s4 = 0;
  }

  process(input: number, cutoffHz: number, emphasis: number, sampleRate: number): number {
    const fs = sampleRate * 2;
    const fc = clamp(cutoffHz, 12, fs * 0.42);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / fs);
      const G = g / (1 + g);
      this.cG = G;
      this.cOneMinusG = 1 - G;
      const G2 = G * G;
      this.cG2 = G2;
      this.cG3 = G2 * G;
      this.cG4 = G2 * G2;
    }
    const G = this.cG;
    const oneMinusG = this.cOneMinusG;
    const G2 = this.cG2;
    const G3 = this.cG3;
    const G4 = this.cG4;
    // Exact bilinear ZDF 4-pole loop oscillates at k=4.0; k=4.55 starts self-oscillation cleanly ~88%
    const k = clamp(emphasis, 0, 1) * 4.55;
    const sat = 2.15;

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.thermal = -this.thermal;
      const sig = input + this.thermal * 0.5;
      const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
      const u = (sig - k * S) / (1 + k * G4);
      const drive = satScale(u, sat);

      const v1 = (drive - this.s1) * G;
      const y1 = satScale(v1 + this.s1, sat);
      this.s1 = y1 + v1;

      const v2 = (y1 - this.s2) * G;
      const y2 = satScale(v2 + this.s2, sat);
      this.s2 = y2 + v2;

      const v3 = (y2 - this.s3) * G;
      const y3 = satScale(v3 + this.s3, sat);
      this.s3 = y3 + v3;

      const v4 = (y3 - this.s4) * G;
      const y4 = satScale(v4 + this.s4, sat);
      this.s4 = y4 + v4;

      out = y4;
    }
    return out;
  }
}

/**
 * 2. Vintage Acid Bassline Diode Ladder Filter (~18 dB/oct asymmetrical RC ladder + coupling HPF).
 * 2x oversampled Zavalishin diode ladder with authentic diode headroom (stock does not self-oscillate
 * cleanly below extreme trim; DevilMod pushes k into squealing self-oscillation).
 */
export class Tb303DiodeLadderFilter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private hpIn = 0;
  private hpFb = 0;
  private cSr = -1;
  private cFc = -1;
  private cA = 0;
  private cHpCoeff = 0;
  private cFbHpCoeff = 0;

  reset(): void {
    this.s1 = this.s2 = this.s3 = this.s4 = 0;
    this.hpIn = this.hpFb = 0;
  }

  process(
    input: number,
    cutoffHz: number,
    resonance: number,
    sampleRate: number,
    devilMod = false
  ): number {
    const fs = sampleRate * 2;
    const fc = clamp(cutoffHz, 20, fs * 0.42);
    if (sampleRate !== this.cSr) {
      this.cSr = sampleRate;
      this.cHpCoeff = 1 - Math.exp((-2 * Math.PI * 14) / fs);
      this.cFbHpCoeff = 1 - Math.exp((-2 * Math.PI * 22) / fs);
      this.cFc = -1;
    }
    if (Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / fs);
      this.cA = g / (1 + g);
    }
    const a = this.cA;
    const hpCoeff = this.cHpCoeff;
    const fbHpCoeff = this.cFbHpCoeff;

    const r = clamp(resonance, 0, 1);
    const kMax = devilMod ? 18.0 : 15.6;
    const k = r * kMax;
    const sat = devilMod ? 1.45 : 1.75;
    const g1 = clamp(2 * a, 0, 0.95);

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.hpIn += (input - this.hpIn) * hpCoeff;
      const x = input - this.hpIn;

      this.hpFb += (this.s4 - this.hpFb) * fbHpCoeff;
      const fbSignal = this.s4 - this.hpFb * 0.45;
      const fbSat = devilMod ? asymSat(fbSignal, 1.3) : diodeClip(fbSignal, 1.1);

      const u = satScale(x - k * fbSat, sat);

      const y1 = this.s1 + g1 * (u - this.s1 + 0.5 * (this.s2 - this.s1));
      this.s1 = y1 + g1 * (u - y1);

      const y2 = this.s2 + a * (y1 - this.s2 + 0.5 * (this.s3 - this.s2));
      this.s2 = y2 + a * (y1 - y2);

      const y3 = this.s3 + a * (y2 - this.s3 + 0.5 * (this.s4 - this.s3));
      this.s3 = y3 + a * (y2 - y3);

      const y4 = this.s4 + a * (y3 - this.s4);
      this.s4 = y4 + a * (y3 - y4);

      out = y4;
    }

    // Authentic level recovery for passband attenuation when resonance is turned up
    return out * (1 + r * 0.55);
  }
}

/**
 * 3. MVS20 Dual Sallen-Key Resonant Filter (6 dB/oct HPF -> 12 dB/oct LPF).
 *  - 'V35': Rev 1 discrete transistor Sallen-Key with asymmetric resonance clipping when Peak rises
 *  - 'ota': Rev 2 LM13600 OTA topology with cleaner passband & symmetrical anti-parallel diode limit
 */
export class Mvs20Filter {
  private hp1 = 0;
  private hp2 = 0;
  private lp1 = 0;
  private lp2 = 0;
  private thermal = 1e-6;
  private cSr = -1;
  private cHpFc = -1;
  private cLpFc = -1;
  private cGHp = 0;
  private cOneMinusGHp = 1;
  private cGLp = 0;
  private cOneMinusGLp = 1;

  reset(): void {
    this.hp1 = this.hp2 = this.lp1 = this.lp2 = 0;
  }

  process(
    input: number,
    hpfHz: number,
    hpfPeak: number,
    lpfHz: number,
    lpfPeak: number,
    sampleRate: number,
    rev: 'V35' | 'ota'
  ): number {
    const fs = sampleRate * 2;
    const hpFc = clamp(hpfHz, 15, fs * 0.41);
    const lpFc = clamp(lpfHz, 20, fs * 0.41);
    if (sampleRate !== this.cSr) {
      this.cSr = sampleRate;
      this.cHpFc = -1;
      this.cLpFc = -1;
    }
    if (Math.abs(hpFc - this.cHpFc) > hpFc * 0.0005) {
      this.cHpFc = hpFc;
      const gHp = Math.tan((Math.PI * hpFc) / fs);
      const G_hp = gHp / (1 + gHp);
      this.cGHp = G_hp;
      this.cOneMinusGHp = 1 - G_hp;
    }
    if (Math.abs(lpFc - this.cLpFc) > lpFc * 0.0005) {
      this.cLpFc = lpFc;
      const gLp = Math.tan((Math.PI * lpFc) / fs);
      const G_lp = gLp / (1 + gLp);
      this.cGLp = G_lp;
      this.cOneMinusGLp = 1 - G_lp;
    }
    const G_hp = this.cGHp;
    const oneMinusGHp = this.cOneMinusGHp;
    const G_lp = this.cGLp;
    const oneMinusGLp = this.cOneMinusGLp;

    // Exact Sallen-Key self-oscillation threshold is res = 2.0 at any frequency
    const resHp = clamp(hpfPeak, 0, 1) * (rev === 'V35' ? 2.38 : 2.28);
    const resLp = clamp(lpfPeak, 0, 1) * (rev === 'V35' ? 2.42 : 2.32);

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.thermal = -this.thermal;
      const sig = input + this.thermal * 0.5;

      // Stage 1: Resonant Sallen-Key 6 dB/oct Highpass (exact ZDF solve)
      const S_hp = oneMinusGHp * (this.hp2 - G_hp * this.hp1);
      const uHpLin = (sig + resHp * S_hp) / (1 - resHp * G_hp * oneMinusGHp);
      const yHp2Est = G_hp * oneMinusGHp * (uHpLin - this.hp1) + oneMinusGHp * this.hp2;
      const hpRaw = yHp2Est * resHp;
      const hpClip =
        rev === 'V35'
          ? asymSat(hpRaw, 1.18) / 1.18
          : diodeClip(hpRaw, 0.96);
      const fbGainHp = Math.abs(hpRaw) > 1e-5 ? clamp(hpClip / hpRaw, 0, 1.15) : 1;
      const uHp = (sig + resHp * fbGainHp * S_hp) / (1 - resHp * fbGainHp * G_hp * oneMinusGHp);

      const vHp1 = (uHp - this.hp1) * G_hp;
      const yHp1 = vHp1 + this.hp1;
      this.hp1 = yHp1 + vHp1;
      const hpOut1 = uHp - yHp1;

      const vHp2 = (hpOut1 - this.hp2) * G_hp;
      const yHp2 = vHp2 + this.hp2;
      this.hp2 = yHp2 + vHp2;

      const afterHpf = rev === 'V35' ? satScale(hpOut1, 1.48) : satScale(hpOut1, 2.05);

      // Stage 2: Resonant Sallen-Key 12 dB/oct Lowpass (exact ZDF solve)
      const S_lp = oneMinusGLp * (oneMinusGLp * this.lp1 - this.lp2);
      const uLpLin = (afterHpf + resLp * S_lp) / (1 - resLp * G_lp * oneMinusGLp);
      const bpLpEst = G_lp * oneMinusGLp * uLpLin + S_lp;
      const lpRaw = bpLpEst * resLp;
      const lpClip =
        rev === 'V35'
          ? asymSat(lpRaw, 1.2) / 1.2
          : diodeClip(lpRaw, 0.94);
      const fbGainLp = Math.abs(lpRaw) > 1e-5 ? clamp(lpClip / lpRaw, 0, 1.15) : 1;
      const uLp = (afterHpf + resLp * fbGainLp * S_lp) / (1 - resLp * fbGainLp * G_lp * oneMinusGLp);

      const vLp1 = (uLp - this.lp1) * G_lp;
      const yLp1 = vLp1 + this.lp1;
      this.lp1 = yLp1 + vLp1;

      const vLp2 = (yLp1 - this.lp2) * G_lp;
      const yLp2 = vLp2 + this.lp2;
      this.lp2 = yLp2 + vLp2;

      out = rev === 'V35' ? satScale(yLp2, 1.55) : satScale(yLp2, 2.15);
    }
    return out;
  }
}

/**
 * 4. Vintage IR3109 4-Pole OTA Lowpass Filter (Vuno-106 / Vuno-60 / SH LOL).
 * 2x oversampled ZDF with linear OTA headroom (~2.2) so polyphonic Vuno pads stay pristine
 * and resonance self-oscillates smoothly across all octaves without Nyquist warping.
 */
export class Ir3109Filter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private thermal = 1e-6;
  private cSr = -1;
  private cFc = -1;
  private cG = 0;
  private cOneMinusG = 1;
  private cG2 = 0;
  private cG3 = 0;
  private cG4 = 0;

  reset(): void {
    this.s1 = this.s2 = this.s3 = this.s4 = 0;
  }

  process(
    input: number,
    cutoffHz: number,
    resonance: number,
    sampleRate: number,
    topology: 'Vuno' | 'shlol'
  ): number {
    const fs = sampleRate * 2;
    const fc = clamp(cutoffHz, 15, fs * 0.42);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / fs);
      const G = g / (1 + g);
      this.cG = G;
      this.cOneMinusG = 1 - G;
      const G2 = G * G;
      this.cG2 = G2;
      this.cG3 = G2 * G;
      this.cG4 = G2 * G2;
    }
    const G = this.cG;
    const oneMinusG = this.cOneMinusG;
    const G2 = this.cG2;
    const G3 = this.cG3;
    const G4 = this.cG4;

    const r = clamp(resonance, 0, 1);
    const k = r * (topology === 'shlol' ? 4.48 : 4.35);
    const sat = 2.25;

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.thermal = -this.thermal;
      const compInput = (topology === 'Vuno' ? input * (1 + r * 0.45) : input) + this.thermal * 0.5;
      const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
      const fb = topology === 'shlol' ? diodeClip(S, 1.15) : satScale(S, sat);
      const u = (compInput - k * fb) / (1 + k * G4);
      const drive = satScale(u, sat);

      const v1 = (drive - this.s1) * G;
      const y1 = v1 + this.s1;
      this.s1 = y1 + v1;

      const v2 = (y1 - this.s2) * G;
      const y2 = v2 + this.s2;
      this.s2 = y2 + v2;

      const v3 = (y2 - this.s3) * G;
      const y3 = v3 + this.s3;
      this.s3 = y3 + v3;

      const v4 = (y3 - this.s4) * G;
      const y4 = v4 + this.s4;
      this.s4 = y4 + v4;

      out = y4;
    }

    if (topology === 'shlol') {
      return out * (1 + r * 0.22);
    }
    return out;
  }
}

/**
 * 5. Profit-5 Filter (Rev 2 SSM2040 vs Rev 3 CEM3320) — 2x oversampled ZDF.
 */
export class ProfitFilter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private thermal = 1e-6;
  private cSr = -1;
  private cFc = -1;
  private cG = 0;
  private cOneMinusG = 1;
  private cG2 = 0;
  private cG3 = 0;
  private cG4 = 0;

  reset(): void {
    this.s1 = this.s2 = this.s3 = this.s4 = 0;
  }

  process(
    input: number,
    cutoffHz: number,
    resonance: number,
    sampleRate: number,
    rev: 'rev2_ssm2040' | 'rev3_cem3320'
  ): number {
    const fs = sampleRate * 2;
    const fc = clamp(cutoffHz, 18, fs * 0.42);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / fs);
      const G = g / (1 + g);
      this.cG = G;
      this.cOneMinusG = 1 - G;
      const G2 = G * G;
      this.cG2 = G2;
      this.cG3 = G2 * G;
      this.cG4 = G2 * G2;
    }
    const G = this.cG;
    const oneMinusG = this.cOneMinusG;
    const G2 = this.cG2;
    const G3 = this.cG3;
    const G4 = this.cG4;

    const r = clamp(resonance, 0, 1);
    const k = r * (rev === 'rev2_ssm2040' ? 4.45 : 4.4);
    const sat = rev === 'rev2_ssm2040' ? 1.85 : 2.6;

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.thermal = -this.thermal;
      const sig = input + this.thermal * 0.5;
      const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
      const u = (sig - k * S) / (1 + k * G4);

      if (rev === 'rev2_ssm2040') {
        const d = satScale(u, sat);
        const v1 = (d - this.s1) * G;
        const y1 = satScale(v1 + this.s1, sat);
        this.s1 = y1 + v1;

        const v2 = (y1 - this.s2) * G;
        const y2 = satScale(v2 + this.s2, sat);
        this.s2 = y2 + v2;

        const v3 = (y2 - this.s3) * G;
        const y3 = satScale(v3 + this.s3, sat);
        this.s3 = y3 + v3;

        const v4 = (y3 - this.s4) * G;
        const y4 = satScale(v4 + this.s4, sat);
        this.s4 = y4 + v4;

        out = y4;
      } else {
        const d = satScale(u, sat);
        const v1 = (d - this.s1) * G;
        const y1 = v1 + this.s1;
        this.s1 = y1 + v1;

        const v2 = (y1 - this.s2) * G;
        const y2 = v2 + this.s2;
        this.s2 = y2 + v2;

        const v3 = (y2 - this.s3) * G;
        const y3 = v3 + this.s3;
        this.s3 = y3 + v3;

        const v4 = (y3 - this.s4) * G;
        const y4 = v4 + this.s4;
        this.s4 = y4 + v4;

        out = y4 * (1 + r * 0.28);
      }
    }
    return out;
  }
}

/**
 * 6. Analog Poly Multi-Revision Filter (2x oversampled ZDF):
 *  - 'ovxa_24': OV-Xa 4-pole 24 dB/oct CEM3320 LPF
 *  - 'ovxa_12': OV-Xa 2-pole 12 dB/oct CEM3320 State-Variable LPF
 *  - 'svf_12': Discrete SVF 12 dB/oct State-Variable Filter with crisp LP-Notch-HP morph + BP
 */
export class OvFilter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private thermal = 1e-6;
  private cSr = -1;
  private cFc = -1;
  private cg = 0;
  private cG = 0;
  private cOneMinusG = 1;
  private cG2 = 0;
  private cG3 = 0;
  private cG4 = 0;

  reset(): void {
    this.s1 = this.s2 = this.s3 = this.s4 = 0;
  }

  process(
    input: number,
    cutoffHz: number,
    resonance: number,
    sampleRate: number,
    mode: 'ovxa_24' | 'ovxa_12' | 'svf_12',
    svfMorph = 0,
    svfBandpass = false
  ): number {
    const fs = sampleRate * 2;
    const fc = clamp(cutoffHz, 18, fs * 0.42);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / fs);
      this.cg = g;
      const G = g / (1 + g);
      this.cG = G;
      this.cOneMinusG = 1 - G;
      const G2 = G * G;
      this.cG2 = G2;
      this.cG3 = G2 * G;
      this.cG4 = G2 * G2;
    }
    const g = this.cg;
    const sat = 2.45;
    const r = clamp(resonance, 0, 1);

    if (mode === 'ovxa_24') {
      const G = this.cG;
      const oneMinusG = this.cOneMinusG;
      const G2 = this.cG2;
      const G3 = this.cG3;
      const G4 = this.cG4;
      const k = r * 4.38;
      let out = 0;

      for (let os = 0; os < 2; os++) {
        this.thermal = -this.thermal;
        const sig = input + this.thermal * 0.5;
        const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
        const u = satScale((sig - k * S) / (1 + k * G4), sat);

        const v1 = (u - this.s1) * G;
        const y1 = v1 + this.s1;
        this.s1 = y1 + v1;

        const v2 = (y1 - this.s2) * G;
        const y2 = v2 + this.s2;
        this.s2 = y2 + v2;

        const v3 = (y2 - this.s3) * G;
        const y3 = v3 + this.s3;
        this.s3 = y3 + v3;

        const v4 = (y3 - this.s4) * G;
        const y4 = v4 + this.s4;
        this.s4 = y4 + v4;
        out = y4;
      }
      return out * (1 + r * 0.22);
    }

    // 2-pole 2x oversampled ZDF State Variable Filter (OV-Xa 12dB & SVF 12dB)
    const damp = mode === 'svf_12' ? 2.0 - r * 1.94 : 2.0 - r * 1.88;
    const denom = 1 + g * (g + damp);
    let out = 0;

    for (let os = 0; os < 2; os++) {
      const hp = (input - (damp + g) * this.s1 - this.s2) / denom;
      const v1 = g * hp;
      const bp = satScale(v1 + this.s1, sat);
      this.s1 = bp + v1;
      const v2 = g * bp;
      const lp = satScale(v2 + this.s2, sat);
      this.s2 = lp + v2;

      if (mode === 'ovxa_12') {
        out = lp;
      } else if (svfBandpass) {
        out = bp;
      } else {
        const m = clamp(svfMorph, 0, 1);
        out = lp * (1 - m) + hp * m;
      }
    }
    return out;
  }
}

/**
 * 7. CARP 2600 4-Pole 24 dB/oct Filter (2x oversampled ZDF):
 *  - 'rev1_4012': Pre-1976 4012 Ladder-style transistor ladder (open top end, warm saturation)
 *  - 'rev2_4072': Post-1976 4072 ARP ladder (cleaner FET buffer, classic ~11.5 kHz ceiling)
 */
export class Carp2600Filter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private thermal = 1e-6;
  private cSr = -1;
  private cFc = -1;
  private cG = 0;
  private cOneMinusG = 1;
  private cG2 = 0;
  private cG3 = 0;
  private cG4 = 0;

  reset(): void {
    this.s1 = this.s2 = this.s3 = this.s4 = 0;
  }

  process(
    input: number,
    cutoffHz: number,
    resonance: number,
    sampleRate: number,
    rev: 'rev1_4012' | 'rev2_4072'
  ): number {
    const fs = sampleRate * 2;
    const maxHz = rev === 'rev2_4072' ? Math.min(11800, fs * 0.4) : fs * 0.42;
    const fc = clamp(cutoffHz, 14, maxHz);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / fs);
      const G = g / (1 + g);
      this.cG = G;
      this.cOneMinusG = 1 - G;
      const G2 = G * G;
      this.cG2 = G2;
      this.cG3 = G2 * G;
      this.cG4 = G2 * G2;
    }
    const G = this.cG;
    const oneMinusG = this.cOneMinusG;
    const G2 = this.cG2;
    const G3 = this.cG3;
    const G4 = this.cG4;

    const r = clamp(resonance, 0, 1);
    const k = r * (rev === 'rev1_4012' ? 4.5 : 4.38);
    const sat = rev === 'rev1_4012' ? 1.95 : 2.55;

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.thermal = -this.thermal;
      const sig = input + this.thermal * 0.5;
      const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
      const u = satScale((sig - k * S) / (1 + k * G4), sat);

      const v1 = (u - this.s1) * G;
      const y1 = satScale(v1 + this.s1, sat);
      this.s1 = y1 + v1;

      const v2 = (y1 - this.s2) * G;
      const y2 = satScale(v2 + this.s2, sat);
      this.s2 = y2 + v2;

      const v3 = (y2 - this.s3) * G;
      const y3 = satScale(v3 + this.s3, sat);
      this.s3 = y3 + v3;

      const v4 = (y3 - this.s4) * G;
      const y4 = satScale(v4 + this.s4, sat);
      this.s4 = y4 + v4;

      out = y4;
    }
    return out;
  }
}
