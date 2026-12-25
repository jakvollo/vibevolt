import type { EnvironmentState } from '../dsp/common/envImpact.ts';
import type { Mvs20PatchCable } from '../dsp/synths/mvs20.ts';

export type ParamValue = number | string | boolean;

export const CHANNEL_ORDER = [
  'modelv',
  'vp8000',
  'mvs20',
  'profit5',
  'vuno106',
  'ovxa',
  'shlol',
  'xd7',
  'carp2600',
  'd808',
  'd909',
  'leandrum',
  'xpanda',
  'vdsv',
  'strina',
  'wc259',
  'v303',
] as const;

export const BPM_INSTRUMENT_IDS = ['shlol', 'd808', 'd909', 'leandrum', 'vdsv', 'v303'] as const;
export type BpmInstrumentId = (typeof BPM_INSTRUMENT_IDS)[number];

export interface ChannelSnapshot {
  outputEnabled: boolean;
  solo: boolean;
  gain: number;
  pan: number;
}

export interface VibeVoltStudioState {
  format: 'vibevolt-studio-state';
  version: 1;
  activeId: string;
  hostBpm?: number;
  envImpact: EnvironmentState;
  instruments: Record<string, Record<string, ParamValue>>;
  mvs20Cables: Mvs20PatchCable[];
  shlolNotes: number[];
  v303Steps?: number[];
  drumPatterns: Record<string, Record<string, boolean[]>>;
  drumAccents: Record<string, boolean[]>;
  selectedPresetKeys?: Record<string, string>;
  globalFx: Record<string, ParamValue>;
  channelFx: Record<string, Record<string, ParamValue>>;
  channels: Record<string, ChannelSnapshot>;
  modWheelValue?: number;
  modWheelEnabled?: boolean;
  velocityValue?: number;
  velocityEnabled?: boolean;
  macros?: MacroSlotState[];
  modRoutes?: ModRoute[];
}

export type ModSourceId =
  | 'modWheel'
  | 'velocity'
  | 'macro1'
  | 'macro2'
  | 'macro3'
  | 'macro4'
  | 'macro5'
  | 'macro6'
  | 'macro7'
  | 'macro8';

export interface MacroSlotState {
  id: number;
  name: string;
  value: number;
  visible: boolean;
  enabled?: boolean;
}

export interface ModSourceEnableFlags {
  modWheel?: boolean;
  velocity?: boolean;
  macros?: readonly MacroSlotState[] | ArrayLike<boolean>;
}

export interface ModRoute {
  id: string;
  source: ModSourceId;
  target: string;
  min: number;
  max: number;
  depth: number;
  bipolar?: boolean;
}

export function createDefaultMacros(): MacroSlotState[] {
  return Array.from({ length: 8 }, (_, idx) => ({
    id: idx + 1,
    name: `MACRO ${idx + 1}`,
    value: 0,
    visible: false,
    enabled: true,
  }));
}

export function isModSourceEnabled(
  source: ModSourceId,
  flags?: ModSourceEnableFlags
): boolean {
  if (!flags) return true;
  if (source === 'modWheel') return flags.modWheel !== false;
  if (source === 'velocity') return flags.velocity !== false;
  const idx = source.charCodeAt(5) - 49;
  if (idx < 0 || idx >= 8 || !flags.macros) return true;
  const entry = (flags.macros as ArrayLike<boolean | MacroSlotState>)[idx];
  if (entry === undefined) return true;
  if (typeof entry === 'boolean') return entry;
  return entry.enabled !== false;
}

export function getModSourceValue(
  source: ModSourceId,
  modWheelVal: number,
  macroValues: ArrayLike<number>,
  velocityVal = 0.88
): number {
  if (source === 'modWheel') return modWheelVal;
  if (source === 'velocity') return velocityVal;
  const idx = source.charCodeAt(5) - 49; // '1'..'8' -> 0..7, zero allocation
  return idx >= 0 && idx < 8 ? (macroValues[idx] ?? 0) : 0;
}

