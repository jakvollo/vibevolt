import { audioEngine } from '../audio/engine.ts';
import { INSTRUMENTS } from '../state/instruments.ts';
import { getParamDef, STUDIO_PARAM_REGISTRY, type StudioParamDef } from '../state/paramRegistry.ts';
import type { ModRoute, ModSourceId } from '../state/studioState.ts';
import { themeManager } from '../state/themeRegistry.ts';
import { bindRangeRandomization, el, isRandomizeLpm } from './controls.ts';
import { svgIcon } from './icons.ts';

export interface MacroModPanelController {
  element: HTMLElement;
  setActiveInstrument: (id: string) => void;
  setOpen: (open: boolean) => void;
  isOpen: () => boolean;
}

const DEFAULT_TARGET_PRIORITY = ['cutoff', 'lpfCutoff', 'driveAmount', 'reverbMix', 'masterVol'];

function pickDefaultTarget(instId: string): string {
  for (const k of DEFAULT_TARGET_PRIORITY) {
    const cid = `${instId}.${k}`;
    const def = getParamDef(cid);
    if (def && (def.kind === 'float' || def.kind === 'int')) return cid;
  }
  const firstInst = STUDIO_PARAM_REGISTRY.find(
    (d) => d.scope === 'instrument' && d.instrumentId === instId && (d.kind === 'float' || d.kind === 'int')
  );
  if (firstInst) return firstInst.canonicalId;
  return 'fx.global.reverbMix';
}

function createRotaryMiniKnob(
  getValue: () => number,
  onSetValue: (v: number) => void,
  accentColor: string,
  title: string
): { root: HTMLElement; sync: () => void } {
  const wrap = el('div', 'macro-knob-wrap');
  wrap.title = title;
  const cvs = document.createElement('canvas');
  const px = 46;
  const dpr = 2;
  cvs.width = px * dpr;
  cvs.height = px * dpr;
  cvs.style.width = `${px}px`;
  cvs.style.height = `${px}px`;
  cvs.className = 'macro-knob-canvas';
  wrap.appendChild(cvs);

  const valBadge = el('span', 'macro-knob-pct', '0%');
  wrap.appendChild(valBadge);

  const draw = () => {
    const v = Math.max(0, Math.min(1, getValue()));
    valBadge.textContent = `${Math.round(v * 100)}%`;
    const g = cvs.getContext('2d');
    if (!g) return;
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    g.clearRect(0, 0, px, px);

    const cx = px / 2;
    const cy = px / 2;
    const r = 17;
    const aStart = 0.75 * Math.PI;
    const aEnd = 2.25 * Math.PI;
    const aVal = aStart + v * (aEnd - aStart);

    // Track arc
    g.beginPath();
    g.arc(cx, cy, r + 2, aStart, aEnd);
    g.strokeStyle = 'rgba(255,255,255,0.12)';
    g.lineWidth = 3.2;
    g.lineCap = 'round';
    g.stroke();

    // Active arc
    if (v > 0.005) {
      g.beginPath();
      g.arc(cx, cy, r + 2, aStart, aVal);
      g.strokeStyle = accentColor;
      g.lineWidth = 3.2;
      g.lineCap = 'round';
      g.stroke();
    }

    // Metallic brushed cap
    const grad = g.createRadialGradient(cx - 4, cy - 5, 2, cx, cy, r - 2);
    grad.addColorStop(0, '#3f4756');
    grad.addColorStop(1, '#181c23');
    g.beginPath();
    g.arc(cx, cy, r - 2.5, 0, Math.PI * 2);
    g.fillStyle = grad;
    g.fill();
    g.strokeStyle = 'rgba(255,255,255,0.2)';
    g.lineWidth = 1;
    g.stroke();

    // Indicator pointer
    const px0 = cx + Math.cos(aVal) * 4;
    const py0 = cy + Math.sin(aVal) * 4;
    const px1 = cx + Math.cos(aVal) * (r - 4);
    const py1 = cy + Math.sin(aVal) * (r - 4);
    g.beginPath();
    g.moveTo(px0, py0);
    g.lineTo(px1, py1);
    g.strokeStyle = '#ffffff';
    g.lineWidth = 2;
    g.lineCap = 'round';
    g.stroke();
  };

  let dragging = false;
  let startY = 0;
  let startVal = 0;

  const randomizeMiniKnob = () => {
    const rnd = Number(Math.random().toFixed(3));
    onSetValue(rnd);
    startVal = rnd;
    draw();
    themeManager.notifyParamTouched(title.split('·')[0].trim(), `${Math.round(rnd * 100)}%`);
  };

  const onMove = (ev: MouseEvent) => {
    if (!dragging) return;
    const sens = ev.shiftKey ? 340 : 140;
    const next = Math.max(0, Math.min(1, startVal + (startY - ev.clientY) / sens));
    onSetValue(next);
    draw();
  };
  const onDragKey = (ke: KeyboardEvent) => {
    if (!dragging) return;
    if (ke.key === 'r' || ke.key === 'R') {
      ke.preventDefault();
      ke.stopPropagation();
      randomizeMiniKnob();
      startY = lastClientY;
    }
  };
  let lastClientY = 0;
  const trackMove = (ev: MouseEvent) => {
    lastClientY = ev.clientY;
    onMove(ev);
  };
  const onUp = () => {
    if (!dragging) return;
    dragging = false;
    window.removeEventListener('mousemove', trackMove);
    window.removeEventListener('mouseup', onUp);
    window.removeEventListener('keydown', onDragKey, true);
  };

  cvs.addEventListener('mousedown', (ev) => {
    if (ev.button !== 0) return;
    ev.preventDefault();
    if (isRandomizeLpm(ev)) {
      randomizeMiniKnob();
      return;
    }
    dragging = true;
    startY = ev.clientY;
    lastClientY = ev.clientY;
    startVal = getValue();
    window.addEventListener('mousemove', trackMove);
    window.addEventListener('mouseup', onUp);
    window.addEventListener('keydown', onDragKey, true);
  });

  cvs.addEventListener('dblclick', () => {
    onSetValue(0);
    draw();
  });

  draw();
  return { root: wrap, sync: draw };
}

