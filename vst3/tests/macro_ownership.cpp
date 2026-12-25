#include "vibevolt_assets.h"
#include "ui/StudioBridge.h"
#include "dsp/NativeDspHost.h"
#include "dsp/StepClock.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>

using VibeVolt::Ui::StudioModel;
using VibeVolt::Dsp::NativeDspHost;
using json = nlohmann::json;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::to_string(__LINE__) + ": " #x); } while (false)

namespace {
const char* empty = R"({"macros":[],"modRoutes":[]})";
const char* character = R"({"macros":[{"id":1,"name":"CHARACTER","value":0.5}],
  "modRoutes":[{"source":"macro1","target":"cutoff","depth":0.6},
               {"source":"macro1","target":"resonance","depth":0.2}]})";

void init(NativeDspHost& dsp) {
  dsp.loadParamMapJson(std::string(reinterpret_cast<const char*>(VibeVolt::Assets::PARAM_MAP_JSON_BYTES),
                                   VibeVolt::Assets::PARAM_MAP_JSON_SIZE));
  dsp.initDefaultPresets();
}

struct Bridge : VibeVolt::Ui::IHostBridge {
  NativeDspHost dsp;
  int messages = 0;
  uint32_t lastEdit = 0;
  void sendDspMessage(const std::string& msg) override { ++messages; dsp.handleMessageJson(msg); }
  void sendParamEdit(uint32_t id, double) override { lastEdit = id; }
  void syncStateToHost(const std::string&) override {}
  void requestWindowResize(int, int) override {}
};

void testExternalFollow() {
  auto dsp = std::make_unique<NativeDspHost>();
  init(*dsp);
  for (int id : {1,2}) {
    dsp->handleMessageJson(json{{"type","setModEnv"},{"id",id},{"visible",true},{"enabled",true},
      {"attack",0.0},{"release",0.0},{"trigger",id == 1 ? "follow" : "extFollow"}}.dump());
  }
  CHECK(dsp->importStateJson(dsp->exportStateJson()));
  CHECK(json::parse(dsp->exportStateJson())["modEnvs"][1]["trigger"] == "extFollow");
  float in[128], left[128]{}, right[128]{};
  std::fill_n(in,128,.125f);
  float *l[]{left}, *r[]{right};
  const auto& out = dsp->telemetry()->modEnvOut;
  auto block = [&](const float* signal) {
    dsp->processMultiBus(l,r,1,128,48000,{signal,signal});
  };
  block(in);
  block(in);
  CHECK(out[0].load() > .01f && out[1].load() > .01f);
  dsp->handleMessageJson(R"({"type":"setChannelSolo","id":"v303","solo":true})");
  for (int i=0; i<40; ++i) block(in);
  CHECK(out[0].load() < .001f && out[1].load() > .01f);
  dsp->noteOn(36,.9,"v303");
  for (int i=0; i<40; ++i) block(nullptr);
  CHECK(out[0].load() > .001f && out[1].load() < .001f);
}

void testInputRack() {
  using VibeVolt::Dsp::ParamVal;
  auto bridge = std::make_unique<Bridge>();
  init(bridge->dsp);
  StudioModel m;
  m.setHostBridge(bridge.get());
  m.resetFxScope("global");
  m.resetFxScope("extin");
  CHECK(m.findParam("fx.extin.delayFeedback") && !m.findParam("fx.extin.delayFeedback")->vstId);
  m.setFxParam("extin","delayEnabled",ParamVal::fromBool(true));
  m.setFxParam("extin","delayModel",ParamVal::fromString("digital"));
  m.setFxParam("extin","delayTimeLSync",ParamVal::fromBool(false));
  m.setFxParam("extin","delayTimeL",ParamVal::fromNumber(.01));
  m.setFxParam("extin","delayPingPong",ParamVal::fromBool(false));
  m.setCanonicalNormalized("fx.extin.delayMix",1.);
  CHECK(!m.getFxBool("global","delayEnabled",false));
  const auto saved = bridge->dsp.exportStateJson();
  CHECK(json::parse(saved)["channelFx"]["extin"]["delayModel"] == "digital");
  m.resetFxScope("extin");
  CHECK(bridge->dsp.importStateJson(saved));
  CHECK(m.importStateJson(saved));
  CHECK(m.getFxBool("extin","delayEnabled",false));
  float in[96]{.25f}, left[96]{}, right[96]{};
  float *l[]{left}, *r[]{right};
  for (int i=0; i<=5; ++i) {
    bridge->dsp.processMultiBus(l,r,1,96,48000,{i==0 ? in : nullptr,nullptr});
    CHECK(std::abs(left[0] - (i==0 ? .25 : i==5 ? .2125 : 0.)) < 1e-6);
    CHECK(right[0] == 0);
  }
}

