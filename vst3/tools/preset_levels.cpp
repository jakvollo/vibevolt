// Renders every .vgpreset in a folder offline and prints its level. Used to catch
// silent or clipping presets. Usage: vibevolt-preset-levels <folder>
#include "../src/dsp/NativeDspHost.h"
#include "../src/ui/StudioBridge.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace {
struct Link : VibeVolt::Ui::IHostBridge {
  VibeVolt::Dsp::NativeDspHost& host;
  explicit Link(VibeVolt::Dsp::NativeDspHost& h) : host(h) {}
  void sendDspMessage(const std::string& m) override { host.handleMessageJson(m); }
  void sendParamEdit(uint32_t, double) override {}
  void syncStateToHost(const std::string&) override {}
  void requestWindowResize(int, int) override {}
};
}

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  std::vector<std::filesystem::path> files;
  for (const auto& e : std::filesystem::directory_iterator(argv[1]))
    if (e.path().extension() == ".vgpreset") files.push_back(e.path());
  std::sort(files.begin(), files.end());
  int bad = 0;
  for (const auto& path : files) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    const auto doc = nlohmann::json::parse(text.str());
    const std::string inst = doc.value("instrument", "");
    VibeVolt::Dsp::NativeDspHost host;
    Link link(host);
    VibeVolt::Ui::StudioModel model(&link);
    model.setActiveInstrument(inst);
    const bool loaded = model.loadPresetFromJson(inst, text.str());
    // Drum machines get kick, snare and closed hat in turn; everything else holds one note.
    const bool drums = inst == "d808" || inst == "d909" || inst == "leandrum" || inst == "vdsv";
    if (!drums) model.noteOn(48, 0.9, inst);
    std::vector<float> l(512), r(512);
    float* left[] = {l.data()};
    float* right[] = {r.data()};
    double peak = 0.0, power = 0.0;
    size_t frames = 0;
    for (int block = 0; block < 190; ++block) { // about 2 s at 48 kHz
      if (drums && block % 47 == 0 && block < 141) {
        const int hit[] = {36, 38, 42};
        model.noteOn(hit[block / 47], 0.9, inst);
      }
      if (!drums && block == 140) model.noteOff(48, inst);
      std::fill(l.begin(), l.end(), 0.f);
      std::fill(r.begin(), r.end(), 0.f);
      host.processMultiBus(left, right, 1, 512, 48000.0);
      for (int i = 0; i < 512; ++i) {
        peak = std::max(peak, static_cast<double>(std::max(std::abs(l[i]), std::abs(r[i]))));
        power += (double(l[i]) * l[i] + double(r[i]) * r[i]) * 0.5;
      }
      frames += 512;
    }
    const double peakDb = 20.0 * std::log10(peak + 1e-12);
    const double rmsDb = 10.0 * std::log10(power / double(frames) + 1e-12);
    const bool flagged = !loaded || peakDb < -30.0 || peakDb > -0.1;
    bad += flagged;
    std::printf("%s %-56s peak %6.1f  rms %6.1f\n", flagged ? "!!" : "  ", path.filename().string().c_str(), peakDb, rmsDb);
  }
  std::printf("%zu presets, %d flagged\n", files.size(), bad);
  return bad ? 1 : 0;
}
