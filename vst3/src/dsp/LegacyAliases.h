#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace VibeVolt::Aliases {

constexpr uint32_t fnv1a32(std::string_view s) noexcept {
  uint32_t h = 0x811c9dc5u;
  for (unsigned char c : s) {
    h ^= c;
    h *= 0x01000193u;
  }
  return h;
}

// Transparently maps legacy v26-v32 instrument identifiers to v33+ IDs via FNV-1a hashes.
inline std::string normalizeInstrumentId(std::string_view id) {
  switch (fnv1a32(id)) {
    case 0xd415d67cu: return "modelv";
    case 0x9e8dba4fu: return "vp8000";
    case 0x2a852dcbu: return "mvs20";
    case 0xca57dfbcu: return "profit5";
    case 0x0b01c110u: return "vuno106";
    case 0xa0dcd19fu: return "ovxa";
    case 0x5c17e1b2u: return "shlol";
    case 0x163e2792u: return "xd7";
    case 0x420f5c46u: return "carp2600";
    case 0xe86c4021u: return "xpanda";
    case 0x8f4273e1u: return "d808";
    case 0xa1fa10d9u: return "d909";
    case 0x37dbd9a6u: return "leandrum";
    case 0xf7e02f1fu: return "vdsv";
    default: return std::string(id);
  }
}

// Maps legacy parameter/state keys to v33+ keys.
inline std::string normalizeParamKey(std::string_view key) {
  switch (fnv1a32(key)) {
    case 0xbaa98a0eu: return "svfMorph";
    case 0x5f0cf2bau: return "svfBandpass";
    case 0x6a819399u: return "mvs20Cables";
    case 0x6d350737u: return "shlolNotes";
    default: return std::string(key);
  }
}

// Maps legacy FX circuit, revision, and oscillator enum values to v33+ values.
inline std::string normalizeEnumValue(std::string_view val) {
  switch (fnv1a32(val)) {
    case 0xb9851ccau: return "tape_1073";
    case 0x8bda6b12u: return "tar_dist";
    case 0xa9e856d6u: return "ivanez_808";
    case 0x4d9befe4u: return "big_muv";
    case 0xa37fa387u: return "gross_dsv";
    case 0x82452c42u: return "alone_ventaur";
    case 0x9ef57bc4u: return "vuzz_face";
    case 0x815ac2f8u: return "gross_hmv";
    case 0xddc61a6bu: return "vpc60_12";
    case 0x0e03c1b0u: return "dimension_v";
    case 0x087bb954u: return "vutron_2phase";
    case 0x6761a246u: return "small_stone_vaser";
    case 0x6f996ccfu: return "space_vibe_201";
    case 0x6ea440f2u: return "memory_van_vvd";
    case 0xee950ec2u: return "p3_evoplex";
    case 0x1bcb6e1fu: return "duck_2290";
    case 0xfef3aa2eu: return "oil_container";
    case 0x32b86ae4u: return "hall_224";
    case 0x41303e17u: return "plate_140";
    case 0xc6a82fe9u: return "spring_tank_3";
    case 0x6fa49a3au: return "vrs_room";
    case 0x00d81af7u: return "shimmer_verb";
    case 0x2b360d7fu: return "console_4000v";
    case 0x11a33e0du: return "vqp1a_tube";
    case 0x146de2f2u: return "eq_550v";
    case 0x75aa9d03u: return "vbus_vca";
    case 0x7d115182u: return "lava_opto";
    case 0xc7857583u: return "v176_fet";
    case 0x06afe196u: return "vp8000_1997";
    case 0x77b0fddfu: return "vp8080_1998";
    case 0x1fe2273bu: return "rev1_v35";
    case 0x0b01c110u: return "vuno106";
    case 0x190b5bb9u: return "vuno60";
    case 0xae540503u: return "ovxa_12";
    case 0xb25649e6u: return "ovxa_24";
    case 0xb1efca2au: return "svf_12";
    case 0xfa9b4b7cu: return "xpanda_1984";
    case 0x1b1e6db4u: return "vatrix12_mod";
    case 0xa4e0d3ecu: return "lmv_35khz";
    case 0x0fa9e1bbu: return "lmv1_28khz";
    case 0xe58c18eeu: return "vdsv_1981";
    case 0x1d12c4c7u: return "vds7_mod";
    case 0x132bc461u: return "hypersaw";
    default: return std::string(val);
  }
}

// Normalizes canonical parameter IDs (e.g. "<inst>.<key>", "fx.<inst>.<key>", "mixer.<inst>.<key>").
inline std::string normalizeCanonicalId(std::string_view cid) {
  const size_t dot1 = cid.find('.');
  if (dot1 == std::string_view::npos) return std::string(cid);
  const std::string_view p1 = cid.substr(0, dot1);
  if (p1 == "fx" || p1 == "mixer") {
    const size_t dot2 = cid.find('.', dot1 + 1);
    if (dot2 == std::string_view::npos) return std::string(cid);
    const std::string_view scope = cid.substr(dot1 + 1, dot2 - dot1 - 1);
    const std::string_view key = cid.substr(dot2 + 1);
    const std::string normScope = (scope == "global") ? "global" : normalizeInstrumentId(scope);
    return std::string(p1) + "." + normScope + "." + normalizeParamKey(key);
  }
  if (p1 == "studio") {
    return std::string(cid);
  }
  const std::string normInst = normalizeInstrumentId(p1);
  const std::string_view rest = cid.substr(dot1 + 1);
  const size_t dot2 = rest.find('.');
  if (dot2 == std::string_view::npos) {
    return normInst + "." + normalizeParamKey(rest);
  }
  return normInst + "." + std::string(rest);
}

