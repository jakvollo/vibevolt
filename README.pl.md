# VibeVolt

> **Język / Language:** [English (`README.md`)](README.md) · **Polski**

**17 instrumentów · 675 presetów · Natywne C++20 + Blend2D · Zero web runtime**

Zagraj soczysty bas na `3003`, dołóż melodię `SH-LOL`, odpal perkusję `HEX-V` — wszystko w jednym błyskawicznym, natywnym studiu. Każdy instrument możesz wysłać na osobną ścieżkę w DAW.

[Co wyróżnia VibeVolt](#highlights) · [Motywy](#themes) · [Posłuchaj](#songs) · [Brzmienie i fizyka](#sound) · [FX](#fx) · [Modulacja](#mod) · [Start](#start) · [Architektura techniczna](#tech)

![HEX-V · Forgebit · Signal Through Fog](docs/images/forgebit-vdsv.png)

<a id="highlights"></a>

## Dlaczego VibeVolt jest inny niż reszta

- **Pełne 17-instrumentowe studio vintage w jednej binarce** — 13 sprzętowo modelowanych syntezatorów i 4 automaty perkusyjne, każdy z własnym panelem, sekwencerem lub arpeggiatorem, 6-blokowym rackiem FX i osobnym wyjściem stereo.
- **Fizyka otoczenia per instrument (`REAL ENV`)** — ustaw temperaturę i wilgotność osobno dla każdego instrumentu i usłysz, jak zmienia się stabilność stroju oraz odpowiedź filtra między zimnym studiem a rozgrzaną sceną.
- **Zewnętrzne audio przez `EXT IN`** — skieruj dowolny ślad DAW na sidechain VibeVolta, przepuść go przez własny, zapisywany **rack FX `EXT IN`**, zmiksuj z syntezatorami i steruj modulacją przez **`EXT FLW`**.
- **Modulacja rytmiczna, którą gra się jak instrument** — euklidesowe i polirytmiczne kształty LFO (`3+3+2`, `5 IN 8`, `STEP 8`, `BOUNCE`), detektory obwiedni na sygnale instrumentów *oraz* wejściu zewnętrznym, a do tego **128 w pełni izolowanych slotów makr** — dwa instrumenty mogą mieć własne makro `"CHARACTER"` bez najmniejszej kolizji.
- **Sześć niezależnych sekwencerów zsynchronizowanych jednym klikiem** — `SYNC STEP` jednorazowo wyrównuje grające głowice z zachowaniem lokalnego swingu i łańcuchów `A–D`. Przytrzymaj `REP`, by tworzyć żywe loopy — po puszczeniu fraza rusza dokładnie od kolejnego słyszalnego kroku.
- **Brzmienia z dzieciństwa** — paczka presetów w klimacie gier: 8-bit, 16-bit, menu konsoli (`Super Dario Horse`, `Underwater Level`, `Wee Shop Bossa Keys`) i długi `Station Two Startup`. Wszystko z syntezy, bez sampli.
- **Motywy, które zmieniają cały instrument, nie tylko kolor** — [zobacz poniżej](#themes).

<a id="themes"></a>

## Nowe motywy

![West 259 · Novabit](docs/images/novabit-west259.png)

- **`Novabit`** — science fiction w detalu: ruchome fadery, tęczówkowe gniazda w patchbayu i sześciokątne pady, przez które po każdym uderzeniu przechodzi fala światła.
- **`VOLT`** (domyślny) — ciemny, czytelny, ze świecącymi obwódkami gałek w kolorze sekcji.

![MS-XX · VOLT](docs/images/volt-msxx.png)

- **`Forgebit`** — pikselowy klasyk, teraz także w opcjonalnej wersji **NEW** przełączanej jednym przyciskiem.
- **`Orbit`** — głęboki kosmos, fadery jako statki z promieniem światła.
- **`Vector`, `Plotter`, `Cockpit`, `Rawbit`** — od kreślarskiej deski po lakierowane panele z podświetlanymi klawiszami.

Kilka instrumentów ma dodatkowo własny jasny i ciemny wariant panelu.

**Chcesz własny motyw?** Wklej [gotowy prompt](docs/THEME_PROMPT.md) do dowolnego asystenta AI, opisz wygląd, a dostaniesz `theme.json` do wrzucenia w folder motywów. Bez programowania.

<a id="songs"></a>

## Trzy presety, jeden gotowy utwór

Wybierz tę samą nazwę na **3003**, **SH-LOL** i podanym automacie. Włącz **PLAY** na każdej partii i kliknij **SYNC STEP** na lewo od synchronizacji BPM. Trzy niezależne sekwencery zepną się razem i odegrają ośmiotaktowy aranż.

| Odsłuch MP3 | Perkusja | BPM | Kolejność taktów |
|---|---|---:|---|
| [Midnight Relay](docs/audio/midnight-relay.mp3) | 9009 | 120 | A A B B C C C D |
| [Signal Through Fog](docs/audio/signal-through-fog.mp3) | HEX-V | 96 | A A B B C C D D |
| [Velvet Circuit](docs/audio/velvet-circuit.mp3) | LM‑V | 112 | A A A B C C D D |

![SH-LOL · Matrix LED · Signal Through Fog](docs/images/matrix-shlol.png)

- **Łam frazę na żywo przez `REP`.** Przytrzymaj `REP` dla pętli 1, 2, 4 lub 8 kroków. Po puszczeniu odtwarzanie płynnie wraca od kroku następującego po ostatnim usłyszanym. `SYNC BPM` kopiuje samo tempo; `SYNC STEP` wyrównuje też grające głowice z zachowaniem swingu. Pierwszeństwo ma synchronizacja z DAW.
- **Zbuduj własny zestaw perkusyjny.** Sklonuj dowolny pad `HEX-V`, zmień jego silnik głosu i rozbuduj zestaw do **16 dynamicznych padów**. Przeciągaj pady w wygodne miejsca bez zmiany przypisania MIDI i łącz je grupami choke.

<a id="sound"></a>

## Zmieniaj sam układ elektroniczny

![MS-XX · Forgebit · S&H Patchbay Droid](docs/images/forgebit-mvs20.png)

- **Rewizje układów.** Porównaj dwa charaktery filtra `MS-XX` albo przełącz odtwarzanie próbek `LM-V` z 35 na chropowate 28 kHz. W `MS-XX` gałka `MOD AMT` skaluje wyłącznie połączenia patchbaya — po wypięciu kabli odcięcie filtra zostaje na miejscu.
- **Natychmiastowe warstwy (`MIDI PIN`).** Przypnij instrument do wejścia MIDI, przejdź na drugi syntezator i graj na obu jednocześnie — zwalnianie nut działa czysto nawet po odpięciu.
- **Inteligentne losowanie `RND 2.0`.** Losuj pojedynczą barwę w muzycznych zakresach dopasowanych do jej silnika, zachowując tempo, głośność i rewizję układu.
- **`VU106 Extended`.** Otwórz niezależną obwiednię filtra, dodaj drugi suboscylator, rozsuń głosy i poszerz chór BBD — wyłącz `EXT`, by wrócić do klasycznego toru.
- **`3003` stworzony pod acid na żywo.** Klasyczny krokowy `SLIDE` 60 ms (łączący nawet ostatnią nutę slotu A z początkiem B) plus osobny klawiaturowy `MIDI GLIDE` (0–500 ms) oraz jasny i grafitowy panel.

<details>
<summary>Wszystkie 17 instrumentów</summary>

- **13 syntezatorów:** `MOO-D`, `CARP 26`, `Strina`, `West 259`, `MS-XX`, `Prompt-5`, `V-Xa`, `SH-LOL`, `3003`, `XD7`, `VU106`, `X-Panda`, `HS8000`
- **4 automaty perkusyjne:** `8008`, `9009`, `LM-V`, `HEX-V`

[Presety](presets/) · [Schematy DSP](docs/SCHEMATICS.md)

</details>

<a id="mod"></a>

## Zagraj rytm samym filtrem

![West 259 · Cockpit](docs/images/cockpit-west259.png)

1. Podepnij LFO **`3+3+2`** na odcięcie filtra, przełącz na **`5 IN 8`** i przesuwaj `PHASE`. Jeden cykl obejmuje cały wzór rytmiczny.
2. Skieruj ENV w trybie **`TRANSIENT`** lub **`FOLLOW`** na głębokość LFO — napędzaj modulację uderzeniami syntezatora, nutami MIDI, krokami sekwencera, **`AUDIO FLW`** (miks przed masterem) albo **`EXT FLW`** (izolowane wejście zewnętrzne). Niezależne `SENS` i `SMOOTH` dają wszystko od ostrych szarpnięć po płynne fale.
3. Kolorowe łuki i znaczniki na pokrętłach oraz suwakach pokazują na żywo wszystkie aktywne źródła i dokładny zakres `MIN–MAX`.

![3003 · Rawbit · Signal Through Fog](docs/images/vibevos-303.png)

<a id="fx"></a>

## Jeden rack dla syntezatorów — i dla zewnętrznego sprzętu

Każdy kanał, szyna **`EXT IN`** oraz **Master** mają własny, przestawialny **6-blokowy rack FX**. Przeciągnij `DRIVE` za `DELAY`, żeby przesterować także powtórki. W menu **`L/R`** dowolnego z **6 modeli delayu** (w tym nowego, czystego **`Digital Delay`**) ustawisz od ręki zsynchronizowane pary stereo, np. ósemkę po lewej i ósemkę z kropką po prawej.

![17 + MAIN · Forgebit](docs/images/forgebit-mixer.png)

Przełącznik **`MIXER → ALL / 1–9 / 10–17`** poszerza widok kanałów bez zmiany numeracji wyjść, a przy pracy na stemach Multi-Out wycisz zdublowaną sumę główną. [Mapa wyjść](docs/VST_MULTI_OUT.md)

<a id="start"></a>

## Pierwsze uruchomienie i skróty

- **Standalone (Windows / Linux x64)** — rozpakuj i uruchom `VibeVolt`. Zagrasz od razu na klawiaturze komputera (**Z–M** oraz **Q–P**).
- **Windows x64 VST3** — rozpakuj paczkę `Windows-x64-VST3-Host`, zamknij DAW, uruchom `install-vst3.bat` i przeskanuj wtyczki.
- **Skróty:** `Shift + przeciągnięcie` precyzja · `Dwuklik` reset · `PPM` dokładna wartość / MOD · `MULTI` edycja wielu kontrolek · `Ctrl+Z / Ctrl+Y` cofnij/ponów · Globalny przełącznik tooltipów `[?]` · Język polski i angielski w Ustawieniach.

---

<a id="tech"></a>

## Architektura techniczna i specyfikacja

### 1. Rdzeń natywny i headroom toru
- **100% natywne C++20 + Blend2D** — pojedyncza binarka `VibeVolt.vst3` (~8 MB), bez WebView2, bez środowiska JS i bez zewnętrznych zależności.
- **Liniowy headroom wewnętrzny (`+18 dBFS`)** — sumowanie kanałów, instrumenty, chorus BBD, FX kanałowe/Master oraz tor DAC `XD7` zachowują liniowość powyżej `0 dBFS` z gładkim zabezpieczeniem anty-NaN/Inf (`safeAudioRail` / `safeFeedbackLimit`), co eliminuje przypadkowe przesterowanie przed suwakami.
- **Przepływ sygnału:** `17 instrumentów (+ EXT IN sidechain) → 6-blokowy rack FX per kanał / EXT IN → Mikser (17 stemów stereo + suma główna) → detektor AUDIO FLW → 6-blokowy rack Master FX → MAIN`.
- **6 modeli delayu:** Tape, Analog BBD, Oil Can, Space/Multi-tap, Modulated oraz czysty **`Digital Delay`** z ograniczonym sprzężeniem zwrotnym i pełną obsługą odstępów synchronizacji.

### 2. System modulacji i 128 izolowanych slotów makr
- **Deterministyczna własność makr (`MacroSlots.h`, `MacroState.h`):** każda instancja dysponuje **128 stałymi slotami makr**, **16 LFO** i **16 ENV**. Sloty `1–8` mają stałe ID automatyki VST3, a sloty `9–128` działają wewnętrznie bez przesuwania żadnego dotychczasowego `vstId`. Właściciel jest zapisywany w presetach, historii cofnij/ponów i stanie DAW, a import presetu planuje cały remap transakcyjnie przed zmianą parametrów.
- **Podwójne detektory obwiedni:** `EXT FLW` mierzy RMS wejścia zewnętrznego przed efektami i przed `SOLO`; `AUDIO FLW` mierzy wspólny miks przed Master FX. Oba działają w trybach `FOLLOW` / `TRANSIENT` z niezależnymi `SENS` i `SMOOTH` (`0–250 ms`).
- **Dokładna matematyka rytmicznych LFO (faza `0`, 8 równych kroków na cykl):**
  - **`3+3+2`:** impulsy na krokach `1, 4, 7` (`X..X..X.`), odstępy `3, 3, 2`.
  - **`5 IN 8`:** impulsy na krokach `1, 3, 4, 6, 7` (`X.XX.XX.`), odstępy `2, 1, 2, 1, 2`.
  - Każdy aktywny impuls startuje od `1` i opada jak `(1 − u)²` (`u` = część kroku, która upłynęła); puste kroki zwracają `0`. `RATE`/`SYNC` ustawia cały cykl 8 kroków, a `PHASE` przesuwa wzór.
- **Rozszerzony zakres nut:** klawiatura ekranowa i `3003` obsługują MIDI `0–127`; kroki `SH-LOL` obsługują `1–127` (`0` = pauza, `-1` = wiązanie). Dotychczasowe skale automatyki VST3 (`24–96`) pozostają niezmienione.

### 3. Kod źródłowy, lokalizacje plików i kompilacja lokalna

[Kod C++20](vst3/src/) · [Format presetów](docs/PRESET_FILES.md) · [Mapa wyjść](docs/VST_MULTI_OUT.md) · [Workflow CI](.github/workflows/build-vst3.yml)

- **Ustawienia:** `%APPDATA%\VibeVolt\userconfig.json`
- **Presety użytkownika:** `Documents\VibeVolt\presets\<instrument>\`
- **Paczki motywów:** `Documents\VibeVolt\themes\packs\`

*(Uwaga: `sync-presets.mjs` odtwarza katalog `presets/` — najpierw przenieś własne pliki poza ten folder.)*

```bash
# 1. Regeneracja wbudowanych zasobów (opcjonalnie po zmianach w src/state/)
node --experimental-strip-types scripts/generate-native-assets.mjs
node --experimental-strip-types scripts/sync-presets.mjs
```

```powershell
# 2. Kompilacja Windows x64 VST3
cmake -S vst3 -B vst3/build -G "Visual Studio 17 2022" -A x64 -DVIBEVOLT_BUILD_SNAPSHOT_TOOL=OFF
cmake --build vst3/build --config Release --target VibeVolt -j
```

```bash
# 3. Headless Linux/macOS UI Snapshot CLI i testy
cmake -S vst3 -B build-ui -DCMAKE_BUILD_TYPE=Release -DVIBEVOLT_BUILD_VST3=OFF
cmake --build build-ui -j
./build-ui/vibevolt-ui-snapshot ./ui-snapshots
```

---

> **Autorstwo i kod generowany przez AI:** Cały kod źródłowy tego projektu jest w całości wygenerowany przez AI pod bezpośrednim nadzorem i weryfikacją autora projektu. Wszystkie pomysły, kierunek rozwoju, specyfikacje funkcji, oceny brzmieniowe, decyzje UX oraz roadmapa zostały w pełni ustalone przez autora projektu.

Kod jest dostępny na [licencji GNU GPLv3](LICENSE). Muzykę stworzoną w VibeVolt możesz publikować i sprzedawać bez opłat licencyjnych.
