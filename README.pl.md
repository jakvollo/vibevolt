# VibeVolt — Natywne Studio VST3 Vintage Synth & Drum Machine w C++20

> **Język / Language:** [English (`README.md`)](README.md) · **Polski**

Otwartoźródłowe, w pełni **natywne studio VST3 w C++20 + Blend2D** skupiające **14 sprzętowo modelowanych syntezatorów i automatów perkusyjnych**, **34 układowe procesory FX** (niezależnie na każdym z 14 kanałów i na sumie Master), **14-kanałowy mikser Multi-Out (15 par stereo)**, **244 presety fabryczne** oraz **1333 deterministyczne parametry automatyzacji VST3** — spakowane w pojedynczą, samodzielną binarkę `VibeVolt.vst3` (~8 MB), bez WebView2, bez silnika JS i bez zewnętrznych zależności uruchomieniowych.

> **Autorstwo i kod generowany przez AI:** Cały kod źródłowy tego projektu jest w całości wygenerowany przez AI pod bezpośrednim nadzorem i weryfikacją autora projektu. Wszystkie pomysły, kierunek rozwoju, specyfikacje funkcji, oceny brzmieniowe, decyzje UX oraz roadmapa zostały w pełni ustalone przez autora projektu.

![VibeVolt — SH LOL z sekwencerem TIE/REST i paskiem aktywnych instrumentów](docs/images/vibevolt-shlol.png)

---

## Najważniejsze możliwości (v35)

- **100% natywny silnik DSP w C++20 (zero QuickJS / WebView2):**
  - Start wtyczki w ok. **160 ms**, obciążenie RT CPU rzędu **0.1–2.0%**, zero alokacji pamięci na wątku audio (`processMultiBus`), arytmetyka `/fp:precise`.
  - **Sample-accurate MIDI sub-block slicing** i brak „cooldownu” kliknięć (`WM_LBUTTONDBLCLK` przekazywany bezpośrednio na pady i klawisze) — szybkie granie staccato i szybkie wyzwalanie padów rejestruje 100% zdarzeń.
  - **Fizyczny DSP Power-Off (`[X]`):** wyłączenie nieużywanego instrumentu zwalnia jego instancję, daje dokładnie `0.0` na wyjściu i **0% CPU**; ujednolicone sterowanie `Mute` + `[X]` na kapsułkach TopBar, w wybieraku instrumentów, panelu bocznym i pasku kompaktowym.
- **Poprawka kierunku BPM Sync, prawdziwe Mono Legato i `Host Stop = Panic` (Nowość w v35):**
  - Naprawiony **kierunek pokrętła BPM Sync** we wszystkich LFO, efektach modulacji i stereo delayach (`4/1` najwolniej → `1/32` najszybciej dla częstotliwości; `1/32` najkrócej → `1/1` najdłużej dla opóźnień).
  - **Prawdziwy powrót nuty w trybie Mono / Mono-Unison (last-note priority, `MonoNoteStack`)** na wszystkich 9 syntezatorach mono i mono-unison (`MiniMooo`, `SH LOL`, `MVS20`, `CARP 2600`, `Vuno-106`, `OV-Xa`, `Profit-5`, `VP-8000`, `X-Panda`).
  - **`Host Stop = Panic`** (domyślnie włączone, przełączane w Ustawieniach): zatrzymanie transportu DAW wycisza przytrzymane nuty i zsynchronizowane sekwencery (`DAW`), pozwalając ogonom Reverb/Delay naturalnie wybrzmieć — nigdy nie przerywa samodzielnego grania przy zatrzymanym DAW.
- **Workflow sekwencerów na żywo — `PLAY ALL`, chwilowy `REPEAT`, malowanie kroków i Pattern Chain (Nowość w v35):**
  - Zgrany fazowo przycisk **`ALL` / `STOP`** na górnym pasku uruchamia wszystkie aktywne automaty perkusyjne i `SH LOL` dokładnie w fazie kroku 0; **chwilowy `REP` (`1/2/4/8` kroków)** zapętla kroki na żywo, a zegar główny biegnie dalej w tle, więc puszczenie wraca dokładnie w fazę.
  - **Malowanie kroków przeciągnięciem myszy (drag-paint)**, cofane **`CLR`** (LPM ścieżka / Shift+LPM lub PPM wszystkie ścieżki), **4 sloty sekwencji (`A B C D`)** oraz skwantyzowany do taktu **`CHN` Pattern Chain** (`0–8` taktów kółkiem myszy, zapisywany ze stanem projektu).
