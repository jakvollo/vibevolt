import { clampBpm, syncedDelaySec, syncedRateHz } from '../common/bpmSync.ts';
import { clamp, dbToGain, fastTanh, softLimit } from '../common/math.ts';

export type DriveModelId =
  | 'tape_1073'
  | 'tar_dist'
  | 'ivanez_808'
  | 'big_muv'
  | 'gross_dsv'
  | 'alone_ventaur'
  | 'vuzz_face'
  | 'gross_hmv'
  | 'tube_amp'
  | 'west_fold'
  | 'vpc60_12';

export type ModModelId =
  | 'chorus'
  | 'dimension_v'
  | 'ensemble'
  | 'vutron_2phase'
  | 'small_stone_vaser'
  | 'flanger';

export type DelayModelId =
  | 'space_vibe_201'
  | 'memory_van_vvd'
  | 'p3_evoplex'
  | 'duck_2290'
  | 'oil_container'
  | 'digital';

export type ReverbModelId =
  | 'hall_224'
  | 'plate_140'
  | 'spring_tank_3'
  | 'vrs_room'
  | 'shimmer_verb';

export type EqModelId = 'console_4000v' | 'vqp1a_tube' | 'eq_550v';
export type CompModelId = 'vbus_vca' | 'lava_opto' | 'v176_fet';

/**
 * Circuit-Modeled Studio Master & Channel FX Rack:
 * 1. Analog Saturation / Stompbox Drive (1073 Vape, TAR, VS-808, Large Muffin, GROSS DS-V, Clown Ventaur, Vuzz Face, GROSS HM-V, Triode Tube, Wavefolder, VPC60 12-bit)
 * 2. Vintage Analog Modulation (GROSS CE-V Chorus, Dimension V, Volina 3-Phase Ensemble, Moot Ron 2Phase, Pebble Vaser, VXR Flanger)
 * 3. Vintage Delays (Space Vibe 201 3-Head Tape, Deluxe Memory Van VVD MN3005, V3 Evoplex, 2290 Duck Delay Dynamic Ducking, Oil Container)
 * 4. Schematic-Modeled Reverbs (224 Concert Hall Dattorro Hall, 140 Steel Plate, 3-Spring Tank Dispersive 3-Spring, VRS Wood Room, Shimmer)
 * 5. Studio Console EQ (4000V, VQP1A Tube Trick, 550 Proportion V Prop-Q) + Bus Comp (Console G, LA-VA Dual-Release Opto, V176 FET)
 */
export class MasterFxRack {
  // 1. Drive / Saturation
  driveEnabled = false;
  driveModel: DriveModelId = 'tape_1073';
  driveAmount = 0.18;
  driveTone = 0.65;
  driveBias = 0.5;
  driveMix = 0.45;
  private driveLpL = 0;
  private driveLpR = 0;
  private driveHpL = 0;
  private driveHpR = 0;
  private driveToneLpL = 0;
  private driveToneLpR = 0;
  private driveSlewL = 0;
  private driveSlewR = 0;
  private driveHmLpL = 0;
  private driveHmLpR = 0;
  private driveHmBpL = 0;
  private driveHmBpR = 0;
  private driveFuzzEnvL = 0;
  private driveFuzzEnvR = 0;
  private lofiHoldL = 0;
  private lofiHoldR = 0;
  private lofiCounter = 0;

  // 2. Vintage Modulation
  syncBpm = 120;
  modEnabled = false;
  modMode: ModModelId = 'chorus';
  modRate = 0.28;
  modRateSync = false;
  modDepth = 0.45;
  modFeedback = 0.35;
  modMix = 0.45;
  private modBufL: Float32Array | null = null;
  private modBufR: Float32Array | null = null;
  private readonly modMask = 4095;
  private modWrite = 0;
  private modLfo = 0;
  private modLfo2 = 0;
  private modFbL = 0;
  private modFbR = 0;
  private modBbdLpL = 0;
  private modBbdLpR = 0;
  private phaserL = new Float64Array(6);
  private phaserR = new Float64Array(6);
  private phaserGL = -0.7;
  private phaserGR = -0.7;

  // 3. Iconic Delay
  delayEnabled = false;
  delayModel: DelayModelId = 'space_vibe_201';
  delayTimeL = 0.375;
  delayTimeLSync = false;
  delayTimeR = 0.5;
  delayTimeRSync = false;
  delayPingPong = true;
  delayFeedback = 0.38;
  delayDamp = 0.55;
  delayFlutter = 0.18;
  delayMix = 0.24;
  private dlyBufL: Float32Array | null = null;
  private dlyBufR: Float32Array | null = null;
  private readonly dlyLen = 262144;
  private dlyWrite = 0;
  private dlyLpL = 0;
  private dlyLpR = 0;
  private dlyHpL = 0;
  private dlyHpR = 0;
  private dlyBumpL = 0;
  private dlyBumpR = 0;
  private dlyWowPhase = 0;
  private dlyFlutterPhase = 0;
  private dlyDuckEnv = 0;

  // 4. Schematic-Accurate Reverb
  reverbEnabled = false;
  reverbModel: ReverbModelId = 'hall_224';
  reverbPreDelay = 0.018;
  reverbSize = 0.62;
  reverbDecay = 0.65;
  reverbDamp = 0.45;
  reverbWidth = 0.85;
  reverbMix = 0.28;

  private preDelayBufL: Float32Array | null = null;
  private preDelayBufR: Float32Array | null = null;
  private preWrite = 0;

  // 8-channel FDN (VRS Wood Room)
  private readonly fdnBaseLens = [1499, 1789, 2087, 2393, 2741, 3109, 3499, 3917];
  private fdnBufs: Float32Array[] | null = null;
  private fdnTaps = new Float64Array(8);
  private fdnWrites = new Int32Array(8);
  private fdnDampStates = new Float64Array(8);
  private revLfo = 0;

  // Dattorro Figure-8 Tank (224 Concert Hall / 140 Steel Plate / Shimmer)
  private datDiffL: Float32Array[] | null = null;
  private datDiffR: Float32Array[] | null = null;
  private readonly datDiffLens = [142, 107, 379, 277];
  private datDiffWL = new Int32Array(4);
  private datDiffWR = new Int32Array(4);
  private datTankApA1: Float32Array | null = null;
  private datTankApA2: Float32Array | null = null;
  private datTankApB1: Float32Array | null = null;
  private datTankApB2: Float32Array | null = null;
  private datTankDelA1: Float32Array | null = null;
  private datTankDelA2: Float32Array | null = null;
  private datTankDelB1: Float32Array | null = null;
  private datTankDelB2: Float32Array | null = null;
  private datWrite = 0;
  private readonly datMask = 16383;
  private datLpA = 0;
  private datLpB = 0;
  private datDcA = 0;
  private datDcB = 0;

  // +12st Shimmer Dual-Grain Pitch Shifter for Shimmer
  private shimBufL: Float32Array | null = null;
  private shimBufR: Float32Array | null = null;
  private shimWrite = 0;
  private shimPhase = 0;
  private shimPhase2 = 0;

  // 3-Spring Tank 3-Spring Dispersive Tank
  private springApZ = new Float64Array(12);
  private springApZ2 = new Float64Array(12);
  private springBufs: Float32Array[] | null = null;
  private springWrite = 0;
  private springLp = new Float64Array(3);
  private springHp = new Float64Array(3);

  // 5. Console EQ & Bus Compressor
  eqModel: EqModelId = 'console_4000v';
  eqLowDb = 0.0;
  eqMidDb = 0.0;
  eqHighDb = 0.0;
  private eqLowL = 0;
  private eqLowR = 0;
  private eqMidLpL = 0;
  private eqMidLpR = 0;
  private eqMidHpL = 0;
  private eqMidHpR = 0;
  private eqHighL = 0;
  private eqHighR = 0;
  private eqVqp1aDipL = 0;
  private eqVqp1aDipR = 0;

  compModel: CompModelId = 'vbus_vca';
  compThreshold = 0.78;
  compRatio = 1.0;
  compMakeup = 1.0;
  private compEnv = 0;
  private compOptoSlowEnv = 0;

  masterGain = 1.0;

  private tailFramesRemaining = 0;
  private lastTailPeak = 0;
  private quietTailSamples = 0;

  private ensureModBufs(): void {
    if (!this.modBufL) {
      this.modBufL = new Float32Array(4096);
      this.modBufR = new Float32Array(4096);
    }
  }

  private ensureDelayBufs(): void {
    if (!this.dlyBufL) {
      this.dlyBufL = new Float32Array(this.dlyLen);
      this.dlyBufR = new Float32Array(this.dlyLen);
    }
  }

  private ensureReverbBufs(): void {
    if (!this.preDelayBufL) {
      this.preDelayBufL = new Float32Array(16384);
      this.preDelayBufR = new Float32Array(16384);
      this.fdnBufs = this.fdnBaseLens.map(() => new Float32Array(8192));
      this.datDiffL = this.datDiffLens.map(() => new Float32Array(2048));
      this.datDiffR = this.datDiffLens.map(() => new Float32Array(2048));
      this.datTankApA1 = new Float32Array(4096);
      this.datTankApA2 = new Float32Array(8192);
      this.datTankApB1 = new Float32Array(4096);
      this.datTankApB2 = new Float32Array(8192);
      this.datTankDelA1 = new Float32Array(16384);
      this.datTankDelA2 = new Float32Array(16384);
      this.datTankDelB1 = new Float32Array(16384);
      this.datTankDelB2 = new Float32Array(16384);
      this.shimBufL = new Float32Array(4096);
      this.shimBufR = new Float32Array(4096);
      this.springBufs = [new Float32Array(8192), new Float32Array(8192), new Float32Array(8192)];
    }
  }

  setParams(params: Record<string, number | string | boolean>): void {
    for (const [k, v] of Object.entries(params)) this.setParam(k, v);
  }

