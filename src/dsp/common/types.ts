import type { EnvironmentState } from './envImpact.ts';

export interface SequencerClockPosition {
  playing: boolean;
  step: number;
  frac: number;
}

export interface SynthInstrument {
  noteOn(midi: number, velocity: number): void;
  noteOff(midi: number): void;
  allNotesOff(): void;
  setParam(key: string, value: number | string | boolean): void;
  setParams(params: Record<string, number | string | boolean>): void;
  setPitchBend(norm: number): void; // -1..+1
  setModWheel(norm: number): void; // 0..1
  setEnvironment?(env: EnvironmentState): void;
  getClockPosition?(sampleRate: number): SequencerClockPosition | null;
  alignClockPosition?(step: number, frac: number, sampleRate: number): void;
  hasActiveAudio?(): boolean;
  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void;
}

export interface DrumInstrument {
  triggerPad(padId: string, velocity: number): void;
  setParam(key: string, value: number | string | boolean): void;
  setParams(params: Record<string, number | string | boolean>): void;
  setPatternStep(step: number, voiceId: string, active: boolean, accent?: boolean): void;
  setSequencerState(playing: boolean, bpm: number): void;
  getCurrentStep(): number;
  setEnvironment?(env: EnvironmentState): void;
  getClockPosition?(sampleRate: number): SequencerClockPosition | null;
  alignClockPosition?(step: number, frac: number, sampleRate: number): void;
  hasActiveAudio?(): boolean;
  process(outL: Float32Array, outR: Float32Array, numSamples: number, sampleRate: number): void;
}
