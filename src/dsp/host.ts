import { DEFAULT_ENVIRONMENT, type EnvironmentState } from './common/envImpact.ts';
import { clamp, softLimit } from './common/math.ts';
import type { DrumInstrument, SequencerClockPosition, SynthInstrument } from './common/types.ts';
import { LeanDrumMachine } from './drums/leandrum.ts';
import { VdsVDrumMachine } from './drums/vdsv.ts';
import { D808DrumMachine } from './drums/d808.ts';
import { D909DrumMachine } from './drums/d909.ts';
import { MasterFxRack, createDefaultFxState } from './fx/masterRack.ts';
import { Carp2600Synth } from './synths/carp2600.ts';
import { Xd7Synth } from './synths/xd7.ts';
import { Vuno106Synth } from './synths/vuno106.ts';
import { ModelVSynth } from './synths/modelv.ts';
import { Mvs20Synth, type Mvs20PatchCable } from './synths/mvs20.ts';
import { OvXaSynth } from './synths/ovxa.ts';
import { Profit5Synth } from './synths/profit5.ts';
import { ShLolSynth } from './synths/shlol.ts';
import { Vp8000Synth } from './synths/vp8000.ts';
import { XpandaSynth } from './synths/xpanda.ts';
import {
  BPM_INSTRUMENT_IDS,
  CHANNEL_ORDER,
  computeModulatedNumericValue,
  createDefaultMacros,
  type MacroSlotState,
  type ModRoute,
  type ModSourceEnableFlags,
  type ModSourceId,
  type ParamValue,
  type VibeVoltStudioState,
} from '../state/studioState.ts';
import { getParamDef } from '../state/paramRegistry.ts';

export { CHANNEL_ORDER };

export type ChannelId = (typeof CHANNEL_ORDER)[number];

export interface ChannelBus {
  id: ChannelId;
  busIndex: number; // 1..14 (Output 0 is Main Stereo Master Mix)
  outputEnabled: boolean;
  solo: boolean;
  gain: number; // Final post-FX Master Level per synth (0..1.5)
  pan: number; // -1..+1
  fx: MasterFxRack;
  peakL: number;
  peakR: number;
}

export type WorkletMessage =
  | { type: 'setActiveInstrument'; id: string }
  | { type: 'noteOn'; id?: string; midi: number; velocity: number }
  | { type: 'noteOff'; id?: string; midi: number }
  | { type: 'allNotesOff'; id?: string }
  | { type: 'stopInstrument'; id: string }
  | { type: 'pitchBend'; id?: string; norm: number }
  | { type: 'modWheel'; id?: string; norm: number }
  | { type: 'setVelocity'; value: number }
  | { type: 'setModSourceEnabled'; source: ModSourceId; enabled: boolean }
  | { type: 'setParam'; id: string; key: string; value: number | string | boolean }
  | { type: 'setParams'; id: string; params: Record<string, number | string | boolean> }
  | { type: 'mvs20Cables'; cables: Mvs20PatchCable[] }
  | { type: 'shlolSeqNotes'; notes: number[] }
  | { type: 'drumPad'; id: string; padId: string; velocity: number }
  | { type: 'drumStep'; id: string; step: number; voiceId: string; active: boolean; accent?: boolean }
  | { type: 'drumPattern'; id: string; pattern: Record<string, boolean[]>; accents?: boolean[] }
  | { type: 'drumSeq'; id: string; playing: boolean; bpm: number }
  | { type: 'setHostTransport'; bpm: number; playing?: boolean; ppq?: number; hasHostClock?: boolean }
  | { type: 'syncAllBpm'; bpm: number; dawSyncAll?: boolean; sourceId?: string; alignPhase?: boolean }
  | { type: 'fxParam'; key: string; value: number | string | boolean }
  | { type: 'fxParams'; params: Record<string, number | string | boolean> }
  | { type: 'channelFxParam'; id: string; key: string; value: number | string | boolean }
  | { type: 'channelFxParams'; id: string; params: Record<string, number | string | boolean> }
  | { type: 'setChannelOutput'; id: string; enabled: boolean }
  | { type: 'setChannelSolo'; id: string; solo: boolean }
  | { type: 'setChannelGain'; id: string; gain: number }
  | { type: 'setChannelPan'; id: string; pan: number }
  | { type: 'setEnvImpact'; env: EnvironmentState }
  | { type: 'setMacro'; index: number; value: number; name?: string; visible?: boolean; enabled?: boolean }
  | { type: 'setModRoutes'; routes: ModRoute[]; macroStates?: MacroSlotState[]; modWheelEnabled?: boolean; velocityEnabled?: boolean };

const DRUM_KEY_MAP: Record<string, string[]> = {
  d808: ['bd', 'rs', 'sd', 'cp', 'sd', 'lt', 'ch', 'mt', 'ch', 'ht', 'oh', 'cb', 'cy'],
  d909: ['bd', 'rs', 'sd', 'cp', 'sd', 'lt', 'ch', 'mt', 'ch', 'ht', 'oh', 'cr', 'rd'],
  leandrum: ['bd', 'ss', 'sd', 'cp', 'sd', 'lt', 'ch', 'mt', 'ch', 'ht', 'oh', 'cb', 'cr'],
  vdsv: ['bd', 'lt', 'sd', 'mt', 'sd', 'lt', 'hh', 'mt', 'hh', 'ht', 'hh', 'cy', 'cy'],
};

export class VoltDspHost {
  synths: Record<string, SynthInstrument> = {
    modelv: new ModelVSynth(),
    vp8000: new Vp8000Synth(),
    mvs20: new Mvs20Synth(),
    profit5: new Profit5Synth(),
    vuno106: new Vuno106Synth(),
    ovxa: new OvXaSynth(),
    shlol: new ShLolSynth(),
    xd7: new Xd7Synth(),
    carp2600: new Carp2600Synth(),
    xpanda: new XpandaSynth(),
  };

  drums: Record<string, DrumInstrument> = {
    d808: new D808DrumMachine(),
    d909: new D909DrumMachine(),
    leandrum: new LeanDrumMachine(),
    vdsv: new VdsVDrumMachine(),
  };

  fx = new MasterFxRack();
  channels: Record<string, ChannelBus> = {};
  envImpact: EnvironmentState = { ...DEFAULT_ENVIRONMENT };
  activeId = 'modelv';
  hostBpm = 120;
  hasHostClock = false;
  hostPlaying = false;
  private lastHostPpq = 0;
  private lastSampleRate = 48000;