void testExternalInput() {
  testInputRack();
  testExternalFollow();
  using VibeVolt::Dsp::ParamVal;
  auto bridge = std::make_unique<Bridge>();
  init(bridge->dsp);
  StudioModel model;
  model.setHostBridge(bridge.get());
  model.resetFxScope("global");
  // A host can supply an uncleared output. An active second slice makes
  // the *entire* VST block non-silent, including the first 13 samples.
  float a[37], b[37];
  std::fill_n(a, 37, .9f);
  std::fill_n(b, 37, .9f);
  float* outL[] = {a};
  float* outR[] = {b};
  bridge->dsp.processMultiBus(outL, outR, 1, 13, 44100); // previous silent block
  std::fill_n(a, 37, .9f);
  std::fill_n(b, 37, .9f);
  CHECK(!(bridge->dsp.processMultiBus(outL, outR, 1, 13, 44100) & 1u));
  float mono[24]{};
  mono[0] = .125f;
  mono[1] = std::numeric_limits<float>::quiet_NaN();
  outL[0] += 13;
  outR[0] += 13;
  CHECK(bridge->dsp.processMultiBus(outL, outR, 1, 24, 44100, {mono, nullptr}) & 1u);
  for (int i = 0; i < 37; ++i) {
    CHECK(a[i] == (i == 13 ? .125f : 0.f));
    CHECK(b[i] == 0.f);
  }
  bridge->dsp.handleMessageJson(R"({"type":"setChannelSolo","id":"profit5","solo":true})");
  CHECK(!(bridge->dsp.processMultiBus(outL, outR, 1, 24, 44100, {mono, mono}) & 1u));
  CHECK(a[13] == 0 && b[13] == 0);
  using Route = VibeVolt::Dsp::UiTelemetry::ExtRoute;
  const auto tel = bridge->dsp.telemetry();
  CHECK(tel->extRoute.load() == Route::SoloMuted);
  CHECK(tel->extPeakL.load() == .125f && tel->extPeakR.load() == .125f);
  bridge->dsp.handleMessageJson(R"({"type":"setChannelSolo","id":"profit5","solo":false})");
  // OUT off is the same: silent mix, live meter.
  bridge->dsp.handleMessageJson(R"({"type":"setChannelOutput","id":"extin","enabled":false})");
  CHECK(!(bridge->dsp.processMultiBus(outL, outR, 1, 24, 44100, {mono, mono}) & 1u));
  CHECK(a[13] == 0 && b[13] == 0);
  CHECK(tel->extRoute.load() == Route::SoloMuted);
  CHECK(tel->extPeakL.load() == .125f && tel->extPeakR.load() == .125f);
  bridge->dsp.handleMessageJson(R"({"type":"setChannelOutput","id":"extin","enabled":true})");
  a[13] = .25f;
  b[13] = -.125f;
  float stem[24]{};
  float* aliasL[] = {a + 13, stem};
  float* aliasR[] = {b + 13, nullptr};
  CHECK(bridge->dsp.processMultiBus(aliasL, aliasR, 2, 24, 96000, {a + 13, b + 13}) == 1u);
  CHECK(a[13] == .25f && b[13] == -.125f && stem[0] == 0.f);
  CHECK(tel->extRoute.load() == Route::Master);
  CHECK(tel->extPeakL.load() == .25f && tel->extPeakR.load() == .125f);
  NativeDspHost::ExternalInput quiet{nullptr, nullptr, true};
  bridge->dsp.processMultiBus(aliasL, aliasR, 2, 24, 96000, quiet.slice(8));
  CHECK(tel->extRoute.load() == Route::Master && tel->extPeakL.load() < .25f);
  bridge->dsp.processMultiBus(aliasL, aliasR, 2, 24, 96000);
  CHECK(tel->extRoute.load() == Route::Off && tel->extPeakL.load() == 0.f);
  model.setFxParam("global", "delayModel", ParamVal::fromString("digital"));
  model.setFxParam("global", "delayTimeLSync", ParamVal::fromBool(false));
  model.setFxParam("global", "delayTimeL", ParamVal::fromNumber(.01));
  model.setFxParam("global", "delayPingPong", ParamVal::fromBool(false));
  model.setFxParam("global", "delayMix", ParamVal::fromNumber(1));
  model.setFxParam("global", "delayFeedback", ParamVal::fromNumber(.8));
  model.setFxParam("global", "delayEnabled", ParamVal::fromBool(true));
  CHECK(json::parse(bridge->dsp.exportStateJson())["globalFx"]["delayModel"] == "digital");
  float inL[100]{}, inR[100]{}, left[96]{}, right[96]{};
  inL[7] = .25f;
  inR[7] = -.125f;
  NativeDspHost::ExternalInput input{inL, inR};
  float* l[] = {left};
  float* r[] = {right};
  for (int block = 0; block <= 10; ++block) {
    const auto mask = bridge->dsp.processMultiBus(l, r, 1, 96, 48000,
        block == 0 ? input.slice(4) : NativeDspHost::ExternalInput{});
    CHECK(mask & 1u);
    const double gain = block == 0 ? 1 : block == 5 ? .85 : block == 10 ? .68 : 0;
    CHECK(std::abs(left[3] - gain * .25) < 1e-6);
    CHECK(std::abs(right[3] + gain * .125) < 1e-6);
  }
}

void integrity(const StudioModel& m) {
  int count = 0;
  for (int i = 0; i < StudioModel::MAX_MACROS; ++i) {
    const auto& slot = m.macros()[i];
    CHECK(slot.id == i + 1);
    if (!slot.owner.empty()) ++count;
    else CHECK(!slot.visible);
  }
  CHECK(count == m.occupiedMacros());
  for (const auto& r : m.modRoutes()) {
    if (!r.source.starts_with("macro")) continue;
    int n = VibeVolt::MacroSlots::id(r.source);
    CHECK(n && !m.macros()[n - 1].owner.empty());
  }
}

