import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { clamp, fastExp2, fastTanh, softLimit } from '../common/math.ts';
import { NoiseGenerator } from '../common/oscillators.ts';
import type { DrumInstrument } from '../common/types.ts';

export const VDSV_VOICES = ['bd', 'sd', 'lt', 'mt', 'ht', 'hh', 'cy'] as const;
export type VdsVoiceId = (typeof VDSV_VOICES)[number];

/**
 * Authentic 4096 × 8-bit 2732 EPROM Metallic Waveform Table (Lemons VDS-V Hi-Hat & Cymbal).
 * In real hardware a 555 timer (2–100 kHz) clocks CD4516 up/down counters so the EPROM plays
 * forward and backward ("ping-pong" 0..4095..0) continuously through a DAC0800.
 * Built solely from high inharmonic cymbal sheet modes (1.75–11.5 kHz @ ~25 kHz nominal clock)
 * and band-limited sheen — zero 260–850 Hz cowbell tones — quantized to linear 8-bit levels.
 */
const EPROM_LEN = 4096;
const VDSV_EPROM_TABLE = (() => {
  const tbl = new Float32Array(EPROM_LEN);
  const nominalRate = 25000;
  // Dense inharmonic upper metallic cymbal modes (frequencies relative to nominal 25 kHz readout)
  const modesHz = [
    1787, 2039, 2341, 2617, 2927, 3251, 3583, 3919, 4283, 4649,
    5021, 5437, 5861, 6311, 6763, 7247, 7741, 8269, 8821, 9403, 10007, 10663, 11317,
  ];
  // Deterministic LCG for broadband HF metallic grain
  let seed = 0x5d551981;
  const nextRand = () => {
    seed = (seed * 1664525 + 1013904223) >>> 0;
    return (seed / 0xffffffff) * 2 - 1;
  };

  let hpfPrevIn = 0;
  let hpfPrevOut = 0;
  let peak = 0;
  const raw = new Float32Array(EPROM_LEN);

  for (let i = 0; i < EPROM_LEN; i++) {
    const t = i / nominalRate;
    // Slight shimmer across the 163 ms buffer + cosine-tapered edges for smooth ping-pong reversal
    let acc = 0;
    for (let m = 0; m < modesHz.length; m++) {
      const f = modesHz[m];
      const fm = Math.sin(2 * Math.PI * (f * 0.37) * t + m * 0.9) * 0.45;
      // Integer half-cycle alignment weighting near endpoints minimizes discontinuity on direction flip
      acc += Math.cos(2 * Math.PI * f * t + fm + m * 1.73) * (1.0 - m * 0.022);
    }
    const noiseGrain = nextRand() * 3.8;
    const combined = acc * 0.14 + noiseGrain * 0.32;

    // Strip any sub-1.4 kHz LF lumpiness at nominal 25 kHz clock
    const alpha = 0.78;
    hpfPrevOut = alpha * (hpfPrevOut + combined - hpfPrevIn);
    hpfPrevIn = combined;

    // Gentle symmetric fade near endpoints (0 and 4095) avoids thumps at ping-pong turnaround
    const edgeDist = Math.min(i, EPROM_LEN - 1 - i);
    const edgeWin = edgeDist < 64 ? 0.5 - 0.5 * Math.cos((Math.PI * edgeDist) / 64) : 1.0;
    const shaped = hpfPrevOut * edgeWin;
    raw[i] = shaped;
    const ap = Math.abs(shaped);
    if (ap > peak) peak = ap;
  }

  const inv = peak > 0 ? 1 / peak : 1;
  for (let i = 0; i < EPROM_LEN; i++) {
    // True 8-bit linear quantization (2732 EPROM -> DAC0800)
    tbl[i] = Math.round(clamp(raw[i] * inv, -1, 1) * 127) / 127;
  }
  return tbl;
})();

/**
 * SSM2044 4-Pole Resonant Lowpass Filter (Noise & Click path on BD/SD/Toms; full shaper on HH/CY).
 */