  private paramMirror: Record<string, Record<string, ParamValue>> = {};
  private globalFxMirror: Record<string, ParamValue> = createDefaultFxState();
  private channelFxMirror: Record<string, Record<string, ParamValue>> = {};
  private mvs20CablesMirror: Mvs20PatchCable[] = [];
  private shlolNotesMirror: number[] = [36, 48, 36, 43, 48, 39, 43, 48, 36, 48, 46, 43, 39, 43, 41, 39];
  private drumPatternsMirror: Record<string, Record<string, boolean[]>> = {};
  private drumAccentsMirror: Record<string, boolean[]> = {};
  private modWheelVal = 0;
  private velocityVal = 0.88;
  private modWheelEnabled = true;
  private velocityEnabled = true;
  private macroValues = new Float64Array(8);
  private macroStates: MacroSlotState[] = createDefaultMacros();
  private modEnableFlags: ModSourceEnableFlags = { modWheel: true, velocity: true, macros: this.macroStates };
  private modRoutes: ModRoute[] = [];
  private modulatedTargets = new Set<string>();
  // 0 = modWheel, 1..8 = macro1..8, 9 = velocity
  private sourceTargetCache: string[][] = Array.from({ length: 10 }, () => []);
  private baseChannelGains: Record<string, number> = {};
  private baseChannelPans: Record<string, number> = {};

  private mixL = new Float32Array(512);
  private mixR = new Float32Array(512);
  private chL = new Float32Array(512);
  private chR = new Float32Array(512);

  private heldNotes: Record<string, Set<number>> = {};
  private seqActive: Record<string, boolean> = {};
  private awakeFrames: Record<string, number> = {};

  constructor() {
    CHANNEL_ORDER.forEach((id, idx) => {
      this.paramMirror[id] = {};
      this.channelFxMirror[id] = createDefaultFxState();
      this.baseChannelGains[id] = 1.0;
      this.baseChannelPans[id] = 0.0;
      this.heldNotes[id] = new Set<number>();
      this.seqActive[id] = false;
      this.awakeFrames[id] = 0;
      this.channels[id] = {
        id,
        busIndex: idx + 1,
        outputEnabled: true,
        solo: false,
        gain: 1.0,
        pan: 0.0,
        fx: new MasterFxRack(),
        peakL: 0,
        peakR: 0,
      };
    });
    this.propagateSyncBpm(this.hostBpm);
  }

  private propagateSyncBpm(bpm: number): void {
    const safeBpm = clamp(bpm, 20, 300);
    for (const s of Object.values(this.synths)) {
      s.setParam('syncBpm', safeBpm);
    }
    this.fx.setParam('syncBpm', safeBpm);
    for (const ch of Object.values(this.channels)) {
      ch.fx.setParam('syncBpm', safeBpm);
    }
  }

  private wakeChannel(id: string, frames = 192000): void {
    if (this.awakeFrames[id] !== undefined && frames > this.awakeFrames[id]) {
      this.awakeFrames[id] = frames;
    }
  }

  private isClockInstrument(id: string): boolean {
    return (BPM_INSTRUMENT_IDS as readonly string[]).includes(id);
  }

  private getClockTarget(id: string): SynthInstrument | DrumInstrument | undefined {
    return id === 'shlol' ? this.synths.shlol : this.drums[id];
  }

  private setInstrumentBpmDirect(id: string, bpm: number): void {
    const safeBpm = clamp(bpm, 40, 240);
    if (!this.paramMirror[id]) this.paramMirror[id] = {};
    this.paramMirror[id].bpm = safeBpm;
    this.synths[id]?.setParam('bpm', safeBpm);
    this.drums[id]?.setParam('bpm', safeBpm);
  }

  private circularStepDistance(aStep: number, aFrac: number, bStep: number, bFrac: number): number {
    const aPos = (((aStep & 15) + (1 - clamp(aFrac, 0, 1))) % 16 + 16) % 16;
    const bPos = (((bStep & 15) + (1 - clamp(bFrac, 0, 1))) % 16 + 16) % 16;
    let diff = Math.abs(aPos - bPos);
    if (diff > 8) diff = 16 - diff;
    return diff;
  }

  private alignSyncedToReference(id: string, refId?: string): void {
    const target = this.getClockTarget(id);
    if (!target?.alignClockPosition) return;
    if (this.hasHostClock && this.hostPlaying && Number.isFinite(this.lastHostPpq)) {
      const total16ths = Math.max(0, this.lastHostPpq * 4);
      const step = Math.floor(total16ths) & 15;
      const elapsed = total16ths - Math.floor(total16ths);
      target.alignClockPosition(step, clamp(1 - elapsed, 0, 1), this.lastSampleRate);
      return;
    }
    const candidates = refId ? [refId, ...BPM_INSTRUMENT_IDS] : [...BPM_INSTRUMENT_IDS];
    for (const cid of candidates) {
      if (cid === id) continue;
      const pos = this.getClockTarget(cid)?.getClockPosition?.(this.lastSampleRate);
      if (pos?.playing) {
        target.alignClockPosition(pos.step, pos.frac, this.lastSampleRate);
        return;
      }
    }
  }

  private applyDawBpmToSynced(bpm: number, ppq?: number, playing?: boolean): void {
    const targetBpm = clamp(bpm, 40, 240);
    const hasValidPpq = ppq !== undefined && Number.isFinite(ppq) && Boolean(playing);
    const total16ths = hasValidPpq ? Math.max(0, (ppq as number) * 4) : 0;
    const targetStep = Math.floor(total16ths) & 15;
    const targetFrac = clamp(1 - (total16ths - Math.floor(total16ths)), 0, 1);

    for (const id of BPM_INSTRUMENT_IDS) {
      if (!Boolean(this.paramMirror[id]?.dawSync)) continue;
      this.setInstrumentBpmDirect(id, targetBpm);
      if (hasValidPpq) {
        const inst = this.getClockTarget(id);
        const pos = inst?.getClockPosition?.(this.lastSampleRate);
        if (pos?.playing && inst?.alignClockPosition) {
          if (this.circularStepDistance(pos.step, pos.frac, targetStep, targetFrac) > 0.25) {
            inst.alignClockPosition(targetStep, targetFrac, this.lastSampleRate);
          }
        }
      }
    }
  }

  private checkContinuousDrone(id: string): boolean {
    const p = this.paramMirror[id];
    if (!p) return false;
    if (id === 'modelv' && Boolean(p.a440On)) return true;
    if (id === 'shlol' && (Boolean(p.seqPlaying) || Boolean(p.holdOn))) return true;
    if (id === 'carp2600' && Number(p.vcaInitialGain ?? 0) > 0.005) return true;
    if ((id === 'profit5' || id === 'ovxa') && Boolean(p.hold)) return true;
    return false;
  }

  private propagateEnvironment(): void {
    for (const s of Object.values(this.synths)) {
      s.setEnvironment?.(this.envImpact);
    }
    for (const d of Object.values(this.drums)) {
      d.setEnvironment?.(this.envImpact);
    }
  }

