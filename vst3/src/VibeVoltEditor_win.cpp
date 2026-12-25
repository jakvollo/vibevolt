#ifdef _WIN32

#include "VibeVoltEditor.h"
#include "VibeVoltPlugin.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace VibeVolt {

namespace {

constexpr UINT_PTR kTimerId = 1;
constexpr UINT kTimerIntervalMs = 16; // ~60 Hz telemetry & smooth hover/animation

// Always resolve the plugin DLL's own HINSTANCE (NEVER GetModuleHandleW(nullptr) which is FL64.exe!).
// Registering under the host EXE's HINSTANCE leaves a dangling lpfnWndProc after FreeLibrary -> instant CTD on reload!
HINSTANCE getPluginDllInstance() noexcept {
  HMODULE hMod = nullptr;
  if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                             GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         reinterpret_cast<LPCWSTR>(&getPluginDllInstance),
                         &hMod) &&
      hMod) {
    return static_cast<HINSTANCE>(hMod);
  }
  return GetModuleHandleW(nullptr);
}

std::wstring makeWndClassName(HINSTANCE hDll) {
  wchar_t buf[64]{};
  std::swprintf(buf, 64, L"VibeVoltBlend2DView_%llX",
                static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(hDll)));
  return buf;
}

std::mutex& wndClassMutex() {
  static std::mutex m;
  return m;
}
int s_activeWndCount = 0;

class VstHostBridgeWin final : public Ui::IHostBridge {
public:
  VstHostBridgeWin(VibeVoltController* ctrl, VibeVoltEditor* ed, PresetManager* pm)
      : ctrl_(ctrl), editor_(ed), pm_(pm) {}

  void detachController() noexcept { ctrl_ = nullptr; }

  void sendDspMessage(const std::string& msgJson) override {
    if (ctrl_) ctrl_->forwardDspMessage(msgJson);
  }
  void sendModulationMessage(const std::string& msgJson) override {
    if (ctrl_) ctrl_->forwardDspMessage(msgJson, true);
  }
  void sendParamEdit(uint32_t vstId, double normalizedValue) override {
    if (ctrl_) ctrl_->forwardUiParamEdit(vstId, normalizedValue);
  }
  void syncStateToHost(const std::string& stateJson) override {
    if (ctrl_) ctrl_->updateCachedStateFromUi(stateJson);
  }
  void requestWindowResize(int logicalWidth, int logicalHeight) override {
    if (editor_) editor_->requestResizeFromUi(logicalWidth, logicalHeight);
  }
  bool supportsExternalInput() const override { return true; }
  std::shared_ptr<Dsp::UiTelemetry> getTelemetry() const override {
    return ctrl_ ? ctrl_->getTelemetry() : nullptr;
  }
  PresetManager* getPresetManager() const override { return pm_; }

private:
  VibeVoltController* ctrl_ = nullptr;
  VibeVoltEditor* editor_ = nullptr;
  PresetManager* pm_ = nullptr;
};

Ui::Modifiers getWinModifiers() noexcept {
  Ui::Modifiers m;
  m.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  m.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  m.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  return m;
}

} // namespace

struct VibeVoltEditor::Impl {
  VibeVoltEditor* owner = nullptr;
  Ui::UiApp* app = nullptr;
  HWND parentHwnd = nullptr;
  HWND childHwnd = nullptr;

  HDC memDc = nullptr;
  HBITMAP dibBitmap = nullptr;
  HBITMAP oldBitmap = nullptr;
  void* dibPixels = nullptr;
  int bufW = 0;
  int bufH = 0;
  BLImage blImage;
  DWORD lastTickMs = 0;
  bool trackingMouseLeave = false;

  void releaseDib() {
    blImage.reset();
    if (memDc) {
      if (oldBitmap) SelectObject(memDc, oldBitmap);
      DeleteDC(memDc);
      memDc = nullptr;
    }
    if (dibBitmap) {
      DeleteObject(dibBitmap);
      dibBitmap = nullptr;
    }
    oldBitmap = nullptr;
    dibPixels = nullptr;
    bufW = 0;
    bufH = 0;
  }

