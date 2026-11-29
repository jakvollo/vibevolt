# VibeVolt — Natywne Studio VST3 Vintage Synth & Drum Machine w C++20

> **Język / Language:** [English (`README.md`)](README.md) · **Polski**
> **Pełna dokumentacja (DevDoc), architektura, mapy MIDI, roadmapa i Changelog:** [`docs/DEVDOC.pl.md`](docs/DEVDOC.pl.md) ([English](docs/DEVDOC.md))

Otwartoźródłowe, w pełni **natywne studio VST3 w C++20 + Blend2D** skupiające **14 sprzętowo modelowanych syntezatorów i automatów perkusyjnych**, **34 układowe procesory FX** (niezależnie na każdym z 14 kanałów i na sumie Master), **14-kanałowy mikser Multi-Out (15 par stereo)**, **239 presetów fabrycznych** oraz **1333 deterministyczne parametry automatyzacji VST3** — spakowane w pojedynczą, samodzielną binarkę `VibeVolt.vst3` (~8 MB), bez WebView2, bez silnika JS i bez zewnętrznych zależności uruchomieniowych.

![VibeVolt — SH LOL z sekwencerem TIE/REST i paskiem aktywnych instrumentów](docs/images/vibevolt-shlol.png)

---

## Najważniejsze możliwości (v33)

- **100% natywny silnik DSP w C++20 (zero QuickJS / WebView2):**
  - Start wtyczki w ok. **160 ms**, obciążenie RT CPU rzędu **0.1–2.0%**, zero alokacji pamięci na wątku audio (`processMultiBus`), arytmetyka `/fp:precise`.
  - **Sample-accurate MIDI sub-block slicing** i brak „cooldownu” kliknięć (`WM_LBUTTONDBLCLK` przekazywany bezpośrednio na pady i klawisze) — szybkie granie staccato i szybkie wyzwalanie padów rejestruje 100% zdarzeń.
  - **Fizyczny DSP Power-Off:** wyłączenie nieużywanego instrumentu zwalnia jego instancję, daje dokładnie `0.0` na wyjściu i **0% CPU**.
- **Trwała konfiguracja `userconfig.json` i pełne tłumaczenie `ENG / PL` (Nowość w v33):**
  - Globalne ustawienia użytkownika zapisywane poza projektami DAW w `userconfig.json` (język, motyw, pakiet kolorów, czcionka, pozycja selektora, skala UI) z bezpiecznym powrotem do domyślnych ustawień `ENG` przy braku lub uszkodzeniu pliku.
  - Pełny interfejs po angielsku i po polsku; domyślny start zawsze w **`ENG`** aż do zmiany w Ustawieniach.
  - W pełni własne, wolne od znaków towarowych nazewnictwo 14 instrumentów, 34 efektów FX, 239 presetów, magistral VST3 oraz identyfikatorów wewnętrznych przy zachowaniu **1333/1333 bit-exact ID parametrów VST3** oraz pełnej wstecznej zgodności projektów i `.vgpreset` z v26–v32 przez warstwę aliasów FNV-1a (`LegacyAliases.h`).
- **Lemons VDS-V — do 16 dynamicznych heksagonalnych padów + tryb `EXTENDED`:**
  - Domyślnie 7 klasycznych heksagonalnych padów (100% wierny układ 1981 przy `EXT: OFF` — bit-exact bypass!), a przyciskiem **`+ PAD`** rozbudujesz zestaw do **16 padów** (klonowanie wybranego padu z zachowaniem dokładnego stroju `Hz` lub studyjne szablony: `Open Hi-Hat`, `Ride`, `Crash`, `China`, `Splash`, `Multi-Clap`, `Rim`, `Snare 2`, `Sub Kick`, `Floor Tom`).
  - Adaptacyjny układ padów w tym samym rozmiarze panelu (`1–7` duże heksagony → `8–12` kompaktowa siatka heksagonalna `3×4` → `13–16` siatka `4×4`), menu kontekstowe pod PPM i **MIDI Learn**.
  - Pełnoekranowy deck **`EXTENDED`** zamykany przyciskiem **`[X]`** (lub `Esc`), łączący dedykowaną lewą kolumnę wszystkich 10 gałek **`BASIC`** (`Pitch`, `Sweep`, `Decay`, `SSM2044`, `Balance`, `Click/Bell`, `Level`, `Pan`, `Master`, `PSU Sag`) z 6 blokami rozszerzonymi: `Tone / Metallic Alloy & FM` (`Sine/Tri/Saw/Pulse`, `EPROM 2732 / 6-Osc CMOS XOR / 24-Partial Coupled B20 Bronze / Conical China`, `Sub`, `FM`, `Bessel Harmonics`, `Sweep Time/Curve`), `Noise, Snare Wire & Wash`, `Transient & Exciter` (`Click / Stick / Beater / Rim / 3-Partial Bell / Studio Multi-Clap`), `Filter (SSM2044 / SVF do 21.8 kHz) & EQ`, `Drive + Drive Bias + Punch + Bit/Clock + Stereo Width`, `Articulation` (`Choke G1–G4`, `Attack Swell`, `Exp/Punch/Gated`, `Flam/Drag/2x–4x Roll`, `Vel→Timbre`, `Humanize`).
