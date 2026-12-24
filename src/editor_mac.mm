// Keep legacy QuickDraw names out of the shared C++ declarations.
#define Rect QDRectLegacy
#define Pattern QDPatternLegacy
#define FontInfo QDFontInfoLegacy
#import <Cocoa/Cocoa.h>
#if defined(HEIST_AU_EDITOR)
#import <AudioToolbox/AUCocoaUIView.h>
#endif
#undef Rect
#undef Pattern
#undef FontInfo
#include "app.h"
#include <mutex>

struct MacEditor;
@interface HeistNativeView : NSView <NSDraggingSource>
@property(nonatomic, assign) MacEditor* owner;
@property(nonatomic, assign) BOOL controlClick;
@end

static NSString* NSStr(const char* s) { return s ? ([NSString stringWithUTF8String:s] ?: @"") : @""; }
// AppKit's modal loop can leave a plug-in host's floating editor as a stale
// key window. Restore the window that owned the keyboard before the dialog.
class DialogFocus {
  NSWindow* key = [NSApp.keyWindow retain];
  NSWindow* main = [NSApp.mainWindow retain];
  NSResponder* responder = [key.firstResponder retain];
  NSWindow* dialog;
public:
  explicit DialogFocus(NSWindow* w) : dialog(w) {}
  ~DialogFocus() {
    [dialog orderOut:nil];
    NSWindow* current = NSApp.keyWindow;
    if (NSApp.isActive && key && key != dialog && key.isVisible && key.canBecomeKeyWindow &&
        (!current || current == dialog || current == key || current == main)) {
      if (current != key) [key makeKeyWindow];
      if (key.firstResponder != responder && responder &&
          (![responder isKindOfClass:NSView.class] || [(NSView*)responder window] == key))
        [key makeFirstResponder:responder];
    }
    [responder release];
    [main release];
    [key release];
  }
};
static NSModalResponse RunFilePanel(NSSavePanel* panel) {
  DialogFocus focus(panel);
  return [panel runModal];
}
static NSModalResponse RunAlert(NSAlert* alert) {
  DialogFocus focus(alert.window);
  return [alert runModal];
}
static bool Pick(void*, bool save, const char* what, const char* ext, const char* dir, const char* name, Str* out) {
  NSSavePanel* panel = save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
  panel.title = NSStr(what);
  if (dir && *dir) panel.directoryURL = [NSURL fileURLWithPath:NSStr(dir) isDirectory:YES];
  if (ext && *ext) {
    panel.allowedFileTypes = [NSStr(ext) componentsSeparatedByString:@" "];
    panel.allowsOtherFileTypes = !save;
  }
  if (save && name && *name) panel.nameFieldStringValue = NSStr(name);
  if (RunFilePanel(panel) != NSModalResponseOK) return false;
  *out = panel.URL.fileSystemRepresentation;
  return true;
}
static bool FolderPick(void*, const char* title, const char* start, Str* out) {
  NSOpenPanel* p = [NSOpenPanel openPanel];
  p.title = NSStr(title);
  p.canChooseFiles = NO;
  p.canChooseDirectories = YES;
  if (start && *start) p.directoryURL = [NSURL fileURLWithPath:NSStr(start) isDirectory:YES];
  if (RunFilePanel(p) != NSModalResponseOK) return false;
  *out = p.URL.fileSystemRepresentation;
  return true;
}
static bool Ask(const char* title, const char* text, NSString* yes, NSString* no) {
  NSAlert* a = [[[NSAlert alloc] init] autorelease];
  a.messageText = NSStr(title);
  a.informativeText = NSStr(text);
  [a addButtonWithTitle:yes];
  [a addButtonWithTitle:no];
  return RunAlert(a) == NSAlertFirstButtonReturn;
}
static bool YesNo(void*, const char* t, const char* s) { return Ask(t, s, @"Yes", @"No"); }
static bool OkCancel(void*, const char* t, const char* s) { return Ask(t, s, @"OK", @"Cancel"); }
static bool Reveal(void*, const char* path) {
  [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[ [NSURL fileURLWithPath:NSStr(path)] ]];
  return true;
}
static void ClipSet(void*, const char* s) {
  NSPasteboard* p = [NSPasteboard generalPasteboard];
  [p clearContents];
  [p setString:NSStr(s) forType:NSPasteboardTypeString];
}
static bool ClipGet(void*, Str* out) {
  NSString* s = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
  if (!s) return false;
  *out = s.UTF8String;
  return true;
}

