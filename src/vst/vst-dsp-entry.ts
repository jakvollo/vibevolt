import { createDefaultFxState } from '../dsp/fx/masterRack.ts';
import { CHANNEL_ORDER, VoltDspHost, type WorkletMessage } from '../dsp/host.ts';
import {
  denormalizeParamValue,
  getParamByVstId,
  getParamDef,
  normalizeParamValue,
  STUDIO_PARAM_REGISTRY,
} from '../state/paramRegistry.ts';
import { SYNTH_PRESETS } from '../state/presets.ts';
import { isVibeVoltStudioState, type VibeVoltStudioState } from '../state/studioState.ts';

const BUS_COUNT = 15; // Bus 0 = Main Mix, Bus 1..14 = Individual synth/drum stems
const INITIAL_FRAMES = 4096;

export interface VstDspRuntime {
  host: VoltDspHost;
  getBusBuffer(busIndex: number, channel: number): Float32Array;
  process(numSamples: number, sampleRate: number): number;
  noteOn(midi: number, velocity: number, instrumentId?: string): void;
  noteOff(midi: number, instrumentId?: string): void;
  allNotesOff(instrumentId?: string): void;
  pitchBend(norm: number, instrumentId?: string): void;
  modWheel(norm: number, instrumentId?: string): void;
  setParamByVstId(vstId: number, normValue: number): boolean;
  getNormalizedParamByVstId(vstId: number): number;
  setParamByCanonical(canonicalId: string, normValue: number): boolean;
  handleMessageJson(json: string): void;
  exportStateJson(): string;
  importStateJson(json: string): boolean;
  getStepsJson(): string;
  getMetersJson(): string;
  setHostTransport(bpm: number, playing?: boolean, ppq?: number, hasHostClock?: boolean): void;
}

class VstDspRuntimeImpl implements VstDspRuntime {
  readonly host = new VoltDspHost();
  private capacity = INITIAL_FRAMES;
  private buses: Float32Array[][] = [];
  private normalizedCache = new Map<number, number>();
  private readonly hostBpmDef = getParamDef('studio.hostBpm');

  constructor() {
    this.allocBuses(INITIAL_FRAMES);
    this.initDefaultPresets();
  }

  private allocBuses(frames: number): void {
    this.capacity = frames;
    this.buses = Array.from({ length: BUS_COUNT }, () => [
      new Float32Array(frames),
      new Float32Array(frames),
    ]);
  }

  private initDefaultPresets(): void {
    // Initialize every param registry default so QuickJS host & DAW start aligned
    for (const def of STUDIO_PARAM_REGISTRY) {
      this.normalizedCache.set(def.vstId, normalizeParamValue(def, def.defaultValue));
    }

    // Apply initial factory preset (#0) per instrument matching VoltAudioEngine constructor
    const initialRoutes: Array<{ id: string; source: 'modWheel' | 'velocity' | 'macro1' | 'macro2' | 'macro3' | 'macro4' | 'macro5' | 'macro6' | 'macro7' | 'macro8'; target: string; min: number; max: number; depth: number; bipolar?: boolean }> = [];
    for (const id of CHANNEL_ORDER) {
      const first = SYNTH_PRESETS[id]?.[0];
      if (!first) continue;
      this.host.handleMessage({ type: 'setParams', id, params: { ...first.params } });
      if (id === 'mvs20' && first.mvs20Cables) {
        this.host.handleMessage({ type: 'mvs20Cables', cables: first.mvs20Cables });
      }
      if (id === 'shlol' && first.shlolNotes) {
        this.host.handleMessage({ type: 'shlolSeqNotes', notes: first.shlolNotes });
      }
      if (first.drumPattern) {
        this.host.handleMessage({
          type: 'drumPattern',
          id,
          pattern: first.drumPattern,
          accents: first.drumAccents,
        });
      }
      if (Array.isArray(first.modRoutes)) {
        first.modRoutes.forEach((rt, rIdx) => {
          const target = rt.target.includes('.') ? rt.target : `${id}.${rt.target}`;
          initialRoutes.push({
            id: `preset_${id}_${rIdx}`,
            source: rt.source,
            target,
            min: rt.min,
            max: rt.max,
            depth: rt.depth,
            bipolar: rt.bipolar,
          });
        });
      }
    }
    this.host.handleMessage({ type: 'fxParams', params: createDefaultFxState() });
    if (initialRoutes.length > 0) {
      this.host.handleMessage({ type: 'setModRoutes', routes: initialRoutes });
    }
  }

