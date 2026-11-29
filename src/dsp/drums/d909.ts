import {
  DEFAULT_ENVIRONMENT,
  computeCircuitEnvFactors,
  type CircuitEnvFactors,
  type EnvironmentState,
} from '../common/envImpact.ts';
import { asymSat, clamp, fastTanh, pcm6BitQuantize, softLimit } from '../common/math.ts';
import { NoiseGenerator } from '../common/oscillators.ts';
import type { DrumInstrument } from '../common/types.ts';

export const D909_VOICES = [
  'bd', 'sd', 'lt', 'mt', 'ht', 'rs', 'cp', 'ch', 'oh', 'cr', 'rd',
] as const;

export type D909VoiceId = (typeof D909_VOICES)[number];

/**
 * Generates authentic 32 kHz 6-bit companded EPROM cymbal/hat samples for the 909:
 * 80 dense non-harmonic acoustic bronze modes with micro-turbulence + broadband room sizzle
 * + distinct wooden/nylon tip ping on Ride, then quantized via 6-bit R-2R DAC curve.
 */
function build6BitPcmBuffer(durationSec: number, epromRate: number, seed: number, variant: 'hat' | 'crash' | 'ride'): Float32Array {
  const len = Math.floor(durationSec * epromRate);
  const buf = new Float32Array(len);
  const dt = 1 / epromRate;
  let rng = seed | 1;
  const rand = (): number => {
    rng ^= rng << 13;
    rng ^= rng >>> 17;
    rng ^= rng << 5;
    return ((rng >>> 0) / 4294967296) * 2 - 1;
  };
  const rand01 = (): number => (rand() + 1) * 0.5;

  const numPartials = 80;
  const minHz = variant === 'hat' ? 3100 : variant === 'crash' ? 1600 : 2100;
  const maxHz = variant === 'hat' ? 14200 : 13800;
  // In the real 909, EPROMs carry long bronze shimmer while BA662 VCA handles decay
  const baseDecay = variant === 'hat' ? 0.55 : variant === 'crash' ? 0.62 : 0.72;

  const pFreq = new Float64Array(numPartials);
  const pPhase = new Float64Array(numPartials);
  const pAmp = new Float64Array(numPartials);
  const pDamp = new Float64Array(numPartials);

  for (let k = 0; k < numPartials; k++) {
    const frac = k / (numPartials - 1);
    const jitter = (rand01() - 0.5) * 0.16;
    pFreq[k] = Math.min(epromRate * 0.45, minHz * Math.pow(maxHz / minHz, clamp(frac + jitter, 0, 1)));
    pPhase[k] = rand01() * Math.PI * 2;
    pAmp[k] = (0.55 + rand01() * 0.55) / Math.sqrt(numPartials);
    pDamp[k] = baseDecay * (0.68 + frac * (variant === 'ride' ? 1.5 : 1.25));
  }

  let hp1 = 0;
  let hp2 = 0;
  let lpStick = 0;
  let bpStick = 0;
  const hpCoeff = 1 - Math.exp((-2 * Math.PI * (variant === 'hat' ? 4800 : 2600)) / epromRate);
  const stickCoeff = 1 - Math.exp((-2 * Math.PI * 2800) / epromRate);

  for (let i = 0; i < len; i++) {
    const t = i * dt;
    const noise = rand();
    hp1 += (noise - hp1) * hpCoeff;
    const hpfA = noise - hp1;
    hp2 += (hpfA - hp2) * hpCoeff;
    const hpf2 = hpfA - hp2;

    lpStick += (noise - lpStick) * stickCoeff;
    bpStick += (lpStick - bpStick) * 0.45;
    const stick = (lpStick - bpStick) * Math.exp(-t * (variant === 'ride' ? 180 : 260)) * (variant === 'ride' ? 1.15 : 0.6);

    const shimmerNoise = hpf2 * 0.16;
    let metal = 0;
    for (let k = 0; k < numPartials; k++) {
      pPhase[k] += 2 * Math.PI * pFreq[k] * dt;
      const shimmer = 0.12 * Math.sin(pPhase[(k + 7) % numPartials]) + shimmerNoise;
      metal += Math.sin(pPhase[k] + shimmer) * pAmp[k] * Math.exp(-t * pDamp[k]);
    }

    const washAmt = variant === 'hat' ? 0.96 : variant === 'crash' ? 0.92 : 0.72;
    const env = Math.exp(-t * baseDecay * 0.85);
    const fadeOut = i > len - 1200 ? (len - i) / 1200 : 1.0;
    const raw = (metal * 0.92 + hpf2 * env * washAmt + stick) * fadeOut;
    buf[i] = pcm6BitQuantize(clamp(Math.tanh(raw * 0.95), -1, 1));
  }
  return buf;
}

