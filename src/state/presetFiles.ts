import {
  SYNTH_PRESETS,
  type PresetCategory,
  type SynthPreset,
} from './presets.ts';

export const PRESET_FILE_EXT = '.vgpreset';
export const DOCUMENTS_PRESETS_REL_PATH = 'Documents/VibeVolt/presets';
const STORAGE_KEY = 'vibevolt_user_presets_v1';
const LEGACY_STORAGE_KEY = 'volt_grit_user_presets_v1';

export interface VibeVoltNativeBridge {
  isNativeHost?: boolean;
  presetsDir?: string;
  listUserPresets?: (instrumentId: string) => string; // JSON array of raw .vgpreset strings or VoltPresetFile[]
  saveUserPreset?: (instrumentId: string, filename: string, rawJson: string) => boolean;
  deleteUserPreset?: (instrumentId: string, filename: string) => boolean;
  openPresetsFolder?: (instrumentId?: string) => void;
  notifyParamChange?: (canonicalId: string, vstId: number, normalizedValue: number, rawValue: number | string | boolean) => void;
  pushStudioState?: (stateJson: string) => void;
  dispatchDspMessage?: (msgJson: string) => void;
}

declare global {
  interface Window {
    __VIBEVOLT_HOST__?: VibeVoltNativeBridge;
  }
}

export interface VoltPresetFile extends SynthPreset {
  format: 'vibevolt-preset' | 'volt-and-grit-preset';
  version: 1;
  instrument: string;
  filename: string;
  author: string;
  savedAt?: string;
}

export interface PresetPickerEntry {
  key: string; // e.g. "factory:01_lucky_lead_elp.vgpreset" or "user:my_lead.vgpreset"
  source: 'factory' | 'user';
  file: VoltPresetFile;
}

export function getNativeHost(): VibeVoltNativeBridge | undefined {
  if (typeof window === 'undefined') return undefined;
  return window.__VIBEVOLT_HOST__;
}

export function getPresetsDirectoryLabel(_instrumentId?: string): string {
  const host = getNativeHost();
  if (host?.presetsDir) {
    return host.presetsDir.replace(/[\\/]+$/, '');
  }
  return DOCUMENTS_PRESETS_REL_PATH;
}

export function slugifyPresetName(name: string): string {
  const ascii = name
    .normalize('NFKD')
    .replace(/[\u0300-\u036f]/g, '')
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '_')
    .replace(/^_+|_+$/g, '');
  return ascii || 'custom_patch';
}

export function makePresetFilename(name: string, index?: number): string {
  const slug = slugifyPresetName(name);
  const prefix = index !== undefined ? `${String(index + 1).padStart(2, '0')}_` : '';
  return `${prefix}${slug}${PRESET_FILE_EXT}`;
}

