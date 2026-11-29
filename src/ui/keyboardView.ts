import { audioEngine } from '../audio/engine.ts';
import { el } from './controls.ts';
import { setBtnIconLabel, svgIcon } from './icons.ts';
import { createMacroModPanel } from './macroModPanel.ts';
import { multiSelectManager } from './multiSelect.ts';

const NOTE_NAMES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const IS_BLACK = [false, true, false, true, false, false, true, false, true, false, true, false];

// QWERTY mapping (2 rows 2-octave chromatic DAW layout)
const KEY_MAP: Record<string, number> = {
  z: 0, s: 1, x: 2, d: 3, c: 4, v: 5, g: 6, b: 7, h: 8, n: 9, j: 10, m: 11, ',': 12,
  q: 12, '2': 13, w: 14, '3': 15, e: 16, r: 17, '5': 18, t: 19, '6': 20, y: 21, '7': 22, u: 23,
  i: 24, '9': 25, o: 26, '0': 27, p: 28,
};

export type KeyboardMode = 'full' | 'compact' | 'hidden';

export function createKeyboardDock(overlayHost?: HTMLElement): HTMLElement {
  const dock = el('section', 'keyboard-dock mode-compact');
  let baseOctave = 3; // C3 = MIDI 48
  let mode: KeyboardMode = 'compact';

  const toolbar = el('div', 'kbd-toolbar');
  const leftTools = el('div', 'kbd-tools-group');

  // Compact OCT [val] [-] [+] format
  const octGroup = el('div', 'kbd-oct-group');
  octGroup.title = 'Klawiatura PC: [Z–M] dolna oktawa · [Q–P] górna oktawa · Web MIDI aktywne';
  const octTag = el('span', 'kbd-oct-tag', 'OCT');
  const octVal = el('span', 'kbd-oct-val', `${baseOctave}`);
  const octDown = el('button', 'kbd-oct-step', '−') as HTMLButtonElement;
  octDown.type = 'button';
  octDown.title = 'Oktawa w dół';
  const octUp = el('button', 'kbd-oct-step', '+') as HTMLButtonElement;
  octUp.type = 'button';
  octUp.title = 'Oktawa w górę';
  octGroup.append(octTag, octVal, octDown, octUp);

  const panicBtn = el('button', 'kbd-tool-btn is-panic') as HTMLButtonElement;
  panicBtn.type = 'button';
  setBtnIconLabel(panicBtn, 'panic', 'PANIC', 11);
  panicBtn.title = 'All Notes Off (zatrzymaj zawieszone nuty)';

  leftTools.append(octGroup, panicBtn);

  // Right Tools: Safe Multi-Select (Wariant A) + Macro/Velocity/ModWheel Foreground Overlay + 3-state Keyboard View Switcher
  const rightTools = el('div', 'kbd-mode-group');

  const multiBtn = el('button', 'kbd-multi-btn') as HTMLButtonElement;
  multiBtn.type = 'button';
  multiBtn.title = 'Safe Multi-Select (MULTI lub Ctrl+Klik): zaznacz wiele kontrolek, losuj lub przypisz grupowo do Makra / Velocity';

  const macroToggleBtn = el('button', 'kbd-macro-toggle-btn') as HTMLButtonElement;
  macroToggleBtn.type = 'button';
  macroToggleBtn.title = 'Pokaż / schowaj nakładkę Makr, Velocity i przypisań ModWheel na pierwszym planie';

  const resolveMacroOverlayHost = (): HTMLElement | null =>
    overlayHost ?? (dock.closest('.studio-shell') as HTMLElement | null);

  let macroPanelRef: ReturnType<typeof createMacroModPanel> | null = null;
  const syncMacroOverlayPosition = () => {
    const drawer = macroPanelRef?.element;
    if (!drawer || !macroPanelRef?.isOpen()) return;
    const host = resolveMacroOverlayHost();
    if (host && drawer.parentElement !== host) {
      host.appendChild(drawer);
    }
    const dockH = dock.offsetHeight || 58;
    drawer.style.bottom = `${dockH + 10}px`;
  };

  const macroPanel = createMacroModPanel((isOpen) => {
    macroToggleBtn.classList.toggle('is-open', isOpen);
    if (isOpen) {
      syncMacroOverlayPosition();
      requestAnimationFrame(syncMacroOverlayPosition);
    }
  });
  macroPanelRef = macroPanel;

  const initialHost = resolveMacroOverlayHost();
  if (initialHost) {
    initialHost.appendChild(macroPanel.element);
  }

  const syncMacroToggleBadge = () => {
    const cnt = audioEngine.modRoutes.length;
    setBtnIconLabel(macroToggleBtn, 'macro', cnt > 0 ? `MACROS (${cnt})` : 'MACROS', 11);
    macroToggleBtn.classList.toggle('has-routes', cnt > 0);
  };
  macroToggleBtn.addEventListener('click', () => {
    macroPanel.setOpen(!macroPanel.isOpen());
  });
  audioEngine.onModChange(syncMacroToggleBadge);
  window.addEventListener('vibevolt-open-macros', () => macroPanel.setOpen(true));
  syncMacroToggleBadge();

  // Floating Safe Multi-Select Action Bar (fixed over document.body so transform:scale doesn't clip)
  const multiBar = el('div', 'vv-multi-bar is-hidden');
  const multiCountBadge = el('span', 'vv-multi-badge', 'MULTI');
  const multiRndBtn = el('button', 'vv-multi-btn is-rnd', 'LOSUJ') as HTMLButtonElement;
  multiRndBtn.type = 'button';
  const multiMacroBtn = el('button', 'vv-multi-btn', '+ MACRO') as HTMLButtonElement;
  multiMacroBtn.type = 'button';
  const multiVelBtn = el('button', 'vv-multi-btn is-vel', '+ VEL') as HTMLButtonElement;
  multiVelBtn.type = 'button';
  const multiMwBtn = el('button', 'vv-multi-btn is-mw', '+ MW') as HTMLButtonElement;
  multiMwBtn.type = 'button';
  const multiClearBtn = el('button', 'vv-multi-btn is-clear', 'WYCZYŚĆ') as HTMLButtonElement;
  multiClearBtn.type = 'button';
  multiBar.append(multiCountBadge, multiRndBtn, multiMacroBtn, multiVelBtn, multiMwBtn, multiClearBtn);
  document.body.appendChild(multiBar);

  multiRndBtn.addEventListener('click', () => {
    multiSelectManager.randomizeSelected();
  });
  multiMacroBtn.addEventListener('click', () => {
    multiSelectManager.bindSelectedToSource();
  });
  multiVelBtn.addEventListener('click', () => {
    multiSelectManager.bindSelectedToSource('velocity');
  });
  multiMwBtn.addEventListener('click', () => {
    multiSelectManager.bindSelectedToSource('modWheel');
  });
  multiClearBtn.addEventListener('click', () => {
    multiSelectManager.clear();
  });
  multiBtn.addEventListener('click', () => {
    multiSelectManager.toggleMultiMode();
  });

  const positionMultiBar = () => {
    if (multiBar.classList.contains('is-hidden')) return;
    if (!dock.isConnected) {
      multiBar.remove();
      return;
    }
    const tbRect = toolbar.getBoundingClientRect();
    const barW = multiBar.offsetWidth || 420;
    const left = Math.max(8, Math.min(window.innerWidth - barW - 8, tbRect.left + (tbRect.width - barW) / 2));
    const bottom = Math.max(8, window.innerHeight - tbRect.top + 6);
    multiBar.style.left = `${Math.round(left)}px`;
    multiBar.style.bottom = `${Math.round(bottom)}px`;
  };

  const syncMultiUi = () => {
    const on = multiSelectManager.isMultiMode();
    const cnt = multiSelectManager.getSelectedCount();
    const visible = on || cnt > 0;
    multiBtn.textContent = cnt > 0 ? `MULTI (${cnt})` : 'MULTI';
    multiBtn.classList.toggle('is-active', visible);
    multiBtn.classList.toggle('has-selection', cnt > 0);
    multiBar.classList.toggle('is-hidden', !visible);
    multiCountBadge.textContent = cnt > 0
      ? `WYBRANO: ${cnt}`
      : 'KLIKNIJ KONTROLKI LUB CTRL+KLIK';
    const disabled = cnt === 0;
    multiRndBtn.disabled = disabled;
    multiMacroBtn.disabled = disabled;
    multiVelBtn.disabled = disabled;
    multiMwBtn.disabled = disabled;
    positionMultiBar();
  };
  multiSelectManager.onChange(syncMultiUi);
  window.addEventListener('resize', positionMultiBar);
  syncMultiUi();

  rightTools.append(multiBtn, macroToggleBtn);

  rightTools.appendChild(svgIcon('keyboard', 13, 'kbd-mode-icon'));
  rightTools.title = 'Tryb dolnej klawiatury · Klawiatura PC [Z–M] / [Q–P] aktywna zawsze';

  const modeButtons = new Map<KeyboardMode, HTMLButtonElement>();
  const modes: Array<{ id: KeyboardMode; label: string; title: string }> = [
    { id: 'full', label: 'FULL', title: 'Pełna klawiatura 3-oktawowa' },
    { id: 'compact', label: 'MINI', title: 'Kompaktowy pasek małych prostokącików' },
    { id: 'hidden', label: 'HIDE', title: 'Schowaj klawiaturę (QWERTY/MIDI nadal działa)' },
  ];

  const deck = el('div', 'kbd-deck');

  const setMode = (next: KeyboardMode) => {
    mode = next;
    dock.classList.remove('mode-full', 'mode-compact', 'mode-hidden');
    dock.classList.add(`mode-${next}`);
    deck.classList.toggle('is-hidden', next === 'hidden');
    modeButtons.forEach((b, id) => {
      b.classList.toggle('is-active', id === next);
    });
    renderKeys();
    syncMacroOverlayPosition();
    requestAnimationFrame(syncMacroOverlayPosition);
  };

  for (const m of modes) {
    const btn = el('button', 'kbd-mode-btn', m.label) as HTMLButtonElement;
    btn.type = 'button';
    btn.title = m.title;
    btn.addEventListener('click', () => setMode(m.id));
    modeButtons.set(m.id, btn);
    rightTools.appendChild(btn);
  }

  toolbar.append(leftTools, rightTools);

  // Pitch & Mod Wheels
  const wheels = el('div', 'kbd-wheels');

  const makeWheel = (label: string, springReturn: boolean, onVal: (norm: number) => void) => {
    const wWrap = el('div', 'wheel-col');
    const slot = el('div', 'wheel-slot');
    const thumb = el('div', 'wheel-thumb');
    slot.appendChild(thumb);
    wWrap.append(slot, el('div', 'wheel-label', label));

    let norm = 0; // pitch: -1..+1, mod: 0..1
    const render = () => {
      const pct = springReturn ? ((norm + 1) / 2) * 100 : norm * 100;
      thumb.style.bottom = `calc(${pct.toFixed(1)}% - 8px)`;
    };

    let dragging = false;
    const update = (e: PointerEvent) => {
      const rect = slot.getBoundingClientRect();
      const pos = Math.max(0, Math.min(1, 1 - (e.clientY - rect.top) / (rect.height || 1)));
      norm = springReturn ? pos * 2 - 1 : pos;
      render();
      onVal(norm);
    };

    slot.addEventListener('pointerdown', (e) => {
      e.preventDefault();
      dragging = true;
      slot.setPointerCapture(e.pointerId);
      update(e);
    });
    slot.addEventListener('pointermove', (e) => {
      if (dragging) update(e);
    });
    const end = (e: PointerEvent) => {
      if (!dragging) return;
      dragging = false;
      if (slot.hasPointerCapture(e.pointerId)) slot.releasePointerCapture(e.pointerId);
      if (springReturn) {
        norm = 0;
        render();
        onVal(0);
      }
    };
    slot.addEventListener('pointerup', end);
    slot.addEventListener('pointercancel', end);
    render();
    return {
      el: wWrap,
      setNorm: (v: number) => {
        if (dragging) return;
        norm = v;
        render();
      },
    };
  };

  const pitchWheel = makeWheel('PITCH', true, (v) => audioEngine.setPitchBend(v));
  const modWheel = makeWheel('MOD', false, (v) => audioEngine.setModWheel(v));
  wheels.append(pitchWheel.el, modWheel.el);

  audioEngine.onModChange(() => {
    modWheel.setNorm(audioEngine.modWheelValue);
  });
  audioEngine.onStudioStateImport((id) => {
    macroPanel.setActiveInstrument(id);
  });
  const onOpenMacros = () => macroPanel.setOpen(true);
  window.addEventListener('vibevolt-open-macros', onOpenMacros);
  (dock as unknown as { __setActiveInstrument?: (id: string) => void }).__setActiveInstrument = (id: string) => {
    macroPanel.setActiveInstrument(id);
  };

  // Keys container (rendered differently for 'full' piano vs 'compact' mini rectangles)
  const keysWrap = el('div', 'piano-keys');
  const keyElements = new Map<number, HTMLElement>();
  let mouseNote: number | null = null;

  const renderKeys = () => {
    keysWrap.innerHTML = '';
    keyElements.clear();
    octVal.textContent = `${baseOctave}`;
    if (mode === 'hidden') return;

    const startMidi = (baseOctave + 1) * 12; // C3=48 when baseOctave=3
    const totalKeys = 37; // 3 octaves + top C

    if (mode === 'compact') {
      const miniStrip = el('div', 'piano-mini-strip');
      for (let i = 0; i < totalKeys; i++) {
        const midi = startMidi + i;
        const semitone = midi % 12;
        const black = IS_BLACK[semitone];
        const name = `${NOTE_NAMES[semitone]}${Math.floor(midi / 12) - 1}`;
        const cell = el('div', `piano-key piano-mini-rect ${black ? 'is-sharp' : 'is-nat'}`);
        cell.dataset.midi = String(midi);
        cell.title = name;
        if (semitone === 0) {
          cell.appendChild(el('span', 'mini-c-dot', name));
        }
        miniStrip.appendChild(cell);
        keyElements.set(midi, cell);
      }
      keysWrap.appendChild(miniStrip);
      return;
    }

    const whiteKeysContainer = el('div', 'piano-whites');
    const blackKeysOverlay = el('div', 'piano-blacks');
    let whiteCount = 0;

    for (let i = 0; i < totalKeys; i++) {
      const midi = startMidi + i;
      const semitone = midi % 12;
      const black = IS_BLACK[semitone];
      const name = `${NOTE_NAMES[semitone]}${Math.floor(midi / 12) - 1}`;

      if (!black) {
        const key = el('div', 'piano-key is-white');
        key.dataset.midi = String(midi);
        if (semitone === 0) {
          key.appendChild(el('span', 'piano-note-tag', name));
        }
        whiteKeysContainer.appendChild(key);
        keyElements.set(midi, key);
        whiteCount++;
      } else {
        const key = el('div', 'piano-key is-black');
        key.dataset.midi = String(midi);
        key.dataset.whiteIdx = String(whiteCount - 1);
        blackKeysOverlay.appendChild(key);
        keyElements.set(midi, key);
      }
    }

    blackKeysOverlay.querySelectorAll<HTMLElement>('.piano-key.is-black').forEach((bk) => {
      const wIdx = Number(bk.dataset.whiteIdx ?? 0);
      const whiteW = 100 / whiteCount;
      bk.style.left = `calc(${((wIdx + 1) * whiteW).toFixed(4)}% - ${(whiteW * 0.32).toFixed(4)}%)`;
      bk.style.width = `${(whiteW * 0.64).toFixed(4)}%`;
    });

    keysWrap.append(whiteKeysContainer, blackKeysOverlay);
  };

  const triggerNoteStart = (midi: number) => {
    if (mouseNote !== null && mouseNote !== midi) {
      audioEngine.noteOff(mouseNote);
    }
    if (mouseNote !== midi) {
      mouseNote = midi;
      audioEngine.noteOn(midi, audioEngine.velocityValue);
    }
  };

  const triggerNoteEnd = () => {
    if (mouseNote !== null) {
      audioEngine.noteOff(mouseNote);
      mouseNote = null;
    }
  };

  let pointerActive = false;
  keysWrap.addEventListener('pointerdown', (e) => {
    const target = (e.target as HTMLElement).closest<HTMLElement>('.piano-key');
    if (!target) return;
    e.preventDefault();
    pointerActive = true;
    keysWrap.setPointerCapture(e.pointerId);
    triggerNoteStart(Number(target.dataset.midi));
  });

  keysWrap.addEventListener('pointermove', (e) => {
    if (!pointerActive) return;
    const hit = document.elementFromPoint(e.clientX, e.clientY) as HTMLElement | null;
    const key = hit?.closest<HTMLElement>('.piano-key');
    if (key) {
      triggerNoteStart(Number(key.dataset.midi));
    }
  });

  const endPointer = (e: PointerEvent) => {
    if (!pointerActive) return;
    pointerActive = false;
    if (keysWrap.hasPointerCapture(e.pointerId)) keysWrap.releasePointerCapture(e.pointerId);
    triggerNoteEnd();
  };
  keysWrap.addEventListener('pointerup', endPointer);
  keysWrap.addEventListener('pointercancel', endPointer);

  // QWERTY Keyboard Listener (always active regardless of dock visual mode)
  const pressedComputerKeys = new Map<string, number>();
  window.addEventListener('keydown', (e) => {
    if (e.repeat) return;
    const tag = (e.target as HTMLElement)?.tagName;
    if (tag === 'INPUT' || tag === 'SELECT' || tag === 'TEXTAREA') return;
    const k = e.key.toLowerCase();
    if (k in KEY_MAP && !e.ctrlKey && !e.metaKey && !e.altKey) {
      const midi = (baseOctave + 1) * 12 + KEY_MAP[k];
      pressedComputerKeys.set(k, midi);
      audioEngine.noteOn(midi, audioEngine.velocityValue);
    }
  });

  window.addEventListener('keyup', (e) => {
    const k = e.key.toLowerCase();
    const midi = pressedComputerKeys.get(k);
    if (midi !== undefined) {
      pressedComputerKeys.delete(k);
      audioEngine.noteOff(midi);
    }
  });

  // Sync visual key highlights from engine
  audioEngine.onNotesChange((active) => {
    keyElements.forEach((keyEl, midi) => {
      keyEl.classList.toggle('is-pressed', active.has(midi));
    });
  });

  const releaseKeyboardNotes = () => {
    triggerNoteEnd();
    for (const midi of pressedComputerKeys.values()) {
      audioEngine.noteOff(midi);
    }
    pressedComputerKeys.clear();
    audioEngine.releaseActiveNotes();
  };

  octDown.addEventListener('click', () => {
    if (baseOctave > 1) {
      releaseKeyboardNotes();
      baseOctave--;
      renderKeys();
    }
  });
  octUp.addEventListener('click', () => {
    if (baseOctave < 5) {
      releaseKeyboardNotes();
      baseOctave++;
      renderKeys();
    }
  });
  panicBtn.addEventListener('click', () => {
    triggerNoteEnd();
    pressedComputerKeys.clear();
    audioEngine.allNotesOff();
  });

  setMode('compact');
  deck.append(wheels, keysWrap);
  dock.append(toolbar, deck);
  return dock;
}
