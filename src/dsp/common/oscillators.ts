import { Xorshift32, clamp, polyBlep } from './math.ts';

export type WaveShape = 'tri' | 'shark' | 'saw' | 'rev_saw' | 'square' | 'pulse' | 'wide_pulse';

/**
 * Band-limited variable-duty pulse wave using PolyBLEP residuals.
 */
export function bandlimitedPulse(phase: number, dt: number, pulseWidth = 0.5): number {
  const pw = clamp(pulseWidth, 0.04, 0.96);
  const raw = phase < pw ? 1 : -1;
  return raw + polyBlep(phase, dt) - polyBlep((phase - pw + 1) % 1, dt);
}

/**
 * Analog VCO with PolyBLEP anti-aliasing, Hard Sync support, Sharktooth (Minimooo Model V Tri+Saw),
 * and subtle analog RC curvature + thermal pitch drift.
 */
export class AnalogVco {
  phase = 0;
  lastDt = 0;
  out = 0;
  wrapped = false;
  private driftPhase = 0;
  private driftSeed: number;
  private driftSampleCtr = 0;
  private driftRatioCache = 1;

  constructor(seed = 1) {
    this.driftSeed = seed;
  }

  reset(phase = 0): void {
    this.phase = phase;
    this.lastDt = 0;
    this.out = 0;
    this.wrapped = false;
  }

  syncPhase(masterPhase: number, masterDt: number, slaveDt = this.lastDt): void {
    const after = masterDt > 1e-7 ? clamp(masterPhase / masterDt, 0, 1) : 0;
    this.phase = after * slaveDt;
    if (this.phase >= 1) this.phase -= Math.floor(this.phase);
  }

  /**
   * Zero-allocation sample step: writes output into this.out and this.wrapped.
   */
  processSample(
    freq: number,
    sampleRate: number,
    shape: WaveShape,
    pulseWidth = 0.5,
    driftAmount = 0,
    syncIn = false,
    syncMasterPhase = -1,
    syncMasterDt = 0
  ): number {
    let driftRatio = 1;
    if (driftAmount > 0) {
      this.driftPhase += (0.17 + (this.driftSeed % 7) * 0.03) / sampleRate;
      if (this.driftPhase >= 1) this.driftPhase -= 1;
      if ((this.driftSampleCtr++ & 7) === 0) {
        this.driftRatioCache =
          1 + Math.sin(this.driftPhase * Math.PI * 2 + this.driftSeed) * driftAmount * 0.0025;
      }
      driftRatio = this.driftRatioCache;
    }

    const dt = clamp((freq * driftRatio) / sampleRate, 0, 0.45);
    this.lastDt = dt;
    let wrapped = false;

    if (syncIn) {
      if (syncMasterPhase >= 0 && syncMasterDt > 1e-7) {
        const after = clamp(syncMasterPhase / syncMasterDt, 0, 1);
        this.phase = after * dt;
      } else {
        this.phase = 0;
      }
      if (this.phase >= 1) this.phase -= Math.floor(this.phase);
      wrapped = true;
    } else {
      this.phase += dt;
      if (this.phase >= 1) {
        this.phase -= 1;
        wrapped = true;
      }
    }

    const p = this.phase;
    const pw = clamp(pulseWidth, 0.04, 0.96);
    let out = 0;

    switch (shape) {
      case 'saw': {
        // Classic rising ramp with PolyBLEP anti-aliasing
        const raw = 2 * p - 1;
        out = raw - polyBlep(p, dt);
        break;
      }
      case 'rev_saw': {
        const raw = 1 - 2 * p;
        out = raw + polyBlep(p, dt);
        break;
      }
      case 'square': {
        const raw = p < 0.5 ? 1 : -1;
        out = raw + polyBlep(p, dt) - polyBlep((p + 0.5) % 1, dt);
        break;
      }
      case 'pulse': {
        out = bandlimitedPulse(p, dt, pw);
        break;
      }
      case 'wide_pulse': {
        out = bandlimitedPulse(p, dt, 0.25);
        break;
      }
      case 'tri': {
        // Zero-DC PolyBLAMP anti-aliased triangle across all frequencies
        let tri = 1 - 4 * Math.abs(Math.round(p - 0.25) - (p - 0.25));
        if (dt > 1e-5) {
          let d0 = p - 0.25;
          if (d0 > 0.5) d0 -= 1;
          else if (d0 < -0.5) d0 += 1;
          if (Math.abs(d0) < dt) {
            const x = 1 - Math.abs(d0) / dt;
            tri -= 2 * dt * x * x;
          }
          let d1 = p - 0.75;
          if (d1 > 0.5) d1 -= 1;
          else if (d1 < -0.5) d1 += 1;
          if (Math.abs(d1) < dt) {
            const x = 1 - Math.abs(d1) / dt;
            tri += 2 * dt * x * x;
          }
        }
        out = tri;
        break;
      }
      case 'shark': {
        // Minimooo Model V Sharktooth: rounded triangle + PolyBLEP falling sawtooth hybrid
        let tri = 1 - 4 * Math.abs(Math.round(p - 0.25) - (p - 0.25));
        if (dt > 1e-5) {
          let d0 = p - 0.25;
          if (d0 > 0.5) d0 -= 1;
          else if (d0 < -0.5) d0 += 1;
          if (Math.abs(d0) < dt) {
            const x = 1 - Math.abs(d0) / dt;
            tri -= 2 * dt * x * x;
          }
          let d1 = p - 0.75;
          if (d1 > 0.5) d1 -= 1;
          else if (d1 < -0.5) d1 += 1;
          if (Math.abs(d1) < dt) {
            const x = 1 - Math.abs(d1) / dt;
            tri += 2 * dt * x * x;
          }
        }
        const revSaw = 1 - 2 * p + polyBlep(p, dt);
        out = (tri * 0.48 + revSaw * 0.52) * 1.05;
        break;
      }
    }

    this.out = out;
    this.wrapped = wrapped;
    return out;
  }