// Normalizes a parameter map JSON object in-place (keys & enum string values).
template <typename Json>
inline Json normalizeParamsJson(const Json& obj) {
  if (!obj.is_object()) return obj;
  Json out = Json::object();
  for (auto it = obj.begin(); it != obj.end(); ++it) {
    const std::string nk = normalizeParamKey(it.key());
    if (it.value().is_string()) {
      out[nk] = normalizeEnumValue(it.value().template get<std::string>());
    } else {
      out[nk] = it.value();
    }
  }
  return out;
}

// Transparently upgrades legacy v26-v32 studio state JSON objects to v33+ IDs.
template <typename Json>
inline void normalizeStudioStateJson(Json& st) {
  if (!st.is_object()) return;
  if (st.contains("activeId") && st["activeId"].is_string()) {
    st["activeId"] = normalizeInstrumentId(st["activeId"].template get<std::string>());
  }
  if (st.contains("instruments") && st["instruments"].is_object()) {
    Json out = Json::object();
    for (auto it = st["instruments"].begin(); it != st["instruments"].end(); ++it) {
      out[normalizeInstrumentId(it.key())] = normalizeParamsJson(it.value());
    }
    st["instruments"] = std::move(out);
  }
  if (st.contains("globalFx") && st["globalFx"].is_object()) {
    st["globalFx"] = normalizeParamsJson(st["globalFx"]);
  }
  if (st.contains("channelFx") && st["channelFx"].is_object()) {
    Json out = Json::object();
    for (auto it = st["channelFx"].begin(); it != st["channelFx"].end(); ++it) {
      out[normalizeInstrumentId(it.key())] = normalizeParamsJson(it.value());
    }
    st["channelFx"] = std::move(out);
  }
  if (st.contains("channels") && st["channels"].is_object()) {
    Json out = Json::object();
    for (auto it = st["channels"].begin(); it != st["channels"].end(); ++it) {
      out[normalizeInstrumentId(it.key())] = it.value();
    }
    st["channels"] = std::move(out);
  }
  if (st.contains("drumPatterns") && st["drumPatterns"].is_object()) {
    Json out = Json::object();
    for (auto it = st["drumPatterns"].begin(); it != st["drumPatterns"].end(); ++it) {
      out[normalizeInstrumentId(it.key())] = it.value();
    }
    st["drumPatterns"] = std::move(out);
  }
  if (st.contains("drumAccents") && st["drumAccents"].is_object()) {
    Json out = Json::object();
    for (auto it = st["drumAccents"].begin(); it != st["drumAccents"].end(); ++it) {
      out[normalizeInstrumentId(it.key())] = it.value();
    }
    st["drumAccents"] = std::move(out);
  }
  if (st.contains("modRoutes") && st["modRoutes"].is_array()) {
    for (auto& rt : st["modRoutes"]) {
      if (rt.is_object() && rt.contains("target") && rt["target"].is_string()) {
        rt["target"] = normalizeCanonicalId(rt["target"].template get<std::string>());
      }
    }
  }
  // Migrate legacy top-level array keys (mvs20Cables, shlolNotes)
  std::string legacyCablesKey;
  std::string legacyNotesKey;
  for (auto it = st.begin(); it != st.end(); ++it) {
    const std::string nk = normalizeParamKey(it.key());
    if (nk == "mvs20Cables" && it.key() != "mvs20Cables") legacyCablesKey = it.key();
    if (nk == "shlolNotes" && it.key() != "shlolNotes") legacyNotesKey = it.key();
  }
  if (!legacyCablesKey.empty() && !st.contains("mvs20Cables")) {
    st["mvs20Cables"] = st[legacyCablesKey];
  }
  if (!legacyNotesKey.empty() && !st.contains("shlolNotes")) {
    st["shlolNotes"] = st[legacyNotesKey];
  }
}

// Transparently upgrades legacy v26-v32 .vgpreset JSON objects to v33+ IDs.
template <typename Json>
inline void normalizePresetJson(Json& doc) {
  if (!doc.is_object()) return;
  if (doc.contains("instrument") && doc["instrument"].is_string()) {
    doc["instrument"] = normalizeInstrumentId(doc["instrument"].template get<std::string>());
  }
  if (doc.contains("params") && doc["params"].is_object()) {
    doc["params"] = normalizeParamsJson(doc["params"]);
  }
  if (doc.contains("modRoutes") && doc["modRoutes"].is_array()) {
    for (auto& rt : doc["modRoutes"]) {
      if (rt.is_object() && rt.contains("target") && rt["target"].is_string()) {
        rt["target"] = normalizeCanonicalId(rt["target"].template get<std::string>());
      }
    }
  }
  std::string legacyCablesKey;
  std::string legacyNotesKey;
  for (auto it = doc.begin(); it != doc.end(); ++it) {
    const std::string nk = normalizeParamKey(it.key());
    if (nk == "mvs20Cables" && it.key() != "mvs20Cables") legacyCablesKey = it.key();
    if (nk == "shlolNotes" && it.key() != "shlolNotes") legacyNotesKey = it.key();
  }
  if (!legacyCablesKey.empty() && !doc.contains("mvs20Cables")) {
    doc["mvs20Cables"] = doc[legacyCablesKey];
  }
  if (!legacyNotesKey.empty() && !doc.contains("shlolNotes")) {
    doc["shlolNotes"] = doc[legacyNotesKey];
  }
}

} // namespace VibeVolt::Aliases