const D909_HAT_PCM = build6BitPcmBuffer(1.25, 32000, 0x909a, 'hat');
const D909_CRASH_PCM = build6BitPcmBuffer(2.6, 32000, 0x909b, 'crash');
const D909_RIDE_PCM = build6BitPcmBuffer(2.2, 32000, 0x909c, 'ride');

/**
 * 909 Rhythm Composer (1983).
 * Hybrid Analog (Triangle+Diode Shaper BD, Dual-Tri SD, 3-Mode Toms, 3x Bridged-T Rimshot, Clap)
 * + 6-bit Companded PCM EPROMs (CH, OH, Crash, Ride) with Variable-Clock Tuning.
 */
export class D909DrumMachine implements DrumInstrument {
  private noise = new NoiseGenerator(0x909909);
  private envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  private envTmp: CircuitEnvFactors = {
    pitchOffsetSemis: 0, driftMult: 1, cutoffMult: 1, resMult: 1, envTimeMult: 1, humLevel: 0,
  };
  private readonly tomBases = new Float64Array(3);
  private readonly tomDecCoeffs = new Float64Array(3);
  private readonly tomLvls = new Float64Array(3);

  private bdPhase = 0;
  private bdAmpEnv = 0;
  private bdPitchEnv = 0;
  private bdClickEnv = 0;

  private sdPh1 = 0;
  private sdPh2 = 0;
  private sdToneEnv = 0;
  private sdNoiseEnv = 0;
  private sdHp = 0;
  private sdLp = 0;

  private tomPh = [0, 0, 0];
  private tomPh2 = [0, 0, 0];
  private tomEnv = [0, 0, 0];
  private tomPitchEnv = [0, 0, 0];
  private tomClickEnv = [0, 0, 0];

  private rsPh1 = 0;
  private rsPh2 = 0;
  private rsPh3 = 0;
  private rsEnv = 0;

  private cpTime = -1;
  private cpTail = 0;
  private cpBp1 = 0;
  private cpBp2 = 0;

  private readonly epromRate = 32000;
  private readonly hatPcm = D909_HAT_PCM;
  private readonly crashPcm = D909_CRASH_PCM;
  private readonly ridePcm = D909_RIDE_PCM;

  private chPos = -1;
  private chEnv = 0;
  private ohPos = -1;
  private ohEnv = 0;
  private crPos = -1;
  private crEnv = 0;
  private rdPos = -1;
  private rdEnv = 0;
  // Analog M5218 reconstruction HPF + LPF behind the 6-bit R-2R ZOH DAC
  private hatHp = 0;
  private hatLp = 0;
  private cymHp = 0;
  private cymLp = 0;

  seqPlaying = false;
  bpm = 134;
  shuffle = 0.08;
  private stepSamples = 0;
  private currentStep = -1;
  pattern: Record<string, boolean[]> = {};
  accents: boolean[] = Array.from({ length: 16 }, (_, i) => i % 4 === 0);

  revision: 'stock_1983' | 'techno_clip' = 'stock_1983';
  masterVol = 0.85;
  accentLevel = 0.65;

  bdLevel = 0.92;
  bdTune = 0.45;
  bdAttack = 0.55;
  bdDecay = 0.52;

  sdLevel = 0.82;
  sdTune = 0.48;
  sdTone = 0.55;
  sdSnappy = 0.72;

  ltLevel = 0.72;
  ltTune = 0.4;
  ltDecay = 0.45;

  mtLevel = 0.72;
  mtTune = 0.5;
  mtDecay = 0.45;

  htLevel = 0.72;
  htTune = 0.6;
  htDecay = 0.45;

  rsLevel = 0.72;
  cpLevel = 0.78;

  chLevel = 0.76;
  chDecay = 0.35;
  ohLevel = 0.72;
  ohDecay = 0.55;
  crLevel = 0.65;
  crTune = 0.5;
  rdLevel = 0.65;
  rdTune = 0.5;

