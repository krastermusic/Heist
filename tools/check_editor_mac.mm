// White-box tests use the same editor implementation and objects as the bundles.
#include "../src/editor_mac.mm"
#include <cassert>

static void checkSteelPlate() {
  assert(FxTypeByName("Steel Plate") == FX_STEELPLATE);
  assert(FxTypeByName("Plate Reverb") == FX_PLATE);
  constexpr int rate = 48000, frames = 6000;
  auto* plate = FxCreate(FX_STEELPLATE, rate);
  assert(plate);
  float params[kFxParams] = {};
  const auto& def = FxInfo(FX_STEELPLATE);
  for (int i = 0; i < def.nParams; ++i) params[i] = def.p[i].def;
  params[1] = 50;  // 50 ms pre-delay
  for (float width : {1.f, 0.f}) {
    params[4] = width;
    plate->reset();
    float left[frames] = {1}, right[frames] = {1};
    for (int i = 0; i < frames; i += 128)
      plate->process(left + i, right + i, Min(128, frames - i), params, 120);
    float peak = 0, stereoPeak = 0;
    for (int i = 0; i < frames; ++i) {
      assert(isfinite(left[i]) && isfinite(right[i]));
      if (i < rate / 20) assert(left[i] == 0 && right[i] == 0);
      peak = Max(peak, fabsf(left[i]));
      stereoPeak = Max(stereoPeak, fabsf(left[i] - right[i]));
    }
    assert(peak > 0.0001f && peak < 2);
    assert(width == 0 ? stereoPeak == 0 : stereoPeak > 0.0001f);
  }
  plate->reset();
  float left[128] = {}, right[128] = {};
  plate->process(left, right, 128, params, 120);
  for (int i = 0; i < 128; ++i) assert(left[i] == 0 && right[i] == 0);
  delete plate;
  fprintf(stderr, "Steel Plate pre-delay, stereo width, impulse response and reset passed\n");
}

static void checkLofi() {
  constexpr int rate = 48000, frames = 4800;
  const int type = FxTypeByName("Lo-Fi");
  assert(type == FX_LOFI);
  const auto& def = FxInfo(type);
  assert(def.nParams == 12);
  float neutral[kFxParams] = {0, 0, 0, 0, 20, 20000, -24, 1, 1, 100};
  float params[kFxParams];
  memcpy(params, neutral, sizeof params);
  auto* lofi = FxCreate(type, rate);
  assert(lofi && lofi->aligns());
  auto run = [&](float hz, float level, int blocks = 1) {
    float peak = 0;
    for (int j = 0; j < blocks; ++j) {
      float left[frames], right[frames];
      for (int i = 0; i < frames; ++i)
        left[i] = right[i] = level * sinf(2 * kPi * hz * (j * frames + i) / rate);
      lofi->process(left, right, frames, params, 120);
      for (int i = 0; i < frames; ++i) {
        assert(isfinite(left[i]) && left[i] == right[i]);
        if (j == blocks - 1 && i >= frames / 2) peak = Max(peak, fabsf(left[i]));
      }
    }
    return peak;
  };
  assert(run(1000, .7f) > .67f && lofi->gr == 0);
  params[4] = 550;
  params[5] = 2300;
  lofi->reset();
  assert(run(100, .7f) < .04f);
  assert(run(1000, .7f) > .58f);
  assert(run(9000, .7f) < .05f);

  memcpy(params, neutral, sizeof params);
  params[7] = 10;
  lofi->reset();
  assert(run(1000, .7f) < .14f && lofi->gr > 14);
  run(0, 0);
  const float slowRelease = lofi->gr;
  params[9] = 8;
  lofi->reset();
  run(1000, .7f);
  run(0, 0);
  assert(slowRelease > 4 && lofi->gr < .1f);
  params[8] = 160;
  lofi->reset();
  run(1000, .7f);
  assert(lofi->gr < 9);
  memcpy(params, neutral, sizeof params);
  params[10] = 6;
  lofi->reset();
  assert(run(1000, .35f) > .67f && lofi->gr == 0);

  for (int i = 0; i < def.nParams; ++i) params[i] = def.p[i].def;
  params[0] = params[1] = params[2] = params[3] = 1;
  lofi->reset();
  assert(run(430, .9f, 4) > .02f);
  lofi->reset();
  assert(run(0, 0) == 0);
  delete lofi;
  fprintf(stderr, "Lo-Fi filters, compressor timing, extreme settings, stereo and reset passed\n");
}