  setParam(key: string, value: number | string | boolean): void {
    const num = typeof value === 'number' ? value : Number(value);
    switch (key) {
      case 'driveEnabled': {
        const next = Boolean(value);
        if (next !== this.driveEnabled) {
          this.driveEnabled = next;
          this.resetDriveState();
        }
        break;
      }
      case 'driveModel': {
        const prev = this.driveModel;
        const s = String(value) as DriveModelId;
        this.driveModel =
          s === 'tar_dist' ||
          s === 'ivanez_808' ||
          s === 'big_muv' ||
          s === 'gross_dsv' ||
          s === 'alone_ventaur' ||
          s === 'vuzz_face' ||
          s === 'gross_hmv' ||
          s === 'tube_amp' ||
          s === 'west_fold' ||
          s === 'vpc60_12'
            ? s
            : 'tape_1073';
        if (this.driveModel !== prev) this.resetDriveState();
        break;
      }
      case 'driveAmount': if (Number.isFinite(num)) this.driveAmount = clamp(num, 0, 1); break;
      case 'driveTone': if (Number.isFinite(num)) this.driveTone = clamp(num, 0, 1); break;
      case 'driveBias': if (Number.isFinite(num)) this.driveBias = clamp(num, 0, 1); break;
      case 'driveMix': if (Number.isFinite(num)) this.driveMix = clamp(num, 0, 1); break;
      case 'modEnabled': {
        const next = Boolean(value);
        if (next !== this.modEnabled) {
          this.modEnabled = next;
          if (next) this.ensureModBufs();
          this.resetModState();
        }
        break;
      }
      case 'modMode': {
        const prev = this.modMode;
        const raw = String(value);
        if (raw === 'phaser' || raw === 'vutron_2phase') this.modMode = 'vutron_2phase';
        else if (raw === 'dimension_v' || raw === 'ensemble' || raw === 'small_stone_vaser' || raw === 'flanger') {
          this.modMode = raw as ModModelId;
        } else {
          this.modMode = 'chorus';
        }
        if (this.modMode !== prev) this.resetModState();
        break;
      }
      case 'syncBpm': if (Number.isFinite(num)) this.syncBpm = clampBpm(num); break;
      case 'modRate': if (Number.isFinite(num)) this.modRate = clamp(num, 0, 1); break;
      case 'modRateSync': this.modRateSync = Boolean(value); break;
      case 'modDepth': if (Number.isFinite(num)) this.modDepth = clamp(num, 0, 1); break;
      case 'modFeedback': if (Number.isFinite(num)) this.modFeedback = clamp(num, 0, 0.95); break;
      case 'modMix': if (Number.isFinite(num)) this.modMix = clamp(num, 0, 1); break;
      case 'delayEnabled': {
        const next = Boolean(value);
        if (next !== this.delayEnabled) {
          this.delayEnabled = next;
          if (next) this.ensureDelayBufs();
          this.resetDelayState();
        }
        break;
      }
      case 'delayModel': {
        const prev = this.delayModel;
        const s = String(value) as DelayModelId;
        this.delayModel = (s === 'memory_van_vvd' || s === 'p3_evoplex' || s === 'duck_2290' || s === 'oil_container' || s === 'digital')
          ? s : 'space_vibe_201';
        if (this.delayModel !== prev) this.resetDelayState();
        break;
      }
      case 'delayTimeL': if (Number.isFinite(num)) this.delayTimeL = clamp(num, 0.01, 1.5); break;
      case 'delayTimeLSync': this.delayTimeLSync = Boolean(value); break;
      case 'delayTimeR': if (Number.isFinite(num)) this.delayTimeR = clamp(num, 0.01, 1.5); break;
      case 'delayTimeRSync': this.delayTimeRSync = Boolean(value); break;
      case 'delayPingPong': this.delayPingPong = Boolean(value); break;
      case 'delayFeedback': if (Number.isFinite(num)) this.delayFeedback = clamp(num, 0, 1.05); break;
      case 'delayDamp': if (Number.isFinite(num)) this.delayDamp = clamp(num, 0, 1); break;
      case 'delayFlutter': if (Number.isFinite(num)) this.delayFlutter = clamp(num, 0, 1); break;
      case 'delayMix': if (Number.isFinite(num)) this.delayMix = clamp(num, 0, 1); break;
      case 'reverbEnabled': {
        const next = Boolean(value);
        if (next !== this.reverbEnabled) {
          this.reverbEnabled = next;
          if (next) this.ensureReverbBufs();
          this.resetReverbState();
          if (!next && !this.delayEnabled && !this.modEnabled) {
            this.tailFramesRemaining = 0;
            this.lastTailPeak = 0;
            this.quietTailSamples = 0;
          }
        }
        break;
      }
      case 'reverbModel': {
        const prev = this.reverbModel;
        const s = String(value) as ReverbModelId;
        this.reverbModel = (s === 'plate_140' || s === 'spring_tank_3' || s === 'vrs_room' || s === 'shimmer_verb')
          ? s : 'hall_224';
        if (this.reverbModel !== prev) this.resetReverbState();
        break;
      }
      case 'reverbPreDelay': if (Number.isFinite(num)) this.reverbPreDelay = clamp(num, 0, 0.25); break;
      case 'reverbSize': if (Number.isFinite(num)) this.reverbSize = clamp(num, 0.1, 1); break;
      case 'reverbDecay': if (Number.isFinite(num)) this.reverbDecay = clamp(num, 0, 1); break;
      case 'reverbDamp': if (Number.isFinite(num)) this.reverbDamp = clamp(num, 0, 1); break;
      case 'reverbWidth': if (Number.isFinite(num)) this.reverbWidth = clamp(num, 0, 1); break;
      case 'reverbMix': if (Number.isFinite(num)) this.reverbMix = clamp(num, 0, 1); break;
      case 'eqModel': {
        const s = String(value) as EqModelId;
        this.eqModel = (s === 'vqp1a_tube' || s === 'eq_550v') ? s : 'console_4000v';
        break;
      }
      case 'eqLowDb': if (Number.isFinite(num)) this.eqLowDb = clamp(num, -12, 12); break;
      case 'eqMidDb': if (Number.isFinite(num)) this.eqMidDb = clamp(num, -12, 12); break;
      case 'eqHighDb': if (Number.isFinite(num)) this.eqHighDb = clamp(num, -12, 12); break;
      case 'compModel': {
        const s = String(value) as CompModelId;
        this.compModel = (s === 'lava_opto' || s === 'v176_fet') ? s : 'vbus_vca';
        break;
      }
      case 'compThreshold': if (Number.isFinite(num)) this.compThreshold = clamp(num, 0.15, 1); break;
      case 'compRatio': if (Number.isFinite(num)) this.compRatio = clamp(num, 1, 16); break;
      case 'compMakeup': if (Number.isFinite(num)) this.compMakeup = clamp(num, 0.5, 2.5); break;
      case 'masterGain': if (Number.isFinite(num)) this.masterGain = clamp(num, 0, 1.5); break;
    }
  }

  private resetDriveState(): void {
    this.driveLpL = 0;
    this.driveLpR = 0;
    this.driveHpL = 0;
    this.driveHpR = 0;
    this.driveToneLpL = 0;
    this.driveToneLpR = 0;
    this.driveSlewL = 0;
    this.driveSlewR = 0;
    this.driveHmLpL = 0;
    this.driveHmLpR = 0;
    this.driveHmBpL = 0;
    this.driveHmBpR = 0;
    this.driveFuzzEnvL = 0;
    this.driveFuzzEnvR = 0;
    this.lofiHoldL = 0;
    this.lofiHoldR = 0;
    this.lofiCounter = 0;
  }

  private resetModState(): void {
    this.modBufL?.fill(0);
    this.modBufR?.fill(0);
    this.modWrite = 0;
    this.modLfo = 0;
    this.modLfo2 = 0;
    this.phaserL.fill(0);
    this.phaserR.fill(0);
    this.phaserGL = -0.7;
    this.phaserGR = -0.7;
    this.modFbL = 0;
    this.modFbR = 0;
    this.modBbdLpL = 0;
    this.modBbdLpR = 0;
  }

  private resetDelayState(): void {
    this.dlyBufL?.fill(0);
    this.dlyBufR?.fill(0);
    this.dlyWrite = 0;
    this.dlyWowPhase = 0;
    this.dlyFlutterPhase = 0;
    this.dlyLpL = 0;
    this.dlyLpR = 0;
    this.dlyHpL = 0;
    this.dlyHpR = 0;
    this.dlyBumpL = 0;
    this.dlyBumpR = 0;
    this.dlyDuckEnv = 0;
  }

  private resetReverbState(): void {
    this.preDelayBufL?.fill(0);
    this.preDelayBufR?.fill(0);
    this.preWrite = 0;
    this.fdnBufs?.forEach((b) => b.fill(0));
    this.fdnDampStates.fill(0);
    this.fdnWrites.fill(0);
    this.fdnTaps.fill(0);
    this.datDiffL?.forEach((b) => b.fill(0));
    this.datDiffR?.forEach((b) => b.fill(0));
    this.datDiffWL.fill(0);
    this.datDiffWR.fill(0);
    this.datTankApA1?.fill(0);
    this.datTankApA2?.fill(0);
    this.datTankApB1?.fill(0);
    this.datTankApB2?.fill(0);
    this.datTankDelA1?.fill(0);
    this.datTankDelA2?.fill(0);
    this.datTankDelB1?.fill(0);
    this.datTankDelB2?.fill(0);
    this.datLpA = 0;
    this.datLpB = 0;
    this.datDcA = 0;
    this.datDcB = 0;
    this.datWrite = 0;
    this.shimBufL?.fill(0);
    this.shimBufR?.fill(0);
    this.shimWrite = 0;
    this.shimPhase = 0;
    this.shimPhase2 = 0;
    this.revLfo = 0;
    this.springBufs?.forEach((b) => b.fill(0));
    this.springApZ.fill(0);
    this.springApZ2.fill(0);
    this.springLp.fill(0);
    this.springHp.fill(0);
    this.springWrite = 0;
  }

  reset(): void {
    this.resetDriveState();
    this.resetModState();
    this.resetDelayState();
    this.resetReverbState();
    this.eqLowL = 0;
    this.eqLowR = 0;
    this.eqMidLpL = 0;
    this.eqMidLpR = 0;
    this.eqMidHpL = 0;
    this.eqMidHpR = 0;
    this.eqHighL = 0;
    this.eqHighR = 0;
    this.eqVqp1aDipL = 0;
    this.eqVqp1aDipR = 0;
    this.compEnv = 0;
    this.compOptoSlowEnv = 0;
    this.tailFramesRemaining = 0;
    this.lastTailPeak = 0;
    this.quietTailSamples = 0;
  }

  private readModLinear(buf: Float32Array, delaySamples: number): number {
    const pos = this.modWrite - delaySamples;
    const i0 = Math.floor(pos) & this.modMask;
    const i1 = (i0 + 1) & this.modMask;
    const frac = pos - Math.floor(pos);
    return buf[i0] + (buf[i1] - buf[i0]) * frac;
  }

