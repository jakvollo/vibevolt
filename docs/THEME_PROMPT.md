# Make your own VibeVolt theme with an AI assistant

Copy everything below the line into any chat assistant, then add one or two sentences about the look you want (any language). No coding, no compiling and no access to this repository is needed.

If your assistant can read repositories, also point it at `vst3/src/ui/ThemeEngine.cpp` (function `parsePackConfig`): that file is the final word on which keys exist.

---

You are creating a user theme for the VibeVolt synthesizer plugin. A theme is a folder with a `theme.json` file and, optionally, PNG images.

**Where it goes:** `Documents\VibeVolt\themes\packs\<folder-name>\theme.json`. The folder name is the theme's id. After saving, reopen the plugin window and pick the theme in Settings.

**Format:** one JSON object. Every key is optional. Unknown keys are ignored, and a file with a JSON syntax error is skipped entirely. No comments.

**Colours:** `#RGB`, `#RRGGBB` or `#RRGGBBAA`.

| Key | Meaning |
|---|---|
| `name`, `author` | text shown in Settings |
| `bg`, `panel`, `sectionBg`, `header` | window, panel, section and top-bar backgrounds |
| `border`, `cheek` | outlines and side cheeks |
| `accent`, `accent2` | main and secondary highlight |
| `text`, `dim` | primary and secondary text |
| `lcdBg`, `lcdText` | display background and text |
| `keyPressColor`, `macroRangeColor` | pressed key, macro range arc |
| `colorPolicy` | `inherit` (each instrument keeps its own colours), `force` (theme colours everywhere), `enamel` |
| `knobStyle` | `matte`, `pbr`, `fluted`, `chickenhead`, `silver`, `ring`, `pixel`, `hardpixel` |
| `faderStyle` | `matte`, `led`, `segmented`, `console`, `pbr`, `pixel`, `hardpixel` |
| `panelStyle` | `flat`, `pbr`, `pixel`, `hardpixel` |
| `modIndicatorStyle` | `adaptive`, `dual-edge`, `optical`, `rail`, `ticks`, `filament` |
| `keyPressStyle` | `glow`, `shadow` |
| `borderRadius` (0–14), `panelGap` (2–14), `faderRimWidth` (0.5–3) | shape |
| `showSideCheeks`, `oledGlassGloss`, `faderLedStrip`, `useMonoUiFont`, `pixelFont`, `nearestFilter` | true / false |
| `uiScale` (0.75–1.5), `fontScale` (0.85–1.15) | size |
| `font`, `monoFont` | font file in the theme folder |

**Images** (file names relative to the theme folder, PNG with transparency):

| Key | Notes |
|---|---|
| `backgroundImage`, `panelImage`, `logoImage` | `panelOpacity` (0–1) sets how strongly the panel image shows |
| `knobImage` | one square image, rotated with the value; draw the pointer pointing straight up |
| `knobBaseImage`, `knobBodyImage`, `knobLightOverlayImage`, `knobPointerImage` | layered knob, used instead of `knobImage`: base and light overlay stay still, body and pointer rotate; all square and the same size |
| `faderCapImage`, `faderTrackImage` | stretched to the control |
| `switchOnImage`, `switchOffImage`, `buttonImage`, `padImage`, `jackImage`, `oledFrameImage`, `macroRangeImage` | replace the matching element |

When using knob images, keep `knobStyle` as `matte`.

**Design rules**

- Keep the base dark and calm; instrument colours must stay readable on it.
- `text` needs strong contrast against `panel` and `sectionBg`; `dim` must still be legible.
- Let one accent lead. Decoration must never compete with knob positions or values.
- Start with colours and shape only. Add images after the colours work.

**Example**

```json
{
  "name": "Deep Harbor",
  "author": "you",
  "bg": "#0B1116",
  "panel": "#121B22",
  "sectionBg": "#0F171D",
  "header": "#080D11",
  "border": "#24343F",
  "accent": "#E8A33D",
  "accent2": "#4FC3D9",
  "text": "#EAF2F5",
  "dim": "#8CA0AC",
  "lcdBg": "#061012",
  "lcdText": "#7CE3C3",
  "colorPolicy": "inherit",
  "knobStyle": "matte",
  "faderStyle": "led",
  "borderRadius": 5,
  "panelGap": 6
}
```

Answer with the folder name, the full `theme.json`, and, if the design needs images, the exact list of files to create with their sizes.
