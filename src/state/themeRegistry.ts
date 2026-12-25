import themeAHardwareJson from '../../themes/layouts/theme-a-hardware.json';
import themeCDualDeckJson from '../../themes/layouts/theme-c-dualdeck.json';

import modelvColor from '../../themes/colorthemes/modelv.json';
import vp8000Color from '../../themes/colorthemes/vp8000.json';
import mvs20Color from '../../themes/colorthemes/mvs20.json';
import profit5Color from '../../themes/colorthemes/profit5.json';
import vuno106Color from '../../themes/colorthemes/vuno106.json';
import vxaColor from '../../themes/colorthemes/ovxa.json';
import shlolColor from '../../themes/colorthemes/shlol.json';
import xd7Color from '../../themes/colorthemes/xd7.json';
import carp2600Color from '../../themes/colorthemes/carp2600.json';
import d808Color from '../../themes/colorthemes/d808.json';
import d909Color from '../../themes/colorthemes/d909.json';
import leandrumColor from '../../themes/colorthemes/leandrum.json';
import xpandaColor from '../../themes/colorthemes/xpanda.json';
import vdsvColor from '../../themes/colorthemes/vdsv.json';
import strinaColor from '../../themes/colorthemes/strina.json';
import wc259Color from '../../themes/colorthemes/wc259.json';
import v303Color from '../../themes/colorthemes/v303.json';

export type InstrumentSelectorMode = 'top-retractable' | 'side-panel';
export type UiZoomMode = 'auto' | '75' | '85' | '100' | '115';
export type UiFontMode = 'default' | 'compatible';

export interface LayoutThemeSpec {
  id: string;
  code?: string;
  name: string;
  description?: string;
  layout: {
    showTopVisualizers: boolean;
    showSideCheeks: boolean;
    pixelArtFrame?: boolean;
  };
  knob: {
    geometry: 'skirted-cap-3d' | 'flat-vector-ring';
    tickStyle: 'dots-11' | 'arc-glow';
    valueDisplay: 'tucked-pill' | 'center-inside';
    capFinish: 'metallic-silver' | 'recessed-lcd';
  };
  controls: {
    switchStyle: 'rocker-3d' | 'vector-pill';
    faderStyle: 'sculpted-cap' | 'led-bar';
  };
  typography: {
    style: 'crisp-studio-sans' | 'crisp-hardware-wide' | 'crisp-precision-mono';
    pixelGrid: boolean;
    scaleX: number;
    scaleY: number;
    spacingPx: number;
  };
}

export interface ColorThemeSpec {
  id: string;
  name: string;
  instrumentId: string;
  bg: string;
  panel: string;
  sectionBg: string;
  header: string;
  border: string;
  cheek: string;
  accent: string;
  accent2: string;
  text: string;
  dim: string;
  lcdBg: string;
  lcdText: string;
}

export interface UserThemePackColors {
  bg?: string;
  panel?: string;
  sectionBg?: string;
  header?: string;
  border?: string;
  cheek?: string;
  accent?: string;
  accent2?: string;
  text?: string;
  dim?: string;
  lcdBg?: string;
  lcdText?: string;
}

export interface UserThemePackSpec {
  id: string;
  name: string;
  author?: string;
  source: 'host' | 'imported';
  baseLayout?: string;
  colors: UserThemePackColors;
  fontDataUrl?: string;
  fontName?: string;
  monoFontDataUrl?: string;
  monoFontName?: string;
  backgroundImageUrl?: string;
  panelImageUrl?: string;
  logoImageUrl?: string;
  panelOpacity?: number;
}

export interface RawHostThemePackPayload {
  folderName: string;
  configFile: string;
  configText: string;
  assets: Record<string, string>;
}

