import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { clamp, fastTanh, polyBlep, softLimit } from '../common/math.ts';
import { NoiseGenerator } from '../common/oscillators.ts';
import type { DrumInstrument } from '../common/types.ts';

export const D808_VOICES = [
  'bd', 'sd', 'lt', 'mt', 'ht', 'rs', 'cp', 'cb', 'cy', 'oh', 'ch',
] as const;

export type D808VoiceId = (typeof D808_VOICES)[number];

class BridgedTResonator {
  private x = 0;
  private v = 0;
  private cSr = -1;
  private cFreq = -1;
  private cDec = -1;
  private cr = 0;
  private cCos = 1;
  private cSin = 0;

  isActive(): boolean {
    return Math.abs(this.x) + Math.abs(this.v) > 1e-6;
  }

  excite(impulse: number): void {
    this.v += impulse;
  }

  process(freqHz: number, decaySamples: number, sampleRate: number): number {
    const f = clamp(freqHz, 20, sampleRate * 0.42);
    const dec = Math.max(10, decaySamples);
    if (sampleRate !== this.cSr || Math.abs(f - this.cFreq) > 0.05 || Math.abs(dec - this.cDec) > 0.5) {
      this.cSr = sampleRate;
      this.cFreq = f;
      this.cDec = dec;
      this.cr = Math.exp(-1 / dec);
      const w = (2 * Math.PI * f) / sampleRate;
      this.cCos = Math.cos(w);
      this.cSin = Math.sin(w);
    }
    const nx = this.cr * (this.cCos * this.x + this.cSin * this.v);
    const nv = this.cr * (-this.cSin * this.x + this.cCos * this.v);
    this.x = nx;
    this.v = nv;
    return this.x;
  }
}

class BiquadBpf {
  private z1 = 0;
  private z2 = 0;
  private a0 = 0;
  private a2 = 0;
  private b1 = 0;
  private b2 = 0;
  private cachedSr = 0;
  private cachedFc = 0;
  private cachedQ = 0;

  private updateCoeffs(fc: number, q: number, sampleRate: number): void {
    const cFc = clamp(fc, 20, sampleRate * 0.45);
    if (this.cachedSr === sampleRate && Math.abs(this.cachedFc - cFc) < 0.1 && Math.abs(this.cachedQ - q) < 0.01) {
      return;
    }
    this.cachedSr = sampleRate;
    this.cachedFc = cFc;
    this.cachedQ = q;
    const w0 = (2 * Math.PI * cFc) / sampleRate;
    const alpha = Math.sin(w0) / (2 * q);
    const norm = 1 / (1 + alpha);
    this.a0 = alpha * norm;
    this.a2 = -alpha * norm;
    this.b1 = 2 * Math.cos(w0) * norm;
    this.b2 = -(1 - alpha) * norm;
  }

  process(x: number, fc: number, q: number, sampleRate: number): number {
    this.updateCoeffs(fc, q, sampleRate);
    const y = this.a0 * x + this.a2 * this.z2 + this.b1 * this.z1;
    // Transposed direct-form II equivalent using state variables
    const out = this.a0 * x + this.z1;
    this.z1 = this.b1 * out + this.z2;
    this.z2 = this.a2 * x + this.b2 * out;
    void y;
    return out;
  }
}

/**
 * Bilinear-transformed 3rd-order resonant BPF from Werner, Abel & Smith (ICMC 2014):
 * H(s) = kS * (s - zRe0) * s / ((s - pRe1) * ((s - pRe0)^2 + pIm0^2))
 */
class BilinearBpf3 {
  private fosX1 = 0;
  private fosY1 = 0;
  private s1 = 0;
  private s2 = 0;
  private fosPole = 0;
  private a0 = 0;
  private a1 = 0;
  private a2 = 0;
  private b1 = 0;
  private b2 = 0;
  private cachedSr = 0;
  private readonly zRe0: number;
  private readonly pRe0: number;
  private readonly pIm0: number;
  private readonly pRe1: number;
  private readonly kS: number;

  constructor(zRe0: number, pRe0: number, pIm0: number, pRe1: number, kS: number) {
    this.zRe0 = zRe0;
    this.pRe0 = pRe0;
    this.pIm0 = pIm0;
    this.pRe1 = pRe1;
    this.kS = kS;
  }