  constructor() {
    for (const v of D909_VOICES) {
      this.pattern[v] = new Array<boolean>(16).fill(false);
    }
    [0, 4, 8, 12].forEach((s) => (this.pattern.bd[s] = true));
    [4, 12].forEach((s) => (this.pattern.sd[s] = true));
    [2, 6, 10, 14].forEach((s) => (this.pattern.oh[s] = true));
    [0, 1, 3, 4, 5, 7, 8, 9, 11, 12, 13, 15].forEach((s) => (this.pattern.ch[s] = true));
    [14].forEach((s) => (this.pattern.rs[s] = true));
    [4, 12].forEach((s) => (this.pattern.cp[s] = true));
    [0].forEach((s) => (this.pattern.cr[s] = true));
  }

  setEnvironment(env: EnvironmentState): void {
    this.envImpact = { ...env };
  }

  triggerPad(padId: string, velocity: number): void {
    const vel = clamp(velocity, 0.2, 1.35);
    switch (padId) {
      case 'bd':
        this.bdPhase = 0;
        this.bdAmpEnv = 0.8 * vel;
        this.bdPitchEnv = 1.0;
        this.bdClickEnv = 0.65 * vel;
        break;
      case 'sd':
        this.sdToneEnv = 0.78 * vel;
        this.sdNoiseEnv = 0.84 * vel;
        break;
      case 'lt':
        this.tomPh[0] = 0; this.tomPh2[0] = 0; this.tomEnv[0] = 0.78 * vel; this.tomPitchEnv[0] = 1.0; this.tomClickEnv[0] = 0.5 * vel;
        break;
      case 'mt':
        this.tomPh[1] = 0; this.tomPh2[1] = 0; this.tomEnv[1] = 0.78 * vel; this.tomPitchEnv[1] = 1.0; this.tomClickEnv[1] = 0.5 * vel;
        break;
      case 'ht':
        this.tomPh[2] = 0; this.tomPh2[2] = 0; this.tomEnv[2] = 0.78 * vel; this.tomPitchEnv[2] = 1.0; this.tomClickEnv[2] = 0.5 * vel;
        break;
      case 'rs':
        this.rsPh1 = 0;
        this.rsPh2 = 0;
        this.rsPh3 = 0;
        this.rsEnv = 0.8 * vel;
        break;
      case 'cp':
        this.cpTime = 0;
        this.cpTail = 0.72 * vel;
        break;
      case 'ch':
        this.chPos = 0;
        this.chEnv = 0.85 * vel;
        this.ohEnv *= 0.04;
        break;
      case 'oh':
        this.ohPos = 0;
        this.ohEnv = 0.85 * vel;
        break;
      case 'cr':
        this.crPos = 0;
        this.crEnv = 0.85 * vel;
        break;
      case 'rd':
        this.rdPos = 0;
        this.rdEnv = 0.85 * vel;
        break;
    }
  }

  setPatternStep(step: number, voiceId: string, active: boolean, accent?: boolean): void {
    if (step >= 0 && step < 16 && this.pattern[voiceId]) {
      this.pattern[voiceId][step] = active;
      if (accent !== undefined) this.accents[step] = accent;
    }
  }

  setSequencerState(playing: boolean, bpm: number): void {
    this.seqPlaying = playing;
    this.bpm = clamp(bpm, 40, 240);
    if (playing) {
      this.currentStep = -1;
      this.stepSamples = 0;
    }
  }

  getCurrentStep(): number {
    return this.seqPlaying ? this.currentStep : -1;
  }

  getClockPosition(sampleRate: number): { playing: boolean; step: number; frac: number } | null {
    if (!this.seqPlaying || this.currentStep < 0) return null;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    return {
      playing: true,
      step: this.currentStep & 15,
      frac: clamp(this.stepSamples / Math.max(1, base16th), 0, 1),
    };
  }

  alignClockPosition(step: number, frac: number, sampleRate: number): void {
    if (!this.seqPlaying) return;
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    this.currentStep = step & 15;
    this.stepSamples = clamp(frac, 0, 1) * base16th;
  }

  setParams(params: Record<string, number | string | boolean>): void {
    for (const [k, v] of Object.entries(params)) this.setParam(k, v);
  }

