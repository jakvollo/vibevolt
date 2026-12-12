import type { SynthPreset, PresetCategory, PresetModRouteSpec } from './presets.ts';

function grid(s: string): boolean[] {
  return s.split('').map((c) => c === 'x' || c === 'X' || c === '1');
}

interface XdOpSpec {
  on?: boolean;
  ratio: number;
  level: number;
  detune?: number;
  velSens?: number;
  r: [number, number, number, number];
  l: [number, number, number, number];
}

function xdPatch(
  name: string,
  category: PresetCategory,
  revision: 'mk1_12bit' | 'mk2_16bit',
  algorithm: number,
  feedback: number,
  lfo: { speed: number; wave?: string; pmd: number; amd: number },
  ops: [XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec, XdOpSpec],
  extra?: {
    masterVol?: number;
    channelFx?: Record<string, number | string | boolean>;
    macros?: { id: number; name?: string; value?: number; visible?: boolean; enabled?: boolean }[];
    modRoutes?: PresetModRouteSpec[];
  },
): SynthPreset {
  const params: Record<string, number | string | boolean> = {
    revision,
    algorithm,
    feedback,
    lfoSpeed: lfo.speed,
    lfoWave: lfo.wave ?? 'tri',
    lfoPmd: lfo.pmd,
    lfoAmd: lfo.amd,
    masterVol: extra?.masterVol ?? 0.68,
  };
  ops.forEach((op, idx) => {
    const k = `op${idx + 1}`;
    params[`${k}.on`] = op.on ?? true;
    params[`${k}.ratio`] = op.ratio;
    params[`${k}.level`] = op.level;
    params[`${k}.detune`] = op.detune ?? 0;
    params[`${k}.velSens`] = op.velSens ?? 0;
    params[`${k}.r1`] = op.r[0];
    params[`${k}.r2`] = op.r[1];
    params[`${k}.r3`] = op.r[2];
    params[`${k}.r4`] = op.r[3];
    params[`${k}.l1`] = op.l[0];
    params[`${k}.l2`] = op.l[1];
    params[`${k}.l3`] = op.l[2];
    params[`${k}.l4`] = op.l[3];
  });
  return {
    name,
    category,
    params,
    ...(extra?.channelFx ? { channelFx: extra.channelFx } : {}),
    ...(extra?.macros ? { macros: extra.macros } : {}),
    ...(extra?.modRoutes ? { modRoutes: extra.modRoutes } : {}),
  };
}

