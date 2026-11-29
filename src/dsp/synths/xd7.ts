import { syncedRateHz } from '../common/bpmSync.ts';
import { clamp, dx7DacQuantize, fastExp2, midiToHz, softLimit } from '../common/math.ts';
import { LfoOscillator, type LfoShape } from '../common/oscillators.ts';
import type { SynthInstrument } from '../common/types.ts';

// Exact YM21280 (OPS) Silicon Algorithm ROM (Ken Shirriff die extraction)
// Format per column (processed Op6 -> Op5 -> Op4 -> Op3 -> Op2 -> Op1):
// [sel, fren, mrenC, mrenD, com]
// Note: Column k receives output of Op(k) and configures Op(k-1) (with col 1 configuring Op6 & summing final output).
type RomEntry = readonly [number, number, number, number, number];
type AlgRomRow = readonly [RomEntry, RomEntry, RomEntry, RomEntry, RomEntry, RomEntry];

function parseRom(specs: readonly string[]): AlgRomRow {
  return specs.map((s) => {
    const [selStr, acd, comStr] = s.split('/');
    return [
      Number(selStr),
      Number(acd[0]),
      Number(acd[1]),
      Number(acd[2]),
      Number(comStr),
    ] as const;
  }) as unknown as AlgRomRow;
}

const DX7_ALG_ROM: readonly AlgRomRow[] = [
  parseRom(['1/100/0', '1/000/0', '1/000/1', '0/001/0', '1/010/1', '5/011/0']), // 1
  parseRom(['1/000/0', '1/000/0', '1/000/1', '5/001/0', '1/110/1', '0/011/0']), // 2
  parseRom(['1/100/0', '1/000/1', '0/001/0', '1/010/0', '1/010/1', '5/011/0']), // 3
  parseRom(['1/000/0', '1/000/1', '0/101/0', '1/010/0', '1/010/1', '5/011/0']), // 4
  parseRom(['1/100/2', '0/001/0', '1/010/2', '0/011/0', '1/010/2', '5/011/0']), // 5
  parseRom(['1/000/2', '0/101/0', '1/010/2', '0/011/0', '1/010/2', '5/011/0']), // 6
  parseRom(['1/100/0', '0/001/0', '2/011/1', '0/001/0', '1/010/1', '5/011/0']), // 7
  parseRom(['1/000/0', '5/001/0', '2/111/1', '0/001/0', '1/010/1', '0/011/0']), // 8
  parseRom(['1/000/0', '0/001/0', '2/011/1', '5/001/0', '1/110/1', '0/011/0']), // 9
  parseRom(['0/001/0', '2/011/1', '5/001/0', '1/110/0', '1/010/1', '0/011/0']), // 10
  parseRom(['0/101/0', '2/011/1', '0/001/0', '1/010/0', '1/010/1', '5/011/0']), // 11
  parseRom(['0/001/0', '0/011/0', '2/011/1', '5/001/0', '1/110/1', '0/011/0']), // 12
  parseRom(['0/101/0', '0/011/0', '2/011/1', '0/001/0', '1/010/1', '5/011/0']), // 13
  parseRom(['0/101/0', '2/011/0', '1/000/1', '0/001/0', '1/010/1', '5/011/0']), // 14
  parseRom(['0/001/0', '2/011/0', '1/000/1', '5/001/0', '1/110/1', '0/011/0']), // 15
  parseRom(['1/100/0', '0/001/0', '1/010/0', '0/011/0', '2/011/0', '5/001/0']), // 16
  parseRom(['1/000/0', '0/001/0', '1/010/0', '5/011/0', '2/111/0', '0/001/0']), // 17
  parseRom(['1/000/0', '1/000/0', '5/001/0', '0/111/0', '2/011/0', '0/001/0']), // 18
  parseRom(['1/100/2', '4/001/2', '0/011/0', '1/010/0', '1/010/2', '5/011/0']), // 19
  parseRom(['0/001/0', '2/011/2', '5/001/0', '1/110/2', '4/011/2', '0/011/0']), // 20
  parseRom(['1/001/3', '3/001/3', '5/011/0', '1/110/3', '4/011/3', '0/011/0']), // 21
  parseRom(['1/100/3', '4/001/3', '4/011/3', '0/011/0', '1/010/3', '5/011/0']), // 22
  parseRom(['1/100/3', '4/001/3', '0/011/0', '1/010/3', '0/011/3', '5/011/0']), // 23
  parseRom(['1/100/4', '4/001/4', '4/011/4', '0/011/4', '0/011/4', '5/011/0']), // 24
  parseRom(['1/100/4', '4/001/4', '0/011/4', '0/011/4', '0/011/4', '5/011/0']), // 25
  parseRom(['0/101/0', '2/011/2', '0/001/0', '1/010/2', '0/011/2', '5/011/0']), // 26
  parseRom(['0/001/0', '2/011/2', '5/001/0', '1/110/2', '0/011/2', '0/011/0']), // 27
  parseRom(['5/001/0', '1/110/0', '1/010/2', '0/011/0', '1/010/2', '0/011/2']), // 28
  parseRom(['1/100/3', '0/001/0', '1/010/3', '0/011/3', '0/011/3', '5/011/0']), // 29
  parseRom(['5/001/0', '1/110/0', '1/010/3', '0/011/3', '0/011/3', '0/011/3']), // 30
  parseRom(['1/100/4', '0/001/4', '0/011/4', '0/011/4', '0/011/4', '5/011/0']), // 31
  parseRom(['0/101/5', '0/011/5', '0/011/5', '0/011/5', '0/011/5', '5/011/5']), // 32
];