  handleMessage(msg: WorkletMessage): void {
    switch (msg.type) {
      case 'setActiveInstrument': {
        this.activeId = msg.id;
        break;
      }
      case 'noteOn': {
        const targetId = msg.id ?? this.activeId;
        this.heldNotes[targetId]?.add(msg.midi);
        this.wakeChannel(targetId, Math.round(this.lastSampleRate * 0.15));
        this.applyVelocityForNoteOn(msg.velocity);
        const synth = this.synths[targetId];
        if (synth) {
          synth.noteOn(msg.midi, msg.velocity);
        } else {
          const drum = this.drums[targetId];
          const map = DRUM_KEY_MAP[targetId];
          if (drum && map) {
            const padId = map[((msg.midi % 12) + 12) % 12] ?? 'bd';
            drum.triggerPad(padId, msg.velocity);
          }
        }
        break;
      }
      case 'noteOff': {
        const targetId = msg.id ?? this.activeId;
        this.heldNotes[targetId]?.delete(msg.midi);
        this.wakeChannel(targetId, Math.round(this.lastSampleRate * 0.12));
        this.synths[targetId]?.noteOff(msg.midi);
        break;
      }
      case 'allNotesOff': {
        if (msg.id) {
          this.heldNotes[msg.id]?.clear();
          this.wakeChannel(msg.id, Math.round(this.lastSampleRate * 0.08));
          this.synths[msg.id]?.allNotesOff();
          if (msg.id === 'shlol') {
            this.seqActive.shlol = false;
            if (this.paramMirror.shlol) this.paramMirror.shlol.seqPlaying = false;
          }
        } else {
          for (const id of CHANNEL_ORDER) {
            this.heldNotes[id]?.clear();
          }
          for (const s of Object.values(this.synths)) s.allNotesOff();
          this.seqActive.shlol = false;
          if (this.paramMirror.shlol) this.paramMirror.shlol.seqPlaying = false;
        }
        break;
      }
      case 'stopInstrument': {
        this.heldNotes[msg.id]?.clear();
        this.seqActive[msg.id] = false;
        this.awakeFrames[msg.id] = 0;
        this.synths[msg.id]?.allNotesOff();
        if (this.drums[msg.id]) {
          const keepBpm = Boolean(this.paramMirror[msg.id]?.dawSync)
            ? this.hostBpm
            : Number(this.paramMirror[msg.id]?.bpm ?? 120);
          this.drums[msg.id].setSequencerState(false, keepBpm);
        }
        break;
      }
      case 'pitchBend': {
        this.synths[msg.id ?? this.activeId]?.setPitchBend(msg.norm);
        break;
      }
      case 'modWheel': {
        this.modWheelDirect(msg.norm, msg.id);
        break;
      }
      case 'setVelocity': {
        this.setVelocityDirect(msg.value);
        break;
      }
      case 'setModSourceEnabled': {
        this.setModSourceEnabledDirect(msg.source, msg.enabled);
        break;
      }
      case 'setParam': {
        if (!this.paramMirror[msg.id]) this.paramMirror[msg.id] = {};
        if (msg.id === 'shlol' && msg.key.startsWith('seqNote')) {
          const step = Number(msg.key.slice(7));
          if (step >= 0 && step < 16) {
            const note = clamp(Math.round(Number(msg.value)), 24, 96);
            this.shlolNotesMirror[step] = note;
            this.paramMirror[msg.id][msg.key] = note;
            const cid = `shlol.${msg.key}`;
            if (this.modulatedTargets.has(cid)) {
              this.applyEffectiveValueForTarget(cid);
            } else {
              (this.synths.shlol as ShLolSynth).seqNotes[step] = note;
            }
          }
          break;
        }
        if (this.drums[msg.id] && msg.key === 'seqPlaying') {
          const playing = Boolean(msg.value);
          const curBpm = Number(this.paramMirror[msg.id]?.bpm ?? 120);
          this.handleMessage({ type: 'drumSeq', id: msg.id, playing, bpm: curBpm });
          this.paramMirror[msg.id].seqPlaying = playing;
          break;
        }
        if (this.isClockInstrument(msg.id) && msg.key === 'dawSync') {
          const synced = Boolean(msg.value);
          this.paramMirror[msg.id].dawSync = synced;
          this.synths[msg.id]?.setParam(msg.key, synced);
          this.drums[msg.id]?.setParam(msg.key, synced);
          if (synced) {
            this.setInstrumentBpmDirect(msg.id, this.hostBpm);
            this.alignSyncedToReference(msg.id);
          }
        } else if (
          this.isClockInstrument(msg.id) &&
          msg.key === 'bpm' &&
          Boolean(this.paramMirror[msg.id].dawSync)
        ) {
          this.setInstrumentBpmDirect(msg.id, this.hostBpm);
        } else {
          this.paramMirror[msg.id][msg.key] = msg.value;
          const cid = `${msg.id}.${msg.key}`;
          if (this.modulatedTargets.has(cid)) {
            this.applyEffectiveValueForTarget(cid);
          } else {
            this.synths[msg.id]?.setParam(msg.key, msg.value);
            this.drums[msg.id]?.setParam(msg.key, msg.value);
          }
        }
        if (msg.id === 'shlol' && msg.key === 'seqPlaying') {
          const playing = Boolean(msg.value);
          this.seqActive.shlol = playing;
          if (playing && Boolean(this.paramMirror.shlol?.dawSync)) {
            this.alignSyncedToReference('shlol');
          }
        }
        if (this.checkContinuousDrone(msg.id)) {
          this.wakeChannel(msg.id, Math.round(this.lastSampleRate * 0.1));
        }
        break;
      }
      case 'setParams': {
        if (!this.paramMirror[msg.id]) this.paramMirror[msg.id] = {};
        const effectiveParams = { ...msg.params };
        if (this.isClockInstrument(msg.id)) {
          const nextDawSync =
            effectiveParams.dawSync !== undefined
              ? Boolean(effectiveParams.dawSync)
              : Boolean(this.paramMirror[msg.id].dawSync);
          if (nextDawSync) {
            effectiveParams.bpm = this.hostBpm;
          }
        }
        Object.assign(this.paramMirror[msg.id], effectiveParams);
        this.synths[msg.id]?.setParams(effectiveParams);
        this.drums[msg.id]?.setParams(effectiveParams);
        for (const key of Object.keys(effectiveParams)) {
          const cid = `${msg.id}.${key}`;
          if (this.modulatedTargets.has(cid)) {
            this.applyEffectiveValueForTarget(cid);
          }
        }
        if (msg.id === 'shlol' && effectiveParams.seqPlaying !== undefined) {
          this.seqActive.shlol = Boolean(effectiveParams.seqPlaying);
        }
        if (this.checkContinuousDrone(msg.id)) {
          this.wakeChannel(msg.id, Math.round(this.lastSampleRate * 0.1));
        }
        break;
      }
      case 'mvs20Cables': {
        this.mvs20CablesMirror = msg.cables.map((c) => ({ ...c }));
        (this.synths.mvs20 as Mvs20Synth).setPatchCables(msg.cables);
        break;
      }
      case 'shlolSeqNotes': {
        this.shlolNotesMirror = msg.notes.slice(0, 16);
        (this.synths.shlol as ShLolSynth).seqNotes = [...this.shlolNotesMirror];
        break;
      }
      case 'drumPad': {
        this.wakeChannel(msg.id, Math.round(this.lastSampleRate * 0.15));
        this.applyVelocityForNoteOn(msg.velocity);
        this.drums[msg.id]?.triggerPad(msg.padId, msg.velocity);
        break;
      }
      case 'drumStep': {
        if (!this.drumPatternsMirror[msg.id]) this.drumPatternsMirror[msg.id] = {};
        if (!this.drumPatternsMirror[msg.id][msg.voiceId]) {
          this.drumPatternsMirror[msg.id][msg.voiceId] = new Array<boolean>(16).fill(false);
        }
        this.drumPatternsMirror[msg.id][msg.voiceId][msg.step] = msg.active;
        if (msg.accent !== undefined) {
          if (!this.drumAccentsMirror[msg.id]) {
            this.drumAccentsMirror[msg.id] = new Array<boolean>(16).fill(false);
          }
          this.drumAccentsMirror[msg.id][msg.step] = msg.accent;
        }
        this.drums[msg.id]?.setPatternStep(msg.step, msg.voiceId, msg.active, msg.accent);
        break;
      }
      case 'drumPattern': {
        const d = this.drums[msg.id];
        if (!d) break;
        if (!this.drumPatternsMirror[msg.id]) this.drumPatternsMirror[msg.id] = {};
        for (const [voiceId, steps] of Object.entries(msg.pattern)) {
          this.drumPatternsMirror[msg.id][voiceId] = Array.from({ length: 16 }, (_, s) => Boolean(steps[s]));
          for (let s = 0; s < 16; s++) {
            d.setPatternStep(s, voiceId, Boolean(steps[s]), msg.accents ? msg.accents[s] : undefined);
          }
        }
        if (msg.accents) {
          this.drumAccentsMirror[msg.id] = Array.from({ length: 16 }, (_, s) => Boolean(msg.accents?.[s]));
        }
        break;
      }
      case 'drumSeq': {
        this.seqActive[msg.id] = Boolean(msg.playing);
        if (msg.playing) this.wakeChannel(msg.id, Math.round(this.lastSampleRate * 0.15));
        const synced = Boolean(this.paramMirror[msg.id]?.dawSync);
        const effBpm = synced ? this.hostBpm : clamp(msg.bpm, 40, 240);
        if (!this.paramMirror[msg.id]) this.paramMirror[msg.id] = {};
        this.paramMirror[msg.id].bpm = effBpm;
        this.drums[msg.id]?.setSequencerState(msg.playing, effBpm);
        if (msg.playing && synced) {
          this.alignSyncedToReference(msg.id);
        }
        break;
      }
      case 'setHostTransport': {
        this.hostBpm = clamp(msg.bpm, 40, 240);
        if (msg.hasHostClock !== undefined) this.hasHostClock = Boolean(msg.hasHostClock);
        if (msg.playing !== undefined) this.hostPlaying = Boolean(msg.playing);
        if (msg.ppq !== undefined && Number.isFinite(msg.ppq)) this.lastHostPpq = msg.ppq;
        this.propagateSyncBpm(this.hostBpm);
        this.applyDawBpmToSynced(this.hostBpm, msg.ppq, this.hostPlaying);
        break;
      }
      case 'syncAllBpm': {
        const targetBpm = clamp(msg.bpm, 40, 240);
        const dawSyncAll = msg.dawSyncAll;
        let refPos: SequencerClockPosition | null = null;
        let refId: string | undefined;
        if (msg.alignPhase !== false) {
          if (dawSyncAll && this.hasHostClock && this.hostPlaying && Number.isFinite(this.lastHostPpq)) {
            const total16ths = Math.max(0, this.lastHostPpq * 4);
            refPos = {
              playing: true,
              step: Math.floor(total16ths) & 15,
              frac: clamp(1 - (total16ths - Math.floor(total16ths)), 0, 1),
            };
          } else {
            const candidates = msg.sourceId
              ? [msg.sourceId, ...BPM_INSTRUMENT_IDS]
              : [...BPM_INSTRUMENT_IDS];
            for (const cid of candidates) {
              const pos = this.getClockTarget(cid)?.getClockPosition?.(this.lastSampleRate);
              if (pos?.playing) {
                refPos = pos;
                refId = cid;
                break;
              }
            }
          }
        }
        for (const id of BPM_INSTRUMENT_IDS) {
          if (!this.paramMirror[id]) this.paramMirror[id] = {};
          if (dawSyncAll !== undefined) {
            this.paramMirror[id].dawSync = Boolean(dawSyncAll);
          }
          const finalBpm = Boolean(this.paramMirror[id].dawSync) ? this.hostBpm : targetBpm;
          this.setInstrumentBpmDirect(id, finalBpm);
          if (refPos && id !== refId) {
            this.getClockTarget(id)?.alignClockPosition?.(refPos.step, refPos.frac, this.lastSampleRate);
          }
        }
        break;
      }
      case 'fxParam': {
        this.globalFxMirror[msg.key] = msg.value;
        const cid = `fx.global.${msg.key}`;
        if (this.modulatedTargets.has(cid)) {
          this.applyEffectiveValueForTarget(cid);
        } else {
          this.fx.setParam(msg.key, msg.value);
        }
        break;
      }
      case 'fxParams': {
        Object.assign(this.globalFxMirror, msg.params);
        this.fx.setParams(msg.params);
        for (const k of Object.keys(msg.params)) {
          const cid = `fx.global.${k}`;
          if (this.modulatedTargets.has(cid)) {
            this.applyEffectiveValueForTarget(cid);
          }
        }
        break;
      }
      case 'channelFxParam': {
        if (!this.channelFxMirror[msg.id]) this.channelFxMirror[msg.id] = createDefaultFxState();
        this.channelFxMirror[msg.id][msg.key] = msg.value;
        const cid = `fx.${msg.id}.${msg.key}`;
        if (this.modulatedTargets.has(cid)) {
          this.applyEffectiveValueForTarget(cid);
        } else {
          this.channels[msg.id]?.fx.setParam(msg.key, msg.value);
        }
        break;
      }
      case 'channelFxParams': {
        if (!this.channelFxMirror[msg.id]) this.channelFxMirror[msg.id] = createDefaultFxState();
        Object.assign(this.channelFxMirror[msg.id], msg.params);
        this.channels[msg.id]?.fx.setParams(msg.params);
        for (const k of Object.keys(msg.params)) {
          const cid = `fx.${msg.id}.${k}`;
          if (this.modulatedTargets.has(cid)) {
            this.applyEffectiveValueForTarget(cid);
          }
        }
        break;
      }
      case 'setChannelOutput': {
        if (this.channels[msg.id]) {
          this.channels[msg.id].outputEnabled = Boolean(msg.enabled);
        }
        break;
      }
      case 'setChannelSolo': {
        if (this.channels[msg.id]) {
          this.channels[msg.id].solo = Boolean(msg.solo);
        }
        break;
      }
      case 'setChannelGain': {
        if (this.channels[msg.id]) {
          const g = clamp(Number(msg.gain), 0, 1.5);
          this.baseChannelGains[msg.id] = g;
          const cid = `mixer.${msg.id}.gain`;
          if (this.modulatedTargets.has(cid)) {
            this.applyEffectiveValueForTarget(cid);
          } else {
            this.channels[msg.id].gain = g;
          }
        }
        break;
      }
      case 'setChannelPan': {
        if (this.channels[msg.id]) {
          const p = clamp(Number(msg.pan), -1, 1);
          this.baseChannelPans[msg.id] = p;
          const cid = `mixer.${msg.id}.pan`;
          if (this.modulatedTargets.has(cid)) {
            this.applyEffectiveValueForTarget(cid);
          } else {
            this.channels[msg.id].pan = p;
          }
        }
        break;
      }
      case 'setEnvImpact': {
        this.envImpact = {
          enabled: Boolean(msg.env.enabled),
          tempC: clamp(Number(msg.env.tempC), 0, 50),
          humidityPct: clamp(Number(msg.env.humidityPct), 10, 95),
        };
        this.propagateEnvironment();
        break;
      }
      case 'setMacro': {
        this.setMacroDirect(msg.index, msg.value, msg.name, msg.visible, msg.enabled);
        break;
      }
      case 'setModRoutes': {
        const prevTargets = new Set(this.modulatedTargets);
        this.modRoutes = msg.routes.map((r) => ({ ...r }));
        if (msg.modWheelEnabled !== undefined) {
          this.modWheelEnabled = Boolean(msg.modWheelEnabled);
          this.modEnableFlags.modWheel = this.modWheelEnabled;
        }
        if (msg.velocityEnabled !== undefined) {
          this.velocityEnabled = Boolean(msg.velocityEnabled);
          this.modEnableFlags.velocity = this.velocityEnabled;
        }
        if (msg.macroStates) {
          for (let i = 0; i < 8; i++) {
            const st = msg.macroStates[i];
            if (st) {
              this.macroStates[i] = { ...st, enabled: st.enabled !== false };
              this.macroValues[i] = clamp(st.value, 0, 1);
            }
          }
        }
        this.rebuildModCaches(prevTargets);
        break;
      }
    }
  }

