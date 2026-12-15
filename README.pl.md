# VibeVolt — Natywne Studio VST3 Vintage Synth & Drum Machine w C++20

> **Język / Language:** [English (`README.md`)](README.md) · **Polski**

Otwartoźródłowe, w pełni **natywne studio VST3 w C++20 + Blend2D** skupiające **16 sprzętowo modelowanych syntezatorów i automatów perkusyjnych**, **37 układowych procesorów FX** (niezależnie na każdym z 16 kanałów i na sumie Master), **16-kanałowy mikser Multi-Out (17 par stereo, OUT 1–32)**, **463 presety fabryczne** w jednym płaskim folderze `.vgpreset` (oraz zewnętrzne paczki `.vgpreset`) oraz **1500 deterministycznych parametrów automatyzacji VST3** (100% wstecznej kompatybilności ze wszystkimi 1333 ID z v26–v39) — spakowane w pojedynczą, samodzielną binarkę `VibeVolt.vst3` (~8 MB), bez WebView2, bez silnika JS i bez zewnętrznych zależności uruchomieniowych.

> **Autorstwo i kod generowany przez AI:** Cały kod źródłowy tego projektu jest w całości wygenerowany przez AI pod bezpośrednim nadzorem i weryfikacją autora projektu. Wszystkie pomysły, kierunek rozwoju, specyfikacje funkcji, oceny brzmieniowe, decyzje UX oraz roadmapa zostały w pełni ustalone przez autora projektu.

![VibeVolt — motyw Obsidian Studio PBR na Vuno-106 z półprzezroczystą poświatą LED zakresu MIN–MAX](docs/images/vibevolt-obsidian3d.png)

---

## Najważniejsze możliwości (v44.2)

- **Audyt Headroomu, MVS20 MOD AMT, Centrum LeanDrum i Izolacja Globalnego MOD (`v44.2`):** Usunięto wewnętrzne progi `softLimit` (`-1.7 dBFS`) we wszystkich 16 instrumentach, BBD chorusie, FX kanałowych/Master i sumie miksera na rzecz liniowego headroomu `+18 dBFS` (DAC w `XD7` zachowuje liniowość powyżej 0 dBFS bez twardego obcinania); ograniczono `MVS20 MOD AMT` wyłącznie do kabli patchbaya (brak przesuwania cutoffu bez patchy); wycentrowano domyślne panoramowanie `LeanDrum LM-V` na `PAN 0`; oraz odizolowano makra `MOD` (rozszerzone do 24 slotów), `LFO` i `ENV` per instrument przy ładowaniu presetów, szybkim bindowaniu i w widoku `AKTYWNY INSTRUMENT`.

- **Szyna Master, Rozdzielenie 808 CY/OH, Self-Cut Perkusji i MOD (`v44.1`):** Naprawiono przeciek nieaktywnych szyn Aux Multi-Out omijających Master FX i suwak Master, wyczyszczono kompresory z wymuszonej saturacji poniżej 0 dBFS, dodano osobny tor 2.65 kHz + `TONE` dla `808 CY` (wyraźnie odmienny od `OH`), dodano czysty sprzętowy retrigger (self-cut) w `808` i `VDS-V`, dopasowano łuki `MOD` `MIN/MAX` 1:1 z DSP, dodano zmianę nazw kart `LFO` i `ENV` oraz uproszczono synchronizację Stereo Delay do jednego przycisku `BPM`/`MS`.

- **Master FX/Kompresory, Sync BPM i Kalibracja Presetów (`v44.0`):** Naprawiono krzywe progu kompresorów (VCA/Opto/FET), twarde wyciszenie `-inf` dB suwaka Master, domyślny linked BPM sync w Stereo Delay, wyraźne przełączniki `BPM`/`HZ` i `L·BP`/`R·BP` + unoszący się kafelek przy przeciąganiu w łańcuchu FX, zmieniono `MIXER 16` -> `MIXER`, usunięto skrót `'R'` do losowania i wyrównano głośność `masterVol` we wszystkich 468 presetach fabrycznych.

- **Charakter Analogowy i Motyw 3D (`v43.9`):** Naprawiono wybrzmiewanie `Strina` przy grze legato, dodano ręczny wpis temperatury `-50..150C` w `REAL ENV`, dostrojono kategorie `RND 2.0`, dodano modularne `Zakłócenia Układu` (`OV-Xa`, `Vuno-106`, `Strina`, `Profit-5`), dodano paczkę motywu `Render 3D Test`, złagodzono modulację `MVS20` oraz dodano 5 nowych presetów w tym 4-slotowe `A–D` (**468** łącznie).

- **Audio i Ergonomia (`v43.8`):** Dodano kompensację RMS w `Drive`, headroom polifonii `XD7` i `Strina` przed DAC/`softLimit`, poprawkę retriggera `XD7`, centrowanie panowania `VDSV` oraz działanie suwaka `Main Out Master` przy wyłączonych efektach. Rozdzielono makro `CHARACTER` per-instrument, dodano paletę tagów przy hoverze po prawej + przewijanie długich nazw presetów, stanowe `QoL Links` (synchronizacja MIDI/DAW), kompaktowy domyślny `RND 2.0` oraz 7 nowych presetów + przerobione `Island Steelpan` i `Cyberpunk FM Arpeggio` (**463** łącznie).
- **Preset Browser, workflow `MOD` i 13 nowych presetów (`v43.7`):** Rozdzielono wyszukiwanie presetów od zapisu; dodano filtrowanie na żywo po nazwie/kategorii/tagu/paczce, szybkie filtry kolorów tagów, pełne nazwy po najechaniu i naprawiono edycję tagów PPM oraz otwieranie podfolderu instrumentu z przycisku folderu. Przycisk trybu `RND` jest kompaktowy i dopasowany do motywu, przełącznik zakresu `MOD` korzysta z widgetu motywu, można przeciągać całe pasmo dead-zone Velocity, a inteligentna randomizacja `XD7` pilnuje nośnika w każdym algorytmie. Dodano dwa transjentowe hity i dwa szybkie leady `XD7`, hit i dwa unisonowe leady `X-Panda`, pary hit/lead dla `Profit-5` i `VP-8000`, stab `SH LOL` oraz hit `West 259` (**463 presety fabryczne łącznie**).

