import { clamp } from './math.ts';

export type EnvStage = 'idle' | 'hold' | 'attack' | 'decay' | 'sustain' | 'release';

/**
 * Analog RC-curve ADSR / HADSR Envelope Generator.
 * Models transistor/capacitor charge overshoot during Attack (target 1.3 -> clamp at 1.0)
 * and true exponential RC decay/release curves (matching CEM3310 / Vintage / Ladder contours).
 */
export class AnalogEnvelope {
  stage: EnvStage = 'idle';
  level = 0;
  private holdCounter = 0;
  private minGateCounter = 0;
  private releaseQueued = false;
  private lastSampleRate = 48000;
  private cAtkSr = -1;
  private cAtkVal = -1;
  private cAtkCoeff = 0;
  private cDecSr = -1;
  private cDecVal = -1;
  private cDecCoeff = 0;
  private cSusSr = -1;
  private cSusCoeff = 0;
  private cRelSr = -1;
  private cRelVal = -1;
  private cRelCoeff = 0;

  trigger(delayTimeSec = 0, sampleRate = this.lastSampleRate, holdMinGateSec = 0): void {
    const sr = sampleRate > 1000 ? sampleRate : this.lastSampleRate;
    this.releaseQueued = false;
    this.minGateCounter = holdMinGateSec > 0.0005 ? Math.floor(holdMinGateSec * sr) : 0;
    if (delayTimeSec > 0.0005) {
      this.stage = 'hold';
      this.holdCounter = Math.floor(delayTimeSec * sr);
    } else {
      this.holdCounter = 0;
      this.stage = 'attack';
    }
  }

  release(): void {
    if (this.stage === 'idle') return;
    if (this.minGateCounter > 0) {
      this.releaseQueued = true;
    } else {
      this.stage = 'release';
    }
  }

  reset(): void {
    this.stage = 'idle';
    this.level = 0;
    this.holdCounter = 0;
    this.minGateCounter = 0;
    this.releaseQueued = false;
  }

  process(
    sampleRate: number,
    attackSec: number,
    decaySec: number,
    sustain: number,
    releaseSec: number,
    curve: 'rc' | 'linear' = 'rc'
  ): number {
    this.lastSampleRate = sampleRate;
    if (this.minGateCounter > 0) {
      this.minGateCounter--;
      if (this.minGateCounter === 0 && this.releaseQueued && this.stage !== 'idle') {
        this.releaseQueued = false;
        this.stage = 'release';
      }
    }
    const sus = clamp(sustain, 0, 1);

    if (curve === 'linear') {
      switch (this.stage) {
        case 'idle':
          return 0;
        case 'hold':
          if (this.holdCounter > 0) this.holdCounter--;
          else this.stage = 'attack';
          return this.level;
        case 'attack': {
          const step = 1 / Math.max(1, Math.max(0.001, attackSec) * sampleRate);
          this.level += step;
          if (this.level >= 1.0) {
            this.level = 1.0;
            this.stage = 'decay';
          }
          return this.level;
        }
        case 'decay': {
          const step = 1 / Math.max(1, Math.max(0.002, decaySec) * sampleRate);
          if (this.level > sus) {
            this.level = Math.max(sus, this.level - step);
          } else {
            this.level = Math.min(sus, this.level + step);
          }
          if (Math.abs(this.level - sus) < 0.0002) {
            this.level = sus;
            this.stage = 'sustain';
          }
          return this.level;
        }
        case 'sustain':
          this.level += (sus - this.level) * Math.min(1, 200 / sampleRate);
          return this.level;
        case 'release': {
          const step = 1 / Math.max(1, Math.max(0.002, releaseSec) * sampleRate);
          this.level = Math.max(0, this.level - step);
          if (this.level <= 0.0001) {
            this.level = 0;
            this.stage = 'idle';
          }
          return this.level;
        }
      }
    }

    switch (this.stage) {
      case 'idle':
        return 0;

      case 'hold': {
        if (this.holdCounter > 0) {
          this.holdCounter--;
        } else {
          this.stage = 'attack';
        }
        return this.level;
      }

      case 'attack': {
        const atk = Math.max(0.001, attackSec);
        if (this.cAtkVal !== atk || this.cAtkSr !== sampleRate) {
          this.cAtkVal = atk;
          this.cAtkSr = sampleRate;
          this.cAtkCoeff = 1 - Math.exp(-1.52 / (atk * sampleRate));
        }
        // RC charging toward 1.28V so crossing 1.0V has real punchy analog slope
        this.level += (1.28 - this.level) * this.cAtkCoeff;
        if (this.level >= 1.0) {
          this.level = 1.0;
          this.stage = 'decay';
        }
        return this.level;
      }

      case 'decay': {
        const dec = Math.max(0.002, decaySec);
        if (this.cDecVal !== dec || this.cDecSr !== sampleRate) {
          this.cDecVal = dec;
          this.cDecSr = sampleRate;
          this.cDecCoeff = 1 - Math.exp(-4.5 / (dec * sampleRate));
        }
        this.level += (sus - this.level) * this.cDecCoeff;
        if (Math.abs(this.level - sus) < 0.0002) {
          this.level = sus;
          this.stage = 'sustain';
        }
        return this.level;
      }

      case 'sustain': {
        if (this.cSusSr !== sampleRate) {
          this.cSusSr = sampleRate;
          this.cSusCoeff = 1 - Math.exp(-10 / (0.05 * sampleRate));
        }
        this.level += (sus - this.level) * this.cSusCoeff;
        return this.level;
      }

      case 'release': {
        const rel = Math.max(0.002, releaseSec);
        if (this.cRelVal !== rel || this.cRelSr !== sampleRate) {
          this.cRelVal = rel;
          this.cRelSr = sampleRate;
          this.cRelCoeff = 1 - Math.exp(-4.5 / (rel * sampleRate));
        }
        this.level += (0 - this.level) * this.cRelCoeff;
        if (this.level < 0.00015) {
          this.level = 0;
          this.stage = 'idle';
        }
        return this.level;
      }
    }
  }
}
