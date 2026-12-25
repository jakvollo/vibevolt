#pragma once
#include <string_view>
#include "StudioBridge.h"

namespace VibeVolt::Ui::DelayPairs {
// Pick the center of the same division bucket used by syncedDelaySec.
inline double timeFor(std::string_view label) {
  const auto& divisions = Dsp::DELAY_SYNC_DIVISIONS;
  for (size_t i = 0; i < divisions.size(); ++i)
    if (label == divisions[i].label) return 0.01 + 1.49 * (i + 0.5) / divisions.size();
  return 0;
}

// Write only existing parameters, through the regular automation path.
// Feedback, wet level, bypass, ping-pong and the selected circuit are untouched.
inline bool apply(StudioModel& model, const std::string& scope, const std::string& pair) {
  using Dsp::ParamVal;
  double left, right;
  bool syncL = true, syncR = true;
  if (pair == "swap") {
    if (model.getFxBool(scope, "delayLink", false)) return false;
    left = model.getFxNum(scope, "delayTimeR");
    right = model.getFxNum(scope, "delayTimeL");
    syncL = model.getFxBool(scope, "delayTimeRSync");
    syncR = model.getFxBool(scope, "delayTimeLSync");
  } else {
    auto split = pair.find(' ');
    if (split == std::string::npos) return false;
    left = timeFor(pair.substr(0, split));
    right = timeFor(pair.substr(split + 1));
    if (!left || !right) return false;
    model.setFxParam(scope, "delayLink", ParamVal::fromBool(false));
  }
  model.setFxParam(scope, "delayTimeLSync", ParamVal::fromBool(syncL));
  model.setFxParam(scope, "delayTimeRSync", ParamVal::fromBool(syncR));
  model.setFxParam(scope, "delayTimeL", ParamVal::fromNumber(left));
  model.setFxParam(scope, "delayTimeR", ParamVal::fromNumber(right));
  return true;
}
}