  private getSourceCacheIdx(source: ModSourceId): number {
    if (source === 'modWheel') return 0;
    if (source === 'velocity') return 9;
    const m = source.charCodeAt(5) - 48;
    return m >= 1 && m <= 8 ? m : -1;
  }

  private rebuildModCaches(prevTargets: Set<string>): void {
    this.modulatedTargets.clear();
    for (let s = 0; s < 10; s++) {
      this.sourceTargetCache[s].length = 0;
    }
    const perSourceSets: Set<string>[] = Array.from({ length: 10 }, () => new Set<string>());
    for (let i = 0; i < this.modRoutes.length; i++) {
      const r = this.modRoutes[i];
      if (!r.target) continue;
      this.modulatedTargets.add(r.target);
      const srcIdx = this.getSourceCacheIdx(r.source);
      if (srcIdx >= 0 && srcIdx <= 9) {
        perSourceSets[srcIdx].add(r.target);
      }
    }
    for (let s = 0; s < 10; s++) {
      for (const t of perSourceSets[s]) {
        this.sourceTargetCache[s].push(t);
      }
    }
    // Restore removed targets cleanly back to unmodulated nominal values
    for (const oldT of prevTargets) {
      if (!this.modulatedTargets.has(oldT)) {
        this.applyEffectiveValueForTarget(oldT);
      }
    }
    // Evaluate all currently active targets
    for (const curT of this.modulatedTargets) {
      this.applyEffectiveValueForTarget(curT);
    }
  }

