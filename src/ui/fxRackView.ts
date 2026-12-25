import { audioEngine } from '../audio/engine.ts';
import { createDefaultFxState } from '../dsp/fx/masterRack.ts';
import { INSTRUMENTS } from '../state/instruments.ts';
import { createKnob, createKnobWithSync, createSelect, createSwitch, el } from './controls.ts';
import { fmtPeriodHz } from './timeFormat.ts';

export interface FxRackController {
  element: HTMLElement;
  setActiveInstrument: (id: string) => void;
}

type DriveKnobSpec = {
  amountLabel: string;
  amountFmt?: (v: number) => string;
  toneLabel: string;
  toneFmt?: (v: number) => string;
  biasLabel: string;
  biasFmt?: (v: number) => string;
  biasBipolar?: boolean;
};

const DRIVE_CIRCUIT_SPECS: Record<string, DriveKnobSpec> = {
  tape_1073: {
    amountLabel: 'SAT',
    toneLabel: 'SILK HI',
    biasLabel: 'HEAD BMP',
  },
  tar_dist: {
    amountLabel: 'DIST',
    toneLabel: 'FILTER',
    toneFmt: (v) => `${Math.round(700 + Math.pow(1 - v, 1.6) * 10800)}Hz`,
    biasLabel: 'RUETZ',
  },
  ivanez_808: {
    amountLabel: 'DRIVE',
    toneLabel: 'TONE',
    biasLabel: 'CLEAN',
  },
  big_muv: {
    amountLabel: 'SUSTAIN',
    toneLabel: 'TONE',
    biasLabel: 'MIDS',
  },
  gross_dsv: {
    amountLabel: 'DIST',
    toneLabel: 'TONE',
    biasLabel: 'ASYM',
  },
  alone_ventaur: {
    amountLabel: 'GAIN',
    toneLabel: 'TREBLE',
    biasLabel: 'HEADRM',
  },
  vuzz_face: {
    amountLabel: 'FUZZ',
    toneLabel: 'HI-CUT',
    biasLabel: 'BATT V',
    biasFmt: (v) => `${(2.0 + v * 7.0).toFixed(1)}V`,
  },
  gross_hmv: {
    amountLabel: 'DIST',
    toneLabel: 'CHNSAW',
    biasLabel: 'LOW EQ',
  },
  tube_amp: {
    amountLabel: 'PREAMP',
    toneLabel: 'WARMTH',
    biasLabel: 'BIAS',
    biasBipolar: true,
    biasFmt: (v) => `${v >= 0.5 ? '+' : ''}${Math.round((v - 0.5) * 200)}%`,
  },
  west_fold: {
    amountLabel: 'FOLDS',
    amountFmt: (v) => `${(1 + v * 4.5).toFixed(1)}x`,
    toneLabel: 'LPF',
    biasLabel: 'SYMM',
    biasBipolar: true,
    biasFmt: (v) => `${v >= 0.5 ? '+' : ''}${Math.round((v - 0.5) * 200)}%`,
  },
  vpc60_12: {
    amountLabel: 'BITS',
    amountFmt: (v) => `${Math.max(5, Math.round(16 - v * 11))}b`,
    toneLabel: 'CLOCK',
    biasLabel: 'JITTER',
  },
};

const DRIVE_SUBNOTES: Record<string, string> = {
  tape_1073: '1073 Inductor + V-Reel Flux',
  tar_dist: 'LM308 Slew + 1N914 + Ruetz',
  ivanez_808: '720Hz Mid Split + Diode Clip',
  big_muv: '4-Stage BJT + Tilt Tonestack',
  gross_dsv: 'BA6144 Si/Ge Asym Hard Clip',
  alone_ventaur: 'Dual-Gang Clean + 1N34A Ge',
  vuzz_face: 'Dual AC128 + Voltage Starve',
  gross_hmv: '87Hz + 1.2kHz Gyrator EQ',
  tube_amp: '12AX7 Triode + Trafo Sag',
  west_fold: '5-Stage Wavefolder',
  vpc60_12: '12-Bit ADC + Clock Jitter',
};

