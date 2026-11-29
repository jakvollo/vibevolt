import { Mn3009BbdChorus } from '../common/bbd.ts';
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
import { LfoOscillator, NoiseGenerator, VunoDco } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

interface VunoVoice {
  active: boolean;
  midi: number;
  age: number;
  dco: VunoDco;
  filter: Ir3109Filter;
  env: AnalogEnvelope;
  hpfState: number;
  hp180State: number;
  lp105State: number;
  gateLevel: number;
}

/**
 * Vuno-106 / Vuno-60 (1984).
 * Crystal-locked DCO (zero VCO pitch drift even under temperature swings!) + IR3109 2x O/S VCF + MN3009 BBD Chorus.
 */
export class Vuno106Synth implements SynthInstrument {
  private voices: VunoVoice[] = Array.from({ length: 12 }, () => ({
    active: false,
    midi: 60,
    age: 0,
    dco: new VunoDco(),
    filter: new Ir3109Filter(),
    env: new AnalogEnvelope(),
    hpfState: 0,
    hp180State: 0,
    lp105State: 0,
    gateLevel: 0,
  }));

  private lfo = new LfoOscillator();
  private noise = new NoiseGenerator(0x106106);
  private chorus = new Mn3009BbdChorus(2048);
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private ageCounter = 0;
  private pitchBend = 0;
  private modWheel = 0;

  revision: 'vuno106' | 'vuno60' = 'vuno106';

  range: '16' | '8' | '4' = '8';
  lfoRate = 0.32;
  lfoSync = false;
  syncBpm = 120;
  lfoDelay = 0.12;
  lfoPitchAmt = 0.0;
  pwmAmt = 0.35;
  pwmMode: 'lfo' | 'man' | 'env' = 'lfo';
  pulseOn = true;
  sawOn = true;
  subLevel = 0.45;
  noiseLevel = 0.05;

  hpfMode = 1;
  cutoff = 0.56;
  resonance = 0.25;
  envPolarity: 1 | -1 = 1;
  envAmt = 0.52;
  lfoFilterAmt = 0.05;
  kbdTrack = 0.65;

  vcaMode: 'env' | 'gate' = 'env';
  vcaLevel = 0.85;
  attack = 0.01;
  decay = 0.42;
  sustain = 0.58;
  release = 0.36;

  chorusMode: 0 | 1 | 2 | 3 = 1;
  bbdNoise = true;
  unison = false;
  unisonMode: 'mono' | 'poly' = 'poly';
  unisonDetune = 0.35;

  private lfoDelayGain = 0;

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  private allocVoice(poolLimit: number, midi: number, forceNew: boolean): void {
    const pool = this.voices.slice(0, poolLimit);
    let target = forceNew ? undefined : pool.find((v) => v.active && v.midi === midi);
    if (!target) {
      target = pool.find((v) => v.env.stage === 'idle');
    }
    if (!target) {
      target = pool.reduce((oldest, v) => (v.age < oldest.age ? v : oldest), pool[0]);
    }
    target.active = true;
    target.midi = midi;
    target.age = ++this.ageCounter;
    target.env.trigger();
  }

  noteOn(midi: number, _velocity: number): void {
    const activeCountBefore = this.voices.filter((v) => v.active).length;
    if (this.unison && this.unisonMode === 'mono') {
      // MONO UNISON: 6 DCO voices stacked on 1 note
      for (let i = 0; i < 6; i++) {
        const v = this.voices[i];
        v.active = true;
        v.midi = midi;
        v.age = ++this.ageCounter;
        v.env.trigger();
      }
      for (let i = 6; i < 12; i++) {
        this.voices[i].active = false;
        this.voices[i].env.reset();
      }
    } else if (this.unison && this.unisonMode === 'poly') {
      // POLY STACK: 2 detuned DCO voices per chord note across 12-voice pool
      for (const v of this.voices) {
        if (v.active && v.midi === midi) {
          v.active = false;
          v.env.release();
        }
      }
      this.allocVoice(12, midi, true);
      this.allocVoice(12, midi, true);
    } else {
      this.allocVoice(6, midi, false);
    }

    if (activeCountBefore === 0) {
      this.lfoDelayGain = 0;
    }
  }

  noteOff(midi: number): void {
    for (const v of this.voices) {
      if (v.active && v.midi === midi) {
        v.active = false;
        v.env.release();
      }
    }
  }

