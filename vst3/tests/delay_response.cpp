#include "../src/dsp/MasterFxRack.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
using namespace VibeVolt::Dsp;

int testDelayResponse() {
  // A whole note at 60 BPM must survive four seconds of silence between taps.
  MasterFxRack slow;
  slow.syncBpm = 60;
  slow.delayEnabled = true;
  slow.delayTimeLSync = true;
  slow.delayTimeL = 1.5;
  slow.delayModel = DelayModelId::MemoryVanVvd;
  slow.delayFlutter = 0;
  for (int i = 0; i <= 2000; ++i) {
    float l[96]{}, r[96]{};
    if (!i) l[0] = r[0] = .25f;
    else if (!slow.hasTailActivity()) return 3;
    slow.process(l, r, 96, 48000);
    if (i == 2000 && l[0] <= 0) return 4;
  }
  constexpr int period = 4800;
  for (const char* model : {"space_vibe_201","memory_van_vvd","p3_evoplex","duck_2290","oil_container","digital"})
    for (double feedback : {0., .38, .8, 1.05})
      for (double mix : {.25, 1.}) {
        MasterFxRack rack;
        rack.setParam("delayEnabled", ParamVal::fromBool(true));
        rack.setParam("delayModel", ParamVal::fromString(model));
        rack.setParam("delayTimeLSync", ParamVal::fromBool(false));
        rack.setParam("delayTimeL", ParamVal::fromNumber(.1));
        rack.setParam("delayPingPong", ParamVal::fromBool(false));
        rack.setParam("delayFlutter", ParamVal::fromNumber(0));
        rack.setParam("delayFeedback", ParamVal::fromNumber(feedback));
        rack.setParam("delayMix", ParamVal::fromNumber(mix));
        float peaks[6]{};
        for (int start = 0; start < period * 6; start += 96) {
          float left[96]{}, right[96]{};
          if (!start) left[0] = right[0] = .25f;
          if (!start || rack.hasTailActivity()) rack.process(left, right, 96, 48000);
          for (int i = 0; i < 96; ++i) {
            if (!std::isfinite(left[i])) return 1;
            const int tap = (start + i + 48) / period;
            if (tap < 6 && std::abs(start+i-tap*period) <= 48)
              peaks[tap] = std::max(peaks[tap], std::abs(left[i]));
          }
        }
        std::printf("%s fb %.2f mix %.2f", model, feedback, mix);
        for (float p : peaks) std::printf(" %.6f", p);
        std::puts("");
        if (rack.delayModel == DelayModelId::Digital) {
          for (int i = 1; i <= 5; ++i)
            if (std::abs(peaks[i] - .25 * .85 * mix * std::pow(std::min(.95, feedback), i-1)) > 1e-6) return 5;
        }
        if (peaks[0] != .25f || peaks[1] <= 0 || (feedback && peaks[2] <= 0)) return 2;
      }
  return 0;
}