  /**
   * Advances phase by freq/sampleRate and returns { out, wrapped }.
   * If syncIn is true, phase resets with subsample master phase accuracy when provided.
   */
  process(
    freq: number,
    sampleRate: number,
    shape: WaveShape,
    pulseWidth = 0.5,
    driftAmount = 0,
    syncIn = false,
    syncMasterPhase = -1,
    syncMasterDt = 0
  ): { out: number; wrapped: boolean } {
    this.processSample(freq, sampleRate, shape, pulseWidth, driftAmount, syncIn, syncMasterPhase, syncMasterDt);
    return { out: this.out, wrapped: this.wrapped };
  }
}

/**
 * Vuno-106 / Vuno-60 DCO:
 * Digital timer drives an analog ramp capacitor reset + flip-flop sub-oscillator.
 * Produces simultaneous saw, PWM pulse, and -1 octave PolyBLEP sub-square.
 */
export class VunoDco {
  private phase = 0;
  private subHalf = 0;
  saw = 0;
  pulse = 0;
  sub = 0;

  reset(): void {
    this.phase = 0;
    this.subHalf = 0;
    this.saw = 0;
    this.pulse = 0;
    this.sub = 0;
  }

  processSample(freq: number, sampleRate: number, pulseWidth: number): void {
    const dt = clamp(freq / sampleRate, 0, 0.45);
    this.phase += dt;
    if (this.phase >= 1) {
      this.phase -= 1;
      this.subHalf ^= 1;
    }

    const p = this.phase;
    // Slight RC charging curve characteristic of Vuno DCO analog integrator
    const curvedP = p * (0.94 + 0.06 * p);
    this.saw = (1 - 2 * curvedP) + polyBlep(p, dt);

    this.pulse = bandlimitedPulse(p, dt, pulseWidth);

    // Phase-locked -1 octave flip-flop square with PolyBLEP anti-aliasing
    const subPhase = (this.subHalf + p) * 0.5;
    const subDt = dt * 0.5;
    this.sub =
      (subPhase < 0.5 ? 1 : -1) + polyBlep(subPhase, subDt) - polyBlep((subPhase + 0.5) % 1, subDt);
  }

  process(
    freq: number,
    sampleRate: number,
    pulseWidth: number
  ): { saw: number; pulse: number; sub: number } {
    this.processSample(freq, sampleRate, pulseWidth);
    return { saw: this.saw, pulse: this.pulse, sub: this.sub };
  }
}

/**
 * Dual White + Pink noise generator (Paul Kellet's accurate -3dB/oct pinking filter).
 */
export class NoiseGenerator {
  private prng: Xorshift32;
  private b0 = 0;
  private b1 = 0;
  private b2 = 0;
  private b3 = 0;
  private b4 = 0;
  private b5 = 0;
  private b6 = 0;

  constructor(seed = 0x55aa3311) {
    this.prng = new Xorshift32(seed);
  }

  nextWhite(): number {
    return this.prng.nextFloat();
  }

  nextPink(): number {
    const white = this.prng.nextFloat();
    this.b0 = 0.99886 * this.b0 + white * 0.0555179;
    this.b1 = 0.99332 * this.b1 + white * 0.0750759;
    this.b2 = 0.96900 * this.b2 + white * 0.1538520;
    this.b3 = 0.86650 * this.b3 + white * 0.3104856;
    this.b4 = 0.55000 * this.b4 + white * 0.5329522;
    this.b5 = -0.7616 * this.b5 - white * 0.0168980;
    const pink = this.b0 + this.b1 + this.b2 + this.b3 + this.b4 + this.b5 + this.b6 + white * 0.5362;
    this.b6 = white * 0.115926;
    return clamp(pink * 0.11, -1, 1);
  }
}

export type LfoShape = 'tri' | 'sine' | 'saw' | 'rev_saw' | 'square' | 'sh';

/**
 * Multi-waveform analog LFO with Sample & Hold and optional delay fade-in.
 */
export class LfoOscillator {
  private phase = 0;
  private shValue = 0;
  private prng = new Xorshift32(0x99887766);

  reset(): void {
    this.phase = 0;
  }

  process(rateHz: number, sampleRate: number, shape: LfoShape): number {
    const dt = clamp(rateHz / sampleRate, 0, 0.25);
    this.phase += dt;
    if (this.phase >= 1) {
      this.phase -= 1;
      this.shValue = this.prng.nextFloat();
    }
    const p = this.phase;
    switch (shape) {
      case 'sine':
        return Math.sin(p * Math.PI * 2);
      case 'tri':
        return 1 - 4 * Math.abs(Math.round(p - 0.25) - (p - 0.25));
      case 'saw':
        return 2 * p - 1;
      case 'rev_saw':
        return 1 - 2 * p;
      case 'square':
        return p < 0.5 ? 1 : -1;
      case 'sh':
        return this.shValue;
      default:
        return this.shValue;
    }
  }
}
