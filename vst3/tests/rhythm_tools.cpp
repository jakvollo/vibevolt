#include "ui/DelayPairs.h"
#include "dsp/NativeDspHost.h"
#include <nlohmann/json.hpp>
#include <cmath>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::to_string(__LINE__) + ": " #x); } while (false)

void testRhythmTools() {
  using namespace VibeVolt;
  using Dsp::ParamVal;
  Ui::StudioModel m;
  auto delaySeconds = [&](const char* key) {
    return Dsp::syncedDelaySec(120, (m.getFxNum("global", key) - 0.01) / 1.49);
  };
  m.setFxParam("global", "delayLink", ParamVal::fromBool(true));
  m.setFxParam("global", "delayFeedback", ParamVal::fromNumber(0.35));
  const auto initial = m.exportStateJson();
  CHECK(!Ui::DelayPairs::apply(m, "global", "swap"));
  CHECK(!Ui::DelayPairs::apply(m, "global", "unknown"));
  CHECK(initial == m.exportStateJson());
  for (const auto& pair : {"1/16 1/8", "1/8T 1/8", "1/8D 1/4", "1/8 1/8D"})
    CHECK(Ui::DelayPairs::apply(m, "global", pair));
  CHECK(!m.getFxBool("global", "delayLink"));
  CHECK(delaySeconds("delayTimeL") == 0.25 && delaySeconds("delayTimeR") == 0.375);
  m.setFxParam("global", "delayTimeRSync", ParamVal::fromBool(false));
  CHECK(Ui::DelayPairs::apply(m, "global", "swap"));
  CHECK(!m.getFxBool("global", "delayTimeLSync") && m.getFxBool("global", "delayTimeRSync"));
  CHECK(delaySeconds("delayTimeR") == 0.25 && m.getFxNum("global", "delayFeedback") == 0.35);
  CHECK(Ui::DelayPairs::apply(m, "vuno106", "1/8D 1/4"));
  CHECK(m.getFxNum("vuno106", "delayTimeR") == Ui::DelayPairs::timeFor("1/4"));
  CHECK(delaySeconds("delayTimeR") == 0.25);
  CHECK(m.applyUndoRedoStateJson(initial));
  CHECK(m.getFxBool("global", "delayLink"));

  auto dsp = std::make_unique<Dsp::NativeDspHost>();
  float a[1]{}, b[1]{};
  float* left[] = {a};
  float* right[] = {b};
  for (const std::string shape : {"step8", "bounce", "tresillo", "euclid5"}) {
    int mask = 0;
    for (int step = 0; step < 8; ++step) {
      auto update = nlohmann::json{{"type", "setModLfo"}, {"id", 1}, {"shape", shape},
                                   {"rate", 0.0}, {"phaseOffset", step / 8.0}};
      dsp->handleMessageJson(update.dump());
      dsp->processMultiBus(left, right, 1, 1, 48000);
      double value = dsp->telemetry()->modLfoOut[0].load();
      CHECK(value >= 0.0 && value <= 1.0);
      if (value > 0.95) mask |= 1 << step;
      if (shape == "step8") CHECK(std::abs(value - step / 7.0) < 1e-5);
      if (shape == "bounce" && step == 2) CHECK(value > 0.99);
    }
    if (shape == "tresillo") CHECK(mask == 0x49);
    if (shape == "euclid5") CHECK(mask == 0x6d);
    auto state = dsp->exportStateJson();
    CHECK(dsp->importStateJson(state));
    CHECK(nlohmann::json::parse(dsp->exportStateJson())["modLfos"][0]["shape"] == shape);
  }
}
