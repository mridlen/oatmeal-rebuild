// Oatmeal rebuild GUI — native dialogs without a toolkit: file open/save, yes/no question, message box. Linux runs
// zenity (or kdialog) as a child process; poll() from the GUI timer, so the host's UI never blocks. Windows uses the
// common dialogs / MessageBox, macOS NSOpenPanel / NSSavePanel / NSAlert, modal like the original (dialog_win32.cpp,
// dialog_cocoa.mm); poll() then reports the result.
#pragma once
#include <string>
#include <vector>

namespace oatmeal::gui {

class Dialog {
 public:
  struct Filter { std::string name, pattern; };   // pattern: "*.omp *.fxp"
  ~Dialog();
  bool busy() const;
  // each returns false if no dialog program could be started (or one is already open)
  bool openFile(const std::string& title, const std::vector<Filter>& filters, const std::string& dir);
  bool saveFile(const std::string& title, const std::vector<Filter>& filters, const std::string& dir);
  bool question(const std::string& title, const std::string& text);
  bool message(const std::string& title, const std::string& text);
  // a yes/no question that blocks until answered (false if no dialog program): for the random patch generator's rare
  // questions, modal like the original's MessageBox
  static bool askNow(const std::string& title, const std::string& text);
  // true once the dialog has closed: ok = accepted (file chosen / yes / closed), result = chosen path
  bool poll(bool& ok, std::string& result);

 private:
#if defined(_WIN32) || defined(__APPLE__)   // modal
  bool pending_ = false, ok_ = false;
  std::string out_;
#else
  bool run(const std::vector<std::string>& argv);
  int pid_ = -1, fd_ = -1;
  std::string out_;
#endif
};

}  // namespace oatmeal::gui