  getBusBuffer(busIndex: number, channel: number): Float32Array {
    const b = Math.max(0, Math.min(BUS_COUNT - 1, busIndex | 0));
    const c = channel === 1 ? 1 : 0;
    return this.buses[b][c];
  }

  process(numSamples: number, sampleRate: number): number {
    const n = numSamples | 0;
    if (n <= 0) return 0;
    let reallocated = false;
    if (n > this.capacity) {
      this.allocBuses(Math.max(n, this.capacity * 2));
      reallocated = true;
    }
    const fs = Number.isFinite(sampleRate) && sampleRate > 0 ? sampleRate : 48000;
    const mask = this.host.renderMultiBus(this.buses, n, fs);
    return (reallocated ? 0x20000000 : 0) | (mask & 0x7fff);
  }

  setHostTransport(bpm: number, playing?: boolean, ppq?: number, hasHostClock?: boolean): void {
    const prevHostBpm = this.host.hostBpm;
    this.host.setHostTransportDirect(bpm, playing, ppq, hasHostClock);
    if (Math.abs(this.host.hostBpm - prevHostBpm) > 0.001 && this.hostBpmDef) {
      this.normalizedCache.set(this.hostBpmDef.vstId, normalizeParamValue(this.hostBpmDef, this.host.hostBpm));
    }
  }

  noteOn(midi: number, velocity: number, instrumentId?: string): void {
    this.host.noteOnDirect(midi, velocity, instrumentId);
  }

  noteOff(midi: number, instrumentId?: string): void {
    this.host.noteOffDirect(midi, instrumentId);
  }

  allNotesOff(instrumentId?: string): void {
    this.host.handleMessage({
      type: 'allNotesOff',
      ...(instrumentId ? { id: instrumentId } : {}),
    });
  }

  pitchBend(norm: number, instrumentId?: string): void {
    this.host.pitchBendDirect(norm, instrumentId);
  }

  modWheel(norm: number, instrumentId?: string): void {
    this.host.handleMessage({
      type: 'modWheel',
      ...(instrumentId ? { id: instrumentId } : {}),
      norm,
    });
  }

  setParamByCanonical(canonicalId: string, normValue: number): boolean {
    const def = getParamDef(canonicalId);
    if (!def) return false;
    return this.setParamByVstId(def.vstId, normValue);
  }