- **LeanDrum LM-V — wierna architektura sprzętowa & akustyczne modele modalne:**
  - Wewnętrzne 8-bitowe banki CCITT μ-law generowane 4-warstwową syntezą fizyczną (mody membran Bessela, opóźniony o 1.4 ms rezonator sprężyn werbla, 8-osobowy studyjny handclap, wczesne odbicia suchej kabiny z 1982 r. + preamp konsoli przed kwantyzacją).
  - Prawdziwy tor sprzętowy z 1982 r.: schodkowy przetwornik **AM6070 Zero-Order Hold (ZOH)** oraz **4-biegunowy filtr `CEM3320` (24 dB/okt) z ~30 ms impulsem CV ataku wyłącznie na Bass, Tomy i Congi** (Werbel/Clap/Talerze idą bezpośrednio przez op-amp `4558`).
- **Mapowanie MIDI 1:1 (styl GM):**
  - Wszystkie 4 automaty perkusyjne (`808`, `909`, `LeanDrum LM-V`, `Lemons VDS-V`) mapują każdy bęben na **dokładnie jeden unikalny klucz MIDI** od `C2 = 36` w górę — zero powtarzania padów co oktawę, a w Lemons VDS-V dodatkowo pełny **MIDI Learn** per pad.
- **Natywny interfejs wektorowy Blend2D (60 FPS):**
  - Kompaktowy, niescrollowany układ `1200×680` ze skalowaniem **1:1 o stałej proporcji** (`75% / 85% / 100% / 125% / 150%`), motywy **A: Tonal Matte** i **B: Dual-Deck Ring**, wbudowane fonty, `REAL ENV`, Multi-Out 15 par stereo i pełny bypass `VELOCITY` / `MOD WHEEL`.

---

## Wszystkie 14 instrumentów i rewizje sprzętowe

### Syntezatory melodyczne (10)

| Instrument | Rok | Przełączane rewizje sprzętowe | Architektura DSP | Presety |
|---|---:|---|---|---:|
| **Minimooo Model V** | 1970 | `Rev 1 (Discrete 3046)` / `Rev 2 (μA726 Heated)` | 3× VCO PolyBLEP, nieliniowy mikser CP3, 2× nadpróbkowany filtr drabinkowy ZDF 24 dB/okt | 18 |
| **CARP 2600** | 1971 | `Rev 1 (4012 Ladder)` / `Rev 2 (4072 Filter)` | Półmodularna konsola 3× VCO, Ring Mod, Sample & Hold, filtr 4012/4072, pogłos sprężynowy | 18 |
| **MVS20** | 1978 | `Rev 1 (Discrete V35)` / `Rev 2 (LM13600 OTA)` | Podwójny filtr Sallen-Key HPF + LPF, interaktywny Patchbay z kablami, przycisk Momentary | 18 |
| **Profit-5** | 1978 | `Rev 2 (SSM2040)` / `Rev 3 (CEM3320/3340)` | 5 głosów, matryca Poly-Mod, Hard Sync, Unison | 18 |
| **OV-Xa** | 1980 | `OV-Xa 12dB (CEM SVF)` / `OV-Xa 24dB` / `Discrete 12dB SVF` | 8 głosów, filtry CEM3320 / dyskretny SVF (`MORPH` i `BP`), panorama per-głos, Unison | 18 |
| **SH LOL** | 1982 | `Stock 1982` / `NovaMod (Sub→VCF FM)` | CEM3340 + Sub-oscylator (`-1/-2 okt`), IR3109, Arpeggiator i 16-krokowy sekwencer (`TIE`/`REST`, `RND`, `±ST`, `±OCT`, `REC`) | 18 |
| **Yahaha XD7** | 1983 | `Mk I (BA9221 12-bit DAC)` / `Mk II (16-bit Clean DAC)` | 16 głosów, 6 operatorów FM, wszystkie 32 algorytmy YM21280 (wybierak wizualny 4×4), feedback Tomisawy | 17 |
| **Vuno-106** | 1984 | `Vuno-106 (+3dB HPF)` / `Vuno-60 (Hot IR3109)` | 6-głosowy DCO, filtr OTA IR3109, analogowy BBD Chorus MN3009 (`I`, `II`, `I+II`) | 17 |
| **X-Panda** | 1984 | `X-Panda (6-Voice Classic)` / `Vatrix-12 (12-Voice Spread)` | 2× CEM3374 Linear FM, 15-trybowy filtr pole-mix CEM3372, 6-slotowa matryca modulacji | 16 |
| **VP-8000** | 1997 | `VP-8000 (1997 16-bit)` / `VP-8080 (Clean Rack)` | HyperSaw (7× Saw), Feedback Oscillator, 12/24 dB SVF, wbudowany Chorus i Delay | 18 |

