import { audioEngine } from '../audio/engine.ts';
import { formatSyncedDelay, formatSyncedRate } from '../dsp/common/bpmSync.ts';
import type { InstrumentMeta } from '../state/instruments.ts';
import {
  deleteUserPresetFile,
  downloadPresetFile,
  getAllPresetEntries,
  getNativeHost,
  getPresetsDirectoryLabel,
  parseVoltPresetFile,
  saveUserPresetFile,
  toVoltPresetFile,
  type PresetPickerEntry,
} from '../state/presetFiles.ts';
import type { PresetCategory } from '../state/presets.ts';
import { getParamDef } from '../state/paramRegistry.ts';
import type { ModSourceId } from '../state/studioState.ts';
import { themeManager } from '../state/themeRegistry.ts';
import {
  drawBakedSilkText,
  drawRichTitleText,
  getKnobDimensions,
  renderBakedControlLabelCanvas,
  renderBakedFaderCanvas,
  renderBakedKnobCanvas,
  renderBakedSelectorBtnCanvas,
  type BakedModVisualRange,
} from './bakedRenderer.ts';
import { setBtnIconLabel, svgIcon } from './icons.ts';
import { multiSelectManager } from './multiSelect.ts';

export type KnobStyle =
  | 'Ladder'
  | 'acidBass303'
  | 'mvs20'
  | 'Profit'
  | 'Analog Poly'
  | 'carp2600'
  | 'd808'
  | 'd909'
  | 'LeanDrum'
  | 'vp8000'
  | 'fx';

export interface KnobConfig {
  id?: string; // instrument id (omit if custom onChange)
  param?: string;
  modTargetId?: string;
  label: string;
  min?: number;
  max?: number;
  step?: number;
  curve?: number; // exponent > 1 gives ultra-fine low-end resolution (e.g. 0%..3%)
  defaultValue?: number;
  value?: number;
  style?: KnobStyle;
  accent?: string; // color ring/pointer accent e.g. orange/yellow/white
  size?: 'sm' | 'md' | 'lg';
  bipolar?: boolean;
  format?: (val: number) => string;
  onChange?: (val: number) => void;
  refreshParams?: readonly string[];
  tooltip?: string;
}

