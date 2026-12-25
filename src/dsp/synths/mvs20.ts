import { syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { Mvs20Filter } from '../common/filters.ts';
import { clamp, fastExp2, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, NoiseGenerator, type WaveShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

export interface Mvs20PatchCable {
  color?: string;
  from: 'mg_tri' | 'mg_sq' | 'eg1' | 'eg2' | 'kbd_cv' | 'noise' | 'wheel' | 'button';
  to: 'total' | 'vco_freq' | 'vco2_freq' | 'hpf_cut' | 'lpf_cut' | 'vca_gain';
}

const VCO1_WAVES: WaveShape[] = ['tri', 'saw', 'pulse', 'tri'];
const VCO2_WAVES: WaveShape[] = ['saw', 'square', 'wide_pulse', 'square'];
const SCALE_MULT: Record<string, number> = { '32': 0.25, '16': 0.5, '8': 1, '4': 2, '2': 4 };

/**
 * MS-XX (1978).
 * Dual VCO + Ring Mod + Semi-Modular Patchbay + Rev 1 (V35) / Rev 2 (LM13600 OTA)
 * Dual Sallen-Key HPF/LPF with complete modulation routing (MG, EG1, EG2, Total/Mod Amt on HPF, LPF & VCOs).
 */
export class Mvs20Synth implements SynthInstrument {
  private vco1 = new AnalogVco(201);
  private vco2 = new AnalogVco(202);
  private noise = new NoiseGenerator(0x20201);
  private filter = new Mvs20Filter();
  private eg1 = new AnalogEnvelope();
  private eg2 = new AnalogEnvelope();
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };

  private noteStack: number[] = [];
  private currentMidi = 48;
  private glidedMidi = 48;
  private mgPhase = 0;
  private pitchBend = 0;
  private modWheel = 0;
  momentaryPressed = false;

  revision: 'rev1_v35' | 'rev2_ota' = 'rev1_v35';

  vco1Wave = 1;
  vco1Pw = 0.35;
  vco1Scale = '8';

  vco2Wave = 0;
  vco2Pitch = 0.08; // -12..+12 semitones
  vco2Scale = '4';

  masterTune = 0;
  portamento = 0.05;
  vco1Level = 0.78;
  vco2Level = 0.72;

  hpfCutoff = 0.08;
  hpfPeak = 0.2;
  hpfMgAmt = 0.0; // MG / T.EXT -> HPF Cutoff
  hpfEg2Amt = 0.0; // EG2 / EXT -> HPF Cutoff

  lpfCutoff = 0.68;
  lpfPeak = 0.45;
  mgFilterAmt = 0.08; // MG / T.EXT -> LPF Cutoff
  eg2FilterAmt = 0.55; // EG2 / EXT -> LPF Cutoff

  mgRate = 0.35;
  mgSync = false;
  syncBpm = 120;
  mgShape = 0.5;
  mgPitchAmt = 0.0; // MG / T.EXT -> VCO Freq
  eg1PitchAmt = 0.0; // EG1 / EXT -> VCO Freq
  modAmt = 1.0; // Overall Total / Mod Wheel + Patchbay Mod Depth

  eg1Attack = 0.02;
  eg1Release = 0.35;

  eg2Hold = 0.0;
  eg2Attack = 0.005;
  eg2Decay = 0.35;
  eg2Sustain = 0.7;
  eg2Release = 0.28;

  masterVol = 0.82;
  patchCables: Mvs20PatchCable[] = [];

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  noteOn(midi: number, _velocity: number): void {
    const idx = this.noteStack.indexOf(midi);
    if (idx !== -1) this.noteStack.splice(idx, 1);
    const wasEmpty = this.noteStack.length === 0;
    this.noteStack.push(midi);
    this.currentMidi = midi;
    if (wasEmpty) {
      this.eg1.trigger();
      this.eg2.trigger(0, 48000, this.eg2Hold * 0.85);
    }
  }

  noteOff(midi: number): void {
    const idx = this.noteStack.indexOf(midi);
    if (idx !== -1) this.noteStack.splice(idx, 1);
    if (this.noteStack.length > 0) {
      this.currentMidi = this.noteStack[this.noteStack.length - 1];
    } else {
      this.eg1.release();
      this.eg2.release();
    }
  }

  allNotesOff(): void {
    this.noteStack = [];
    this.eg1.reset();
    this.eg2.reset();
  }

  setPitchBend(norm: number): void {
    this.pitchBend = clamp(norm, -1, 1);
  }

  setModWheel(norm: number): void {
    this.modWheel = clamp(norm, 0, 1);
  }

  setPatchCables(cables: Mvs20PatchCable[]): void {
    this.patchCables = cables.slice(0, 12);
  }

  setParams(params: Record<string, number | string | boolean>): void {
    for (const [k, v] of Object.entries(params)) this.setParam(k, v);
  }

  setParam(key: string, value: number | string | boolean): void {
    switch (key) {
      case 'revision': this.revision = value as 'rev1_v35' | 'rev2_ota'; break;
      case 'vco1Wave': this.vco1Wave = Number(value); break;
      case 'vco1Pw': this.vco1Pw = Number(value); break;
      case 'vco1Scale': this.vco1Scale = String(value); break;
      case 'vco2Wave': this.vco2Wave = Number(value); break;
      case 'vco2Pitch': this.vco2Pitch = Number(value); break;
      case 'vco2Scale': this.vco2Scale = String(value); break;
      case 'masterTune': this.masterTune = Number(value); break;
      case 'portamento': this.portamento = Number(value); break;
      case 'vco1Level': this.vco1Level = Number(value); break;
      case 'vco2Level': this.vco2Level = Number(value); break;
      case 'hpfCutoff': this.hpfCutoff = Number(value); break;
      case 'hpfPeak': this.hpfPeak = Number(value); break;
      case 'hpfMgAmt': this.hpfMgAmt = Number(value); break;
      case 'hpfEg2Amt': this.hpfEg2Amt = Number(value); break;
      case 'lpfCutoff': this.lpfCutoff = Number(value); break;
      case 'lpfPeak': this.lpfPeak = Number(value); break;
      case 'mgRate': this.mgRate = Number(value); break;
      case 'mgSync': this.mgSync = Boolean(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'mgShape': this.mgShape = Number(value); break;
      case 'mgPitchAmt': this.mgPitchAmt = Number(value); break;
      case 'mgFilterAmt': this.mgFilterAmt = Number(value); break;
      case 'eg1PitchAmt': this.eg1PitchAmt = Number(value); break;
      case 'eg2FilterAmt': this.eg2FilterAmt = Number(value); break;
      case 'modAmt': this.modAmt = Number(value); break;
      case 'eg1Attack': this.eg1Attack = Number(value); break;
      case 'eg1Release': this.eg1Release = Number(value); break;
      case 'eg2Hold': this.eg2Hold = Number(value); break;
      case 'eg2Attack': this.eg2Attack = Number(value); break;
      case 'eg2Decay': this.eg2Decay = Number(value); break;
      case 'eg2Sustain': this.eg2Sustain = Number(value); break;
      case 'eg2Release': this.eg2Release = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
      case 'momentaryPressed': this.momentaryPressed = Boolean(value); break;
    }
  }

  private envTmp1: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private envTmp2: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };

  hasActiveAudio(): boolean {
    return (
      this.eg2.stage !== 'idle' ||
      this.eg1.stage !== 'idle' ||
      this.hpfPeak > 0.8 ||
      this.lpfPeak > 0.8
    );
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const rev = this.revision === 'rev1_v35' ? 'V35' : 'ota';
    const env1 = computeCircuitEnvFactors(this.envImpact, rev === 'V35' ? 0.95 : 0.7, 0.95, -0.3, this.envTmp1);
    const env2 = computeCircuitEnvFactors(this.envImpact, rev === 'V35' ? 0.95 : 0.7, 0.95, 0.35, this.envTmp2);

    const portTime = 0.002 + Math.pow(this.portamento, 2.2) * 0.9;
    const portCoeff = 1 - Math.exp(-1 / (portTime * sampleRate));
    const mgHz = this.mgSync
      ? syncedRateHz(this.syncBpm, this.mgRate)
      : 0.15 * Math.pow(160, clamp(this.mgRate, 0, 1));
    const mgDt = mgHz / sampleRate;

    const m1 = SCALE_MULT[this.vco1Scale] ?? 1;
    const m2 = SCALE_MULT[this.vco2Scale] ?? 1;

    const tM = env1.envTimeMult;
    const e1Atk = (0.002 + Math.pow(this.eg1Attack, 2.3) * 3.0) * tM;
    const e1Rel = (0.005 + Math.pow(this.eg1Release, 2.3) * 4.0) * tM;
    const e2Atk = (0.002 + Math.pow(this.eg2Attack, 2.3) * 3.0) * tM;
    const e2Dec = (0.005 + Math.pow(this.eg2Decay, 2.3) * 4.5) * tM;
    const e2Rel = (0.005 + Math.pow(this.eg2Release, 2.3) * 4.5) * tM;

    const baseHpfHz = 20 * Math.pow(400, clamp(this.hpfCutoff, 0, 1)) * env1.cutoffMult;
    const baseLpfHz = 28 * Math.pow(600, clamp(this.lpfCutoff, 0, 1)) * env1.cutoffMult;
    const effHpPeak = clamp(this.hpfPeak * env1.resMult, 0, 1);
    const effLpPeak = clamp(this.lpfPeak * env1.resMult, 0, 1);
    const w1Idx = clamp(Math.round(this.vco1Wave), 0, 3);
    const w2Idx = clamp(Math.round(this.vco2Wave), 0, 3);
    const w1Shape = VCO1_WAVES[w1Idx];
    const w2Shape = VCO2_WAVES[w2Idx];
    const drift1 = 0.3 * env1.driftMult;
    const drift2 = 0.35 * env2.driftMult;
    const s = clamp(this.mgShape, 0.02, 0.98);
    const invS = 1 / s;
    const invOneMinusS = 1 / (1 - s);
    const mAmt = clamp(this.modAmt, 0, 1.5);
    const wheelLfo = this.modWheel * 0.45 * mAmt;
    const cableCount = this.patchCables.length;

    for (let i = 0; i < numSamples; i++) {
      this.glidedMidi += (this.currentMidi - this.glidedMidi) * portCoeff;
      this.mgPhase += mgDt;
      if (this.mgPhase >= 1) this.mgPhase -= 1;

      const mgTri =
        this.mgPhase < s
          ? this.mgPhase * invS * 2 - 1
          : 1 - (this.mgPhase - s) * invOneMinusS * 2;
      const mgSq = this.mgPhase < s ? 1 : -1;

      const e1 = this.eg1.process(sampleRate, e1Atk, 0.02, 1.0, e1Rel);
      const e2 = this.eg2.process(sampleRate, e2Atk, e2Dec, this.eg2Sustain, e2Rel);

      const nWhite = this.noise.nextWhite();
      const nPink = this.noise.nextPink();
      const kbdCv = (this.glidedMidi - 48) / 24;

      let pTotal = 0;
      let pVcoFreq = 0;
      let pVco2Freq = 0;
      let pHpfCut = 0;
      let pLpfCut = 0;
      let pVcaGain = 0;

      for (let c = 0; c < cableCount; c++) {
        const cable = this.patchCables[c];
        let srcVal = 0;
        switch (cable.from) {
          case 'mg_tri': srcVal = mgTri; break;
          case 'mg_sq': srcVal = mgSq; break;
          case 'eg1': srcVal = e1; break;
          case 'eg2': srcVal = e2; break;
          case 'kbd_cv': srcVal = kbdCv; break;
          case 'noise': srcVal = nPink; break;
          case 'wheel': srcVal = this.modWheel; break;
          case 'button': srcVal = this.momentaryPressed ? 1 : 0; break;
        }
        switch (cable.to) {
          case 'total': pTotal += srcVal * this.modAmt; break;
          case 'vco_freq': pVcoFreq += srcVal * this.modAmt; break;
          case 'vco2_freq': pVco2Freq += srcVal * this.modAmt; break;
          case 'hpf_cut': pHpfCut += srcVal * this.modAmt; break;
          case 'lpf_cut': pLpfCut += srcVal * this.modAmt; break;
          case 'vca_gain': pVcaGain += srcVal * this.modAmt; break;
        }
      }

      const pitchModSemis =
        mgTri * (this.mgPitchAmt * mAmt + wheelLfo) * 7 +
        e1 * this.eg1PitchAmt * mAmt * 12 +
        (pTotal + pVcoFreq) * 7 +
        this.pitchBend * 5 +
        this.masterTune * 2;

      const freq1 = midiToHz(this.glidedMidi + pitchModSemis + env1.pitchOffsetSemis) * m1;
      const freq2 = midiToHz(this.glidedMidi + pitchModSemis + this.vco2Pitch + pVco2Freq * 12 + env2.pitchOffsetSemis) * m2;

      const o1Raw = w1Idx === 3 ? nWhite : this.vco1.processSample(freq1, sampleRate, w1Shape, this.vco1Pw, drift1);
      const o2Pure = this.vco2.processSample(freq2, sampleRate, w2Shape, 0.5, drift2);
      const o2Raw = w2Idx === 3 ? o1Raw * o2Pure * 1.15 : o2Pure;

      const mix = o1Raw * this.vco1Level * 0.44 + o2Raw * this.vco2Level * 0.44;

      const hpfHz =
        baseHpfHz *
        fastExp2((e2 * this.hpfEg2Amt * 4.5 + mgTri * this.hpfMgAmt * 3.5) * mAmt + (pTotal + pHpfCut) * 2.5);

      const lpfHz =
        baseLpfHz *
        fastExp2(e2 * this.eg2FilterAmt * mAmt * 4.8 + mgTri * (this.mgFilterAmt * mAmt + wheelLfo * 0.6) * 3.5 + (pTotal + pLpfCut) * 3.0);

      const filtered = this.filter.process(
        mix,
        hpfHz,
        effHpPeak,
        lpfHz,
        effLpPeak,
        sampleRate,
        rev
      );
      const vcaAmt = clamp(e2 + pVcaGain * 0.5, 0, 1.4);
      const out = softLimit(filtered * vcaAmt * this.masterVol * 0.85);

      outL[i] += out;
      outR[i] += out;
    }
  }
}
