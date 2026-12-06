// Oatmeal rebuild GUI — Win32 backend (see window.h): a WS_CHILD window in the host's HWND, painted from the Editor's
// 0x00RRGGBB framebuffer (= a top-down 32-bit BGRX DIB) with SetDIBitsToDevice.
#include "window.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include "x87.h"

namespace oatmeal::gui {

namespace {
const wchar_t* const kClass = L"OatmealRebuildEditor";
HINSTANCE thisModule() {
  HMODULE m = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(&thisModule), &m);
  return m;
}
}  // namespace

struct NativeWindow::Impl {
  Editor& ed;
  HWND hwnd = nullptr;
  Image fb;
  int buttons = 0;   // held mouse buttons (capture while any is down)
  bool tracking = false;
  explicit Impl(Editor& e) : ed(e) {}

  static int mods() {
    return (GetKeyState(VK_SHIFT) < 0 ? kShift : 0) | (GetKeyState(VK_CONTROL) < 0 ? kCtrl : 0);
  }
  void paint(HDC dc) {
    ed.render(fb);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = fb.w;
    bi.bmiHeader.biHeight = -fb.h;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetDIBitsToDevice(dc, 0, 0, DWORD(fb.w), DWORD(fb.h), 0, 0, 0, UINT(fb.h), fb.px.data(), &bi, DIB_RGB_COLORS);
  }
  void down(LPARAM lp, int button) {
    if (!buttons) SetCapture(hwnd);
    buttons |= 1 << button;
    ed.mouseDown(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), button, mods());
  }
  void up(LPARAM lp, int button) {
    if (!(buttons & 1 << button)) return;
    buttons &= ~(1 << button);
    if (!buttons) ReleaseCapture();
    ed.mouseUp(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), button, mods());
  }

  static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE)
      SetWindowLongPtrW(h, GWLP_USERDATA, LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    Impl* d = reinterpret_cast<Impl*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (!d) return DefWindowProcW(h, msg, wp, lp);
    X87Extended fpu;   // editor actions run synth code (random patch, tables)
    switch (msg) {
      case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        d->paint(dc);
        EndPaint(h, &ps);
        return 0;
      }
      case WM_ERASEBKGND: return 1;
      case WM_LBUTTONDOWN: d->down(lp, 1); return 0;
      case WM_MBUTTONDOWN: d->down(lp, 2); return 0;
      case WM_RBUTTONDOWN: d->down(lp, 3); return 0;
      case WM_LBUTTONUP: d->up(lp, 1); return 0;
      case WM_MBUTTONUP: d->up(lp, 2); return 0;
      case WM_RBUTTONUP: d->up(lp, 3); return 0;
      case WM_CAPTURECHANGED:   // capture lost (alt-tab, a dialog): finish the drag where it is
        if (HWND(lp) != h && d->buttons) {
          POINT p; GetCursorPos(&p); ScreenToClient(h, &p);
          for (int b = 1; b <= 3; ++b)
            if (d->buttons & 1 << b) { d->buttons &= ~(1 << b); d->ed.mouseUp(p.x, p.y, b, mods()); }
        }
        return 0;
      case WM_MOUSEMOVE:
        if (!d->tracking) {
          TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, h, 0};
          d->tracking = TrackMouseEvent(&t);
        }
        d->ed.mouseMove(GET_X_LPARAM(lp), GET_Y_LPARAM(lp), mods());
        return 0;
      case WM_MOUSELEAVE: d->tracking = false; d->ed.mouseLeave(); return 0;
      case WM_MOUSEWHEEL: {
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};   // screen coordinates
        ScreenToClient(h, &p);
        const int z = GET_WHEEL_DELTA_WPARAM(wp);
        if (z) d->ed.wheel(p.x, p.y, z > 0 ? 1 : -1, mods());
        return 0;
      }
      case WM_MOUSEACTIVATE: SetFocus(h); return MA_ACTIVATE;   // so the wheel reaches us
      case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
      default: return DefWindowProcW(h, msg, wp, lp);
    }
  }
};

NativeWindow::NativeWindow(Editor& ed) : d_(new Impl(ed)) {}

NativeWindow::~NativeWindow() {
  if (d_->hwnd) {
    SetWindowLongPtrW(d_->hwnd, GWLP_USERDATA, 0);
    DestroyWindow(d_->hwnd);
  }
}

bool NativeWindow::open(uintptr_t parent) {
  if (d_->hwnd) return true;
  HINSTANCE inst = thisModule();
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof wc;
  if (!GetClassInfoExW(inst, kClass, &wc)) {
    wc = WNDCLASSEXW{};
    wc.cbSize = sizeof wc;
    // no CS_DBLCLKS: every press arrives as WM_xBUTTONDOWN
    wc.lpfnWndProc = Impl::proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    wc.lpszClassName = kClass;
    if (!RegisterClassExW(&wc)) return false;
  }
  d_->hwnd = CreateWindowExW(0, kClass, L"Oatmeal", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, d_->ed.width(),
                             d_->ed.height(), reinterpret_cast<HWND>(parent), nullptr, inst, d_.get());
  return d_->hwnd != nullptr;
}

void NativeWindow::show(bool on) {
  if (d_->hwnd) ShowWindow(d_->hwnd, on ? SW_SHOW : SW_HIDE);
}

int NativeWindow::fd() const { return -1; }

void NativeWindow::pump() {   // the synth changes underneath (automation, program changes): repaint every tick
  if (!d_->hwnd || !IsWindowVisible(d_->hwnd)) return;
  HDC dc = GetDC(d_->hwnd);
  d_->paint(dc);
  ReleaseDC(d_->hwnd, dc);
}

}  // namespace oatmeal::gui