void factoryAndLegacy() {
  StudioModel m;
  integrity(m);
  auto dsp = std::make_unique<NativeDspHost>();
  init(*dsp);
  auto state = json::parse(dsp->exportStateJson());
  for (const auto& r : m.modRoutes()) {
    int n = VibeVolt::MacroSlots::id(r.source);
    if (!n) continue;
    const auto& owner = m.macros()[n - 1].owner;
    CHECK(r.target.starts_with(owner + "."));
    CHECK(state["macros"][n - 1]["owner"] == owner);
  }
  CHECK(m.occupiedMacros() == 13);
  CHECK(m.loadPreset("vuno106", 0));
  integrity(m);
  CHECK(m.importStateJson(R"({"macros":[{"name":"old","visible":true,"value":0.75}],
    "modRoutes":[{"source":"macro1","target":"profit5.cutoff"},{"source":"macro1","target":"vuno106.cutoff"}]})"));
  CHECK(m.macros()[0].owner == "SHARED");
  CHECK(m.loadPresetFromJson("profit5", character));
  CHECK(m.occupiedMacros() == 2 && m.modRoutes().size() == 4);
  CHECK(m.macros()[0].value == 0.75 && m.macros()[0].name == "old");
  CHECK(m.importStateJson(R"({"userAddedMacrosByInst":{"vuno106":8388608},"macros":[{"id":24,"visible":true}]})"));
  CHECK(m.occupiedMacros() == 1 && m.macros()[23].owner == "vuno106");
  CHECK(m.importStateJson(empty));
  CHECK(m.occupiedMacros() == 0 && m.modRoutes().empty());
}

void factoryCatalog() {
  StudioModel m;
  int tested = 0;
  for (const auto& inst : m.instruments()) {
    const auto& presets = m.presetsFor(inst.id);
    for (size_t i = 0; i < presets.size(); ++i) {
      auto previous = m.macros();
      CHECK(m.loadPreset(inst.id, static_cast<int>(i)));
      for (const auto& old : previous) {
        if (old.owner.empty() || old.owner == inst.id) continue;
        const auto& current = m.macros()[old.id - 1];
        CHECK(old.owner == current.owner && old.name == current.name && old.value == current.value);
      }
      integrity(m);
      ++tested;
    }
  }
  std::cout << tested << " factory presets loaded" << std::endl;
  CHECK(tested > 0);
}

void routing() {
  StudioModel m;
  CHECK(m.importStateJson(empty));
  auto bridge = std::make_unique<Bridge>();
  init(bridge->dsp);
  m.setHostBridge(bridge.get());
  CHECK(m.addNextVisibleMacroForInstrument("vuno106") == 1);
  m.addModRoute("macro1", "profit5.cutoff");
  CHECK(m.modRoutes().size() == 1);
  CHECK(!m.isMacroRelevantToInstrument(1, "profit5"));
  CHECK(m.serializePresetJson("profit5", "B").find("macro1") == std::string::npos);
  CHECK(m.addNextVisibleMacroForInstrument("profit5") == 2);
  CHECK(m.macros()[0].name == "MACRO 1" && m.macros()[1].name == "MACRO 1");
  m.addModRoute("macro2", "profit5.resonance");
  m.setMacroValue(1, 0.37);
  m.setActiveInstrument("profit5");
  m.removeMacroSlot(1);
  CHECK(m.occupiedMacros() == 2);
  CHECK(m.loadPresetFromJson("profit5", character));
  CHECK(m.modRoutes().size() == 3 && m.macros()[0].value == 0.37);
  CHECK(m.loadPresetFromJson("ovxa", character));
  CHECK(m.loadPresetFromJson("vuno106", character));
  CHECK(m.occupiedMacros() == 3 && m.modRoutes().size() == 6);
  CHECK(json::parse(bridge->dsp.exportStateJson())["macros"][2]["owner"] == "ovxa");
  for (int i = 1; i <= 3; ++i) {
    CHECK(m.macros()[i-1].name == "CHARACTER");
    m.setMacroValue(i, i * 0.25);
  }
  CHECK(m.addNextVisibleMacroForInstrument("vuno106") == 4);
  m.renameMacro(4, "CHARACTER");
  CHECK(m.macros()[3].name == m.macros()[0].name);
  m.renameModSource("macro1", "NEW");
  m.setMacroColor(1, 0xffab1200u);
  CHECK(m.modRoutes().back().source == "macro1");
  for (int i = 1; i <= 3; ++i) CHECK(m.macros()[i-1].value == i * 0.25);
  auto saved = m.serializePresetJson("vuno106", "A");
  CHECK(json::parse(saved)["macros"].size() == 2);
  for (int i = 0; i < 50; ++i) {
    CHECK(m.loadPresetFromJson("vuno106", empty));
    CHECK(m.occupiedMacros() == 2);
    CHECK(m.loadPresetFromJson("vuno106", saved));
    CHECK(m.macros()[0].name == "NEW" && m.macros()[1].value == 0.5);
    CHECK(m.occupiedMacros() == 4 && m.modRoutes().size() == 6);
    integrity(m);
  }
  auto before = m.exportStateJson();
  CHECK(json::parse(bridge->dsp.exportStateJson())["modRoutes"].size() == 6);
  m.removeMacroSlot(1, true);
  CHECK(m.modRoutes().size() == 4 && m.macros()[2].value == 0.75);
  CHECK(json::parse(bridge->dsp.exportStateJson())["macros"][0]["owner"] == "");
  auto after = m.exportStateJson();
  CHECK(m.addNextVisibleMacroForInstrument("modelv") == 1);
  CHECK(m.macros()[0].value == 0 && m.macros()[0].color == StudioModel::defaultMacroColor(1));
  CHECK(m.applyUndoRedoStateJson(before));
  auto daw = json::parse(bridge->dsp.exportStateJson());
  CHECK(daw["macros"][0]["owner"] == "vuno106" && daw["macros"][0]["color"] == 0xffab1200u);
  CHECK(m.applyUndoRedoStateJson(after));
  CHECK(m.occupiedMacros() == 3);
  CHECK(m.importStateJson(daw.dump()));
  CHECK(m.macros()[0].owner == "vuno106" && m.macros()[0].value == 0.25);
  integrity(m);
}

