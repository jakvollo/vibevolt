// ============================================================================
// VibeVolt Native Standalone Host (Windows Win32 + Linux X11 + miniaudio)
// Runs the exact same C++20 NativeDspHost + Blend2D UiApp as VibeVolt.vst3
// ============================================================================

#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#include <miniaudio.h>

#include "PresetManager.h"
#include "dsp/NativeDspHost.h"
#include "ui/UiApp.h"
#include "vibevolt_assets.h"

#include <blend2d/blend2d.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
  #include <windowsx.h>
#else
  #include <X11/Xlib.h>
  #include <X11/Xutil.h>
  #include <X11/keysym.h>
  #include <unistd.h>
#endif

namespace {

class StandaloneBridge final : public VibeVolt::Ui::IHostBridge {
public:
  StandaloneBridge(VibeVolt::Dsp::NativeDspHost& dsp, std::mutex& dspMtx, VibeVolt::PresetManager& pm)
      : dsp_(dsp), dspMtx_(dspMtx), pm_(pm) {}

  std::function<void(int, int)> onResizeRequest;

  void sendDspMessage(const std::string& msgJson) override {
    std::lock_guard<std::mutex> lk(dspMtx_);
    dsp_.handleMessageJson(msgJson);
  }

  void sendParamEdit(uint32_t vstId, double normalizedValue) override {
    std::lock_guard<std::mutex> lk(dspMtx_);
    dsp_.setParamByVstId(vstId, normalizedValue);
  }

  void syncStateToHost(const std::string& stateJson) override {
    std::lock_guard<std::mutex> lk(dspMtx_);
    dsp_.importStateJson(stateJson);
  }

  void requestWindowResize(int logicalWidth, int logicalHeight) override {
    if (onResizeRequest) onResizeRequest(logicalWidth, logicalHeight);
  }

  std::shared_ptr<VibeVolt::Dsp::UiTelemetry> getTelemetry() const override {
    return dsp_.telemetry();
  }

  VibeVolt::PresetManager* getPresetManager() const override {
    return &pm_;
  }

private:
  VibeVolt::Dsp::NativeDspHost& dsp_;
  std::mutex& dspMtx_;
  VibeVolt::PresetManager& pm_;
};

struct AudioCtx {
  VibeVolt::Dsp::NativeDspHost* dsp = nullptr;
  std::mutex* dspMtx = nullptr;
  std::vector<float> bufL;
  std::vector<float> bufR;
};

static void audioDataCallback(ma_device* pDevice, void* pOutput, const void* /*pInput*/, ma_uint32 frameCount) {
  auto* ctx = static_cast<AudioCtx*>(pDevice->pUserData);
  auto* out = static_cast<float*>(pOutput);
  if (!ctx || !ctx->dsp || frameCount == 0) {
    std::memset(out, 0, frameCount * 2 * sizeof(float));
    return;
  }
  if (ctx->bufL.size() < frameCount) {
    ctx->bufL.resize(frameCount, 0.0f);
    ctx->bufR.resize(frameCount, 0.0f);
  }
  std::fill_n(ctx->bufL.data(), frameCount, 0.0f);
  std::fill_n(ctx->bufR.data(), frameCount, 0.0f);

  float* busL[1] = {ctx->bufL.data()};
  float* busR[1] = {ctx->bufR.data()};

  {
    std::unique_lock<std::mutex> lk(*ctx->dspMtx, std::try_to_lock);
    if (lk.owns_lock()) {
      ctx->dsp->processMultiBus(busL, busR, 1, static_cast<int>(frameCount),
                                static_cast<double>(pDevice->sampleRate));
    }
  }

  for (ma_uint32 i = 0; i < frameCount; ++i) {
    out[i * 2 + 0] = std::clamp(ctx->bufL[i], -1.0f, 1.0f);
    out[i * 2 + 1] = std::clamp(ctx->bufR[i], -1.0f, 1.0f);
  }
}

struct AppRuntime {
  VibeVolt::Dsp::NativeDspHost dsp;
  std::mutex dspMtx;
  VibeVolt::PresetManager presetMgr;
  std::unique_ptr<StandaloneBridge> bridge;
  std::unique_ptr<VibeVolt::Ui::UiApp> ui;
  AudioCtx audioCtx;
  ma_device audioDevice{};
  bool audioStarted = false;

