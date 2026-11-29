import { audioEngine } from '../../audio/engine.ts';
import type { InstrumentMeta } from '../../state/instruments.ts';
import {
  createFader,
  createKnob,
  createKnobWithSync,
  createPanelHeader,
  createSelector,
  createSwitch,
  el,
} from '../controls.ts';
import { fmtPeriodHz } from '../timeFormat.ts';

const ID = 'xd7';

interface Dx7AlgSpec {
  id: number;
  c: number[];
  fb: [number, number] | null;
  e: Array<[number, number]>;
  p: Record<number, [number, number]>;
}

// Exact 32 Yahaha XD7 YM21280 operator topologies [col, row]
const DX7_ALGS: Dx7AlgSpec[] = [
  { id: 1,  c: [3, 1], fb: [6, 6], e: [[6, 5], [5, 4], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [0, 2], 3: [0, 3], 2: [1, 2], 1: [1, 3] } },
  { id: 2,  c: [3, 1], fb: [2, 2], e: [[6, 5], [5, 4], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [0, 2], 3: [0, 3], 2: [1, 2], 1: [1, 3] } },
  { id: 3,  c: [4, 1], fb: [6, 6], e: [[6, 5], [5, 4], [3, 2], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [0, 2], 3: [1, 0], 2: [1, 1], 1: [1, 2] } },
  { id: 4,  c: [4, 1], fb: [4, 6], e: [[6, 5], [5, 4], [3, 2], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [0, 2], 3: [1, 0], 2: [1, 1], 1: [1, 2] } },
  { id: 5,  c: [5, 3, 1], fb: [6, 6], e: [[6, 5], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 0], 3: [1, 1], 2: [2, 0], 1: [2, 1] } },
  { id: 6,  c: [5, 3, 1], fb: [5, 6], e: [[6, 5], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 0], 3: [1, 1], 2: [2, 0], 1: [2, 1] } },
  { id: 7,  c: [3, 1], fb: [6, 6], e: [[6, 5], [5, 3], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [0, 2], 2: [2, 1], 1: [2, 2] } },
  { id: 8,  c: [3, 1], fb: [4, 4], e: [[6, 5], [5, 3], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [0, 2], 2: [2, 1], 1: [2, 2] } },
  { id: 9,  c: [3, 1], fb: [2, 2], e: [[6, 5], [5, 3], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [0, 2], 2: [2, 1], 1: [2, 2] } },
  { id: 10, c: [4, 1], fb: [3, 3], e: [[6, 4], [5, 4], [3, 2], [2, 1]], p: { 6: [0, 1], 5: [1, 1], 4: [0, 2], 3: [2, 0], 2: [2, 1], 1: [2, 2] } },
  { id: 11, c: [4, 1], fb: [6, 6], e: [[6, 4], [5, 4], [3, 2], [2, 1]], p: { 6: [0, 1], 5: [1, 1], 4: [0, 2], 3: [2, 0], 2: [2, 1], 1: [2, 2] } },
  { id: 12, c: [3, 1], fb: [2, 2], e: [[6, 3], [5, 3], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [1, 0], 4: [2, 0], 3: [1, 1], 2: [3, 0], 1: [3, 1] } },
  { id: 13, c: [3, 1], fb: [6, 6], e: [[6, 3], [5, 3], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [1, 0], 4: [2, 0], 3: [1, 1], 2: [3, 0], 1: [3, 1] } },
  { id: 14, c: [3, 1], fb: [6, 6], e: [[6, 4], [5, 4], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [1, 0], 4: [0, 1], 3: [0, 2], 2: [2, 1], 1: [2, 2] } },
  { id: 15, c: [3, 1], fb: [2, 2], e: [[6, 4], [5, 4], [4, 3], [2, 1]], p: { 6: [0, 0], 5: [1, 0], 4: [0, 1], 3: [0, 2], 2: [2, 1], 1: [2, 2] } },
  { id: 16, c: [1], fb: [6, 6], e: [[6, 5], [5, 1], [4, 3], [3, 1], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 0], 3: [1, 1], 2: [2, 1], 1: [1, 2] } },
  { id: 17, c: [1], fb: [2, 2], e: [[6, 5], [5, 1], [4, 3], [3, 1], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 0], 3: [1, 1], 2: [2, 1], 1: [1, 2] } },
  { id: 18, c: [1], fb: [3, 3], e: [[6, 5], [5, 4], [4, 1], [3, 1], [2, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [0, 2], 3: [1, 2], 2: [2, 2], 1: [1, 3] } },
  { id: 19, c: [5, 4, 1], fb: [6, 6], e: [[6, 5], [6, 4], [3, 2], [2, 1]], p: { 6: [0, 1], 5: [0, 2], 4: [1, 2], 3: [2, 0], 2: [2, 1], 1: [2, 2] } },
  { id: 20, c: [4, 2, 1], fb: [3, 3], e: [[6, 4], [5, 4], [3, 2], [3, 1]], p: { 6: [0, 0], 5: [1, 0], 4: [0, 1], 3: [2, 0], 2: [2, 1], 1: [3, 1] } },
  { id: 21, c: [5, 4, 2, 1], fb: [3, 3], e: [[6, 5], [6, 4], [3, 2], [3, 1]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [2, 0], 2: [2, 1], 1: [3, 1] } },
  { id: 22, c: [5, 4, 3, 1], fb: [6, 6], e: [[6, 5], [6, 4], [6, 3], [2, 1]], p: { 6: [1, 0], 5: [0, 1], 4: [1, 1], 3: [2, 1], 2: [3, 0], 1: [3, 1] } },
  { id: 23, c: [5, 4, 2, 1], fb: [6, 6], e: [[6, 5], [6, 4], [3, 2]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [2, 0], 2: [2, 1], 1: [3, 1] } },
  { id: 24, c: [5, 4, 3, 2, 1], fb: [6, 6], e: [[6, 5], [6, 4], [6, 3]], p: { 6: [1, 0], 5: [0, 1], 4: [1, 1], 3: [2, 1], 2: [3, 1], 1: [4, 1] } },
  { id: 25, c: [5, 4, 3, 2, 1], fb: [6, 6], e: [[6, 5], [6, 4]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [2, 1], 2: [3, 1], 1: [4, 1] } },
  { id: 26, c: [4, 2, 1], fb: [6, 6], e: [[6, 4], [5, 4], [3, 2]], p: { 6: [0, 0], 5: [1, 0], 4: [0, 1], 3: [2, 0], 2: [2, 1], 1: [3, 1] } },
  { id: 27, c: [4, 2, 1], fb: [3, 3], e: [[6, 4], [5, 4], [3, 2]], p: { 6: [0, 0], 5: [1, 0], 4: [0, 1], 3: [2, 0], 2: [2, 1], 1: [3, 1] } },
  { id: 28, c: [6, 3, 1], fb: [5, 5], e: [[5, 4], [4, 3], [2, 1]], p: { 6: [0, 2], 5: [1, 0], 4: [1, 1], 3: [1, 2], 2: [2, 1], 1: [2, 2] } },
  { id: 29, c: [5, 3, 2, 1], fb: [6, 6], e: [[6, 5], [4, 3]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 0], 3: [1, 1], 2: [2, 1], 1: [3, 1] } },
  { id: 30, c: [6, 3, 2, 1], fb: [5, 5], e: [[5, 4], [4, 3]], p: { 6: [0, 2], 5: [1, 0], 4: [1, 1], 3: [1, 2], 2: [2, 2], 1: [3, 2] } },
  { id: 31, c: [5, 4, 3, 2, 1], fb: [6, 6], e: [[6, 5]], p: { 6: [0, 0], 5: [0, 1], 4: [1, 1], 3: [2, 1], 2: [3, 1], 1: [4, 1] } },
  { id: 32, c: [6, 5, 4, 3, 2, 1], fb: [6, 6], e: [], p: { 6: [0, 0], 5: [1, 0], 4: [2, 0], 3: [3, 0], 2: [4, 0], 1: [5, 0] } },
];