void limits() {
  StudioModel m;
  CHECK(m.importStateJson(empty));
  for (int n = 1; n <= 128; ++n) {
    CHECK(m.addNextVisibleMacroForInstrument("profit5") == n);
    const auto* p = m.findParam("studio.macro" + std::to_string(n));
    CHECK(p && ((p->vstId != 0) == (n <= 8)));
    if (n <= 8) {
      CHECK(m.findParamByVstId(p->vstId) == p);
      m.applyHostParamNormalized(p->vstId, 0.67);
      CHECK(m.macros()[n - 1].value == 0.67);
    }
    m.setMacroValue(n, n / 128.0);
    CHECK(m.occupiedMacros() == n);
  }
  m.addModRoute("macro128", "profit5.cutoff");
  m.addModRoute("macro128", "mod.lfo1.rate");
  m.addModRoute("lfo1", "mod.env1.attack");
  m.addModRoute("env1", "profit5.cutoff");
  CHECK(m.modRoutes().size() == 4);
  const auto full = m.exportStateJson();
  CHECK(m.addNextVisibleMacro() < 0 && m.macroCapacityError());
  CHECK(!m.loadPresetFromJson("vuno106", character));
  CHECK(m.exportStateJson() == full);
  m.removeMacroSlot(64, true);
  auto partial = m.exportStateJson();
  CHECK(!m.loadPresetFromJson("vuno106", R"({"modRoutes":[{"source":"macro129","target":"cutoff"}]})"));
  CHECK(!m.loadPresetFromJson("vuno106", R"({"macros":[{"id":1},{"id":1}]})"));
  CHECK(m.exportStateJson() == partial);
  CHECK(!m.loadPresetFromJson("vuno106", R"({"params":{"cutoff":0.03},"macros":[{"id":1},{"id":2}]})", 3));
  CHECK(m.exportStateJson() == partial);
  CHECK(m.loadPresetFromJson("vuno106", character));
  CHECK(m.macros()[63].owner == "vuno106");
  auto dsp = std::make_unique<NativeDspHost>();
  init(*dsp);
  CHECK(dsp->importStateJson(full));
  CHECK(dsp->setParamByVstId(m.findParam("studio.macro8")->vstId, 0.25));
  dsp->setMacro(128, 0.52);
  CHECK(m.importStateJson(dsp->exportStateJson()));
  CHECK(m.occupiedMacros() == 128 && m.modRoutes().size() == 4);
  CHECK(m.macros()[7].value == 0.25 && m.macros()[127].value == 0.52);
  for (int n : {9,24,25,32,33,64,65,127}) CHECK(m.macros()[n-1].value == n / 128.0);
  CHECK(m.modRoutes()[1].target == "mod.lfo1.rate" && m.modRoutes()[2].target == "mod.env1.attack");
  auto bridge = std::make_unique<Bridge>();
  init(bridge->dsp);
  CHECK(bridge->dsp.importStateJson(full));
  m.setHostBridge(bridge.get());
  m.removeMacroSlot(128, true);
  auto cleared = json::parse(bridge->dsp.exportStateJson());
  CHECK(cleared["macros"][127]["owner"] == "" && cleared["macros"][127]["value"] == 0);
  CHECK(cleared["macros"][126]["owner"] == "profit5");
  m.setHostBridge(nullptr);
  CHECK(m.importStateJson(empty));
  CHECK(dsp->importStateJson(m.exportStateJson()));
  CHECK(m.importStateJson(dsp->exportStateJson()));
  CHECK(m.occupiedMacros() == 0);
}