  private configure(fs: number): void {
    if (this.cachedSr === fs) return;
    this.cachedSr = fs;
    const c = 2 * fs;
    this.fosPole = (c + this.pRe1) / (c - this.pRe1);

    const denom = (c - this.pRe0) * (c - this.pRe0) + this.pIm0 * this.pIm0;
    const pReZ = (c * c - (this.pRe0 * this.pRe0 + this.pIm0 * this.pIm0)) / denom;
    const pImZ = (2 * this.pIm0 * c) / denom;
    this.b1 = 2 * pReZ;
    this.b2 = -(pReZ * pReZ + pImZ * pImZ);

    const zZeroD = (c + this.zRe0) / (c - this.zRe0);
    const kD = (this.kS * (c - this.zRe0) * c) / ((c - this.pRe1) * denom);
    this.a0 = kD;
    this.a1 = -kD * (zZeroD - 1);
    this.a2 = -kD * zZeroD;
  }

  process(x: number, sampleRate: number): number {
    this.configure(sampleRate);
    // 1st-order section: y = x - x1 + fosPole * y1
    const fosOut = x - this.fosX1 + this.fosPole * this.fosY1;
    this.fosX1 = x;
    this.fosY1 = fosOut;

    // 2nd-order section (Transposed Direct Form II)
    const out = this.a0 * fosOut + this.s1;
    this.s1 = this.a1 * fosOut + this.b1 * out + this.s2;
    this.s2 = this.a2 * fosOut + this.b2 * out;
    return out;
  }
}

/**
 * Bilinear-transformed 2nd-order Sallen-Key HPF from Werner et al. (ICMC 2014).
 */
class BilinearHpf2 {
  private s1 = 0;
  private s2 = 0;
  private a0 = 0;
  private a1 = 0;
  private a2 = 0;
  private b1 = 0;
  private b2 = 0;
  private cachedSr = 0;
  private readonly pRe: number;
  private readonly pIm: number;
  private readonly kS: number;

  constructor(pRe: number, pIm: number, kS: number) {
    this.pRe = pRe;
    this.pIm = pIm;
    this.kS = kS;
  }

  private configure(fs: number): void {
    if (this.cachedSr === fs) return;
    this.cachedSr = fs;
    const c = 2 * fs;
    const denom = (c - this.pRe) * (c - this.pRe) + this.pIm * this.pIm;
    const pReZ = (c * c - (this.pRe * this.pRe + this.pIm * this.pIm)) / denom;
    const pImZ = (2 * this.pIm * c) / denom;
    this.b1 = 2 * pReZ;
    this.b2 = -(pReZ * pReZ + pImZ * pImZ);
    const kd = (this.kS * c * c) / denom;
    this.a0 = kd;
    this.a1 = -2 * kd;
    this.a2 = kd;
  }

  process(x: number, sampleRate: number): number {
    this.configure(sampleRate);
    const out = this.a0 * x + this.s1;
    this.s1 = this.a1 * x + this.b1 * out + this.s2;
    this.s2 = this.a2 * x + this.b2 * out;
    return out;
  }
}

/**
 * Bilinear-transformed 3rd-order Sallen-Key HPF from Werner et al. (ICMC 2014).
 */
class BilinearHpf3 {
  private fosX1 = 0;
  private fosY1 = 0;
  private s1 = 0;
  private s2 = 0;
  private fosPole = 0;
  private a0 = 0;
  private a1 = 0;
  private a2 = 0;
  private b1 = 0;
  private b2 = 0;
  private cachedSr = 0;
  private readonly pRe0: number;
  private readonly pIm0: number;
  private readonly pRe1: number;
  private readonly kS: number;

  constructor(pRe0: number, pIm0: number, pRe1: number, kS: number) {
    this.pRe0 = pRe0;
    this.pIm0 = pIm0;
    this.pRe1 = pRe1;
    this.kS = kS;
  }

  private configure(fs: number): void {
    if (this.cachedSr === fs) return;
    this.cachedSr = fs;
    const c = 2 * fs;
    this.fosPole = (c + this.pRe1) / (c - this.pRe1);
    const denom = (c - this.pRe0) * (c - this.pRe0) + this.pIm0 * this.pIm0;
    const pReZ = (c * c - (this.pRe0 * this.pRe0 + this.pIm0 * this.pIm0)) / denom;
    const pImZ = (2 * this.pIm0 * c) / denom;
    this.b1 = 2 * pReZ;
    this.b2 = -(pReZ * pReZ + pImZ * pImZ);
    const kd = (this.kS * c * c * c) / ((c - this.pRe1) * denom);
    this.a0 = kd;
    this.a1 = -2 * kd;
    this.a2 = kd;
  }

