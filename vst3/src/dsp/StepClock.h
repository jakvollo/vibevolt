#pragma once
#include "DspCommon.h"

namespace VibeVolt::Dsp::StepClock {
// Share straight sixteenths across instruments. Swing delays only the middle
// edge of each pair. A swung step may have more than one sixteenth left.
inline SequencerClockPosition straight(int step, double remaining, double swing) {
  const int pair = step & 14;
  const double elapsed = clamp((step & 1 ? 2.0 : 1.0+swing)-remaining,0.,2.);
  const int odd = elapsed >= 1.;
  return {true,pair+odd,1.+odd-elapsed};
}

inline SequencerClockPosition swung(int step, double remaining, double swing) {
  const double elapsed = (step & 1)+1.-clamp(remaining,0.,1.);
  const bool odd = elapsed >= 1.+swing;
  return {true,(step & 14)+int(odd),(odd ? 2. : 1.+swing)-elapsed};
}
} // namespace VibeVolt::Dsp::StepClock
