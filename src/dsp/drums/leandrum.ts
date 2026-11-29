import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { clamp, muLawQuantize8Bit, softLimit } from '../common/math.ts';
import type { DrumInstrument } from '../common/types.ts';

export const LEAN_VOICES = [
  'bd', 'sd', 'ss', 'ch', 'oh', 'lt', 'mt', 'ht', 'cr', 'rd', 'cb', 'cp', 'cab', 'tam', 'cga',
] as const;

export type LeanVoiceId = (typeof LEAN_VOICES)[number];

type LeanEpromBank = Record<Exclude<LeanVoiceId, 'ch' | 'oh'> | 'hat', Float32Array>;

/**
 * Generates authentic 8-bit CCITT u-Law companded EPROM samples matching the
 * acoustic drum recordings & AM6070 companding DAC of the LeanDrum (LM-V1 / LM-V).
 *
 * Crucially:
 * - Pitched drumheads use true phase integration (no sin(2*pi*f(t)*t) phase warp)
 * - Ride, Crash, and shared Hi-Hat EPROM use 40+ inharmonic metallic partials with
 *   randomized initial phases + broadband bronze wash + stick transient (zero pure sine whistle!)
 */
function generateLeanEproms(epromRate: number): LeanEpromBank {
  let rng = 0x198201 | 0;
  const rand = (): number => {
    rng ^= rng << 13;
    rng ^= rng >>> 17;
    rng ^= rng << 5;
    return ((rng >>> 0) / 4294967296) * 2 - 1;
  };
  const rand01 = (): number => (rand() + 1) * 0.5;

  const make = (durSec: number, fn: (t: number, i: number, dt: number) => number): Float32Array => {
    const len = Math.floor(durSec * epromRate);
    const out = new Float32Array(len);
    const dt = 1 / epromRate;
    for (let i = 0; i < len; i++) {
      out[i] = muLawQuantize8Bit(clamp(fn(i * dt, i, dt), -1, 1));
    }
    return out;
  };

  // Helper: dense 42-partial inharmonic cymbal/bronze synthesis (eliminates any audible pure sine tone)
  const makeCymbal = (
    durSec: number,
    numPartials: number,
    minHz: number,
    maxHz: number,
    baseDecay: number,
    highDamp: number,
    stickLevel: number,
    noiseLevel: number,
    hpCut: number,
    loopStartSec?: number,
  ): Float32Array => {
    const cfLen = loopStartSec !== undefined ? Math.floor(0.06 * epromRate) : 0;
    const rawLen = Math.floor(durSec * epromRate) + cfLen;
    const outLen = Math.floor(durSec * epromRate);
    const raw = new Float32Array(rawLen);
    const dt = 1 / epromRate;
    const nyquistLimit = epromRate * 0.45;

    const pFreq = new Float64Array(numPartials);
    const pPhase = new Float64Array(numPartials);
    const pAmp = new Float64Array(numPartials);
    const pDamp = new Float64Array(numPartials);

    for (let k = 0; k < numPartials; k++) {
      const frac = k / Math.max(1, numPartials - 1);
      // Clustered non-harmonic ratios + random micro-spread so partials beat organically like cast bronze
      const jitter = (rand01() - 0.5) * 0.14;
      const f = minHz * Math.pow(maxHz / minHz, clamp(frac + jitter, 0, 1));
      pFreq[k] = Math.min(nyquistLimit, f);
      pPhase[k] = rand01() * Math.PI * 2;
      pAmp[k] = (0.65 + rand01() * 0.55) / Math.sqrt(numPartials);
      pDamp[k] = baseDecay * (0.75 + frac * highDamp);
    }

    let nPrev = 0;
    let bpState = 0;
    let lpState = 0;
    const hpCoeff = 1 - Math.exp((-2 * Math.PI * hpCut) / epromRate);
    const stickCoeff = 1 - Math.exp((-2 * Math.PI * 2200) / epromRate);

    for (let i = 0; i < rawLen; i++) {
      const t = i * dt;
      const n = rand();
      // High-pass bronze wash
      nPrev += (n - nPrev) * hpCoeff;
      const hpNoise = n - nPrev;

      // Short wood/nylon-tip stick ping (bandlimited noise burst, not sine)
      lpState += (n - lpState) * stickCoeff;
      bpState += (lpState - bpState) * 0.55;
      const stickBurst = (lpState - bpState) * Math.exp(-t * 280) * stickLevel;

      // Subtle chaotic shimmer from both neighboring bronze modes and broadband micro-turbulence
      const shimmerSlope = hpNoise * 0.14;
      let bronze = 0;
      for (let k = 0; k < numPartials; k++) {
        pPhase[k] += (2 * Math.PI * pFreq[k]) * dt;
        const envK = Math.exp(-t * pDamp[k]);
        const shimmer = 0.12 * Math.sin(pPhase[(k + 5) % numPartials]) + shimmerSlope;
        bronze += Math.sin(pPhase[k] + shimmer) * pAmp[k] * envK;
      }

      const wash = hpNoise * Math.exp(-t * baseDecay * 0.88) * noiseLevel;
      const sig = bronze * 1.1 + wash + stickBurst;
      raw[i] = clamp(Math.tanh(sig * 0.95), -1, 1);
    }

    if (loopStartSec !== undefined && cfLen > 0) {
      const srcLoopBase = Math.floor(loopStartSec * epromRate);
      const fadeZoneStart = outLen - cfLen;
      for (let k = 0; k < cfLen; k++) {
        const a = (k + 1) / (cfLen + 1);
        const tailS = raw[fadeZoneStart + k];
        const loopS = raw[srcLoopBase + k];
        raw[fadeZoneStart + k] = tailS * Math.sqrt(1 - a) + loopS * Math.sqrt(a);
      }
    }

    const out = new Float32Array(outLen);
    for (let i = 0; i < outLen; i++) {
      out[i] = muLawQuantize8Bit(raw[i]);
    }
    return out;
  };

  // Phase integrators for pitched drums
  let bdPh = 0;
  let bdMode2Ph = 0;
  let sdPh1 = 0;
  let sdPh2 = 0;
  let ltPh = 0;
  let ltPh2 = 0;
  let mtPh = 0;
  let mtPh2 = 0;
  let htPh = 0;
  let htPh2 = 0;
  let cgaPh = 0;
  let cgaPh2 = 0;

  let snLp = 0;
  let snHp = 0;
  let cpBp1 = 0;
  let cpBp2 = 0;
  let cabLp = 0;
  let cabHp = 0;
  let tamHp = 0;

  return {
    bd: make(0.4, (t, _i, dt) => {
      const f = 50 + 165 * Math.exp(-t * 62);
      bdPh += f * dt;
      bdMode2Ph += f * 1.62 * dt;
      const body =
        (Math.sin(2 * Math.PI * bdPh) * 0.88 + Math.sin(2 * Math.PI * bdMode2Ph) * 0.18 * Math.exp(-t * 38)) *
        Math.exp(-t * 10.8);
      const click = (rand() * 0.55 + Math.sin(2 * Math.PI * 1650 * t) * 0.25) * Math.exp(-t * 240);
      return Math.tanh((body * 0.95 + click * 0.52) * 1.15);
    }),

    sd: make(0.34, (t, _i, dt) => {
      const f1 = 186 + 75 * Math.exp(-t * 95);
      const f2 = 294 + 90 * Math.exp(-t * 110);
      sdPh1 += f1 * dt;
      sdPh2 += f2 * dt;
      const body =
        (Math.sin(2 * Math.PI * sdPh1) * 0.65 + Math.sin(2 * Math.PI * sdPh2) * 0.32) *
        Math.exp(-t * 21);
      const n = rand();
      snLp += (n - snLp) * 0.42;
      snHp += (snLp - snHp) * 0.14;
      const wires = (snLp - snHp * 0.65) * Math.exp(-t * 13.5);
      const crack = rand() * Math.exp(-t * 195) * 0.48;
      return Math.tanh((body * 0.72 + wires * 0.85 + crack) * 1.1);
    }),

    ss: make(0.095, (t) => {
      const wood =
        Math.sin(2 * Math.PI * 940 * t) * 0.34 * Math.exp(-t * 95) +
        Math.sin(2 * Math.PI * 1490 * t) * 0.46 * Math.exp(-t * 78) +
        Math.sin(2 * Math.PI * 2430 * t) * 0.32 * Math.exp(-t * 105) +
        rand() * 0.35 * Math.exp(-t * 210);
      return Math.tanh(wood * 1.25);
    }),

    // Shared Hi-Hat EPROM (continuously looped bronze sustain into U91 CEM3360 VCA -> natural OH release & crisp CH choke!)
    hat: makeCymbal(1.35, 42, 2200, 14200, 0.02, 0.25, 0.55, 0.80, 3800, 0.16),

    lt: make(0.45, (t, _i, dt) => {
      const f = 80 + 68 * Math.exp(-t * 32);
      ltPh += f * dt;
      ltPh2 += f * 1.58 * dt;
      const head =
        (Math.sin(2 * Math.PI * ltPh) * 0.84 + Math.sin(2 * Math.PI * ltPh2) * 0.22 * Math.exp(-t * 26)) *
        Math.exp(-t * 8.2);
      const slap = rand() * Math.exp(-t * 135) * 0.32;
      return clamp(head * 0.88 + slap, -1, 1);
    }),

    mt: make(0.38, (t, _i, dt) => {
      const f = 116 + 88 * Math.exp(-t * 38);
      mtPh += f * dt;
      mtPh2 += f * 1.58 * dt;
      const head =
        (Math.sin(2 * Math.PI * mtPh) * 0.84 + Math.sin(2 * Math.PI * mtPh2) * 0.22 * Math.exp(-t * 30)) *
        Math.exp(-t * 9.2);
      const slap = rand() * Math.exp(-t * 145) * 0.32;
      return clamp(head * 0.88 + slap, -1, 1);
    }),

    ht: make(0.32, (t, _i, dt) => {
      const f = 160 + 114 * Math.exp(-t * 44);
      htPh += f * dt;
      htPh2 += f * 1.58 * dt;
      const head =
        (Math.sin(2 * Math.PI * htPh) * 0.84 + Math.sin(2 * Math.PI * htPh2) * 0.22 * Math.exp(-t * 34)) *
        Math.exp(-t * 10.2);
      const slap = rand() * Math.exp(-t * 155) * 0.32;
      return clamp(head * 0.88 + slap, -1, 1);
    }),

    // Acoustic Zildjian-style Crash & Ride EPROMs (NO audible pure sine tone!)
    cr: makeCymbal(1.4, 60, 1450, 13800, 1.9, 1.45, 0.55, 0.78, 2800),
    rd: makeCymbal(1.25, 64, 1850, 13600, 2.4, 1.6, 0.95, 0.68, 3200),

    // Metallic sheet-metal cowbell (hollow pulse-saturated modes + fast upper clang + mallet click)
    cb: make(0.26, (t) => {
      const m1 = Math.sin(2 * Math.PI * 545 * t);
      const m2 = Math.sin(2 * Math.PI * 822 * t);
      const baseBell = Math.tanh((m1 * 0.75 + m2 * 0.72) * 1.55) * Math.exp(-t * 12.5);
      const clang =
        (Math.sin(2 * Math.PI * 1388 * t) * 0.32 + Math.sin(2 * Math.PI * 2145 * t) * 0.22) *
        Math.exp(-t * 48);
      const clack = rand() * Math.exp(-t * 280) * 0.4;
      return clamp(baseBell * 0.72 + clang + clack, -1, 1);
    }),

    // Acoustic multi-palm room clap
    cp: make(0.36, (t) => {
      const n = rand();
      cpBp1 += (n - cpBp1) * 0.38;
      cpBp2 += (cpBp1 - cpBp2) * 0.14;
      const bp = cpBp1 - cpBp2;
      const ms = t * 1000;
      const hit1 = ms < 10 ? Math.exp(-ms * 0.35) : 0;
      const hit2 = ms >= 9.5 && ms < 20 ? Math.exp(-(ms - 9.5) * 0.35) : 0;
      const hit3 = ms >= 19 && ms < 31 ? Math.exp(-(ms - 19) * 0.35) : 0;
      const hit4 = ms >= 29.5 ? Math.exp(-(ms - 29.5) * 0.045) : 0;
      const env = hit1 + hit2 * 0.92 + hit3 * 0.88 + hit4 * 0.78;
      return clamp(bp * env * 1.65, -1, 1);
    }),

    // Cabasa: beaded cylinder scrape (filtered granular bursts)
    cab: make(0.18, (t) => {
      const n = rand();
      cabLp += (n - cabLp) * 0.65;
      cabHp += (cabLp - cabHp) * 0.28;
      const beadRipple = 0.7 + 0.3 * Math.sin(2 * Math.PI * 165 * t);
      const env = (Math.sin(Math.min(1, t / 0.032) * Math.PI) * 0.55 + Math.exp(-t * 24)) * beadRipple;
      return clamp((cabLp - cabHp) * env * 1.15, -1, 1);
    }),

    // Tambourine: micro-staggered metallic jingles + crisp shake wash
    tam: make(0.26, (t) => {
      const n = rand();
      tamHp += (n - tamHp) * 0.55;
      const hpN = n - tamHp;
      const jingle =
        (Math.sin(2 * Math.PI * 5120 * t) * 0.18 +
          Math.sin(2 * Math.PI * 6640 * t) * 0.16 +
          Math.sin(2 * Math.PI * 8290 * t) * 0.15 +
          Math.sin(2 * Math.PI * 10180 * t) * 0.12) *
        Math.exp(-t * 18);
      const burstEnv = (1 + 0.45 * Math.cos(2 * Math.PI * 190 * t)) * Math.exp(-t * 14);
      return clamp((hpN * 0.75 + jingle) * burstEnv * 1.05, -1, 1);
    }),

    // Acoustic hand-drum Conga with phase-integrated pitch glide + hand slap
    cga: make(0.3, (t, _i, dt) => {
      const f = 222 + 98 * Math.exp(-t * 52);
      cgaPh += f * dt;
      cgaPh2 += f * 1.54 * dt;
      const skin =
        (Math.sin(2 * Math.PI * cgaPh) * 0.86 + Math.sin(2 * Math.PI * cgaPh2) * 0.24 * Math.exp(-t * 42)) *
        Math.exp(-t * 11.2);
      const hand = rand() * Math.exp(-t * 175) * 0.35;
      return clamp(skin * 0.88 + hand, -1, 1);
    }),
  };
}

