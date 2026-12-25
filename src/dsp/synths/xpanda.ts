import { syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { clamp, fastExp2, fastTanh, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, LfoOscillator, NoiseGenerator, bandlimitedPulse, type LfoShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

export type XpandaFilterMode =
  | 'lp4'
  | 'lp3'
  | 'lp2'
  | 'lp1'
  | 'hp3'
  | 'hp2'
  | 'hp1'
  | 'bp4'
  | 'bp2'
  | 'notch2'
  | 'ap3'
  | 'ph3_lp1'
  | 'hp2_lp1'
  | 'hp3_lp1'
  | 'notch_lp1';

export type XpandaModSource =
  | 'none'
  | 'env1'
  | 'env2'
  | 'env3'
  | 'lfo1'
  | 'lfo2'
  | 'lfo3'
  | 'ramp'
  | 'vel'
  | 'kbd'
  | 'wheel';

export type XpandaModDest =
  | 'vco1Pitch'
  | 'vco2Pitch'
  | 'vco12Pitch'
  | 'vco1Pw'
  | 'vco2Pw'
  | 'fmAmt'
  | 'cutoff'
  | 'resonance'
  | 'vca'
  | 'lfo1Rate'
  | 'pan';

// Exact X-Panda CEM3372 15-mode Pole-Mixing Buffer Weights [w0, w1, w2, w3, w4, normGain]
// Sums alternating taps: (w0*y0 - w1*y1 + w2*y2 - w3*y3 + w4*y4) * normGain
const CEM3372_MODES: Record<XpandaFilterMode, readonly [number, number, number, number, number, number]> = {
  lp4: [0, 0, 0, 0, 1, 1.0],
  lp3: [0, 0, 0, 1, 0, 1.0],
  lp2: [0, 0, 1, 0, 0, 1.0],
  lp1: [0, 1, 0, 0, 0, 1.0],
  hp3: [1, 3, 3, 1, 0, 0.92],
  hp2: [1, 2, 1, 0, 0, 0.95],
  hp1: [1, 1, 0, 0, 0, 0.95],
  bp4: [0, 0, 1, 2, 1, 2.15],
  bp2: [0, 1, 1, 0, 0, 1.35],
  notch2: [1, 2, 2, 0, 0, 0.92],
  ap3: [1, 6, 12, 8, 0, 0.85],
  ph3_lp1: [1, 3, 6, 4, 0, 0.9],
  hp2_lp1: [0, 1, 2, 1, 0, 2.25],
  hp3_lp1: [0, 1, 3, 3, 1, 2.65],
  notch_lp1: [0, 1, 2, 2, 0, 1.1],
};

/**
 * X-Panda CEM3372 4-Pole OTA Cascade + Buffered Pole-Mixing Matrix (15 filter modes).
 * 2x oversampled ZDF solver preserves self-oscillation and accurate formant/notch nulls across all modes.
 */
export class Cem3372MultiFilter {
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
    mode: XpandaFilterMode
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
    const k = r * 4.25;
    const weights = CEM3372_MODES[mode] ?? CEM3372_MODES.lp4;
    const [w0, w1, w2, w3, w4, outGain] = weights;

    let out = 0;
    for (let os = 0; os < 2; os++) {
      this.thermal = -this.thermal;
      const sig = input + this.thermal * 0.5;
      const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
      const uRaw = (sig - k * S) / (1 + k * G4);
      const y0 = fastTanh(uRaw / 2.35) * 2.35;

      const v1 = (y0 - this.s1) * G;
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

      out = (w0 * y0 - w1 * y1 + w2 * y2 - w3 * y3 + w4 * y4) * outGain;
    }

    return out * (1 + r * 0.16);
  }
}

interface XpandaVoice {
  active: boolean;
  midi: number;
  glidedMidi: number;
  velocity: number;
  age: number;
  vco1: AnalogVco;
  vco2: AnalogVco;
  filter: Cem3372MultiFilter;
  env1: AnalogEnvelope;
  env2: AnalogEnvelope;
  env3: AnalogEnvelope;
  lfo1: LfoOscillator;
  lfo2: LfoOscillator;
  lfo3: LfoOscillator;
  rampVal: number;
  pan: number;
  pitchOffset: number;
  cutoffOffset: number;
}

function triWave(p: number, dt: number): number {
  let tri = 1 - 4 * Math.abs(Math.round(p - 0.25) - (p - 0.25));
  if (dt > 1e-5) {
    let d0 = p - 0.25;
    if (d0 > 0.5) d0 -= 1;
    else if (d0 < -0.5) d0 += 1;
    if (Math.abs(d0) < dt) {
      const x = 1 - Math.abs(d0) / dt;
      tri -= 2 * dt * x * x;
    }
    let d1 = p - 0.75;
    if (d1 > 0.5) d1 -= 1;
    else if (d1 < -0.5) d1 += 1;
    if (Math.abs(d1) < dt) {
      const x = 1 - Math.abs(d1) / dt;
      tri += 2 * dt * x * x;
    }
  }
  return tri;
}

/**
 * X-Panda (1984) — 6-Voice Matrix Modulation Analog Synthesizer.
 * - Dual CEM3374 VCOs with simultaneous Tri/Saw/PWM, Hard Sync (VCO1->VCO2), and Linear FM (VCO2 Tri -> VCO1 or VCF)
 * - Exact CEM3372 15-Mode Pole-Mixing ZDF Filter (LP 1-4, HP 1-3, BP 2/4, Notch, Allpass, Formant/Phase hybrids)
 * - 3x DADSR Envelopes + 3x Multi-Wave/S&H LFOs + Linear Ramp Generator + Glide Lag + 6-Slot Modulation Matrix
 */
export class XpandaSynth implements SynthInstrument {
  private voices: XpandaVoice[] = Array.from({ length: 12 }, (_, idx) => {
    const l1 = new LfoOscillator();
    const l2 = new LfoOscillator();
    const l3 = new LfoOscillator();
    return {
      active: false,
      midi: 60,
      glidedMidi: 60,
      velocity: 0.85,
      age: 0,
      vco1: new AnalogVco(1984 + idx * 17),
      vco2: new AnalogVco(2084 + idx * 29),
      filter: new Cem3372MultiFilter(),
      env1: new AnalogEnvelope(),
      env2: new AnalogEnvelope(),
      env3: new AnalogEnvelope(),
      lfo1: l1,
      lfo2: l2,
      lfo3: l3,
      rampVal: 0,
      pan: [-0.82, 0.82, -0.5, 0.5, -0.22, 0.22, -0.68, 0.68, -0.36, 0.36, -0.1, 0.1][idx],
      pitchOffset: ((idx % 6) - 2.5) * 0.012,
      cutoffOffset: [0.02, -0.02, 0.015, -0.015, 0.01, -0.01][idx % 6],
    };
  });

  private noise = new NoiseGenerator(0x19840b);
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private ageCounter = 0;
  private lastMidi = 60;
  private pitchBend = 0;
  private modWheel = 0;

  revision: 'xpanda_1984' | 'vatrix12_mod' = 'xpanda_1984';

  // VCO 1 (CEM3374)
  vco1Pitch = 0;
  vco1Tri = true;
  vco1Saw = true;
  vco1Pulse = false;
  vco1Pw = 0.45;
  vco1Level = 0.72;

  // VCO 2 (CEM3374)
  vco2Pitch = 0;
  vco2Fine = 0.12;
  vco2Tri = false;
  vco2Saw = true;
  vco2Pulse = false;
  vco2Pw = 0.4;
  vco2Sync = false;
  vco2Level = 0.68;

  // Linear FM & Noise
  fmAmt = 0.0;
  fmDest: 'vco1' | 'vcf' = 'vco1';
  noiseLevel = 0.0;

  // CEM3372 15-Mode Pole-Mixing VCF
  filterMode: XpandaFilterMode = 'lp4';
  cutoff = 0.52;
  resonance = 0.28;
  fltEnvAmt = 0.55;
  kbdTrack = 0.65;

  // Envelopes (ENV1 Filter, ENV2 Amp, ENV3 Free Mod)
  env1Attack = 0.008;
  env1Decay = 0.48;
  env1Sustain = 0.38;
  env1Release = 0.42;

  env2Attack = 0.006;
  env2Decay = 0.42;
  env2Sustain = 0.82;
  env2Release = 0.45;

  env3Delay = 0.0;
  env3Attack = 0.22;
  env3Decay = 0.55;
  env3Sustain = 0.5;
  env3Release = 0.48;

  // 3x LFO + Ramp + Lag
  syncBpm = 120;
  lfo1Rate = 0.28;
  lfo1Sync = false;
  lfo1Shape: LfoShape = 'tri';
  lfo2Rate = 0.42;
  lfo2Sync = false;
  lfo2Shape: LfoShape = 'sine';
  lfo3Rate = 0.65;
  lfo3Sync = false;
  lfo3Shape: LfoShape = 'sh';
  rampTime = 0.35;
  lagRate = 0.02;

  // Voice & Master
  polyMode: 'poly' | 'unison' = 'poly';
  unisonDetune = 0.38;
  panSpread = 0.78;
  masterVol = 0.82;

  // 6-Slot Ergonomic Modulation Matrix
  mod1Src: XpandaModSource = 'lfo1';
  mod1Dst: XpandaModDest = 'vco12Pitch';
  mod1Amt = 0.04;

  mod2Src: XpandaModSource = 'env3';
  mod2Dst: XpandaModDest = 'fmAmt';
  mod2Amt = 0.0;

  mod3Src: XpandaModSource = 'lfo2';
  mod3Dst: XpandaModDest = 'vco1Pw';
  mod3Amt = 0.22;

  mod4Src: XpandaModSource = 'vel';
  mod4Dst: XpandaModDest = 'cutoff';
  mod4Amt = 0.28;

  mod5Src: XpandaModSource = 'wheel';
  mod5Dst: XpandaModDest = 'lfo1Rate';
  mod5Amt = 0.15;

  mod6Src: XpandaModSource = 'ramp';
  mod6Dst: XpandaModDest = 'cutoff';
  mod6Amt = 0.0;

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  private triggerVoice(v: XpandaVoice, midi: number, velocity: number, forceNoGlide: boolean): void {
    const useGlide = !forceNoGlide && this.lagRate > 0.015;
    if (!useGlide) v.glidedMidi = midi;
    else if (v.env2.stage === 'idle') v.glidedMidi = this.lastMidi;

    v.active = true;
    v.midi = midi;
    v.velocity = clamp(velocity, 0.1, 1.15);
    v.age = ++this.ageCounter;
    v.rampVal = 0;

    v.env1.trigger();
    v.env2.trigger();
    const d3 = this.env3Delay > 0.01 ? Math.pow(this.env3Delay, 2.0) * 2.5 : 0;
    v.env3.trigger(d3, 48000);
  }

  noteOn(midi: number, velocity: number): void {
    const poolSize = this.revision === 'vatrix12_mod' ? 12 : 6;
    if (this.polyMode === 'unison') {
      const count = this.revision === 'vatrix12_mod' ? 8 : 6;
      for (let i = 0; i < count; i++) {
        this.triggerVoice(this.voices[i], midi, velocity, false);
      }
      for (let i = count; i < this.voices.length; i++) {
        this.voices[i].active = false;
        this.voices[i].env2.reset();
      }
      this.lastMidi = midi;
      return;
    }

    const pool = this.voices.slice(0, poolSize);
    let target = pool.find((v) => v.active && v.midi === midi);
    if (!target) target = pool.find((v) => v.env2.stage === 'idle');
    if (!target) target = pool.reduce((oldest, v) => (v.age < oldest.age ? v : oldest), pool[0]);
    this.triggerVoice(target, midi, velocity, false);
    this.lastMidi = midi;
  }

  noteOff(midi: number): void {
    for (const v of this.voices) {
      if (v.active && v.midi === midi) {
        v.active = false;
        v.env1.release();
        v.env2.release();
        v.env3.release();
      }
    }
  }

  allNotesOff(): void {
    for (const v of this.voices) {
      v.active = false;
      v.env1.reset();
      v.env2.reset();
      v.env3.reset();
    }
  }

  setPitchBend(norm: number): void {
    this.pitchBend = clamp(norm, -1, 1);
  }

  setModWheel(norm: number): void {
    this.modWheel = clamp(norm, 0, 1);
  }

  setParams(params: Record<string, number | string | boolean>): void {
    for (const [k, v] of Object.entries(params)) this.setParam(k, v);
  }

  setParam(key: string, value: number | string | boolean): void {
    switch (key) {
      case 'revision': this.revision = String(value) as 'xpanda_1984' | 'vatrix12_mod'; break;
      case 'vco1Pitch': this.vco1Pitch = Number(value); break;
      case 'vco1Tri': this.vco1Tri = Boolean(value); break;
      case 'vco1Saw': this.vco1Saw = Boolean(value); break;
      case 'vco1Pulse': this.vco1Pulse = Boolean(value); break;
      case 'vco1Pw': this.vco1Pw = Number(value); break;
      case 'vco1Level': this.vco1Level = Number(value); break;

      case 'vco2Pitch': this.vco2Pitch = Number(value); break;
      case 'vco2Fine': this.vco2Fine = Number(value); break;
      case 'vco2Tri': this.vco2Tri = Boolean(value); break;
      case 'vco2Saw': this.vco2Saw = Boolean(value); break;
      case 'vco2Pulse': this.vco2Pulse = Boolean(value); break;
      case 'vco2Pw': this.vco2Pw = Number(value); break;
      case 'vco2Sync': this.vco2Sync = Boolean(value); break;
      case 'vco2Level': this.vco2Level = Number(value); break;

      case 'fmAmt': this.fmAmt = Number(value); break;
      case 'fmDest': this.fmDest = String(value) as 'vco1' | 'vcf'; break;
      case 'noiseLevel': this.noiseLevel = Number(value); break;

      case 'filterMode': this.filterMode = String(value) as XpandaFilterMode; break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'fltEnvAmt': this.fltEnvAmt = Number(value); break;
      case 'kbdTrack': this.kbdTrack = Number(value); break;

      case 'env1Attack': this.env1Attack = Number(value); break;
      case 'env1Decay': this.env1Decay = Number(value); break;
      case 'env1Sustain': this.env1Sustain = Number(value); break;
      case 'env1Release': this.env1Release = Number(value); break;

      case 'env2Attack': this.env2Attack = Number(value); break;
      case 'env2Decay': this.env2Decay = Number(value); break;
      case 'env2Sustain': this.env2Sustain = Number(value); break;
      case 'env2Release': this.env2Release = Number(value); break;

      case 'env3Delay': this.env3Delay = Number(value); break;
      case 'env3Attack': this.env3Attack = Number(value); break;
      case 'env3Decay': this.env3Decay = Number(value); break;
      case 'env3Sustain': this.env3Sustain = Number(value); break;
      case 'env3Release': this.env3Release = Number(value); break;

      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'lfo1Rate': this.lfo1Rate = Number(value); break;
      case 'lfo1Sync': this.lfo1Sync = Boolean(value); break;
      case 'lfo1Shape': this.lfo1Shape = String(value) as LfoShape; break;
      case 'lfo2Rate': this.lfo2Rate = Number(value); break;
      case 'lfo2Sync': this.lfo2Sync = Boolean(value); break;
      case 'lfo2Shape': this.lfo2Shape = String(value) as LfoShape; break;
      case 'lfo3Rate': this.lfo3Rate = Number(value); break;
      case 'lfo3Sync': this.lfo3Sync = Boolean(value); break;
      case 'lfo3Shape': this.lfo3Shape = String(value) as LfoShape; break;
      case 'rampTime': this.rampTime = Number(value); break;
      case 'lagRate': this.lagRate = Number(value); break;

      case 'polyMode': this.polyMode = String(value) as 'poly' | 'unison'; break;
      case 'unisonDetune': this.unisonDetune = Number(value); break;
      case 'panSpread': this.panSpread = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;

      case 'mod1Src': this.mod1Src = String(value) as XpandaModSource; break;
      case 'mod1Dst': this.mod1Dst = String(value) as XpandaModDest; break;
      case 'mod1Amt': this.mod1Amt = Number(value); break;
      case 'mod2Src': this.mod2Src = String(value) as XpandaModSource; break;
      case 'mod2Dst': this.mod2Dst = String(value) as XpandaModDest; break;
      case 'mod2Amt': this.mod2Amt = Number(value); break;
      case 'mod3Src': this.mod3Src = String(value) as XpandaModSource; break;
      case 'mod3Dst': this.mod3Dst = String(value) as XpandaModDest; break;
      case 'mod3Amt': this.mod3Amt = Number(value); break;
      case 'mod4Src': this.mod4Src = String(value) as XpandaModSource; break;
      case 'mod4Dst': this.mod4Dst = String(value) as XpandaModDest; break;
      case 'mod4Amt': this.mod4Amt = Number(value); break;
      case 'mod5Src': this.mod5Src = String(value) as XpandaModSource; break;
      case 'mod5Dst': this.mod5Dst = String(value) as XpandaModDest; break;
      case 'mod5Amt': this.mod5Amt = Number(value); break;
      case 'mod6Src': this.mod6Src = String(value) as XpandaModSource; break;
      case 'mod6Dst': this.mod6Dst = String(value) as XpandaModDest; break;
      case 'mod6Amt': this.mod6Amt = Number(value); break;
    }
  }

  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private panL = new Float64Array(12);
  private panR = new Float64Array(12);
  private readonly activeSlotSrcs: XpandaModSource[] = new Array(6).fill('none');
  private readonly activeSlotDsts: XpandaModDest[] = new Array(6).fill('cutoff');
  private readonly activeSlotAmts = new Float64Array(6);

  hasActiveAudio(): boolean {
    if (this.resonance > 0.84) return true;
    for (let i = 0; i < this.voices.length; i++) {
      const v = this.voices[i];
      if (v.env2.stage !== 'idle') return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const isVatrix12 = this.revision === 'vatrix12_mod';
    const envF = computeCircuitEnvFactors(this.envImpact, isVatrix12 ? 0.35 : 0.72, 0.85, 0.15, this.envTmp);

    const lagSec = 0.001 + Math.pow(this.lagRate, 2.2) * 1.15;
    const lagCoeff = 1 - Math.exp(-1 / (lagSec * sampleRate));
    const rampSec = 0.008 + Math.pow(this.rampTime, 2.2) * 4.2;
    const rampStep = 1 / (rampSec * sampleRate);

    const lfo1BaseHz = this.lfo1Sync
      ? syncedRateHz(this.syncBpm, this.lfo1Rate)
      : 0.08 * Math.pow(160, clamp(this.lfo1Rate, 0, 1));
    const lfo2BaseHz = this.lfo2Sync
      ? syncedRateHz(this.syncBpm, this.lfo2Rate)
      : 0.08 * Math.pow(160, clamp(this.lfo2Rate, 0, 1));
    const lfo3BaseHz = this.lfo3Sync
      ? syncedRateHz(this.syncBpm, this.lfo3Rate)
      : 0.08 * Math.pow(160, clamp(this.lfo3Rate, 0, 1));

    const baseCutHz = 20 * Math.pow(820, clamp(this.cutoff, 0, 1)) * envF.cutoffMult;
    const baseRes = clamp(this.resonance * envF.resMult, 0, 1);

    const tM = envF.envTimeMult;
    const e1Atk = (0.002 + Math.pow(this.env1Attack, 2.3) * 4.5) * tM;
    const e1Dec = (0.006 + Math.pow(this.env1Decay, 2.3) * 6.0) * tM;
    const e1Rel = (0.006 + Math.pow(this.env1Release, 2.3) * 6.0) * tM;
    const e2Atk = (0.002 + Math.pow(this.env2Attack, 2.3) * 4.0) * tM;
    const e2Dec = (0.006 + Math.pow(this.env2Decay, 2.3) * 5.8) * tM;
    const e2Rel = (0.006 + Math.pow(this.env2Release, 2.3) * 6.0) * tM;
    const e3Atk = (0.002 + Math.pow(this.env3Attack, 2.3) * 4.5) * tM;
    const e3Dec = (0.006 + Math.pow(this.env3Decay, 2.3) * 6.0) * tM;
    const e3Rel = (0.006 + Math.pow(this.env3Release, 2.3) * 6.0) * tM;

    let slotCount = 0;
    let hasLfo1Mod = false;
    let hasPanMod = false;
    const pushSlot = (src: XpandaModSource, dst: XpandaModDest, amt: number) => {
      if (src !== 'none' && Math.abs(amt) > 0.002) {
        this.activeSlotSrcs[slotCount] = src;
        this.activeSlotDsts[slotCount] = dst;
        this.activeSlotAmts[slotCount] = amt;
        if (dst === 'lfo1Rate') hasLfo1Mod = true;
        if (dst === 'pan') hasPanMod = true;
        slotCount++;
      }
    };
    pushSlot(this.mod1Src, this.mod1Dst, this.mod1Amt);
    pushSlot(this.mod2Src, this.mod2Dst, this.mod2Amt);
    pushSlot(this.mod3Src, this.mod3Dst, this.mod3Amt);
    pushSlot(this.mod4Src, this.mod4Dst, this.mod4Amt);
    pushSlot(this.mod5Src, this.mod5Dst, this.mod5Amt);
    pushSlot(this.mod6Src, this.mod6Dst, this.mod6Amt);

    const poolCount = this.polyMode === 'unison' ? (isVatrix12 ? 8 : 6) : (isVatrix12 ? 12 : 6);
    const normGain = (this.polyMode === 'unison' ? 0.36 : 0.56) * this.masterVol;
    const drift = (isVatrix12 ? 0.16 : 0.35) * envF.driftMult;
    const uniDetuneStep = 0.025 + this.unisonDetune * 0.14;
    const isUnison = this.polyMode === 'unison';

    if (!hasPanMod) {
      for (let vIdx = 0; vIdx < poolCount; vIdx++) {
        const panPos = clamp(this.voices[vIdx].pan * this.panSpread, -1, 1);
        const ang = ((panPos + 1) * Math.PI) * 0.25;
        this.panL[vIdx] = Math.cos(ang);
        this.panR[vIdx] = Math.sin(ang);
      }
    }

    for (let i = 0; i < numSamples; i++) {
      const nWhite = this.noise.nextWhite();
      let sumL = 0;
      let sumR = 0;

      for (let vIdx = 0; vIdx < poolCount; vIdx++) {
        const v = this.voices[vIdx];
        if (v.env2.stage === 'idle') continue;

        v.glidedMidi += (v.midi - v.glidedMidi) * lagCoeff;
        v.rampVal = Math.min(1, v.rampVal + rampStep);

        const e1 = v.env1.process(sampleRate, e1Atk, e1Dec, this.env1Sustain, e1Rel, 'rc');
        const e2 = v.env2.process(sampleRate, e2Atk, e2Dec, this.env2Sustain, e2Rel, 'rc');
        const e3 = v.env3.process(sampleRate, e3Atk, e3Dec, this.env3Sustain, e3Rel, 'rc');

        const kbdSig = clamp((v.glidedMidi - 60) * (1 / 36), -1, 1);

        let preLfo1Mod = 0;
        if (hasLfo1Mod) {
          for (let s = 0; s < slotCount; s++) {
            if (this.activeSlotDsts[s] === 'lfo1Rate') {
              const src = this.activeSlotSrcs[s];
              const sv =
                src === 'env1' ? e1 :
                src === 'env2' ? e2 :
                src === 'env3' ? e3 :
                src === 'ramp' ? v.rampVal :
                src === 'vel' ? v.velocity :
                src === 'kbd' ? kbdSig :
                src === 'wheel' ? this.modWheel : 0;
              preLfo1Mod += sv * this.activeSlotAmts[s];
            }
          }
        }
        const l1 = v.lfo1.process(
          hasLfo1Mod ? clamp(lfo1BaseHz * fastExp2(preLfo1Mod * 3.5), 0.05, 48) : lfo1BaseHz,
          sampleRate,
          this.lfo1Shape
        );
        const l2 = v.lfo2.process(lfo2BaseHz, sampleRate, this.lfo2Shape);
        const l3 = v.lfo3.process(lfo3BaseHz, sampleRate, this.lfo3Shape);

        let mVco1P = 0, mVco2P = 0, mBothP = 0, mPw1 = 0, mPw2 = 0;
        let mFm = 0, mCut = 0, mRes = 0, mVca = 0, mPan = 0;

        for (let s = 0; s < slotCount; s++) {
          const src = this.activeSlotSrcs[s];
          let srcVal = 0;
          switch (src) {
            case 'env1': srcVal = e1; break;
            case 'env2': srcVal = e2; break;
            case 'env3': srcVal = e3; break;
            case 'lfo1': srcVal = l1; break;
            case 'lfo2': srcVal = l2; break;
            case 'lfo3': srcVal = l3; break;
            case 'ramp': srcVal = v.rampVal; break;
            case 'vel': srcVal = v.velocity; break;
            case 'kbd': srcVal = kbdSig; break;
            case 'wheel': srcVal = this.modWheel; break;
          }
          const delta = srcVal * this.activeSlotAmts[s];
          switch (this.activeSlotDsts[s]) {
            case 'vco1Pitch': mVco1P += delta; break;
            case 'vco2Pitch': mVco2P += delta; break;
            case 'vco12Pitch': mBothP += delta; break;
            case 'vco1Pw': mPw1 += delta; break;
            case 'vco2Pw': mPw2 += delta; break;
            case 'fmAmt': mFm += delta; break;
            case 'cutoff': mCut += delta; break;
            case 'resonance': mRes += delta; break;
            case 'vca': mVca += delta; break;
            case 'pan': mPan += delta; break;
          }
        }

        const uniDetune = isUnison ? (vIdx - (poolCount - 1) * 0.5) * uniDetuneStep : 0;
        const noteBase = v.glidedMidi + v.pitchOffset + envF.pitchOffsetSemis + uniDetune + this.pitchBend * 5 + mBothP * 7;

        const effPw1 = clamp(this.vco1Pw + mPw1 * 0.44, 0.05, 0.95);
        const effPw2 = clamp(this.vco2Pw + mPw2 * 0.44, 0.05, 0.95);

        const baseF1 = midiToHz(noteBase + this.vco1Pitch + mVco1P * 12);
        const baseF2 = midiToHz(noteBase + this.vco2Pitch + this.vco2Fine * 0.5 + mVco2P * 12);

        const vco2PrevTri = triWave(v.vco2.phase, v.vco2.lastDt);
        const effFmAmt = clamp(this.fmAmt + mFm, 0, 1.4);
        const fmLinVco1 = this.fmDest === 'vco1' ? 1 + vco2PrevTri * effFmAmt * 1.15 : 1;
        const f1Hz = clamp(baseF1 * Math.max(0.08, fmLinVco1), 8, sampleRate * 0.44);

        const raw1 = v.vco1.processSample(f1Hz, sampleRate, 'saw', effPw1, drift);
        const w1 = v.vco1.wrapped;
        const p1 = v.vco1.phase;
        const dt1 = v.vco1.lastDt;
        let out1 = 0;
        if (this.vco1Saw) out1 += raw1;
        if (this.vco1Tri) out1 += triWave(p1, dt1);
        if (this.vco1Pulse) out1 += bandlimitedPulse(p1, dt1, effPw1);

        const raw2 = v.vco2.processSample(
          baseF2,
          sampleRate,
          'saw',
          effPw2,
          drift,
          this.vco2Sync && w1,
          p1,
          dt1
        );
        const p2 = v.vco2.phase;
        const dt2 = v.vco2.lastDt;
        const tri2 = triWave(p2, dt2);
        let out2 = 0;
        if (this.vco2Saw) out2 += raw2;
        if (this.vco2Tri) out2 += tri2;
        if (this.vco2Pulse) out2 += bandlimitedPulse(p2, dt2, effPw2);

        const voiceMix =
          out1 * this.vco1Level * 0.34 +
          out2 * this.vco2Level * 0.34 +
          nWhite * this.noiseLevel * 0.28;

        const kbdOct = ((v.glidedMidi - 48) * (1 / 12)) * this.kbdTrack;
        const vcfFmOct = this.fmDest === 'vcf' ? tri2 * effFmAmt * 2.8 : 0;
        const cutOct = kbdOct + e1 * this.fltEnvAmt * 5.2 + mCut * 4.5 + vcfFmOct + v.cutoffOffset;
        const cutHz = baseCutHz * fastExp2(cutOct);
        const res = clamp(baseRes + mRes * 0.65, 0, 1);

        const filtered = v.filter.process(voiceMix, cutHz, res, sampleRate, this.filterMode);
        const vcaGain = clamp(e2 * (1 + mVca * 0.6), 0, 1.5);
        const vOut = filtered * vcaGain;

        if (hasPanMod) {
          const panPos = clamp(v.pan * this.panSpread + mPan * 0.85, -1, 1);
          const ang = ((panPos + 1) * Math.PI) * 0.25;
          sumL += vOut * Math.cos(ang);
          sumR += vOut * Math.sin(ang);
        } else {
          sumL += vOut * this.panL[vIdx];
          sumR += vOut * this.panR[vIdx];
        }
      }

      outL[i] += softLimit(sumL * normGain);
      outR[i] += softLimit(sumR * normGain);
    }
  }
}
