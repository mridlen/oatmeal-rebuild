// Oatmeal rebuild GUI — dialogs on macOS (see dialog.h): NSOpenPanel / NSSavePanel / NSAlert, run modally like the
// original's. Paths are returned as UTF-8 (POSIX paths).
#include "dialog.h"
#import <Cocoa/Cocoa.h>

namespace oatmeal::gui {

namespace {
NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }

// "*.omp *.fxp" -> @[@"omp", @"fxp"]; nil (= any file) if a filter is "*"
NSArray<NSString*>* extensions(const std::vector<Dialog::Filter>& f) {
  if (f.empty()) return nil;
  NSMutableArray<NSString*>* out = [NSMutableArray array];
  std::string p = f[0].pattern + " ";
  for (size_t a = 0, b; (b = p.find(' ', a)) != std::string::npos; a = b + 1) {
    std::string t = p.substr(a, b - a);
    if (t == "*" || t == "*.*") return nil;
    if (t.rfind("*.", 0) == 0) [out addObject:ns(t.substr(2))];
  }
  return out.count ? out : nil;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"   // allowedFileTypes: still the simplest filter on 10.13+
bool fileDialog(bool save, const std::string& title, const std::vector<Dialog::Filter>& f, const std::string& dir,
                std::string& out) {
  @autoreleasepool {
    NSSavePanel* panel = save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
    panel.title = ns(title);
    panel.message = ns(title);
    if (!dir.empty()) panel.directoryURL = [NSURL fileURLWithPath:ns(dir) isDirectory:YES];
    if (save) {
      panel.allowsOtherFileTypes = YES;   // .omp or .fxp / .omb or .fxb: the plugin picks the format by extension
      panel.extensionHidden = NO;
    } else {
      NSOpenPanel* o = (NSOpenPanel*)panel;
      o.canChooseFiles = YES;
      o.canChooseDirectories = NO;
      o.allowsMultipleSelection = NO;
      o.allowedFileTypes = extensions(f);
    }
    if ([panel runModal] != NSModalResponseOK || !panel.URL) return false;
    out = panel.URL.path.UTF8String;
    return true;
  }
}
#pragma clang diagnostic pop

bool alert(const std::string& title, const std::string& text, bool yesNo) {
  @autoreleasepool {
    NSAlert* a = [[NSAlert alloc] init];
    a.messageText = ns(title);
    a.informativeText = ns(text);
    if (yesNo) {
      [a addButtonWithTitle:@"Yes"];
      [a addButtonWithTitle:@"No"];
    } else {
      [a addButtonWithTitle:@"OK"];
    }
    return [a runModal] == NSAlertFirstButtonReturn;
  }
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
  ok_ = alert(title, text, true);
  return pending_ = true;
}

bool Dialog::askNow(const std::string& title, const std::string& text) { return alert(title, text, true); }

bool Dialog::message(const std::string& title, const std::string& text) {
  out_.clear();
  alert(title, text, false);
  ok_ = true;
  return pending_ = true;
}

}  // namespace oatmeal::gui
