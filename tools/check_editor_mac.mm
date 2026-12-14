// White-box tests use the same editor implementation and objects as the bundles.
#include "../src/editor_mac.mm"
#include <cassert>
int main(int argc, char** argv) {
  assert(argc == 2);
  @autoreleasepool {
    [NSApplication sharedApplication];
    auto* p = new Plugin();
    p->init();
    auto* e = static_cast<MacEditor*>(p->editor);
    auto window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1600, 1000)
                                              styleMask:NSWindowStyleMaskBorderless
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    assert(e->open(window.contentView));
    auto& a = *e->app;
    auto v = e->view;
    assert([window makeFirstResponder:v]);
    auto move = [&](int x, int y) {
      a.in.setMouse(x, y);
      a.in.any = true;
      e->idle();
    };
    auto key = [&](NSString* c, bool shift = false) {
      auto ev = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                 location:NSZeroPoint
                            modifierFlags:NSEventModifierFlagCommand | (shift ? NSEventModifierFlagShift : 0)timestamp:0
                             windowNumber:window.windowNumber
                                  context:nil
                               characters:c
              charactersIgnoringModifiers:c
                                isARepeat:NO
                                  keyCode:0];
      return [v performKeyEquivalent:ev];
    };
    auto& pat = p->S().pats[0];
    pat.vel[0][0] = 90;
    pat.vel[1][1] = 100;
    pat.vel[40][1] = 95;
    move(550, 200);
    assert(key(@"a") && a.selCount() == 3);
    assert(key(@"a", true) && a.selCount() == 0);
    pat.vel[40][1] = 0;
    assert(key(@"a") && key(@"c"));
    move(700, 200);
    int r = a.hoverPad, s = a.hoverStep;
    assert(key(@"v") && pat.vel[r - 1][s] == 90 && pat.vel[r][s + 1] == 100);
    assert(key(@"x") && !pat.vel[r - 1][s] && !pat.vel[r][s + 1]);
    assert(key(@"v") && key(@"d") && pat.vel[r - 1][s + 2] == 90);
    move(350, 200);
    assert(!key(@"a"));
    fprintf(stderr, "Pattern keys passed\n");
    a.settings.autoLoad = false;
    a.openSlicer(argv[1]);
    assert(a.sl.open);
    move(600, 280);
    assert(!key(@"a"));
    auto wheel = [&](float d) {
      a.in.wheel = d;
      move(600, 280);
    };
    double fx = 280. / 1065.;
    wheel(1);
    auto& sl = a.sl;
    fprintf(stderr, "Slicer range %.6f %.6f anchor %.6f expected %.6f\n", sl.viewA, sl.viewB,
            sl.viewA + fx * (sl.viewB - sl.viewA), fx);
    assert(fabs(sl.viewB - sl.viewA - 1 / 1.15) < 1e-6);
    assert(fabs(sl.viewA + fx * (sl.viewB - sl.viewA) - fx) < 0.001);
    // Horizontal movement pans at the original rate without modifiers.
    assert(!a.in.shift);
    double start = sl.viewA, width = sl.viewB - start;
    a.in.hwheel = 0.5f;
    wheel(0);
    assert(fabs(sl.viewA - start - 0.05 * width) < 1e-6);
    assert(fabs(sl.viewB - sl.viewA - width) < 1e-6);
    a.in.slicerAxis = Input::AxisPan;
    a.in.hwheel = -0.5f;
    wheel(0.7f);
    assert(fabs(sl.viewA - start) < 1e-6 && fabs(sl.viewB - sl.viewA - width) < 1e-6);
    a.in.slicerAxis = Input::AxisZoom;
    a.in.hwheel = 0.5f;
    wheel(0);
    assert(fabs(sl.viewA - start) < 1e-6);
    a.in.slicerAxis = Input::AxisAuto;
    wheel(-1);
    assert(fabs(sl.viewB - sl.viewA - 1) < 1e-6);
    a.in.waveWheelScale = 0;
    wheel(1);
    assert(fabs(sl.viewB - sl.viewA - 1) < 1e-6);
    assert(sl.a == 0 && sl.b == sl.s->frames);
    fprintf(stderr, "Slicer pan and zoom checks passed\n");
    p->destroy();
    [window release];
  }
}
