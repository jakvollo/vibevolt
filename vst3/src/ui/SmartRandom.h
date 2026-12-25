#pragma once
#include "StudioBridge.h"
#include <algorithm>
#include <cmath>

namespace VibeVolt::Ui::SmartRandom {

// Work in parameter units. Normalized zero can mean -24 semitones.
inline Dsp::ParamVal shape(const ParamInfo& def, const Dsp::ParamVal& candidate, double u) {
  using Val = Dsp::ParamVal;
  const auto& id = def.instrumentId;
  const auto& k = def.key;
  auto number = [&](double x) {
    return Val::fromNumber(std::clamp(def.kind=="int" ? std::round(x) : x, def.min, def.max));
  };
  auto centered = [&](double width) { return number(width * (2*u-1)); };
  auto depth = [&](double limit) { return number(limit*u*u); };
  auto on = Val::fromBool(true), off = Val::fromBool(false);

  if (id=="v303") {
    if (k=="resonance") return number(.19+.76*u);
    if (k=="overdrive") return depth(.65);
    if (k=="cutoff") return number(.18+.45*u);
  }
  if (id=="xd7") {
    // Every algorithm has operator 1 as a carrier. Give the other operators
    // harmonic ratios, allowing bright upper partials without losing the root.
    if (k=="transpose") return number(u<.11 ? -12 : (u>.94 ? 12 : 0));
    if (k=="lfoPmd") return depth(9);
    if (k=="lfoAmd") return depth(42);
    if (k=="feedback") return number(5*u);
    if (k=="op1.ratio") return number(1);
    if (k.ends_with(".ratio")) {
      constexpr double ratios[]{.5,1,1,1,2,2,3,4,5,6};
      return number(ratios[std::min(9,int(u*10))]);
    }
    if (k.ends_with(".detune")) return centered(3);
    if (k.ends_with(".l4")) return number(0);
    if (k.ends_with(".r4")) return number(44+51*u);
    if (k.ends_with(".r1")) return number(56+43*u);
    if (k=="op1.level") return number(84+14*u);
    if (k.ends_with(".level")) return number(42+54*u);
    if (k=="op1.l2" || k=="op1.l3") return number(58+40*u);
    return candidate;
  }
  if (k=="tune" || k=="masterTune" || k=="tuning") return number(0);
  if (k=="vco1Coarse" || k=="oscAFreq" || k=="osc1Pitch" || k=="vco1Pitch") return number(0);
  if ((id=="vp8000" && k=="osc2Range") || k=="vco2Pitch" || k=="oscBFreq" || k=="osc2Pitch" ||
      k=="vco2Coarse" || k=="vco3Coarse" || k=="modCoarse")
    return number(u<.22 ? -12 : u<.74 ? 0 : u<.82 ? 7 : 12);
  if (k=="osc1Range" || k=="osc3Range" || k=="vco1Scale" ||
      k=="vco2Scale" || k=="range" || (id=="modelv" && k=="osc2Range"))
    return Val::fromString(u<.28 ? "16" : u<.83 ? "8" : "4");
  if (k.ends_with("Fine") || k=="osc2Detune" || k=="osc3Detune") return centered(.09);
  if (k=="unisonDetune") return number(.035+.29*u);
  if (k=="glide" || k=="portamento") return depth(.29);
  if (k=="osc1On" || k=="osc3Control" || k=="oscBKbd" || k=="oscASaw" || k=="sawOn") return on;
  if (k=="oscBLowFreq" || k=="vco1LfMode" || k=="vco3LfMode" || k=="momentaryPressed" ||
      k=="polyDestFreqA" || k=="f1Loop") return off;
  if (id=="mvs20") {
    if (k=="vco1Wave") return number(2*u);
    if (k=="hpfCutoff") return number(.04+.23*u);
    if (k=="lpfCutoff") return number(.37+.44*u);
    if (k=="hpfEg2Amt" || k=="hpfMgAmt") return depth(.17);
    if (k=="hpfPeak" || k=="lpfPeak") return number(.1+.6*u);
  }
  if (id=="vp8000" && k=="osc1Wave" && candidate.asString()=="noise") return Val::fromString("hypersaw");
  if (id=="vp8000" && k=="osc2Wave" && candidate.asString()=="noise") return Val::fromString("tri");
  if (k=="oscBalance") return number(.15+.52*u);
  if (k=="ringMod") return Val::fromBool(u<.08);
  if (k=="xmod" || k=="vco2FmAmt" || k=="fmAmt") return depth(.11);
  if (k=="f2ToFm") return centered(.15);
  if (k=="fmIndex") return depth(.36);
  if (k=="modMode" && id=="wc259" && u<.74) return Val::fromString("track");
  if (k=="pitchEnvDepth") return centered(.009);
  if (k=="eg1PitchAmt") return depth(.014);
  if (k=="f2ToPitch") return centered(.009);
  if (k=="mgPitchAmt" || k=="rndToPitch" || k=="shVcoMod") return depth(.016);
  if (k=="vcoMod") return depth(.022);
  if (k=="lfo1PitchAmt" || k=="lfoPitchAmt" || k=="lfoOscAmt" || k=="lfoInitialAmt") return depth(.039);
  if (k=="vibDepth") return depth(.26);
  if (k=="fltEnvAmt" && def.min<0) return number(-.1+.77*u);
  if (k=="attack" || k.ends_with("Attack")) return depth(.4);
  if (k=="release" || k.ends_with("Release") || k=="crescendo") return number(.05+.49*u);
  if (k=="envPolarity") return number(u<.9 ? 1 : -1);
  if (k=="hpfMode") return number(u<.7 ? 0 : 1);
  if (id=="xpanda" && k.starts_with("mod")) {
    // Reserve one gentle pitch route. Stacking ten independent pitch routes
    // can otherwise transpose a patch by several octaves.
    if (k.ends_with("Dst") && candidate.asString().ends_with("Pitch") && k!="mod1Dst")
      return Val::fromString(u<.5 ? "vco1Pw" : "pan");
    if (k=="mod1Amt") return centered(.009);
    if (k.ends_with("Amt")) return centered(.19);
  }
  return candidate;
}
} // namespace VibeVolt::Ui::SmartRandom