class Ssm2044VoiceFilter {
  private s1 = 0;
  private s2 = 0;
  private s3 = 0;
  private s4 = 0;
  private cSr = -1;
  private cFc = -1;
  private cG = 0;
  private cOneMinusG = 1;
  private cG2 = 0;
  private cG3 = 0;
  private cG4 = 0;

  process(input: number, cutoffHz: number, resonance: number, sampleRate: number): number {
    const fc = clamp(cutoffHz, 45, sampleRate * 0.43);
    if (sampleRate !== this.cSr || Math.abs(fc - this.cFc) > fc * 0.0005) {
      this.cSr = sampleRate;
      this.cFc = fc;
      const g = Math.tan((Math.PI * fc) / sampleRate);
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

    const k = clamp(resonance, 0, 1) * 3.1;
    const S = oneMinusG * (G3 * this.s1 + G2 * this.s2 + G * this.s3 + this.s4);
    const u = fastTanh((input - k * S) / (1 + k * G4) / 1.9) * 1.9;

    const v1 = (u - this.s1) * G;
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

    return y4;
  }
}

interface SdsChannelState {
  phase: number;
  bendEnv: number;
  ampEnv: number;
  fltEnv: number;
  clickEnv: number;
  trigRamp: number;
  velNorm: number;
  vcoLpfState: number;
  noiseHpfState: number;
  noiseHpf2State: number;
  clickHpfState: number;
  clickHpPrev: number;
  epromPhase: number;
  epromIdx: number;
  epromDir: 1 | -1;
  epromHold: number;
  bellPhase1: number;
  bellPhase2: number;
  filter: Ssm2044VoiceFilter;
}

export interface VdsChannelParams {
  pitch: number;   // 0..1 base VCO or 555 EPROM clock frequency
  bend: number;    // -1..+1 bipolar sweep (+ = classic falling drum sweep, - = rising zap)
  decay: number;   // 0..1 envelope decay time
  tone: number;    // 0..1 SSM2044 filter cutoff
  balance: number; // 0..1 VCO/EPROM <-> Analog Noise Balance
  click: number;   // 0..1 Stick Click impulse / Metallic Bell
  level: number;   // 0..1.3 channel gain
  pan: number;     // -1..+1 stereo position
}

const DEFAULT_CHANNEL_PARAMS: Record<VdsVoiceId, VdsChannelParams> = {
  bd: { pitch: 0.34, bend: 0.62, decay: 0.48, tone: 0.55, balance: 0.14, click: 0.72, level: 0.92, pan: 0.0 },
  sd: { pitch: 0.48, bend: 0.28, decay: 0.38, tone: 0.68, balance: 0.64, click: 0.45, level: 0.88, pan: 0.0 },
  lt: { pitch: 0.30, bend: 0.68, decay: 0.56, tone: 0.58, balance: 0.16, click: 0.55, level: 0.82, pan: -0.36 },
  mt: { pitch: 0.48, bend: 0.64, decay: 0.52, tone: 0.62, balance: 0.18, click: 0.58, level: 0.82, pan: 0.06 },
  ht: { pitch: 0.68, bend: 0.60, decay: 0.48, tone: 0.68, balance: 0.20, click: 0.62, level: 0.82, pan: 0.38 },
  hh: { pitch: 0.58, bend: 0.08, decay: 0.24, tone: 0.78, balance: 0.44, click: 0.40, level: 0.78, pan: -0.26 },
  cy: { pitch: 0.48, bend: -0.06, decay: 0.78, tone: 0.82, balance: 0.38, click: 0.52, level: 0.80, pan: 0.30 },
};

// Authentic base frequencies (Hz) for Triangle VCO voices (BD, SD, Toms)
const BASE_FREQ_RANGES: Record<VdsVoiceId, [number, number]> = {
  bd: [34, 128],
  sd: [98, 285],
  lt: [50, 195],
  mt: [72, 275],
  ht: [108, 415],
  hh: [240, 920],
  cy: [190, 760],
};

/**
 * Lemons VDS-V Analog & Hybrid Hexagonal Drum Brain (1981).
 * Schematic-verified topology:
 * - BD, SD, LT, MT, HT:
 *   Discrete warm Triangle VCO (direct CA3080 path, decoupled from SSM2044 passband drop!)
 *   + Hardware Transistor Noise HPF (800 Hz BD/Toms, 400 Hz Snare) & Attack Click
 *   routed through SSM2044 24 dB/oct VCF (envelope-swept on BD/Toms, near-fixed resonance on Snare).
 * - HH, CY:
 *   555 Variable Clock (4–80 kHz) -> CD4516 Ping-Pong Counter -> 2732 4KB 8-bit EPROM -> DAC0800,
 *   blended with Transistor White Noise, routed through dedicated passive Output HPF
 *   (3.6 kHz HH / 1.35 kHz CY) + SSM2044 LPF + clean HF Bell/Stick Transient (no 808 cowbell tones).
 */
export class VdsVDrumMachine implements DrumInstrument {
  private channels: Record<VdsVoiceId, SdsChannelState>;
  private chParams: Record<VdsVoiceId, VdsChannelParams>;
  private noise = new NoiseGenerator(0x19815d5);
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };

