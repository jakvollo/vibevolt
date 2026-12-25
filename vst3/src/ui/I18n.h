#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace VibeVolt::Ui {

enum class Language : uint8_t {
  En = 0,
  Pl = 1,
};

inline const char* languageCode(Language lang) noexcept {
  return lang == Language::Pl ? "pl" : "en";
}

inline Language languageFromCode(std::string_view code) noexcept {
  if (code == "pl" || code == "PL") return Language::Pl;
  return Language::En;
}

inline const char* tr(Language lang, const char* en, const char* pl) noexcept {
  return lang == Language::Pl ? pl : en;
}

inline std::string trStr(Language lang, std::string en, std::string pl) {
  return lang == Language::Pl ? std::move(pl) : std::move(en);
}

// Translates known built-in JSON-sourced strings (layout themes, revision notes) between EN and PL.
inline std::string translateDynamicText(Language lang, const std::string& text) {
  if (text.empty()) return text;
  struct Pair {
    const char* en;
    const char* pl;
  };
  static constexpr Pair kMap[] = {
      {"Theme A: Tonal Matte Studio", "Motyw A: Tonal Matte Studio"},
      {"Matte studio interface with crisp sans-serif typography, smooth anodized 270 deg knobs, and calm panel depth.",
       "Matowy interfejs studyjny z czytelną typografią bezszeryfową, gładkimi pokrętłami anodyzowanymi z łukiem 270° i spokojną głębią paneli."},
      {"Theme B: Dual-Deck Ring", "Motyw B: Dual-Deck Ring"},
      {"Dual-deck layout with 3 live displays (Scope, Filter, ADSR Envelopes) on top and flat ring knobs with centered readouts.",
       "Dwupiętrowy układ z 3 żywymi ekranami (Oscyloskop, Filtr, Obwiednie ADSR) na górze oraz płaskimi pokrętłami pierścieniowymi z wartością w środku."},
      {"Discrete VCO (higher thermal drift) and rich mixer saturation",
       "Dyskretny VCO (wyższy dryf termiczny) i nasycenie CP3"},
      {"Heated uA726 arrays — tighter tuning stability and cleaner top end",
       "Podgrzewane układy μA726 — stabilniejszy strój i czystsza góra"},
      {"1997 16-bit DAC quantization with crisp upper-harmonic grit",
       "Oryginalny DSP z 1997 r. — lekka kwantyzacja 16-bit DAC i wyraźna chrypka góry"},
      {"Rack edition with extra headroom and cleaner bandwidth",
       "Wersja rackowa o większym zapasie dynamiki i czystszym paśmie"},
      {"Asymmetric transistor overdrive and screaming resonance",
       "Asymetryczny przester tranzystorowy i krzykliwy rezonans"},
      {"Cleaner passband with diode-clamped resonance feedback",
       "Czystsze pasmo i diodowe ograniczenie sprzężenia rezonansu"},
      {"Warmer, darker 2040 filter and meaty triangle wave",
       "Cieplejszy, ciemniejszy filtr SSM i mięsisty trójkąt"},
      {"Brighter, sharper 3320 filter and biting Hard Sync",
       "Jaśniejszy, precyzyjniejszy filtr CEM i ostry Hard Sync"},
      {"Sub-bass boost at HPF pos 0 with smoother IR3109 filter",
       "Podbicie sub-basu w poz. 0 HPF i łagodniejszy IR3109"},
      {"Hotter OTA filter drive and flat HPF response",
       "Gorętszy wyster filtra OTA i płaski HPF"},
      {"Classic 2-pole 80s brass filter",
       "Klasyczny 2-polowy filtr dętych 80s"},
      {"Deep 4-pole slope for wide lush pads",
       "Głębokie 4-polowe odcięcie pod szerokie pady"},
      {"Continuous LP / Notch / HP morph and Bandpass mode",
       "Płynny morf LP ↔ Notch ↔ HP i tryb Bandpass"},
      {"Classic IR3109 circuit with TR2 output compensation",
       "Klasyczny układ IR3109 z kompensacją wyjściową TR2"},
      {"Sub-oscillator to VCF FM for aggressive basslines",
       "Modulacja filtra z sub-oscylatora dla agresywnych basów"},
      {"Classic 12-bit converter + 16 kHz Sallen-Key output filter",
       "Kultowy 12-bitowy przetwornik + filtr Sallen-Key 16 kHz"},
      {"Cleaner 16-bit conversion with lower noise floor",
       "Czystsza konwersja bez szumu kwantyzacji niższych bitów"},
      {"Early 4-pole 4012 filter (wide bandwidth, fat low end)",
       "Wczesny 4-polowy filtr 4012 (szerokie pasmo i tłusty dół)"},
      {"Later 4072 module with ~11.8 kHz high-end rolloff",
       "Późniejszy moduł 4072 z ograniczeniem góry ok. 11.8 kHz"},
      {"Classic 6-voice CEM3374/3372 architecture with analog drift",
       "Oryginalna 6-głosowa architektura CEM3374/3372 z analogowym dryfem"},
      {"Expanded 12-voice polyphony and wider stereo spread",
       "Rozszerzona 12-głosowa polifonia i szersza scena stereo"},
      {"Pure Bridged-T resonators and full Tone/Decay range",
       "Oryginalne czyste rezonatory Bridged-T i pełny zakres VR5 Tone/Decay"},
      {"Extended sub-bass BD tail and warmer master dynamics",
       "Wydłużony sub-basowy ogon BD i cieplejsza dynamika wyjściowa"},
      {"Classic analog kick dynamics and 6-bit ZOH R-2R DAC",
       "Klasyczna dynamika analogowej stopy i 6-bitowy ZOH R-2R DAC"},
      {"Diode kick overdrive and harder master punch",
       "Diodowe przesterowanie stopy i mocniejszy cios na sumie"},
      {"Crisper cymbal and snare top end (35 kHz EPROM clock)",
       "Wyraźniejsza góra talerzy i werbla z 1982 r."},
      {"Grittier 28 kHz clock with stronger aliasing crunch",
       "Wcześniejszy, brudniejszy zegar 28 kHz i mocniejszy alias"},
      {"Classic hex toms and kick with SSM2044 filter",
       "Klasyczne sześciokątne tomy i stopa 1981 z filtrem SSM2044"},
      {"Higher SSM2044 resonance and harder VCA overdrive",
       "Mocniejszy rezonans SSM2044 i bardziej agresywny przester VCA"},
  };

  for (const auto& p : kMap) {
    if (text == p.en || text == p.pl) {
      return lang == Language::Pl ? p.pl : p.en;
    }
  }
  return text;
}

} // namespace VibeVolt::Ui
