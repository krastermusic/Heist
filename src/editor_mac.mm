// Keep legacy QuickDraw names out of the shared C++ declarations.
#define Rect QDRectLegacy
#define Pattern QDPatternLegacy
#define FontInfo QDFontInfoLegacy
#import <Cocoa/Cocoa.h>
#undef Rect
#undef Pattern
#undef FontInfo
#include "app.h"
#include <mutex>

struct MacEditor;
@interface HeistNativeView : NSView <NSDraggingSource>
@property(nonatomic, assign) MacEditor* owner;
@end

static NSString* NSStr(const char* s) { return s ? ([NSString stringWithUTF8String:s] ?: @"") : @""; }
static bool Pick(void*, bool save, const char* what, const char* ext, const char* dir, const char* name, Str* out) {
  NSSavePanel* panel = save ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
  panel.title = NSStr(what);
  if (dir && *dir) panel.directoryURL = [NSURL fileURLWithPath:NSStr(dir) isDirectory:YES];
  if (ext && *ext) {
    panel.allowedFileTypes = [NSStr(ext) componentsSeparatedByString:@" "];
    panel.allowsOtherFileTypes = !save;
  }
  if (save && name && *name) panel.nameFieldStringValue = NSStr(name);
  if ([panel runModal] != NSModalResponseOK) return false;
  *out = panel.URL.fileSystemRepresentation;
  return true;
}
static bool FolderPick(void*, const char* title, const char* start, Str* out) {
  NSOpenPanel* p = [NSOpenPanel openPanel];
  p.title = NSStr(title);
  p.canChooseFiles = NO;
  p.canChooseDirectories = YES;
  if (start && *start) p.directoryURL = [NSURL fileURLWithPath:NSStr(start) isDirectory:YES];
  if ([p runModal] != NSModalResponseOK) return false;
  *out = p.URL.fileSystemRepresentation;
  return true;
}
static bool Ask(const char* title, const char* text, NSString* yes, NSString* no) {
  NSAlert* a = [[[NSAlert alloc] init] autorelease];
  a.messageText = NSStr(title);
  a.informativeText = NSStr(text);
  [a addButtonWithTitle:yes];
  [a addButtonWithTitle:no];
  return [a runModal] == NSAlertFirstButtonReturn;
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
  NSCursor* cursor() {
    int c = app->cursor;
    if (c == CURSOR_IBEAM) return NSCursor.IBeamCursor;
    if (c == CURSOR_NS) return NSCursor.resizeUpDownCursor;
    if (c == CURSOR_WE) return NSCursor.resizeLeftRightCursor;
    int index = CursorArtIndex(c);
    if (index < 0 && c != CURSOR_NONE && c != CURSOR_NWSE) return NSCursor.arrowCursor;
    if (custom[c]) return custom[c];
    auto rep = [[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil
                                                        pixelsWide:24
                                                        pixelsHigh:24
                                                     bitsPerSample:8
                                                   samplesPerPixel:4
                                                          hasAlpha:YES
                                                          isPlanar:NO
                                                    colorSpaceName:NSDeviceRGBColorSpace
                                                       bytesPerRow:96
                                                      bitsPerPixel:32] autorelease];
    memset(rep.bitmapData, 0, 24 * 96);
    NSPoint hot = NSZeroPoint;
    if (index >= 0) {
      auto& art = kCursorArt[index];
      hot = NSMakePoint(art.hx, art.hy);
      for (int y = 0; y < 24 && art.rows[y]; ++y)
        for (int x = 0; x < 24 && art.rows[y][x]; ++x) {
          char ch = art.rows[y][x];
          if (ch != ' ') [rep setColor:ch == '#' ? NSColor.blackColor : NSColor.whiteColor atX:x y:y];
        }
    } else if (c == CURSOR_NWSE) {
      hot = NSMakePoint(12, 12);
      for (int i = 5; i <= 19; i++) {
        [rep setColor:NSColor.blackColor atX:i y:i];
        [rep setColor:NSColor.whiteColor atX:i + 1 y:i];
        if (i <= 10)
          for (int edge : {5, 19}) {
            int j = edge == 5 ? i : 24 - i;
            [rep setColor:NSColor.blackColor atX:edge y:j];
            [rep setColor:NSColor.blackColor atX:j y:edge];
          }
      }
    }
    NSImage* img = [[[NSImage alloc] initWithSize:NSMakeSize(24, 24)] autorelease];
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
    w = app->cv.w;
    h = app->cv.h;
    view = [[HeistNativeView alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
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
      w = app->cv.w;
      h = app->cv.h;
      [view setFrameSize:NSMakeSize(w, h)];
      resized = true;
    }
    bool changed = app->frame();
    if (shownCursor != app->cursor) {
      shownCursor = app->cursor;
      [view.window invalidateCursorRectsForView:view];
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
      motion.x += e.deltaX;
      motion.y += e.deltaY;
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
- (void)resetCursorRects {
  if (self.owner) [self addCursorRect:self.bounds cursor:self.owner->cursor()];
}
- (BOOL)isFlipped {
  return YES;
}
- (BOOL)isOpaque {
  return YES;
}
- (BOOL)acceptsFirstResponder {
  return YES;
}
- (BOOL)acceptsFirstMouse:(NSEvent*)e {
  return YES;
}
- (void)updateTrackingAreas {
  for (NSTrackingArea* a in [self trackingAreas]) [self removeTrackingArea:a];
  NSTrackingArea* a = [[[NSTrackingArea alloc] initWithRect:NSZeroRect
                                                    options:NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved |
                                                            NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect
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
    CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
    CGContextDrawImage(ctx, CGRectMake(0, 0, self.bounds.size.width, self.bounds.size.height), img);
    CGContextRestoreGState(ctx);
    CGImageRelease(img);
  }
  CGDataProviderRelease(data);
  CGColorSpaceRelease(cs);
}
- (void)mouseDown:(NSEvent*)e {
  [self.window makeFirstResponder:self];
  if (self.owner) self.owner->mouse(e, 0, 1);
}
- (void)mouseUp:(NSEvent*)e {
  if (self.owner) self.owner->mouse(e, 0, -1);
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
  e->app->in.wheel += ev.scrollingDeltaY / div;
  e->app->in.hwheel += ev.scrollingDeltaX / div;
  e->mouse(ev);
}
- (BOOL)performKeyEquivalent:(NSEvent*)ev {
  if (self.owner && self.window.firstResponder == self && self.owner->app->typingNow() &&
      (ev.modifierFlags & NSEventModifierFlagCommand) && ev.charactersIgnoringModifiers.length == 1 &&
      [@"acvx" containsString:ev.charactersIgnoringModifiers.lowercaseString]) {
    [self keyDown:ev];
    return YES;
  }
  return [super performKeyEquivalent:ev];
}
- (void)keyDown:(NSEvent*)ev {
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
Editor* CreateEditor(Plugin* p) { return new MacEditor(p); }

bool MacShowEditor(Editor* editor, bool show) {
  if (!editor || !editor->isOpen()) return false;
  auto* e = static_cast<MacEditor*>(editor);
  [e->view setHidden:!show];
  return true;
}