void nestedPreset() {
  StudioModel m;
  CHECK(m.importStateJson(empty));
  m.setActiveInstrument("profit5");
  CHECK(m.addNextVisibleMacro() == 1);
  m.addModRoute("macro1", "mod.lfo1.rate");
  m.addModRoute("lfo1", "mod.env1.attack");
  m.addModRoute("env1", "profit5.cutoff");
  m.addModRoute("macro1", "fx.global.driveMix");
  m.addModRoute("macro1", "fx.profit5.driveMix");
  CHECK(m.modRoutes().size() == 5);
  auto lfo = m.modLfos()[0];
  lfo.rate = 0.73;
  m.updateModLfo(lfo);
  auto preset = m.serializePresetJson("profit5", "nested");
  CHECK(json::parse(preset)["modRoutes"].size() == 5);
  CHECK(m.loadPresetFromJson("profit5", empty));
  CHECK(m.modRoutes().empty());
  m.setActiveInstrument("vuno106");
  CHECK(m.addNextVisibleMacro() == 1);
  m.addModRoute("macro1", "mod.lfo1.depth");
  m.addModRoute("lfo1", "vuno106.cutoff");
  m.addModRoute("env1", "vuno106.cutoff");
  for (int i = 0; i < 10; ++i) {
    CHECK(m.loadPresetFromJson("profit5", preset));
    CHECK(m.modRoutes().size() == 8);
    CHECK(m.modRoutes()[0].target == "mod.lfo1.depth");
    CHECK(m.modRoutes()[3].source == "macro2" && m.modRoutes()[3].target == "mod.lfo2.rate");
    CHECK(m.modRoutes()[4].source == "lfo2" && m.modRoutes()[4].target == "mod.env2.attack");
    CHECK(m.modRoutes()[5].source == "env2");
    CHECK(m.modRoutes()[6].target == "fx.global.driveMix");
    CHECK(m.modRoutes()[7].target == "fx.profit5.driveMix");
    CHECK(m.modLfos()[1].rate == 0.73);
  }
}

// Time only steady-state audio rendering. JSON import, note-on, warmup
// and cache construction happen outside the measured region.
void benchmark() {
  for (int count : {0, 8, 24, 128}) {
    StudioModel m;
    CHECK(m.importStateJson(empty));
    for (int i = 1; i <= count; ++i) {
      CHECK(m.addNextVisibleMacroForInstrument("vuno106") == i);
      m.setMacroValue(i, 0.4);
      m.addModRoute("macro" + std::to_string(i), "vuno106.cutoff");
    }
    auto dsp = std::make_unique<NativeDspHost>();
    init(*dsp);
    CHECK(dsp->importStateJson(m.exportStateJson()));
    dsp->noteOn(60, 0.8, "vuno106");
    float left[256]{}, right[256]{};
    float* l[] = {left};
    float* r[] = {right};
    auto block = [&] { dsp->processMultiBus(l, r, 1, 256, 48000); };
    for (int i = 0; i < 64; ++i) block();
    double peak = 0;
    for (float sample : left) {
      CHECK(std::isfinite(sample));
      peak = std::max(peak, std::abs(double(sample)));
    }
    CHECK(peak > 0);
    std::array<double, 7> times{};
    for (auto& time : times) {
      auto start = std::chrono::steady_clock::now();
      for (int i = 0; i < 256; ++i) block();
      time = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / 256;
    }
    std::sort(times.begin(), times.end());
    std::cout << count << " macros: " << times[3] << " us/block, peak " << peak << std::endl;
  }
}

void stress() {
  StudioModel m;
  std::mt19937 rng(447);
  for (int i = 0; i < 300; ++i) {
    auto owner = rng() % 2 ? "profit5" : "vuno106";
    switch (rng() % 6) {
      case 0: CHECK(m.loadPresetFromJson(owner, character)); break;
      case 1: m.removeMacroSlot(1 + rng() % 20, true); break;
      case 2: CHECK(m.importStateJson(m.exportStateJson())); break;
      case 3: CHECK(m.loadPresetFromJson(owner, m.serializePresetJson(owner, "A"))); break;
      case 4: CHECK(m.loadPresetFromJson(owner, empty)); break;
      default: CHECK(m.addNextVisibleMacroForInstrument(owner) > 0);
    }
    integrity(m);
  }
  m.resetToFactoryDefaults();
  CHECK(m.occupiedMacros() == 13);
}
}

void testRhythmTools();