static void checkLofiNoise(const char* wave) {
  using Source = FxNoiseSource;
  constexpr int rate = 48000, engineIndex = 2, pad = 7;
  auto* engine = new Engine();
  engine->init();
  engine->setRate(rate);
  engine->index = engineIndex;
  auto* sample = LoadSampleFile(wave, nullptr);
  assert(sample);
  engine->setPadSample(pad, sample);

  Mixer mixer;
  mixer.init();
  mixer.aux[0].out = OUT_SUB1;
  FxSlot& slot = mixer.aux[0].fx.s[0];
  FxSetType(slot, FX_LOFI, rate, engine->fxGy, 0);
  assert(slot.dsp && slot.p[11] == 0);
  slot.p[11] = 1;
  slot.p[7] = 1;
  strcpy(slot.pname, "Noise routing");
  FxLofiSettings saved;
  saved.source = Source::pad(engineIndex, pad);
  saved.noiseType = FxLofiSettings::VinylCrackle;
  saved.compressor = FxLofiSettings::Pre;
  saved.noisePosition = FxLofiSettings::Post;
  saved.highQ = 22500; saved.lowQ = 31000;
  saved.noiseAttack = 420; saved.noiseDecay = 8900;
  saved.filters = FxLofiSettings::BeforeCompressor;
  saved.driveOrder = FxLofiSettings::AfterFilters;
  saved.age = 7240;
  saved.highModel = FxLofiSettings::Ms20; saved.lowModel = FxLofiSettings::Ladder;
  slot.lofi.publish(saved);
  Str serialized;
  FxSaveSlot(slot, serialized);
  FxSlot loaded;
  assert(FxLoadSlot(loaded, serialized.c(), rate, engine->fxGy, 0));
  const auto restored = loaded.lofi.read();
  assert(loaded.p[11] == 1 && restored.source == saved.source && !strcmp(loaded.pname, slot.pname));
  assert(restored.noiseType == saved.noiseType && restored.filters == saved.filters && restored.compressor == saved.compressor);
  assert(restored.noisePosition == saved.noisePosition && restored.highQ == saved.highQ && restored.lowQ == saved.lowQ);
  assert(restored.noiseAttack == saved.noiseAttack && restored.noiseDecay == saved.noiseDecay);
  assert(restored.driveOrder == saved.driveOrder && restored.age == saved.age);
  assert(restored.highModel == saved.highModel && restored.lowModel == saved.lowModel);
  assert(FxApplyText(loaded, "\"Lo-Fi\" 1 1 1 1 0 0 0 0 20 20000 -24 1 2 85 0 1 follow=2 \"Old preset\""));
  assert(loaded.lofi.source == Source::Main && loaded.lofi.noiseType == FxLofiSettings::TapeHiss && loaded.lofi.noiseDecay == 850);
  assert(!strcmp(loaded.pname, "Old preset"));
  assert(loaded.lofi.highModel == FxLofiSettings::Sem && loaded.lofi.driveOrder == FxLofiSettings::FollowChain && loaded.lofi.age == 0);
  delete loaded.dsp;
  slot.lofi.publish({});

  auto measure = [&](int source, bool trigger) {
    slot.dsp->reset();
    AtomicStore(&slot.lofi.source, source);
    engine->allNotesOff();
    if (trigger) engine->triggerPad(pad, 1);
    MixBus bus{};
    float outputs[4][kMixChunk] = {};
    float* out[4] = {outputs[0], outputs[1], outputs[2], outputs[3]};
    float noisePeak = 0;
    for (int i = 0; i < 16; ++i) {
      bus.clear();
      engine->render(bus, 0, kMixChunk);
      mixer.process(bus, kMixChunk, out, 4, 0, 120);
      for (float v : outputs[2]) noisePeak = Max(noisePeak, fabsf(v));
    }
    return noisePeak;
  };
  assert(measure(Source::pad(engineIndex, pad), false) == 0);
  assert(measure(Source::Free, false) > .02f);
  assert(measure(Source::Input, true) == 0);
  assert(measure(Source::pad(engineIndex, pad - 1), true) == 0);
  assert(measure(Source::engine(engineIndex - 1), true) == 0);
  assert(measure(Source::pad(engineIndex, pad), true) > .002f);
  assert(measure(Source::engine(engineIndex), true) > .002f);
  assert(measure(Source::Main, true) > .002f);
  mixer.shutdown();
  engine->shutdown();
  delete engine;
  fprintf(stderr, "Lo-Fi noise free-run, selected pad, engine and main routing, and saved source passed\n");
}