const MOD_SUBNOTES: Record<string, string> = {
  chorus: 'GROSS CE-V / MN3009 BBD',
  dimension_v: 'VDD-320 Spatial Matrix',
  ensemble: 'Volina 3-Phase 120°',
  vutron_2phase: 'Moot Ron 6+6 Opto Phaser',
  small_stone_vaser: '4-Stage OTA Phaser',
  flanger: 'VXR V117 BBD Flanger',
};

const DELAY_SUBNOTES: Record<string, string> = {
  space_vibe_201: 'Space Vibe 3-Head Tape Echo',
  memory_van_vvd: 'VVD MN3005 Analog BBD',
  p3_evoplex: 'V3 JFET Tape Preamp',
  duck_2290: '2290 Dynamic Duck',
  oil_container: 'Rotating Oil Container',
  digital: 'Clean repeats / FDBK max 95%',
};

const REVERB_SUBNOTES: Record<string, string> = {
  hall_224: '224 Concert Hall + 8-Tap ER',
  plate_140: '140 Steel Plate',
  spring_tank_3: '3-Spring Mechanical Tank',
  vrs_room: 'VRS Wood Room',
  shimmer_verb: '+12st Shimmer',
};

const MASTER_SUBNOTES: Record<string, string> = {
  console_4000v: '4000V Console EQ',
  vqp1a_tube: 'VQP1A Tube',
  eq_550v: '550 Proportion V',
  vbus_vca: 'V-Bus VCA Glue',
  lava_opto: 'LA-VA Dual Opto',
  v176_fet: 'V176 Fast FET',
};

