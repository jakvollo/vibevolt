#include "VibeVoltPlugin.h"
#include "VibeVoltEditor.h"
#include "dsp/NativeDspHost.h"
#include "../generated/vibevolt_assets.h"
#include "../generated/vibevolt_config.h"

#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstparameters.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <sstream>

namespace VibeVolt {

namespace {

constexpr const char kStateMagic[4] = {'V', 'V', 'S', 'T'};

constexpr const char* kBusNames[18] = {
    "Main Mix (1-2)",
    "OUT 1-2 MOO-D",
    "OUT 3-4 HS8000",
    "OUT 5-6 MS-XX",
    "OUT 7-8 Prompt-5",
    "OUT 9-10 VU106",
    "OUT 11-12 V-Xa",
    "OUT 13-14 SH-LOL",
    "OUT 15-16 Yahaha XD7",
    "OUT 17-18 CARP 26",
    "OUT 19-20 8008",
    "OUT 21-22 9009",
    "OUT 23-24 LeanDrum LM-V",
    "OUT 25-26 X-Panda",
    "OUT 27-28 Lemons HEX-V",
    "OUT 29-30 Strina",
    "OUT 31-32 West 259",
    "OUT 33-34 3003",
};

std::string readStreamString(Steinberg::IBStream* stream) {
  if (!stream) return {};
  char magic[4]{};
  Steinberg::int32 readBytes = 0;
  if (stream->read(magic, 4, &readBytes) != Steinberg::kResultOk || readBytes != 4) return {};
  if (std::memcmp(magic, kStateMagic, 4) != 0) return {};

  Steinberg::uint32 len = 0;
  if (stream->read(&len, sizeof(len), &readBytes) != Steinberg::kResultOk || readBytes != sizeof(len)) {
    return {};
  }
  if (len == 0 || len > 16u * 1024u * 1024u) return {};
  std::string out(len, '\0');
  if (stream->read(out.data(), static_cast<Steinberg::int32>(len), &readBytes) != Steinberg::kResultOk ||
      readBytes != static_cast<Steinberg::int32>(len)) {
    return {};
  }
  return out;
}

bool writeStreamString(Steinberg::IBStream* stream, const std::string& payload) {
  if (!stream) return false;
  Steinberg::int32 written = 0;
  if (stream->write(const_cast<char*>(kStateMagic), 4, &written) != Steinberg::kResultOk || written != 4) {
    return false;
  }
  const Steinberg::uint32 len = static_cast<Steinberg::uint32>(payload.size());
  if (stream->write(const_cast<Steinberg::uint32*>(&len), sizeof(len), &written) != Steinberg::kResultOk ||
      written != sizeof(len)) {
    return false;
  }
  if (len > 0) {
    if (stream->write(const_cast<char*>(payload.data()), static_cast<Steinberg::int32>(len), &written) !=
            Steinberg::kResultOk ||
        written != static_cast<Steinberg::int32>(len)) {
      return false;
    }
  }
  return true;
}

void assignUtf16(Steinberg::Vst::String128 dst, const char* utf8) {
  std::string s(utf8 ? utf8 : "");
  size_t i = 0;
  for (; i < 127 && i < s.size(); ++i) {
    dst[i] = static_cast<Steinberg::Vst::TChar>(static_cast<unsigned char>(s[i]));
  }
  dst[i] = 0;
}

} // namespace

// ============================================================================
// VibeVoltProcessor (100% Native C++20 Audio Thread — Zero QuickJS / Zero GC)
// ============================================================================

VibeVoltProcessor::VibeVoltProcessor() {
  setControllerClass(kControllerUID);
}

VibeVoltProcessor::~VibeVoltProcessor() {
  destroyNativeDsp();
}

void VibeVoltProcessor::initNativeDsp() {
  std::lock_guard<std::mutex> lock(dspMutex_);
  if (dsp_) return;

  paths_.ensureDirectories();
  auto host = std::make_unique<Dsp::NativeDspHost>();

  std::string paramMapRaw(reinterpret_cast<const char*>(Assets::PARAM_MAP_JSON_BYTES),
                          Assets::PARAM_MAP_JSON_SIZE);
  host->loadParamMapJson(paramMapRaw);
  host->initDefaultPresets();

  std::string initialJson;
  {
    std::lock_guard<std::mutex> slock(stateMutex_);
    initialJson = cachedStateJson_;
  }
  if (!initialJson.empty()) {
    host->importStateJson(initialJson);
  }
  if (telemetryToken_ != 0) {
    Dsp::TelemetryRegistry::unregisterInstance(telemetryToken_);
    telemetryToken_ = 0;
  }
  if (auto tel = host->telemetry()) {
    telemetryToken_ = Dsp::TelemetryRegistry::registerInstance(tel);
  }
  dsp_ = std::move(host);
}

void VibeVoltProcessor::destroyNativeDsp() {
  std::lock_guard<std::mutex> lock(dspMutex_);
  if (telemetryToken_ != 0) {
    Dsp::TelemetryRegistry::unregisterInstance(telemetryToken_);
    telemetryToken_ = 0;
  }
  dsp_.reset();
}

void VibeVoltProcessor::sendTelemetryLinkToController() {
  if (telemetryToken_ == 0) return;
  if (auto* msg = allocateMessage()) {
    msg->setMessageID("TelemetryLink");
    msg->getAttributes()->setInt("token", static_cast<Steinberg::int64>(telemetryToken_));
    sendMessage(msg);
    msg->release();
  }
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::initialize(Steinberg::FUnknown* context) {
  auto result = AudioEffect::initialize(context);
  if (result != Steinberg::kResultOk) return result;

  Steinberg::Vst::String128 busName{};
  assignUtf16(busName, "EXT IN");
  addAudioInput(busName, Steinberg::Vst::SpeakerArr::kStereo, Steinberg::Vst::kAux, 0);
  assignUtf16(busName, kBusNames[0]);
  addAudioOutput(busName, Steinberg::Vst::SpeakerArr::kStereo, Steinberg::Vst::kMain, 1);

  for (int i = 1; i < Dsp::NativeDspHost::NUM_BUSES; ++i) {
    assignUtf16(busName, kBusNames[i]);
    addAudioOutput(busName, Steinberg::Vst::SpeakerArr::kStereo, Steinberg::Vst::kAux, 0);
  }

  addEventInput(STR16("MIDI In"), 1);
  initNativeDsp();
  return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::terminate() {
  destroyNativeDsp();
  return AudioEffect::terminate();
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::setActive(Steinberg::TBool state) {
  if (!state) {
    std::lock_guard<std::mutex> lock(dspMutex_);
    if (dsp_) {
      dsp_->allNotesOff();
      if (auto tel = dsp_->telemetry()) {
        tel->extRoute.store(Dsp::UiTelemetry::ExtRoute::Off, std::memory_order_relaxed);
        tel->extPeakL.store(0.f, std::memory_order_relaxed);
        tel->extPeakR.store(0.f, std::memory_order_relaxed);
      }
    }
  }
  return AudioEffect::setActive(state);
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::setupProcessing(Steinberg::Vst::ProcessSetup& newSetup) {
  sampleRate_ = newSetup.sampleRate > 0.0 ? newSetup.sampleRate : 48000.0;
  sortedEventsBuf_.reserve(128);
  return AudioEffect::setupProcessing(newSetup);
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::setBusArrangements(
    Steinberg::Vst::SpeakerArrangement* inputs,
    Steinberg::int32 numIns,
    Steinberg::Vst::SpeakerArrangement* outputs,
    Steinberg::int32 numOuts) {
  if (numIns < 0 || numIns > 1 ||
      (numIns == 1 && (!inputs || inputs[0] != Steinberg::Vst::SpeakerArr::kStereo)))
    return Steinberg::kResultFalse;
  if (!outputs || numOuts < 1 || numOuts > Dsp::NativeDspHost::NUM_BUSES) return Steinberg::kResultFalse;
  for (Steinberg::int32 i = 0; i < numOuts; ++i) {
    if (outputs[i] != Steinberg::Vst::SpeakerArr::kStereo) return Steinberg::kResultFalse;
  }
  return Steinberg::kResultTrue;
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::canProcessSampleSize(Steinberg::int32 symbolicSampleSize) {
  return symbolicSampleSize == Steinberg::Vst::kSample32 ? Steinberg::kResultTrue : Steinberg::kResultFalse;
}

std::string VibeVoltProcessor::exportStateFromDsp() {
  std::lock_guard<std::mutex> lock(dspMutex_);
  std::string out;
  {
    std::lock_guard<std::mutex> slock(stateMutex_);
    out = cachedStateJson_;
  }
  if (!dsp_) return out;
  out = dsp_->exportStateJson();
  {
    std::lock_guard<std::mutex> slock(stateMutex_);
    cachedStateJson_ = out;
  }
  return out;
}

void VibeVoltProcessor::importStateIntoDsp(const std::string& json) {
  std::lock_guard<std::mutex> lock(dspMutex_);
  {
    std::lock_guard<std::mutex> slock(stateMutex_);
    cachedStateJson_ = json;
  }
  if (dsp_) {
    dsp_->importStateJson(json);
  }
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::process(Steinberg::Vst::ProcessData& data) {
  std::lock_guard<std::mutex> lock(dspMutex_);
  if (!dsp_) {
    return Steinberg::kResultOk;
  }

  // 0. Forward DAW host transport & tempo ONLY on change, seek/loop, or 0.5s resync
  if (data.processContext) {
    const auto st = data.processContext->state;
    const bool validTempo =
        (st & Steinberg::Vst::ProcessContext::kTempoValid) != 0 &&
        std::isfinite(data.processContext->tempo) &&
        data.processContext->tempo > 1.0;
    const bool hostPlaying = (st & Steinberg::Vst::ProcessContext::kPlaying) != 0;
    const bool validPpq =
        (st & Steinberg::Vst::ProcessContext::kProjectTimeMusicValid) != 0 &&
        std::isfinite(data.processContext->projectTimeMusic);
    const double hostTempo =
        validTempo ? std::clamp(data.processContext->tempo, 40.0, 240.0) : lastHostTempo_;

    bool needTransportSync =
        (hostPlaying != lastHostPlaying_) ||
        (validTempo && (!hasHostTempo_ || std::abs(hostTempo - lastHostTempo_) > 0.01));

    if (!needTransportSync && validTempo && hostPlaying && data.numSamples > 0) {
      transportResyncFrames_ += static_cast<uint32_t>(data.numSamples);
      if (validPpq) {
        const double ppqDelta =
            hasExpectedPpq_ ? std::abs(data.processContext->projectTimeMusic - expectedHostPpq_) : 1.0;
        if (ppqDelta > 0.0025 || transportResyncFrames_ >= 24000) {
          needTransportSync = true;
        }
      } else if (transportResyncFrames_ >= 24000) {
        needTransportSync = true;
      }
    }

    if (needTransportSync) {
      transportResyncFrames_ = 0;
      dsp_->setHostTransport(hostTempo, hostPlaying, validPpq,
                             validPpq ? data.processContext->projectTimeMusic : 0.0, true);
    }

    if (hostPlaying && validPpq && data.numSamples > 0 && sampleRate_ > 0.0) {
      expectedHostPpq_ = data.processContext->projectTimeMusic +
                         (static_cast<double>(data.numSamples) * hostTempo) / (60.0 * sampleRate_);
      hasExpectedPpq_ = true;
    } else if (!hostPlaying) {
      hasExpectedPpq_ = false;
      transportResyncFrames_ = 0;
    }

    if ((validTempo && (!hasHostTempo_ || std::abs(hostTempo - lastHostTempo_) > 0.01)) ||
        (hasHostTempo_ && hostPlaying != lastHostPlaying_)) {
      if (validTempo) {
        lastHostTempo_ = hostTempo;
        hasHostTempo_ = true;
      }
      lastHostPlaying_ = hostPlaying;
      if (auto* msg = allocateMessage()) {
        msg->setMessageID("HostTempoUpdate");
        msg->getAttributes()->setFloat("tempo", lastHostTempo_);
        msg->getAttributes()->setInt("playing", hostPlaying ? 1 : 0);
        msg->getAttributes()->setInt("valid", hasHostTempo_ ? 1 : 0);
        sendMessage(msg);
        msg->release();
      }
    }
  }

  // 1. Drain pending UI-to-DSP JSON messages without blocking UI sender.
  //    If a quick tap sends both noteOn and noteOff within the SAME audio buffer,
  //    defer the matching noteOff until after rendering so the note ALWAYS sounds!
  std::vector<std::string> localMsgs;
  std::vector<std::string> deferredUiNoteOffs;
  {
    std::lock_guard<std::mutex> mlock(msgMutex_);
    if (!pendingUiMessages_.empty()) {
      localMsgs.swap(pendingUiMessages_);
    }
  }
  bool sawUiNoteOn = false;
  for (const auto& m : localMsgs) {
    if (sawUiNoteOn && m.find("\"type\":\"noteOff\"") != std::string::npos) {
      deferredUiNoteOffs.push_back(m);
      continue;
    }
    if (m.find("\"type\":\"noteOn\"") != std::string::npos) {
      sawUiNoteOn = true;
    }
    dsp_->handleMessageJson(m);
  }

  // 2. Apply DAW parameter automation changes (and IMidiMapping Pitch Bend / CC#1 / RPN 00/00 Range)
  if (data.inputParameterChanges) {
    struct RpnOp {
      Steinberg::int32 sampleOffset;
      int priority; // 0 = RPN MSB/LSB select (non-null), 1 = Data Entry MSB, 2 = RPN Null (127)
      Steinberg::Vst::ParamID pid;
      int ccVal;
    };
    std::vector<RpnOp> rpnOps;
    bool hasPitchBendChange = false;
    double pendingPitchBendNorm = 0.0;

    const Steinberg::int32 numParamsChanged = data.inputParameterChanges->getParameterCount();
    for (Steinberg::int32 i = 0; i < numParamsChanged; ++i) {
      if (auto* paramQueue = data.inputParameterChanges->getParameterData(i)) {
        const Steinberg::int32 numPoints = paramQueue->getPointCount();
        const Steinberg::Vst::ParamID pid = paramQueue->getParameterId();
        if (numPoints <= 0) continue;

        if (pid == kInternalRpnMsbParamId || pid == kInternalRpnLsbParamId || pid == kInternalDataEntryMsbParamId) {
          for (Steinberg::int32 p = 0; p < numPoints; ++p) {
            Steinberg::Vst::ParamValue val = 0.0;
            Steinberg::int32 offset = 0;
            if (paramQueue->getPoint(p, offset, val) == Steinberg::kResultTrue) {
              const int ccVal = std::clamp(static_cast<int>(std::llround(val * 127.0)), 0, 127);
              const int prio = (pid == kInternalDataEntryMsbParamId) ? 1 : (ccVal == 127 ? 2 : 0);
              rpnOps.push_back(RpnOp{offset, prio, pid, ccVal});
            }
          }
          continue;
        }

        Steinberg::Vst::ParamValue value = 0.0;
        Steinberg::int32 sampleOffset = 0;
        if (paramQueue->getPoint(numPoints - 1, sampleOffset, value) == Steinberg::kResultTrue) {
          if (pid == kInternalPitchBendParamId) {
            hasPitchBendChange = true;
            pendingPitchBendNorm = value * 2.0 - 1.0;
          } else if (pid == kInternalModWheelParamId) {
            dsp_->modWheel(value);
          } else {
            dsp_->setParamByVstId(pid, value);
          }
        }
      }
    }

    // Apply RPN 00/00 (Pitch Bend Sensitivity) BEFORE pitch bend so range updates take effect on the exact same block
    if (!rpnOps.empty()) {
      std::stable_sort(rpnOps.begin(), rpnOps.end(), [](const RpnOp& a, const RpnOp& b) {
        if (a.sampleOffset != b.sampleOffset) return a.sampleOffset < b.sampleOffset;
        return a.priority < b.priority;
      });
      for (const auto& op : rpnOps) {
        if (op.pid == kInternalRpnMsbParamId) {
          rpnMsb_ = op.ccVal;
        } else if (op.pid == kInternalRpnLsbParamId) {
          rpnLsb_ = op.ccVal;
        } else if (op.pid == kInternalDataEntryMsbParamId && rpnMsb_ == 0 && rpnLsb_ == 0 && op.ccVal >= 1) {
          dsp_->setDawPitchBendRange(static_cast<double>(op.ccVal));
        }
      }
    }
    if (hasPitchBendChange) {
      dsp_->pitchBend(pendingPitchBendNorm);
    }
  }

  // 3. Collect incoming VST3 MIDI / Note events sorted by exact sampleOffset
  sortedEventsBuf_.clear();
  if (data.inputEvents) {
    const Steinberg::int32 eventCount = data.inputEvents->getEventCount();
    if (static_cast<size_t>(eventCount) > sortedEventsBuf_.capacity()) {
      sortedEventsBuf_.reserve(static_cast<size_t>(eventCount));
    }
    Steinberg::Vst::Event ev{};
    for (Steinberg::int32 i = 0; i < eventCount; ++i) {
      if (data.inputEvents->getEvent(i, ev) == Steinberg::kResultOk) {
        sortedEventsBuf_.push_back(ev);
      }
    }
    if (sortedEventsBuf_.size() > 1) {
      std::stable_sort(sortedEventsBuf_.begin(), sortedEventsBuf_.end(),
                       [](const Steinberg::Vst::Event& a, const Steinberg::Vst::Event& b) {
                         return a.sampleOffset < b.sampleOffset;
                       });
    }
  }

  auto dispatchMidiEvent = [this](const Steinberg::Vst::Event& ev) {
    if (ev.type == Steinberg::Vst::Event::kNoteOnEvent) {
      if (ev.noteOn.velocity > 0.0f) {
        dsp_->noteOn(ev.noteOn.pitch, static_cast<double>(ev.noteOn.velocity));
      } else {
        dsp_->noteOff(ev.noteOn.pitch);
      }
    } else if (ev.type == Steinberg::Vst::Event::kNoteOffEvent) {
      dsp_->noteOff(ev.noteOff.pitch);
    } else if (ev.type == Steinberg::Vst::Event::kNoteExpressionValueEvent) {
      if (ev.noteExpressionValue.typeId == Steinberg::Vst::kTuningTypeID) {
        // VST3 NoteExpression kTuningTypeID spans [-120, +120] semitones centered at 0.5
        const double semis = (ev.noteExpressionValue.value - 0.5) * 240.0;
        dsp_->pitchBendSemitones(semis);
      }
    } else if (ev.type == Steinberg::Vst::Event::kLegacyMIDICCOutEvent) {
      const auto cc = ev.midiCCOut.controlNumber;
      if (cc == 1) { // CC#1 Mod Wheel
        dsp_->modWheel(static_cast<double>(ev.midiCCOut.value) / 127.0);
      } else if (cc == 101) { // RPN MSB
        rpnMsb_ = ev.midiCCOut.value;
      } else if (cc == 100) { // RPN LSB
        rpnLsb_ = ev.midiCCOut.value;
      } else if (cc == 6 && rpnMsb_ == 0 && rpnLsb_ == 0) { // RPN 0: Pitch Bend Sensitivity (semitones)
        if (ev.midiCCOut.value >= 1) {
          dsp_->setDawPitchBendRange(static_cast<double>(ev.midiCCOut.value));
        }
      } else if (cc == 128) { // Pitch bend legacy
        const int pb14 = (ev.midiCCOut.value2 << 7) | ev.midiCCOut.value;
        dsp_->pitchBend(static_cast<double>(pb14 - 8192) / 8192.0);
      }
    }
  };

  // 4. Render native C++20 DSP with SAMPLE-ACCURATE MIDI sub-block slicing!
  //    Ensures fast staccato notes, rapid retriggers, and drum rolls NEVER cancel within a buffer.
  if (data.numSamples > 0) {
    constexpr int kMaxBuses = Dsp::NativeDspHost::NUM_BUSES;
    const int outBusCount = std::min<int>(data.numOutputs, kMaxBuses);
    std::array<float*, kMaxBuses> busL{};
    std::array<float*, kMaxBuses> busR{};
    for (int b = 0; b < outBusCount; ++b) {
      auto& bus = data.outputs[b];
      if (!bus.channelBuffers32 || bus.numChannels == 0) continue;
      // Bus 0 (Main Mix) is always active; Aux stem buses (1..17) only output when explicitly activated by the DAW host.
      // Prevents hosts that sum all non-silent buses onto the default mixer insert from leaking dry stems past Master FX / Master Fader.
      if (b > 0) {
        auto* vstBus = getAudioOutput(b);
        if (!vstBus || !vstBus->isActive()) {
          // The final busMask pass clears inactive outputs after all input
          // slices have been consumed, including aliased host buffers.
          continue;
        }
      }
      busL[static_cast<size_t>(b)] = bus.channelBuffers32[0];
      busR[static_cast<size_t>(b)] = bus.numChannels >= 2 ? bus.channelBuffers32[1] : bus.channelBuffers32[0];
    }

    uint32_t busMask = 0u;
    int cursor = 0;
    const int totalSamples = data.numSamples;
    std::array<float*, kMaxBuses> sliceL{};
    std::array<float*, kMaxBuses> sliceR{};

    Dsp::NativeDspHost::ExternalInput ext{};
    auto* sidechain = getAudioInput(0);
    if (sidechain && sidechain->isActive() && data.numInputs > 0 && data.inputs) {
      const auto& input = data.inputs[0];
      if (input.numChannels == 2 && input.channelBuffers32) {
        ext.busActive = true;
        if (!(input.silenceFlags & 1u)) ext.left = input.channelBuffers32[0];
        if (!(input.silenceFlags & 2u)) ext.right = input.channelBuffers32[1];
      }
    }
    auto renderSlice = [&](int from, int to) {
      const int len = to - from;
      if (len <= 0) return;
      for (int b = 0; b < outBusCount; ++b) {
        sliceL[static_cast<size_t>(b)] = busL[static_cast<size_t>(b)] ? (busL[static_cast<size_t>(b)] + from) : nullptr;
        sliceR[static_cast<size_t>(b)] = busR[static_cast<size_t>(b)] ? (busR[static_cast<size_t>(b)] + from) : nullptr;
      }
      busMask |= dsp_->processMultiBus(sliceL.data(), sliceR.data(), outBusCount, len, sampleRate_, ext.slice(from));
    };

    for (const auto& ev : sortedEventsBuf_) {
      const int offset = std::clamp(static_cast<int>(ev.sampleOffset), cursor, totalSamples);
      if (offset > cursor) {
        renderSlice(cursor, offset);
        cursor = offset;
      }
      dispatchMidiEvent(ev);
    }
    if (cursor < totalSamples) {
      renderSlice(cursor, totalSamples);
    }

    for (int b = 0; b < outBusCount; ++b) {
      auto& bus = data.outputs[b];
      if (!bus.channelBuffers32 || bus.numChannels == 0) continue;
      const int chCount = std::min<int>(bus.numChannels, 2);
      if ((busMask & (1u << b)) == 0u) {
        bus.silenceFlags = (chCount >= 2 ? 3ULL : 1ULL);
        for (int ch = 0; ch < chCount; ++ch) {
          if (bus.channelBuffers32[ch]) {
            std::memset(bus.channelBuffers32[ch], 0, static_cast<size_t>(data.numSamples) * sizeof(float));
          }
        }
      } else {
        bus.silenceFlags = 0;
      }
    }
  } else {
    for (const auto& ev : sortedEventsBuf_) {
      dispatchMidiEvent(ev);
    }
  }

  for (const auto& m : deferredUiNoteOffs) {
    dsp_->handleMessageJson(m);
  }

  return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::getState(Steinberg::IBStream* state) {
  const std::string json = exportStateFromDsp();
  return writeStreamString(state, json) ? Steinberg::kResultOk : Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::setState(Steinberg::IBStream* state) {
  const std::string json = readStreamString(state);
  if (json.empty()) return Steinberg::kResultFalse;
  importStateIntoDsp(json);
  return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API VibeVoltProcessor::notify(Steinberg::Vst::IMessage* message) {
  if (!message) return Steinberg::kInvalidArgument;
  // Apply UI modulation edits on the message thread, including when playback
  // is stopped. Keep JSON parsing and route cache rebuilds out of process().
  if (Steinberg::FIDStringsEqual(message->getMessageID(), "UiModulation")) {
    const void* ptr = nullptr;
    Steinberg::uint32 size = 0;
    if (message->getAttributes()->getBinary("json", ptr, size) != Steinberg::kResultOk || !ptr || !size)
      return Steinberg::kResultFalse;
    const std::string payload(static_cast<const char*>(ptr), size);
    std::lock_guard<std::mutex> lock(dspMutex_);
    if (!dsp_) return Steinberg::kResultFalse;
    dsp_->handleMessageJson(payload);
    return Steinberg::kResultOk;
  }
  if (Steinberg::FIDStringsEqual(message->getMessageID(), "UiDspMessage")) {
    const void* ptr = nullptr;
    Steinberg::uint32 size = 0;
    if (message->getAttributes()->getBinary("json", ptr, size) == Steinberg::kResultOk && ptr && size > 0) {
      std::lock_guard<std::mutex> lock(msgMutex_);
      pendingUiMessages_.emplace_back(static_cast<const char*>(ptr), size);
    }
    return Steinberg::kResultOk;
  }
  if (Steinberg::FIDStringsEqual(message->getMessageID(), "UiStateSync")) {
    const void* ptr = nullptr;
    Steinberg::uint32 size = 0;
    if (message->getAttributes()->getBinary("json", ptr, size) == Steinberg::kResultOk && ptr && size > 0) {
      std::lock_guard<std::mutex> lock(stateMutex_);
      cachedStateJson_.assign(static_cast<const char*>(ptr), size);
    }
    return Steinberg::kResultOk;
  }
  if (Steinberg::FIDStringsEqual(message->getMessageID(), "UiRequestTelemetry")) {
    sendTelemetryLinkToController();
    return Steinberg::kResultOk;
  }
  return AudioEffect::notify(message);
}

// ============================================================================
// VibeVoltController (Self-Contained Embedded Param Map + Native Blend2D UI)
// ============================================================================

VibeVoltController::VibeVoltController() = default;

Steinberg::tresult PLUGIN_API VibeVoltController::initialize(Steinberg::FUnknown* context) {
  auto result = EditController::initialize(context);
  if (result != Steinberg::kResultOk) return result;

  presetManager_.ensureDirectories();

  const std::string raw(reinterpret_cast<const char*>(Assets::PARAM_MAP_JSON_BYTES),
                        Assets::PARAM_MAP_JSON_SIZE);
  if (!raw.empty()) {
    try {
      auto doc = nlohmann::json::parse(raw);
      if (doc.contains("params") && doc["params"].is_array()) {
        for (const auto& item : doc["params"]) {
          const Steinberg::Vst::ParamID tag = item.at("vstId").get<Steinberg::Vst::ParamID>();
          const std::string canonicalId = item.value("canonicalId", "");
          if (canonicalId == "studio.modWheel") {
            modWheelParamId_ = tag;
          }
          const std::string label = item.value("label", "Param");
          const std::string kind = item.value("kind", "float");
          const double defNorm = item.value("defaultNormalized", 0.0);

          Steinberg::Vst::String128 title{};
          assignUtf16(title, label.c_str());

          if (kind == "enum" && item.contains("options") && item["options"].is_array()) {
            auto* slp = new Steinberg::Vst::StringListParameter(
                title, tag, nullptr, Steinberg::Vst::ParameterInfo::kCanAutomate | Steinberg::Vst::ParameterInfo::kIsList);
            for (const auto& opt : item["options"]) {
              Steinberg::Vst::String128 optStr{};
              assignUtf16(optStr, opt.get<std::string>().c_str());
              slp->appendString(optStr);
            }
            slp->setNormalized(defNorm);
            parameters.addParameter(slp);
          } else {
            const Steinberg::int32 stepCount =
                kind == "bool" ? 1 : (kind == "int" ? std::max(1, item.value("max", 1) - item.value("min", 0)) : 0);
            auto* param = new Steinberg::Vst::Parameter(
                title, tag, nullptr, defNorm, stepCount, Steinberg::Vst::ParameterInfo::kCanAutomate);
            parameters.addParameter(param);
          }
        }
      }
    } catch (...) {
    }
  }

  // Register hidden non-automatable parameters for VST3 IMidiMapping (Pitch Bend, fallback CC#1 Mod Wheel & RPN 00/00 Range)
  {
    Steinberg::Vst::String128 pbTitle{};
    assignUtf16(pbTitle, "MIDI Pitch Bend");
    parameters.addParameter(new Steinberg::Vst::Parameter(
        pbTitle, kInternalPitchBendParamId, nullptr, 0.5, 0, Steinberg::Vst::ParameterInfo::kNoFlags));

    Steinberg::Vst::String128 mwTitle{};
    assignUtf16(mwTitle, "MIDI Mod Wheel");
    parameters.addParameter(new Steinberg::Vst::Parameter(
        mwTitle, kInternalModWheelParamId, nullptr, 0.0, 0, Steinberg::Vst::ParameterInfo::kNoFlags));

    Steinberg::Vst::String128 rpnMsbTitle{};
    assignUtf16(rpnMsbTitle, "MIDI RPN MSB");
    parameters.addParameter(new Steinberg::Vst::Parameter(
        rpnMsbTitle, kInternalRpnMsbParamId, nullptr, 1.0, 127, Steinberg::Vst::ParameterInfo::kNoFlags));

    Steinberg::Vst::String128 rpnLsbTitle{};
    assignUtf16(rpnLsbTitle, "MIDI RPN LSB");
    parameters.addParameter(new Steinberg::Vst::Parameter(
        rpnLsbTitle, kInternalRpnLsbParamId, nullptr, 1.0, 127, Steinberg::Vst::ParameterInfo::kNoFlags));

    Steinberg::Vst::String128 dataEntryTitle{};
    assignUtf16(dataEntryTitle, "MIDI Data Entry MSB");
    parameters.addParameter(new Steinberg::Vst::Parameter(
        dataEntryTitle, kInternalDataEntryMsbParamId, nullptr, 2.0 / 127.0, 127, Steinberg::Vst::ParameterInfo::kNoFlags));
  }

  return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API VibeVoltController::getMidiControllerAssignment(
    Steinberg::int32 busIndex,
    Steinberg::int16 /*channel*/,
    Steinberg::Vst::CtrlNumber midiControllerNumber,
    Steinberg::Vst::ParamID& id) {
  if (busIndex != 0) return Steinberg::kResultFalse;
  if (midiControllerNumber == Steinberg::Vst::kPitchBend) {
    id = kInternalPitchBendParamId;
    return Steinberg::kResultTrue;
  }
  if (midiControllerNumber == Steinberg::Vst::kCtrlModWheel) {
    id = modWheelParamId_;
    return Steinberg::kResultTrue;
  }
  if (midiControllerNumber == 101) { // MIDI CC#101 RPN MSB
    id = kInternalRpnMsbParamId;
    return Steinberg::kResultTrue;
  }
  if (midiControllerNumber == 100) { // MIDI CC#100 RPN LSB
    id = kInternalRpnLsbParamId;
    return Steinberg::kResultTrue;
  }
  if (midiControllerNumber == 6) { // MIDI CC#6 Data Entry MSB (Pitch Bend Range semitones)
    id = kInternalDataEntryMsbParamId;
    return Steinberg::kResultTrue;
  }
  return Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API VibeVoltController::terminate() {
  if (activeEditor_) {
    activeEditor_->detachController();
    activeEditor_ = nullptr;
  }
  telemetry_.reset();
  return EditController::terminate();
}

Steinberg::tresult PLUGIN_API VibeVoltController::setComponentState(Steinberg::IBStream* state) {
  const std::string json = readStreamString(state);
  if (!json.empty()) {
    cachedStateJson_ = json;
    if (activeEditor_) {
      activeEditor_->pushStudioStateToUi(json);
    }
  }
  requestTelemetryFromProcessor();
  return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API VibeVoltController::setParamNormalized(
    Steinberg::Vst::ParamID tag,
    Steinberg::Vst::ParamValue value) {
  auto res = EditController::setParamNormalized(tag, value);
  if (activeEditor_ && !editingFromUi_ &&
      tag != kInternalPitchBendParamId && tag != kInternalModWheelParamId &&
      tag != kInternalRpnMsbParamId && tag != kInternalRpnLsbParamId &&
      tag != kInternalDataEntryMsbParamId) {
    activeEditor_->pushHostParamToUi(tag, value);
  }
  return res;
}

Steinberg::tresult PLUGIN_API VibeVoltController::notify(Steinberg::Vst::IMessage* message) {
  if (message && Steinberg::FIDStringsEqual(message->getMessageID(), "HostTempoUpdate")) {
    double tempo = 120.0;
    Steinberg::int64 playing = 0;
    Steinberg::int64 valid = 0;
    if (auto* attrs = message->getAttributes()) {
      attrs->getFloat("tempo", tempo);
      attrs->getInt("playing", playing);
      attrs->getInt("valid", valid);
    }
    hostTempo_ = std::clamp(tempo, 40.0, 240.0);
    hostPlaying_ = (playing != 0);
    hasHostTempo_ = (valid != 0);
    if (activeEditor_) {
      activeEditor_->pushHostTempoToUi(hostTempo_, hostPlaying_, hasHostTempo_);
    }
    return Steinberg::kResultOk;
  }
  if (message && Steinberg::FIDStringsEqual(message->getMessageID(), "TelemetryLink")) {
    Steinberg::int64 token = 0;
    if (auto* attrs = message->getAttributes(); attrs && attrs->getInt("token", token) == Steinberg::kResultOk) {
      telemetry_ = Dsp::TelemetryRegistry::lookup(static_cast<uint64_t>(token));
    }
    return Steinberg::kResultOk;
  }
  return EditController::notify(message);
}

void VibeVoltController::requestTelemetryFromProcessor() {
  if (telemetry_) return;
  if (auto* msg = allocateMessage()) {
    msg->setMessageID("UiRequestTelemetry");
    sendMessage(msg);
    msg->release();
  }
}

Steinberg::IPlugView* PLUGIN_API VibeVoltController::createView(Steinberg::FIDString name) {
  if (Steinberg::FIDStringsEqual(name, Steinberg::Vst::ViewType::kEditor)) {
    requestTelemetryFromProcessor();
    activeEditor_ = new VibeVoltEditor(this, &presetManager_);
    return activeEditor_;
  }
  return nullptr;
}

void PLUGIN_API VibeVoltController::editorDestroyed(Steinberg::Vst::EditorView* editor) {
  if (editor == activeEditor_) {
    activeEditor_ = nullptr;
  }
  EditController::editorDestroyed(editor);
}

void VibeVoltController::forwardDspMessage(const std::string& msgJson, bool modulation) {
  if (auto* msg = allocateMessage()) {
    msg->setMessageID(modulation ? "UiModulation" : "UiDspMessage");
    msg->getAttributes()->setBinary("json", msgJson.data(), static_cast<Steinberg::uint32>(msgJson.size()));
    sendMessage(msg);
    msg->release();
  }
}

void VibeVoltController::forwardUiParamEdit(Steinberg::Vst::ParamID vstId, double normalizedValue) {
  editingFromUi_ = true;
  beginEdit(vstId);
  setParamNormalized(vstId, normalizedValue);
  performEdit(vstId, normalizedValue);
  endEdit(vstId);
  editingFromUi_ = false;
}

void VibeVoltController::updateCachedStateFromUi(const std::string& stateJson) {
  cachedStateJson_ = stateJson;
  if (auto* msg = allocateMessage()) {
    msg->setMessageID("UiStateSync");
    msg->getAttributes()->setBinary("json", stateJson.data(), static_cast<Steinberg::uint32>(stateJson.size()));
    sendMessage(msg);
    msg->release();
  }
}

} // namespace VibeVolt

// ============================================================================
// VST3 Plugin Factory Registration
// ============================================================================

using namespace Steinberg;

BEGIN_FACTORY_DEF(VibeVolt::kPluginVendor,
                  "https://github.com/vibevolt/vibevolt",
                  "mailto:support@vibevolt.audio")

DEF_CLASS2(INLINE_UID_FROM_FUID(VibeVolt::kProcessorUID),
           PClassInfo::kManyInstances,
           kVstAudioEffectClass,
           VibeVolt::kPluginName,
           Steinberg::Vst::kDistributable,
           VibeVolt::kPluginCategory,
           VibeVolt::kPluginVersion,
           kVstVersionString,
           VibeVolt::VibeVoltProcessor::createInstance)

DEF_CLASS2(INLINE_UID_FROM_FUID(VibeVolt::kControllerUID),
           PClassInfo::kManyInstances,
           kVstComponentControllerClass,
           "VibeVolt Controller",
           0,
           "",
           VibeVolt::kPluginVersion,
           kVstVersionString,
           VibeVolt::VibeVoltController::createInstance)

END_FACTORY
