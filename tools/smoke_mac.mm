// Run from the repository root with an isolated HOME via test_mac.sh.
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <cassert>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <clap/clap.h>
#include <vst3_c_api.h>

// A private pasteboard keeps the real clipboard untouched.
@interface SampleDrop : NSObject
@end
@implementation SampleDrop
- (id)draggingSource {
  return nil;
}
- (NSPoint)draggingLocation {
  return NSMakePoint(30, 60);
}
- (NSPasteboard*)draggingPasteboard {
  return [NSPasteboard pasteboardWithName:@"HeistTestDrop"];
}
@end
static void drop(NSView* parent) {
  NSString* path = [NSString stringWithFormat:@"%s/test.wav", getenv("HOME")];
  FILE* file = fopen(path.fileSystemRepresentation, "wb");
  assert(file);
  constexpr int frames = 48000;  // A full second for layered slice tests.
  uint32_t header[] = {0x46464952, 36 + frames * 2, 0x45564157, 0x20746d66, 16,  0x10001,
                       48000,      96000,     0x100002,   0x61746164, frames * 2};
  fwrite(header, sizeof(header), 1, file);
  for (int i = 0; i < frames; i++) {
    int16_t sample = 16000 * sin(i * 0.06);
    fwrite(&sample, 2, 1, file);
  }
  fclose(file);
  SampleDrop* sender = [[[SampleDrop alloc] init] autorelease];
  NSPasteboard* pb = sender.draggingPasteboard;
  [pb clearContents];
  assert([pb writeObjects:@[ [NSURL fileURLWithPath:path] ]]);
  NSView* v = parent.subviews.firstObject;
  assert([v draggingEntered:(id)sender] == NSDragOperationCopy);
  assert([v performDragOperation:(id)sender]);
  [pb releaseGlobally];
}
static float audio[2][256];
static float* channels[] = {audio[0], audio[1]};
static float peak;
static void checkAudio() {
  for (auto& channel : audio)
    for (float& x : channel) {
      assert(std::isfinite(x));
      peak = fmaxf(peak, fabsf(x));
      x = NAN;
    }
}
static void capture(NSView* parent, NSString* name) {
  [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.15]];
  assert(parent.subviews.count == 1);
  NSView* v = parent.subviews.firstObject;
  assert(v.bounds.size.width > 500 && v.bounds.size.height > 300);
  // Check the actual AppKit cursor on grid entry, during hover and on exit.
  for (int x : {550, 750, 350}) {
    NSPoint pos = [v convertPoint:NSMakePoint(x, 200) toView:nil];
    NSEvent* move = [NSEvent mouseEventWithType:NSEventTypeMouseMoved location:pos modifierFlags:0
                                    timestamp:0 windowNumber:v.window.windowNumber context:nil
                                    eventNumber:0 clickCount:0 pressure:0];
    [v mouseMoved:move];
    NSCursor* pointer = NSCursor.currentCursor;
    if (x == 350) {
      assert(pointer == NSCursor.arrowCursor);
    } else {
      assert(NSEqualPoints(pointer.hotSpot, NSMakePoint(2, 2)));
      NSBitmapImageRep* bitmap = [NSBitmapImageRep imageRepWithData:pointer.image.TIFFRepresentation];
      assert(bitmap.pixelsWide == 20 && bitmap.pixelsHigh == 20);
      assert([bitmap colorAtX:2 y:2].alphaComponent > 0.9);
      assert([bitmap colorAtX:4 y:15].alphaComponent > 0.9);
    }
  }
  auto rep = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
  [v cacheDisplayInRect:v.bounds toBitmapImageRep:rep];
  NSData* png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  assert(png.length > 50000 && [png writeToFile:name atomically:YES]);
  NSLog(@"%@ %@ rendered", name, NSStringFromRect(v.bounds));
}
// Program a pitched event through the public plug-in editor. Its host test
// starts only the transport, with no MIDI trigger and no drum step.
static void placePitchedNote(NSView* parent) {
  NSView* v = parent.subviews.firstObject;
  for (NSPoint point : {NSMakePoint(350, 139), NSMakePoint(365, 224)}) {
    NSPoint pos = [v convertPoint:point toView:nil];
    for (NSEventType type : {NSEventTypeLeftMouseDown, NSEventTypeLeftMouseUp}) {
      auto event = [NSEvent mouseEventWithType:type location:pos modifierFlags:0 timestamp:0
                                 windowNumber:v.window.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
      if (type == NSEventTypeLeftMouseDown) [v mouseDown:event]; else [v mouseUp:event];
    }
  }
}
static constexpr char synthState[] = "HEIST 2\nengine 0\npsyn 0 1 1\nend\n";
struct ReadSynthState {
  size_t position = 0;
  size_t read(void* output, size_t capacity) {
    size_t count = sizeof(synthState) - 1 - position;
    if (count > capacity) count = capacity;
    memcpy(output, synthState + position, count);
    position += count;
    return count;
  }
};
static void vst(NSView* parent) {
  NSBundle* b = [NSBundle bundleWithPath:[NSFileManager.defaultManager.currentDirectoryPath
                                             stringByAppendingPathComponent:@"build/mac/Heist.vst3"]];
  void* lib = dlopen(b.executablePath.fileSystemRepresentation, RTLD_NOW | RTLD_LOCAL);
  assert(lib);
  assert(((bool (*)(CFBundleRef))dlsym(lib, "bundleEntry"))(
      CFBundleGetBundleWithIdentifier((CFStringRef)b.bundleIdentifier)));
  auto f = ((Steinberg_IPluginFactory * (*)()) dlsym(lib, "GetPluginFactory"))();
  Steinberg_PClassInfo info{};
  assert(!f->lpVtbl->getClassInfo(f, 0, &info));
  Steinberg_Vst_IComponent* c;
  assert(!f->lpVtbl->createInstance(f, info.cid, Steinberg_Vst_IComponent_iid, (void**)&c));
  assert(!c->lpVtbl->initialize(c, nullptr));
  Steinberg_Vst_IAudioProcessor* a;
  Steinberg_Vst_IEditController* e;
  assert(!c->lpVtbl->queryInterface(c, Steinberg_Vst_IAudioProcessor_iid, (void**)&a));
  assert(!c->lpVtbl->queryInterface(c, Steinberg_Vst_IEditController_iid, (void**)&e));
  assert(e->lpVtbl->getParameterCount(e) > 0);
  Steinberg_Vst_ProcessSetup setup{0, 0, 256, 48000};
  assert(!a->lpVtbl->setupProcessing(a, &setup));
  assert(!c->lpVtbl->setActive(c, true));
  assert(!a->lpVtbl->setProcessing(a, true));
  Steinberg_Vst_AudioBusBuffers bus{2, 0, {channels}};
  Steinberg_Vst_ProcessData d{};
  d.numSamples = 256;
  d.numOutputs = 1;
  d.outputs = &bus;
  for (int i = 0; i < 8; i++) {
    assert(!a->lpVtbl->process(a, &d));
    checkAudio();
  }
  auto v = e->lpVtbl->createView(e, "editor");
  assert(v);
  for (int i = 0; i < 2; i++) {
    assert(!v->lpVtbl->attached(v, parent, "NSView"));
    capture(parent, @"build/mac/vst3.png");
    if (i) { drop(parent); placePitchedNote(parent); }
    assert(!v->lpVtbl->removed(v));
    assert(!parent.subviews.count);
  }
  Steinberg_Vst_ProcessContext transport{};
  transport.state = Steinberg_Vst_ProcessContext_StatesAndFlags_kPlaying |
                    Steinberg_Vst_ProcessContext_StatesAndFlags_kTempoValid |
                    Steinberg_Vst_ProcessContext_StatesAndFlags_kProjectTimeMusicValid;
  transport.tempo = 120;
  d.processContext = &transport;
  peak = 0;
  for (int i = 0; i < 8; ++i) {
    transport.projectTimeMusic = i * 256 / 24000.0;
    assert(!a->lpVtbl->process(a, &d));
    checkAudio();
  }
  NSLog(@"VST3 pitched pattern peak %f", peak);
  assert(peak > 0.001f);
  d.processContext = nullptr;
  for (int i = 0; i < 200; ++i) assert(!a->lpVtbl->process(a, &d));
  Steinberg_Vst_IEventListVtbl events{};
  events.getEventCount = [](void*) { return 1; };
  events.getEvent = [](void*, int, Steinberg_Vst_Event* ev) {
    *ev = {};
    ev->Steinberg_Vst_Event_noteOn = {0, 36, 0, 1, 0, -1};
    return 0;
  };
  Steinberg_Vst_IEventList notes{&events};
  d.inputEvents = &notes;
  peak = 0;
  for (int i = 0; i < 16; i++) {
    assert(!a->lpVtbl->process(a, &d));
    checkAudio();
    d.inputEvents = nullptr;
  }
  NSLog(@"VST3 note 36 peak %f", peak);
  assert(peak > 0.001f);
  for (int i = 0; i < 200; ++i) assert(!a->lpVtbl->process(a, &d));
  struct State { Steinberg_IBStream stream; ReadSynthState data; };
  Steinberg_IBStreamVtbl stateMethods{};
  stateMethods.read = [](void* self, void* buffer, Steinberg_int32 bytes, Steinberg_int32* size) {
    *size = (Steinberg_int32)((State*)self)->data.read(buffer, (size_t)bytes);
    return 0;
  };
  State state{{&stateMethods}, {}};
  assert(!c->lpVtbl->setState(c, &state.stream));
  d.inputEvents = &notes;
  peak = 0;
  assert(!a->lpVtbl->process(a, &d));
  checkAudio();
  assert(peak > .01f);
  NSLog(@"VST3 synth-only state peak %f", peak);
  v->lpVtbl->release(v);
  a->lpVtbl->setProcessing(a, false);
  c->lpVtbl->setActive(c, false);
  e->lpVtbl->release(e);
  a->lpVtbl->release(a);
  c->lpVtbl->terminate(c);
  c->lpVtbl->release(c);
  f->lpVtbl->release(f);
  assert(((bool (*)())dlsym(lib, "bundleExit"))());
}
static void clapTest(NSView* parent) {
  const char* path = "build/mac/Heist.clap";
  void* lib = dlopen("build/mac/Heist.clap/Contents/MacOS/Heist", RTLD_NOW | RTLD_LOCAL);
  assert(lib);
  auto entry = (const clap_plugin_entry_t*)dlsym(lib, "clap_entry");
  assert(entry && entry->init(path));
  auto f = (const clap_plugin_factory_t*)entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
  auto noop = [](const clap_host_t*) {};
  clap_host_t h{CLAP_VERSION_INIT,
                nullptr,
                "Smoke",
                "Heist",
                "",
                "1",
                [](const clap_host_t*, const char*) -> const void* { return nullptr; },
                noop,
                noop,
                noop};
  auto p = f->create_plugin(f, &h, f->get_plugin_descriptor(f, 0)->id);
  assert(p && p->init(p) && p->activate(p, 48000, 1, 256) && p->start_processing(p));
  clap_audio_buffer_t bus{channels, nullptr, 2};
  clap_process_t d{};
  d.frames_count = 256;
  d.audio_outputs_count = 1;
  d.audio_outputs = &bus;
  for (int i = 0; i < 8; i++) {
    assert(p->process(p, &d) != CLAP_PROCESS_ERROR);
    checkAudio();
  }
  auto g = (const clap_plugin_gui_t*)p->get_extension(p, CLAP_EXT_GUI);
  clap_window_t w{CLAP_WINDOW_API_COCOA};
  w.cocoa = parent;
  for (int i = 0; i < 2; i++) {
    assert(g->create(p, w.api, false) && g->set_parent(p, &w) && g->show(p));
    capture(parent, @"build/mac/clap.png");
    if (i) { drop(parent); placePitchedNote(parent); }
    assert(g->hide(p));
    g->destroy(p);
    assert(!parent.subviews.count);
  }
  clap_event_transport_t transport{};
  transport.flags = CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
  transport.tempo = 120;
  d.transport = &transport;
  peak = 0;
  for (int i = 0; i < 8; ++i) {
    transport.song_pos_beats = (clap_beattime)llround(i * 256.0 / 24000.0 * CLAP_BEATTIME_FACTOR);
    assert(p->process(p, &d) != CLAP_PROCESS_ERROR);
    checkAudio();
  }
  NSLog(@"CLAP pitched pattern peak %f", peak);
  assert(peak > 0.001f);
  d.transport = nullptr;
  for (int i = 0; i < 200; ++i) assert(p->process(p, &d) != CLAP_PROCESS_ERROR);
  clap_event_midi_t note{{sizeof(note), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0}, 0, {0x90, 36, 127}};
  clap_input_events_t notes{
      &note, [](const clap_input_events_t*) { return 1u; },
      [](const clap_input_events_t* list, uint32_t) { return (const clap_event_header_t*)list->ctx; }};
  d.in_events = &notes;
  peak = 0;
  for (int i = 0; i < 16; i++) {
    assert(p->process(p, &d) != CLAP_PROCESS_ERROR);
    checkAudio();
    d.in_events = nullptr;
  }
  NSLog(@"CLAP note 36 peak %f", peak);
  assert(peak > 0.001f);
  for (int i = 0; i < 200; ++i) assert(p->process(p, &d) != CLAP_PROCESS_ERROR);
  ReadSynthState synthRead;
  clap_istream_t state{
    &synthRead, [](const clap_istream_t* stream, void* output, uint64_t capacity) {
      return (int64_t)((ReadSynthState*)stream->ctx)->read(output, (size_t)capacity);
    }};
  auto stateExt = (const clap_plugin_state_t*)p->get_extension(p, CLAP_EXT_STATE);
  assert(stateExt && stateExt->load(p, &state));
  d.in_events = &notes;
  peak = 0;
  assert(p->process(p, &d) != CLAP_PROCESS_ERROR);
  checkAudio();
  assert(peak > .01f);
  NSLog(@"CLAP synth-only state peak %f", peak);
  p->stop_processing(p);
  p->deactivate(p);
  p->destroy(p);
  entry->deinit();
}
int main() {
  @autoreleasepool {
    [NSApplication sharedApplication];
    NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1600, 1000)
                                                   styleMask:NSWindowStyleMaskBorderless
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    vst(window.contentView);
    clapTest(window.contentView);
    [window release];
  }
}