export function el<K extends keyof HTMLElementTagNameMap>(
  tag: K,
  className?: string,
  text?: string
): HTMLElementTagNameMap[K] {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function formatNormalizedPercent(pct: number): string {
  const rounded = Math.round(pct);
  if (pct > 0 && pct < 10) {
    const s = pct.toFixed(1).replace(/\.0$/, '');
    return `${s}%`;
  }
  return `${rounded}%`;
}

export function isRandomizeLpm(e: MouseEvent | PointerEvent): boolean {
  return (
    e.button === 1 ||
    (e.button === 0 && e.shiftKey && (e.ctrlKey || e.metaKey || e.altKey))
  );
}

export function isMultiSelectClick(e: MouseEvent | PointerEvent): boolean {
  if (e.button !== 0) return false;
  if (multiSelectManager.isMultiMode() && !e.altKey) return true;
  return (e.ctrlKey || e.metaKey) && !e.shiftKey && !e.altKey;
}

export function syncRangeTrackVisual(slider: HTMLInputElement, accent?: string): void {
  const min = Number(slider.min || 0);
  const max = Number(slider.max || 1);
  const val = Number(slider.value || 0);
  const pct = Math.max(0, Math.min(100, ((val - min) / (max - min || 1)) * 100));
  slider.style.setProperty('--slider-pct', `${pct.toFixed(1)}%`);
  if (accent) slider.style.setProperty('--slider-accent', accent);
}

export function openPopupDecimalEditor(
  hostEl: HTMLElement,
  opts: {
    min: number;
    max: number;
    step: number;
    isPercentMode: boolean;
    percentScale?: number;
    modTargetId?: string;
    label?: string;
    getCurrent: () => number;
    onCommit: (next: number) => void;
    onRandomize?: () => number;
  }
): void {
  const existing = document.querySelector('.hw-ctrl-popup');
  if (existing) existing.remove();

  const cur = opts.getCurrent();
  const span = opts.max - opts.min || 1;
  const pctScale = opts.percentScale;
  const formatForInput = (val: number): string =>
    pctScale
      ? (val * pctScale).toFixed(2).replace(/\.?0+$/, '')
      : opts.isPercentMode
      ? (((val - opts.min) / span) * 100).toFixed(2).replace(/\.?0+$/, '')
      : String(Number(val.toFixed(4)));

  const pop = el('div', 'hw-ctrl-popup');
  const topRow = el('div', 'hw-popup-input-row');

  const input = document.createElement('input');
  input.type = 'text';
  input.className = 'hw-knob-input is-popup-inp';
  input.value = formatForInput(cur);
  input.setAttribute('aria-label', 'Wpisz dokładną wartość');

  const rndBtn = el('button', 'hw-popup-rnd-btn', 'LOSUJ') as HTMLButtonElement;
  rndBtn.type = 'button';
  rndBtn.title = 'Wylosuj wartość tego parametru';
  rndBtn.addEventListener('click', () => {
    let nextVal: number;
    if (opts.onRandomize) {
      nextVal = opts.onRandomize();
    } else if (opts.step > 0) {
      const steps = Math.max(1, Math.floor(span / opts.step));
      nextVal = opts.min + Math.floor(Math.random() * (steps + 1)) * opts.step;
      opts.onCommit(nextVal);
    } else {
      nextVal = opts.min + Math.random() * span;
      opts.onCommit(nextVal);
    }
    input.value = formatForInput(opts.getCurrent());
  });

  const okBtn = el('button', 'hw-popup-ok-btn', 'OK') as HTMLButtonElement;
  okBtn.type = 'button';
  topRow.append(input, rndBtn, okBtn);
  pop.appendChild(topRow);

  const def = opts.modTargetId ? getParamDef(opts.modTargetId) : undefined;
  const isModulatable = !!def && (def.kind === 'float' || def.kind === 'int');

  if (def) {
    const dawBadge = el('div', 'hw-popup-daw-id', `DAW: ${def.canonicalId} · VST #${def.vstId & 0xffff}`);
    pop.appendChild(dawBadge);
  }

  const routesBox = el('div', 'hw-popup-routes');

  if (isModulatable && opts.modTargetId) {
    const modTarget = opts.modTargetId;
    const modBar = el('div', 'hw-popup-mod-bar');

    const btnMw = el('button', 'hw-popup-mod-btn is-mw', '+ MW') as HTMLButtonElement;
    btnMw.type = 'button';
    btnMw.title = 'Dodaj modulację Mod Wheel (CC1)';
    btnMw.addEventListener('click', () => {
      audioEngine.addModRoute('modWheel', modTarget, 0, 1, 0.5, false);
      refreshRoutesList();
    });

    const btnVel = el('button', 'hw-popup-mod-btn is-vel', '+ VEL') as HTMLButtonElement;
    btnVel.type = 'button';
    btnVel.title = 'Dodaj modulację Velocity (dynamika gry)';
    btnVel.addEventListener('click', () => {
      audioEngine.addModRoute('velocity', modTarget, 0, 1, 0.5, false);
      refreshRoutesList();
    });

    const btnMac = el('button', 'hw-popup-mod-btn is-mac', '+ MAKRO') as HTMLButtonElement;
    btnMac.type = 'button';
    btnMac.title = 'Dodaj modulację do aktywnego Makra';
    btnMac.addEventListener('click', () => {
      let mac = audioEngine.macros.find((m) => m.visible);
      if (!mac) mac = audioEngine.createMacroSlot() ?? audioEngine.macros[0];
      if (mac) {
        const src: ModSourceId = `macro${mac.id}` as ModSourceId;
        audioEngine.addModRoute(src, modTarget, 0, 1, 0.5, false);
        refreshRoutesList();
      }
    });

    const btnOpenDrawer = el('button', 'hw-popup-mod-btn is-drawer') as HTMLButtonElement;
    btnOpenDrawer.type = 'button';
    setBtnIconLabel(btnOpenDrawer, 'macro', 'MATRIX', 11);
    btnOpenDrawer.title = 'Otwórz panel Makr, Velocity i ModWheel';
    btnOpenDrawer.addEventListener('click', () => {
      window.dispatchEvent(new CustomEvent('vibevolt-open-macros'));
      closePopup(false);
    });

    modBar.append(btnMw, btnVel, btnMac, btnOpenDrawer);
    pop.appendChild(modBar);
    pop.appendChild(routesBox);

    var refreshRoutesList = () => {
      routesBox.innerHTML = '';
      const rts = audioEngine.getRoutesForTarget(modTarget);
      for (const rt of rts) {
        const item = el('div', 'hw-popup-route-item');
        const srcTag =
          rt.source === 'modWheel' ? 'MW' : rt.source === 'velocity' ? 'VEL' : `M${rt.source.slice(5)}`;
        const srcCls =
          rt.source === 'modWheel' ? 'is-mw' : rt.source === 'velocity' ? 'is-vel' : 'is-mac';
        const tagEl = el('span', `hw-popup-route-src ${srcCls}`, srcTag);
        const depthSlider = document.createElement('input');
        depthSlider.type = 'range';
        depthSlider.className = 'hw-popup-depth-slider';
        depthSlider.min = '-1';
        depthSlider.max = '1';
        depthSlider.step = '0.02';
        depthSlider.value = String(rt.depth);
        syncRangeTrackVisual(depthSlider, '#fbbf24');
        const depTxt = el('span', 'hw-popup-route-dep', `${rt.depth >= 0 ? '+' : ''}${Math.round(rt.depth * 100)}%`);
        depthSlider.addEventListener('input', () => {
          const d = Number(depthSlider.value);
          depTxt.textContent = `${d >= 0 ? '+' : ''}${Math.round(d * 100)}%`;
          syncRangeTrackVisual(depthSlider, '#fbbf24');
          audioEngine.updateModRoute(rt.id, { depth: d });
        });
        const del = el('button', 'hw-popup-route-del') as HTMLButtonElement;
        del.type = 'button';
        del.appendChild(svgIcon('close', 10));
        del.addEventListener('click', () => {
          audioEngine.removeModRoute(rt.id);
          refreshRoutesList();
        });
        item.append(tagEl, depthSlider, depTxt, del);
        routesBox.appendChild(item);
      }
    };
    refreshRoutesList();
  }

  document.body.appendChild(pop);

  // Position safely inside window bounds
  const anchorRect = hostEl.getBoundingClientRect();
  const popRect = pop.getBoundingClientRect();
  const popW = Math.max(190, popRect.width || 220);
  const popH = Math.max(46, popRect.height || 90);
  const left = Math.max(8, Math.min(window.innerWidth - popW - 8, anchorRect.left + anchorRect.width / 2 - popW / 2));
  const preferTop = anchorRect.bottom + popH + 10 > window.innerHeight ? anchorRect.top - popH - 6 : anchorRect.bottom + 6;
  const top = Math.max(8, Math.min(window.innerHeight - popH - 8, preferTop));
  pop.style.left = `${Math.round(left)}px`;
  pop.style.top = `${Math.round(top)}px`;

  let finished = false;
  const onDocDown = (ev: PointerEvent) => {
    if (!pop.contains(ev.target as Node)) {
      closePopup(true);
    }
  };
  const closePopup = (apply: boolean) => {
    if (finished) return;
    finished = true;
    window.removeEventListener('pointerdown', onDocDown, true);
    const rawText = input.value;
    if (pop.parentNode) pop.parentNode.removeChild(pop);
    if (apply) {
      const raw = rawText.trim().replace(',', '.');
      const hasPct = raw.endsWith('%');
      const num = Number.parseFloat(hasPct ? raw.slice(0, -1) : raw);
      if (Number.isFinite(num)) {
        let targetVal: number;
        if (pctScale) {
          targetVal =
            hasPct || !(num >= opts.min && num <= opts.max && (raw.includes('.') && Math.abs(num) <= opts.max && !hasPct))
              ? num / pctScale
              : num;
        } else if (hasPct || (opts.isPercentMode && !(num >= opts.min && num <= opts.max && opts.max <= 1 && raw.startsWith('0.')))) {
          targetVal = opts.min + (num / 100) * span;
        } else {
          targetVal = num;
        }
        opts.onCommit(targetVal);
      }
    }
  };

  okBtn.addEventListener('click', () => closePopup(true));
  input.addEventListener('keydown', (ke) => {
    if (ke.key === 'Enter') {
      ke.preventDefault();
      closePopup(true);
    } else if (ke.key === 'Escape') {
      ke.preventDefault();
      closePopup(false);
    }
    ke.stopPropagation();
  });

  setTimeout(() => {
    if (!finished) window.addEventListener('pointerdown', onDocDown, true);
  }, 10);
  input.focus();
  input.select();
}

export function createKnob(cfg: KnobConfig): HTMLElement {
  const min = cfg.min ?? 0;
  const max = cfg.max ?? 1;
  const step = cfg.step ?? 0;
  const curve = cfg.curve ?? 1;
  const size = cfg.size ?? 'md';
  const defaultVal = cfg.defaultValue ?? (cfg.bipolar ? (min + max) / 2 : min);
  let current =
    cfg.value !== undefined
      ? cfg.value
      : cfg.id && cfg.param
      ? Number(audioEngine.getParam(cfg.id, cfg.param, defaultVal))
      : defaultVal;

  const span = max - min || 1;
  const valToUiNorm = (v: number): number => {
    const raw = Math.max(0, Math.min(1, (v - min) / span));
    return curve !== 1 ? Math.pow(raw, 1 / curve) : raw;
  };
  const uiNormToVal = (uiN: number): number => {
    const clamped = Math.max(0, Math.min(1, uiN));
    const raw = curve !== 1 ? Math.pow(clamped, curve) : clamped;
    return min + raw * span;
  };

  const wrap = el('div', `hw-knob-wrap is-baked size-${size} style-${cfg.style ?? 'Ladder'}`);
  const baseHelp = `${cfg.label} (Przeciągnij · Shift = precyzyjnie · Środkowy klik / PPM = wpisz, losuj, moduluj · Ctrl+Klik = zaznacz MULTI)`;
  wrap.title = cfg.tooltip ? `${cfg.tooltip}\n${baseHelp}` : baseHelp;

  const canvas = document.createElement('canvas');
  canvas.className = 'hw-knob-canvas';
  canvas.tabIndex = 0;
  canvas.setAttribute('role', 'slider');
  canvas.setAttribute('aria-label', cfg.label);
  canvas.setAttribute('aria-valuemin', String(min));
  canvas.setAttribute('aria-valuemax', String(max));

  const isPercentMode = !cfg.format && step < 1 && span < 10 && !cfg.bipolar;

  const formatVal = (v: number): string => {
    if (cfg.format) return cfg.format(v);
    if (step >= 1) return String(Math.round(v));
    if (span >= 10) return v.toFixed(1);
    if (cfg.bipolar) return `${v >= 0 ? '+' : ''}${v.toFixed(2)}`;
    return formatNormalizedPercent(((v - min) / span) * 100);
  };

  let dragging = false;
  const resolvedModId = cfg.modTargetId ?? (cfg.id && cfg.param ? `${cfg.id}.${cfg.param}` : undefined);
  const multiKey = resolvedModId ?? `knob:${cfg.label}:${Math.random().toString(36).slice(2, 6)}`;

  const buildModRange = (): BakedModVisualRange | undefined => {
    if (!resolvedModId) return undefined;
    const info = audioEngine.getModVisualInfo(resolvedModId, current, min, max);
    if (!info) return undefined;
    return {
      baseUiNorm: valToUiNorm(current),
      winUiLo: valToUiNorm(info.winLo),
      winUiHi: valToUiNorm(info.winHi),
      sweepUiLo: valToUiNorm(info.sweepLo),
      sweepUiHi: valToUiNorm(info.sweepHi),
    };
  };

  const render = () => {
    const info = resolvedModId ? audioEngine.getModVisualInfo(resolvedModId, current, min, max) : null;
    const displayVal = !dragging && info ? info.effectiveVal : current;
    const uiNorm = valToUiNorm(displayVal);
    const valTxt = formatVal(displayVal);
    renderBakedKnobCanvas(canvas, {
      uiNorm,
      bipolar: Boolean(cfg.bipolar),
      label: cfg.label,
      valueText: valTxt,
      size,
      instrumentId: cfg.id,
      accentOverride: cfg.accent,
      isActive: dragging,
      mod: buildModRange(),
    });
    canvas.setAttribute('aria-valuenow', String(displayVal));
    canvas.setAttribute('aria-valuetext', valTxt);
    if (cfg.param) canvas.dataset.param = cfg.param;
  };

  const commit = (next: number, notifyTouch = true) => {
    let clamped = Math.max(min, Math.min(max, next));
    if (step > 0) {
      clamped = Math.round((clamped - min) / step) * step + min;
      clamped = Math.max(min, Math.min(max, Number(clamped.toFixed(6))));
    } else {
      clamped = Number(clamped.toFixed(6));
    }
    current = clamped;
    render();
    if (notifyTouch) {
      themeManager.notifyParamTouched(cfg.label, formatVal(current), cfg.id);
    }
    if (cfg.onChange) {
      cfg.onChange(current);
    } else if (cfg.id && cfg.param) {
      audioEngine.setParam(cfg.id, cfg.param, current);
    }
  };

  let startY = 0;
  let startUiNorm = valToUiNorm(current);

  const randomizeValue = (): number => {
    if (step > 0) {
      const steps = Math.max(1, Math.floor(span / step));
      commit(min + Math.floor(Math.random() * (steps + 1)) * step, true);
    } else {
      commit(uiNormToVal(Math.random()), true);
    }
    return current;
  };

  const openEditor = () => {
    openPopupDecimalEditor(wrap, {
      min,
      max,
      step,
      isPercentMode,
      modTargetId: resolvedModId,
      label: cfg.label,
      getCurrent: () => current,
      onCommit: (next) => commit(next, true),
      onRandomize: randomizeValue,
    });
  };

  canvas.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    if (e.ctrlKey && !e.shiftKey && !e.altKey) return;
    openEditor();
  });

  canvas.addEventListener('pointerdown', (e) => {
    if (e.button === 2) return;
    if (isRandomizeLpm(e)) {
      e.preventDefault();
      randomizeValue();
      return;
    }
    if (isMultiSelectClick(e)) {
      e.preventDefault();
      multiSelectManager.toggleSelected(multiKey);
      return;
    }
    if (e.button !== 0) return;
    const rect = canvas.getBoundingClientRect();
    const localY = e.clientY - rect.top;
    const dims = getKnobDimensions(size);
    // Clicking the bottom value pill / label zone with Alt or clicking the bottom 14px opens direct numeric entry
    if (e.altKey || localY > dims.h - 13) {
      e.preventDefault();
      openEditor();
      return;
    }
    e.preventDefault();
    dragging = true;
    startY = e.clientY;
    startUiNorm = valToUiNorm(current);
    canvas.setPointerCapture(e.pointerId);
    wrap.classList.add('is-active');
    themeManager.notifyParamTouched(cfg.label, formatVal(current), cfg.id);
    render();
  });

  canvas.addEventListener('pointermove', (e) => {
    if (!dragging) return;
    const dy = startY - e.clientY;
    const sensitivity = e.shiftKey ? 700 : 135;
    commit(uiNormToVal(startUiNorm + dy / sensitivity), true);
  });

  const stopDrag = (e: PointerEvent) => {
    if (!dragging) return;
    dragging = false;
    wrap.classList.remove('is-active');
    if (canvas.hasPointerCapture(e.pointerId)) {
      canvas.releasePointerCapture(e.pointerId);
    }
    render();
  };

  canvas.addEventListener('pointerup', stopDrag);
  canvas.addEventListener('pointercancel', stopDrag);
  canvas.addEventListener('dblclick', (e) => {
    if (isMultiSelectClick(e)) return;
    commit(defaultVal, true);
  });

  canvas.addEventListener(
    'wheel',
    (e) => {
      e.preventDefault();
      if (step > 0) {
        commit(current + (e.deltaY < 0 ? step : -step), true);
      } else {
        const uiDelta = e.shiftKey ? 0.005 : 0.025;
        commit(uiNormToVal(valToUiNorm(current) + (e.deltaY < 0 ? uiDelta : -uiDelta)), true);
      }
    },
    { passive: false }
  );

  canvas.addEventListener('keydown', (e) => {
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') {
      e.preventDefault();
      if (step > 0) commit(current + step, true);
      else commit(uiNormToVal(valToUiNorm(current) + (e.shiftKey ? 0.005 : 0.03)), true);
    } else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') {
      e.preventDefault();
      if (step > 0) commit(current - step, true);
      else commit(uiNormToVal(valToUiNorm(current) - (e.shiftKey ? 0.005 : 0.03)), true);
    } else if (e.key === 'Enter' || /^[0-9\-]$/.test(e.key)) {
      e.preventDefault();
      openEditor();
    }
  });

  const unsubTheme = themeManager.onChange(() => {
    if (!wrap.isConnected) {
      unsubTheme();
      return;
    }
    render();
  });

  if (cfg.id && (cfg.param || (cfg.refreshParams && cfg.refreshParams.length > 0))) {
    const unsubParam = audioEngine.onParamChange((id, key, val) => {
      if (!wrap.isConnected) {
        unsubParam();
        return;
      }
      if (id === cfg.id && key === cfg.param && !dragging) {
        const num = Number(val);
        if (Number.isFinite(num) && Math.abs(num - current) > 1e-6) {
          current = Math.max(min, Math.min(max, num));
          render();
        }
      } else if (id === cfg.id && cfg.refreshParams?.includes(key)) {
        render();
      }
    });
  }

  if (resolvedModId) {
    const updateModBadge = () => {
      const rts = audioEngine.getActiveRoutesForTarget(resolvedModId);
      wrap.classList.toggle('is-modulated', rts.length > 0);
      if (rts.length > 0) {
        const eff = audioEngine.getEffectiveModValue(resolvedModId, current);
        wrap.title = `${cfg.label} · MOD=${formatVal(eff)} (Środkowy klik = losuj · Ctrl+Klik = zaznacz MULTI · PPM = edycja/modulacja)`;
      } else {
        wrap.title = `${cfg.label} (Przeciągnij · Środkowy klik = losuj · Ctrl+Klik = zaznacz MULTI · 2×klik = reset · PPM = wpisz/losuj/moduluj)`;
      }
    };
    const unsubMod = audioEngine.onModChange(() => {
      if (!wrap.isConnected) {
        unsubMod();
        return;
      }
      updateModBadge();
      render();
    });
    updateModBadge();
  }

  multiSelectManager.register({
    key: multiKey,
    label: cfg.label,
    modTargetId: resolvedModId,
    element: wrap,
    randomize: randomizeValue,
  });

  render();
  wrap.appendChild(canvas);
  return wrap;
}

