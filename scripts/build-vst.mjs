import fs from 'node:fs';
import path from 'node:path';
import { execFileSync } from 'node:child_process';

const rootDir = path.resolve(import.meta.dirname, '..');
const distDir = path.join(rootDir, 'dist');
const appOutDir = path.join(rootDir, 'dist-vst', 'VibeVolt', 'app');
const generatedHeaderPath = path.join(rootDir, 'vst3', 'generated', 'vibevolt_config.h');
const legacyEmbeddedHeader = path.join(rootDir, 'vst3', 'generated', 'vibevolt_embedded.h');

fs.mkdirSync(appOutDir, { recursive: true });
fs.mkdirSync(path.dirname(generatedHeaderPath), { recursive: true });
if (fs.existsSync(legacyEmbeddedHeader)) {
  fs.unlinkSync(legacyEmbeddedHeader);
}

const npmCmd = process.platform === 'win32' ? 'npm.cmd' : 'npm';
const npxCmd = process.platform === 'win32' ? 'npx.cmd' : 'npx';
const execOpts = { cwd: rootDir, stdio: 'inherit', shell: process.platform === 'win32' };

// 1. Build fresh Vite web bundle + standalone WebUI
if (process.env.VIBEVOLT_SKIP_VITE !== '1') {
  execFileSync(npmCmd, ['run', 'build'], execOpts);
}
execFileSync(process.execPath, ['scripts/build-standalone.mjs'], { cwd: rootDir, stdio: 'inherit' });

// 2. Bundle QuickJS-ng audio-thread DSP engine into app/vibevolt-dsp.js
const dspOut = path.join(appOutDir, 'vibevolt-dsp.js');
execFileSync(
  npxCmd,
  ['rolldown', 'src/vst/vst-dsp-entry.ts', '-o', dspOut, '-f', 'iife', '--minify'],
  execOpts,
);

// 3. Copy standalone UI HTML into app/ui.html
const uiSrc = path.join(distDir, 'vibevolt-standalone.html');
const uiDest = path.join(appOutDir, 'ui.html');
fs.copyFileSync(uiSrc, uiDest);

// 4. Emit deterministic VST3 param-map.json into app/param-map.json + capture instrument IDs + default studio state
const paramMapOut = path.join(appOutDir, 'param-map.json');
const tmpInstJson = path.join(rootDir, 'dist-vst', '.instruments.tmp.json');
const tmpDefaultStateJson = path.join(rootDir, 'dist-vst', '.default-state.tmp.json');
const generatedDefaultsPath = path.join(rootDir, 'vst3', 'generated', 'vibevolt_defaults.h');

execFileSync(
  'node',
  [
    '--experimental-strip-types',
    '-e',
    `
    import fs from 'node:fs';
    import { exportParamMapForVst } from './src/state/paramRegistry.ts';
    import { INSTRUMENTS } from './src/state/instruments.ts';
    import { SYNTH_PRESETS } from './src/state/presets.ts';
    import { createDefaultFxState } from './src/dsp/fx/masterRack.ts';
    import { CHANNEL_ORDER, createDefaultMacros } from './src/state/studioState.ts';

    const map = exportParamMapForVst();
    fs.writeFileSync(${JSON.stringify(paramMapOut)}, JSON.stringify(map, null, 2), 'utf8');
    fs.writeFileSync(${JSON.stringify(tmpInstJson)}, JSON.stringify(INSTRUMENTS.map(i => i.id)), 'utf8');

    const instruments = {};
    const channelFx = {};
    const channels = {};
    const drumPatterns = {};
    const drumAccents = {};
    const modRoutes = [];
    let mvs20Cables = [];
    let shlolNotes = [36, 48, 36, 43, 48, 39, 43, 48, 36, 48, 46, 43, 39, 43, 41, 39];

    for (const id of CHANNEL_ORDER) {
      const first = SYNTH_PRESETS[id]?.[0];
      instruments[id] = first ? { ...first.params } : {};
      channelFx[id] = createDefaultFxState();
      channels[id] = { outputEnabled: true, solo: false, gain: 0.35481338923357547, pan: 0.0 };
      if (first?.mvs20Cables) mvs20Cables = first.mvs20Cables.map(c => ({ ...c }));
      if (first?.shlolNotes) shlolNotes = first.shlolNotes.slice(0, 16);
      if (first?.drumPattern) drumPatterns[id] = first.drumPattern;
      if (first?.drumAccents) drumAccents[id] = first.drumAccents;
      if (Array.isArray(first?.modRoutes)) {
        first.modRoutes.forEach((rt, rIdx) => {
          const target = rt.target.includes('.') ? rt.target : (id + '.' + rt.target);
          modRoutes.push({
            id: 'preset_' + id + '_' + rIdx,
            source: rt.source,
            target,
            min: rt.min,
            max: rt.max,
            depth: rt.depth,
            ...(rt.bipolar ? { bipolar: true } : {}),
          });
        });
      }
    }

    const macros = createDefaultMacros();
    for (const rt of modRoutes) {
      if (typeof rt.source === 'string' && /^macro[1-8]$/.test(rt.source)) {
        const idx = Number(rt.source.slice(5)) - 1;
        if (macros[idx]) {
          macros[idx].visible = true;
          macros[idx].enabled = true;
        }
      }
    }

    const defaultState = {
      format: 'vibevolt-studio-state',
      version: 1,
      activeId: 'modelv',
      hostBpm: 120,
      envImpact: { enabled: false, tempC: 22, humidityPct: 45 },
      instruments,
      mvs20Cables,
      shlolNotes,
      v303Steps: SYNTH_PRESETS.v303[0].v303Steps,
      drumPatterns,
      drumAccents,
      globalFx: createDefaultFxState(),
      channelFx,
      channels,
      modWheelValue: 0,
      modWheelEnabled: true,
      velocityValue: 0.88,
      velocityEnabled: true,
      macros,
      modRoutes,
    };
    fs.writeFileSync(${JSON.stringify(tmpDefaultStateJson)}, JSON.stringify(defaultState), 'utf8');
    console.log('VST3 param-map entries:', map.totalCount);
    `,
  ],
  { cwd: rootDir, stdio: 'inherit' },
);