  allNotesOff(): void {
    for (const v of this.voices) {
      v.active = false;
      v.env.reset();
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
      case 'revision': this.revision = value as 'vuno106' | 'vuno60'; break;
      case 'range': this.range = String(value) as '16' | '8' | '4'; break;
      case 'lfoRate': this.lfoRate = Number(value); break;
      case 'lfoSync': this.lfoSync = Boolean(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'lfoDelay': this.lfoDelay = Number(value); break;
      case 'lfoPitchAmt': this.lfoPitchAmt = Number(value); break;
      case 'pwmAmt': this.pwmAmt = Number(value); break;
      case 'pwmMode': this.pwmMode = String(value) as 'lfo' | 'man' | 'env'; break;
      case 'pulseOn': this.pulseOn = Boolean(value); break;
      case 'sawOn': this.sawOn = Boolean(value); break;
      case 'subLevel': this.subLevel = Number(value); break;
      case 'noiseLevel': this.noiseLevel = Number(value); break;
      case 'hpfMode': this.hpfMode = Number(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'envPolarity': this.envPolarity = Number(value) < 0 ? -1 : 1; break;
      case 'envAmt': this.envAmt = Number(value); break;
      case 'lfoFilterAmt': this.lfoFilterAmt = Number(value); break;
      case 'kbdTrack': this.kbdTrack = Number(value); break;
      case 'vcaMode': this.vcaMode = String(value) as 'env' | 'gate'; break;
      case 'vcaLevel': this.vcaLevel = Number(value); break;
      case 'attack': this.attack = Number(value); break;
      case 'decay': this.decay = Number(value); break;
      case 'sustain': this.sustain = Number(value); break;
      case 'release': this.release = Number(value); break;
      case 'chorusMode': this.chorusMode = clamp(Number(value), 0, 3) as 0 | 1 | 2 | 3; break;
      case 'bbdNoise': this.bbdNoise = Boolean(value); break;
      case 'unison': this.unison = Boolean(value); break;
      case 'unisonMode': this.unisonMode = String(value) === 'mono' ? 'mono' : 'poly'; break;
      case 'unisonDetune': this.unisonDetune = Number(value); break;
    }
  }

  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private chorusTailFrames = 0;

  hasActiveAudio(): boolean {
    if (this.resonance > 0.84 || this.chorusTailFrames > 0) return true;
    for (let i = 0; i < 12; i++) {
      const v = this.voices[i];
      if (v.env.stage !== 'idle' || v.gateLevel >= 0.0002) return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    // DCO master clock is crystal-locked (vcoSens = 0), while analog IR3109 OTA VCF & caps respond gently!
    const envF = computeCircuitEnvFactors(this.envImpact, 0.0, 0.7, 0, this.envTmp);
    const is106 = this.revision === 'vuno106';
    const rangeMult = this.range === '16' ? 0.5 : this.range === '4' ? 2 : 1;
    const lfoHz = this.lfoSync
      ? syncedRateHz(this.syncBpm, this.lfoRate)
      : 0.2 * Math.pow(80, clamp(this.lfoRate, 0, 1));
    const delaySec = 0.005 + Math.pow(this.lfoDelay, 2) * 2.5;
    const delayStep = 1 / (delaySec * sampleRate);

    const hpfHz =
      this.hpfMode === 1 && !is106
        ? 180
        : this.hpfMode === 2
          ? is106 ? 225 : 350
          : this.hpfMode === 3
            ? is106 ? 680 : 750
            : 12;
    const hpfCoeff = 1 - Math.exp((-2 * Math.PI * hpfHz) / sampleRate);
    const lp105Coeff = 1 - Math.exp((-2 * Math.PI * 105) / sampleRate);
    const gateAlpha = clamp(1 / (0.0016 * sampleRate), 0.005, 0.25);
    const baseCutHz = 24 * Math.pow(720, clamp(this.cutoff, 0, 1)) * envF.cutoffMult;
    const effRes = clamp(this.resonance * envF.resMult, 0, 1);

    const tM = envF.envTimeMult;
    const atkSec = (0.002 + Math.pow(this.attack, 2.5) * 3.5) * tM;
    const decSec = (0.005 + Math.pow(this.decay, 2.5) * 5.5) * tM;
    const relSec = (0.005 + Math.pow(this.release, 2.5) * 5.5) * tM;
    const uniBase = this.unisonMode === 'mono' ? (0.03 + this.unisonDetune * 0.14) : (0.025 + this.unisonDetune * 0.12);
    const norm = this.unison && this.unisonMode === 'mono' ? 0.36 : this.unison ? 0.46 : 0.58;
    let sumPeak = 0;

    for (let i = 0; i < numSamples; i++) {
      this.lfoDelayGain = clamp(this.lfoDelayGain + delayStep, 0, 1);
      const lfoVal = this.lfo.process(lfoHz, sampleRate, 'sine') * this.lfoDelayGain;
      const nSample = this.noise.nextWhite();

      let sum = 0;

      for (let vIdx = 0; vIdx < 12; vIdx++) {
        const v = this.voices[vIdx];
        v.gateLevel += ((v.active ? 1 : 0) - v.gateLevel) * gateAlpha;
        if (v.env.stage === 'idle' && v.gateLevel < 0.0002) continue;

        const env = v.env.process(sampleRate, atkSec, decSec, this.sustain, relSec);

        let unisonDetuneSemis = 0;
        if (this.unison) {
          unisonDetuneSemis =
            this.unisonMode === 'mono'
              ? (vIdx - 2.5) * uniBase
              : ((vIdx & 1) === 0 ? -1 : 1) * uniBase;
        }
        const pitchMod = lfoVal * (this.lfoPitchAmt + this.modWheel * 0.45) * 2.5 + this.pitchBend * 2;
        const freq = midiToHz(v.midi + pitchMod + unisonDetuneSemis) * rangeMult;

        let pw = 0.5;
        if (this.pwmMode === 'man') pw = 0.5 - this.pwmAmt * 0.44;
        else if (this.pwmMode === 'lfo') pw = 0.5 + lfoVal * this.pwmAmt * 0.42;
        else pw = 0.5 + env * this.pwmAmt * 0.42;

        v.dco.processSample(freq, sampleRate, pw);
        let raw = 0;
        if (this.sawOn) raw += v.dco.saw * 0.42;
        if (this.pulseOn) raw += v.dco.pulse * 0.42;
        raw += v.dco.sub * this.subLevel * 0.42;
        raw += nSample * this.noiseLevel * 0.32;

        v.hpfState += (raw - v.hpfState) * hpfCoeff;
        v.hp180State += (raw - v.hp180State) * hpfCoeff;
        v.lp105State += (raw - v.lp105State) * lp105Coeff;
        let hpOut = raw;
        if (this.hpfMode === 0 && is106) {
          hpOut = raw + v.lp105State * 0.48;
        } else if (this.hpfMode === 1 && !is106) {
          hpOut = raw - v.hp180State;
        } else if (this.hpfMode >= 2) {
          hpOut = raw - v.hpfState;
        }

        const kbdOct = ((v.midi - 48) / 12) * this.kbdTrack;
        const envOct = env * this.envAmt * 5.2 * this.envPolarity;
        const lfoOct = lfoVal * this.lfoFilterAmt * 3.5;
        const cutHz = baseCutHz * fastExp2(kbdOct + envOct + lfoOct);

        const vcfIn = is106 ? hpOut : hpOut * 1.12;
        const filtered = v.filter.process(vcfIn, cutHz, effRes, sampleRate, 'Vuno');
        const vca = this.vcaMode === 'gate' ? v.gateLevel : env;
        sum += filtered * vca;
      }

      const absSum = Math.abs(sum);
      if (absSum > sumPeak) sumPeak = absSum;
      const mono = softLimit(sum * norm * this.vcaLevel);
      this.chorus.processStereo(mono, sampleRate, this.chorusMode, this.bbdNoise);
      outL[i] += softLimit(this.chorus.outL * 0.85);
      outR[i] += softLimit(this.chorus.outR * 0.85);
    }

    if (this.chorusMode > 0 && sumPeak > 1e-4) {
      this.chorusTailFrames = Math.round(sampleRate * 0.04);
    } else if (this.chorusMode === 0) {
      this.chorusTailFrames = 0;
    } else {
      this.chorusTailFrames = Math.max(0, this.chorusTailFrames - numSamples);
    }
  }
}
