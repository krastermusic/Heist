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
    // Shuffle, then restore both a simple loop and a loop spanning multiple layers.
    for (int count : {8, 16, 80}) {
      if (!sl.open) a.openSlicer(argv[1]);
      sl.transient = false;
      sl.useLayers = count > 64;
      sl.divisions = count;
      sl.bars = count > 64 ? 6 : 1;
      sl.beats = 0;
      a.slicerDetect();
      a.slicerExtract(true, true);
      auto* sample = sl.s;
      a.closeSlicer(true);
      move(450, 431);
      auto& hits = a.variations[0][0].hits;
      auto* original = new Pattern(pat);
      a.shuffleSeed = 123;
      auto press = [&](int x) {
        a.in.down[0] = a.in.pressed[0] = true;
        move(x, 431);
        a.in.down[0] = false;
        a.in.released[0] = true;
        move(x, 431);
      };
      press(450);
      assert(hits.n == count);
      assert(memcmp(original, &pat, sizeof pat));
      for (int roll = 0; roll < 10; ++roll) {
        bool seen[512] = {};
        for (auto& t : hits) {
          assert(!seen[t.source]);
          seen[t.source] = true;
          auto& h = hits[t.source];
          assert(pat.vel[h.pad][t.step] == h.velocity);
          assert(pat.get(LANE_FORCE, h.pad, t.step) == h.force);
          assert(pat.get(LANE_SHIFT, h.pad, t.step) == t.shift);
          assert(p->E().pads[h.pad].layerSample(Max(0, h.force - 1)) == sample);
        }
        a.shufflePattern(false);
      }
      if (count == 16) {
        press(590);  // Keep beats after an unrestricted shuffle
        assert(a.keepBeats);
        for (int roll = 0; roll < 5; ++roll) {
          press(450);
          bool changed = false;
          bool used[16] = {};
          for (int i = 0; i < 16; ++i) {
            int source = hits[i].source;
            assert(!used[source] && pat.vel[source][i]);
            used[source] = true;
            if (i % 4 == 0) assert(source == i);
            else if (source != i) changed = true;
          }
          assert(changed);
        }
        press(680);
        assert(a.allowRepeats);
        bool repeated = false, offbeatMoved = false;
        for (int roll = 0; roll < 5; ++roll) {
          press(450);
          bool used[16] = {};
          for (int i = 0; i < 16; ++i) {
            int source = hits[i].source;
            assert(pat.vel[source][i]);
            if (i % 4 == 0) assert(source == i);
            if (i % 4 == 2 && source != i) offbeatMoved = true;
            repeated |= used[source];
            used[source] = true;
          }
        }
        assert(repeated && offbeatMoved);
        press(680);
        assert(!a.allowRepeats);
        press(450);
        bool restoredPool[16] = {};
        for (auto& hit : hits) {
          assert(!restoredPool[hit.source]);
          restoredPool[hit.source] = true;
        }
        press(590);
        assert(!a.keepBeats);
      }
      press(525);
      assert(!memcmp(original, &pat, sizeof pat));
      pat.locked = true;
      a.shufflePattern(false);
      pat.locked = false;
      assert(!memcmp(original, &pat, sizeof pat));
      delete original;
    }
    // Hand-entered patterns have separate originals per engine and pattern.
    for (int engine : {0, 1}) {
      p->cur = engine;
      for (int index : {1, 2}) {
        p->S().current = index;
        auto& pattern = p->S().pats[index];
        pattern.vel[2][0] = 100 + engine;
        pattern.vel[4][3] = 80 + index;
        pattern.set(LANE_SHIFT, 4, 0, 7);
        a.shufflePattern(false);
        assert(pattern.vel[4][0] == 80 + index);
      }
    }
    for (int engine : {0, 1}) {
      p->cur = engine;
      for (int index : {1, 2}) {
        p->S().current = index;
        auto& pattern = p->S().pats[index];
        a.shufflePattern(true);
        assert(pattern.vel[2][0] == 100 + engine && pattern.vel[4][3] == 80 + index);
        assert(pattern.get(LANE_SHIFT, 4, 0) == 7);
        a.shufflePattern(false);
        pattern.vel[4][0] = 55;
        a.shufflePattern(true);
        assert(pattern.vel[4][0] == 55);
      }
    }
    fprintf(stderr, "Slice pattern shuffle and restore passed\n");
    p->destroy();
    [window release];
  }
}