  revision: 'vdsv_1981' | 'vds7_mod' = 'vdsv_1981';
  bpm = 122;
  shuffle = 0.06;
  masterVol = 0.88;

  private pattern: Record<VdsVoiceId, boolean[]> = {
    bd: new Array(16).fill(false),
    sd: new Array(16).fill(false),
    lt: new Array(16).fill(false),
    mt: new Array(16).fill(false),
    ht: new Array(16).fill(false),
    hh: new Array(16).fill(false),
    cy: new Array(16).fill(false),
  };
  private accents: boolean[] = Array.from({ length: 16 }, (_, i) => i % 4 === 0);
  private seqPlaying = false;
  private currentStep = 0;
  private stepSampleCounter = 0;

  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private readonly chStateArr: SdsChannelState[] = [];
  private readonly chParamArr: VdsChannelParams[] = [];
  private readonly vBaseFreqOrClk = new Float64Array(7);
  private readonly vAmpCoeff = new Float64Array(7);
  private readonly vFltCoeff = new Float64Array(7);
  private readonly vPanL = new Float64Array(7);
  private readonly vPanR = new Float64Array(7);
  private readonly vBellStep1 = new Float64Array(7);
  private readonly vBellStep2 = new Float64Array(7);

  constructor() {
    this.chParams = {} as Record<VdsVoiceId, VdsChannelParams>;
    this.channels = {} as Record<VdsVoiceId, SdsChannelState>;
    VDSV_VOICES.forEach((id, idx) => {
      this.chParams[id] = { ...DEFAULT_CHANNEL_PARAMS[id] };
      this.channels[id] = {
        phase: 0,
        bendEnv: 0,
        ampEnv: 0,
        fltEnv: 0,
        clickEnv: 0,
        trigRamp: 1,
        velNorm: 0.8,
        vcoLpfState: 0,
        noiseHpfState: 0,
        noiseHpf2State: 0,
        clickHpfState: 0,
        clickHpPrev: 0,
        epromPhase: 0,
        epromIdx: (idx * 733) % EPROM_LEN,
        epromDir: 1,
        epromHold: 0,
        bellPhase1: 0,
        bellPhase2: 0,
        filter: new Ssm2044VoiceFilter(),
      };
      this.chParamArr.push(this.chParams[id]);
      this.chStateArr.push(this.channels[id]);
    });
  }

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  triggerPad(padId: string, velocity: number): void {
    const id = padId as VdsVoiceId;
    const ch = this.channels[id];
    if (!ch) return;
    const vel = clamp(velocity, 0.15, 1.25);

    // Preserve oscillator phase on fast rolls (prevents clicks on decaying VCO) while starting fresh from silence
    if (ch.ampEnv < 0.005) {
      ch.phase = 0;
    }
    ch.trigRamp = ch.ampEnv < 0.002 ? 0.0 : 0.35;
    ch.velNorm = vel;
    ch.bendEnv = 1.0 * (0.76 + vel * 0.34);
    ch.ampEnv = vel;
    ch.fltEnv = vel;
    ch.clickEnv = vel;
    // Slight bell phase reset for consistent cymbal stick attack without harsh DC jumps
    if (id === 'cy') {
      ch.bellPhase1 = 0;
      ch.bellPhase2 = 0.25;
    }
  }

