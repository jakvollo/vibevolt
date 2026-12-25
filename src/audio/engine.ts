import { DEFAULT_ENVIRONMENT, type EnvironmentState } from '../dsp/common/envImpact.ts';
import { createDefaultFxState } from '../dsp/fx/masterRack.ts';
import { CHANNEL_ORDER, VoltDspHost, type WorkletMessage } from '../dsp/host.ts';
import type { Mvs20PatchCable } from '../dsp/synths/mvs20.ts';
import {
  BPM_INSTRUMENT_IDS,
  denormalizeParamValue,
  getParamByVstId,
  getParamDef,
  normalizeParamValue,
} from '../state/paramRegistry.ts';
import { getNativeHost, makePresetFilename } from '../state/presetFiles.ts';
import { SYNTH_PRESETS, type PresetCategory, type SynthPreset } from '../state/presets.ts';
import {
  computeModulatedNumericValue,
  computeModulationVisualInfo,
  createDefaultMacros,
  isVibeVoltStudioState,
  type MacroSlotState,
  type ModRoute,
  type ModSourceId,
  type ModVisualInfo,
  type VibeVoltStudioState,
} from '../state/studioState.ts';

const STUDIO_SESSION_KEY = 'vibevolt_studio_session_v1';

export type StepPositions = {
  shlol: number;
  d808: number;
  d909: number;
  leandrum: number;
  vdsv: number;
};

export interface AudioStatusInfo {
  mode: 'idle' | 'starting' | 'worklet' | 'fallback' | 'suspended' | 'error';
  sampleRate: number;
  detail?: string;
}

export interface ChannelMixerState {
  id: string;
  busIndex: number; // 1..14 (VST Out (2k-1)-(2k))
  outputEnabled: boolean;
  solo: boolean;
  gain: number; // Final post-FX Master Level per synth (0..1.5)
  pan: number; // -1..+1
}

export type MeterMap = Record<string, { peakL: number; peakR: number }>;

export interface HostTransportState {
  bpm: number;
  playing: boolean;
  hasHostClock: boolean;
}

type StepListener = (steps: StepPositions) => void;
type MidiStatusListener = (status: string) => void;
type AudioStatusListener = (status: AudioStatusInfo) => void;
type ChannelListener = () => void;
type MeterListener = (meters: MeterMap) => void;
type EnvListener = (env: EnvironmentState) => void;
type PresetListener = (id: string) => void;
type ParamChangeListener = (id: string, key: string, value: number | string | boolean) => void;
type HostTransportListener = (state: HostTransportState) => void;

export class VoltAudioEngine {
  private ctx: AudioContext | null = null;
  private workletNode: AudioWorkletNode | null = null;
  private fallbackHost: VoltDspHost | null = null;
  private fallbackNode: ScriptProcessorNode | null = null;
  private analyser: AnalyserNode | null = null;
  private initPromise: Promise<void> | null = null;
  private status: AudioStatusInfo = { mode: 'idle', sampleRate: 48000 };

  private activeId = 'modelv';
  private stepListeners = new Set<StepListener>();
  private midiListeners = new Set<MidiStatusListener>();
  private statusListeners = new Set<AudioStatusListener>();
  private channelListeners = new Set<ChannelListener>();
  private meterListeners = new Set<MeterListener>();
  private envListeners = new Set<EnvListener>();
  private presetListeners = new Set<PresetListener>();
  private paramChangeListeners = new Set<ParamChangeListener>();
  private hostTransportListeners = new Set<HostTransportListener>();
  private activeNotes = new Set<number>();
  private noteTargetByMidi = new Map<number, string>();
  private noteListeners = new Set<(notes: Set<number>) => void>();
  private midiInitialized = false;
  private hostBpm = 120;
  private hostPlaying = false;
  private hasNativeHostClock = false;

  // Local mirror of per-instrument state so switching panels preserves exact knob positions!
  private paramStore: Record<string, Record<string, number | string | boolean>> = {};
  private mvs20Cables: Mvs20PatchCable[] = [];
  private shlolNotes: number[] = [36, 48, 36, 43, 48, 39, 43, 48, 36, 48, 46, 43, 39, 43, 41, 39];
  private drumPatterns: Record<string, Record<string, boolean[]>> = {};
  private drumAccents: Record<string, boolean[]> = {};
  private drumPlaying: Record<string, boolean> = { d808: false, d909: false, leandrum: false, vdsv: false };
  private shlolPlaying = false;
  private selectedPresetKeys: Record<string, string> = {};
  modWheelValue = 0;
  modWheelEnabled = true;
  velocityValue = 0.88;
  velocityEnabled = true;
  macros: MacroSlotState[] = createDefaultMacros();
  modRoutes: ModRoute[] = [];
  private modListeners = new Set<() => void>();
  private macroValuesScratch = new Float64Array(8);

  public fxState: Record<string, number | string | boolean> = createDefaultFxState();
  public channelFxStates: Record<string, Record<string, number | string | boolean>> = {};
  public channelStates: Record<string, ChannelMixerState> = {};
  public envImpactState: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  public meters: MeterMap = {};

  constructor() {
    CHANNEL_ORDER.forEach((id, idx) => {
      this.channelStates[id] = {
        id,
        busIndex: idx + 1,
        outputEnabled: true,
        solo: false,
        gain: 1.0,
        pan: 0.0,
      };
      this.channelFxStates[id] = createDefaultFxState();
      this.meters[id] = { peakL: 0, peakR: 0 };
    });

    for (const [id, list] of Object.entries(SYNTH_PRESETS)) {
      if (list[0]) {
        this.selectedPresetKeys[id] = `factory:${list[0].filename ?? makePresetFilename(list[0].name, 0)}`;
        this.paramStore[id] = { ...list[0].params };
        if (list[0].mvs20Cables) this.mvs20Cables = [...list[0].mvs20Cables];
        if (list[0].shlolNotes) this.shlolNotes = [...list[0].shlolNotes];
        if (list[0].drumPattern) {
          this.drumPatterns[id] = {};
          for (const [v, arr] of Object.entries(list[0].drumPattern)) {
            this.drumPatterns[id][v] = [...arr];
          }
        }
        this.drumAccents[id] = list[0].drumAccents
          ? [...list[0].drumAccents]
          : Array.from({ length: 16 }, (_, i) => i % 4 === 0);
        if (Array.isArray(list[0].modRoutes)) {
          list[0].modRoutes.forEach((rt, rIdx) => {
            const target = rt.target.includes('.') ? rt.target : `${id}.${rt.target}`;
            this.modRoutes.push({
              id: `preset_${id}_${rIdx}`,
              source: rt.source,
              target,
              min: Math.max(0, Math.min(1, rt.min)),
              max: Math.max(0, Math.min(1, rt.max)),
              depth: Math.max(-1, Math.min(1, rt.depth)),
              bipolar: rt.bipolar,
            });
          });
        }
      }
    }
  }

  private setStatus(next: AudioStatusInfo): void {
    this.status = next;
    this.statusListeners.forEach((cb) => cb(next));
  }

  getStatus(): AudioStatusInfo {
    return this.status;
  }

  onStatusChange(cb: AudioStatusListener): () => void {
    this.statusListeners.add(cb);
    cb(this.status);
    return () => this.statusListeners.delete(cb);
  }

  onChannelsChange(cb: ChannelListener): () => void {
    this.channelListeners.add(cb);
    return () => this.channelListeners.delete(cb);
  }

  onMeters(cb: MeterListener): () => void {
    this.meterListeners.add(cb);
    return () => this.meterListeners.delete(cb);
  }

  onEnvChange(cb: EnvListener): () => void {
    this.envListeners.add(cb);
    return () => this.envListeners.delete(cb);
  }

  onPresetChange(cb: PresetListener): () => void {
    this.presetListeners.add(cb);
    return () => this.presetListeners.delete(cb);
  }