  setParamByVstId(vstId: number, normValue: number): boolean {
    const def = getParamByVstId(vstId);
    if (!def) return false;
    const clampedNorm = Math.max(0, Math.min(1, Number(normValue)));
    this.normalizedCache.set(vstId, clampedNorm);
    const raw = denormalizeParamValue(def, clampedNorm);

    switch (def.scope) {
      case 'instrument':
        if (def.instrumentId) {
          this.host.handleMessage({ type: 'setParam', id: def.instrumentId, key: def.key, value: raw });
        }
        return true;
      case 'globalFx':
        this.host.handleMessage({ type: 'fxParam', key: def.key, value: raw });
        return true;
      case 'channelFx':
        if (def.instrumentId) {
          this.host.handleMessage({
            type: 'channelFxParam',
            id: def.instrumentId,
            key: def.key,
            value: raw,
          });
        }
        return true;
      case 'mixer':
        if (def.instrumentId) {
          if (def.key === 'gain') {
            this.host.handleMessage({ type: 'setChannelGain', id: def.instrumentId, gain: Number(raw) });
          } else if (def.key === 'pan') {
            this.host.handleMessage({ type: 'setChannelPan', id: def.instrumentId, pan: Number(raw) });
          } else if (def.key === 'outputEnabled') {
            this.host.handleMessage({ type: 'setChannelOutput', id: def.instrumentId, enabled: Boolean(raw) });
          } else if (def.key === 'solo') {
            this.host.handleMessage({ type: 'setChannelSolo', id: def.instrumentId, solo: Boolean(raw) });
          }
        }
        return true;
      case 'studio':
        if (def.key === 'activeInstrument' && typeof raw === 'string') {
          this.host.handleMessage({ type: 'setActiveInstrument', id: raw });
        } else if (def.key === 'hostBpm') {
          this.host.handleMessage({ type: 'setHostTransport', bpm: Number(raw) });
        } else if (def.key === 'modWheel') {
          this.host.modWheelDirect(Number(raw));
        } else if (def.key === 'velocity') {
          this.host.setVelocityDirect(Number(raw));
        } else if (def.key.startsWith('macro')) {
          const mIdx = Number(def.key.slice(5));
          if (mIdx >= 1 && mIdx <= 8) {
            this.host.setMacroDirect(mIdx, Number(raw));
          }
        } else if (def.key === 'enabled' || def.key === 'tempC' || def.key === 'humidityPct') {
          this.host.handleMessage({
            type: 'setEnvImpact',
            env: {
              ...this.host.envImpact,
              [def.key]: raw,
            },
          });
        }
        return true;
    }
  }

  getNormalizedParamByVstId(vstId: number): number {
    return this.normalizedCache.get(vstId) ?? 0;
  }