- **Tor sygnałowy `Vuno-106` 1:1, brak retriggera przy zmianie parametrów i charakterne presety bas/lead (Nowość w v37):**
  - Naprawiono retriggerowanie przytrzymanej nuty przy zmianie/puszczeniu suwaka i powtarzaniu klawiszy systemu (`WM_CAPTURECHANGED` / `WM_KEYDOWN`) oraz dodano płynne wygładzanie parametrów 3.5 ms pod automatyzację w DAW.
  - Zrównano **`Vuno-106`** 1:1 z klasycznym torem analogowym: `DCO (skompensowany DC impulsu + mocny sub) → IR3109 24 dB OTA VCF (zakres ENV 7.2 oktawy) → BA662 VCA → globalny 4-pozycyjny HPF po VCA (+3.8 dB 125 Hz Bass Boost) → stereofoniczny MN3009 BBD Chorus (2-biegunowy filtr 9.5 kHz + komplementarna faza stereo)` + trójkątne LFO.
  - Dodano **8 mocnych presetów basowych i leadowych z „mięsem” i makrem `CHARACTER`** — w tym **`Raw 106 Punch Synth Bass`**, **`Acid Sub Growl 106`** oraz **`Razor BBD Synth Lead`** (**252 presety fabryczne**).
- **Pełne Undo/Redo UI+DSP, 6 kształtów LFO w `OV-Xa` i czysta modulacja Velocity (v36):**
  - **`Ctrl+Z` / `Ctrl+Y` (Przyciski strzałek) UI+DSP Undo/Redo** cofa każde pokrętło, suwak, przełącznik, listę, preset, kabel, sekwencję i parametr hosta bez dopisywania samych zmian zakładek; **`OV-Xa`** ma **6 kształtów LFO** (`SINE`, `TRI`, `SAW`, `R-SAW`, `SQR`, `S&H`), płynniejsze granice modulacji PWM oraz dokładne odczyty Hz LFO; modulator **`VELOCITY`** działa wyłącznie w oparciu o dynamikę nut (bez pokrętła).
- **Randomizer `RND`, ramka `MULTI`, przebudowane talerze i 8 sprzętowych motywów (v35):**
  - Randomizer brzmienia **`RND`** (nie rusza głośności, BPM ani rewizji) oraz półprzezroczysta niebieska **ramka zaznaczania w trybie `MULTI`**.
  - Przebudowany **silnik talerzy VDS-V** (4-stopniowy rozproszony szum metaliczny przez kaskadę allpass, dynamiczne tłumienie HF, naturalny ping Ride bow/bell, stożkowy atak China; **`EXT: OFF` pozostaje w 100% bit-exact**), dopracowany **`Vump! 1984 OV Brass`** + makro **`CHARACTER` (Macro 1)** we flagowych presetach oraz uczciwe opisowe nazwy (**244 presety fabryczne**).
  - **8 wbudowanych motywów kolorystyczno-sprzętowych** (`Midnight Amber`, `Nordic Lab`, `Phosphor CRT`, `Synthwave Dusk` oraz nowe **`Bakelite 1974`** z żebrowanymi gałkami i suwakami konsolowymi, **`Silver Hi-Fi`** ze szczotkowanym aluminium, **`Tweed Valve`** z gałkami chicken-head i **`Cyber Matrix LED`** z 14-segmentowymi suwakami LED) w kompaktowym selektorze **`< [Dropdown] >`** w Ustawieniach obsługującym dowolną liczbę paczek z `Documents/VibeVolt/themes/packs/`.
- **Lemons VDS-V & LeanDrum LM-V — wierna architektura sprzętowa:**
  - `Lemons VDS-V`: do **16 adaptacyjnych padów** (przeciąganie, grupy Choke `G1–G4`, MIDI Learn 1:1), bit-exact układ 1981 (`EXT: OFF`), pełny deck **`EXTENDED`** zamykany przez `[X]`/`Esc` oraz 5×16 Warsztatów Talerzy.
  - `LeanDrum LM-V`: autorskie 8-bitowe banki CCITT μ-law przez schodkowy **AM6070 ZOH** i **4-biegunowy filtr `CEM3320` (~30 ms impuls CV) na Bass, Tomy i Congi**.