  onParamChange(cb: ParamChangeListener): () => void {
    this.paramChangeListeners.add(cb);
    return () => this.paramChangeListeners.delete(cb);
  }

  private emitParamChange(id: string, key: string, value: number | string | boolean): void {
    this.paramChangeListeners.forEach((cb) => cb(id, key, value));
  }

  onHostTransportChange(cb: HostTransportListener): () => void {
    this.hostTransportListeners.add(cb);
    return () => this.hostTransportListeners.delete(cb);
  }

  getHostTransport(): HostTransportState {
    return {
      bpm: this.hostBpm,
      playing: this.hostPlaying,
      hasHostClock: this.hasNativeHostClock,
    };
  }

  isClockInstrument(id: string): boolean {
    return (BPM_INSTRUMENT_IDS as readonly string[]).includes(id);
  }

  isInstrumentDawSync(id: string): boolean {
    return Boolean(this.paramStore[id]?.dawSync);
  }

  areAllDawSynced(): boolean {
    return BPM_INSTRUMENT_IDS.every((id) => Boolean(this.paramStore[id]?.dawSync));
  }

  getEffectiveInstrumentBpm(id: string): number {
    if (this.isInstrumentDawSync(id)) return this.hostBpm;
    const raw = Number(this.paramStore[id]?.bpm ?? this.hostBpm);
    return Number.isFinite(raw) ? Math.max(40, Math.min(240, raw)) : this.hostBpm;
  }

  getSyncBpmFor(scopeId: string): number {
    return scopeId === 'shlol' ? this.getEffectiveInstrumentBpm('shlol') : this.hostBpm;
  }

  setHostTransport(bpm: number, playing = false, hasHostClock?: boolean): void {
    const safeBpm = Math.max(40, Math.min(240, Number.isFinite(bpm) ? bpm : 120));
    const roundedHostBpm = Math.round(safeBpm * 100) / 100;
    const changed =
      Math.abs(this.hostBpm - roundedHostBpm) > 0.001 ||
      this.hostPlaying !== Boolean(playing) ||
      (hasHostClock !== undefined && this.hasNativeHostClock !== Boolean(hasHostClock));

    this.hostBpm = roundedHostBpm;
    this.hostPlaying = Boolean(playing);
    if (hasHostClock !== undefined) {
      this.hasNativeHostClock = Boolean(hasHostClock);
    }

    this.post({
      type: 'setHostTransport',
      bpm: this.hostBpm,
      playing: this.hostPlaying,
      hasHostClock: this.hasNativeHostClock,
    });

    for (const id of BPM_INSTRUMENT_IDS) {
      if (this.isInstrumentDawSync(id)) {
        if (!this.paramStore[id]) this.paramStore[id] = {};
        if (this.paramStore[id].bpm !== this.hostBpm) {
          this.paramStore[id].bpm = this.hostBpm;
          this.emitParamChange(id, 'bpm', this.hostBpm);
        }
      }
    }

    if (!hasHostClock) {
      this.notifyNativeParam('studio.hostBpm', Math.round(this.hostBpm));
    }
    if (changed) {
      this.hostTransportListeners.forEach((cb) => cb(this.getHostTransport()));
    }
  }

  setInstrumentDawSync(id: string, enabled: boolean): void {
    if (!this.isClockInstrument(id)) return;
    const next = Boolean(enabled);
    if (!this.paramStore[id]) this.paramStore[id] = {};
    this.paramStore[id].dawSync = next;
    if (next) {
      this.paramStore[id].bpm = this.hostBpm;
    }
    this.post({ type: 'setParam', id, key: 'dawSync', value: next });
    this.notifyNativeParam(`${id}.dawSync`, next);
    this.emitParamChange(id, 'dawSync', next);
    if (next) {
      this.notifyNativeParam(`${id}.bpm`, Math.round(this.hostBpm));
      this.emitParamChange(id, 'bpm', this.hostBpm);
    }
    this.hostTransportListeners.forEach((cb) => cb(this.getHostTransport()));
  }

  syncAllBpmToCurrent(): { bpm: number; dawSynced: boolean; sourceId: string } {
    let sourceId = this.isClockInstrument(this.activeId) ? this.activeId : '';
    if (!sourceId) {
      sourceId = BPM_INSTRUMENT_IDS.find((id) => this.isInstrumentSequencerActive(id)) ?? '';
    }
    const useDawSync = sourceId ? this.isInstrumentDawSync(sourceId) : this.areAllDawSynced();
    const targetBpm = sourceId ? this.getEffectiveInstrumentBpm(sourceId) : this.hostBpm;
    const effectiveBpm = useDawSync ? this.hostBpm : targetBpm;

    this.post({
      type: 'syncAllBpm',
      bpm: effectiveBpm,
      dawSyncAll: useDawSync,
      sourceId: sourceId || undefined,
      alignPhase: true,
    });

    for (const id of BPM_INSTRUMENT_IDS) {
      if (!this.paramStore[id]) this.paramStore[id] = {};
      this.paramStore[id].dawSync = useDawSync;
      this.paramStore[id].bpm = effectiveBpm;
      this.notifyNativeParam(`${id}.dawSync`, useDawSync);
      this.notifyNativeParam(`${id}.bpm`, Math.round(effectiveBpm));
      this.emitParamChange(id, 'dawSync', useDawSync);
      this.emitParamChange(id, 'bpm', effectiveBpm);
    }
    this.hostTransportListeners.forEach((cb) => cb(this.getHostTransport()));
    return {
      bpm: effectiveBpm,
      dawSynced: useDawSync,
      sourceId: sourceId || 'master',
    };
  }

  toggleAllDawSync(): boolean {
    const nextSynced = !this.areAllDawSynced();
    this.post({
      type: 'syncAllBpm',
      bpm: this.hostBpm,
      dawSyncAll: nextSynced,
      alignPhase: nextSynced,
    });
    for (const id of BPM_INSTRUMENT_IDS) {
      if (!this.paramStore[id]) this.paramStore[id] = {};
      this.paramStore[id].dawSync = nextSynced;
      if (nextSynced) {
        this.paramStore[id].bpm = this.hostBpm;
        this.notifyNativeParam(`${id}.bpm`, Math.round(this.hostBpm));
      }
      this.notifyNativeParam(`${id}.dawSync`, nextSynced);
      this.emitParamChange(id, 'dawSync', nextSynced);
      if (nextSynced) {
        this.emitParamChange(id, 'bpm', this.hostBpm);
      }
    }
    this.hostTransportListeners.forEach((cb) => cb(this.getHostTransport()));
    return nextSynced;
  }

  private emitChannels(): void {
    this.channelListeners.forEach((cb) => cb());
  }

  private post(msg: WorkletMessage): void {
    const host = getNativeHost() as (ReturnType<typeof getNativeHost> & { dispatchDspMessage?: (json: string) => void }) | undefined;
    if (host?.isNativeHost && host.dispatchDspMessage) {
      host.dispatchDspMessage(JSON.stringify(msg));
    }
    if (this.workletNode) {
      this.workletNode.port.postMessage(msg);
    } else if (this.fallbackHost) {
      this.fallbackHost.handleMessage(msg);
    }
  }

