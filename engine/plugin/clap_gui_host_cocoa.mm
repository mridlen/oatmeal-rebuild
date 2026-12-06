// clap_gui_test on macOS: the host side (a window whose content view is the CLAP parent; events go straight to the
// plugin's view; screenshots via cacheDisplayInRect). Plain C++ interface, see clap_gui_test.cpp.
#import <Cocoa/Cocoa.h>
#include <cstdint>

static NSWindow* gWin;

void* macOpen(uint32_t w, uint32_t h) {
  [NSApplication sharedApplication];
  [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
  gWin = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, w, h)
                                     styleMask:NSWindowStyleMaskTitled
                                       backing:NSBackingStoreBuffered
                                         defer:NO];
  [gWin makeKeyAndOrderFront:nil];
  return (__bridge void*)gWin.contentView;
}

void* macFirstChild(void* parent) {
  NSView* p = (__bridge NSView*)parent;
  return p.subviews.count ? (__bridge void*)p.subviews[0] : nullptr;
}

void macSync() { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.005]]; }

void macSend(void* child, int type, int x, int y, unsigned button, bool held) {   // type 0 press, 1 release, 2 motion
  NSView* v = (__bridge NSView*)child;
  const NSPoint inWin = [v convertPoint:NSMakePoint(x, y) toView:nil];
  NSEventType t;
  SEL sel;
  if (type == 2) {
    t = held ? NSEventTypeLeftMouseDragged : NSEventTypeMouseMoved;
    sel = held ? @selector(mouseDragged:) : @selector(mouseMoved:);
  } else if (button == 3) {
    t = type == 0 ? NSEventTypeRightMouseDown : NSEventTypeRightMouseUp;
    sel = type == 0 ? @selector(rightMouseDown:) : @selector(rightMouseUp:);
  } else {
    t = type == 0 ? NSEventTypeLeftMouseDown : NSEventTypeLeftMouseUp;
    sel = type == 0 ? @selector(mouseDown:) : @selector(mouseUp:);
  }
  NSEvent* e = [NSEvent mouseEventWithType:t location:inWin modifierFlags:0 timestamp:0 windowNumber:v.window.windowNumber
                                   context:nil eventNumber:0 clickCount:1 pressure:held || type == 0 ? 1 : 0];
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-performSelector-leaks"
  [v performSelector:sel withObject:e];
#pragma clang diagnostic pop
}

bool macGrab(void* child, uint32_t w, uint32_t h, uint32_t* px) {   // 0x00RRGGBB, w*h
  NSView* v = (__bridge NSView*)child;
  NSBitmapImageRep* rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
  if (!rep) return false;
  [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
  const double sx = double(rep.pixelsWide) / w, sy = double(rep.pixelsHigh) / h;   // Retina: 2x
  for (uint32_t y = 0; y < h; y++)
    for (uint32_t x = 0; x < w; x++) {
      NSColor* c = [[rep colorAtX:NSInteger(x * sx) y:NSInteger(y * sy)] colorUsingColorSpace:NSColorSpace.deviceRGBColorSpace];
      const auto q = [](CGFloat f) { return uint32_t(f * 255 + 0.5) & 0xff; };
      px[y * w + x] = c ? q(c.redComponent) << 16 | q(c.greenComponent) << 8 | q(c.blueComponent) : 0;
    }
  return true;
}