  private applyEffectiveValueForTarget(targetId: string): void {
    const def = getParamDef(targetId);
    const isMod = this.modulatedTargets.has(targetId);

    if (targetId.startsWith('fx.global.')) {
      const key = targetId.slice(10);
      const baseVal = this.globalFxMirror[key] ?? def?.defaultValue;
      if (baseVal === undefined) return;
      const eff =
        isMod && typeof baseVal === 'number' && def && def.kind !== 'bool' && def.kind !== 'enum'
          ? computeModulatedNumericValue(
              baseVal, def.min, def.max, def.step ?? 0,
              this.modRoutes, targetId, this.modWheelVal, this.macroValues, this.velocityVal, this.modEnableFlags
            )
          : baseVal;
      this.fx.setParam(key, eff);
      return;
    }

    if (targetId.startsWith('fx.')) {
      const dot2 = targetId.indexOf('.', 3);
      if (dot2 <= 3) return;
      const chId = targetId.slice(3, dot2);
      const key = targetId.slice(dot2 + 1);
      const baseVal = this.channelFxMirror[chId]?.[key] ?? def?.defaultValue;
      if (baseVal === undefined) return;
      const eff =
        isMod && typeof baseVal === 'number' && def && def.kind !== 'bool' && def.kind !== 'enum'
          ? computeModulatedNumericValue(
              baseVal, def.min, def.max, def.step ?? 0,
              this.modRoutes, targetId, this.modWheelVal, this.macroValues, this.velocityVal, this.modEnableFlags
            )
          : baseVal;
      this.channels[chId]?.fx.setParam(key, eff);
      return;
    }

    if (targetId.startsWith('mixer.')) {
      const dot2 = targetId.indexOf('.', 6);
      if (dot2 <= 6) return;
      const chId = targetId.slice(6, dot2);
      const key = targetId.slice(dot2 + 1);
      const ch = this.channels[chId];
      if (!ch) return;
      if (key === 'gain') {
        const base = this.baseChannelGains[chId] ?? 1.0;
        ch.gain = clamp(
          isMod && def
            ? computeModulatedNumericValue(
                base, def.min, def.max, 0,
                this.modRoutes, targetId, this.modWheelVal, this.macroValues, this.velocityVal, this.modEnableFlags
              )
            : base,
          0,
          1.5
        );
      } else if (key === 'pan') {
        const base = this.baseChannelPans[chId] ?? 0.0;
        ch.pan = clamp(
          isMod && def
            ? computeModulatedNumericValue(
                base, def.min, def.max, 0,
                this.modRoutes, targetId, this.modWheelVal, this.macroValues, this.velocityVal, this.modEnableFlags
              )
            : base,
          -1,
          1
        );
      }
      return;
    }

    const dot = targetId.indexOf('.');
    if (dot <= 0) return;
    const instId = targetId.slice(0, dot);
    const key = targetId.slice(dot + 1);
    if (instId === 'shlol' && key.startsWith('seqNote')) {
      const step = Number(key.slice(7));
      if (step >= 0 && step < 16) {
        const base = this.shlolNotesMirror[step] ?? 48;
        const eff =
          isMod && def
            ? computeModulatedNumericValue(
                base, def.min, def.max, 1,
                this.modRoutes, targetId, this.modWheelVal, this.macroValues, this.velocityVal, this.modEnableFlags
              )
            : base;
        (this.synths.shlol as ShLolSynth).seqNotes[step] = Math.round(eff);
      }
      return;
    }
    const baseVal = this.paramMirror[instId]?.[key] ?? def?.defaultValue;
    if (baseVal === undefined) return;
    const eff =
      isMod && typeof baseVal === 'number' && def && def.kind !== 'bool' && def.kind !== 'enum'
        ? computeModulatedNumericValue(
            baseVal, def.min, def.max, def.step ?? 0,
            this.modRoutes, targetId, this.modWheelVal, this.macroValues, this.velocityVal, this.modEnableFlags
          )
        : baseVal;
    this.synths[instId]?.setParam(key, eff);
    this.drums[instId]?.setParam(key, eff);
  }