  private pushInitialState(): void {
    this.post({ type: 'setActiveInstrument', id: this.activeId });
    this.post({ type: 'setEnvImpact', env: this.envImpactState });
    this.post({
      type: 'setHostTransport',
      bpm: this.hostBpm,
      playing: this.hostPlaying,
      hasHostClock: this.hasNativeHostClock,
    });
    for (const [id, params] of Object.entries(this.paramStore)) {
      this.post({ type: 'setParams', id, params });
    }
    this.post({ type: 'mvs20Cables', cables: this.mvs20Cables });
    this.post({ type: 'shlolSeqNotes', notes: this.shlolNotes });
    for (const [id, pat] of Object.entries(this.drumPatterns)) {
      this.post({ type: 'drumPattern', id, pattern: pat, accents: this.drumAccents[id] });
    }
    this.post({ type: 'fxParams', params: this.fxState });
    for (const id of CHANNEL_ORDER) {
      const ch = this.channelStates[id];
      this.post({ type: 'setChannelOutput', id, enabled: ch.outputEnabled });
      this.post({ type: 'setChannelSolo', id, solo: ch.solo });
      this.post({ type: 'setChannelGain', id, gain: ch.gain });
      this.post({ type: 'setChannelPan', id, pan: ch.pan });
      this.post({ type: 'channelFxParams', id, params: this.channelFxStates[id] });
    }
    this.post({ type: 'modWheel', id: this.activeId, norm: this.modWheelValue });
    this.post({ type: 'setVelocity', value: this.velocityValue });
    this.post({
      type: 'setModRoutes',
      routes: this.modRoutes,
      macroStates: this.macros,
      modWheelEnabled: this.modWheelEnabled,
      velocityEnabled: this.velocityEnabled,
    });
  }

