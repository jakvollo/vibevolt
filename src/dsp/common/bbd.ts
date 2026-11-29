import { Xorshift32, clamp, fastTanh } from './math.ts';

/**
 * Vuno-106 / Vuno-60 MN3009 Bucket Brigade Device (BBD) Stereo Chorus.
 * Models dual anti-phase modulated delay lines, BBD band-limiting (~10 kHz LPF),
 * and the unmistakable subtle analog BBD clock hiss.
 */
export class Mn3009BbdChorus {
  private bufL: Float32Array;
  private bufR: Float32Array;
  private bufMask: number;
  private writePos = 0;
  private lfoPhase = 0;
  private lpL = 0;
  private lpR = 0;
  private prng = new Xorshift32(0x4242106);
  private cachedSr = -1;
  private lpCoeff = 0;
  outL = 0;
  outR = 0;

  constructor(maxSamples = 2048) {
    // Power of two ring buffer
    const size = 1 << Math.ceil(Math.log2(maxSamples));
    this.bufL = new Float32Array(size);
    this.bufR = new Float32Array(size);
    this.bufMask = size - 1;
  }

  reset(): void {
    this.bufL.fill(0);
    this.bufR.fill(0);
    this.lpL = 0;
    this.lpR = 0;
    this.lfoPhase = 0;
    this.outL = 0;
    this.outR = 0;
  }

  /**
   * mode: 0 = Off, 1 = Mode I, 2 = Mode II, 3 = Mode I+II
   */
  processStereo(
    input: number,
    sampleRate: number,
    mode: number,
    noiseEnabled = true
  ): void {
    if (mode === 0) {
      this.outL = input;
      this.outR = input;
      return;
    }

    let rateHz = 0.513;
    let minDelayMs = 1.66;
    let maxDelayMs = 5.35;

    if (mode === 2) {
      rateHz = 0.863;
      minDelayMs = 1.54;
      maxDelayMs = 5.50;
    } else if (mode === 3) {
      rateHz = 9.75;
      minDelayMs = 2.25;
      maxDelayMs = 4.15;
    }

    this.lfoPhase += rateHz / sampleRate;
    if (this.lfoPhase >= 1) this.lfoPhase -= 1;

    // Triangle wave LFO [0..1] (dual anti-phase clock modulation of left & right MN3009 chips)
    const tri = 1 - Math.abs(2 * this.lfoPhase - 1);
    const triInv = 1 - tri;

    const delaySamplesL = ((minDelayMs + tri * (maxDelayMs - minDelayMs)) * 0.001) * sampleRate;
    const delaySamplesR = ((minDelayMs + triInv * (maxDelayMs - minDelayMs)) * 0.001) * sampleRate;

    // Subtle MN3009 analog BBD hiss (-68 dB) + warm BBD saturation
    const hiss = noiseEnabled ? this.prng.nextFloat() * 0.00042 : 0;
    const driven = fastTanh((input + hiss) * 0.96);

    this.bufL[this.writePos] = driven;
    this.bufR[this.writePos] = driven;

    const wetL = this.readInterp(this.bufL, delaySamplesL);
    const wetR = this.readInterp(this.bufR, delaySamplesR);

    if (this.cachedSr !== sampleRate) {
      this.cachedSr = sampleRate;
      this.lpCoeff = 1 - Math.exp((-2 * Math.PI * 6800) / sampleRate);
    }
    this.lpL += (wetL - this.lpL) * this.lpCoeff;
    this.lpR += (wetR - this.lpR) * this.lpCoeff;

    this.writePos = (this.writePos + 1) & this.bufMask;

    const dryGain = 0.72;
    const wetGain = 0.64;
    this.outL = clamp(input * dryGain + this.lpL * wetGain, -1.2, 1.2);
    this.outR = clamp(input * dryGain + this.lpR * wetGain, -1.2, 1.2);
  }

  process(
    input: number,
    sampleRate: number,
    mode: number,
    noiseEnabled = true
  ): [number, number] {
    this.processStereo(input, sampleRate, mode, noiseEnabled);
    return [this.outL, this.outR];
  }

  private readInterp(buf: Float32Array, delaySamples: number): number {
    const readPos = this.writePos - delaySamples;
    const idx0 = Math.floor(readPos);
    const frac = readPos - idx0;
    const i0 = idx0 & this.bufMask;
    const i1 = (idx0 + 1) & this.bufMask;
    return buf[i0] + (buf[i1] - buf[i0]) * frac;
  }
}