  private readDlyLinear(buf: Float32Array, delaySamples: number): number {
    const len = this.dlyLen;
    const pos = this.dlyWrite - delaySamples;
    const i0 = ((Math.floor(pos) % len) + len) % len;
    const i1 = (i0 + 1) % len;
    const frac = pos - Math.floor(pos);
    return buf[i0] + (buf[i1] - buf[i0]) * frac;
  }

  isCleanBypass(): boolean {
    const eqActive = Math.abs(this.eqLowDb) > 0.02 || Math.abs(this.eqMidDb) > 0.02 || Math.abs(this.eqHighDb) > 0.02;
    const compActive = this.compRatio > 1.02 || Math.abs(this.compMakeup - 1.0) > 0.01;
    return (
      !this.driveEnabled &&
      !this.modEnabled &&
      !this.delayEnabled &&
      !this.reverbEnabled &&
      !eqActive &&
      !compActive &&
      Math.abs(this.masterGain - 1.0) < 0.002
    );
  }

  hasTailActivity(): boolean {
    const hasTimeBasedFx =
      (this.delayEnabled && this.delayMix > 0.001) ||
      (this.reverbEnabled && this.reverbMix > 0.001) ||
      (this.modEnabled && this.modMix > 0.001);
    if (!hasTimeBasedFx) return false;
    return this.tailFramesRemaining > 0 || this.lastTailPeak > 1e-6;
  }

  private computeMaxTailSec(): number {
    let tailSec = 0;
    if (this.delayEnabled && this.delayMix > 0.001) {
      const fb = clamp(this.delayFeedback, 0, 0.985);
      const effL = this.delayTimeLSync
        ? syncedDelaySec(this.syncBpm, (clamp(this.delayTimeL, 0.01, 1.5) - 0.01) / 1.49, 4.2)
        : this.delayTimeL;
      const effR = this.delayTimeRSync
        ? syncedDelaySec(this.syncBpm, (clamp(this.delayTimeR, 0.01, 1.5) - 0.01) / 1.49, 4.2)
        : this.delayTimeR;
      const t = Math.max(effL, effR);
      const repeats = Math.min(28, 3 / Math.max(0.03, 1 - fb));
      tailSec = Math.max(tailSec, t * repeats + 0.5);
    }
    if (this.reverbEnabled && this.reverbMix > 0.001) {
      const decSec = 0.5 + Math.pow(clamp(this.reverbDecay, 0, 1), 2.15) * 18.0;
      const mult = this.reverbModel === 'shimmer_verb' ? 1.55 : this.reverbModel === 'spring_tank_3' ? 0.65 : 1.15;
      tailSec = Math.max(tailSec, this.reverbPreDelay + decSec * mult);
    }
    if (this.modEnabled && this.modMix > 0.001) {
      tailSec = Math.max(tailSec, 0.35);
    }
    return tailSec;
  }