- **Szybkie Wygrane — Partia 1+2 (`v43.6`):** **`SOLO`** w mikserze wycisza teraz także osobne ścieżki Multi-Out (`OUT 1–32`), a nie tylko je lekko przycisza; panel **`MOD`** jest teraz **zawsze kompaktowy** (usunięto przełącznik `CMP/WIDE`), a sterowanie zakresem to **neutralny, bezopisowy przełącznik** obok zwykłej etykiety tekstowej `TRYB: AKTYWNY INSTRUMENT | GLOBAL` (bez kolorowego podświetlenia); dwa regulatory `LO CUT` / `HI CUT` zastąpiono jednym suwakiem zakresu **`DEAD-ZONE LOW–HIGH`** z przeciągalnymi brzegami w karcie `VELOCITY`; doszedł pierwszy zestaw poprawek presetów `XD7` (buczenie basu w `E.Piano 2` w niskim rejestrze, headroom/interferencja sumowanych nośników `Church Organ`, puls ataku `Solid FM Bass`, poziom `Crystal FM Lead` + balans `Shimmer`, natychmiastowy start `Deep Space Glass Pad`, remake `Island Wood Marimba` i `Cyberpunk Arpeggio`) oraz uczciwa zmiana nazwy presetu `X-Panda` (`LP2 Warm Analog Poly`, dawniej „E-Piano"). **Partia 3:** kolorowe **tagi presetów** (kropki rysowane **tuż po nazwie** + paleta 8 kolorów otwierana **prawym przyciskiem na wierszu presetu**, zapisywane w `userconfig.json`), przełącznik **`RND` / `RND 2.0`** (pełna losowość vs muzyczne zakresy), nowe wieloslotowe presety **`A–D`** z Pattern Chain (`SH LOL` + 4 automaty perkusyjne), **muzycznie spójne łańcuchy `A→B→C→D`** (A = baza → B = warstwa → C = build → D = fill), przerobiony **`Cyberpunk FM Arpeggio`** oraz nowe agresywne **Leady** (`XD7` ×4, `X-Panda` ×2). **Normalizacja polifonii `XD7` i parametry `QoL (LINK DAW)` zostały WYCOFANE** (ostrożność wobec rdzenia / bug bezstanowego knobа) i są zakolejkowane na późniejszą, modularną iterację usuwalną jednym krokiem (patrz DevDoc).
- **68 nowych presetów fabrycznych (`439` w `v43.5`), poprawki `XD7` (Velocity / Slap Bass / Church Organ), domyślny `Linear` Velocity i poprawki silników Reverb/EQ (`v43.5`):**
  - **68 nowych presetów dla wszystkich 16 instrumentów (`439` w `v43.5`):** Rozbudowano każdy instrument o gotowe do miksu, różnorodne brzmienia (`+12` w `XD7` → `45` łącznie, po `+4` w pozostałych 11 syntezatorach oraz po `+3` w 4 automatach perkusyjnych).
  - **Poprawki dynamiki i brzmień `XD7`:** Uporządkowano `velSens` na operatorach we wszystkich presetach `XD7` (stałe nośniki i operatory bazowe bez niepożądanej dynamiki), stworzono od zera `SLAP FM BASS (80s Pop)` (czysty, mięsisty slap na Algorytmie 5 bez wysokiego aliasingu) oraz podbito głośność `CHURCH ORGAN 16+8+4` ze stałą dynamiką organową.
  - **Domyślny `Linear` Velocity i `AKTYWNY INSTRUMENT` w `MOD`:** Każdy preset fabryczny domyślnie korzysta z liniowej krzywej Velocity (krzywą wybiera użytkownik w `MOD`, działa zarówno na `voiceAmp`, jak i na operatorach `XD7`); przycisk zakresu w nagłówku `MOD` zmieniono na `AKTYWNY INSTRUMENT | GLOBAL`.
  - **Poprawki Reverbów i EQ:** Zarejestrowano `Ambient Space`, `Gated 80s` oraz `Clean Neutral EQ` w rejestrze parametrów, dodano prawdziwą bramkę szumów w `Gated 80s`, wyraźnie wzmocniono `ShimmerVerb` (+12/+24st) oraz wprowadzono prawdziwy crossfade 0–100% dry/wet na reverbach.
- **Graficzne krzywe i dead-zony `Velocity` w `MOD`, rozbudowa `FX Rack` (`Clean Neutral EQ`, `Ambient Space`, `Gated 80s`, Comp ON/OFF), przypięty zakres `MOD` i szlif motywów (`v43.4`):**
  - **Kontrolowalne krzywe `Velocity` i Dead-Zony w `MOD`:** Interaktywny wykres krzywej velocity (`LIN / SOFT / HARD / S-CRV / DEEP`) z dolnym (`LO CUT`) i górnym (`HI CUT`) dead-zonem w karcie `VELOCITY` w `MOD`, podpięty przez `VELOCITY -> <inst>.voiceAmp` w ekspresyjnych presetach (w 100% edytowalny i wyłączalny w `MOD`), plus naprawa zablokowanych nut MIDI, kliknięcie w sidebarze w `FX Rack` oraz siatka 2×4 w `West 259` `DUAL FUNCTION`.
  - **Nowości w `FX Rack` i `MOD`:** Dodano `Clean Neutral EQ` (4. model EQ), przełącznik `ON/OFF` w nagłówku `Compressor & Limiter`, 2 nowe Reverby (`Ambient Space` i `Gated 80s`, łącznie 7) oraz przypięty (nieprzewijany) przełącznik `TEN SYNTH | GLOBAL` w nagłówku `MOD`.
  - **Szlif motywów i 6 nowych presetów (`371` łącznie):** Skrócone nazwy motywów (`Titanium`, `Matrix LED`, `Pixel Term`…), optyczne przyciski trigger perkusji w `Titanium`, grubsza czcionka + równa klawiatura + wskaźnik zakresu MOD w `Pixel Term`, minimalistyczna klawiatura i płynne suwaki `Matrix LED` oraz 6 nowych presetów (`Profit-5`, `Vuno-106`, `Strina V`).
- **Wyszukiwarka `DEST` w `MOD`, `<` `>` i prawdziwy `BYPASS` w `FX Rack`, suwak głośności na głośniczku, klawiatura `Cyber Matrix LED`, `Strina V` `GLIDE` i 12 nowych Leadów (`v43.3`):**
  - **Kategoryzowana wyszukiwarka celów `DEST` w `MOD`:** Natychmiastowe filtrowanie z klawiatury (`Wpisz nazwę parametru...`) oraz zakładki kategorii (`SYNTH | FX | MOD | MIX | OTHER | ALL`) zastępujące przewijanie setek płaskich pozycji.
  - **Strzałki `<` / `>` na wszystkich 6 modułach `FX Rack` oraz prawdziwy przełącznik A/B `BYPASS`:** Szybkie przełączanie modeli FX strzałkami oraz niedestrukcyjny przełącznik `BYPASS` z diodą LED w kolorze aktywnego instrumentu (LPM: bypass bez utraty ustawień; PPM: reset racka).
  - **Głośniczek na górnym pasku z wysuwanym suwakiem głośności:** Kliknięcie na głośniczek mutuje/odcisza kanał, a najechanie myszką wysuwa suwak głośności kanału (spięty 1:1 z Mikserem 16, z obsługą kółka myszy).
  - **Klawiatura `Cyber Matrix LED` w colorscheme instrumentu i podświetlane główki `Cryo Glass Lab`:** Segmentowana klawiatura drabinkowa LED przejmująca akcenty aktywnego instrumentu (`accent` / `accent2`) oraz kryształowe główki suwaków w `Cryo Glass Lab` dopasowane do koloru światła każdego suwaka.
  - **Suwak `GLIDE` w `Strina V` i 12 agresywnych Leadów (`365` presetów fabrycznych):** Płynne portamento `GLIDE` w `Strina V` (`0%` = czysty układ 1974) oraz 12 nowych agresywnych Leadów z szybkim atakiem (6 dla `XD7` i 6 dla `X-Panda`).
- **Redesign `Pixel Terminal`, dedykowane klawiatury i pady `Lemons VDS-V`, płynny `MOD` 60 FPS oraz Profit-5 `-5 OCT` (`v43.2`):**
  - **`Pixel Terminal` (dawniej `BIOS / Pixel-Grid`):** Stonowana ciemno-łupkowa paleta (`#090C12`) zachowująca indywidualne colorschemes każdego instrumentu, czyste 13-punktowe pierścienie `2×2 px` z odstępem wokół gałek, równe przyciąganie rozmiaru czcionki `3270` do siatki 2 px, w pełni schodkowe pikselowe pady hex w `Lemons VDS-V` oraz pikselowy sekwencer perkusyjny.
  - **3 unikalne klawiatury oraz pady VDS-V w `Cryo Glass Lab`:** Odrębne klawiatury ekranowe dla **`Pixel Terminal`** (płaska siatka `2×2 px`), **`Cryo Glass Lab`** (mrożone arktyczne szkło + szafirowe czarne klawisze) i **`Cyber Matrix LED`** (ciemny obsydian z neonowymi obrysami cyan/magenta), a także szronione szafirowe pady hex 3D i szklany sekwencer dla `Cryo Glass Lab`.
  - **Płynny wskaźnik `MOD` 60 FPS, typografia z motywu i Profit-5 `-5 OCT`:** Naprawiono zacinanie wskaźników LFO/ENV w szufladzie `MOD`, usunięto ręczny przełącznik Typografii (każdy motyw automatycznie narzuca własny font: `Dosis`, `3270`, `JetBrains Mono`, `Space Grotesk`) oraz zastąpiono etykietę `LO FRQ` w Profit-5 czytelnym **`-5 OCT`** (zgodnym z dzielnikiem `2^-5` w DSP).
- **Nowe motywy (`Cryo Glass Lab 3D` i `Pixel Terminal`), wbudowane czcionki SIL OFL oraz przełącznik ON/OFF w Top Bar FX Rack (`v43.1`):**
  - **`Cryo Glass Lab` (3D PBR):** Szronione szafirowo-lodowe pokrętła 3D z refrakcją Fresnela, szczotkowane suwaki z kryształowym rowkiem, tekstura szronionego szkła i wbudowana czcionka **`Dosis`** (SIL OFL).
  - **Przełącznik ON/OFF w górnym pasku kart FX Rack:** Kliknięcie dowolnego miejsca na górnym pasku kart Drive, Modulation, Stereo Delay i Reverb przełącza efekt ON/OFF spójnie we wszystkich motywach, zwalniając dodatkowe miejsce na listy modeli.
- **Kluczowe poprawki DSP, strojenia i transportu (`v43.0`):**
  - **Szeroki Pitch Bend (> ±200 centów):** Konfigurowalny zakres Pitch Bend (`±2 | ±7 | ±12 | ±24 | ±48 półtonów`) w **Ustawienia -> AUDIO I STROJENIE** (zapisywany w `userconfig.json`), pełna obsługa MIDI RPN `0,0` (`CC 101 / 100 / 6`) oraz VST3 `kNoteExpressionValueEvent` (`kTuningTypeID`, ±120 półtonów).
  - **Natychmiastowy `STOP` na górnym pasku:** Natychmiast zatrzymuje sekwencery, ubija wszystkie głosy syntezatorów i automatów perkusyjnych, czyści wewnętrzne bufory chorus/BBD/delay/spring oraz natychmiast wycisza efekty kanałowe i globalne Reverb/Delay do dokładnego `0.0`.
  - **Poprawki DSP (`Strina V`, `West 259`, `ModWheel`):** Wyeliminowano skok głośności/puls po release w `Strina V`, skalibrowano głośność startową `West 259` (`-31.3 dB` RMS) z płynnym wygaszaniem bez trzasków oraz usunięto niepożądany, zaszyty na stałe dryf pitchu z `ModWheel` na 10 syntezatorach wraz z czyszczeniem przy zmianie instrumentu.
  - **Ulepszony silnik akustycznych talerzy B20 w `Lemons VDS-V EXTENDED`:** Zastąpiono aliasujące generatory w trybach Bronze/China nieliniowymi pasmowo-ograniczonymi modami FM blachy brązowej, 3-pasmowym szumem akustycznym i śledzącym filtrem HPF — wraz z **5×16 = 80 realistycznymi studyjnymi wariantami talerzy** (`Ride`, `Splash`, `China`, `Crash`, `Open HH`) i przebudowanym, **czystym zestawem Metal bez saturacji** z głębokimi tomami (`Hex Metal Annihilator (4-Bar)`).
- **Nowy motyw `Chroma Studio 3D`, wybór wskaźników modulacji i poprawki UX (`v43.0`):**
  - **`Chroma Studio 3D`:** Zupełnie nowy, stymulujący i przejrzysty motyw PBR ze 100% nowymi sprite'ami 2×2 SSAA — 12-fasetowe pokrętła platynowo-ceramiczne (zero „czarnej dziury” pod gałką), pryzmatyczne dwuskośne suwaki ze szczotkowanego stopu, płaskie przyciski glass-matte, kolorowe semantyczne krawędzie kart i zero zbędnego bloatu (wszystkie dotychczasowe motywy zachowane bez zmian).
  - **Wybór stylu wskaźników modulacji (`AUTO | A: SLOT | B: TICKS | C: DUAL-EDGE`):** Przełączanie między centralnym światłowodem (Opcja A), podświetlanymi kreskami skali (Opcja B) i podwójną poświatą krawędzi szczeliny (Opcja C) w **Ustawienia -> MOTYWY I WYGLĄD**.
  - **Globalne usprawnienia UX i układu:** Dodano strzałki `<` / `>` poprzedni/następny instrument w górnym pasku, globalny „kabel przyklejony do kursora” przy podłączaniu w `MVS-20` (anulowanie PPM / `Esc`), usunięto „czarną dziurę” pod pokrętłami w `Titanium OLED 3D` oraz naprawiono nakładanie kontrolek w `X-Panda`, `VP-8000` i `FX Rack`.
- **Płaski folder presetów, `INIT` dla wszystkich 16 instrumentów i rozszerzona biblioteka (`v43.0`):**
  - **Jeden płaski folder `presets/`:** Wszystkie presety zapisywane są płasko w `Documents/VibeVolt/presets/` (przynależność do instrumentu opisuje pole `"instrument"` w JSON, z pełną wsteczną obsługą starych podfolderów i paczek wieloinstrumentowych).
  - **353 presety fabryczne:** Dodano czysty preset `INIT` dla wszystkich 16 instrumentów, rozbudowane wielowymiarowe pady oraz ponad 8 nowych nie-pianinowych brzmień FM dla `XD7` (bas, smyczki, dęte, acid lead, chór, synthwave poly, kalimba).

### Poprzednie wydanie (`v42.0`)

- **Dynamiczny silnik modulacji i uporządkowana szuflada `MOD` (`v42.0`):**
  - **Globalne LFO (`lfo1..16`) i Obwiednie ENV (`env1..16`):** 8 kształtów fal, synchronizacja z tempem DAW, tryb **Audio-Rate AM (`0.5–240 Hz`)** z podblokami co 32 próbki, retrigger, tryb bipolar/unipolar, 5 trybów wyzwalania ENV (`MIDI`, `FOLLOW`, `TRANSIENT`, `PAD`, `STEP`) oraz pełny routing **modulator moduluje modulator** (`mod.lfo*.rate/depth`, `mod.env*.depth/attack/decay/release`) z telemetrią na żywo.
  - **Czytelne podsekcje i elastyczny układ:** Zakładki **`ALL | CTRL & MACROS | LFO | ENV | ANALOG`**, kompaktowanie kart (`CMP` / `WIDE`), przeciąganie kolejności kart (`::`), górny przycisk rozwijania 1-rzędowego paska w wielorzędową siatkę pionową, szybkie dodawanie **`+ LFO`** / **`+ ENV`** z menu PPM oraz przeniesienie **`REAL ENV`** z globalnych ustawień do zakładki **`MOD -> ANALOG`** (niezależnie per-syntezator, domyślnie OFF = `0.0` dryfu, tylko na syntezatorach analogowych).
- **Symetryczne optyczne wskaźniki modulacji, bezramkowe ekrany OLED i motyw `Titanium OLED 3D` (`v42.0`):**
  - **100% symetryczne wskaźniki zakresu w osi rowka:** Suwaki pionowe i poziome zachowują pełną symetrię obustronnych kresek skali, a aktywny zakres modulacji `[MIN, MAX]` wyświetla się centralnie w głębokim ciemnym rowku jako cienki, czysty światłowód z ostrym znacznikiem aktualnej pozycji (niewidoczny przy braku modulacji). Gałki korzystają z pojedynczego, cienkiego, ostrego łuku zakresu bez grubych końcówek i rozlanej poświaty.
  - **Bezramkowe błyszczące ekraniki OLED i pełna grafika per-kontrolka dla motywów:** Prawdziwe wyświetlacze (ekran 6-OP, Algorytm FM i Live EG w `XD7`, oscyloskopy, wizualizery Dual-Deck) otrzymały wpuszczane bezramkowe szkło OLED (Preset Picker, dropdowny i odczyty wartości pozostają czysto matowe), a zewnętrzne paczki motywów wspierają teraz własne grafiki dla każdego typu kontrolki (`knobImage`, `faderCapImage`, `faderTrackImage`, `switchOnImage`, `switchOffImage`, `buttonImage`, `oledFrameImage`).
  - **Nowy flagowy motyw — `Titanium OLED 3D`:** Ciemna obudowa z piaskowanego tytanu i grafitu, 18-karbowe pokrętła CNC, rzeźbione wklęsłe suwaki konsolowe Titanium, dopasowane co do piksela wpuszczane klawisze sprzętowe z poziomymi diodami-szczelinami LED oraz mocne akcenty optycznych diod (wszystkie dotychczasowe motywy i motyw domyślny zachowane bez zmian).
- **`Vuno-106 EXTENDED` (I porcja), domyślna głośność `-9.0 dB` + nieliniowa skala dB oraz 4-taktowe presety Metal (`v42.0`):**
  - **`Vuno-106 EXTENDED`:** Ściśle bit-exact bypass (`maxDiff == 0.0`) przy `EXT: OFF`, a po włączeniu 4 niezależne bloki: **Dedykowana obwiednia filtra ADSR**, **DCO Fatness & Glide** (Sub-2, Voice Spread, Glide), **Filter Drive & Bass Comp** oraz **Rozszerzony Chorus BBD** (Mix i szerokość stereo) + kolumna `BASIC (QUICK)` i zamykanie `[X]` / `Esc`.
  - **Domyślne `-9.0 dB` na starcie i percepcyjna sześcienna skala suwaka głośności:** Wszystkie 16 kanałów startuje z zapasem `-9.0 dB` zamiast `0.0 dB`, a suwaki głośności na górnym pasku, w Mikserze 16 i na Master Output działają na płynnej skali percepcyjnej (`-9.0 dB` w ~`62%` skoku, `0.0 dB` w ~`87%`).
  - **4-slotowe (`A–D`) presety perkusyjne Metal:** Wielotaktowe presety z zapełnionymi wszystkimi 4 slotami `A–D` i aktywnym Pattern Chain (`Iron Thrash Assault (4-Bar)` na `LeanDrum LM-V` oraz `Hex Metal Annihilator (4-Bar)` na `Lemons VDS-V` — łącznie 306 presetów fabrycznych).
- **Pitch Bend ±2 półtony, Skalibrowana skala dB, Patchbay MVS-20 i Motywy (`v41.6`):** Jednolity Pitch Bend ±2 półtony (200 ct) z deadzone i izolacją między syntezatorami, brak zawieszonych nut przy zmianie instrumentu, tłumienie `-9.0 dB` na szynie wewnętrznej (nominalne `0.0 dB` na masterze + odczyty w `dB` na wszystkich suwakach głośności), MVS-20 z odpinaniem kabli kliknięciem pary `IN+OUT` (czyste etykiety `ENV`/`LFO`, delikatny ruch kabli), `West-259` nadpisywalny motywami + przełącznik słońce/księżyc, wyraźniejsze zakresy makr na suwakach, dopracowany `Cyber Matrix LED`, rekurencyjne wykrywanie zewnętrznych paczek motywów i zwijanie `MACROS` kliknięciem poza panelem.
- **Pattern Chain w DSP co do próbki, Polifoniczne `Per-Voice Voice Amp` i Zewnętrzne Paczki Presetów (`v41.5`):**
  - **Pattern Chain (`A–D`) na wątku DSP:** Przełączanie slotów dla `Lemons VDS-V`, `808`, `909`, `LeanDrum LM-V` i `SH LOL` działa teraz z dokładnością do próbki bezpośrednio w silniku DSP (zero alokacji RT), przełączając wzór dokładnie na granicy `15 → 0` przed wyzwalaniem kroku `0` — zero przenikania kroku `0` przy przejściu `A→B` oraz pełne działanie także przy zamkniętym oknie wtyczki i offline renderze w DAW.
  - **Polifoniczna dynamika `Per-Voice Voice Amp` (karta `VELOCITY`):** Dedykowany cel głośności per-głos w karcie `VELOCITY` dla wszystkich 12 syntezatorów melodycznych (domyślnie nieaktywny w klasykach dla zachowania 1:1 brzmienia starych presetów), pozwalający grać ciche i głośne nuty w jednym akordzie bez ściszania już trzymanych głosów.
  - **Jednolity format `.vgpreset` i zewnętrzne paczki presetów:** Presety wbudowane (baked-in) i zewnętrzne korzystają z identycznego formatu `.vgpreset`; katalog `Documents/VibeVolt/presets/` jest skanowany rekurencyjnie (obsługa całych paczek wieloinstrumentowych) i łączony z wbudowanymi presetami w Preset Pickerze z przyciskami ikonowymi **Folder** i **Odśwież** + auto-odświeżaniem przy otwarciu.
  - **Uniwersalny instalator Windows (`install-vst3.bat`):** Korzysta ze zmiennej `$env:CommonProgramFiles\VST3` (z pewną obsługą UAC i fallbackiem do folderu użytkownika) oraz automatycznie tworzy brakujące katalogi `Documents\VibeVolt\presets` i `Documents\VibeVolt\themes\packs`.
- **Tor Sygnału FX (Signal Chain), `channelFx` w Presetach, Pauza w TopBar i 19 Nowych Presetów (`v41.4`):**
  - **Przestawialny 6-blokowy Tor Sygnału FX (`MasterFxRack` + `FX RACK`):** Zmiana kolejności `DRIVE`, `MOD`, `DELAY`, `REVERB`, `EQ` i `COMP` w czasie rzeczywistym osobno na każdym z 16 kanałów i na `MASTER MIX` (zero alokacji RT) przez kompaktowy pasek **Signal Chain** (drag & drop + `RST`) nad stałymi panelami FX Rack.
  - **`channelFx` zapisywane wewnątrz presetów:** Presety zapisują i przywracają pełny stan efektów kanału danego syntezatora wraz z własną kolejnością Signal Chain (z czystym resetem między presetami, zero „duchów” FX).
  - **19 wyselekcjonowanych presetów bonusowych (304 presety fabryczne):** Starannie zaprojektowane, unikalne brzmienia na wszystkie syntezatory z wykorzystaniem `channelFx` i Signal Chain (w tym 4 zupełnie różne nowe Leady dla `X-Panda`: `CEM Saw Soloist`, `Formant Talk Lead`, `Shoegaze Fuzz Lead` z `REVERB → DRIVE` oraz `Acid Notch Screamer`).
  - **Pauza / Play (`||` / `▶`) na górnym pasku (TopBar):** Pigułki aktywnych instrumentów z sekwencerem (`SH LOL`, `D-808`, `D-909`, `LeanDrum LM-V`, `Lemons VDS-V`) mają teraz przycisk Pauza/Play obok Mute i Kill (`[X]`).
- **Naprawa Pitch Wheel, `Strina V` Split/Bass, 2-torowe gałki i Kolory Makr HSV (`v41.3`):**
  - **VST3 `IMidiMapping` dla Pitch Wheel i Mod Wheel:** Dodano `IMidiMapping::getMidiControllerAssignment()` (`kPitchBend` + `kCtrlModWheel` na wewnętrznych ID, bez naruszania 1500 ID automatyzacji VST3) oraz spójne rozsyłanie `NativeDspHost::pitchBend()` na wszystkie aktywne syntezatory.
  - **Naprawa `Strina V` (`SPLIT` + `CONTRA` i `CELLO`):** Poprawiono scope parametru `strina.bassSplit` (`"instrument"`), dzięki czemu przełącznik `SPLIT C2–G3` ↔ `FULL RANGE` działa natychmiast, oraz odblokowano rejestry `CONTRA` (16') i `CELLO` (8') tak, by grały zawsze po podniesieniu ich suwaków (nawet przy `BASS = 0%`).
  - **2 Koncentryczne Tory na pokrętłach (bez kolizji) i kolorowe mikro-kropki źródeł:** Wartość pokrętła leży na torze wewnętrznym, a zakres modulacji `MIN–MAX` w osobnym zewnętrznym kanale LED; kolorowe mikro-kropki przypisanych Makr są zawsze widoczne pod etykietą gałek i suwaków.
  - **Minimalistyczny Color Picker HSV dla Makr + `RND` i opcja `ZAKRES MULTI-MACRO`:** Każde Makro (`1–8`) ma własny zapisywany kolor LED (mini kwadrat HSV + pasek `HUE` + `#HEX` + `RND` w szufladzie `MACROS`), a w `Motywy i Wygląd` można przełączać zachowanie przy 2+ Makrach: **`BIAŁY LED + KROPKI`** lub **`PODZIAŁ KOLORÓW (1/N)`** (`1/2`, `1/3`, `1/4`…).
- **Szlif UI PBR, półprzezroczysta poświata LED zakresu `MIN–MAX` i nowy motyw `Monolith Matte` (`v41.2`):**
  - **Półprzezroczysta poświata LED zakresu `MIN–MAX` (gałki i suwaki):** Zamiast kryjących pasków zasłaniających suwak, zakres modulacji świeci teraz miękką, naturalnie rozchodzącą się poświatą **pod** głównym paskiem/łukiem wartości z automatycznym kontrastem barwy (ciepły złoto-bursztyn na niebieskich kontrolkach, lodowy błękit na ciepłych/czerwonych) oraz ostrymi kreskami granicznymi `MIN` i `MAX`.
  - **Czyste wskazówki pokręteł i poprawiona geometria `MVS20`:** Usunięto kolorową kropkę z końca wskazówki pokręteł PBR (zachowując eleganckie podświetlenie samej kreski i obwódki po najechaniu) oraz poprawiono marginesy gniazd pokręteł i sekcji `MVS20`, eliminując nachodzenie na nagłówki i brzegi paneli.
  - **Uporządkowana Galeria Motywów i nowy `Monolith Matte`:** Dodano minimalistyczny, uniwersalny motyw PBR **`Monolith Matte`** (spokojna monochromatyczna grafitowa stal z akcentem koloru wyłącznie w focus pointach), zastąpiono mylące nazwy `"3D"` uczciwym **`PBR`** (`Obsidian Studio`, `Satin Gunmetal`) oraz usunięto redundantne `Phosphor CRT` i stare `Obsidian Studio` z automatyczną migracją zapisanych ustawień.
- **Prawdziwy silnik wypalanych grafik PBR (`v41.1`):**
  - **Wypalane sprite'y PBR z nadpróbkowaniem 2×2 SSAA (`PbrSpriteBank`):** Pikselowo cieniowane z map wysokości pokrętła CNC (anizotropowy promieniowy połysk szczotkowanego metalu, faza 45°, moletowany kołnierz i prawdziwe rozmyte Gaussowsko cienie rzucane w dół), wklęsłe nakładki suwaków, wpuszczane śruby imbusowe Allen oraz bezszwowe tekstury szczotkowanej stali/tytanu `512×256` — wyłącznie instancyjne (zero statycznych obiektów Blend2D).
  - **Trzy opcjonalne motywy sprzętowe PBR (`Monolith Matte`, `Obsidian Studio` i `Satin Gunmetal`):** **`Monolith Matte`** dla minimalistycznego spokoju; **`Obsidian Studio`** łączący szczotkowaną stal obsydianową z **wyrazistymi anodowanymi belkami stref kolorystycznych**; **`Satin Gunmetal`** z jasną obudową tytanową, brązowymi wnękami i **surowymi aluminiowymi pokrętłami CNC**.
- **Osiowe wskaźniki `MIN–MAX`, kategorie Ustawień i wierna `Strina V` 1:1 (`v41`):**
  - **Nowe osiowe wskaźniki zakresu `MIN–MAX` w torze suwaka (wszystkie motywy):** Zamiast krzywej niebieskiej linii z boku suwaka, zakres modulacji leży teraz **centralnie w rowku każdego suwaka pionowego i poziomego** z ostrymi symetrycznymi poprzeczkami `MIN` i `MAX` oraz jasnym punktem aktualnej pozycji; na gałkach zakres tworzą koncentryczne łuki z wyraźnymi promieniowymi znacznikami `MIN` i `MAX`.
  - **Skategoryzowane Ustawienia, Galeria Motywów i `Master Tuning (A4)`:** Przejrzyste 4 kategorie w Ustawieniach (wyrazista karta **`MOTYWY`** otwierająca wizualną 2-kolumnową Galerię Motywów z odznakami `3D`, **`INTERFEJS`**, **`AUDIO I STROJENIE`** oraz **`BIBLIOTEKA`**) oraz trwałe **`Strojenie Główne (A4: 415.0 – 465.0 Hz)`** z szybkimi przyciskami `432 / 440 / 442 Hz` działające bez blokad na wszystkich 12 syntezatorach i zapisywane w `userconfig.json`.
  - **Przebudowa 1:1 `Amina · Strina V` (1974):** Naprawione zawijanie fazy dzielników TOG (`128.0`) we wszystkich 7 oktawach (`C2–C8`), ograniczone pasmowo fale dzielnikowe PolyBLEP i **6 dedykowanych analogowych sieci formantowych per-stop** (`Violin`, `Viola`, `Trumpet`, `Horn`, `Cello`, `Contra Bass`), wierna sekcja basowa **`SPLIT C2–G3`** (monofoniczna z priorytetem najniższej nuty na dolnych 20 klawiszach) z 1-klikowym przełącznikiem **`FULL RANGE`** i zawsze grającym suwakiem `BASS`, oraz skalibrowany **100% wet (`0%` dry) `0.60 Hz + 6.0 Hz` Triple-BBD Ensemble** (`6.2 kHz` LPF, omijany przez sekcję Bass).
- **Stabilność w DAW, autentyczny panel 200-Series, makra per-preset i auto-zapis slotów sekwencera (`v40.1`):**
  - **Stabilne przeładowywanie projektów DAW i reinstalacja wtyczki:** Rejestracja klasy okna Win32 przypisana do własnego `HINSTANCE` biblioteki DLL z zliczaniem referencji `UnregisterClassW` oraz usunięcie statycznych destruktorów Blend2D — przełączanie projektów w FL Studio lub instalacja nowszej wersji `VibeVolt.vst3` nie zamyka już DAW.
  - **Autentyczny układ 1975 200-Series w `Bucha · West 259`:** 4-kolumnowa kaseta ze szczotkowanego aluminium (`259 MODULATION OSC` | `259 PRINCIPAL · TIMBRE` | `292 LOW-PASS GATE` | `281 DUAL FUNCTION` / `266 UNCERTAINTY`) z orzechowymi bokami, śrubkami narożnymi i kodowanymi kolorystycznie akcentami pokręteł.
  - **Pełne długie ogony i stabilna telemetria w górnym pasku:** Zmiana presetu natychmiast wycisza wybrzmiewające głosy (`resetVoices`); wydłużona histereza uśpienia DSP (`3.0 s` ciągłej ciszy) oraz budżet ogonów Reverb/Delay nie ucinają długich wybrzmień, a `650 ms` podtrzymania aktywności UI usuwa „stroboskop” wskaźnika przy niskoczęstotliwościowych falach.
  - **Makra ściśle per-preset i obwiednie ADSR w jednostkach czasu (`ms / s`):** Makra należą wyłącznie do aktywnego presetu (nigdy nie przenoszą się między presetami i nie pokazują pustych slotów, dopóki nie użyjesz `+ DODAJ MAKRO`); wszystkie obwiednie ADSR, Ramp, Lag, Hold i Delay wyświetlają realne jednostki czasu (`ms / s`).
  - **Auto-zapisujące się sloty sekwencera `A–D` (`SH LOL` i wszystkie 4 automaty perkusyjne):** Każda zmiana kroku zapisuje się na żywo w bieżącym slocie, więc przełączanie `A/B/C/D` nigdy nie traci pracy; diody LED pokazują status w łańcuchu (`1x / OFF`), a kliknięcie PPM otwiera czytelne menu (**Włącz/Wyłącz w łańcuchu**, **1x / 2x / 4x takty**, **Zamień z A–D**, **Kopiuj do A–D**, **Wyczyść**).
- **Dwa zupełnie nowe, wierne układowo instrumenty (16 kanałów / 17 par stereo Multi-Out VST3):**
  - **`Amina · Strina V` (1974):** Divide-down 12-TOG **String Machine & Vocal Choir Ensemble** z polifonią 48+ głosów, 6 dedykowanymi analogowymi rejestrami formantowymi (`Contra 16'`, `Cello 8'`, `Viola 8'`, `Violin 4'`, `Trumpet 8'`, `Horn 16'`), autentyczną sekcją Bass `SPLIT C2–G3` (mono) / `FULL RANGE` omijającą chorus, 3-pasmowym równoległym chórem formantowym VP-33V (`Aah → Eeh → Ooh`), trybem parafonicznym/polifonicznym, 100% wet 3-fazowym (120°) stereofonicznym modułem **Triple-BBD Ensemble** (`0.60 Hz + 6.0 Hz`) i 6-stopniowym analogowym Phaserem + **16 presetów**.
  - **`Bucha · West 259` (1975):** **Zachodniobrzeski Complex Oscillator** z płynnym morfingiem fali głównej (`Sinus → Tri → Piła → Kwadrat`), **2× nadpróbkowanym 5/7-stopniowym diodowym Wavefolderem** (`TIMBRE` + `SYMMETRY` + podgląd fali na żywo), dedykowanym Modulatorem (`TRACK / AUDIO / LO`) z liniowym **Thru-Zero FM**, AM/Ring Mod i `MOD → TIMBRE`, organicznym **Vactrol Low-Pass Gate CdS** (`BOTH / LPF / VCA`, `FAST / MED / SLOW`, dwuetapowy zanik i `STRIKE`), podwójnym generatorem funkcji (`F1` / `F2` z `LOOP`) oraz źródłem losowym (`0 Hz` prawdziwy stop) + **16 presetów**.
- **Głęboka przebudowa `X-Panda`:**
  - Autentyczna saturacja każdego stopnia OTA `CEM3372` i rezonans nieobcinający basu we wszystkich **15 trybach pole-mix** (`lp4` – `notch_lp1`).
  - Rozbudowa matrycy z 6 do **10 slotów modulacji** (`1–5 | 6–10` w nagłówku), **14 źródeł** (dodane **Tracking Generator**, **Lag Processor** i **Ramp 2**) oraz **16 celów** (`VCO1/2 LVL`, `NOISE`, `LFO2 RT`, `FLT ENV`), 6-krzywowy nieliniowy **Tracking Generator** (`LIN / EXP / S-CRV / BELL / INV-V / STEP`), wybierane źródło **Lag** oraz **18 flagowych presetów**.
- **Skalibrowany zapas głośności `-9.0 dB` (skala `-dB`) i czytelniejsza typografia:**
  - Suwak/gałka głośności głównej każdego instrumentu pracuje w logarytmicznej skali **`-dB`** (`-inf` → **domyślne `-9.0 dB`** → `0.0 dB` → `+6.0 dB`), dzięki czemu instrumenty mają od startu profesjonalny headroom pod miks bez przesterowania, podczas gdy **Mixer 16** pozostaje na neutralnym `100%` unity.
  - Powiększona, wyraźna typografia wszystkich gałek, suwaków, przełączników i nagłówków sekcji; nazwy układów IC przeniesione z paneli frontowych do dymków po najechaniu myszą (`FILTER`, `CHORUS & UNISON`, `OSCILLATOR`, `MIXER`).
- **100% natywny silnik DSP w C++20 (zero QuickJS / WebView2):**
  - Start wtyczki w ok. **160 ms**, obciążenie RT CPU rzędu **0.1–2.0%**, zero alokacji pamięci na wątku audio (`processMultiBus`), arytmetyka `/fp:precise`.
  - **Sample-accurate MIDI sub-block slicing** i brak „cooldownu” kliknięć (`WM_LBUTTONDBLCLK` przekazywany bezpośrednio na pady i klawisze).
  - **Fizyczny DSP Power-Off (`[X]`) + Auto-Wake:** wyładowanie nieużywanego instrumentu zwalnia jego instancję, daje dokładnie `0.0` na wyjściu i **0% CPU**; przychodzące MIDI lub gra z klawiatury automatycznie budzi syntezator z natychmiastową synchronizacją UI i odtworzeniem tras Makr / Mod Wheel.
- **Stabilność DSP, interfejs 2.5D, pełne Undo/Redo i workflow sekwencerów (v35–v39):**
  - Czyste `0%` LFO (`0 Hz`, zero dryfu przy `REAL ENV: OFF`), autentyczny `Vuno-106` (`IR3109` + `MN3009` Chorus `I/II/I+II`), 5 flagowych motywów (`Obsidian Studio`, `Bakelite 1974`, `Silver Hi-Fi`, `Phosphor CRT`, `Cyber Matrix LED`), **`Ctrl+Z`/`Ctrl+Y`** Undo/Redo, **`ALL`/`STOP`**, chwilowy **`REP`**, auto-zapisujące się sloty **`A–D`** + **`CHN`** Pattern Chain, ramka **`MULTI`** oraz zachowane **1333/1333 deterministycznych ID parametrów VST3** wewnątrz **1500 parametrów v40**.

---

## Wszystkie 16 instrumentów i rewizje sprzętowe

### Syntezatory melodyczne (12)

| Instrument | Rok | Przełączane rewizje sprzętowe | Architektura DSP | Presety |
|---|---:|---|---|---:|
| **Minimooo Model V** | 1970 | `Rev 1 (Discrete 3046)` / `Rev 2 (μA726 Heated)` | 3× VCO PolyBLEP, nieliniowy mikser CP3, 2× nadpróbkowany filtr drabinkowy ZDF 24 dB/okt | 19 |
| **CARP 2600** | 1971 | `Rev 1 (4012 Ladder)` / `Rev 2 (4072 Filter)` | Półmodularna konsola 3× VCO, Ring Mod, Sample & Hold, filtr 4012/4072, pogłos sprężynowy | 18 |
| **Amina · Strina V** | 1974 | `Strina 1974 (Triple-BBD)` / `VP-33V Vocal Choir` | Divide-down 12-TOG 48+ polifonii smyczków, 6 rejestrów, 3-formantowy chór, 3-fazowy Triple-BBD Ensemble, 6-stopniowy Phaser | 16 |
| **Bucha · West 259** | 1975 | `259 Classic (Vactrol LPG)` / `259 Hot (7-Stage Fold)` | Complex Oscillator, Thru-Zero Linear FM, 2× OS 5/7-stopniowy Wavefolder, Vactrol LPG CdS, 2× Func Gen, źródło losowe | 16 |
| **MVS20** | 1978 | `Rev 1 (Discrete V35)` / `Rev 2 (LM13600 OTA)` | Podwójny filtr Sallen-Key HPF + LPF, interaktywny Patchbay z kablami, przycisk Momentary | 19 |
| **Profit-5** | 1978 | `Rev 2 (SSM2040)` / `Rev 3 (CEM3320/3340)` | 5 głosów, matryca Poly-Mod, Hard Sync, Unison | 19 |
| **OV-Xa** | 1980 | `OV-Xa 12dB (CEM SVF)` / `OV-Xa 24dB` / `Discrete 12dB SVF` | 8 głosów, filtry CEM3320 / dyskretny SVF (`MORPH` i `BP`), 6-falowe LFO, panorama per-głos, Unison | 19 |
| **SH LOL** | 1982 | `Stock 1982` / `NovaMod (Sub→VCF FM)` | CEM3340 + Sub-oscylator (`-1/-2 okt`), IR3109, Arpeggiator i 16-krokowy sekwencer (`TIE`/`REST`, `RND`, `±ST`, `±OCT`, `REC`) | 19 |
| **Yahaha XD7** | 1983 | `Mk I (BA9221 12-bit DAC)` / `Mk II (16-bit Clean DAC)` | 16 głosów, 6 operatorów FM, wszystkie 32 algorytmy YM21280 (wybierak wizualny 4×4), feedback Tomisawy | 17 |
| **Vuno-106** | 1984 | `Vuno-106 (+3dB HPF)` / `Vuno-60 (Hot IR3109)` | 6-głosowy DCO, filtr OTA IR3109, 4-pozycyjny HPF po VCA, analogowy BBD Chorus MN3009 (`I`, `II`, `I+II`) | 19 |
| **X-Panda** | 1984 | `X-Panda (6-Voice Classic)` / `Vatrix-12 (12-Voice Spread)` | 2× CEM3374 Linear FM, 15-trybowy filtr pole-mix OTA CEM3372, 10-slotowa matryca, 6-krzywowy Tracking Gen, 2× Ramp, Lag | 18 |
| **VP-8000** | 1997 | `VP-8000 (1997 16-bit)` / `VP-8080 (Clean Rack)` | HyperSaw (7× Saw), Feedback Oscillator, 12/24 dB SVF, wbudowany Chorus i Delay | 18 |

### Automaty perkusyjne (4)

| Instrument | Rok | Przełączane rewizje sprzętowe | Architektura DSP | Presety |
|---|---:|---|---|---:|
| **808** | 1980 | `Stock 1980` / `Miami Boom Mod` | 100% analogowe rezonatory Bridged-T + 6-oscylatorowa sieć metaliczna, Choke G1–G4, MIDI 1:1, 16-krokowy sekwencer | 16 |
| **Lemons VDS-V** | 1981 | `VDS-V 1981 (SSM2044)` / `VDS-7/8 Hot Mod` | Do **16 adaptacyjnych padów** (przeciąganie + Choke G1–G4), układ 1981 + tryb **`EXTENDED`** (`BASIC` + 6 bloków, 24-modalne talerze B20/China), **MIDI Learn 1:1**, `PSU SAG`, 5×16 Warsztatów Talerzy | 21 |
| **LeanDrum LM-V** | 1982 | `LM-V (35 kHz EPROM)` / `LM-V1 (28 kHz Crunch)` | Akustyczne 8-bit CCITT μ-law EPROM-y, **AM6070 ZOH**, **4-biegunowy `CEM3320` z ~30 ms impulsem CV** (BD/Tomy/Conga), Choke G1–G4, MIDI 1:1 | 15 |
| **909** | 1983 | `Stock 1983` / `Overdrive Mod` | Analogowe BD/SD/Tomy/RS/CP + 6-bitowy ZOH PCM dla hi-hatów i talerzy, Choke G1–G4, MIDI 1:1 | 16 |

Łącznie: **285 presetów fabrycznych** (wbudowanych w binarkę i zsynchronizowanych jako `.vgpreset` w [`presets/`](presets/)).

---

## Studio FX Rack — 34 modele układowe (Master + 16× Channel FX)

Pełny 6-slotowy rack efektów działa zarówno jako **Global Master FX**, jak i **niezależnie na każdym z 16 kanałów** — automatycznie podąża za instrumentem wybranym w głównym selektorze, z szybkim przełącznikiem **`INSTRUMENT · <NAZWA>` | `MASTER (MIX)`** bezpośrednio w nagłówku FX Racka:

| Sekcja FX | Modele układowe | Szczegóły |
|---|---|---|
| **1. Drive & Saturation (12)** | **1073 Vape**, **TAR** (`LM308` + `1N914` Si + `Ruetz`), **Ivanez VS-808**, **Big Muv**, **GROSS DS-V**, **ALONE Ventaur**, **Vuzz Face Ge**, **GROSS HM-V** (żyratory SVF `87 Hz` & `1.24 kHz`), **12AX7 Triode Tube**, **Wavefolder**, **VPC60 12-Bit**, **Bitcrusher 1–12b** | **2× oversampling** dla układów analogowych, wbudowany przełącznik pre-gain **Boost (`0 / +12 / +24 dB`, kółko ±2 dB)**, w Bitcrusherze płynna redukcja `12→1 bit` + ZOH Sample-Rate Reduction `48 kHz → 300 Hz` (Master i wszystkie 16 kanałów) |
| **2. Modulation (6)** | **GROSS CE-V Chorus**, **Dimension V**, **Volina Ensemble**, **Vutron 2Phase**, **Small Stone Vaser**, **VXR V117 Flanger** | Dokładnie skalibrowany `RATE` (`0.06–6.60 Hz`) + opcjonalna synchronizacja tempa (`SYNC` z BPM / DAW) |
| **3. Stereo Delay (5)** | **Space Vibe 201**, **Memory Van VVD**, **P3 Evoplex**, **2290 Duck Delay**, **Oil Container** | Niezależny czas L/R + **`LINK` L/R** + `L·S` / `R·S` BPM Sync, płynne wygładzanie ~14 ms, tryb **Ping-Pong**, dynamiczny Ducking, Feedback, Hi-Cut |
| **4. Reverb (5)** | **224 Concert Hall**, **140 Steel Plate**, **3-Spring Tank**, **VRS Wood Room**, **Shimmer** | Pre-Delay, Size, Decay, Damping, Stereo Width, Mix |
| **5. Console EQ (3)** | **4000V Console EQ**, **VQP1A Tube**, **550 Proportion V** | 3-pasmowa korekcja studyjna |
| **6. Compressor & Limiter (3+1)** | **V-Bus VCA**, **LA-VA Opto Tube**, **V176 FET Limiter** + **Brickwall Limiter** | Threshold, Ratio, Makeup, Output + podgląd na żywo na oscyloskopie |

![Studio FX Rack — Przestawialny 6-stopniowy Signal Chain, przełącznik INSTRUMENT/MASTER i Pauza sekwencera w TopBarze](docs/images/vibevolt-fx-rack.png)

---

## Galeria interfejsu

| Bucha · West 259 (Kaseta aluminiowa 1975 200-Series) | X-Panda (Przewijana matryca 10-slotowa z ON/OFF + Tracking Gen) |
|---|---|
| ![Bucha West 259](docs/images/vibevolt-wc259.png) | ![X-Panda](docs/images/vibevolt-xpanda.png) |

| Lemons VDS-V — Tryb `EXTENDED` (`BASIC` + 6 bloków + `[X]`) | Mixer 16 (Multi-Out OUT 1–32 + DSP Power-Off) |
|---|---|
| ![Lemons VDS-V EXTENDED](docs/images/vibevolt-vdsv-extended.png) | ![Mixer 16](docs/images/vibevolt-mixer16.png) |

---

## Instalacja wtyczki VST3 (Windows x64)

1. Pobierz najnowszy artefakt **`VibeVolt-v41.6-Windows-x64-VST3-Host`** z zakładki **Actions** ([`.github/workflows/build-vst3.yml`](.github/workflows/build-vst3.yml)).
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
- **Sekwencery (`808`, `909`, `LM-V`, `VDS-V`, `SH LOL`):** przeciągaj po krokach aby malować on/off; przytrzymaj **`REP`** aby zapętlić kroki na żywo (PPM zmienia długość `1/2/4/8`); auto-zapisujące się sloty **`A B C D`** (LPM przełącza sloty bez utraty edycji; zielona/przygaszona dioda LED pokazuje status w łańcuchu; PPM otwiera menu: Włącz/Wyłącz w łańcuchu, `1x/2x/4x` takty, Zamień A–D, Kopiuj A–D, Wyczyść; kółko myszy ustawia liczbę taktów **`CHN`** `0–8`); przycisk **`ALL` / `STOP`** na TopBar uruchamia/zatrzymuje wszystkie aktywne sekwencery w fazie.
- **Grupy Choke (`808`, `909`, `LM-V`, `VDS-V`):** PPM na dowolnym głosie/padzie ustawia `Choke: OFF / G1–G4` (bezklikowy fade-out 4 ms).
- **Lemons VDS-V:** `+ PAD` klonuje lub dodaje pad z szablonu (do 16 padów); **przeciąganie padów** zmienia kolejność wizualną przy stałym ID i nucie MIDI 1:1; **PPM na padzie** otwiera MIDI Learn, Choke Group, zmianę nazwy, `DRUM/METAL`, duplikację i usunięcie; `EXTENDED ▸` zamykane przez **`[X]`** / `Esc`.
- **Ustawienia (ikona koła zębatego):** wybór języka `ENGLISH (DEFAULT)` / `POLSKI (PL)`, motywu A/B, kompaktowy selektor motywów (**5 flagowych wbudowanych motywów sprzętowych** + dowolna liczba własnych paczek z dysku), skala `75–150%`, czcionka, pozycja selektora, `REAL ENV`, **`HOST STOP = PANIC`** oraz przewijalna historia wersji (`v40.1 · ZMIANY`).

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