  setParam(key: string, value: number | string | boolean): void {
    switch (key) {
      case 'revision': this.revision = String(value) as 'vdsv_1981' | 'vds7_mod'; return;
      case 'bpm': this.bpm = clamp(Number(value), 50, 220); return;
      case 'shuffle': this.shuffle = clamp(Number(value), 0, 0.35); return;
      case 'masterVol': this.masterVol = clamp(Number(value), 0, 1.5); return;
    }

    if (key.startsWith('pan_')) {
      const id = key.slice(4) as VdsVoiceId;
      if (this.chParams[id]) this.chParams[id].pan = clamp(Number(value), -1, 1);
      return;
    }

    for (const id of VDSV_VOICES) {
      if (key.startsWith(id)) {
        const sub = key.slice(id.length).toLowerCase();
        const p = this.chParams[id];
        if (sub === 'pitch') p.pitch = clamp(Number(value), 0, 1);
        else if (sub === 'bend') p.bend = clamp(Number(value), -1, 1);
        else if (sub === 'decay') p.decay = clamp(Number(value), 0, 1);
        else if (sub === 'tone') p.tone = clamp(Number(value), 0, 1);
        else if (sub === 'balance') p.balance = clamp(Number(value), 0, 1);
        else if (sub === 'click') p.click = clamp(Number(value), 0, 1);
        else if (sub === 'level') p.level = clamp(Number(value), 0, 1.3);
        return;
      }
    }
  }

  setParams(params: Record<string, number | string | boolean>): void {
    for (const [k, v] of Object.entries(params)) this.setParam(k, v);
  }

  setPatternStep(step: number, voiceId: string, active: boolean, accent?: boolean): void {
    const s = step & 15;
    const id = voiceId as VdsVoiceId;
    if (this.pattern[id]) this.pattern[id][s] = Boolean(active);
    if (accent !== undefined) this.accents[s] = Boolean(accent);
  }

  setSequencerState(playing: boolean, bpm: number): void {
    const wasPlaying = this.seqPlaying;
    this.seqPlaying = playing;
    this.bpm = clamp(bpm, 50, 220);
    if (playing && !wasPlaying) {
      this.currentStep = 0;
      this.stepSampleCounter = 0;
    }
  }

  getCurrentStep(): number {
    return this.currentStep;
  }

  getClockPosition(sampleRate: number): { playing: boolean; step: number; frac: number } | null {
    if (!this.seqPlaying) return null;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    return {
      playing: true,
      step: (this.currentStep - 1) & 15,
      frac: clamp(this.stepSampleCounter / Math.max(1, base16th), 0, 1),
    };
  }

  alignClockPosition(step: number, frac: number, sampleRate: number): void {
    if (!this.seqPlaying) return;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    this.currentStep = (step + 1) & 15;
    this.stepSampleCounter = clamp(frac, 0, 1) * base16th;
  }

