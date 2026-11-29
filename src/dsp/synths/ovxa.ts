import { syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { OvFilter } from '../common/filters.ts';
import { clamp, fastExp2, midiToHz, softLimit } from '../common/math.ts';
import { AnalogVco, LfoOscillator, NoiseGenerator, bandlimitedPulse, type LfoShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

interface ObVoice {
  active: boolean;
  midi: number;
  age: number;
  vco1: AnalogVco;
  vco2: AnalogVco;
  filter: OvFilter;
  fltEnv: AnalogEnvelope;
  ampEnv: AnalogEnvelope;
  pan: number;
  pitchOffset: number;
  cutoffOffset: number;
  prevOut2: number;
}

/**
 * OV-Xa / SVF (1980).
 * 8-voice polyphonic analog with selectable hardware filter revisions (OV-Xa 24dB, OV-Xa 12dB, SVF Discrete 12dB SVF).
 */
export class OvXaSynth implements SynthInstrument {
  private voices: ObVoice[] = Array.from({ length: 16 }, (_, idx) => ({
    active: false,
    midi: 60,
    age: 0,
    vco1: new AnalogVco(800 + idx * 19),
    vco2: new AnalogVco(900 + idx * 31),
    filter: new OvFilter(),
    fltEnv: new AnalogEnvelope(),
    ampEnv: new AnalogEnvelope(),
    pan: [-0.85, 0.85, -0.58, 0.58, -0.32, 0.32, -0.12, 0.12, -0.78, 0.78, -0.48, 0.48, -0.25, 0.25, -0.9, 0.9][idx],
    pitchOffset: ((idx % 8) - 3.5) * 0.015,
    cutoffOffset: [0.025, -0.02, 0.015, -0.028, 0.01, -0.015, 0.022, -0.018][idx % 8],
    prevOut2: 0,
  }));

  private lfo = new LfoOscillator();
  private noise = new NoiseGenerator(0x0b8a);
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private ageCounter = 0;
  private pitchBend = 0;
  private modWheel = 0;

  revision: 'ovxa_24' | 'ovxa_12' | 'svf_12' = 'ovxa_12';
  svfMorph = 0.0;
  svfBandpass = false;

  osc1Pitch = 0;
  osc1Saw = true;
  osc1Pulse = false;
  osc2Pitch = 0;
  osc2Detune = 0.12;
  osc2Saw = true;
  osc2Pulse = false;
  pw = 0.5;
  osc2Sync = false;
  xmod = 0.0;
  noiseLevel = 0.0;

  cutoff = 0.56;
  resonance = 0.28;
  fltEnvAmt = 0.58;
  kbdTrack = true;

  lfoRate = 0.35;
  lfoSync = false;
  syncBpm = 120;
  lfoShape: LfoShape = 'sine';
  lfoOscAmt = 0.0;
  lfoFltAmt = 0.0;
  lfoPwmAmt = 0.1;

  fltAttack = 0.012;
  fltDecay = 0.55;
  fltSustain = 0.42;
  fltRelease = 0.45;

  ampAttack = 0.015;
  ampDecay = 0.48;
  ampSustain = 0.78;
  ampRelease = 0.48;

  panSpread = 0.72;
  unison = false;
  unisonMode: 'mono' | 'poly' = 'mono';
  unisonDetune = 0.42;
  masterVol = 0.82;

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  private allocVoice(poolLimit: number, midi: number, forceNew: boolean): void {
    const pool = this.voices.slice(0, poolLimit);
    let target = forceNew ? undefined : pool.find((v) => v.active && v.midi === midi);
    if (!target) target = pool.find((v) => v.ampEnv.stage === 'idle');
    if (!target) target = pool.reduce((oldest, v) => (v.age < oldest.age ? v : oldest), pool[0]);
    target.active = true;
    target.midi = midi;
    target.age = ++this.ageCounter;
    target.fltEnv.trigger();
    target.ampEnv.trigger();
  }

  noteOn(midi: number, _velocity: number): void {
    if (this.unison && this.unisonMode === 'mono') {
      // Classic OV-Xa MONO UNISON: all 8 stereo voices stacked on one note
      for (let i = 0; i < 8; i++) {
        const v = this.voices[i];
        v.active = true;
        v.midi = midi;
        v.age = ++this.ageCounter;
        v.fltEnv.trigger();
        v.ampEnv.trigger();
      }
      for (let i = 8; i < 16; i++) {
        this.voices[i].active = false;
        this.voices[i].ampEnv.reset();
      }
      return;
    }

    if (this.unison && this.unisonMode === 'poly') {
      // POLY STACK: 2 wide stereo detuned voices per chord note across 16-voice pool
      for (const v of this.voices) {
        if (v.active && v.midi === midi) {
          v.active = false;
          v.fltEnv.release();
          v.ampEnv.release();
        }
      }
      this.allocVoice(16, midi, true);
      this.allocVoice(16, midi, true);
      return;
    }

    this.allocVoice(8, midi, false);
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
      case 'revision': this.revision = value as 'ovxa_24' | 'ovxa_12' | 'svf_12'; break;
      case 'svfMorph': this.svfMorph = Number(value); break;
      case 'svfBandpass': this.svfBandpass = Boolean(value); break;
      case 'osc1Pitch': this.osc1Pitch = Number(value); break;
      case 'osc1Saw': this.osc1Saw = Boolean(value); break;
      case 'osc1Pulse': this.osc1Pulse = Boolean(value); break;
      case 'osc2Pitch': this.osc2Pitch = Number(value); break;
      case 'osc2Detune': this.osc2Detune = Number(value); break;
      case 'osc2Saw': this.osc2Saw = Boolean(value); break;
      case 'osc2Pulse': this.osc2Pulse = Boolean(value); break;
      case 'pw': this.pw = Number(value); break;
      case 'osc2Sync': this.osc2Sync = Boolean(value); break;
      case 'xmod': this.xmod = Number(value); break;
      case 'noiseLevel': this.noiseLevel = Number(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'fltEnvAmt': this.fltEnvAmt = Number(value); break;
      case 'kbdTrack': this.kbdTrack = Boolean(value); break;
      case 'lfoRate': this.lfoRate = Number(value); break;
      case 'lfoSync': this.lfoSync = Boolean(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'lfoShape': this.lfoShape = String(value) as LfoShape; break;
      case 'lfoOscAmt': this.lfoOscAmt = Number(value); break;
      case 'lfoFltAmt': this.lfoFltAmt = Number(value); break;
      case 'lfoPwmAmt': this.lfoPwmAmt = Number(value); break;
      case 'fltAttack': this.fltAttack = Number(value); break;
      case 'fltDecay': this.fltDecay = Number(value); break;
      case 'fltSustain': this.fltSustain = Number(value); break;
      case 'fltRelease': this.fltRelease = Number(value); break;
      case 'ampAttack': this.ampAttack = Number(value); break;
      case 'ampDecay': this.ampDecay = Number(value); break;
      case 'ampSustain': this.ampSustain = Number(value); break;
      case 'ampRelease': this.ampRelease = Number(value); break;
      case 'panSpread': this.panSpread = Number(value); break;
      case 'unison': this.unison = Boolean(value); break;
      case 'unisonMode': this.unisonMode = String(value) === 'poly' ? 'poly' : 'mono'; break;
      case 'unisonDetune': this.unisonDetune = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
    }
  }

  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private panL = new Float64Array(16);
  private panR = new Float64Array(16);

  hasActiveAudio(): boolean {
    if (this.resonance > 0.84) return true;
    for (let i = 0; i < 16; i++) {
      if (this.voices[i].ampEnv.stage !== 'idle') return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const isSvf = this.revision === 'svf_12';
    const envF = computeCircuitEnvFactors(this.envImpact, isSvf ? 0.85 : 0.35, isSvf ? 0.9 : 0.55, 0.1, this.envTmp);
    const lfoHz = this.lfoSync
      ? syncedRateHz(this.syncBpm, this.lfoRate)
      : 0.06 * Math.pow(250, clamp(this.lfoRate, 0, 1));
    const baseCutHz = 24 * Math.pow(700, clamp(this.cutoff, 0, 1)) * envF.cutoffMult;
    const effRes = clamp(this.resonance * envF.resMult, 0, 1);

    const tM = envF.envTimeMult;
    const fAtk = (0.002 + Math.pow(this.fltAttack, 2.4) * 4.5) * tM;
    const fDec = (0.006 + Math.pow(this.fltDecay, 2.4) * 6.0) * tM;
    const fRel = (0.006 + Math.pow(this.fltRelease, 2.4) * 6.0) * tM;
    const aAtk = (0.002 + Math.pow(this.ampAttack, 2.4) * 4.0) * tM;
    const aDec = (0.006 + Math.pow(this.ampDecay, 2.4) * 6.0) * tM;
    const aRel = (0.006 + Math.pow(this.ampRelease, 2.4) * 6.0) * tM;
    const d1 = 0.45 * envF.driftMult;
    const d2 = 0.5 * envF.driftMult;
    const uni = this.unison;
    const uniMono = uni && this.unisonMode === 'mono';
    const norm = (uniMono ? 0.38 : uni ? 0.48 : 0.65) * this.masterVol;

    for (let vIdx = 0; vIdx < 16; vIdx++) {
      const panPos = this.voices[vIdx].pan * this.panSpread;
      const ang = ((panPos + 1) * Math.PI) * 0.25;
      this.panL[vIdx] = Math.cos(ang);
      this.panR[vIdx] = Math.sin(ang);
    }

    for (let i = 0; i < numSamples; i++) {
      const lfoVal = this.lfo.process(lfoHz, sampleRate, this.lfoShape);
      const nSample = this.noise.nextWhite();

      let sumL = 0;
      let sumR = 0;

      for (let vIdx = 0; vIdx < 16; vIdx++) {
        const v = this.voices[vIdx];
        if (v.ampEnv.stage === 'idle') continue;

        const fEnv = v.fltEnv.process(sampleRate, fAtk, fDec, this.fltSustain, fRel);
        const aEnv = v.ampEnv.process(sampleRate, aAtk, aDec, this.ampSustain, aRel);

        let unisonSpread = 0;
        if (uni) {
          if (uniMono) {
            unisonSpread = (vIdx - 3.5) * (0.03 + this.unisonDetune * 0.12);
          } else {
            unisonSpread =
              ((vIdx & 1) === 0 ? -1 : 1) * (0.025 + this.unisonDetune * 0.14) +
              (((vIdx >> 1) & 3) - 1.5) * 0.015 * this.unisonDetune;
          }
        }
        const pitchMod = lfoVal * (this.lfoOscAmt + this.modWheel * 0.45) * 3.0 + this.pitchBend * 4;
        const noteBase = v.midi + v.pitchOffset + envF.pitchOffsetSemis + unisonSpread + pitchMod;
        const effPw = clamp(this.pw + lfoVal * this.lfoPwmAmt * 0.35, 0.06, 0.94);

        const f1 = midiToHz(noteBase + this.osc1Pitch + v.prevOut2 * this.xmod * 14);
        const raw1 = v.vco1.processSample(f1, sampleRate, 'saw', effPw, d1);
        const w1 = v.vco1.wrapped;
        const p1 = v.vco1.phase;
        let out1 = 0;
        if (this.osc1Saw) out1 += raw1;
        if (this.osc1Pulse) out1 += bandlimitedPulse(p1, v.vco1.lastDt, effPw);

        const f2 = midiToHz(noteBase + this.osc2Pitch + this.osc2Detune * 1.5);
        const raw2 = v.vco2.processSample(
          f2,
          sampleRate,
          'saw',
          effPw,
          d2,
          this.osc2Sync && w1,
          p1,
          v.vco1.lastDt
        );
        const p2 = v.vco2.phase;
        let out2 = 0;
        if (this.osc2Saw) out2 += raw2;
        if (this.osc2Pulse) out2 += bandlimitedPulse(p2, v.vco2.lastDt, effPw);
        v.prevOut2 = out2;

        const voiceMix = out1 * 0.32 + out2 * 0.32 + nSample * this.noiseLevel * 0.25;

        const kbdOct = this.kbdTrack ? (v.midi - 48) / 12 : 0;
        const cutHz =
          baseCutHz *
          fastExp2(kbdOct + fEnv * this.fltEnvAmt * 5.2 + lfoVal * this.lfoFltAmt * 3.5 + v.cutoffOffset);

        const filtered = v.filter.process(
          voiceMix,
          cutHz,
          effRes,
          sampleRate,
          this.revision,
          this.svfMorph,
          this.svfBandpass
        );
        const amp = filtered * aEnv;
        sumL += amp * this.panL[vIdx];
        sumR += amp * this.panR[vIdx];
      }

      outL[i] += softLimit(sumL * norm);
      outR[i] += softLimit(sumR * norm);
    }
  }
}