function renderAlgDiagram(algNum: number, w: number, h: number, isMini: boolean): SVGSVGElement {
  const alg = DX7_ALGS[Math.max(0, Math.min(31, Math.round(algNum) - 1))] ?? DX7_ALGS[0];
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  svg.setAttribute('viewBox', `0 0 ${w} ${h}`);
  svg.classList.add('xd7-alg-svg');

  const coords = Object.values(alg.p);
  const maxC = Math.max(...coords.map((v) => v[0]));
  const maxR = Math.max(...coords.map((v) => v[1]));
  const padL = isMini ? 4 : 8;
  const padR = isMini ? 7 : 10;
  const padT = isMini ? 4 : 6;
  const padB = isMini ? 4 : 6;
  const availW = w - padL - padR;
  const availH = h - padT - padB;
  const bh = isMini ? Math.min(13, Math.max(9, Math.floor((availH - maxR * 3) / (maxR + 1)))) : Math.min(15, Math.max(10, Math.floor((availH - maxR * 3) / (maxR + 1))));
  const bw = isMini ? Math.min(20, Math.max(13, Math.floor((availW - maxC * 4) / (maxC + 1)))) : Math.min(22, Math.max(15, Math.floor((availW - maxC * 4) / (maxC + 1))));
  const xStep = maxC === 0 ? 0 : Math.min(Math.max(bw + 5, Math.floor(bw * 1.5)), (availW - bw) / maxC);
  const yStep = maxR === 0 ? 0 : Math.min(Math.floor(bh * 1.45), (availH - bh) / maxR);
  const usedW = maxC * xStep + bw;
  const usedH = maxR * yStep + bh;
  const cx0 = padL + (availW - usedW) / 2 + bw / 2;
  const cy0 = padT + (availH - usedH) + bh / 2;

  const pt = (op: number): [number, number] => {
    const [c, r] = alg.p[op] ?? [0, 0];
    return [Math.round(cx0 + c * xStep), Math.round(cy0 + r * yStep)];
  };

  let markup = '';
  const busY = h - (isMini ? 2 : 3);
  const cPts = alg.c.map(pt).sort((a, b) => a[0] - b[0]);
  if (cPts.length > 1) {
    markup += `<line x1="${cPts[0][0]}" y1="${busY}" x2="${cPts[cPts.length - 1][0]}" y2="${busY}" stroke="#10b981" stroke-width="${isMini ? 1.35 : 1.7}" />`;
  }
  for (const c of alg.c) {
    const [x, y] = pt(c);
    markup += `<line x1="${x}" y1="${Math.round(y + bh / 2)}" x2="${x}" y2="${busY}" stroke="#10b981" stroke-width="${isMini ? 1.25 : 1.5}" />`;
  }
  for (const [src, dst] of alg.e) {
    const [x1, y1] = pt(src);
    const [x2, y2] = pt(dst);
    const sy = Math.round(y1 + bh / 2);
    const dy = Math.round(y2 - bh / 2);
    if (Math.abs(x1 - x2) <= 1) {
      markup += `<line x1="${x1}" y1="${sy}" x2="${x2}" y2="${dy}" stroke="#5eead4" stroke-width="${isMini ? 1.3 : 1.5}" />`;
    } else {
      const my = Math.round((sy + dy) / 2);
      markup += `<polyline points="${x1},${sy} ${x1},${my} ${x2},${my} ${x2},${dy}" fill="none" stroke="#5eead4" stroke-width="${isMini ? 1.2 : 1.4}" />`;
    }
  }
  if (alg.fb) {
    const [fs, fd] = alg.fb;
    const [x1, y1] = pt(fs);
    const [x2, y2] = pt(fd);
    const sx = Math.round(x1 + bw / 2);
    const rx = Math.round(Math.max(x1, x2) + bw / 2 + (isMini ? 4 : 5));
    const ty = Math.round(y2 - bh / 2 - (isMini ? 2.5 : 3));
    markup += `<polyline points="${sx},${y1} ${rx},${y1} ${rx},${ty} ${x2},${ty} ${x2},${Math.round(y2 - bh / 2)}" fill="none" stroke="#f59e0b" stroke-width="${isMini ? 1.2 : 1.5}" />`;
  }

  const cSet = new Set(alg.c);
  const fs = isMini ? Math.min(10, Math.max(8, bh - 1.5)) : Math.min(11, Math.max(8.5, bh - 2));
  for (let op = 1; op <= 6; op++) {
    const [x, y] = pt(op);
    const isC = cSet.has(op);
    const rx = Math.round(x - bw / 2);
    const ry = Math.round(y - bh / 2);
    markup += `<rect x="${rx}" y="${ry}" width="${bw}" height="${bh}" rx="2" fill="${isC ? '#10b981' : '#0f2b23'}" stroke="${isC ? '#a7f3d0' : '#34d399'}" stroke-width="${isMini ? 1.1 : 1.3}" />`;
    markup += `<text x="${x}" y="${Math.round(y + fs * 0.36)}" text-anchor="middle" font-size="${fs}" font-weight="800" fill="${isC ? '#021c12' : '#ffffff'}">${op}</text>`;
  }

  svg.innerHTML = markup;
  return svg;
}

