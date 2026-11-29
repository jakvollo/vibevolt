import { syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { ProfitFilter } from '../common/filters.ts';
import { clamp, fastExp2, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, LfoOscillator, NoiseGenerator, bandlimitedPulse, type LfoShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

interface ProfitVoice {
  active: boolean;
  midi: number;
  glidedMidi: number;
  age: number;
  layerIndex: number;
  vcoA: AnalogVco;
  vcoB: AnalogVco;
  filter: ProfitFilter;
  fltEnv: AnalogEnvelope;
  ampEnv: AnalogEnvelope;
  pitchOffset: number;
  cutoffOffset: number;
}

/**
 * Profit-5 (1978).
 * 5-voice polyphonic analog with Poly-Mod, Hard Sync, Unison, and Rev 2 (SSM2040) vs Rev 3 (CEM3320) switch.
 */
export class Profit5Synth implements SynthInstrument {
  private voices: ProfitVoice[] = Array.from({ length: 10 }, (_, idx) => ({
    active: false,
    midi: 60,
    glidedMidi: 60,
    age: 0,
    layerIndex: idx & 1,
    vcoA: new AnalogVco(500 + idx * 17),
    vcoB: new AnalogVco(700 + idx * 23),
    filter: new ProfitFilter(),
    fltEnv: new AnalogEnvelope(),
    ampEnv: new AnalogEnvelope(),
    pitchOffset: ((idx % 5) - 2) * 0.015,
    cutoffOffset: (idx % 2 === 0 ? 1 : -1) * 0.02,
  }));

  private noise = new NoiseGenerator(0x55555);
  private lfo = new LfoOscillator();
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private ageCounter = 0;
  private lastTriggeredMidi = 60;
  private pitchBend = 0;
  private modWheel = 0;

  revision: 'rev2_ssm2040' | 'rev3_cem3320' = 'rev2_ssm2040';

  oscAFreq = 0;
  oscASaw = true;
  oscAPulse = false;
  oscAPw = 0.5;
  oscASync = false;

  oscBFreq = -12;
  oscBFine = 0.06;
  oscBSaw = true;
  oscBTri = false;
  oscBPulse = false;
  oscBPw = 0.5;
  oscBLowFreq = false;
  oscBKbd = true;

  oscALevel = 0.75;
  oscBLevel = 0.72;
  noiseLevel = 0.0;

  polyFltEnvAmt = 0.0;
  polyOscBAmt = 0.0;
  polyDestFreqA = false;
  polyDestPwA = false;
  polyDestFilter = false;

  lfoRate = 0.35;
  lfoSync = false;
  syncBpm = 120;
  lfoShape: LfoShape = 'tri';
  lfoInitialAmt = 0.0;
  wheelDestFreqA = true;
  wheelDestFreqB = true;
  wheelDestFilter = false;
  wheelDestPw = false;

  cutoff = 0.52;
  resonance = 0.28;
  fltEnvAmt = 0.55;
  kbdTrack = true;

  fltAttack = 0.008;
  fltDecay = 0.45;
  fltSustain = 0.35;
  fltRelease = 0.38;

  ampAttack = 0.006;
  ampDecay = 0.4;
  ampSustain = 0.75;
  ampRelease = 0.42;

  unison = false;
  unisonMode: 'mono' | 'poly' = 'mono';
  unisonDetune = 0.38;
  glide = 0.0;
  masterVol = 0.82;

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  private allocVoice(poolLimit: number, midi: number, forceNew: boolean): ProfitVoice {
    const pool = this.voices.slice(0, poolLimit);
    let target = forceNew ? undefined : pool.find((v) => v.active && v.midi === midi);
    if (!target) target = pool.find((v) => v.ampEnv.stage === 'idle');
    if (!target) target = pool.reduce((oldest, v) => (v.age < oldest.age ? v : oldest), pool[0]);
    const useGlide = this.glide > 0.005;
    if (!useGlide) target.glidedMidi = midi;
    else if (target.ampEnv.stage === 'idle') target.glidedMidi = this.lastTriggeredMidi;
    target.active = true;
    target.midi = midi;
    target.age = ++this.ageCounter;
    target.fltEnv.trigger();
    target.ampEnv.trigger();
    return target;
  }

  noteOn(midi: number, _velocity: number): void {
    const useGlide = this.glide > 0.005;
    if (this.unison && this.unisonMode === 'mono') {
      // Classic Profit-5 MONO UNISON: stacks all 5 hardware voices on 1 note with calibrated detune
      for (let i = 0; i < 5; i++) {
        const v = this.voices[i];
        if (!useGlide) v.glidedMidi = midi;
        else if (v.ampEnv.stage === 'idle') v.glidedMidi = this.lastTriggeredMidi;
        v.active = true;
        v.midi = midi;
        v.age = ++this.ageCounter;
        v.fltEnv.trigger();
        v.ampEnv.trigger();
      }
      for (let i = 5; i < 10; i++) {
        this.voices[i].active = false;
        this.voices[i].ampEnv.reset();
      }
      this.lastTriggeredMidi = midi;
      return;
    }

    if (this.unison && this.unisonMode === 'poly') {
      // Modern POLY STACK: assigns 2 detuned stereo-thickened voices per chord note across 10-voice pool
      for (const v of this.voices) {
        if (v.active && v.midi === midi) {
          v.active = false;
          v.fltEnv.release();
          v.ampEnv.release();
        }
      }
      this.allocVoice(10, midi, true).layerIndex = 0;
      this.allocVoice(10, midi, true).layerIndex = 1;
      this.lastTriggeredMidi = midi;
      return;
    }

    this.allocVoice(5, midi, false);
    this.lastTriggeredMidi = midi;
  }

  noteOff(midi: number): void {
    for (const v of this.voices) {
      if (v.active && v.midi === midi) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
      }
    }
  }

  allNotesOff(): void {
    for (const v of this.voices) {
      v.active = false;
      v.fltEnv.reset();
      v.ampEnv.reset();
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
      case 'revision': this.revision = value as 'rev2_ssm2040' | 'rev3_cem3320'; break;
      case 'oscAFreq': this.oscAFreq = Number(value); break;
      case 'oscASaw': this.oscASaw = Boolean(value); break;
      case 'oscAPulse': this.oscAPulse = Boolean(value); break;
      case 'oscAPw': this.oscAPw = Number(value); break;
      case 'oscASync': this.oscASync = Boolean(value); break;
      case 'oscBFreq': this.oscBFreq = Number(value); break;
      case 'oscBFine': this.oscBFine = Number(value); break;
      case 'oscBSaw': this.oscBSaw = Boolean(value); break;
      case 'oscBTri': this.oscBTri = Boolean(value); break;
      case 'oscBPulse': this.oscBPulse = Boolean(value); break;
      case 'oscBPw': this.oscBPw = Number(value); break;
      case 'oscBLowFreq': this.oscBLowFreq = Boolean(value); break;
      case 'oscBKbd': this.oscBKbd = Boolean(value); break;
      case 'oscALevel': this.oscALevel = Number(value); break;
      case 'oscBLevel': this.oscBLevel = Number(value); break;
      case 'noiseLevel': this.noiseLevel = Number(value); break;
      case 'polyFltEnvAmt': this.polyFltEnvAmt = Number(value); break;
      case 'polyOscBAmt': this.polyOscBAmt = Number(value); break;
      case 'polyDestFreqA': this.polyDestFreqA = Boolean(value); break;
      case 'polyDestPwA': this.polyDestPwA = Boolean(value); break;
      case 'polyDestFilter': this.polyDestFilter = Boolean(value); break;
      case 'lfoRate': this.lfoRate = Number(value); break;
      case 'lfoSync': this.lfoSync = Boolean(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'lfoShape': this.lfoShape = String(value) as LfoShape; break;
      case 'lfoInitialAmt': this.lfoInitialAmt = Number(value); break;
      case 'wheelDestFreqA': this.wheelDestFreqA = Boolean(value); break;
      case 'wheelDestFreqB': this.wheelDestFreqB = Boolean(value); break;
      case 'wheelDestFilter': this.wheelDestFilter = Boolean(value); break;
      case 'wheelDestPw': this.wheelDestPw = Boolean(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'fltEnvAmt': this.fltEnvAmt = Number(value); break;
      case 'kbdTrack': this.kbdTrack = Boolean(value); break;
      case 'fltAttack': this.fltAttack = Number(value); break;
      case 'fltDecay': this.fltDecay = Number(value); break;
      case 'fltSustain': this.fltSustain = Number(value); break;
      case 'fltRelease': this.fltRelease = Number(value); break;
      case 'ampAttack': this.ampAttack = Number(value); break;
      case 'ampDecay': this.ampDecay = Number(value); break;
      case 'ampSustain': this.ampSustain = Number(value); break;
      case 'ampRelease': this.ampRelease = Number(value); break;
      case 'unison': this.unison = Boolean(value); break;
      case 'unisonMode': this.unisonMode = String(value) === 'poly' ? 'poly' : 'mono'; break;
      case 'unisonDetune': this.unisonDetune = Number(value); break;
      case 'glide': this.glide = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
    }
  }

  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private panL = new Float64Array(10);
  private panR = new Float64Array(10);

  hasActiveAudio(): boolean {
    if (this.resonance > 0.84) return true;
    for (let i = 0; i < 10; i++) {
      if (this.voices[i].ampEnv.stage !== 'idle') return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const isRev2 = this.revision === 'rev2_ssm2040';
    const envF = computeCircuitEnvFactors(this.envImpact, isRev2 ? 0.9 : 0.3, isRev2 ? 0.9 : 0.45, 0.2, this.envTmp);
    const drift = (isRev2 ? 0.75 : 0.28) * envF.driftMult;
    const lfoHz = this.lfoSync
      ? syncedRateHz(this.syncBpm, this.lfoRate)
      : 0.15 * Math.pow(100, clamp(this.lfoRate, 0, 1));
    const baseCutHz = 22 * Math.pow(750, clamp(this.cutoff, 0, 1)) * envF.cutoffMult;
    const effRes = clamp(this.resonance * envF.resMult, 0, 1);
    const glideTime = this.glide > 0.005 ? 0.004 + Math.pow(this.glide, 2.2) * 1.4 : 0.0005;
    const glideCoeff = 1 - Math.exp(-1 / (glideTime * sampleRate));

    const tM = envF.envTimeMult;
    const fAtk = (0.002 + Math.pow(this.fltAttack, 2.4) * 4.5) * tM;
    const fDec = (0.006 + Math.pow(this.fltDecay, 2.4) * 6.0) * tM;
    const fRel = (0.006 + Math.pow(this.fltRelease, 2.4) * 6.0) * tM;
    const aAtk = (0.002 + Math.pow(this.ampAttack, 2.4) * 4.0) * tM;
    const aDec = (0.006 + Math.pow(this.ampDecay, 2.4) * 6.0) * tM;
    const aRel = (0.006 + Math.pow(this.ampRelease, 2.4) * 6.0) * tM;
    const detAmt = 0.05 + this.unisonDetune * 0.24;
    const oscBMult = this.oscBLowFreq ? 0.03125 : 1;
    const uni = this.unison;
    if (uni) {
      for (let vIdx = 0; vIdx < 10; vIdx++) {
        const pan = this.unisonMode === 'mono' ? (vIdx - 2) * 0.35 : (this.voices[vIdx].layerIndex === 0 ? -0.65 : 0.65);
        const angle = ((pan + 1) * Math.PI) * 0.25;
        this.panL[vIdx] = Math.cos(angle);
        this.panR[vIdx] = Math.sin(angle);
      }
    }
    const scaleGain = (this.unison ? 0.48 : 0.65) * this.masterVol;

    for (let i = 0; i < numSamples; i++) {
      const lfoVal = this.lfo.process(lfoHz, sampleRate, this.lfoShape);
      const wheelDepth = clamp(this.lfoInitialAmt + this.modWheel, 0, 1.2);
      const modSig = lfoVal * wheelDepth;
      const nSample = this.noise.nextWhite();

      let sumL = 0;
      let sumR = 0;

      for (let vIdx = 0; vIdx < 10; vIdx++) {
        const v = this.voices[vIdx];
        if (v.ampEnv.stage === 'idle') continue;

        v.glidedMidi += (v.midi - v.glidedMidi) * glideCoeff;

        const fEnv = v.fltEnv.process(sampleRate, fAtk, fDec, this.fltSustain, fRel);
        const aEnv = v.ampEnv.process(sampleRate, aAtk, aDec, this.ampSustain, aRel);

        const unisonSpread = uni
          ? this.unisonMode === 'mono'
            ? (vIdx - 2) * detAmt * 0.48
            : (v.layerIndex === 0 ? -1 : 1) * detAmt * 0.55
          : 0;
        const noteBase = v.glidedMidi + v.pitchOffset + envF.pitchOffsetSemis + unisonSpread + this.pitchBend * 4;

        const oscBMidi = (this.oscBKbd ? noteBase : 48) + this.oscBFreq + this.oscBFine * 2;
        const freqB = midiToHz(oscBMidi + (this.wheelDestFreqB ? modSig * 2.5 : 0)) * oscBMult;

        const rawB = v.vcoB.processSample(freqB, sampleRate, 'saw', this.oscBPw, drift);
        const wrapB = v.vcoB.wrapped;
        const pB = v.vcoB.phase;
        const dtB = v.vcoB.lastDt;
        let outB = 0;
        if (this.oscBSaw) outB += rawB;
        if (this.oscBTri) {
          let triB = 1 - 4 * Math.abs(Math.round(pB - 0.25) - (pB - 0.25));
          if (dtB > 1e-5) {
            let d0 = pB - 0.25;
            if (d0 > 0.5) d0 -= 1; else if (d0 < -0.5) d0 += 1;
            if (Math.abs(d0) < dtB) { const x = 1 - Math.abs(d0) / dtB; triB -= 2 * dtB * x * x; }
            let d1 = pB - 0.75;
            if (d1 > 0.5) d1 -= 1; else if (d1 < -0.5) d1 += 1;
            if (Math.abs(d1) < dtB) { const x = 1 - Math.abs(d1) / dtB; triB += 2 * dtB * x * x; }
          }
          outB += triB * (isRev2 ? 1.1 : 0.9);
        }
        if (this.oscBPulse) outB += bandlimitedPulse(pB, dtB, this.oscBPw);

        const polySig = fEnv * this.polyFltEnvAmt + outB * this.polyOscBAmt;

        const freqASemi =
          noteBase +
          this.oscAFreq +
          (this.wheelDestFreqA ? modSig * 2.5 : 0) +
          (this.polyDestFreqA ? polySig * 16 : 0);
        const freqA = midiToHz(freqASemi);
        const pwA = clamp(
          this.oscAPw +
            (this.wheelDestPw ? modSig * 0.35 : 0) +
            (this.polyDestPwA ? polySig * 0.42 : 0),
          0.06,
          0.94
        );

        const rawA = v.vcoA.processSample(
          freqA,
          sampleRate,
          'saw',
          pwA,
          drift,
          this.oscASync && wrapB,
          pB,
          dtB
        );
        const pA = v.vcoA.phase;
        let outA = 0;
        if (this.oscASaw) outA += rawA;
        if (this.oscAPulse) outA += bandlimitedPulse(pA, v.vcoA.lastDt, pwA);

        const voiceMix =
          outA * this.oscALevel * 0.32 +
          outB * this.oscBLevel * 0.32 +
          nSample * this.noiseLevel * 0.25;

        const kbdOct = this.kbdTrack ? (v.glidedMidi - 48) / 12 : 0;
        const fltOct =
          kbdOct +
          fEnv * this.fltEnvAmt * 5.0 +
          (this.wheelDestFilter ? modSig * 2.5 : 0) +
          (this.polyDestFilter ? polySig * 4.5 : 0) +
          v.cutoffOffset;

        const filtered = v.filter.process(
          voiceMix,
          baseCutHz * fastExp2(fltOct),
          effRes,
          sampleRate,
          this.revision
        );
        const vSig = filtered * aEnv;
        if (uni) {
          sumL += vSig * this.panL[vIdx];
          sumR += vSig * this.panR[vIdx];
        } else {
          sumL += vSig;
          sumR += vSig;
        }
      }

      outL[i] += softLimit(sumL * scaleGain);
      outR[i] += softLimit(sumR * scaleGain);
    }
  }
}
