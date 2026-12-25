import './style.css';
import { audioEngine, type AudioStatusInfo } from './audio/engine.ts';
import { INSTRUMENTS, type InstrumentMeta } from './state/instruments.ts';
import { BPM_INSTRUMENT_IDS, exportParamMapForVst } from './state/paramRegistry.ts';
import { getNativeHost } from './state/presetFiles.ts';
import {
  THEME_TEMPLATE_TXT,
  parseThemePackConfig,
  themeManager,
  type InstrumentSelectorMode,
  type UiFontMode,
  type UiZoomMode,
} from './state/themeRegistry.ts';
import { drawBakedSilkText, drawRichTitleText } from './ui/bakedRenderer.ts';
import { el } from './ui/controls.ts';
import { createFxRackView } from './ui/fxRackView.ts';
import { setBtnIconLabel, svgIcon } from './ui/icons.ts';
import { createKeyboardDock } from './ui/keyboardView.ts';
import { createMixerView } from './ui/mixerView.ts';
import { renderInstrumentPanel } from './ui/panels/index.ts';

type WorkspaceTab = 'synth' | 'fx' | 'mixer';

const LOCKED_DESIGN_WIDTH = 1120;
const LOCKED_DESIGN_HEIGHT = 610;

function bootApp(): void {
  const app = document.getElementById('app');
  if (!app) return;
  app.innerHTML = '';

  themeManager.applyCssVariables();

  const viewportFrame = el('div', 'studio-viewport-frame');
  const scaleBox = el('div', 'studio-scale-box');
  const shell = el('div', 'studio-shell');
  scaleBox.appendChild(shell);
  viewportFrame.appendChild(scaleBox);

  // =========================================================================
  // DECLUTTERED TOP BAR: Logo + (Optional Top Instrument Picker) + View Tabs + Settings Button
  // =========================================================================
  const topBar = el('header', 'studio-topbar');
  const leftCluster = el('div', 'topbar-left-cluster');

  // Baked Logo Plate (or custom User Theme Pack logo image when provided)
  const brand = el('div', 'studio-brand');
  const logoCanvas = document.createElement('canvas');
  logoCanvas.className = 'studio-logo-canvas';
  const logoImg = document.createElement('img');
  logoImg.className = 'studio-logo-img is-hidden';
  logoImg.alt = 'VibeVolt Custom Logo';
  const drawLogo = () => {
    const pack = themeManager.getActiveUserPack();
    if (pack?.logoImageUrl) {
      logoImg.src = pack.logoImageUrl;
      logoImg.classList.remove('is-hidden');
      logoCanvas.classList.add('is-hidden');
      return;
    }
    logoImg.classList.add('is-hidden');
    logoCanvas.classList.remove('is-hidden');

    const theme = themeManager.getColorTheme();
    const dpr = Math.max(3, Math.ceil(window.devicePixelRatio || 2));
    const w = 126;
    const h = 21;
    logoCanvas.width = Math.round(w * dpr);
    logoCanvas.height = Math.round(h * dpr);
    logoCanvas.style.width = `${w}px`;
    logoCanvas.style.height = `${h}px`;
    const g = logoCanvas.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, w, h);
    drawRichTitleText(g, 'VIBEVOLT', 2, 3.5, 1.75, theme.accent, '#ffffff', w - 4);
  };
  drawLogo();
  brand.append(logoCanvas, logoImg);

  // Fixed-Width Retractable Top Instrument Picker (shown ONLY when selectorMode === 'top-retractable')
  const pickerAnchor = el('div', 'picker-anchor');
  const pickerToggle = el('button', 'picker-toggle-btn') as HTMLButtonElement;
  pickerToggle.type = 'button';
  pickerToggle.setAttribute('aria-expanded', 'false');
  const pickerDot = el('span', 'picker-active-dot');
  const pickerName = el('span', 'picker-active-name');
  const pickerChev = svgIcon('chevDown', 11, 'picker-chev');
  pickerToggle.append(pickerDot, pickerName, pickerChev);

  const pickerPopover = el('div', 'picker-popover is-hidden');
  const synthSection = el('div', 'picker-group');
  synthSection.appendChild(el('div', 'picker-group-label', 'SYNTEZATORY (10)'));
  const synthGrid = el('div', 'picker-grid');
  synthSection.appendChild(synthGrid);

  const drumSection = el('div', 'picker-group');
  drumSection.appendChild(el('div', 'picker-group-label', 'AUTOMATY PERKUSYJNE (4)'));
  const drumGrid = el('div', 'picker-grid');
  drumSection.appendChild(drumGrid);

  pickerPopover.append(synthSection, drumSection);
  pickerAnchor.append(pickerToggle, pickerPopover);

  // Workspace View Tabs (SYNTH | FX RACK | MIXER 14)
  let activeWorkspaceTab: WorkspaceTab = 'synth';
  const viewTabsGroup = el('div', 'topbar-view-tabs');
  const synthViewBtn = el('button', 'topbar-tab-btn is-active', 'SYNTH') as HTMLButtonElement;
  synthViewBtn.type = 'button';
  const fxViewBtn = el('button', 'topbar-tab-btn') as HTMLButtonElement;
  fxViewBtn.type = 'button';
  setBtnIconLabel(fxViewBtn, 'fx', 'FX RACK', 11);
  const mixerViewBtn = el('button', 'topbar-tab-btn') as HTMLButtonElement;
  mixerViewBtn.type = 'button';
  setBtnIconLabel(mixerViewBtn, 'mixer', 'MIXER 14', 11);
  viewTabsGroup.append(synthViewBtn, fxViewBtn, mixerViewBtn);

  // Persistent Background-Playing Strip
  const playingPillsBar = el('div', 'playing-pills-bar is-empty');

  leftCluster.append(brand, pickerAnchor, viewTabsGroup, playingPillsBar);

  // RIGHT CLUSTER: Compact BPM Sync Controls + Minimal Audio LED + Settings Button
  const statusCluster = el('div', 'studio-status-cluster');

  const topbarBpmBar = el('div', 'topbar-bpm-bar');
  const syncCurBtn = el('button', 'topbar-sync-btn', 'SYNC→CUR') as HTMLButtonElement;
  syncCurBtn.type = 'button';
  syncCurBtn.title = 'Synchronizuj BPM wszystkich instrumentów do aktualnie wybranego (z wyrównaniem fazy)';

  const dawTopBtn = el('button', 'topbar-daw-btn') as HTMLButtonElement;
  dawTopBtn.type = 'button';
  const dawTopLed = el('span', 'topbar-daw-led');
  const dawTopTxt = el('span', 'topbar-daw-txt', 'DAW 120');
  dawTopBtn.append(dawTopLed, dawTopTxt);

  topbarBpmBar.append(syncCurBtn, dawTopBtn);

  const audioLedWrap = el('div', 'audio-led-wrap');
  const audioLedBtn = el('button', 'audio-led-btn is-idle') as HTMLButtonElement;
  audioLedBtn.type = 'button';
  audioLedBtn.setAttribute('aria-label', 'Stan silnika audio');
  const audioLedDot = el('span', 'audio-led-dot');
  audioLedBtn.appendChild(audioLedDot);
  const audioLedTip = el('div', 'audio-led-tooltip', 'Silnik audio: czuwanie — kliknij, aby uruchomić');
  audioLedWrap.append(audioLedBtn, audioLedTip);

  const settingsWrap = el('div', 'settings-anchor');
  const settingsBtn = el('button', 'topbar-settings-btn') as HTMLButtonElement;
  settingsBtn.type = 'button';
  settingsBtn.title = 'Ustawienia UI: Motyw (A Tonal Matte / B Dual-Deck), Czcionka, Selektor instrumentów, Skalowanie 1:1, Audio/MIDI/ENV';
  const activeThemeBadge = el('span', 'settings-theme-badge', 'MOTYW A');
  settingsBtn.append(svgIcon('gear', 12, 'settings-gear-glyph'), el('span', 'vg-btn-txt', 'USTAWIENIA'), activeThemeBadge);

  // =========================================================================
  // SETTINGS POPOVER PANEL (Consolidates Themes A/B, Font Mode, Selector Mode, 1:1 Scale, MIDI, REAL ENV)
  // =========================================================================
  const settingsPopover = el('div', 'settings-popover is-hidden');

  // Section 1: Layout & Control Graphics Theme (A Tonal Matte Studio / B Dual-Deck)
  const secTheme = el('div', 'settings-section');
  secTheme.appendChild(el('div', 'settings-sec-title', 'MOTYW INTERFEJSU I POKRĘTEŁ (THEMES/LAYOUTS)'));
  const themeCardsList = el('div', 'settings-theme-list');
  const layoutBtns = new Map<string, HTMLButtonElement>();

  for (const l of themeManager.getLayouts()) {
    const cardBtn = el('button', 'settings-theme-card') as HTMLButtonElement;
    cardBtn.type = 'button';
    const topRow = el('div', 'settings-theme-card-top');
    topRow.append(
      el('span', 'settings-theme-card-name', l.name),
      el('span', 'settings-theme-card-id', l.id)
    );
    const descRow = el('div', 'settings-theme-card-desc', l.description || '');
    cardBtn.append(topRow, descRow);
    cardBtn.addEventListener('click', () => {
      themeManager.setActiveLayout(l.id);
    });
    layoutBtns.set(l.id, cardBtn);
    themeCardsList.appendChild(cardBtn);
  }
  secTheme.appendChild(themeCardsList);

  // Modular User Theme Packs (themes/packs/* in VST3 + webkitdirectory folder loader)
  const packSection = el('div', 'settings-pack-section');
  packSection.appendChild(el('div', 'settings-sub-title', 'WŁASNE FOLDERY THEME (KOLORY + CZCIONKA + GRAFIKI)'));
  const packChipsRow = el('div', 'settings-pack-chips');
  const packStatusEl = el('div', 'settings-pack-status');

  const renderPackChips = () => {
    packChipsRow.innerHTML = '';
    const activePack = themeManager.getActiveUserPack();

    const defaultChip = el('button', `settings-pack-chip${!activePack ? ' is-active' : ''}`, 'DOMYŚLNY') as HTMLButtonElement;
    defaultChip.type = 'button';
    defaultChip.title = 'Przywróć wbudowaną paletę kolorów, czcionki i grafikę';
    defaultChip.addEventListener('click', () => {
      themeManager.setActiveUserPack(null);
      packStatusEl.textContent = '';
    });
    packChipsRow.appendChild(defaultChip);

    for (const pack of themeManager.getUserPacks()) {
      const wrap = el('div', `settings-pack-chip-wrap${activePack?.id === pack.id ? ' is-active' : ''}`);
      const chip = el('button', `settings-pack-chip${activePack?.id === pack.id ? ' is-active' : ''}`, pack.name) as HTMLButtonElement;
      chip.type = 'button';
      chip.title = `${pack.name}${pack.author ? ` · ${pack.author}` : ''} (${pack.source === 'host' ? 'themes/packs/' : 'Zaimportowany folder'})`;
      chip.addEventListener('click', () => {
        themeManager.setActiveUserPack(pack.id);
        packStatusEl.textContent = `Aktywny motyw folderowy: ${pack.name}`;
      });
      wrap.appendChild(chip);

      if (pack.source === 'imported') {
        const del = el('button', 'settings-pack-del', '×') as HTMLButtonElement;
        del.type = 'button';
        del.title = `Usuń zaimportowany motyw ${pack.name}`;
        del.addEventListener('click', (e) => {
          e.stopPropagation();
          themeManager.removeImportedPack(pack.id);
          renderPackChips();
        });
        wrap.appendChild(del);
      }
      packChipsRow.appendChild(wrap);
    }
  };

  const packActionsRow = el('div', 'settings-pack-actions');
  const folderInput = document.createElement('input');
  folderInput.type = 'file';
  folderInput.multiple = true;
  folderInput.setAttribute('webkitdirectory', '');
  folderInput.style.display = 'none';

  const readFileAsDataUrl = (file: File): Promise<string> =>
    new Promise((resolve, reject) => {
      const fr = new FileReader();
      fr.onload = () => resolve(typeof fr.result === 'string' ? fr.result : '');
      fr.onerror = () => reject(new Error('read error'));
      fr.readAsDataURL(file);
    });

  folderInput.addEventListener('change', async () => {
    const files = Array.from(folderInput.files ?? []);
    folderInput.value = '';
    if (files.length === 0) return;

    const firstRel = (files[0] as File & { webkitRelativePath?: string }).webkitRelativePath || files[0].name;
    const folderName = firstRel.includes('/') ? firstRel.split('/')[0] : 'CustomTheme';

    const priorityOf = (rel: string): number => {
      const base = rel.split('/').pop()?.toLowerCase() || '';
      if (rel.includes('/')) return 99;
      if (base === 'theme.json') return 1;
      if (base === 'theme.txt') return 2;
      if (base === 'pack.json') return 3;
      if (base === 'pack.txt') return 4;
      if (base === 'readme.txt') return 99;
      if (base.endsWith('.json') || base.endsWith('.txt')) return 10;
      return 99;
    };

    let bestPri = 99;
    let configFile: File | null = null;
    const assetFiles: Array<{ rel: string; file: File }> = [];
    const allowedAssetRe = /\.(ttf|otf|woff2?|png|jpe?g|webp|svg)$/i;

    for (const f of files) {
      const rawRel = (f as File & { webkitRelativePath?: string }).webkitRelativePath || f.name;
      const slash = rawRel.indexOf('/');
      const rel = (slash >= 0 ? rawRel.slice(slash + 1) : rawRel).replace(/\\/g, '/');
      if (!rel || rel.split('/').some((seg) => seg.startsWith('.'))) continue;

      const pri = priorityOf(rel);
      if (pri < bestPri && f.size > 0 && f.size <= 256 * 1024) {
        bestPri = pri;
        configFile = f;
      }
      if (allowedAssetRe.test(rel) && f.size > 0 && f.size <= 4 * 1024 * 1024) {
        assetFiles.push({ rel, file: f });
      }
    }

    if (!configFile) {
      packStatusEl.textContent = 'Brak pliku theme.txt lub theme.json w wybranym folderze.';
      return;
    }

    packStatusEl.textContent = `Wczytywanie "${folderName}"...`;
    try {
      const configText = await configFile.text();
      const assets: Record<string, string> = {};
      let totalBytes = 0;
      for (const item of assetFiles) {
        if (totalBytes + item.file.size > 16 * 1024 * 1024) continue;
        totalBytes += item.file.size;
        const dataUrl = await readFileAsDataUrl(item.file);
        if (dataUrl) assets[item.rel] = dataUrl;
      }
      const pack = parseThemePackConfig(folderName, configText, assets, 'imported');
      if (!pack) {
        packStatusEl.textContent = 'Nieprawidłowy format pliku theme.txt / theme.json.';
        return;
      }
      themeManager.registerImportedPack(pack, true);
      renderPackChips();
      packStatusEl.textContent = `Załadowano motyw: ${pack.name} (${Object.keys(assets).length} zasobów)`;
    } catch {
      packStatusEl.textContent = 'Błąd odczytu plików z wybranego folderu.';
    }
  });

  const loadPackBtn = el('button', 'settings-opt-btn', '+ WCZYTAJ FOLDER THEME') as HTMLButtonElement;
  loadPackBtn.type = 'button';
  loadPackBtn.title = 'Wybierz folder z theme.txt/theme.json, opcjonalną czcionką (.ttf/.otf/.woff2) i grafikami (.png/.jpg)';
  loadPackBtn.addEventListener('click', () => folderInput.click());

  const dlTplBtn = el('button', 'settings-opt-btn', 'SZABLON theme.txt') as HTMLButtonElement;
  dlTplBtn.type = 'button';
  dlTplBtn.title = 'Pobierz wzorcowy plik konfiguracyjny theme.txt do własnego folderu theme';
  dlTplBtn.addEventListener('click', () => {
    const blob = new Blob([THEME_TEMPLATE_TXT], { type: 'text/plain;charset=utf-8' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = 'theme.txt';
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  });

  packActionsRow.append(loadPackBtn, dlTplBtn, folderInput);
  packSection.append(packChipsRow, packActionsRow, packStatusEl);
  secTheme.appendChild(packSection);

  // Section 1B: Font Mode (DEFAULT Studio Sans vs COMPATIBLE OS System Sans)
  const secFont = el('div', 'settings-section');
  secFont.appendChild(el('div', 'settings-sec-title', 'TRYB CZCIONKI (FONT MODE)'));
  const fontModeRow = el('div', 'settings-pill-row');
  const fontDefaultBtn = el('button', 'settings-opt-btn', 'DEFAULT') as HTMLButtonElement;
  fontDefaultBtn.type = 'button';
  fontDefaultBtn.title = 'Domyślna czytelna czcionka studyjna (Space Grotesk + JetBrains Mono)';
  const fontCompatBtn = el('button', 'settings-opt-btn', 'SYSTEM UI') as HTMLButtonElement;
  fontCompatBtn.type = 'button';
  fontCompatBtn.title = 'Alternatywna czcionka systemowa OS';

  const syncFontModeBtns = () => {
    const fm: UiFontMode = themeManager.getFontMode();
    fontDefaultBtn.classList.toggle('is-active', fm === 'default');
    fontCompatBtn.classList.toggle('is-active', fm === 'compatible');
  };
  fontDefaultBtn.addEventListener('click', () => {
    themeManager.setFontMode('default');
    syncFontModeBtns();
  });
  fontCompatBtn.addEventListener('click', () => {
    themeManager.setFontMode('compatible');
    syncFontModeBtns();
  });
  fontModeRow.append(fontDefaultBtn, fontCompatBtn);
  secFont.appendChild(fontModeRow);

  // Section 2: Instrument Selector Placement (Top Retractable vs Fixed Left Side Panel — never both!)
  const secSelector = el('div', 'settings-section');
  secSelector.appendChild(el('div', 'settings-sec-title', 'POZYCJA SELEKTORA INSTRUMENTÓW (TYLKO JEDEN NARAZ)'));
  const selModeRow = el('div', 'settings-pill-row');
  const selTopBtn = el('button', 'settings-opt-btn', 'LISTA Z GÓRY (RETRACTABLE)') as HTMLButtonElement;
  selTopBtn.type = 'button';
  const selSideBtn = el('button', 'settings-opt-btn', 'STAŁY PANEL BOCZNY (SIDE PANEL)') as HTMLButtonElement;
  selSideBtn.type = 'button';

  const syncSelectorModeBtns = () => {
    const m = themeManager.getSelectorMode();
    selTopBtn.classList.toggle('is-active', m === 'top-retractable');
    selSideBtn.classList.toggle('is-active', m === 'side-panel');
  };
  selTopBtn.addEventListener('click', () => {
    themeManager.setSelectorMode('top-retractable');
    syncSelectorModeBtns();
  });
  selSideBtn.addEventListener('click', () => {
    themeManager.setSelectorMode('side-panel');
    syncSelectorModeBtns();
  });
  selModeRow.append(selTopBtn, selSideBtn);
  secSelector.appendChild(selModeRow);

  // Section 3: Locked 1:1 Aspect Ratio Scaling
  const secZoom = el('div', 'settings-section');
  secZoom.appendChild(el('div', 'settings-sec-title', 'SKALOWANIE OKNA 1:1 (STAŁA PROPORCJA BEZ PRZESUWANIA PANELI)'));
  const zoomRow = el('div', 'settings-pill-row');
  const zoomBtns = new Map<UiZoomMode, HTMLButtonElement>();
  const zoomModes: Array<{ id: UiZoomMode; label: string }> = [
    { id: 'auto', label: 'FIT: AUTO (1:1)' },
    { id: '75', label: '75%' },
    { id: '85', label: '85%' },
    { id: '100', label: '100%' },
    { id: '115', label: '115%' },
  ];
  for (const zm of zoomModes) {
    const zb = el('button', 'settings-opt-btn', zm.label) as HTMLButtonElement;
    zb.type = 'button';
    zb.addEventListener('click', () => {
      themeManager.setZoomMode(zm.id);
      zoomBtns.forEach((b, k) => b.classList.toggle('is-active', k === zm.id));
    });
    zoomBtns.set(zm.id, zb);
    zoomRow.appendChild(zb);
  }
  secZoom.appendChild(zoomRow);

  // Section 4: Audio, MIDI & Analog Environment Drift (REAL ENV) + Quick Folders
  const secEnvMidi = el('div', 'settings-section');
  secEnvMidi.appendChild(el('div', 'settings-sec-title', 'SYMULACJA OBWODÓW (REAL ENV), STATUS MIDI & FOLDERY'));
  const envRow = el('div', 'settings-env-row');

  const envToggleBtn = el('button', 'settings-opt-btn') as HTMLButtonElement;
  envToggleBtn.type = 'button';

  const tempWrap = el('label', 'env-field-wrap');
  const tempInput = el('input', 'env-num-input') as HTMLInputElement;
  tempInput.type = 'text';
  tempInput.inputMode = 'decimal';
  tempWrap.append(el('span', 'env-unit', 'TEMP:'), tempInput, el('span', 'env-unit', '°C'));

  const humWrap = el('label', 'env-field-wrap');
  const humInput = el('input', 'env-num-input') as HTMLInputElement;
  humInput.type = 'text';
  humInput.inputMode = 'decimal';
  humWrap.append(el('span', 'env-unit', 'WILG:'), humInput, el('span', 'env-unit', '%'));

  const midiStatusBadge = el('span', 'settings-midi-badge', 'MIDI: AKTYWNE');
  envRow.append(envToggleBtn, tempWrap, humWrap, midiStatusBadge);
  secEnvMidi.appendChild(envRow);

  const hostBridge = getNativeHost() as {
    openPresetsFolder?: (id?: string) => void;
    openAppFolder?: () => void;
    openThemesFolder?: () => void;
  } | null;
  if (hostBridge) {
    const foldersRow = el('div', 'settings-pill-row');
    if (hostBridge.openPresetsFolder) {
      const b1 = el('button', 'settings-opt-btn', 'FOLDER PRESETS/') as HTMLButtonElement;
      b1.type = 'button';
      b1.addEventListener('click', () => hostBridge.openPresetsFolder?.(activeInstId));
      foldersRow.appendChild(b1);
    }
    if (hostBridge.openThemesFolder) {
      const b2 = el('button', 'settings-opt-btn', 'FOLDER THEMES/') as HTMLButtonElement;
      b2.type = 'button';
      b2.addEventListener('click', () => hostBridge.openThemesFolder?.());
      foldersRow.appendChild(b2);
    }
    if (hostBridge.openAppFolder) {
      const b3 = el('button', 'settings-opt-btn', 'FOLDER APP/') as HTMLButtonElement;
      b3.type = 'button';
      b3.addEventListener('click', () => hostBridge.openAppFolder?.());
      foldersRow.appendChild(b3);
    }
    secEnvMidi.appendChild(foldersRow);
  }

  settingsPopover.append(secTheme, secFont, secSelector, secZoom, secEnvMidi);
  settingsWrap.append(settingsBtn, settingsPopover);

  statusCluster.append(topbarBpmBar, audioLedWrap, settingsWrap);
  topBar.append(leftCluster, statusCluster);
  shell.appendChild(topBar);

  let syncFlashTimer: number | null = null;
  let bpmEditorInput: HTMLInputElement | null = null;
  const closeTopbarBpmEditor = () => {
    if (bpmEditorInput) {
      bpmEditorInput.remove();
      bpmEditorInput = null;
    }
  };

  const renderBpmTopbar = () => {
    const transport = audioEngine.getHostTransport();
    const syncCount = BPM_INSTRUMENT_IDS.filter((id) => audioEngine.isInstrumentDawSync(id)).length;
    const allSynced = syncCount === BPM_INSTRUMENT_IDS.length;
    const partialSynced = syncCount > 0 && !allSynced;

    dawTopTxt.textContent = `DAW ${Math.round(transport.bpm)}`;
    dawTopBtn.classList.toggle('is-all', allSynced);
    dawTopBtn.classList.toggle('is-partial', partialSynced);
    dawTopBtn.classList.toggle('is-host-live', transport.hasHostClock);
    dawTopBtn.setAttribute('aria-pressed', String(allSynced));
    dawTopBtn.title = transport.hasHostClock
      ? `DAW Tempo: ${transport.bpm.toFixed(1)} BPM (${syncCount}/${BPM_INSTRUMENT_IDS.length} DAW SYNC · klik = DAW SYNC ALL)`
      : `Master Clock: ${Math.round(transport.bpm)} BPM (${syncCount}/${BPM_INSTRUMENT_IDS.length} DAW SYNC · klik = DAW SYNC ALL · rolka/PPM = zmień BPM)`;

    const curId = audioEngine.getActiveInstrument();
    const hasClock = audioEngine.isClockInstrument(curId);
    syncCurBtn.classList.toggle('is-hidden', !hasClock);
    if (hasClock) {
      const curBpm = Math.round(audioEngine.getEffectiveInstrumentBpm(curId));
      syncCurBtn.title = `Synchronizuj wszystkie BPM (${BPM_INSTRUMENT_IDS.length} maszyn) do aktywnego instrumentu (${curBpm} BPM + wyrównanie fazy)`;
    } else {
      syncCurBtn.title = 'Synchronizacja BPM dostępna tylko dla instrumentów z własnym zegarem';
    }
  };

  syncCurBtn.addEventListener('click', () => {
    const res = audioEngine.syncAllBpmToCurrent();
    syncCurBtn.classList.add('is-flash');
    syncCurBtn.textContent = '';
    syncCurBtn.append(svgIcon('check', 10), document.createTextNode(res.dawSynced ? ' DAW' : ` ${Math.round(res.bpm)}`));
    if (syncFlashTimer !== null) window.clearTimeout(syncFlashTimer);
    syncFlashTimer = window.setTimeout(() => {
      syncFlashTimer = null;
      syncCurBtn.classList.remove('is-flash');
      syncCurBtn.textContent = 'SYNC→CUR';
    }, 1100);
    renderBpmTopbar();
    themeManager.notifyParamTouched(
      'SYNC→CUR',
      res.dawSynced ? `DAW ${Math.round(res.bpm)}` : `${Math.round(res.bpm)} BPM`,
      res.sourceId
    );
  });

  const openTopbarBpmEditor = () => {
    if (audioEngine.getHostTransport().hasHostClock) return;
    closeTopbarBpmEditor();
    const inp = document.createElement('input');
    inp.type = 'text';
    inp.inputMode = 'decimal';
    inp.className = 'topbar-bpm-edit';
    inp.value = String(Math.round(audioEngine.getHostTransport().bpm));
    let done = false;
    const commit = () => {
      if (done) return;
      done = true;
      const parsed = Number.parseFloat(inp.value.replace(',', '.'));
      if (Number.isFinite(parsed)) {
        audioEngine.setHostTransport(Math.max(40, Math.min(240, parsed)), false);
      }
      closeTopbarBpmEditor();
    };
    inp.addEventListener('keydown', (ev) => {
      if (ev.key === 'Enter') {
        ev.preventDefault();
        commit();
      } else if (ev.key === 'Escape') {
        done = true;
        closeTopbarBpmEditor();
      }
    });
    inp.addEventListener('blur', commit);
    bpmEditorInput = inp;
    topbarBpmBar.appendChild(inp);
    inp.focus();
    inp.select();
  };

  dawTopBtn.addEventListener('click', (e) => {
    if (e.altKey) {
      e.preventDefault();
      openTopbarBpmEditor();
      return;
    }
    const nextSynced = audioEngine.toggleAllDawSync();
    const t = audioEngine.getHostTransport();
    themeManager.notifyParamTouched('DAW SYNC ALL', nextSynced ? `${Math.round(t.bpm)} BPM` : 'OFF');
    renderBpmTopbar();
  });

  dawTopBtn.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    openTopbarBpmEditor();
  });

  dawTopBtn.addEventListener(
    'wheel',
    (e) => {
      const t = audioEngine.getHostTransport();
      if (t.hasHostClock) return;
      e.preventDefault();
      const step = e.shiftKey ? 5 : 1;
      const next = t.bpm + (e.deltaY < 0 ? step : -step);
      audioEngine.setHostTransport(Math.max(40, Math.min(240, next)), t.playing);
    },
    { passive: false }
  );

  audioEngine.onHostTransportChange(renderBpmTopbar);
  audioEngine.onParamChange((_, key) => {
    if (key === 'dawSync' || key === 'bpm') renderBpmTopbar();
  });
  audioEngine.onChannelsChange(renderBpmTopbar);
  renderBpmTopbar();

  // Audio & Env handlers
  const renderAudioLed = (st: AudioStatusInfo) => {
    audioLedBtn.classList.remove('is-idle', 'is-starting', 'is-on', 'is-error');
    const khz = (st.sampleRate / 1000).toFixed(st.sampleRate % 1000 === 0 ? 0 : 1);
    let detail = '';
    switch (st.mode) {
      case 'idle':
        audioLedBtn.classList.add('is-idle');
        detail = 'Silnik audio: czuwanie (kliknij LED, aby włączyć)';
        break;
      case 'starting':
        audioLedBtn.classList.add('is-starting');
        detail = 'Uruchamianie silnika audio...';
        break;
      case 'worklet':
        audioLedBtn.classList.add('is-on');
        detail = `AUDIO AKTYWNE · Worklet ${khz} kHz`;
        break;
      case 'fallback':
        audioLedBtn.classList.add('is-on');
        detail = `AUDIO AKTYWNE · DSP ${khz} kHz`;
        break;
      case 'suspended':
        audioLedBtn.classList.add('is-idle');
        detail = 'Audio wstrzymane — kliknij LED, aby odblokować';
        break;
      case 'error':
        audioLedBtn.classList.add('is-error');
        detail = `BŁĄD AUDIO: ${st.detail ?? 'nieznany'}`;
        break;
    }
    audioLedBtn.title = detail;
    audioLedTip.textContent = detail;
  };
  audioEngine.onStatusChange(renderAudioLed);
  audioLedBtn.addEventListener('click', () => {
    void audioEngine.ensureStarted();
  });

  const commitEnvInputs = () => {
    const tParsed = Number.parseFloat(tempInput.value.replace(',', '.'));
    const hParsed = Number.parseFloat(humInput.value.replace(',', '.'));
    const patch: { tempC?: number; humidityPct?: number } = {};
    if (Number.isFinite(tParsed)) patch.tempC = Math.max(0, Math.min(50, tParsed));
    if (Number.isFinite(hParsed)) patch.humidityPct = Math.max(10, Math.min(95, hParsed));
    if (patch.tempC !== undefined || patch.humidityPct !== undefined) {
      audioEngine.setEnvImpact(patch);
    }
  };

  const syncEnvUi = () => {
    const e = audioEngine.getEnvImpact();
    envToggleBtn.classList.toggle('is-active', e.enabled);
    envToggleBtn.textContent = e.enabled ? 'REAL ENV: ON' : 'REAL ENV: OFF';
    if (document.activeElement !== tempInput) {
      tempInput.value = String(Number(e.tempC.toFixed(1)));
    }
    if (document.activeElement !== humInput) {
      humInput.value = String(Number(e.humidityPct.toFixed(1)));
    }
  };
  syncEnvUi();

  envToggleBtn.addEventListener('click', () => {
    audioEngine.setEnvImpact({ enabled: !audioEngine.getEnvImpact().enabled });
  });
  [tempInput, humInput].forEach((inp) => {
    inp.addEventListener('input', commitEnvInputs);
    inp.addEventListener('blur', commitEnvInputs);
  });
  audioEngine.onEnvChange(syncEnvUi);
  audioEngine.onMidiStatus((s) => {
    midiStatusBadge.textContent = s.toUpperCase();
  });

  // =========================================================================
  // MAIN WORKSPACE: Fixed-Size Left Sidebar (when side-panel mode) + Locked Stage
  // =========================================================================
  const workspace = el('div', 'studio-workspace');
  const leftSidebar = el('aside', 'left-inst-sidebar');
  const sidebarHdr = el('div', 'sidebar-hdr-label', '14 INSTRUMENTS');
  const sidebarList = el('div', 'sidebar-inst-list');
  leftSidebar.append(sidebarHdr, sidebarList);

  const stageArea = el('div', 'studio-stage-area');
  const stage = el('main', 'instrument-stage');
  const fxRack = createFxRackView();
  const mixerView = createMixerView((instId) => {
    const found = INSTRUMENTS.find((i) => i.id === instId);
    if (found) {
      selectInstrument(found);
      setWorkspaceTab('synth');
    }
  });

  stageArea.append(stage, fxRack.element, mixerView);
  workspace.append(leftSidebar, stageArea);
  shell.appendChild(workspace);

  const setWorkspaceTab = (tab: WorkspaceTab) => {
    activeWorkspaceTab = tab;
    synthViewBtn.classList.toggle('is-active', tab === 'synth');
    fxViewBtn.classList.toggle('is-active', tab === 'fx');
    mixerViewBtn.classList.toggle('is-active', tab === 'mixer');

    stage.classList.toggle('is-hidden', tab !== 'synth');
    fxRack.element.classList.toggle('is-hidden', tab !== 'fx');
    mixerView.classList.toggle('is-hidden', tab !== 'mixer');
  };

  synthViewBtn.addEventListener('click', () => setWorkspaceTab('synth'));
  fxViewBtn.addEventListener('click', () => setWorkspaceTab(activeWorkspaceTab === 'fx' ? 'synth' : 'fx'));
  mixerViewBtn.addEventListener('click', () => setWorkspaceTab(activeWorkspaceTab === 'mixer' ? 'synth' : 'mixer'));

  // PLAYABLE KEYBOARD & WHEELS DOCK
  const kbdDock = createKeyboardDock(shell);
  shell.appendChild(kbdDock);
  app.appendChild(viewportFrame);

  // =========================================================================
  // INSTRUMENT PICKER CARDS (NO SUBTITLE BLOAT — ONLY NAME + ACTIVE/MUTE)
  // =========================================================================
  const navTabs = new Map<
    string,
    {
      card: HTMLElement;
      btn: HTMLButtonElement;
      outBtn: HTMLButtonElement;
      playDot: HTMLElement;
      sideRow: HTMLElement;
      sideCanvas: HTMLCanvasElement;
      sideMuteBtn: HTMLButtonElement;
      sideDot: HTMLElement;
      meta: InstrumentMeta;
    }
  >();

  const closePicker = () => {
    pickerPopover.classList.add('is-hidden');
    pickerToggle.classList.remove('is-open');
    pickerToggle.setAttribute('aria-expanded', 'false');
  };

  const closeSettings = () => {
    settingsPopover.classList.add('is-hidden');
    settingsBtn.classList.remove('is-open');
  };

  pickerToggle.addEventListener('click', (e) => {
    e.stopPropagation();
    closeSettings();
    const opening = pickerPopover.classList.contains('is-hidden');
    pickerPopover.classList.toggle('is-hidden', !opening);
    pickerToggle.classList.toggle('is-open', opening);
    pickerToggle.setAttribute('aria-expanded', opening ? 'true' : 'false');
  });

  settingsBtn.addEventListener('click', (e) => {
    e.stopPropagation();
    closePicker();
    const opening = settingsPopover.classList.contains('is-hidden');
    settingsPopover.classList.toggle('is-hidden', !opening);
    settingsBtn.classList.toggle('is-open', opening);
  });

  document.addEventListener('click', (e) => {
    const target = e.target as Node;
    if (!pickerAnchor.contains(target)) closePicker();
    if (!settingsWrap.contains(target)) closeSettings();
  });

  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      closePicker();
      closeSettings();
    }
  });

  let activeInstId = INSTRUMENTS[0].id;

  const drawSidebarLabel = (canvas: HTMLCanvasElement, meta: InstrumentMeta, isCurrent: boolean) => {
    const layout = themeManager.getActiveLayout();
    const theme = themeManager.getColorTheme(meta.id);
    const dpr = Math.max(3, Math.ceil(window.devicePixelRatio || 2));
    const w = 92;
    const h = 15;
    canvas.width = Math.round(w * dpr);
    canvas.height = Math.round(h * dpr);
    canvas.style.width = `${w}px`;
    canvas.style.height = `${h}px`;
    const g = canvas.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, w, h);
    const shortName = meta.parodyName
      .replace(/^Vintage\s+/i, '')
      .replace(/^6-Op FM\s+/i, '')
      .replace(/^Dual-SK\s+/i, '')
      .replace(/^Analog Poly\s+/i, '')
      .replace(/\s+Model D$/i, '')
      .replace(/\s+LM-V$/i, '');
    drawBakedSilkText(g, shortName, 1, 2, 6.3, isCurrent ? theme.accent : theme.text, 'left', layout.typography, w - 2);
  };

  const renderActiveStage = (meta: InstrumentMeta) => {
    stage.innerHTML = '';
    stage.appendChild(renderInstrumentPanel(meta, () => renderActiveStage(meta)));
  };

  const PILL_SHORT_NAMES: Record<string, string> = {
    modelv: 'Ladder',
    mvs20: 'MS-XX',
    shlol: 'SH-LOL',
    vuno106: 'VU106',
    profit5: 'P-5',
    xd7: 'XD7',
    ovxa: 'V-Xa',
    d808: '8008',
    d909: '9009',
    carp2600: 'CARP 26',
    vp8000: 'JP-8K',
    leandrum: 'LeanDrum',
    xpanda: 'XPAND',
    vdsv: 'HEX-V',
  };

  const renderPlayingPills = () => {
    playingPillsBar.innerHTML = '';
    let count = 0;
    for (const inst of INSTRUMENTS) {
      if (!audioEngine.isInstrumentSequencerActive(inst.id)) continue;
      count++;
      const ch = audioEngine.getChannelState(inst.id);
      const pill = el('div', 'playing-pill');
      pill.style.setProperty('--pill-accent', inst.accentColor);
      pill.classList.toggle('is-current', inst.id === activeInstId);
      pill.classList.toggle('is-muted', !ch.outputEnabled);

      const jumpBtn = el('button', 'playing-pill-jump') as HTMLButtonElement;
      jumpBtn.type = 'button';
      jumpBtn.title = inst.parodyName;
      jumpBtn.append(
        el('span', 'playing-pill-dot'),
        el('span', 'playing-pill-name', PILL_SHORT_NAMES[inst.id] ?? inst.parodyName)
      );
      jumpBtn.addEventListener('click', () => {
        selectInstrument(inst);
        setWorkspaceTab('synth');
      });

      const muteBtn = el('button', 'playing-pill-act') as HTMLButtonElement;
      muteBtn.type = 'button';
      muteBtn.appendChild(svgIcon(ch.outputEnabled ? 'speaker' : 'speakerMute', 11));
      muteBtn.addEventListener('click', (e) => {
        e.stopPropagation();
        audioEngine.setChannelOutput(inst.id, !audioEngine.getChannelState(inst.id).outputEnabled);
      });

      const stopBtn = el('button', 'playing-pill-act is-stop') as HTMLButtonElement;
      stopBtn.type = 'button';
      stopBtn.appendChild(svgIcon('stop', 10));
      stopBtn.addEventListener('click', (e) => {
        e.stopPropagation();
        audioEngine.stopInstrumentAudio(inst.id);
        const curMeta = INSTRUMENTS.find((m) => m.id === activeInstId);
        if (curMeta && activeInstId === inst.id) {
          renderActiveStage(curMeta);
        }
      });

      pill.append(jumpBtn, muteBtn, stopBtn);
      playingPillsBar.appendChild(pill);
    }
    playingPillsBar.classList.toggle('is-empty', count === 0);
  };

  const selectInstrument = (meta: InstrumentMeta) => {
    activeInstId = meta.id;
    audioEngine.setActiveInstrument(meta.id);
    fxRack.setActiveInstrument(meta.id);
    themeManager.setActiveInstrument(meta.id);
    (kbdDock as unknown as { __setActiveInstrument?: (id: string) => void }).__setActiveInstrument?.(meta.id);

    pickerToggle.style.setProperty('--tab-accent', meta.accentColor);
    pickerName.textContent = meta.parodyName;

    navTabs.forEach((refs, id) => {
      const isAct = id === meta.id;
      refs.card.classList.toggle('is-active', isAct);
      refs.btn.classList.toggle('is-active', isAct);
      refs.sideRow.classList.toggle('is-active', isAct);
      drawSidebarLabel(refs.sideCanvas, refs.meta, isAct);
    });
    closePicker();
    renderPlayingPills();
    renderBpmTopbar();
    renderActiveStage(meta);
  };

  const syncTabStates = () => {
    navTabs.forEach((refs, id) => {
      const ch = audioEngine.getChannelState(id);
      const playing = audioEngine.isInstrumentSequencerActive(id);
      refs.card.classList.toggle('is-muted', !ch.outputEnabled);
      refs.outBtn.classList.toggle('is-muted', !ch.outputEnabled);
      refs.outBtn.textContent = ch.outputEnabled ? 'ON' : 'M';
      refs.playDot.classList.toggle('is-visible', playing);

      refs.sideRow.classList.toggle('is-muted', !ch.outputEnabled);
      refs.sideMuteBtn.classList.toggle('is-muted', !ch.outputEnabled);
      refs.sideMuteBtn.textContent = ch.outputEnabled ? 'ON' : 'M';
      refs.sideDot.classList.toggle('is-playing', playing);
    });
    renderPlayingPills();
  };

  for (const inst of INSTRUMENTS) {
    // 1. Retractable Top List Card (Slim 1-line: Module Name + Active LED + Mute button — zero description bloat!)
    const card = el('div', 'picker-card is-slim');
    card.style.setProperty('--tab-accent', inst.accentColor);

    const btn = el('button', 'picker-card-btn') as HTMLButtonElement;
    btn.type = 'button';
    const playDot = el('span', 'picker-play-dot');
    btn.append(playDot, el('span', 'picker-card-name', inst.parodyName));
    btn.addEventListener('click', () => {
      selectInstrument(inst);
      if (activeWorkspaceTab !== 'fx') {
        setWorkspaceTab('synth');
      }
    });

    const outBtn = el('button', 'picker-card-mute', 'ON') as HTMLButtonElement;
    outBtn.type = 'button';
    outBtn.title = `Wycisz / włącz ${inst.parodyName}`;
    outBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      const cur = audioEngine.getChannelState(inst.id).outputEnabled;
      audioEngine.setChannelOutput(inst.id, !cur);
    });

    card.append(btn, outBtn);
    if (inst.category === 'synth') synthGrid.appendChild(card);
    else drumGrid.appendChild(card);

    // 2. Fixed-Size Side Panel Row (Module Name + Active LED + Mute button)
    const sideRow = el('div', 'sidebar-inst-row');
    sideRow.style.setProperty('--tab-accent', inst.accentColor);

    const sideMainBtn = el('button', 'sidebar-inst-btn') as HTMLButtonElement;
    sideMainBtn.type = 'button';
    const sideDot = el('span', 'sidebar-inst-dot');
    const sideCanvas = document.createElement('canvas');
    sideCanvas.className = 'sidebar-inst-canvas';
    sideMainBtn.append(sideDot, sideCanvas);
    sideMainBtn.addEventListener('click', () => {
      selectInstrument(inst);
      if (activeWorkspaceTab !== 'fx') {
        setWorkspaceTab('synth');
      }
    });

    const sideMuteBtn = el('button', 'sidebar-inst-mute', 'ON') as HTMLButtonElement;
    sideMuteBtn.type = 'button';
    sideMuteBtn.title = `Wycisz / włącz ${inst.parodyName}`;
    sideMuteBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      const cur = audioEngine.getChannelState(inst.id).outputEnabled;
      audioEngine.setChannelOutput(inst.id, !cur);
    });

    sideRow.append(sideMainBtn, sideMuteBtn);
    sidebarList.appendChild(sideRow);

    navTabs.set(inst.id, {
      card,
      btn,
      outBtn,
      playDot,
      sideRow,
      sideCanvas,
      sideMuteBtn,
      sideDot,
      meta: inst,
    });
  }

  // =========================================================================
  // LOCKED 1:1 ASPECT RATIO SCALER (Fixed 1120x610 Canvas — Zero Panel Shifting!)
  // =========================================================================
  const fitViewport = () => {
    const mode = themeManager.getZoomMode();
    let scale = 1;

    if (mode !== 'auto') {
      scale = Number(mode) / 100;
    } else {
      const availW = Math.max(320, window.innerWidth - 8);
      const availH = Math.max(240, window.innerHeight - 8);
      scale = Math.min(availW / LOCKED_DESIGN_WIDTH, availH / LOCKED_DESIGN_HEIGHT);
      scale = Math.max(0.5, Math.min(1.35, scale));
    }

    scaleBox.style.width = `${Math.round(LOCKED_DESIGN_WIDTH * scale)}px`;
    scaleBox.style.height = `${Math.round(LOCKED_DESIGN_HEIGHT * scale)}px`;
    shell.style.width = `${LOCKED_DESIGN_WIDTH}px`;
    shell.style.height = `${LOCKED_DESIGN_HEIGHT}px`;
    shell.style.transformOrigin = 'top left';
    shell.style.transform = `scale(${scale.toFixed(4)})`;
  };

  window.addEventListener('resize', fitViewport);

  // Sync Layout Theme (A / B / C) & Selector Placement (Top Retractable vs Side Panel)
  const syncThemeAndSelectorUi = () => {
    const layout = themeManager.getActiveLayout();
    const selMode: InstrumentSelectorMode = themeManager.getSelectorMode();

    // Never show two instrument selectors at once!
    pickerAnchor.classList.toggle('is-hidden', selMode !== 'top-retractable');
    leftSidebar.classList.toggle('is-hidden', selMode !== 'side-panel');

    const code = layout.code || (layout.id.includes('dualdeck') ? 'B' : 'A');
    activeThemeBadge.textContent = `MOTYW ${code}`;

    layoutBtns.forEach((b, id) => {
      b.classList.toggle('is-active', id === layout.id);
    });
    zoomBtns.forEach((b, id) => {
      b.classList.toggle('is-active', id === themeManager.getZoomMode());
    });
    syncFontModeBtns();
    syncSelectorModeBtns();
    renderPackChips();

    drawLogo();
    navTabs.forEach((refs, id) => {
      drawSidebarLabel(refs.sideCanvas, refs.meta, id === activeInstId);
    });
    const curMeta = INSTRUMENTS.find((i) => i.id === activeInstId);
    if (curMeta) {
      renderActiveStage(curMeta);
    }
    fitViewport();
  };

  let lastLayoutId = themeManager.getActiveLayout().id;
  let lastSelMode = themeManager.getSelectorMode();
  let lastFontMode = themeManager.getFontMode();
  let lastPackId = themeManager.getActiveUserPack()?.id ?? null;
  let lastCanvasFont = themeManager.getCanvasFontFamily(false);
  themeManager.onChange(() => {
    drawLogo();
    renderPackChips();
    fitViewport();
    const curLayoutId = themeManager.getActiveLayout().id;
    const curSelMode = themeManager.getSelectorMode();
    const curFontMode = themeManager.getFontMode();
    const curPackId = themeManager.getActiveUserPack()?.id ?? null;
    const curCanvasFont = themeManager.getCanvasFontFamily(false);
    if (
      curLayoutId !== lastLayoutId ||
      curSelMode !== lastSelMode ||
      curFontMode !== lastFontMode ||
      curPackId !== lastPackId ||
      curCanvasFont !== lastCanvasFont
    ) {
      lastLayoutId = curLayoutId;
      lastSelMode = curSelMode;
      lastFontMode = curFontMode;
      lastPackId = curPackId;
      lastCanvasFont = curCanvasFont;
      syncThemeAndSelectorUi();
    }
  });

  audioEngine.onChannelsChange(syncTabStates);
  syncTabStates();

  audioEngine.restoreSessionSnapshot();
  const initialMeta = INSTRUMENTS.find((i) => i.id === audioEngine.getActiveInstrument()) ?? INSTRUMENTS[0];
  selectInstrument(initialMeta);
  setWorkspaceTab('synth');
  syncThemeAndSelectorUi();
  syncEnvUi();
  syncTabStates();
  renderBpmTopbar();

  if (typeof document !== 'undefined' && document.fonts && document.fonts.ready) {
    void document.fonts.ready.then(() => {
      if (!shell.isConnected) return;
      drawLogo();
      syncThemeAndSelectorUi();
      const curMeta = INSTRUMENTS.find((i) => i.id === activeInstId);
      if (curMeta && activeWorkspaceTab === 'synth') {
        renderActiveStage(curMeta);
      }
    });
  }

  audioEngine.onStudioStateImport((nextActiveId) => {
    const target = INSTRUMENTS.find((i) => i.id === nextActiveId)
      ?? INSTRUMENTS.find((i) => i.id === activeInstId)
      ?? INSTRUMENTS[0];
    if (target.id !== activeInstId) {
      selectInstrument(target);
    } else {
      renderActiveStage(target);
    }
    syncEnvUi();
    syncTabStates();
    renderBpmTopbar();
  });

  (window as unknown as { __VIBEVOLT_APP__?: unknown }).__VIBEVOLT_APP__ = {
    audioEngine,
    exportParamMapForVst,
    themeManager,
  };
}

bootApp();