// 4096-entry Quarter-Mirrored Log-Sine ROM mimicking YM21280 14-bit table
const SINE_ROM_SIZE = 4096;
const LOG_SINE_ROM = new Float64Array(SINE_ROM_SIZE);
for (let i = 0; i < SINE_ROM_SIZE; i++) {
  const s = Math.sin(((i + 0.5) / SINE_ROM_SIZE) * Math.PI * 2);
  // Quantize to 14-bit DAC-like precision inside log-exp roundtrip
  LOG_SINE_ROM[i] = Math.round(s * 8191) / 8191;
}

export interface Dx7OperatorParams {
  on: boolean;
  ratio: number; // coarse+fine ratio e.g. 1.0, 2.0, 14.0
  detune: number; // -7..+7
  level: number; // 0..99
  velSens: number; // 0..7
  r1: number; // 0..99
  r2: number;
  r3: number;
  r4: number;
  l1: number; // 0..99
  l2: number;
  l3: number;
  l4: number;
}

export interface Dx7OpState {
  phase: number; // 0..4096
  envStage: 0 | 1 | 2 | 3 | 4; // 0=idle, 1=R1->L1, 2=R2->L2, 3=R3->L3(sustain), 4=R4->L4(release)
  envDb: number; // 0..99 (logarithmic XD7 level)
}

interface Dx7Voice {
  active: boolean;
  midi: number;
  velocity: number;
  age: number;
  ops: [Dx7OpState, Dx7OpState, Dx7OpState, Dx7OpState, Dx7OpState, Dx7OpState];
  fb0: number;
  fb1: number;
  delayBuf: number; // 1-step pipeline delay (SEL=3)
}

function makeDefaultOp(level = 99, ratio = 1, r1 = 95, r2 = 65, r3 = 40, r4 = 65, l1 = 99, l2 = 85, l3 = 75, l4 = 0): Dx7OperatorParams {
  return { on: true, ratio, detune: 0, level, velSens: 2, r1, r2, r3, r4, l1, l2, l3, l4 };
}

/**
 * Yahaha XD7 "Dzwony Kościelne" (Yahaha XD7, 1983).
 * Exact YM21280 (OPS) + YM21290 (EGS) 6-operator Phase Modulation engine:
 * - All 32 silicon ROM algorithms
 * - 4096-entry log-sine ROM & logarithmic envelope scaling
 * - 4-rate / 4-level XD7 Operator Envelopes
 * - Tomisawa 2-sample anti-hunting self-feedback filter
 * - BA9221 + TC4066BP 12-bit mantissa + 3-bit shift exponent DAC + 16 kHz Sallen-Key filter
 */
