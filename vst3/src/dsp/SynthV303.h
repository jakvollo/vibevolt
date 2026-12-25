#pragma once
#include "DspCommon.h"
#include <algorithm>

namespace VibeVolt::Dsp {

// Bits 0..5 = pitch above C1, 6 = accent, 7 = slide to next, 8 = rest.
// Outside C1..B3 store MIDI+1 above bit 8. The low bits remain a playable
// legacy fallback. Returning to the original range restores the exact old word.
inline constexpr int acidMidi(int step) noexcept {
  const int extended = step >> 9;
  return extended > 0 ? std::min(127, extended - 1) : 24 + std::min(35, step & 63);
}
inline constexpr int transposeAcid(int step, int delta) noexcept {
  const int midi = std::clamp(acidMidi(step) + delta, 0, 127);
  const int extension = (midi < 24 || midi > 59) ? ((midi + 1) << 9) : 0;
  return (step & (64 | 128 | 256)) | std::clamp(midi - 24, 0, 35) | extension;
}
using AcidPattern = std::array<int, 16>;
inline constexpr AcidPattern silverSteps{76,140,24,268,12,15,211,12,76,268,22,19,143,12,10,268};

class V303Synth final : public SynthInstrument {
public:
  AcidPattern steps = silverSteps;
  std::array<AcidPattern,4> slots{};
  DspPatternChainRunner chain{};
  void noteOn(int midi, double velocity) override;
  void noteOff(int midi) override;
  void allNotesOff() override;
  void setParam(const std::string&, const ParamVal&) override;
  void setPitchBend(double v) override { bend = 2 * v; }
  void setModWheel(double v) override { wheel = v; }
  void setEnvironment(const EnvironmentState& e) override { environment = e; }
  bool hasActiveAudio() const override { return playing || gate || amp > 1e-6; }
  bool getClockPosition(double, SequencerClockPosition&) const override;
  void alignClockPosition(int, double, double) override;
  void setStepRepeat(bool, int) override;
  void process(float*, float*, int, double) override;
  int currentStep() const { return playing ? audible : -1; }
private:
  void trigger(int note, double vel, bool legato);
  void startStep(int index);
  EnvironmentState environment{};
  std::array<int,128> held{};
  std::array<double,128> velocities{};
  int count = 0, audible = -1, anchor = 0, repeat = 0, sub = 0;
  int real = 0; // position the pattern would have without the repeat (SLIP)
  bool playing = false, square = false, gate = false, slide = false, accented = false;
  bool midiGlide = true;
  double glideMs = 60;
  double bpm = 124, shuffle = 0, clock = 0;
  int last = -1;
  double cutoff = .34, resonance = .72, envMod = .62, decay = .35, accent = .7;
  double drive = 0, volume = .65, tune = 0, bend = 0, wheel = 0;
  double phase = 0, pitch = 36, target = 36, amp = 0, vcaEnv = 0, meg = 0, charge = 0, velocity = 1;
  double poles[4]{}, dc = 0;
};
}