  setParam(key: string, value: number | string | boolean): void {
    switch (key) {
      case 'revision': this.revision = value as 'stock_1983' | 'techno_clip'; break;
      case 'masterVol': this.masterVol = Number(value); break;
      case 'accentLevel': this.accentLevel = Number(value); break;
      case 'bpm': this.bpm = clamp(Number(value), 40, 240); break;
      case 'shuffle': this.shuffle = clamp(Number(value), 0, 0.38); break;
      case 'bdLevel': this.bdLevel = Number(value); break;
      case 'bdTune': this.bdTune = Number(value); break;
      case 'bdAttack': this.bdAttack = Number(value); break;
      case 'bdDecay': this.bdDecay = Number(value); break;
      case 'sdLevel': this.sdLevel = Number(value); break;
      case 'sdTune': this.sdTune = Number(value); break;
      case 'sdTone': this.sdTone = Number(value); break;
      case 'sdSnappy': this.sdSnappy = Number(value); break;
      case 'ltLevel': this.ltLevel = Number(value); break;
      case 'ltTune': this.ltTune = Number(value); break;
      case 'ltDecay': this.ltDecay = Number(value); break;
      case 'mtLevel': this.mtLevel = Number(value); break;
      case 'mtTune': this.mtTune = Number(value); break;
      case 'mtDecay': this.mtDecay = Number(value); break;
      case 'htLevel': this.htLevel = Number(value); break;
      case 'htTune': this.htTune = Number(value); break;
      case 'htDecay': this.htDecay = Number(value); break;
      case 'rsLevel': this.rsLevel = Number(value); break;
      case 'cpLevel': this.cpLevel = Number(value); break;
      case 'chLevel': this.chLevel = Number(value); break;
      case 'chDecay': this.chDecay = Number(value); break;
      case 'ohLevel': this.ohLevel = Number(value); break;
      case 'ohDecay': this.ohDecay = Number(value); break;
      case 'crLevel': this.crLevel = Number(value); break;
      case 'crTune': this.crTune = Number(value); break;
      case 'rdLevel': this.rdLevel = Number(value); break;
      case 'rdTune': this.rdTune = Number(value); break;
    }
  }

  private readPcmZoh(buf: Float32Array, pos: number): number {
    // True 909 6-bit R-2R DAC outputs sample-and-hold stairs at the variable EPROM clock
    const idx = Math.floor(pos);
    return idx >= 0 && idx < buf.length ? buf[idx] : 0;
  }

