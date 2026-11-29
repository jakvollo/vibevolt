// Common DSP math utilities, analog nonlinearities, and vintage DAC quantizers

export const TWO_PI = Math.PI * 2;

export function clamp(x: number, min: number, max: number): number {
  return x >= min ? (x <= max ? x : max) : min;
}

export function lerp(a: number, b: number, t: number): number {
  return a + (b - a) * t;
}

const EXP2_LUT_SIZE = 2048;
const EXP2_LUT = new Float64Array(EXP2_LUT_SIZE + 1);
for (let i = 0; i <= EXP2_LUT_SIZE; i++) {
  EXP2_LUT[i] = Math.pow(2, i / EXP2_LUT_SIZE);
}

/**
 * High-precision (<0.0003 cents error) allocation-free 2^x for QuickJS real-time DSP.
 */
export function fastExp2(x: number): number {
  if (!(x > -126)) return x <= -126 ? 0 : 1;
  if (x >= 126) return 1e38;
  const fl = Math.floor(x);
  const pos = (x - fl) * EXP2_LUT_SIZE;
  const idx = pos >= EXP2_LUT_SIZE ? EXP2_LUT_SIZE - 1 : pos < 0 ? 0 : (pos | 0);
  const base = EXP2_LUT[idx];
  const val = base + (EXP2_LUT[idx + 1] - base) * (pos - idx);
  if (fl >= 0 && fl < 31) return val * (1 << fl);
  if (fl < 0 && fl > -31) return val / (1 << -fl);
  return val * Math.pow(2, fl);
}

export function midiToHz(midi: number): number {
  return 440 * fastExp2((midi - 69) * (1 / 12));
}

export function dbToGain(db: number): number {
  return fastExp2(db * 0.16609640474436812);
}

/**
 * C1-continuous Pade approximation of tanh(x), exact slope 1 at 0, saturates cleanly at +/-3.
 */
export function fastTanh(x: number): number {
  if (x <= -3) return -1;
  if (x >= 3) return 1;
  if (!(x > -3)) return 0;
  const x2 = x * x;
  return (x * (27 + x2)) / (27 + 9 * x2);
}

/**
 * Transparent safety limiter: 100% linear inside [-0.82, +0.82],
 * softly compresses peaks only above 0.82 to preserve pure schematic tone.
 */
export function softLimit(x: number): number {
  const ax = Math.abs(x);
  if (ax <= 0.82) return x;
  if (!Number.isFinite(ax)) return ax === Infinity ? (x < 0 ? -1 : 1) : 0;
  const over = ax - 0.82;
  const limited = 0.82 + (0.18 * over) / (0.18 + over);
  return x < 0 ? -limited : limited;
}

/**
 * Asymmetric diode/transistor saturation (models V35 and discrete CP3 stages).
 */
export function asymSat(x: number, drive = 1): number {
  const d = x * drive;
  if (d >= 0) {
    return fastTanh(d * 1.35) * 0.78;
  }
  return fastTanh(d * 0.95) * 1.02;
}

/**
 * Symmetric anti-parallel silicon diode pair soft clipping (SH LOL / LM13600 feedback).
 */
export function diodeClip(x: number, threshold = 0.7): number {
  const ax = Math.abs(x);
  if (ax < threshold * 0.5) return x;
  const excess = ax - threshold * 0.5;
  const compressed = threshold * 0.5 + (excess / (1 + excess / (threshold * 0.8)));
  return x >= 0 ? compressed : -compressed;
}

/**
 * PolyBLEP residual for band-limited waveform transitions (eliminates harsh digital aliasing).
 */
export function polyBlep(t: number, dt: number): number {
  if (dt <= 0) return 0;
  if (t < dt) {
    const x = t / dt;
    return x + x - x * x - 1;
  }
  if (t > 1 - dt) {
    const x = (t - 1) / dt;
    return x * x + x + x + 1;
  }
  return 0;
}

/**
 * Standard CCITT G.711 mu-law (mu=255) 8-bit encode -> decode roundtrip.
 * Models the AM6070 companding DAC used in the LeanDrum LM-V and LM-V1.
 */
const MU = 255;
const INV_LOG_1_PLUS_MU = 1 / Math.log(1 + MU);
const MU_LAW_DECODE = new Float32Array(128);
for (let i = 0; i < 128; i++) {
  MU_LAW_DECODE[i] = (Math.pow(1 + MU, i / 127) - 1) / MU;
}

export function muLawQuantize8Bit(sample: number): number {
  const s = clamp(sample, -1, 1);
  const sign = s < 0 ? -1 : 1;
  const absS = Math.abs(s);
  const qIdx = Math.round(Math.log(1 + MU * absS) * INV_LOG_1_PLUS_MU * 127) | 0;
  return sign * MU_LAW_DECODE[qIdx < 0 ? 0 : qIdx > 127 ? 127 : qIdx];
}

/**
 * 6-bit companded PCM quantizer (models 909 hi-hat/cymbal EPROM + DAC).
 */
const INV_LOG_32 = 1 / Math.log(32);
const PCM6_DECODE = new Float32Array(32);
for (let i = 0; i < 32; i++) {
  PCM6_DECODE[i] = (Math.pow(32, i / 31) - 1) / 31;
}

export function pcm6BitQuantize(sample: number): number {
  const s = clamp(sample, -1, 1);
  const sign = s < 0 ? -1 : 1;
  const absS = Math.abs(s);
  const qIdx = Math.round(Math.log(1 + 31 * absS) * INV_LOG_32 * 31) | 0;
  return sign * PCM6_DECODE[qIdx < 0 ? 0 : qIdx > 31 ? 31 : qIdx];
}

/**
 * Yahaha XD7 BA9221 + TC4066BP floating-point companding DAC emulation:
 * 12-bit mantissa + 3-bit shift exponent (0, 1, 2, 3 bits shift -> 15-bit dynamic range).
 */
export function dx7DacQuantize(sample: number, isMk2Clean: boolean): number {
  if (isMk2Clean) {
    // XD7 II / TX802 style 16-bit cleaner DAC
    const levels = 32767;
    return Math.round(clamp(sample, -1, 1) * levels) / levels;
  }
  const s = clamp(sample, -1, 1);
  const absS = Math.abs(s);
  if (absS < 1e-6) return 0;
  // Determine shift factor SF0..SF3 (1x, 2x, 4x, 8x expansion inside OPS before 12-bit DAC)
  let shift = 1;
  if (absS < 0.125) shift = 8;
  else if (absS < 0.25) shift = 4;
  else if (absS < 0.5) shift = 2;
  const expanded = clamp(s * shift, -1, 1);
  const mantissa = Math.round(expanded * 2047) / 2047;
  return mantissa / shift;
}

/**
 * Fast deterministic xorshift32 PRNG (allocation-free noise & analog drift).
 */
export class Xorshift32 {
  private state: number;

  constructor(seed = 0x13572468) {
    this.state = seed | 0 || 1;
  }

  nextFloat(): number {
    let x = this.state;
    x ^= x << 13;
    x ^= x >>> 17;
    x ^= x << 5;
    this.state = x;
    return ((x >>> 0) / 4294967296) * 2 - 1;
  }
}
