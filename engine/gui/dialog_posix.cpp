// Oatmeal rebuild GUI — dialogs via zenity / kdialog (see dialog.h; Windows: dialog_win32.cpp)
#include "dialog.h"
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstdlib>
#include <string>

extern char** environ;

namespace oatmeal::gui {

namespace {
bool have(const char* prog) {
  const char* path = std::getenv("PATH");
  std::string p = path ? path : "/usr/bin:/bin";
  size_t a = 0;
  while (a <= p.size()) {
    size_t b = p.find(':', a);
    if (b == std::string::npos) b = p.size();
    const std::string f = p.substr(a, b - a) + "/" + prog;
    if (access(f.c_str(), X_OK) == 0) return true;
    a = b + 1;
  }
  return false;
}
enum class Tool { None, Zenity, Kdialog };
Tool tool() {
  static const Tool t = have("zenity") ? Tool::Zenity : have("kdialog") ? Tool::Kdialog : Tool::None;
  return t;
}
std::string kdeFilter(const std::vector<Dialog::Filter>& f) {   // "*.omp *.fxp|Oatmeal patch\n*|All Files"
  std::string s;
  for (auto& x : f) s += (s.empty() ? "" : "\n") + x.pattern + "|" + x.name;
  return s;
}
}  // namespace

bool Dialog::busy() const { return pid_ > 0; }

Dialog::~Dialog() {
  if (pid_ > 0) { kill(pid_, SIGTERM); waitpid(pid_, nullptr, 0); }
  if (fd_ >= 0) close(fd_);
}

bool Dialog::run(const std::vector<std::string>& args) {
  if (pid_ > 0 || args.empty()) return false;
  int p[2];
  if (pipe(p)) return false;
  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, p[1], 1);
  posix_spawn_file_actions_addclose(&fa, p[0]);
  posix_spawn_file_actions_addclose(&fa, p[1]);
  std::vector<char*> av;
  for (auto& a : args) av.push_back(const_cast<char*>(a.c_str()));
  av.push_back(nullptr);
  pid_t pid;
  const int r = posix_spawnp(&pid, av[0], &fa, nullptr, av.data(), environ);
  posix_spawn_file_actions_destroy(&fa);
  close(p[1]);
  if (r != 0) { close(p[0]); return false; }
  fcntl(p[0], F_SETFL, fcntl(p[0], F_GETFL) | O_NONBLOCK);
  pid_ = pid; fd_ = p[0]; out_.clear();
  return true;
}

bool Dialog::poll(bool& ok, std::string& result) {
  if (pid_ <= 0) return false;
  char buf[512];
  for (ssize_t n; (n = read(fd_, buf, sizeof buf)) > 0;) out_.append(buf, size_t(n));
  int st = 0;
  if (waitpid(pid_, &st, WNOHANG) != pid_) return false;
  for (ssize_t n; (n = read(fd_, buf, sizeof buf)) > 0;) out_.append(buf, size_t(n));
  close(fd_); fd_ = -1; pid_ = -1;
  while (!out_.empty() && (out_.back() == '\n' || out_.back() == '\r')) out_.pop_back();
  ok = WIFEXITED(st) && WEXITSTATUS(st) == 0;
  result = out_;
  return true;
}

bool Dialog::openFile(const std::string& title, const std::vector<Filter>& f, const std::string& dir) {
  if (tool() == Tool::Zenity) {
    std::vector<std::string> a = {"zenity", "--file-selection", "--title=" + title};
    if (!dir.empty()) a.push_back("--filename=" + dir + "/");
    for (auto& x : f) a.push_back("--file-filter=" + x.name + " | " + x.pattern);
    return run(a);
  }
  if (tool() == Tool::Kdialog) return run({"kdialog", "--title", title, "--getopenfilename", dir.empty() ? "." : dir, kdeFilter(f)});
  return false;
}

bool Dialog::saveFile(const std::string& title, const std::vector<Filter>& f, const std::string& dir) {
  if (tool() == Tool::Zenity) {
    std::vector<std::string> a = {"zenity", "--file-selection", "--save", "--title=" + title};
    if (!dir.empty()) a.push_back("--filename=" + dir + "/");
    for (auto& x : f) a.push_back("--file-filter=" + x.name + " | " + x.pattern);
    return run(a);
  }
  if (tool() == Tool::Kdialog) return run({"kdialog", "--title", title, "--getsavefilename", dir.empty() ? "." : dir, kdeFilter(f)});
  return false;
}

bool Dialog::question(const std::string& title, const std::string& text) {
  if (tool() == Tool::Zenity) return run({"zenity", "--question", "--title=" + title, "--text=" + text});
  if (tool() == Tool::Kdialog) return run({"kdialog", "--title", title, "--yesno", text});
  return false;
}

bool Dialog::askNow(const std::string& title, const std::string& text) {
  Dialog d;
  if (!d.question(title, text)) return false;
  int st = 0;
  waitpid(d.pid_, &st, 0);
  d.pid_ = -1;
  return WIFEXITED(st) && WEXITSTATUS(st) == 0;
}

bool Dialog::message(const std::string& title, const std::string& text) {
  if (tool() == Tool::Zenity) return run({"zenity", "--info", "--no-markup", "--title=" + title, "--text=" + text});
  if (tool() == Tool::Kdialog) return run({"kdialog", "--title", title, "--msgbox", text});
  return false;
}

}  // namespace oatmeal::gui
