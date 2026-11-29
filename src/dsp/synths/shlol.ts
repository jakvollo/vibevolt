import { syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { Ir3109Filter } from '../common/filters.ts';
import { clamp, fastExp2, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, LfoOscillator, NoiseGenerator, bandlimitedPulse, type LfoShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

/**
 * SH LOL (1982).
 * CEM3340 VCO + Flip-Flop Phase-Locked Sub-oscillator (-1 / -2 oct / 25% pulse) + IR3109 24dB LPF + Arpeggiator/Step Sequencer.
 */
export class ShLolSynth implements SynthInstrument {
  private vco = new AnalogVco(101);
  private subCycle = 0;
  private lfo = new LfoOscillator();
  private noise = new NoiseGenerator(0x101101);
  private filter = new Ir3109Filter();
  private env = new AnalogEnvelope();
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };

  private noteStack: number[] = [];
  private currentMidi = 48;
  private glidedMidi = 48;
  private pitchBend = 0;
  private modWheel = 0;

  seqPlaying = false;
  arpMode: 'off' | 'up' | 'down' | 'updown' = 'off';
  bpm = 124;
  private stepSamples = 0;
  private stepIdx = 0;
  private seqGate = false;
  private gateEnv = 0;
  seqNotes: number[] = [36, 48, 36, 43, 48, 39, 43, 48, 36, 48, 46, 43, 39, 43, 41, 39];

  revision: 'stock_gray' | 'nova_mod' = 'stock_gray';
  range: '16' | '8' | '4' | '2' = '8';
  tune = 0;
  portamento = 0.04;
  lfoRate = 0.35;
  lfoSync = false;
  lfoShape: LfoShape = 'tri';
  vcoMod = 0.0;
  pwmAmt = 0.25;
  pwmSource: 'man' | 'lfo' | 'env' = 'lfo';

  sawLevel = 0.8;
  pulseLevel = 0.6;
  subLevel = 0.55;
  subMode: '1oct' | '2oct_sq' | '2oct_pulse' = '1oct';
  noiseLevel = 0.0;

  cutoff = 0.45;
  resonance = 0.4;
  envAmt = 0.65;
  modAmt = 0.1;
  kbdTrack = 0.6;

  vcaMode: 'env' | 'gate' = 'env';
  attack = 0.003;
  decay = 0.32;
  sustain = 0.45;
  release = 0.2;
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
    if (wasEmpty || this.arpMode === 'off') {
      this.env.trigger();
    }
  }

  noteOff(midi: number): void {
    const idx = this.noteStack.indexOf(midi);
    if (idx !== -1) this.noteStack.splice(idx, 1);
    if (this.noteStack.length > 0) {
      this.currentMidi = this.noteStack[this.noteStack.length - 1];
    } else if (!this.seqPlaying) {
      this.env.release();
    }
  }

  allNotesOff(): void {
    this.noteStack = [];
    this.env.reset();
    this.seqPlaying = false;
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
      case 'revision': this.revision = value as 'stock_gray' | 'nova_mod'; break;
      case 'range': this.range = String(value) as '16' | '8' | '4' | '2'; break;
      case 'tune': this.tune = Number(value); break;
      case 'portamento': this.portamento = Number(value); break;
      case 'lfoRate': this.lfoRate = Number(value); break;
      case 'lfoSync': this.lfoSync = Boolean(value); break;
      case 'lfoShape': this.lfoShape = String(value) as LfoShape; break;
      case 'vcoMod': this.vcoMod = Number(value); break;
      case 'pwmAmt': this.pwmAmt = Number(value); break;
      case 'pwmSource': this.pwmSource = String(value) as 'man' | 'lfo' | 'env'; break;
      case 'sawLevel': this.sawLevel = Number(value); break;
      case 'pulseLevel': this.pulseLevel = Number(value); break;
      case 'subLevel': this.subLevel = Number(value); break;
      case 'subMode': this.subMode = String(value) as '1oct' | '2oct_sq' | '2oct_pulse'; break;
      case 'noiseLevel': this.noiseLevel = Number(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'envAmt': this.envAmt = Number(value); break;
      case 'modAmt': this.modAmt = Number(value); break;
      case 'kbdTrack': this.kbdTrack = Number(value); break;
      case 'vcaMode': this.vcaMode = String(value) as 'env' | 'gate'; break;
      case 'attack': this.attack = Number(value); break;
      case 'decay': this.decay = Number(value); break;
      case 'sustain': this.sustain = Number(value); break;
      case 'release': this.release = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
      case 'arpMode': this.arpMode = String(value) as 'off' | 'up' | 'down' | 'updown'; break;
      case 'bpm': this.bpm = clamp(Number(value), 40, 240); break;
      case 'seqPlaying':
        this.seqPlaying = Boolean(value);
        if (this.seqPlaying) {
          this.stepIdx = 0;
          this.stepSamples = 0;
        } else {
          this.seqGate = false;
          this.env.release();
        }
        break;
    }
  }

  getCurrentStep(): number {
    return this.seqPlaying ? this.stepIdx & 15 : -1;
  }

  getClockPosition(sampleRate: number): { playing: boolean; step: number; frac: number } | null {
    if (!this.seqPlaying) return null;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    return {
      playing: true,
      step: (this.stepIdx - 1) & 15,
      frac: clamp(this.stepSamples / Math.max(1, base16th), 0, 1),
    };
  }

  alignClockPosition(step: number, frac: number, sampleRate: number): void {
    if (!this.seqPlaying) return;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    this.stepIdx = (step + 1) & 15;
    this.stepSamples = clamp(frac, 0, 1) * base16th;
  }

  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private arpSorted: number[] = [];

  hasActiveAudio(): boolean {
    return (
      this.seqPlaying ||
      this.noteStack.length > 0 ||
      this.env.stage !== 'idle' ||
      this.gateEnv > 1e-4 ||
      this.resonance > 0.84
    );
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const envF = computeCircuitEnvFactors(this.envImpact, 0.35, 0.7, -0.15, this.envTmp);
    const isNova = this.revision === 'nova_mod';
    const rangeMult = this.range === '16' ? 0.5 : this.range === '4' ? 2 : this.range === '2' ? 4 : 1;
    const portTime = 0.002 + Math.pow(this.portamento, 2.2) * 0.85;
    const portCoeff = 1 - Math.exp(-1 / (portTime * sampleRate));
    const lfoHz = this.lfoSync
      ? syncedRateHz(this.bpm, this.lfoRate)
      : 0.15 * Math.pow(120, clamp(this.lfoRate, 0, 1));
    const samplesPer16th = (sampleRate * 60) / (this.bpm * 4);
    const effRes = clamp(this.resonance * envF.resMult, 0, 1);

    const tM = envF.envTimeMult;
    const atkSec = (0.002 + Math.pow(this.attack, 2.4) * 3.5) * tM;
    const decSec = (0.005 + Math.pow(this.decay, 2.4) * 5.0) * tM;
    const relSec = (0.005 + Math.pow(this.release, 2.4) * 5.0) * tM;
    const baseCutHz = 25 * Math.pow(640, clamp(this.cutoff, 0, 1)) * envF.cutoffMult;
    const gateAlpha = clamp(1 / (0.0018 * sampleRate), 0.005, 0.25);
    const driftAmt = 0.1 * envF.driftMult;

    for (let i = 0; i < numSamples; i++) {
      if (this.seqPlaying || (this.arpMode !== 'off' && this.noteStack.length > 0)) {
        if (this.stepSamples <= 0) {
          if (this.seqPlaying) {
            this.currentMidi = this.seqNotes[this.stepIdx & 15];
            this.stepIdx = (this.stepIdx + 1) & 15;
            this.seqGate = true;
            this.env.trigger();
          } else if (this.arpMode !== 'off' && this.noteStack.length > 0) {
            this.arpSorted.length = this.noteStack.length;
            for (let k = 0; k < this.noteStack.length; k++) this.arpSorted[k] = this.noteStack[k];
            this.arpSorted.sort((a, b) => a - b);
            const len = this.arpSorted.length;
            let idx = 0;
            if (this.arpMode === 'up') idx = this.stepIdx % len;
            else if (this.arpMode === 'down') idx = len - 1 - (this.stepIdx % len);
            else {
              const cycle = Math.max(1, len * 2 - 2);
              const pos = this.stepIdx % cycle;
              idx = pos < len ? pos : cycle - pos;
            }
            this.currentMidi = this.arpSorted[idx];
            this.stepIdx++;
            this.seqGate = true;
            this.env.trigger();
          }
          this.stepSamples += samplesPer16th;
        }
        if (this.seqGate && this.stepSamples < samplesPer16th * 0.45) {
          this.seqGate = false;
          this.env.release();
        }
        this.stepSamples--;
      }

      this.glidedMidi += (this.currentMidi - this.glidedMidi) * portCoeff;
      const lfoVal = this.lfo.process(lfoHz, sampleRate, this.lfoShape);
      const envVal = this.env.process(sampleRate, atkSec, decSec, this.sustain, relSec);

      const pitchMod = lfoVal * (this.vcoMod + this.modWheel * 0.6) * 5 + this.pitchBend * 4 + this.tune * 2;
      const baseHz = midiToHz(this.glidedMidi + pitchMod + envF.pitchOffsetSemis) * rangeMult;

      let pw = 0.5;
      if (this.pwmSource === 'man') pw = 0.5 - this.pwmAmt * 0.44;
      else if (this.pwmSource === 'lfo') pw = 0.5 + lfoVal * this.pwmAmt * 0.44;
      else pw = 0.5 + (envVal * 2 - 1) * this.pwmAmt * 0.44;

      const saw = this.vco.processSample(baseHz, sampleRate, 'saw', pw, driftAmt);
      if (this.vco.wrapped) {
        this.subCycle = (this.subCycle + 1) & 3;
      }
      const p = this.vco.phase;
      const dt = this.vco.lastDt;
      const pulse = bandlimitedPulse(p, dt, pw);

      // CD4013 phase-locked flip-flop sub-oscillator
      let sub = 0;
      if (this.subMode === '1oct') {
        const subPhase = ((this.subCycle & 1) + p) * 0.5;
        sub = bandlimitedPulse(subPhase, dt * 0.5, 0.5);
      } else {
        const subPhase = (this.subCycle + p) * 0.25;
        const duty = this.subMode === '2oct_pulse' ? 0.25 : 0.5;
        sub = bandlimitedPulse(subPhase, dt * 0.25, duty);
      }

      const n = this.noise.nextWhite();

      const mix =
        saw * this.sawLevel * 0.36 +
        pulse * this.pulseLevel * 0.36 +
        sub * this.subLevel * 0.4 +
        n * this.noiseLevel * 0.32;

      const kbdOct = ((this.glidedMidi - 48) / 12) * this.kbdTrack;
      const fmAudioMod = isNova ? sub * 1.4 : 0;
      const cutHz = baseCutHz * fastExp2(kbdOct + envVal * this.envAmt * 5.4 + lfoVal * this.modAmt * 3.5 + fmAudioMod);

      const filtered = this.filter.process(mix, cutHz, effRes, sampleRate, 'shlol');
      const gateActive = (this.seqPlaying || this.arpMode !== 'off') ? this.seqGate : this.noteStack.length > 0;
      this.gateEnv += ((gateActive ? 1 : 0) - this.gateEnv) * gateAlpha;
      const vca = this.vcaMode === 'gate' ? this.gateEnv : envVal;
      const out = softLimit(filtered * vca * this.masterVol * 0.85);

      outL[i] += out;
      outR[i] += out;
    }
  }
}