export interface BpmDawSyncConfig extends KnobConfig {
  id: string;
  compact?: boolean;
}

export function createBpmControlWithDawSync(cfg: BpmDawSyncConfig): HTMLElement {
  const group = el('div', `bpm-daw-group${cfg.compact ? ' is-compact' : ''}`);
  const userOnChange = cfg.onChange;

  const knob = createKnob({
    ...cfg,
    param: 'bpm',
    onChange: (v) => {
      if (audioEngine.isInstrumentDawSync(cfg.id)) {
        audioEngine.setInstrumentDawSync(cfg.id, false);
      }
      if (userOnChange) {
        userOnChange(v);
      } else {
        audioEngine.setParam(cfg.id, 'bpm', v);
      }
    },
  });

  const syncBtn = el('button', 'bpm-daw-btn') as HTMLButtonElement;
  syncBtn.type = 'button';
  syncBtn.title = 'DAW SYNC — synchronizuj tempo tego instrumentu z zegarem DAW / Master BPM';
  const led = el('span', 'bpm-daw-led');
  const txt = el('span', 'bpm-daw-txt', 'DAW SYNC');
  syncBtn.append(led, txt);

  const renderSyncBtn = () => {
    const on = audioEngine.isInstrumentDawSync(cfg.id);
    syncBtn.classList.toggle('is-on', on);
    knob.classList.toggle('is-daw-synced', on);
    syncBtn.setAttribute('aria-pressed', String(on));
  };

  syncBtn.addEventListener('click', () => {
    const next = !audioEngine.isInstrumentDawSync(cfg.id);
    audioEngine.setInstrumentDawSync(cfg.id, next);
    renderSyncBtn();
    themeManager.notifyParamTouched(
      'DAW SYNC',
      next ? `${Math.round(audioEngine.getHostTransport().bpm)} BPM` : 'MANUAL',
      cfg.id
    );
  });

  const unsubParam = audioEngine.onParamChange((id, key) => {
    if (!group.isConnected) {
      unsubParam();
      return;
    }
    if (id === cfg.id && key === 'dawSync') {
      renderSyncBtn();
    }
  });
  const unsubTransport = audioEngine.onHostTransportChange(() => {
    if (!group.isConnected) {
      unsubTransport();
      return;
    }
    renderSyncBtn();
  });

  renderSyncBtn();
  group.append(knob, syncBtn);
  return group;
}

function readScopedParam(
  id: string | undefined,
  key: string,
  fallback: number | string | boolean
): number | string | boolean {
  if (!id) return fallback;
  if (id === 'fx.global') return audioEngine.fxState[key] ?? fallback;
  if (id.startsWith('fx.')) return audioEngine.getChannelFxState(id.slice(3))[key] ?? fallback;
  return audioEngine.getParam(id, key, fallback);
}

export interface BpmSyncToggleConfig {
  id?: string;
  param: string;
  label?: string;
  compact?: boolean;
  value?: boolean;
  defaultValue?: boolean;
  onChange?: (next: boolean) => void;
}

export function createBpmSyncToggle(cfg: BpmSyncToggleConfig): HTMLButtonElement {
  const btn = el('button', `ctrl-sync-btn${cfg.compact ? ' is-xs' : ''}`) as HTMLButtonElement;
  btn.type = 'button';
  btn.title = 'SYNC — synchronizuj tempo / cykl z BPM projektu (podziały rytmiczne)';
  const led = el('span', 'ctrl-sync-led');
  const txt = el('span', 'ctrl-sync-txt', cfg.label ?? 'SYNC');
  btn.append(led, txt);

  let localState = Boolean(
    cfg.value !== undefined
      ? cfg.value
      : readScopedParam(cfg.id, cfg.param, cfg.defaultValue ?? false)
  );

  const readState = (): boolean => {
    if (cfg.id) {
      return Boolean(readScopedParam(cfg.id, cfg.param, cfg.defaultValue ?? localState));
    }
    return localState;
  };

  const render = () => {
    const on = readState();
    btn.classList.toggle('is-on', on);
    btn.setAttribute('aria-pressed', String(on));
  };

  btn.addEventListener('click', () => {
    const next = !readState();
    localState = next;
    if (cfg.onChange) {
      cfg.onChange(next);
    } else if (cfg.id) {
      audioEngine.setParam(cfg.id, cfg.param, next);
    }
    render();
    themeManager.notifyParamTouched('BPM SYNC', next ? 'ON' : 'FREE', cfg.id);
  });

  if (cfg.id) {
    const unsub = audioEngine.onParamChange((id, key, val) => {
      if (!btn.isConnected) {
        unsub();
        return;
      }
      if (id === cfg.id && key === cfg.param) {
        localState = Boolean(val);
        render();
      }
    });
  }

  render();
  return btn;
}

export interface SyncedKnobConfig extends KnobConfig {
  syncParam: string;
  syncKind?: 'rate' | 'delay';
  syncValue?: boolean;
  onSyncChange?: (next: boolean) => void;
}

export function createKnobWithSync(cfg: SyncedKnobConfig): HTMLElement {
  const min = cfg.min ?? 0;
  const max = cfg.max ?? 1;
  const span = max - min || 1;
  let syncOn = Boolean(
    cfg.syncValue !== undefined ? cfg.syncValue : readScopedParam(cfg.id, cfg.syncParam, false)
  );
  const isSynced = (): boolean => {
    if (cfg.id) {
      return Boolean(readScopedParam(cfg.id, cfg.syncParam, syncOn));
    }
    return syncOn;
  };
  const userFormat = cfg.format;
  const baseRefresh = cfg.refreshParams ?? [];
  const mergedRefresh = baseRefresh.includes(cfg.syncParam) ? baseRefresh : [...baseRefresh, cfg.syncParam];

  const col = el('div', 'ctrl-sync-col');
  const knob = createKnob({
    ...cfg,
    refreshParams: mergedRefresh,
    format: (v: number) => {
      if (isSynced()) {
        const norm = Math.max(0, Math.min(1, (v - min) / span));
        return cfg.syncKind === 'delay' ? formatSyncedDelay(norm) : formatSyncedRate(norm);
      }
      if (userFormat) return userFormat(v);
      return formatNormalizedPercent(((v - min) / span) * 100);
    },
  });

  const syncBtn = createBpmSyncToggle({
    id: cfg.id,
    param: cfg.syncParam,
    value: syncOn,
    onChange: (next) => {
      syncOn = next;
      knob.classList.toggle('is-bpm-synced', next);
      if (cfg.onSyncChange) {
        cfg.onSyncChange(next);
      } else if (cfg.id) {
        audioEngine.setParam(cfg.id, cfg.syncParam, next);
      }
    },
  });

  if (cfg.id) {
    const unsubSync = audioEngine.onParamChange((id, key, val) => {
      if (!col.isConnected) {
        unsubSync();
        return;
      }
      if (id === cfg.id && key === cfg.syncParam) {
        syncOn = Boolean(val);
        knob.classList.toggle('is-bpm-synced', syncOn);
      }
    });
  }
  knob.classList.toggle('is-bpm-synced', syncOn);
  col.append(knob, syncBtn);
  return col;
}