function populateTargetSelect(sel: HTMLSelectElement, activeInstId: string, selectedTarget: string): void {
  sel.innerHTML = '';
  const appendGroup = (label: string, defs: StudioParamDef[]) => {
    if (defs.length === 0) return;
    const grp = document.createElement('optgroup');
    grp.label = label;
    for (const d of defs) {
      const opt = document.createElement('option');
      opt.value = d.canonicalId;
      opt.textContent = d.label;
      if (d.canonicalId === selectedTarget) opt.selected = true;
      grp.appendChild(opt);
    }
    sel.appendChild(grp);
  };

  const numDefs = STUDIO_PARAM_REGISTRY.filter((d) => d.kind === 'float' || d.kind === 'int');
  const activeMeta = INSTRUMENTS.find((i) => i.id === activeInstId);
  appendGroup(
    `Active Synth: ${activeMeta?.parodyName ?? activeInstId.toUpperCase()}`,
    numDefs.filter((d) => d.scope === 'instrument' && d.instrumentId === activeInstId)
  );
  appendGroup(
    `Channel FX (${activeMeta?.parodyName ?? activeInstId})`,
    numDefs.filter((d) => d.scope === 'channelFx' && d.instrumentId === activeInstId)
  );
  appendGroup(
    'Global Master FX Bus',
    numDefs.filter((d) => d.scope === 'globalFx')
  );
  appendGroup(
    'Studio Mixer (Gain / Pan)',
    numDefs.filter((d) => d.scope === 'mixer')
  );
  for (const inst of INSTRUMENTS) {
    if (inst.id === activeInstId) continue;
    appendGroup(
      inst.parodyName,
      numDefs.filter((d) => d.scope === 'instrument' && d.instrumentId === inst.id)
    );
  }
  sel.value = selectedTarget;
}

