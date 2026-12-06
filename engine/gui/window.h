// Oatmeal rebuild GUI — the native child window showing an Editor inside the host's window. No event thread: the owner
// calls pump() regularly from the GUI (main) thread (CLAP timer), which repaints (X11: also handles the events; Win32:
// the host's message loop delivers them). Backends: window_x11.cpp, window_win32.cpp.
#pragma once
#include <cstdint>
#include <memory>
#include "editor.h"

namespace oatmeal::gui {

class NativeWindow {
 public:
  explicit NativeWindow(Editor& ed);
  ~NativeWindow();
  bool open(uintptr_t parentWindow);       // X11: XID of the host's window; Win32: its HWND
  void show(bool on);
  void pump();                             // handle pending events, repaint
  int fd() const;                          // X connection (for hosts with posix fd support), -1 if not open
  struct Impl;   // (backend-defined)
 private:
  std::unique_ptr<Impl> d_;
};

}  // namespace oatmeal::gui
