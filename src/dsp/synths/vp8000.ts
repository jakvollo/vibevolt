import { syncedDelaySec, syncedRateHz } from '../common/bpmSync.ts';
import { AnalogEnvelope } from '../common/envelopes.ts';
import { clamp, fastExp2, midiToHz, polyBlep, softLimit } from '../common/math.ts';
import { LfoOscillator, NoiseGenerator, bandlimitedPulse, type LfoShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

export type JpOsc1Wave = 'hypersaw' | 'tri_mod' | 'feedback' | 'saw' | 'pulse' | 'tri' | 'noise';
export type JpOsc2Wave = 'saw' | 'pulse' | 'tri' | 'noise';
export type JpFilterType = 'lpf' | 'bpf' | 'hpf';

// Adam Szabo's reverse-engineered VP-8000 Super Saw 7-oscillator frequency ratios
const HYPERSAW_OFFSETS = [
  -0.11002313,
  -0.06288439,
  -0.01952356,
  0.0,
  0.01991221,
  0.06216538,
  0.10745242,
] as const;

// 11th-order polynomial fit of the VP-8000 Detune curve (Szabo, 2010)
function evalDetuneCurve(x: number): number {
  const c = clamp(x, 0, 1);
  return clamp(
    10028.7312891634 * Math.pow(c, 11) -
      50818.8652045924 * Math.pow(c, 10) +
      111363.4808729368 * Math.pow(c, 9) -
      138150.6761080548 * Math.pow(c, 8) +
      106649.6679158292 * Math.pow(c, 7) -
      53046.9642751875 * Math.pow(c, 6) +
      17019.951858008 * Math.pow(c, 5) -
      3425.0836591318 * Math.pow(c, 4) +
      404.2703938388 * Math.pow(c, 3) -
      24.1878824391 * Math.pow(c, 2) +
      0.6717417634 * c +
      0.0030115596,
    0,
    1.05
  );
}

const DETUNE_LUT = Float64Array.from({ length: 129 }, (_, i) => evalDetuneCurve(i / 128));
function lookupDetuneCurve(x: number): number {
  const idx = clamp(x, 0, 1) * 128;
  const i0 = Math.floor(idx);
  const frac = idx - i0;
  const v0 = DETUNE_LUT[i0];
  const v1 = DETUNE_LUT[Math.min(128, i0 + 1)];
  return v0 + (v1 - v0) * frac;
}

class JpSvfFilter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private cSr = -1;
  private cFc = -1;
  private cg = 0;

  reset(): void {
    this.s1 = 0;
    this.s2 = 0;
    this.s3 = 0;
    this.s4 = 0;
  }

  process(
    input: number,
    cutoffHz: number,
    res: number,
    sampleRate: number,
    type: JpFilterType,
    slope24: boolean
  ): number {
    const fc = clamp(cutoffHz, 22, sampleRate * 0.44);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      this.cg = Math.tan((Math.PI * fc) / sampleRate);
    }
    const g = this.cg;
    const g2 = g * g;
    const r = clamp(res, 0, 1);
    const k = clamp(r * 3.85, 0, 3.85);
    const seed = input === 0 && this.s1 === 0 && this.s2 === 0 && r > 0.85 ? 1e-6 : 0;

    // 2-pole ZDF SVF core: in 24dB mode stagger Q (gentle stage 1, resonant stage 2) to avoid Q^2 screech
    const R1 = slope24 ? clamp(1 - r * 0.78, 0.22, 1.0) : clamp(1 - r * 1.01, -0.02, 1.0);
    const denom1 = 1 + 2 * R1 * g + g2;
    const hp1 = (input + seed - (2 * R1 + g) * this.s1 - this.s2) / denom1;
    const bp1 = Math.tanh((g * hp1 + this.s1) * 0.65) / 0.65;
    const lp1 = g * bp1 + this.s2;
    this.s1 = g * hp1 + bp1;
    this.s2 = g * bp1 + lp1;

    const stage1 = type === 'hpf' ? hp1 : type === 'bpf' ? bp1 : lp1;
    if (!slope24) {
      return Math.tanh(stage1 * (1 + k * 0.1));
    }

    // 24 dB/oct cascade (stage 2) supports crisp Vintage self-oscillation near max res
    const R2 = clamp(1 - r * 1.015, -0.025, 1.0);
    const denom2 = 1 + 2 * R2 * g + g2;
    const hp2 = (stage1 + seed - (2 * R2 + g) * this.s3 - this.s4) / denom2;
    const bp2 = Math.tanh((g * hp2 + this.s3) * 0.65) / 0.65;
    const lp2 = g * bp2 + this.s4;
    this.s3 = g * hp2 + bp2;
    this.s4 = g * bp2 + lp2;

    const out = type === 'hpf' ? hp2 : type === 'bpf' ? bp2 : lp2;
    return Math.tanh(out * (1 + k * 0.14));
  }
}

