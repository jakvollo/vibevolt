import { syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { Carp2600Filter } from '../common/filters.ts';
import { clamp, fastExp2, fastTanh, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, NoiseGenerator, type WaveShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

const WAVE_VCO1: WaveShape[] = ['saw', 'square', 'pulse'];
const WAVE_VCO2: WaveShape[] = ['saw', 'tri', 'pulse', 'square'];
const WAVE_VCO3: WaveShape[] = ['saw', 'pulse', 'tri'];

/**
 * CARP 2600 Semi-Modular Console Synthesizer (1971).
 * 1:1 Functional Signal Flow:
 * - 3x Discrete Analog VCOs (VCO1 Audio/LF, VCO2 w/ FM+PWM+Sync, VCO3 Audio/LF)
 * - Balanced Diode Ring Modulator (VCO1 x VCO2)
 * - White/Pink Noise Generator + Stepped Sample & Hold (S&H)
 * - 24 dB/oct Ladder VCF with Rev 1 (4012 Ladder-style) vs Rev 2 (4072 ARP) Revision Switch
 * - Dual Envelope Generators (ADSR + AR)
 * - Built-in Mechanical Spring Reverb Tank (dispersive multi-spring delay network)
 */
export class Carp2600Synth implements SynthInstrument {
  private vco1 = new AnalogVco(2601);
  private vco2 = new AnalogVco(2602);
  private vco3 = new AnalogVco(2603);
  private noise = new NoiseGenerator(0x260026);
  private filter = new Carp2600Filter();
  private adsrEnv = new AnalogEnvelope();
  private arEnv = new AnalogEnvelope();
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };

  // Built-in Spring Reverb Tank (3 prime dispersive spring lengths + damping)
  private sp1 = new Float32Array(4096);
  private sp2 = new Float32Array(4096);
  private sp3 = new Float32Array(4096);
  private spIdx1 = 0;
  private spIdx2 = 0;
  private spIdx3 = 0;
  private spLp = 0;

  // Sample & Hold state
  private shValue = 0;
  private shPhase = 0;
  private prevVco3Phase = 0;

  private noteStack: number[] = [];
  private currentMidi = 48;
  private glidedMidi = 48;
  private pitchBend = 0;
  private modWheel = 0;

  // Revision Switch
  revision: 'rev1_4012' | 'rev2_4072' = 'rev1_4012';

  // VCO 1
  vco1Coarse = 0; // -24..+24 st
  vco1Fine = 0.0;
  vco1Wave = 0; // 0 saw, 1 sq, 2 pulse
  vco1LfMode = false;

  // VCO 2
  vco2Coarse = 0;
  vco2Fine = 0.1;
  vco2Wave = 0; // 0 saw, 1 tri, 2 pulse, 3 sq
  vco2Pw = 0.45;
  vco2Sync = false;
  vco2FmAmt = 0.0; // ADSR -> VCO2 FM

  // VCO 3
  vco3Coarse = -12;
  vco3Fine = -0.08;
  vco3Wave = 0;
  vco3LfMode = false; // When LF, VCO3 becomes LFO + S&H Clock!

  // Ring Mod, S&H & Noise
  noiseColor: 'white' | 'pink' = 'white';
  shRate = 0.35;
  shSync = false;
  syncBpm = 120;
  shVcoMod = 0.0;
  shFilterMod = 0.0;

  // Mixer
  vco1Level = 0.72;
  vco2Level = 0.7;
  vco3Level = 0.55;
  ringModLevel = 0.0;
  noiseLevel = 0.0;

  // VCF
  cutoff = 0.54;
  resonance = 0.38;
  vcfAdsrAmt = 0.62;
  vcfVco2Fm = 0.0;
  kbdTrack = 0.75;

  // ADSR & AR
  adsrAttack = 0.005;
  adsrDecay = 0.38;
  adsrSustain = 0.45;
  adsrRelease = 0.3;

  arAttack = 0.008;
  arRelease = 0.32;
  vcaSource: 'adsr' | 'ar' = 'ar';

  // Console Output + Built-in Spring Reverb Tank
  portamento = 0.04;
  springMix = 0.22;
  masterVol = 0.82;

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
      this.adsrEnv.trigger();
      this.arEnv.trigger();
    }
  }

  noteOff(midi: number): void {
    const idx = this.noteStack.indexOf(midi);
    if (idx !== -1) this.noteStack.splice(idx, 1);
    if (this.noteStack.length > 0) {
      this.currentMidi = this.noteStack[this.noteStack.length - 1];
    } else {
      this.adsrEnv.release();
      this.arEnv.release();
    }
  }

  allNotesOff(): void {
    this.noteStack = [];
    this.adsrEnv.reset();
    this.arEnv.reset();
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
      case 'revision': this.revision = value as 'rev1_4012' | 'rev2_4072'; break;
      case 'vco1Coarse': this.vco1Coarse = Number(value); break;
      case 'vco1Fine': this.vco1Fine = Number(value); break;
      case 'vco1Wave': this.vco1Wave = Number(value); break;
      case 'vco1LfMode': this.vco1LfMode = Boolean(value); break;
      case 'vco2Coarse': this.vco2Coarse = Number(value); break;
      case 'vco2Fine': this.vco2Fine = Number(value); break;
      case 'vco2Wave': this.vco2Wave = Number(value); break;
      case 'vco2Pw': this.vco2Pw = Number(value); break;
      case 'vco2Sync': this.vco2Sync = Boolean(value); break;
      case 'vco2FmAmt': this.vco2FmAmt = Number(value); break;
      case 'vco3Coarse': this.vco3Coarse = Number(value); break;
      case 'vco3Fine': this.vco3Fine = Number(value); break;
      case 'vco3Wave': this.vco3Wave = Number(value); break;
      case 'vco3LfMode': this.vco3LfMode = Boolean(value); break;
      case 'noiseColor': this.noiseColor = String(value) as 'white' | 'pink'; break;
      case 'shRate': this.shRate = Number(value); break;
      case 'shSync': this.shSync = Boolean(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'shVcoMod': this.shVcoMod = Number(value); break;
      case 'shFilterMod': this.shFilterMod = Number(value); break;
      case 'vco1Level': this.vco1Level = Number(value); break;
      case 'vco2Level': this.vco2Level = Number(value); break;
      case 'vco3Level': this.vco3Level = Number(value); break;
      case 'ringModLevel': this.ringModLevel = Number(value); break;
      case 'noiseLevel': this.noiseLevel = Number(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'vcfAdsrAmt': this.vcfAdsrAmt = Number(value); break;
      case 'vcfVco2Fm': this.vcfVco2Fm = Number(value); break;
      case 'kbdTrack': this.kbdTrack = Number(value); break;
      case 'adsrAttack': this.adsrAttack = Number(value); break;
      case 'adsrDecay': this.adsrDecay = Number(value); break;
      case 'adsrSustain': this.adsrSustain = Number(value); break;
      case 'adsrRelease': this.adsrRelease = Number(value); break;
      case 'arAttack': this.arAttack = Number(value); break;
      case 'arRelease': this.arRelease = Number(value); break;
      case 'vcaSource': this.vcaSource = String(value) as 'adsr' | 'ar'; break;
      case 'portamento': this.portamento = Number(value); break;
      case 'springMix': this.springMix = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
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
  private springTailFrames = 0;

  hasActiveAudio(): boolean {
    return (
      this.adsrEnv.stage !== 'idle' ||
      this.arEnv.stage !== 'idle' ||
      this.springTailFrames > 0 ||
      this.resonance > 0.84
    );
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const env1 = computeCircuitEnvFactors(this.envImpact, 1.0, 0.9, -0.35, this.envTmp1);
    const env2 = computeCircuitEnvFactors(this.envImpact, 1.0, 0.9, 0.4, this.envTmp2);
    const env3 = computeCircuitEnvFactors(this.envImpact, 1.0, 0.9, -0.1, this.envTmp3);

    const portTime = 0.002 + Math.pow(this.portamento, 2.2) * 1.1;
    const portCoeff = 1 - Math.exp(-1 / (portTime * sampleRate));
    const shHz = this.shSync
      ? syncedRateHz(this.syncBpm, this.shRate)
      : 0.25 * Math.pow(80, clamp(this.shRate, 0, 1));
    const shDt = shHz / sampleRate;

    const w1 = WAVE_VCO1[clamp(Math.round(this.vco1Wave), 0, 2)];
    const w2 = WAVE_VCO2[clamp(Math.round(this.vco2Wave), 0, 3)];
    const w3 = WAVE_VCO3[clamp(Math.round(this.vco3Wave), 0, 2)];

    const srScale = sampleRate / 48000;
    const spLen1 = clamp(Math.round(1153 * srScale), 64, 4094);
    const spLen2 = clamp(Math.round(1531 * srScale), 64, 4094);
    const spLen3 = clamp(Math.round(1877 * srScale), 64, 4094);
    const spLpCoeff = 1 - Math.exp((-2 * Math.PI * 3600) / sampleRate);
    const effRes = clamp(this.resonance * env1.resMult, 0, 1);

    const tM = env1.envTimeMult;
    const adsrAtk = (0.002 + Math.pow(this.adsrAttack, 2.4) * 3.5) * tM;
    const adsrDec = (0.006 + Math.pow(this.adsrDecay, 2.4) * 5.0) * tM;
    const adsrRel = (0.006 + Math.pow(this.adsrRelease, 2.4) * 5.0) * tM;
    const arAtk = (0.002 + Math.pow(this.arAttack, 2.3) * 3.0) * tM;
    const arRel = (0.006 + Math.pow(this.arRelease, 2.3) * 4.5) * tM;
    const baseCutHz = 18 * Math.pow(900, clamp(this.cutoff, 0, 1)) * env1.cutoffMult;
    const d1 = 0.5 * env1.driftMult;
    const d2 = 0.55 * env2.driftMult;
    const d3 = 0.55 * env3.driftMult;
    const spActive = this.springMix > 0.005;
    let spPeak = 0;

    for (let i = 0; i < numSamples; i++) {
      this.glidedMidi += (this.currentMidi - this.glidedMidi) * portCoeff;

      const adsrVal = this.adsrEnv.process(sampleRate, adsrAtk, adsrDec, this.adsrSustain, adsrRel);
      const arVal = this.arEnv.process(sampleRate, arAtk, 0.02, 1.0, arRel, 'linear');

      const nSample = this.noiseColor === 'white' ? this.noise.nextWhite() : this.noise.nextPink();

      // VCO3 runs first (can act as LF clock for S&H or sub audio osc)
      const f3Midi = (this.vco3LfMode ? 36 : this.glidedMidi) + this.vco3Coarse + this.vco3Fine + env3.pitchOffsetSemis;
      const f3Hz = midiToHz(f3Midi) * (this.vco3LfMode ? 0.0625 : 1);
      const o3 = this.vco3.processSample(f3Hz, sampleRate, w3, 0.45, d3);

      // S&H clock (clocked by internal clock OR VCO3 wrap in LF mode)
      if (this.vco3LfMode) {
        if (this.vco3.phase < this.prevVco3Phase) {
          this.shValue = nSample;
        }
        this.prevVco3Phase = this.vco3.phase;
      } else {
        this.shPhase += shDt;
        if (this.shPhase >= 1) {
          this.shPhase -= 1;
          this.shValue = nSample;
        }
      }

      const globalPitchMod = this.shValue * (this.shVcoMod + this.modWheel * 0.4) * 7 + this.pitchBend * 5;

      // VCO1
      const f1Hz =
        midiToHz((this.vco1LfMode ? 36 : this.glidedMidi) + this.vco1Coarse + this.vco1Fine + globalPitchMod + env1.pitchOffsetSemis) *
        (this.vco1LfMode ? 0.0625 : 1);
      const o1 = this.vco1.processSample(f1Hz, sampleRate, w1, 0.35, d1);
      const vco1Wrapped = this.vco1.wrapped;

      // VCO2 (Subsample Sync from VCO1 + ADSR FM)
      const f2Hz = midiToHz(
        this.glidedMidi +
          this.vco2Coarse +
          this.vco2Fine +
          globalPitchMod +
          adsrVal * this.vco2FmAmt * 12 +
          env2.pitchOffsetSemis
      );
      const o2 = this.vco2.processSample(
        f2Hz,
        sampleRate,
        w2,
        this.vco2Pw,
        d2,
        this.vco2Sync && vco1Wrapped,
        this.vco1.phase,
        this.vco1.lastDt
      );

      // Diode Ring Modulator (VCO1 x VCO2)
      const ring = fastTanh(o1 * o2 * 1.4);

      const mix =
        o1 * this.vco1Level * 0.34 +
        o2 * this.vco2Level * 0.34 +
        o3 * this.vco3Level * 0.34 +
        ring * this.ringModLevel * 0.45 +
        nSample * this.noiseLevel * 0.32;

      const kbdOct = ((this.glidedMidi - 48) / 12) * this.kbdTrack;
      const cutHz =
        baseCutHz *
        fastExp2(
          kbdOct +
            adsrVal * this.vcfAdsrAmt * 5.2 +
            this.shValue * this.shFilterMod * 3.2 +
            o2 * this.vcfVco2Fm * 2.2
        );

      const filtered = this.filter.process(mix, cutHz, effRes, sampleRate, this.revision);
      const vcaGain = this.vcaSource === 'adsr' ? adsrVal : arVal;
      const dry = filtered * vcaGain;

      // Built-in Mechanical Spring Reverb Tank (characteristic metallic ARP twang!)
      let springWetL = 0;
      let springWetR = 0;
      if (spActive) {
        const tap1 = this.sp1[(this.spIdx1 - spLen1 + 4096) & 4095];
        const tap2 = this.sp2[(this.spIdx2 - spLen2 + 4096) & 4095];
        const tap3 = this.sp3[(this.spIdx3 - spLen3 + 4096) & 4095];
        const spSum = (tap1 + tap2 - tap3) * 0.33;
        this.spLp += (spSum - this.spLp) * spLpCoeff;

        this.sp1[this.spIdx1] = fastTanh(dry * 0.42 + this.spLp * 0.56);
        this.sp2[this.spIdx2] = fastTanh(dry * 0.38 - tap1 * 0.52);
        this.sp3[this.spIdx3] = fastTanh(dry * 0.34 + tap2 * 0.48);

        this.spIdx1 = (this.spIdx1 + 1) & 4095;
        this.spIdx2 = (this.spIdx2 + 1) & 4095;
        this.spIdx3 = (this.spIdx3 + 1) & 4095;
        // Decorrelated positive taps preserve stereo width without mono cancellation
        springWetL = this.spLp * 0.72 + tap1 * 0.28;
        springWetR = this.spLp * 0.72 + tap3 * 0.28;
        const asp = Math.abs(springWetL);
        if (asp > spPeak) spPeak = asp;
      }

      const outLVal = softLimit((dry * (1 - this.springMix * 0.3) + springWetL * this.springMix) * this.masterVol * 0.88);
      const outRVal = softLimit((dry * (1 - this.springMix * 0.3) + springWetR * this.springMix) * this.masterVol * 0.88);

      outL[i] += outLVal;
      outR[i] += outRVal;
    }

    if (spActive && spPeak > 1e-4) {
      this.springTailFrames = Math.round(sampleRate * 0.35);
    } else if (!spActive || this.springTailFrames <= 0) {
      this.springTailFrames = 0;
    } else {
      this.springTailFrames = Math.max(0, this.springTailFrames - numSamples);
    }
  }
}