export function createMacroModPanel(onOpenChange?: (open: boolean) => void): MacroModPanelController {
  const drawer = el('section', 'macro-mod-drawer is-hidden');
  let activeInstId = audioEngine.getActiveInstrument() || 'modelv';
  let open = false;

  const head = el('div', 'macro-drawer-head');
  const titleCluster = el('div', 'macro-drawer-title-wrap');
  const badge = el('span', 'macro-drawer-badge', 'MOD MATRIX');
  const title = el('span', 'macro-drawer-title', 'VELOCITY, MOD WHEEL (CC1) & SERUM MACRO CREATOR');
  const dawHint = el('span', 'macro-drawer-hint', 'Wszystkie gałki & studio.modWheel / studio.velocity / studio.macro1..8 mają ID VST3');
  titleCluster.append(badge, title, dawHint);

  const actions = el('div', 'macro-drawer-actions');
  const routeCountChip = el('span', 'macro-route-count', '0 tras');
  const createBtn = el('button', 'macro-create-btn', '+ UTWÓRZ MAKRO') as HTMLButtonElement;
  createBtn.type = 'button';
  const closeBtn = el('button', 'macro-close-btn') as HTMLButtonElement;
  closeBtn.type = 'button';
  closeBtn.title = 'Schowaj sekcję modulacji';
  closeBtn.appendChild(svgIcon('close', 11));
  actions.append(routeCountChip, createBtn, closeBtn);
  head.append(titleCluster, actions);

  const cardsGrid = el('div', 'macro-cards-grid');
  drawer.append(head, cardsGrid);

  const syncMiniRangeVisual = (inp: HTMLInputElement, isDepth = false) => {
    const min = Number(inp.min || 0);
    const max = Number(inp.max || 1);
    const val = Number(inp.value || 0);
    const pct = Math.max(0, Math.min(100, ((val - min) / (max - min || 1)) * 100));
    inp.style.setProperty('--slider-pct', `${pct.toFixed(1)}%`);
    if (isDepth) {
      inp.style.setProperty('--slider-accent', '#fbbf24');
    } else {
      inp.style.setProperty('--slider-accent', '#38bdf8');
    }
  };

  const renderRouteRow = (route: ModRoute): HTMLElement => {
    const row = el('div', 'macro-route-row');

    const topRow = el('div', 'macro-route-top');
    const targetSel = el('select', 'macro-target-sel') as HTMLSelectElement;
    targetSel.title = 'Wybierz docelowy parametr modulacji';
    populateTargetSelect(targetSel, activeInstId, route.target);
    targetSel.addEventListener('change', () => {
      audioEngine.updateModRoute(route.id, { target: targetSel.value });
    });

    const biBtn = el('button', `macro-bi-btn${route.bipolar ? ' is-active' : ''}`, route.bipolar ? 'BI' : 'UNI') as HTMLButtonElement;
    biBtn.type = 'button';
    biBtn.title = 'Przełącz tryb Unipolar (0..100%) / Bipolar (-100%..+100%)';
    biBtn.addEventListener('click', () => {
      audioEngine.updateModRoute(route.id, { bipolar: !route.bipolar });
    });

    const delBtn = el('button', 'macro-route-del') as HTMLButtonElement;
    delBtn.type = 'button';
    delBtn.title = 'Usuń przypisanie modulacji';
    delBtn.appendChild(svgIcon('close', 10));
    delBtn.addEventListener('click', () => audioEngine.removeModRoute(route.id));

    topRow.append(targetSel, biBtn, delBtn);

    const slidersRow = el('div', 'macro-route-sliders');
    const def = getParamDef(route.target);
    const pMin = def?.min ?? 0;
    const pMax = def?.max ?? 1;
    const fmtBound = (norm: number) => {
      const nat = pMin + norm * (pMax - pMin);
      return pMax - pMin > 5 ? nat.toFixed(1) : `${Math.round(norm * 100)}%`;
    };

    const minLabel = el('span', 'macro-slider-lbl', `MIN ${fmtBound(route.min)}`);
    const minInp = el('input', 'macro-mini-slider') as HTMLInputElement;
    minInp.type = 'range';
    minInp.min = '0';
    minInp.max = '1';
    minInp.step = '0.01';
    minInp.value = String(route.min);
    minInp.title = 'Dolna granica zakresu modulacji';
    syncMiniRangeVisual(minInp);
    minInp.addEventListener('input', () => {
      const nextMin = Number(minInp.value);
      const nextMax = Math.max(nextMin, Number(maxInp.value));
      minLabel.textContent = `MIN ${fmtBound(nextMin)}`;
      syncMiniRangeVisual(minInp);
      audioEngine.updateModRoute(route.id, { min: nextMin, max: nextMax });
    });
    bindRangeRandomization(minInp, () => {
      const nextMin = Number((Math.random() * Number(maxInp.value)).toFixed(2));
      minInp.value = String(nextMin);
      minLabel.textContent = `MIN ${fmtBound(nextMin)}`;
      syncMiniRangeVisual(minInp);
      audioEngine.updateModRoute(route.id, { min: nextMin, max: Number(maxInp.value) });
    });

    const maxLabel = el('span', 'macro-slider-lbl', `MAX ${fmtBound(route.max)}`);
    const maxInp = el('input', 'macro-mini-slider') as HTMLInputElement;
    maxInp.type = 'range';
    maxInp.min = '0';
    maxInp.max = '1';
    maxInp.step = '0.01';
    maxInp.value = String(route.max);
    maxInp.title = 'Górna granica zakresu modulacji';
    syncMiniRangeVisual(maxInp);
    maxInp.addEventListener('input', () => {
      const nextMax = Number(maxInp.value);
      const nextMin = Math.min(nextMax, Number(minInp.value));
      maxLabel.textContent = `MAX ${fmtBound(nextMax)}`;
      syncMiniRangeVisual(maxInp);
      audioEngine.updateModRoute(route.id, { min: nextMin, max: nextMax });
    });
    bindRangeRandomization(maxInp, () => {
      const curMin = Number(minInp.value);
      const nextMax = Number((curMin + Math.random() * (1 - curMin)).toFixed(2));
      maxInp.value = String(nextMax);
      maxLabel.textContent = `MAX ${fmtBound(nextMax)}`;
      syncMiniRangeVisual(maxInp);
      audioEngine.updateModRoute(route.id, { min: curMin, max: nextMax });
    });

    const depLabel = el('span', 'macro-slider-lbl is-depth', `GŁĘB ${route.depth >= 0 ? '+' : ''}${Math.round(route.depth * 100)}%`);
    const depInp = el('input', 'macro-mini-slider is-depth') as HTMLInputElement;
    depInp.type = 'range';
    depInp.min = '-1';
    depInp.max = '1';
    depInp.step = '0.01';
    depInp.value = String(route.depth);
    depInp.title = 'Głębokość i polaryzacja modulacji (-100% .. +100%)';
    syncMiniRangeVisual(depInp, true);
    depInp.addEventListener('input', () => {
      const d = Number(depInp.value);
      depLabel.textContent = `GŁĘB ${d >= 0 ? '+' : ''}${Math.round(d * 100)}%`;
      syncMiniRangeVisual(depInp, true);
      audioEngine.updateModRoute(route.id, { depth: d });
    });
    bindRangeRandomization(depInp, () => {
      const d = Number(((Math.random() * 2) - 1).toFixed(2));
      depInp.value = String(d);
      depLabel.textContent = `GŁĘB ${d >= 0 ? '+' : ''}${Math.round(d * 100)}%`;
      syncMiniRangeVisual(depInp, true);
      audioEngine.updateModRoute(route.id, { depth: d });
    });

    const minBox = el('label', 'macro-slider-box');
    minBox.append(minLabel, minInp);
    const maxBox = el('label', 'macro-slider-box');
    maxBox.append(maxLabel, maxInp);
    const depBox = el('label', 'macro-slider-box is-wide');
    depBox.append(depLabel, depInp);

    slidersRow.append(minBox, maxBox, depBox);
    row.append(topRow, slidersRow);
    return row;
  };

  let syncHandles: Array<() => void> = [];

  const renderSourceCard = (
    sourceId: ModSourceId,
    titleText: string,
    vstCanonicalId: string,
    accent: string,
    getVal: () => number,
    onSetVal: (v: number) => void,
    isFixedSource: boolean,
    macroSlot?: { id: number; name: string },
    extraHint?: string
  ): HTMLElement => {
    const enabled = audioEngine.isModSourceEnabled(sourceId);
    const card = el('div', `macro-card${isFixedSource ? ' is-mw' : ''}${sourceId === 'velocity' ? ' is-vel' : ''}${!enabled ? ' is-bypassed' : ''}`);
    const cardHead = el('div', 'macro-card-head');

    const leftHead = el('div', 'macro-card-title-col');
    if (isFixedSource) {
      leftHead.appendChild(el('span', 'macro-card-title', titleText));
    } else if (macroSlot) {
      const nameInp = el('input', 'macro-name-inp') as HTMLInputElement;
      nameInp.type = 'text';
      nameInp.maxLength = 16;
      nameInp.value = macroSlot.name;
      nameInp.title = 'Kliknij aby nazwać Makro';
      nameInp.addEventListener('change', () => audioEngine.renameMacro(macroSlot.id, nameInp.value));
      leftHead.appendChild(nameInp);
    }

    const def = getParamDef(vstCanonicalId);
    const dawBadge = el('span', 'macro-daw-id', `${vstCanonicalId}${def ? ` (#${def.vstId & 0xffff})` : ''}`);
    dawBadge.title = `VST3 Canonical ID: ${vstCanonicalId} (VST ID: ${def?.vstId ?? 0})`;
    leftHead.appendChild(dawBadge);

    const headBtns = el('div', 'macro-card-head-btns');
    const bypassBtn = el('button', `macro-bypass-btn${enabled ? ' is-on' : ' is-off'}`, enabled ? 'ON' : 'OFF') as HTMLButtonElement;
    bypassBtn.type = 'button';
    bypassBtn.title = enabled
      ? `Wyłącz (Bypass) wszystkie modulacje z ${titleText}`
      : `Włącz (Active) modulacje z ${titleText}`;
    bypassBtn.setAttribute('aria-pressed', String(enabled));
    bypassBtn.addEventListener('click', () => {
      audioEngine.setModSourceEnabled(sourceId, !audioEngine.isModSourceEnabled(sourceId));
    });
    headBtns.appendChild(bypassBtn);

    const addBtn = el('button', 'macro-add-target-btn', '+') as HTMLButtonElement;
    addBtn.type = 'button';
    addBtn.title = `Dodaj cel modulacji dla ${titleText}`;
    addBtn.addEventListener('click', () => {
      audioEngine.addModRoute(sourceId, pickDefaultTarget(activeInstId), 0, 1, 0.5, false);
    });
    headBtns.appendChild(addBtn);

    if (!isFixedSource && macroSlot) {
      const remBtn = el('button', 'macro-card-del') as HTMLButtonElement;
      remBtn.type = 'button';
      remBtn.title = `Usuń panel ${macroSlot.name}`;
      remBtn.appendChild(svgIcon('close', 10));
      remBtn.addEventListener('click', () => audioEngine.removeMacroSlot(macroSlot.id));
      headBtns.appendChild(remBtn);
    }

    cardHead.append(leftHead, headBtns);

    const knobObj = createRotaryMiniKnob(
      getVal,
      onSetVal,
      enabled ? accent : '#64748b',
      extraHint ?? `${titleText} · Przeciągnij · 2×klik reset`
    );
    syncHandles.push(knobObj.sync);

    const routesWrap = el('div', 'macro-routes-list');
    const matching = audioEngine.modRoutes.filter((r) => r.source === sourceId);
    if (matching.length === 0) {
      const emptyHint = el('div', 'macro-route-empty', 'Kliknij + aby wybrać cel i zakres modulacji');
      routesWrap.appendChild(emptyHint);
    } else {
      for (const r of matching) {
        routesWrap.appendChild(renderRouteRow(r));
      }
    }

    const cardBody = el('div', 'macro-card-body');
    cardBody.append(knobObj.root, routesWrap);
    card.append(cardHead, cardBody);
    return card;
  };

  let lastStructSig = '';

  const buildStructSig = () => {
    const mwOn = audioEngine.modWheelEnabled ? 1 : 0;
    const velOn = audioEngine.velocityEnabled ? 1 : 0;
    const vis = audioEngine.macros
      .filter((m) => m.visible)
      .map((m) => `${m.id}:${m.name}:${m.enabled !== false ? 1 : 0}`)
      .join('|');
    const rts = audioEngine.modRoutes.map((r) => `${r.id}:${r.source}:${r.target}:${r.bipolar ? 1 : 0}`).join('|');
    return `${activeInstId}::${mwOn}:${velOn}::${vis}::${rts}`;
  };

  const renderCards = (force = false) => {
    const totalRoutes = audioEngine.modRoutes.length;
    routeCountChip.textContent = `${totalRoutes} ${totalRoutes === 1 ? 'trasa' : 'tras'}`;
    const hiddenMacro = audioEngine.macros.find((m) => !m.visible);
    createBtn.disabled = !hiddenMacro;

    const sig = buildStructSig();
    if (!force && sig === lastStructSig) {
      for (const s of syncHandles) s();
      return;
    }
    lastStructSig = sig;
    syncHandles = [];
    cardsGrid.innerHTML = '';

    // 1. Always show Mod Wheel Card (CC #1)
    cardsGrid.appendChild(
      renderSourceCard(
        'modWheel',
        'MOD WHEEL (CC1)',
        'studio.modWheel',
        '#38bdf8',
        () => audioEngine.modWheelValue,
        (v) => audioEngine.setModWheel(v),
        true
      )
    );

    // 2. Always show Note Velocity Card
    cardsGrid.appendChild(
      renderSourceCard(
        'velocity',
        'VELOCITY',
        'studio.velocity',
        '#10b981',
        () => audioEngine.velocityValue,
        (v) => audioEngine.setVelocity(v),
        true,
        undefined,
        'VELOCITY · Dynamika klawiatury MIDI · Przeciągnij aby ustawić czułość klawiatury PC/ekranowej'
      )
    );

    // 3. Render created Serum-style Macro Cards
    for (const m of audioEngine.macros) {
      if (!m.visible) continue;
      const srcId = `macro${m.id}` as ModSourceId;
      cardsGrid.appendChild(
        renderSourceCard(
          srcId,
          m.name,
          `studio.macro${m.id}`,
          '#f59e0b',
          () => m.value,
          (v) => audioEngine.setMacroValue(m.id, v),
          false,
          m
        )
      );
    }
  };

  createBtn.addEventListener('click', () => {
    audioEngine.createMacroSlot();
    renderCards(true);
  });

  closeBtn.addEventListener('click', () => {
    setOpen(false);
  });

  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && open) {
      setOpen(false);
    }
  });

  const setOpen = (next: boolean) => {
    open = next;
    drawer.classList.toggle('is-hidden', !open);
    if (open) renderCards(true);
    onOpenChange?.(open);
  };

  audioEngine.onModChange(() => renderCards(false));
  renderCards(true);

  return {
    element: drawer,
    setActiveInstrument: (id: string) => {
      activeInstId = id;
      if (open) renderCards(true);
    },
    setOpen,
    isOpen: () => open,
  };
}
