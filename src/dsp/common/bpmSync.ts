export interface BpmDivision {
  label: string;
  beats: number;
}

/**
 * Strictly monotonic slow -> fast musical divisions (beats per cycle).
 * Used for LFO, Sample & Hold, and Modulation Rate parameters when SYNC is active:
 * turning a knob/fader clockwise shortens the period (increases Hz).
 */
export const RATE_SYNC_DIVISIONS: readonly BpmDivision[] = [
  { label: '4/1', beats: 16 },
  { label: '2/1', beats: 8 },
  { label: '1/1', beats: 4 },
  { label: '1/2D', beats: 3 },
  { label: '1/2', beats: 2 },
  { label: '1/4D', beats: 1.5 },
  { label: '1/2T', beats: 4 / 3 },
  { label: '1/4', beats: 1 },
  { label: '1/8D', beats: 0.75 },
  { label: '1/4T', beats: 2 / 3 },
  { label: '1/8', beats: 0.5 },
  { label: '1/16D', beats: 0.375 },
  { label: '1/8T', beats: 1 / 3 },
  { label: '1/16', beats: 0.25 },
  { label: '1/16T', beats: 1 / 6 },
  { label: '1/32', beats: 0.125 },
] as const;

/**
 * Strictly monotonic short -> long musical delay subdivisions (beats per delay).
 * Used for Delay Time controls when SYNC is active: turning clockwise lengthens delay time.
 */
export const DELAY_SYNC_DIVISIONS: readonly BpmDivision[] = [
  { label: '1/32', beats: 0.125 },
  { label: '1/16T', beats: 1 / 6 },
  { label: '1/16', beats: 0.25 },
  { label: '1/8T', beats: 1 / 3 },
  { label: '1/16D', beats: 0.375 },
  { label: '1/8', beats: 0.5 },
  { label: '1/4T', beats: 2 / 3 },
  { label: '1/8D', beats: 0.75 },
  { label: '1/4', beats: 1 },
  { label: '1/2T', beats: 4 / 3 },
  { label: '1/4D', beats: 1.5 },
  { label: '1/2', beats: 2 },
  { label: '1/2D', beats: 3 },
  { label: '1/1', beats: 4 },
] as const;

function clamp01(v: number): number {
  if (!Number.isFinite(v)) return 0;
  return Math.max(0, Math.min(1, v));
}

export function clampBpm(bpm: number): number {
  if (!Number.isFinite(bpm)) return 120;
  return Math.max(20, Math.min(300, bpm));
}

export function getRateDivision(norm01: number): BpmDivision {
  const n = clamp01(norm01);
  const idx = Math.min(RATE_SYNC_DIVISIONS.length - 1, Math.floor(n * (RATE_SYNC_DIVISIONS.length - 0.0001)));
  return RATE_SYNC_DIVISIONS[idx];
}

export function getDelayDivision(
  norm01: number,
  divisions: readonly BpmDivision[] = DELAY_SYNC_DIVISIONS,
): BpmDivision {
  const n = clamp01(norm01);
  const idx = Math.min(divisions.length - 1, Math.floor(n * (divisions.length - 0.0001)));
  return divisions[idx];
}

export function syncedRateHz(bpm: number, norm01: number): number {
  const div = getRateDivision(norm01);
  return clampBpm(bpm) / (60 * div.beats);
}

export function syncedDelaySec(
  bpm: number,
  norm01: number,
  maxSec = 4.2,
  divisions: readonly BpmDivision[] = DELAY_SYNC_DIVISIONS,
): number {
  const div = getDelayDivision(norm01, divisions);
  return Math.min(maxSec, (60 / clampBpm(bpm)) * div.beats);
}

export function formatSyncedRate(norm01: number): string {
  return getRateDivision(norm01).label;
}

export function formatSyncedDelay(
  norm01: number,
  divisions: readonly BpmDivision[] = DELAY_SYNC_DIVISIONS,
): string {
  return getDelayDivision(norm01, divisions).label;
}