static void checkLofiStages() {
  using Settings = FxLofiSettings;
  constexpr int rate = 48000, frames = 4800;
  const float neutral[kFxParams] = {0, 0, 0, 0, 20, 20000, -38, 1, .2f, 85, 0, 0};
  float p[kFxParams];
  memcpy(p, neutral, sizeof p);
  auto* lofi = FxCreate(FX_LOFI, rate);
  Settings options;
  auto start = [&](float follow = 1.f) {
    lofi->reset();
    lofi->setLofiSettings(options, follow);
  };
  auto render = [&](float level, float hz, int repeat = 1) {
    float peak = 0, energy = 0;
    for (int j = 0; j < repeat; ++j) {
      float l[frames], r[frames];
      for (int i = 0; i < frames; ++i) l[i] = r[i] = level * sinf(2 * kPi * hz * i / rate);
      lofi->process(l, r, frames, p, 120);
      if (j != repeat - 1) continue;
      for (int i = 0; i < frames; ++i) {
        assert(isfinite(l[i]) && isfinite(r[i]));
        peak = Max(peak, fabsf(l[i]));
        energy += l[i] * l[i];
      }
    }
    return std::pair<float, float>{peak, sqrtf(energy / frames)};
  };
  p[11] = 1;
  start();
  const auto hiss = render(0, 0, 3);
  options.noiseType = Settings::VinylCrackle;
  start();
  const auto vinyl = render(0, 0, 3);
  options.noiseType = Settings::Hum;
  start();
  const auto hum = render(0, 0, 3);
  assert(hiss.second > .025f && hum.second > .05f && vinyl.second > .004f);
  assert(vinyl.first / vinyl.second > 2 * hiss.first / hiss.second);

  p[7] = 18;
  start();
  const float preNoise = render(0, 0, 3).second;
  options.noisePosition = Settings::Post;
  start();
  const float postNoise = render(0, 0, 3).second;
  assert(postNoise > 4 * preNoise);
  p[7] = 1;
  options.noiseAttack = 5000;
  start();
  const float slowAttack = render(0, 0).second;
  options.noiseAttack = 10;
  start();
  assert(render(0, 0).second > 5 * slowAttack);
  options.noiseDecay = 50;
  lofi->setLofiSettings(options, 0);
  const float fastDecay = render(0, 0).second;
  options.noiseDecay = 18000;
  start();
  render(0, 0);
  lofi->setLofiSettings(options, 0);
  assert(render(0, 0).second > 4 * fastDecay);

  memcpy(p, neutral, sizeof p);
  options = {};
  p[5] = 1000;
  start();
  const float lp = render(.1f, 1000, 2).second;
  options.lowQ = 36000;
  start();
  assert(render(.1f, 1000, 2).second > 4 * lp);
  p[5] = 20000;
  p[4] = 1000;
  start();
  const float hp = render(.1f, 1000, 2).second;
  options.highQ = 36000;
  start();
  assert(render(.1f, 1000, 2).second > 4 * hp);

  options = {};
  p[4] = 550;
  p[7] = 12;
  options.filters = Settings::First;
  start();
  render(.66f, 50, 3);
  const float firstFilters = lofi->gr;
  options.filters = Settings::Last;
  start();
  render(.66f, 50, 3);
  assert(lofi->gr > 20 && lofi->gr > firstFilters + 14);  // Only the compressor before the filter saw the full bass level.
  options = {};
  p[4] = 20;
  p[0] = 1;
  options.compressor = Settings::Pre;
  start();
  render(.66f, 220, 3);
  const float beforeTape = lofi->gr;
  options.compressor = Settings::Post;
  start();
  render(.66f, 220, 3);
  assert(beforeTape > lofi->gr + 4);

  memcpy(p, neutral, sizeof p);
  options = {};
  p[4] = 550;
  p[0] = 1;
  auto upperTone = [&] {
    start();
    float a = 0, b = 0;
    for (int j = 0; j < 3; ++j) {
      float l[frames], r[frames];
      for (int i = 0; i < frames; ++i) {
        const float angle = 2 * kPi * i / rate;
        l[i] = r[i] = .72f * sinf(50 * angle) + .11f * sinf(1320 * angle);
      }
      lofi->process(l, r, frames, p, 120);
      if (j != 2) continue;
      for (int i = 0; i < frames; ++i) {
        const float angle = 2 * kPi * 1320 * i / rate;
        a += l[i] * cosf(angle);
        b += l[i] * sinf(angle);
      }
    }
    return sqrtf(a * a + b * b);
  };
  const float driveFirst = upperTone();
  options.driveOrder = Settings::AfterFilters;
  assert(upperTone() > 1.4f * driveFirst);

  memcpy(p, neutral, sizeof p);
  options = {};
  start();
  const float clean = render(.4f, 230, 2).second;
  options.age = 10000;
  start();
  float quietest = 1, loudest = 0;
  for (int j = 0; j < 42; ++j) {
    const float rms = render(.4f, 230).second;
    quietest = Min(quietest, rms);
    loudest = Max(loudest, rms);
  }
  assert(loudest > .75f * clean && quietest < .55f * clean);

  options = {};
  p[5] = 900;
  float rejected[Settings::FilterModels];
  for (int model = 0; model < Settings::FilterModels; ++model) {
    options.lowModel = model;
    options.highModel = model;
    start();
    rejected[model] = render(.4f, 4000, 3).second;
    assert(rejected[model] < .05f);
    options.lowQ = 54000;
    start();
    assert(render(.13f, 900, 2).second > .04f);
    options.lowQ = 7071;
  }
  assert(rejected[Settings::Ladder] < .5f * rejected[Settings::Sem]);
  delete lofi;
  fprintf(stderr, "Lo-Fi noise, stage order, tape wear and four filter models passed\n");
}

