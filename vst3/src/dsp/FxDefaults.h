#pragma once
#include "DspCommon.h"

namespace VibeVolt::Dsp {
inline ParamMap createDefaultFxState() {
  ParamMap m;
  m.reserve(48);
  m.emplace("driveEnabled", ParamVal::fromBool(false));
  m.emplace("driveModel", ParamVal::fromString("tape_1073"));
  m.emplace("driveAmount", ParamVal::fromNumber(0.25));
  m.emplace("driveTone", ParamVal::fromNumber(0.55));
  m.emplace("driveBias", ParamVal::fromNumber(0.5));
  m.emplace("driveBoost", ParamVal::fromNumber(0.0));
  m.emplace("driveMix", ParamVal::fromNumber(1.0));
  m.emplace("modEnabled", ParamVal::fromBool(false));
  m.emplace("modMode", ParamVal::fromString("chorus"));
  m.emplace("modRate", ParamVal::fromNumber(0.28));
  m.emplace("modRateSync", ParamVal::fromBool(false));
  m.emplace("modRateHzOverride", ParamVal::fromNumber(0.0));
  m.emplace("modDepth", ParamVal::fromNumber(0.45));
  m.emplace("modFeedback", ParamVal::fromNumber(0.35));
  m.emplace("modMix", ParamVal::fromNumber(0.45));
  m.emplace("delayEnabled", ParamVal::fromBool(false));
  m.emplace("delayModel", ParamVal::fromString("space_vibe_201"));
  m.emplace("delayTimeL", ParamVal::fromNumber(0.375));
  m.emplace("delayTimeLSync", ParamVal::fromBool(true));
  m.emplace("delayTimeR", ParamVal::fromNumber(0.375));
  m.emplace("delayTimeRSync", ParamVal::fromBool(true));
  m.emplace("delayLink", ParamVal::fromBool(true));
  m.emplace("delayPingPong", ParamVal::fromBool(true));
  m.emplace("delayFeedback", ParamVal::fromNumber(0.38));
  m.emplace("delayDamp", ParamVal::fromNumber(0.55));
  m.emplace("delayFlutter", ParamVal::fromNumber(0.18));
  m.emplace("delayMix", ParamVal::fromNumber(0.24));
  m.emplace("reverbEnabled", ParamVal::fromBool(false));
  m.emplace("reverbModel", ParamVal::fromString("hall_224"));
  m.emplace("reverbPreDelay", ParamVal::fromNumber(0.018));
  m.emplace("reverbSize", ParamVal::fromNumber(0.62));
  m.emplace("reverbDecay", ParamVal::fromNumber(0.65));
  m.emplace("reverbDamp", ParamVal::fromNumber(0.45));
  m.emplace("reverbWidth", ParamVal::fromNumber(0.85));
  m.emplace("reverbMix", ParamVal::fromNumber(0.28));
  m.emplace("eqModel", ParamVal::fromString("console_4000v"));
  m.emplace("eqLowDb", ParamVal::fromNumber(0.0));
  m.emplace("eqMidDb", ParamVal::fromNumber(0.0));
  m.emplace("eqHighDb", ParamVal::fromNumber(0.0));
  m.emplace("compModel", ParamVal::fromString("vbus_vca"));
  m.emplace("compThreshold", ParamVal::fromNumber(0.78));
  m.emplace("compRatio", ParamVal::fromNumber(1.0));
  m.emplace("compMakeup", ParamVal::fromNumber(1.0));
  m.emplace("masterGain", ParamVal::fromNumber(1.0));
  return m;
}

inline ParamMap externalFxDefaults() {
  auto p = createDefaultFxState();
  p["eqEnabled"] = ParamVal::fromBool(false);
  p["compEnabled"] = ParamVal::fromBool(false);
  p["fxBypass"] = ParamVal::fromBool(false);
  p["chainOrder"] = ParamVal::fromString("drive,mod,delay,reverb,eq,comp");
  return p;
}
} // namespace VibeVolt::Dsp
