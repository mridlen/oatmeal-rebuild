// Oatmeal rebuild GUI — macOS backend (see window.h): an NSView in the host's view, drawn from the Editor's 0x00RRGGBB
// framebuffer (= 32-bit little-endian xRGB) as a CGImage. The view class is created at runtime under a name unique to
// this module, so a CLAP and a VST3 copy (or two versions) loaded into one host never share an Objective-C class.
#include "window.h"
#import <Cocoa/Cocoa.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <cmath>
#include <cstdio>
#include "x87.h"

namespace oatmeal::gui {

struct NativeWindow::Impl {
  Editor& ed;
  NSView* view = nil;
  Image fb;
  double wheelAcc = 0;   // trackpad: precise deltas, one step per 16 points
  explicit Impl(Editor& e) : ed(e) {}
};

namespace {
const char* const kIvar = "oatImpl";

NativeWindow::Impl* implOf(id self) {
  Ivar iv = class_getInstanceVariable(object_getClass(self), kIvar);
  return iv ? static_cast<NativeWindow::Impl*>(*reinterpret_cast<void**>(reinterpret_cast<char*>((__bridge void*)self) + ivar_getOffset(iv)))
            : nullptr;
}
void setImpl(id self, NativeWindow::Impl* d) {
  Ivar iv = class_getInstanceVariable(object_getClass(self), kIvar);
  *reinterpret_cast<void**>(reinterpret_cast<char*>((__bridge void*)self) + ivar_getOffset(iv)) = d;
}
int mods(NSEvent* e) {
  const NSEventModifierFlags f = e.modifierFlags;
  return ((f & NSEventModifierFlagShift) ? kShift : 0) |
         ((f & (NSEventModifierFlagControl | NSEventModifierFlagCommand)) ? kCtrl : 0);   // Cmd = Ctrl, as usual on macOS
}
NSPoint at(id self, NSEvent* e) { return [(NSView*)self convertPoint:e.locationInWindow fromView:nil]; }   // flipped

BOOL isFlipped(id, SEL) { return YES; }
BOOL acceptsFirstMouse(id, SEL, NSEvent*) { return YES; }
void drawRect(id self, SEL, NSRect) {
  auto* d = implOf(self);
  if (!d) return;
  X87Extended fpu;
  d->ed.render(d->fb);
  const Image& fb = d->fb;
  CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
  CGDataProviderRef dp = CGDataProviderCreateWithData(nullptr, fb.px.data(), fb.px.size() * 4, nullptr);
  CGImageRef img = CGImageCreate(size_t(fb.w), size_t(fb.h), 8, 32, size_t(fb.w) * 4, cs,
                                 kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little, dp, nullptr, false,
                                 kCGRenderingIntentDefault);
  CGContextRef ctx = [NSGraphicsContext currentContext].CGContext;
  CGContextSaveGState(ctx);
  CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
  CGContextTranslateCTM(ctx, 0, fb.h);   // the view is flipped, CGImage drawing is not
  CGContextScaleCTM(ctx, 1, -1);
  CGContextDrawImage(ctx, CGRectMake(0, 0, fb.w, fb.h), img);
  CGContextRestoreGState(ctx);
  CGImageRelease(img);
  CGDataProviderRelease(dp);
  CGColorSpaceRelease(cs);
}
void down(id self, NSEvent* e, int button) {
  if (auto* d = implOf(self)) { X87Extended fpu; const NSPoint p = at(self, e); d->ed.mouseDown(int(p.x), int(p.y), button, mods(e)); [(NSView*)self setNeedsDisplay:YES]; }
}
void up(id self, NSEvent* e, int button) {
  if (auto* d = implOf(self)) { X87Extended fpu; const NSPoint p = at(self, e); d->ed.mouseUp(int(p.x), int(p.y), button, mods(e)); [(NSView*)self setNeedsDisplay:YES]; }
}
void moved(id self, SEL, NSEvent* e) {
  if (auto* d = implOf(self)) { X87Extended fpu; const NSPoint p = at(self, e); d->ed.mouseMove(int(p.x), int(p.y), mods(e)); [(NSView*)self setNeedsDisplay:YES]; }
}
void mouseDown(id self, SEL, NSEvent* e) {   // ctrl-click = right click (one-button mice / trackpads)
  down(self, e, (e.modifierFlags & NSEventModifierFlagControl) ? 3 : 1);
}
void mouseUp(id self, SEL, NSEvent* e) { up(self, e, (e.modifierFlags & NSEventModifierFlagControl) ? 3 : 1); }
void rightMouseDown(id self, SEL, NSEvent* e) { down(self, e, 3); }
void rightMouseUp(id self, SEL, NSEvent* e) { up(self, e, 3); }
void otherMouseDown(id self, SEL, NSEvent* e) { down(self, e, 2); }
void otherMouseUp(id self, SEL, NSEvent* e) { up(self, e, 2); }
void mouseExited(id self, SEL, NSEvent*) {
  if (auto* d = implOf(self)) { d->ed.mouseLeave(); [(NSView*)self setNeedsDisplay:YES]; }
}
void scrollWheel(id self, SEL, NSEvent* e) {
  auto* d = implOf(self);
  if (!d) return;
  X87Extended fpu;
  int steps = 0;
  if (e.hasPreciseScrollingDeltas) {
    d->wheelAcc += e.scrollingDeltaY;
    while (d->wheelAcc >= 16) { steps++; d->wheelAcc -= 16; }
    while (d->wheelAcc <= -16) { steps--; d->wheelAcc += 16; }
  } else {
    steps = e.scrollingDeltaY > 0 ? 1 : e.scrollingDeltaY < 0 ? -1 : 0;
  }
  const NSPoint p = at(self, e);
  for (int s = steps; s != 0; s += s > 0 ? -1 : 1) d->ed.wheel(int(p.x), int(p.y), s > 0 ? 1 : -1, mods(e));
  if (steps) [(NSView*)self setNeedsDisplay:YES];
}
void updateTrackingAreas(id self, SEL sel) {
  NSView* v = (NSView*)self;
  for (NSTrackingArea* t in [v.trackingAreas copy]) [v removeTrackingArea:t];
  [v addTrackingArea:[[NSTrackingArea alloc] initWithRect:v.bounds
                                                  options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited |
                                                          NSTrackingActiveAlways | NSTrackingInVisibleRect
                                                    owner:v
                                                 userInfo:nil]];
  struct objc_super sup = {self, [NSView class]};
  reinterpret_cast<void (*)(struct objc_super*, SEL)>(objc_msgSendSuper)(&sup, sel);
}

Class viewClass() {
  static Class cls = [] {
    char name[64];
    std::snprintf(name, sizeof name, "OatmealRebuildView_%p", reinterpret_cast<void*>(&viewClass));
    Class c = objc_allocateClassPair([NSView class], name, 0);
    class_addIvar(c, kIvar, sizeof(void*), alignof(void*), "^v");
    class_addMethod(c, @selector(isFlipped), (IMP)isFlipped, "c@:");
    class_addMethod(c, @selector(acceptsFirstMouse:), (IMP)acceptsFirstMouse, "c@:@");
    class_addMethod(c, @selector(drawRect:), (IMP)drawRect, "v@:{CGRect={CGPoint=dd}{CGSize=dd}}");
    class_addMethod(c, @selector(mouseDown:), (IMP)mouseDown, "v@:@");
    class_addMethod(c, @selector(mouseUp:), (IMP)mouseUp, "v@:@");
    class_addMethod(c, @selector(mouseDragged:), (IMP)moved, "v@:@");
    class_addMethod(c, @selector(mouseMoved:), (IMP)moved, "v@:@");
    class_addMethod(c, @selector(rightMouseDown:), (IMP)rightMouseDown, "v@:@");
    class_addMethod(c, @selector(rightMouseUp:), (IMP)rightMouseUp, "v@:@");
    class_addMethod(c, @selector(rightMouseDragged:), (IMP)moved, "v@:@");
    class_addMethod(c, @selector(otherMouseDown:), (IMP)otherMouseDown, "v@:@");
    class_addMethod(c, @selector(otherMouseUp:), (IMP)otherMouseUp, "v@:@");
    class_addMethod(c, @selector(otherMouseDragged:), (IMP)moved, "v@:@");
    class_addMethod(c, @selector(mouseExited:), (IMP)mouseExited, "v@:@");
    class_addMethod(c, @selector(scrollWheel:), (IMP)scrollWheel, "v@:@");
    class_addMethod(c, @selector(updateTrackingAreas), (IMP)updateTrackingAreas, "v@:");
    objc_registerClassPair(c);
    return c;
  }();
  return cls;
}
}  // namespace

NativeWindow::NativeWindow(Editor& ed) : d_(new Impl(ed)) {}

NativeWindow::~NativeWindow() {
  if (d_->view) {
    setImpl(d_->view, nullptr);
    [d_->view removeFromSuperview];
    d_->view = nil;
  }
}

bool NativeWindow::open(uintptr_t parent) {
  if (d_->view) return true;
  NSView* p = (__bridge NSView*)reinterpret_cast<void*>(parent);
  if (!p) return false;
  NSView* v = [[viewClass() alloc] initWithFrame:NSMakeRect(0, 0, d_->ed.width(), d_->ed.height())];
  setImpl(v, d_.get());
  [p addSubview:v];
  d_->view = v;
  return true;
}

void NativeWindow::show(bool on) {
  if (d_->view) [d_->view setHidden:on ? NO : YES];
}

int NativeWindow::fd() const { return -1; }

void NativeWindow::pump() {   // the synth changes underneath (automation, program changes): repaint every tick
  if (d_->view && !d_->view.hidden) [d_->view setNeedsDisplay:YES];
}

}  // namespace oatmeal::gui