  process(x: number, sampleRate: number): number {
    this.configure(sampleRate);
    const fosOut = x - this.fosX1 + this.fosPole * this.fosY1;
    this.fosX1 = x;
    this.fosY1 = fosOut;

    const out = this.a0 * fosOut + this.s1;
    this.s1 = this.a1 * fosOut + this.b1 * out + this.s2;
    this.s2 = this.a2 * fosOut + this.b2 * out;
    return out;
  }
}

/**
 * 808 Rhythm Composer (1980).
 * 100% Schematic-Modeled Analog Percussion:
 * - Bridged-T Bass Drum w/ diode click, pitch-sigh capacitor interaction & VR5 Tone LPF
 * - Dual Bridged-T Snare (Tone mixes upper/lower resonators) + 2.2 kHz Sallen-Key Snappy noise
 * - Dual Bridged-T Rimshot (465 + 1650 Hz) / Claves (2480 Hz)
 * - 4-pulse Hand Clap through resonant 1050 Hz Q=2.6 BPF
 * - 6-oscillator 47.98% Schmitt-trigger bank -> 3440 Hz & 7100 Hz 3rd-order BPFs ->
 *   3 parallel Sallen-Key HPFs -> Dual-band Swing VCAs (CY, OH, CH) + 881 Hz Q=4.82 Cowbell
 */
export class D808DrumMachine implements DrumInstrument {
  private noise = new NoiseGenerator(0x808808);
  private bdRes = new BridgedTResonator();
  private sdRes1 = new BridgedTResonator();
  private sdRes2 = new BridgedTResonator();
  private ltRes = new BridgedTResonator();
  private mtRes = new BridgedTResonator();
  private htRes = new BridgedTResonator();
  private rsRes1 = new BridgedTResonator();
  private rsRes2 = new BridgedTResonator();

  // Exact Cowbell (881 Hz, Q=4.82) and Hand Clap (1050 Hz, Q=2.6) biquads
  private cbFilter = new BiquadBpf();
  private cpFilter = new BiquadBpf();

  // Exact 808 Cymbal / Hi-Hat continuous-time bilinear filter network (Werner et al.)
  private metalBpf1 = new BilinearBpf3(-131302.5210084, -1793.40028694, 21627.29000861, -9182.73645546, -8912.6559714795);
  private metalBpf2 = new BilinearBpf3(-270562.77056277, -3695.49150037, 44565.32486623, -45454.54545455, -27548.20936639118);
  private hatHpf0 = new BilinearHpf2(-8130.08130081, 13426.38737959, 1.0);
  private hatHpf1 = new BilinearHpf2(-27777.77777778, 48112.52243247, 2.0);
  private hatHpf2 = new BilinearHpf3(-5749.67889223, 64618.05691577, -32681.30805396, 2.7727272727272725);

  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private humPhase = 0;

  // Exact 808 6-oscillator Schmitt-trigger frequencies (47.98% duty cycle)
  private metalPhases = new Float64Array(6);
  private readonly metalFreqs = [205.3, 304.4, 369.6, 522.7, 540.0, 800.0];

  private bdPitchEnv = 0;
  private bdClickEnv = 0;
  private bdClickLp = 0;
  private bdSighCap = 0;
  private sdNoiseEnv = 0;
  private cpTime = -1;
  private cpTailEnv = 0;
  private cpTailPeak = 0;
  private cpTailFired = false;

  // Two-stage Cowbell envelope (snappy click + sustained 881 Hz metallic tail)
  private cbFastEnv = 0;
  private cbSlowEnv = 0;

  // Attack-smoothed Diode Swing-type VCAs for Cymbal (dual-band), Open Hat, Closed Hat
  private cyHighEnv = 0;
  private cyHighVca = 0;
  private cyMidEnv = 0;
  private cyMidVca = 0;
  private ohEnv = 0;
  private ohVca = 0;
  private chEnv = 0;
  private chVca = 0;