  bool ensureDib(int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (w == bufW && h == bufH && dibPixels && memDc) return true;
    releaseDib();

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; // top-down DIB matching Blend2D PRGB32 scanlines
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screenDc = GetDC(childHwnd ? childHwnd : parentHwnd);
    memDc = CreateCompatibleDC(screenDc);
    dibBitmap = CreateDIBSection(screenDc, &bmi, DIB_RGB_COLORS, &dibPixels, nullptr, 0);
    ReleaseDC(childHwnd ? childHwnd : parentHwnd, screenDc);

    if (!memDc || !dibBitmap || !dibPixels) {
      releaseDib();
      return false;
    }
    oldBitmap = static_cast<HBITMAP>(SelectObject(memDc, dibBitmap));
    bufW = w;
    bufH = h;
    blImage.create_from_data(w, h, BL_FORMAT_PRGB32, dibPixels, static_cast<intptr_t>(w) * 4, BL_DATA_ACCESS_RW);
    if (app) app->setViewportSize(w, h);
    return true;
  }

  void paintNow(HDC targetDc) {
    if (!childHwnd || !app) return;
    RECT rc{};
    GetClientRect(childHwnd, &rc);
    const int w = std::max(1, static_cast<int>(rc.right - rc.left));
    const int h = std::max(1, static_cast<int>(rc.bottom - rc.top));
    if (!ensureDib(w, h)) return;

    app->render(blImage);
    app->consumeDirty();
    BitBlt(targetDc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
  }

  static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<Impl*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
      return TRUE;
    }
    if (!self || !self->app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
      case WM_ERASEBKGND:
        return 1; // prevent flicker — full double-buffered DIB blit in WM_PAINT

      case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        self->paintNow(hdc);
        EndPaint(hwnd, &ps);
        return 0;
      }