  private applyVelocityForNoteOn(velocity: number): void {
    this.velocityVal = clamp(velocity, 0, 1);
    if (!this.velocityEnabled) return;
    const targets = this.sourceTargetCache[9];
    for (let i = 0; i < targets.length; i++) {
      this.applyEffectiveValueForTarget(targets[i]);
    }
  }

  setVelocityDirect(value: number): void {
    this.velocityVal = clamp(Number(value), 0, 1);
    if (!this.velocityEnabled) return;
    const targets = this.sourceTargetCache[9];
    for (let i = 0; i < targets.length; i++) {
      this.applyEffectiveValueForTarget(targets[i]);
    }
  }

  setModSourceEnabledDirect(source: ModSourceId, enabled: boolean): void {
    const next = Boolean(enabled);
    if (source === 'modWheel') {
      this.modWheelEnabled = next;
      this.modEnableFlags.modWheel = next;
    } else if (source === 'velocity') {
      this.velocityEnabled = next;
      this.modEnableFlags.velocity = next;
    } else {
      const slot = source.charCodeAt(5) - 49;
      if (slot >= 0 && slot < 8 && this.macroStates[slot]) {
        this.macroStates[slot].enabled = next;
      }
    }
    const cacheIdx = this.getSourceCacheIdx(source);
    if (cacheIdx >= 0) {
      const targets = this.sourceTargetCache[cacheIdx];
      for (let i = 0; i < targets.length; i++) {
        this.applyEffectiveValueForTarget(targets[i]);
      }
    }
  }

  setMacroDirect(index: number, value: number, name?: string, visible?: boolean, enabled?: boolean): void {
    if (index < 1 || index > 8) return;
    const slot = index - 1;
    const v = clamp(Number(value), 0, 1);
    this.macroValues[slot] = v;
    const st = this.macroStates[slot];
    if (st) {
      st.value = v;
      if (name !== undefined) st.name = name;
      if (visible !== undefined) st.visible = visible;
      if (enabled !== undefined) st.enabled = enabled;
    }
    const targets = this.sourceTargetCache[index];
    for (let i = 0; i < targets.length; i++) {
      this.applyEffectiveValueForTarget(targets[i]);
    }
  }

  private stemDirtyMask = 0x7fff;

  setHostTransportDirect(bpm: number, playing?: boolean, ppq?: number, hasHostClock?: boolean): void {
    this.hostBpm = clamp(bpm, 40, 240);
    if (hasHostClock !== undefined) this.hasHostClock = Boolean(hasHostClock);
    if (playing !== undefined) this.hostPlaying = Boolean(playing);
    if (ppq !== undefined && Number.isFinite(ppq)) this.lastHostPpq = ppq;
    this.applyDawBpmToSynced(this.hostBpm, ppq, this.hostPlaying);
  }

  noteOnDirect(midi: number, velocity: number, targetId?: string): void {
    const id = targetId ?? this.activeId;
    this.heldNotes[id]?.add(midi);
    this.wakeChannel(id, Math.round(this.lastSampleRate * 0.15));
    this.applyVelocityForNoteOn(velocity);
    const synth = this.synths[id];
    if (synth) {
      synth.noteOn(midi, velocity);
    } else {
      const drum = this.drums[id];
      const map = DRUM_KEY_MAP[id];
      if (drum && map) {
        const padId = map[((midi % 12) + 12) % 12] ?? 'bd';
        drum.triggerPad(padId, velocity);
      }
    }
  }

  noteOffDirect(midi: number, targetId?: string): void {
    const id = targetId ?? this.activeId;
    this.heldNotes[id]?.delete(midi);
    this.wakeChannel(id, Math.round(this.lastSampleRate * 0.12));
    this.synths[id]?.noteOff(midi);
  }

  pitchBendDirect(norm: number, targetId?: string): void {
    this.synths[targetId ?? this.activeId]?.setPitchBend(norm);
  }

  modWheelDirect(norm: number, targetId?: string): void {
    this.modWheelVal = clamp(norm, 0, 1);
    this.synths[targetId ?? this.activeId]?.setModWheel(this.modWheelVal);
    const targets = this.sourceTargetCache[0];
    for (let i = 0; i < targets.length; i++) {
      this.applyEffectiveValueForTarget(targets[i]);
    }
  }

  renderBlock(outL: Float32Array, outR: Float32Array, n: number, fs: number): void {
    this.renderMultiBus([[outL, outR]], n, fs);
  }

