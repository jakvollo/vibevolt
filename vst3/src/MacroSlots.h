#pragma once
#include <array>
#include <charconv>
#include <string>
#include <string_view>

namespace VibeVolt::MacroSlots {
inline constexpr int capacity = 128;
inline constexpr auto shared = "SHARED";

inline int id(std::string_view source) {
  if (!source.starts_with("macro")) return 0;
  source.remove_prefix(5);
  int n = 0;
  const auto end = source.data() + source.size();
  auto result = std::from_chars(source.data(), end, n);
  return result.ec == std::errc{} && result.ptr == end && n > 0 && n <= capacity ? n : 0;
}

// A preset's source numbers are local. Reserve the complete mapping before
// changing any parameter, route, host state or slot. Zero is never a fallback.
struct Plan {
  std::array<bool, capacity + 1> busy{};
  std::array<int, capacity + 1> mapped{};

  int claim(int preferred = 0) {
    if (preferred < 0 || preferred > capacity) return 0;
    if (preferred && mapped[preferred]) return mapped[preferred];
    int n = preferred;
    if (!n || busy[n]) {
      n = 1;
      while (n <= capacity && busy[n]) ++n;
      if (n > capacity) return 0;
    }
    busy[n] = true;
    if (preferred) mapped[preferred] = n;
    return n;
  }
};
}
