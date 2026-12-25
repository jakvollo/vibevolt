#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string_view>
#include <unordered_map>

namespace VibeVolt::Dsp {

// Canonical channel index order matching NativeDspHost::kChannelOrder and VST3 multi-out buses (Bus 1..17).
inline int telemetryChannelIndex(std::string_view id) noexcept {
  static constexpr std::array<std::string_view, 17> kOrder = {
      "modelv", "vp8000", "mvs20",  "profit5", "vuno106",  "ovxa",   "shlol",
      "xd7",    "carp2600", "d808", "d909",    "leandrum", "xpanda", "vdsv",
      "strina", "wc259", "v303",
  };
  for (size_t i = 0; i < kOrder.size(); ++i) {
    if (kOrder[i] == id) return static_cast<int>(i);
  }
  return -1;
}

// Lock-free audio-to-UI telemetry snapshot (zero heap allocations, zero mutexes on audio thread)
struct UiTelemetry {
  static constexpr int NUM_CHANNELS = 17;
  static constexpr uint32_t SCOPE_SIZE = 256; // must remain power of 2

  std::array<std::atomic<float>, NUM_CHANNELS> peakL{};
  std::array<std::atomic<float>, NUM_CHANNELS> peakR{};
  std::array<std::atomic<int32_t>, NUM_CHANNELS> seqStep{};
  std::array<std::atomic<int32_t>, NUM_CHANNELS> patternSlot{};
  std::array<std::atomic<uint8_t>, NUM_CHANNELS> chActive{};
  std::array<std::atomic<uint8_t>, NUM_CHANNELS> chDspEnabled{};
  std::array<std::atomic<uint8_t>, NUM_CHANNELS> chSeqPlaying{};

  std::atomic<unsigned> bridgeSlot{0};
  std::atomic<bool> bridgeReturn{false};
  std::atomic<bool> bridgePaired{false};
  std::atomic<unsigned> bridgeLoop{0}; // bit 0 LOOP SEND, bit 1 LOOP RET
  enum class ExtRoute : uint8_t { Off, Master, SoloMuted };
  std::atomic<ExtRoute> extRoute{ExtRoute::Off};
  std::atomic<float> extPeakL{0.f}, extPeakR{0.f};

  std::atomic<float> masterPeakL{0.0f};
  std::atomic<float> masterPeakR{0.0f};
  std::atomic<uint64_t> heldNotesLo{0}; // MIDI notes 0..63
  std::atomic<uint64_t> heldNotesHi{0}; // MIDI notes 64..127
  std::atomic<int32_t> lastMidiNote{-1};
  std::atomic<uint32_t> lastMidiSeq{0};
  std::atomic<float> lastMidiVelocity{0.0f}; // raw 0..1 velocity of the most recent MIDI note (for the MOD VELOCITY curve dot)
  std::atomic<float> modWheel{0.0f};         // live 0..1 ModWheel (CC#1 / DAW automation) for UI mirror
  std::atomic<uint32_t> modWheelSeq{0};

  static constexpr int MAX_MOD_LFOS = 16;
  static constexpr int MAX_MOD_ENVS = 16;
  std::array<std::atomic<float>, MAX_MOD_LFOS> modLfoOut{};
  std::array<std::atomic<float>, MAX_MOD_ENVS> modEnvOut{};

  std::array<std::atomic<float>, SCOPE_SIZE> scopeRing{};
  std::atomic<uint32_t> scopeWritePos{0};

  UiTelemetry() {
    for (int i = 0; i < NUM_CHANNELS; ++i) {
      peakL[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
      peakR[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
      seqStep[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
      patternSlot[static_cast<size_t>(i)].store(-1, std::memory_order_relaxed);
      chActive[static_cast<size_t>(i)].store(0, std::memory_order_relaxed);
      chDspEnabled[static_cast<size_t>(i)].store(1, std::memory_order_relaxed);
      chSeqPlaying[static_cast<size_t>(i)].store(0, std::memory_order_relaxed);
    }
    for (int i = 0; i < MAX_MOD_LFOS; ++i) {
      modLfoOut[static_cast<size_t>(i)].store(0.5f, std::memory_order_relaxed);
    }
    for (int i = 0; i < MAX_MOD_ENVS; ++i) {
      modEnvOut[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
    }
    for (uint32_t i = 0; i < SCOPE_SIZE; ++i) {
      scopeRing[i].store(0.0f, std::memory_order_relaxed);
    }
  }
};

// Safe in-process registry linking Processor <-> Controller via numeric token in VST3 IMessage.
// Returns nullptr cleanly if Processor and Controller ever run out-of-process.
class TelemetryRegistry {
public:
  static uint64_t registerInstance(const std::shared_ptr<UiTelemetry>& tel) {
    std::lock_guard<std::mutex> lock(mutex());
    const uint64_t id = ++nextId();
    table()[id] = tel;
    return id;
  }

  static void unregisterInstance(uint64_t id) {
    if (id == 0) return;
    std::lock_guard<std::mutex> lock(mutex());
    table().erase(id);
  }

  static std::shared_ptr<UiTelemetry> lookup(uint64_t id) {
    if (id == 0) return {};
    std::lock_guard<std::mutex> lock(mutex());
    auto it = table().find(id);
    if (it == table().end()) return {};
    return it->second.lock();
  }

private:
  static std::mutex& mutex() {
    static std::mutex m;
    return m;
  }
  static uint64_t& nextId() {
    static uint64_t n = 0;
    return n;
  }
  static std::unordered_map<uint64_t, std::weak_ptr<UiTelemetry>>& table() {
    static std::unordered_map<uint64_t, std::weak_ptr<UiTelemetry>> t;
    return t;
  }
};

} // namespace VibeVolt::Dsp