- **Trwała konfiguracja `userconfig.json`, dymki `Marka · Model` i pełne tłumaczenie `ENG / PL`:**
  - Globalne ustawienia użytkownika poza projektami DAW (`userconfig.json`), czyste krótkie nazwy modeli na panelu z pełnym **`Marka · Model`** w dymkach podpowiedzi oraz **1333/1333 deterministycznych ID parametrów VST3** (100% wstecznej kompatybilności sesji v26–v34).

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
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analogowe rezonatory Bridged-T + 6-oscylatorowa sieć metaliczna, Choke G1–G4, MIDI 1:1, 16-krokowy sekwencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Do **16 adaptacyjnych padów** (przeciąganie + Choke G1–G4), układ 1981 + tryb **`EXTENDED`** (`BASIC` + 6 bloków, 24-modalne talerze B20/China), **MIDI Learn 1:1**, `PSU SAG`, 5×16 Warsztatów Talerzy | 21 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Akustyczne 8-bit CCITT μ-law EPROM-y, **AM6070 ZOH**, **4-biegunowy `CEM3320` z ~30 ms impulsem CV** (BD/Tomy/Conga), Choke G1–G4, MIDI 1:1 | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analogowe BD/SD/Tomy/RS/CP + 6-bitowy ZOH PCM dla hi-hatów i talerzy, Choke G1–G4, MIDI 1:1 | 16 |

Łącznie: **244 presety fabryczne** (wbudowanych w binarkę i zsynchronizowanych jako `.vgpreset` w [`presets/`](presets/)).

---

## Studio FX Rack — 34 modele układowe (Master + 14× Channel FX)

Pełny 6-slotowy rack efektów działa zarówno jako **Global Master FX**, jak i **niezależnie na każdym z 14 kanałów** — automatycznie podąża za instrumentem wybranym w głównym selektorze, z szybkim przełącznikiem **`INSTRUMENT · <NAZWA>` | `MASTER (MIX)`** bezpośrednio w nagłówku FX Racka:

| Sekcja FX | Modele układowe | Szczegóły |
|---|---|---|
| **1. Drive & Saturation (12)** | **1073 Vape**, **TAR** (`LM308` + `1N914` Si + `Ruetz`), **Ivanez VS-808**, **Big Muv**, **GROSS DS-V**, **ALONE Ventaur**, **Vuzz Face Ge**, **GROSS HM-V** (żyratory SVF `87 Hz` & `1.24 kHz`), **12AX7 Triode Tube**, **Wavefolder**, **VPC60 12-Bit**, **Bitcrusher 1–12b** | **2× oversampling** dla układów analogowych, wbudowany przełącznik pre-gain **Boost (`0 / +12 / +24 dB`, kółko ±2 dB)**, w Bitcrusherze płynna redukcja `12→1 bit` + ZOH Sample-Rate Reduction `48 kHz → 300 Hz` (Master i wszystkie 14 kanałów) |
| **2. Modulation (6)** | **GROSS CE-V Chorus**, **Dimension V**, **Volina Ensemble**, **Vutron 2Phase**, **Small Stone Vaser**, **VXR V117 Flanger** | Dokładnie skalibrowany `RATE` (`0.06–6.60 Hz`) + opcjonalna synchronizacja tempa (`SYNC` z BPM / DAW) |
| **3. Stereo Delay (5)** | **Space Vibe 201**, **Memory Van VVD**, **P3 Evoplex**, **2290 Duck Delay**, **Oil Container** | Niezależny czas L/R + **`LINK` L/R** + `L·S` / `R·S` BPM Sync, płynne wygładzanie ~14 ms, tryb **Ping-Pong**, dynamiczny Ducking, Feedback, Hi-Cut |
| **4. Reverb (5)** | **224 Concert Hall**, **140 Steel Plate**, **3-Spring Tank**, **VRS Wood Room**, **Shimmer** | Pre-Delay, Size, Decay, Damping, Stereo Width, Mix |
| **5. Console EQ (3)** | **4000V Console EQ**, **VQP1A Tube**, **550 Proportion V** | 3-pasmowa korekcja studyjna |
| **6. Compressor & Limiter (3+1)** | **V-Bus VCA**, **LA-VA Opto Tube**, **V176 FET Limiter** + **Brickwall Limiter** | Threshold, Ratio, Makeup, Output + podgląd na żywo na oscyloskopie |

![Studio FX Rack — TAR z Boost +24dB, 2290 Duck Delay LINK i przełącznikiem INSTRUMENT/MASTER](docs/images/vibevolt-fx-rack.png)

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