  private bdLp = 0;
  private sdHp1 = 0;
  private sdHp2 = 0;
  private metalTailFrames = 0;
  private readonly metalDts = new Float64Array(6);
  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };

  seqPlaying = false;
  bpm = 122;
  swing = 0.0;
  private stepSamples = 0;
  private currentStep = -1;
  pattern: Record<string, boolean[]> = {};
  accents: boolean[] = Array.from({ length: 16 }, (_, i) => i % 4 === 0);

  revision: 'stock_1980' | 'boom_mod' = 'stock_1980';
  masterVol = 0.85;
  accentLevel = 0.65;

  bdLevel = 0.92;
  bdTone = 0.45;
  bdDecay = 0.58;

  sdLevel = 0.82;
  sdTone = 0.52;
  sdSnappy = 0.68;

  ltLevel = 0.72;
  ltTuning = 0.45;
  ltConga = false;

  mtLevel = 0.72;
  mtTuning = 0.5;
  mtConga = false;

  htLevel = 0.72;
  htTuning = 0.55;
  htConga = false;

  rsLevel = 0.7;
  rsClaves = false;

  cpLevel = 0.78;
  cbLevel = 0.68;
  cyLevel = 0.65;
  cyTone = 0.55;
  cyDecay = 0.55;
  ohLevel = 0.68;
  ohDecay = 0.5;
  chLevel = 0.75;

  constructor() {
    for (const v of D808_VOICES) {
      this.pattern[v] = new Array<boolean>(16).fill(false);
    }
    [0, 3, 6, 10, 12].forEach((s) => (this.pattern.bd[s] = true));
    [4, 12].forEach((s) => (this.pattern.sd[s] = true));
    [0, 2, 4, 6, 8, 10, 12, 14, 15].forEach((s) => (this.pattern.ch[s] = true));
    [2, 10].forEach((s) => (this.pattern.oh[s] = true));
    [4, 12].forEach((s) => (this.pattern.cp[s] = true));
    [1, 7, 11].forEach((s) => (this.pattern.cb[s] = true));
  }

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  triggerPad(padId: string, velocity: number): void {
    const vel = clamp(velocity, 0.2, 1.35);
    switch (padId) {
      case 'bd':
        this.bdRes.excite(0.75 * vel);
        // Capacitor C16 charge retrigger "sigh": consecutive fast triggers sound subtly deeper
        this.bdPitchEnv = 1.0 - this.bdSighCap * 0.25;
        this.bdSighCap = 1.0;
        this.bdClickEnv = 0.28 * vel;
        break;
      case 'sd':
        this.sdRes1.excite(0.55 * vel);
        this.sdRes2.excite(0.48 * vel);
        this.sdNoiseEnv = 0.75 * vel;
        break;
      case 'lt':
        this.ltRes.excite(0.68 * vel);
        break;
      case 'mt':
        this.mtRes.excite(0.68 * vel);
        break;
      case 'ht':
        this.htRes.excite(0.68 * vel);
        break;
      case 'rs':
        if (this.rsClaves) {
          this.rsRes1.excite(0.74 * vel);
        } else {
          this.rsRes1.excite(0.48 * vel);
          this.rsRes2.excite(0.62 * vel);
        }
        break;
      case 'cp':
        this.cpTime = 0;
        this.cpTailEnv = 0;
        this.cpTailPeak = 0.72 * vel;
        this.cpTailFired = false;
        break;
      case 'cb':
        this.cbFastEnv = 1.0 * vel;
        this.cbSlowEnv = 0.62 * vel;
        break;
      case 'cy':
        this.cyHighEnv = 0.9 * vel;
        this.cyMidEnv = 0.85 * vel;
        break;
      case 'oh':
        this.ohEnv = 0.92 * vel;
        break;
      case 'ch':
        this.chEnv = 0.94 * vel;
        // Hardware Q23 choke rapidly discharges the OH capacitor
        this.ohEnv = 0;
        break;
    }
  }

  setPatternStep(step: number, voiceId: string, active: boolean, accent?: boolean): void {
    if (step >= 0 && step < 16 && this.pattern[voiceId]) {
      this.pattern[voiceId][step] = active;
      if (accent !== undefined) this.accents[step] = accent;
    }
  }

  setSequencerState(playing: boolean, bpm: number): void {
    this.seqPlaying = playing;
    this.bpm = clamp(bpm, 40, 240);
    if (playing) {
      this.currentStep = -1;
      this.stepSamples = 0;
    }
  }

  getCurrentStep(): number {
    return this.seqPlaying ? this.currentStep : -1;
  }

  getClockPosition(sampleRate: number): { playing: boolean; step: number; frac: number } | null {
    if (!this.seqPlaying || this.currentStep < 0) return null;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    return {
      playing: true,
      step: this.currentStep & 15,
      frac: clamp(this.stepSamples / Math.max(1, base16th), 0, 1),
    };
  }

  alignClockPosition(step: number, frac: number, sampleRate: number): void {
    if (!this.seqPlaying) return;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    this.currentStep = step & 15;
    this.stepSamples = clamp(frac, 0, 1) * base16th;
  }

  setParams(params: Record<string, number | string | boolean>): void {
    for (const [k, v] of Object.entries(params)) this.setParam(k, v);
  }

  setParam(key: string, value: number | string | boolean): void {
    switch (key) {
      case 'revision': this.revision = value as 'stock_1980' | 'boom_mod'; break;
      case 'masterVol': this.masterVol = Number(value); break;
      case 'accentLevel': this.accentLevel = Number(value); break;
      case 'bpm': this.bpm = clamp(Number(value), 40, 240); break;
      case 'swing': this.swing = clamp(Number(value), 0, 0.4); break;
      case 'bdLevel': this.bdLevel = Number(value); break;
      case 'bdTone': this.bdTone = Number(value); break;
      case 'bdDecay': this.bdDecay = Number(value); break;
      case 'sdLevel': this.sdLevel = Number(value); break;
      case 'sdTone': this.sdTone = Number(value); break;
      case 'sdSnappy': this.sdSnappy = Number(value); break;
      case 'ltLevel': this.ltLevel = Number(value); break;
      case 'ltTuning': this.ltTuning = Number(value); break;
      case 'ltConga': this.ltConga = Boolean(value); break;
      case 'mtLevel': this.mtLevel = Number(value); break;
      case 'mtTuning': this.mtTuning = Number(value); break;
      case 'mtConga': this.mtConga = Boolean(value); break;
      case 'htLevel': this.htLevel = Number(value); break;
      case 'htTuning': this.htTuning = Number(value); break;
      case 'htConga': this.htConga = Boolean(value); break;
      case 'rsLevel': this.rsLevel = Number(value); break;
      case 'rsClaves': this.rsClaves = Boolean(value); break;
      case 'cpLevel': this.cpLevel = Number(value); break;
      case 'cbLevel': this.cbLevel = Number(value); break;
      case 'cyLevel': this.cyLevel = Number(value); break;
      case 'cyTone': this.cyTone = Number(value); break;
      case 'cyDecay': this.cyDecay = Number(value); break;
      case 'ohLevel': this.ohLevel = Number(value); break;
      case 'ohDecay': this.ohDecay = Number(value); break;
      case 'chLevel': this.chLevel = Number(value); break;
    }
  }

  hasActiveAudio(): boolean {
    if (this.seqPlaying || this.cpTime >= 0 || this.metalTailFrames > 0) return true;
    if (
      this.bdRes.isActive() || this.sdRes1.isActive() || this.sdRes2.isActive() ||
      this.ltRes.isActive() || this.mtRes.isActive() || this.htRes.isActive() ||
      this.rsRes1.isActive() || this.rsRes2.isActive()
    ) return true;
    if (
      this.bdClickEnv > 1e-4 || this.sdNoiseEnv > 1e-4 || this.cpTailEnv > 1e-4 ||
      this.cbFastEnv > 1e-4 || this.cbSlowEnv > 1e-4 ||
      this.chEnv > 1e-4 || this.ohEnv > 1e-4 || this.cyHighEnv > 1e-4 || this.cyMidEnv > 1e-4 ||
      this.chVca > 1e-4 || this.ohVca > 1e-4 || this.cyHighVca > 1e-4 || this.cyMidVca > 1e-4
    ) return true;
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const envF = computeCircuitEnvFactors(this.envImpact, 0.35, 0.75, 0.15, this.envTmp);
    const isBoom = this.revision === 'boom_mod';
    const base16th = (sampleRate * 60) / (this.bpm * 4);

    // Wide authentic Decay sweep: 65ms punch up to 1.25s (Stock) or 2.8s (Boom Mod)
    const bdDecaySec = (0.065 + Math.pow(clamp(this.bdDecay, 0, 1), 2.1) * (isBoom ? 2.75 : 1.18)) * envF.envTimeMult;
    const bdDecaySamps = sampleRate * bdDecaySec;
    const bdPitchCoeff = Math.exp(-1 / (0.015 * sampleRate));
    const bdSighCoeff = Math.exp(-1 / (0.14 * sampleRate));
    const bdClickCoeff = Math.exp(-1 / (0.0018 * sampleRate));

    const bdToneHz = 135 * Math.pow(46, clamp(this.bdTone, 0, 1)) * envF.cutoffMult;
    const bdLpCoeff = 1 - Math.exp((-2 * Math.PI * bdToneHz) / sampleRate);
    const bdClickLpCoeff = 1 - Math.exp((-2 * Math.PI * (650 + this.bdTone * 4200)) / sampleRate);
    const bdClickScale = 0.18 + this.bdTone * 0.68;

    // Dual-pole Sallen-Key ~2.2 kHz HPF for 808 Snappy white noise
    const sdToneMix = clamp(this.sdTone, 0, 1);
    const sdLowGain = 0.75 - sdToneMix * 0.3;
    const sdHighGain = 0.3 + sdToneMix * 0.55;
    const sdNoiseCoeff = Math.exp(-1 / ((0.065 + this.sdSnappy * 0.14) * envF.envTimeMult * sampleRate));
    const sdHpCoeff = 1 - Math.exp((-2 * Math.PI * 2200) / sampleRate);

    const cpTailCoeff = Math.exp(-1 / (0.135 * envF.envTimeMult * sampleRate));
    const cpCutHz = 1050 * envF.cutoffMult;

    // Cowbell dual-stage decay (18 ms transient punch + 215 ms metallic body)
    const cbFastCoeff = Math.exp(-1 / (0.018 * envF.envTimeMult * sampleRate));
    const cbSlowCoeff = Math.exp(-1 / (0.215 * envF.envTimeMult * sampleRate));

    // Werner et al. diode-gated attack smoother & swing VCA decays
    const hatAtkCoeff = 1 - Math.exp(-1 / (0.00014 * sampleRate));
    const cyAtkCoeff = 1 - Math.exp(-1 / (0.00045 * sampleRate));
    const chokeRelCoeff = 1 - Math.exp(-1 / (0.0015 * sampleRate));
    const chCoeff = Math.exp(-1 / (0.050 * envF.envTimeMult * sampleRate));
    const ohCoeff = Math.exp(-1 / ((0.090 + clamp(this.ohDecay, 0, 1) * 0.510) * envF.envTimeMult * sampleRate));
    const cyHighCoeff = Math.exp(-1 / (0.24 * envF.envTimeMult * sampleRate));
    const cyMidCoeff = Math.exp(-1 / ((0.35 + clamp(this.cyDecay, 0, 1) * 0.95) * envF.envTimeMult * sampleRate));
    const toneTilt = clamp(this.cyTone, 0, 1);
    const cyMidTilt = (1.2 - toneTilt * 0.45) * 0.11;
    const cyHighTilt = (0.45 + toneTilt * 0.85) * 0.10;

    const pitchScale = Math.pow(2, envF.pitchOffsetSemis / 12);
    const ltFreq = ((this.ltConga ? 165 : 88) + this.ltTuning * 45) * pitchScale;
    const mtFreq = ((this.mtConga ? 245 : 132) + this.mtTuning * 60) * pitchScale;
    const htFreq = ((this.htConga ? 360 : 185) + this.htTuning * 85) * pitchScale;
    const ltDec = sampleRate * (this.ltConga ? 0.095 : 0.14);
    const mtDec = sampleRate * (this.mtConga ? 0.08 : 0.115);
    const htDec = sampleRate * (this.htConga ? 0.068 : 0.095);
    const bdBaseHz = isBoom ? 45 : 54;
    const rsClavesHz = 2480 * pitchScale;
    const rsLowHz = 465 * pitchScale;
    const rsHighHz = 1650 * pitchScale;
    const cbHz = 881 * pitchScale;
    const sdLowHz = 180 * pitchScale;
    const sdHighHz = 330 * pitchScale;
    const humInc = envF.humLevel > 0 ? 50 / sampleRate : 0;

    for (let m = 0; m < 6; m++) {
      this.metalDts[m] = (this.metalFreqs[m] * pitchScale) / sampleRate;
    }

    for (let i = 0; i < numSamples; i++) {
      if (this.seqPlaying) {
        if (this.stepSamples <= 0) {
          this.currentStep = (this.currentStep + 1) & 15;
          const acc = this.accents[this.currentStep] ? 1 + this.accentLevel * 0.35 : 0.85;
          for (const v of D808_VOICES) {
            if (this.pattern[v][this.currentStep]) {
              this.triggerPad(v, acc);
            }
          }
          const isEven = (this.currentStep & 1) === 0;
          const swingFactor = isEven ? 1 + this.swing : 1 - this.swing;
          this.stepSamples += base16th * swingFactor;
        }
        this.stepSamples--;
      }

      const nWhite = this.noise.nextWhite();

      // 1. Clean Bridged-T Bass Drum
      let bdOut = 0;
      if (this.bdRes.isActive() || this.bdClickEnv > 1e-4 || Math.abs(this.bdLp) > 1e-5) {
        this.bdPitchEnv *= bdPitchCoeff;
        this.bdSighCap *= bdSighCoeff;
        this.bdClickEnv *= bdClickCoeff;
        const bdFreq = (bdBaseHz + this.bdPitchEnv * 116) * pitchScale;
        const bdBody = this.bdRes.process(bdFreq, bdDecaySamps, sampleRate);
        this.bdLp += (bdBody - this.bdLp) * bdLpCoeff;
        this.bdClickLp += (this.bdClickEnv - this.bdClickLp) * bdClickLpCoeff;
        bdOut = (this.bdLp + this.bdClickLp * bdClickScale) * this.bdLevel * 0.86;
      }

      // 2. Snare Drum (Dual Bridged-T 180/330 Hz Tone-mixed + 2-stage HPF Snappy white noise)
      let sdOut = 0;
      if (this.sdRes1.isActive() || this.sdRes2.isActive() || this.sdNoiseEnv > 1e-4) {
        const sdLow = this.sdRes1.process(sdLowHz, sampleRate * 0.056, sampleRate);
        const sdHigh = this.sdRes2.process(sdHighHz, sampleRate * 0.042, sampleRate);
        const sdBody = sdLow * sdLowGain + sdHigh * sdHighGain;
        this.sdHp1 += (nWhite - this.sdHp1) * sdHpCoeff;
        const hp1Out = nWhite - this.sdHp1;
        this.sdHp2 += (hp1Out - this.sdHp2) * sdHpCoeff;
        const sdNoise = (hp1Out - this.sdHp2) * this.sdNoiseEnv * this.sdSnappy;
        this.sdNoiseEnv *= sdNoiseCoeff;
        sdOut = (sdBody + sdNoise * 0.82) * this.sdLevel * 0.8;
      }

      // 3. Toms / Congas
      const ltOut = this.ltRes.isActive() ? this.ltRes.process(ltFreq, ltDec, sampleRate) * this.ltLevel * 0.68 : 0;
      const mtOut = this.mtRes.isActive() ? this.mtRes.process(mtFreq, mtDec, sampleRate) * this.mtLevel * 0.68 : 0;
      const htOut = this.htRes.isActive() ? this.htRes.process(htFreq, htDec, sampleRate) * this.htLevel * 0.68 : 0;

      // 4. Rimshot / Claves
      let rsOut = 0;
      if (this.rsClaves) {
        if (this.rsRes1.isActive()) {
          rsOut = this.rsRes1.process(rsClavesHz, sampleRate * 0.011, sampleRate) * this.rsLevel * 0.65;
        }
      } else if (this.rsRes1.isActive() || this.rsRes2.isActive()) {
        const rsLow = this.rsRes1.process(rsLowHz, sampleRate * 0.016, sampleRate);
        const rsHigh = this.rsRes2.process(rsHighHz, sampleRate * 0.0085, sampleRate);
        rsOut = fastTanh((rsLow * 0.85 + rsHigh * 1.1) * 1.45) * this.rsLevel * 0.58;
      }

      // 5. Hand Clap
      let cpOut = 0;
      if (this.cpTime >= 0 || this.cpTailEnv > 1e-4) {
        let cpGate = 0;
        if (this.cpTime >= 0) {
          const ms = (this.cpTime / sampleRate) * 1000;
          if (ms < 30.6) {
            const phase10 = (ms % 10.2) / 10.2;
            cpGate = 1 - phase10;
          } else if (!this.cpTailFired) {
            this.cpTailEnv = this.cpTailPeak;
            this.cpTailFired = true;
          }
          this.cpTime++;
          if (ms > 480) this.cpTime = -1;
        }
        this.cpTailEnv *= cpTailCoeff;
        const cpFiltered = this.cpFilter.process(nWhite, cpCutHz, 2.6, sampleRate);
        const cpShaped = fastTanh(cpFiltered * (cpGate * 2.2 + this.cpTailEnv * 0.85));
        cpOut = cpShaped * this.cpLevel * 0.78;
      }

      // 6. Metallic Bank (Cowbell, Hi-Hats, Cymbal) — gated when silent
      const cbActive = this.cbFastEnv > 1e-4 || this.cbSlowEnv > 1e-4;
      const metalVcaActive =
        this.chEnv > 1e-4 || this.ohEnv > 1e-4 || this.cyHighEnv > 1e-4 || this.cyMidEnv > 1e-4 ||
        this.chVca > 1e-4 || this.ohVca > 1e-4 || this.cyHighVca > 1e-4 || this.cyMidVca > 1e-4;
      if (metalVcaActive) {
        this.metalTailFrames = 300;
      } else if (this.metalTailFrames > 0) {
        this.metalTailFrames--;
      }

      let cbOut = 0;
      let chOut = 0;
      let ohOut = 0;
      let cyOut = 0;
      const needMetalFilter = metalVcaActive || this.metalTailFrames > 0;

      if (cbActive || needMetalFilter) {
        let metalSum = 0;
        let cbOscSum = 0;
        const w = 0.4798;
        for (let m = 0; m < 6; m++) {
          const dt = this.metalDts[m];
          let p = this.metalPhases[m] + dt;
          if (p >= 1) p -= 1;
          this.metalPhases[m] = p;
          const pwEdge = p >= w ? p - w : p - w + 1;
          const sq = (p < w ? 1 : -1) + polyBlep(p, dt) - polyBlep(pwEdge, dt);
          metalSum += sq;
          if (m >= 4) cbOscSum += sq;
        }
        metalSum *= 0.15;

        if (cbActive) {
          const cbBand = this.cbFilter.process(cbOscSum * 0.5, cbHz, 4.82, sampleRate);
          const cbEnvTotal = this.cbFastEnv * 0.75 + this.cbSlowEnv * 0.48;
          cbOut = fastTanh(cbBand * 1.35) * cbEnvTotal * this.cbLevel * 0.72;
          this.cbFastEnv *= cbFastCoeff;
          this.cbSlowEnv *= cbSlowCoeff;
        }

        if (needMetalFilter) {
          const bpfStage = this.metalBpf1.process(metalSum, sampleRate) + this.metalBpf2.process(metalSum, sampleRate);
          const hpfMid = this.hatHpf0.process(bpfStage, sampleRate);
          const hpfHigh = this.hatHpf1.process(bpfStage, sampleRate) + this.hatHpf2.process(bpfStage, sampleRate);
          const hatSignal = (hpfMid * 0.35 + hpfHigh * 0.85) * 0.14;

          this.chVca += (this.chEnv - this.chVca) * (this.chEnv > this.chVca ? hatAtkCoeff : 1);
          this.ohVca += (this.ohEnv - this.ohVca) * (this.ohEnv > this.ohVca ? hatAtkCoeff : chokeRelCoeff);
          chOut = hatSignal * this.chVca * this.chLevel * 0.82;
          ohOut = hatSignal * this.ohVca * this.ohLevel * 0.8;

          this.cyHighVca += (this.cyHighEnv - this.cyHighVca) * cyAtkCoeff;
          this.cyMidVca += (this.cyMidEnv - this.cyMidVca) * cyAtkCoeff;
          const cyMidBand = hpfMid * this.cyMidVca * cyMidTilt;
          const cyHighBand = hpfHigh * this.cyHighVca * cyHighTilt;
          cyOut = (cyMidBand + cyHighBand) * this.cyLevel * 0.92;

          this.chEnv *= chCoeff;
          this.ohEnv *= ohCoeff;
          this.cyHighEnv *= cyHighCoeff;
          this.cyMidEnv *= cyMidCoeff;
        }
      }

      let hum = 0;
      if (envF.humLevel > 0) {
        this.humPhase = (this.humPhase + humInc) % 1;
        hum = Math.sin(this.humPhase * Math.PI * 2) * envF.humLevel;
      }

      const mix =
        bdOut + sdOut + ltOut + mtOut + htOut + rsOut + cpOut + cbOut + chOut + ohOut + cyOut + hum;
      const finalSample = softLimit(mix * this.masterVol);

      outL[i] += finalSample;
      outR[i] += finalSample;
    }
  }
}