struct MacEditor : Editor {
  Plugin* p;
  App* app = nullptr;
  HeistNativeView* view = nil;
  std::recursive_mutex lock;
  bool rendering = false;
  int shownCursor = -1;
  NSCursor* custom[CURSOR_COUNT] = {};
  NSPoint motion{};
  void sizeView() {
    int cw = app->cv.w, ch = app->cv.h;
    w = App::DisplaySize(cw, app->settings.uiPct);
    h = App::DisplaySize(ch, app->settings.uiPct);
    [view setFrameSize:NSMakeSize(w, h)];
    [view setBounds:NSMakeRect(0, 0, cw, ch)];
    [view setNeedsDisplay:YES];
  }
  NSCursor* cursor() {
    int c = app->cursor;
    if (c == CURSOR_NONE && !app->in.down[0]) return NSCursor.arrowCursor;
    if (c == CURSOR_IBEAM) return NSCursor.IBeamCursor;
    if (c == CURSOR_CROSS) return NSCursor.crosshairCursor;
    if (c == CURSOR_NS) return NSCursor.resizeUpDownCursor;
    if (c == CURSOR_WE) return NSCursor.resizeLeftRightCursor;
    int index = CursorArtIndex(c);
    if (index < 0 && c != CURSOR_NONE && c != CURSOR_NWSE) return NSCursor.arrowCursor;
    if (custom[c]) return custom[c];
    // The grid has its own full-colour pencil. Convert straight ARGB to Cocoa's
    // premultiplied RGBA bitmap without relying on NSColor conversions.
    const CursorArgb* art32 = CursorArgbOf(c);
    int width = art32 ? art32->w : 24;
    int height = art32 ? art32->h : 24;
    auto rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil
                                                        pixelsWide:width
                                                        pixelsHigh:height
                                                     bitsPerSample:8
                                                   samplesPerPixel:4
                                                          hasAlpha:YES
                                                          isPlanar:NO
                                                    colorSpaceName:NSDeviceRGBColorSpace
                                                       bytesPerRow:width * 4
                                                      bitsPerPixel:32] autorelease];
    if (!rep.bitmapData) return NSCursor.arrowCursor;
    memset(rep.bitmapData, 0, height * rep.bytesPerRow);
    NSPoint hot = NSZeroPoint;
    if (art32) {
      hot = NSMakePoint(art32->hx, art32->hy);
      for (int i = 0; i < width * height; ++i) {
        u32 px = art32->px[i], a = px >> 24;
        auto* dst = rep.bitmapData + 4 * i;
        dst[0] = (((px >> 16) & 255) * a + 127) / 255;
        dst[1] = (((px >> 8) & 255) * a + 127) / 255;
        dst[2] = ((px & 255) * a + 127) / 255;
        dst[3] = a;
      }
    } else {
      // Write the monochrome cursor art into the same RGBA bitmap as the grid
      // pencil. AppKit's setColor conversion can leave device-RGB cursors
      // transparent when its cursor image is rasterized.
      auto pixel = [&](int x, int y, bool white) {
        auto* p = rep.bitmapData + y * rep.bytesPerRow + x * 4;
        p[0] = p[1] = p[2] = white ? 255 : 0;
        p[3] = 255;
      };
      if (index >= 0) {
        const auto& art = kCursorArt[index];
        hot = NSMakePoint(art.hx, art.hy);
        for (int y = 0; y < 24 && art.rows[y]; ++y)
          for (int x = 0; x < 24 && art.rows[y][x]; ++x) {
            const char ch = art.rows[y][x];
            if (ch != ' ') pixel(x, y, ch != '#');
          }
      } else if (c == CURSOR_NWSE) {
        hot = NSMakePoint(12, 12);
        for (int i = 5; i <= 19; ++i) {
          pixel(i, i, false);
          pixel(i + 1, i, true);
          if (i <= 10) for (int edge : {5, 19}) {
            const int j = edge == 5 ? i : 24 - i;
            pixel(edge, j, false);
            pixel(j, edge, false);
          }
        }
      }
    }
    NSImage* img = [[[NSImage alloc] initWithSize:NSMakeSize(width, height)] autorelease];
    [img addRepresentation:rep];
    return custom[c] = [[NSCursor alloc] initWithImage:img hotSpot:hot];
  }
  explicit MacEditor(Plugin* pl) : p(pl) { App::SavedSize(&w, &h); }
  ~MacEditor() override {
    close();
    for (auto c : custom) [c release];
    delete app;
  }
  bool open(void* parent) override {
    if (![NSThread isMainThread] || !parent) return false;
    close();
    if (!app) {
      app = new App(p);
      app->platform = this;
      app->fileDialog = Pick;
      app->folderDialog = FolderPick;
      app->askYesNo = YesNo;
      app->askOkCancel = OkCancel;
      app->revealFile = Reveal;
      app->clipSet = ClipSet;
      app->clipGet = ClipGet;
    }
    app->escHeld = [](void*) { return bool(CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, 53)); };
    app->openFileDialog = [](void* c, Str* out) {
      auto& title = ((MacEditor*)c)->app->openTitle;
      return Pick(c, false, title.empty() ? "Open audio" : title.c(), "wav aif aiff aifc rx2 rex rcy", "", "", out);
    };
    view = [[HeistNativeView alloc] initWithFrame:NSMakeRect(0, 0, app->cv.w, app->cv.h)];
    sizeView();
    view.owner = this;
    [view registerForDraggedTypes:@[ NSPasteboardTypeFileURL ]];
    [(NSView*)parent addSubview:view];
    NSRect screen = ([view.window screen] ?: [NSScreen mainScreen]).visibleFrame;
    if (screen.size.width > 0) {
      app->maxW = (int)screen.size.width;
      app->maxH = (int)screen.size.height;
    }
    app->firstFrame = true;
    app->presentNow = [](void* c) {
      auto* e = (MacEditor*)c;
      e->present(true);
    };
    idle();
    return true;
  }
  void close() override {
    if (view) {
      for (bool& button : app->in.down) button = false;
      app->in.osDrag = false;
      app->dragOutPath = "";
      shownCursor = -1;
      view.owner = nullptr;
      [view removeFromSuperview];
      [view release];
      view = nil;
    }
  }
  bool isOpen() override { return view != nil; }
  void hold(bool on) override {
    if (on)
      lock.lock();
    else
      lock.unlock();
  }
  void present(bool immediate) {
    if (!view) return;
    Rect bands[40];
    int count = app->cv.takeDirtyBands(bands, 40);
    for (int i = 0; i < count; ++i) {
      Rect r = bands[i];
      [view setNeedsDisplayInRect:NSMakeRect(r.x, r.y, r.w, r.h)];
    }
    if (immediate) [view displayIfNeeded];
  }
  void idle() override {
    if (![NSThread isMainThread] || !view || rendering) return;
    std::lock_guard<std::recursive_mutex> g(lock);
    rendering = true;
    bool resized = false;
    if (app->wantW > 0) {
      app->setSize(app->wantW, app->wantH);
      app->wantW = app->wantH = 0;
      sizeView();
      resized = true;
    }
    bool changed = app->frame();
    // Keep the host's responder for transport and shortcuts. Only claim the
    // keyboard while a Heist text field actually needs it.
    if (app->typingNow() && view.window.isKeyWindow && view.window.firstResponder != view)
      [view.window makeFirstResponder:view];
    else if (view.window.firstResponder == view && !app->typingNow())
      [view.window makeFirstResponder:nil];
    if (shownCursor != app->cursor) {
      shownCursor = app->cursor;
      if (view.window.isKeyWindow && NSPointInRect([view convertPoint:view.window.mouseLocationOutsideOfEventStream fromView:nil], view.visibleRect))
        [cursor() set];
    }
    if (changed || resized) present(false);
    if (!app->dragOutPath.empty() && NSApp.currentEvent.type == NSEventTypeLeftMouseDragged) {
      NSURL* url = [NSURL fileURLWithPath:NSStr(app->dragOutPath.c())];
      app->dragOutPath = "";
      auto item = [[[NSDraggingItem alloc] initWithPasteboardWriter:url] autorelease];
      NSPoint pt = [view convertPoint:NSApp.currentEvent.locationInWindow fromView:nil];
      [item setDraggingFrame:NSMakeRect(pt.x - 16, pt.y - 16, 32, 32)
                    contents:[[NSWorkspace sharedWorkspace] iconForFile:url.path]];
      [view beginDraggingSessionWithItems:@[ item ] event:NSApp.currentEvent source:view];
    }
    if (resized && p->hif) p->hif->sizeWindow(w, h);
    rendering = false;
  }
  bool key(int ch, int vk, int mods, bool down) override {
    if (!view || !app) return false;
    std::lock_guard<std::recursive_mutex> g(lock);
    bool used = app->hostKey(ch, vk, mods, down);
    return used;
  }
  void mouse(NSEvent* e, int b = -1, int state = 0) {
    if (!view) return;
    std::lock_guard<std::recursive_mutex> g(lock);
    Input& in = app->in;
    NSPoint pt = [view convertPoint:e.locationInWindow fromView:nil];
    if (app->cursor == CURSOR_NONE && e.type == NSEventTypeLeftMouseDragged) {
      motion.x += e.deltaX * app->cv.w / Max(1, w);
      motion.y += e.deltaY * app->cv.h / Max(1, h);
    } else
      motion = pt;
    in.setMouse((int)motion.x, (int)motion.y);
    NSEventModifierFlags m = e.modifierFlags;
    in.shift = (m & NSEventModifierFlagShift) != 0;
    in.ctrl = (m & (NSEventModifierFlagControl | NSEventModifierFlagCommand)) != 0;
    in.alt = (m & NSEventModifierFlagOption) != 0;
    if (b >= 0) {
      in.down[b] = state > 0;
      if (state > 0) {
        in.pressed[b] = true;
        if (b == 0 && e.clickCount == 2) in.dbl = true;
      } else
        in.released[b] = true;
    }
    in.any = true;
    idle();
    if (view && NSPointInRect(pt, view.bounds)) [cursor() set];
  }
};
@implementation HeistNativeView
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
  if (!self.owner || sender.draggingSource == self) return NSDragOperationNone;
  NSArray* urls = [sender.draggingPasteboard readObjectsForClasses:@[ [NSURL class] ]
                                                           options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}];
  if (!urls.count) return NSDragOperationNone;
  Input& in = self.owner->app->in;
  in.osDragPath = [(NSURL*)urls.firstObject fileSystemRepresentation];
  in.osDragCount = (int)urls.count;
  return [self draggingUpdated:sender];
}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
  if (!self.owner) return NSDragOperationNone;
  Input& in = self.owner->app->in;
  NSPoint pt = [self convertPoint:sender.draggingLocation fromView:nil];
  in.setMouse(pt.x, pt.y);
  in.osDrag = in.any = true;
  return NSDragOperationCopy;
}
- (void)draggingExited:(id<NSDraggingInfo>)sender {
  if (!self.owner) return;
  Input& in = self.owner->app->in;
  in.osDrag = false;
  in.any = true;
}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
  if (!self.owner) return NO;
  NSArray* urls = [sender.draggingPasteboard readObjectsForClasses:@[ [NSURL class] ]
                                                           options:@{NSPasteboardURLReadingFileURLsOnlyKey : @YES}];
  [self draggingUpdated:sender];
  Input& in = self.owner->app->in;
  in.dropX = in.mx;
  in.dropY = in.my;
  for (NSURL* url in urls) in.drops.add() = url.fileSystemRepresentation;
  in.osDrag = false;
  self.owner->idle();
  return urls.count > 0;
}
- (NSDragOperation)draggingSession:(NSDraggingSession*)session
    sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
  return NSDragOperationCopy;
}
- (void)draggingSession:(NSDraggingSession*)session endedAtPoint:(NSPoint)pt operation:(NSDragOperation)op {
  if (!self.owner) return;
  Input& in = self.owner->app->in;
  in.down[0] = false;
  in.released[0] = in.any = true;
}
- (void)cursorUpdate:(NSEvent*)event {
  if (self.owner) [self.owner->cursor() set];
}
- (void)mouseEntered:(NSEvent*)event {
  if (self.owner) self.owner->mouse(event);
}
- (BOOL)isFlipped {
  return YES;
}
- (BOOL)isOpaque {
  return YES;
}
- (BOOL)acceptsFirstResponder {
  return self.owner && self.owner->app->typingNow();
}
- (BOOL)acceptsFirstMouse:(NSEvent*)e {
  return YES;
}
- (void)updateTrackingAreas {
  for (NSTrackingArea* a in [self trackingAreas]) [self removeTrackingArea:a];
  NSTrackingArea* a = [[[NSTrackingArea alloc] initWithRect:NSZeroRect
                                                    options:NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved |
                                                            NSTrackingActiveInActiveApp | NSTrackingCursorUpdate | NSTrackingInVisibleRect
                                                      owner:self
                                                   userInfo:nil] autorelease];
  [self addTrackingArea:a];
  [super updateTrackingAreas];
}
- (void)drawRect:(NSRect)dirty {
  (void)dirty;
  auto* e = self.owner;
  if (!e || !e->app) return;
  std::lock_guard<std::recursive_mutex> g(e->lock);
  Canvas& c = e->app->cv;
  if (!c.px || !c.w || !c.h) return;
  CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGDataProviderRef data = CGDataProviderCreateWithData(nullptr, c.px, (size_t)c.w * c.h * 4, nullptr);
  CGImageRef img = CGImageCreate(c.w, c.h, 8, 32, c.w * 4, cs, kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little,
                                 data, nullptr, false, kCGRenderingIntentDefault);
  if (img) {
    CGContextRef ctx = [[NSGraphicsContext currentContext] CGContext];
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, 0, self.bounds.size.height);
    CGContextScaleCTM(ctx, 1, -1);
    CGContextSetInterpolationQuality(ctx, e->app->settings.uiPct < 100 ? kCGInterpolationMedium : kCGInterpolationNone);
    CGContextDrawImage(ctx, CGRectMake(0, 0, self.bounds.size.width, self.bounds.size.height), img);
    CGContextRestoreGState(ctx);
    CGImageRelease(img);
  }
  CGDataProviderRelease(data);
  CGColorSpaceRelease(cs);
}
- (void)mouseDown:(NSEvent*)e {
  self.controlClick = (e.modifierFlags & NSEventModifierFlagControl) != 0;
  if (self.owner) self.owner->mouse(e, self.controlClick ? 1 : 0, 1);
}
- (void)mouseUp:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e, self.controlClick ? 1 : 0, -1);
  self.controlClick = NO;
}
- (void)rightMouseDown:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e, 1, 1);
}
- (void)rightMouseUp:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e, 1, -1);
}
- (void)otherMouseDown:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e, 2, 1);
}
- (void)otherMouseUp:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e, 2, -1);
}
- (void)mouseMoved:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e);
}
- (void)mouseDragged:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e);
}
- (void)rightMouseDragged:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e);
}
- (void)otherMouseDragged:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e);
}
- (void)mouseExited:(NSEvent*)ev {
  auto* e = self.owner;
  if (e && !e->app->in.down[0] && !e->app->in.down[1]) {
    e->app->in.mx = e->app->in.my = -10000;
    e->app->in.any = true;
  }
}
- (void)scrollWheel:(NSEvent*)ev {
  auto* e = self.owner;
  if (!e) return;
  std::lock_guard<std::recursive_mutex> g(e->lock);
  float div = ev.hasPreciseScrollingDeltas ? 10.f : 1.f;
  // Keep a Magic Mouse swipe on its initial axis even if the finger drifts.
  // Unphased wheel events still choose their direction independently.
  auto& axis = e->app->in.slicerAxis;
  if (ev.phase == NSEventPhaseBegan || (ev.phase == NSEventPhaseNone && ev.momentumPhase == NSEventPhaseNone))
    axis = Input::AxisAuto;
  if (axis == Input::AxisAuto && (ev.phase == NSEventPhaseBegan || ev.phase == NSEventPhaseChanged) &&
      (ev.scrollingDeltaX || ev.scrollingDeltaY))
    axis = fabs(ev.scrollingDeltaX) > fabs(ev.scrollingDeltaY) ? Input::AxisPan : Input::AxisZoom;
  e->app->in.waveWheelScale = ev.momentumPhase != NSEventPhaseNone ? 0.f : ev.hasPreciseScrollingDeltas ? 0.25f : 1.f;
  // Express gestures as up/right movement regardless of macOS's natural
  // scrolling preference. Wheel notches retain their usual up-positive sign.
  const bool natural = ev.isDirectionInvertedFromDevice;
  const float dy = ev.hasPreciseScrollingDeltas && natural ? -ev.scrollingDeltaY : ev.scrollingDeltaY;
  const float dx = ev.hasPreciseScrollingDeltas && !natural ? -ev.scrollingDeltaX : ev.scrollingDeltaX;
  e->app->in.wheel += dy / div;
  e->app->in.hwheel += dx / div;
  e->mouse(ev);
}
- (BOOL)handlePatternShortcut:(NSEvent*)ev {
  auto* e = self.owner;
  auto mods = ev.modifierFlags;
  if (!e || e->rendering || (self.window.firstResponder != self && !self.window.isKeyWindow) || !(mods & NSEventModifierFlagCommand) ||
      (mods & (NSEventModifierFlagOption | NSEventModifierFlagControl))) return NO;
  NSString* chars = ev.charactersIgnoringModifiers.lowercaseString;
  if (chars.length != 1) return NO;
  std::lock_guard<std::recursive_mutex> g(e->lock);
  if (!e->app->patternShortcut([chars characterAtIndex:0], mods & NSEventModifierFlagShift, ev.isARepeat)) return NO;
  e->idle();
  return YES;
}
- (BOOL)performKeyEquivalent:(NSEvent*)ev {
  if ([self handlePatternShortcut:ev]) return YES;
  if (self.owner && self.window.firstResponder == self && self.owner->app->typingNow() &&
      (ev.modifierFlags & NSEventModifierFlagCommand) && ev.charactersIgnoringModifiers.length == 1 &&
      [@"acvx" containsString:ev.charactersIgnoringModifiers.lowercaseString]) {
    [self keyDown:ev];
    return YES;
  }
  return [super performKeyEquivalent:ev];
}
- (void)keyDown:(NSEvent*)ev {
  if ([self handlePatternShortcut:ev]) return;
  auto* e = self.owner;
  if (!e) {
    [super keyDown:ev];
    return;
  }
  if ((ev.modifierFlags & NSEventModifierFlagCommand) && !e->app->typingNow()) {
    [super keyDown:ev];
    return;
  }
  NSString* chars = ev.characters;
  int ch = chars.length ? [chars characterAtIndex:0] : 0;
  if (ch == ' ' && e->app->keyRoute(KEY_SPACE) == App::KEYS_HOST) {
    // Let the host's responder chain see transport keys immediately.
    [super keyDown:ev];
    return;
  }
  int vk = 0;
  switch (ch) {
    case NSUpArrowFunctionKey:
      vk = 12;
      break;
    case NSDownArrowFunctionKey:
      vk = 14;
      break;
    case NSLeftArrowFunctionKey:
      vk = 11;
      break;
    case NSRightArrowFunctionKey:
      vk = 13;
      break;
    case NSDeleteFunctionKey:
      vk = 22;
      break;
    case NSHomeFunctionKey:
      vk = 10;
      break;
    case NSEndFunctionKey:
      vk = 9;
      break;
    case NSPageUpFunctionKey:
      vk = 15;
      break;
    case NSPageDownFunctionKey:
      vk = 16;
      break;
    case NSEnterCharacter:
      vk = 4;
      break;
    case 127:
      vk = 1;
      break;
  }
  auto m = ev.modifierFlags;
  int mods = ((m & NSEventModifierFlagShift) ? 1 : 0) | ((m & NSEventModifierFlagOption) ? 2 : 0) |
             ((m & NSEventModifierFlagControl) ? 4 : 0) | ((m & NSEventModifierFlagCommand) ? 8 : 0);
  if (mods & 12) {
    NSString* raw = ev.charactersIgnoringModifiers;
    if (raw.length) ch = [raw characterAtIndex:0];
  }
  bool used = e->key(ch, vk, mods, true);
  e->idle();
  if (!used) [super keyDown:ev];
}
@end
#if defined(HEIST_AU_EDITOR)
// AUv2 hosts discover a Cocoa editor through a small factory object. The
// shared MacEditor is embedded into a container so the same editor used by
// VST3/CLAP is presented by Audio Units as well.
extern "C" bool HeistAUOpenEditor(AudioUnit, void*, void (*)(void*, int, int));
extern "C" void HeistAUCloseEditor(AudioUnit, void*);
extern "C" void HeistAUIdleEditor(AudioUnit, void*);
#if defined(HEIST_AU_DIAGNOSTICS)
extern "C" NSString* HeistAUDiagnosticReport(AudioUnit);
static constexpr CGFloat kDiagnosticBarHeight = 32;
#endif
@interface HeistAUViewContainer : NSView {
  AudioUnit _unit;
  NSTimer* _timer;
#if defined(HEIST_AU_DIAGNOSTICS)
  NSButton* _exportButton;
#endif
}
- (BOOL)attachUnit:(AudioUnit)unit;
#if defined(HEIST_AU_DIAGNOSTICS)
- (void)resizeEditorWidth:(int)width height:(int)height;
- (void)exportDiagnostics:(id)sender;
#endif
@end
@implementation HeistAUViewContainer
#if defined(HEIST_AU_DIAGNOSTICS)
- (void)resizeEditorWidth:(int)width height:(int)height {
  [self setFrameSize:NSMakeSize(width, height + kDiagnosticBarHeight)];
  if (_exportButton) [_exportButton setFrame:NSMakeRect(8, height + 3, 210, 26)];
}
- (void)exportDiagnostics:(id)sender {
  (void)sender;
  NSString* report = _unit ? HeistAUDiagnosticReport(_unit) : nil;
  if (!report) { NSBeep(); return; }
  NSSavePanel* panel = [NSSavePanel savePanel];
  panel.title = @"Save Heist AU diagnostic report";
  panel.nameFieldStringValue = @"Heist-AU-Diagnostics.txt";
  panel.allowedFileTypes = @[@"txt"];
  if (RunFilePanel(panel) != NSModalResponseOK) return;
  NSError* error = nil;
  if (![report writeToURL:panel.URL atomically:YES encoding:NSUTF8StringEncoding error:&error]) {
    NSAlert* alert = [NSAlert alertWithError:error];
    RunAlert(alert);
  }
}
#endif
- (BOOL)attachUnit:(AudioUnit)unit {
  if (!HeistAUOpenEditor(unit, self, [](void* owner, int w, int h) {
#if defined(HEIST_AU_DIAGNOSTICS)
    [(HeistAUViewContainer*)owner resizeEditorWidth:w height:h];
#else
    [(NSView*)owner setFrameSize:NSMakeSize(w, h)];
#endif
  })) return NO;
  _unit = unit;
#if defined(HEIST_AU_DIAGNOSTICS)
  _exportButton = [NSButton buttonWithTitle:@"Export AU Diagnostic Report…" target:self action:@selector(exportDiagnostics:)];
  [_exportButton setFrame:NSMakeRect(8, self.bounds.size.height - kDiagnosticBarHeight + 3, 210, 26)];
  [self addSubview:_exportButton];
#endif
  return YES;
}
- (void)viewDidMoveToWindow {
  [super viewDidMoveToWindow];
  [_timer invalidate];
  _timer = nil;
  if (self.window && _unit) {
    // The timer does not own the view. Invalidate it on detach and dealloc.
    void* owner = self;
    AudioUnit unit = _unit;
    _timer = [NSTimer timerWithTimeInterval:1.0 / 30.0 repeats:YES block:^(NSTimer*) {
      HeistAUIdleEditor(unit, owner);
    }];
    [[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];
  }
}
- (void)dealloc {
  [_timer invalidate];
  if (_unit) HeistAUCloseEditor(_unit, self);
  [super dealloc];
}
@end

@interface HeistAUCocoaViewFactory : NSObject <AUCocoaUIBase>
@end
@implementation HeistAUCocoaViewFactory
- (unsigned)interfaceVersion { return 0; }
- (NSView*)uiViewForAudioUnit:(AudioUnit)audioUnit withSize:(NSSize)preferredSize {
  if (preferredSize.width < 100) preferredSize.width = 1100;
  if (preferredSize.height < 100) preferredSize.height = 700;
  HeistAUViewContainer* container = [[[HeistAUViewContainer alloc] initWithFrame:NSMakeRect(0, 0, preferredSize.width, preferredSize.height)] autorelease];
  return [container attachUnit:audioUnit] ? container : nil;
}
@end
#endif

Editor* CreateEditor(Plugin* p) { return new MacEditor(p); }

bool MacShowEditor(Editor* editor, bool show) {
  if (!editor || !editor->isOpen()) return false;
  auto* e = static_cast<MacEditor*>(editor);
  [e->view setHidden:!show];
  return true;
}
