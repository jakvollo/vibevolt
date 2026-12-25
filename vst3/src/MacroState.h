#pragma once
#include "MacroSlots.h"
#include "../generated/vibevolt_defaults.h"
#include <nlohmann/json.hpp>
#include <map>

namespace VibeVolt::MacroSlots {
using Json = nlohmann::json;

// Only the embedded factory data has a known provenance: build-vst.mjs
// concatenates independent first presets with preset_<owner>_<route> IDs.
// Never apply that assumption to saved sessions, including old factory saves.
inline std::string factoryState() {
  auto state = Json::parse(Config::DEFAULT_STUDIO_STATE_JSON_BYTES,
                           Config::DEFAULT_STUDIO_STATE_JSON_BYTES + Config::DEFAULT_STUDIO_STATE_JSON_SIZE);
  auto& slots = state["macros"];
  const auto defaults = slots;
  slots = Json::array();
  std::map<std::string, Plan> presets;
  Plan pool;
  for (auto& route : state["modRoutes"]) {
    int local = id(route.at("source").get<std::string>());
    if (!local) continue;
    const auto key = route.at("id").get<std::string>();
    const auto owner = key.substr(7, key.rfind('_') - 7);
    auto& n = presets[owner].mapped[local];
    if (!n) {
      n = pool.claim();
      if (!n) throw std::runtime_error("Factory macro pool exhausted");
      auto m = defaults.at(local - 1);
      m["id"] = n;
      m["owner"] = owner;
      slots.push_back(std::move(m));
    }
    route["source"] = "macro" + std::to_string(n);
  }
  return state.dump();
}

// A legacy mask is evidence of ownership. Ambiguous sources retain one
// physical slot and all routes, and are editable in the global view.
inline bool normalize(Json& doc) {
  std::array<std::string, capacity + 1> owners{};
  auto hint = [&](int n, const std::string& owner) {
    if (owners[n].empty()) owners[n] = owner;
    else if (owners[n] != owner) owners[n] = shared;
  };
  if (doc.contains("userAddedMacrosByInst")) {
    for (auto& [owner, bits] : doc["userAddedMacrosByInst"].items()) {
      if (!bits.is_number_integer()) continue;
      auto mask = bits.get<uint32_t>();
      for (int i = 0; i < 32; ++i) if (mask & (1u << i)) hint(i + 1, owner);
    }
  }
  auto& slots = doc["macros"];
  if (slots.is_null()) slots = Json::array();
  if (!slots.is_array() || slots.size() > capacity) return false;
  Json indexed = Json::array();
  int pos = 0;
  for (const auto& m : slots) {
    const int n = m.value("id", ++pos);
    if (n < 1 || n > capacity || !indexed[n - 1].is_null()) return false;
    indexed[n - 1] = m;
  }
  auto& routes = doc["modRoutes"];
  if (routes.is_null()) routes = Json::array();
  if (!routes.is_array()) return false;
  const auto explicitOwners = owners;
  for (const auto& route : routes) {
    const auto source = route.value("source", "");
    if (!source.starts_with("macro")) continue;
    const int n = id(source);
    if (!n) return false;
    if (!explicitOwners[n].empty()) continue;
    auto target = route.value("target", "");
    if (target.starts_with("fx.")) target.erase(0, 3);
    if (target.starts_with("mixer.")) target.erase(0, 6);
    auto owner = target.substr(0, target.find('.'));
    if (owner == "mod" || owner == "global" || owner == "studio" || owner.empty()) owner = shared;
    hint(n, owner);
  }
  for (int n = 1; n <= capacity; ++n) {
    if (n > static_cast<int>(indexed.size()) && owners[n].empty()) continue;
    auto& m = indexed[n - 1];
    if (m.is_null()) m = Json::object();
    m["id"] = n;
    if (m.value("owner", "").empty()) {
      if (owners[n].empty() && m.value("visible", false)) owners[n] = shared;
      m["owner"] = owners[n];
    }
    if (!m.contains("visible")) m["visible"] = !m["owner"].get<std::string>().empty();
  }
  for (auto& m : indexed) if (m.is_null()) m = Json::object();
  slots = std::move(indexed);
  return true;
}
}