  async ensureStarted(): Promise<void> {
    if (getNativeHost()?.isNativeHost) {
      this.setStatus({ mode: 'worklet', sampleRate: 48000, detail: 'VST3 Native Audio' });
      this.pushInitialState();
      return;
    }

    if (this.ctx) {
      if (this.ctx.state === 'suspended') {
        try {
          await this.ctx.resume();
        } catch {
          // ignore
        }
      }
      if (this.workletNode || this.fallbackNode) {
        const readyMode = this.workletNode ? 'worklet' : 'fallback';
        this.setStatus({
          mode: this.ctx.state === 'running' ? readyMode : 'suspended',
          sampleRate: this.ctx.sampleRate,
        });
        return;
      }
    }

    if (this.initPromise) return this.initPromise;

    this.setStatus({ mode: 'starting', sampleRate: 48000 });

    this.initPromise = (async () => {
      try {
        const AudioCtx =
          window.AudioContext ||
          (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
        if (!AudioCtx) {
          throw new Error('Brak obsługi Web Audio API w tej przeglądarce');
        }

        const ctx = this.ctx ?? new AudioCtx({ latencyHint: 'interactive' });
        this.ctx = ctx;

        const resumePromise = ctx.state === 'suspended' ? ctx.resume().catch(() => {}) : Promise.resolve();

        const analyser = this.analyser ?? ctx.createAnalyser();
        analyser.fftSize = 1024;
        analyser.smoothingTimeConstant = 0.7;
        this.analyser = analyser;

        const syncState = () => {
          if (!this.ctx) return;
          if (!this.workletNode && !this.fallbackNode) return;
          const activeMode = this.workletNode ? 'worklet' : 'fallback';
          this.setStatus({
            mode: this.ctx.state === 'running' ? activeMode : 'suspended',
            sampleRate: this.ctx.sampleRate,
          });
        };
        ctx.onstatechange = syncState;

        let usedWorklet = false;
        if (ctx.audioWorklet && typeof AudioWorkletNode !== 'undefined') {
          try {
            const inlineCode = (window as unknown as { __VOLT_WORKLET_CODE__?: string }).__VOLT_WORKLET_CODE__;
            let moduleUrl: string | null = null;
            let revokeAfter = false;

            if (inlineCode) {
              const blob = new Blob([inlineCode], { type: 'text/javascript' });
              moduleUrl = URL.createObjectURL(blob);
              revokeAfter = true;
            } else if (window.location.protocol !== 'file:') {
              const candidate = new URL('synth-processor.js', document.baseURI).href;
              const probe = await fetch(candidate, { method: 'GET' });
              if (probe.ok) {
                moduleUrl = candidate;
              }
            }

            if (moduleUrl) {
              await Promise.race([
                ctx.audioWorklet.addModule(moduleUrl),
                new Promise<never>((_, rej) =>
                  setTimeout(() => rej(new Error('AudioWorklet timeout')), 2000)
                ),
              ]);
              if (revokeAfter) URL.revokeObjectURL(moduleUrl);

              let node: AudioWorkletNode;
              try {
                node = new AudioWorkletNode(ctx, 'vibevolt-processor', {
                  numberOfInputs: 0,
                  numberOfOutputs: 15,
                  outputChannelCount: new Array(15).fill(2),
                });
              } catch {
                node = new AudioWorkletNode(ctx, 'vibevolt-processor', {
                  numberOfInputs: 0,
                  numberOfOutputs: 1,
                  outputChannelCount: [2],
                });
              }

              node.connect(analyser, 0);
              analyser.connect(ctx.destination);
              node.port.onmessage = (ev) => {
                if (ev.data?.type === 'steps') {
                  this.stepListeners.forEach((cb) => cb(ev.data.steps as StepPositions));
                } else if (ev.data?.type === 'meters') {
                  this.meters = ev.data.meters as MeterMap;
                  this.meterListeners.forEach((cb) => cb(this.meters));
                }
              };
              this.workletNode = node;
              usedWorklet = true;
            }
          } catch (workletErr) {
            console.warn('[VibeVolt] AudioWorklet niedostępny, przełączam na ScriptProcessor fallback:', workletErr);
          }
        }

        if (!usedWorklet) {
          const host = new VoltDspHost();
          const sp = ctx.createScriptProcessor(512, 0, 2);
          let stepCtr = 0;
          sp.onaudioprocess = (ev) => {
            const outL = ev.outputBuffer.getChannelData(0);
            const outR = ev.outputBuffer.numberOfChannels > 1 ? ev.outputBuffer.getChannelData(1) : outL;
            host.renderBlock(outL, outR, outL.length, ctx.sampleRate);
            stepCtr++;
            if (stepCtr >= 4) {
              stepCtr = 0;
              const steps = host.getSteps();
              this.stepListeners.forEach((cb) => cb(steps));
              this.meters = host.getMeters();
              this.meterListeners.forEach((cb) => cb(this.meters));
            }
          };
          sp.connect(analyser);
          analyser.connect(ctx.destination);
          this.fallbackHost = host;
          this.fallbackNode = sp;
        }

        await resumePromise;
        if (ctx.state === 'suspended') {
          await ctx.resume().catch(() => {});
        }

        this.pushInitialState();
        syncState();

        if (!this.midiInitialized) {
          this.midiInitialized = true;
          this.initWebMidi();
        }
      } catch (err) {
        this.initPromise = null;
        const msg = err instanceof Error ? err.message : String(err);
        console.error('[VibeVolt] Błąd uruchomienia silnika audio:', err);
        this.setStatus({ mode: 'error', sampleRate: 48000, detail: msg });
      }
    })();

    return this.initPromise;
  }

  private initWebMidi(): void {
    if (typeof navigator === 'undefined' || !('requestMIDIAccess' in navigator)) {
      this.emitMidiStatus('Web MIDI: brak wsparcia (klawiatura PC / ekranowa)');
      return;
    }
    navigator
      .requestMIDIAccess()
      .then((access) => {
        const updateInputs = () => {
          const names: string[] = [];
          access.inputs.forEach((input) => {
            names.push(input.name || 'MIDI Device');
            input.onmidimessage = (msg) => {
              if (!msg.data || msg.data.length < 2) return;
              const status = msg.data[0] & 0xf0;
              const d1 = msg.data[1];
              const d2 = msg.data.length > 2 ? msg.data[2] : 0;
              if (status === 0x90 && d2 > 0) {
                this.noteOn(d1, d2 / 127, true);
              } else if (status === 0x80 || (status === 0x90 && d2 === 0)) {
                this.noteOff(d1);
              } else if (status === 0xb0 && d1 === 1) {
                this.setModWheel(d2 / 127);
              } else if (status === 0xe0) {
                const bend = ((d2 << 7) | d1) - 8192;
                this.setPitchBend(bend / 8192);
              }
            };
          });
          this.emitMidiStatus(
            names.length > 0 ? `MIDI: ${names.join(', ')}` : 'MIDI: gotowy'
          );
        };
        updateInputs();
        access.onstatechange = updateInputs;
      })
      .catch(() => {
        this.emitMidiStatus('MIDI: brak uprawnień');
      });
  }

  private emitMidiStatus(s: string): void {
    this.midiListeners.forEach((cb) => cb(s));
  }

  onMidiStatus(cb: MidiStatusListener): () => void {
    this.midiListeners.add(cb);
    return () => this.midiListeners.delete(cb);
  }

  onSteps(cb: StepListener): () => void {
    this.stepListeners.add(cb);
    return () => this.stepListeners.delete(cb);
  }

  private noteTriggerListeners = new Set<(midi: number, activeId: string) => void>();

  onNotesChange(cb: (notes: Set<number>) => void): () => void {
    this.noteListeners.add(cb);
    return () => this.noteListeners.delete(cb);
  }

  onNoteTrigger(cb: (midi: number, activeId: string) => void): () => void {
    this.noteTriggerListeners.add(cb);
    return () => this.noteTriggerListeners.delete(cb);
  }

  getAnalyser(): AnalyserNode | null {
    return this.analyser;
  }

  getMultiOutNode(): AudioWorkletNode | null {
    return this.workletNode;
  }

  private syncTimer: number | null = null;

  private notifyNativeParam(canonicalId: string, rawValue: number | string | boolean): void {
    const def = getParamDef(canonicalId);
    const host = getNativeHost();
    if (def && host?.notifyParamChange) {
      host.notifyParamChange(canonicalId, def.vstId, normalizeParamValue(def, rawValue), rawValue);
    }
    this.scheduleStateSync();
  }

  private scheduleStateSync(): void {
    if (typeof window === 'undefined') return;
    if (this.syncTimer !== null) return;
    this.syncTimer = window.setTimeout(() => {
      this.syncTimer = null;
      this.saveSessionSnapshot();
    }, 120);
  }

  isRunning(): boolean {
    if (getNativeHost()?.isNativeHost) return true;
    return this.ctx !== null && this.ctx.state === 'running' && (this.workletNode !== null || this.fallbackNode !== null);
  }

  setActiveInstrument(id: string): void {
    const prevId = this.activeId;
    if (prevId !== id && this.activeNotes.size > 0) {
      for (const midi of this.activeNotes) {
        const targetId = this.noteTargetByMidi.get(midi) ?? prevId;
        this.noteTargetByMidi.delete(midi);
        this.post({ type: 'noteOff', id: targetId, midi });
      }
      this.activeNotes.clear();
      this.noteListeners.forEach((cb) => cb(this.activeNotes));
    }
    this.activeId = id;
    this.post({ type: 'setActiveInstrument', id });
    this.notifyNativeParam('studio.activeInstrument', id);
  }

  getActiveInstrument(): string {
    return this.activeId;
  }

  getChannelState(id: string): ChannelMixerState {
    return (
      this.channelStates[id] ?? {
        id,
        busIndex: 1,
        outputEnabled: true,
        solo: false,
        gain: 1.0,
        pan: 0.0,
      }
    );
  }

  setChannelOutput(id: string, enabled: boolean): void {
    if (!this.channelStates[id]) return;
    this.channelStates[id].outputEnabled = enabled;
    this.post({ type: 'setChannelOutput', id, enabled });
    this.emitChannels();
    this.notifyNativeParam(`mixer.${id}.outputEnabled`, enabled);
  }

  setChannelSolo(id: string, solo: boolean): void {
    if (!this.channelStates[id]) return;
    this.channelStates[id].solo = solo;
    this.post({ type: 'setChannelSolo', id, solo });
    this.emitChannels();
    this.notifyNativeParam(`mixer.${id}.solo`, solo);
  }

  setChannelGain(id: string, gain: number): void {
    if (!this.channelStates[id]) return;
    const clamped = Math.max(0, Math.min(1.5, gain));
    this.channelStates[id].gain = clamped;
    this.post({ type: 'setChannelGain', id, gain: clamped });
    this.emitChannels();
    this.notifyNativeParam(`mixer.${id}.gain`, clamped);
  }

  setChannelPan(id: string, pan: number): void {
    if (!this.channelStates[id]) return;
    const clamped = Math.max(-1, Math.min(1, pan));
    this.channelStates[id].pan = clamped;
    this.post({ type: 'setChannelPan', id, pan: clamped });
    this.emitChannels();
    this.notifyNativeParam(`mixer.${id}.pan`, clamped);
  }

  getChannelFxState(id: string): Record<string, number | string | boolean> {
    if (!this.channelFxStates[id]) {
      this.channelFxStates[id] = createDefaultFxState();
    }
    return this.channelFxStates[id];
  }

  setChannelFxParam(id: string, key: string, value: number | string | boolean): void {
    if (!this.channelFxStates[id]) {
      this.channelFxStates[id] = createDefaultFxState();
    }
    this.channelFxStates[id][key] = value;
    this.post({ type: 'channelFxParam', id, key, value });
    this.emitParamChange(`fx.${id}`, key, value);
    this.notifyNativeParam(`fx.${id}.${key}`, value);
  }

  setFxParam(key: string, value: number | string | boolean): void {
    this.fxState[key] = value;
    this.post({ type: 'fxParam', key, value });
    this.emitParamChange('fx.global', key, value);
    this.notifyNativeParam(`fx.global.${key}`, value);
  }

  getEnvImpact(): EnvironmentState {
    return this.envImpactState;
  }

  setEnvImpact(patch: Partial<EnvironmentState>): void {
    this.envImpactState = { ...this.envImpactState, ...patch };
    this.post({ type: 'setEnvImpact', env: this.envImpactState });
    this.envListeners.forEach((cb) => cb(this.envImpactState));
    if (patch.enabled !== undefined) this.notifyNativeParam('env.enabled', this.envImpactState.enabled);
    if (patch.tempC !== undefined) this.notifyNativeParam('env.tempC', this.envImpactState.tempC);
    if (patch.humidityPct !== undefined) this.notifyNativeParam('env.humidityPct', this.envImpactState.humidityPct);
  }

  stopInstrumentAudio(id: string): void {
    if (id === this.activeId) {
      this.activeNotes.clear();
      this.noteListeners.forEach((cb) => cb(this.activeNotes));
    }
    if (id === 'shlol') this.shlolPlaying = false;
    if (id in this.drumPlaying) this.drumPlaying[id] = false;
    this.post({ type: 'stopInstrument', id });
    this.emitChannels();
  }

  isInstrumentSequencerActive(id: string): boolean {
    if (id === 'shlol') return this.shlolPlaying;
    return Boolean(this.drumPlaying[id]);
  }

  getParams(id: string): Record<string, number | string | boolean> {
    return this.paramStore[id] ?? {};
  }

  getParam(id: string, key: string, fallback: number | string | boolean): number | string | boolean {
    const val = this.paramStore[id]?.[key];
    return val !== undefined ? val : fallback;
  }

  setParam(id: string, key: string, value: number | string | boolean): void {
    if (this.isClockInstrument(id) && key === 'dawSync') {
      this.setInstrumentDawSync(id, Boolean(value));
      return;
    }
    if (this.isClockInstrument(id) && key === 'bpm' && this.isInstrumentDawSync(id)) {
      this.emitParamChange(id, 'bpm', this.hostBpm);
      return;
    }
    if (!this.paramStore[id]) this.paramStore[id] = {};
    this.paramStore[id][key] = value;
    this.post({ type: 'setParam', id, key, value });
    this.notifyNativeParam(`${id}.${key}`, value);
    this.emitParamChange(id, key, value);
  }

  getSelectedPresetKey(id: string): string {
    return this.selectedPresetKeys[id] ?? '';
  }

  setSelectedPresetKey(id: string, key: string): void {
    this.selectedPresetKeys[id] = key;
    this.scheduleStateSync();
  }

  private belongsToInstrument(target: string, id: string): boolean {
    return target.startsWith(`${id}.`) || target.startsWith(`fx.${id}.`) || target.startsWith(`mixer.${id}.`);
  }

  captureInstrumentPreset(id: string, name: string, category: PresetCategory = 'User'): SynthPreset {
    const instRoutes = this.modRoutes
      .filter((r) => this.belongsToInstrument(r.target, id))
      .map((r) => ({
        source: r.source,
        target: r.target,
        min: r.min,
        max: r.max,
        depth: r.depth,
        ...(r.bipolar ? { bipolar: true } : {}),
      }));
    const preset: SynthPreset = {
      name,
      category,
      author: 'User',
      params: { ...(this.paramStore[id] ?? {}) },
      channelFx: { ...(this.channelFxStates[id] ?? createDefaultFxState()) },
      masterLevel: this.channelStates[id]?.gain ?? 1.0,
      ...(instRoutes.length > 0 ? { modRoutes: instRoutes } : {}),
    };
    if (id === 'mvs20') {
      preset.mvs20Cables = this.mvs20Cables.map((c) => ({ ...c }));
    } else if (id === 'shlol') {
      preset.shlolNotes = [...this.shlolNotes];
    } else if (this.drumPatterns[id]) {
      preset.drumPattern = Object.fromEntries(
        Object.entries(this.drumPatterns[id]).map(([k, arr]) => [k, [...arr]])
      );
      if (this.drumAccents[id]) preset.drumAccents = [...this.drumAccents[id]];
    }
    return preset;
  }

  applyPreset(id: string, preset: SynthPreset, presetKey?: string): void {
    if (presetKey) {
      this.selectedPresetKeys[id] = presetKey;
    }
    const dawLocked = this.isClockInstrument(id) && this.isInstrumentDawSync(id);
    const effectiveParams: Record<string, number | string | boolean> = { ...preset.params };
    if (dawLocked && preset.params.dawSync !== false) {
      effectiveParams.bpm = this.hostBpm;
      effectiveParams.dawSync = true;
    }
    this.paramStore[id] = { ...(this.paramStore[id] ?? {}), ...effectiveParams };
    this.post({ type: 'setParams', id, params: effectiveParams });
    if (preset.mvs20Cables) {
      this.setMvs20Cables(preset.mvs20Cables);
    }
    if (preset.shlolNotes) {
      this.shlolNotes = [...preset.shlolNotes];
      this.post({ type: 'shlolSeqNotes', notes: this.shlolNotes });
    }
    if (preset.drumPattern) {
      const full: Record<string, boolean[]> = {};
      const existing = this.drumPatterns[id] ?? {};
      for (const voice of Object.keys(existing)) {
        full[voice] = preset.drumPattern[voice]
          ? [...preset.drumPattern[voice]]
          : new Array<boolean>(16).fill(false);
      }
      for (const [voice, steps] of Object.entries(preset.drumPattern)) {
        full[voice] = [...steps];
      }
      this.drumPatterns[id] = full;
      if (preset.drumAccents) this.drumAccents[id] = [...preset.drumAccents];
      this.post({
        type: 'drumPattern',
        id,
        pattern: full,
        accents: this.drumAccents[id],
      });
      if (this.drumPlaying[id] && (effectiveParams.bpm !== undefined || dawLocked)) {
        const seqBpm = dawLocked ? this.hostBpm : Number(effectiveParams.bpm);
        this.post({ type: 'drumSeq', id, playing: true, bpm: seqBpm });
      }
    }
    if (preset.channelFx) {
      this.channelFxStates[id] = { ...createDefaultFxState(), ...preset.channelFx };
      this.post({ type: 'channelFxParams', id, params: this.channelFxStates[id] });
    }
    if (preset.masterLevel !== undefined) {
      this.setChannelGain(id, preset.masterLevel);
    }
    const keptRoutes = this.modRoutes.filter((r) => !this.belongsToInstrument(r.target, id));
    const presetRoutes: ModRoute[] = Array.isArray(preset.modRoutes)
      ? preset.modRoutes.map((rt, idx) => {
          if (rt.source.startsWith('macro')) {
            const mId = Number(rt.source.slice(5));
            if (mId >= 1 && mId <= 8 && this.macros[mId - 1]) {
              this.macros[mId - 1].visible = true;
            }
          }
          return {
            id: `preset_${id}_${idx}_${Date.now().toString(36)}`,
            source: rt.source,
            target: rt.target.includes('.') ? rt.target : `${id}.${rt.target}`,
            min: Math.max(0, Math.min(1, rt.min)),
            max: Math.max(0, Math.min(1, rt.max)),
            depth: Math.max(-1, Math.min(1, rt.depth)),
            bipolar: rt.bipolar,
          };
        })
      : [];
    if (preset.velocityEnabled !== undefined) this.velocityEnabled = Boolean(preset.velocityEnabled);
    if (preset.modWheelEnabled !== undefined) this.modWheelEnabled = Boolean(preset.modWheelEnabled);
    this.setModRoutes([...keptRoutes, ...presetRoutes]);

    for (const [k, v] of Object.entries(effectiveParams)) {
      this.emitParamChange(id, k, v);
    }
    this.presetListeners.forEach((cb) => cb(id));
  }

  getMvs20Cables(): Mvs20PatchCable[] {
    return this.mvs20Cables;
  }

  setMvs20Cables(cables: Mvs20PatchCable[]): void {
    this.mvs20Cables = cables.slice(0, 12);
    this.post({ type: 'mvs20Cables', cables: this.mvs20Cables });
  }

  getShLolNotes(): number[] {
    return this.shlolNotes;
  }

  setShLolNote(idx: number, midi: number): void {
    this.shlolNotes[idx] = midi;
    this.post({ type: 'shlolSeqNotes', notes: this.shlolNotes });
  }

  isShLolPlaying(): boolean {
    return this.shlolPlaying;
  }

  setShLolPlaying(playing: boolean): void {
    this.shlolPlaying = playing;
    this.setParam('shlol', 'seqPlaying', playing);
    this.emitChannels();
  }

  getDrumPattern(id: string): Record<string, boolean[]> {
    return this.drumPatterns[id] ?? {};
  }

  getDrumAccents(id: string): boolean[] {
    return this.drumAccents[id] ?? new Array<boolean>(16).fill(false);
  }

  isDrumPlaying(id: string): boolean {
    return Boolean(this.drumPlaying[id]);
  }

  setDrumPlaying(id: string, playing: boolean, bpm: number): void {
    this.drumPlaying[id] = playing;
    const effBpm = this.isInstrumentDawSync(id) ? this.hostBpm : bpm;
    if (!this.isInstrumentDawSync(id)) {
      this.setParam(id, 'bpm', effBpm);
    }
    this.post({ type: 'drumSeq', id, playing, bpm: effBpm });
    this.emitChannels();
  }

  setDrumStep(id: string, step: number, voiceId: string, active: boolean, accent?: boolean): void {
    if (!this.drumPatterns[id]) this.drumPatterns[id] = {};
    if (!this.drumPatterns[id][voiceId]) this.drumPatterns[id][voiceId] = new Array<boolean>(16).fill(false);
    this.drumPatterns[id][voiceId][step] = active;
    if (accent !== undefined) {
      if (!this.drumAccents[id]) this.drumAccents[id] = new Array<boolean>(16).fill(false);
      this.drumAccents[id][step] = accent;
    }
    this.post({ type: 'drumStep', id, step, voiceId, active, accent });
  }

  triggerDrumPad(id: string, padId: string, velocity = 1.0): void {
    this.ensureStarted().then(() => {
      this.post({ type: 'drumPad', id, padId, velocity });
    });
  }

  noteOn(midi: number, velocity = this.velocityValue, fromMidi = false): void {
    const safeVel = Math.max(0, Math.min(1, velocity));
    if (fromMidi && Math.abs(safeVel - this.velocityValue) > 0.002) {
      this.velocityValue = safeVel;
      this.emitModChange();
    }
    this.activeNotes.add(midi);
    this.noteListeners.forEach((cb) => cb(this.activeNotes));
    const targetId = this.activeId;
    this.noteTargetByMidi.set(midi, targetId);
    this.noteTriggerListeners.forEach((cb) => cb(midi, targetId));
    if (this.workletNode || this.fallbackHost) {
      if (this.ctx?.state === 'suspended') {
        this.ctx.resume().catch(() => {});
      }
      this.post({ type: 'noteOn', id: targetId, midi, velocity: safeVel });
      return;
    }
    const wasPressed = this.activeNotes.has(midi);
    this.ensureStarted().then(() => {
      if (this.activeNotes.has(midi)) {
        this.post({ type: 'noteOn', id: targetId, midi, velocity: safeVel });
      } else if (wasPressed) {
        this.post({ type: 'noteOn', id: targetId, midi, velocity: safeVel });
        setTimeout(() => {
          if (!this.activeNotes.has(midi)) {
            this.noteTargetByMidi.delete(midi);
            this.post({ type: 'noteOff', id: targetId, midi });
          }
        }, 200);
      }
    });
  }

  noteOff(midi: number): void {
    this.activeNotes.delete(midi);
    this.noteListeners.forEach((cb) => cb(this.activeNotes));
    const targetId = this.noteTargetByMidi.get(midi) ?? this.activeId;
    this.noteTargetByMidi.delete(midi);
    this.post({ type: 'noteOff', id: targetId, midi });
  }

  releaseActiveNotes(): void {
    const held = Array.from(this.activeNotes);
    for (const midi of held) {
      this.noteOff(midi);
    }
  }

  allNotesOff(): void {
    this.activeNotes.clear();
    this.noteTargetByMidi.clear();
    this.noteListeners.forEach((cb) => cb(this.activeNotes));
    const hadShLolSeq = this.shlolPlaying;
    if (hadShLolSeq) {
      this.shlolPlaying = false;
      if (this.paramStore.shlol) {
        this.paramStore.shlol.seqPlaying = false;
      }
    }
    this.post({ type: 'allNotesOff' });
    if (hadShLolSeq) {
      this.emitParamChange('shlol', 'seqPlaying', false);
      this.emitChannels();
    }
  }

  setPitchBend(norm: number): void {
    this.post({ type: 'pitchBend', id: this.activeId, norm });
  }

  private emitModChange(): void {
    for (let i = 0; i < 8; i++) this.macroValuesScratch[i] = this.macros[i]?.value ?? 0;
    for (const cb of this.modListeners) cb();
  }

  onModChange(cb: () => void): () => void {
    this.modListeners.add(cb);
    return () => this.modListeners.delete(cb);
  }

  isModSourceEnabled(source: ModSourceId): boolean {
    if (source === 'modWheel') return this.modWheelEnabled;
    if (source === 'velocity') return this.velocityEnabled;
    const mId = Number(source.slice(5));
    if (mId >= 1 && mId <= 8 && this.macros[mId - 1]) {
      return this.macros[mId - 1].enabled !== false;
    }
    return true;
  }

  setModSourceEnabled(source: ModSourceId, enabled: boolean): void {
    const next = Boolean(enabled);
    if (source === 'modWheel') {
      this.modWheelEnabled = next;
    } else if (source === 'velocity') {
      this.velocityEnabled = next;
    } else {
      const mId = Number(source.slice(5));
      if (mId >= 1 && mId <= 8 && this.macros[mId - 1]) {
        this.macros[mId - 1].enabled = next;
      }
    }
    this.post({ type: 'setModSourceEnabled', source, enabled: next });
    this.emitModChange();
    this.scheduleStateSync();
  }

  setModWheel(norm: number, fromHost = false): void {
    this.modWheelValue = Math.max(0, Math.min(1, norm));
    this.post({ type: 'modWheel', id: this.activeId, norm: this.modWheelValue });
    if (!fromHost) {
      this.notifyNativeParam('studio.modWheel', this.modWheelValue);
    }
    this.emitModChange();
  }

  setVelocity(norm: number, fromHost = false): void {
    this.velocityValue = Math.max(0, Math.min(1, norm));
    this.post({ type: 'setVelocity', value: this.velocityValue });
    if (!fromHost) {
      this.notifyNativeParam('studio.velocity', this.velocityValue);
    }
    this.emitModChange();
  }

  setMacroValue(id: number, value: number, fromHost = false): void {
    const slot = this.macros[id - 1];
    if (!slot) return;
    const v = Math.max(0, Math.min(1, value));
    slot.value = v;
    if (fromHost && !slot.visible && v > 0.001) {
      slot.visible = true;
    }
    this.post({ type: 'setMacro', index: id, value: v, name: slot.name, visible: slot.visible, enabled: slot.enabled !== false });
    if (!fromHost) {
      this.notifyNativeParam(`studio.macro${id}`, v);
    }
    this.emitModChange();
  }

  createMacroSlot(): MacroSlotState | null {
    const slot = this.macros.find((m) => !m.visible);
    if (!slot) return null;
    slot.visible = true;
    slot.enabled = true;
    this.post({ type: 'setMacro', index: slot.id, value: slot.value, name: slot.name, visible: true, enabled: true });
    this.emitModChange();
    return slot;
  }

  removeMacroSlot(id: number): void {
    const slot = this.macros[id - 1];
    if (!slot) return;
    slot.visible = false;
    slot.value = 0;
    slot.name = `MACRO ${id}`;
    slot.enabled = true;
    const srcKey: ModSourceId = `macro${id}` as ModSourceId;
    this.modRoutes = this.modRoutes.filter((r) => r.source !== srcKey);
    this.post({
      type: 'setModRoutes',
      routes: this.modRoutes,
      macroStates: this.macros,
      modWheelEnabled: this.modWheelEnabled,
      velocityEnabled: this.velocityEnabled,
    });
    this.notifyNativeParam(`studio.macro${id}`, 0);
    this.emitModChange();
  }

  renameMacro(id: number, name: string): void {
    const slot = this.macros[id - 1];
    if (!slot) return;
    slot.name = name.trim() || `MACRO ${id}`;
    this.post({ type: 'setMacro', index: id, value: slot.value, name: slot.name, visible: slot.visible, enabled: slot.enabled !== false });
    this.emitModChange();
  }

  setModRoutes(routes: ModRoute[]): void {
    this.modRoutes = routes.map((r) => ({ ...r }));
    this.post({
      type: 'setModRoutes',
      routes: this.modRoutes,
      macroStates: this.macros,
      modWheelEnabled: this.modWheelEnabled,
      velocityEnabled: this.velocityEnabled,
    });
    this.emitModChange();
    this.scheduleStateSync();
  }

  addModRoute(
    source: ModSourceId,
    target: string,
    min = 0,
    max = 1,
    depth = 0.5,
    bipolar = false
  ): ModRoute {
    if (source.startsWith('macro')) {
      const mId = Number(source.slice(5));
      if (mId >= 1 && mId <= 8 && this.macros[mId - 1]) {
        this.macros[mId - 1].visible = true;
      }
    }
    const route: ModRoute = {
      id: `mr_${Date.now().toString(36)}_${Math.random().toString(36).slice(2, 6)}`,
      source,
      target,
      min: Math.max(0, Math.min(1, min)),
      max: Math.max(0, Math.min(1, max)),
      depth: Math.max(-1, Math.min(1, depth)),
      bipolar,
    };
    this.setModRoutes([...this.modRoutes, route]);
    return route;
  }

  updateModRoute(id: string, patch: Partial<ModRoute>): void {
    const next = this.modRoutes.map((r) => (r.id === id ? { ...r, ...patch } : r));
    this.setModRoutes(next);
  }

  removeModRoute(id: string): void {
    this.setModRoutes(this.modRoutes.filter((r) => r.id !== id));
  }

  getRoutesForTarget(targetCanonicalId: string): ModRoute[] {
    return this.modRoutes.filter((r) => r.target === targetCanonicalId);
  }

  getActiveRoutesForTarget(targetCanonicalId: string): ModRoute[] {
    return this.modRoutes.filter(
      (r) => r.target === targetCanonicalId && this.isModSourceEnabled(r.source)
    );
  }

  getEffectiveModValue(targetCanonicalId: string, baseVal: number): number {
    if (this.modRoutes.length === 0) return baseVal;
    const def = getParamDef(targetCanonicalId);
    if (!def || def.kind === 'bool' || def.kind === 'enum') return baseVal;
    for (let i = 0; i < 8; i++) this.macroValuesScratch[i] = this.macros[i]?.value ?? 0;
    return computeModulatedNumericValue(
      baseVal,
      def.min,
      def.max,
      def.step ?? 0,
      this.modRoutes,
      targetCanonicalId,
      this.modWheelValue,
      this.macroValuesScratch,
      this.velocityValue,
      { modWheel: this.modWheelEnabled, velocity: this.velocityEnabled, macros: this.macros }
    );
  }

  getModVisualInfo(targetCanonicalId: string, baseVal: number, minFallback = 0, maxFallback = 1): ModVisualInfo | null {
    if (!this.modRoutes.some((r) => r.target === targetCanonicalId && this.isModSourceEnabled(r.source))) {
      return null;
    }
    const def = getParamDef(targetCanonicalId);
    if (def && (def.kind === 'bool' || def.kind === 'enum')) return null;
    const pMin = def ? def.min : minFallback;
    const pMax = def ? def.max : maxFallback;
    const step = def?.step ?? 0;
    for (let i = 0; i < 8; i++) this.macroValuesScratch[i] = this.macros[i]?.value ?? 0;
    return computeModulationVisualInfo(
      baseVal,
      pMin,
      pMax,
      step,
      this.modRoutes,
      targetCanonicalId,
      this.modWheelValue,
      this.macroValuesScratch,
      this.velocityValue,
      { modWheel: this.modWheelEnabled, velocity: this.velocityEnabled, macros: this.macros }
    );
  }

  private stateImportListeners = new Set<(activeId: string) => void>();

  onStudioStateImport(cb: (activeId: string) => void): () => void {
    this.stateImportListeners.add(cb);
    return () => this.stateImportListeners.delete(cb);
  }

  exportStudioState(): VibeVoltStudioState {
    const instruments: Record<string, Record<string, number | string | boolean>> = {};
    const channelFx: Record<string, Record<string, number | string | boolean>> = {};
    const channels: VibeVoltStudioState['channels'] = {};
    for (const id of CHANNEL_ORDER) {
      instruments[id] = { ...(this.paramStore[id] ?? {}) };
      channelFx[id] = { ...(this.channelFxStates[id] ?? createDefaultFxState()) };
      const ch = this.channelStates[id];
      channels[id] = {
        outputEnabled: ch.outputEnabled,
        solo: ch.solo,
        gain: ch.gain,
        pan: ch.pan,
      };
    }
    const drumPatterns: Record<string, Record<string, boolean[]>> = {};
    for (const [id, pat] of Object.entries(this.drumPatterns)) {
      drumPatterns[id] = Object.fromEntries(Object.entries(pat).map(([k, arr]) => [k, [...arr]]));
    }
    const drumAccents: Record<string, boolean[]> = {};
    for (const [id, acc] of Object.entries(this.drumAccents)) {
      drumAccents[id] = [...acc];
    }
    return {
      format: 'vibevolt-studio-state',
      version: 1,
      activeId: this.activeId,
      hostBpm: this.hostBpm,
      envImpact: { ...this.envImpactState },
      instruments,
      mvs20Cables: this.mvs20Cables.map((c) => ({ ...c })),
      shlolNotes: [...this.shlolNotes],
      drumPatterns,
      drumAccents,
      selectedPresetKeys: { ...this.selectedPresetKeys },
      globalFx: { ...this.fxState },
      channelFx,
      channels,
      modWheelValue: this.modWheelValue,
      modWheelEnabled: this.modWheelEnabled,
      velocityValue: this.velocityValue,
      velocityEnabled: this.velocityEnabled,
      macros: this.macros.map((m) => ({ ...m })),
      modRoutes: this.modRoutes.map((r) => ({ ...r })),
    };
  }

  importStudioState(input: string | Partial<VibeVoltStudioState>): boolean {
    let parsed: unknown = input;
    if (typeof input === 'string') {
      try {
        parsed = JSON.parse(input);
      } catch {
        return false;
      }
    }
    if (!isVibeVoltStudioState(parsed)) return false;

    if (typeof parsed.activeId === 'string') {
      this.activeId = parsed.activeId;
    }
    if (typeof parsed.hostBpm === 'number' && Number.isFinite(parsed.hostBpm)) {
      this.hostBpm = Math.max(40, Math.min(240, parsed.hostBpm));
    }
    if (parsed.envImpact) {
      this.envImpactState = {
        enabled: Boolean(parsed.envImpact.enabled),
        tempC: Number(parsed.envImpact.tempC ?? 22),
        humidityPct: Number(parsed.envImpact.humidityPct ?? 45),
      };
    }
    if (parsed.instruments) {
      for (const [id, params] of Object.entries(parsed.instruments)) {
        if (!params || typeof params !== 'object') continue;
        this.paramStore[id] = { ...(this.paramStore[id] ?? {}), ...params };
        if (this.isClockInstrument(id) && Boolean(this.paramStore[id].dawSync)) {
          this.paramStore[id].bpm = this.hostBpm;
        }
      }
    }
    if (Array.isArray(parsed.mvs20Cables)) {
      this.mvs20Cables = parsed.mvs20Cables.map((c) => ({ ...c })).slice(0, 12);
    }
    if (Array.isArray(parsed.shlolNotes)) {
      this.shlolNotes = parsed.shlolNotes.slice(0, 16);
    }
    if (parsed.drumPatterns) {
      for (const [id, pat] of Object.entries(parsed.drumPatterns)) {
        if (!pat || typeof pat !== 'object') continue;
        const full: Record<string, boolean[]> = { ...(this.drumPatterns[id] ?? {}) };
        for (const [v, arr] of Object.entries(pat)) {
          full[v] = Array.from({ length: 16 }, (_, i) => Boolean(arr[i]));
        }
        this.drumPatterns[id] = full;
      }
    }
    if (parsed.drumAccents) {
      for (const [id, acc] of Object.entries(parsed.drumAccents)) {
        if (Array.isArray(acc)) {
          this.drumAccents[id] = Array.from({ length: 16 }, (_, i) => Boolean(acc[i]));
        }
      }
    }
    if (parsed.selectedPresetKeys) {
      this.selectedPresetKeys = { ...this.selectedPresetKeys, ...parsed.selectedPresetKeys };
    }
    if (parsed.globalFx) {
      this.fxState = { ...createDefaultFxState(), ...parsed.globalFx };
    }
    if (parsed.channelFx) {
      for (const [id, params] of Object.entries(parsed.channelFx)) {
        if (params && typeof params === 'object') {
          this.channelFxStates[id] = { ...createDefaultFxState(), ...params };
        }
      }
    }
    if (parsed.channels) {
      for (const [id, ch] of Object.entries(parsed.channels)) {
        if (!this.channelStates[id] || !ch) continue;
        if (ch.outputEnabled !== undefined) this.channelStates[id].outputEnabled = Boolean(ch.outputEnabled);
        if (ch.solo !== undefined) this.channelStates[id].solo = Boolean(ch.solo);
        if (ch.gain !== undefined) this.channelStates[id].gain = Math.max(0, Math.min(1.5, Number(ch.gain)));
        if (ch.pan !== undefined) this.channelStates[id].pan = Math.max(-1, Math.min(1, Number(ch.pan)));
      }
    }

    this.modWheelValue = typeof parsed.modWheelValue === 'number' && Number.isFinite(parsed.modWheelValue)
      ? Math.max(0, Math.min(1, parsed.modWheelValue))
      : 0;
    this.modWheelEnabled = parsed.modWheelEnabled !== false;
    this.velocityValue = typeof parsed.velocityValue === 'number' && Number.isFinite(parsed.velocityValue)
      ? Math.max(0, Math.min(1, parsed.velocityValue))
      : 0.88;
    this.velocityEnabled = parsed.velocityEnabled !== false;
    if (Array.isArray(parsed.macros)) {
      this.macros = createDefaultMacros().map((def, idx) => {
        const inc = parsed.macros?.[idx];
        return inc
          ? {
              id: def.id,
              name: String(inc.name ?? def.name),
              value: Math.max(0, Math.min(1, Number(inc.value ?? 0))),
              visible: Boolean(inc.visible),
              enabled: inc.enabled !== false,
            }
          : def;
      });
    } else {
      this.macros = createDefaultMacros();
    }
    this.modRoutes = Array.isArray(parsed.modRoutes)
      ? parsed.modRoutes.map((r) => ({ ...r }))
      : [];

    this.pushInitialState();
    this.emitChannels();
    this.envListeners.forEach((cb) => cb(this.envImpactState));
    this.hostTransportListeners.forEach((cb) => cb(this.getHostTransport()));
    this.presetListeners.forEach((cb) => cb(this.activeId));
    this.stateImportListeners.forEach((cb) => cb(this.activeId));
    this.emitModChange();
    return true;
  }

  applyNormalizedVstParam(vstId: number, normValue: number): boolean {
    const def = getParamByVstId(vstId);
    if (!def) return false;
    const raw = denormalizeParamValue(def, normValue);
    switch (def.scope) {
      case 'instrument':
        if (def.instrumentId) {
          if (!this.paramStore[def.instrumentId]) this.paramStore[def.instrumentId] = {};
          if (this.isClockInstrument(def.instrumentId) && def.key === 'dawSync') {
            const synced = Boolean(raw);
            this.paramStore[def.instrumentId].dawSync = synced;
            this.post({ type: 'setParam', id: def.instrumentId, key: 'dawSync', value: synced });
            this.emitParamChange(def.instrumentId, 'dawSync', synced);
            if (synced) {
              this.paramStore[def.instrumentId].bpm = this.hostBpm;
              this.emitParamChange(def.instrumentId, 'bpm', this.hostBpm);
            }
          } else if (
            this.isClockInstrument(def.instrumentId) &&
            def.key === 'bpm' &&
            this.isInstrumentDawSync(def.instrumentId)
          ) {
            this.paramStore[def.instrumentId].bpm = this.hostBpm;
            this.emitParamChange(def.instrumentId, 'bpm', this.hostBpm);
          } else {
            this.paramStore[def.instrumentId][def.key] = raw;
            this.post({ type: 'setParam', id: def.instrumentId, key: def.key, value: raw });
            this.emitParamChange(def.instrumentId, def.key, raw);
          }
          if (def.instrumentId === this.activeId) {
            this.stateImportListeners.forEach((cb) => cb(this.activeId));
          }
        }
        return true;
      case 'globalFx':
        this.fxState[def.key] = raw;
        this.post({ type: 'fxParam', key: def.key, value: raw });
        this.emitParamChange('fx.global', def.key, raw);
        return true;
      case 'channelFx':
        if (def.instrumentId) {
          if (!this.channelFxStates[def.instrumentId]) this.channelFxStates[def.instrumentId] = createDefaultFxState();
          this.channelFxStates[def.instrumentId][def.key] = raw;
          this.post({ type: 'channelFxParam', id: def.instrumentId, key: def.key, value: raw });
          this.emitParamChange(`fx.${def.instrumentId}`, def.key, raw);
        }
        return true;
      case 'mixer':
        if (def.instrumentId && this.channelStates[def.instrumentId]) {
          const ch = this.channelStates[def.instrumentId];
          if (def.key === 'gain') {
            ch.gain = Math.max(0, Math.min(1.5, Number(raw)));
            this.post({ type: 'setChannelGain', id: def.instrumentId, gain: ch.gain });
          } else if (def.key === 'pan') {
            ch.pan = Math.max(-1, Math.min(1, Number(raw)));
            this.post({ type: 'setChannelPan', id: def.instrumentId, pan: ch.pan });
          } else if (def.key === 'outputEnabled') {
            ch.outputEnabled = Boolean(raw);
            this.post({ type: 'setChannelOutput', id: def.instrumentId, enabled: ch.outputEnabled });
          } else if (def.key === 'solo') {
            ch.solo = Boolean(raw);
            this.post({ type: 'setChannelSolo', id: def.instrumentId, solo: ch.solo });
          }
          this.emitChannels();
        }
        return true;
      case 'studio':
        if (def.key === 'activeInstrument' && typeof raw === 'string') {
          this.activeId = raw;
          this.post({ type: 'setActiveInstrument', id: raw });
          this.stateImportListeners.forEach((cb) => cb(raw));
        } else if (def.key === 'hostBpm') {
          this.setHostTransport(Number(raw), this.hostPlaying, true);
        } else if (def.key === 'modWheel') {
          this.setModWheel(Number(raw), true);
        } else if (def.key === 'velocity') {
          this.setVelocity(Number(raw), true);
        } else if (def.key.startsWith('macro')) {
          const mIdx = Number(def.key.slice(5));
          if (mIdx >= 1 && mIdx <= 8) {
            this.setMacroValue(mIdx, Number(raw), true);
          }
        } else if (def.key === 'enabled') {
          this.envImpactState = { ...this.envImpactState, enabled: Boolean(raw) };
          this.post({ type: 'setEnvImpact', env: this.envImpactState });
          this.envListeners.forEach((cb) => cb(this.envImpactState));
        } else if (def.key === 'tempC') {
          this.envImpactState = { ...this.envImpactState, tempC: Number(raw) };
          this.post({ type: 'setEnvImpact', env: this.envImpactState });
          this.envListeners.forEach((cb) => cb(this.envImpactState));
        } else if (def.key === 'humidityPct') {
          this.envImpactState = { ...this.envImpactState, humidityPct: Number(raw) };
          this.post({ type: 'setEnvImpact', env: this.envImpactState });
          this.envListeners.forEach((cb) => cb(this.envImpactState));
        }
        return true;
    }
  }

  saveSessionSnapshot(): void {
    if (typeof window === 'undefined') return;
    const json = JSON.stringify(this.exportStudioState());
    const host = getNativeHost();
    if (host?.pushStudioState) {
      try {
        host.pushStudioState(json);
      } catch {
        // ignore native sync error
      }
      return;
    }
    try {
      window.localStorage?.setItem(STUDIO_SESSION_KEY, json);
    } catch {
      // ignore storage quota errors
    }
  }

  restoreSessionSnapshot(): boolean {
    if (typeof window === 'undefined') return false;
    if (getNativeHost()?.isNativeHost) return false; // In DAW mode DAW state chunk is authoritative
    try {
      const raw = window.localStorage?.getItem(STUDIO_SESSION_KEY);
      if (!raw) return false;
      return this.importStudioState(raw);
    } catch {
      return false;
    }
  }
}

export const VibeVoltAudioEngine = VoltAudioEngine;
export const audioEngine = new VoltAudioEngine();