const instrumentIds = JSON.parse(fs.readFileSync(tmpInstJson, 'utf8'));
const defaultStateBytes = fs.readFileSync(tmpDefaultStateJson);
fs.unlinkSync(tmpInstJson);
fs.unlinkSync(tmpDefaultStateJson);

// 5. Emit lightweight C++ config header + MSVC-safe byte array for initial factory preset #0 state
const headerContent = `// AUTO-GENERATED by scripts/build-vst.mjs — DO NOT EDIT MANUALLY
#pragma once
#include <cstddef>

namespace VibeVolt::Config {

inline constexpr const char* APP_FOLDER_NAME = "app";
inline constexpr const char* PRESETS_FOLDER_NAME = "presets";

inline constexpr const char* INSTRUMENT_IDS[] = {
  ${instrumentIds.map((id) => `"${id}"`).join(',\n  ')}
};
inline constexpr size_t INSTRUMENT_COUNT = ${instrumentIds.length};

} // namespace VibeVolt::Config
`;

fs.writeFileSync(generatedHeaderPath, headerContent, 'utf8');

const hexRows = [];
for (let i = 0; i < defaultStateBytes.length; i += 24) {
  const slice = defaultStateBytes.subarray(i, Math.min(i + 24, defaultStateBytes.length));
  hexRows.push('  ' + Array.from(slice, (b) => '0x' + b.toString(16).padStart(2, '0')).join(', '));
}
const defaultsHeaderContent = `// AUTO-GENERATED by scripts/build-vst.mjs — DO NOT EDIT MANUALLY
#pragma once
#include <cstddef>
#include <cstdint>

namespace VibeVolt::Config {

inline constexpr uint8_t DEFAULT_STUDIO_STATE_JSON_BYTES[] = {
${hexRows.join(',\n')}
};
inline constexpr size_t DEFAULT_STUDIO_STATE_JSON_SIZE = ${defaultStateBytes.length};

} // namespace VibeVolt::Config
`;
fs.writeFileSync(generatedDefaultsPath, defaultsHeaderContent, 'utf8');

// 6. Emit self-contained native C++20 embedded assets (param map, 242 presets, themes, TTF fonts)
execFileSync('node', ['--experimental-strip-types', 'scripts/generate-native-assets.mjs'], {
  cwd: rootDir,
  stdio: 'inherit',
});

const themesSrcDir = path.join(rootDir, 'themes');
const themesOutDir = path.join(rootDir, 'dist-vst', 'VibeVolt', 'themes');
const appThemesOutDir = path.join(appOutDir, 'themes');
if (fs.existsSync(themesSrcDir)) {
  fs.cpSync(themesSrcDir, themesOutDir, { recursive: true, force: true });
  fs.cpSync(themesSrcDir, appThemesOutDir, { recursive: true, force: true });
}

const dspSize = fs.statSync(dspOut).size;
const uiSize = fs.statSync(uiDest).size;
const mapSize = fs.statSync(paramMapOut).size;

console.log(
  `Built external VST3 runtime folder (drop into Documents/VibeVolt/):\n` +
    `  App     : ${appOutDir}\n` +
    `  Themes  : ${themesOutDir} (colorthemes/ + layouts/)\n` +
    `  DSP JS  : vibevolt-dsp.js (${(dspSize / 1024).toFixed(1)} kB)\n` +
    `  UI HTML : ui.html (${(uiSize / 1024).toFixed(1)} kB)\n` +
    `  Params  : param-map.json (${(mapSize / 1024).toFixed(1)} kB)\n` +
    `  Config  : ${generatedHeaderPath} (${(headerContent.length / 1024).toFixed(1)} kB)\n` +
    `  Defaults: ${generatedDefaultsPath} (${(defaultStateBytes.length / 1024).toFixed(1)} kB JSON)`,
);