export function renderXd7Panel(meta: InstrumentMeta, onRerender: () => void): HTMLElement {
  const root = el('div', 'hw-chassis theme-xd7');
  root.appendChild(createPanelHeader(meta, onRerender));

  const chassis = el('div', 'xd7-faceplate');

  // Top Header: Dark umber faceplate + 16x2 Backlit Green LCD + Integrated OLED Algorithm Selector
  const topSection = el('div', 'xd7-top-deck');

  const brand = el('div', 'xd7-brand-box');
  brand.innerHTML =
    '<div class="dx-logo">Yahaha XD7</div><div class="dx-sub">DIGITAL PROGRAMMABLE FM · YM21280 6-OPERATOR</div>';

  const lcd = el('div', 'xd7-lcd');
  const revVal = String(audioEngine.getParam(ID, 'revision', 'mk1_12bit'));
  let selectedOp = 1;

  const lcdLine1 = el('div', 'xd7-lcd-line');
  const lcdLine2 = el('div', 'xd7-lcd-line');

  // Integrated OLED Unit + Prev/Next & Foreground 4x4 Picker Trigger
  const algUnit = el('div', 'xd7-alg-unit');
  const algCanvas = el('div', 'xd7-alg-box');
  algCanvas.title = 'Kliknij aby otworzyć graficzną listę 32 algorytmów FM';

  const algBar = el('div', 'xd7-alg-bar');
  const algPrevBtn = el('button', 'xd7-alg-step-btn', '◀') as HTMLButtonElement;
  algPrevBtn.type = 'button';
  algPrevBtn.title = 'Poprzedni algorytm FM (-1)';
  const algPickBtn = el('button', 'xd7-alg-pick-btn') as HTMLButtonElement;
  algPickBtn.type = 'button';
  algPickBtn.title = 'Rozwiń graficzną siatkę algorytmów FM (4×4)';
  const algNextBtn = el('button', 'xd7-alg-step-btn', '▶') as HTMLButtonElement;
  algNextBtn.type = 'button';
  algNextBtn.title = 'Następny algorytm FM (+1)';
  algBar.append(algPrevBtn, algPickBtn, algNextBtn);
  algUnit.append(algCanvas, algBar);

  // Foreground Floating 4x4 Algorithm Picker Overlay (collapsed by default)
  let popOpen = false;
  let popBank = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5))) > 16 ? 1 : 0;
  let popoverEl: HTMLElement | null = null;
  let cleanupListeners: (() => void) | null = null;

  const closePopover = () => {
    popOpen = false;
    algPickBtn.classList.remove('is-open');
    algPickBtn.setAttribute('aria-expanded', 'false');
    if (popoverEl) {
      popoverEl.remove();
      popoverEl = null;
    }
    if (cleanupListeners) {
      cleanupListeners();
      cleanupListeners = null;
    }
  };

  const setAlgorithm = (nextAlg: number) => {
    const clamped = Math.max(1, Math.min(32, Math.round(nextAlg)));
    audioEngine.setParam(ID, 'algorithm', clamped);
    popBank = clamped > 16 ? 1 : 0;
    updateLcd();
  };

  const renderPopoverContents = () => {
    if (!popoverEl) return;
    const curAlg = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
    popoverEl.innerHTML = '';

    const hdr = el('div', 'xd7-alg-pop-hdr');
    hdr.appendChild(el('span', 'xd7-alg-pop-title', 'FM TOPOLOGY (32 ALGS)'));
    const bankTabs = el('div', 'xd7-alg-bank-tabs');
    const b1 = el('button', `xd7-alg-bank-btn${popBank === 0 ? ' is-active' : ''}`, 'ALG 01–16') as HTMLButtonElement;
    b1.type = 'button';
    b1.addEventListener('click', (e) => {
      e.stopPropagation();
      popBank = 0;
      renderPopoverContents();
    });
    const b2 = el('button', `xd7-alg-bank-btn${popBank === 1 ? ' is-active' : ''}`, 'ALG 17–32') as HTMLButtonElement;
    b2.type = 'button';
    b2.addEventListener('click', (e) => {
      e.stopPropagation();
      popBank = 1;
      renderPopoverContents();
    });
    const closeBtn = el('button', 'xd7-alg-close-btn', '×') as HTMLButtonElement;
    closeBtn.type = 'button';
    closeBtn.title = 'Zamknij listę';
    closeBtn.addEventListener('click', (e) => {
      e.stopPropagation();
      closePopover();
    });
    bankTabs.append(b1, b2, closeBtn);
    hdr.appendChild(bankTabs);

    const grid = el('div', 'xd7-alg-grid');
    const start = popBank === 0 ? 1 : 17;
    for (let id = start; id < start + 16; id++) {
      const tile = el('button', `xd7-alg-tile${id === curAlg ? ' is-selected' : ''}`) as HTMLButtonElement;
      tile.type = 'button';
      tile.title = `Algorytm FM #${id} (nośniki: ${DX7_ALGS[id - 1].c.join(', ')})`;
      const num = el('span', 'xd7-alg-tile-num', String(id).padStart(2, '0'));
      const svg = renderAlgDiagram(id, 96, 58, true);
      tile.append(num, svg);
      tile.addEventListener('click', (e) => {
        e.stopPropagation();
        setAlgorithm(id);
        closePopover();
      });
      grid.appendChild(tile);
    }

    popoverEl.append(hdr, grid);
  };

  const positionPopover = () => {
    if (!popoverEl || !algUnit.isConnected) return;
    const rect = algUnit.getBoundingClientRect();
    const popW = Math.min(448, window.innerWidth - 16);
    const popH = 340;
    let left = Math.min(rect.right - popW, window.innerWidth - popW - 8);
    left = Math.max(8, left);
    let top = rect.bottom + 6;
    if (top + popH > window.innerHeight - 8) {
      top = Math.max(8, rect.top - popH - 6);
    }
    popoverEl.style.left = `${Math.round(left)}px`;
    popoverEl.style.top = `${Math.round(top)}px`;
  };

  const openPopover = () => {
    closePopover();
    popOpen = true;
    const curAlg = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
    popBank = curAlg > 16 ? 1 : 0;

    popoverEl = el('div', 'xd7-alg-popover');
    renderPopoverContents();
    document.body.appendChild(popoverEl);
    positionPopover();

    algPickBtn.classList.add('is-open');
    algPickBtn.setAttribute('aria-expanded', 'true');

    const onDocDown = (e: PointerEvent) => {
      const target = e.target as Node | null;
      if (!target) return;
      if (popoverEl?.contains(target) || algUnit.contains(target)) return;
      closePopover();
    };
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        closePopover();
      } else if (popOpen && (e.key === 'ArrowLeft' || e.key === 'ArrowRight')) {
        const cur = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
        const next = e.key === 'ArrowRight' ? (cur >= 32 ? 1 : cur + 1) : (cur <= 1 ? 32 : cur - 1);
        setAlgorithm(next);
        renderPopoverContents();
      }
    };
    const onResize = () => positionPopover();
    window.addEventListener('pointerdown', onDocDown, true);
    window.addEventListener('keydown', onKeyDown, true);
    window.addEventListener('resize', onResize);
    cleanupListeners = () => {
      window.removeEventListener('pointerdown', onDocDown, true);
      window.removeEventListener('keydown', onKeyDown, true);
      window.removeEventListener('resize', onResize);
    };
  };

  const togglePopover = () => {
    if (popOpen) closePopover();
    else openPopover();
  };

  algCanvas.addEventListener('click', togglePopover);
  algPickBtn.addEventListener('click', togglePopover);
  algPrevBtn.addEventListener('click', () => {
    const cur = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
    setAlgorithm(cur <= 1 ? 32 : cur - 1);
    if (popOpen) renderPopoverContents();
  });
  algNextBtn.addEventListener('click', () => {
    const cur = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
    setAlgorithm(cur >= 32 ? 1 : cur + 1);
    if (popOpen) renderPopoverContents();
  });

  const updateLcd = () => {
    const a = Math.max(1, Math.min(32, Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)))));
    const fb = Math.round(Number(audioEngine.getParam(ID, 'feedback', 6)));
    const lvl = Math.round(Number(audioEngine.getParam(ID, `op${selectedOp}.level`, 99)));
    const ratio = Number(audioEngine.getParam(ID, `op${selectedOp}.ratio`, 1));
    const dac = revVal === 'mk1_12bit' ? '12-BIT BA9221' : '16-BIT CLEAN ';
    lcdLine1.textContent = `ALG:${String(a).padStart(2, '0')}  FB:${fb}  DAC:${dac}`;
    lcdLine2.textContent = `OP${selectedOp}  LVL:${String(lvl).padStart(2, '0')}  RATIO:${ratio.toFixed(2)}`;
    algPickBtn.textContent = `ALG ${String(a).padStart(2, '0')} / 32 ▾`;
    algCanvas.innerHTML = '';
    algCanvas.appendChild(renderAlgDiagram(a, 186, 62, false));
    if (popOpen) renderPopoverContents();
  };

  const updateOpTabsUi = () => {
    const algIdx = Math.max(0, Math.min(31, Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5))) - 1));
    const alg = DX7_ALGS[algIdx] ?? DX7_ALGS[0];
    opButtons.forEach((btn, idx) => {
      const op = idx + 1;
      const isCar = alg.c.includes(op);
      const targets = alg.e.filter(([src]) => src === op).map(([, dst]) => dst);
      const hasFb = Boolean(alg.fb && alg.fb[0] === op);
      btn.textContent = `OP ${op} · ${isCar ? 'CAR' : 'MOD'}`;
      btn.classList.toggle('is-selected', op === selectedOp);
      btn.title = isCar
        ? `Operator ${op}: CARRIER (bezpośrednio słyszalny sygnał wyjściowy${hasFb ? ', + Feedback' : ''})`
        : `Operator ${op}: MODULATOR (zmienia barwę/brzmienie → OP ${targets.join(', OP ') || '?'}${hasFb ? ', + Feedback' : ''})`;
    });
  };

  let mountedOnce = false;
  const unsubParam = audioEngine.onParamChange((instId, key) => {
    if (root.isConnected) mountedOnce = true;
    else if (mountedOnce) {
      closePopover();
      unsubParam?.();
      return;
    }
    if (instId !== ID) return;
    if (key === 'algorithm' || key === 'feedback' || key.startsWith(`op${selectedOp}.`)) {
      updateLcd();
    }
    if (key === 'algorithm') {
      updateOpTabsUi();
    }
  });

  lcd.append(lcdLine1, lcdLine2);

  // Global FM Controls (ALGORITHM rotary knob integrated directly into OLED + picker bar)
  const globalBox = el('div', 'xd7-global-box');
  globalBox.append(
    createKnob({
      id: ID,
      param: 'feedback',
      label: 'FEEDBACK',
      tooltip: 'FEEDBACK (0–7): Sprzężenie zwrotne modulatora — niskie delikatnie ociepla, 5–7 dodaje szorstkości, brudu lub metalicznego szumu FM.',
      min: 0,
      max: 7,
      step: 1,
      defaultValue: 6,
      style: 'fx',
      accent: '#2ec4b6',
      format: (v) => String(Math.round(v)),
      onChange: (v) => {
        audioEngine.setParam(ID, 'feedback', v);
        updateLcd();
      },
    }),
    createKnob({
      id: ID,
      param: 'transpose',
      label: 'TRANSPOSE',
      tooltip: 'TRANSPOSE (-24..+24 półtonów): Przesuwa wysokość całego instrumentu.',
      min: -24,
      max: 24,
      step: 1,
      defaultValue: 0,
      bipolar: true,
      style: 'fx',
      size: 'sm',
      format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}`,
    }),
    createKnobWithSync({
      id: ID,
      param: 'lfoSpeed',
      syncParam: 'lfoSync',
      label: 'LFO SPD',
      tooltip: 'LFO SPD: Prędkość modulacji LFO (vibrato / tremolo). Przycisk SYNC synchronizuje z tempem BPM.',
      min: 0,
      max: 99,
      step: 1,
      defaultValue: 34,
      style: 'fx',
      size: 'sm',
      format: (v) => fmtPeriodHz(0.08, 350, v / 99),
    }),
    createKnob({
      id: ID,
      param: 'lfoPmd',
      label: 'PITCH MOD',
      tooltip: 'PITCH MOD (oryg. LFO PMD): Głębokość vibrato — jak mocno LFO faluje wysokością dźwięku.',
      min: 0,
      max: 99,
      step: 1,
      defaultValue: 4,
      style: 'fx',
      size: 'sm',
    }),
    createKnob({
      id: ID,
      param: 'lfoAmd',
      label: 'AMP MOD',
      tooltip: 'AMP MOD (oryg. LFO AMD): Głębokość tremolo — jak mocno LFO faluje głośnością nośników (Carriers).',
      min: 0,
      max: 99,
      step: 1,
      defaultValue: 0,
      style: 'fx',
      size: 'sm',
    }),
    createSelector({
      id: ID,
      param: 'lfoWave',
      label: 'LFO WAVE',
      options: [
        { value: 'tri', label: '△' },
        { value: 'sine', label: '∿' },
        { value: 'saw', label: '⋀╲' },
        { value: 'square', label: '⊓' },
        { value: 'sh', label: 'S&H' },
      ],
      defaultValue: 'tri',
    })
  );

  topSection.append(brand, lcd, globalBox, algUnit);
  chassis.appendChild(topSection);

  // Bottom Deck: Turquoise/Olive Membrane Operator Selectors + Per-Op Editor + Dedicated Precision Volume Column
  const mainRow = el('div', 'xd7-main-row');
  const opDeck = el('div', 'xd7-op-deck');

  const opTabs = el('div', 'xd7-membrane-bar');
  const opEditorHost = el('div', 'xd7-op-editor');
  const opButtons: HTMLButtonElement[] = [];

  const renderEgSvg = (pfx: string): SVGSVGElement => {
    const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
    svg.setAttribute('viewBox', '0 0 204 32');
    svg.classList.add('xd7-eg-svg');

    const getV = (k: string, fb: number) => Math.max(0, Math.min(99, Number(audioEngine.getParam(ID, `${pfx}${k}`, fb))));
    const r1 = getV('r1', 95);
    const r2 = getV('r2', 55);
    const r3 = getV('r3', 35);
    const r4 = getV('r4', 65);
    const l1 = getV('l1', 99);
    const l2 = getV('l2', 85);
    const l3 = getV('l3', 60);
    const l4 = getV('l4', 0);

    // Rate 99 = fastest/shortest segment, Rate 0 = slowest/longest segment
    const segLen = (r: number) => 6 + ((99 - r) / 99) * 30;
    const raw1 = segLen(r1);
    const raw2 = segLen(r2);
    const raw3 = segLen(r3);
    const preScale = 122 / Math.max(1, raw1 + raw2 + raw3);
    const x0 = 6;
    const x1 = x0 + raw1 * preScale;
    const x2 = x1 + raw2 * preScale;
    const x3 = x2 + raw3 * preScale; // start of Sustain hold
    const xHoldEnd = 152;
    const x4 = xHoldEnd + segLen(r4) * 1.18;

    const toY = (lvl: number) => 27 - (lvl / 99) * 21;
    const y0 = toY(l4);
    const y1 = toY(l1);
    const y2 = toY(l2);
    const y3 = toY(l3);
    const y4 = toY(l4);

    const pts = `${x0.toFixed(1)},${y0.toFixed(1)} ${x1.toFixed(1)},${y1.toFixed(1)} ${x2.toFixed(1)},${y2.toFixed(1)} ${x3.toFixed(1)},${y3.toFixed(1)} ${xHoldEnd},${y3.toFixed(1)} ${x4.toFixed(1)},${y4.toFixed(1)}`;
    const fillPts = `${x0.toFixed(1)},29 ${pts} ${x4.toFixed(1)},29`;

    svg.innerHTML =
      `<line x1="6" y1="27" x2="198" y2="27" stroke="rgba(148,163,184,0.22)" stroke-width="1" />` +
      `<line x1="${xHoldEnd}" y1="3" x2="${xHoldEnd}" y2="29" stroke="rgba(245,158,11,0.55)" stroke-width="1" stroke-dasharray="2 2" />` +
      `<polygon points="${fillPts}" fill="rgba(46,196,182,0.16)" />` +
      `<polyline points="${pts}" fill="none" stroke="#2ec4b6" stroke-width="1.7" stroke-linejoin="round" stroke-linecap="round" />` +
      `<circle cx="${x1.toFixed(1)}" cy="${y1.toFixed(1)}" r="2.2" fill="#5eead4" />` +
      `<circle cx="${x2.toFixed(1)}" cy="${y2.toFixed(1)}" r="2.2" fill="#5eead4" />` +
      `<circle cx="${x3.toFixed(1)}" cy="${y3.toFixed(1)}" r="2.2" fill="#fde047" />` +
      `<circle cx="${x4.toFixed(1)}" cy="${y4.toFixed(1)}" r="2.2" fill="#f59e0b" />`;
    return svg;
  };

  const renderOpEditor = () => {
    opEditorHost.innerHTML = '';
    const pfx = `op${selectedOp}.`;
    const algIdx = Math.max(0, Math.min(31, Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5))) - 1));
    const alg = DX7_ALGS[algIdx] ?? DX7_ALGS[0];
    const isCarrier = alg.c.includes(selectedOp);
    const targets = alg.e.filter(([src]) => src === selectedOp).map(([, dst]) => dst);
    const hasFb = Boolean(alg.fb && alg.fb[0] === selectedOp);

    const head = el('div', 'xd7-op-head');
    const roleDesc = isCarrier
      ? `CARRIER — SŁYSZALNY WYJŚCIOWY TON${hasFb ? ' · +FEEDBACK' : ''}`
      : `MODULATOR — KSZTAŁTUJE BARWĘ FM → OP ${targets.join(', OP ') || '?'}${hasFb ? ' · +FEEDBACK' : ''}`;
    head.appendChild(el('span', 'xd7-op-badge', `OPERATOR ${selectedOp} (${roleDesc})`));
    head.appendChild(
      createSwitch({
        id: ID,
        param: `${pfx}on`,
        label: `OP ${selectedOp} ACTIVE`,
        defaultValue: true,
        variant: 'led-amber',
      })
    );

    const body = el('div', 'xd7-op-body');

    // Left Card: Tone & Pitch & Velocity (2x2)
    const toneCard = el('div', 'xd7-op-tone-card');
    toneCard.appendChild(el('div', 'xd7-subcard-title', 'TON / DYNAMIKA'));
    const toneGrid = el('div', 'xd7-op-tone-grid');
    toneGrid.append(
      createKnob({
        id: ID,
        param: `${pfx}level`,
        label: 'OUT LEVEL',
        tooltip: isCarrier
          ? 'OUT LEVEL (0–99): Głośność tego Carriera w finalnym dźwięku.'
          : 'OUT LEVEL (0–99): Siła modulacji FM — im wyższa, tym ostrzejsza i bogatsza w alikwoty barwa.',
        min: 0,
        max: 99,
        step: 1,
        defaultValue: 99,
        size: 'md',
        style: 'fx',
        accent: '#2ec4b6',
        onChange: (v) => {
          audioEngine.setParam(ID, `${pfx}level`, v);
          updateLcd();
        },
      }),
      createKnob({
        id: ID,
        param: `${pfx}ratio`,
        label: 'FREQ RATIO',
        tooltip: 'FREQ RATIO (0.50–16.00×): Mnożnik częstotliwości nuty. 1.00/2.00/3.00 = brzmienie harmoniczne; ułamki (np. 1.41, 3.17) = metaliczne dzwonki FM.',
        min: 0.5,
        max: 16,
        step: 0.05,
        defaultValue: 1,
        size: 'md',
        style: 'fx',
        accent: '#2ec4b6',
        format: (v) => v.toFixed(2),
        onChange: (v) => {
          audioEngine.setParam(ID, `${pfx}ratio`, v);
          updateLcd();
        },
      }),
      createKnob({
        id: ID,
        param: `${pfx}detune`,
        label: 'DETUNE',
        tooltip: 'DETUNE (-7..+7): Mikro-odstrojenie operatora od reszty (tworzy ruch i efekt chorusa FM).',
        min: -7,
        max: 7,
        step: 1,
        defaultValue: 0,
        bipolar: true,
        style: 'fx',
        size: 'md',
        format: (v) => `${v >= 0 ? '+' : ''}${Math.round(v)}`,
      }),
      createKnob({
        id: ID,
        param: `${pfx}velSens`,
        label: 'VEL SENS',
        tooltip: 'VEL SENS (0–7): Wrażliwość na siłę uderzenia w klawisz (Velocity). 0 = brak dynamiki, 7 = mocniejsze uderzenie mocno podbija głośność / jasność.',
        min: 0,
        max: 7,
        step: 1,
        defaultValue: 2,
        style: 'fx',
        size: 'md',
      })
    );
    toneCard.appendChild(toneGrid);

    // Right Card: 4-Stage Paired Envelope Generator + Live SVG Graph
    const egCard = el('div', 'xd7-op-eg-card');
    const egHdr = el('div', 'xd7-eg-hdr');
    egHdr.appendChild(el('div', 'xd7-subcard-title', 'OBWIEDNIA EG · R = PRĘDKOŚĆ (99=SZYBKO) · L = POZIOM'));
    const egGraphHost = el('div', 'xd7-eg-graph-host');
    const refreshEgGraph = () => {
      egGraphHost.innerHTML = '';
      egGraphHost.appendChild(renderEgSvg(pfx));
    };
    refreshEgGraph();
    egHdr.appendChild(egGraphHost);

    const makeStageCol = (
      title: string,
      rateParam: string,
      rateLabel: string,
      rateDefault: number,
      rateTip: string,
      lvlParam: string,
      lvlLabel: string,
      lvlDefault: number,
      lvlTip: string
    ) => {
      const col = el('div', 'xd7-eg-col');
      col.appendChild(el('div', 'xd7-eg-stage', title));
      col.append(
        createKnob({
          id: ID,
          param: `${pfx}${rateParam}`,
          label: rateLabel,
          tooltip: rateTip,
          min: 0,
          max: 99,
          step: 1,
          defaultValue: rateDefault,
          style: 'fx',
          size: 'sm',
          onChange: (v) => {
            audioEngine.setParam(ID, `${pfx}${rateParam}`, v);
            refreshEgGraph();
          },
        }),
        createKnob({
          id: ID,
          param: `${pfx}${lvlParam}`,
          label: lvlLabel,
          tooltip: lvlTip,
          min: 0,
          max: 99,
          step: 1,
          defaultValue: lvlDefault,
          style: 'fx',
          size: 'sm',
          accent: '#38bdf8',
          onChange: (v) => {
            audioEngine.setParam(ID, `${pfx}${lvlParam}`, v);
            refreshEgGraph();
          },
        })
      );
      return col;
    };

    const egCols = el('div', 'xd7-eg-cols');
    egCols.append(
      makeStageCol(
        '1 · ATAK',
        'r1',
        'R1 SPD',
        95,
        'EG R1 (Rate 1 — Prędkość Ataku): Jak szybko po wciśnięciu klawisza operator osiąga L1 (99 = natychmiast, 0 = wolno).',
        'l1',
        'L1 PEAK',
        99,
        'EG L1 (Level 1 — Szczyt Ataku): Docelowy poziom głośności/barwy po ataku R1.'
      ),
      makeStageCol(
        '2 · OPAD 1',
        'r2',
        'R2 SPD',
        55,
        'EG R2 (Rate 2 — Prędkość 1. Opadania): Jak szybko po szczycie L1 poziom schodzi do progu L2 (99 = szybko, 0 = wolno).',
        'l2',
        'L2 BRK',
        85,
        'EG L2 (Level 2 — Próg Pośredni): Poziom po pierwszym opadnięciu — idealny do kliku / wybrzmienia ataku.'
      ),
      makeStageCol(
        '3 · PODTRZ',
        'r3',
        'R3 SPD',
        35,
        'EG R3 (Rate 3 — Prędkość do Sustain): Jak szybko podczas trzymania klawisza poziom przechodzi z L2 do L3.',
        'l3',
        'L3 SUST',
        60,
        'EG L3 (Level 3 — Sustain / Podtrzymanie): Poziom trzymany przy wciśniętym klawiszu (0 = wygasa samo, 99 = gra stale).'
      ),
      makeStageCol(
        '4 · ZANIK',
        'r4',
        'R4 SPD',
        65,
        'EG R4 (Rate 4 — Prędkość Release): Jak szybko po puszczeniu klawisza dźwięk spada do L4 (99 = ucięcie, 20–40 = długi ogon).',
        'l4',
        'L4 END',
        0,
        'EG L4 (Level 4 — Poziom Końcowy): Poziom spoczynku po puszczeniu klawisza (zwykle 0 = pełna cisza).'
      )
    );

    const unsubEgGraph = audioEngine.onParamChange((instId, key) => {
      if (!egGraphHost.isConnected) {
        unsubEgGraph();
        return;
      }
      if (instId === ID && key.startsWith(pfx)) {
        refreshEgGraph();
      }
    });

    egCard.append(egHdr, egCols);
    body.append(toneCard, egCard);
    opEditorHost.append(head, body);
  };

  let lastKnownAlg = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
  audioEngine.onParamChange((instId, key) => {
    if (!root.isConnected && !opEditorHost.isConnected) return;
    if (instId === ID && key === 'algorithm') {
      const nextA = Math.round(Number(audioEngine.getParam(ID, 'algorithm', 5)));
      if (nextA !== lastKnownAlg) {
        lastKnownAlg = nextA;
        updateOpTabsUi();
        renderOpEditor();
      }
    }
  });

  for (let op = 1; op <= 6; op++) {
    const b = el('button', `xd7-mem-btn ${op <= 3 ? 'is-teal' : 'is-olive'}`, `OP ${op}`) as HTMLButtonElement;
    if (op === selectedOp) b.classList.add('is-selected');
    b.addEventListener('click', () => {
      selectedOp = op;
      updateOpTabsUi();
      renderOpEditor();
      updateLcd();
    });
    opButtons.push(b);
    opTabs.appendChild(b);
  }

  updateOpTabsUi();
  updateLcd();
  renderOpEditor();
  opDeck.append(opTabs, opEditorHost);

  const volCol = el('div', 'xd7-vol-col');
  volCol.appendChild(
    createFader({
      id: ID,
      param: 'masterVol',
      label: 'VOLUME',
      min: 0,
      max: 1,
      step: 0.002,
      defaultValue: 0.78,
      style: 'xd7',
      heightPx: 186,
    })
  );

  mainRow.append(opDeck, volCol);
  chassis.appendChild(mainRow);
  root.appendChild(chassis);
  return root;
}