  hasActiveAudio(): boolean {
    if (this.seqPlaying || this.cpTime >= 0) return true;
    if (
      this.bdAmpEnv > 0.0005 || this.sdToneEnv > 0.0005 || this.sdNoiseEnv > 0.0005 ||
      this.tomEnv[0] > 0.0005 || this.tomEnv[1] > 0.0005 || this.tomEnv[2] > 0.0005 ||
      this.rsEnv > 0.0005 || this.cpTail > 1e-4 ||
      this.chEnv > 0.001 || this.ohEnv > 0.001 || this.crEnv > 0.002 || this.rdEnv > 0.002 ||
      Math.abs(this.hatLp) > 1e-5 || Math.abs(this.cymLp) > 1e-5
    ) return true;
    return false;
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const envF = computeCircuitEnvFactors(this.envImpact, 0.3, 0.7, -0.1, this.envTmp);
    const isTechno = this.revision === 'techno_clip';
    const base16th = (sampleRate * 60) / (this.bpm * 4);
    const pitchScale = Math.pow(2, envF.pitchOffsetSemis / 12);

    const bdAmpCoeff = Math.exp(-1 / ((0.08 + Math.pow(this.bdDecay, 1.9) * 0.56) * envF.envTimeMult * sampleRate));
    const bdPitchCoeff = Math.exp(-1 / ((0.014 + this.bdTune * 0.025) * sampleRate));
    const bdClickCoeff = Math.exp(-1 / (0.0022 * sampleRate));
    const bdFreqBase = (46 + this.bdTune * 22) * pitchScale;
    const bdSweepSpan = (155 + this.bdTune * 140) * pitchScale;

    const sdToneCoeff = Math.exp(-1 / (0.05 * envF.envTimeMult * sampleRate));
    const sdNoiseCoeff = Math.exp(-1 / ((0.04 + this.sdTone * 0.16) * envF.envTimeMult * sampleRate));
    const sdHpCoeff = 1 - Math.exp((-2 * Math.PI * 1600) / sampleRate);
    const sdLpHz = 2400 + this.sdTone * 8500;
    const sdLpCoeff = 1 - Math.exp((-2 * Math.PI * clamp(sdLpHz, 1200, sampleRate * 0.42)) / sampleRate);
    const sdDt1 = ((165 + this.sdTune * 65) * pitchScale) / sampleRate;
    const sdDt2 = ((295 + this.sdTune * 95) * pitchScale) / sampleRate;

    // Precompute per-block tom parameters & coeffs
    this.tomBases[0] = (80 + this.ltTune * 48) * pitchScale;
    this.tomBases[1] = (122 + this.mtTune * 65) * pitchScale;
    this.tomBases[2] = (172 + this.htTune * 90) * pitchScale;
    this.tomDecCoeffs[0] = Math.exp(-1 / ((0.06 + this.ltDecay * 0.26) * envF.envTimeMult * sampleRate));
    this.tomDecCoeffs[1] = Math.exp(-1 / ((0.06 + this.mtDecay * 0.26) * envF.envTimeMult * sampleRate));
    this.tomDecCoeffs[2] = Math.exp(-1 / ((0.06 + this.htDecay * 0.26) * envF.envTimeMult * sampleRate));
    this.tomLvls[0] = this.ltLevel * 0.56;
    this.tomLvls[1] = this.mtLevel * 0.56;
    this.tomLvls[2] = this.htLevel * 0.56;
    const tomPitchCoeff = Math.exp(-1 / (0.025 * sampleRate));
    const tomClickCoeff = Math.exp(-1 / (0.003 * sampleRate));

    const rsDt1 = (220 * pitchScale) / sampleRate;
    const rsDt2 = (455 * pitchScale) / sampleRate;
    const rsDt3 = (1660 * pitchScale) / sampleRate;
    const rsCoeff = Math.exp(-1 / (0.014 * sampleRate));

    const cpTailCoeff = Math.exp(-1 / (0.11 * envF.envTimeMult * sampleRate));
    const cpBp1Coeff = 1 - Math.exp((-2 * Math.PI * 1150) / sampleRate);
    const cpBp2Coeff = 1 - Math.exp((-2 * Math.PI * 520) / sampleRate);

    // BA662 OTA VCA decay curves (CH crisp choke, OH resonant tail, Crash/Ride sustained tail)
    const chCoeff = Math.exp(-1 / ((0.016 + Math.pow(this.chDecay, 1.4) * 0.085) * sampleRate));
    const ohCoeff = Math.exp(-1 / ((0.08 + Math.pow(this.ohDecay, 1.3) * 0.56) * sampleRate));
    const crCoeff = Math.exp(-1 / (0.78 * sampleRate));
    const rdCoeff = Math.exp(-1 / (0.62 * sampleRate));

    // M5218 analog reconstruction filters behind 6-bit ZOH DAC
    const hatHpCoeff = 1 - Math.exp((-2 * Math.PI * 3400) / sampleRate);
    const hatLpCoeff = 1 - Math.exp((-2 * Math.PI * Math.min(sampleRate * 0.42, 10800)) / sampleRate);
    const cymHpCoeff = 1 - Math.exp((-2 * Math.PI * 1650) / sampleRate);
    const cymLpCoeff = 1 - Math.exp((-2 * Math.PI * Math.min(sampleRate * 0.42, 11800)) / sampleRate);

    const pcmBaseStep = this.epromRate / sampleRate;
    const crStep = pcmBaseStep * (0.62 + this.crTune * 0.9);
    const rdStep = pcmBaseStep * (0.62 + this.rdTune * 0.9);
    const hatLen = this.hatPcm.length;
    const crashLen = this.crashPcm.length;
    const rideLen = this.ridePcm.length;

    for (let i = 0; i < numSamples; i++) {
      if (this.seqPlaying) {
        if (this.stepSamples <= 0) {
          this.currentStep = (this.currentStep + 1) & 15;
          const acc = this.accents[this.currentStep] ? 1 + this.accentLevel * 0.35 : 0.85;
          for (const v of D909_VOICES) {
            if (this.pattern[v][this.currentStep]) {
              this.triggerPad(v, acc);
            }
          }
          const isEven = (this.currentStep & 1) === 0;
          this.stepSamples += base16th * (isEven ? 1 + this.shuffle : 1 - this.shuffle);
        }
        this.stepSamples--;
      }

      const nWhite = this.noise.nextWhite();

      // 1. Analog Kick (Triangle-core VCO -> asymmetric diode wave-shaper + click impulse!)
      let bdOut = 0;
      if (this.bdAmpEnv > 0.0005) {
        const bdFreq = bdFreqBase + this.bdPitchEnv * bdSweepSpan;
        this.bdPhase += bdFreq / sampleRate;
        if (this.bdPhase >= 1) this.bdPhase -= 1;
        const tri = 1 - 4 * Math.abs(Math.round(this.bdPhase - 0.25) - (this.bdPhase - 0.25));
        const shapedTri = asymSat(tri * 1.45, 1.1) * 0.88;
        const rawWave = shapedTri * this.bdAmpEnv;
        const clickPulse = Math.sin(this.bdClickEnv * Math.PI) * 0.55 + nWhite * 0.45;
        const click = clickPulse * this.bdClickEnv * this.bdAttack * 0.95;
        const bodyAndClick = rawWave + click;
        bdOut = (isTechno ? fastTanh(bodyAndClick * 2.15) : bodyAndClick) * this.bdLevel * 0.95;
        this.bdAmpEnv *= bdAmpCoeff;
        this.bdPitchEnv *= bdPitchCoeff;
        this.bdClickEnv *= bdClickCoeff;
      }

      // 2. Analog Snare (Dual Triangle Oscillators + Tone-filtered Snappy Noise)
      let sdOut = 0;
      if (this.sdToneEnv > 0.0005 || this.sdNoiseEnv > 0.0005) {
        this.sdPh1 = (this.sdPh1 + sdDt1) % 1;
        this.sdPh2 = (this.sdPh2 + sdDt2) % 1;
        const t1 = Math.tanh((1 - 4 * Math.abs(Math.round(this.sdPh1 - 0.25) - (this.sdPh1 - 0.25))) * 1.2);
        const t2 = Math.tanh((1 - 4 * Math.abs(Math.round(this.sdPh2 - 0.25) - (this.sdPh2 - 0.25))) * 1.2);
        this.sdHp += (nWhite - this.sdHp) * sdHpCoeff;
        this.sdLp += ((nWhite - this.sdHp * 0.72) - this.sdLp) * sdLpCoeff;
        const nSnappy = this.sdLp * this.sdNoiseEnv * this.sdSnappy;
        sdOut = ((t1 * 0.55 + t2 * 0.45) * this.sdToneEnv * 0.76 + nSnappy * 0.84) * this.sdLevel * 0.85;
        this.sdToneEnv *= sdToneCoeff;
        this.sdNoiseEnv *= sdNoiseCoeff;
      }

      // 3. Analog Toms
      let tomOut = 0;
      for (let t = 0; t < 3; t++) {
        if (this.tomEnv[t] > 0.0005) {
          const f = this.tomBases[t] * (1 + this.tomPitchEnv[t] * 0.88);
          const dt = f / sampleRate;
          this.tomPh[t] = (this.tomPh[t] + dt) % 1;
          this.tomPh2[t] = (this.tomPh2[t] + dt * 1.56) % 1;
          const s1 = Math.sin(this.tomPh[t] * Math.PI * 2);
          const s2 = Math.sin(this.tomPh2[t] * Math.PI * 2);
          const body = Math.tanh((s1 * 0.86 + s2 * 0.24 * this.tomPitchEnv[t]) * 1.18) * this.tomEnv[t];
          const atkNoise = nWhite * this.tomClickEnv[t] * 0.28;
          tomOut += (body + atkNoise) * this.tomLvls[t];
          this.tomEnv[t] *= this.tomDecCoeffs[t];
          this.tomPitchEnv[t] *= tomPitchCoeff;
          this.tomClickEnv[t] *= tomClickCoeff;
        }
      }

      // 4. Rimshot & Clap
      let rsOut = 0;
      if (this.rsEnv > 0.0005) {
        this.rsPh1 = (this.rsPh1 + rsDt1) % 1;
        this.rsPh2 = (this.rsPh2 + rsDt2) % 1;
        this.rsPh3 = (this.rsPh3 + rsDt3) % 1;
        const rimSum =
          Math.sin(this.rsPh1 * Math.PI * 2) * 0.42 +
          Math.sin(this.rsPh2 * Math.PI * 2) * 0.55 +
          Math.sin(this.rsPh3 * Math.PI * 2) * 0.48;
        rsOut = asymSat(rimSum * this.rsEnv * 1.35, 1.0) * this.rsLevel * 0.65;
        this.rsEnv *= rsCoeff;
      }

      let cpOut = 0;
      if (this.cpTime >= 0 || this.cpTail > 1e-4) {
        let cpGate = 0;
        if (this.cpTime >= 0) {
          const ms = (this.cpTime / sampleRate) * 1000;
          if (ms < 36) cpGate = 1 - ((ms % 9.2) / 9.2);
          this.cpTime++;
          if (ms > 380) this.cpTime = -1;
        }
        this.cpTail *= cpTailCoeff;
        this.cpBp1 += (nWhite - this.cpBp1) * cpBp1Coeff;
        this.cpBp2 += (this.cpBp1 - this.cpBp2) * cpBp2Coeff;
        cpOut = (this.cpBp1 - this.cpBp2) * (cpGate * 1.4 + this.cpTail * 0.55) * this.cpLevel * 0.85;
      }

      // 5. Variable-Clock 6-bit ZOH R-2R DAC -> BA662 OTA VCA -> M5218 Reconstruction Filter
      let hatRaw = 0;
      if (this.chPos >= 0 && this.chEnv > 0.001) {
        if (Math.floor(this.chPos) < hatLen) {
          hatRaw += this.readPcmZoh(this.hatPcm, this.chPos) * this.chEnv * this.chLevel * 0.92;
          this.chPos += pcmBaseStep;
          this.chEnv *= chCoeff;
        } else {
          this.chPos = -1;
        }
      }
      if (this.ohPos >= 0 && this.ohEnv > 0.001) {
        if (Math.floor(this.ohPos) < hatLen) {
          hatRaw += this.readPcmZoh(this.hatPcm, this.ohPos) * this.ohEnv * this.ohLevel * 0.88;
          this.ohPos += pcmBaseStep;
          this.ohEnv *= ohCoeff;
        } else {
          this.ohPos = -1;
        }
      } else if (this.ohEnv <= 0.001) {
        this.ohPos = -1;
      }

      let hatOut = 0;
      if (hatRaw !== 0 || Math.abs(this.hatHp) > 1e-5 || Math.abs(this.hatLp) > 1e-5) {
        this.hatHp += (hatRaw - this.hatHp) * hatHpCoeff;
        const hatHpf = hatRaw - this.hatHp;
        this.hatLp += (hatHpf - this.hatLp) * hatLpCoeff;
        hatOut = asymSat(this.hatLp * 1.15, 1.0);
      }

      let cymRaw = 0;
      if (this.crPos >= 0 && this.crEnv > 0.002) {
        if (Math.floor(this.crPos) < crashLen) {
          cymRaw += this.readPcmZoh(this.crashPcm, this.crPos) * this.crEnv * this.crLevel * 0.85;
          this.crPos += crStep;
          this.crEnv *= crCoeff;
        } else {
          this.crPos = -1;
        }
      } else if (this.crEnv <= 0.002) {
        this.crPos = -1;
      }
      if (this.rdPos >= 0 && this.rdEnv > 0.002) {
        if (Math.floor(this.rdPos) < rideLen) {
          cymRaw += this.readPcmZoh(this.ridePcm, this.rdPos) * this.rdEnv * this.rdLevel * 0.85;
          this.rdPos += rdStep;
          this.rdEnv *= rdCoeff;
        } else {
          this.rdPos = -1;
        }
      } else if (this.rdEnv <= 0.002) {
        this.rdPos = -1;
      }

      let cymOut = 0;
      if (cymRaw !== 0 || Math.abs(this.cymHp) > 1e-5 || Math.abs(this.cymLp) > 1e-5) {
        this.cymHp += (cymRaw - this.cymHp) * cymHpCoeff;
        const cymHpf = cymRaw - this.cymHp;
        this.cymLp += (cymHpf - this.cymLp) * cymLpCoeff;
        cymOut = asymSat(this.cymLp * 1.1, 1.0);
      }

      const mix = bdOut + sdOut + tomOut + rsOut + cpOut + hatOut + cymOut;
      const out = softLimit(mix * this.masterVol);

      outL[i] += out;
      outR[i] += out;
    }
  }
}