1. Pobierz najnowszy artefakt **`VibeVolt-v37-Windows-x64-VST3-Host`** z zakładki **Actions** ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
2. Rozpakuj archiwum i uruchom **`install-vst3.bat`** (albo ręcznie skopiuj `VibeVolt.vst3` do `C:\Program Files\Common Files\VST3\VibeVolt.vst3`).
3. W swoim DAW przeskanuj wtyczki VST3 i załaduj **VibeVolt**.

> Ustawienia globalne, własne presety (`.vgpreset`), oraz własne pakiety motywów są przechowywane poza binarką w folderach użytkownika:
> - `%APPDATA%\VibeVolt\userconfig.json` *(trwałe ustawienia globalne UI i języka)*
> - `Documents\VibeVolt\presets\<instrument>\` *(dostępne też z przeglądarki presetów przez Eksport/Import `.vgpreset`)*
> - `Documents\VibeVolt\themes\packs\`

---

## Sterowanie i skróty

- **Klawiatura PC (QWERTY):** dolna oktawa `Z X C V B N M` (półtony `S D G H J`), górna oktawa `Q W E R T Y U I O P` (półtony `2 3 5 6 7 9 0`).
- **Undo / Redo i `RND`:** `Ctrl+Z` / `Ctrl+Y` (`Ctrl+Shift+Z`) lub przyciski strzałek Undo/Redo na pasku kompaktowym; `RND` losuje brzmienie bez ruszania głośności, BPM i rewizji.
- **Gałki i suwaki:** przeciąganie góra/dół (`Shift` = precyzyjna regulacja), kółko myszy, dwuklik = reset do wartości domyślnej; w trybie **`MULTI`** przeciągnij niebieską ramkę na tle panelu, aby zaznaczyć wiele kontrolek naraz.
- **PPM na parametrze:** otwiera menu kontekstowe (ręczne wpisanie wartości, kanoniczne ID, numer parametru VST3, przypisywanie Makr / Velocity / Mod Wheel; `VELOCITY` moduluje cele wyłącznie z dynamiki nut).
- **Sekwencery (`808`, `909`, `LM-V`, `VDS-V`, `SH LOL`):** przeciągaj po krokach aby malować on/off; przytrzymaj **`REP`** aby zapętlić kroki na żywo (PPM zmienia długość `1/2/4/8`); sloty **`A B C D`** (LPM wczytaj/zapisz, PPM zapisz, Shift+PPM wyczyść, kółko myszy ustawia liczbę taktów **`CHN`** `0–8`); przycisk **`ALL` / `STOP`** na TopBar uruchamia/zatrzymuje wszystkie aktywne sekwencery w fazie.
- **Grupy Choke (`808`, `909`, `LM-V`, `VDS-V`):** PPM na dowolnym głosie/padzie ustawia `Choke: OFF / G1–G4` (bezklikowy fade-out 4 ms).
- **Lemons VDS-V:** `+ PAD` klonuje lub dodaje pad z szablonu (do 16 padów); **przeciąganie padów** zmienia kolejność wizualną przy stałym ID i nucie MIDI 1:1; **PPM na padzie** otwiera MIDI Learn, Choke Group, zmianę nazwy, `DRUM/METAL`, duplikację i usunięcie; `EXTENDED ▸` zamykane przez **`[X]`** / `Esc`.
- **Ustawienia (ikona koła zębatego):** wybór języka `ENGLISH (DEFAULT)` / `POLSKI (PL)`, motywu A/B, kompaktowy selektor motywów (**8 wbudowanych motywów kolorystyczno-sprzętowych** + dowolna liczba własnych paczek z dysku), skala `75–150%`, czcionka, pozycja selektora, `REAL ENV`, **`HOST STOP = PANIC`** oraz historia wersji (`v37 · ZMIANY`).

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

- Architektury układów, filtry i różnice między rewizjami: [`docs/SCHEMATICS.md`](docs/SCHEMATICS.md)
- Konfiguracja 15 wyjść stereo Multi-Out w DAW: [`docs/VST_MULTI_OUT.md`](docs/VST_MULTI_OUT.md)
- Format plików presetów `.vgpreset`: [`docs/PRESET_FILES.md`](docs/PRESET_FILES.md)
- Licencja: [GNU GPLv3](LICENSE) *(dotyczy wyłącznie kodu źródłowego programu; wszelka muzyka i audio wyrenderowane w VibeVolt w 100% należą do Ciebie i mogą być wydawane komercyjnie bez żadnych opłat)*
