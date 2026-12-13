#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace VibeVolt::Dsp {

struct CircuitArtifactsState {
  bool enabled = false;
  double humPhase = 0.0;
  double clockPhase = 0.0;
  uint32_t rng = 0x1978A55Au;
  double lpNoiseL = 0.0;
  double lpNoiseR = 0.0;
};

inline bool supportsCircuitArtifacts(const std::string& instId) noexcept {
  return instId == "ovxa" || instId == "vuno106" || instId == "strina" || instId == "profit5";
}

// Simulates hardware-specific parasitic power-rail ripple, op-amp hiss, BBD clock bleed,
// and voice-card crosstalk. Bypassed bit-exact (0 CPU) when `st.enabled == false`.
inline void processCircuitArtifacts(const std::string& instId,
                                    CircuitArtifactsState& st,
                                    float* bufL,
                                    float* bufR,
                                    int numSamples,
                                    double sampleRate) noexcept {
  if (!st.enabled || numSamples <= 0 || sampleRate <= 0.0 || !bufL || !bufR) return;
  if (!supportsCircuitArtifacts(instId)) return;

  double humHz = 60.0;
  double humAmt = 0.0;
  double hissAmt = 0.0;
  double clockHz = 0.0;
  double clockAmt = 0.0;
  double crosstalk = 0.0;

  if (instId == "ovxa") {
    humHz = 60.0; humAmt = 0.0011; hissAmt = 0.00055; crosstalk = 0.016;
  } else if (instId == "vuno106") {
    humHz = 50.0; humAmt = 0.00085; hissAmt = 0.00060; clockHz = 8400.0; clockAmt = 0.00028;
  } else if (instId == "strina") {
    humHz = 50.0; humAmt = 0.0013; hissAmt = 0.00075; clockHz = 6800.0; clockAmt = 0.00032; crosstalk = 0.012;
  } else if (instId == "profit5") {
    humHz = 60.0; humAmt = 0.00095; hissAmt = 0.00065; crosstalk = 0.014;
  }

  constexpr double kTwoPi = 6.28318530717958647692;
  const double humInc = (kTwoPi * humHz) / sampleRate;
  const double clkInc = (clockHz > 0.0) ? (kTwoPi * clockHz) / sampleRate : 0.0;
  const double lpC = 1.0 - std::exp((-kTwoPi * 7200.0) / sampleRate);

  for (int i = 0; i < numSamples; ++i) {
    st.humPhase += humInc;
    if (st.humPhase >= kTwoPi) st.humPhase -= kTwoPi;
    const double hum = (std::sin(st.humPhase) + 0.35 * std::sin(st.humPhase * 2.0)) * humAmt;

    double clk = 0.0;
    if (clkInc > 0.0) {
      st.clockPhase += clkInc;
      if (st.clockPhase >= kTwoPi) st.clockPhase -= kTwoPi;
      clk = std::sin(st.clockPhase) * clockAmt;
    }

    st.rng = st.rng * 1664525u + 1013904223u;
    const double wnL = (static_cast<double>(st.rng >> 8) * (1.0 / 8388608.0)) - 1.0;
    st.rng = st.rng * 1664525u + 1013904223u;
    const double wnR = (static_cast<double>(st.rng >> 8) * (1.0 / 8388608.0)) - 1.0;
    st.lpNoiseL += (wnL - st.lpNoiseL) * lpC;
    st.lpNoiseR += (wnR - st.lpNoiseR) * lpC;

    const double inL = static_cast<double>(bufL[i]);
    const double inR = static_cast<double>(bufR[i]);
    bufL[i] = static_cast<float>(inL + inR * crosstalk + hum + clk + st.lpNoiseL * hissAmt);
    bufR[i] = static_cast<float>(inR + inL * crosstalk + hum - clk * 0.6 + st.lpNoiseR * hissAmt);
  }
}

} // namespace VibeVolt::Dsp