interface JpVoice {
  active: boolean;
  midi: number;
  glidedMidi: number;
  velocity: number;
  age: number;
  layerIndex: number; // for poly-stack unison
  // 7 HyperSaw phases + OSC1 core + OSC2
  ssPhases: Float64Array;
  osc1Phase: number;
  osc2Phase: number;
  fbLine: Float32Array;
  fbWrite: number;
  fbLp: number;
  ssHpState: number;
  filter: JpSvfFilter;
  fltEnv: AnalogEnvelope;
  ampEnv: AnalogEnvelope;
  pitchEnv: AnalogEnvelope;
  pan: number;
  detuneSeed: number;
  prevOut2: number;
}

/**
 * VP-8000 / VP-8080 Analog Modeling Synthesizer (1997).
 * - HyperSaw: Exact 7-oscillator Szabo ratios, 11th-order detune curve, center/side mix curve & HPF mud removal
 * - Feedback Oscillator: tunable short waveguide/comb limiter loop (guitar-like harmonic sustain)
 * - Triangle Mod wavefolder, Cross-Mod (OSC2 -> OSC1 FM), Ring Mod, Osc Sync
 * - Dual-slope 12/24 dB LPF/BPF/HPF + Dual ADSR + Pitch Env + Dual-mode Unison (MONO / POLY)
 * - Onboard Tone EQ, Stereo Chorus & Tempo/Free Delay
 */
export class Vp8000Synth implements SynthInstrument {
  private voices: JpVoice[] = Array.from({ length: 16 }, (_, idx) => {
    const ss = new Float64Array(7);
    for (let k = 0; k < 7; k++) ss[k] = ((idx * 0.37 + k * 0.19) % 1);
    return {
      active: false,
      midi: 60,
      glidedMidi: 60,
      velocity: 1,
      age: 0,
      layerIndex: 0,
      ssPhases: ss,
      osc1Phase: (idx * 0.13) % 1,
      osc2Phase: (idx * 0.29) % 1,
      fbLine: new Float32Array(4096),
      fbWrite: 0,
      fbLp: 0,
      ssHpState: 0,
      filter: new JpSvfFilter(),
      fltEnv: new AnalogEnvelope(),
      ampEnv: new AnalogEnvelope(),
      pitchEnv: new AnalogEnvelope(),
      pan: ((idx % 2 === 0 ? -1 : 1) * (0.25 + (idx % 4) * 0.2)),
      detuneSeed: (idx - 7.5) * 0.012,
      prevOut2: 0,
    };
  });

  private lfo1 = new LfoOscillator();
  private lfo2 = new LfoOscillator();
  private noise = new NoiseGenerator(0x800080);
  private ageCounter = 0;
  private lastTriggeredMidi = 60;
  private pitchBend = 0;
  private modWheel = 0;
  private delayTailFrames = 0;
  private readonly panL = Float64Array.from({ length: 16 }, (_, idx) => {
    const pan = (idx % 2 === 0 ? -1 : 1) * (0.25 + (idx % 4) * 0.2);
    return Math.cos(((pan + 1) * Math.PI) * 0.25);
  });
  private readonly panR = Float64Array.from({ length: 16 }, (_, idx) => {
    const pan = (idx % 2 === 0 ? -1 : 1) * (0.25 + (idx % 4) * 0.2);
    return Math.sin(((pan + 1) * Math.PI) * 0.25);
  });

  // Stereo Chorus & Delay FX lines internal to VP-8000 voice path
  private chorusBuf = new Float32Array(4096);
  private chorusWrite = 0;
  private chorusLfoPhase = 0;
  private delayBufL = new Float32Array(262144);
  private delayBufR = new Float32Array(262144);
  private delayWrite = 0;
  private delayLpL = 0;
  private delayLpR = 0;
  private bassLpL = 0;
  private bassLpR = 0;
  private trebLpL = 0;
  private trebLpR = 0;

