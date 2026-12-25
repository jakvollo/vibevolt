/**
 * Physical time & LFO period formatters calibrated 1:1 to VibeVolt synth/drum DSP math.
 */

export function fmtTimeSec(sec: number): string {
  if (!Number.isFinite(sec) || sec <= 0.0004) return '0ms';
  if (sec < 0.01) return `${(sec * 1000).toFixed(1).replace(/\.0$/, '')}ms`;
  if (sec < 1.0) return `${Math.round(sec * 1000)}ms`;
  if (sec < 10.0) return `${sec.toFixed(2).replace(/\.?0+$/, '')}s`;
  return `${sec.toFixed(1).replace(/\.0$/, '')}s`;
}

export function fmtExpTime(norm: number, baseSec: number, multSec: number, power: number): string {
  const c = Math.max(0, Math.min(1, norm));
  return fmtTimeSec(baseSec + Math.pow(c, power) * multSec);
}

/**
 * Formats an exponential LFO/modulator rate slider/knob as its cycle period in seconds/ms (T = 1 / f).
 */
export function fmtPeriodHz(minHz: number, ratio: number, norm: number): string {
  const c = Math.max(0, Math.min(1, norm));
  const hz = minHz * Math.pow(ratio, c);
  return fmtTimeSec(1 / Math.max(0.001, hz));
}
