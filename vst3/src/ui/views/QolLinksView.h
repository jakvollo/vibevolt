#pragma once

#include "../ThemeEngine.h"
#include "../Widgets.h"
#include <blend2d/blend2d.h>

namespace VibeVolt::Ui {

class UiApp;

class QolLinksView {
public:
  static bool isOpen() noexcept;
  static void setOpen(bool open) noexcept;
  // Renders the QoL Links sub-view inside the Settings overlay when open.
  // Returns true if rendered (caller should return early).
  static bool renderIfOpen(UiApp& app, BLContext& ctx, const ResolvedTheme& rt, const RectF& pop);
};

} // namespace VibeVolt::Ui