export function createFxRackView(): FxRackController {
  const rack = el('section', 'master-fx-rack is-hidden');
  let mode: 'channel' | 'global' = 'channel';
  let currentInstId = 'modelv';

  const topBar = el('div', 'fx-rack-header');
  const titleWrap = el('div', 'fx-rack-title-wrap');
  const badgeEl = el('span', 'fx-rack-badge', 'INSTRUMENT FX');
  const titleEl = el('span', 'fx-rack-title');

  const targetSwitch = el('div', 'fx-target-switch');
  const btnChannel = el('button', 'fx-target-btn is-active') as HTMLButtonElement;
  btnChannel.type = 'button';
  const btnMaster = el('button', 'fx-target-btn', 'MASTER BUS') as HTMLButtonElement;
  btnMaster.type = 'button';
  const btnReset = el('button', 'fx-target-btn is-reset', 'DRY / BYPASS') as HTMLButtonElement;
  btnReset.type = 'button';

  targetSwitch.append(btnChannel, btnMaster, btnReset);
  titleWrap.append(badgeEl, titleEl, targetSwitch);

  const scopeWrap = el('div', 'fx-scope-wrap');
  const canvas = el('canvas', 'fx-scope-canvas') as HTMLCanvasElement;
  canvas.width = 180;
  canvas.height = 28;
  scopeWrap.appendChild(canvas);

  topBar.append(titleWrap, scopeWrap);
  rack.appendChild(topBar);

  const modules = el('div', 'fx-modules-grid');
  rack.appendChild(modules);

  const getActiveState = () =>
    mode === 'channel' ? audioEngine.getChannelFxState(currentInstId) : audioEngine.fxState;

  const getFxScopeId = () => (mode === 'channel' ? `fx.${currentInstId}` : 'fx.global');

  const setFx = (key: string, val: number | string | boolean) => {
    if (mode === 'channel') {
      audioEngine.setChannelFxParam(currentInstId, key, val);
    } else {
      audioEngine.setFxParam(key, val);
    }
  };

  const renderModules = () => {
    modules.innerHTML = '';
    const st = getActiveState();
    const fxScopeId = getFxScopeId();
    const meta = INSTRUMENTS.find((i) => i.id === currentInstId);
    const shortName = (meta?.parodyName ?? currentInstId).toUpperCase();

    btnChannel.textContent = 'PER-INST';
    btnChannel.classList.toggle('is-active', mode === 'channel');
    btnMaster.classList.toggle('is-active', mode === 'global');

    if (mode === 'channel') {
      badgeEl.textContent = 'INSERT FX';
      titleEl.textContent = `FX CHAIN · ${shortName}`;
    } else {
      badgeEl.textContent = 'MASTER BUS';
      titleEl.textContent = 'MASTER FX RACK';
    }

    const numVal = (key: string, fallback: number) =>
      typeof st[key] === 'number' ? Number(st[key]) : fallback;
    const strVal = (key: string, fallback: string) =>
      typeof st[key] === 'string' ? String(st[key]) : fallback;
    const boolVal = (key: string, fallback: boolean) =>
      typeof st[key] === 'boolean' ? Boolean(st[key]) : fallback;

    const makeFxKnob = (
      key: string,
      label: string,
      min: number,
      max: number,
      def: number,
      format?: (v: number) => string,
      bipolar = false
    ) =>
      createKnob({
        id: fxScopeId,
        param: key,
        modTargetId: `${fxScopeId}.${key}`,
        label,
        value: numVal(key, def),
        min,
        max,
        defaultValue: def,
        bipolar,
        format,
        onChange: (val) => setFx(key, val),
      });

    const makeFxSyncedKnob = (
      key: string,
      syncKey: string,
      syncKind: 'rate' | 'delay',
      label: string,
      min: number,
      max: number,
      def: number,
      format?: (v: number) => string
    ) =>
      createKnobWithSync({
        id: fxScopeId,
        param: key,
        syncParam: syncKey,
        syncKind,
        syncValue: boolVal(syncKey, false),
        modTargetId: `${fxScopeId}.${key}`,
        label,
        value: numVal(key, def),
        min,
        max,
        defaultValue: def,
        format,
        onChange: (val) => setFx(key, val),
        onSyncChange: (next) => setFx(syncKey, next),
      });

    // 1. DRIVE / DISTORTION (11 Circuits + Unique Circuit Knobs)
    let curDrvModel = strVal('driveModel', 'tape_1073');
    const driveMod = el('div', 'fx-module');
    const driveHead = el('div', 'fx-mod-head');
    const drvSub = el('span', 'fx-subnote', DRIVE_SUBNOTES[curDrvModel] ?? DRIVE_SUBNOTES.tape_1073);
    driveHead.append(
      el('span', 'fx-mod-title', '1. DRIVE / DIST'),
      createSwitch({
        label: 'ON',
        value: boolVal('driveEnabled', false),
        onChange: (v) => setFx('driveEnabled', v),
      })
    );
    const driveRow = el('div', 'fx-knobs-row is-grid-2');
    const rebuildDriveKnobs = () => {
      driveRow.innerHTML = '';
      const spec = DRIVE_CIRCUIT_SPECS[curDrvModel] ?? DRIVE_CIRCUIT_SPECS.tape_1073;
      driveRow.append(
        makeFxKnob('driveAmount', spec.amountLabel, 0, 1, 0.18, spec.amountFmt),
        makeFxKnob('driveTone', spec.toneLabel, 0, 1, 0.65, spec.toneFmt),
        makeFxKnob('driveBias', spec.biasLabel, 0, 1, 0.5, spec.biasFmt, Boolean(spec.biasBipolar)),
        makeFxKnob('driveMix', 'MIX', 0, 1, 0.45)
      );
    };
    const drvSelRow = el('div', 'fx-model-row');
    drvSelRow.appendChild(
      createSelect({
        label: '',
        value: curDrvModel,
        options: [
          { label: '1073 Vape', value: 'tape_1073' },
          { label: 'TAR', value: 'tar_dist' },
          { label: 'I-Banana VS-808', value: 'ivanez_808' },
          { label: 'Large Muffin', value: 'big_muv' },
          { label: 'GROSS DS-V', value: 'gross_dsv' },
          { label: 'Clown Ventaur', value: 'alone_ventaur' },
          { label: 'Vuzz Face Ge', value: 'vuzz_face' },
          { label: 'GROSS HM-V', value: 'gross_hmv' },
          { label: '12AX7 Tube', value: 'tube_amp' },
          { label: 'Wavefolder', value: 'west_fold' },
          { label: 'VPC60 12-Bit', value: 'vpc60_12' },
        ],
        onChange: (v) => {
          curDrvModel = String(v);
          setFx('driveModel', v);
          drvSub.textContent = DRIVE_SUBNOTES[curDrvModel] ?? '';
          rebuildDriveKnobs();
        },
      })
    );
    rebuildDriveKnobs();
    driveMod.append(driveHead, drvSelRow, drvSub, driveRow);

    // 2. MODULATION
    const modM = strVal('modMode', 'chorus');
    const modMod = el('div', 'fx-module');
    const modHead = el('div', 'fx-mod-head');
    const modSub = el('span', 'fx-subnote', MOD_SUBNOTES[modM] ?? MOD_SUBNOTES.chorus);
    modHead.append(
      el('span', 'fx-mod-title', '2. MODULATION'),
      createSwitch({
        label: 'ON',
        value: boolVal('modEnabled', false),
        onChange: (v) => setFx('modEnabled', v),
      })
    );
    const modSelRow = el('div', 'fx-model-row');
    modSelRow.appendChild(
      createSelect({
        label: '',
        value: modM,
        options: [
          { label: 'GROSS CE-V Chorus', value: 'chorus' },
          { label: 'Dimension V', value: 'dimension_v' },
          { label: 'Volina Ensemble', value: 'ensemble' },
          { label: 'Moot Ron 2Phase', value: 'vutron_2phase' },
          { label: 'Pebble Vaser', value: 'small_stone_vaser' },
          { label: 'VXR V117 Flanger', value: 'flanger' },
        ],
        onChange: (v) => {
          setFx('modMode', v);
          modSub.textContent = MOD_SUBNOTES[String(v)] ?? '';
        },
      })
    );
    const modRow = el('div', 'fx-knobs-row is-grid-2');
    modRow.append(
      makeFxSyncedKnob('modRate', 'modRateSync', 'rate', 'RATE', 0, 1, 0.28, (v) => fmtPeriodHz(0.06, 110, v)),
      makeFxKnob('modDepth', 'DEPTH', 0, 1, 0.45),
      makeFxKnob('modFeedback', 'RES/FB', 0, 0.92, 0.35),
      makeFxKnob('modMix', 'MIX', 0, 1, 0.45)
    );
    modMod.append(modHead, modSelRow, modSub, modRow);

    // 3. DELAY
    let curDlyModel = strVal('delayModel', 'space_vibe_201');
    const delayMod = el('div', 'fx-module is-wide');
    const delayHead = el('div', 'fx-mod-head');
    const delaySub = el('span', 'fx-subnote', DELAY_SUBNOTES[curDlyModel] ?? DELAY_SUBNOTES.space_vibe_201);
    delayHead.append(
      el('span', 'fx-mod-title', '3. DELAY'),
      createSwitch({
        label: 'ON',
        value: boolVal('delayEnabled', false),
        onChange: (v) => setFx('delayEnabled', v),
      }),
      createSwitch({
        label: 'PONG',
        value: boolVal('delayPingPong', true),
        onChange: (v) => setFx('delayPingPong', v),
      })
    );
    const delayRow = el('div', 'fx-knobs-row is-grid-3');
    const rebuildDelayKnobs = () => {
      delayRow.innerHTML = '';
      delayRow.append(
        makeFxSyncedKnob('delayTimeL', 'delayTimeLSync', 'delay', 'TIME L', 0.01, 1.5, 0.375, (v) => `${Math.round(v * 1000)}ms`),
        makeFxSyncedKnob('delayTimeR', 'delayTimeRSync', 'delay', 'TIME R', 0.01, 1.5, 0.5, (v) => `${Math.round(v * 1000)}ms`),
        makeFxKnob('delayFeedback', 'FDBK', 0, 1.05, 0.38, (v) => `${Math.round((curDlyModel === 'digital' ? Math.min(v, .95) : v) * 100)}%`),
        ...(curDlyModel === 'digital' ? [] : [
        makeFxKnob('delayDamp', 'HI-CUT', 0, 1, 0.55),
        makeFxKnob('delayFlutter', curDlyModel === 'duck_2290' ? 'DUCK' : 'WOW/FLT', 0, 1, 0.18),
        ]),
        makeFxKnob('delayMix', 'MIX', 0, 1, 0.24)
      );
    };
    const delaySelRow = el('div', 'fx-model-row');
    delaySelRow.appendChild(
      createSelect({
        label: '',
        value: curDlyModel,
        options: [
          { label: 'Space Vibe 201', value: 'space_vibe_201' },
          { label: 'Memory Van VVD', value: 'memory_van_vvd' },
          { label: 'V3 Evoplex', value: 'p3_evoplex' },
          { label: '2290 Duck Delay', value: 'duck_2290' },
          { label: 'Oil Container', value: 'oil_container' },
          { label: 'Digital Delay', value: 'digital' },
        ],
        onChange: (v) => {
          curDlyModel = String(v);
          setFx('delayModel', v);
          delaySub.textContent = DELAY_SUBNOTES[curDlyModel] ?? '';
          rebuildDelayKnobs();
        },
      })
    );
    rebuildDelayKnobs();
    delayMod.append(delayHead, delaySelRow, delaySub, delayRow);

    // 4. REVERB
    const revM = strVal('reverbModel', 'hall_224');
    const revMod = el('div', 'fx-module is-wide');
    const revHead = el('div', 'fx-mod-head');
    const revSub = el('span', 'fx-subnote', REVERB_SUBNOTES[revM] ?? REVERB_SUBNOTES.hall_224);
    revHead.append(
      el('span', 'fx-mod-title', '4. REVERB'),
      createSwitch({
        label: 'ON',
        value: boolVal('reverbEnabled', false),
        onChange: (v) => setFx('reverbEnabled', v),
      })
    );
    const revSelRow = el('div', 'fx-model-row');
    revSelRow.appendChild(
      createSelect({
        label: '',
        value: revM,
        options: [
          { label: '224 Concert Hall', value: 'hall_224' },
          { label: '140 Steel Plate', value: 'plate_140' },
          { label: '3-Spring Tank', value: 'spring_tank_3' },
          { label: 'VRS Wood Room', value: 'vrs_room' },
          { label: 'Shimmer', value: 'shimmer_verb' },
        ],
        onChange: (v) => {
          setFx('reverbModel', v);
          revSub.textContent = REVERB_SUBNOTES[String(v)] ?? '';
        },
      })
    );
    const revRow = el('div', 'fx-knobs-row is-grid-3');
    revRow.append(
      makeFxKnob('reverbPreDelay', 'PRE-DLY', 0, 0.25, 0.018, (v) => `${Math.round(v * 1000)}ms`),
      makeFxKnob('reverbSize', 'SIZE', 0.1, 1, 0.62),
      makeFxKnob('reverbDecay', 'DECAY', 0, 1, 0.65, (v) => `${(0.35 + Math.pow(v, 2.1) * 18.0).toFixed(1)}s`),
      makeFxKnob('reverbDamp', 'DAMP', 0, 1, 0.45),
      makeFxKnob('reverbWidth', 'WIDTH', 0, 1, 0.85),
      makeFxKnob('reverbMix', 'MIX', 0, 1, 0.28)
    );
    revMod.append(revHead, revSelRow, revSub, revRow);

    // 5. EQ · COMP · LEVEL
    let curEqM = strVal('eqModel', 'console_4000v');
    let curCompM = strVal('compModel', 'vbus_vca');
    const masterMod = el('div', 'fx-module is-full-row');
    const masterHead = el('div', 'fx-mod-head');
    const masterSub = el('span', 'fx-subnote', `${MASTER_SUBNOTES[curEqM] ?? ''} · ${MASTER_SUBNOTES[curCompM] ?? ''}`);
    masterHead.append(
      el('span', 'fx-mod-title', '5. EQ · COMP · LEVEL'),
      masterSub
    );
    const masterSelRow = el('div', 'fx-model-row fx-dual-sel');
    masterSelRow.append(
      createSelect({
        label: 'EQ',
        value: curEqM,
        options: [
          { label: '4000V Console EQ', value: 'console_4000v' },
          { label: 'VQP1A Tube', value: 'vqp1a_tube' },
          { label: '550 Proportion V', value: 'eq_550v' },
        ],
        onChange: (v) => {
          curEqM = String(v);
          setFx('eqModel', curEqM);
          masterSub.textContent = `${MASTER_SUBNOTES[curEqM] ?? ''} · ${MASTER_SUBNOTES[curCompM] ?? ''}`;
        },
      }),
      createSelect({
        label: 'COMP',
        value: curCompM,
        options: [
          { label: 'V-Bus VCA', value: 'vbus_vca' },
          { label: 'LA-VA Opto Tube', value: 'lava_opto' },
          { label: 'V176 FET Limiter', value: 'v176_fet' },
        ],
        onChange: (v) => {
          curCompM = String(v);
          setFx('compModel', curCompM);
          masterSub.textContent = `${MASTER_SUBNOTES[curEqM] ?? ''} · ${MASTER_SUBNOTES[curCompM] ?? ''}`;
        },
      })
    );
    const masterRow = el('div', 'fx-knobs-row');
    masterRow.append(
      makeFxKnob('eqLowDb', 'LOW EQ', -12, 12, 0.0, (v) => `${v >= 0 ? '+' : ''}${v.toFixed(1)}dB`, true),
      makeFxKnob('eqMidDb', 'MID EQ', -12, 12, 0.0, (v) => `${v >= 0 ? '+' : ''}${v.toFixed(1)}dB`, true),
      makeFxKnob('eqHighDb', 'HIGH EQ', -12, 12, 0.0, (v) => `${v >= 0 ? '+' : ''}${v.toFixed(1)}dB`, true),
      makeFxKnob('compThreshold', 'THRESH', 0.15, 1, 0.78),
      makeFxKnob('compRatio', 'RATIO', 1, 16, 1.0, (v) => (v <= 1.02 ? 'BYPASS' : `${v.toFixed(1)}:1`)),
      makeFxKnob('compMakeup', 'MAKEUP', 0.5, 2.5, 1.0, (v) => `${(20 * Math.log10(Math.max(0.1, v))).toFixed(1)}dB`),
      makeFxKnob('masterGain', mode === 'channel' ? 'CH TRIM' : 'MASTER', 0, 1.5, 1.0)
    );
    const masterBody = el('div', 'fx-master-body');
    masterBody.append(masterSelRow, masterRow);
    masterMod.append(masterHead, masterBody);

    modules.append(driveMod, modMod, delayMod, revMod, masterMod);
  };

  btnChannel.addEventListener('click', () => {
    mode = 'channel';
    renderModules();
  });

  btnMaster.addEventListener('click', () => {
    mode = 'global';
    renderModules();
  });

  btnReset.addEventListener('click', () => {
    const def = createDefaultFxState();
    for (const [k, v] of Object.entries(def)) {
      setFx(k, v);
    }
    renderModules();
  });

  renderModules();

  const ctx2d = canvas.getContext('2d');
  const timeBuf = new Float32Array(1024);
  let rafId = 0;

  const drawScope = () => {
    if (!rack.classList.contains('is-hidden') && ctx2d) {
      const w = canvas.width;
      const h = canvas.height;
      ctx2d.fillStyle = '#050806';
      ctx2d.fillRect(0, 0, w, h);

      ctx2d.strokeStyle = 'rgba(78, 245, 157, 0.16)';
      ctx2d.lineWidth = 1;
      ctx2d.beginPath();
      ctx2d.moveTo(0, h / 2);
      ctx2d.lineTo(w, h / 2);
      ctx2d.stroke();

      const analyser = audioEngine.getAnalyser();
      ctx2d.strokeStyle = '#4ef59d';
      ctx2d.lineWidth = 1.6;
      ctx2d.beginPath();

      if (analyser) {
        analyser.getFloatTimeDomainData(timeBuf);
        let trig = 0;
        for (let i = 1; i < 256; i++) {
          if (timeBuf[i - 1] < 0 && timeBuf[i] >= 0) {
            trig = i;
            break;
          }
        }
        for (let x = 0; x < w; x++) {
          const s = timeBuf[trig + Math.floor((x / w) * 240)] ?? 0;
          const y = h / 2 - Math.max(-1, Math.min(1, s)) * (h * 0.44);
          if (x === 0) ctx2d.moveTo(x, y);
          else ctx2d.lineTo(x, y);
        }
      } else {
        ctx2d.moveTo(0, h / 2);
        ctx2d.lineTo(w, h / 2);
      }
      ctx2d.stroke();
    }
    rafId = requestAnimationFrame(drawScope);
  };
  rafId = requestAnimationFrame(drawScope);

  (rack as unknown as { __stopScope?: () => void }).__stopScope = () => cancelAnimationFrame(rafId);

  return {
    element: rack,
    setActiveInstrument: (id: string) => {
      currentInstId = id;
      if (mode === 'channel') renderModules();
    },
  };
}
