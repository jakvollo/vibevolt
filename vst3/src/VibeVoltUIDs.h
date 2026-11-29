#pragma once

#include "pluginterfaces/base/funknown.h"

namespace VibeVolt {

// Fixed 128-bit VST3 UIDs — DO NOT CHANGE between releases so DAW sessions
// projects always recognize updated VibeVolt.vst3 binaries as the exact same plugin.
static const Steinberg::FUID kProcessorUID(0x56494245, 0x564F4C54, 0x50524F43, 0x30303031);
static const Steinberg::FUID kControllerUID(0x56494245, 0x564F4C54, 0x4354524C, 0x30303031);

inline constexpr const char* kPluginName = "VibeVolt";
inline constexpr const char* kPluginVendor = "VibeVolt Audio";
inline constexpr const char* kPluginVersion = "1.0.0";
inline constexpr const char* kPluginCategory = "Instrument|Synth";

} // namespace VibeVolt
