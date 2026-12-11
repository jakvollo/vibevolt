# Building VibeVolt VST3 (Native C++20 DSP + Blend2D UI)

`VibeVolt.vst3` is a **100% self-contained native C++20 VST3 plugin** — zero WebView2, zero QuickJS, zero external runtime folders required. All 16 instruments, 34 FX circuits, 463 factory presets, embedded fonts, and themes compile into one binary.

## Quick Install (Prebuilt Binary)

1. Download **`VibeVolt-v43.7-Windows-x64-VST3-Host`** from GitHub Actions (`.github/workflows/build-vst3.yml`).
2. Copy `VibeVolt.vst3` to `C:\Program Files\Common Files\VST3\VibeVolt.vst3` (or run `install-vst3.bat`).
3. Rescan plugins in your DAW and load **VibeVolt**.

User presets and theme packs live in `Documents/VibeVolt/presets/` and `Documents/VibeVolt/themes/`. Global preferences (such as `ENG / PL` language) are stored in `%APPDATA%\VibeVolt\userconfig.json` (Windows), `~/Library/Application Support/VibeVolt/userconfig.json` (macOS), or `~/.config/vibevolt/userconfig.json` (Linux).

## Building from Source (Windows x64)

```powershell
# 1. Regenerate embedded C++20 assets if you edited presets, params, or themes
node --experimental-strip-types scripts/generate-native-assets.mjs

# 2. Configure & build native C++20 VST3 (CMake fetches vst3sdk, Blend2D, AsmJit, nlohmann_json)
cmake -S vst3 -B vst3\build -G "Visual Studio 17 2022" -A x64 -DVIBEVOLT_BUILD_SNAPSHOT_TOOL=OFF
cmake --build vst3\build --config Release --target VibeVolt -j
```

## Headless UI Snapshot Tool (Linux / Windows / macOS)

```bash
cmake -S vst3 -B vst3/build-ui -DCMAKE_BUILD_TYPE=Release -DVIBEVOLT_BUILD_VST3=OFF -DVIBEVOLT_BUILD_SNAPSHOT_TOOL=ON
cmake --build vst3/build-ui --target vibevolt-ui-snapshot -j
./vst3/build-ui/vibevolt-ui-snapshot ./previews
```