export function computeModulatedNumericValue(
  baseVal: number,
  pMin: number,
  pMax: number,
  step: number,
  routes: readonly ModRoute[],
  targetId: string,
  modWheelVal: number,
  macroValues: ArrayLike<number>,
  velocityVal = 0.88,
  enabledFlags?: ModSourceEnableFlags
): number {
  const fullSpan = pMax - pMin;
  if (fullSpan <= 0 || routes.length === 0) return baseVal;

  let delta = 0;
  let boundLo = baseVal;
  let boundHi = baseVal;
  let matched = false;

  for (let i = 0; i < routes.length; i++) {
    const rt = routes[i];
    if (rt.target !== targetId) continue;
    if (!isModSourceEnabled(rt.source, enabledFlags)) continue;
    matched = true;
    const srcVal = getModSourceValue(rt.source, modWheelVal, macroValues, velocityVal);
    const rMin = Math.min(rt.min, rt.max);
    const rMax = Math.max(rt.min, rt.max);
    const winLo = pMin + rMin * fullSpan;
    const winHi = pMin + rMax * fullSpan;
    const span = winHi - winLo;
    if (winLo < boundLo) boundLo = winLo;
    if (winHi > boundHi) boundHi = winHi;

    const u = rt.bipolar ? srcVal * 2 - 1 : srcVal;
    delta += u * rt.depth * span * (rt.bipolar ? 0.5 : 1);
  }

  if (!matched) return baseVal;
  let out = baseVal + delta;
  const effLo = Math.max(pMin, boundLo);
  const effHi = Math.min(pMax, boundHi);
  if (out < effLo) out = effLo;
  if (out > effHi) out = effHi;
  if (step >= 1) {
    out = Math.round(out / step) * step;
  }
  return out;
}

export interface ModVisualInfo {
  effectiveVal: number;
  baseVal: number;
  winLo: number;
  winHi: number;
  sweepLo: number;
  sweepHi: number;
}

export function computeModulationVisualInfo(
  baseVal: number,
  pMin: number,
  pMax: number,
  step: number,
  routes: readonly ModRoute[],
  targetId: string,
  modWheelVal: number,
  macroValues: ArrayLike<number>,
  velocityVal = 0.88,
  enabledFlags?: ModSourceEnableFlags
): ModVisualInfo {
  const fullSpan = pMax - pMin;
  if (fullSpan <= 0 || routes.length === 0) {
    return { effectiveVal: baseVal, baseVal, winLo: baseVal, winHi: baseVal, sweepLo: baseVal, sweepHi: baseVal };
  }

  let curDelta = 0;
  let minDelta = 0;
  let maxDelta = 0;
  let winMinLo = pMax;
  let winMaxHi = pMin;
  let boundLo = baseVal;
  let boundHi = baseVal;
  let matched = false;

  for (let i = 0; i < routes.length; i++) {
    const rt = routes[i];
    if (rt.target !== targetId) continue;
    if (!isModSourceEnabled(rt.source, enabledFlags)) continue;
    matched = true;
    const srcVal = getModSourceValue(rt.source, modWheelVal, macroValues, velocityVal);
    const rMin = Math.min(rt.min, rt.max);
    const rMax = Math.max(rt.min, rt.max);
    const wLo = pMin + rMin * fullSpan;
    const wHi = pMin + rMax * fullSpan;
    const span = wHi - wLo;
    if (wLo < winMinLo) winMinLo = wLo;
    if (wHi > winMaxHi) winMaxHi = wHi;
    if (wLo < boundLo) boundLo = wLo;
    if (wHi > boundHi) boundHi = wHi;

    const uCur = rt.bipolar ? srcVal * 2 - 1 : srcVal;
    curDelta += uCur * rt.depth * span * (rt.bipolar ? 0.5 : 1);

    const end0 = (rt.bipolar ? -1 : 0) * rt.depth * span * (rt.bipolar ? 0.5 : 1);
    const end1 = 1 * rt.depth * span * (rt.bipolar ? 0.5 : 1);
    minDelta += Math.min(end0, end1);
    maxDelta += Math.max(end0, end1);
  }

  if (!matched) {
    return { effectiveVal: baseVal, baseVal, winLo: baseVal, winHi: baseVal, sweepLo: baseVal, sweepHi: baseVal };
  }

  const effLo = Math.max(pMin, boundLo);
  const effHi = Math.min(pMax, boundHi);
  let effectiveVal = Math.max(effLo, Math.min(effHi, baseVal + curDelta));
  if (step >= 1) {
    effectiveVal = Math.round(effectiveVal / step) * step;
  }

  const sweepLo = Math.max(effLo, Math.min(effHi, baseVal + minDelta));
  const sweepHi = Math.max(effLo, Math.min(effHi, baseVal + maxDelta));

  return {
    effectiveVal,
    baseVal,
    winLo: Math.max(pMin, winMinLo),
    winHi: Math.min(pMax, winMaxHi),
    sweepLo: Math.min(sweepLo, sweepHi),
    sweepHi: Math.max(sweepLo, sweepHi),
  };
}

export function isVibeVoltStudioState(obj: unknown): obj is VibeVoltStudioState {
  if (!obj || typeof obj !== 'object') return false;
  const o = obj as Partial<VibeVoltStudioState>;
  return (
    (o.format === 'vibevolt-studio-state' || o.format === undefined) &&
    typeof o.activeId === 'string' &&
    Boolean(o.instruments && typeof o.instruments === 'object')
  );
}