### Automaty perkusyjne (4)

| Instrument | Rok | Przełączane rewizje sprzętowe | Architektura DSP | Presety |
|---|---:|---|---|---:|
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analogowe rezonatory Bridged-T + 6-oscylatorowa sieć metaliczna, MIDI 1:1, 16-krokowy sekwencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Do **16 adaptacyjnych padów**, układ 1981 + tryb **`EXTENDED`** (`BASIC` + 6 bloków, 24-modalne talerze B20), **MIDI Learn 1:1**, `PSU SAG` | 16 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Akustyczne 8-bit CCITT μ-law EPROM-y, **AM6070 ZOH**, **4-biegunowy `CEM3320` z ~30 ms impulsem CV** (BD/Tomy/Conga), MIDI 1:1 | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analogowe BD/SD/Tomy/RS/CP + 6-bitowy ZOH PCM dla hi-hatów i talerzy, MIDI 1:1 | 16 |

Łącznie: **239 presetów fabrycznych** (wbudowanych w binarkę i zsynchronizowanych jako `.vgpreset` w [`presets/`](presets/)).

---

## Studio FX Rack — 34 modele układowe (Master + 14× Channel FX)

Pełny 6-slotowy rack efektów działa zarówno jako **Global Master FX**, jak i **niezależnie na każdym z 14 kanałów** (przełączanie zakresem `MASTER` / `MOOO` .. `VDSV` na górnym pasku FX Racka):

| Sekcja FX | Modele układowe | Szczegóły |
|---|---|---|
| **1. Drive & Saturation (12)** | **1073 Vape**, **TAR** (`LM308` + `1N914` Si + `Ruetz`), **Ivanez VS-808**, **Big Muv**, **GROSS DS-V**, **ALONE Ventaur**, **Vuzz Face Ge**, **GROSS HM-V** (żyratory SVF `87 Hz` & `1.24 kHz`), **12AX7 Triode Tube**, **Wavefolder**, **VPC60 12-Bit**, **Bitcrusher 1–12b** | **2× oversampling** dla układów analogowych, wbudowany przełącznik pre-gain **Boost (`0 / +12 / +24 dB`, kółko ±2 dB)**, w Bitcrusherze płynna redukcja `12→1 bit` + ZOH Sample-Rate Reduction `48 kHz → 300 Hz` (Master i wszystkie 14 kanałów) |
| **2. Modulation (6)** | **GROSS CE-V Chorus**, **Dimension V**, **Volina Ensemble**, **Vutron 2Phase**, **Small Stone Vaser**, **VXR V117 Flanger** | Opcjonalna synchronizacja tempa (`SYNC` z BPM / DAW) |
| **3. Stereo Delay (5)** | **Space Vibe 201**, **Memory Van VVD**, **P3 Evoplex**, **2290 Duck Delay**, **Oil Container** | Niezależny czas L/R + `L·SY` / `R·SY` BPM Sync, tryb **Ping-Pong**, dynamiczny Ducking, Feedback, Hi-Cut |
| **4. Reverb (5)** | **224 Concert Hall**, **140 Steel Plate**, **3-Spring Tank**, **VRS Wood Room**, **Shimmer** | Pre-Delay, Size, Decay, Damping, Stereo Width, Mix |
| **5. Console EQ (3)** | **4000V Console EQ**, **VQP1A Tube**, **550 Proportion V** | 3-pasmowa korekcja studyjna |
| **6. Compressor & Limiter (3+1)** | **V-Bus VCA**, **LA-VA Opto Tube**, **V176 FET Limiter** + **Brickwall Limiter** | Threshold, Ratio, Makeup, Output + podgląd na żywo na oscyloskopie |

![Studio FX Rack — TAR z Boost +24dB i 2290 Duck Delay](docs/images/vibevolt-fx-rack.png)

---

## Galeria interfejsu

| Lemons VDS-V (do 16 adaptacyjnych padów + MIDI Learn) | Lemons VDS-V — Tryb `EXTENDED` (`BASIC` + 6 bloków + `[X]`) |
|---|---|
| ![Lemons VDS-V](docs/images/vibevolt-vdsv.png) | ![Lemons VDS-V EXTENDED](docs/images/vibevolt-vdsv-extended.png) |