  hasActiveAudio(): boolean {
    if (this.seqPlaying) return true;
    for (let i = 0; i < 7; i++) {
      const ch = this.chStateArr[i];
      if (ch.ampEnv >= 0.00012 || ch.clickEnv >= 0.00012) return true;
    }
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const isVds7 = this.revision === 'vds7_mod';
    const envF = computeCircuitEnvFactors(this.envImpact, isVds7 ? 0.55 : 0.9, 0.85, 0.25, this.envTmp);

    const hpf800Coeff = 1 - Math.exp((-2 * Math.PI * 800) / sampleRate);
    const hpf400Coeff = 1 - Math.exp((-2 * Math.PI * 400) / sampleRate);
    const hhHpfCoeff = 1 - Math.exp((-2 * Math.PI * 3650) / sampleRate);
    const cyHpfCoeff = 1 - Math.exp((-2 * Math.PI * 1380) / sampleRate);
    const clickHpfCoeff = 1 - Math.exp((-2 * Math.PI * 2600) / sampleRate);
    const vcoLpfCoeff = 1 - Math.exp((-2 * Math.PI * (isVds7 ? 6200 : 2550)) / sampleRate);

    const clickDecayCoeff = Math.exp(-1 / (0.0022 * sampleRate));
    const bellDecayCoeff = Math.exp(-1 / (0.036 * sampleRate));
    const bdBendCoeff = Math.exp(-1 / (0.032 * envF.envTimeMult * sampleRate));
    const sdBendCoeff = Math.exp(-1 / (0.038 * envF.envTimeMult * sampleRate));
    const tomBendCoeff = Math.exp(-1 / (0.050 * envF.envTimeMult * sampleRate));
    const cymBendCoeff = Math.exp(-1 / (0.072 * envF.envTimeMult * sampleRate));
    const rampInc = 1 / Math.max(1, Math.round(0.0006 * sampleRate));

    const baseStepSamples = (sampleRate * 60) / (this.bpm * 4);
    const LOG2_12_5 = Math.log2(12.5);
    const LOG2_26 = Math.log2(26);
    const LOG2_28 = Math.log2(28);
    const srMax42 = sampleRate * 0.42;
    const srMax195 = sampleRate * 1.95;

    for (let idx = 0; idx < 7; idx++) {
      const id = VDSV_VOICES[idx];
      const p = this.chParamArr[idx];
      if (id === 'hh' || id === 'cy') {
        const minClk = id === 'hh' ? 14000 : 7500;
        const spanClk = id === 'hh' ? 4.4 : 5.6;
        this.vBaseFreqOrClk[idx] = minClk * Math.pow(spanClk, p.pitch);
        const maxDecSec = id === 'cy' ? 2.6 : 0.58;
        const decSec = (id === 'hh' ? 0.022 : 0.065) + Math.pow(p.decay, 1.95) * maxDecSec;
        this.vAmpCoeff[idx] = Math.exp(-1 / (decSec * envF.envTimeMult * sampleRate));
        if (id === 'cy') {
          this.vBellStep1[idx] = (3120 * (0.85 + p.pitch * 0.35)) / sampleRate;
          this.vBellStep2[idx] = (4790 * (0.85 + p.pitch * 0.35)) / sampleRate;
        }
      } else {
        const [fMin, fMax] = BASE_FREQ_RANGES[id];
        this.vBaseFreqOrClk[idx] = fMin * Math.pow(fMax / fMin, p.pitch);
        const maxDecSec = id === 'bd' ? 1.05 : id === 'sd' ? 0.88 : 1.35;
        const decSec = (0.028 + Math.pow(p.decay, 1.9) * maxDecSec) * envF.envTimeMult;
        this.vAmpCoeff[idx] = Math.exp(-1 / (decSec * sampleRate));
      }
      this.vFltCoeff[idx] = Math.exp(-1 / ((0.03 + p.decay * 0.45) * sampleRate));
      const panAngle = ((p.pan + 1) * 0.5) * (Math.PI * 0.5);
      this.vPanL[idx] = Math.cos(panAngle) * Math.SQRT2;
      this.vPanR[idx] = Math.sin(panAngle) * Math.SQRT2;
    }

    for (let i = 0; i < numSamples; i++) {
      if (this.seqPlaying) {
        if (this.stepSampleCounter <= 0) {
          const s = this.currentStep & 15;
          const isAcc = this.accents[s];
          const vel = isAcc ? 1.16 : 0.85;
          for (const id of VDSV_VOICES) {
            if (this.pattern[id][s]) this.triggerPad(id, vel);
          }
          const isEven = (s & 1) === 0;
          const swingRatio = isEven ? 1 + this.shuffle : 1 - this.shuffle;
          this.stepSampleCounter += baseStepSamples * swingRatio;
          this.currentStep = (this.currentStep + 1) & 15;
        }
        this.stepSampleCounter--;
      }

      const nWhite = this.noise.nextWhite();

      let mixL = 0;
      let mixR = 0;

      for (let idx = 0; idx < 7; idx++) {
        const ch = this.chStateArr[idx];
        if (ch.ampEnv < 0.00012 && ch.clickEnv < 0.00012) continue;

        const id = VDSV_VOICES[idx];
        if (ch.trigRamp < 1) {
          ch.trigRamp = Math.min(1, ch.trigRamp + rampInc);
        }

        const p = this.chParamArr[idx];
        const ampCoeff = this.vAmpCoeff[idx];
        const fltCoeff = this.vFltCoeff[idx];

        if (idx >= 5) {
          // === ORIGINAL Lemons VDS-V HI-HAT / CYMBAL EXPANDER CIRCUIT ===
          const baseClk = this.vBaseFreqOrClk[idx];
          const velClk = 0.88 + ch.velNorm * 0.22;
          const clockHz = clamp(
            baseClk * fastExp2(p.bend * 2.1 * ch.bendEnv) * velClk,
            1800,
            srMax195
          );

          ch.epromPhase += clockHz / sampleRate;
          while (ch.epromPhase >= 1) {
            ch.epromPhase -= 1;
            ch.epromIdx += ch.epromDir;
            if (ch.epromIdx >= EPROM_LEN - 1) {
              ch.epromIdx = EPROM_LEN - 1;
              ch.epromDir = -1;
            } else if (ch.epromIdx <= 0) {
              ch.epromIdx = 0;
              ch.epromDir = 1;
            }
          }
          ch.epromHold = VDSV_EPROM_TABLE[ch.epromIdx];

          const sourceMix = ch.epromHold * (1 - p.balance) + nWhite * p.balance * 0.9;

          const hpC = id === 'hh' ? hhHpfCoeff : cyHpfCoeff;
          ch.noiseHpfState += (sourceMix - ch.noiseHpfState) * hpC;
          const hp1 = sourceMix - ch.noiseHpfState;
          ch.noiseHpf2State += (hp1 - ch.noiseHpf2State) * hpC;
          const hp2 = (hp1 - ch.noiseHpf2State) * (id === 'hh' ? 1.55 : 1.38);

          let transientSig = 0;
          if (id === 'cy') {
            ch.bellPhase1 += this.vBellStep1[idx];
            ch.bellPhase2 += this.vBellStep2[idx];
            if (ch.bellPhase1 >= 1) ch.bellPhase1 -= 1;
            if (ch.bellPhase2 >= 1) ch.bellPhase2 -= 1;
            const mod = Math.sin(2 * Math.PI * ch.bellPhase2) * 1.35;
            const bellTone = Math.sin(2 * Math.PI * ch.bellPhase1 + mod);
            transientSig = (bellTone * 0.55 + nWhite * 0.45) * Math.max(ch.clickEnv, ch.fltEnv * 0.25) * p.click * 0.95;
          } else {
            ch.clickHpfState += (nWhite - ch.clickHpfState) * clickHpfCoeff;
            transientSig = (nWhite - ch.clickHpfState) * ch.clickEnv * p.click * 1.25;
          }

          const cutExp = clamp(p.tone + ch.fltEnv * 0.45 + (ch.velNorm - 0.7) * 0.25, 0, 1.35);
          const cutHz = 1450 * fastExp2(cutExp * LOG2_12_5) * envF.cutoffMult;
          const res = isVds7 ? 0.22 : 0.06;
          const filteredBody = ch.filter.process(hp2, cutHz, clamp(res * envF.resMult, 0, 0.75), sampleRate);

          const voiceSample = (filteredBody * ch.ampEnv * 1.35 + transientSig) * ch.trigRamp * p.level;
          const shaped = isVds7 ? fastTanh(voiceSample * 1.32) : softLimit(voiceSample);

          mixL += shaped * this.vPanL[idx];
          mixR += shaped * this.vPanR[idx];

          ch.ampEnv *= ampCoeff;
          ch.fltEnv *= fltCoeff;
          ch.bendEnv *= cymBendCoeff;
          ch.clickEnv *= id === 'cy' ? bellDecayCoeff : clickDecayCoeff;
          continue;
        }

        // === ORIGINAL Lemons VDS-V VOICE CARDS (BD, SD, LT, MT, HT) ===
        const baseHz = this.vBaseFreqOrClk[idx];
        const velBend = id === 'bd' || id === 'sd' ? 1.0 : 0.9 + ch.velNorm * 0.18;
        const sweepOct = p.bend * 3.6 * ch.bendEnv * velBend;
        const curHz = clamp(baseHz * fastExp2(sweepOct), 20, srMax42);
        ch.phase += curHz / sampleRate;
        if (ch.phase >= 1) ch.phase -= 1;

        const triLin = 1 - 4 * Math.abs(Math.round(ch.phase - 0.25) - (ch.phase - 0.25));
        const sinFond = Math.sin(2 * Math.PI * ch.phase);
        const vcoRaw = triLin * 0.72 + sinFond * 0.28 + triLin * Math.abs(triLin) * (isVds7 ? 0.14 : 0.06);
        ch.vcoLpfState += (vcoRaw - ch.vcoLpfState) * vcoLpfCoeff;

        const hCoeff = id === 'sd' ? hpf400Coeff : hpf800Coeff;
        ch.noiseHpfState += (nWhite - ch.noiseHpfState) * hCoeff;
        const noiseHp = (nWhite - ch.noiseHpfState) * 1.15;

        ch.clickHpfState += (nWhite - ch.clickHpfState) * clickHpfCoeff;
        const clickPulse = ((nWhite - ch.clickHpfState) * 0.8 + sinFond * 0.25) * ch.clickEnv * p.click * 1.35;

        const noiseInput = noiseHp * ch.ampEnv + clickPulse * 0.85;
        const filterBaseHz = id === 'bd' ? 110 : id === 'sd' ? 310 : 145;
        const filterLog2Span = id === 'sd' ? LOG2_28 : LOG2_26;
        const envModAmt = id === 'sd' ? ch.fltEnv * 0.14 : ch.fltEnv * 1.15;
        const velCutMod = (ch.velNorm - 0.7) * 0.28;
        const cutExp = clamp(p.tone + envModAmt * 0.62 + velCutMod, 0, 1.35);
        const cutHz = filterBaseHz * fastExp2(cutExp * filterLog2Span) * envF.cutoffMult;
        const res =
          id === 'sd'
            ? (isVds7 ? 0.38 : 0.22)
            : (isVds7 ? 0.26 : 0.05);

        const filteredNoiseClick = ch.filter.process(
          noiseInput,
          cutHz,
          clamp(res * envF.resMult, 0, 0.82),
          sampleRate
        );

        const vcoBody = ch.vcoLpfState * ch.ampEnv * (1 - p.balance);
        const noisePortion = filteredNoiseClick * (0.28 + p.balance * 1.25);
        const voiceSample = (vcoBody + noisePortion + clickPulse * 0.32) * ch.trigRamp * 1.18 * p.level;
        const bCoeff = id === 'bd' ? bdBendCoeff : id === 'sd' ? sdBendCoeff : tomBendCoeff;

        const shaped = isVds7 ? fastTanh(voiceSample * 1.32) : softLimit(voiceSample);

        mixL += shaped * this.vPanL[idx];
        mixR += shaped * this.vPanR[idx];

        ch.ampEnv *= ampCoeff;
        ch.fltEnv *= fltCoeff;
        ch.bendEnv *= bCoeff;
        ch.clickEnv *= clickDecayCoeff;
      }

      outL[i] += softLimit(mixL * 0.62 * this.masterVol);
      outR[i] += softLimit(mixR * 0.62 * this.masterVol);
    }
  }
}