void testAcid() {
  using namespace VibeVolt::Dsp;
  for (int flags=0; flags<=448; flags+=64) {
    for (int midi=0; midi<=127; ++midi) {
      int word = transposeAcid(flags, midi-24);
      CHECK(acidMidi(word)==midi && (word & 448)==flags);
      CHECK(transposeAcid(word, 24-midi)==flags);
    }
  }
  {
    StudioModel edits, copy;
    edits.setShLolNotes({-1,0,1,12,24,84,96,108,120,127});
    edits.setShLolStepNote(10,125);
    CHECK(copy.importStateJson(edits.exportStateJson()));
    CHECK(copy.shlolNotes()==edits.shlolNotes());
    CHECK(copy.shlolNotes()[9]==127 && copy.shlolNotes()[10]==125);
  }
  auto render = [](bool enabled, double ms, bool seq) {
    V303Synth synth;
    synth.setParam("midiGlide", ParamVal::fromBool(enabled));
    synth.setParam("glideMs", ParamVal::fromNumber(ms));
    synth.setParam("seqPlaying", ParamVal::fromBool(seq));
    std::vector<float> l(16000), r(l.size());
    if (!seq) synth.noteOn(36,.8);
    synth.process(l.data(),r.data(),512,48000);
    if (!seq) synth.noteOn(48,.8);
    synth.process(l.data()+512,r.data()+512,15488,48000);
    return l;
  };
  CHECK(render(false,300,false) == render(true,0,false));
  CHECK(render(true,300,false) != render(true,60,false));
  CHECK(render(false,0,true) == render(true,300,true));

  for (int sr : {44100, 48000, 96000}) {
    V303Synth a;
    a.setParam("bpm", ParamVal::fromNumber(120));
    a.setParam("resonance", ParamVal::fromNumber(1));
    a.setParam("seqPlaying", ParamVal::fromBool(true));
    a.slots[1].fill(268);
    a.chain.configure(true, 0, {true,true,false,false}, {1,1,0,0});
    std::vector<float> l(2*sr+4), r(l.size());
    a.process(l.data(),r.data(),2*sr+4,sr);
    CHECK(a.chain.activeSlot == 1 && a.currentStep() == 0);
    CHECK(l == r);
    CHECK(std::any_of(l.begin(),l.end(),[](float x){ return std::abs(x) > .01f; }));
    CHECK(std::all_of(l.begin(),l.end(),[](float x){ return std::isfinite(x) && std::abs(x) < 4; }));
    a.allNotesOff();
    CHECK(!a.hasActiveAudio());
    a.noteOn(36,.4);
    a.noteOn(43,1.);
    a.noteOff(43);
    CHECK(a.hasActiveAudio());
    a.noteOff(36);
    CHECK(!a.hasActiveAudio());
  }

  StudioModel m;
  auto bridge = std::make_unique<Bridge>();
  init(bridge->dsp);
  m.setHostBridge(bridge.get());
  static_assert(StudioModel::NUM_CHANNELS == NativeDspHost::NUM_CHANNELS);
  for (const auto& inst : m.instruments()) CHECK(m.channel(inst.id).id == inst.id);
  m.setChannelOutput("v303", false);
  m.setChannelPan("v303", .4);
  StudioModel mixer;
  CHECK(mixer.importStateJson(m.exportStateJson()));
  CHECK(!mixer.channel("v303").outputEnabled);
  CHECK(std::abs(mixer.channel("v303").pan - .4) < 1e-6);
  CHECK(mixer.channel("wc259").outputEnabled);
  m.setChannelOutput("v303", true);
  const auto& basslines = m.presetsFor("v303");
  CHECK(basslines.size() >= 8);
  std::vector<AcidPattern> phrases;
  for (size_t i=0; i<basslines.size(); ++i) {
    CHECK(m.loadPreset("v303",static_cast<int>(i)));
    const auto steps = m.acidSteps();
    CHECK(std::any_of(steps.begin(),steps.end(),[](int v){return !(v&256);}));
    CHECK(std::all_of(steps.begin(),steps.end(),[](int v){return v>=0 && v<512 && (v&63)<=35;}));
    CHECK(std::find(phrases.begin(),phrases.end(),steps)==phrases.end());
    phrases.push_back(steps);
  }
  CHECK(m.loadPreset("v303",1));
  const auto pattern = m.acidSteps();
  CHECK(pattern[3] == 143);
  m.selectSequenceSlot("v303",1);
  CHECK(m.acidSteps()[0] == 268);
  m.setAcidSteps(silverSteps);
  m.setPatternChainEnabled("v303",true);
  CHECK(bridge->dsp.importStateJson(m.exportStateJson()));
  StudioModel restored;
  CHECK(restored.importStateJson(bridge->dsp.exportStateJson()));
  CHECK(restored.acidSteps() == silverSteps);
  CHECK(restored.patternChain("v303").enabled);
  restored.selectSequenceSlot("v303",0);
  CHECK(restored.acidSteps() == pattern);
  m.setInstrumentParam("v303","seqPlaying",ParamVal::fromBool(true));
  float left[512]{},right[512]{};
  float* l[18]{}, *r[18]{};
  l[17]=left; r[17]=right;
  CHECK(bridge->dsp.processMultiBus(l,r,18,512,48000) & (1u<<17));
  CHECK(std::any_of(left,left+512,[](float x){return std::abs(x) > 1e-5f;}));
  CHECK(m.loadPreset("v303",2));
  CHECK(m.getBool("v303","seqPlaying"));
  auto audible = [&] {
    std::fill_n(left,512,0.f);
    std::fill_n(right,512,0.f);
    bridge->dsp.processMultiBus(l,r,18,512,48000);
    return std::any_of(left,left+512,[](float x){return std::abs(x)>1e-5f;});
  };
  for (int i=0;i<55;++i) audible();
  CHECK(bridge->dsp.telemetry()->seqStep[16].load() >= 3);
  CHECK(audible());
  m.stopInstrument("v303");
  m.setActiveInstrument("modelv");
  m.setMidiPin("v303",true);
  m.setInstrumentParam("v303","midiGlide",ParamVal::fromBool(false));
  m.setInstrumentParam("v303","glideMs",ParamVal::fromNumber(165));
  CHECK(restored.importStateJson(m.exportStateJson()));
  CHECK(restored.channel("v303").midiPin);
  CHECK(!restored.getBool("v303","midiGlide",true));
  CHECK(restored.getNum("v303","glideMs")==165);
  bridge->dsp.noteOn(36,.8);
  CHECK(audible());
  bridge->dsp.noteOff(36);
  m.setHostBridge(nullptr);
}