static void checkDupe() {
  constexpr int rate = 48000, frames = 4800;
  const int type = FxTypeByName("HI SPEED DUPE");
  assert(type == FX_HISPEEDDUPE && FxFactoryCount(type) == 3);
  auto* dupe = FxCreate(type, rate);
  assert(dupe && dupe->aligns());
  float params[kFxParams] = {0, 0, 34, 0};
  float l[frames], r[frames];
  auto tone = [&](float level) {
    for (int i = 0; i < frames; ++i) l[i] = r[i] = level * sinf(2 * kPi * i / 48);
    dupe->process(l, r, frames, params, 120);
    for (int i = 0; i < frames; ++i) assert(isfinite(l[i]) && l[i] == r[i]);
  };
  auto harmonic = [&](int h) {
    float a = 0, b = 0;
    for (int i = 0; i < frames; ++i) {
      const float phase = 2 * kPi * h * i / 48;
      a += l[i] * sinf(phase);
      b += l[i] * cosf(phase);
    }
    return 2 * sqrtf(a * a + b * b) / frames;
  };
  tone(.18f);
  tone(.18f);
  const float quietThird = harmonic(3);
  assert(harmonic(1) > .163f && harmonic(1) < .20f && quietThird < .008f);
  params[0] = .83f;
  dupe->reset();
  for (int i = 0; i < 5; ++i) tone(.68f);
  assert(harmonic(3) > 5 * quietThird && harmonic(2) < .002f);
  assert(dupe->gr > 2);
  params[0] = .43f; params[1] = .68f;
  dupe->reset();
  for (int i = 0; i < 7; ++i) tone(.28f);
  assert(harmonic(2) > .013f);
  float dc = 0;
  for (float v : l) dc += v / frames;
  assert(fabsf(dc) < .001f);

  auto recover = [&](float ms) {
    params[0] = .96f; params[1] = 0; params[2] = ms;
    dupe->reset();
    for (int i = 0; i < 5; ++i) tone(.86f);
    const float reduction = dupe->gr;
    assert(reduction > 2);
    float silenceL[1440] = {}, silenceR[1440] = {};
    dupe->process(silenceL, silenceR, 1440, params, 120);
    return dupe->gr;
  };
  const float fast = recover(5.f), slow = recover(100.f);
  assert(slow > fast + 1);

  params[0] = 0; params[1] = 0;
  dupe->reset();
  float wet[64] = {.01f}, wetR[64] = {.01f}, dry[64] = {.01f}, dryR[64] = {.01f};
  dupe->process(wet, wetR, 64, params, 120);
  dupe->alignDry(dry, dryR, 64, 0);
  int wi = 0, di = 0;
  for (int i = 0; i < 64; ++i) {
    if (fabsf(wet[i]) > fabsf(wet[wi])) wi = i;
    if (fabsf(dry[i]) > fabsf(dry[di])) di = i;
  }
  assert(abs(wi - di) <= 1);
  dupe->reset();
  tone(0);
  assert(l[0] == 0 && l[frames - 1] == 0 && fabsf(dupe->gr) < 1e-6f);
  delete dupe;
  fprintf(stderr, "HI SPEED DUPE progressive drive, bias, DC removal, recovery and parallel alignment passed\n");
}