  void init() {
    dsp.loadParamMapJson(std::string(reinterpret_cast<const char*>(VibeVolt::Assets::PARAM_MAP_JSON_BYTES),
                                     VibeVolt::Assets::PARAM_MAP_JSON_SIZE));
    dsp.initDefaultPresets();
    bridge = std::make_unique<StandaloneBridge>(dsp, dspMtx, presetMgr);
    ui = std::make_unique<VibeVolt::Ui::UiApp>(bridge.get());
    {
      std::lock_guard<std::mutex> lk(dspMtx);
      dsp.importStateJson(ui->model().exportStateJson());
    }

    audioCtx.dsp = &dsp;
    audioCtx.dspMtx = &dspMtx;
    audioCtx.bufL.resize(2048, 0.0f);
    audioCtx.bufR.resize(2048, 0.0f);

    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = 48000;
    cfg.dataCallback = audioDataCallback;
    cfg.pUserData = &audioCtx;
    if (ma_device_init(nullptr, &cfg, &audioDevice) == MA_SUCCESS) {
      if (ma_device_start(&audioDevice) == MA_SUCCESS) {
        audioStarted = true;
      } else {
        ma_device_uninit(&audioDevice);
      }
    }
  }

  void shutdown() {
    if (audioStarted) {
      ma_device_uninit(&audioDevice);
      audioStarted = false;
    }
    ui.reset();
    bridge.reset();
  }
};

} // namespace

// ============================================================================
// WINDOWS WIN32 STANDALONE HOST
// ============================================================================
#if defined(_WIN32)