interface LeanVoiceState {
  pos: number;
  active: boolean;
  vel: number;
  lp1: number;
  lp2: number;
}

let cachedEproms35k: LeanEpromBank | null = null;
let cachedEproms28k: LeanEpromBank | null = null;
function getLeanEproms(isLmv1: boolean): LeanEpromBank {
  if (isLmv1) {
    if (!cachedEproms28k) cachedEproms28k = generateLeanEproms(28000);
    return cachedEproms28k;
  }
  if (!cachedEproms35k) cachedEproms35k = generateLeanEproms(35000);
  return cachedEproms35k;
}

/**
 * LeanDrum LM-V / LM-V1 (1982).
 * 8-bit CCITT mu-law EPROM + AM6070 companding DAC + variable sample-rate clock pitching +
 * Shared Hi-Hat EPROM with U37 LM556 / U91 CEM3360 VCA + 2-stage CEM3320 LPF on pitched voices.
 */
export class LeanDrumMachine implements DrumInstrument {
  private readonly eproms35k = getLeanEproms(false);
  private readonly eproms28k = getLeanEproms(true);
  private voiceStates: Record<string, LeanVoiceState> = {};
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };

  // U37 LM556 + 1uF Capacitor -> U91 CEM3360 VCA shared by CH & OH
  private hatVcaCap = 0;
  private chActiveCap = false;
  private ohActiveCap = false;

  seqPlaying = false;
  bpm = 116;
  shuffle = 0.14;
  private stepSamples = 0;
  private currentStep = -1;
  pattern: Record<string, boolean[]> = {};
  accents: boolean[] = Array.from({ length: 16 }, (_, i) => i === 0 || i === 4 || i === 8 || i === 12);

  revision: 'lmv_35khz' | 'lmv1_28khz' = 'lmv_35khz';
  masterVol = 0.88;
  hiHatDecay = 0.45;

  tuneBass = 0.0;
  tuneSnare = 0.0;
  tuneTom = 0.0;
  tuneConga = 0.0;

  levels: Record<string, number> = {};
  pans: Record<string, number> = {};
  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private readonly voiceArr: LeanVoiceState[] = [];
  private readonly voiceIsPitched = new Uint8Array(15);
  private readonly voiceIsHat = new Uint8Array(15);
  private readonly voicePitchMult = new Float64Array(15);
  private readonly voiceLpCoeff = new Float64Array(15);
  private readonly voiceGain = new Float64Array(15);
  private readonly voicePanL = new Float64Array(15);
  private readonly voicePanR = new Float64Array(15);
  private readonly bufs35kArr: Float32Array[] = [];
  private readonly bufs28kArr: Float32Array[] = [];

  constructor() {
    const defaultPans: Record<string, number> = {
      bd: 0, sd: 0, ss: -0.25, ch: 0.35, oh: 0.35,
      lt: 0.45, mt: 0.05, ht: -0.45, cr: -0.55, rd: 0.55,
      cb: -0.3, cp: 0.15, cab: -0.4, tam: 0.45, cga: -0.2,
    };
    for (let idx = 0; idx < LEAN_VOICES.length; idx++) {
      const v = LEAN_VOICES[idx];
      const st: LeanVoiceState = { pos: 0, active: false, vel: 1, lp1: 0, lp2: 0 };
      this.voiceStates[v] = st;
      this.voiceArr.push(st);
      this.pattern[v] = new Array<boolean>(16).fill(false);
      this.levels[v] = v === 'bd' || v === 'sd' ? 0.92 : 0.76;
      this.pans[v] = defaultPans[v] ?? 0;
      const bufKey = v === 'ch' || v === 'oh' ? 'hat' : v;
      this.bufs35kArr.push(this.eproms35k[bufKey]);
      this.bufs28kArr.push(this.eproms28k[bufKey]);
      this.voiceIsPitched[idx] = (v === 'bd' || v === 'sd' || v === 'ss' || v === 'lt' || v === 'mt' || v === 'ht' || v === 'cga') ? 1 : 0;
      this.voiceIsHat[idx] = (v === 'ch' || v === 'oh') ? 1 : 0;
    }

    [0, 6, 8, 10].forEach((s) => (this.pattern.bd[s] = true));
    [4, 12].forEach((s) => (this.pattern.sd[s] = true));
    [0, 2, 4, 6, 8, 10, 12, 14].forEach((s) => (this.pattern.ch[s] = true));
    [14].forEach((s) => (this.pattern.oh[s] = true));
    [4, 12].forEach((s) => (this.pattern.cp[s] = true));
    [1, 3, 5, 7, 9, 11, 13, 15].forEach((s) => (this.pattern.cab[s] = true));
    [3, 11].forEach((s) => (this.pattern.cb[s] = true));
  }

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  triggerPad(padId: string, velocity: number): void {
    const st = this.voiceStates[padId];
    if (!st) return;
    st.pos = 0;
    st.active = true;
    st.vel = clamp(velocity, 0.25, 1.3);
    if (padId === 'ch') {
      // U37 discharges 1uF cap rapidly through HI-HAT DECAY pot & chokes OH cleanly
      this.chActiveCap = true;
      this.ohActiveCap = false;
      this.voiceStates.oh.active = false;
      this.hatVcaCap = 1.0;
    } else if (padId === 'oh') {
      this.ohActiveCap = true;
      this.chActiveCap = false;
      this.voiceStates.ch.active = false;
      this.hatVcaCap = 1.0;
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
    if (key.startsWith('lvl_') || key.startsWith('level.')) {
      const id = key.startsWith('lvl_') ? key.slice(4) : key.slice(6);
      if (id in this.levels) this.levels[id] = Number(value);
      return;
    }
    if (key.startsWith('pan_') || key.startsWith('pan.')) {
      const id = key.slice(4);
      if (id in this.pans) this.pans[id] = clamp(Number(value), -1, 1);
      return;
    }
    switch (key) {
      case 'revision': this.revision = value as 'lmv_35khz' | 'lmv1_28khz'; break;
      case 'masterVol': this.masterVol = Number(value); break;
      case 'bpm': this.bpm = clamp(Number(value), 40, 240); break;
      case 'shuffle': this.shuffle = clamp(Number(value), 0, 0.4); break;
      case 'hiHatDecay': this.hiHatDecay = Number(value); break;
      case 'tuneBass': this.tuneBass = Number(value); break;
      case 'tuneSnare': this.tuneSnare = Number(value); break;
      case 'tuneTom': this.tuneTom = Number(value); break;
      case 'tuneConga': this.tuneConga = Number(value); break;
    }
  }

  hasActiveAudio(): boolean {
    if (this.seqPlaying) return true;
    for (let i = 0; i < 15; i++) {
      if (this.voiceArr[i].active) return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const envF = computeCircuitEnvFactors(this.envImpact, 0.15, 0.55, 0, this.envTmp);
    const isLmv1 = this.revision === 'lmv1_28khz';
    const epromRate = isLmv1 ? 28000 : 35000;
    const bufArr = isLmv1 ? this.bufs28kArr : this.bufs35kArr;
    const hatLoopRestart = Math.floor(0.22 * epromRate);
    const baseStep = epromRate / sampleRate;
    const base16th = (sampleRate * 60) / (this.bpm * 4);

    // U37 1uF Capacitor discharge rates through U91 CEM3360 VCA
    // Closed Hat discharges rapidly via HI-HAT DECAY pot; Open Hat discharges smoothly across ~1MOhm path
    const chDecaySec = 0.016 + Math.pow(clamp(this.hiHatDecay, 0, 1), 1.8) * 0.22;
    const chCapDecay = Math.exp(-1 / (chDecaySec * sampleRate));
    const ohCapDecay = Math.exp(-1 / (0.68 * sampleRate));

    // Reconstruction filter cutoffs (CEM3320 LPF on Bass/Snare/Toms/Conga, wide HF filter on Cymbals)
    const pitchedCutoffBase = (isLmv1 ? 5800 : 7800) * envF.cutoffMult;
    const cymbalLpHz = Math.min(sampleRate * 0.42, isLmv1 ? 11500 : 14200);
    const cymCoeff = 1 - Math.exp((-2 * Math.PI * cymbalLpHz) / sampleRate);

    const bdMult = Math.pow(2, this.tuneBass * 0.75);
    const sdMult = Math.pow(2, this.tuneSnare * 0.75);
    const tomMult = Math.pow(2, this.tuneTom * 0.8);
    const cgaMult = Math.pow(2, this.tuneConga * 0.8);

    for (let vIdx = 0; vIdx < 15; vIdx++) {
      const id = LEAN_VOICES[vIdx];
      let pm = 1;
      if (id === 'bd') pm = bdMult;
      else if (id === 'sd' || id === 'ss') pm = sdMult;
      else if (id === 'lt' || id === 'mt' || id === 'ht') pm = tomMult;
      else if (id === 'cga') pm = cgaMult;
      this.voicePitchMult[vIdx] = pm;
      if (this.voiceIsPitched[vIdx]) {
        const voiceCut = clamp(pitchedCutoffBase * clamp(pm, 0.45, 1.4), 1200, sampleRate * 0.4);
        this.voiceLpCoeff[vIdx] = 1 - Math.exp((-2 * Math.PI * voiceCut) / sampleRate);
      } else {
        this.voiceLpCoeff[vIdx] = cymCoeff;
      }
      this.voiceGain[vIdx] = this.levels[id] ?? 0.8;
      const pan = this.pans[id] ?? 0;
      const panAng = ((pan + 1) * Math.PI) * 0.25;
      this.voicePanL[vIdx] = Math.cos(panAng);
      this.voicePanR[vIdx] = Math.sin(panAng);
    }

    for (let i = 0; i < numSamples; i++) {
      if (this.seqPlaying) {
        if (this.stepSamples <= 0) {
          this.currentStep = (this.currentStep + 1) & 15;
          const acc = this.accents[this.currentStep] ? 1.2 : 0.85;
          for (const v of LEAN_VOICES) {
            if (this.pattern[v][this.currentStep]) {
              this.triggerPad(v, acc);
            }
          }
          const isEven = (this.currentStep & 1) === 0;
          this.stepSamples += base16th * (isEven ? 1 + this.shuffle : 1 - this.shuffle);
        }
        this.stepSamples--;
      }

      if (this.chActiveCap) this.hatVcaCap *= chCapDecay;
      else if (this.ohActiveCap) this.hatVcaCap *= ohCapDecay;

      let sumL = 0;
      let sumR = 0;

      for (let vIdx = 0; vIdx < 15; vIdx++) {
        const st = this.voiceArr[vIdx];
        if (!st.active) continue;

        const buf = bufArr[vIdx];
        const isHat = this.voiceIsHat[vIdx] === 1;
        if (isHat) {
          if (this.hatVcaCap < 0.0005) {
            st.active = false;
            continue;
          }
          while (st.pos >= buf.length) {
            st.pos = hatLoopRestart + (st.pos - buf.length);
          }
        }
        const idx = Math.floor(st.pos);
        if (idx >= buf.length) {
          st.active = false;
          continue;
        }

        // Interpolated AM6070 EPROM read suppresses harsh sample-rate beating while keeping variable-clock pitch grit
        const frac = st.pos - idx;
        const nextIdx = idx + 1 < buf.length ? idx + 1 : isHat ? hatLoopRestart : -1;
        const nextSample = nextIdx >= 0 ? buf[nextIdx] : 0;
        const rawEprom = buf[idx] + (nextSample - buf[idx]) * frac;

        let sample = rawEprom * st.vel * this.voiceGain[vIdx];

        if (isHat) {
          sample *= this.hatVcaCap;
        }

        const coeff = this.voiceLpCoeff[vIdx];
        if (this.voiceIsPitched[vIdx]) {
          st.lp1 += (sample - st.lp1) * coeff;
          st.lp2 += (st.lp1 - st.lp2) * coeff;
          sample = st.lp2;
        } else {
          st.lp1 += (sample - st.lp1) * coeff;
          sample = st.lp1;
        }

        st.pos += baseStep * this.voicePitchMult[vIdx];

        sumL += sample * this.voicePanL[vIdx];
        sumR += sample * this.voicePanR[vIdx];
      }

      outL[i] += softLimit(sumL * this.masterVol);
      outR[i] += softLimit(sumR * this.masterVol);
    }
  }
}