      case WM_SIZE: {
        const int w = std::max(1, static_cast<int>(LOWORD(lParam)));
        const int h = std::max(1, static_cast<int>(HIWORD(lParam)));
        self->ensureDib(w, h);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_TIMER: {
        if (wParam == kTimerId) {
          const DWORD now = GetTickCount();
          const double dt = std::clamp((now - self->lastTickMs) / 1000.0, 0.001, 0.1);
          self->lastTickMs = now;
          if (self->app->tick(dt)) {
            InvalidateRect(hwnd, nullptr, FALSE);
          }
        }
        return 0;
      }

      case WM_MOUSEMOVE: {
        if (!self->trackingMouseLeave) {
          TRACKMOUSEEVENT tme{};
          tme.cbSize = sizeof(tme);
          tme.dwFlags = TME_LEAVE;
          tme.hwndTrack = hwnd;
          TrackMouseEvent(&tme);
          self->trackingMouseLeave = true;
        }
        self->app->onMouseMove(static_cast<double>(GET_X_LPARAM(lParam)),
                               static_cast<double>(GET_Y_LPARAM(lParam)),
                               getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_MOUSELEAVE: {
        self->trackingMouseLeave = false;
        self->app->onMouseLeave();
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        SetCapture(hwnd);
        self->app->onMouseDown(static_cast<double>(GET_X_LPARAM(lParam)),
                               static_cast<double>(GET_Y_LPARAM(lParam)),
                               0, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_LBUTTONUP: {
        if (GetCapture() == hwnd) ReleaseCapture();
        self->app->onMouseUp(static_cast<double>(GET_X_LPARAM(lParam)),
                             static_cast<double>(GET_Y_LPARAM(lParam)),
                             0, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_LBUTTONDBLCLK: {
        SetFocus(hwnd);
        SetCapture(hwnd);
        self->app->onMouseDoubleClick(static_cast<double>(GET_X_LPARAM(lParam)),
                                      static_cast<double>(GET_Y_LPARAM(lParam)),
                                      0, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_RBUTTONDOWN: {
        SetFocus(hwnd);
        self->app->onMouseDown(static_cast<double>(GET_X_LPARAM(lParam)),
                               static_cast<double>(GET_Y_LPARAM(lParam)),
                               1, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_MBUTTONDOWN: {
        SetFocus(hwnd);
        self->app->onMouseDown(static_cast<double>(GET_X_LPARAM(lParam)),
                               static_cast<double>(GET_Y_LPARAM(lParam)),
                               2, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_KILLFOCUS: {
        self->app->releaseHeldPreviewKeys();
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        break;
      }

      case WM_MOUSEWHEEL: {
        POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(hwnd, &pt);
        const double dy = static_cast<double>(GET_WHEEL_DELTA_WPARAM(wParam)) / static_cast<double>(WHEEL_DELTA);
        self->app->onMouseWheel(static_cast<double>(pt.x), static_cast<double>(pt.y), 0.0, dy, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_MOUSEHWHEEL: {
        POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(hwnd, &pt);
        const double dx = static_cast<double>(GET_WHEEL_DELTA_WPARAM(wParam)) / static_cast<double>(WHEEL_DELTA);
        self->app->onMouseWheel(static_cast<double>(pt.x), static_cast<double>(pt.y), dx, 0.0, getWinModifiers());
        if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }

      case WM_KEYDOWN: {
        const bool isAutoRepeat = (lParam & (1LL << 30)) != 0;
        if (isAutoRepeat && !self->app->isTextInputActive()) {
          return 0;
        }
        if (self->app->onKeyDown(static_cast<int>(wParam), 0, getWinModifiers())) {
          if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        break;
      }

      case WM_CHAR: {
        if (wParam >= 32 && self->app->onKeyDown(0, static_cast<uint32_t>(wParam), getWinModifiers())) {
          if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        break;
      }

      case WM_KEYUP: {
        if (self->app->onKeyUp(static_cast<int>(wParam), getWinModifiers())) {
          if (self->app->consumeDirty()) InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        break;
      }

      default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
  }
};

VibeVoltEditor::VibeVoltEditor(VibeVoltController* controller, PresetManager* presets)
    : EditorView(controller),
      impl_(std::make_shared<Impl>()),
      presets_(presets) {
  hostBridge_ = std::make_unique<VstHostBridgeWin>(controller, this, presets);
  uiApp_ = std::make_unique<Ui::UiApp>(hostBridge_.get());
  impl_->owner = this;
  impl_->app = uiApp_.get();

  const float sc = uiApp_->themes().uiScale();
  const int initW = std::clamp(static_cast<int>(std::lround(Ui::kDesignW * sc)), 800, 2400);
  const int initH = static_cast<int>(std::lround(initW / Ui::kAspectRatio));
  rect = Steinberg::ViewRect(0, 0, initW, initH);
}

VibeVoltEditor::~VibeVoltEditor() {
  removed();
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::isPlatformTypeSupported(Steinberg::FIDString type) {
  if (type && std::strcmp(type, Steinberg::kPlatformTypeHWND) == 0) {
    return Steinberg::kResultTrue;
  }
  return Steinberg::kResultFalse;
}

// Strict fixed 1:1 aspect ratio enforcement (1200:718)
Steinberg::tresult PLUGIN_API VibeVoltEditor::checkSizeConstraint(Steinberg::ViewRect* r) {
  if (!r) return Steinberg::kInvalidArgument;
  int w = std::clamp(static_cast<int>(r->getWidth()), 800, 2400);
  // Aspect follows the UI: the docked MOD panel makes the window taller.
  const double aspect = Ui::kDesignW / (uiApp_ ? uiApp_->desiredDesignHeight() : Ui::kDesignH);
  int h = static_cast<int>(std::lround(static_cast<double>(w) / aspect));
  if (h < 479) {
    h = 479;
    w = static_cast<int>(std::lround(static_cast<double>(h) * aspect));
  }
  r->right = r->left + w;
  r->bottom = r->top + h;
  return Steinberg::kResultTrue;
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::attached(void* parent, Steinberg::FIDString type) {
  if (isPlatformTypeSupported(type) != Steinberg::kResultTrue) {
    return Steinberg::kResultFalse;
  }
  // If re-attached without an intervening removed(), clean up prior HWND first.
  if (impl_->childHwnd) {
    removed();
  }
  impl_->parentHwnd = static_cast<HWND>(parent);

  HINSTANCE hDll = getPluginDllInstance();
  const std::wstring clsName = makeWndClassName(hDll);

  {
    std::lock_guard<std::mutex> lock(wndClassMutex());
    if (s_activeWndCount == 0) {
      // Defensively remove any stale registration if the OS ever reused the same DLL base address.
      UnregisterClassW(clsName.c_str(), hDll);
      WNDCLASSEXW wc{};
      wc.cbSize = sizeof(wc);
      wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
      wc.lpfnWndProc = Impl::WndProc;
      wc.hInstance = hDll;
      wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
      wc.lpszClassName = clsName.c_str();
      if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return Steinberg::kResultFalse;
      }
    }
    ++s_activeWndCount;
  }

  RECT bounds{};
  GetClientRect(impl_->parentHwnd, &bounds);
  const int rawW = static_cast<int>(bounds.right - bounds.left);
  const int rawH = static_cast<int>(bounds.bottom - bounds.top);
  const int w = (rawW > 16) ? rawW : std::max(800, static_cast<int>(rect.getWidth()));
  const int h = (rawH > 16) ? rawH : std::max(479, static_cast<int>(rect.getHeight()));

  impl_->childHwnd = CreateWindowExW(
      0, clsName.c_str(), L"VibeVolt",
      WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
      0, 0, w, h, impl_->parentHwnd, nullptr, hDll, impl_.get());

  if (!impl_->childHwnd) {
    std::lock_guard<std::mutex> lock(wndClassMutex());
    if (s_activeWndCount > 0 && --s_activeWndCount == 0) {
      UnregisterClassW(clsName.c_str(), hDll);
    }
    return Steinberg::kResultFalse;
  }

  // Hydrate native UI immediately from Controller's cached studio state & DAW tempo (<1ms!)
  try {
    if (auto* ctrlPtr = dynamic_cast<VibeVoltController*>(getController())) {
      if (!ctrlPtr->getCachedStateJson().empty()) {
        uiApp_->model().importStateJson(ctrlPtr->getCachedStateJson());
      }
      if (ctrlPtr->hasHostTempo()) {
        uiApp_->model().applyHostTransport(ctrlPtr->getHostTempo(), ctrlPtr->isHostPlaying(), true);
      }
    }
  } catch (...) {
  }

  impl_->ensureDib(w, h);
  impl_->lastTickMs = GetTickCount();
  SetTimer(impl_->childHwnd, kTimerId, kTimerIntervalMs, nullptr);
  InvalidateRect(impl_->childHwnd, nullptr, FALSE);
  return EditorView::attached(parent, type);
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::removed() {
  bool destroyed = false;
  if (impl_->childHwnd) {
    // Reopening the editor must not revive stale route edits or internal values.
    if (hostBridge_ && uiApp_) hostBridge_->syncStateToHost(uiApp_->model().exportStateJson());
    KillTimer(impl_->childHwnd, kTimerId);
    SetWindowLongPtrW(impl_->childHwnd, GWLP_USERDATA, 0);
    DestroyWindow(impl_->childHwnd);
    impl_->childHwnd = nullptr;
    destroyed = true;
  }
  impl_->releaseDib();
  impl_->parentHwnd = nullptr;
  if (destroyed) {
    HINSTANCE hDll = getPluginDllInstance();
    const std::wstring clsName = makeWndClassName(hDll);
    std::lock_guard<std::mutex> lock(wndClassMutex());
    if (s_activeWndCount > 0 && --s_activeWndCount == 0) {
      UnregisterClassW(clsName.c_str(), hDll);
    }
  }
  return EditorView::removed();
}

void VibeVoltEditor::detachController() {
  if (auto* bridge = dynamic_cast<VstHostBridgeWin*>(hostBridge_.get())) {
    bridge->detachController();
  }
}

Steinberg::tresult PLUGIN_API VibeVoltEditor::onSize(Steinberg::ViewRect* newSize) {
  auto res = EditorView::onSize(newSize);
  if (impl_->childHwnd && newSize) {
    const int w = std::max(1, static_cast<int>(newSize->getWidth()));
    const int h = std::max(1, static_cast<int>(newSize->getHeight()));
    MoveWindow(impl_->childHwnd, 0, 0, w, h, TRUE);
    impl_->ensureDib(w, h);
    InvalidateRect(impl_->childHwnd, nullptr, FALSE);
  }
  return res;
}

void VibeVoltEditor::requestResizeFromUi(int logicalW, int logicalH) {
  Steinberg::ViewRect next(0, 0, logicalW, logicalH);
  checkSizeConstraint(&next);
  // Too tall for the screen: keep the current size, the MOD panel then overlays the instrument.
  if (impl_->childHwnd && next.getHeight() > rect.getHeight()) {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(MonitorFromWindow(impl_->childHwnd, MONITOR_DEFAULTTONEAREST), &mi) &&
        next.getHeight() > mi.rcWork.bottom - mi.rcWork.top - 40) return;
  }
  if (plugFrame) {
    plugFrame->resizeView(this, &next);
  } else {
    onSize(&next);
  }
}

void VibeVoltEditor::pushStudioStateToUi(const std::string& stateJson) {
  if (!uiApp_) return;
  uiApp_->model().importStateJson(stateJson);
  if (impl_->childHwnd) InvalidateRect(impl_->childHwnd, nullptr, FALSE);
}

void VibeVoltEditor::pushHostParamToUi(Steinberg::Vst::ParamID vstId, double normalizedValue) {
  if (!uiApp_) return;
  uiApp_->model().applyHostParamNormalized(vstId, normalizedValue);
  if (impl_->childHwnd) InvalidateRect(impl_->childHwnd, nullptr, FALSE);
}

void VibeVoltEditor::pushHostTempoToUi(double bpm, bool playing, bool valid) {
  if (!uiApp_) return;
  uiApp_->model().applyHostTransport(bpm, playing, valid);
  if (impl_->childHwnd) InvalidateRect(impl_->childHwnd, nullptr, FALSE);
}

} // namespace VibeVolt

#endif // _WIN32