  process(bufL: Float32Array, bufR: Float32Array, numSamples: number, sampleRate: number): void {
    if (this.isCleanBypass()) {
      return;
    }

    let inPeak = 0;
    for (let i = 0; i < numSamples; i++) {
      const a = Math.abs(bufL[i]) + Math.abs(bufR[i]);
      if (a > inPeak) inPeak = a;
    }

    // === 1. DRIVE / SATURATION PARAMETERS ===
    const drvGain =
      this.driveModel === 'big_muv'
        ? 4 + Math.pow(this.driveAmount, 1.4) * 52
        : this.driveModel === 'gross_hmv'
          ? 3.5 + Math.pow(this.driveAmount, 1.45) * 44
          : this.driveModel === 'tar_dist' || this.driveModel === 'gross_dsv'
            ? 2.2 + Math.pow(this.driveAmount, 1.5) * 32
            : this.driveModel === 'vuzz_face'
              ? 3.0 + Math.pow(this.driveAmount, 1.35) * 38
              : this.driveModel === 'ivanez_808' || this.driveModel === 'alone_ventaur' || this.driveModel === 'tube_amp'
                ? 1.6 + Math.pow(this.driveAmount, 1.4) * 20
                : this.driveModel === 'west_fold'
                  ? 1.0 + this.driveAmount * 5.2
                  : 1 + this.driveAmount * 8.5;
    // Note: genuine TAR FILTER control sweeps CW -> lower cutoff (inverse RC filter)
    const drvToneHz =
      this.driveModel === 'tar_dist'
        ? 700 + Math.pow(1 - this.driveTone, 1.6) * 10800
        : this.driveModel === 'ivanez_808' || this.driveModel === 'alone_ventaur'
          ? 1600 + this.driveTone * 8400
          : this.driveModel === 'vuzz_face' || this.driveModel === 'tube_amp' || this.driveModel === 'west_fold'
            ? 1400 + this.driveTone * 11500
            : 2600 + this.driveTone * 13500;
    const drvToneCoeff = 1 - Math.exp((-2 * Math.PI * clamp(drvToneHz, 200, sampleRate * 0.44)) / sampleRate);
    const ts720Coeff = 1 - Math.exp((-2 * Math.PI * 720) / sampleRate);
    const muffLpCoeff = 1 - Math.exp((-2 * Math.PI * 460) / sampleRate);
    const muffHpCoeff = 1 - Math.exp((-2 * Math.PI * 1920) / sampleRate);
    const tape1073BumpCoeff = 1 - Math.exp((-2 * Math.PI * 115) / sampleRate);
    const hmLowCoeff = 1 - Math.exp((-2 * Math.PI * 87) / sampleRate);
    const hmPeakCoeff = 1 - Math.exp((-2 * Math.PI * 1240) / sampleRate);
    const ratSlewMax = (0.14 + (1 - this.driveAmount) * 0.65) * (44100 / Math.max(22050, sampleRate));
    const lofiHoldSamples = Math.max(1, Math.round(1 + (1 - this.driveTone) * 13 * (sampleRate / 44100)));
    const lofiSteps = Math.max(16, Math.round(2048 * Math.pow(1 / 64, this.driveAmount * 0.85)));
    const envAtk = 1 - Math.exp(-1 / (0.004 * sampleRate));
    const envRel = 1 - Math.exp(-1 / (0.095 * sampleRate));

    // === 2. MODULATION PARAMETERS ===
    const modOn = this.modEnabled && this.modMix > 0.001;
    if (modOn) this.ensureModBufs();
    const isPhaser = this.modMode === 'vutron_2phase' || this.modMode === 'small_stone_vaser';
    const modHz = this.modRateSync
      ? syncedRateHz(this.syncBpm, this.modRate)
      : this.modMode === 'ensemble'
        ? 0.45 + this.modRate * 1.4
        : isPhaser
          ? 0.07 * Math.pow(90, this.modRate)
          : this.modMode === 'flanger'
            ? 0.06 * Math.pow(65, this.modRate)
            : 0.08 * Math.pow(75, this.modRate);
    const bbdLpCoeff = 1 - Math.exp((-2 * Math.PI * 6200) / sampleRate);

    // === 3. DELAY PARAMETERS ===
    const dlyOn = this.delayEnabled && this.delayMix > 0.001;
    if (dlyOn) this.ensureDelayBufs();
    const effDelaySecL = this.delayTimeLSync
      ? syncedDelaySec(this.syncBpm, (clamp(this.delayTimeL, 0.01, 1.5) - 0.01) / 1.49, (this.dlyLen - 64) / sampleRate)
      : this.delayTimeL;
    const effDelaySecR = this.delayTimeRSync
      ? syncedDelaySec(this.syncBpm, (clamp(this.delayTimeR, 0.01, 1.5) - 0.01) / 1.49, (this.dlyLen - 64) / sampleRate)
      : this.delayTimeR;
    const dlySamplesL = clamp(effDelaySecL * sampleRate, 64, this.dlyLen - 64);
    const dlySamplesR = clamp(effDelaySecR * sampleRate, 64, this.dlyLen - 64);
    const dlyCutHz =
      this.delayModel === 'memory_van_vvd'
        ? 680 + (1 - this.delayDamp) * 4200
        : this.delayModel === 'duck_2290'
          ? 3800 + (1 - this.delayDamp) * 15500
          : this.delayModel === 'oil_container'
            ? 850 + (1 - this.delayDamp) * 5200
            : 1200 + (1 - this.delayDamp) * 11500;
    const dlyLpCoeff = 1 - Math.exp((-2 * Math.PI * clamp(dlyCutHz, 200, sampleRate * 0.44)) / sampleRate);
    const dlyHpCoeff = 1 - Math.exp((-2 * Math.PI * (this.delayModel === 'p3_evoplex' ? 145 : 42)) / sampleRate);
    const dlyBumpCoeff = 1 - Math.exp((-2 * Math.PI * 105) / sampleRate);
    const dlyDuckAtk = 1 - Math.exp(-1 / (0.005 * sampleRate));
    const dlyDuckRel = 1 - Math.exp(-1 / (0.18 * sampleRate));

    // === 4. REVERB PARAMETERS ===
    const revOn = this.reverbEnabled && this.reverbMix > 0.001;
    if (revOn) this.ensureReverbBufs();
    if (!Number.isFinite(this.modLfo)) this.modLfo = 0;
    if (!Number.isFinite(this.modLfo2)) this.modLfo2 = 0;
    if (!Number.isFinite(this.dlyWowPhase)) this.dlyWowPhase = 0;
    if (!Number.isFinite(this.dlyFlutterPhase)) this.dlyFlutterPhase = 0;
    if (!Number.isFinite(this.revLfo)) this.revLfo = 0;
    if (!Number.isFinite(this.shimPhase)) this.shimPhase = 0;
    if (!Number.isFinite(this.shimPhase2)) this.shimPhase2 = 0;
    const preDelaySamps = clamp(Math.floor(this.reverbPreDelay * sampleRate), 0, 15000);
    const srScale = sampleRate / 29761;
    const revDecSec = 0.35 + Math.pow(this.reverbDecay, 2.1) * 18.0;

    // Early reflection prime taps (scaled to room size)
    const erScale = (0.4 + this.reverbSize * 1.15) * (sampleRate / 44100);
    const erL0 = clamp(Math.round(137 * erScale), 16, 16300);
    const erL1 = clamp(Math.round(311 * erScale), 16, 16300);
    const erL2 = clamp(Math.round(541 * erScale), 16, 16300);
    const erL3 = clamp(Math.round(823 * erScale), 16, 16300);
    const erR0 = clamp(Math.round(179 * erScale), 16, 16300);
    const erR1 = clamp(Math.round(379 * erScale), 16, 16300);
    const erR2 = clamp(Math.round(631 * erScale), 16, 16300);
    const erR3 = clamp(Math.round(919 * erScale), 16, 16300);

    // Dattorro Figure-8 tank delay lengths (classic 224 / Plate geometry)
    const tankGeom =
      this.reverbModel === 'plate_140'
        ? 0.68 * (0.62 + this.reverbSize * 0.52)
        : this.reverbModel === 'shimmer_verb'
          ? 1.25 * (0.72 + this.reverbSize * 0.62)
          : 0.92 * (0.55 + this.reverbSize * 0.68);
    const dDiffG1 = this.reverbModel === 'plate_140' ? 0.78 : 0.75;
    const dDiffG2 = this.reverbModel === 'plate_140' ? 0.66 : 0.625;
    const dDiffLensScaled = [
      clamp(Math.round(142 * srScale), 16, 2000),
      clamp(Math.round(107 * srScale), 16, 2000),
      clamp(Math.round(379 * srScale), 16, 2000),
      clamp(Math.round(277 * srScale), 16, 2000),
    ];
    const lenApA1Base = clamp(Math.round(672 * srScale * tankGeom), 48, 3980);
    const lenApB1Base = clamp(Math.round(908 * srScale * tankGeom), 48, 3980);
    const lenApA2 = clamp(Math.round(1800 * srScale * tankGeom), 64, 7900);
    const lenApB2 = clamp(Math.round(2656 * srScale * tankGeom), 64, 7900);
    const lenDelA1 = clamp(Math.round(4453 * srScale * tankGeom), 128, 15900);
    const lenDelB1 = clamp(Math.round(4217 * srScale * tankGeom), 128, 15900);
    const lenDelA2 = clamp(Math.round(3720 * srScale * tankGeom), 128, 15900);
    const lenDelB2 = clamp(Math.round(3163 * srScale * tankGeom), 128, 15900);

    const datDecay = clamp(Math.pow(0.001, (lenDelA1 + lenDelA2) / (revDecSec * sampleRate)), 0.12, 0.96);
    const datDampAlpha = clamp(0.08 + (1 - this.reverbDamp) * 0.78, 0.04, 0.92);

    // 3-Spring Tank 3-Spring Tank delays + chirp dispersion coefficient
    const sprScale = (0.65 + this.reverbSize * 0.75) * (sampleRate / 44100);
    const sprLen0 = clamp(Math.round(1293 * sprScale), 120, 7800);
    const sprLen1 = clamp(Math.round(1637 * sprScale), 120, 7800);
    const sprLen2 = clamp(Math.round(1973 * sprScale), 120, 7800);
    const sprFb = clamp(0.28 + Math.pow(this.reverbDecay, 0.65) * 0.56, 0.25, 0.87);
    const sprLpCoeff = 1 - Math.exp((-2 * Math.PI * (1400 + (1 - this.reverbDamp) * 3400)) / sampleRate);
    const sprHpCoeff = 1 - Math.exp((-2 * Math.PI * 165) / sampleRate);

    // VRS FDN precompute
    const fdnLens = this.fdnBaseLens;
    const sizeScale = 0.45 + this.reverbSize * 0.85;
    const avgLen = 2500 * sizeScale * srScale;
    const fdnFbGain = clamp(Math.pow(0.001, avgLen / (revDecSec * sampleRate)), 0.25, 0.992);
    const fdnDampAlpha = 1 - clamp(0.08 + this.reverbDamp * 0.78, 0.05, 0.92);

    // Shimmer +1 octave pitch shifter inc (2x speed minus 1x write = +1.0 increment delta over write)
    const shimInc = 1.0 / 2048;

    // === 5. CONSOLE EQ & COMP COEFFICIENTS ===
    const eqLowCoeff = 1 - Math.exp((-2 * Math.PI * (this.eqModel === 'vqp1a_tube' ? 75 : 110)) / sampleRate);
    const eqVqp1aDipCoeff = 1 - Math.exp((-2 * Math.PI * 240) / sampleRate);
    const eqMidHpCoeff = 1 - Math.exp((-2 * Math.PI * 420) / sampleRate);
    const eqMidLpCoeff = 1 - Math.exp((-2 * Math.PI * 2600) / sampleRate);
    const eqHighCoeff = 1 - Math.exp((-2 * Math.PI * (this.eqModel === 'vqp1a_tube' ? 9200 : 4800)) / sampleRate);

    const apiPropL = this.eqModel === 'eq_550v' ? 1 + Math.abs(this.eqLowDb) * 0.04 : 1;
    const apiPropM = this.eqModel === 'eq_550v' ? 1 + Math.abs(this.eqMidDb) * 0.06 : 1;
    const apiPropH = this.eqModel === 'eq_550v' ? 1 + Math.abs(this.eqHighDb) * 0.04 : 1;
    const gLow = (dbToGain(this.eqLowDb) - 1) * apiPropL;
    const gMid = (dbToGain(this.eqMidDb) - 1) * apiPropM;
    const gHigh = (dbToGain(this.eqHighDb) - 1) * apiPropH;
    const runEq =
      Math.abs(this.eqLowDb) > 0.02 ||
      Math.abs(this.eqMidDb) > 0.02 ||
      Math.abs(this.eqHighDb) > 0.02;

    const compActive = this.compRatio > 1.02 || Math.abs(this.compMakeup - 1.0) > 0.01;
    const compAtk = 1 - Math.exp(-1 / ((this.compModel === 'v176_fet' ? 0.0005 : 0.010) * sampleRate));
    const compRelFast = 1 - Math.exp(-1 / ((this.compModel === 'v176_fet' ? 0.065 : this.compModel === 'lava_opto' ? 0.06 : 0.14) * sampleRate));
    const compRelSlow = 1 - Math.exp(-1 / (0.68 * sampleRate));
    const compSlope = 1 - 1 / this.compRatio;

    const drvEnabled = this.driveEnabled && this.driveMix > 0.001;
    const modBufL = this.modBufL;
    const modBufR = this.modBufR;
    const dlyBufL = this.dlyBufL;
    const dlyBufR = this.dlyBufR;
    const preL = this.preDelayBufL;
    const preR = this.preDelayBufR;
    const midGain = 0.5 + this.reverbWidth * 0.5;
    const sideGain = this.reverbWidth * 1.15;

    let maxOutPeak = 0;

    for (let i = 0; i < numSamples; i++) {
      let l = bufL[i];
      let r = bufR[i];
      if (!Number.isFinite(l)) l = 0;
      if (!Number.isFinite(r)) r = 0;

      // ================================================================
      // 1. MULTI-CIRCUIT DRIVE / SATURATION / FUZZ (11 CIRCUITS)
      // ================================================================
      if (drvEnabled) {
        const dryL = l;
        const dryR = r;
        let wL = l;
        let wR = r;

        if (this.driveModel === 'tar_dist') {
          this.driveLpL += (wL - this.driveLpL) * tape1073BumpCoeff;
          this.driveLpR += (wR - this.driveLpR) * tape1073BumpCoeff;
          const ruetzGain = drvGain * (1 - this.driveBias * 0.42);
          const dL = clamp(wL * ruetzGain - this.driveSlewL, -ratSlewMax, ratSlewMax);
          const dR = clamp(wR * ruetzGain - this.driveSlewR, -ratSlewMax, ratSlewMax);
          this.driveSlewL += dL;
          this.driveSlewR += dR;
          const clip = (x: number) => {
            const pos = x > 0 ? 0.68 : -0.74;
            return Math.abs(x) < 0.55 ? x : pos * fastTanh(x / 0.72);
          };
          wL = clip(this.driveSlewL) + this.driveLpL * (this.driveBias * 0.45);
          wR = clip(this.driveSlewR) + this.driveLpR * (this.driveBias * 0.45);
          this.driveToneLpL += (wL - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (wR - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL * 0.92;
          wR = this.driveToneLpR * 0.92;
        } else if (this.driveModel === 'ivanez_808') {
          this.driveHpL += (wL - this.driveHpL) * ts720Coeff;
          this.driveHpR += (wR - this.driveHpR) * ts720Coeff;
          const lowL = this.driveHpL;
          const lowR = this.driveHpR;
          const midHiL = (wL - lowL) * drvGain;
          const midHiR = (wR - lowR) * drvGain;
          const clipL = Math.asinh(midHiL * 1.45) / 1.45;
          const clipR = Math.asinh(midHiR * 1.45) / 1.45;
          const cleanLow = 0.65 + this.driveBias * 0.7;
          const sumL = lowL * cleanLow + clipL * 0.78;
          const sumR = lowR * cleanLow + clipR * 0.78;
          this.driveToneLpL += (sumL - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (sumR - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL;
          wR = this.driveToneLpR;
        } else if (this.driveModel === 'big_muv') {
          const s1L = fastTanh(wL * drvGain * 0.45);
          const s1R = fastTanh(wR * drvGain * 0.45);
          const s2L = fastTanh((s1L + 0.08 * s1L * s1L) * 2.8) * 0.76;
          const s2R = fastTanh((s1R + 0.08 * s1R * s1R) * 2.8) * 0.76;
          this.driveLpL += (s2L - this.driveLpL) * muffLpCoeff;
          this.driveLpR += (s2R - this.driveLpR) * muffLpCoeff;
          this.driveHpL += (s2L - this.driveHpL) * muffHpCoeff;
          this.driveHpR += (s2R - this.driveHpR) * muffHpCoeff;
          const bassW = 1 - this.driveTone;
          const trebW = this.driveTone;
          const midLift = this.driveBias * 0.52;
          wL = this.driveLpL * bassW * 1.35 + (s2L - this.driveHpL) * trebW * 1.55 + s2L * midLift;
          wR = this.driveLpR * bassW * 1.35 + (s2R - this.driveHpR) * trebW * 1.55 + s2R * midLift;
        } else if (this.driveModel === 'gross_dsv') {
          const gL = wL * drvGain;
          const gR = wR * drvGain;
          const asymNeg = 1.95 - this.driveBias * 0.58;
          const asymCeiling = 0.58 + this.driveBias * 0.24;
          wL = gL >= 0 ? fastTanh(gL * 1.25) * 0.82 : fastTanh(gL * asymNeg) * asymCeiling;
          wR = gR >= 0 ? fastTanh(gR * 1.25) * 0.82 : fastTanh(gR * asymNeg) * asymCeiling;
          this.driveToneLpL += (wL - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (wR - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL * 0.65 + (wL - this.driveToneLpL) * (0.4 + this.driveTone * 0.9);
          wR = this.driveToneLpR * 0.65 + (wR - this.driveToneLpR) * (0.4 + this.driveTone * 0.9);
        } else if (this.driveModel === 'alone_ventaur') {
          const cleanGain = 1 - this.driveAmount * 0.68;
          const rail = 0.72 + this.driveBias * 0.58;
          const geCurve = (x: number) => {
            const g = x * drvGain * 0.85;
            return rail * (g >= 0 ? fastTanh(g * 1.15) : fastTanh(g * 1.35) * 0.92);
          };
          const blendL = wL * cleanGain * 0.75 + geCurve(wL) * (0.45 + this.driveAmount * 0.55);
          const blendR = wR * cleanGain * 0.75 + geCurve(wR) * (0.45 + this.driveAmount * 0.55);
          this.driveToneLpL += (blendL - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (blendR - this.driveToneLpR) * drvToneCoeff;
          wL = blendL * 0.45 + this.driveToneLpL * 0.65;
          wR = blendR * 0.45 + this.driveToneLpR * 0.65;
        } else if (this.driveModel === 'vuzz_face') {
          const absL = Math.abs(wL);
          const absR = Math.abs(wR);
          this.driveFuzzEnvL += (absL - this.driveFuzzEnvL) * (absL > this.driveFuzzEnvL ? envAtk : envRel);
          this.driveFuzzEnvR += (absR - this.driveFuzzEnvR) * (absR > this.driveFuzzEnvR ? envAtk : envRel);
          const sagThresh = (1 - this.driveBias) * 0.08;
          const gateL = clamp((this.driveFuzzEnvL - sagThresh) * 18, 0.02, 1);
          const gateR = clamp((this.driveFuzzEnvR - sagThresh) * 18, 0.02, 1);
          const dcBias = (1 - this.driveBias) * 0.42;
          const f1L = fastTanh((wL * drvGain * 0.65 + dcBias) * gateL) - Math.tanh(dcBias * gateL) * 0.5;
          const f1R = fastTanh((wR * drvGain * 0.65 + dcBias) * gateR) - Math.tanh(dcBias * gateR) * 0.5;
          const f2L = fastTanh(f1L * 2.4) * 0.86;
          const f2R = fastTanh(f1R * 2.4) * 0.86;
          this.driveToneLpL += (f2L - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (f2R - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL;
          wR = this.driveToneLpR;
        } else if (this.driveModel === 'gross_hmv') {
          const satL = fastTanh(wL * drvGain) * 0.78;
          const satR = fastTanh(wR * drvGain) * 0.78;
          // 87Hz Low Gyrator + ~1.24kHz Chainsaw Gyrator peak
          this.driveHmLpL += (satL - this.driveHmLpL) * hmLowCoeff;
          this.driveHmLpR += (satR - this.driveHmLpR) * hmLowCoeff;
          this.driveHmBpL += (satL - this.driveHmBpL) * hmPeakCoeff;
          this.driveHmBpR += (satR - this.driveHmBpR) * hmPeakCoeff;
          this.driveToneLpL += (this.driveHmBpL - this.driveToneLpL) * hmLowCoeff;
          this.driveToneLpR += (this.driveHmBpR - this.driveToneLpR) * hmLowCoeff;
          const peakL = this.driveHmBpL - this.driveToneLpL;
          const peakR = this.driveHmBpR - this.driveToneLpR;
          wL = satL * 0.62 + this.driveHmLpL * (this.driveBias * 1.15) + peakL * (0.25 + this.driveTone * 1.45);
          wR = satR * 0.62 + this.driveHmLpR * (this.driveBias * 1.15) + peakR * (0.25 + this.driveTone * 1.45);
        } else if (this.driveModel === 'tube_amp') {
          const absM = 0.5 * (Math.abs(wL) + Math.abs(wR));
          this.driveFuzzEnvL += (absM - this.driveFuzzEnvL) * (absM > this.driveFuzzEnvL ? envAtk : envRel);
          const sag = 1 / (1 + this.driveFuzzEnvL * 0.65);
          const gridBias = (this.driveBias - 0.5) * 0.48;
          const t1L = fastTanh((wL * drvGain * sag + gridBias)) - fastTanh(gridBias) * 0.55;
          const t1R = fastTanh((wR * drvGain * sag + gridBias)) - fastTanh(gridBias) * 0.55;
          const t2L = fastTanh(t1L * 1.35 + 0.14 * t1L * t1L) * 0.88;
          const t2R = fastTanh(t1R * 1.35 + 0.14 * t1R * t1R) * 0.88;
          this.driveToneLpL += (t2L - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (t2R - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL;
          wR = this.driveToneLpR;
        } else if (this.driveModel === 'west_fold') {
          const sym = (this.driveBias - 0.5) * 1.35;
          const normC = Math.sin(sym * Math.PI * 0.5);
          const fL = Math.sin((wL * drvGain + sym) * Math.PI * 0.5) - normC * 0.72;
          const fR = Math.sin((wR * drvGain + sym) * Math.PI * 0.5) - normC * 0.72;
          this.driveToneLpL += (fastTanh(fL * 0.85) - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (fastTanh(fR * 0.85) - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL * 0.88;
          wR = this.driveToneLpR * 0.88;
        } else if (this.driveModel === 'vpc60_12') {
          const jitter = this.driveBias > 0.05 && ((this.lofiCounter + Math.round(wL * 7)) & 3) === 0 ? 1 : 0;
          if (this.lofiCounter === 0) {
            this.lofiHoldL = Math.round(clamp(wL * 1.15, -1, 1) * lofiSteps) / lofiSteps;
            this.lofiHoldR = Math.round(clamp(wR * 1.15, -1, 1) * lofiSteps) / lofiSteps;
          }
          this.lofiCounter = (this.lofiCounter + 1 + (jitter && this.lofiCounter > 0 ? 1 : 0)) % lofiHoldSamples;
          const postCoeff = clamp(0.22 + (1 - this.driveBias * 0.38) * (0.25 + this.driveTone * 0.65), 0.08, 0.92);
          this.driveToneLpL += (this.lofiHoldL - this.driveToneLpL) * postCoeff;
          this.driveToneLpR += (this.lofiHoldR - this.driveToneLpR) * postCoeff;
          wL = this.driveToneLpL;
          wR = this.driveToneLpR;
        } else {
          this.driveLpL += (wL - this.driveLpL) * tape1073BumpCoeff;
          this.driveLpR += (wR - this.driveLpR) * tape1073BumpCoeff;
          const bump = (0.04 + this.driveBias * 0.36) * (0.4 + this.driveAmount * 0.6);
          const inL = wL + this.driveLpL * bump;
          const inR = wR + this.driveLpR * bump;
          const drvNorm = 1 / Math.tanh(drvGain * 0.65);
          const satL = fastTanh((inL + 0.11 * this.driveAmount * inL * inL) * drvGain) * drvNorm;
          const satR = fastTanh((inR + 0.11 * this.driveAmount * inR * inR) * drvGain) * drvNorm;
          this.driveToneLpL += (satL - this.driveToneLpL) * drvToneCoeff;
          this.driveToneLpR += (satR - this.driveToneLpR) * drvToneCoeff;
          wL = this.driveToneLpL * 0.86;
          wR = this.driveToneLpR * 0.86;
        }

        l = dryL * (1 - this.driveMix) + wL * this.driveMix;
        r = dryR * (1 - this.driveMix) + wR * this.driveMix;
      }

      // ================================================================
      // 2. ICONIC MODULATION (CE-V / Dim V / Volina / 2Phase / Pebble Vaser / Flanger)
      // ================================================================
      if (modOn && modBufL && modBufR) {
        this.modLfo += modHz / sampleRate;
        if (this.modLfo >= 1) this.modLfo -= 1;

        let mWetL = 0;
        let mWetR = 0;

        if (isPhaser) {
          const stages = this.modMode === 'vutron_2phase' ? 6 : 4;
          const sinP = Math.sin(this.modLfo * Math.PI * 2);
          const cosP = Math.cos(this.modLfo * Math.PI * 2);
          const lfoL = Math.max(0, 0.5 + 0.5 * sinP);
          const lfoR = Math.max(0, 0.5 + 0.5 * (this.modMode === 'vutron_2phase' ? cosP : -sinP));

          if ((i & 3) === 0) {
            const phFreqL = clamp(180 + Math.pow(lfoL, 1.4) * (2400 + this.modDepth * 3600), 60, sampleRate * 0.42);
            const phFreqR = clamp(180 + Math.pow(lfoR, 1.4) * (2400 + this.modDepth * 3600), 60, sampleRate * 0.42);
            const tL = Math.tan((Math.PI * phFreqL) / sampleRate);
            const tR = Math.tan((Math.PI * phFreqR) / sampleRate);
            const gL = clamp((tL - 1) / (tL + 1), -0.985, 0.985);
            const gR = clamp((tR - 1) / (tR + 1), -0.985, 0.985);
            this.phaserGL += (gL - this.phaserGL) * 0.25;
            this.phaserGR += (gR - this.phaserGR) * 0.25;
          }
          const cL = this.phaserGL;
          const cR = this.phaserGR;
          const colorFb = this.modMode === 'small_stone_vaser' ? Math.max(0.28, this.modFeedback * 0.88) : this.modFeedback * 0.85;

          let sL = l + this.modFbL * colorFb;
          let sR = r + this.modFbR * colorFb;
          for (let st = 0; st < stages; st++) {
            const zL = this.phaserL[st];
            const yL = cL * sL + zL;
            this.phaserL[st] = sL - cL * yL;
            sL = yL;

            const zR = this.phaserR[st];
            const yR = cR * sR + zR;
            this.phaserR[st] = sR - cR * yR;
            sR = yR;
          }
          if (!Number.isFinite(sL) || !Number.isFinite(sR)) {
            this.phaserL.fill(0);
            this.phaserR.fill(0);
            this.modFbL = 0;
            this.modFbR = 0;
            mWetL = 0;
            mWetR = 0;
          } else {
            const wetSatL = softLimit(sL);
            const wetSatR = softLimit(sR);
            this.modFbL = wetSatL;
            this.modFbR = wetSatR;
            mWetL = wetSatL;
            mWetR = wetSatR;
          }
        } else {
          modBufL[this.modWrite] = softLimit(l + this.modFbR * this.modFeedback * 0.52);
          modBufR[this.modWrite] = softLimit(r + this.modFbL * this.modFeedback * 0.52);

          if (this.modMode === 'ensemble') {
            this.modLfo2 += (5.7 / sampleRate);
            if (this.modLfo2 >= 1) this.modLfo2 -= 1;
            const p0 = this.modLfo * Math.PI * 2;
            const f0 = this.modLfo2 * Math.PI * 2;
            const dA = (0.0052 + (Math.sin(p0) * 0.0018 + Math.sin(f0) * 0.00045) * this.modDepth) * sampleRate;
            const dB = (0.0052 + (Math.sin(p0 + 2.0944) * 0.0018 + Math.sin(f0 + 2.0944) * 0.00045) * this.modDepth) * sampleRate;
            const dC = (0.0052 + (Math.sin(p0 + 4.1888) * 0.0018 + Math.sin(f0 + 4.1888) * 0.00045) * this.modDepth) * sampleRate;
            const tA = this.readModLinear(modBufL, clamp(dA, 4, this.modMask - 4));
            const tB = this.readModLinear(modBufL, clamp(dB, 4, this.modMask - 4));
            const tC = this.readModLinear(modBufR, clamp(dC, 4, this.modMask - 4));
            mWetL = tA * 0.58 + tB * 0.42;
            mWetR = tB * 0.42 + tC * 0.58;
          } else if (this.modMode === 'dimension_v') {
            const tri = 1 - 4 * Math.abs(Math.round(this.modLfo - 0.25) - (this.modLfo - 0.25));
            const sweep = (0.0016 + this.modDepth * 0.0022) * sampleRate;
            const tapL = this.readModLinear(modBufL, clamp(0.0052 * sampleRate + tri * sweep, 1, this.modMask - 4));
            const tapR = this.readModLinear(modBufR, clamp(0.0091 * sampleRate - tri * sweep, 1, this.modMask - 4));
            mWetL = tapL - tapR * 0.52;
            mWetR = tapR - tapL * 0.52;
          } else if (this.modMode === 'flanger') {
            const expLfo = Math.pow(Math.max(0, 0.5 + 0.5 * Math.sin(this.modLfo * Math.PI * 2)), 1.8);
            const dSamps = clamp((0.00035 + expLfo * (0.001 + this.modDepth * 0.0068)) * sampleRate, 1, this.modMask - 4);
            const tapL = this.readModLinear(modBufL, dSamps);
            const tapR = this.readModLinear(modBufR, clamp(dSamps * 1.07, 1, this.modMask - 4));
            const sign = 1 - 2 * clamp((this.modDepth - 0.52) / 0.24, 0, 1);
            mWetL = softLimit(tapL * sign);
            mWetR = softLimit(tapR * sign);
            this.modFbL = mWetL;
            this.modFbR = mWetR;
          } else {
            const lfoSin = Math.sin(this.modLfo * Math.PI * 2);
            const tapL = this.readModLinear(modBufL, clamp((0.0058 + lfoSin * this.modDepth * 0.0038) * sampleRate, 4, this.modMask - 4));
            const tapR = this.readModLinear(modBufR, clamp((0.0074 - lfoSin * this.modDepth * 0.0038) * sampleRate, 4, this.modMask - 4));
            this.modBbdLpL += (tapL - this.modBbdLpL) * bbdLpCoeff;
            this.modBbdLpR += (tapR - this.modBbdLpR) * bbdLpCoeff;
            mWetL = this.modBbdLpL;
            mWetR = this.modBbdLpR;
          }
          if (this.modMode !== 'flanger') {
            this.modFbL = mWetL;
            this.modFbR = mWetR;
          }
          this.modWrite = (this.modWrite + 1) & this.modMask;
        }

        l = l * (1 - this.modMix * 0.45) + mWetL * this.modMix * 0.72;
        r = r * (1 - this.modMix * 0.45) + mWetR * this.modMix * 0.72;
      }

      // ================================================================
      // 3. ICONIC DELAYS (Space Vibe 201 3-Head / DMM / P3 / 2290 / Oil Container)
      // ================================================================
      if (dlyOn && dlyBufL && dlyBufR) {
        this.dlyWowPhase += 0.58 / sampleRate;
        if (this.dlyWowPhase >= 1) this.dlyWowPhase -= 1;
        this.dlyFlutterPhase += (this.delayModel === 'oil_container' ? 2.15 : 5.3) / sampleRate;
        if (this.dlyFlutterPhase >= 1) this.dlyFlutterPhase -= 1;

        const wowDepth = this.delayModel === 'duck_2290' ? 0.0001 : 0.0018 * this.delayFlutter;
        const flutterDepth = this.delayModel === 'duck_2290' ? 0 : 0.00075 * this.delayFlutter;
        const modSec =
          Math.sin(this.dlyWowPhase * Math.PI * 2) * wowDepth +
          Math.sin(this.dlyFlutterPhase * Math.PI * 2) * flutterDepth;
        const digital = this.delayModel === 'digital';
        const modSamps = digital ? 0 : modSec * sampleRate;

        let rdL = 0;
        let rdR = 0;

        if (this.delayModel === 'space_vibe_201') {
          const h1 = this.readDlyLinear(dlyBufL, clamp(dlySamplesL * 0.333 + modSamps * 0.5, 48, this.dlyLen - 64));
          const h2 = this.readDlyLinear(dlyBufR, clamp(dlySamplesR * 0.666 + modSamps * 0.8, 48, this.dlyLen - 64));
          const h3L = this.readDlyLinear(dlyBufL, clamp(dlySamplesL + modSamps, 48, this.dlyLen - 64));
          const h3R = this.readDlyLinear(dlyBufR, clamp(dlySamplesR - modSamps, 48, this.dlyLen - 64));
          rdL = h3L * 0.65 + h1 * 0.35 + h2 * 0.14;
          rdR = h3R * 0.65 + h2 * 0.35 + h1 * 0.14;
        } else if (this.delayModel === 'oil_container') {
          const wob = Math.sin(this.dlyFlutterPhase * Math.PI * 2) * (0.0032 * this.delayFlutter * sampleRate);
          const priL = this.readDlyLinear(dlyBufL, clamp(dlySamplesL + wob, 48, this.dlyLen - 64));
          const priR = this.readDlyLinear(dlyBufR, clamp(dlySamplesR - wob, 48, this.dlyLen - 64));
          const secL = this.readDlyLinear(dlyBufR, clamp(dlySamplesL * 0.47 + modSamps, 48, this.dlyLen - 64));
          const secR = this.readDlyLinear(dlyBufL, clamp(dlySamplesR * 0.47 - modSamps, 48, this.dlyLen - 64));
          rdL = priL * 0.72 + secL * 0.45;
          rdR = priR * 0.72 + secR * 0.45;
        } else {
          rdL = this.readDlyLinear(dlyBufL, clamp(dlySamplesL + modSamps, 48, this.dlyLen - 64));
          rdR = this.readDlyLinear(dlyBufR, clamp(dlySamplesR - modSamps, 48, this.dlyLen - 64));
        }

        this.dlyLpL += (rdL - this.dlyLpL) * dlyLpCoeff;
        this.dlyLpR += (rdR - this.dlyLpR) * dlyLpCoeff;
        this.dlyHpL += (this.dlyLpL - this.dlyHpL) * dlyHpCoeff;
        this.dlyHpR += (this.dlyLpR - this.dlyHpR) * dlyHpCoeff;
        let fL = digital ? rdL : this.dlyLpL - this.dlyHpL;
        let fR = digital ? rdR : this.dlyLpR - this.dlyHpR;

        if (this.delayModel === 'space_vibe_201' || this.delayModel === 'p3_evoplex') {
          this.dlyBumpL += (fL - this.dlyBumpL) * dlyBumpCoeff;
          this.dlyBumpR += (fR - this.dlyBumpR) * dlyBumpCoeff;
          fL += this.dlyBumpL * 0.14;
          fR += this.dlyBumpR * 0.14;
        }
        if (this.delayModel === 'p3_evoplex') {
          fL = fastTanh((fL + 0.12 * fL * fL) * 1.15);
          fR = fastTanh((fR + 0.12 * fR * fR) * 1.15);
        }

        const fb = digital ? Math.min(.95, this.delayFeedback) : this.delayFeedback;
        const nextL = this.delayPingPong ? l * 0.75 + fR * fb : l + fL * fb;
        const nextR = this.delayPingPong ? r * 0.25 + fL * fb : r + fR * fb;

        dlyBufL[this.dlyWrite] = fastTanh(nextL * 0.96) / 0.96;
        dlyBufR[this.dlyWrite] = fastTanh(nextR * 0.96) / 0.96;
        this.dlyWrite = (this.dlyWrite + 1) % this.dlyLen;

        let wetScale = this.delayMix * 0.85;
        if (this.delayModel === 'duck_2290' && this.delayFlutter > 0.01) {
          const dryLvl = Math.max(Math.abs(l), Math.abs(r));
          this.dlyDuckEnv += (dryLvl - this.dlyDuckEnv) * (dryLvl > this.dlyDuckEnv ? dlyDuckAtk : dlyDuckRel);
          const duckAtten = clamp(1 - this.dlyDuckEnv * this.delayFlutter * 4.2, 0.12, 1.0);
          wetScale *= duckAtten;
        }

        l += fL * wetScale;
        r += fR * wetScale;
      }

      // ================================================================
      // 4. SCHEMATIC-ACCURATE REVERBS (Hall / Plate / 3-Spring / VRS / Shimmer)
      // ================================================================
      if (revOn && preL && preR) {
        preL[this.preWrite] = l;
        preR[this.preWrite] = r;
        const rIdx = (this.preWrite - preDelaySamps) & 16383;
        const preOutL = preL[rIdx];
        const preOutR = preR[rIdx];

        const erSumL =
          (preL[(this.preWrite - erL0) & 16383] * 0.45 +
            preL[(this.preWrite - erL1) & 16383] * 0.34 +
            preR[(this.preWrite - erL2) & 16383] * 0.28 +
            preL[(this.preWrite - erL3) & 16383] * 0.21) * 0.42;
        const erSumR =
          (preR[(this.preWrite - erR0) & 16383] * 0.45 +
            preR[(this.preWrite - erR1) & 16383] * 0.34 +
            preL[(this.preWrite - erR2) & 16383] * 0.28 +
            preR[(this.preWrite - erR3) & 16383] * 0.21) * 0.42;
        this.preWrite = (this.preWrite + 1) & 16383;

        let wetL = 0;
        let wetR = 0;

        if (this.reverbModel === 'spring_tank_3' && this.springBufs) {
          const gChirp = 0.64;
          let dL = preOutL * 0.8 + preOutR * 0.2;
          let dR = preOutR * 0.8 + preOutL * 0.2;
          for (let ap = 0; ap < 12; ap++) {
            const vL = dL - gChirp * this.springApZ[ap];
            dL = gChirp * vL + this.springApZ[ap];
            this.springApZ[ap] = vL;

            const vR = dR - gChirp * this.springApZ2[ap];
            dR = gChirp * vR + this.springApZ2[ap];
            this.springApZ2[ap] = vR;
          }

          const s0 = this.springBufs[0][(this.springWrite - sprLen0) & 8191];
          const s1 = this.springBufs[1][(this.springWrite - sprLen1) & 8191];
          const s2 = this.springBufs[2][(this.springWrite - sprLen2) & 8191];

          const mixIn = [dL * 0.65 + s1 * 0.14, (dL + dR) * 0.45 + (s0 + s2) * 0.1, dR * 0.65 + s1 * 0.14];
          const sRaw = [s0, s1, s2];
          for (let sp = 0; sp < 3; sp++) {
            this.springLp[sp] += (sRaw[sp] - this.springLp[sp]) * sprLpCoeff;
            this.springHp[sp] += (this.springLp[sp] - this.springHp[sp]) * sprHpCoeff;
            const springFiltered = softLimit((this.springLp[sp] - this.springHp[sp]) * sprFb + mixIn[sp]);
            this.springBufs[sp][this.springWrite] = springFiltered;
          }
          this.springWrite = (this.springWrite + 1) & 8191;
          wetL = (s0 * 0.75 + s1 * 0.55 - s2 * 0.25) * 0.78;
          wetR = (s2 * 0.75 + s1 * 0.55 - s0 * 0.25) * 0.78;
        } else if (this.reverbModel === 'vrs_room' && this.fdnBufs) {
          const revInMono = (preOutL + preOutR) * 0.36;
          let sum = 0;
          for (let ch = 0; ch < 8; ch++) {
            const len = clamp(Math.floor(fdnLens[ch] * sizeScale * srScale), 128, 8100);
            const buf = this.fdnBufs[ch];
            const rdIdx = (this.fdnWrites[ch] - len) & 8191;
            const dSample = buf[rdIdx];
            this.fdnDampStates[ch] += (dSample - this.fdnDampStates[ch]) * fdnDampAlpha;
            const v = this.fdnDampStates[ch];
            this.fdnTaps[ch] = v;
            sum += v;
          }
          const hhScale = -0.25 * sum;
          let accL = 0;
          let accR = 0;
          for (let ch = 0; ch < 8; ch++) {
            const t = this.fdnTaps[ch];
            const fbVal = softLimit((t + hhScale) * fdnFbGain + revInMono);
            this.fdnBufs[ch][this.fdnWrites[ch]] = fbVal;
            this.fdnWrites[ch] = (this.fdnWrites[ch] + 1) & 8191;
            if ((ch & 1) === 0) accL += t;
            else accR += t;
          }
          wetL = accL * 0.32 + erSumL * 0.62;
          wetR = accR * 0.32 + erSumR * 0.62;
        } else if (
          this.datDiffL && this.datDiffR &&
          this.datTankApA1 && this.datTankApA2 && this.datTankApB1 && this.datTankApB2 &&
          this.datTankDelA1 && this.datTankDelA2 && this.datTankDelB1 && this.datTankDelB2
        ) {
          let xL = preOutL * 0.5 + preOutR * 0.15 + erSumL * (this.reverbModel === 'plate_140' ? 0.15 : 0.45);
          let xR = preOutR * 0.5 + preOutL * 0.15 + erSumR * (this.reverbModel === 'plate_140' ? 0.15 : 0.45);

          for (let d = 0; d < 4; d++) {
            const g = d < 2 ? dDiffG1 : dDiffG2;
            const bufL = this.datDiffL[d];
            const bufR = this.datDiffR[d];
            const wL = this.datDiffWL[d];
            const wR = this.datDiffWR[d];
            const dLen = dDiffLensScaled[d];

            const tapL = bufL[(wL - dLen) & 2047];
            const vL = xL - g * tapL;
            bufL[wL] = vL;
            xL = tapL + g * vL;
            this.datDiffWL[d] = (wL + 1) & 2047;

            const tapR = bufR[(wR - dLen) & 2047];
            const vR = xR - g * tapR;
            bufR[wR] = vR;
            xR = tapR + g * vR;
            this.datDiffWR[d] = (wR + 1) & 2047;
          }

          this.revLfo += (this.reverbModel === 'plate_140' ? 0.55 : 0.92) / sampleRate;
          if (this.revLfo >= 1) this.revLfo -= 1;
          const modEx = Math.round(Math.sin(this.revLfo * Math.PI * 2) * (10 * srScale));

          const dw = this.datWrite;
          const delB2Tap = this.datTankDelB2[(dw - lenDelB2) & this.datMask];
          const delA2Tap = this.datTankDelA2[(dw - lenDelA2) & this.datMask];

          let shimFeedA = 0;
          let shimFeedB = 0;
          if (this.reverbModel === 'shimmer_verb' && this.shimBufL && this.shimBufR) {
            const earlyTapA = this.datTankDelA1[(dw - (lenDelA1 >> 2)) & this.datMask];
            const earlyTapB = this.datTankDelB1[(dw - (lenDelB1 >> 2)) & this.datMask];
            this.shimBufL[this.shimWrite] = xL * 0.45 + earlyTapA * 0.55 + delA2Tap * 0.65;
            this.shimBufR[this.shimWrite] = xR * 0.45 + earlyTapB * 0.55 + delB2Tap * 0.65;

            // +12st (2.0x speed: delay shrinks at -1 sample/sample while write moves +1)
            this.shimPhase = (this.shimPhase + shimInc) % 1;
            const pA = this.shimPhase;
            const pB = (pA + 0.5) % 1;
            const dA1 = (1 - pA) * 2048;
            const dB1 = (1 - pB) * 2048;
            const iA0 = Math.floor(dA1);
            const fA = dA1 - iA0;
            const iB0 = Math.floor(dB1);
            const fB = dB1 - iB0;
            const wA = 0.5 - 0.5 * Math.cos(2 * Math.PI * pA);
            const wB = 1 - wA;
            const oct1L =
              (this.shimBufL[(this.shimWrite - iA0) & 4095] * (1 - fA) +
                this.shimBufL[(this.shimWrite - iA0 - 1) & 4095] * fA) * wA +
              (this.shimBufL[(this.shimWrite - iB0) & 4095] * (1 - fB) +
                this.shimBufL[(this.shimWrite - iB0 - 1) & 4095] * fB) * wB;
            const oct1R =
              (this.shimBufR[(this.shimWrite - iA0) & 4095] * (1 - fA) +
                this.shimBufR[(this.shimWrite - iA0 - 1) & 4095] * fA) * wA +
              (this.shimBufR[(this.shimWrite - iB0) & 4095] * (1 - fB) +
                this.shimBufR[(this.shimWrite - iB0 - 1) & 4095] * fB) * wB;

            // +24st (4.0x speed: delay shrinks at -3 samples/sample)
            this.shimPhase2 = (this.shimPhase2 + shimInc * 3) % 1;
            const p2A = this.shimPhase2;
            const p2B = (p2A + 0.5) % 1;
            const d2A = (1 - p2A) * 2048;
            const d2B = (1 - p2B) * 2048;
            const jA0 = Math.floor(d2A);
            const gA = d2A - jA0;
            const jB0 = Math.floor(d2B);
            const gB = d2B - jB0;
            const w2A = 0.5 - 0.5 * Math.cos(2 * Math.PI * p2A);
            const w2B = 1 - w2A;
            const oct2L =
              (this.shimBufL[(this.shimWrite - jA0) & 4095] * (1 - gA) +
                this.shimBufL[(this.shimWrite - jA0 - 1) & 4095] * gA) * w2A +
              (this.shimBufL[(this.shimWrite - jB0) & 4095] * (1 - gB) +
                this.shimBufL[(this.shimWrite - jB0 - 1) & 4095] * gB) * w2B;
            const oct2R =
              (this.shimBufR[(this.shimWrite - jA0) & 4095] * (1 - gA) +
                this.shimBufR[(this.shimWrite - jA0 - 1) & 4095] * gA) * w2A +
              (this.shimBufR[(this.shimWrite - jB0) & 4095] * (1 - gB) +
                this.shimBufR[(this.shimWrite - jB0 - 1) & 4095] * gB) * w2B;

            this.shimWrite = (this.shimWrite + 1) & 4095;
            const shimAmt = 0.48 + (1 - this.reverbDamp) * 0.34;
            const rawA = (oct1L * 0.72 + oct2L * 0.45) * shimAmt;
            const rawB = (oct1R * 0.72 + oct2R * 0.45) * shimAmt;
            // Subtle odd-harmonic air sheen to accentuate upper shimmer partials
            shimFeedA = rawA + Math.tanh(rawA * 1.8) * 0.16;
            shimFeedB = rawB + Math.tanh(rawB * 1.8) * 0.16;
          }

          const tankInA = softLimit(
            xL +
              (this.reverbModel === 'shimmer_verb'
                ? delB2Tap * 0.84 + shimFeedB * 0.48
                : delB2Tap) *
                datDecay
          );
          const tankInB = softLimit(
            xR +
              (this.reverbModel === 'shimmer_verb'
                ? delA2Tap * 0.84 + shimFeedA * 0.48
                : delA2Tap) *
                datDecay
          );

          const tapLenApA1 = clamp(lenApA1Base + modEx, 16, 4050);
          const apA1Tap = this.datTankApA1[(dw - tapLenApA1) & 4095];
          const apA1V = tankInA + 0.7 * apA1Tap;
          this.datTankApA1[dw & 4095] = apA1V;
          const apA1Out = apA1Tap - 0.7 * apA1V;
          this.datTankDelA1[dw] = apA1Out;

          const delA1Tap = this.datTankDelA1[(dw - lenDelA1) & this.datMask];
          this.datLpA += (delA1Tap - this.datLpA) * datDampAlpha;
          this.datDcA += (this.datLpA - this.datDcA) * 0.0025;
          const dampedA = (this.datLpA - this.datDcA) * datDecay;

          const apA2Tap = this.datTankApA2[(dw - lenApA2) & 8191];
          const apA2V = dampedA - 0.5 * apA2Tap;
          this.datTankApA2[dw & 8191] = apA2V;
          this.datTankDelA2[dw] = apA2Tap + 0.5 * apA2V;

          const tapLenApB1 = clamp(lenApB1Base - modEx, 16, 4050);
          const apB1Tap = this.datTankApB1[(dw - tapLenApB1) & 4095];
          const apB1V = tankInB + 0.7 * apB1Tap;
          this.datTankApB1[dw & 4095] = apB1V;
          const apB1Out = apB1Tap - 0.7 * apB1V;
          this.datTankDelB1[dw] = apB1Out;

          const delB1Tap = this.datTankDelB1[(dw - lenDelB1) & this.datMask];
          this.datLpB += (delB1Tap - this.datLpB) * datDampAlpha;
          this.datDcB += (this.datLpB - this.datDcB) * 0.0025;
          const dampedB = (this.datLpB - this.datDcB) * datDecay;

          const apB2Tap = this.datTankApB2[(dw - lenApB2) & 8191];
          const apB2V = dampedB - 0.5 * apB2Tap;
          this.datTankApB2[dw & 8191] = apB2V;
          this.datTankDelB2[dw] = apB2Tap + 0.5 * apB2V;

          const outL =
            0.55 * this.datTankDelB1[(dw - Math.round(lenDelB1 * 0.14)) & this.datMask] +
            0.45 * this.datTankDelB1[(dw - Math.round(lenDelB1 * 0.67)) & this.datMask] -
            0.45 * this.datTankApB2[(dw - Math.round(lenApB2 * 0.62)) & 8191] +
            0.40 * this.datTankDelB2[(dw - Math.round(lenDelB2 * 0.54)) & this.datMask] -
            0.40 * this.datTankDelA1[(dw - Math.round(lenDelA1 * 0.45)) & this.datMask] -
            0.32 * this.datTankApA2[(dw - Math.round(lenApA2 * 0.19)) & 8191] +
            shimFeedA * 0.34;

          const outR =
            0.55 * this.datTankDelA1[(dw - Math.round(lenDelA1 * 0.16)) & this.datMask] +
            0.45 * this.datTankDelA1[(dw - Math.round(lenDelA1 * 0.72)) & this.datMask] -
            0.45 * this.datTankApA2[(dw - Math.round(lenApA2 * 0.58)) & 8191] +
            0.40 * this.datTankDelA2[(dw - Math.round(lenDelA2 * 0.52)) & this.datMask] -
            0.40 * this.datTankDelB1[(dw - Math.round(lenDelB1 * 0.48)) & this.datMask] -
            0.32 * this.datTankApB2[(dw - Math.round(lenApB2 * 0.24)) & 8191] +
            shimFeedB * 0.34;

          this.datWrite = (dw + 1) & this.datMask;

          const erMix = this.reverbModel === 'plate_140' ? 0.12 : 0.42;
          wetL = outL * 0.42 + erSumL * erMix;
          wetR = outR * 0.42 + erSumR * erMix;
        }

        const revMid = 0.5 * (wetL + wetR) * midGain;
        const revSide = 0.5 * (wetL - wetR) * sideGain;
        const wetMix = this.reverbMix * 0.92;
        l = l * (1 - wetMix * 0.3) + (revMid + revSide) * wetMix;
        r = r * (1 - wetMix * 0.3) + (revMid - revSide) * wetMix;
      }

      // ================================================================
      // 5. CONSOLE 3-BAND EQ (4000V / VQP1A Tube Trick / 550 Proportion V)
      // ================================================================
      if (runEq) {
        this.eqLowL += (l - this.eqLowL) * eqLowCoeff;
        this.eqLowR += (r - this.eqLowR) * eqLowCoeff;
        this.eqMidHpL += (l - this.eqMidHpL) * eqMidHpCoeff;
        this.eqMidHpR += (r - this.eqMidHpR) * eqMidHpCoeff;
        this.eqMidLpL += ((l - this.eqMidHpL) - this.eqMidLpL) * eqMidLpCoeff;
        this.eqMidLpR += ((r - this.eqMidHpR) - this.eqMidLpR) * eqMidLpCoeff;
        this.eqHighL += (l - this.eqHighL) * eqHighCoeff;
        this.eqHighR += (r - this.eqHighR) * eqHighCoeff;

        if (this.eqModel === 'vqp1a_tube') {
          this.eqVqp1aDipL += (l - this.eqVqp1aDipL) * eqVqp1aDipCoeff;
          this.eqVqp1aDipR += (r - this.eqVqp1aDipR) * eqVqp1aDipCoeff;
          const vqp1aDip = this.eqLowDb > 0.1 ? -Math.min(0.45, gLow * 0.36) : 0;
          l = softLimit(l + this.eqLowL * gLow + this.eqVqp1aDipL * vqp1aDip + this.eqMidLpL * gMid + (l - this.eqHighL) * gHigh);
          r = softLimit(r + this.eqLowR * gLow + this.eqVqp1aDipR * vqp1aDip + this.eqMidLpR * gMid + (r - this.eqHighR) * gHigh);
        } else {
          l += this.eqLowL * gLow + this.eqMidLpL * gMid + (l - this.eqHighL) * gHigh;
          r += this.eqLowR * gLow + this.eqMidLpR * gMid + (r - this.eqHighR) * gHigh;
        }
      }

      // ================================================================
      // 6. BUS COMPRESSOR (Console G / LA-VA Opto Dual-Release / V176 FET)
      // ================================================================
      if (compActive) {
        const absIn = Math.max(Math.abs(l), Math.abs(r));
        const rate = absIn > this.compEnv ? compAtk : compRelFast;
        this.compEnv += (absIn - this.compEnv) * rate;
        let det = this.compEnv;
        if (this.compModel === 'lava_opto') {
          this.compOptoSlowEnv += (absIn - this.compOptoSlowEnv) * (absIn > this.compOptoSlowEnv ? compAtk * 0.45 : compRelSlow);
          det = this.compEnv * 0.55 + this.compOptoSlowEnv * 0.45;
        }
        let gr = 1.0;
        if (det > this.compThreshold) {
          const over = det / this.compThreshold;
          gr = Math.pow(over, -compSlope);
        }
        const gain = gr * this.compMakeup;
        if (this.compModel === 'v176_fet') {
          l = fastTanh(l * gain * 1.08);
          r = fastTanh(r * gain * 1.08);
        } else if (this.compModel === 'lava_opto') {
          const xL = l * gain;
          const xR = r * gain;
          l = xL + 0.04 * xL * xL * Math.sign(xL);
          r = xR + 0.04 * xR * xR * Math.sign(xR);
        } else {
          l *= gain;
          r *= gain;
        }
      }

      if (!Number.isFinite(l) || !Number.isFinite(r)) {
        this.reset();
        bufL.fill(0, 0, numSamples);
        bufR.fill(0, 0, numSamples);
        this.tailFramesRemaining = 0;
        this.lastTailPeak = 0;
        return;
      }
      const outL = softLimit(l * this.masterGain);
      const outR = softLimit(r * this.masterGain);
      if (!Number.isFinite(outL) || !Number.isFinite(outR)) {
        this.reset();
        bufL.fill(0, 0, numSamples);
        bufR.fill(0, 0, numSamples);
        this.tailFramesRemaining = 0;
        this.lastTailPeak = 0;
        return;
      }
      bufL[i] = outL;
      bufR[i] = outR;
      const ao = Math.abs(outL) + Math.abs(outR);
      if (ao > maxOutPeak) maxOutPeak = ao;
    }

    this.lastTailPeak = maxOutPeak;
    if (inPeak > 1e-5) {
      const tailSec = this.computeMaxTailSec();
      this.tailFramesRemaining = tailSec > 0 ? Math.round(sampleRate * tailSec) : 0;
      this.quietTailSamples = 0;
    } else if (this.tailFramesRemaining > 0) {
      this.tailFramesRemaining = Math.max(0, this.tailFramesRemaining - numSamples);
      if (maxOutPeak < 3e-6) {
        this.quietTailSamples += numSamples;
        const singleTapGapSec = Math.max(
          this.delayEnabled ? Math.max(this.delayTimeL, this.delayTimeR) : 0,
          this.reverbEnabled ? this.reverbPreDelay : 0,
          0.18
        );
        if (this.quietTailSamples > Math.round(sampleRate * (singleTapGapSec + 0.15))) {
          this.tailFramesRemaining = 0;
          this.lastTailPeak = 0;
        }
      } else {
        this.quietTailSamples = 0;
      }
    }
  }
}

export function createDefaultFxState(): Record<string, number | string | boolean> {
  return {
    driveEnabled: false,
    driveModel: 'tape_1073',
    driveAmount: 0.18,
    driveTone: 0.65,
    driveBias: 0.5,
    driveMix: 0.45,
    modEnabled: false,
    modMode: 'chorus',
    modRate: 0.28,
    modRateSync: false,
    modDepth: 0.45,
    modFeedback: 0.35,
    modMix: 0.45,
    delayEnabled: false,
    delayModel: 'space_vibe_201',
    delayTimeL: 0.375,
    delayTimeLSync: false,
    delayTimeR: 0.5,
    delayTimeRSync: false,
    delayPingPong: true,
    delayFeedback: 0.38,
    delayDamp: 0.55,
    delayFlutter: 0.18,
    delayMix: 0.24,
    reverbEnabled: false,
    reverbModel: 'hall_224',
    reverbPreDelay: 0.018,
    reverbSize: 0.62,
    reverbDecay: 0.65,
    reverbDamp: 0.45,
    reverbWidth: 0.85,
    reverbMix: 0.28,
    eqModel: 'console_4000v',
    eqLowDb: 0.0,
    eqMidDb: 0.0,
    eqHighDb: 0.0,
    compModel: 'vbus_vca',
    compThreshold: 0.78,
    compRatio: 1.0,
    compMakeup: 1.0,
    masterGain: 1.0,
  };
}