| Mixer 14 (Multi-Out + DSP Power-Off) | Motyw B: Dual-Deck Ring + Panel boczny |
|---|---|
| ![Mixer 14](docs/images/vibevolt-mixer14.png) | ![Motyw B: Dual-Deck Ring](docs/images/vibevolt-dualdeck.png) |

---

## Instalacja wtyczki VST3 (Windows x64)

1. Pobierz najnowszy artefakt **`VibeVolt-v33-Windows-x64-VST3-Host`** z zakładki **Actions** ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
2. Rozpakuj archiwum i uruchom **`install-vst3.bat`** (albo ręcznie skopiuj `VibeVolt.vst3` do `C:\Program Files\Common Files\VST3\VibeVolt.vst3`).
3. W swoim DAW przeskanuj wtyczki VST3 i załaduj **VibeVolt**.

> Ustawienia globalne, własne presety (`.vgpreset`) oraz własne pakiety motywów są przechowywane poza binarką w folderach użytkownika:
> - `%APPDATA%\VibeVolt\userconfig.json` *(trwałe ustawienia globalne UI i języka)*
> - `Documents\VibeVolt\presets\<instrument>\` *(dostępne też z przeglądarki presetów przez Eksport/Import `.vgpreset`)*
> - `Documents\VibeVolt\themes\packs\`

---

## Sterowanie i skróty

- **Klawiatura PC (QWERTY):** dolna oktawa `Z X C V B N M` (półtony `S D G H J`), górna oktawa `Q W E R T Y U I O P` (półtony `2 3 5 6 7 9 0`).
- **Gałki i suwaki:** przeciąganie góra/dół (`Shift` = precyzyjna regulacja), kółko myszy, dwuklik = reset do wartości domyślnej.
- **PPM na parametrze:** otwiera menu kontekstowe (ręczne wpisanie wartości, kanoniczne ID, numer parametru VST3, przypisywanie Makr / Velocity / Mod Wheel).
- **Lemons VDS-V:** `+ PAD` klonuje wybrany pad lub dodaje z szablonu (do 16 padów); **PPM na padzie** otwiera MIDI Learn, szybką zmianę nazwy, przełączenie karty `DRUM/METAL`, duplikację i usunięcie; `EXTENDED ▸` otwiera pełny silnik perkusyjny z kolumną `BASIC` i zamykaniem przez **`[X]`** / `Esc`.
- **Sekwencer SH LOL:** **PPM na kroku** przełącza `NUTA → TIE → REST → NUTA`, a tryb `REC` nagrywa kroki z klawiatury/MIDI.
- **Ustawienia (ikona koła zębatego):** wybór języka `ENGLISH (DEFAULT)` / `POLSKI (PL)`, motywu A/B, skali `75–150%`, czcionki, pozycji selektora instrumentów, symulacji `REAL ENV` oraz historii wersji (`v33 · ZMIANY`).

---

## Budowanie ze źródeł (C++20 + CMake)

### 1. Regeneracja wbudowanych zasobów (opcjonalnie po zmianach w `src/state/`)

```bash
node --experimental-strip-types scripts/generate-native-assets.mjs
node --experimental-strip-types scripts/sync-presets.mjs
```

### 2. Kompilacja natywnej wtyczki Windows x64 VST3

```powershell
cmake -S vst3 -B vst3/build -G "Visual Studio 17 2022" -A x64 -DVIBEVOLT_BUILD_SNAPSHOT_TOOL=OFF
cmake --build vst3/build --config Release --target VibeVolt -j
```

### 3. Headless Linux/macOS UI Snapshot CLI (regresje wizualne Blend2D)

```bash
cmake -S vst3 -B build-ui -DCMAKE_BUILD_TYPE=Release -DVIBEVOLT_BUILD_VST3=OFF
cmake --build build-ui -j
./build-ui/vibevolt-ui-snapshot ./ui-snapshots
```

---

## Dokumentacja i licencja

- **DevDoc projektu (filozofia, architektura, tryb `EXTENDED`, mapy MIDI, roadmapa i pełny Changelog):** [`docs/DEVDOC.pl.md`](docs/DEVDOC.pl.md) · [`docs/DEVDOC.md`](docs/DEVDOC.md)
- Architektury układów, filtry i różnice między rewizjami: [`docs/SCHEMATICS.md`](docs/SCHEMATICS.md)
- Konfiguracja 15 wyjść stereo Multi-Out w DAW: [`docs/VST_MULTI_OUT.md`](docs/VST_MULTI_OUT.md)
- Format plików presetów `.vgpreset`: [`docs/PRESET_FILES.md`](docs/PRESET_FILES.md)
- Licencja: [GNU GPLv3](LICENSE) *(dotyczy wyłącznie kodu źródłowego programu; wszelka muzyka i audio wyrenderowane w VibeVolt w 100% należą do Ciebie i mogą być wydawane komercyjnie bez żadnych opłat)*