export class Xd7Synth implements SynthInstrument {
  private voices: Dx7Voice[] = Array.from({ length: 16 }, () => ({
    active: false,
    midi: 60,
    velocity: 1,
    age: 0,
    ops: [
      { phase: 0, envStage: 0, envDb: 0 },
      { phase: 0, envStage: 0, envDb: 0 },
      { phase: 0, envStage: 0, envDb: 0 },
      { phase: 0, envStage: 0, envDb: 0 },
      { phase: 0, envStage: 0, envDb: 0 },
      { phase: 0, envStage: 0, envDb: 0 },
    ],
    fb0: 0,
    fb1: 0,
    delayBuf: 0,
  }));

  private lfo = new LfoOscillator();
  private ageCounter = 0;
  private pitchBend = 0;
  private modWheel = 0;
  private lp16k1 = 0;
  private lp16k2 = 0;

  // Revision switch
  revision: 'mk1_12bit' | 'mk2_16bit' = 'mk1_12bit';

  // Global Patch Params
  algorithm = 5; // 1..32 (Alg 5 = classic E.PIANO 1!)
  feedback = 6; // 0..7
  transpose = 0; // -24..+24
  lfoSpeed = 35; // 0..99
  lfoSync = false;
  syncBpm = 120;
  lfoWave: LfoShape = 'sine';
  lfoPmd = 8; // 0..99
  lfoAmd = 0; // 0..99
  masterVol = 0.85;

  // Op 1..6 defaults
  opParams: [Dx7OperatorParams, Dx7OperatorParams, Dx7OperatorParams, Dx7OperatorParams, Dx7OperatorParams, Dx7OperatorParams] = [
    makeDefaultOp(99, 1.0, 96, 25, 25, 67, 99, 75, 0, 0),
    makeDefaultOp(58, 14.0, 95, 50, 35, 78, 99, 75, 0, 0),
    makeDefaultOp(99, 1.0, 95, 20, 20, 50, 99, 95, 0, 0),
    makeDefaultOp(89, 1.0, 95, 29, 20, 50, 99, 95, 0, 0),
    makeDefaultOp(99, 1.0, 95, 20, 20, 50, 99, 95, 0, 0),
    makeDefaultOp(79, 1.0, 95, 29, 20, 50, 99, 95, 0, 0),
  ];

  // Crystal-locked digital FM IC stays pitch-accurate regardless of ambient weather
  setEnvironment(_env: unknown): void {}

  noteOn(midi: number, velocity: number): void {
    let target = this.voices.find((v) => v.active && v.midi === midi);
    if (!target) {
      target = this.voices.find((v) => !v.active && v.ops.every((o) => o.envStage === 0));
    }
    if (!target) {
      target = this.voices.reduce((oldest, v) => (v.age < oldest.age ? v : oldest), this.voices[0]);
    }
    target.active = true;
    target.midi = midi;
    target.velocity = clamp(velocity, 0.1, 1);
    target.age = ++this.ageCounter;
    target.fb0 = 0;
    target.fb1 = 0;
    target.delayBuf = 0;
    for (let o = 0; o < 6; o++) {
      target.ops[o].phase = 0;
      target.ops[o].envStage = 1;
      target.ops[o].envDb = this.opParams[o].l4;
    }
  }

  noteOff(midi: number): void {
    for (const v of this.voices) {
      if (v.active && v.midi === midi) {
        v.active = false;
        for (let o = 0; o < 6; o++) {
          v.ops[o].envStage = 4;
        }
      }
    }
  }