export interface FaderConfig {
  id?: string;
  param?: string;
  modTargetId?: string;
  label: string;
  min?: number;
  max?: number;
  step?: number;
  curve?: number;
  defaultValue?: number;
  value?: number;
  style?: 'Vuno' | 'shlol' | 'LeanDrum' | 'xd7' | 'carp2600';
  orientation?: 'vertical' | 'horizontal';
  heightPx?: number;
  ledColor?: string;
  format?: (v: number) => string;
  onChange?: (v: number) => void;
  refreshParams?: readonly string[];
}

export interface SyncedFaderConfig extends FaderConfig {
  syncParam: string;
  syncKind?: 'rate' | 'delay';
  syncValue?: boolean;
  onSyncChange?: (next: boolean) => void;
}

export function createFaderWithSync(cfg: SyncedFaderConfig): HTMLElement {
  const min = cfg.min ?? 0;
  const max = cfg.max ?? 1;
  const span = max - min || 1;
  let syncOn = Boolean(
    cfg.syncValue !== undefined ? cfg.syncValue : readScopedParam(cfg.id, cfg.syncParam, false)
  );
  const isSynced = (): boolean => {
    if (cfg.id) {
      return Boolean(readScopedParam(cfg.id, cfg.syncParam, syncOn));
    }
    return syncOn;
  };
  const userFormat = cfg.format;
  const baseRefresh = cfg.refreshParams ?? [];
  const mergedRefresh = baseRefresh.includes(cfg.syncParam) ? baseRefresh : [...baseRefresh, cfg.syncParam];

  const col = el('div', 'ctrl-sync-col');
  const fader = createFader({
    ...cfg,
    refreshParams: mergedRefresh,
    format: (v: number) => {
      if (isSynced()) {
        const norm = Math.max(0, Math.min(1, (v - min) / span));
        return cfg.syncKind === 'delay' ? formatSyncedDelay(norm) : formatSyncedRate(norm);
      }
      if (userFormat) return userFormat(v);
      return formatNormalizedPercent(((v - min) / span) * 100);
    },
  });

  const syncBtn = createBpmSyncToggle({
    id: cfg.id,
    param: cfg.syncParam,
    value: syncOn,
    onChange: (next) => {
      syncOn = next;
      fader.classList.toggle('is-bpm-synced', next);
      if (cfg.onSyncChange) {
        cfg.onSyncChange(next);
      } else if (cfg.id) {
        audioEngine.setParam(cfg.id, cfg.syncParam, next);
      }
    },
  });

  if (cfg.id) {
    const unsubSync = audioEngine.onParamChange((id, key, val) => {
      if (!col.isConnected) {
        unsubSync();
        return;
      }
      if (id === cfg.id && key === cfg.syncParam) {
        syncOn = Boolean(val);
        fader.classList.toggle('is-bpm-synced', syncOn);
      }
    });
  }
  fader.classList.toggle('is-bpm-synced', syncOn);
  col.append(fader, syncBtn);
  return col;
}

export function createFader(cfg: FaderConfig): HTMLElement {
  const min = cfg.min ?? 0;
  const max = cfg.max ?? 1;
  const step = cfg.step ?? 0;
  const curve = cfg.curve ?? 1;
  const defaultVal = cfg.defaultValue ?? min;
  const orient = cfg.orientation ?? 'vertical';
  let current =
    cfg.value !== undefined
      ? cfg.value
      : cfg.id && cfg.param
      ? Number(audioEngine.getParam(cfg.id, cfg.param, defaultVal))
      : defaultVal;

  const span = max - min || 1;
  const valToUiNorm = (v: number): number => {
    const raw = Math.max(0, Math.min(1, (v - min) / span));
    return curve !== 1 ? Math.pow(raw, 1 / curve) : raw;
  };
  const uiNormToVal = (uiN: number): number => {
    const clamped = Math.max(0, Math.min(1, uiN));
    const raw = curve !== 1 ? Math.pow(clamped, curve) : clamped;
    return min + raw * span;
  };

  const wrap = el('div', `hw-fader-wrap is-baked style-${cfg.style ?? 'Vuno'} orient-${orient}`);
  wrap.title = `${cfg.label} (Przeciągnij · Shift = precyzyjnie · Środkowy klik = losuj · Ctrl+Klik = zaznacz MULTI · 2×klik = reset · PPM = wpisz/moduluj)`;

  const canvas = document.createElement('canvas');
  canvas.className = 'hw-fader-canvas';
  canvas.tabIndex = 0;
  canvas.setAttribute('role', 'slider');
  canvas.setAttribute('aria-label', cfg.label);
  canvas.setAttribute('aria-valuemin', String(min));
  canvas.setAttribute('aria-valuemax', String(max));
  const isPercentMode = !cfg.format && step < 1 && span < 10;

  const formatVal = (v: number): string => {
    if (cfg.format) return cfg.format(v);
    if (step >= 1) return String(Math.round(v));
    if (span >= 10) return v.toFixed(1);
    return formatNormalizedPercent(((v - min) / span) * 100);
  };

  let dragging = false;
  const resolvedModId = cfg.modTargetId ?? (cfg.id && cfg.param ? `${cfg.id}.${cfg.param}` : undefined);
  const multiKey = resolvedModId ?? `fader:${cfg.label}:${Math.random().toString(36).slice(2, 6)}`;

  const buildModRange = (): BakedModVisualRange | undefined => {
    if (!resolvedModId) return undefined;
    const info = audioEngine.getModVisualInfo(resolvedModId, current, min, max);
    if (!info) return undefined;
    return {
      baseUiNorm: valToUiNorm(current),
      winUiLo: valToUiNorm(info.winLo),
      winUiHi: valToUiNorm(info.winHi),
      sweepUiLo: valToUiNorm(info.sweepLo),
      sweepUiHi: valToUiNorm(info.sweepHi),
    };
  };

  const render = () => {
    const info = resolvedModId ? audioEngine.getModVisualInfo(resolvedModId, current, min, max) : null;
    const displayVal = !dragging && info ? info.effectiveVal : current;
    const valTxt = formatVal(displayVal);
    renderBakedFaderCanvas(canvas, {
      uiNorm: valToUiNorm(displayVal),
      label: cfg.label,
      valueText: valTxt,
      orientation: orient,
      heightPx: cfg.heightPx,
      instrumentId: cfg.id,
      ledColor: cfg.ledColor,
      isActive: dragging,
      mod: buildModRange(),
    });
    canvas.setAttribute('aria-valuenow', String(displayVal));
    canvas.setAttribute('aria-valuetext', valTxt);
    if (cfg.param) canvas.dataset.param = cfg.param;
  };

  const commit = (next: number, notifyTouch = true) => {
    let clamped = Math.max(min, Math.min(max, next));
    if (step > 0) {
      clamped = Math.round((clamped - min) / step) * step + min;
      clamped = Math.max(min, Math.min(max, Number(clamped.toFixed(6))));
    } else {
      clamped = Number(clamped.toFixed(6));
    }
    current = clamped;
    render();
    if (notifyTouch) {
      themeManager.notifyParamTouched(cfg.label, formatVal(current), cfg.id);
    }
    if (cfg.onChange) {
      cfg.onChange(current);
    } else if (cfg.id && cfg.param) {
      audioEngine.setParam(cfg.id, cfg.param, current);
    }
  };

  const randomizeValue = (): number => {
    if (step > 0) {
      const steps = Math.max(1, Math.floor(span / step));
      commit(min + Math.floor(Math.random() * (steps + 1)) * step, true);
    } else {
      commit(uiNormToVal(Math.random()), true);
    }
    return current;
  };

  const openEditor = () => {
    openPopupDecimalEditor(wrap, {
      min,
      max,
      step,
      isPercentMode,
      modTargetId: resolvedModId,
      label: cfg.label,
      getCurrent: () => current,
      onCommit: (next) => commit(next, true),
      onRandomize: randomizeValue,
    });
  };

  canvas.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    if (e.ctrlKey && !e.shiftKey && !e.altKey) return;
    openEditor();
  });

  let lastPointerPos = 0;
  let dragUiNorm = valToUiNorm(current);

  const updateFromPointer = (e: PointerEvent) => {
    const rect = canvas.getBoundingClientRect();
    if (e.shiftKey) {
      const curPos = orient === 'vertical' ? e.clientY : e.clientX;
      const deltaPx = orient === 'vertical' ? lastPointerPos - curPos : curPos - lastPointerPos;
      lastPointerPos = curPos;
      dragUiNorm = Math.max(0, Math.min(1, dragUiNorm + deltaPx / ((orient === 'vertical' ? rect.height : rect.width) * 4 || 320)));
      commit(uiNormToVal(dragUiNorm), true);
      return;
    }
    if (orient === 'vertical') {
      const trackH = Math.max(24, rect.height - 26);
      const norm = 1 - (e.clientY - (rect.top + 5)) / trackH;
      lastPointerPos = e.clientY;
      dragUiNorm = Math.max(0, Math.min(1, norm));
      commit(uiNormToVal(dragUiNorm), true);
    } else {
      const norm = (e.clientX - (rect.left + 8)) / Math.max(24, rect.width - 16);
      lastPointerPos = e.clientX;
      dragUiNorm = Math.max(0, Math.min(1, norm));
      commit(uiNormToVal(dragUiNorm), true);
    }
  };

  canvas.addEventListener('pointerdown', (e) => {
    if (e.button === 2) return;
    if (isRandomizeLpm(e)) {
      e.preventDefault();
      randomizeValue();
      return;
    }
    if (isMultiSelectClick(e)) {
      e.preventDefault();
      multiSelectManager.toggleSelected(multiKey);
      return;
    }
    if (e.button !== 0) return;
    const rect = canvas.getBoundingClientRect();
    const localY = e.clientY - rect.top;
    const clickReadoutZone = orient === 'vertical' ? localY >= rect.height - 23 : localY >= rect.height - 14;
    if (e.altKey || clickReadoutZone) {
      e.preventDefault();
      openEditor();
      return;
    }
    e.preventDefault();
    dragging = true;
    lastPointerPos = orient === 'vertical' ? e.clientY : e.clientX;
    dragUiNorm = valToUiNorm(current);
    canvas.setPointerCapture(e.pointerId);
    updateFromPointer(e);
  });

  canvas.addEventListener('pointermove', (e) => {
    if (!dragging) return;
    updateFromPointer(e);
  });

  const stop = (e: PointerEvent) => {
    if (!dragging) return;
    dragging = false;
    if (canvas.hasPointerCapture(e.pointerId)) canvas.releasePointerCapture(e.pointerId);
    render();
  };

  canvas.addEventListener('pointerup', stop);
  canvas.addEventListener('pointercancel', stop);
  canvas.addEventListener('dblclick', (e) => {
    if (isMultiSelectClick(e)) return;
    commit(defaultVal, true);
  });

  canvas.addEventListener('keydown', (e) => {
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') {
      e.preventDefault();
      if (step > 0) commit(current + step, true);
      else commit(uiNormToVal(valToUiNorm(current) + (e.shiftKey ? 0.005 : 0.025)), true);
    } else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') {
      e.preventDefault();
      if (step > 0) commit(current - step, true);
      else commit(uiNormToVal(valToUiNorm(current) - (e.shiftKey ? 0.005 : 0.025)), true);
    } else if (e.key === 'Enter' || /^[0-9\-]$/.test(e.key)) {
      e.preventDefault();
      openEditor();
    }
  });

  const unsubTheme = themeManager.onChange(() => {
    if (!wrap.isConnected) {
      unsubTheme();
      return;
    }
    render();
  });

  if (cfg.id && (cfg.param || (cfg.refreshParams && cfg.refreshParams.length > 0))) {
    const unsubParam = audioEngine.onParamChange((id, key, val) => {
      if (!wrap.isConnected) {
        unsubParam();
        return;
      }
      if (id === cfg.id && key === cfg.param && !dragging) {
        const num = Number(val);
        if (Number.isFinite(num) && Math.abs(num - current) > 1e-6) {
          current = Math.max(min, Math.min(max, num));
          render();
        }
      } else if (id === cfg.id && cfg.refreshParams?.includes(key)) {
        render();
      }
    });
  }

  if (resolvedModId) {
    const updateModBadge = () => {
      const rts = audioEngine.getActiveRoutesForTarget(resolvedModId);
      wrap.classList.toggle('is-modulated', rts.length > 0);
      if (rts.length > 0) {
        const eff = audioEngine.getEffectiveModValue(resolvedModId, current);
        wrap.title = `${cfg.label} · MOD=${formatVal(eff)} (Środkowy klik = losuj · Ctrl+Klik = zaznacz MULTI · PPM = moduluj)`;
      } else {
        wrap.title = `${cfg.label} (Przeciągnij · Środkowy klik = losuj · Ctrl+Klik = zaznacz MULTI · 2×klik = reset · PPM = wpisz/moduluj)`;
      }
    };
    const unsubMod = audioEngine.onModChange(() => {
      if (!wrap.isConnected) {
        unsubMod();
        return;
      }
      updateModBadge();
      render();
    });
    updateModBadge();
  }

  multiSelectManager.register({
    key: multiKey,
    label: cfg.label,
    modTargetId: resolvedModId,
    element: wrap,
    randomize: randomizeValue,
  });

  render();
  wrap.appendChild(canvas);
  return wrap;
}

