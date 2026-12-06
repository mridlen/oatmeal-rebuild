// Oatmeal rebuild GUI — X11 backend (see window.h)
#include "window.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>

namespace oatmeal::gui {

struct NativeWindow::Impl {
  Editor& ed;
  Display* dpy = nullptr;
  Window win = 0;
  GC gc = nullptr;
  XImage* img = nullptr;
  Image fb;
  explicit Impl(Editor& e) : ed(e) {}
  static int mods(unsigned state) { return (state & ShiftMask ? kShift : 0) | (state & ControlMask ? kCtrl : 0); }
  void paint() {
    ed.render(fb);
    if (!img) {
      img = XCreateImage(dpy, DefaultVisual(dpy, DefaultScreen(dpy)), unsigned(DefaultDepth(dpy, DefaultScreen(dpy))),
                         ZPixmap, 0, nullptr, unsigned(fb.w), unsigned(fb.h), 32, 0);
      if (!img) return;
    }
    img->data = reinterpret_cast<char*>(fb.px.data());   // 0x00RRGGBB = 24-bit TrueColor, little endian
    XPutImage(dpy, win, gc, img, 0, 0, 0, 0, unsigned(fb.w), unsigned(fb.h));
    img->data = nullptr;
    XFlush(dpy);
  }
};

NativeWindow::NativeWindow(Editor& ed) : d_(new Impl(ed)) {}

NativeWindow::~NativeWindow() {
  if (!d_->dpy) return;
  if (d_->img) { d_->img->data = nullptr; XDestroyImage(d_->img); }
  if (d_->gc) XFreeGC(d_->dpy, d_->gc);
  if (d_->win) XDestroyWindow(d_->dpy, d_->win);
  XCloseDisplay(d_->dpy);
}

bool NativeWindow::open(uintptr_t parent) {
  d_->dpy = XOpenDisplay(nullptr);
  if (!d_->dpy) return false;
  const int w = d_->ed.width(), h = d_->ed.height();
  d_->win = XCreateSimpleWindow(d_->dpy, Window(parent), 0, 0, unsigned(w), unsigned(h), 0, 0, 0);
  XSelectInput(d_->dpy, d_->win, ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask);
  d_->gc = XCreateGC(d_->dpy, d_->win, 0, nullptr);
  XMapWindow(d_->dpy, d_->win);
  XFlush(d_->dpy);
  return true;
}

void NativeWindow::show(bool on) {
  if (!d_->dpy) return;
  if (on) XMapWindow(d_->dpy, d_->win); else XUnmapWindow(d_->dpy, d_->win);
  XFlush(d_->dpy);
}

int NativeWindow::fd() const { return d_->dpy ? ConnectionNumber(d_->dpy) : -1; }

void NativeWindow::pump() {
  if (!d_->dpy) return;
  Editor& ed = d_->ed;
  while (XPending(d_->dpy)) {
    XEvent e;
    XNextEvent(d_->dpy, &e);
    switch (e.type) {
      case ButtonPress:
        if (e.xbutton.button == 4 || e.xbutton.button == 5)
          ed.wheel(e.xbutton.x, e.xbutton.y, e.xbutton.button == 4 ? 1 : -1, Impl::mods(e.xbutton.state));
        else ed.mouseDown(e.xbutton.x, e.xbutton.y, int(e.xbutton.button), Impl::mods(e.xbutton.state));
        break;
      case ButtonRelease:
        if (e.xbutton.button != 4 && e.xbutton.button != 5)
          ed.mouseUp(e.xbutton.x, e.xbutton.y, int(e.xbutton.button), Impl::mods(e.xbutton.state));
        break;
      case MotionNotify: {
        XEvent n;   // only the latest motion matters
        while (XCheckTypedWindowEvent(d_->dpy, d_->win, MotionNotify, &n)) e = n;
        ed.mouseMove(e.xmotion.x, e.xmotion.y, Impl::mods(e.xmotion.state));
        break;
      }
      case LeaveNotify: ed.mouseLeave(); break;
      default: break;
    }
  }
  d_->paint();   // the synth changes underneath (automation, program changes): repaint every tick
}

}  // namespace oatmeal::gui