export const THEME_TEMPLATE_TXT = `# VibeVolt Modular User Theme Config (theme.txt lub theme.json)
# Umiesc ten plik + wlasne czcionki (.ttf/.otf/.woff2) i grafiki (.png/.jpg/.webp)
# w folderze: Documents/VibeVolt/themes/packs/<TwojMotyw>/

name = Moj Wlasny Motyw
author = User
baseLayout = theme-a-hardware

# Kolory panelu i kontrolek (format HEX)
bg = #101319
panel = #171b23
sectionBg = #1e242f
header = #11151d
border = #334155
cheek = #281b14
accent = #38bdf8
accent2 = #f59e0b
text = #f1f5f9
dim = #94a3b8
lcdBg = #081512
lcdText = #6ee7b7

# Opcjonalne zasoby z tego samego folderu (lub puste)
# font = ./moja_czcionka.ttf
# monoFont = ./moje_mono.ttf
# backgroundImage = ./tlo.jpg
# panelImage = ./tekstura_panelu.png
# logoImage = ./logo.png
panelOpacity = 0.22
`;

const STORAGE_LAYOUT_KEY = 'vibevolt_layout_theme_v2';
const STORAGE_ZOOM_KEY = 'vibevolt_ui_zoom_v2';
const STORAGE_SELECTOR_KEY = 'vibevolt_inst_selector_v2';
const STORAGE_FONT_KEY = 'vibevolt_ui_font_mode_v2';
const STORAGE_ACTIVE_PACK_KEY = 'vibevolt_active_theme_pack_v1';
const STORAGE_SAVED_PACKS_KEY = 'vibevolt_imported_theme_packs_v1';

const BUILTIN_LAYOUTS: LayoutThemeSpec[] = [
  themeAHardwareJson as LayoutThemeSpec,
  themeCDualDeckJson as LayoutThemeSpec,
];

const BUILTIN_COLORS: Record<string, ColorThemeSpec> = {
  modelv: modelvColor as ColorThemeSpec,
  vp8000: vp8000Color as ColorThemeSpec,
  mvs20: mvs20Color as ColorThemeSpec,
  profit5: profit5Color as ColorThemeSpec,
  vuno106: vuno106Color as ColorThemeSpec,
  ovxa: vxaColor as ColorThemeSpec,
  shlol: shlolColor as ColorThemeSpec,
  xd7: xd7Color as ColorThemeSpec,
  carp2600: carp2600Color as ColorThemeSpec,
  xpanda: xpandaColor as ColorThemeSpec,
  d808: d808Color as ColorThemeSpec,
  d909: d909Color as ColorThemeSpec,
  leandrum: leandrumColor as ColorThemeSpec,
  vdsv: vdsvColor as ColorThemeSpec,
  strina: strinaColor as ColorThemeSpec,
  wc259: wc259Color as ColorThemeSpec,
  v303: v303Color as ColorThemeSpec,
};

const COLOR_KEYS: readonly (keyof UserThemePackColors)[] = [
  'bg', 'panel', 'sectionBg', 'header', 'border', 'cheek',
  'accent', 'accent2', 'text', 'dim', 'lcdBg', 'lcdText',
];

