import { clamp } from './math.ts';

export interface EnvironmentState {
  enabled: boolean;
  tempC: number; // 0..50 °C (nominal 22 °C)
  humidityPct: number; // 10..95 % RH (nominal 45 %)
}

export interface CircuitEnvFactors {
  /** Base thermal pitch offset in semitones */
  pitchOffsetSemis: number;
  /** Multiplier applied to oscillator micro-drift amplitude */
  driftMult: number;
  /** Filter cutoff multiplier (2^oct) */
  cutoffMult: number;
  /** Filter resonance Q scale */
  resMult: number;
  /** Envelope RC capacitor time constant multiplier */
  envTimeMult: number;
  /** Mains/humidity noise floor level */
  humLevel: number;
}

export const DEFAULT_ENVIRONMENT: EnvironmentState = {
  enabled: false,
  tempC: 22,
  humidityPct: 45,
};

/**
 * Computes physical component drift factors from ambient temperature & relative humidity.
 * Models discrete V/Oct BJT thermal drift (ΔVbe ~ -2 mV/°C), tempco mismatch,
 * electrolytic capacitor ESR / leakage shifts under humidity, and subtle 50 Hz mains ripple.
 *
 * @param env Ambient conditions
 * @param vcoThermalSens 0 = crystal DCO/digital, 0.25 = heated μA726 / CEM3340, 1.0 = unheated discrete BJT
 * @param filterThermalSens Analog filter thermal susceptibility (0 = digital, 0.5..1.0 = OTA/ladder)
 * @param spreadBias Fixed per-oscillator/voice tolerance factor (-1..+1)
 */
export const NOMINAL_ENV_FACTORS: CircuitEnvFactors = Object.freeze({
  pitchOffsetSemis: 0,
  driftMult: 1,
  cutoffMult: 1,
  resMult: 1,
  envTimeMult: 1,
  humLevel: 0,
});

export function computeCircuitEnvFactors(
  env: EnvironmentState,
  vcoThermalSens = 1.0,
  filterThermalSens = 0.85,
  spreadBias = 0,
  out?: CircuitEnvFactors
): CircuitEnvFactors {
  if (!env.enabled) {
    if (out) {
      out.pitchOffsetSemis = 0;
      out.driftMult = 1;
      out.cutoffMult = 1;
      out.resMult = 1;
      out.envTimeMult = 1;
      out.humLevel = 0;
      return out;
    }
    return NOMINAL_ENV_FACTORS;
  }

  const dT = clamp(env.tempC, 0, 50) - 22; // -22..+28 °C relative to studio bench
  const dH = (clamp(env.humidityPct, 10, 95) - 45) / 50; // -0.7..+1.0 relative to 45% RH

  // Cold shrinks transistor thermal voltage Vt and raises bias currents; hot stage shifts flat/sharp with mismatch
  const pitchCommon = dT * 0.011 * vcoThermalSens;
  const pitchSpread = (Math.abs(dT) * 0.008 + Math.max(0, dH) * 0.035) * vcoThermalSens * spreadBias;
  const pitchOffsetSemis = pitchCommon + pitchSpread;

  const driftMult = 1 + (Math.abs(dT) * 0.085 + Math.max(0, dH) * 0.55) * Math.max(0.15, vcoThermalSens);

  // Filter cutoff & resonance shift due to capacitor tempco & PCB moisture leakage
  const cutoffOctShift = (dT * -0.009 + dH * -0.055) * filterThermalSens;
  const cutoffMult = Math.pow(2, cutoffOctShift);
  const resMult = clamp(1 - Math.max(0, dH) * 0.075 * filterThermalSens + dT * 0.002 * filterThermalSens, 0.84, 1.12);

  // Electrolytic & film cap leakage slightly alters RC attack/decay rates
  const envTimeMult = clamp(1 + dT * 0.0045 - dH * 0.045, 0.82, 1.24);

  // Subtle 50Hz mains ripple + moisture leakage hiss (-72 dB .. -62 dB)
  const humLevel = filterThermalSens > 0 ? 0.00015 + Math.max(0, dH) * 0.00045 : 0;

  if (out) {
    out.pitchOffsetSemis = pitchOffsetSemis;
    out.driftMult = driftMult;
    out.cutoffMult = cutoffMult;
    out.resMult = resMult;
    out.envTimeMult = envTimeMult;
    out.humLevel = humLevel;
    return out;
  }

  return {
    pitchOffsetSemis,
    driftMult,
    cutoffMult,
    resMult,
    envTimeMult,
    humLevel,
  };
}