export function toVoltPresetFile(
  instrumentId: string,
  preset: SynthPreset,
  opts?: { index?: number; author?: string; filename?: string }
): VoltPresetFile {
  const filename = preset.filename ?? opts?.filename ?? makePresetFilename(preset.name, opts?.index);
  return {
    format: 'vibevolt-preset',
    version: 1,
    instrument: instrumentId,
    name: preset.name,
    category: preset.category ?? 'User',
    author: preset.author ?? opts?.author ?? 'Factory',
    filename,
    params: { ...preset.params },
    ...(preset.mvs20Cables ? { mvs20Cables: preset.mvs20Cables.map((c) => ({ ...c })) } : {}),
    ...(preset.patternSlots ? { patternSlots: structuredClone(preset.patternSlots) } : {}),
    ...(preset.patternChainEnabled !== undefined ? { patternChainEnabled: preset.patternChainEnabled } : {}),
    ...(preset.patternRepeatCounts ? { patternRepeatCounts: [...preset.patternRepeatCounts] } : {}),
    ...(preset.macros ? { macros: preset.macros.map(m => ({ ...m })) } : {}),
    ...(preset.shlolNotes ? { shlolNotes: [...preset.shlolNotes] } : {}),
    ...(preset.v303Steps ? { v303Steps: [...preset.v303Steps] } : {}),
    ...(preset.drumPattern
      ? {
          drumPattern: Object.fromEntries(
            Object.entries(preset.drumPattern).map(([k, arr]) => [k, [...arr]])
          ),
        }
      : {}),
    ...(preset.drumAccents ? { drumAccents: [...preset.drumAccents] } : {}),
    ...(preset.channelFx ? { channelFx: { ...preset.channelFx } } : {}),
    ...(preset.masterLevel !== undefined ? { masterLevel: preset.masterLevel } : {}),
    ...(preset.modRoutes && preset.modRoutes.length > 0
      ? { modRoutes: preset.modRoutes.map((r) => ({ ...r })) }
      : {}),
    ...(preset.modWheelEnabled !== undefined ? { modWheelEnabled: preset.modWheelEnabled } : {}),
    ...(preset.velocityEnabled !== undefined ? { velocityEnabled: preset.velocityEnabled } : {}),
    ...(preset.velocityCurve !== undefined ? { velocityCurve: preset.velocityCurve } : {}),
    ...(preset.velocityDeadMin !== undefined ? { velocityDeadMin: preset.velocityDeadMin } : {}),
    ...(preset.velocityDeadMax !== undefined ? { velocityDeadMax: preset.velocityDeadMax } : {}),
    ...(preset.tags && preset.tags.length > 0 ? { tags: [...preset.tags] } : {}),
  };
}

let memoryStore: Record<string, VoltPresetFile[]> = {};

function readUserStore(): Record<string, VoltPresetFile[]> {
  if (typeof window === 'undefined' || !window.localStorage) {
    return memoryStore;
  }
  try {
    let raw = window.localStorage.getItem(STORAGE_KEY);
    if (!raw) {
      const legacy = window.localStorage.getItem(LEGACY_STORAGE_KEY);
      if (legacy) {
        raw = legacy;
        window.localStorage.setItem(STORAGE_KEY, legacy);
      }
    }
    if (!raw) return {};
    const parsed = JSON.parse(raw);
    if (parsed && typeof parsed === 'object') {
      return parsed as Record<string, VoltPresetFile[]>;
    }
  } catch {
    // ignore corrupted storage
  }
  return {};
}

function writeUserStore(store: Record<string, VoltPresetFile[]>): void {
  memoryStore = store;
  if (typeof window === 'undefined' || !window.localStorage) return;
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(store));
  } catch {
    // ignore quota errors
  }
}

export function getFactoryPresetFiles(instrumentId: string): VoltPresetFile[] {
  const list = SYNTH_PRESETS[instrumentId] ?? [];
  return list.map((p, idx) => toVoltPresetFile(instrumentId, p, { index: idx, author: 'Factory' }));
}

export function getUserPresetFiles(instrumentId: string): VoltPresetFile[] {
  const host = getNativeHost();
  if (host?.listUserPresets) {
    try {
      const rawList = host.listUserPresets(instrumentId);
      const parsed = JSON.parse(rawList) as Array<string | VoltPresetFile>;
      if (Array.isArray(parsed)) {
        const out: VoltPresetFile[] = [];
        for (const item of parsed) {
          try {
            const file =
              typeof item === 'string'
                ? parseVoltPresetFile(item, instrumentId)
                : toVoltPresetFile(instrumentId, item, { author: item.author ?? 'User', filename: item.filename });
            out.push(file);
          } catch {
            // skip invalid preset file
          }
        }
        return out;
      }
    } catch {
      // fall through to local store
    }
  }
  const store = readUserStore();
  return store[instrumentId] ?? [];
}

export function getAllPresetEntries(instrumentId: string): PresetPickerEntry[] {
  const userFiles = getUserPresetFiles(instrumentId);
  const factoryFiles = getFactoryPresetFiles(instrumentId);
  return [
    ...userFiles.map((file) => ({
      key: `user:${file.filename}`,
      source: 'user' as const,
      file,
    })),
    ...factoryFiles.map((file) => ({
      key: `factory:${file.filename}`,
      source: 'factory' as const,
      file,
    })),
  ];
}