void testCalibrator() {
  using namespace VibeVolt::Dsp;
  for (int sr : {44100, 48000, 96000}) {
    ModelVSynth m;
    m.setParam("cutoff", ParamVal::fromNumber(0));
    m.setParam("masterVol", ParamVal::fromNumber(.65));
    m.setParam("a440On", ParamVal::fromBool(true));
    std::vector<float> l(sr), r(sr);
    m.process(l.data(), r.data(), sr, sr);
    CHECK(l == r);
    // Closed note VCA and minimum cutoff must not attenuate the reference.
    for (int i = sr / 100; i < sr; ++i)
      CHECK(std::abs(l[i] - .23 * std::sin((i+1) * TWO_PI * 440.0 / sr)) < 1e-5);
    m.setParam("a440On", ParamVal::fromBool(false));
    std::fill(l.begin(), l.end(), 0);
    m.process(l.data(), r.data(), sr / 100, sr);
    CHECK(!m.hasActiveAudio());
    CHECK(l[sr/100 - 1] == 0);
  }
  StudioModel m;
  for (int i=0; i<10; ++i) {
    m.randomizeInstrumentSafe("modelv");
    CHECK(!m.getBool("modelv", "a440On"));
  }
  m.setInstrumentParam("modelv", "a440On", ParamVal::fromBool(true));
  m.panicAllNotesOff();
  CHECK(!m.getBool("modelv", "a440On"));
  m.setInstrumentParam("modelv", "a440On", ParamVal::fromBool(true));
  m.stopInstrument("modelv");
  CHECK(!m.getBool("modelv", "a440On"));
}

void testSmartRanges() {
  using namespace VibeVolt::Dsp;
  StudioModel model;
  model.setRndSmart(true);
  model.setInstrumentParam("v303","midiGlide",ParamVal::fromBool(false));
  model.setInstrumentParam("v303","glideMs",ParamVal::fromNumber(212));
  auto steps = model.acidSteps();
  for (const auto& inst : model.instruments()) {
    if (inst.category != "synth") continue;
    const auto& id=inst.id;
    auto read = [&](const char* key) {return model.getNum(id,key,999);};
    for (int i=0; i<32; ++i) {
      model.randomizeInstrumentSafe(id);
      if (id=="modelv") CHECK(read("tune")==0 && model.getBool(id,"osc1On"));
      if (id=="mvs20") CHECK(read("mgPitchAmt")<=.016 && read("masterTune")==0);
      if (id=="xpanda") {
        CHECK(std::abs(read("mod1Amt"))<=.009 && read("vco1Pitch")==0);
        for (int j=2;j<=10;++j)
          CHECK(!model.getStr(id,"mod"+std::to_string(j)+"Dst").ends_with("Pitch"));
      }
      if (id=="xd7") CHECK(read("op1.ratio")==1 && read("op1.level")>=84 && read("lfoPmd")<=9);
      if (id=="v303") CHECK(read("tuning")==0 && read("glideMs")==212 && !model.getBool(id,"midiGlide") && model.acidSteps()==steps);
      if (id=="wc259") CHECK(std::abs(read("f2ToPitch"))<=.009 && read("rndToPitch")<=.016);
      if (id=="shlol") CHECK(read("vcoMod")<=.022 && read("tune")==0);
      if (id=="carp2600") CHECK(read("vco1Coarse")==0 && read("shVcoMod")<=.016);
      if (id=="vuno106") CHECK(read("lfoPitchAmt")<=.039 && model.getBool(id,"sawOn"));
      if (id=="profit5") CHECK(read("oscAFreq")==0 && model.getBool(id,"oscASaw"));
      if (id=="ovxa") CHECK(read("osc1Pitch")==0 && read("lfoOscAmt")<=.039);
      if (id=="strina") CHECK(read("vibDepth")<=.26);
      if (id=="vp8000") CHECK(std::abs(read("pitchEnvDepth"))<=.009 && read("lfo1PitchAmt")<=.039);
    }
  }
  model.setRndSmart(false);
  bool changed=false;
  for (int i=0;i<8;++i) {
    model.randomizeInstrumentSafe("v303");
    changed |= std::abs(model.getNum("v303","tuning"))>1;
  }
  CHECK(changed);
}