  revision: 'vp8000_1997' | 'vp8080_1998' = 'vp8000_1997';

  // Oscillator Common
  oscBalance = 0.22; // 0 = 100% OSC1, 1 = 100% OSC2
  xmod = 0.0;
  pitchEnvDepth = 0.0;
  pitchEnvDecay = 0.18;

  // OSC 1 (HyperSaw / Feedback / Tri-Mod / Wave)
  osc1Wave: JpOsc1Wave = 'hypersaw';
  osc1Ctrl1 = 0.56; // HyperSaw Detune / Tri-Mod Warp / Feedback Amt
  osc1Ctrl2 = 0.68; // HyperSaw Mix / Pulse Width / Feedback Harmonic

  // OSC 2
  osc2Wave: JpOsc2Wave = 'saw';
  osc2Range = 0; // -24..+24 semitones
  osc2Fine = 0.08; // -1..+1
  osc2Pw = 0.5;
  osc2Sync = false;
  ringMod = false;

  // Filter
  filterType: JpFilterType = 'lpf';
  slope24 = true;
  cutoff = 0.64;
  resonance = 0.22;
  keyFollow = 0.55;
  fltEnvAmt = 0.45;
  fltLfoAmt = 0.0;

  // Envelopes
  fltAttack = 0.008;
  fltDecay = 0.44;
  fltSustain = 0.36;
  fltRelease = 0.35;

  ampAttack = 0.006;
  ampDecay = 0.38;
  ampSustain = 0.78;
  ampRelease = 0.42;

  // LFO
  syncBpm = 120;
  lfo1Rate = 0.34;
  lfo1Sync = false;
  lfo1Shape: LfoShape = 'tri';
  lfo1PitchAmt = 0.0;
  lfo2Rate = 0.24;
  lfo2Sync = false;
  lfo2CtrlAmt = 0.0;

  // Performance / Unison / FX
  unison = false;
  unisonMode: 'mono' | 'poly' = 'poly';
  unisonDetune = 0.38;
  portamento = 0.0;
  toneBass = 0.54;
  toneTreble = 0.56;
  chorusMix = 0.28;
  delayTime = 0.34;
  delaySync = false;
  delayFeedback = 0.32;
  delayMix = 0.18;
  masterVol = 0.84;

  private allocateVoice(midi: number, velocity: number, layerIndex: number, pan: number, detuneSeed: number): void {
    const useGlide = this.portamento > 0.005;
    let target = this.voices.find((v) => v.ampEnv.stage === 'idle');
    if (!target) {
      target = this.voices.reduce((oldest, v) => (v.age < oldest.age ? v : oldest), this.voices[0]);
    }
    if (!useGlide) target.glidedMidi = midi;
    else if (target.ampEnv.stage === 'idle') target.glidedMidi = this.lastTriggeredMidi;

    target.active = true;
    target.midi = midi;
    target.velocity = clamp(velocity, 0.15, 1.2);
    target.age = ++this.ageCounter;
    target.layerIndex = layerIndex;
    target.pan = pan;
    target.detuneSeed = detuneSeed;
    target.fbLine.fill(0);
    target.fltEnv.trigger();
    target.ampEnv.trigger();
    target.pitchEnv.trigger();
  }

  noteOn(midi: number, velocity: number): void {
    // Release any previous active voices for same MIDI key cleanly
    for (const v of this.voices) {
      if (v.active && v.midi === midi) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
        v.pitchEnv.release();
      }
    }

    if (this.unison && this.unisonMode === 'mono') {
      // Classic hardware MONO UNISON: stack 6 stereo-spread voices on one note
      const pans = [-0.85, 0.85, -0.45, 0.45, -0.15, 0.15];
      const detunes = [-1.0, 1.0, -0.58, 0.58, -0.22, 0.22];
      // Retrigger cleanly across 6 dedicated voices
      this.allNotesOff();
      for (let i = 0; i < 6; i++) {
        this.allocateVoice(midi, velocity, i, pans[i], detunes[i]);
      }
      this.lastTriggeredMidi = midi;
      return;
    }