function sanitizeColor(raw: unknown): string | undefined {
  if (typeof raw !== 'string') return undefined;
  const s = raw.trim();
  if (/^#([0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$/i.test(s)) return s;
  if (/^rgba?\(\s*[0-9.,\s%]+\)$/i.test(s)) return s;
  return undefined;
}

function resolveAssetUri(refRaw: unknown, assets: Record<string, string>): string | undefined {
  if (typeof refRaw !== 'string') return undefined;
  const clean = refRaw.trim().replace(/^["']|["']$/g, '').replace(/\\/g, '/').replace(/^\.\//, '');
  if (!clean) return undefined;
  if (clean.startsWith('data:')) return clean;
  if (assets[clean]) return assets[clean];
  const base = clean.split('/').pop()?.toLowerCase();
  if (!base) return undefined;
  for (const [k, v] of Object.entries(assets)) {
    const kNorm = k.replace(/\\/g, '/').toLowerCase();
    if (kNorm === clean.toLowerCase() || kNorm.split('/').pop() === base) {
      return v;
    }
  }
  return undefined;
}

export function parseThemePackConfig(
  folderName: string,
  configText: string,
  assets: Record<string, string>,
  source: 'host' | 'imported'
): UserThemePackSpec | null {
  const trimmed = configText.trim();
  if (!trimmed) return null;

  const rawMap: Record<string, unknown> = {};
  if (trimmed.startsWith('{')) {
    try {
      const parsed = JSON.parse(trimmed) as Record<string, unknown>;
      Object.assign(rawMap, parsed);
      if (parsed.colors && typeof parsed.colors === 'object') {
        Object.assign(rawMap, parsed.colors as Record<string, unknown>);
      }
    } catch {
      return null;
    }
  } else {
    for (const lineRaw of trimmed.split(/\r?\n/)) {
      const line = lineRaw.trim();
      if (!line || line.startsWith('#') || line.startsWith(';') || line.startsWith('//') || line.startsWith('[')) {
        continue;
      }
      const eq = line.indexOf('=');
      const col = eq >= 0 ? eq : line.indexOf(':');
      if (col <= 0) continue;
      const key = line.slice(0, col).trim();
      let val = line.slice(col + 1).trim();
      if ((val.startsWith('"') && val.endsWith('"')) || (val.startsWith("'") && val.endsWith("'"))) {
        val = val.slice(1, -1);
      }
      if (key) rawMap[key] = val;
    }
  }

  const keyLowerMap: Record<string, unknown> = {};
  for (const [k, v] of Object.entries(rawMap)) {
    keyLowerMap[k.toLowerCase().replace(/[\s_-]/g, '')] = v;
  }
  const pick = (...names: string[]): unknown => {
    for (const n of names) {
      if (rawMap[n] !== undefined) return rawMap[n];
      const norm = n.toLowerCase().replace(/[\s_-]/g, '');
      if (keyLowerMap[norm] !== undefined) return keyLowerMap[norm];
    }
    return undefined;
  };

  const colors: UserThemePackColors = {};
  for (const ck of COLOR_KEYS) {
    const colVal = sanitizeColor(pick(ck));
    if (colVal) colors[ck] = colVal;
  }

  const fontUri = resolveAssetUri(pick('font', 'uiFont', 'sansFont', 'czcionka'), assets);
  const monoFontUri = resolveAssetUri(pick('monoFont', 'mono', 'czcionkaMono'), assets);
  const bgImgUri = resolveAssetUri(pick('backgroundImage', 'background', 'bgImage', 'tlo'), assets);
  const panelImgUri = resolveAssetUri(pick('panelImage', 'panelTexture', 'texture', 'panelBg'), assets);
  const logoImgUri = resolveAssetUri(pick('logoImage', 'logo'), assets);

  const safeSlug = folderName.toLowerCase().replace(/[^a-z0-9_-]+/g, '-').replace(/^-|-$/g, '') || 'custom';
  const name = String(pick('name', 'themeName') || folderName).trim() || folderName;
  const authorRaw = pick('author');
  const baseLayoutRaw = pick('baseLayout', 'layout');
  const opRaw = Number(pick('panelOpacity', 'opacity'));

  return {
    id: `pack:${source}:${safeSlug}`,
    name,
    author: authorRaw ? String(authorRaw) : undefined,
    source,
    baseLayout: typeof baseLayoutRaw === 'string' && baseLayoutRaw ? baseLayoutRaw : undefined,
    colors,
    fontDataUrl: fontUri,
    monoFontDataUrl: monoFontUri,
    backgroundImageUrl: bgImgUri,
    panelImageUrl: panelImgUri,
    logoImageUrl: logoImgUri,
    panelOpacity: Number.isFinite(opRaw) ? Math.max(0.05, Math.min(0.65, opRaw)) : 0.22,
  };
}

interface HostBridgeWithThemes {
  listLayoutThemes?: () => string;
  listColorThemes?: () => string;
  listUserThemePacks?: () => string;
  openThemesFolder?: () => void;
  openPresetsFolder?: (id?: string) => void;
  openAppFolder?: () => void;
}

class ThemeManager {
  private layouts = new Map<string, LayoutThemeSpec>();
  private colorThemes = new Map<string, ColorThemeSpec>();
  private userPacks = new Map<string, UserThemePackSpec>();
  private activePackId: string | null = null;
  private activeLayoutId = 'theme-a-hardware';
  private activeInstrumentId = 'modelv';
  private zoomMode: UiZoomMode = 'auto';
  private selectorMode: InstrumentSelectorMode = 'top-retractable';
  private fontMode: UiFontMode = 'default';
  private loadedFontPackKey = '';
  private customSansReady = false;
  private customMonoReady = false;
  private activeFontFaces: FontFace[] = [];
  private listeners = new Set<() => void>();
  private lastTouchedParamListeners = new Set<(info: { label: string; valueText: string; instrumentId: string }) => void>();
  private lastTouchedInfo = { label: 'READY', valueText: 'VIBEVOLT', instrumentId: 'modelv' };

  constructor() {
    for (const l of BUILTIN_LAYOUTS) {
      this.layouts.set(l.id, l);
    }
    for (const [id, c] of Object.entries(BUILTIN_COLORS)) {
      this.colorThemes.set(id, c);
    }

    this.userPacks.set('builtin-volt', {
      id: 'builtin-volt', name: 'VOLT', source: 'host', author: 'Default VibeVolt theme',
      colors: { bg: '#101317', panel: '#22262B', sectionBg: '#1D2126', header: '#14181D',
        border: '#474E56', text: '#F2F5F7', dim: '#B2BDCA', lcdBg: '#04090C' },
    });
    this.loadSavedImportedPacks();
    this.loadExternalHostThemes();

    try {
      const savedLayout = localStorage.getItem(STORAGE_LAYOUT_KEY);
      if (savedLayout && this.layouts.has(savedLayout)) {
        this.activeLayoutId = savedLayout;
      }
      const savedZoom = localStorage.getItem(STORAGE_ZOOM_KEY) as UiZoomMode | null;
      if (savedZoom && ['auto', '75', '85', '100', '115'].includes(savedZoom)) {
        this.zoomMode = savedZoom;
      }
      const savedSel = localStorage.getItem(STORAGE_SELECTOR_KEY) as InstrumentSelectorMode | null;
      if (savedSel && ['top-retractable', 'side-panel'].includes(savedSel)) {
        this.selectorMode = savedSel;
      }
      const savedFont = localStorage.getItem(STORAGE_FONT_KEY) as UiFontMode | 'system' | null;
      if (savedFont === 'default') {
        this.fontMode = 'default';
      } else if (savedFont === 'compatible' || savedFont === 'system') {
        this.fontMode = 'compatible';
      }
      const oldPack = localStorage.getItem(STORAGE_ACTIVE_PACK_KEY);
      const savedPack = oldPack === 'builtin-monolith-matte' ? 'builtin-volt' : oldPack;
      if (savedPack && this.userPacks.has(savedPack)) {
        this.activePackId = savedPack;
      }
    } catch {
      // ignore storage errors in restricted webviews
    }
  }

  private loadSavedImportedPacks(): void {
    try {
      const raw = localStorage.getItem(STORAGE_SAVED_PACKS_KEY);
      if (!raw) return;
      const arr = JSON.parse(raw) as UserThemePackSpec[];
      if (!Array.isArray(arr)) return;
      for (const p of arr) {
        if (p && p.id && p.name && p.colors) {
          this.userPacks.set(p.id, p);
        }
      }
    } catch {
      // ignore storage errors
    }
  }

  private persistImportedPacks(): void {
    try {
      const list = Array.from(this.userPacks.values()).filter((p) => p.source === 'imported');
      localStorage.setItem(STORAGE_SAVED_PACKS_KEY, JSON.stringify(list));
    } catch {
      // ignore quota overflow on large assets — pack remains live for current session
    }
  }

  loadExternalHostThemes(): void {
    if (typeof window === 'undefined') return;
    const host = (window as unknown as { __VIBEVOLT_HOST__?: HostBridgeWithThemes }).__VIBEVOLT_HOST__;
    if (!host) return;
    try {
      if (typeof host.listLayoutThemes === 'function') {
        const rawList = JSON.parse(host.listLayoutThemes()) as string[];
        for (const raw of rawList) {
          const parsed = JSON.parse(raw) as LayoutThemeSpec;
          if (
            parsed &&
            parsed.id &&
            parsed.id !== 'theme-b-hardpixel' &&
            parsed.layout &&
            parsed.knob &&
            parsed.typography &&
            !parsed.typography.pixelGrid
          ) {
            this.layouts.set(parsed.id, parsed);
          }
        }
      }
      if (typeof host.listColorThemes === 'function') {
        const rawList = JSON.parse(host.listColorThemes()) as string[];
        for (const raw of rawList) {
          const parsed = JSON.parse(raw) as ColorThemeSpec;
          if (parsed && (parsed.instrumentId || parsed.id)) {
            this.colorThemes.set(parsed.instrumentId || parsed.id, parsed);
          }
        }
      }
      if (typeof host.listUserThemePacks === 'function') {
        const rawPacks = JSON.parse(host.listUserThemePacks()) as RawHostThemePackPayload[];
        if (Array.isArray(rawPacks)) {
          for (const item of rawPacks) {
            if (!item?.folderName || !item?.configText) continue;
            const pack = parseThemePackConfig(item.folderName, item.configText, item.assets || {}, 'host');
            if (pack) {
              this.userPacks.set(pack.id, pack);
            }
          }
        }
      }
    } catch {
      // ignore malformed external user theme JSON
    }
  }

  getUserPacks(): UserThemePackSpec[] {
    return Array.from(this.userPacks.values());
  }

  getActiveUserPack(): UserThemePackSpec | null {
    if (!this.activePackId) return null;
    return this.userPacks.get(this.activePackId) ?? null;
  }

  registerImportedPack(pack: UserThemePackSpec, activate = true): void {
    this.userPacks.set(pack.id, pack);
    this.persistImportedPacks();
    if (activate) {
      this.setActiveUserPack(pack.id);
    } else {
      this.emitChange();
    }
  }

  removeImportedPack(packId: string): void {
    const p = this.userPacks.get(packId);
    if (!p || p.source !== 'imported') return;
    this.userPacks.delete(packId);
    this.persistImportedPacks();
    if (this.activePackId === packId) {
      this.setActiveUserPack(null);
    } else {
      this.emitChange();
    }
  }

  setActiveUserPack(packId: string | null): void {
    this.activePackId = packId && this.userPacks.has(packId) ? packId : null;
    try {
      if (this.activePackId) localStorage.setItem(STORAGE_ACTIVE_PACK_KEY, this.activePackId);
      else localStorage.removeItem(STORAGE_ACTIVE_PACK_KEY);
    } catch {
      // ignore
    }
    const pack = this.getActiveUserPack();
    if (pack?.baseLayout && this.layouts.has(pack.baseLayout)) {
      this.activeLayoutId = pack.baseLayout;
    }
    this.applyCssVariables();
    this.emitChange();
  }

  getLayouts(): LayoutThemeSpec[] {
    return Array.from(this.layouts.values());
  }

  getActiveLayout(): LayoutThemeSpec {
    return this.layouts.get(this.activeLayoutId) ?? BUILTIN_LAYOUTS[0];
  }

  setActiveLayout(layoutId: string): void {
    if (!this.layouts.has(layoutId)) return;
    this.activeLayoutId = layoutId;
    try {
      localStorage.setItem(STORAGE_LAYOUT_KEY, layoutId);
    } catch {
      // ignore
    }
    this.applyCssVariables();
    this.emitChange();
  }

  getSelectorMode(): InstrumentSelectorMode {
    return this.selectorMode;
  }

  setSelectorMode(mode: InstrumentSelectorMode): void {
    this.selectorMode = mode;
    try {
      localStorage.setItem(STORAGE_SELECTOR_KEY, mode);
    } catch {
      // ignore
    }
    this.applyCssVariables();
    this.emitChange();
  }

  getColorTheme(instrumentId?: string): ColorThemeSpec {
    const id = instrumentId ?? this.activeInstrumentId;
    const base = this.colorThemes.get(id) ?? BUILTIN_COLORS[id] ?? BUILTIN_COLORS.modelv;
    const pack = this.getActiveUserPack();
    if (!pack) return base;
    return {
      ...base,
      ...pack.colors,
    };
  }

  setActiveInstrument(instrumentId: string): void {
    this.activeInstrumentId = instrumentId;
    this.applyCssVariables();
    this.emitChange();
  }

  getZoomMode(): UiZoomMode {
    return this.zoomMode;
  }

  setZoomMode(mode: UiZoomMode): void {
    this.zoomMode = mode;
    try {
      localStorage.setItem(STORAGE_ZOOM_KEY, mode);
    } catch {
      // ignore
    }
    this.emitChange();
  }

  getFontMode(): UiFontMode {
    return this.fontMode;
  }

  setFontMode(mode: UiFontMode): void {
    this.fontMode = mode;
    try {
      localStorage.setItem(STORAGE_FONT_KEY, mode);
    } catch {
      // ignore
    }
    this.applyCssVariables();
    this.emitChange();
  }

  getCanvasFontFamily(mono = false): string {
    const pack = this.getActiveUserPack();
    if (pack) {
      if (mono && this.customMonoReady) {
        return '"VibeVoltUserMono", "VibeVoltMono", "JetBrains Mono", "Liberation Mono", ui-monospace, monospace';
      }
      if (!mono && this.customSansReady) {
        return '"VibeVoltUserSans", "VibeVoltSans", "Space Grotesk", "Liberation Sans", system-ui, sans-serif';
      }
    }
    if (this.fontMode === 'compatible') {
      return mono
        ? '"Liberation Mono", "DejaVu Sans Mono", ui-monospace, monospace'
        : '"Liberation Sans", "DejaVu Sans", system-ui, sans-serif';
    }
    return mono
      ? '"VibeVoltMono", "JetBrains Mono", "Liberation Mono", ui-monospace, monospace'
      : '"VibeVoltSans", "Space Grotesk", "Liberation Sans", system-ui, sans-serif';
  }

  private async ensurePackFontsLoaded(pack: UserThemePackSpec | null): Promise<void> {
    const key = pack ? `${pack.id}|${Boolean(pack.fontDataUrl)}|${Boolean(pack.monoFontDataUrl)}` : '';
    if (key === this.loadedFontPackKey) return;
    this.loadedFontPackKey = key;

    if (typeof document !== 'undefined' && 'fonts' in document) {
      for (const oldFace of this.activeFontFaces) {
        document.fonts.delete(oldFace);
      }
    }
    this.activeFontFaces = [];
    this.customSansReady = false;
    this.customMonoReady = false;

    if (!pack || typeof FontFace === 'undefined' || typeof document === 'undefined' || !('fonts' in document)) {
      return;
    }

    const jobs: Promise<void>[] = [];
    if (pack.fontDataUrl) {
      try {
        const ff = new FontFace('VibeVoltUserSans', `url("${pack.fontDataUrl}")`);
        this.activeFontFaces.push(ff);
        jobs.push(
          ff.load().then((loaded) => {
            if (this.loadedFontPackKey !== key) return;
            document.fonts.add(loaded);
            this.customSansReady = true;
          }).catch(() => {})
        );
      } catch {
        // ignore invalid font asset
      }
    }
    if (pack.monoFontDataUrl) {
      try {
        const ffMono = new FontFace('VibeVoltUserMono', `url("${pack.monoFontDataUrl}")`);
        this.activeFontFaces.push(ffMono);
        jobs.push(
          ffMono.load().then((loaded) => {
            if (this.loadedFontPackKey !== key) return;
            document.fonts.add(loaded);
            this.customMonoReady = true;
          }).catch(() => {})
        );
      } catch {
        // ignore invalid mono font asset
      }
    }

    if (jobs.length > 0) {
      await Promise.all(jobs);
      this.applyCssFontVars(document.documentElement);
      this.emitChange();
    }
  }

  private applyCssFontVars(target: HTMLElement): void {
    const pack = this.getActiveUserPack();
    const useCustomSans = Boolean(pack && pack.fontDataUrl && this.customSansReady);
    const useCustomMono = Boolean(pack && pack.monoFontDataUrl && this.customMonoReady);

    if (useCustomSans) {
      const stack = "'VibeVoltUserSans', 'VibeVoltSans', 'Space Grotesk', 'Liberation Sans', sans-serif";
      target.style.setProperty('--font-silk', stack);
      target.style.setProperty('--font-ui', stack);
      target.style.setProperty('--font-prose', stack);
    } else if (this.fontMode === 'default') {
      const stack = "'VibeVoltSans', 'Space Grotesk', 'Liberation Sans', system-ui, sans-serif";
      target.style.setProperty('--font-silk', stack);
      target.style.setProperty('--font-ui', stack);
      target.style.setProperty('--font-prose', stack);
    } else {
      const stack = "'Liberation Sans', 'DejaVu Sans', system-ui, sans-serif";
      target.style.setProperty('--font-silk', stack);
      target.style.setProperty('--font-ui', stack);
      target.style.setProperty('--font-prose', stack);
    }

    if (useCustomMono) {
      target.style.setProperty('--font-mono', "'VibeVoltUserMono', 'VibeVoltMono', 'JetBrains Mono', 'Liberation Mono', monospace");
    } else if (this.fontMode === 'default') {
      target.style.setProperty('--font-mono', "'VibeVoltMono', 'JetBrains Mono', 'Liberation Mono', ui-monospace, monospace");
    } else {
      target.style.setProperty('--font-mono', "'Liberation Mono', 'DejaVu Sans Mono', monospace");
    }
  }

  applyCssVariables(target: HTMLElement = document.documentElement): void {
    const c = this.getColorTheme(this.activeInstrumentId);
    const l = this.getActiveLayout();
    const pack = this.getActiveUserPack();

    target.style.setProperty('--theme-bg', c.bg);
    target.style.setProperty('--theme-panel', c.panel);
    target.style.setProperty('--theme-section-bg', c.sectionBg);
    target.style.setProperty('--theme-header', c.header);
    target.style.setProperty('--theme-border', c.border);
    target.style.setProperty('--theme-cheek', c.cheek);
    target.style.setProperty('--theme-accent', c.accent);
    target.style.setProperty('--theme-accent2', c.accent2);
    target.style.setProperty('--theme-text', c.text);
    target.style.setProperty('--theme-dim', c.dim);
    target.style.setProperty('--theme-lcd-bg', c.lcdBg);
    target.style.setProperty('--theme-lcd-text', c.lcdText);

    if (pack?.backgroundImageUrl) {
      target.style.setProperty('--theme-bg-image', `url("${pack.backgroundImageUrl}")`);
    } else {
      target.style.removeProperty('--theme-bg-image');
    }
    if (pack?.panelImageUrl) {
      target.style.setProperty('--theme-panel-image', `url("${pack.panelImageUrl}")`);
      target.style.setProperty('--theme-panel-img-opacity', String(pack.panelOpacity ?? 0.22));
    } else {
      target.style.removeProperty('--theme-panel-image');
      target.style.removeProperty('--theme-panel-img-opacity');
    }

    target.dataset.layoutTheme = l.id;
    target.dataset.colorTheme = c.id;
    target.dataset.selectorMode = this.selectorMode;
    target.dataset.fontMode = this.fontMode;
    target.dataset.hasUserPack = pack ? '1' : '0';

    void this.ensurePackFontsLoaded(pack);
    this.applyCssFontVars(target);
  }

  notifyParamTouched(label: string, valueText: string, instrumentId?: string): void {
    this.lastTouchedInfo = {
      label: label.toUpperCase(),
      valueText,
      instrumentId: instrumentId ?? this.activeInstrumentId,
    };
    for (const cb of this.lastTouchedParamListeners) {
      cb(this.lastTouchedInfo);
    }
  }

  getLastTouchedParam() {
    return this.lastTouchedInfo;
  }

  onLastTouchedParam(cb: (info: { label: string; valueText: string; instrumentId: string }) => void): () => void {
    this.lastTouchedParamListeners.add(cb);
    return () => this.lastTouchedParamListeners.delete(cb);
  }

  onChange(cb: () => void): () => void {
    this.listeners.add(cb);
    return () => this.listeners.delete(cb);
  }

  private emitChange(): void {
    for (const cb of this.listeners) {
      cb();
    }
  }
}

export const themeManager = new ThemeManager();
