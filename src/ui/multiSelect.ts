import { audioEngine } from '../audio/engine.ts';
import { getParamDef } from '../state/paramRegistry.ts';
import type { ModSourceId } from '../state/studioState.ts';
import { themeManager } from '../state/themeRegistry.ts';

export interface MultiSelectEntry {
  key: string;
  label: string;
  modTargetId?: string;
  element: HTMLElement;
  randomize: () => void;
}

class MultiSelectManager {
  private multiMode = false;
  private selectedKeys = new Set<string>();
  private entries = new Map<string, MultiSelectEntry>();
  private listeners = new Set<() => void>();

  isMultiMode(): boolean {
    return this.multiMode;
  }

  setMultiMode(on: boolean): void {
    const next = Boolean(on);
    if (this.multiMode === next) return;
    this.multiMode = next;
    if (!next && this.selectedKeys.size === 0) {
      this.emit();
      return;
    }
    this.emit();
  }

  toggleMultiMode(): boolean {
    this.setMultiMode(!this.multiMode);
    return this.multiMode;
  }

  isSelected(key: string): boolean {
    return this.selectedKeys.has(key);
  }

  getSelectedKeys(): string[] {
    return Array.from(this.selectedKeys);
  }

  getSelectedCount(): number {
    return this.selectedKeys.size;
  }

  toggleSelected(key: string): boolean {
    if (this.selectedKeys.has(key)) {
      this.selectedKeys.delete(key);
    } else {
      this.selectedKeys.add(key);
    }
    this.syncEntryClasses();
    this.emit();
    return this.selectedKeys.has(key);
  }

  clear(): void {
    this.selectedKeys.clear();
    this.multiMode = false;
    this.syncEntryClasses();
    this.emit();
  }

  clearSelectionOnly(): void {
    this.selectedKeys.clear();
    this.syncEntryClasses();
    this.emit();
  }

  register(entry: MultiSelectEntry): () => void {
    this.entries.set(entry.key, entry);
    entry.element.classList.toggle('is-multi-selected', this.selectedKeys.has(entry.key));
    return () => {
      const cur = this.entries.get(entry.key);
      if (cur && cur.element === entry.element) {
        this.entries.delete(entry.key);
      }
    };
  }

  private syncEntryClasses(): void {
    for (const [k, entry] of this.entries.entries()) {
      if (!entry.element.isConnected) {
        this.entries.delete(k);
        continue;
      }
      entry.element.classList.toggle('is-multi-selected', this.selectedKeys.has(k));
    }
  }

  randomizeSelected(): number {
    this.syncEntryClasses();
    let count = 0;
    for (const key of this.selectedKeys) {
      const entry = this.entries.get(key);
      if (entry && entry.element.isConnected) {
        entry.randomize();
        count++;
      }
    }
    if (count > 0) {
      themeManager.notifyParamTouched('MULTI RND', `${count} KONTROLEK`);
    }
    return count;
  }

  bindSelectedToSource(source?: ModSourceId): number {
    this.syncEntryClasses();
    let src = source;
    if (!src) {
      let mac = audioEngine.macros.find((m) => m.visible);
      if (!mac) mac = audioEngine.createMacroSlot() ?? audioEngine.macros[0];
      if (!mac) return 0;
      src = `macro${mac.id}` as ModSourceId;
    }

    let added = 0;
    for (const key of this.selectedKeys) {
      const entry = this.entries.get(key);
      const targetId = entry?.modTargetId;
      if (!targetId) continue;
      const def = getParamDef(targetId);
      if (!def || (def.kind !== 'float' && def.kind !== 'int')) continue;
      const already = audioEngine
        .getRoutesForTarget(targetId)
        .some((r) => r.source === src);
      if (!already) {
        audioEngine.addModRoute(src, targetId, 0, 1, 0.5, false);
        added++;
      }
    }
    if (added > 0) {
      const srcName = src === 'modWheel' ? 'MOD WHEEL' : src === 'velocity' ? 'VELOCITY' : src.toUpperCase();
      themeManager.notifyParamTouched(srcName, `+${added} CELE`);
      window.dispatchEvent(new CustomEvent('vibevolt-open-macros'));
    }
    return added;
  }

  onChange(cb: () => void): () => void {
    this.listeners.add(cb);
    return () => this.listeners.delete(cb);
  }

  private emit(): void {
    for (const cb of this.listeners) cb();
  }
}

export const multiSelectManager = new MultiSelectManager();
