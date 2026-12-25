import { audioEngine, type MeterMap } from '../audio/engine.ts';
import { INSTRUMENTS } from '../state/instruments.ts';
import { themeManager } from '../state/themeRegistry.ts';
import { bindRangeRandomization, createKnob, el, isMultiSelectClick, openPopupDecimalEditor, syncRangeTrackVisual } from './controls.ts';
import { setBtnIconLabel } from './icons.ts';
import { multiSelectManager } from './multiSelect.ts';

export function createMixerView(onSelectInstrument?: (id: string) => void): HTMLElement {
  const wrap = el('section', 'studio-mixer-dock is-hidden');

  const hdr = el('div', 'mixer-header');
  const titleGroup = el('div', 'mixer-title-group');
  titleGroup.appendChild(el('span', 'fx-rack-badge', 'VST MULTI-OUT MIXER'));
  titleGroup.appendChild(
    el('span', 'mixer-title', '14 KANAŁÓW STEREO + NIEZALEŻNE SZYNY WYJŚCIOWE (BUS 1–14 / OUT 1–28)')
  );

  const masterQuick = el('div', 'mixer-master-quick');
  const unmuteAllBtn = el('button', 'mixer-util-btn') as HTMLButtonElement;
  setBtnIconLabel(unmuteAllBtn, 'speaker', 'WŁĄCZ WSZYSTKIE', 12);
  unmuteAllBtn.addEventListener('click', () => {
    for (const inst of INSTRUMENTS) {
      audioEngine.setChannelOutput(inst.id, true);
      audioEngine.setChannelSolo(inst.id, false);
    }
  });
  masterQuick.appendChild(unmuteAllBtn);

  hdr.append(titleGroup, masterQuick);
  wrap.appendChild(hdr);

  const stripsGrid = el('div', 'mixer-strips-grid');

  type StripRefs = {
    id: string;
    strip: HTMLElement;
    muteBtn: HTMLButtonElement;
    soloBtn: HTMLButtonElement;
    gainSlider: HTMLInputElement;
    gainVal: HTMLButtonElement;
    meterFillL: HTMLElement;
    meterFillR: HTMLElement;
  };
  const stripMap = new Map<string, StripRefs>();

  for (let idx = 0; idx < INSTRUMENTS.length; idx++) {
    const inst = INSTRUMENTS[idx];
    const chState = audioEngine.getChannelState(inst.id);
    const vstLabel = `OUT ${idx * 2 + 1}-${idx * 2 + 2}`;

    const strip = el('div', 'mixer-strip');
    strip.style.setProperty('--strip-accent', inst.accentColor);

    const busTag = el('div', 'mixer-bus-tag', vstLabel);
    busTag.title = `Dedykowana para wyjść VST / WebAudio Worklet output[${idx + 1}]`;

    const nameBtn = el('button', 'mixer-ch-name', inst.parodyName.replace(/^Vintage |^Ladder |^Analog Poly |^Analog Poly |^Dual-SK |^6-Op FM /i, '')) as HTMLButtonElement;
    nameBtn.title = `Przejdź do ${inst.parodyName}`;
    nameBtn.addEventListener('click', () => onSelectInstrument?.(inst.id));

    const panKnob = createKnob({
      modTargetId: `mixer.${inst.id}.pan`,
      label: 'PAN',
      min: -1,
      max: 1,
      defaultValue: 0,
      value: chState.pan,
      bipolar: true,
      size: 'sm',
      style: 'fx',
      format: (v) => (Math.abs(v) < 0.08 ? 'C' : v < 0 ? `L${Math.round(-v * 100)}` : `R${Math.round(v * 100)}`),
      onChange: (v) => audioEngine.setChannelPan(inst.id, v),
    });

    const faderArea = el('div', 'mixer-fader-area');

    const meterWrap = el('div', 'mixer-meter-pair');
    const trackL = el('div', 'mixer-meter-col');
    const meterFillL = el('div', 'mixer-meter-fill');
    trackL.appendChild(meterFillL);
    const trackR = el('div', 'mixer-meter-col');
    const meterFillR = el('div', 'mixer-meter-fill');
    trackR.appendChild(meterFillR);
    meterWrap.append(trackL, trackR);

    const gainSlider = el('input', 'mixer-gain-slider') as HTMLInputElement;
    gainSlider.type = 'range';
    gainSlider.min = '0';
    gainSlider.max = '1.5';
    gainSlider.step = '0.002';
    gainSlider.value = String(chState.gain);
    gainSlider.title = 'Poziom wyjściowy kanału (0–150%) · PPM = wpisz/losuj/moduluj · Środkowy klik = losuj · Ctrl+Klik = MULTI';
    syncRangeTrackVisual(gainSlider, inst.accentColor);
    const doRandomizeGain = () => {
      const rnd = Number((0.15 + Math.random() * 1.1).toFixed(3));
      gainSlider.value = String(rnd);
      syncRangeTrackVisual(gainSlider, inst.accentColor);
      audioEngine.setChannelGain(inst.id, rnd);
      themeManager.notifyParamTouched(`${inst.parodyName} VOL`, `${Math.round(rnd * 100)}%`, inst.id);
      return rnd;
    };
    gainSlider.addEventListener('pointerdown', (e) => {
      if (isMultiSelectClick(e)) {
        e.preventDefault();
        multiSelectManager.toggleSelected(`mixer.${inst.id}.gain`);
      }
    });
    gainSlider.addEventListener('input', () => {
      syncRangeTrackVisual(gainSlider, inst.accentColor);
      audioEngine.setChannelGain(inst.id, Number(gainSlider.value));
    });
    bindRangeRandomization(gainSlider, doRandomizeGain);

    faderArea.append(meterWrap, gainSlider);

    const gainVal = el('button', 'mixer-gain-val', `${Math.round(chState.gain * 100)}%`) as HTMLButtonElement;
    gainVal.type = 'button';
    gainVal.title = 'Kliknij aby wpisać poziom klawiaturą lub przypisać makro / Velocity / ModWheel';

    const openGainEditor = () => {
      openPopupDecimalEditor(gainVal, {
        min: 0,
        max: 1.5,
        step: 0.002,
        isPercentMode: true,
        percentScale: 100,
        modTargetId: `mixer.${inst.id}.gain`,
        label: `${inst.parodyName} GAIN`,
        getCurrent: () => audioEngine.getChannelState(inst.id).gain,
        onCommit: (next) => {
          audioEngine.setChannelGain(inst.id, Math.max(0, Math.min(1.5, next)));
        },
        onRandomize: doRandomizeGain,
      });
    };
    gainVal.addEventListener('click', openGainEditor);
    gainSlider.addEventListener('contextmenu', (e) => {
      e.preventDefault();
      if (e.ctrlKey && !e.shiftKey && !e.altKey) return;
      openGainEditor();
    });
    gainSlider.addEventListener('keydown', (e) => {
      if (e.key === 'Enter') {
        e.preventDefault();
        openGainEditor();
      }
    });

    multiSelectManager.register({
      key: `mixer.${inst.id}.gain`,
      label: `${inst.parodyName} VOL`,
      modTargetId: `mixer.${inst.id}.gain`,
      element: faderArea,
      randomize: doRandomizeGain,
    });

    const btnRow = el('div', 'mixer-ms-row');
    const muteBtn = el('button', 'mixer-mute-btn') as HTMLButtonElement;
    muteBtn.addEventListener('click', () => {
      const cur = audioEngine.getChannelState(inst.id).outputEnabled;
      audioEngine.setChannelOutput(inst.id, !cur);
    });

    const soloBtn = el('button', 'mixer-solo-btn', 'S') as HTMLButtonElement;
    soloBtn.title = 'Solo';
    soloBtn.addEventListener('click', () => {
      const cur = audioEngine.getChannelState(inst.id).solo;
      audioEngine.setChannelSolo(inst.id, !cur);
    });

    btnRow.append(muteBtn, soloBtn);
    strip.append(busTag, nameBtn, panKnob, faderArea, gainVal, btnRow);
    stripsGrid.appendChild(strip);

    stripMap.set(inst.id, {
      id: inst.id,
      strip,
      muteBtn,
      soloBtn,
      gainSlider,
      gainVal,
      meterFillL,
      meterFillR,
    });
  }

  wrap.appendChild(stripsGrid);

  const syncChannels = () => {
    stripMap.forEach((refs, id) => {
      const st = audioEngine.getChannelState(id);
      const rts = audioEngine.getActiveRoutesForTarget(`mixer.${id}.gain`);
      const effGain = rts.length > 0 ? audioEngine.getEffectiveModValue(`mixer.${id}.gain`, st.gain) : st.gain;
      refs.muteBtn.classList.toggle('is-muted', !st.outputEnabled);
      refs.muteBtn.textContent = st.outputEnabled ? 'OUT' : 'MUTE';
      refs.soloBtn.classList.toggle('is-solo', st.solo);
      refs.gainVal.textContent = `${Math.round(effGain * 100)}%`;
      refs.gainVal.classList.toggle('is-modulated', rts.length > 0);
      if (document.activeElement !== refs.gainSlider) {
        refs.gainSlider.value = String(effGain);
        syncRangeTrackVisual(refs.gainSlider);
      }
      refs.strip.classList.toggle('is-muted', !st.outputEnabled);
    });
  };
  syncChannels();

  const unsubCh = audioEngine.onChannelsChange(() => {
    if (!wrap.isConnected) {
      unsubCh();
      return;
    }
    syncChannels();
  });
  const unsubModMix = audioEngine.onModChange(() => {
    if (!wrap.isConnected) {
      unsubModMix();
      return;
    }
    syncChannels();
  });

  const unsubMeters = audioEngine.onMeters((meters: MeterMap) => {
    if (!wrap.isConnected) {
      unsubMeters();
      return;
    }
    stripMap.forEach((refs, id) => {
      const m = meters[id];
      if (!m) return;
      const pctL = Math.min(100, Math.round(Math.pow(m.peakL, 0.55) * 100));
      const pctR = Math.min(100, Math.round(Math.pow(m.peakR, 0.55) * 100));
      refs.meterFillL.style.height = `${pctL}%`;
      refs.meterFillR.style.height = `${pctR}%`;
      refs.meterFillL.classList.toggle('is-hot', m.peakL > 0.88);
      refs.meterFillR.classList.toggle('is-hot', m.peakR > 0.88);
    });
  });

  return wrap;
}