export interface SwitchConfig {
  id?: string;
  param?: string;
  label: string;
  defaultValue?: boolean;
  value?: boolean;
  variant?: 'toggle' | 'rocker-red' | 'rocker-blue' | 'rocker-white' | 'led-red' | 'led-amber' | 'Vuno-btn';
  onLabel?: string;
  offLabel?: string;
  onChange?: (val: boolean) => void;
}

export function createSwitch(cfg: SwitchConfig): HTMLElement {
  let state =
    cfg.value !== undefined
      ? cfg.value
      : cfg.id && cfg.param
      ? Boolean(audioEngine.getParam(cfg.id, cfg.param, cfg.defaultValue ?? false))
      : Boolean(cfg.defaultValue);

  const variant = cfg.variant ?? 'toggle';
  const wrap = el('div', `hw-switch-wrap is-baked variant-${variant}`);
  const btn = el('button', 'hw-switch-btn') as HTMLButtonElement;
  btn.type = 'button';

  const led = el('span', 'hw-switch-led');
  const stateCanvas = document.createElement('canvas');
  stateCanvas.className = 'hw-switch-state-canvas';
  btn.appendChild(led);
  btn.appendChild(stateCanvas);

  const labelCanvas = document.createElement('canvas');
  labelCanvas.className = 'hw-control-label-canvas';

  const render = () => {
    btn.classList.toggle('is-on', state);
    btn.setAttribute('aria-pressed', String(state));
    const stateTxt = state ? cfg.onLabel ?? 'ON' : cfg.offLabel ?? 'OFF';
    const isLightRockerOn = variant === 'rocker-white' && state;
    renderBakedSelectorBtnCanvas(stateCanvas, stateTxt, false, cfg.id, isLightRockerOn ? '#0f172a' : '#f8fafc');
    if (cfg.label) {
      renderBakedControlLabelCanvas(labelCanvas, cfg.label, cfg.id, 54);
    }
  };

  const setSwitchState = (next: boolean) => {
    state = next;
    render();
    themeManager.notifyParamTouched(cfg.label || (cfg.param ?? 'SW'), state ? 'ON' : 'OFF', cfg.id);
    if (cfg.onChange) {
      cfg.onChange(state);
    } else if (cfg.id && cfg.param) {
      audioEngine.setParam(cfg.id, cfg.param, state);
    }
  };
  btn.addEventListener('pointerdown', (e) => {
    if (e.button === 1 || isRandomizeLpm(e)) {
      e.preventDefault();
      setSwitchState(Math.random() >= 0.5);
    }
  });
  btn.addEventListener('click', (e) => {
    if (isRandomizeLpm(e)) {
      e.preventDefault();
      setSwitchState(Math.random() >= 0.5);
      return;
    }
    setSwitchState(!state);
  });

  if (cfg.id && cfg.param) {
    multiSelectManager.register({
      key: `${cfg.id}.${cfg.param}`,
      label: cfg.label,
      element: wrap,
      randomize: () => setSwitchState(Math.random() >= 0.5),
    });
  }

  const unsubTheme = themeManager.onChange(() => {
    if (!wrap.isConnected) {
      unsubTheme();
      return;
    }
    render();
  });

  if (cfg.id && cfg.param) {
    const unsubParam = audioEngine.onParamChange((id, key, val) => {
      if (!wrap.isConnected) {
        unsubParam();
        return;
      }
      if (id === cfg.id && key === cfg.param) {
        const next = Boolean(val);
        if (next !== state) {
          state = next;
          render();
        }
      }
    });
  }

  render();
  wrap.appendChild(btn);
  if (cfg.label) wrap.appendChild(labelCanvas);
  return wrap;
}

export interface SelectOption<T extends string | number> {
  value: T;
  label: string;
}

export interface SelectConfig<T extends string | number> {
  id?: string;
  param?: string;
  label: string;
  options: SelectOption<T>[];
  defaultValue?: T;
  value?: T;
  className?: string;
  onChange?: (val: T) => void;
}

export function createSelect<T extends string | number>(cfg: SelectConfig<T>): HTMLElement {
  let current: T =
    cfg.value !== undefined
      ? cfg.value
      : cfg.id && cfg.param
      ? (audioEngine.getParam(cfg.id, cfg.param, cfg.defaultValue ?? cfg.options[0].value) as T)
      : (cfg.defaultValue ?? cfg.options[0].value);

  const wrap = el('div', `hw-select-wrap is-baked${cfg.className ? ` ${cfg.className}` : ''}`);
  const labelCanvas = document.createElement('canvas');
  labelCanvas.className = 'hw-control-label-canvas';
  if (cfg.label) {
    wrap.appendChild(labelCanvas);
  }

  const sel = el('select', 'hw-select fx-select') as HTMLSelectElement;
  sel.setAttribute('aria-label', cfg.label || cfg.param || 'Model');
  for (const opt of cfg.options) {
    const o = document.createElement('option');
    o.value = String(opt.value);
    o.textContent = opt.label;
    sel.appendChild(o);
  }

  const render = () => {
    if (cfg.label) {
      renderBakedControlLabelCanvas(labelCanvas, cfg.label, cfg.id, 78);
    }
    sel.value = String(current);
  };

  const commitSelect = (nextVal: T, labelText?: string) => {
    current = nextVal;
    sel.value = String(current);
    themeManager.notifyParamTouched(cfg.label || (cfg.param ?? 'SEL'), labelText ?? String(current), cfg.id);
    if (cfg.onChange) {
      cfg.onChange(current);
    } else if (cfg.id && cfg.param) {
      audioEngine.setParam(cfg.id, cfg.param, current);
    }
  };

  sel.addEventListener('mousedown', (e) => {
    if (isRandomizeLpm(e) && cfg.options.length > 0) {
      e.preventDefault();
      const opt = cfg.options[Math.floor(Math.random() * cfg.options.length)];
      commitSelect(opt.value, opt.label);
    }
  });

  sel.addEventListener('change', () => {
    const matched = cfg.options.find((o) => String(o.value) === sel.value);
    commitSelect((matched ? matched.value : sel.value) as T, matched?.label);
  });

  const unsubTheme = themeManager.onChange(() => {
    if (!wrap.isConnected) {
      unsubTheme();
      return;
    }
    render();
  });

  if (cfg.id && cfg.param) {
    const unsubParam = audioEngine.onParamChange((id, key, val) => {
      if (!wrap.isConnected) {
        unsubParam();
        return;
      }
      if (id === cfg.id && key === cfg.param) {
        if (String(val) !== String(current)) {
          current = val as T;
          render();
        }
      }
    });
  }

  render();
  wrap.appendChild(sel);
  return wrap;
}