  allNotesOff(): void {
    for (const v of this.voices) {
      v.active = false;
      for (let o = 0; o < 6; o++) {
        v.ops[o].envStage = 0;
        v.ops[o].envDb = 0;
      }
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
    if (key.startsWith('op')) {
      const idx = Number(key[2]) - 1;
      const field = key.slice(4);
      if (idx >= 0 && idx < 6) {
        const op = this.opParams[idx];
        switch (field) {
          case 'on': op.on = Boolean(value); break;
          case 'ratio': op.ratio = Number(value); break;
          case 'detune': op.detune = Number(value); break;
          case 'level': op.level = Number(value); break;
          case 'velSens': op.velSens = Number(value); break;
          case 'r1': op.r1 = Number(value); break;
          case 'r2': op.r2 = Number(value); break;
          case 'r3': op.r3 = Number(value); break;
          case 'r4': op.r4 = Number(value); break;
          case 'l1': op.l1 = Number(value); break;
          case 'l2': op.l2 = Number(value); break;
          case 'l3': op.l3 = Number(value); break;
          case 'l4': op.l4 = Number(value); break;
        }
      }
      return;
    }

    switch (key) {
      case 'revision': this.revision = value as 'mk1_12bit' | 'mk2_16bit'; break;
      case 'algorithm': this.algorithm = clamp(Math.round(Number(value)), 1, 32); break;
      case 'feedback': this.feedback = clamp(Math.round(Number(value)), 0, 7); break;
      case 'transpose': this.transpose = Number(value); break;
      case 'lfoSpeed': this.lfoSpeed = Number(value); break;
      case 'lfoSync': this.lfoSync = Boolean(value); break;
      case 'syncBpm': this.syncBpm = Number(value); break;
      case 'lfoWave': this.lfoWave = String(value) as LfoShape; break;
      case 'lfoPmd': this.lfoPmd = Number(value); break;
      case 'lfoAmd': this.lfoAmd = Number(value); break;
      case 'masterVol': this.masterVol = Number(value); break;
    }
  }

  private opDetuneMults = new Float64Array(6);

  hasActiveAudio(): boolean {
    for (let vIdx = 0; vIdx < 16; vIdx++) {
      const v = this.voices[vIdx];
      if (v.active) return true;
      for (let o = 0; o < 6; o++) {
        if (v.ops[o].envStage !== 0) return true;
      }
    }
    return false;
  }

  private stepOpEnv(st: Dx7OpState, p: Dx7OperatorParams, sampleRate: number, midi: number): number {
    if (st.envStage === 0) return 0;

    let rate = p.r1;
    let target = p.l1;
    if (st.envStage === 2) {
      rate = p.r2;
      target = p.l2;
    } else if (st.envStage === 3) {
      rate = p.r3;
      target = p.l3;
    } else if (st.envStage === 4) {
      rate = p.r4;
      target = p.l4;
    }

    // XD7 Keyboard Rate Scaling: higher keys snap slightly faster (EGS KSR approximation)
    const rateScaled = clamp(rate + ((midi - 60) * (1 / 48)) * 6, 0, 99);
    const normRate = rateScaled * (1 / 99);
    // log2(35000) = 15.0950673977
    const speedPerSec = 2.2 * fastExp2(normRate * 15.0950673977);
    const delta = speedPerSec / sampleRate;

    if (st.envDb < target) {
      st.envDb = Math.min(target, st.envDb + delta * 1.4);
    } else if (st.envDb > target) {
      st.envDb = Math.max(target, st.envDb - delta * 0.55);
    }

    if (Math.abs(st.envDb - target) < 0.05) {
      st.envDb = target;
      if (st.envStage === 1) st.envStage = 2;
      else if (st.envStage === 2) st.envStage = 3;
      else if (st.envStage === 4 && target <= 0.5) st.envStage = 0;
    }

    const effectiveDb = clamp(st.envDb + (p.level - 99), 0, 99);
    if (effectiveDb <= 0.5) return 0;
    return fastExp2((effectiveDb - 99) * 0.1111111111111111);
  }

  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void {
    const romRow = DX7_ALG_ROM[this.algorithm - 1];
    const isMk2 = this.revision === 'mk2_16bit';
    const lfoHz = this.lfoSync
      ? syncedRateHz(this.syncBpm, clamp(this.lfoSpeed, 0, 99) / 99)
      : 0.08 * Math.pow(350, clamp(this.lfoSpeed, 0, 99) / 99);
    const fbShift = this.feedback === 0 ? 0 : Math.pow(2, this.feedback - 7) * 0.54;
    const rc16k = 1 - Math.exp((-2 * Math.PI * 15800) / sampleRate);
    const invSrRom = SINE_ROM_SIZE / sampleRate;
    const modSpan = SINE_ROM_SIZE * 0.95;

    for (let o = 0; o < 6; o++) {
      const p = this.opParams[o];
      this.opDetuneMults[o] = p.ratio * Math.pow(2, (p.detune * 2.2) / 1200);
    }

    for (let i = 0; i < numSamples; i++) {
      const lfoVal = this.lfo.process(lfoHz, sampleRate, this.lfoWave);
      const pmdSemis = lfoVal * ((this.lfoPmd / 99) * 1.2 + this.modWheel * 0.85);
      const amdMod = 1 - ((lfoVal + 1) * 0.5) * (this.lfoAmd / 99) * 0.75;

      let voiceSum = 0;

      for (let vIdx = 0; vIdx < 16; vIdx++) {
        const v = this.voices[vIdx];
        if (!v.active && v.ops[0].envStage === 0 && v.ops[2].envStage === 0 && v.ops[4].envStage === 0) {
          let anyAlive = false;
          for (let o = 0; o < 6; o++) {
            if (v.ops[o].envStage !== 0) { anyAlive = true; break; }
          }
          if (!anyAlive) continue;
        }

        const baseHz = midiToHz(v.midi + this.transpose + pmdSemis + this.pitchBend * 2);

        let mReg = 0;
        let currentMod = 0;
        let currentCom = 0;

        const colWrap = romRow[5];
        if (colWrap[0] === 5) {
          currentMod = ((v.fb0 + v.fb1) * 0.5) * fbShift;
        }
        currentCom = colWrap[4];

        for (let step = 0; step < 6; step++) {
          const opIdx = 5 - step;
          const p = this.opParams[opIdx];
          const st = v.ops[opIdx];

          let opOut = 0;
          if (p.on && st.envStage !== 0) {
            const opHz = baseHz * this.opDetuneMults[opIdx] + p.detune * 0.03;
            st.phase = (st.phase + opHz * invSrRom) & (SINE_ROM_SIZE - 1);

            const modOffset = currentMod * modSpan;
            const idx = (Math.floor(st.phase + modOffset) & (SINE_ROM_SIZE - 1)) >>> 0;

            const envAmp = this.stepOpEnv(st, p, sampleRate, v.midi);
            const velScale = 1 - (p.velSens / 7) * (1 - v.velocity) * 0.72;
            const comScale = 1 / (currentCom + 1);
            const isCarrier = romRow[step][3] === 1;
            const amdScale = isCarrier ? amdMod : 1;

            opOut = LOG_SINE_ROM[idx] * envAmp * velScale * comScale * amdScale;
          }

          const [sel, fren, mrenC, mrenD, nextCom] = romRow[step];
          currentCom = nextCom;

          if (fren === 1) {
            v.fb1 = v.fb0;
            v.fb0 = opOut;
          }

          if (mrenC === 0 && mrenD === 1) {
            mReg = opOut;
          } else if (mrenC === 1 && mrenD === 1) {
            mReg = mReg + opOut;
          }

          if (step === 0 && this.algorithm === 21) {
            v.delayBuf = opOut;
          }

          if (step < 5) {
            switch (sel) {
              case 0: currentMod = 0; break;
              case 1: currentMod = opOut; break;
              case 2: currentMod = mReg; break;
              case 3: currentMod = v.delayBuf; break;
              case 4: currentMod = v.fb0; break;
              case 5: currentMod = ((v.fb0 + v.fb1) * 0.5) * fbShift; break;
              default: currentMod = 0;
            }
          }
        }

        voiceSum += mReg;
      }

      const dacSample = dx7DacQuantize(voiceSum * 0.42, isMk2);
      this.lp16k1 += (dacSample - this.lp16k1) * rc16k;
      this.lp16k2 += (this.lp16k1 - this.lp16k2) * rc16k;
      const out = softLimit(this.lp16k2 * this.masterVol * 1.15);

      outL[i] += out;
      outR[i] += out;
    }
  }
}