int main(int argc, char** argv) {
  assert(argc == 2);
  checkSteelPlate();
  checkLofi();
  checkLofiNoise(argv[1]);
  checkLofiStages();
  checkDupe();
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
    // A reslice must reopen the source without auto-extracting over existing edits.
    p->cur = 0;
    p->setContext(0);
    p->S().current = 0;
    auto& sliced = p->S().pats[0];
    sliced.vel[0][0] = 77;
    a.settings.autoLoad = true;
    auto click = [&](int x, int y) {
      a.in.down[0] = a.in.pressed[0] = true;
      move(x, y);
      a.in.down[0] = false;
      a.in.released[0] = true;
      move(x, y);
    };
    click(742, 431);
    assert(sl.open && sl.manualExtract && a.settings.autoLoad);
    assert(!strcmp(sl.path.c(), argv[1]) && sliced.vel[0][0] == 77);
    assert(sl.useLayers && sl.marks.n > 0);
    const int firstMark = sl.marks[0].pos, slices = sl.marks.n;
    sl.marks.removeAt(0);
    sl.useLayers = false;
    sl.patDirty = true;
    move(600, 280);
    assert(sliced.vel[0][0] == 77);
    click(1212, 798);
    assert(sl.useLayers && sl.marks.n == slices && sl.marks[0].pos == firstMark);
    assert(sliced.vel[0][0] == 77);
    a.slicerExtract(false, true);
    assert(sliced.vel[0][0] == 127);
    a.closeSlicer(false);
    assert(!sl.open && p->S().pats[0].vel[0][0] == 77);
    fprintf(stderr, "Reslice source, explicit extraction, marker revert and Cancel passed\n");
    // Spread a layered sound from the middle of bank B across other banks, preserving protected destinations.
    p->cur = 3;
    p->setContext(3);
    auto& melodicEngine = p->E();
    constexpr int anchor = 27;
    Sample* wave = LoadSampleFile(argv[1], nullptr);
    assert(wave);
    melodicEngine.setPadSample(anchor, wave);
    melodicEngine.setLayerSample(anchor, 1, wave);
    melodicEngine.setPadSample(0, wave);
    melodicEngine.pads[0].p.tune = -3;
    melodicEngine.pads[anchor].p.tune = 1;
    melodicEngine.pads[anchor].layerP(1).tune = 4;
    melodicEngine.pads[anchor].p.note = 60;
    melodicEngine.pads[5].p.dlock = 1;
    melodicEngine.pads[9].layerP(2).llock = 1;
    p->S().pats[7].vel[4][3] = 87;
    p->loadSerial++;
    a.undoCheck();
    a.padAction(anchor, 45);
    assert(a.panel == App::PANEL_MELODIC_SPREAD && a.melodicSpread.sampleNote == 0);
    a.melodicSpread.key = 2;
    a.melodicSpread.scale = 3;   // D Dorian
    auto plan = a.planMelodicSpread();
    assert(plan.fill[16] && plan.fill[32] && plan.fill[48]);
    assert(!plan.fill[0] && !plan.fill[4] && !plan.fill[5] && !plan.fill[9]);
    assert(plan.rootShift == 2 && plan.offset[26] == 0 && plan.offset[28] == 4 && plan.offset[29] == 5);
    assert(plan.outOfRange > 0);
    melodicEngine.pads[anchor].p.dlock = 1;
    assert(a.planMelodicSpread().lockedRoot);
    melodicEngine.pads[anchor].p.dlock = 0;
    a.melodicSpread.firstBank = 1;
    a.melodicSpread.lastBank = 2;
    assert(!a.planMelodicSpread().fill[0] && !a.planMelodicSpread().fill[48]);
    a.melodicSpread.firstBank = 0;
    a.melodicSpread.lastBank = 3;
    a.melodicSpread.replace = true;
    const auto replace = a.planMelodicSpread();
    assert(replace.fill[0] && replace.fill[4] && !replace.fill[5] && !replace.fill[9]);
    a.melodicSpread.replace = false;
    move(700, 300);   // Render the live modal before confirming it.
    const int noteBefore = melodicEngine.pads[28].p.note;
    click(a.W / 2 + 196, Max(35, a.H / 2 - 169) + 315);
    assert(a.panel == App::PANEL_NONE);
    assert(melodicEngine.pads[anchor].p.tune == 3 && melodicEngine.pads[28].p.tune == 5);
    assert(melodicEngine.pads[28].layerP(1).tune == 8 && melodicEngine.pads[28].layerSample(1) == wave);
    assert(melodicEngine.pads[28].p.note == noteBefore && melodicEngine.pads[0].p.tune == -3);
    assert(p->S().pats[7].vel[4][3] == 87 && !melodicEngine.pads[4].layerSample(0));
    a.undoCheck();
    a.undo();
    assert(melodicEngine.pads[anchor].p.tune == 1 && !melodicEngine.pads[28].layerSample(0));
    assert(melodicEngine.pads[5].p.dlock && melodicEngine.pads[9].layerP(2).llock && p->S().pats[7].vel[4][3] == 87);
    fprintf(stderr, "Melodic Spread multi-bank scale, key, protected pads, layers and Undo passed\n");
    p->destroy();
    [window release];
  }
}