export interface SelectorOption<T extends string | number> {
  value: T;
  label: string;
}

export interface SelectorConfig<T extends string | number> {
  id?: string;
  param?: string;
  label: string;
  options: SelectorOption<T>[];
  defaultValue?: T;
  value?: T;
  vertical?: boolean;
  onChange?: (val: T) => void;
}

export function createSelector<T extends string | number>(cfg: SelectorConfig<T>): HTMLElement {
  let current: T =
    cfg.value !== undefined
      ? cfg.value
      : cfg.id && cfg.param
      ? (audioEngine.getParam(cfg.id, cfg.param, cfg.defaultValue ?? cfg.options[0].value) as T)
      : (cfg.defaultValue ?? cfg.options[0].value);

  const wrap = el('div', `hw-selector-wrap is-baked ${cfg.vertical ? 'is-vertical' : ''}`);
  const labelCanvas = document.createElement('canvas');
  labelCanvas.className = 'hw-control-label-canvas';
  if (cfg.label) {
    wrap.appendChild(labelCanvas);
  }
  const group = el('div', 'hw-selector-group');
  const buttons: { opt: SelectorOption<T>; btn: HTMLButtonElement; cvs: HTMLCanvasElement }[] = [];

  const render = () => {
    if (cfg.label) {
      renderBakedControlLabelCanvas(labelCanvas, cfg.label, cfg.id, 68);
    }
    for (const item of buttons) {
      const active = String(item.opt.value) === String(current);
      item.btn.classList.toggle('is-active', active);
      item.btn.setAttribute('aria-pressed', String(active));
      renderBakedSelectorBtnCanvas(item.cvs, item.opt.label, active, cfg.id);
    }
  };

  const commitSelector = (opt: SelectorOption<T>) => {
    current = opt.value;
    render();
    themeManager.notifyParamTouched(cfg.label || (cfg.param ?? 'SEL'), String(opt.label), cfg.id);
    if (cfg.onChange) {
      cfg.onChange(current);
    } else if (cfg.id && cfg.param) {
      audioEngine.setParam(cfg.id, cfg.param, current);
    }
  };

  for (const opt of cfg.options) {
    const btn = el('button', 'hw-selector-btn') as HTMLButtonElement;
    btn.type = 'button';
    const cvs = document.createElement('canvas');
    cvs.className = 'hw-selector-btn-canvas';
    btn.appendChild(cvs);
    btn.addEventListener('pointerdown', (e) => {
      if (e.button === 1 && cfg.options.length > 0) {
        e.preventDefault();
        commitSelector(cfg.options[Math.floor(Math.random() * cfg.options.length)]);
      }
    });
    btn.addEventListener('click', (e) => {
      if (isRandomizeLpm(e) && cfg.options.length > 0) {
        e.preventDefault();
        commitSelector(cfg.options[Math.floor(Math.random() * cfg.options.length)]);
        return;
      }
      commitSelector(opt);
    });
    buttons.push({ opt, btn, cvs });
    group.appendChild(btn);
  }

  if (cfg.id && cfg.param && cfg.options.length > 0) {
    multiSelectManager.register({
      key: `${cfg.id}.${cfg.param}`,
      label: cfg.label,
      element: wrap,
      randomize: () => commitSelector(cfg.options[Math.floor(Math.random() * cfg.options.length)]),
    });
  }

  const unsubTheme = themeManager.onChange(() => {
    if (!wrap.isConnected) {
      unsubTheme();
      return;
    }
    render();
  });

  if (cfg.id && cfg.param) {
    const unsubParam = audioEngine.onParamChange((id, key, val) => {
      if (!wrap.isConnected) {
        unsubParam();
        return;
      }
      if (id === cfg.id && key === cfg.param) {
        if (String(val) !== String(current)) {
          current = val as T;
          render();
        }
      }
    });
  }

  render();
  wrap.appendChild(group);
  return wrap;
}

export function bindRangeRandomization(slider: HTMLInputElement, onRandomize: () => void): void {
  syncRangeTrackVisual(slider);
  slider.addEventListener('input', () => syncRangeTrackVisual(slider));
  slider.addEventListener('pointerdown', (e) => {
    if (isRandomizeLpm(e)) {
      e.preventDefault();
      onRandomize();
      syncRangeTrackVisual(slider);
    }
  });
}