    if (this.unison && this.unisonMode === 'poly') {
      // Modern POLY STACK: 2 wide stereo voices per chord key (8-note poly)
      this.allocateVoice(midi, velocity, 0, -0.68, -0.65);
      this.allocateVoice(midi, velocity, 1, 0.68, 0.65);
      this.lastTriggeredMidi = midi;
      return;
    }

    // Standard 1 voice per key (up to 16 voices)
    this.allocateVoice(midi, velocity, 0, 0, 0);
    this.lastTriggeredMidi = midi;
  }

  noteOff(midi: number): void {
    for (const v of this.voices) {
      if (v.active && v.midi === midi) {
        v.active = false;
        v.fltEnv.release();
        v.ampEnv.release();
        v.pitchEnv.release();
      }
    }
  }

  allNotesOff(): void {
    for (const v of this.voices) {
      v.active = false;
      v.fltEnv.reset();
      v.ampEnv.reset();
      v.pitchEnv.reset();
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
      case 'revision': this.revision = value as 'vp8000_1997' | 'vp8080_1998'; break;
      case 'oscBalance': this.oscBalance = Number(value); break;
      case 'xmod': this.xmod = Number(value); break;
      case 'pitchEnvDepth': this.pitchEnvDepth = Number(value); break;
      case 'pitchEnvDecay': this.pitchEnvDecay = Number(value); break;
      case 'osc1Wave': this.osc1Wave = String(value) as JpOsc1Wave; break;
      case 'osc1Ctrl1': this.osc1Ctrl1 = Number(value); break;
      case 'osc1Ctrl2': this.osc1Ctrl2 = Number(value); break;
      case 'osc2Wave': this.osc2Wave = String(value) as JpOsc2Wave; break;
      case 'osc2Range': this.osc2Range = Number(value); break;
      case 'osc2Fine': this.osc2Fine = Number(value); break;
      case 'osc2Pw': this.osc2Pw = Number(value); break;
      case 'osc2Sync': this.osc2Sync = Boolean(value); break;
      case 'ringMod': this.ringMod = Boolean(value); break;
      case 'filterType': this.filterType = String(value) as JpFilterType; break;
      case 'slope24': this.slope24 = Boolean(value); break;
      case 'cutoff': this.cutoff = Number(value); break;
      case 'resonance': this.resonance = Number(value); break;
      case 'keyFollow': this.keyFollow = Number(value); break;
      case 'fltEnvAmt': this.fltEnvAmt = Number(value); break;
      case 'fltLfoAmt': this.fltLfoAmt = Number(value); break;
      case 'fltAttack': this.fltAttack = Number(value); break;
      case 'fltDecay': this.fltDecay = Number(value); break;
      case 'fltSustain': this.fltSustain = Number(value); break;
      case 'fltRelease': this.fltRelease = Number(value); break;
      case 'ampAttack': this.ampAttack = Number(value); break;
      case 'ampDecay': this.ampDecay = Number(value); break;
      case 'ampSustain': this.ampSustain = Number(value); break;
      case 'ampRelease': this.ampRelease = Number(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'lfo1Rate': this.lfo1Rate = Number(value); break;
      case 'lfo1Sync': this.lfo1Sync = Boolean(value); break;
      case 'lfo1Shape': this.lfo1Shape = String(value) as LfoShape; break;
      case 'lfo1PitchAmt': this.lfo1PitchAmt = Number(value); break;
      case 'lfo2Rate': this.lfo2Rate = Number(value); break;
      case 'lfo2Sync': this.lfo2Sync = Boolean(value); break;
      case 'lfo2CtrlAmt': this.lfo2CtrlAmt = Number(value); break;
      case 'unison': this.unison = Boolean(value); break;
      case 'unisonMode': this.unisonMode = String(value) === 'mono' ? 'mono' : 'poly'; break;
      case 'unisonDetune': this.unisonDetune = Number(value); break;
      case 'portamento': this.portamento = Number(value); break;
      case 'toneBass': this.toneBass = Number(value); break;
      case 'toneTreble': this.toneTreble = Number(value); break;
      case 'chorusMix': this.chorusMix = Number(value); break;
      case 'delayTime': this.delayTime = Number(value); break;
      case 'delaySync': this.delaySync = Boolean(value); break;
      case 'delayFeedback': this.delayFeedback = Number(value); break;
      case 'delayMix': this.delayMix = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
    }
  }

  hasActiveAudio(): boolean {
    if (this.resonance > 0.86 || this.delayTailFrames > 0) return true;
    for (let i = 0; i < this.voices.length; i++) {
      if (this.voices[i].ampEnv.stage !== 'idle') return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const is8080 = this.revision === 'vp8080_1998';
    let anyVoiceActive = this.resonance > 0.86;
    if (!anyVoiceActive) {
      for (let vIdx = 0; vIdx < this.voices.length; vIdx++) {
        if (this.voices[vIdx].ampEnv.stage !== 'idle') {
          anyVoiceActive = true;
          break;
        }
      }
    }
    if (!anyVoiceActive && this.delayTailFrames <= 0) {
      return;
    }
    if (anyVoiceActive) {
      this.delayTailFrames =
        this.delayMix > 0.005
          ? Math.floor(sampleRate * (0.75 + clamp(this.delayFeedback, 0, 0.99) * 3.0))
          : this.chorusMix > 0.005
            ? 4096
            : 0;
    } else {
      this.delayTailFrames = Math.max(0, this.delayTailFrames - numSamples);
    }

    const lfo1Hz = this.lfo1Sync
      ? syncedRateHz(this.syncBpm, this.lfo1Rate)
      : 0.15 * Math.pow(90, clamp(this.lfo1Rate, 0, 1));
    const lfo2Hz = this.lfo2Sync
      ? syncedRateHz(this.syncBpm, this.lfo2Rate)
      : 0.12 * Math.pow(70, clamp(this.lfo2Rate, 0, 1));
    const baseCutHz = 28 * Math.pow(680, clamp(this.cutoff, 0, 1));
    const effRes = clamp(this.resonance, 0, 1);

    const fAtk = 0.002 + Math.pow(this.fltAttack, 2.3) * 4.2;
    const fDec = 0.006 + Math.pow(this.fltDecay, 2.3) * 5.8;
    const fRel = 0.006 + Math.pow(this.fltRelease, 2.3) * 5.8;
    const aAtk = 0.002 + Math.pow(this.ampAttack, 2.3) * 3.8;
    const aDec = 0.006 + Math.pow(this.ampDecay, 2.3) * 5.6;
    const aRel = 0.006 + Math.pow(this.ampRelease, 2.3) * 5.8;
    const pDec = 0.008 + Math.pow(this.pitchEnvDecay, 2.2) * 2.4;

    const lfo1PitchDepth = (this.lfo1PitchAmt + this.modWheel * 0.4) * 2.5;
    const fltLfoDepth = (this.fltLfoAmt + this.modWheel * 0.25) * 3.2;
    const lfo2CtrlDepth = this.lfo2CtrlAmt * 0.4;
    const pitchBendSemi = this.pitchBend * 4;
    const osc2Semi = this.osc2Range + this.osc2Fine * 0.5;
    const osc2PwClampedBase = this.osc2Pw;
    const osc2LfoPwAmt = this.lfo2CtrlAmt * 0.35;
    const hasPitchModGlobal = lfo1PitchDepth !== 0 || this.pitchEnvDepth !== 0 || pitchBendSemi !== 0 || this.unison;

    const glideTime = this.portamento > 0.005 ? 0.004 + Math.pow(this.portamento, 2.1) * 1.1 : 0.0004;
    const glideCoeff = 1 - Math.exp(-1 / (glideTime * sampleRate));

    const mixBal = clamp(this.oscBalance, 0, 1);
    const gOsc1 = Math.cos(mixBal * Math.PI * 0.5);
    const gOsc2 = Math.sin(mixBal * Math.PI * 0.5);

    const bassCoeff = 1 - Math.exp((-2 * Math.PI * 160) / sampleRate);
    const trebCoeff = 1 - Math.exp((-2 * Math.PI * 3600) / sampleRate);
    const bassAmt = (this.toneBass - 0.5) * 1.4;
    const trebAmt = (this.toneTreble - 0.5) * 1.4;
    const useTone = Math.abs(bassAmt) > 0.005 || Math.abs(trebAmt) > 0.005;

    const delayBufLen = this.delayBufL.length;
    const chorusBufLen = this.chorusBuf.length;
    const delaySec = this.delaySync
      ? syncedDelaySec(this.syncBpm, this.delayTime, (delayBufLen - 4) / sampleRate)
      : clamp(0.03 + this.delayTime * 0.65, 0.02, 0.9);
    const delaySamples = clamp(
      Math.floor(delaySec * sampleRate),
      1,
      delayBufLen - 2
    );
    const delayLpCoeff = 1 - Math.exp((-2 * Math.PI * (is8080 ? 7200 : 5400)) / sampleRate);
    const cMix = clamp(this.chorusMix, 0, 1);
    const useChorus = cMix > 0.005;
    const dMix = clamp(this.delayMix, 0, 1);
    const useDelay = dMix > 0.005;
    const fb = clamp(this.delayFeedback * 0.85, 0, 0.88);
    const masterGain = 0.82 * this.masterVol;
    const chorusLfoInc = 0.65 / sampleRate;
    const ssRateScale = (2 * Math.PI * 0.85) / sampleRate;
    const srMax45 = sampleRate * 0.45;
    const ssActiveDetuneConst = lookupDetuneCurve(this.osc1Ctrl1);
    const ssCenterConst = -0.55366 * this.osc1Ctrl2 + 0.99785;
    const ssSideConst = clamp(-0.73764 * this.osc1Ctrl2 * this.osc1Ctrl2 + 1.2841 * this.osc1Ctrl2 + 0.044372, 0, 0.9) * 0.78;
    const useLfo2Ctrl = lfo2CtrlDepth !== 0;

    for (let i = 0; i < numSamples; i++) {
      const l1 = anyVoiceActive ? this.lfo1.process(lfo1Hz, sampleRate, this.lfo1Shape) : 0;
      const l2 = anyVoiceActive && (useLfo2Ctrl || osc2LfoPwAmt !== 0) ? this.lfo2.process(lfo2Hz, sampleRate, 'sine') : 0;
      const nWhite = anyVoiceActive ? this.noise.nextWhite() : 0;

      let sumL = 0;
      let sumR = 0;

      if (anyVoiceActive) {
        for (let vIdx = 0; vIdx < this.voices.length; vIdx++) {
          const v = this.voices[vIdx];
          if (v.ampEnv.stage === 'idle') continue;

          v.glidedMidi += (v.midi - v.glidedMidi) * glideCoeff;

          const fEnv = v.fltEnv.process(sampleRate, fAtk, fDec, this.fltSustain, fRel);
          const aEnv = v.ampEnv.process(sampleRate, aAtk, aDec, this.ampSustain, aRel);
          const pEnv = this.pitchEnvDepth !== 0 ? v.pitchEnv.process(sampleRate, 0.001, pDec, 0, 0.04) : 0;

          let pitchMod = pitchBendSemi + l1 * lfo1PitchDepth + pEnv * this.pitchEnvDepth * 24;
          if (this.unison) {
            pitchMod += v.detuneSeed * (0.04 + this.unisonDetune * 0.34);
          }

          const noteVal = v.glidedMidi + (hasPitchModGlobal ? pitchMod : 0);
          const f1Base = midiToHz(noteVal);
          const f2Base = midiToHz(noteVal + osc2Semi);

          // OSC 1 first (Master for Sync OSC1->OSC2, receives X-Mod from OSC 2 prevOut2)
          const ctrl1Mod = useLfo2Ctrl ? clamp(this.osc1Ctrl1 + l2 * lfo2CtrlDepth, 0, 1) : this.osc1Ctrl1;
          const ctrl2Mod = useLfo2Ctrl ? clamp(this.osc1Ctrl2 + l2 * lfo2CtrlDepth, 0, 1) : this.osc1Ctrl2;
          const f1 = this.xmod !== 0
            ? clamp(f1Base * fastExp2(v.prevOut2 * this.xmod * 2.8), 16, srMax45)
            : clamp(f1Base, 16, srMax45);

          let out1 = 0;
          let wrapped1 = false;
          let masterPhase1 = 0;
          let masterDt1 = 0;

          if (this.osc1Wave === 'hypersaw') {
            let sSum = 0;
            const activeDetune = useLfo2Ctrl ? lookupDetuneCurve(ctrl1Mod) : ssActiveDetuneConst;
            const centerGainDyn = useLfo2Ctrl ? -0.55366 * ctrl2Mod + 0.99785 : ssCenterConst;
            const sideGainDyn = useLfo2Ctrl
              ? clamp(-0.73764 * ctrl2Mod * ctrl2Mod + 1.2841 * ctrl2Mod + 0.044372, 0, 0.9) * 0.78
              : ssSideConst;
            const invSrF1 = f1 / sampleRate;
            for (let k = 0; k < 7; k++) {
              const dtK = clamp(invSrF1 * (1 + HYPERSAW_OFFSETS[k] * activeDetune), 0, 0.44);
              let ph = v.ssPhases[k] + dtK;
              if (ph >= 1) {
                ph -= 1;
                if (k === 3) {
                  wrapped1 = true;
                  masterPhase1 = ph;
                  masterDt1 = dtK;
                }
              }
              v.ssPhases[k] = ph;
              const sawK = 2 * ph - 1 - polyBlep(ph, dtK);
              sSum += sawK * (k === 3 ? centerGainDyn : sideGainDyn);
            }
            const ssHpCoeff = clamp(f1Base * ssRateScale, 0.001, 0.45);
            v.ssHpState += (sSum - v.ssHpState) * ssHpCoeff;
            out1 = (sSum - v.ssHpState * 0.88) * 0.68;
          } else {
            const dt1 = clamp(f1 / sampleRate, 0, 0.45);
            v.osc1Phase += dt1;
            if (v.osc1Phase >= 1) {
              v.osc1Phase -= 1;
              wrapped1 = true;
            }
            masterPhase1 = v.osc1Phase;
            masterDt1 = dt1;
            const p1 = v.osc1Phase;
            switch (this.osc1Wave) {
              case 'tri_mod': {
                const triRaw = 1 - 4 * Math.abs(Math.round(p1 - 0.25) - (p1 - 0.25));
                const fold = 1 + ctrl1Mod * 3.6;
                out1 = Math.sin(triRaw * fold * Math.PI * 0.5) * (1 - ctrl2Mod * 0.25) + triRaw * ctrl2Mod * 0.3;
                break;
              }
              case 'feedback': {
                const exciter = Math.tanh((2 * p1 - 1 - polyBlep(p1, dt1)) * (1 + ctrl2Mod * 1.8));
                const delayLen = clamp(sampleRate / f1, 8, v.fbLine.length - 3);
                const dInt = Math.floor(delayLen);
                const dFrac = delayLen - dInt;
                const fbLen = v.fbLine.length;
                const i0 = (v.fbWrite - dInt + fbLen) % fbLen;
                const i1 = (v.fbWrite - dInt - 1 + fbLen) % fbLen;
                const delayed = v.fbLine[i0] + (v.fbLine[i1] - v.fbLine[i0]) * dFrac;
                v.fbLp += (delayed - v.fbLp) * (0.25 + ctrl2Mod * 0.65);
                const fbGain = 0.72 + ctrl1Mod * 0.275;
                const sig = Math.tanh(exciter * 0.55 + v.fbLp * fbGain);
                v.fbLine[v.fbWrite] = sig;
                v.fbWrite = (v.fbWrite + 1) % fbLen;
                out1 = sig * 1.15;
                break;
              }
              case 'saw':
                out1 = 2 * p1 - 1 - polyBlep(p1, dt1);
                break;
              case 'pulse':
                out1 = bandlimitedPulse(p1, dt1, clamp(0.08 + ctrl1Mod * 0.84, 0.06, 0.94));
                break;
              case 'tri':
                out1 = 1 - 4 * Math.abs(Math.round(p1 - 0.25) - (p1 - 0.25));
                break;
              case 'noise':
                out1 = nWhite;
                break;
            }
          }

          // OSC 2 (Slave when osc2Sync is active: OSC1 -> OSC2 subsample sync)
          const dt2 = clamp(f2Base / sampleRate, 0, 0.45);
          if (this.osc2Sync && wrapped1) {
            const after = masterDt1 > 1e-7 ? clamp(masterPhase1 / masterDt1, 0, 1) : 0;
            v.osc2Phase = after * dt2;
          } else {
            v.osc2Phase += dt2;
            if (v.osc2Phase >= 1) v.osc2Phase -= 1;
          }
          const p2 = v.osc2Phase;
          let out2 = 0;
          switch (this.osc2Wave) {
            case 'saw':
              out2 = 2 * p2 - 1 - polyBlep(p2, dt2);
              break;
            case 'pulse':
              out2 = bandlimitedPulse(p2, dt2, clamp(osc2PwClampedBase + l2 * osc2LfoPwAmt, 0.06, 0.94));
              break;
            case 'tri':
              out2 = 1 - 4 * Math.abs(Math.round(p2 - 0.25) - (p2 - 0.25));
              break;
            case 'noise':
              out2 = nWhite;
              break;
          }
          v.prevOut2 = out2;

          let oscMix = out1 * gOsc1 + out2 * gOsc2;
          if (this.ringMod) {
            oscMix = oscMix * 0.5 + out1 * out2 * 0.9;
          }

          const kbdOct = ((v.glidedMidi - 48) / 12) * this.keyFollow;
          const envOct = fEnv * this.fltEnvAmt * 6.0;
          const lfoOct = l1 * fltLfoDepth;
          const cutHz = baseCutHz * fastExp2(kbdOct + envOct + lfoOct);

          const filtered = v.filter.process(
            oscMix * 0.42,
            cutHz,
            effRes,
            sampleRate,
            this.filterType,
            this.slope24
          );
          const vGain = filtered * aEnv * (0.65 + v.velocity * 0.35);

          sumL += vGain * this.panL[vIdx];
          sumR += vGain * this.panR[vIdx];
        }

        // VP-8000 internal 1997 slight 16-bit DAC quantization character on rev1
        if (!is8080) {
          sumL = Math.round(sumL * 8192) / 8192;
          sumR = Math.round(sumR * 8192) / 8192;
        }
      }

      let tL = sumL;
      let tR = sumR;
      if (useTone) {
        this.bassLpL += (sumL - this.bassLpL) * bassCoeff;
        this.bassLpR += (sumR - this.bassLpR) * bassCoeff;
        this.trebLpL += (sumL - this.trebLpL) * trebCoeff;
        this.trebLpR += (sumR - this.trebLpR) * trebCoeff;
        tL = sumL + this.bassLpL * bassAmt + (sumL - this.trebLpL) * trebAmt;
        tR = sumR + this.bassLpR * bassAmt + (sumR - this.trebLpR) * trebAmt;
      }

      if (useChorus) {
        const monoIn = 0.5 * (tL + tR);
        this.chorusBuf[this.chorusWrite] = monoIn;
        this.chorusLfoPhase += chorusLfoInc;
        if (this.chorusLfoPhase >= 1) this.chorusLfoPhase -= 1;
        const mod = Math.sin(this.chorusLfoPhase * Math.PI * 2);
        const d1 = (0.008 + mod * 0.0032) * sampleRate;
        const d2 = (0.009 - mod * 0.0032) * sampleRate;
        const d1i = Math.floor(d1);
        const d2i = Math.floor(d2);
        const cL0 = this.chorusBuf[(this.chorusWrite - d1i + chorusBufLen) % chorusBufLen];
        const cL1 = this.chorusBuf[(this.chorusWrite - d1i - 1 + chorusBufLen) % chorusBufLen];
        const cR0 = this.chorusBuf[(this.chorusWrite - d2i + chorusBufLen) % chorusBufLen];
        const cR1 = this.chorusBuf[(this.chorusWrite - d2i - 1 + chorusBufLen) % chorusBufLen];
        const cWetL = cL0 + (cL1 - cL0) * (d1 - d1i);
        const cWetR = cR0 + (cR1 - cR0) * (d2 - d2i);
        this.chorusWrite = (this.chorusWrite + 1) % chorusBufLen;
        tL = tL * (1 - cMix * 0.35) + cWetL * cMix * 0.65;
        tR = tR * (1 - cMix * 0.35) + cWetR * cMix * 0.65;
      }

      if (useDelay) {
        const dRead = (this.delayWrite - delaySamples + delayBufLen) % delayBufLen;
        this.delayLpL += (this.delayBufL[dRead] - this.delayLpL) * delayLpCoeff;
        this.delayLpR += (this.delayBufR[dRead] - this.delayLpR) * delayLpCoeff;
        this.delayBufL[this.delayWrite] = softLimit(tL + this.delayLpR * fb);
        this.delayBufR[this.delayWrite] = softLimit(tR + this.delayLpL * fb);
        this.delayWrite = (this.delayWrite + 1) % delayBufLen;

        tL = tL + this.delayLpL * dMix * 0.75;
        tR = tR + this.delayLpR * dMix * 0.75;
      }

      outL[i] += softLimit(tL * masterGain);
      outR[i] += softLimit(tR * masterGain);
    }
  }
}