  renderMultiBus(outputs: Float32Array[][], n: number, fs: number): number {
    this.lastSampleRate = fs;
    if (this.mixL.length < n) {
      this.mixL = new Float32Array(n);
      this.mixR = new Float32Array(n);
      this.chL = new Float32Array(n);
      this.chR = new Float32Array(n);
    }
    this.mixL.fill(0, 0, n);
    this.mixR.fill(0, 0, n);

    let anySolo = false;
    for (let c = 0; c < CHANNEL_ORDER.length; c++) {
      if (this.channels[CHANNEL_ORDER[c]].solo) {
        anySolo = true;
        break;
      }
    }

    const decayMult = Math.exp(-n / (fs * 0.14));
    let activeBusMask = 0;
    let anyMixContributed = false;

    for (let c = 0; c < CHANNEL_ORDER.length; c++) {
      const id = CHANNEL_ORDER[c];
      const ch = this.channels[id];
      const stemOut = outputs[ch.busIndex];
      const stemL = stemOut && stemOut[0] ? stemOut[0] : null;
      const stemR = stemOut ? (stemOut[1] ?? stemOut[0]) : null;
      const inst = this.synths[id] ?? this.drums[id];

      const isPlaying =
        (this.heldNotes[id]?.size ?? 0) > 0 ||
        this.seqActive[id] ||
        this.checkContinuousDrone(id) ||
        (this.awakeFrames[id] ?? 0) > 0 ||
        (inst?.hasActiveAudio?.() ?? false) ||
        ch.fx.hasTailActivity();

      if (!isPlaying) {
        ch.peakL *= decayMult;
        ch.peakR *= decayMult;
        if (ch.peakL < 1e-6) ch.peakL = 0;
        if (ch.peakR < 1e-6) ch.peakR = 0;
        if ((this.stemDirtyMask & (1 << ch.busIndex)) !== 0) {
          if (stemL) stemL.fill(0, 0, n);
          if (stemR && stemR !== stemL) stemR.fill(0, 0, n);
          this.stemDirtyMask &= ~(1 << ch.busIndex);
        }
        continue;
      }

      this.chL.fill(0, 0, n);
      this.chR.fill(0, 0, n);

      if (inst) {
        inst.process(this.chL, this.chR, n, fs);
      }

      // Independent per-synth FX insert rack (fast-bypassed when clean)
      ch.fx.process(this.chL, this.chR, n, fs);

      // Equal-power pan law + final synth Master Level
      const panAngle = ((ch.pan + 1) * 0.5) * (Math.PI * 0.5);
      const gainL = Math.cos(panAngle) * Math.SQRT2 * ch.gain;
      const gainR = Math.sin(panAngle) * Math.SQRT2 * ch.gain;

      const mixActive = ch.outputEnabled && (!anySolo || ch.solo);
      const stemActive = ch.outputEnabled;

      let pL = Number.isFinite(ch.peakL) ? ch.peakL * decayMult : 0;
      let pR = Number.isFinite(ch.peakR) ? ch.peakR * decayMult : 0;
      let blockPeak = 0;
      let chNonFinite = false;

      for (let i = 0; i < n; i++) {
        const rawL = this.chL[i];
        const rawR = this.chR[i];
        const sl = Number.isFinite(rawL) ? softLimit(rawL * gainL) : ((chNonFinite = true), 0);
        const sr = Number.isFinite(rawR) ? softLimit(rawR * gainR) : ((chNonFinite = true), 0);

        const al = Math.abs(sl);
        const ar = Math.abs(sr);
        if (al > pL) pL = al;
        if (ar > pR) pR = ar;
        if (al > blockPeak) blockPeak = al;
        if (ar > blockPeak) blockPeak = ar;

        if (mixActive) {
          this.mixL[i] += sl;
          this.mixR[i] += sr;
        }
        if (stemL) {
          stemL[i] = stemActive ? sl : 0;
        }
        if (stemR && stemR !== stemL) {
          stemR[i] = stemActive ? sr : 0;
        }
      }
      if (chNonFinite) {
        if (inst && 'allNotesOff' in inst) inst.allNotesOff();
        ch.fx.reset();
      }

      if (mixActive && blockPeak > 1e-8) {
        anyMixContributed = true;
      }
      if (stemActive && blockPeak > 1e-8) {
        activeBusMask |= 1 << ch.busIndex;
        this.stemDirtyMask |= 1 << ch.busIndex;
      } else if ((this.stemDirtyMask & (1 << ch.busIndex)) !== 0) {
        if (stemL) stemL.fill(0, 0, n);
        if (stemR && stemR !== stemL) stemR.fill(0, 0, n);
        this.stemDirtyMask &= ~(1 << ch.busIndex);
      }

      ch.peakL = pL;
      ch.peakR = pR;

      const instStillActive = inst?.hasActiveAudio ? inst.hasActiveAudio() : blockPeak > 1e-5;
      const fxStillActive = ch.fx.hasTailActivity();
      if (
        (this.heldNotes[id]?.size ?? 0) > 0 ||
        this.seqActive[id] ||
        this.checkContinuousDrone(id) ||
        instStillActive ||
        fxStillActive
      ) {
        this.awakeFrames[id] = Math.round(fs * 0.03);
      } else if (blockPeak > 1e-6) {
        this.awakeFrames[id] = Math.max(this.awakeFrames[id] ?? 0, Math.round(fs * 0.1));
      } else {
        this.awakeFrames[id] = Math.max(0, (this.awakeFrames[id] ?? 0) - n);
      }
    }

    const masterOut = outputs[0];
    const runMasterFx = anyMixContributed || this.fx.hasTailActivity();
    if (runMasterFx) {
      // Master Studio FX Bus (fast-bypassed when clean/flat by default)
      this.fx.process(this.mixL, this.mixR, n, fs);
      let mixPeak = 0;
      let masterNonFinite = false;
      if (masterOut && masterOut[0]) {
        const mL = masterOut[0];
        const mR = masterOut[1] ?? masterOut[0];
        for (let i = 0; i < n; i++) {
          let vl = this.mixL[i];
          let vr = this.mixR[i];
          if (!Number.isFinite(vl)) { vl = 0; masterNonFinite = true; }
          if (!Number.isFinite(vr)) { vr = 0; masterNonFinite = true; }
          mL[i] = vl;
          if (mR !== mL) mR[i] = vr;
          const al = Math.abs(vl);
          const ar = Math.abs(vr);
          if (al > mixPeak) mixPeak = al;
          if (ar > mixPeak) mixPeak = ar;
        }
      }
      if (masterNonFinite) this.fx.reset();
      if (mixPeak > 1e-8 || anyMixContributed || this.fx.hasTailActivity()) {
        activeBusMask |= 1;
        this.stemDirtyMask |= 1;
      }
    } else if ((this.stemDirtyMask & 1) !== 0) {
      if (masterOut && masterOut[0]) {
        masterOut[0].fill(0, 0, n);
        if (masterOut[1] && masterOut[1] !== masterOut[0]) masterOut[1].fill(0, 0, n);
      }
      this.stemDirtyMask &= ~1;
    }

    return activeBusMask;
  }