export function createPanelHeader(
  meta: InstrumentMeta,
  onRerender: () => void,
  extraRight?: HTMLElement
): HTMLElement {
  const header = el('div', 'synth-panel-header');
  header.style.setProperty('--inst-accent', meta.accentColor);

  const brandBlock = el('div', 'synth-brand-block');
  const brandCanvas = document.createElement('canvas');
  brandCanvas.className = 'synth-brand-canvas';
  brandBlock.appendChild(brandCanvas);

  const drawBrandPlate = () => {
    const theme = themeManager.getColorTheme(meta.id);
    const dpr = 3;
    const estW = meta.parodyName.split('').reduce((acc, ch) => acc + (ch === ' ' ? 11 : 15.6), 12);
    const w = Math.min(208, Math.max(118, Math.ceil(estW)));
    const h = 22;
    brandCanvas.width = Math.round(w * dpr);
    brandCanvas.height = Math.round(h * dpr);
    brandCanvas.style.width = `${w}px`;
    brandCanvas.style.height = `${h}px`;
    const g = brandCanvas.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, w, h);

    drawRichTitleText(g, meta.parodyName, 3, 3, 1.9, theme.accent, '#fff7ed', w - 6);
  };
  drawBrandPlate();

  // Live Parameter Readout Mini-LCD (updates in real time as any knob/fader is moved)
  const paramLcdCanvas = document.createElement('canvas');
  paramLcdCanvas.className = 'synth-param-lcd-canvas';
  const drawParamLcd = () => {
    const layout = themeManager.getActiveLayout();
    const theme = themeManager.getColorTheme(meta.id);
    const info = themeManager.getLastTouchedParam();
    const dpr = 3;
    const w = 118;
    const h = 21;
    paramLcdCanvas.width = Math.round(w * dpr);
    paramLcdCanvas.height = Math.round(h * dpr);
    paramLcdCanvas.style.width = `${w}px`;
    paramLcdCanvas.style.height = `${h}px`;
    const g = paramLcdCanvas.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.fillStyle = theme.lcdBg;
    g.strokeStyle = theme.border;
    g.lineWidth = 1;
    g.beginPath();
    g.roundRect(0.5, 0.5, w - 1, h - 1, 3);
    g.fill();
    g.stroke();

    const txt = `${info.label}: ${info.valueText}`;
    drawBakedSilkText(g, txt, w / 2, 5, 5.3, theme.lcdText, 'center', layout.typography, w - 8);
  };
  drawParamLcd();

  const unsubHdrTheme = themeManager.onChange(() => {
    if (!header.isConnected) {
      unsubHdrTheme();
      return;
    }
    drawBrandPlate();
    drawParamLcd();
  });
  const unsubHdrParam = themeManager.onLastTouchedParam(() => {
    if (!header.isConnected) {
      unsubHdrParam();
      return;
    }
    drawParamLcd();
  });

  brandBlock.appendChild(paramLcdCanvas);

  const controlsBlock = el('div', 'synth-header-controls');

  // 1. Compact Collapsible Revision Switcher (click to expand options & schematic note)
  let activeRevId = String(audioEngine.getParam(meta.id, 'revision', meta.revisions[0].id));
  const revWrap = el('div', 'rev-switch-compact');
  const revTrigger = el('button', 'rev-trigger-btn') as HTMLButtonElement;
  revTrigger.type = 'button';
  revTrigger.title = 'Wybierz rewizję układu elektronicznego i zobacz szczegóły';

  const revPopover = el('div', 'rev-popover is-hidden');
  const revGroup = el('div', 'rev-btn-group');
  const revNote = el('div', 'rev-note');

  const syncRevUi = (revId: string) => {
    activeRevId = revId;
    const found = meta.revisions.find((r) => r.id === revId) ?? meta.revisions[0];
    revNote.textContent = found.note;
    revTrigger.textContent = '';
    revTrigger.appendChild(svgIcon('chip', 12));
    revTrigger.appendChild(el('span', 'rev-trigger-label', found.label));
    revTrigger.appendChild(svgIcon('chevDown', 11));
  };
  syncRevUi(activeRevId);

  for (const rev of meta.revisions) {
    const rbtn = el('button', 'rev-btn', rev.label) as HTMLButtonElement;
    rbtn.type = 'button';
    if (rev.id === activeRevId) rbtn.classList.add('is-active');
    rbtn.addEventListener('click', (e) => {
      e.stopPropagation();
      audioEngine.setParam(meta.id, 'revision', rev.id);
      revGroup.querySelectorAll('.rev-btn').forEach((b) => b.classList.remove('is-active'));
      rbtn.classList.add('is-active');
      syncRevUi(rev.id);
    });
    revGroup.appendChild(rbtn);
  }
  revPopover.append(el('div', 'rev-caption', 'REWIZJA UKŁADU / SCHEMAT'), revGroup, revNote);

  revTrigger.addEventListener('click', (e) => {
    e.stopPropagation();
    const opening = revPopover.classList.contains('is-hidden');
    revPopover.classList.toggle('is-hidden', !opening);
    revTrigger.classList.toggle('is-open', opening);
  });

  const onDocClickRev = (e: MouseEvent) => {
    if (!revWrap.isConnected) {
      document.removeEventListener('click', onDocClickRev);
      return;
    }
    if (!revWrap.contains(e.target as Node)) {
      revPopover.classList.add('is-hidden');
      revTrigger.classList.remove('is-open');
    }
  };
  document.addEventListener('click', onDocClickRev);

  revWrap.append(revTrigger, revPopover);

  // 2. VST File-Based Preset Picker (.vgpreset) — sleek 1-row bar with collapsible File Drawer
  const presetWrap = el('div', 'preset-box');
  let entries: PresetPickerEntry[] = getAllPresetEntries(meta.id);
  const selectedKeyInit = audioEngine.getSelectedPresetKey(meta.id);
  const countUser = () => entries.filter((e) => e.source === 'user').length;

  const select = el('select', 'preset-select') as HTMLSelectElement;
  const drawerToggleBtn = el('button', 'preset-drawer-toggle') as HTMLButtonElement;
  drawerToggleBtn.type = 'button';
  drawerToggleBtn.title = 'Rozwiń narzędzia plików .vgpreset (Zapisz / Eksportuj / Wczytaj / Usuń)';

  const updateDrawerBadge = () => {
    const u = countUser();
    const f = entries.length - u;
    drawerToggleBtn.textContent = '';
    drawerToggleBtn.appendChild(el('span', 'vg-btn-txt', u > 0 ? `Presety (${f}+${u})` : `Presety (${f})`));
    drawerToggleBtn.appendChild(svgIcon('chevDown', 11));
  };

  const populateSelect = (activeKey?: string) => {
    entries = getAllPresetEntries(meta.id);
    updateDrawerBadge();
    select.innerHTML = '';

    const userEntries = entries.filter((e) => e.source === 'user');
    if (userEntries.length > 0) {
      const grp = document.createElement('optgroup');
      grp.label = `USER (.vgpreset · ${userEntries.length})`;
      for (const entry of userEntries) {
        const opt = el('option', undefined, `[USER] ${entry.file.name}  (${entry.file.filename})`) as HTMLOptionElement;
        opt.value = entry.key;
        grp.appendChild(opt);
      }
      select.appendChild(grp);
    }

    const factoryEntries = entries.filter((e) => e.source === 'factory');
    const byCat = new Map<string, PresetPickerEntry[]>();
    for (const entry of factoryEntries) {
      const cat = entry.file.category || 'Factory';
      const arr = byCat.get(cat) ?? [];
      arr.push(entry);
      byCat.set(cat, arr);
    }
    for (const [cat, list] of byCat.entries()) {
      const grp = document.createElement('optgroup');
      grp.label = `${cat} (${list.length})`;
      for (const entry of list) {
        const opt = el('option', undefined, `${entry.file.name}  ·  ${entry.file.filename}`) as HTMLOptionElement;
        opt.value = entry.key;
        grp.appendChild(opt);
      }
      select.appendChild(grp);
    }

    const targetKey = activeKey ?? audioEngine.getSelectedPresetKey(meta.id);
    if (targetKey && entries.some((e) => e.key === targetKey)) {
      select.value = targetKey;
    } else if (entries[0]) {
      select.value = entries[0].key;
    }
  };

  const findSelectedEntry = (): PresetPickerEntry | undefined =>
    entries.find((e) => e.key === select.value) ?? entries[0];

  const loadEntry = (entry?: PresetPickerEntry) => {
    if (!entry) return;
    audioEngine.applyPreset(meta.id, entry.file, entry.key);
    onRerender();
  };

  const prevBtn = el('button', 'preset-step-btn') as HTMLButtonElement;
  prevBtn.type = 'button';
  prevBtn.appendChild(svgIcon('chevLeft', 12));
  prevBtn.title = 'Poprzedni preset (.vgpreset)';
  prevBtn.addEventListener('click', () => {
    if (entries.length === 0) return;
    const idx = Math.max(0, entries.findIndex((e) => e.key === select.value));
    const nextIdx = (idx - 1 + entries.length) % entries.length;
    loadEntry(entries[nextIdx]);
  });

  const nextBtn = el('button', 'preset-step-btn') as HTMLButtonElement;
  nextBtn.type = 'button';
  nextBtn.appendChild(svgIcon('chevRight', 12));
  nextBtn.title = 'Następny preset (.vgpreset)';
  nextBtn.addEventListener('click', () => {
    if (entries.length === 0) return;
    const idx = Math.max(0, entries.findIndex((e) => e.key === select.value));
    const nextIdx = (idx + 1) % entries.length;
    loadEntry(entries[nextIdx]);
  });

  const delBtn = el('button', 'preset-step-btn is-del') as HTMLButtonElement;
  delBtn.type = 'button';
  delBtn.appendChild(svgIcon('trash', 12));
  delBtn.title = 'Usuń wybrany własny preset .vgpreset';
  const syncDelBtn = () => {
    const cur = findSelectedEntry();
    const isUser = cur?.source === 'user';
    delBtn.disabled = !isUser;
  };

  delBtn.addEventListener('click', () => {
    const cur = findSelectedEntry();
    if (!cur || cur.source !== 'user') return;
    deleteUserPresetFile(meta.id, cur.file.filename);
    const nextEntries = getAllPresetEntries(meta.id);
    if (nextEntries[0]) {
      audioEngine.applyPreset(meta.id, nextEntries[0].file, nextEntries[0].key);
    }
    onRerender();
  });

  select.addEventListener('change', () => {
    syncDelBtn();
    loadEntry(findSelectedEntry());
  });

  populateSelect(selectedKeyInit);
  syncDelBtn();

  const presetRow = el('div', 'preset-row');
  presetRow.append(prevBtn, select, nextBtn, drawerToggleBtn);

  // Collapsible Drawer (hidden by default so presets section stays compact unless needed)
  const presetDrawer = el('div', 'preset-drawer is-hidden');

  drawerToggleBtn.addEventListener('click', (e) => {
    e.stopPropagation();
    const open = presetDrawer.classList.contains('is-hidden');
    presetDrawer.classList.toggle('is-hidden', !open);
    drawerToggleBtn.classList.toggle('is-open', open);
  });

  const onDocClickPreset = (e: MouseEvent) => {
    if (!presetWrap.isConnected) {
      document.removeEventListener('click', onDocClickPreset);
      return;
    }
    if (!presetWrap.contains(e.target as Node)) {
      presetDrawer.classList.add('is-hidden');
      drawerToggleBtn.classList.remove('is-open');
    }
  };
  document.addEventListener('click', onDocClickPreset);

  const fileBar = el('div', 'preset-file-bar');
  const saveToggleBtn = el('button', 'preset-file-btn is-save') as HTMLButtonElement;
  saveToggleBtn.type = 'button';
  setBtnIconLabel(saveToggleBtn, 'save', 'Zapisz', 12);
  saveToggleBtn.title = 'Zapisz bieżące ustawienia jako własny plik .vgpreset w Preset Pickerze';

  const exportBtn = el('button', 'preset-file-btn') as HTMLButtonElement;
  exportBtn.type = 'button';
  setBtnIconLabel(exportBtn, 'download', '.vgpreset', 12);
  exportBtn.title = 'Pobierz bieżące brzmienie jako plik .vgpreset (VST Preset File)';
  exportBtn.addEventListener('click', () => {
    const cur = findSelectedEntry();
    const baseName = cur?.source === 'user' ? cur.file.name : `${meta.parodyName} Custom`;
    const snap = audioEngine.captureInstrumentPreset(meta.id, baseName, cur?.file.category ?? 'User');
    const fileObj = toVoltPresetFile(meta.id, snap, { author: 'User' });
    downloadPresetFile(fileObj);
  });

  const fileInput = document.createElement('input');
  fileInput.type = 'file';
  fileInput.accept = '.vgpreset,.json';
  fileInput.multiple = true;
  fileInput.className = 'preset-hidden-file-input';
  fileInput.addEventListener('change', async () => {
    const files = Array.from(fileInput.files ?? []);
    if (files.length === 0) return;
    let lastSavedKey: string | undefined;
    let lastFile: PresetPickerEntry['file'] | undefined;
    for (const f of files) {
      try {
        const text = await f.text();
        const parsed = parseVoltPresetFile(text, meta.id, f.name);
        const saved = saveUserPresetFile(meta.id, parsed);
        lastSavedKey = `user:${saved.filename}`;
        lastFile = saved;
      } catch (err) {
        statusMsg.textContent = err instanceof Error ? err.message : 'Błąd pliku .vgpreset';
        statusMsg.classList.add('is-err');
      }
    }
    fileInput.value = '';
    if (lastFile && lastSavedKey) {
      audioEngine.applyPreset(meta.id, lastFile, lastSavedKey);
      onRerender();
    }
  });

  const importBtn = el('button', 'preset-file-btn') as HTMLButtonElement;
  importBtn.type = 'button';
  setBtnIconLabel(importBtn, 'upload', 'Wczytaj', 12);
  importBtn.title = 'Wczytaj plik .vgpreset z dysku do syntezatora';
  importBtn.addEventListener('click', () => fileInput.click());

  const statusMsg = el('span', 'preset-file-status');
  fileBar.append(saveToggleBtn, exportBtn, importBtn, delBtn, fileInput, statusMsg);

  // Inline Save As .vgpreset Row
  const savePopover = el('div', 'preset-save-popover is-hidden');
  const nameInput = el('input', 'preset-save-input') as HTMLInputElement;
  nameInput.type = 'text';
  nameInput.placeholder = 'Nazwa presetu (np. HyperSaw 01)';

  const catSelect = el('select', 'preset-save-cat') as HTMLSelectElement;
  const saveCats: PresetCategory[] =
    meta.category === 'drum'
      ? ['Drum Kits', 'User']
      : ['Bass', 'Lead', 'Pad', 'Brass & Poly', 'Keys & Bells', 'Arp & Seq', 'SFX & Perc', 'User'];
  for (const c of saveCats) {
    catSelect.appendChild(el('option', undefined, c));
  }

  const confirmSaveBtn = el('button', 'preset-save-ok', 'Zapisz') as HTMLButtonElement;
  confirmSaveBtn.type = 'button';
  const saveAndDownloadBtn = el('button', 'preset-save-dl') as HTMLButtonElement;
  saveAndDownloadBtn.type = 'button';
  setBtnIconLabel(saveAndDownloadBtn, 'download', 'Plik', 11);
  saveAndDownloadBtn.title = 'Zapisz w Preset Pickerze i pobierz plik .vgpreset na dysk';

  const commitSave = (alsoDownload: boolean) => {
    const rawName = nameInput.value.trim() || `${meta.parodyName} Patch ${countUser() + 1}`;
    const cat = (catSelect.value as PresetCategory) || 'User';
    const snapshot = audioEngine.captureInstrumentPreset(meta.id, rawName, cat);
    const saved = saveUserPresetFile(meta.id, snapshot);
    const newKey = `user:${saved.filename}`;
    audioEngine.setSelectedPresetKey(meta.id, newKey);
    if (alsoDownload) {
      downloadPresetFile(saved);
    }
    savePopover.classList.add('is-hidden');
    populateSelect(newKey);
    syncDelBtn();
    statusMsg.classList.remove('is-err');
    statusMsg.textContent = saved.filename;
  };

  confirmSaveBtn.addEventListener('click', () => commitSave(false));
  saveAndDownloadBtn.addEventListener('click', () => commitSave(true));
  nameInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') commitSave(false);
    if (e.key === 'Escape') savePopover.classList.add('is-hidden');
  });

  saveToggleBtn.addEventListener('click', () => {
    const opening = savePopover.classList.contains('is-hidden');
    savePopover.classList.toggle('is-hidden', !opening);
    if (opening) {
      nameInput.value = '';
      nameInput.focus();
    }
  });

  const nativeHost = getNativeHost();
  if (nativeHost?.openPresetsFolder) {
    const folderBtn = el('button', 'preset-file-btn') as HTMLButtonElement;
    folderBtn.type = 'button';
    folderBtn.title = `Otwórz folder presetów: ${getPresetsDirectoryLabel(meta.id)}`;
    folderBtn.textContent = 'Folder';
    folderBtn.addEventListener('click', () => nativeHost.openPresetsFolder?.(meta.id));
    fileBar.appendChild(folderBtn);
  }

  savePopover.append(nameInput, catSelect, confirmSaveBtn, saveAndDownloadBtn);
  const dirHint = el('div', 'preset-dir-hint', getPresetsDirectoryLabel(meta.id));
  dirHint.title = 'Domyślna lokalizacja presetów użytkownika (.vgpreset)';
  presetDrawer.append(fileBar, dirHint, savePopover);
  presetWrap.append(presetRow, presetDrawer);

  // 3. Per-Synth Final Output Control Box (Final Master Level + Output ON/MUTE + STOP)
  const outBox = el('div', 'panel-out-box');
  const chState = audioEngine.getChannelState(meta.id);

  const finalLvlWrap = el('div', 'panel-final-lvl');
  const finalLvlBtn = el('button', 'rev-caption panel-lvl-btn', `LVL (${Math.round(chState.gain * 100)}%)`) as HTMLButtonElement;
  finalLvlBtn.type = 'button';
  finalLvlBtn.title = 'Kliknij aby wpisać poziom wyjściowy klawiaturą lub modulować';
  const finalSlider = el('input', 'panel-master-slider') as HTMLInputElement;
  finalSlider.type = 'range';
  finalSlider.min = '0';
  finalSlider.max = '1.5';
  finalSlider.step = '0.002';
  finalSlider.value = String(chState.gain);
  finalSlider.title = `Finalny poziom wyjściowy (Bus VST Out ${chState.busIndex * 2 - 1}-${chState.busIndex * 2}) · Prawy klik = wpisz / moduluj`;

  const doRandomizeMaster = () => {
    const rnd = Number((0.15 + Math.random() * 1.1).toFixed(3));
    applyFinalGain(rnd);
    themeManager.notifyParamTouched(`${meta.parodyName} LVL`, `${Math.round(rnd * 100)}%`, meta.id);
    return rnd;
  };
  const openLvlPopup = () => {
    openPopupDecimalEditor(finalLvlWrap, {
      min: 0,
      max: 1.5,
      step: 0.002,
      isPercentMode: true,
      percentScale: 100,
      modTargetId: `mixer.${meta.id}.gain`,
      label: `${meta.parodyName} LVL`,
      getCurrent: () => audioEngine.getChannelState(meta.id).gain,
      onCommit: (next) => {
        const clamped = Math.max(0, Math.min(1.5, next));
        audioEngine.setChannelGain(meta.id, clamped);
      },
      onRandomize: doRandomizeMaster,
    });
  };
  finalLvlBtn.addEventListener('click', openLvlPopup);
  finalSlider.addEventListener('pointerdown', (e) => {
    if (isMultiSelectClick(e)) {
      e.preventDefault();
      multiSelectManager.toggleSelected(`mixer.${meta.id}.gain`);
    }
  });
  finalSlider.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    if (e.ctrlKey && !e.shiftKey && !e.altKey) return;
    openLvlPopup();
  });
  finalSlider.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') {
      e.preventDefault();
      openLvlPopup();
    }
  });
  finalSlider.title = `Finalny poziom wyjściowy (Bus VST Out ${chState.busIndex * 2 - 1}-${chState.busIndex * 2}) · PPM = wpisz/losuj/moduluj · Środkowy klik = losuj · Ctrl+Klik = MULTI`;
  const applyFinalGain = (g: number) => {
    finalSlider.value = String(g);
    finalLvlBtn.textContent = `LVL (${Math.round(g * 100)}%)`;
    syncRangeTrackVisual(finalSlider);
    audioEngine.setChannelGain(meta.id, g);
  };
  finalSlider.addEventListener('input', () => {
    const g = Number(finalSlider.value);
    finalLvlBtn.textContent = `LVL (${Math.round(g * 100)}%)`;
    syncRangeTrackVisual(finalSlider);
    audioEngine.setChannelGain(meta.id, g);
  });
  bindRangeRandomization(finalSlider, doRandomizeMaster);
  multiSelectManager.register({
    key: `mixer.${meta.id}.gain`,
    label: `${meta.parodyName} LVL`,
    modTargetId: `mixer.${meta.id}.gain`,
    element: finalLvlWrap,
    randomize: doRandomizeMaster,
  });
  finalLvlWrap.append(finalLvlBtn, finalSlider);

  const outBtn = el('button', 'panel-out-btn') as HTMLButtonElement;
  outBtn.type = 'button';
  const stopBtn = el('button', 'panel-stop-btn') as HTMLButtonElement;
  stopBtn.type = 'button';
  setBtnIconLabel(stopBtn, 'stop', 'STOP', 11);
  stopBtn.title = 'Zatrzymaj dźwięk i sekwencer tego instrumentu';

  const syncOutBtn = () => {
    const st = audioEngine.getChannelState(meta.id);
    const modTarget = `mixer.${meta.id}.gain`;
    const rts = audioEngine.getActiveRoutesForTarget(modTarget);
    const effGain = audioEngine.getEffectiveModValue(modTarget, st.gain);
    outBtn.classList.toggle('is-muted', !st.outputEnabled);
    finalLvlWrap.classList.toggle('is-modulated', rts.length > 0);
    setBtnIconLabel(outBtn, st.outputEnabled ? 'speaker' : 'speakerMute', st.outputEnabled ? 'OUT' : 'MUTE', 12);
    if (document.activeElement !== finalSlider) {
      finalSlider.value = String(rts.length > 0 ? effGain : st.gain);
      finalLvlBtn.textContent = `LVL (${Math.round((rts.length > 0 ? effGain : st.gain) * 100)}%)`;
      syncRangeTrackVisual(finalSlider);
    }
  };
  syncOutBtn();

  outBtn.addEventListener('click', () => {
    const cur = audioEngine.getChannelState(meta.id).outputEnabled;
    audioEngine.setChannelOutput(meta.id, !cur);
  });

  stopBtn.addEventListener('click', () => {
    audioEngine.stopInstrumentAudio(meta.id);
    onRerender();
  });

  const unsubCh = audioEngine.onChannelsChange(() => {
    if (!header.isConnected) {
      unsubCh();
      return;
    }
    syncOutBtn();
  });
  const unsubModHeader = audioEngine.onModChange(() => {
    if (!header.isConnected) {
      unsubModHeader();
      return;
    }
    syncOutBtn();
  });

  outBox.append(finalLvlWrap, outBtn, stopBtn);

  controlsBlock.append(revWrap, presetWrap, outBox);
  if (extraRight) controlsBlock.appendChild(extraRight);

  header.appendChild(brandBlock);
  header.appendChild(controlsBlock);
  return header;
}