namespace {
struct WinState {
  AppRuntime* rt = nullptr;
  BLImage backbuf;
  int width = 1200;
  int height = 680;
  std::chrono::steady_clock::time_point lastTick = std::chrono::steady_clock::now();
};

static VibeVolt::Ui::Modifiers winMods() {
  VibeVolt::Ui::Modifiers m;
  m.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
  m.ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
  m.alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
  return m;
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
  auto* st = reinterpret_cast<WinState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_SIZE: {
      if (st && st->rt && st->rt->ui) {
        const int w = std::max(320, static_cast<int>(LOWORD(lParam)));
        const int h = std::max(200, static_cast<int>(HIWORD(lParam)));
        st->width = w;
        st->height = h;
        st->rt->ui->setViewportSize(w, h);
        st->rt->ui->markDirty();
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_TIMER: {
      if (st && st->rt && st->rt->ui) {
        auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - st->lastTick).count();
        st->lastTick = now;
        dt = std::clamp(dt, 0.001, 0.1);
        if (st->rt->ui->tick(dt) || st->rt->ui->consumeDirty()) {
          InvalidateRect(hwnd, nullptr, FALSE);
        }
      }
      return 0;
    }
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC hdc = BeginPaint(hwnd, &ps);
      if (st && st->rt && st->rt->ui) {
        if (st->backbuf.width() != st->width || st->backbuf.height() != st->height) {
          st->backbuf.create(st->width, st->height, BL_FORMAT_PRGB32);
        }
        st->rt->ui->render(st->backbuf);
        BLImageData data{};
        if (st->backbuf.get_data(&data) == BL_SUCCESS && data.pixel_data) {
          BITMAPINFO bmi{};
          bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
          bmi.bmiHeader.biWidth = data.size.w;
          bmi.bmiHeader.biHeight = -data.size.h; // top-down
          bmi.bmiHeader.biPlanes = 1;
          bmi.bmiHeader.biBitCount = 32;
          bmi.bmiHeader.biCompression = BI_RGB;
          StretchDIBits(hdc, 0, 0, st->width, st->height, 0, 0, data.size.w, data.size.h,
                        data.pixel_data, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
      }
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_MOUSEMOVE:
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onMouseMove(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDOWN:
      SetCapture(hwnd);
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONUP:
      ReleaseCapture();
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onMouseUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDBLCLK:
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onMouseDoubleClick(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_RBUTTONDOWN:
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onMouseDown(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 1, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_RBUTTONUP:
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onMouseUp(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 1, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_MOUSEWHEEL:
      if (st && st->rt && st->rt->ui) {
        POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(hwnd, &pt);
        double dy = static_cast<double>(GET_WHEEL_DELTA_WPARAM(wParam)) / 120.0;
        st->rt->ui->onMouseWheel(pt.x, pt.y, 0.0, dy, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_KEYDOWN:
      if (st && st->rt && st->rt->ui) {
        BYTE kb[256]{};
        GetKeyboardState(kb);
        WCHAR buf[4]{};
        uint32_t ch = 0;
        if (ToUnicode(static_cast<UINT>(wParam), (lParam >> 16) & 0xFF, kb, buf, 4, 0) > 0) {
          ch = static_cast<uint32_t>(buf[0]);
        }
        st->rt->ui->onKeyDown(static_cast<int>(wParam), ch, winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_KEYUP:
      if (st && st->rt && st->rt->ui) {
        st->rt->ui->onKeyUp(static_cast<int>(wParam), winMods());
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      return DefWindowProcW(hwnd, msg, wParam, lParam);
  }
}
} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
  SetProcessDPIAware();
  AppRuntime rt;
  rt.init();

  WinState st{};
  st.rt = &rt;

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = hInst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = L"VibeVoltStandaloneWnd";
  RegisterClassExW(&wc);

  RECT wr{0, 0, st.width, st.height};
  DWORD style = WS_OVERLAPPEDWINDOW;
  AdjustWindowRect(&wr, style, FALSE);

  HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"VibeVolt Studio — Standalone",
                              style, CW_USEDEFAULT, CW_USEDEFAULT,
                              wr.right - wr.left, wr.bottom - wr.top,
                              nullptr, nullptr, hInst, nullptr);
  SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&st));

  rt.bridge->onResizeRequest = [hwnd](int w, int h) {
    RECT r{0, 0, w, h};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    SetWindowPos(hwnd, nullptr, 0, 0, r.right - r.left, r.bottom - r.top, SWP_NOMOVE | SWP_NOZORDER);
  };

  rt.ui->setViewportSize(st.width, st.height);
  ShowWindow(hwnd, nCmdShow);
  UpdateWindow(hwnd);
  SetTimer(hwnd, 1, 16, nullptr);

  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  KillTimer(hwnd, 1);
  rt.shutdown();
  return 0;
}

// ============================================================================
// LINUX X11 STANDALONE HOST
// ============================================================================
#else

static VibeVolt::Ui::Modifiers x11Mods(unsigned int state) {
  VibeVolt::Ui::Modifiers m;
  m.shift = (state & ShiftMask) != 0;
  m.ctrl = (state & ControlMask) != 0;
  m.alt = (state & Mod1Mask) != 0;
  return m;
}

static int x11KeyToWinCode(KeySym ks) {
  if (ks == XK_Escape) return 27;
  if (ks == XK_BackSpace) return 8;
  if (ks == XK_Return || ks == XK_KP_Enter) return 13;
  if (ks == XK_Left) return 37;
  if (ks == XK_Up) return 38;
  if (ks == XK_Right) return 39;
  if (ks == XK_Down) return 40;
  if (ks >= 'a' && ks <= 'z') return static_cast<int>(ks - 'a' + 'A');
  if (ks >= 'A' && ks <= 'Z') return static_cast<int>(ks);
  if (ks >= '0' && ks <= '9') return static_cast<int>(ks);
  return static_cast<int>(ks & 0xFF);
}

int main() {
  Display* dpy = XOpenDisplay(nullptr);
  if (!dpy) {
    std::fprintf(stderr, "VibeVolt: Failed to open X11 display.\n");
    return 1;
  }

  AppRuntime rt;
  rt.init();

  int screen = DefaultScreen(dpy);
  int width = 1200;
  int height = 680;
  Window win = XCreateSimpleWindow(dpy, RootWindow(dpy, screen), 40, 40,
                                   static_cast<unsigned int>(width), static_cast<unsigned int>(height),
                                   0, BlackPixel(dpy, screen), BlackPixel(dpy, screen));
  XStoreName(dpy, win, "VibeVolt Studio — Standalone");

  Atom wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
  XSetWMProtocols(dpy, win, &wmDelete, 1);
  XSelectInput(dpy, win,
               ExposureMask | StructureNotifyMask |
               PointerMotionMask | ButtonPressMask | ButtonReleaseMask |
               KeyPressMask | KeyReleaseMask | LeaveWindowMask);
  XMapWindow(dpy, win);

  rt.bridge->onResizeRequest = [dpy, win](int w, int h) {
    XResizeWindow(dpy, win, static_cast<unsigned int>(std::max(320, w)),
                  static_cast<unsigned int>(std::max(200, h)));
    XFlush(dpy);
  };

  GC gc = XCreateGC(dpy, win, 0, nullptr);
  Visual* vis = DefaultVisual(dpy, screen);
  int depth = DefaultDepth(dpy, screen);

  BLImage backbuf(width, height, BL_FORMAT_PRGB32);
  rt.ui->setViewportSize(width, height);

  bool running = true;
  bool needPresent = true;
  auto lastClickTime = std::chrono::steady_clock::now() - std::chrono::seconds(10);
  int lastClickX = -100, lastClickY = -100;
  auto lastTick = std::chrono::steady_clock::now();

  while (running) {
    while (XPending(dpy) > 0) {
      XEvent ev{};
      XNextEvent(dpy, &ev);
      switch (ev.type) {
        case ClientMessage:
          if (static_cast<Atom>(ev.xclient.data.l[0]) == wmDelete) running = false;
          break;
        case ConfigureNotify:
          if (ev.xconfigure.width != width || ev.xconfigure.height != height) {
            width = std::max(320, ev.xconfigure.width);
            height = std::max(200, ev.xconfigure.height);
            backbuf.create(width, height, BL_FORMAT_PRGB32);
            rt.ui->setViewportSize(width, height);
            rt.ui->markDirty();
            needPresent = true;
          }
          break;
        case Expose:
          needPresent = true;
          break;
        case MotionNotify:
          rt.ui->onMouseMove(ev.xmotion.x, ev.xmotion.y, x11Mods(ev.xmotion.state));
          needPresent = true;
          break;
        case LeaveNotify:
          rt.ui->onMouseLeave();
          needPresent = true;
          break;
        case ButtonPress: {
          auto mods = x11Mods(ev.xbutton.state);
          if (ev.xbutton.button == Button4) {
            rt.ui->onMouseWheel(ev.xbutton.x, ev.xbutton.y, 0.0, 1.0, mods);
          } else if (ev.xbutton.button == Button5) {
            rt.ui->onMouseWheel(ev.xbutton.x, ev.xbutton.y, 0.0, -1.0, mods);
          } else {
            int btn = (ev.xbutton.button == Button1) ? 0 : (ev.xbutton.button == Button3 ? 1 : 2);
            auto now = std::chrono::steady_clock::now();
            if (btn == 0 &&
                std::chrono::duration_cast<std::chrono::milliseconds>(now - lastClickTime).count() < 320 &&
                std::abs(ev.xbutton.x - lastClickX) < 6 && std::abs(ev.xbutton.y - lastClickY) < 6) {
              rt.ui->onMouseDoubleClick(ev.xbutton.x, ev.xbutton.y, 0, mods);
              lastClickTime = now - std::chrono::seconds(10);
            } else {
              rt.ui->onMouseDown(ev.xbutton.x, ev.xbutton.y, btn, mods);
              if (btn == 0) {
                lastClickTime = now;
                lastClickX = ev.xbutton.x;
                lastClickY = ev.xbutton.y;
              }
            }
          }
          needPresent = true;
          break;
        }
        case ButtonRelease:
          if (ev.xbutton.button == Button1 || ev.xbutton.button == Button3 || ev.xbutton.button == Button2) {
            int btn = (ev.xbutton.button == Button1) ? 0 : (ev.xbutton.button == Button3 ? 1 : 2);
            rt.ui->onMouseUp(ev.xbutton.x, ev.xbutton.y, btn, x11Mods(ev.xbutton.state));
            needPresent = true;
          }
          break;
        case KeyPress: {
          char txt[8]{};
          KeySym ks = NoSymbol;
          int len = XLookupString(&ev.xkey, txt, sizeof(txt) - 1, &ks, nullptr);
          uint32_t ch = (len > 0) ? static_cast<unsigned char>(txt[0]) : 0;
          rt.ui->onKeyDown(x11KeyToWinCode(ks), ch, x11Mods(ev.xkey.state));
          needPresent = true;
          break;
        }
        case KeyRelease: {
          KeySym ks = XLookupKeysym(&ev.xkey, 0);
          rt.ui->onKeyUp(x11KeyToWinCode(ks), x11Mods(ev.xkey.state));
          needPresent = true;
          break;
        }
        default:
          break;
      }
    }

    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - lastTick).count();
    if (dt >= 0.015) {
      lastTick = now;
      if (rt.ui->tick(std::clamp(dt, 0.001, 0.1)) || rt.ui->consumeDirty()) {
        needPresent = true;
      }
    }

    if (needPresent) {
      rt.ui->render(backbuf);
      BLImageData data{};
      if (backbuf.get_data(&data) == BL_SUCCESS && data.pixel_data) {
        XImage* ximg = XCreateImage(dpy, vis, static_cast<unsigned int>(depth), ZPixmap, 0,
                                    reinterpret_cast<char*>(data.pixel_data),
                                    static_cast<unsigned int>(data.size.w),
                                    static_cast<unsigned int>(data.size.h), 32,
                                    static_cast<int>(data.stride));
        if (ximg) {
          XPutImage(dpy, win, gc, ximg, 0, 0, 0, 0,
                    static_cast<unsigned int>(data.size.w),
                    static_cast<unsigned int>(data.size.h));
          ximg->data = nullptr; // owned by BLImage, do not free!
          XDestroyImage(ximg);
          XFlush(dpy);
        }
      }
      needPresent = false;
    }

    usleep(4000);
  }

  XFreeGC(dpy, gc);
  XDestroyWindow(dpy, win);
  XCloseDisplay(dpy);
  rt.shutdown();
  return 0;
}

#endif