  getSteps() {
    return {
      shlol: (this.synths.shlol as ShLolSynth).getCurrentStep(),
      d808: this.drums.d808.getCurrentStep(),
      d909: this.drums.d909.getCurrentStep(),
      leandrum: this.drums.leandrum.getCurrentStep(),
      vdsv: this.drums.vdsv.getCurrentStep(),
    };
  }

  getMeters(): Record<string, { peakL: number; peakR: number }> {
    const out: Record<string, { peakL: number; peakR: number }> = {};
    for (let c = 0; c < CHANNEL_ORDER.length; c++) {
      const ch = this.channels[CHANNEL_ORDER[c]];
      out[ch.id] = { peakL: ch.peakL, peakR: ch.peakR };
    }
    return out;
  }

  exportState(): VibeVoltStudioState {
    const instruments: Record<string, Record<string, ParamValue>> = {};
    const channelFx: Record<string, Record<string, ParamValue>> = {};
    const channels: VibeVoltStudioState['channels'] = {};
    for (const id of CHANNEL_ORDER) {
      instruments[id] = { ...(this.paramMirror[id] ?? {}) };
      channelFx[id] = { ...(this.channelFxMirror[id] ?? createDefaultFxState()) };
      const ch = this.channels[id];
      channels[id] = {
        outputEnabled: ch.outputEnabled,
        solo: ch.solo,
        gain: ch.gain,
        pan: ch.pan,
      };
    }
    const drumPatterns: Record<string, Record<string, boolean[]>> = {};
    for (const [id, pat] of Object.entries(this.drumPatternsMirror)) {
      drumPatterns[id] = Object.fromEntries(Object.entries(pat).map(([v, arr]) => [v, [...arr]]));
    }
    const drumAccents: Record<string, boolean[]> = {};
    for (const [id, acc] of Object.entries(this.drumAccentsMirror)) {
      drumAccents[id] = [...acc];
    }
    return {
      format: 'vibevolt-studio-state',
      version: 1,
      activeId: this.activeId,
      hostBpm: this.hostBpm,
      envImpact: { ...this.envImpact },
      instruments,
      mvs20Cables: this.mvs20CablesMirror.map((c) => ({ ...c })),
      shlolNotes: [...this.shlolNotesMirror],
      drumPatterns,
      drumAccents,
      globalFx: { ...this.globalFxMirror },
      channelFx,
      channels,
      modWheelValue: this.modWheelVal,
      modWheelEnabled: this.modWheelEnabled,
      velocityValue: this.velocityVal,
      velocityEnabled: this.velocityEnabled,
      macros: this.macroStates.map((m) => ({ ...m })),
      modRoutes: this.modRoutes.map((r) => ({ ...r })),
    };
  }

  importState(state: Partial<VibeVoltStudioState>): void {
    if (!state || typeof state !== 'object') return;
    if (typeof state.hostBpm === 'number' && Number.isFinite(state.hostBpm)) {
      this.hostBpm = clamp(state.hostBpm, 40, 240);
    }
    this.propagateSyncBpm(this.hostBpm);
    if (typeof state.activeId === 'string') {
      this.handleMessage({ type: 'setActiveInstrument', id: state.activeId });
    }
    if (state.envImpact) {
      this.handleMessage({ type: 'setEnvImpact', env: state.envImpact });
    }
    if (state.instruments) {
      for (const [id, params] of Object.entries(state.instruments)) {
        if (params && typeof params === 'object') {
          this.handleMessage({ type: 'setParams', id, params });
        }
      }
    }
    if (Array.isArray(state.mvs20Cables)) {
      this.handleMessage({ type: 'mvs20Cables', cables: state.mvs20Cables });
    }
    if (Array.isArray(state.shlolNotes)) {
      this.handleMessage({ type: 'shlolSeqNotes', notes: state.shlolNotes });
    }
    if (state.drumPatterns) {
      for (const [id, pattern] of Object.entries(state.drumPatterns)) {
        if (pattern && typeof pattern === 'object') {
          this.handleMessage({
            type: 'drumPattern',
            id,
            pattern,
            accents: state.drumAccents?.[id],
          });
        }
      }
    }
    if (state.globalFx) {
      this.handleMessage({ type: 'fxParams', params: state.globalFx });
    }
    if (state.channelFx) {
      for (const [id, params] of Object.entries(state.channelFx)) {
        if (params && typeof params === 'object') {
          this.handleMessage({ type: 'channelFxParams', id, params });
        }
      }
    }
    if (state.channels) {
      for (const [id, ch] of Object.entries(state.channels)) {
        if (!ch || typeof ch !== 'object') continue;
        if (ch.outputEnabled !== undefined) this.handleMessage({ type: 'setChannelOutput', id, enabled: ch.outputEnabled });
        if (ch.solo !== undefined) this.handleMessage({ type: 'setChannelSolo', id, solo: ch.solo });
        if (ch.gain !== undefined) this.handleMessage({ type: 'setChannelGain', id, gain: ch.gain });
        if (ch.pan !== undefined) this.handleMessage({ type: 'setChannelPan', id, pan: ch.pan });
      }
    }
    this.modWheelEnabled = state.modWheelEnabled !== false;
    this.modEnableFlags.modWheel = this.modWheelEnabled;
    this.velocityEnabled = state.velocityEnabled !== false;
    this.modEnableFlags.velocity = this.velocityEnabled;
    if (typeof state.velocityValue === 'number' && Number.isFinite(state.velocityValue)) {
      this.velocityVal = clamp(state.velocityValue, 0, 1);
    }
    if (typeof state.modWheelValue === 'number' && Number.isFinite(state.modWheelValue)) {
      this.modWheelDirect(state.modWheelValue);
    }
    if (Array.isArray(state.macros)) {
      this.macroStates = state.macros.slice(0, 8).map((m, idx) => ({
        id: m?.id ?? idx + 1,
        name: String(m?.name ?? `MACRO ${idx + 1}`),
        value: clamp(Number(m?.value ?? 0), 0, 1),
        visible: Boolean(m?.visible),
        enabled: m?.enabled !== false,
      }));
      while (this.macroStates.length < 8) {
        const idx = this.macroStates.length;
        this.macroStates.push({ id: idx + 1, name: `MACRO ${idx + 1}`, value: 0, visible: false, enabled: true });
      }
      this.modEnableFlags.macros = this.macroStates;
      for (let i = 0; i < 8; i++) this.macroValues[i] = this.macroStates[i].value;
    }
    if (Array.isArray(state.modRoutes)) {
      this.handleMessage({
        type: 'setModRoutes',
        routes: state.modRoutes,
        macroStates: this.macroStates,
        modWheelEnabled: this.modWheelEnabled,
        velocityEnabled: this.velocityEnabled,
      });
    }
  }
}

export const VibeVoltDspHost = VoltDspHost;