  handleMessageJson(json: string): void {
    try {
      const msg = JSON.parse(json) as WorkletMessage;
      if (!msg || typeof msg !== 'object') return;
      this.host.handleMessage(msg);
      // Keep normalized cache synchronized when DSP receives direct messages from UI
      if (msg.type === 'setParam') {
        const def = getParamDef(`${msg.id}.${msg.key}`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.value));
        if (msg.key === 'dawSync' && Boolean(msg.value)) {
          const bpmDef = getParamDef(`${msg.id}.bpm`);
          if (bpmDef) this.normalizedCache.set(bpmDef.vstId, normalizeParamValue(bpmDef, this.host.hostBpm));
        }
      } else if (msg.type === 'setParams') {
        for (const [k, v] of Object.entries(msg.params)) {
          const def = getParamDef(`${msg.id}.${k}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, v));
        }
      } else if (msg.type === 'setHostTransport') {
        const def = getParamDef('studio.hostBpm');
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, this.host.hostBpm));
      } else if (msg.type === 'syncAllBpm') {
        const exported = this.host.exportState();
        for (const [id, params] of Object.entries(exported.instruments)) {
          if (params.bpm !== undefined) {
            const def = getParamDef(`${id}.bpm`);
            if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, params.bpm));
          }
          if (params.dawSync !== undefined) {
            const def = getParamDef(`${id}.dawSync`);
            if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, params.dawSync));
          }
        }
      } else if (msg.type === 'fxParam') {
        const def = getParamDef(`fx.global.${msg.key}`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.value));
      } else if (msg.type === 'fxParams') {
        for (const [k, v] of Object.entries(msg.params)) {
          const def = getParamDef(`fx.global.${k}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, v));
        }
      } else if (msg.type === 'channelFxParam') {
        const def = getParamDef(`fx.${msg.id}.${msg.key}`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.value));
      } else if (msg.type === 'channelFxParams') {
        for (const [k, v] of Object.entries(msg.params)) {
          const def = getParamDef(`fx.${msg.id}.${k}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, v));
        }
      } else if (msg.type === 'setChannelGain') {
        const def = getParamDef(`mixer.${msg.id}.gain`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.gain));
      } else if (msg.type === 'setChannelPan') {
        const def = getParamDef(`mixer.${msg.id}.pan`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.pan));
      } else if (msg.type === 'setChannelOutput') {
        const def = getParamDef(`mixer.${msg.id}.outputEnabled`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.enabled));
      } else if (msg.type === 'setChannelSolo') {
        const def = getParamDef(`mixer.${msg.id}.solo`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.solo));
      } else if (msg.type === 'setActiveInstrument') {
        const def = getParamDef('studio.activeInstrument');
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.id));
      } else if (msg.type === 'modWheel') {
        const def = getParamDef('studio.modWheel');
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.norm));
      } else if (msg.type === 'setVelocity') {
        const def = getParamDef('studio.velocity');
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.value));
      } else if (msg.type === 'setMacro') {
        const def = getParamDef(`studio.macro${msg.index}`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, msg.value));
      } else if (msg.type === 'setModRoutes' && msg.macroStates) {
        for (let i = 0; i < 8; i++) {
          const st = msg.macroStates[i];
          if (!st) continue;
          const def = getParamDef(`studio.macro${st.id}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, st.value));
        }
      } else if (msg.type === 'setEnvImpact') {
        const e1 = getParamDef('env.enabled');
        const e2 = getParamDef('env.tempC');
        const e3 = getParamDef('env.humidityPct');
        if (e1) this.normalizedCache.set(e1.vstId, normalizeParamValue(e1, msg.env.enabled));
        if (e2) this.normalizedCache.set(e2.vstId, normalizeParamValue(e2, msg.env.tempC));
        if (e3) this.normalizedCache.set(e3.vstId, normalizeParamValue(e3, msg.env.humidityPct));
      }
    } catch {
      // ignore malformed JSON
    }
  }

  exportStateJson(): string {
    return JSON.stringify(this.host.exportState());
  }

  importStateJson(json: string): boolean {
    try {
      const parsed = JSON.parse(json) as Partial<VibeVoltStudioState>;
      if (!isVibeVoltStudioState(parsed)) return false;
      this.host.importState(parsed);
      // Sync normalizedCache
      const exported = this.host.exportState();
      const activeDef = getParamDef('studio.activeInstrument');
      if (activeDef) this.normalizedCache.set(activeDef.vstId, normalizeParamValue(activeDef, exported.activeId));
      const hostBpmDef = getParamDef('studio.hostBpm');
      if (hostBpmDef && exported.hostBpm !== undefined) {
        this.normalizedCache.set(hostBpmDef.vstId, normalizeParamValue(hostBpmDef, exported.hostBpm));
      }
      const mwDef = getParamDef('studio.modWheel');
      if (mwDef && exported.modWheelValue !== undefined) {
        this.normalizedCache.set(mwDef.vstId, normalizeParamValue(mwDef, exported.modWheelValue));
      }
      if (Array.isArray(exported.macros)) {
        for (const mac of exported.macros) {
          const macDef = getParamDef(`studio.macro${mac.id}`);
          if (macDef) this.normalizedCache.set(macDef.vstId, normalizeParamValue(macDef, mac.value));
        }
      }
      for (const [id, params] of Object.entries(exported.instruments)) {
        for (const [k, v] of Object.entries(params)) {
          const def = getParamDef(`${id}.${k}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, v));
        }
      }
      for (const [k, v] of Object.entries(exported.globalFx)) {
        const def = getParamDef(`fx.global.${k}`);
        if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, v));
      }
      for (const [id, params] of Object.entries(exported.channelFx)) {
        for (const [k, v] of Object.entries(params)) {
          const def = getParamDef(`fx.${id}.${k}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, v));
        }
      }
      for (const [id, ch] of Object.entries(exported.channels)) {
        for (const key of ['gain', 'pan', 'outputEnabled', 'solo'] as const) {
          const def = getParamDef(`mixer.${id}.${key}`);
          if (def) this.normalizedCache.set(def.vstId, normalizeParamValue(def, ch[key]));
        }
      }
      return true;
    } catch {
      return false;
    }
  }

  getStepsJson(): string {
    return JSON.stringify(this.host.getSteps());
  }

  getMetersJson(): string {
    return JSON.stringify(this.host.getMeters());
  }
}

export function createVstDspRuntime(): VstDspRuntime {
  return new VstDspRuntimeImpl();
}

(globalThis as unknown as { __vvDsp?: VstDspRuntime }).__vvDsp = createVstDspRuntime();