export const V435_EXPANSION_PRESETS: Record<string, SynthPreset[]> = {
  // =========================================================================
  // 1. Yahaha XD7 (+12 curated 6-op FM presets, clean operator velSens)
  // =========================================================================
  xd7: [
    xdPatch('Warm Tine E.Piano MkI', 'Keys & Bells', 'mk1_12bit', 5, 4, { speed: 28, wave: 'sine', pmd: 2, amd: 4 }, [
      { ratio: 1, level: 99, velSens: 0, r: [97, 26, 22, 62], l: [99, 82, 0, 0] },
      { ratio: 1, level: 74, velSens: 4, r: [96, 44, 30, 68], l: [99, 60, 0, 0] },
      { ratio: 1, level: 96, detune: 2, velSens: 0, r: [97, 24, 20, 58], l: [99, 84, 0, 0] },
      { ratio: 2, level: 64, detune: -2, velSens: 4, r: [98, 52, 34, 70], l: [99, 44, 0, 0] },
      { ratio: 1, level: 92, detune: -2, velSens: 0, r: [97, 28, 22, 60], l: [99, 78, 0, 0] },
      { ratio: 7, level: 48, velSens: 5, r: [99, 68, 48, 76], l: [99, 28, 0, 0] },
    ], {
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.36, modDepth: 0.42, modMix: 0.34,
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.62, reverbDecay: 0.48, reverbMix: 0.24,
      },
    }),

    xdPatch('Barking Reed 200 FM', 'Keys & Bells', 'mk1_12bit', 5, 5, { speed: 46, wave: 'sine', pmd: 0, amd: 18 }, [
      { ratio: 1, level: 99, velSens: 0, r: [98, 34, 24, 68], l: [99, 80, 10, 0] },
      { ratio: 2, level: 76, velSens: 5, r: [98, 48, 32, 72], l: [99, 66, 0, 0] },
      { ratio: 1, level: 94, detune: 1, velSens: 0, r: [98, 32, 24, 66], l: [99, 76, 8, 0] },
      { ratio: 3, level: 70, velSens: 5, r: [99, 54, 36, 74], l: [99, 52, 0, 0] },
      { ratio: 1, level: 88, detune: -1, velSens: 0, r: [98, 36, 26, 68], l: [99, 70, 0, 0] },
      { ratio: 5, level: 58, velSens: 5, r: [99, 66, 46, 76], l: [99, 34, 0, 0] },
    ], {
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.24, driveTone: 0.56, driveMix: 0.36,
        reverbEnabled: true, reverbModel: 'spring_tank_3', reverbSize: 0.54, reverbDecay: 0.42, reverbMix: 0.20,
      },
    }),

    xdPatch('Celesta Music Box', 'Keys & Bells', 'mk2_16bit', 5, 3, { speed: 20, pmd: 0, amd: 0 }, [
      { ratio: 2, level: 99, velSens: 0, r: [99, 44, 30, 54], l: [99, 72, 0, 0] },
      { ratio: 6, level: 64, velSens: 5, r: [99, 64, 46, 66], l: [99, 34, 0, 0] },
      { ratio: 2, level: 94, detune: 2, velSens: 0, r: [99, 42, 28, 52], l: [99, 68, 0, 0] },
      { ratio: 10, level: 52, velSens: 5, r: [99, 74, 54, 70], l: [99, 22, 0, 0] },
      { ratio: 1, level: 84, velSens: 0, r: [98, 48, 34, 56], l: [99, 60, 0, 0] },
      { ratio: 14, level: 46, velSens: 5, r: [99, 80, 62, 74], l: [99, 14, 0, 0] },
    ], {
      channelFx: {
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.72, reverbDecay: 0.62, reverbMix: 0.34,
      },
    }),

    xdPatch('Motorized Jazz Vibraphone', 'Keys & Bells', 'mk2_16bit', 5, 2, { speed: 40, wave: 'sine', pmd: 0, amd: 26 }, [
      { ratio: 1, level: 99, velSens: 0, r: [99, 30, 22, 46], l: [99, 76, 0, 0] },
      { ratio: 4, level: 68, velSens: 5, r: [99, 68, 48, 66], l: [99, 24, 0, 0] },
      { ratio: 1, level: 92, detune: 1, velSens: 0, r: [99, 28, 20, 44], l: [99, 72, 0, 0] },
      { ratio: 3, level: 54, velSens: 4, r: [99, 72, 52, 68], l: [99, 18, 0, 0] },
      { ratio: 2, level: 74, velSens: 0, r: [99, 44, 32, 52], l: [99, 46, 0, 0] },
      { ratio: 9, level: 42, velSens: 5, r: [99, 84, 68, 76], l: [99, 10, 0, 0] },
    ], {
      channelFx: {
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.68, reverbDecay: 0.56, reverbMix: 0.30,
      },
    }),

    xdPatch('Solid 90s House FM Bass', 'Bass', 'mk1_12bit', 16, 4, { speed: 16, pmd: 0, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [94, 48, 36, 78], l: [99, 86, 54, 0] },
      { ratio: 1, level: 82, velSens: 3, r: [94, 66, 44, 76], l: [99, 58, 12, 0] },
      { ratio: 2, level: 74, velSens: 4, r: [94, 74, 52, 78], l: [99, 38, 0, 0] },
      { ratio: 1, level: 68, velSens: 0, r: [94, 78, 56, 76], l: [99, 30, 0, 0] },
      { ratio: 0.5, level: 80, velSens: 0, r: [94, 54, 38, 74], l: [99, 72, 26, 0] },
      { ratio: 2, level: 70, velSens: 3, r: [94, 70, 48, 76], l: [99, 44, 0, 0] },
    ], {
      masterVol: 0.72,
      channelFx: {
        eqEnabled: true, eqLow: 2.2, eqMid: 0.6, eqHigh: 1.4,
        compEnabled: true, compThreshold: -15, compRatio: 3.4, compAttack: 0.008, compRelease: 0.09,
      },
    }),

    xdPatch('Garage Sub Growl FM', 'Bass', 'mk2_16bit', 1, 5, { speed: 14, pmd: 0, amd: 0 }, [
      { ratio: 0.5, level: 99, velSens: 0, r: [99, 42, 30, 74], l: [99, 92, 78, 0] },
      { ratio: 1, level: 78, velSens: 3, r: [99, 58, 38, 72], l: [99, 68, 28, 0] },
      { ratio: 1, level: 94, detune: 2, velSens: 0, r: [99, 44, 32, 74], l: [99, 86, 68, 0] },
      { ratio: 2, level: 76, velSens: 4, r: [99, 62, 42, 74], l: [99, 56, 18, 0] },
      { ratio: 3, level: 66, velSens: 4, r: [99, 72, 50, 76], l: [99, 34, 0, 0] },
      { ratio: 1, level: 72, detune: -2, velSens: 0, r: [99, 56, 40, 74], l: [99, 62, 24, 0] },
    ], {
      masterVol: 0.70,
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.22, driveTone: 0.46, driveMix: 0.34,
      },
    }),

    xdPatch('Gospel Drawbar Organ', 'Keys & Bells', 'mk2_16bit', 32, 4, { speed: 52, wave: 'sine', pmd: 5, amd: 10 }, [
      { ratio: 0.5, level: 96, velSens: 0, r: [98, 70, 60, 78], l: [99, 96, 95, 0] },
      { ratio: 1, level: 99, velSens: 0, r: [98, 70, 60, 78], l: [99, 98, 96, 0] },
      { ratio: 1.5, level: 92, velSens: 0, r: [98, 70, 60, 78], l: [99, 94, 92, 0] },
      { ratio: 2, level: 90, velSens: 0, r: [98, 70, 60, 78], l: [99, 92, 90, 0] },
      { ratio: 3, level: 88, velSens: 0, r: [99, 78, 62, 80], l: [99, 46, 0, 0] },
      { ratio: 4, level: 80, velSens: 0, r: [98, 70, 60, 78], l: [99, 86, 84, 0] },
    ], {
      masterVol: 0.94,
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.26, driveTone: 0.62, driveMix: 0.38,
        modEnabled: true, modMode: 'chorus', modRate: 0.62, modDepth: 0.54, modMix: 0.40,
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.60, reverbDecay: 0.48, reverbMix: 0.22,
      },
    }),

    xdPatch('Parisian Musette Accordion', 'Keys & Bells', 'mk1_12bit', 5, 6, { speed: 30, wave: 'sine', pmd: 4, amd: 4 }, [
      { ratio: 1, level: 98, detune: -4, velSens: 0, r: [78, 52, 40, 68], l: [99, 94, 90, 0] },
      { ratio: 1, level: 80, detune: -3, velSens: 0, r: [74, 48, 38, 66], l: [99, 86, 78, 0] },
      { ratio: 1, level: 98, detune: 4, velSens: 0, r: [78, 52, 40, 68], l: [99, 94, 90, 0] },
      { ratio: 2, level: 72, detune: 3, velSens: 2, r: [76, 50, 38, 66], l: [99, 82, 72, 0] },
      { ratio: 2, level: 86, detune: 0, velSens: 0, r: [80, 54, 42, 68], l: [99, 88, 82, 0] },
      { ratio: 1, level: 74, detune: 0, velSens: 2, r: [74, 48, 38, 66], l: [99, 80, 70, 0] },
    ], {
      channelFx: {
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.58, reverbDecay: 0.46, reverbMix: 0.26,
      },
    }),

    xdPatch('Bamboo Breath Flute', 'Lead', 'mk2_16bit', 19, 6, { speed: 36, wave: 'sine', pmd: 10, amd: 4 }, [
      { ratio: 1, level: 99, velSens: 0, r: [56, 38, 28, 52], l: [99, 94, 88, 0] },
      { ratio: 2, level: 68, velSens: 3, r: [52, 44, 32, 54], l: [96, 76, 54, 0] },
      { ratio: 1, level: 92, detune: 1, velSens: 0, r: [64, 42, 30, 56], l: [99, 90, 82, 0] },
      { ratio: 1, level: 94, detune: -1, velSens: 0, r: [60, 40, 30, 54], l: [99, 88, 80, 0] },
      { ratio: 1, level: 82, velSens: 0, r: [92, 68, 52, 68], l: [99, 34, 0, 0] },
      { ratio: 3.14, level: 74, velSens: 4, r: [95, 76, 60, 72], l: [99, 20, 0, 0] },
    ], {
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.32, delayTimeR: 0.48, delayFeedback: 0.40, delayMix: 0.24,
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.80, reverbDecay: 0.72, reverbMix: 0.34,
      },
    }),

    xdPatch('Island Steelpan', 'Keys & Bells', 'mk2_16bit', 5, 2, { speed: 28, wave: 'tri', pmd: 4, amd: 0 }, [
      { ratio: 1, level: 99, velSens: 0, r: [99, 58, 38, 62], l: [99, 74, 24, 0] },
      { ratio: 2, detune: 2, level: 86, velSens: 4, r: [99, 66, 44, 66], l: [99, 56, 0, 0] },
      { ratio: 2, detune: -3, level: 88, velSens: 0, r: [99, 60, 40, 62], l: [99, 62, 12, 0] },
      { ratio: 3.01, level: 76, velSens: 5, r: [99, 74, 52, 70], l: [99, 42, 0, 0] },
      { ratio: 1, detune: 3, level: 82, velSens: 0, r: [99, 62, 42, 64], l: [99, 58, 10, 0] },
      { ratio: 5.42, level: 68, velSens: 6, r: [99, 88, 70, 78], l: [99, 14, 0, 0] },
    ], {
      masterVol: 0.72,
      channelFx: {
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.56, reverbDecay: 0.42, reverbMix: 0.22,
      },
    }),

    xdPatch('Cyberpunk FM Arpeggio', 'Arp & Seq', 'mk1_12bit', 5, 7, { speed: 26, wave: 'tri', pmd: 3, amd: 0 }, [
      { ratio: 0.5, level: 96, velSens: 0, r: [99, 52, 34, 60], l: [99, 68, 22, 0] },
      { ratio: 1, detune: 4, level: 92, velSens: 4, r: [99, 62, 42, 64], l: [99, 48, 0, 0] },
      { ratio: 1, detune: -5, level: 94, velSens: 0, r: [99, 54, 36, 60], l: [99, 64, 18, 0] },
      { ratio: 3, detune: 6, level: 84, velSens: 5, r: [99, 70, 48, 68], l: [99, 32, 0, 0] },
      { ratio: 2, detune: -4, level: 82, velSens: 0, r: [99, 58, 40, 62], l: [99, 44, 0, 0] },
      { ratio: 4.02, level: 74, velSens: 6, r: [99, 76, 54, 70], l: [99, 20, 0, 0] },
    ], {
      masterVol: 0.68,
      channelFx: {
        driveEnabled: true, driveModel: 'tape_1073', driveAmount: 0.36, driveTone: 0.62, driveMix: 0.48,
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.1875, delayTimeR: 0.375, delayFeedback: 0.40, delayMix: 0.28,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.58, reverbDecay: 0.40, reverbMix: 0.18,
      },
    }),

    xdPatch('Deep Space Glass Pad', 'Pad', 'mk2_16bit', 19, 4, { speed: 16, wave: 'sine', pmd: 5, amd: 12 }, [
      { ratio: 1, detune: -3, level: 96, velSens: 0, r: [44, 18, 16, 24], l: [99, 90, 82, 0] },
      { ratio: 3, detune: 3, level: 70, velSens: 2, r: [40, 22, 16, 26], l: [94, 68, 40, 0] },
      { ratio: 2, detune: 4, level: 92, velSens: 0, r: [42, 18, 16, 24], l: [99, 86, 78, 0] },
      { ratio: 1, detune: 3, level: 94, velSens: 0, r: [46, 20, 16, 26], l: [99, 88, 80, 0] },
      { ratio: 0.5, detune: -2, level: 88, velSens: 0, r: [48, 22, 18, 24], l: [99, 90, 84, 0] },
      { ratio: 7, detune: -4, level: 54, velSens: 3, r: [36, 20, 16, 28], l: [90, 56, 26, 0] },
    ], {
      channelFx: {
        modEnabled: true, modMode: 'dimension_v', modRate: 0.20, modDepth: 0.56, modMix: 0.44,
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.92, reverbDecay: 0.84, reverbMix: 0.44,
      },
    }),
  ],

  // =========================================================================
  // 2. Minimooo Model V (+4 presets)
  // =========================================================================
  modelv: [
    {
      name: 'Creamy Triangle Sub',
      category: 'Bass',
      params: {
        revision: 'rev2_74', osc1Range: 16, osc1Wave: 'tri', osc1On: true, osc1Vol: 0.95,
        osc2Range: 32, osc2Wave: 'tri', osc2Detune: 0.0, osc2On: true, osc2Vol: 0.48,
        osc3Range: 16, osc3Wave: 'saw', osc3Detune: 0.02, osc3On: true, osc3Vol: 0.16,
        cutoff: 0.34, emphasis: 0.14, contourAmt: 0.22, kbdCtrl1: true,
        fltAttack: 0.004, fltDecay: 0.24, fltSustain: 0.45,
        ampAttack: 0.005, ampDecay: 0.30, ampSustain: 0.90, decaySwitch: true,
        glideOn: true, glide: 0.14, masterVol: 0.72,
      },
    },
    {
      name: 'Funky Clavinet Filter',
      category: 'Keys & Bells',
      params: {
        revision: 'rev2_74', osc1Range: 8, osc1Wave: 'pulse_narrow', osc1On: true, osc1Vol: 0.88,
        osc2Range: 8, osc2Wave: 'saw', osc2Detune: 0.04, osc2On: true, osc2Vol: 0.42,
        osc3On: false, cutoff: 0.32, emphasis: 0.54, contourAmt: 0.78, kbdCtrl1: true,
        fltAttack: 0.002, fltDecay: 0.22, fltSustain: 0.06,
        ampAttack: 0.002, ampDecay: 0.26, ampSustain: 0.04, decaySwitch: false,
        masterVol: 0.68,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'spring_tank_3', reverbSize: 0.48, reverbDecay: 0.36, reverbMix: 0.18,
      },
    },
    {
      name: 'Vintage Flute Vibrato',
      category: 'Lead',
      params: {
        revision: 'rev1_71', osc1Range: 8, osc1Wave: 'tri', osc1On: true, osc1Vol: 0.92,
        osc2Range: 4, osc2Wave: 'tri', osc2Detune: 0.02, osc2On: true, osc2Vol: 0.22,
        osc3On: false, osc3Control: false, oscModOn: true, modMix: 0.18, noiseOn: true, noiseVol: 0.08, noiseType: 'pink',
        cutoff: 0.56, emphasis: 0.20, contourAmt: 0.18, kbdCtrl1: true,
        fltAttack: 0.08, fltDecay: 0.32, fltSustain: 0.78,
        ampAttack: 0.07, ampDecay: 0.30, ampSustain: 0.88, decaySwitch: true,
        glideOn: true, glide: 0.12, masterVol: 0.68,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.30, delayTimeR: 0.45, delayFeedback: 0.36, delayMix: 0.22,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.64, reverbDecay: 0.52, reverbMix: 0.24,
      },
    },
    {
      name: 'Dark Techno Acid Pluck',
      category: 'Arp & Seq',
      params: {
        revision: 'rev2_74', osc1Range: 16, osc1Wave: 'saw', osc1On: true, osc1Vol: 0.92,
        osc2Range: 16, osc2Wave: 'square', osc2Detune: 0.06, osc2On: true, osc2Vol: 0.54,
        osc3On: false, cutoff: 0.24, emphasis: 0.68, contourAmt: 0.84, kbdCtrl1: true,
        fltAttack: 0.002, fltDecay: 0.20, fltSustain: 0.08,
        ampAttack: 0.002, ampDecay: 0.24, ampSustain: 0.10, decaySwitch: false,
        masterVol: 0.68,
      },
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.28, driveTone: 0.54, driveMix: 0.38,
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.48, delayMix: 0.30,
      },
    },
  ],

  // =========================================================================
  // 3. VP-8000 (+4 presets)
  // =========================================================================
  vp8000: [
    {
      name: 'Dreamwave Lush Poly',
      category: 'Pad',
      params: {
        revision: 'vp8000_97', osc1Wave: 'hypersaw', osc1Ctrl1: 0.58, osc1Ctrl2: 0.62,
        osc2Wave: 'saw', osc2Range: 0, osc2Fine: 0.08, oscBalance: 0.42,
        filterType: 'lpf', slope24: true, cutoff: 0.46, resonance: 0.22, keyFollow: 0.68, fltEnvAmt: 0.34,
        fltAttack: 0.42, fltDecay: 0.64, fltSustain: 0.62, fltRelease: 0.66,
        ampAttack: 0.36, ampDecay: 0.58, ampSustain: 0.86, ampRelease: 0.68,
        chorusMix: 0.46, masterVol: 0.65,
      },
      channelFx: {
        modEnabled: true, modMode: 'ensemble', modRate: 0.24, modDepth: 0.48, modMix: 0.36,
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.86, reverbDecay: 0.78, reverbMix: 0.38,
      },
    },
    {
      name: 'Cyberpunk Brass Stab',
      category: 'Brass & Poly',
      params: {
        revision: 'vp8000_97', osc1Wave: 'hypersaw', osc1Ctrl1: 0.66, osc1Ctrl2: 0.72,
        osc2Wave: 'saw', osc2Range: 0, osc2Fine: -0.06, oscBalance: 0.46,
        filterType: 'lpf', slope24: true, cutoff: 0.40, resonance: 0.34, keyFollow: 0.60, fltEnvAmt: 0.74,
        fltAttack: 0.018, fltDecay: 0.34, fltSustain: 0.44, fltRelease: 0.24,
        ampAttack: 0.008, ampDecay: 0.36, ampSustain: 0.74, ampRelease: 0.24,
        unison: true, unisonDetune: 0.38, masterVol: 0.64,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.68, reverbDecay: 0.44, reverbMix: 0.34,
      },
    },
    {
      name: 'Liquid DnB Reese',
      category: 'Bass',
      params: {
        revision: 'vp8000_97', osc1Wave: 'hypersaw', osc1Ctrl1: 0.44, osc1Ctrl2: 0.54,
        osc2Wave: 'saw', osc2Range: -12, osc2Fine: 0.10, oscBalance: 0.52,
        filterType: 'lpf', slope24: true, cutoff: 0.32, resonance: 0.36, keyFollow: 0.42, fltEnvAmt: 0.26,
        fltAttack: 0.06, fltDecay: 0.52, fltSustain: 0.64, fltRelease: 0.30,
        ampAttack: 0.014, ampDecay: 0.44, ampSustain: 0.90, ampRelease: 0.28,
        chorusMix: 0.38, toneBass: 0.68, masterVol: 0.66,
      },
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.22, driveTone: 0.44, driveMix: 0.30,
      },
    },
    {
      name: 'Glassy FM Bell Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'vp8000_97', osc1Wave: 'tri_mod', osc1Ctrl1: 0.42, osc1Ctrl2: 0.36,
        osc2Wave: 'tri', osc2Range: 12, osc2Fine: 0.03, oscBalance: 0.48, xmod: 0.46,
        filterType: 'lpf', slope24: false, cutoff: 0.72, resonance: 0.16, keyFollow: 0.80, fltEnvAmt: 0.42,
        fltAttack: 0.002, fltDecay: 0.42, fltSustain: 0.18, fltRelease: 0.48,
        ampAttack: 0.002, ampDecay: 0.50, ampSustain: 0.14, ampRelease: 0.54,
        masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.28, delayTimeR: 0.42, delayFeedback: 0.40, delayMix: 0.26,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.70, reverbDecay: 0.58, reverbMix: 0.26,
      },
    },
  ],

  // =========================================================================
  // 4. MVS20 (+4 presets)
  // =========================================================================
  mvs20: [
    {
      name: 'Warm Analog Lead K35',
      category: 'Lead',
      params: {
        revision: 'k35_1978', vco1Wave: 'saw', vco1Scale: 8, vco1Level: 0.86,
        vco2Wave: 'saw', vco2Scale: 8, vco2Pitch: 0.05, vco2Level: 0.76,
        hpfCutoff: 0.12, hpfPeak: 0.22, lpfCutoff: 0.52, lpfPeak: 0.42,
        eg2FilterAmt: 0.46, eg2Attack: 0.012, eg2Decay: 0.36, eg2Sustain: 0.68, eg2Release: 0.30,
        mgRate: 0.44, mgPitchAmt: 0.08, portamento: 0.16, masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.30, delayTimeR: 0.45, delayFeedback: 0.40, delayMix: 0.26,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.66, reverbDecay: 0.52, reverbMix: 0.24,
      },
    },
    {
      name: 'Sub-Punch Electro Bass',
      category: 'Bass',
      params: {
        revision: 'k35_1978', vco1Wave: 'tri', vco1Scale: 16, vco1Level: 0.94,
        vco2Wave: 'square', vco2Scale: 16, vco2Pitch: 0.0, vco2Level: 0.52,
        hpfCutoff: 0.18, hpfPeak: 0.46, lpfCutoff: 0.32, lpfPeak: 0.38,
        eg1Attack: 0.002, eg1Release: 0.10, eg1PitchAmt: 0.24,
        eg2FilterAmt: 0.54, eg2Attack: 0.002, eg2Decay: 0.22, eg2Sustain: 0.26, eg2Release: 0.18,
        masterVol: 0.70,
      },
    },
    {
      name: 'Darkwave Choir Pad',
      category: 'Pad',
      params: {
        revision: 'ota_1981', vco1Wave: 'pw', vco1Pw: 0.32, vco1Scale: 8, vco1Level: 0.80,
        vco2Wave: 'saw', vco2Scale: 8, vco2Pitch: 0.08, vco2Level: 0.74,
        hpfCutoff: 0.28, hpfPeak: 0.48, lpfCutoff: 0.54, lpfPeak: 0.46,
        eg2FilterAmt: 0.28, eg2Attack: 0.48, eg2Decay: 0.62, eg2Sustain: 0.80, eg2Release: 0.64,
        mgRate: 0.18, mgFilterAmt: 0.20, masterVol: 0.65,
      },
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.26, modDepth: 0.54, modMix: 0.42,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.84, reverbDecay: 0.74, reverbMix: 0.38,
      },
    },
    {
      name: 'Percussive Modular Pluck',
      category: 'Arp & Seq',
      params: {
        revision: 'k35_1978', vco1Wave: 'saw', vco1Scale: 8, vco1Level: 0.86,
        vco2Wave: 'ring', vco2Scale: 4, vco2Pitch: 0.0, vco2Level: 0.36,
        hpfCutoff: 0.20, hpfPeak: 0.28, lpfCutoff: 0.26, lpfPeak: 0.58,
        eg2FilterAmt: 0.78, eg2Attack: 0.002, eg2Decay: 0.18, eg2Sustain: 0.06, eg2Release: 0.20,
        masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'spring_tank_3', reverbSize: 0.56, reverbDecay: 0.42, reverbMix: 0.24,
      },
    },
  ],

  // =========================================================================
  // 5. Profit-5 (+4 presets)
  // =========================================================================
  profit5: [
    {
      name: 'Warm Analog Electric Piano',
      category: 'Keys & Bells',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: false, oscAPulse: true, oscAPw: 0.44, oscALevel: 0.78,
        oscBFreq: 12, oscBFine: 0.02, oscBTri: true, oscBSaw: false, oscBPulse: false, oscBLevel: 0.44,
        cutoff: 0.42, resonance: 0.18, fltEnvAmt: 0.46, kbdTrack: 0.72,
        fltAttack: 0.003, fltDecay: 0.38, fltSustain: 0.18, fltRelease: 0.42,
        ampAttack: 0.003, ampDecay: 0.52, ampSustain: 0.22, ampRelease: 0.46,
        masterVol: 0.68,
      },
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.32, modDepth: 0.40, modMix: 0.32,
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.60, reverbDecay: 0.46, reverbMix: 0.22,
      },
    },
    {
      name: 'Cinematic Slow Strings',
      category: 'Pad',
      params: {
        revision: 'rev2_ssm2040', oscAFreq: 0, oscASaw: true, oscAPulse: true, oscAPw: 0.36, oscALevel: 0.76,
        oscBFreq: 0, oscBFine: 0.07, oscBSaw: true, oscBTri: false, oscBPulse: false, oscBLevel: 0.74,
        cutoff: 0.52, resonance: 0.16, fltEnvAmt: 0.32, kbdTrack: 0.70,
        fltAttack: 0.58, fltDecay: 0.66, fltSustain: 0.72, fltRelease: 0.72,
        ampAttack: 0.52, ampDecay: 0.60, ampSustain: 0.88, ampRelease: 0.74,
        lfoRate: 0.34, lfoInitialAmt: 0.14, wheelDestPw: true, masterVol: 0.65,
      },
      channelFx: {
        modEnabled: true, modMode: 'dimension_v', modRate: 0.24, modDepth: 0.56, modMix: 0.44,
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.88, reverbDecay: 0.80, reverbMix: 0.40,
      },
    },
    {
      name: 'Punchy Synthpop Bass',
      category: 'Bass',
      params: {
        revision: 'rev3_cem3320', oscAFreq: -12, oscASaw: true, oscAPulse: true, oscAPw: 0.48, oscALevel: 0.86,
        oscBFreq: 0, oscBFine: 0.04, oscBSaw: true, oscBTri: false, oscBPulse: false, oscBLevel: 0.56,
        cutoff: 0.30, resonance: 0.32, fltEnvAmt: 0.72, kbdTrack: 0.52,
        fltAttack: 0.002, fltDecay: 0.22, fltSustain: 0.18, fltRelease: 0.16,
        ampAttack: 0.002, ampDecay: 0.28, ampSustain: 0.68, ampRelease: 0.16,
        unison: true, masterVol: 0.68,
      },
      channelFx: {
        compEnabled: true, compThreshold: -14, compRatio: 3.2, compAttack: 0.008, compRelease: 0.08,
      },
    },
    {
      name: 'Crystal Poly-Mod Pluck',
      category: 'Arp & Seq',
      params: {
        revision: 'rev3_cem3320', oscAFreq: 0, oscASaw: true, oscAPulse: false, oscALevel: 0.84,
        oscBFreq: 12, oscBFine: 0.02, oscBTri: true, oscBSaw: false, oscBLevel: 0.34,
        polyFltEnvAmt: 0.42, polyOscBAmt: 0.30, polyDestFreqA: false, polyDestFilter: true,
        cutoff: 0.36, resonance: 0.38, fltEnvAmt: 0.68, kbdTrack: 0.76,
        fltAttack: 0.002, fltDecay: 0.24, fltSustain: 0.08, fltRelease: 0.30,
        ampAttack: 0.002, ampDecay: 0.30, ampSustain: 0.06, ampRelease: 0.34,
        masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.44, delayMix: 0.30,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.68, reverbDecay: 0.54, reverbMix: 0.24,
      },
    },
  ],

  // =========================================================================
  // 6. Vuno-106 (+4 presets)
  // =========================================================================
  vuno106: [
    {
      name: 'Lo-Fi Dusty Tape Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'vuno106_84', range: 8, sawOn: true, pulseOn: true, subLevel: 0.24,
        pwmMode: 'lfo', pwmAmt: 0.34, lfoRate: 0.26, lfoPitchAmt: 0.05,
        hpfMode: 1, cutoff: 0.46, resonance: 0.22, envAmt: 0.42, kbdTrack: 0.74,
        attack: 0.008, decay: 0.38, sustain: 0.32, release: 0.42,
        chorusMode: '1', bbdNoise: 0.35, masterVol: 0.66,
      },
      channelFx: {
        driveEnabled: true, driveModel: 'tape_sat', driveAmount: 0.24, driveTone: 0.46, driveMix: 0.36,
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.32, delayTimeR: 0.46, delayFeedback: 0.36, delayMix: 0.24,
      },
    },
    {
      name: 'Dreamy Ambient Wash',
      category: 'Pad',
      params: {
        revision: 'vuno106_84', range: 8, sawOn: true, pulseOn: true, subLevel: 0.36,
        pwmMode: 'lfo', pwmAmt: 0.54, lfoRate: 0.16, lfoDelay: 0.30,
        hpfMode: 1, cutoff: 0.44, resonance: 0.18, envAmt: 0.30, kbdTrack: 0.68,
        attack: 0.64, decay: 0.70, sustain: 0.84, release: 0.76,
        chorusMode: '1+2', masterVol: 0.64,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.90, reverbDecay: 0.82, reverbMix: 0.42,
      },
    },
    {
      name: 'Acid House 106 Bass',
      category: 'Bass',
      params: {
        revision: 'vuno106_84', range: 16, sawOn: true, pulseOn: false, subLevel: 0.56,
        hpfMode: 0, cutoff: 0.26, resonance: 0.64, envAmt: 0.78, kbdTrack: 0.48,
        attack: 0.002, decay: 0.24, sustain: 0.16, release: 0.14,
        chorusMode: 'off', masterVol: 0.68,
      },
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.28, driveTone: 0.56, driveMix: 0.38,
      },
    },
    {
      name: 'Synthwave Lead Anthem',
      category: 'Lead',
      params: {
        revision: 'vuno106_84', range: 8, sawOn: true, pulseOn: true, subLevel: 0.32,
        pwmMode: 'lfo', pwmAmt: 0.42, lfoRate: 0.42, lfoPitchAmt: 0.06,
        hpfMode: 1, cutoff: 0.62, resonance: 0.28, envAmt: 0.48, kbdTrack: 0.72,
        attack: 0.010, decay: 0.34, sustain: 0.76, release: 0.32,
        chorusMode: '2', masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.42, delayMix: 0.28,
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.66, reverbDecay: 0.44, reverbMix: 0.28,
      },
    },
  ],

  // =========================================================================
  // 7. OV-Xa (+4 presets)
  // =========================================================================
  ovxa: [
    {
      name: 'Lush 12dB Dream Pad',
      category: 'Pad',
      params: {
        revision: 'ovxa_12db', osc1Pitch: 0, osc1Saw: true, osc1Pulse: true, pw: 0.38,
        osc2Pitch: 0, osc2Saw: true, osc2Pulse: false, osc2Detune: 0.09,
        cutoff: 0.48, resonance: 0.20, fltEnvAmt: 0.32, kbdTrack: 0.68, panSpread: 0.90,
        lfoRate: 0.18, lfoPwmAmt: 0.36,
        fltAttack: 0.56, fltDecay: 0.68, fltSustain: 0.70, fltRelease: 0.74,
        ampAttack: 0.50, ampDecay: 0.62, ampSustain: 0.88, ampRelease: 0.76,
        masterVol: 0.64,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.88, reverbDecay: 0.80, reverbMix: 0.40,
      },
    },
    {
      name: '80s Pop Poly Keys',
      category: 'Keys & Bells',
      params: {
        revision: 'ovxa_12db', osc1Pitch: 0, osc1Saw: true, osc1Pulse: true, pw: 0.46,
        osc2Pitch: 12, osc2Saw: false, osc2Pulse: true, osc2Detune: 0.04,
        cutoff: 0.44, resonance: 0.22, fltEnvAmt: 0.56, kbdTrack: 0.76, panSpread: 0.72,
        fltAttack: 0.004, fltDecay: 0.32, fltSustain: 0.26, fltRelease: 0.34,
        ampAttack: 0.004, ampDecay: 0.38, ampSustain: 0.34, ampRelease: 0.36,
        masterVol: 0.66,
      },
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.34, modDepth: 0.44, modMix: 0.34,
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.36, delayMix: 0.22,
      },
    },
    {
      name: 'Funky Unison Slap Bass',
      category: 'Bass',
      params: {
        revision: 'ovxa_24db', osc1Pitch: -12, osc1Saw: true, osc1Pulse: true, pw: 0.44,
        osc2Pitch: -12, osc2Saw: true, osc2Pulse: false, osc2Detune: 0.06,
        cutoff: 0.26, resonance: 0.44, fltEnvAmt: 0.82, kbdTrack: 0.50, panSpread: 0.36,
        fltAttack: 0.002, fltDecay: 0.20, fltSustain: 0.14, fltRelease: 0.14,
        ampAttack: 0.002, ampDecay: 0.26, ampSustain: 0.58, ampRelease: 0.14,
        unison: true, unisonDetune: 0.24, masterVol: 0.68,
      },
      channelFx: {
        compEnabled: true, compThreshold: -14, compRatio: 3.6, compAttack: 0.006, compRelease: 0.08,
      },
    },
    {
      name: 'Cinematic Brass Fanfare',
      category: 'Brass & Poly',
      params: {
        revision: 'ovxa_12db', osc1Pitch: 0, osc1Saw: true, osc1Pulse: false,
        osc2Pitch: 0, osc2Saw: true, osc2Pulse: false, osc2Detune: 0.08,
        cutoff: 0.42, resonance: 0.26, fltEnvAmt: 0.64, kbdTrack: 0.64, panSpread: 0.84,
        fltAttack: 0.07, fltDecay: 0.42, fltSustain: 0.64, fltRelease: 0.36,
        ampAttack: 0.04, ampDecay: 0.44, ampSustain: 0.84, ampRelease: 0.38,
        masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.78, reverbDecay: 0.64, reverbMix: 0.32,
      },
    },
  ],

  // =========================================================================
  // 8. SH LOL (+4 presets)
  // =========================================================================
  shlol: [
    {
      name: 'Liquid House Sub Bass',
      category: 'Bass',
      params: {
        revision: 'orig_1982', range: 16, sawLevel: 0.22, pulseLevel: 0.36, pw: 0.50,
        subLevel: 0.94, subMode: '1oct', cutoff: 0.34, resonance: 0.18, envAmt: 0.34, kbdTrack: 0.44,
        attack: 0.003, decay: 0.28, sustain: 0.62, release: 0.20, masterVol: 0.70,
      },
    },
    {
      name: 'Dub Techno Chord Pluck',
      category: 'Keys & Bells',
      params: {
        revision: 'orig_1982', range: 8, sawLevel: 0.72, pulseLevel: 0.58, pw: 0.38,
        subLevel: 0.28, subMode: '1oct', cutoff: 0.32, resonance: 0.48, envAmt: 0.66, kbdTrack: 0.64,
        attack: 0.004, decay: 0.20, sustain: 0.08, release: 0.22, masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.375, delayTimeR: 0.50, delayFeedback: 0.60, delayMix: 0.38,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.76, reverbDecay: 0.64, reverbMix: 0.30,
      },
    },
    {
      name: 'Bouncy Electro Arp',
      category: 'Arp & Seq',
      params: {
        revision: 'orig_1982', range: 8, sawLevel: 0.64, pulseLevel: 0.80, pw: 0.30,
        subLevel: 0.42, subMode: '1oct', cutoff: 0.38, resonance: 0.42, envAmt: 0.68, kbdTrack: 0.68,
        attack: 0.002, decay: 0.18, sustain: 0.14, release: 0.16, masterVol: 0.66,
      },
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.38, modDepth: 0.46, modMix: 0.34,
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.38, delayMix: 0.24,
      },
    },
    {
      name: 'Singing PWM Mono Lead',
      category: 'Lead',
      params: {
        revision: 'orig_1982', range: 8, sawLevel: 0.38, pulseLevel: 0.88, pw: 0.42,
        pwmSource: 'lfo', pwmAmt: 0.56, lfoRate: 0.36, vcoMod: 0.05,
        subLevel: 0.28, subMode: '1oct', cutoff: 0.58, resonance: 0.30, envAmt: 0.42, kbdTrack: 0.72,
        attack: 0.016, decay: 0.36, sustain: 0.78, release: 0.30, portamento: 0.16, masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.30, delayTimeR: 0.45, delayFeedback: 0.38, delayMix: 0.24,
        reverbEnabled: true, reverbModel: 'plate_140', reverbSize: 0.64, reverbDecay: 0.50, reverbMix: 0.24,
      },
    },
  ],

  // =========================================================================
  // 9. CARP 2600 (+4 presets)
  // =========================================================================
  carp2600: [
    {
      name: 'Warm 4072 Analog Brass',
      category: 'Brass & Poly',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Wave: 'saw', vco1Level: 0.80,
        vco2Coarse: 0, vco2Fine: 0.06, vco2Wave: 'saw', vco2Level: 0.78,
        vco3Coarse: -12, vco3Fine: -0.04, vco3Wave: 'saw', vco3Level: 0.46,
        cutoff: 0.42, resonance: 0.24, vcfAdsrAmt: 0.64, kbdTrack: 0.66,
        adsrAttack: 0.06, adsrDecay: 0.38, adsrSustain: 0.66, adsrRelease: 0.34,
        vcaSource: 'adsr', springMix: 0.18, masterVol: 0.66,
      },
    },
    {
      name: 'Deep Dub Sub Bass',
      category: 'Bass',
      params: {
        revision: 'rev1_4012', vco1Coarse: -12, vco1Wave: 'sine', vco1Level: 0.94,
        vco2Coarse: -12, vco2Fine: 0.0, vco2Wave: 'tri', vco2Level: 0.56,
        vco3Coarse: 0, vco3Wave: 'saw', vco3Level: 0.18,
        cutoff: 0.32, resonance: 0.22, vcfAdsrAmt: 0.28, kbdTrack: 0.44,
        adsrAttack: 0.004, adsrDecay: 0.28, adsrSustain: 0.80, adsrRelease: 0.22,
        vcaSource: 'adsr', portamento: 0.12, springMix: 0.0, masterVol: 0.70,
      },
    },
    {
      name: 'Expressive Funk Lead',
      category: 'Lead',
      params: {
        revision: 'rev1_4012', vco1Coarse: 0, vco1Wave: 'saw', vco1Level: 0.82,
        vco2Coarse: 0, vco2Fine: 0.04, vco2Wave: 'pulse', vco2Pw: 0.34, vco2Level: 0.72,
        vco3Coarse: 0, vco3Wave: 'tri', vco3Level: 0.34,
        cutoff: 0.46, resonance: 0.46, vcfAdsrAmt: 0.62, kbdTrack: 0.72,
        adsrAttack: 0.006, adsrDecay: 0.28, adsrSustain: 0.48, adsrRelease: 0.24,
        vcaSource: 'adsr', portamento: 0.14, springMix: 0.14, masterVol: 0.66,
      },
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.20, driveTone: 0.58, driveMix: 0.30,
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.28, delayTimeR: 0.42, delayFeedback: 0.36, delayMix: 0.22,
      },
    },
    {
      name: 'Cosmic Ring-Mod Bell',
      category: 'Keys & Bells',
      params: {
        revision: 'rev2_4072', vco1Coarse: 0, vco1Wave: 'sine', vco1Level: 0.56,
        vco2Coarse: 19, vco2Fine: 0.02, vco2Wave: 'sine', vco2Level: 0.42,
        ringModLevel: 0.74, vco3Level: 0.0,
        cutoff: 0.68, resonance: 0.22, vcfAdsrAmt: 0.38, kbdTrack: 0.80,
        adsrAttack: 0.002, adsrDecay: 0.52, adsrSustain: 0.12, adsrRelease: 0.58,
        vcaSource: 'adsr', springMix: 0.20, masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.84, reverbDecay: 0.76, reverbMix: 0.38,
      },
    },
  ],

  // =========================================================================
  // 10. X-Panda (+4 presets)
  // =========================================================================
  xpanda: [
    {
      name: 'Silky Poly Strings',
      category: 'Pad',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.86,
        vco1Pitch: 0, vco1Saw: true, vco1Pulse: true, vco1Pw: 0.40, vco1Level: 0.76,
        vco2Pitch: 0, vco2Fine: 0.08, vco2Saw: true, vco2Tri: false, vco2Level: 0.74,
        filterMode: 'lp2', cutoff: 0.54, resonance: 0.16, fltEnvAmt: 0.28, kbdTrack: 0.72,
        env1Attack: 0.52, env1Decay: 0.62, env1Sustain: 0.74, env1Release: 0.70,
        env2Attack: 0.46, env2Decay: 0.58, env2Sustain: 0.88, env2Release: 0.72,
        lfo1Rate: 0.22, lfo1Shape: 'sine',
        mod1On: true, mod1Src: 'lfo1', mod1Dst: 'vco1_pw', mod1Amt: 0.36,
        masterVol: 0.64,
      },
      channelFx: {
        modEnabled: true, modMode: 'chorus', modRate: 0.28, modDepth: 0.50, modMix: 0.40,
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.82, reverbDecay: 0.72, reverbMix: 0.34,
      },
    },
    {
      name: 'Funky Clavinet Matrix',
      category: 'Keys & Bells',
      params: {
        revision: 'xpanda_1984', polyMode: 'poly', panSpread: 0.48,
        vco1Pitch: 0, vco1Pulse: true, vco1Pw: 0.22, vco1Saw: false, vco1Level: 0.86,
        vco2Pitch: 12, vco2Fine: 0.02, vco2Pulse: true, vco2Pw: 0.30, vco2Level: 0.42,
        filterMode: 'hp1_lp2', cutoff: 0.40, resonance: 0.46, fltEnvAmt: 0.72, kbdTrack: 0.74,
        env1Attack: 0.002, env1Decay: 0.24, env1Sustain: 0.08, env1Release: 0.20,
        env2Attack: 0.002, env2Decay: 0.28, env2Sustain: 0.06, env2Release: 0.22,
        masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'spring_tank_3', reverbSize: 0.50, reverbDecay: 0.38, reverbMix: 0.18,
      },
    },
    {
      name: 'Deep Analog Sub Pad',
      category: 'Pad',
      params: {
        revision: 'vatrix_12', polyMode: 'poly', panSpread: 0.88,
        vco1Pitch: -12, vco1Tri: true, vco1Saw: true, vco1Level: 0.82,
        vco2Pitch: 0, vco2Fine: 0.06, vco2Saw: true, vco2Pulse: true, vco2Pw: 0.44, vco2Level: 0.62,
        filterMode: 'lp4', cutoff: 0.34, resonance: 0.26, fltEnvAmt: 0.34, kbdTrack: 0.58,
        env1Attack: 0.68, env1Decay: 0.74, env1Sustain: 0.66, env1Release: 0.78,
        env2Attack: 0.62, env2Decay: 0.70, env2Sustain: 0.88, env2Release: 0.80,
        lfo1Rate: 0.12, lfo1Shape: 'sine',
        mod1On: true, mod1Src: 'lfo1', mod1Dst: 'cutoff', mod1Amt: 0.24,
        masterVol: 0.65,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.90, reverbDecay: 0.82, reverbMix: 0.40,
      },
    },
    {
      name: 'Glass Formant Arp',
      category: 'Arp & Seq',
      params: {
        revision: 'vatrix_12', polyMode: 'poly', panSpread: 0.74,
        vco1Pitch: 0, vco1Saw: true, vco1Tri: true, vco1Level: 0.80,
        vco2Pitch: 7, vco2Fine: 0.03, vco2Saw: false, vco2Pulse: true, vco2Pw: 0.34, vco2Level: 0.54,
        filterMode: 'bp4', cutoff: 0.48, resonance: 0.56, fltEnvAmt: 0.64, kbdTrack: 0.78,
        env1Attack: 0.002, env1Decay: 0.24, env1Sustain: 0.10, env1Release: 0.28,
        env2Attack: 0.002, env2Decay: 0.28, env2Sustain: 0.08, env2Release: 0.30,
        masterVol: 0.66,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.44, delayMix: 0.30,
      },
    },
  ],

  // =========================================================================
  // 11. Amina Strina V (+4 presets)
  // =========================================================================
  strina: [
    {
      name: 'Warm Analog Cello Bed',
      category: 'Pad',
      params: {
        revision: 'strina_1974', contraLevel: 0.56, celloLevel: 0.92, violaLevel: 0.46, violinLevel: 0.12,
        trumpetLevel: 0.0, hornLevel: 0.26, choirLevel: 0.0, bassLevel: 0.48, bassSplit: true,
        paraphonic: false, crescendo: 0.46, sustain: 0.66, brilliance: 0.52,
        vibRate: 0.26, vibDepth: 0.14, vibDelay: 0.32,
        ensembleMode: 'triple_bbd', ensDepth: 0.68, ensRate: 0.44, stereoWidth: 0.86,
        phaserOn: false, masterVol: 0.68,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'hall_224', reverbSize: 0.80, reverbDecay: 0.68, reverbMix: 0.32,
      },
    },
    {
      name: '70s Funk String Stabs',
      category: 'Brass & Poly',
      params: {
        revision: 'strina_1974', contraLevel: 0.0, celloLevel: 0.36, violaLevel: 0.78, violinLevel: 0.94,
        trumpetLevel: 0.34, hornLevel: 0.18, choirLevel: 0.0, bassLevel: 0.0, bassSplit: false,
        paraphonic: false, crescendo: 0.02, sustain: 0.22, brilliance: 0.86,
        vibRate: 0.34, vibDepth: 0.08, vibDelay: 0.20,
        ensembleMode: 'triple_bbd', ensDepth: 0.74, ensRate: 0.54, stereoWidth: 0.84,
        phaserOn: true, phaserRate: 0.32, phaserDepth: 0.48, masterVol: 0.68,
      },
    },
    {
      name: 'Haunting Dark Choir',
      category: 'Pad',
      params: {
        revision: 'vp33v_1979', contraLevel: 0.32, celloLevel: 0.44, violaLevel: 0.26, violinLevel: 0.0,
        trumpetLevel: 0.0, hornLevel: 0.0, choirLevel: 0.94, choirVowel: 0.18, bassLevel: 0.36, bassSplit: true,
        paraphonic: false, crescendo: 0.64, sustain: 0.78, brilliance: 0.44,
        vibRate: 0.18, vibDepth: 0.16, vibDelay: 0.44,
        ensembleMode: 'choir', ensDepth: 0.82, ensRate: 0.38, stereoWidth: 0.94,
        phaserOn: false, masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.92, reverbDecay: 0.84, reverbMix: 0.44,
      },
    },
    {
      name: 'Baroque Pluck Ensemble',
      category: 'Keys & Bells',
      params: {
        revision: 'strina_1974', contraLevel: 0.18, celloLevel: 0.48, violaLevel: 0.72, violinLevel: 0.82,
        trumpetLevel: 0.24, hornLevel: 0.0, choirLevel: 0.0, bassLevel: 0.0, bassSplit: false,
        paraphonic: true, crescendo: 0.01, sustain: 0.18, brilliance: 0.90,
        vibRate: 0.0, vibDepth: 0.0, vibDelay: 0.0,
        ensembleMode: 'off', ensDepth: 0.40, ensRate: 0.40, stereoWidth: 0.64,
        phaserOn: false, masterVol: 0.68,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.58, reverbDecay: 0.44, reverbMix: 0.24,
      },
    },
  ],

  // =========================================================================
  // 12. Bucha West 259 (+4 presets)
  // =========================================================================
  wc259: [
    {
      name: 'Deep Vactrol Sub Bass',
      category: 'Bass',
      params: {
        revision: 'bucha_259', polyMode: 'mono', waveMorph: 0.08, foldTimbre: 0.24, foldSymmetry: 0.04,
        subLevel: 0.72, modMode: 'track', modWave: 'sine', modCoarse: 1.0, fmIndex: 0.08,
        lpgMode: 'both', lpgSpeed: 0.62, lpgOffset: 0.0, lpgRes: 0.18, lpgDecay: 0.42, strikeAmt: 0.58,
        f1Attack: 0.002, f1Decay: 0.34, f1Curve: 0.35, f1Loop: false,
        f2Attack: 0.004, f2Decay: 0.22, f2Loop: false, f2ToFold: 0.30,
        glide: 0.10, masterVol: 0.72,
      },
    },
    {
      name: 'Organic Bamboo Flute',
      category: 'Lead',
      params: {
        revision: 'bucha_259', polyMode: 'mono', waveMorph: 0.14, foldTimbre: 0.22, foldSymmetry: 0.12,
        subLevel: 0.0, modMode: 'track', modWave: 'sine', modCoarse: 2.0, fmIndex: 0.10,
        lpgMode: 'both', lpgSpeed: 0.44, lpgOffset: 0.0, lpgRes: 0.14, lpgDecay: 0.56, strikeAmt: 0.24,
        f1Attack: 0.12, f1Decay: 0.54, f1Curve: 0.50, f1Loop: false,
        f2Attack: 0.06, f2Decay: 0.48, f2Loop: true, f2ToFold: 0.16, f2ToPitch: 0.02,
        glide: 0.14, masterVol: 0.68,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.84, reverbDecay: 0.74, reverbMix: 0.36,
      },
    },
    {
      name: 'Liquid Wavefold Pluck',
      category: 'Arp & Seq',
      params: {
        revision: 'bucha_259', polyMode: 'poly', waveMorph: 0.20, foldTimbre: 0.48, foldSymmetry: 0.16,
        subLevel: 0.18, modMode: 'track', modWave: 'tri', modCoarse: 2.0, fmIndex: 0.18,
        lpgMode: 'both', lpgSpeed: 0.74, lpgOffset: 0.0, lpgRes: 0.28, lpgDecay: 0.34, strikeAmt: 0.82,
        f1Attack: 0.002, f1Decay: 0.26, f1Curve: 0.25, f1Loop: false,
        f2Attack: 0.002, f2Decay: 0.20, f2Loop: false, f2ToFold: 0.44,
        masterVol: 0.68,
      },
      channelFx: {
        delayEnabled: true, delayModel: 'duck_2290', delayTimeL: 0.25, delayTimeR: 0.375, delayFeedback: 0.46, delayMix: 0.30,
      },
    },
    {
      name: 'Crystalline Bell Pad',
      category: 'Pad',
      params: {
        revision: 'bucha_259', polyMode: 'poly', waveMorph: 0.10, foldTimbre: 0.34, foldSymmetry: 0.08,
        subLevel: 0.24, modMode: 'track', modWave: 'sine', modCoarse: 3.0, modFine: 0.02, fmIndex: 0.34,
        lpgMode: 'lpf', lpgSpeed: 0.26, lpgOffset: 0.0, lpgRes: 0.16, lpgDecay: 0.78, strikeAmt: 0.20,
        f1Attack: 0.56, f1Decay: 0.78, f1Curve: 0.60, f1Loop: false,
        f2Attack: 0.42, f2Decay: 0.72, f2Loop: true, f2ToFold: 0.24, f2ToFm: 0.18,
        masterVol: 0.66,
      },
      channelFx: {
        reverbEnabled: true, reverbModel: 'ambient_space', reverbSize: 0.90, reverbDecay: 0.82, reverbMix: 0.42,
      },
    },
  ],

  // =========================================================================
  // 13. D-808 (+3 presets)
  // =========================================================================
  d808: [
    {
      name: 'Lo-Fi Dusty 808 Chill',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1980', bpm: 84, shuffle: 0.18, accent: 0.48, masterVol: 0.86,
        bdLevel: 0.90, bdDecay: 0.58, bdTone: 0.34,
        sdLevel: 0.76, sdTone: 0.40, sdSnappy: 0.52,
        cpLevel: 0.64, chLevel: 0.66, ohLevel: 0.58, ohDecay: 0.36, rsClaves: 0.58,
      },
      drumPattern: {
        bd: grid('x......x..x.....'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'), rs: grid('..x.......x.....'),
      },
      drumAccents: grid('x...x.......x...'),
      channelFx: {
        driveEnabled: true, driveModel: 'tape_sat', driveAmount: 0.24, driveTone: 0.42, driveMix: 0.36,
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.52, reverbDecay: 0.38, reverbMix: 0.18,
      },
    },
    {
      name: 'Modern Dark Trap 808',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1980', bpm: 140, shuffle: 0.0, accent: 0.68, masterVol: 0.90,
        bdLevel: 0.98, bdDecay: 0.90, bdTone: 0.42,
        sdLevel: 0.82, sdTone: 0.58, sdSnappy: 0.76,
        cpLevel: 0.84, chLevel: 0.80, ohLevel: 0.68, ohDecay: 0.42, cbLevel: 0.52,
      },
      drumPattern: {
        bd: grid('x.....x...x.....'), cp: grid('........x.......'), sd: grid('........x.......'),
        ch: grid('x.xxx.xxx.xxxxx.'), oh: grid('....x.......x...'),
      },
      drumAccents: grid('x.......x.......'),
      channelFx: {
        compEnabled: true, compThreshold: -14, compRatio: 3.6, compAttack: 0.008, compRelease: 0.09,
      },
    },
    {
      name: 'Afro-Electro 808 Percussion',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1980', bpm: 118, shuffle: 0.10, accent: 0.58, masterVol: 0.88,
        bdLevel: 0.88, bdDecay: 0.50, bdTone: 0.48,
        sdLevel: 0.72, sdTone: 0.54, sdSnappy: 0.60,
        ltConga: 0.84, mtConga: 0.84, htConga: 0.84, rsClaves: 0.78, cbLevel: 0.68,
        chLevel: 0.72, ohLevel: 0.64, ohDecay: 0.38,
      },
      drumPattern: {
        bd: grid('x..x..x...x..x..'), sd: grid('....x.......x...'),
        lt: grid('..x.......x.....'), mt: grid('.....x.......x..'), ht: grid('........x..x....'),
        ch: grid('x.x.x.x.x.x.x.x.'), rs: grid('x..x..x...x..x..'),
      },
      drumAccents: grid('x..x..x...x..x..'),
    },
  ],

  // =========================================================================
  // 14. D-909 (+3 presets)
  // =========================================================================
  d909: [
    {
      name: 'Deep House Warm 909',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1983', bpm: 122, shuffle: 0.14, accent: 0.52, masterVol: 0.86,
        bdLevel: 0.90, bdTune: 0.36, bdAttack: 0.52, bdDecay: 0.56,
        sdLevel: 0.72, sdTone: 0.48, sdSnappy: 0.58, cpLevel: 0.76,
        chLevel: 0.72, chDecay: 0.24, ohLevel: 0.70, ohDecay: 0.44, rdLevel: 0.58, rdTune: 0.48,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x...x...x...x.'),
      },
      drumAccents: grid('x...x...x...x...'),
      channelFx: {
        driveEnabled: true, driveModel: 'tape_sat', driveAmount: 0.18, driveTone: 0.48, driveMix: 0.30,
      },
    },
    {
      name: 'Electro-Industrial 909 Crunch',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1983', bpm: 130, shuffle: 0.0, accent: 0.70, masterVol: 0.88,
        bdLevel: 0.96, bdTune: 0.48, bdAttack: 0.82, bdDecay: 0.64,
        sdLevel: 0.88, sdTone: 0.62, sdSnappy: 0.82, cpLevel: 0.80,
        chLevel: 0.78, chDecay: 0.30, ohLevel: 0.74, ohDecay: 0.52, crDecay: 0.64,
      },
      drumPattern: {
        bd: grid('x..x..x.x...x...'), sd: grid('....x.......x...'), cp: grid('....x.......x..x'),
        ch: grid('x.xxx.x.x.xxx.x.'), oh: grid('..x.......x.....'),
      },
      drumAccents: grid('x...x...x...x...'),
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.34, driveTone: 0.58, driveMix: 0.42,
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.66, reverbDecay: 0.40, reverbMix: 0.24,
      },
    },
    {
      name: 'Minimal Dub Techno 909',
      category: 'Drum Kits',
      params: {
        revision: 'orig_1983', bpm: 126, shuffle: 0.06, accent: 0.54, masterVol: 0.86,
        bdLevel: 0.92, bdTune: 0.34, bdAttack: 0.58, bdDecay: 0.60,
        sdLevel: 0.68, sdTone: 0.50, sdSnappy: 0.62, cpLevel: 0.66,
        chLevel: 0.74, chDecay: 0.20, ohLevel: 0.66, ohDecay: 0.36, rdLevel: 0.62, rdTune: 0.52,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), cp: grid('....x.........x.'),
        ch: grid('..x.x.x...x.x.x.'), oh: grid('..x.......x.....'), rd: grid('x...x...x...x...'),
      },
      drumAccents: grid('x.......x.......'),
      channelFx: {
        delayEnabled: true, delayModel: 'space_vibe_201', delayTimeL: 0.375, delayTimeR: 0.50, delayFeedback: 0.44, delayMix: 0.20,
      },
    },
  ],

  // =========================================================================
  // 15. LeanDrum LM-V (+3 presets)
  // =========================================================================
  leandrum: [
    {
      name: '80s Gated Power Snare Kit',
      category: 'Drum Kits',
      params: {
        revision: 'ld2_35khz', bpm: 112, shuffle: 0.0, accent: 0.64, masterVol: 0.88,
        bdLevel: 0.94, bdTune: 0.44, sdLevel: 0.96, sdTune: 0.44,
        ltLevel: 0.84, ltTune: 0.36, mtLevel: 0.82, mtTune: 0.44, htLevel: 0.80, htTune: 0.52,
        chLevel: 0.72, ohLevel: 0.70, crLevel: 0.76,
      },
      drumPattern: {
        bd: grid('x.....x.x.......'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'), mt: grid('............x...'), lt: grid('..............x.'),
      },
      drumAccents: grid('x...x.......x...'),
      channelFx: {
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.74, reverbDecay: 0.46, reverbMix: 0.32,
      },
    },
    {
      name: 'Nu-Disco Funky Groove',
      category: 'Drum Kits',
      params: {
        revision: 'ld2_35khz', bpm: 120, shuffle: 0.08, accent: 0.58, masterVol: 0.88,
        bdLevel: 0.92, bdTune: 0.50, sdLevel: 0.86, sdTune: 0.54,
        chLevel: 0.80, ohLevel: 0.74, hiHatDecay: 0.36, crLevel: 0.70, rdLevel: 0.68,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..x...x...x...x.'),
      },
      drumAccents: grid('x...x...x...x...'),
      channelFx: {
        compEnabled: true, compThreshold: -14, compRatio: 3.0, compAttack: 0.010, compRelease: 0.08,
      },
    },
    {
      name: 'Lo-Fi 28kHz Vintage Hip-Hop',
      category: 'Drum Kits',
      params: {
        revision: 'lmv1_28khz', bpm: 90, shuffle: 0.20, accent: 0.56, masterVol: 0.88,
        bdLevel: 0.94, bdTune: 0.38, sdLevel: 0.88, sdTune: 0.42,
        chLevel: 0.74, ohLevel: 0.66, hiHatDecay: 0.30,
      },
      drumPattern: {
        bd: grid('x......x.x......'), sd: grid('....x.......x...'),
        ch: grid('x.x.x.x.x.x.x.x.'), oh: grid('..............x.'),
      },
      drumAccents: grid('x...x.......x...'),
      channelFx: {
        compEnabled: true, compThreshold: -15, compRatio: 3.4, compAttack: 0.010, compRelease: 0.09,
      },
    },
  ],

  // =========================================================================
  // 16. Lemons VDS-V (+3 presets)
  // =========================================================================
  vdsv: [
    {
      name: 'Cyberpunk Hex Electro',
      category: 'Drum Kits',
      params: {
        revision: 'vds5_1981', bpm: 124, shuffle: 0.0, masterVol: 0.90,
        bdPitch: 0.24, bdBend: 0.52, bdDecay: 0.42, bdTone: 0.60, bdBalance: 0.14, bdClick: 0.74,
        sdPitch: 0.46, sdBend: 0.26, sdDecay: 0.44, sdTone: 0.76, sdBalance: 0.70, sdClick: 0.68,
        htPitch: 0.46, htBend: 0.34, htDecay: 0.38, mtPitch: 0.34, mtBend: 0.32, mtDecay: 0.42, ltPitch: 0.20, ltBend: 0.28, ltDecay: 0.48,
        hhPitch: 0.68, hhDecay: 0.18, hhTone: 0.90, hhBalance: 0.44, cyPitch: 0.50, cyDecay: 0.72, cyTone: 0.90, cyBalance: 0.42,
      },
      drumPattern: {
        bd: grid('x..x..x...x.....'), sd: grid('....x.......x...'),
        hh: grid('x.x.x.x.x.x.x.x.'), ht: grid('..........x.....'), mt: grid('............x...'), lt: grid('..............x.'),
      },
      drumAccents: grid('x...x.......x...'),
      channelFx: {
        reverbEnabled: true, reverbModel: 'gated_80s', reverbSize: 0.68, reverbDecay: 0.42, reverbMix: 0.26,
      },
    },
    {
      name: '80s Synth-Pop Tight Kit',
      category: 'Drum Kits',
      params: {
        revision: 'vds5_1981', bpm: 118, shuffle: 0.0, masterVol: 0.88,
        bdPitch: 0.26, bdBend: 0.42, bdDecay: 0.36, bdTone: 0.56, bdBalance: 0.10, bdClick: 0.66,
        sdPitch: 0.50, sdBend: 0.20, sdDecay: 0.34, sdTone: 0.74, sdBalance: 0.64, sdClick: 0.62,
        htPitch: 0.42, htBend: 0.24, htDecay: 0.34, mtPitch: 0.32, mtBend: 0.22, mtDecay: 0.38, ltPitch: 0.18, ltBend: 0.20, ltDecay: 0.44,
        hhPitch: 0.66, hhDecay: 0.16, hhTone: 0.88, hhBalance: 0.42, cyPitch: 0.48, cyDecay: 0.68, cyTone: 0.88, cyBalance: 0.40,
      },
      drumPattern: {
        bd: grid('x...x...x...x...'), sd: grid('....x.......x...'),
        hh: grid('x.x.x.x.x.x.x.x.'),
      },
      drumAccents: grid('x...x...x...x...'),
      channelFx: {
        reverbEnabled: true, reverbModel: 'vrs_room', reverbSize: 0.56, reverbDecay: 0.42, reverbMix: 0.20,
      },
    },
    {
      name: 'Industrial Metal Hex Smash',
      category: 'Drum Kits',
      params: {
        revision: 'vds7_mod', bpm: 134, shuffle: 0.0, masterVol: 0.90,
        bdPitch: 0.20, bdBend: 0.46, bdDecay: 0.36, bdTone: 0.68, bdBalance: 0.18, bdClick: 0.86,
        sdPitch: 0.44, sdBend: 0.24, sdDecay: 0.46, sdTone: 0.84, sdBalance: 0.74, sdClick: 0.80,
        htPitch: 0.32, htBend: 0.18, htDecay: 0.40, mtPitch: 0.22, mtBend: 0.16, mtDecay: 0.46, ltPitch: 0.12, ltBend: 0.14, ltDecay: 0.54,
        hhPitch: 0.62, hhDecay: 0.24, hhTone: 0.92, hhBalance: 0.50, cyPitch: 0.44, cyDecay: 0.80, cyTone: 0.92, cyBalance: 0.46,
      },
      drumPattern: {
        bd: grid('x.x...x.x.x.....'), sd: grid('....x.......x...'),
        hh: grid('x.x.x.x.x.x.x.x.'), cy: grid('x...............'),
      },
      drumAccents: grid('x...x...x...x...'),
      channelFx: {
        driveEnabled: true, driveModel: 'tube_amp', driveAmount: 0.32, driveTone: 0.60, driveMix: 0.42,
        compEnabled: true, compThreshold: -14, compRatio: 4.0, compAttack: 0.006, compRelease: 0.08,
      },
    },
  ],
};
