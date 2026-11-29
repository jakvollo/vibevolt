import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { Ladder24Filter } from '../common/filters.ts';
import { asymSat, clamp, fastExp2, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, NoiseGenerator, type WaveShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

const RANGE_TO_MULT: Record<string, number> = {
  '32': 0.25,
  '16': 0.5,
  '8': 1,
  '4': 2,
  '2': 4,
  'LO': 0.03125,
};

const WAVE_MAP: WaveShape[] = ['tri', 'shark', 'saw', 'square', 'wide_pulse', 'pulse'];
const WAVE_MAP_OSC3: WaveShape[] = ['tri', 'rev_saw', 'saw', 'square', 'wide_pulse', 'pulse'];

/**
 * Minimooo Model V (1970).
 * 3x VCO + CP3 Mixer (clean up to 70%, genuine transistor warmth when pushed hotter) +
 * 24 dB/oct Ladder VCF + Dual Contours. Supports Rev 1 (Discrete 3046) & Rev 2 (Heated μA726)
 * plus realistic Ambient Temperature & Humidity thermal drift.
 */
export class ModelVSynth implements SynthInstrument {
  private vco1 = new AnalogVco(11);
  private vco2 = new AnalogVco(23);
  private vco3 = new AnalogVco(37);
  private noise = new NoiseGenerator(0x1970d);
  private filter = new Ladder24Filter();
  private filterEnv = new AnalogEnvelope();
  private loudEnv = new AnalogEnvelope();

  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private humPhase = 0;

  private noteStack: number[] = [];
  private currentMidi = 48;
  private glidedMidi = 48;
  private pitchBend = 0;
  private modWheel = 0;

  revision: 'rev1_discrete' | 'rev2_ua726' = 'rev1_discrete';
  tune = 0; // -2.5..+2.5 semitones
  glide = 0.05;
  glideOn = true;
  modMix = 0;
  oscModOn = false;
  filterModOn = false;
  osc3Control = true;

  osc1Range = '8';
  osc1Wave = 2;
  osc1On = true;
  osc1Vol = 0.72;

  osc2Range = '8';
  osc2Detune = -0.12; // Exact semitones (-7..+7)
  osc2Wave = 2;
  osc2On = true;
  osc2Vol = 0.68;

  osc3Range = '16';
  osc3Detune = 0.08; // Exact semitones (-7..+7)
  osc3Wave = 2;
  osc3On = true;
  osc3Vol = 0.58;

  noiseType: 'white' | 'pink' = 'white';
  noiseOn = false;
  noiseVol = 0.25;

  cutoff = 0.55;
  emphasis = 0.35;
  contourAmt = 0.65;
  kbdCtrl1 = true;
  kbdCtrl2 = true;

  fltAttack = 0.005;
  fltDecay = 0.35;
  fltSustain = 0.25;

  ampAttack = 0.004;
  ampDecay = 0.38;
  ampSustain = 0.75;
  decaySwitch = true;

  masterVol = 0.82;
  a440On = false;
  private a440Phase = 0;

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
      this.glidedMidi = this.glideOn ? this.glidedMidi : midi;
      this.filterEnv.trigger();
      this.loudEnv.trigger();
    }
  }

  noteOff(midi: number): void {
    const idx = this.noteStack.indexOf(midi);
    if (idx !== -1) this.noteStack.splice(idx, 1);
    if (this.noteStack.length > 0) {
      this.currentMidi = this.noteStack[this.noteStack.length - 1];
    } else {
      this.filterEnv.release();
      this.loudEnv.release();
    }
  }

  allNotesOff(): void {
    this.noteStack = [];
    this.filterEnv.reset();
    this.loudEnv.reset();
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
      case 'revision': this.revision = value as 'rev1_discrete' | 'rev2_ua726'; break;
      case 'tune': this.tune = Number(value); break;
      case 'glide': this.glide = Number(value); break;
      case 'glideOn': this.glideOn = Boolean(value); break;
      case 'modMix': this.modMix = Number(value); break;
      case 'oscModOn': this.oscModOn = Boolean(value); break;
      case 'filterModOn': this.filterModOn = Boolean(value); break;
      case 'osc3Control': this.osc3Control = Boolean(value); break;
      case 'osc1Range': this.osc1Range = String(value); break;
      case 'osc1Wave': this.osc1Wave = Number(value); break;
      case 'osc1On': this.osc1On = Boolean(value); break;
      case 'osc1Vol': this.osc1Vol = Number(value); break;
      case 'osc2Range': this.osc2Range = String(value); break;
      case 'osc2Detune': this.osc2Detune = Number(value); break;
      case 'osc2Wave': this.osc2Wave = Number(value); break;
      case 'osc2On': this.osc2On = Boolean(value); break;
      case 'osc2Vol': this.osc2Vol = Number(value); break;
      case 'osc3Range': this.osc3Range = String(value); break;
      case 'osc3Detune': this.osc3Detune = Number(value); break;
      case 'osc3Wave': this.osc3Wave = Number(value); break;
      case 'osc3On': this.osc3On = Boolean(value); break;
      case 'osc3Vol': this.osc3Vol = Number(value); break;
      case 'noiseType': this.noiseType = String(value) as 'white' | 'pink'; break;
      case 'noiseOn': this.noiseOn = Boolean(value); break;
      case 'noiseVol': this.noiseVol = Number(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'emphasis': this.emphasis = Number(value); break;
      case 'contourAmt': this.contourAmt = Number(value); break;
      case 'kbdCtrl1': this.kbdCtrl1 = Boolean(value); break;
      case 'kbdCtrl2': this.kbdCtrl2 = Boolean(value); break;
      case 'fltAttack': this.fltAttack = Number(value); break;
      case 'fltDecay': this.fltDecay = Number(value); break;
      case 'fltSustain': this.fltSustain = Number(value); break;
      case 'ampAttack': this.ampAttack = Number(value); break;
      case 'ampDecay': this.ampDecay = Number(value); break;
      case 'ampSustain': this.ampSustain = Number(value); break;
      case 'decaySwitch': this.decaySwitch = Boolean(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
      case 'a440On': this.a440On = Boolean(value); break;
    }
  }

  private envTmp1: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private envTmp2: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private envTmp3: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };

  hasActiveAudio(): boolean {
    return (
      this.a440On ||
      this.loudEnv.stage !== 'idle' ||
      this.filterEnv.stage !== 'idle' ||
      this.emphasis > 0.84
    );
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const isRev1 = this.revision === 'rev1_discrete';
    const vcoSens = isRev1 ? 1.15 : 0.28;
    const env1 = computeCircuitEnvFactors(this.envImpact, vcoSens, 0.9, -0.45, this.envTmp1);
    const env2 = computeCircuitEnvFactors(this.envImpact, vcoSens, 0.9, 0.55, this.envTmp2);
    const env3 = computeCircuitEnvFactors(this.envImpact, vcoSens, 0.9, -0.15, this.envTmp3);

    const drift1 = (isRev1 ? 0.85 : 0.2) * env1.driftMult;
    const drift2 = (isRev1 ? 0.95 : 0.22) * env2.driftMult;
    const drift3 = (isRev1 ? 0.9 : 0.2) * env3.driftMult;

    const glideTime = this.glideOn ? 0.002 + Math.pow(this.glide, 2.2) * 1.4 : 0.001;
    const glideCoeff = 1 - Math.exp(-1 / (glideTime * sampleRate));

    const w1 = WAVE_MAP[clamp(Math.round(this.osc1Wave), 0, 5)];
    const w2 = WAVE_MAP[clamp(Math.round(this.osc2Wave), 0, 5)];
    const w3 = WAVE_MAP_OSC3[clamp(Math.round(this.osc3Wave), 0, 5)];

    const m1 = RANGE_TO_MULT[this.osc1Range] ?? 1;
    const m2 = RANGE_TO_MULT[this.osc2Range] ?? 1;
    const m3 = RANGE_TO_MULT[this.osc3Range] ?? 1;

    const fltRel = this.decaySwitch ? this.fltDecay : 0.015;
    const ampRel = this.decaySwitch ? this.ampDecay : 0.015;
    const effEmphasis = clamp(this.emphasis * env1.resMult, 0, 1);

    const tMult = env1.envTimeMult;
    const fAtkSec = (0.002 + Math.pow(this.fltAttack, 2.5) * 4.5) * tMult;
    const fDecSec = (0.005 + Math.pow(this.fltDecay, 2.5) * 6.0) * tMult;
    const fRelSec = (0.005 + Math.pow(fltRel, 2.5) * 6.0) * tMult;
    const aAtkSec = (0.002 + Math.pow(this.ampAttack, 2.5) * 4.0) * tMult;
    const aDecSec = (0.006 + Math.pow(this.ampDecay, 2.5) * 6.0) * tMult;
    const aRelSec = (0.006 + Math.pow(ampRel, 2.5) * 6.0) * tMult;

    const kbdTrack = (this.kbdCtrl1 ? 0.333 : 0) + (this.kbdCtrl2 ? 0.667 : 0);
    const baseCutHz = 18 * Math.pow(950, clamp(this.cutoff, 0, 1)) * env1.cutoffMult;
    const a440Dt = 440 / sampleRate;
    const humDt = 50 / sampleRate;

    for (let i = 0; i < numSamples; i++) {
      this.glidedMidi += (this.currentMidi - this.glidedMidi) * glideCoeff;
      const baseMidi = this.glidedMidi + this.tune + this.pitchBend * 7;

      const nSample = this.noiseType === 'white' ? this.noise.nextWhite() : this.noise.nextPink();

      const osc3BaseHz = this.osc3Control
        ? midiToHz(baseMidi + this.osc3Detune + env3.pitchOffsetSemis) * m3
        : midiToHz(48 + this.osc3Detune + env3.pitchOffsetSemis) * m3;
      const o3 = this.vco3.processSample(osc3BaseHz, sampleRate, w3, 0.15, drift3);

      const modSig = (o3 * (1 - this.modMix) + nSample * this.modMix) * this.modWheel;
      const oscPitchMod = this.oscModOn ? fastExp2(modSig * 0.5) : 1;

      const o1 = this.vco1.processSample(
        midiToHz(baseMidi + env1.pitchOffsetSemis) * m1 * oscPitchMod,
        sampleRate,
        w1,
        0.14,
        drift1
      );
      const o2 = this.vco2.processSample(
        midiToHz(baseMidi + this.osc2Detune + env2.pitchOffsetSemis) * m2 * oscPitchMod,
        sampleRate,
        w2,
        0.16,
        drift2
      );

      // CP3 Mixer: linear & articulate at <=0.58, smoothly blending into warm transistor asymmetric compression >0.58
      let mix = 0;
      if (this.osc1On) mix += o1 * this.osc1Vol * 0.36;
      if (this.osc2On) mix += o2 * this.osc2Vol * 0.36;
      if (this.osc3On) mix += o3 * this.osc3Vol * 0.36;
      if (this.noiseOn) mix += nSample * this.noiseVol * 0.38;
      if (this.a440On) {
        this.a440Phase += a440Dt;
        if (this.a440Phase >= 1) this.a440Phase -= 1;
        mix += Math.sin(this.a440Phase * Math.PI * 2) * 0.25;
      }

      const absMix = Math.abs(mix);
      const cpBlend = clamp((absMix - 0.58) / 0.14, 0, 1);
      const over = Math.max(0, absMix - 0.58);
      const cpDrive = 1 + over * (isRev1 ? 1.3 : 0.9);
      const satMix = asymSat(mix * cpDrive, isRev1 ? 1.2 : 1.05);
      const preFilter = cpBlend > 0 ? mix + (satMix - mix) * cpBlend : mix;

      const fEnv = this.filterEnv.process(sampleRate, fAtkSec, fDecSec, this.fltSustain, fRelSec);
      const aEnv = this.loudEnv.process(sampleRate, aAtkSec, aDecSec, this.ampSustain, aRelSec);

      const kbdOffsetOct = ((this.glidedMidi - 48) / 12) * kbdTrack;
      const fltModOct = this.filterModOn ? modSig * 2.5 : 0;
      const envOct = fEnv * this.contourAmt * 5.2;

      const finalCutHz = baseCutHz * fastExp2(kbdOffsetOct + envOct + fltModOct);

      const filtered = this.filter.process(preFilter, finalCutHz, effEmphasis, sampleRate);

      let hum = 0;
      if (env1.humLevel > 0) {
        this.humPhase = (this.humPhase + humDt) % 1;
        hum = Math.sin(this.humPhase * Math.PI * 2) * env1.humLevel;
      }

      const vca = softLimit((filtered * aEnv + hum) * this.masterVol * 0.88);
      outL[i] += vca;
      outR[i] += vca;
    }
  }
}
