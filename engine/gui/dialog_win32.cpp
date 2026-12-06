// Oatmeal rebuild GUI — dialogs on Windows (see dialog.h): GetOpenFileName / GetSaveFileName / MessageBox, modal to the
// active (host) window like the original's. Paths are returned as UTF-8.
#include "dialog.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>

namespace oatmeal::gui {

namespace {
std::wstring wide(const std::string& s) {
  if (s.empty()) return {};
  std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
  return w;
}
std::string utf8(const wchar_t* w) {
  const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  if (n <= 1) return {};
  std::string s(size_t(n - 1), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
  return s;
}
std::wstring filterString(const std::vector<Dialog::Filter>& f) {   // "Name\0*.a;*.b\0...\0\0"
  std::wstring s;
  for (auto& x : f) {
    std::string pat = x.pattern;
    for (size_t i = 0; (i = pat.find(' ', i)) != std::string::npos;) pat[i] = ';';
    if (pat == "*") pat = "*.*";
    s += wide(x.name) + L'\0' + wide(pat) + L'\0';
  }
  return s + L'\0';
}
std::wstring winPath(const std::string& p) {
  std::wstring w = wide(p);
  for (auto& c : w) if (c == L'/') c = L'\\';
  return w;
}
bool fileDialog(bool save, const std::string& title, const std::vector<Dialog::Filter>& f, const std::string& dir,
                std::string& out) {
  wchar_t buf[MAX_PATH * 4] = {};
  const std::wstring t = wide(title), flt = filterString(f), d = winPath(dir);
  OPENFILENAMEW o{};
  o.lStructSize = sizeof o;
  o.hwndOwner = GetActiveWindow();
  o.lpstrFilter = flt.c_str();
  o.nFilterIndex = 1;
  o.lpstrFile = buf;
  o.nMaxFile = DWORD(sizeof buf / sizeof buf[0]);
  o.lpstrInitialDir = d.empty() ? nullptr : d.c_str();
  o.lpstrTitle = t.c_str();
  o.Flags = OFN_NOCHANGEDIR | OFN_EXPLORER | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST);
  const BOOL ok = save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
  if (ok) out = utf8(buf);
  return ok != FALSE;
}
}  // namespace

bool Dialog::busy() const { return false; }   // modal: never in progress between calls
Dialog::~Dialog() = default;

bool Dialog::poll(bool& ok, std::string& result) {
  if (!pending_) return false;
  pending_ = false;
  ok = ok_;
  result = out_;
  return true;
}

bool Dialog::openFile(const std::string& title, const std::vector<Filter>& f, const std::string& dir) {
  out_.clear();
  ok_ = fileDialog(false, title, f, dir, out_);
  return pending_ = true;
}

bool Dialog::saveFile(const std::string& title, const std::vector<Filter>& f, const std::string& dir) {
  out_.clear();
  ok_ = fileDialog(true, title, f, dir, out_);
  return pending_ = true;
}

bool Dialog::question(const std::string& title, const std::string& text) {
  out_.clear();
  ok_ = MessageBoxW(GetActiveWindow(), wide(text).c_str(), wide(title).c_str(), MB_YESNO | MB_ICONQUESTION) == IDYES;
  return pending_ = true;
}

bool Dialog::askNow(const std::string& title, const std::string& text) {
  return MessageBoxW(GetActiveWindow(), wide(text).c_str(), wide(title).c_str(), MB_YESNO | MB_ICONQUESTION) == IDYES;
}

bool Dialog::message(const std::string& title, const std::string& text) {
  out_.clear();
  MessageBoxW(GetActiveWindow(), wide(text).c_str(), wide(title).c_str(), MB_OK);
  ok_ = true;
  return pending_ = true;
}

}  // namespace oatmeal::gui