void testSyncStep() {
  using namespace VibeVolt::Dsp;
  // Alternate straight and swung followers. Their even edges must stay together.
  for (int step=0; step<16; ++step) {
    for (double frac : {.01,.25,.5,.75,.99}) {
      auto local = StepClock::swung(step,frac,.35);
      auto global = StepClock::straight(local.step,local.frac,.35);
      CHECK(global.step == step && std::abs(global.frac-frac)<1e-10);
    }
  }
  auto bridge=std::make_unique<Bridge>();
  init(bridge->dsp);
  StudioModel m;
  m.setHostBridge(bridge.get());
  float left[256]{},right[256]{};
  float *l[18]{left}, *r[18]{right};
  auto advance=[&](int blocks) {
    while (blocks-->0) bridge->dsp.processMultiBus(l,r,18,256,48000);
  };
  auto step=[&](const char* id) {
    return bridge->dsp.telemetry()->seqStep[telemetryChannelIndex(id)].load();
  };
  const char* ids[]={"v303","shlol","d808","d909","vdsv","leandrum"};
  for (const char* id: ids) {
    m.setInstrumentParam(id,"bpm",ParamVal::fromNumber(std::string(id)=="v303" ? 120 : 97));
    if (std::string(id)!="shlol")
      m.setInstrumentParam(id,std::string(id)=="d808" ? "swing" : "shuffle",ParamVal::fromNumber(0));
    m.setInstrumentParam(id,"seqPlaying",ParamVal::fromBool(true));
    advance(29);
  }
  m.setActiveInstrument("v303");
  CHECK(step("v303")!=step("d909"));
  m.syncAllBpmToActive();
  advance(1);
  CHECK(step("v303")!=step("d909"));
  m.setInstrumentParam("d909","bpm",ParamVal::fromNumber(95));
  m.syncAllBpmToActive(true);
  for (int tick=0;tick<800;++tick) {
    advance(1);
    for (const char* id: ids) {
      CHECK(m.getNum(id,"bpm")==120);
      CHECK(step(id)==step("v303"));
    }
  }
  m.setActiveInstrument("d909");
  m.setInstrumentParam("d909","shuffle",ParamVal::fromNumber(.3));
  m.setInstrumentParam("v303","bpm",ParamVal::fromNumber(80));
  advance(130);
  m.syncAllBpmToActive(true);
  for (int tick=0;tick<450;++tick) {
    advance(1);
    const int grid=step("shlol");
    CHECK(step("v303")==grid && step("d808")==grid);
    CHECK(step("d909")==grid || ((grid&1) && step("d909")==grid-1));
  }
  m.stopInstrument("vdsv");
  m.setInstrumentParam("vdsv","bpm",ParamVal::fromNumber(88));
  m.setActiveInstrument("modelv");
  m.syncAllBpmToActive(true);
  advance(2);
  CHECK(step("vdsv")==-1 && m.getNum("vdsv","bpm")==88);
  m.setHostBridge(nullptr);
}

void testAudioEnv() {
  auto dsp = std::make_unique<NativeDspHost>();
  init(*dsp);
  for (int id : {1,2}) {
    dsp->handleMessageJson(json{{"type","setModEnv"},{"id",id},{"visible",true},{"enabled",true},
      {"attack",0.0},{"trigger","transient"},{"sensitivity",1.0},{"smoothing",id==1 ? 0.0 : 1.0}}.dump());
  }
  CHECK(dsp->importStateJson(dsp->exportStateJson()));
  CHECK(json::parse(dsp->exportStateJson())["modEnvs"][1]["smoothing"] == 1.0);
  dsp->noteOn(36,.9,"v303");
  float left[128]{}, right[128]{};
  float *l[18]{left}, *r[18]{right};
  for (int n=0; n<12; ++n) dsp->processMultiBus(l,r,18,128,48000);
  const auto& out = dsp->telemetry()->modEnvOut;
  CHECK(out[1].load()>0 && out[0].load()>out[1].load());
}

void testRepeatAndPresetTransport() {
  using namespace VibeVolt::Dsp;
  for (const char* id : {"v303","shlol","d808","d909","vdsv","leandrum"}) {
    auto b = std::make_unique<Bridge>();
    init(b->dsp);
    StudioModel m;
    m.setHostBridge(b.get());
    m.setActiveInstrument(id);
    CHECK(m.loadPreset(id,0));
    m.setInstrumentParam(id,"bpm",ParamVal::fromNumber(120));
    m.setInstrumentParam(id,"shuffle",ParamVal::fromNumber(0));
    m.setInstrumentParam(id,"seqPlaying",ParamVal::fromBool(true));
    float left[500]{}, right[500]{};
    float *l[18]{left}, *r[18]{right};
    auto advance = [&](int blocks) {
      for (int i=0; i<blocks; ++i) b->dsp.processMultiBus(l,r,18,500,48000);
      return b->dsp.telemetry()->seqStep[telemetryChannelIndex(id)].load();
    };
    int start = advance(54);
    m.setSequencerRepeat(id,true,2);
    int next = advance(12);
    int loop = advance(12);
    m.setSequencerRepeat(id,false,2);
    int after = advance(12);
    std::cerr << id << " " << start << " " << next << " " << loop << " " << after << std::endl;
    CHECK(start>=0 && next==start+1 && loop==start && after==next);
    CHECK(m.loadPreset(id,1));
    CHECK(m.getBool(id,"seqPlaying"));
    int a = advance(1);
    int c = advance(23);
    CHECK(a>=0 && c>=0 && a!=c);
    m.setHostBridge(nullptr);
  }
}

int testDelayResponse();
int main(int argc, char** argv) {
  if (argc == 2 && std::string(argv[1]) == "--extin") { testExternalInput(); return 0; }
  if (argc == 2 && std::string(argv[1]) == "--delay") return testDelayResponse();
  if (argc == 2 && std::string(argv[1]) == "--calibrator") { testCalibrator(); return 0; }
  if (argc == 2 && std::string(argv[1]) == "--acid") { testAcid(); testRepeatAndPresetTransport(); testAudioEnv(); testSyncStep(); return 0; }
  if (argc == 2 && std::string(argv[1]) == "--rhythm") { testRhythmTools(); return 0; }
  if (argc == 2 && std::string(argv[1]) == "--benchmark") { benchmark(); return 0; }
  testSmartRanges();
  factoryAndLegacy();
  factoryCatalog();
  routing();
  limits();
  nestedPreset();
  stress();
  std::cout << "Macro ownership tests passed\n";
}