export function saveUserPresetFile(instrumentId: string, preset: SynthPreset): VoltPresetFile {
  const store = readUserStore();
  const list = [...(store[instrumentId] ?? [])];
  const filename = preset.filename ?? makePresetFilename(preset.name);
  const file: VoltPresetFile = {
    ...toVoltPresetFile(instrumentId, preset, { author: preset.author ?? 'User', filename }),
    savedAt: new Date().toISOString(),
  };

  const existingIdx = list.findIndex((item) => item.filename === file.filename || item.name === file.name);
  if (existingIdx >= 0) {
    list[existingIdx] = file;
  } else {
    list.unshift(file);
  }
  store[instrumentId] = list;
  writeUserStore(store);

  const host = getNativeHost();
  if (host?.saveUserPreset) {
    try {
      host.saveUserPreset(instrumentId, file.filename, serializeVoltPresetFile(file));
    } catch {
      // keep local store copy even if host callback fails
    }
  }
  return file;
}

export function deleteUserPresetFile(instrumentId: string, filename: string): void {
  const store = readUserStore();
  const list = store[instrumentId] ?? [];
  store[instrumentId] = list.filter((f) => f.filename !== filename);
  writeUserStore(store);

  const host = getNativeHost();
  if (host?.deleteUserPreset) {
    try {
      host.deleteUserPreset(instrumentId, filename);
    } catch {
      // ignore host FS failure
    }
  }
}

export function parseVoltPresetFile(
  rawJson: string,
  expectedInstrumentId?: string,
  fallbackFilename?: string
): VoltPresetFile {
  const data = JSON.parse(rawJson) as Partial<VoltPresetFile>;
  if (!data || typeof data !== 'object' || !data.params || typeof data.params !== 'object') {
    throw new Error('Nieprawidłowy plik presetu .vgpreset (brak sekcji params).');
  }
  const inst = String(data.instrument || expectedInstrumentId || '');
  if (!inst) {
    throw new Error('Plik presetu nie określa instrumentu.');
  }
  if (expectedInstrumentId && data.instrument && data.instrument !== expectedInstrumentId) {
    throw new Error(
      `Ten plik presetu należy do instrumentu "${data.instrument}", a nie "${expectedInstrumentId}".`
    );
  }
  const name = String(data.name || fallbackFilename?.replace(/\.(vgpreset|json)$/i, '') || 'Imported Patch');
  const filename =
    fallbackFilename && fallbackFilename.endsWith(PRESET_FILE_EXT)
      ? fallbackFilename
      : data.filename || makePresetFilename(name);

  return toVoltPresetFile(
    inst,
    {
      name,
      category: (data.category as PresetCategory) || 'User',
      author: data.author || 'User',
      filename,
      params: data.params,
      mvs20Cables: data.mvs20Cables,
      patternSlots: Array.isArray(data.patternSlots) ? data.patternSlots : undefined,
      patternChainEnabled: data.patternChainEnabled,
      patternRepeatCounts: Array.isArray(data.patternRepeatCounts) ? data.patternRepeatCounts : undefined,
      macros: Array.isArray(data.macros) ? data.macros : undefined,
      shlolNotes: data.shlolNotes,
      v303Steps: data.v303Steps,
      drumPattern: data.drumPattern,
      drumAccents: data.drumAccents,
      channelFx: data.channelFx,
      masterLevel: data.masterLevel,
      modRoutes: Array.isArray(data.modRoutes) ? data.modRoutes : undefined,
      modWheelEnabled: data.modWheelEnabled,
      velocityEnabled: data.velocityEnabled,
      tags: Array.isArray(data.tags) ? data.tags : undefined,
    },
    { filename, author: data.author || 'User' }
  );
}

export function serializeVoltPresetFile(file: VoltPresetFile): string {
  return JSON.stringify(file, null, 2) + '\n';
}

export function downloadPresetFile(file: VoltPresetFile): void {
  const json = serializeVoltPresetFile(file);
  const blob = new Blob([json], { type: 'application/json' });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = file.filename.endsWith(PRESET_FILE_EXT) ? file.filename : `${file.filename}${PRESET_FILE_EXT}`;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
