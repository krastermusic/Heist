// White-box tests use the same editor implementation and objects as the bundles.
#include "../src/editor_mac.mm"
#include <cassert>

@interface HeistTestWindow : NSWindow
@end
@implementation HeistTestWindow
- (BOOL)isKeyWindow { return YES; }
@end

static void checkGalaxy() {
  assert(FxTypeByName("Galaxy") == FX_GALAXY);
  const auto& def = FxInfo(FX_GALAXY);
  assert(def.nParams == 12 && def.syncP == 3 && def.noteP == 4 && def.msP == 2);
  constexpr int rate = 48000, frames = rate * 3;
  auto* fx = FxCreate(FX_GALAXY, rate);
  assert(fx);
  float p[kFxParams] = {};
  for (int j = 0; j < def.nParams; ++j) p[j] = def.p[j].def;
  float l[128], r[128], forward = 0, inverse = 0;
  for (int mode = 0; mode < 3; ++mode) {
    fx->reset();
    p[0] = mode == 0 ? .7f : -.8f;
    p[1] = 1; p[2] = 1; p[3] = 0; p[7] = .7f;
    p[9] = 1; p[11] = 0;
    for (int at = 0; at < frames; at += 128) {
      int n = Min(128, frames - at);
      memset(l, 0, sizeof(l)); memset(r, 0, sizeof(r));
      if (!at) l[0] = 1;
      if (mode == 2 && at >= rate) p[11] = 1;
      fx->process(l, r, n, p, 120);
      for (int j = 0; j < n; ++j) {
        assert(isfinite(l[j]) && isfinite(r[j]));
        assert(fabsf(l[j]) < 8 && fabsf(r[j]) < 8);
        if (mode == 0) forward = Max(forward, fabsf(l[j]) + fabsf(r[j]));
        if (mode == 1) inverse = Max(inverse, fabsf(l[j]) + fabsf(r[j]));
      }
    }
  }
  assert(forward > .0001f && inverse > .0001f);
  delete fx;
}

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

static void checkPercussionEngine(const char* wave) {
  constexpr int rate = 48000, frames = 1024;
  auto engine = new Engine();
  engine->init();
  engine->setRate(rate);
  auto& pad = engine->pads[4];
  auto* sample = LoadSampleFile(wave, nullptr);
  assert(sample);
  engine->setPadSample(4, sample);
  PercPreset(pad.percussion, 0);
  pad.percussion.set(PS_QUALITY, 1);
  pad.percussion.set(PS_NOISE, 0);
  pad.percussion.set(PS_AMP_A, 0);
  pad.percussion.set(PS_AMP_H, .04f);
  pad.percussion.set(PS_AMP_D, .1f);
  float dry[frames], synth[frames], hybrid[frames], right[frames];
  auto inverseXorShift = [](u32 value) {
    auto undoLeft = [](u32 x, int shift) {
      for (int n = shift; n < 32; n *= 2) x ^= x << n;
      return x;
    };
    auto undoRight = [](u32 x, int shift) {
      for (int n = shift; n < 32; n *= 2) x ^= x >> n;
      return x;
    };
    value = undoLeft(value, 5);
    value = undoRight(value, 17);
    return undoLeft(value, 13);
  };
  auto play = [&](int mode, float* out) {
    for (auto& v : engine->voices) if (v.active) {
      if (v.s) --v.s->users;
      v.active = false;
    }
    // Sample voices draw one engine random value before the hybrid synth
    // voice starts. Compensate so the synth-only and hybrid renders use the
    // same synth seed; otherwise this test compares two different patches.
    engine->setRandState(mode == PS_HYBRID ? inverseXorShift(15901) : 15901);
    AtomicStore(&pad.percussion.mode, mode);
    engine->triggerPad(4, 1, 0);
    engine->render(out, right, frames);
  };
  Engine::PadWave::Point peaks[Engine::PadWave::kPoints] = {};
  u32 revision = 0;
  AtomicStore(&engine->padWave.request, 256u | 4u);
  play(PS_HYBRID, hybrid);
  assert(engine->padWave.read(256u | 4u, peaks, revision));
  float wavePeak = 0;
  for (const auto& point : peaks) wavePeak = Max(wavePeak, Max(point.high, -point.low));
  assert(wavePeak > .01f);
  assert(!engine->padWave.read(512u | 5u, peaks, revision));
  assert(PercOscillatorShape(.25f, 0, .5f) < -.49f);
  assert(PercOscillatorShape(.75f, 0, .5f) > .49f);
  assert(PercOscillatorShape(.25f, .5f, .2f) < 0);
  assert(PercOscillatorShape(.25f, .5f, .4f) > 0);
  assert(PercOscillatorShape(.5f, 1, .5f) > .99f);
  assert(fabsf(PercOscillatorShape(1.25f, .5f, .2f) - PercOscillatorShape(.25f, .5f, .2f)) < 1e-6f);
  AtomicStore(&engine->padWave.request, 0u);

  PercPatch routed;
  PercTransModInputs inputs;
  inputs.source[MS_SLOT1] = 1;
  inputs.source[MS_MACRO1] = 1;
  routed.set(PS_QUALITY, 3);
  routed.setRoute(kPercTransMod + MS_SLOT1, PS_QUALITY, 1);
  assert(routed.depth(kPercTransMod + MS_SLOT1, PS_QUALITY) == 0.f);
  routed.setRoute(kPercTransMod + MS_SLOT1, PS_REPEATS, .25f);
  routed.setRoute(kPercTransMod + MS_MACRO1, PS_FILTER, .75f);
  routed.setRoute(kPercTransMod + MS_MACRO1, PS_LEVEL, -1);
  PercVoice modulated;
  modulated.start(routed, rate, 1, 60, 0, 0, 7, 0, 120, &inputs);
  assert(modulated.os == 4 && modulated.repeats == 3);
  float macros[4] = {}, left = 0, rightOut = 0;
  for (int i = 0; i < 32; ++i) modulated.render(routed, 0, 120, macros, left, rightOut, &inputs);
  assert(modulated.value[PS_FILTER] == 7 && fabsf(left) < 1e-6f);
  inputs.source[MS_MACRO1] = 0;
  for (int i = 0; i < 32; ++i) modulated.render(routed, 0, 120, macros, left, rightOut, &inputs);
  assert(modulated.value[PS_FILTER] == 0 && modulated.value[PS_LEVEL] > .7f);
  PercPreset(routed, 4);
  assert(routed.depth(kPercTransMod + MS_SLOT1, PS_QUALITY) == 0.f);
  fprintf(stderr, "Synth TransMod updates stepped and continuous controls and sets per-hit repeats and retains fixed quality\n");

  auto* steps = new Pattern;
  const int levelGraph = LaneSynth(PS_LEVEL), qualityGraph = LaneSynth(PS_QUALITY);
  steps->set(levelGraph, 4, 1, -100);
  steps->set(qualityGraph, 4, 1, 100);
  steps->set(LanePfx(1, 0), 4, 1, 15);
  steps->clearPfx(4, 1);
  assert(steps->get(levelGraph, 4, 1) == -100 && steps->get(LanePfx(1, 0), 4, 1) == 0);
  steps->copyStep(4, 1, 2);
  assert(steps->get(qualityGraph, 4, 2) == 100);
  HitMods stepMods;
  u32 stepRng = 4321;
  FillHitMods(*steps, 4, 1, stepRng, stepMods);
  for (auto& voice : engine->voices) if (voice.active) {
    if (voice.s) --voice.s->users;
    voice.active = false;
  }
  AtomicStore(&pad.percussion.mode, (int)PS_SYNTH);
  pad.percussion.set(PS_QUALITY, 3);
  engine->triggerPad(4, 1, 0, &stepMods);
  int newVoice = -1;
  for (int i = 0; i < Engine::kVoices; ++i)
    if (engine->voices[i].active && engine->voices[i].synthesized) newVoice = i;
  assert(newVoice >= 0 && engine->percussionVoices[newVoice].os == 4);
  engine->render(hybrid, right, frames);
  for (float value : hybrid) assert(value == 0.f);
  assert(pad.percussion.get(PS_LEVEL) > 0.f && pad.percussion.get(PS_QUALITY) == 3.f);
  delete steps;
  fprintf(stderr, "Synth graph offsets applied to the individual hit, including modulation at voice start\n");

  auto* fet = FxCreate(FX_FET1176, 48000);
  assert(fet && !strcmp(FxInfo(FX_FET1176).name, "FET Compressor"));
  assert(FxTypeByName("FET Compressor") == FX_FET1176);
  assert(FxTypeByName("1176 FET Compressor") == FX_FET1176);
  float stereoL[64], stereoR[64], settings[kFxParams] = {18, 0, .1f, 180, 1};
  for (int block = 0; block < 20; ++block) {
    for (int i = 0; i < 64; ++i) { stereoL[i] = .4f; stereoR[i] = -.4f; }
    fet->process(stereoL, stereoR, 64, settings, 120);
    assert(fabsf(stereoL[63] + stereoR[63]) < .00001f);
  }
  assert(fet->readReduction() > 5);
  fet->reset();
  assert(fet->readReduction() == 0);
  delete fet;
  fprintf(stderr, "Pad output capture, oscillator shapes and FET Compressor gain reduction passed\n");

  play(PS_SAMPLE, dry);
  play(PS_SYNTH, synth);
  play(PS_HYBRID, hybrid);
  double dryEnergy = 0, synthEnergy = 0, error = 0;
  for (int i = 0; i < frames; ++i) {
    dryEnergy += dry[i] * dry[i];
    synthEnergy += synth[i] * synth[i];
    error += fabsf(hybrid[i] - (dry[i] + synth[i]));
  }
  fprintf(stderr, "Percussion mode energy: dry=%.6f synth=%.6f hybridError=%.6f\n", dryEnergy, synthEnergy, error);
  assert(dryEnergy > 1 && synthEnergy > 1 && error < .005);
  assert(fabsf(dry[1]) > 0 && fabsf(synth[1]) > 0);
  play(PS_SILENT, hybrid);
  for (float value : hybrid) assert(value == 0);
  engine->triggerPad(4, 1, 0, nullptr, -1, 0);
  engine->render(hybrid, right, frames);
  assert(fabsf(hybrid[1]) > 0);

  for (int quality : {2, 3}) {
    pad.percussion.set(PS_QUALITY, quality);
    play(PS_SYNTH, synth);
    play(PS_HYBRID, hybrid);
    double oversampledError = 0;
    for (int i = 0; i < frames; ++i) oversampledError += fabsf(hybrid[i] - (dry[i] + synth[i]));
    assert(oversampledError < .005);
    float attack = 0;
    for (int i = 0; i < 8; ++i) attack += fabsf(synth[i]);
    assert(attack > .0001f);
  }

  pad.percussion.set(PS_QUALITY, 1);
  play(PS_SYNTH, synth);
  for (float balance : {-1.f, -.5f, 0.f, .5f, 1.f}) {
    pad.percussion.set(PS_BALANCE, balance);
    play(PS_HYBRID, hybrid);
    const float sampleGain = PercBlendGain(PS_HYBRID, balance, false);
    const float synthGain = PercBlendGain(PS_HYBRID, balance, true);
    for (int i = 0; i < frames; ++i)
      assert(fabsf(hybrid[i] - (sampleGain * dry[i] + synthGain * synth[i])) < .00001f);
  }
  assert(PercBlendGain(PS_HYBRID, -1, false) == 1 && PercBlendGain(PS_HYBRID, -1, true) == 0);
  assert(PercBlendGain(PS_HYBRID, 1, false) == 0 && PercBlendGain(PS_HYBRID, 1, true) == 1);
  float dryRight[frames];
  play(PS_SAMPLE, hybrid);
  memcpy(dryRight, right, sizeof dryRight);
  pad.percussion.set(PS_SAMPLE_PAN, 1);
  play(PS_SAMPLE, hybrid);
  for (float value : hybrid) assert(value == 0.f);
  assert(fabsf(right[10] - dryRight[10]) < 1e-6f);
  pad.percussion.set(PS_SAMPLE_PAN, 0);
  pad.percussion.set(PS_BALANCE, 0);
  pad.percussion.set(PS_PAD_ENV, 1);
  pad.percussion.set(PS_PAD_ATTACK, .005f);
  pad.percussion.set(PS_PAD_HOLD, .004f);
  pad.percussion.set(PS_PAD_DECAY, .005f);
  pad.percussion.set(PS_PAD_CURVE, 0);
  pad.percussion.set(PS_PAD_ADHSR, 0); // legacy one-shot compatibility
  play(PS_HYBRID, hybrid);
  for (int i = 0; i < frames; ++i) {
    const float expected = (dry[i] + synth[i]) * PercEnvelope(i / float(rate), .005f, .004f, .005f, 0);
    assert(fabsf(hybrid[i] - expected) < .00001f);
  }
  {
    PadAmpEnvelope env;
    env.enabled = true;
    env.attack = .002f; env.decay = .002f; env.hold = .003f;
    env.sustain = .4f; env.release = .004f;
    const float dt = .001f;
    assert(env.tick(dt, false, false) == 0);
    env.tick(dt, false, false);
    env.tick(dt, false, false);
    env.tick(dt, false, false);
    assert(fabsf(env.tick(dt, false, false) - .4f) < .001f);
    assert(fabsf(env.tick(dt, true, false) - .4f) < .001f);
    env.tick(dt, true, false);
    assert(env.tick(dt, true, false) < .4f);
    // The envelope enforces a minimum release of 32 samples.
    for (int i = 0; i < 40; ++i) env.tick(dt, true, false);
    assert(env.done);
  }
  pad.percussion.set(PS_PAD_ENV, 0);

  auto& other = engine->pads[5];
  PercPreset(other.percussion, 12);
  other.percussion.setSourceEnabled(true, true);
  other.p.choke = pad.p.choke = CHOKE_ENGINE1;
  AtomicStore(&pad.percussion.mode, int(PS_SYNTH));
  engine->allNotesOff();
  engine->render(hybrid, right, frames);
  engine->triggerPad(4, 1, 0);
  engine->render(hybrid, right, 256);
  engine->triggerPad(5, 1, 0);
  int choked = 0;
  for (auto& v : engine->voices) if (v.active && v.synthesized && v.pad == 4 && v.eRelT >= 0) ++choked;
  assert(choked == 1);
  engine->render(hybrid, right, frames);
  for (auto& v : engine->voices) assert(!v.active || v.pad != 4);
  engine->shutdown();
  delete engine;
  fprintf(stderr, "Percussion engine Sample, Synth, aligned Hybrid sum, pan, balance, pad envelope and choke groups passed\n");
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

static MelodyEvent pitched(int at, int length, int pitch) {
  MelodyEvent event = {};
  event.start = at; event.length = length;
  event.pitch = (u8)pitch; event.velocity = 100; event.gate = event.probability = 100;
  return event;
}

static void checkRootDetection() {
  assert(DetectMelodyRoot("Bass_F#2.wav", nullptr).filename == 42);
  assert(DetectMelodyRoot("Keys_Bb3.aif", nullptr).filename == 58);
  assert(DetectMelodyRoot("Sample_Db-1.wav", nullptr).filename == 1);
  assert(DetectMelodyRoot("Loop_Am_120.wav", nullptr).suggested() < 0);
  assert(DetectMelodyRoot("Phrase_C4_G4.wav", nullptr).suggested() < 0);
  assert(DetectMelodyRoot("Patch_F#.wav", nullptr).filenameClass == 6);
  Sample sample;
  sample.rate = 48000;
  sample.frames = 48000;
  sample.ch[0] = (float*)malloc(sizeof(float) * sample.frames);
  assert(sample.ch[0]);
  for (int i = 0; i < sample.frames; ++i) {
    // A sub bass with a strong octave and a quiet fundamental.
    const double t = i * (2 * 3.141592653589793 * 55 / sample.rate);
    sample.ch[0][i] = .25 * sin(t) + .62 * sin(2 * t);
  }
  auto root = DetectMelodyRoot("Bass_A2.wav", &sample);
  assert(root.audio == 33 && root.filename == 45 && root.suggested() == 33);
  for (int i = 0; i < sample.frames; ++i)
    sample.ch[0][i] = .7 * sin(i * (2 * 3.141592653589793 * 261.625565 / sample.rate));
  assert(DetectMelodyRoot("Piano.wav", &sample).audio == 60);
  u32 random = 1;
  for (int i = 0; i < sample.frames; ++i) {
    random ^= random << 13; random ^= random >> 17; random ^= random << 5;
    sample.ch[0][i] = (int(random & 65535) - 32768) / 32768.f;
  }
  assert(DetectMelodyRoot("Noise.wav", &sample).audio < 0);
  fprintf(stderr, "Melodic root detection passed for filenames, tones, octave ambiguity and noise\n");
}

static void checkMelody(Plugin& plugin, const char* wave) {
  assert(plugin.load("HEIST 2\nend\n"));
  {
    auto& pat = plugin.S().pats[plugin.S().current];
    auto& lane = pat.melody;
    lane = {}; lane.source = 3; lane.root = 62; lane.key = 2; lane.scale = 3; lane.mono = 2; lane.glideMs = 175;
    assert(lane.add(pitched(120, 480, 65)));
    auto& patch = plugin.E().pads[3].percussion;
    patch.set(PS_CUTOFF, 1234.f);
    const float cutoff = patch.get(PS_CUTOFF);
    const Str instrument = plugin.saveInstrument(plugin.cur, 3);
    assert(strstr(instrument.c(), "\nminstrument ") && !strstr(instrument.c(), "\nmnote "));
    assert(plugin.loadPart(Plugin::PART_PAD, plugin.cur, 5, instrument.c()));
    assert(lane.source == 5 && lane.root == 62 && lane.key == 2 && lane.scale == 3 && lane.mono == 2 && lane.glideMs == 175);
    assert(lane.count == 1 && lane.events[0].pitch == 65 && lane.events[0].start == 120 && lane.events[0].length == 480);
    assert(fabsf(plugin.E().pads[5].percussion.get(PS_CUTOFF) - cutoff) < .0001f);
    pat.locked = true;
    assert(!plugin.loadPart(Plugin::PART_PAD, plugin.cur, 6, instrument.c()));
    pat.locked = false;
    const Str plain = plugin.savePart(Plugin::PART_PAD, plugin.cur, 3);
    assert(plugin.loadPart(Plugin::PART_PAD, plugin.cur, 6, plain.c()) && lane.source == 5);
    assert(plugin.load("HEIST 2\nend\n"));
    fprintf(stderr, "Instrument saves restore synth and melodic setup without replacing notes\n");
  }
  auto& seq = plugin.S();
  auto& pattern = seq.pats[0];
  auto& lane = pattern.melody;
  lane = {};
  lane.source = 3;
  lane.root = 60;
  lane.key = 2;
  lane.scale = 3;
  lane.seed = 420;
  assert(lane.hasPitch(62) && lane.hasPitch(65) && !lane.hasPitch(66));
  assert(lane.transposeDegree(62, -1) == 60 && lane.transposeDegree(62, 2) == 65);
  {
    auto note = pitched(120, 480, 64); // D Dorian: E is in scale, F# is not
    note.pitch = 66;
    QuantizeMelodyEvent(lane, note);
    assert(note.pitch == 65 && note.start == 120 && note.length == 480);
    note.pitch = 66; note.locked = 1;
    QuantizeMelodyEvent(lane, note);
    assert(note.pitch == 66);
  }
  lane.add(pitched(120, 480, 62));
  lane.events[0].tied = 1;
  lane.add(pitched(600, 240, 62));
  lane.add(pitched(240, 300, 65));
  assert(MelodyTieContinuation(lane, lane.events[1]));
  assert(MelodyTiedTicks(lane, lane.events[0]) == 720);
  auto chord = pitched(960, 450, 62);
  MelodyVoicing voicing;
  voicing.quality = kMelodyChordCount - 2;
  voicing.voices = 4;
  voicing.strum = -20;
  VoiceMelodyChord(lane, chord, voicing);
  assert(chord.tones == 4 && chord.intervals[1] == 3 && chord.intervals[3] == 10);
  chord.setEditValue(LaneSynth(PS_SHAPE), 25);
  Melody folded = lane;
  folded.fold = 1;
  folded.add(pitched(120, 480, 66));   // outside D Dorian, still editable
  folded.add(pitched(4000, 480, 68));  // after the loop end
  int pitches[128];
  const int count = MelodyPitchRows(folded, false, 3840, pitches);
  bool found66 = false, found68 = false;
  for (int i = 0; i < count; ++i) {
    found66 |= pitches[i] == 66;
    found68 |= pitches[i] == 68;
  }
  assert(count < 128 && found66 && !found68);
  folded.scale = 0;
  assert(MelodyPitchRows(folded, false, 3840, pitches) == 128);

  lane.add(chord);
  assert(MelodyToneStart(chord, 0) == 1020 && MelodyToneStart(chord, 3) == 960);
  const u32 firstId = lane.events[0].id;
  lane.events[0].locked = 1;
  Melody generated = lane;
  generated.protectedRanges[generated.rangeCount++] = {3300, 3840};
  MelodyGeneration settings;
  settings.profile = 5;
  GenerateMelody(generated, settings, 3840, 240);
  Melody bounded = {};
  bounded.key = 2;
  bounded.scale = 3;
  bounded.seed = 420;
  MelodyGeneration range;
  range.low = 48;
  range.high = 53;
  GenerateMelody(bounded, range, 3840, 240);
  assert(bounded.count);
  for (int i = 0; i < bounded.count; ++i)
    assert(bounded.events[i].pitch >= 48 && bounded.events[i].pitch <= 53);
  Melody repeat = generated;
  GenerateMelody(repeat, settings, 3840, 240);
  assert(generated.count == repeat.count && generated.count > 2);
  assert(generated.events[0].id == firstId && generated.events[0].locked && generated.events[1].tones);
  for (int i = 0; i < generated.count; ++i) {
    auto a = generated.events[i], b = repeat.events[i];
    a.id = b.id = 0;
    assert(a.pitch == b.pitch && a.start == b.start && a.length == b.length && a.velocity == b.velocity);
    assert(a.tones || generated.hasPitch(a.pitch));
    assert(a.start + a.length <= 3300);
  }

  seq.current = 0;
  seq.held = seq.power = seq.active = true;
  seq.origin = 0;
  seq.swingDepth = 0;
  SeqHit hits[32] = {};
  const double spb = 24000;
  {
    Melody rendered = {};
    auto c = pitched(0, 960, 60);
    c.tones = 3; c.intervals[0] = 4; c.intervals[1] = 7; c.intervals[2] = 12;
    assert(rendered.add(c) && ForkMelodyChords(rendered, 3840));
    auto& rhythm = rendered.rhythm[0];
    rhythm.enabled = 1; rhythm.rate = 3; rhythm.steps = 4;
    rhythm.length[0] = 1; rhythm.setGateTicks(0, 120);
    rhythm.length[2] = 1; rhythm.setGateTicks(2, 120);
    assert(seq.collectMelody(rendered, 0, 24000, spb, 0, hits, 32, 1) == 6);
    for (int i = 0; i < 6; ++i) assert(!hits[i].melodicMono && hits[i].gate == 3000);
    assert(ApplyMelodyRhythm(rendered, 0, 3840));
    assert(rendered.count == 7 && rendered.events[0].hasExpandedNotes && rendered.events[0].length == 960);
    assert(seq.collectMelody(rendered, 0, 24000, spb, 0, hits, 32, 1) == 6);
  }
  assert(seq.collectMelody(lane, 0, 2999, spb, 0, hits, 32) == 0);
  assert(seq.collectMelody(lane, 2999 / spb, 8000, spb, 17, hits, 32) == 2);
  assert(hits[0].offset == 18 && hits[0].melodicPitch == 62 && hits[0].mods.pitch == 2);
  assert(hits[0].gate == 18000 && hits[1].melodicPitch == 65);
  pattern.res = RES_32;  // timing is absolute in musical ticks
  assert(seq.collectMelody(lane, 0, 3001, spb, 0, hits, 32) == 1 && hits[0].offset == 3000);
  pattern.res = RES_16;
  SeqHit lead = hits[0];
  assert(seq.collectMelody(lane, .95, 4000, spb, 0, hits, 32) == 4);
  assert(hits[0].offset == 2700 && hits[3].offset == 1200);
  lane.mono = 1;
  assert(seq.collectMelody(lane, .95, 4000, spb, 0, hits, 32) == 1 && hits[0].melodicPitch == 62 && hits[0].melodicMono == 1);
  lane.mono = 0;
  Melody expanded = lane;
  assert(ExpandMelodyChord(expanded, 3, 3840) && expanded.count == 7);
  assert(expanded.events[3].pitch == 62 && expanded.events[3].start == 1020 && expanded.events[3].length == 390);
  assert(expanded.events[3].editValue(LaneSynth(PS_SHAPE)) == 25);
  Melody voicingTest = {};
  auto inverted = pitched(0, 960, 60);
  MelodyVoicing firstInversion;
  firstInversion.inversion = 1;
  VoiceMelodyChord(voicingTest, inverted, firstInversion);
  inverted.bass = 1;
  assert(MelodyBassPitch(inverted) == 48);
  inverted.bass = 2;
  assert(MelodyBassPitch(inverted) == 52);
  inverted.arp = {ARP_UP, 0, 1, 50};
  assert(voicingTest.add(inverted));
  assert(seq.collectMelody(voicingTest, 0, 24000, spb, 0, hits, 32) == 5);
  assert(hits[0].melodicPitch == 52 && hits[0].gate == 24000);
  for (int i = 0; i < 4; ++i) {
    const int expected[] = {64, 67, 72, 64};
    assert(hits[i + 1].melodicPitch == expected[i] && hits[i + 1].offset == i * 6000 && hits[i + 1].gate == 3000);
  }
  voicingTest.events[0].arpBass = true;
  assert(ExpandMelodyChord(voicingTest, 0, 3840) && voicingTest.count == 4);
  for (int i = 0; i < 4; ++i) {
    const int expected[] = {52, 64, 67, 72};
    assert(voicingTest.events[i].pitch == expected[i] && voicingTest.events[i].length == 120);
  }
  const int arpNotes[] = {60, 64, 67, 71};
  const int downUp[] = {71, 67, 64, 60, 64, 67};
  const int outsideIn[] = {60, 71, 64, 67};
  const int insideOut[] = {64, 67, 60, 71};
  for (int i = 0; i < 6; ++i) assert(ArpPitch(arpNotes, 4, {ARP_DOWN_UP}, i) == downUp[i]);
  for (int i = 0; i < 4; ++i) {
    assert(ArpPitch(arpNotes, 4, {ARP_OUTSIDE_IN}, i) == outsideIn[i]);
    assert(ArpPitch(arpNotes, 4, {ARP_INSIDE_OUT}, i) == insideOut[i]);
  }
  unsigned seen = 0;
  for (int i = 0; i < 16; ++i) {
    const int pitch = ArpPitch(arpNotes, 4, {ARP_RANDOM}, i);
    for (int j = 0; j < 4; ++j) if (pitch == arpNotes[j]) seen |= 1u << j;
  }
  assert(seen == 0xf);
  Melody scaleChords = {};
  scaleChords.key = 0;
  scaleChords.scale = 1;
  MelodyVoicing degreeVoicing;
  degreeVoicing.scaleDegrees = true;
  const int thirds[] = {4, 3, 3, 4, 4, 3, 3};
  const int fifths[] = {7, 7, 7, 7, 7, 7, 6};
  for (int i = 0; i < 7; ++i) {
    auto degree = pitched(0, 960, 60 + kSpreadScales[1].semitones[i]);
    VoiceMelodyChord(scaleChords, degree, degreeVoicing);
    assert(degree.tones == 3 && degree.intervals[1] == thirds[i] && degree.intervals[2] == fifths[i]);
  }
  auto seventh = pitched(0, 960, 62);
  degreeVoicing.quality = 6;
  VoiceMelodyChord(scaleChords, seventh, degreeVoicing);
  assert(seventh.tones == 4 && seventh.intervals[1] == 3 && seventh.intervals[3] == 10);

  lane.generation = settings;
  lane.generation.detailed = 1;
  lane.generation.lengthLonger = 120; lane.generation.lengthShorter = 60;
  lane.generationSaved = 1;
  lane.protectedRanges[lane.rangeCount++] = {3300, 3840};
  lane.events[2].setEditValue(LANE_CUTOFF, 37);
  lane.events[2].setEditValue(LANE_SHIFT, 50);
  lane.events[2].setEditValue(LANE_REPEAT, 2);
  lane.events[2].setEditValue(LaneSynth(PS_CUTOFF), -48);
  assert(seq.collectMelody(lane, 0, 14000, spb, 0, hits, 32) == 3);
  assert(hits[1].offset == 9000 && hits[2].offset == 12750);
  assert(hits[1].gate == 3750 && fabsf(hits[1].mods.cutoff - .37f) < .001f);
  assert(hits[1].mods.melodyEdits->synthEdits[PS_CUTOFF] == -48);
  lane.events[3].bass = 2;
  lane.events[3].arp = {ARP_DOWN, 3, 2, 63};
  lane.events[3].arpBass = true;
  lane.events[3].scaleDegrees = true;
  lane.chordKeys = true;
  lane.chordKeyVoicing = degreeVoicing;
  const Str part = plugin.savePart(Plugin::PART_PATTERN, plugin.cur, 0);
  assert(strstr(part.c(), "mnote ") && plugin.loadPart(Plugin::PART_PATTERN, plugin.cur, 1, part.c()));
  auto& loaded = seq.pats[1].melody;
  assert(loaded.count == 4 && loaded.events[0].id == firstId && loaded.root == 60 && loaded.events[3].strum == -20);
  assert(loaded.events[3].voiceCount == 4 && loaded.generationSaved && loaded.generation.profile == 5);
  assert(loaded.generation.lengthLonger == 120 && loaded.generation.lengthShorter == 60);
  assert(loaded.events[3].bass == 2 && loaded.events[3].arp.mode == ARP_DOWN &&
         loaded.events[3].arp.rate == 3 && loaded.events[3].arp.gate == 63 && loaded.events[3].arpBass);
  assert(loaded.events[3].scaleDegrees && loaded.chordKeys && loaded.chordKeyVoicing.scaleDegrees &&
         loaded.chordKeyVoicing.quality == 6);
  assert(loaded.events[3].editValue(LaneSynth(PS_SHAPE)) == 25);
  assert(loaded.rangeCount == 1 && loaded.protectedRanges[0].start == 3300);
  assert(loaded.events[2].editValue(LANE_CUTOFF) == 37 && loaded.events[2].editValue(LaneSynth(PS_CUTOFF)) == -48);
  assert(loaded.events[2].editValue(LANE_REPEAT) == 2 && loaded.events[2].editValue(LANE_SHIFT) == 50);
  assert(plugin.loadPart(Plugin::PART_PATTERN, plugin.cur, 1,
                         "HEIST 2\npart pattern\nmelody 0 1 3 62 2 3 0 0 0 0 0 0 4\nend\n"));
  assert(loaded.source == 3 && loaded.root == 62 && loaded.scale == 3);
  loaded.add(pitched(0, 480, 62));
  assert(seq.collectMelody(loaded, 0, 64, spb, 0, hits, 32) == 1 && hits[0].mods.force == 0);
  assert(plugin.loadPart(Plugin::PART_PATTERN, plugin.cur, 1, "HEIST 2\npart pattern\npat 0 len=12 res=1\nend\n"));
  assert(seq.pats[1].length == 12 && seq.pats[1].melody.count == 0);
  Vec<u8> midi;
  plugin.patternToMidi(plugin.cur, 0, midi);
  assert(midi.n > 22 && midi[12] == 3 && midi[13] == 192); // 960 ticks per quarter note

  assert(plugin.loadPadFileTo(plugin.cur, 3, wave, 0));
  Engine& engine = plugin.E();
  engine.allNotesOff();
  auto& pad = engine.pads[3].p;
  pad.mode = MODE_LOOP;
  pad.choke = CHOKE_SELF;
  engine.triggerMelody(lead, .125, spb);
  const int first = [&] {
    for (int i = 0; i < Engine::kVoices; ++i) if (engine.voices[i].active && engine.voices[i].melodyEnd > 0) return i;
    return -1;
  }();
  assert(first >= 0);
  const auto original = engine.voices[first].key;
  SeqHit second = lead;
  second.melodicEnd += .5;
  engine.triggerMelody(second, .2, spb);
  int voices = 0;
  for (const auto& voice : engine.voices) if (voice.active && voice.melodic && voice.eRelT < 0 && voice.melodyEnd > 0) ++voices;
  assert(voices == 2 && engine.voices[first].key == original);
  engine.clockMelody(.25, 48000);  // the tempo changes while both notes are held
  assert(engine.voices[first].gateLeft == 30000);
  engine.clockMelody(.9, 48000);
  assert(engine.voices[first].eRelT >= 0);   // second same-pitch note is still held
  SeqHit glide = second;
  glide.melodicMono = 2;
  glide.melodicEnd = 1.8;
  glide.mods.pitch = 7;
  glide.glideMs = 80;
  engine.triggerMelody(glide, .9, spb);
  int held = 0;
  for (const auto& voice : engine.voices) if (voice.active && voice.melodic && voice.eRelT < 0) {
    ++held;
    assert(voice.hitSemis == 7 && voice.glideFrom == -5 && voice.glideEnd > voice.glideStart);
  }
  assert(held == 1);
  engine.allNotesOff();
  float testL[512] = {}, testR[512] = {};
  engine.render(testL, testR, 512);
  {
    SeqHit arp = lead;
    arp.melodicMono = 0; arp.melodicEnd = 1; arp.mods.pitch = 2;
    engine.triggerMelody(arp, .9, spb);
    engine.render(testL, testR, 80);
    Voice* tail = nullptr;
    for (auto& v : engine.voices) if (v.active && v.melodic && v.hitSemis == 2) tail = &v;
    assert(tail);
    engine.clockMelody(1.01, spb);
    assert(tail->eRelT >= 0);
    arp.mods.pitch = 9; arp.melodicEnd = 1.1;
    engine.triggerMelody(arp, 1.01, spb);
    assert(tail->active && tail->eRelT >= 0 && !tail->melodyFadeTotal);
    engine.allNotesOff();
    engine.render(testL, testR, 512);
  }
  SeqHit mono = lead;
  mono.melodicMono = 1;
  mono.melodicEnd = 1;
  engine.triggerMelody(mono, .1, spb);
  engine.render(testL, testR, 80);
  const auto findPitch = [&](int pitch) -> Voice* {
    for (auto& v : engine.voices) if (v.active && v.melodic && v.hitSemis == pitch) return &v;
    return nullptr;
  };
  auto* old = findPitch(2);
  assert(old && old->et > 0);
  engine.clockMelody(1.05, spb);  // the outgoing note is already in its envelope release
  mono.mods.pitch = 9;
  mono.melodicEnd = 2;
  engine.triggerMelody(mono, 1.05, spb);
  auto* next = findPitch(9);
  assert(next && next->et == 0 && next->melodyWait > 0 && old->melodyFadeOut == next->melodyWait);
  const int handoff = next->melodyWait;
  engine.render(testL, testR, handoff / 2);
  assert(next->et == 0 && old->melodyFadeOut > 0);
  mono.mods.pitch = 12;  // replace a queued hit without extending the old fade
  engine.triggerMelody(mono, 1.0505, spb);
  assert(!findPitch(9));
  assert(findPitch(12) && findPitch(12)->melodyWait == old->melodyFadeOut);
  const int remaining = old->melodyFadeOut;
  engine.render(testL, testR, remaining);
  assert(findPitch(12) && findPitch(12)->et == 0);
  engine.render(testL, testR, 1);
  assert(!findPitch(2) && findPitch(12) && findPitch(12)->et == 1);
  engine.releaseMelody();
  for (const auto& voice : engine.voices) assert(!voice.melodic || voice.melodyEnd < 0 || voice.eRelT >= 0);

  lane = {};
  lane.source = 3; lane.root = 60;
  lane.add(pitched(0, 960, 60));
  plugin.publishMelodies();
  plugin.receiveMelodies();
  assert(plugin.hasMelodyAudio && plugin.melodyAudio[plugin.cur][0].count == 1);
  engine.allNotesOff();
  assert(plugin.loadPadFileTo(plugin.cur, 0, wave, 0));
  pattern.vel[0][0] = 100;
  plugin.prefs.preRoll = 0;
  plugin.internalPlay = true;
  plugin.lastRunning = false;
  float buffer[2][256] = {};
  float* out[64] = {buffer[0], buffer[1]};
  plugin.processBlock(nullptr, out, 256);
  bool pitchedVoice = false, drumVoice = false;
  for (const auto& voice : engine.voices) if (voice.active && voice.eRelT < 0) {
    pitchedVoice |= voice.melodic && voice.pad == 3;
    drumVoice |= !voice.melodic && voice.pad == 0;
  }
  float peak = 0;
  for (float sample : buffer[0]) { assert(std::isfinite(sample)); peak = Max(peak, fabsf(sample)); }
  assert(pitchedVoice && drumVoice && peak > 0.01f);
  plugin.midiIn(70, 0x90 | plugin.cur, Sequencer::kPatternNoteLow + 1, 100);
  plugin.processBlock(nullptr, out, 256);
  assert(seq.current == 1);
  for (const auto& voice : engine.voices) assert(!voice.melodic || voice.eRelT >= 0);
  plugin.internalPlay = false;
  plugin.processBlock(nullptr, out, 256);

  lane.erase(0);
  assert(plugin.melodyAudio[plugin.cur][0].count == 1);
  plugin.publishMelodies();
  plugin.receiveMelodies();
  assert(plugin.melodyAudio[plugin.cur][0].count == 0);
  fprintf(stderr, "Melody timing, ties, generation, harmony, preset round trip, MIDI export, polyphony and glide passed\n");
}

static void checkRecording(const char* wave) {
  struct ClockHost : HostIf {
    VstTimeInfo info = {};
    VstTimeInfo* time(VstInt32) override { return &info; }
    void midiOut(VstEvents*) override {}
    void beginEdit(int) override {}
    void endEdit(int) override {}
    void automate(int, float) override {}
    void paramsChanged() override {}
    void sizeWindow(int, int) override {}
    void names(char* product, char* vendor) override { product[0] = vendor[0] = 0; }
  } host;
  auto* p = new Plugin();
  p->init(false);
  p->setRate(48000);
  assert(p->loadPadFileTo(0, 3, wave, 0));
  auto& q = p->seqs[0];
  auto& lane = q.pats[0].melody;
  lane.source = 3; lane.root = 60; lane.key = 0; lane.scale = 1;
  lane.mono = 2;
  lane.chordKeys = true;
  lane.chordKeyVoicing.scaleDegrees = true;
  lane.chordKeyVoicing.quality = kMelodyChordCount - 2;
  q.editorView = 2;
  p->publishMelodies();
  float data[2][256] = {};
  float* out[64] = {data[0], data[1]};
  p->recOn = p->internalPlay = true;
  p->prefs.preRoll = 0;
  p->midiIn(0, 0x90, 62, 90);
  p->midiIn(128, 0x80, 62, 0);
  p->process(nullptr, out, 256);
  assert(!p->drainPitchedTakes() && lane.count == 0);
  p->setKeyboardPitch(0, 61);
  p->midiIn(0, 0x90, 62, 90);
  p->midiIn(128, 0x90, 65, 80);
  p->process(nullptr, out, 256);
  assert(AtomicLoad(&p->inputNotes[0][62]) == 90 && AtomicLoad(&p->inputNotes[0][65]) == 80);
  p->midiIn(0, 0x80, 62, 0);
  p->midiIn(128, 0x80, 65, 0);
  p->process(nullptr, out, 256);
  assert(!AtomicLoad(&p->inputNotes[0][62]) && !AtomicLoad(&p->inputNotes[0][65]));
  assert(p->drainPitchedTakes() && lane.count == 2);
  assert(lane.events[0].tones == 3 && lane.events[0].pitch == 62 && lane.events[0].intervals[1] == 3);
  assert(lane.events[1].tones == 3 && lane.events[1].pitch == 65);
  p->receiveMelodies();
  assert(p->melodyAudio[0][0].count == 2 && p->inputKeyboardPad(0) == 3);
  SeqHit hits[8] = {};
  q.held = q.active = q.power = true;
  assert(q.collectMelody(lane, 0, 1000, 24000, 0, hits, 8, 2, false) == 6);
  for (const auto& hit : hits) if (hit.melodicPitch >= 0) assert(!hit.melodicMono);
  const int count = lane.count;
  p->setKeyboardPitch(0, -61);
  p->midiIn(0, 0x90, 62, 90);
  p->midiIn(128, 0x80, 62, 0);
  p->process(nullptr, out, 256);
  assert(!p->drainPitchedTakes() && lane.count == count);
  p->internalPlay = false;
  p->process(nullptr, out, 256);
  p->recQuant = true;
  for (int division = 0; division < Plugin::kRecordGrids; ++division) {
    p->recDivision = division;
    const double grid = Plugin::recordTicks[division] / 960.;
    assert(fabs(p->quantizeInput(grid * 1.6, 1) - 2 * grid) < 1e-8);
    assert(fabs(p->quantizeInput(grid * .8, 2) - grid) < 1e-8);
  }
  p->setKeyboardPitch(0, 61);
  p->recDivision = 2;
  p->recQuant = true;
  p->prefs.preRoll = 1;
  p->metronome = false;
  p->internalPlay = true;
  p->process(nullptr, out, 256);
  assert(p->counting && !p->captureReady);
  float clickPeak = 0;
  for (float value : data[0]) clickPeak = Max(clickPeak, fabsf(value));
  assert(clickPeak > 0);
  for (int i = 0; i < 380 && !p->lastRunning; ++i) p->process(nullptr, out, 256);
  assert(p->lastRunning && !p->counting && p->captureReady);
  p->internalPlay = false;
  p->process(nullptr, out, 256);
  p->hif = &host;
  host.info.tempo = 120;
  host.info.timeSigNumerator = 4;
  host.info.timeSigDenominator = 4;
  host.info.flags = kVstTransportPlaying | kVstPpqPosValid | kVstTempoValid | kVstTimeSigValid;
  const int before = lane.count;
  for (int i = 0; i < 390; ++i) {
    host.info.ppqPos = fmod(i * 256. / 24000, 4.);
    if (i == 0 || i == 380) {
      p->midiIn(0, 0x90, 62, 95);
      p->midiIn(128, 0x80, 62, 0);
    }
    p->process(nullptr, out, 256);
    p->drainPitchedTakes();
  }
  assert(p->captureReady && lane.count == before + 1);
  assert(lane.events[before].start % 480 == 0 && lane.events[before].length % 480 == 0);
  p->hif = nullptr;
  p->recOn = false;
  p->process(nullptr, out, 256);
  const Str saved = p->save();
  assert(strstr(saved.c(), "recordgrid 1 2"));
  p->recDivision = 0;
  p->recQuant = false;
  p->load(saved.c());
  assert(p->recQuant && p->recDivision == 2);
  assert(p->seqs[0].pats[0].melody.count == before + 1);
  p->destroy();
  fprintf(stderr, "MIDI Keys, single-key chord capture, polyphonic chord playback, quantize divisions and internal/host count-in passed\n");
}

static void checkMidiInputRouting(const char* wave) {
  auto* p = new Plugin();
  p->init(false);
  p->setRate(48000);
  float audio[2][256] = {};
  float* out[64] = {audio[0], audio[1]};
  p->engs[2].pads[0].p.note = 60;
  p->engs[0].pads[0].p.note = 60;
  p->selectEngine(2);
  AtomicStore(&p->midiSelectedEngine, 1);
  p->midiIn(0, 0x99, 60, 100);  // channel 10 normally addresses grouped pads
  p->processBlock(nullptr, out, 256);
  assert(p->engs[2].heldVel[0] && !p->engs[0].heldVel[0]);
  p->selectEngine(3);
  p->midiIn(0, 0x89, 60, 0);
  p->processBlock(nullptr, out, 256);
  assert(!p->engs[2].heldVel[0]);
  const Str state = p->save();
  AtomicStore(&p->midiSelectedEngine, 0);
  assert(p->load(state.c()) && AtomicLoad(&p->midiSelectedEngine) == 1);
  AtomicStore(&p->midiSelectedEngine, 0);
  p->midiIn(0, 0x90, 60, 100);
  p->processBlock(nullptr, out, 256);
  assert(p->engs[0].heldVel[0]);
  p->midiIn(0, 0x80, 60, 0);
  p->processBlock(nullptr, out, 256);
  // A melodic import binds its source and MIDI Keys per engine and pattern.
  for (int engine : {0, 2}) {
    assert(p->loadPadFileTo(engine, 32, wave, 0));
    p->engs[engine].pads[32].layerP(0).mode = MODE_GATE;
    auto& lane = p->seqs[engine].pats[0].melody;
    lane.source = 32; lane.root = 60;
    p->setKeyboardPitch(engine, 61);
  }
  p->publishMelodies();
  AtomicStore(&p->midiSelectedEngine, 1);
  p->selectEngine(2);
  p->midiIn(0, 0x90, 67, 100);  // host always sends channel 1
  p->processBlock(nullptr, out, 256);
  auto hasKey = [&](int engine) {
    for (const auto& voice : p->engs[engine].voices)
      if (voice.active && voice.eRelT < 0 && voice.pad == 32 && voice.key == Engine::kKeyboardKey + 67) return true;
    return false;
  };
  assert(hasKey(2) && !hasKey(0));
  p->selectEngine(0);
  p->midiIn(0, 0x80, 67, 0);
  p->processBlock(nullptr, out, 256);
  assert(!hasKey(2));
  p->midiIn(0, 0x90, 67, 100);
  p->processBlock(nullptr, out, 256);
  assert(hasKey(0) && !hasKey(2));
  p->midiIn(0, 0x80, 67, 0);
  p->processBlock(nullptr, out, 256);
  {
    auto& lane = p->seqs[2].pats[0].melody;
    auto& rhythm = lane.rhythm[0];
    rhythm = {};
    rhythm.enabled = 1;
    rhythm.rate = 1; rhythm.steps = 3; rhythm.snap = 2;
    rhythm.length[0] = 1; rhythm.setGateTicks(0, 42); rhythm.setTie(0, true);
    rhythm.length[1] = 1; rhythm.setGateTicks(1, 65);
    rhythm.setGateTicks(2, 30);
    MelodyEvent note = {};
    note.start = 0; note.length = 960; note.pitch = 60;
    note.velocity = 100; note.probability = 100; note.gate = 100; note.rhythmBypass = true;
    assert(lane.add(note));
    const Str savedRhythm = p->save();
    assert(strstr(savedRhythm.c(), "mrhy 0 0 1 1 3"));
    rhythm = {};
    assert(p->load(savedRhythm.c()));
    const auto& restored = p->seqs[2].pats[0].melody.rhythm[0];
    assert(restored.enabled && restored.rate == 1 && restored.steps == 3 && restored.snap == 2);
    assert(restored.length[0] && restored.duration[0] == 21 && restored.tied(0));
    assert(restored.duration[2] == 15 && !restored.length[2]);
    assert(p->seqs[2].pats[0].melody.events[0].rhythmBypass);
    p->publishMelodies();
    p->processBlock(nullptr, out, 256);
    assert(p->seqs[2].pats[0].melody.count == 1 && p->melodyAudio[2][0].count == 1);
    assert(p->melodyAudio[2][0].rhythm[0].enabled);
  }
  delete p;
  fprintf(stderr, "MIDI input routing, held note release and state recall passed\n");
}

int main(int argc, char** argv) {
  assert(argc == 2);
  {
    Mixer mix;
    mix.init();
    auto* bus = (MixBus*)calloc(1, sizeof(MixBus));
    float l[32] = {}, r[32] = {};
    float* out[] = {l, r};
    for (int i = 0; i < 32; ++i) { bus->master[0][i] = 2.f; bus->master[1][i] = 1.f; }
    mix.process(*bus, 32, out, 2, 0, 120);
    assert(fabsf(l[0] - 2.f) < .001f);
    mix.limiterOn = 1;
    mix.process(*bus, 32, out, 2, 0, 120);
    assert(l[0] <= .8913f && fabsf(l[0] - 2.f * r[0]) < .001f);
    assert(mix.limiterReduction > 0);
    free(bus);
    mix.shutdown();
    fprintf(stderr, "Master sample-peak limiter ceiling, stereo link and bypass passed\n");
  }
  {
    Sample sample;
    sample.frames = 40;
    sample.ch[0] = (float*)calloc(40, sizeof(float));
    sample.ch[1] = (float*)calloc(40, sizeof(float));
    for (int i = 0; i < 40; ++i) {
      sample.ch[0][i] = 1;
      sample.ch[1][i] = i < 20 ? 1.f : -1.f;
    }
    assert(SliceZeroCrossing(&sample, 17, 1, 39) == 20);
    assert(SliceZeroCrossing(&sample, 12, 1, 15) == 12);
  }
  checkSteelPlate();
  checkGalaxy();
  checkLofi();
  checkLofiNoise(argv[1]);
  checkLofiStages();
  checkDupe();
  checkRootDetection();
  checkRecording(argv[1]);
  checkMidiInputRouting(argv[1]);
  @autoreleasepool {
    [NSApplication sharedApplication];
    auto* p = new Plugin();
    p->init();
    {
      AtomicStore(&p->mix.limiterOn, 1);
      const Str state = p->save();
      AtomicStore(&p->mix.limiterOn, 0);
      assert(p->load(state.c()) && AtomicLoad(&p->mix.limiterOn) == 1);
      AtomicStore(&p->mix.limiterOn, 0);
    }
    auto* e = static_cast<MacEditor*>(p->editor);
    auto window = [[HeistTestWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1600, 1000)
                                              styleMask:NSWindowStyleMaskBorderless
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    assert(e->open(window.contentView));
    auto& a = *e->app;
    auto v = e->view;
    assert(![v acceptsFirstResponder]);
    {
      const bool controls = a.settings.keyControls, extended = a.settings.extKeys;
      const bool text = a.textFocus, last = a.textFocusLast;
      const int rename = a.renameTarget;
      a.textFocus = a.textFocusLast = false; a.renameTarget = -1;
      a.settings.keyControls = true; a.settings.extKeys = false;
      assert(a.keyRoute(KEY_SPACE) == App::KEYS_HOST);
      assert(!a.hostKey(' ', 0, 0, true));
      a.settings.extKeys = true;
      assert(a.keyRoute(KEY_SPACE) == App::KEYS_HEIST);
      a.textFocus = true;
      assert(a.keyRoute(KEY_SPACE) == App::KEYS_HEIST);
      a.settings.keyControls = controls; a.settings.extKeys = extended;
      a.textFocus = text; a.textFocusLast = last; a.renameTarget = rename;
      fprintf(stderr, "Host Space and text-entry routing passed\n");
    }

    auto move = [&](int x, int y) {
      a.in.setMouse(x, y);
      a.in.any = true;
      e->idle();
    };
    a.setNavPlace("/Volumes", true);
    assert(a.navPlaceIndex("/Volumes") >= 0);
    {
      Settings restored;
      restored.load();
      bool found = false;
      for (int i = 0; i < restored.navPlaces.n; ++i) if (restored.navPlaces[i] == "/Volumes") found = true;
      assert(found);
    }
    a.setNavPlace("/Volumes", false);
    assert(a.navPlaceIndex("/Volumes") < 0);
    a.ui.menu.resultOwner = HashId("tr.gear"); a.ui.menu.result = 51;
    move(800, 170);
    assert(AtomicLoad(&p->midiSelectedEngine) == 1);
    a.ui.menu.resultOwner = HashId("tr.gear"); a.ui.menu.result = 50;
    move(800, 170);
    assert(AtomicLoad(&p->midiSelectedEngine) == 0);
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
    // The edit toolbar must remain available in each pattern view.
    const int previousView = p->S().editorView;
    for (int view = 0; view < 3; ++view) {
      p->S().editorView = view;
      a.firstFrame = true;
      move(700, 300);
      auto shot = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
      [v cacheDisplayInRect:v.bounds toBitmapImageRep:shot];
      [[shot representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
        writeToFile:[NSString stringWithFormat:@"build/mac/pattern-edit-view-%d.png", view] atomically:YES];
    }
    p->S().editorView = previousView;
    a.firstFrame = true;
    move(550, 330);
    auto selectionClick = [&](int x, int y) {
      a.in.down[0] = a.in.pressed[0] = true;
      move(x, y);
      a.in.down[0] = false; a.in.released[0] = true;
      move(x, y);
    };
    auto selectionDrag = [&](int x, int y, int endX, int endY) {
      a.in.down[0] = a.in.pressed[0] = true;
      move(x, y);
      move(endX, endY);
      a.in.down[0] = false; a.in.released[0] = true;
      move(endX, endY);
    };
    assert(a.patternTool == App::PatternTool::Notes);
    move(610, 416);
    const int emptyStep = a.hoverStep;
    assert(a.hoverPad == 0 && emptyStep > 1 && !pat.vel[0][emptyStep]);
    selectionClick(610, 416);
    assert(pat.vel[0][emptyStep] && a.patternPasteTick() == 0);
    pat.vel[0][emptyStep] = 0;
    a.clearSel();
    selectionClick(326, 162);
    assert(a.patternTool == App::PatternTool::Marquee);
    selectionClick(495, 416);
    selectionClick(550, 400);
    assert(a.selCount() == 2);
    a.in.shift = true;
    selectionClick(495, 416);
    a.in.shift = false;
    assert(a.selCount() == 1);
    a.clearSel();
    selectionDrag(610, 416, 495, 400);
    assert(a.selCount() == 2 && !pat.vel[0][emptyStep] && !a.stepSel[40][1]);
    a.clearSel();
    selectionClick(346, 162);
    assert(a.patternTool == App::PatternTool::Range);
    selectionDrag(610, 416, 550, 416);
    assert(a.selCount() == 2 && a.stepSel[1][1] && a.stepSel[40][1]);
    assert(!pat.vel[0][emptyStep] && !pat.trackLen[0]);
    selectionClick(326, 162);
    assert(a.patternTool == App::PatternTool::Marquee);
    selectionClick(326, 162);
    assert(a.patternTool == App::PatternTool::Notes);
    selectionClick(610, 416);
    assert(pat.vel[0][emptyStep]);
    pat.vel[0][emptyStep] = 0;
    fprintf(stderr, "Step note entry, marquee, and range selection across hidden rows passed\n");
    a.clearSel();
    move(550, 330);
    assert(key(@"a") && a.selCount() == 3);
    a.in.down[0] = a.in.pressed[0] = true;
    move(810, 103);  // Copy beside Remix in the top toolbar
    a.in.down[0] = false; a.in.released[0] = true;
    move(810, 103);
    assert(a.haveStepClip);
    move(550, 330);
    assert(key(@"a", true) && a.selCount() == 0);
    assert(key(@"a") && a.selCount() == 3);
    assert(key(@"a", true) && a.selCount() == 0);
    pat.vel[40][1] = 0;
    assert(key(@"a") && key(@"c"));
    move(700, 330);
    int r = a.hoverPad, s = a.hoverStep;
    a.setPatternPasteTick((int)lround(s * StepBeats(pat.res) * kMelodyPPQ));
    assert(key(@"v") && pat.vel[r - 1][s] == 90 && pat.vel[r][s + 1] == 100);
    assert(key(@"x") && !pat.vel[r - 1][s] && !pat.vel[r][s + 1]);
    assert(key(@"v") && key(@"d") && pat.vel[r - 1][s + 2] == 90);
    a.setPatternPasteTick(0);
    {
      a.in.down[0] = a.in.pressed[0] = true;
      move(700, 160);
      a.in.down[0] = false; a.in.released[0] = true;
      move(700, 160);
      const int at = a.patternPasteTick();
      assert(at > 0);
      const int target = (int)floor(at / (StepBeats(pat.res) * kMelodyPPQ));
      assert(key(@"v") && pat.vel[r - 1][target] == 90 && pat.vel[r][target + 1] == 100);
      a.setPatternPasteTick(0);
    }
    move(350, 330);
    assert(!key(@"a"));
    fprintf(stderr, "Pattern keys passed\n");
    a.in.down[0] = a.in.pressed[0] = true;
    move(750, 142);
    assert(a.ui.menu.owner == HashId("tb.lane") && a.ui.menu.open);
    int cutoffIndex = -1;
    bool hasSynthGroup = false, hasLfoGroup = false;
    for (int item = 0; item < a.ui.menu.items.n; ++item) {
      hasSynthGroup |= a.ui.menu.items[item] == ">Synth";
      hasLfoGroup |= a.ui.menu.items[item] == ">LFO and S&H";
      if (a.ui.menu.items[item] == "Cutoff") cutoffIndex = item;
    }
    assert(cutoffIndex >= 0 && hasSynthGroup && hasLfoGroup);
    a.in.down[0] = false;
    a.ui.menu.resultOwner = a.ui.menu.owner;
    a.ui.menu.result = cutoffIndex;
    a.ui.menu.open = false;
    move(700, 330);
    const int synthLane = LaneSynth(PS_CUTOFF);
    assert(p->dragLane == synthLane);
    const int targetPad = a.hoverPad, targetStep = a.hoverStep;
    assert(targetPad >= 0 && targetStep >= 0);
    const int velocity = pat.vel[targetPad][targetStep];
    pat.vel[targetPad][targetStep] = 100;
    a.in.down[0] = a.in.pressed[0] = true;
    move(700, 330);
    move(700, 306);
    a.in.down[0] = false;
    a.in.released[0] = true;
    move(700, 306);
    const int cutoff = pat.get(synthLane, targetPad, targetStep);
    assert(cutoff > 0 && pat.vel[targetPad][targetStep] == 100);
    const Str synthPattern = p->savePart(Plugin::PART_PATTERN, p->cur, 0);
    assert(p->loadPart(Plugin::PART_PATTERN, p->cur, 1, synthPattern.c()));
    assert(p->S().pats[1].get(synthLane, targetPad, targetStep) == cutoff);
    p->S().pats[1].clear();
    pat.vel[targetPad][targetStep] = (u8)velocity;
    pat.set(synthLane, targetPad, targetStep, 0);
    p->dragLane = LANE_VEL;
    fprintf(stderr, "Synth Drag Edits menu, per-step drag, and pattern round-trip passed\n");

    a.settings.autoLoad = false;
    a.openSlicer(argv[1]);
    assert(a.sl.open);
    {
      auto& pattern = p->S().pats[p->S().current];
      const int marks = a.sl.marks.n;
      Sample* audio = a.sl.s;
      pattern.vel[63][127] = 55;
      a.in.down[0] = a.in.pressed[0] = true;
      move(350, 798);
      a.in.down[0] = false; a.in.released[0] = true;
      move(350, 798);
      assert(pattern.vel[63][127] == 0 && pattern.vel[0][0] == 127);
      assert(a.sl.marks.n == marks && a.sl.s == audio);
      a.closeSlicer(false);
      a.openSlicer(argv[1]);
      assert(a.sl.open);
      fprintf(stderr, "Rebuild Pattern clears and regenerates without changing slices or audio passed\n");
    }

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
    a.settings.reverseScroll = true;
    wheel(-1);
    assert(fabs(sl.viewB - sl.viewA - 1 / 1.15) < 1e-6);
    start = sl.viewA;
    a.in.hwheel = -0.5f;
    wheel(0);
    assert(fabs(sl.viewA - start - 0.05 * (sl.viewB - sl.viewA)) < 1e-6);
    wheel(1);
    assert(fabs(sl.viewB - sl.viewA - 1) < 1e-6);
    a.settings.reverseScroll = false;
    a.in.waveWheelScale = 0;
    wheel(1);
    assert(fabs(sl.viewB - sl.viewA - 1) < 1e-6);
    assert(sl.a == 0 && sl.b == sl.s->frames);
    const int slicerTheme = a.settings.theme;
    for (int theme = 0; theme < THEME_COUNT; ++theme) {
      a.settings.theme = theme;
      SetTheme(theme);
      a.firstFrame = true;
      move(800, 170);
      // Check both the light stem and its dark edge after the waveform, grid,
      // and slice markers have rendered. Include the default opening range.
      const u32 core = StyleMap(StyleFixed(0xFFFFFFFF, 0xFFFFFFFF));
      const u32 outline = StyleMap(StyleFixed(0xFF121519, 0xFF121519));
      assert(ShownContrast(core, outline) >= 7.f);
      auto checkBrace = [&](int stem, int edge) {
        assert(a.cv.pixelAt(stem, 280) == core && a.cv.pixelAt(edge, 280) == outline);
      };
      checkBrace(320, 322);
      checkBrace(1384, 1383);
      sl.a = sl.s->frames / 4;
      sl.b = sl.s->frames * 3 / 4;
      a.firstFrame = true;
      move(800, 170);
      const int left = 320 + (int)lround(sl.a * 1065.0 / sl.s->frames);
      const int right = 319 + (int)lround(sl.b * 1065.0 / sl.s->frames);
      checkBrace(left, left - 1);
      checkBrace(right, right - 1);
      sl.a = 0;
      sl.b = sl.s->frames;
    }
    a.settings.theme = slicerTheme;
    SetTheme(slicerTheme);
    {
      const SlicerLayout saved = sl;
      sl.a = sl.s->frames / 4;
      sl.b = sl.s->frames * 3 / 4;
      sl.zeroCrossing = false;
      sl.viewA = 0; sl.viewB = 1;
      const int start = sl.a, end = sl.b;
      const int ax = 320 + (int)lround(sl.a * 1065.0 / sl.s->frames);
      const int bx = 320 + (int)lround(sl.b * 1065.0 / sl.s->frames);
      a.in.down[0] = a.in.pressed[0] = true;
      move(ax + 24, 140);  // START label, away from the handle
      assert(sl.a == start && sl.b == end);
      move(ax + 44, 140);
      assert(sl.a > start && sl.b == end);
      a.in.down[0] = false; a.in.released[0] = true;
      move(ax + 44, 140);
      const int movedStart = sl.a;
      a.in.down[0] = a.in.pressed[0] = true;
      move(bx - 24, 140);  // END label
      assert(sl.a == movedStart && sl.b == end);
      move(bx - 44, 140);
      assert(sl.b < end && sl.a == movedStart);
      a.in.down[0] = false; a.in.released[0] = true;
      move(bx - 44, 140);
      static_cast<SlicerLayout&>(sl) = saved;
    }
    a.firstFrame = true;
    fprintf(stderr, "Slicer region handles keep both contrast strokes in every skin\n");
    fprintf(stderr, "Slicer pan and zoom checks passed\n");
    sl.transient = false;
    auto roundBar = [&] {
      a.in.down[0] = a.in.pressed[0] = true;
      move(645, 85);
      a.in.down[0] = false;
      a.in.released[0] = true;
      move(645, 85);
    };
    const int divisions = sl.divisions;
    sl.bars = 1;
    sl.beats = 2.4;
    roundBar();
    assert(sl.bars == 2 && sl.beats == 0);
    const double regionSeconds = sl.s->frames / sl.s->rate;
    assert(fabs(sl.bpm - 480 / regionSeconds) < 1e-6);
    sl.beats = 1.6;
    roundBar();
    assert(sl.bars == 2 && sl.beats == 0);
    sl.bars = 0;
    sl.beats = .5;
    roundBar();
    assert(sl.bars == 1 && sl.beats == 0);
    assert(sl.a == 0 && sl.b == sl.s->frames && sl.divisions == divisions);
    fprintf(stderr, "Slicer Round Bar rounds in both directions and keeps the selected audio and divisions\n");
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
    click(809, 431); // Reslice button moved right with the pattern toolbar.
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
    const int markerCount = sl.marks.n;
    Sample* originalSliceAudio = sl.s;
    sliced.vel[63][127] = 55;
    click(350, 798); // Rebuild Pattern
    assert(sliced.vel[63][127] == 0 && sliced.vel[0][0] == 127);
    assert(sl.marks.n == markerCount && sl.s == originalSliceAudio);
    sl.smoothingMs = 7.5;
    a.slicerExtract(true, false);
    assert(p->E().pads[0].p.sliceFadeMs == 7.5f);
    const auto smoothed = p->save();
    assert(strstr(smoothed.c(), "slfade=7.5"));

    // Grid quantization keeps the trigger fixed when the slice boundary moves.
    const bool oldQuantize = a.settings.quantizeLoops;
    a.settings.quantizeLoops = true;
    sl.transient = false;
    sl.useLayers = false;
    sl.bars = 1; sl.beats = 0;
    sl.marks.clear();
    const int span = sl.b - sl.a;
    const int original = sl.a + span / 4;
    sl.marks.push({original, true});
    a.slicerExtract(false, true);
    assert(sliced.vel[1][4] && sliced.get(LANE_SHIFT, 1, 4) == 0);
    sl.marks[0].timingAnchor = original;
    sl.marks[0].pos = sl.a + span / 5;
    a.slicerExtract(false, true);
    assert(sliced.vel[1][4] && !sliced.vel[1][3] && sliced.get(LANE_SHIFT, 1, 4) == 0);
    a.settings.quantizeLoops = false;
    a.slicerExtract(false, true);
    assert(sliced.vel[1][3] && !sliced.vel[1][4]);
    // Extracted audio must retain the exact edited boundaries in either
    // quantize mode, even when Shift cannot represent the marker exactly.
    sl.marks[0].pos = sl.a + span / 5 + 13;
    for (bool quantized : {false, true}) {
      a.settings.quantizeLoops = quantized;
      a.slicerExtract(true, false);
      const double last = Max(1, sl.s->frames - 1);
      const auto& first = p->E().pads[0].layerP(0);
      const auto& second = p->E().pads[1].layerP(0);
      assert(fabs(first.start * last - sl.a) < 0.1);
      assert(fabs(first.end * last - sl.marks[0].pos) < 0.1);
      assert(fabs(second.start * last - sl.marks[0].pos) < 0.1);
      assert(fabs(second.end * last - Min((double)sl.b, last)) < 0.1);
    }
    a.settings.quantizeLoops = oldQuantize;

    // Slice playback is scoped to the source group and independent of grid timing.
    {
      Engine& engine = p->E();
      auto& first = engine.pads[0].layerP(0);
      auto& second = engine.pads[1].layerP(0);
      assert(first.sliceGroup > 0 && first.sliceGroup == second.sliceGroup);
      auto held = [&](int pad) {
        for (int i = 0; i < Engine::kVoices; ++i)
          if (engine.voices[i].active && engine.voices[i].pad == pad && engine.voices[i].eRelT < 0) return i;
        return -1;
      };
      engine.allNotesOff();
      first.sliceMode = second.sliceMode = 2;
      engine.triggerPad(0, 1, -1, nullptr, -1, 0);
      const int overlap = held(0);
      assert(overlap >= 0);
      engine.triggerPad(1, 1, -1, nullptr, -1, 0);
      assert(engine.voices[overlap].eRelT < 0);
      first.sliceMode = second.sliceMode = 1;
      engine.triggerPad(1, 1, -1, nullptr, -1, 0);
      assert(engine.voices[overlap].eRelT >= 0 && held(1) >= 0);
      const auto saved = p->save();
      assert(strstr(saved.c(), "slmode=1") && strstr(saved.c(), "slgroup="));
      engine.allNotesOff();
    }

    // Explicit pad selection follows the slice while preserving the waveform zoom.
    PadParams focus = p->E().pads[0].p;
    focus.start = 0.70f; focus.end = 0.74f;
    a.viewA = 0.10; a.viewB = 0.20; a.waveFollowPending = true;
    a.syncWavePad(sl.s, focus);
    assert(!a.waveFollowPending && a.waveSerial == sl.s->serial);
    assert(fabs((a.viewB - a.viewA) - 0.10) < 1e-6 && a.viewA < 0.70 && a.viewB > 0.74);
    const double heldView = a.viewA;
    a.syncWavePad(sl.s, focus);
    assert(a.viewA == heldView);  // no follow without an explicit click

    a.closeSlicer(false);
    assert(!sl.open && p->S().pats[0].vel[0][0] == 77);
    // Done in manual Reslice must update the existing audio boundaries without
    // rebuilding the pattern, resetting layer controls, or touching locks.
    {
      a.openSlicer(argv[1], true);
      const auto restore = sl.snapshot;
      const int frames = sl.s->frames;
      sl.a = 0; sl.b = frames;
      sl.marks.clear();
      sl.marks.push({frames / 4, true});
      sl.marks.push({frames / 2, true});
      sl.classify = sl.useLayers = false;
      a.slicerExtract(true, false);
      auto& eng = p->E();
      const float lockedStart = eng.pads[2].p.start;
      eng.pads[2].p.dlock = 1;
      eng.pads[1].p.tune = 3;
      const int moved = sl.marks[0].pos + Min(300, frames / 100);
      sl.marks[0].pos = moved;
      sl.marks[1].pos += Min(100, frames / 200);
      const int next = sl.marks[1].pos;
      const int velocity = p->S().pats[0].vel[0][0];
      sl.patDirty = true;
      move(600, 280);
      a.closeSlicer(true);
      assert(fabs(eng.pads[0].p.end * (frames - 1) - moved) < .1);
      assert(fabs(eng.pads[1].p.start * (frames - 1) - moved) < .1);
      assert(fabs(eng.pads[1].p.end * (frames - 1) - next) < .1);
      assert(eng.pads[1].p.tune == 3 && eng.pads[2].p.start == lockedStart);
      assert(p->S().pats[0].vel[0][0] == velocity);
      assert(p->load(restore.c()));
    }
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
    a.rightTab = 0;
    a.sl.open = false;
    p->S().current = 0;
    p->S().pats[0].melody = {};
    click(400, 144);
    assert(a.melodyView == 1);
    click(650, 292);
    assert(p->S().pats[0].melody.count == 1 && a.melodySelectionCount == 1);
    assert(key(@"d") && p->S().pats[0].melody.count == 2);
    a.undo();
    assert(p->S().pats[0].melody.count == 1);
    const auto beforeDrag = p->S().pats[0].melody.events[0];
    auto drag = [&](int x, int y, int toX, int toY) {
      a.in.down[0] = a.in.pressed[0] = true;
      move(x, y);
      move(toX, toY);
      a.in.down[0] = false;
      a.in.released[0] = true;
      move(toX, toY);
    };
    assert(!a.melodyDragEdit && a.melodyDragTarget == LANE_VEL);
    click(850, 142); // Drag Edit now sits on the dedicated lower pattern-control row.
    assert(a.melodyDragEdit);
    drag(650, 299, 650, 279);
    const auto& edit = p->S().pats[0].melody.events[0];
    assert(edit.velocity > beforeDrag.velocity && edit.pitch == beforeDrag.pitch && edit.start == beforeDrag.start);
    a.melodyDragTarget = LaneSynth(PS_CUTOFF);
    drag(650, 299, 650, 319);
    assert(edit.editValue(a.melodyDragTarget) < 0 && edit.pitch == beforeDrag.pitch && edit.length == beforeDrag.length);
    a.melodyDragTarget = LANE_VEL;
    click(850, 142);
    assert(!a.melodyDragEdit);
    drag(680, 299, 745, 299);
    const auto afterResize = p->S().pats[0].melody.events[0];
    assert(afterResize.start == beforeDrag.start && afterResize.length > beforeDrag.length);
    drag(640, 299, 705, 275);
    const auto afterMove = p->S().pats[0].melody.events[0];
    assert(afterMove.start > afterResize.start && afterMove.pitch > afterResize.pitch && afterMove.length == afterResize.length);
    auto arrow = [&](unichar character, NSEventModifierFlags modifiers) {
      NSString* chars = [NSString stringWithCharacters:&character length:1];
      auto event = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:modifiers
                                  timestamp:0 windowNumber:window.windowNumber context:nil characters:chars
                charactersIgnoringModifiers:chars isARepeat:NO keyCode:0];
      [v keyDown:event];
    };
    auto& transposed = p->S().pats[0].melody.events[0];
    arrow(NSUpArrowFunctionKey, 0);
    assert(transposed.pitch == afterMove.pitch + 1);
    arrow(NSDownArrowFunctionKey, NSEventModifierFlagShift);
    assert(transposed.pitch == afterMove.pitch - 11);
    a.in.shift = false;
    click(710, 160); // Semitone up
    assert(transposed.pitch == afterMove.pitch - 10);
    click(780, 160); // Octave down
    assert(transposed.pitch == afterMove.pitch - 22);
    a.ui.menu.resultOwner = HashId("melody.select"); a.ui.menu.result = 2;
    move(700, 200);
    assert(a.melodySelectionCount == 0);
    a.ui.menu.resultOwner = HashId("melody.select"); a.ui.menu.result = 0;
    move(700, 200);
    assert(a.melodySelectionCount == 1);
    click(458, 143);
    assert(a.melodyView == 2);
    click(650, 292);
    assert(p->S().pats[0].melody.count == 2 && p->S().pats[0].melody.events[1].tones == 3);
    const auto chordBeforePan = p->S().pats[0].melody.events[1];
    const int nav = a.gridBottom() - 30;
    click(1347, nav);
    assert(a.melodyZoom == 2 && a.melodyPage > 0);
    const int zoomedPage = a.melodyPage;
    drag(820, nav, 1000, nav);
    assert(a.melodyPage > zoomedPage);
    click(1369, nav);
    assert(a.melodyZoom == 1 && a.melodyPage == 0);
    click(348, nav);
    assert(a.melodyPitchZoom == 1);
    const int topPitch = a.melodyOctave;
    drag(1391, nav - 50, 1391, nav - 10);
    assert(a.melodyOctave < topPitch);
    a.in.ctrl = true;
    a.in.wheel = 1;
    move(820, 323);
    a.in.ctrl = false;
    assert(a.melodyZoom == 2);
    click(1369, nav);
    assert(a.melodyZoom == 1 && a.melodyPitchZoom == 0);
    const auto& chordAfterPan = p->S().pats[0].melody.events[1];
    assert(chordAfterPan.id == chordBeforePan.id && chordAfterPan.pitch == chordBeforePan.pitch &&
           chordAfterPan.start == chordBeforePan.start && chordAfterPan.length == chordBeforePan.length);
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.2]];
    move(900, 395);
    [v displayIfNeeded];
    auto chordPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:chordPreview];
    [[chordPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/chord-editor.png" atomically:YES];
    {
      auto& lane = p->S().pats[p->S().current].melody;
      const Melody original = lane;
      click(560, 180);
      assert(a.melodyVoicingPanel);
      const Rect voice = a.voicingRect();
      click(voice.x + 180, voice.y + 137);
      assert(lane.chordKeyVoicing.lead != original.chordKeyVoicing.lead);
      click(voice.r() - 15, voice.y + 10);
      assert(!a.melodyVoicingPanel);
      a.genOpen = true;
      move(800, 170);
      const Rect ideas = a.genRect();
      SetTheme(THEME_STUDIO); move(800, 170);
      assert(Col.studio && Col.hertz);
      [v displayIfNeeded];
      auto studioIdeas = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
      [v cacheDisplayInRect:v.bounds toBitmapImageRep:studioIdeas];
      [[studioIdeas representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
        writeToFile:@"build/mac/studio-ideas.png" atomically:YES];
      SetTheme(a.settings.theme); move(800, 170);
      assert(lane.chordIdeas.initialized);
      click(ideas.x + 180, ideas.y + 435); // Roll sequence
      assert(lane.chordIdeas.count > 0);
      const int movement = lane.chordIdeas.movement;
      // Hold over the floating panel long enough to exercise lost-release recovery.
      a.in.down[0] = a.in.pressed[0] = true;
      move(ideas.x + 85, ideas.y + 337);
      [NSThread sleepForTimeInterval:.30];
      e->idle();
      move(ideas.x + 85, ideas.y + 300);
      a.in.down[0] = false; a.in.released[0] = true;
      move(ideas.x + 85, ideas.y + 300);
      assert(lane.chordIdeas.movement != movement);
      click(ideas.x + 35, ideas.y + 100);
      click(ideas.x + 23 + (ideas.w - 46) / lane.chordIdeas.count - 14, ideas.y + 95); // Lock first block
      assert(lane.chordIdeas.blocks[0].locked);
      const int lockedPitch = lane.chordIdeas.blocks[0].pitch;
      click(ideas.x + 130, ideas.y + 173); // Insert rest after first
      assert(a.chordIdeaSelected == 1 && lane.chordIdeas.blocks[1].rest);
      drag(ideas.x + 35, ideas.y + 100, ideas.r() - 21, ideas.y + 100);
      const int lastBlock = lane.chordIdeas.count - 1;
      assert(lane.chordIdeas.blocks[lastBlock].locked && lane.chordIdeas.blocks[lastBlock].pitch == lockedPitch);
      click(ideas.x + 300, ideas.y + 435); // Re-roll unlocked
      assert(lane.chordIdeas.blocks[lastBlock].locked && lane.chordIdeas.blocks[lastBlock].pitch == lockedPitch);
      click(ideas.r() - 55, ideas.y + 435);
      assert(lane.count > 0);
      p->S().editorView = 1; move(800, 170);
      const Rect melodyIdeas = a.genRect();
      drag(melodyIdeas.x + 190, melodyIdeas.y + 206, melodyIdeas.x + 190, melodyIdeas.y + 169);
      lane.generation.lengthLonger = lane.generation.lengthShorter = 0;
      move(melodyIdeas.x + 430, melodyIdeas.y + 210);
      a.in.wheel = 1; move(melodyIdeas.x + 430, melodyIdeas.y + 210);
      assert(lane.generation.lengthLonger == 60 && lane.generation.lengthShorter == 0);
      a.in.wheel = 2; move(melodyIdeas.x + 550, melodyIdeas.y + 210);
      assert(lane.generation.lengthLonger == 60 && lane.generation.lengthShorter == 120);
      drag(melodyIdeas.x + 430, melodyIdeas.y + 210, melodyIdeas.x + 430, melodyIdeas.y + 180);
      assert(lane.generation.lengthLonger > 60 && lane.generation.lengthLonger < 3840);
      click(melodyIdeas.r() - 190, melodyIdeas.y + 355);
      assert(lane.generationSaved && lane.generation.detailed);
      assert(lane.generation.densityVariation > 0);
      const Str state = p->saveEngineText(p->cur, false);
      assert(strstr(state.c(), "mgenx ") && strstr(state.c(), "mci ") && strstr(state.c(), "mcb "));
      {
        const int from = p->cur, to = (from + 1) % Plugin::kEngines;
        auto& dstSeq = p->seqs[to];
        auto& dst = dstSeq.pats[dstSeq.current].melody;
        const Melody oldDst = dst;
        const int oldView = dstSeq.editorView;
        lane = {};
        MelodyEvent chord = {};
        chord.start = 0; chord.length = 960; chord.pitch = 60;
        chord.velocity = 100; chord.probability = 100; chord.gate = 100;
        chord.tones = 3; chord.intervals[0] = 0; chord.intervals[1] = 4; chord.intervals[2] = 7;
        assert(lane.add(chord));
        p->S().editorView = 2;
        a.genOpen = true; a.melodyUtility = 2; a.bassTarget = to; a.bassPad = 0;
        move(800, 170);
        const Rect bass = a.genRect();
        click(bass.r() - 90, bass.y + 290);
        assert(p->cur == to && dst.count == oldDst.count + 1);
        assert(dst.events[dst.count - 1].pitch == 48 && !dst.events[dst.count - 1].tones);
        dst = oldDst; dstSeq.editorView = oldView; p->selectEngine(from);
      }
      a.genOpen = false; p->S().editorView = 2; lane = original;
      a.melodyVoicing = lane.chordKeyVoicing; a.melodySelectionCount = 0;
      p->publishMelodies(); move(800, 170);
      a.melodyFocus = true;
      fprintf(stderr, "Voicing popover, mode-specific Ideas, chord locking and saved generation settings passed\n");
    }
    fprintf(stderr, "Melodic editor modes, note/chord creation, shortcut and Undo passed\n");
    auto& mixedPattern = p->S().pats[0];
    const int originalLength = mixedPattern.length;
    const int tickOffset = (int)lround(originalLength * StepBeats(mixedPattern.res) * kMelodyPPQ);
    mixedPattern.vel[3][2] = 86;
    mixedPattern.dur[3][2] = 24;
    mixedPattern.set(LaneSynth(PS_CUTOFF), 3, 2, 33);
    a.stepSel[3][2] = 1;
    a.undoCheck();
    click(438, 103);
    assert(mixedPattern.length == originalLength * 2 && mixedPattern.melody.count == 4);
    assert(mixedPattern.vel[3][originalLength + 2] == 86 && mixedPattern.dur[3][originalLength + 2] == 24);
    assert(mixedPattern.get(LaneSynth(PS_CUTOFF), 3, originalLength + 2) == 33);
    for (int i = 0; i < 2; ++i) {
      const auto& original = mixedPattern.melody.events[i];
      const auto& copy = mixedPattern.melody.events[i + 2];
      assert(copy.id != original.id && copy.start == original.start + tickOffset);
      assert(copy.length == original.length && copy.pitch == original.pitch && copy.tones == original.tones);
    }
    a.undo();
    assert(mixedPattern.length == originalLength && mixedPattern.melody.count == 2);
    mixedPattern.locked = true;
    click(438, 103);
    assert(mixedPattern.length == originalLength);
    mixedPattern.locked = false;
    mixedPattern.length = Pattern::kMaxSteps / 2 + 1;
    click(438, 103);
    assert(mixedPattern.length == Pattern::kMaxSteps / 2 + 1 && mixedPattern.melody.count == 2);
    mixedPattern.length = originalLength;
    a.clearSel();
    fprintf(stderr, "Pattern X2 repeats the drum steps, graphs, notes and chords in one Undo step\n");

    auto patternMenu = [&](int slot, const char* action) {
      a.keyMenu(slot, 700, 125);
      int item = -1;
      for (int i = 0; i < a.ui.menu.items.n; ++i)
        if (a.ui.menu.items[i] == action) item = i;
      assert(item >= 0);
      a.ui.menu.resultOwner = a.ui.menu.owner;
      a.ui.menu.result = item;
      a.ui.menu.open = false;
      a.keyMenuResult();
    };
    const int sourceEngine = p->cur, clipEngine = (sourceEngine + 1) % Plugin::kEngines;
    move(700, 298);
    assert(key(@"a") && key(@"c"));
    patternMenu(0, "Copy");
    p->selectEngine(clipEngine);
    p->S().current = 0;
    auto& clipPattern = p->S().pats[0];
    p->S().editorView = 0;
    a.setPatternPasteTick(0);
    click(700, 160);
    const int pasteAt = a.patternPasteTick();
    assert(pasteAt > 0);
    move(650, 330);
    assert(a.hoverPad >= 0 && key(@"v"));
    assert(clipPattern.melody.count == 1 && clipPattern.melody.events[0].tones == 3 && p->S().editorView == 2);
    assert(clipPattern.melody.events[0].start == pasteAt);
    clipPattern.clear();
    p->S().editorView = 1;
    move(650, 292);
    assert(key(@"v"));
    assert(clipPattern.melody.count == 1 && clipPattern.melody.events[0].tones == 3 && p->S().editorView == 2);
    clipPattern.clear();
    a.setPatternPasteTick(0);
    p->S().editorView = 0;
    patternMenu(0, "Paste");
    assert(clipPattern.melody.count == 2 && p->S().editorView == 2);
    clipPattern.clear();
    p->S().editorView = 0;
    p->selectEngine(sourceEngine);
    fprintf(stderr, "Chord clipboard switches Step and Melody destinations to Chord on paste\n");
    checkMelody(*p, argv[1]);
    checkPercussionEngine(argv[1]);
    const int melodicEngineIndex = p->cur;
    const int otherEngine = (p->cur + 1) % Plugin::kEngines;
    p->S().current = 2;
    p->S().pats[2].vel[32][0] = 100;
    p->selPad = 32;
    a.selLayer[32] = 2;
    assert(p->loadPadFile(32, argv[1], 0));
    auto* originalSample = p->E().pads[32].sample;
    auto& originalSynth = p->E().pads[32].percussion;
    originalSynth.setSourceEnabled(true, true);
    originalSynth.set(PS_CUTOFF, 1431);
    originalSynth.setRoute(PS_SRC_FAST, PS_CUTOFF, .2f);
    const auto originalPatch = originalSynth;

    p->E().pads[31].p.dlock = 1;
    p->seqs[otherEngine].pats[0].vel[32][0] = 94;
    p->song.clips.push({melodicEngineIndex, 2, 0, 4});
    p->song.clips.push({otherEngine, 0, 0, 4});
    auto& engineEffects = p->mix.ech[melodicEngineIndex].fx;
    FxSetType(engineEffects.s[0], FX_LOFI, p->sr, p->E().fxGy, AtomicLoad(&p->E().epoch));
    engineEffects.s[0].mix = .35f;
    p->mix.ech[melodicEngineIndex].out = 2;
    p->S().tmNum = 3;
    a.entries.clear();
    {
      DirEntry file;
      file.path = argv[1];
      ReadEntryDates(file);
      assert(file.datesRead && file.modified > 0 && file.created > 0);
      for (int i = 0; i < 3; ++i) {
        auto& entry = a.entries.add();
        entry.name = Str::fmt("Date test %d", i);
        entry.datesRead = true;
        entry.modified = i ? i : 0;
        entry.created = 4 - i;
        entry.dir = i == 0;
      }
      auto& unknown = a.entries.add();
      unknown.name = "No timestamp";
      unknown.datesRead = true;
      a.settings.sortDesc = true;
      a.settings.sortBy = SORT_MODIFIED;
      a.applySort();
      assert(a.entries[0].dir && a.entries[1].modified == 2 && a.entries[3].modified == 0);
      a.settings.sortBy = SORT_CREATED;
      a.applySort();
      assert(a.entries[0].dir && a.entries[1].created == 3 && a.entries[3].created == 0);
      a.settings.sortDesc = false;
      a.applySort();
      assert(a.entries[0].dir && a.entries[1].created == 2 && a.entries[3].created == 0);
      a.settings.sortBy = SORT_NAME;
      a.entries.clear();
    }
    auto& browserSample = a.entries.add();
    browserSample.path = argv[1];
    browserSample.name = "test.wav";
    ++a.entriesGen;
    a.sel = -1;
    a.scroll = a.scrollT = 0;
    a.leftTab = 0;
    a.settings.autoLoad = a.settings.sliceMode = true;
    click(105, 99);
    assert(a.settings.melodicBrowse);
    click(155, 210);
    assert(a.sel == 0 && !a.sl.open && !p->E().pads[32].layerSample(2));
    a.in.dbl = true;
    click(155, 210);
    click(51, 99);
    a.settings.autoLoad = a.settings.sliceMode = false;
    auto& imported = p->S().pats[2].melody;
    auto& importedPad = p->E().pads[32];
    assert(imported.source == 32 && imported.root == 70 && imported.key == 10 && p->bank == 2);
    assert(imported.scale == 0 && a.curLayer() == 2 && p->S().keyboardPitch == 71);
    assert(p->S().editorView == 1 && p->S().current == 2);
    assert(p->S().pats[2].vel[32][0] == 100 && p->seqs[otherEngine].pats[0].vel[32][0] == 94);
    assert(p->song.clips.n == 2 && engineEffects.s[0].type == FX_LOFI);
    assert(importedPad.layerP(2).mode == MODE_GATE && importedPad.layerCount() == 2 && importedPad.sample == originalSample);
    assert(importedPad.percussion.equals(originalPatch));
    assert(!p->E().pads[31].layerSample(2) && p->E().pads[33].layerP(2).tune == 1);
    assert(p->E().pads[33].layerSample(2) == importedPad.layerSample(2));
    a.undo();
    assert(p->S().keyboardPitch == 0);
    assert(p->S().current == 2 && p->S().pats[2].vel[32][0] == 100 && importedPad.sample == originalSample);
    assert(!importedPad.layerSample(2) && p->song.clips.n == 2 && p->seqs[otherEngine].editorView == 0);
    assert(engineEffects.s[0].type == FX_LOFI && fabsf(engineEffects.s[0].mix - .35f) < .001f);
    assert(p->S().tmNum == 3 && p->mix.ech[melodicEngineIndex].out == 2);
    a.redo();
    assert(p->S().editorView == 1 && importedPad.layerSample(2) && engineEffects.s[0].type == FX_LOFI);
    assert(importedPad.sample == originalSample);
    {
      auto& engine = p->E();
      const int channel = p->cur;
      const int pattern = p->S().current;
      float audio[2][256] = {};
      float* out[64] = {audio[0], audio[1]};
      auto countKeys = [&](int note) {
        int count = 0;
        for (const auto& voice : engine.voices)
          if (voice.active && voice.eRelT < 0 && voice.key == Engine::kKeyboardKey + note) {
            assert(voice.pad == 32);
            if (!voice.synthesized) assert(voice.hitSemis == note - imported.root);
            ++count;
          }
        return count;
      };
      p->midiIn(0, 0x90 | channel, 24, 100);
      p->midiIn(0, 0x90 | channel, 67, 100);
      p->processBlock(nullptr, out, 256);
      assert(countKeys(24) && countKeys(67) && p->S().current == pattern);
      p->midiIn(0, 0x80 | channel, 24, 0);
      p->processBlock(nullptr, out, 256);
      // The imported layer and its synth gate independently. The older layer
      // may still be playing a one-shot, so inspect its imported counterpart.
      for (const auto& voice : engine.voices)
        if (voice.active && voice.key == Engine::kKeyboardKey + 24 && voice.layer == 2) assert(voice.eRelT >= 0);
      assert(countKeys(67));
      p->midiIn(0, 0x80 | channel, 67, 0);
      p->processBlock(nullptr, out, 256);
      assert(!p->S().keyboardArp.enabled);
      click(1310, 162);
      assert(a.melodyArpPanel && !p->S().keyboardArp.enabled);
      click(1205, 162);
      assert(p->S().keyboardArp.enabled);
      p->setKeyboardArp(channel, {{ARP_UP, 6, 1, 100}, true});
      p->midiIn(0, 0x90 | channel, 60, 100);
      p->midiIn(0, 0x90 | channel, 64, 100);
      p->processBlock(nullptr, out, 256);
      assert(countKeys(60) && !countKeys(64));
      for (int i = 0; i < 12 && !countKeys(64); ++i) p->processBlock(nullptr, out, 256);
      assert(countKeys(64));
      p->midiIn(0, 0x80 | channel, 60, 0);
      p->midiIn(0, 0x80 | channel, 64, 0);
      p->processBlock(nullptr, out, 256);
      assert(p->keyboardArpRun[channel].next < 0);
      {
        auto advanced = p->S().keyboardArp;
        advanced.shape.swing = 100;
        advanced.shape.length = 4;
        advanced.shape.steps[0] = 5;  // accent, two ratchets
        advanced.shape.velocityVariation = 15;
        advanced.shape.envelope = ARP_ENV_SHORT;
        p->setKeyboardArp(channel, advanced);
        assert(strstr(p->saveEngineText(channel, false).c(), "marps 1 100 4 1 15 20 5"));
        p->midiIn(0, 0x90 | channel, 60, 100);
        p->processBlock(nullptr, out, 256);
        const auto& run = p->keyboardArpRun[channel];
        assert(run.step == 0 && run.subdivision == 1 && run.divisions == 2);
        p->midiIn(0, 0x80 | channel, 60, 0);
        p->processBlock(nullptr, out, 256);
      }
      const auto engineState = p->saveEngineText(channel, false);
      assert(strstr(engineState.c(), "mkeys 71") && strstr(engineState.c(), "marp 1 6 1 100"));
      click(1205, 162);
      assert(!p->S().keyboardArp.enabled && p->S().keyboardArp.settings.rate == 6);
      assert(strstr(p->saveEngineText(channel, false).c(), "marp 0 6 1 100 1"));
      click(1310, 162);
      assert(!p->S().keyboardArp.enabled && !a.melodyArpPanel);
      p->setKeyboardArp(channel, {});
      click(458, 144);
      assert(p->S().editorView == 2);
      a.ui.menu.resultOwner = HashId("chord.mode");
      a.ui.menu.result = 1;
      move(650, 200);
      a.ui.menu.resultOwner = HashId("melody.key");
      a.ui.menu.result = 0;
      move(650, 200);
      a.ui.menu.resultOwner = HashId("melody.scale");
      a.ui.menu.result = 0;
      move(650, 200);
      assert(imported.key == 0 && imported.scale == 1);

      assert(imported.chordKeys && imported.chordKeyVoicing.scaleDegrees);
      p->publishMelodies();
      p->midiIn(0, 0x90 | channel, 62, 100);
      p->processBlock(nullptr, out, 256);
      bool chordPitches[128] = {};
      for (const auto& voice : engine.voices) {
        if (voice.active && !voice.synthesized && voice.layer == 2 && voice.eRelT < 0 &&
            voice.key == Engine::kKeyboardKey + 62)
          chordPitches[(int)voice.hitSemis + imported.root] = true;
      }
      assert(chordPitches[62] && chordPitches[65] && chordPitches[69] && !chordPitches[66]);
      p->midiIn(0, 0x80 | channel, 62, 0);
      p->processBlock(nullptr, out, 256);
      for (const auto& voice : engine.voices)
        if (voice.active && voice.layer == 2 && voice.key == Engine::kKeyboardKey + 62) assert(voice.eRelT >= 0);
      p->setKeyboardArp(channel, {{ARP_UP, 6, 1, 100}, true});
      p->midiIn(0, 0x90 | channel, 62, 100);
      p->processBlock(nullptr, out, 256);
      assert(countKeys(62) && !countKeys(65));
      for (int i = 0; i < 12 && !countKeys(65); ++i) p->processBlock(nullptr, out, 256);
      assert(countKeys(65));
      p->midiIn(0, 0x80 | channel, 62, 0);
      p->processBlock(nullptr, out, 256);
      p->setKeyboardArp(channel, {});
      imported.chordKeys = false;
      imported.chordKeyVoicing = {};
      imported.key = 10;
      imported.scale = 0;
      click(423, 144);
      assert(p->S().editorView == 1);
      p->publishMelodies();
      fprintf(stderr, "Browser import, polyphonic MIDI input and live arpeggiation passed\n");
    }

    {
      auto& q = p->S();
      const int channel = p->cur, previous = q.current;
      q.current = Sequencer::kPatterns - 1;
      auto& pat = q.pats[q.current];
      pat.clear();
      float audio[2][256] = {};
      float* out[64] = {audio[0], audio[1]};
      const bool quant = p->recQuant;
      const int preRoll = p->prefs.preRoll;
      p->recQuant = true;
      p->prefs.preRoll = 0;
      p->recOn = p->internalPlay = true;
      q.editorView = 0;
      p->setKeyboardPitch(channel, 0);
      p->midiIn(0, 0x90 | channel, p->E().pads[0].p.note, 83);
      p->processBlock(nullptr, out, 256);
      assert(pat.vel[0][0] == 83 && pat.melody.count == 0);
      p->midiIn(0, 0x80 | channel, p->E().pads[0].p.note, 0);
      q.editorView = 1;
      p->setKeyboardPitch(channel, imported.root + 1);
      p->recQuant = false;
      p->setKeyboardArp(channel, {{ARP_DOWN, 6, 1, 100}, true});
      p->midiIn(0, 0x90 | channel, 62, 92);
      p->midiIn(0, 0x90 | channel, 65, 81);
      p->processBlock(nullptr, out, 256);
      p->midiIn(0, 0x80 | channel, 62, 0);
      p->midiIn(128, 0x80 | channel, 65, 0);
      p->processBlock(nullptr, out, 256);
      assert(p->drainPitchedTakes() && pat.melody.count == 2);
      assert(pat.melody.events[0].pitch == 62 && pat.melody.events[0].velocity == 92);
      assert(pat.melody.events[0].start >= 0 && pat.melody.events[0].length < pat.melody.events[1].length);
      pat.clear();
      q.editorView = 2;
      p->recQuant = true;
      auto& lane = pat.melody;
      lane.source = 32; lane.root = imported.root; lane.key = 0; lane.scale = 1;
      lane.chordKeys = true;
      lane.chordKeyVoicing.quality = kMelodyChordCount - 2;
      lane.chordKeyVoicing.scaleDegrees = true;
      p->publishMelodies();
      p->midiIn(0, 0x90 | channel, 62, 77);
      p->processBlock(nullptr, out, 256);
      p->midiIn(0, 0x80 | channel, 62, 0);
      p->processBlock(nullptr, out, 256);
      assert(p->drainPitchedTakes() && lane.count == 1);
      const auto chord = lane.events[0];
      assert(chord.tones == 3 && chord.pitch == 62 && chord.intervals[1] == 3 && chord.velocity == 77);
      assert(ForkMelodyChords(lane, 3840) && lane.count == 4 && lane.events[0].hasExpandedNotes);
      for (int i = 1; i < 4; ++i) assert(lane.events[i].expandedNote && lane.events[i].velocity == chord.velocity);
      assert(!ForkMelodyChords(lane, 3840) && lane.count == 4);
      assert(lane.events[0].id == chord.id && lane.events[0].tones == 3);
      assert(strstr(p->saveEngineText(channel, false).c(), "forked=1"));
      p->recOn = p->internalPlay = false;
      p->processBlock(nullptr, out, 256);
      p->internalPlay = true;
      p->midiIn(0, 0x90 | channel, 48, 96);
      p->processBlock(nullptr, out, 256);
      auto& sharedArp = p->keyboardArpRun[channel];
      assert(sharedArp.held[48] == 96 && sharedArp.pattern[62].hit.melodicPitch == 62 && sharedArp.step == 1);
      p->midiIn(0, 0x80 | channel, 48, 0);
      p->processBlock(nullptr, out, 256);
      p->internalPlay = false;
      p->processBlock(nullptr, out, 256);
      p->recQuant = quant;
      p->prefs.preRoll = preRoll;
      p->setKeyboardArp(channel, {});
      p->E().allNotesOff();
      pat.clear();
      q.current = previous;
      q.editorView = 1;
      p->publishMelodies();
      fprintf(stderr, "Live pad, polyphonic melody and chord recording passed, including unduplicated chord expansion\n");
    }

    const Str layerWave = Str::fmt("%s-layer.wav", argv[1]);
    float tone[9600];
    for (int i = 0; i < 9600; ++i) tone[i] = .5f * sinf(2 * kPi * 440 * i / 48000);
    assert(WriteWav24(layerWave.c(), tone, nullptr, 9600, 48000));
    assert(imported.add(pitched(0, 480, 70)) && imported.add(pitched(0, 480, 74)));
    imported.events[1].setEditValue(LaneSynth(PS_CUTOFF), 40);
    for (int layer : {0, 2}) {
      const int otherLayer = 2 - layer;
      auto* preserved = importedPad.layerSample(otherLayer);
      assert(a.importMelodicInstrument(layerWave.c(), layer));
      assert(imported.root == 70 && imported.count == 2 && importedPad.layerSample(otherLayer) == preserved);
      assert(importedPad.layerP(layer).tune == 1 && importedPad.layerP(layer).mode == MODE_GATE);
      assert(importedPad.percussion.equals(originalPatch));
    }
    auto& melodicSeq = p->S();
    melodicSeq.held = melodicSeq.power = melodicSeq.active = true;
    melodicSeq.origin = 0;
    SeqHit layeredHits[2] = {};
    assert(melodicSeq.collectMelody(imported, 0, 64, 24000, 0, layeredHits, 2) == 2);
    auto& layeredEngine = p->E();
    importedPad.p.layerMode = LAYERS_RANDOM;
    layeredEngine.releaseMelody();
    for (const auto& hit : layeredHits) layeredEngine.triggerMelody(hit, 0, 24000);
    int voicesPerNote[2] = {};
    for (int i = 0; i < Engine::kVoices; ++i) {
      const auto& voice = layeredEngine.voices[i];
      if (!voice.active || !voice.melodic || voice.eRelT >= 0) continue;
      const float interval = voice.hitSemis - (voice.synthesized ? 10 : 0);
      assert(interval == 0 || interval == 4);
      const int note = interval == 0 ? 0 : 1;
      const int source = voice.synthesized ? 2 : voice.layer == 0 ? 0 : 1;
      assert(voice.synthesized || voice.layer == 0 || voice.layer == 2);
      assert(!(voicesPerNote[note] & (1 << source)));
      voicesPerNote[note] |= 1 << source;
      if (voice.synthesized) {
        assert(layeredEngine.percussionVoices[i].note == 70 + 4 * note);
        assert(layeredEngine.percussionVoices[i].stepOffsets[PS_CUTOFF] == 40 * note);
      }
    }
    assert(voicesPerNote[0] == 7 && voicesPerNote[1] == 7);
    layeredEngine.releaseMelody();
    melodicSeq.held = false;
    importedPad.p.layerMode = LAYERS_ALL;
    p->selectEngine(otherEngine);
    move(800, 170);
    assert(a.melodyView == 0 && p->S().pats[0].vel[32][0] == 94);
    assert(p->bank == 0 && p->selPad == 0);
    p->bank = 1;
    p->selPad = 23;
    p->selectEngine(melodicEngineIndex);
    move(800, 170);
    assert(a.melodyView == 1 && p->bank == 2 && p->selPad == 32);
    p->selectEngine(otherEngine);
    assert(p->bank == 1 && p->selPad == 23);
    p->selectEngine(melodicEngineIndex);
    assert(p->bank == 2 && p->selPad == 32);
    move(800, 170);
    imported.scale = 1;
    imported.fold = 0;
    a.ui.menu.resultOwner = HashId("melody.scaleQuantize"); a.ui.menu.result = 1;
    move(700, 200);
    assert(!imported.fold);

    {
      const Melody saved = imported;
      const bool visible = a.melodyGraphVisible, paint = a.melodyGraphPaint;
      const int target = a.melodyDragTarget;
      imported = {}; imported.source = 32; imported.root = 60; imported.scale = 1;
      imported.add(pitched(0, 240, 60));
      imported.add(pitched(960, 240, 62));
      imported.add(pitched(1920, 240, 64));
      imported.events[1].locked = 1;
      p->S().editorView = 1;
      a.melodyGraphVisible = true; a.melodyGraphPaint = false; a.melodyDragTarget = LANE_VEL;
      move(800, 170);
      const int headerY = 348 + a.H - App::BH;
      click(510, headerY + 9);
      assert(a.melodyGraphPaint);
      drag(361, headerY + 24, 875, headerY + 72);
      assert(imported.events[0].velocity > 110 && imported.events[2].velocity < 20);
      assert(imported.events[1].velocity == 100);
      click(510, headerY + 9);
      assert(!a.melodyGraphPaint);
      imported = saved;
      a.melodyGraphVisible = visible; a.melodyGraphPaint = paint; a.melodyDragTarget = target;
      a.melodySelectionCount = 0;
      p->publishMelodies();
    }

    {
      const int current = p->cur, other = otherEngine;
      const int oldView = p->seqs[other].editorView;
      const bool oldBrowse = a.settings.melodicBrowse;
      bool visited[Plugin::kEngines], modes[Plugin::kEngines];
      memcpy(visited, a.engineVisited, sizeof visited);
      memcpy(modes, a.engineMelodicBrowse, sizeof modes);
      a.engineVisited[other] = false;
      p->seqs[other].editorView = 2;
      p->selectEngine(other); move(800, 170);
      assert(p->S().editorView == 0 && !a.settings.melodicBrowse && p->bank == 1 && p->selPad == 23);
      p->S().editorView = 2; a.settings.melodicBrowse = true;
      p->selectEngine(current); move(800, 170);
      p->selectEngine(other); move(800, 170);
      assert(p->S().editorView == 2 && a.settings.melodicBrowse);
      p->seqs[other].editorView = oldView;
      p->selectEngine(current); move(800, 170);
      memcpy(a.engineVisited, visited, sizeof visited);
      memcpy(a.engineMelodicBrowse, modes, sizeof modes);
      a.settings.melodicBrowse = oldBrowse;
    }

    a.settings.hidePtr = true;
    a.modSel = MS_MACRO1;
    const auto target = a.layerT(importedPad.p, MD_TUNE);
    a.in.setMouse(620, 250);
    a.in.down[0] = a.in.pressed[0] = true;
    a.ui.begin(&a.cv, &a.in);
    const auto id = HashId("check.melody.mod.cursor");
    assert(a.tDrag(id, Rect(610, 240, 20, 20), target));
    assert(a.modulationDragId != 0 && a.ui.relId == 0);
    a.in.pressed[0] = false;
    a.in.setMouse(620, 240);
    assert(a.tDrag(id, Rect(610, 240, 20, 20), target));
    assert(a.tDepth(target, MS_MACRO1, false) && *a.tDepth(target, MS_MACRO1, false) > 0);
    move(620, 240);
    assert(a.cursor == CURSOR_MODDEPTH);
    auto bitmap = [NSBitmapImageRep imageRepWithData:e->cursor().image.TIFFRepresentation];
    bool visible = false;
    for (int y = 0; y < bitmap.pixelsHigh; ++y)
      for (int x = 0; x < bitmap.pixelsWide; ++x) visible |= [bitmap colorAtX:x y:y].alphaComponent > .5;
    assert(visible);
    a.in.down[0] = false;
    a.in.released[0] = true;
    move(620, 240);
    assert(a.modulationDragId == 0 && a.cursor != CURSOR_NONE);
    fprintf(stderr, "Browser melodic import, layered polyphonic playback, per-engine view, Undo/Redo and modulation cursor passed\n");

    const auto toolsMenu = HashId("check.tools");
    auto resetFromTools = [&] {
      a.openThemeMenu(toolsMenu, 15, 15);
      a.ui.menu.resultOwner = toolsMenu;
      a.ui.menu.result = 2;
      a.ui.menu.open = false;
      a.toolsMenuResult(toolsMenu);
      assert(a.ui.menu.owner == HashId("tools.resetask"));
      a.ui.menu.resultOwner = a.ui.menu.owner;
      a.ui.menu.result = 0;
      a.ui.menu.open = false;
      a.toolsMenuResult(toolsMenu);
    };
    assert(importedPad.lname[2][0] && importedPad.layerSample(2));
    snprintf(importedPad.lname[0], sizeof importedPad.lname[0], "Melodic layer");
    MelodyEvent event = {};
    event.pitch = 70;
    event.length = 24;
    event.velocity = 100;
    event.probability = event.gate = 100;
    assert(imported.add(event));
    event.tones = 3;
    assert(p->seqs[otherEngine].pats[7].melody.add(event));
    p->seqs[otherEngine].editorView = 2;
    p->publishMelodies();
    p->receiveMelodies();
    assert(p->hasMelodyAudio);
    a.melodyGenerator = a.melodyFocus = true;
    a.melodyClipboardCount = 1;
    a.melodyZoom = 4;
    a.melodyCustomIntervals.setText("0,5,9");

    a.settings.defaultPreset = "";
    resetFromTools();
    p->receiveMelodies();
    assert(!p->hasMelodyAudio && !a.melodyView && !a.melodyFocus && !a.melodyGenerator);
    assert(a.melodyZoom == 1 && !a.melodyClipboardCount && a.melodyCustomIntervals.text.empty());
    assert(!importedPad.sample && !importedPad.layerSample(2) && !importedPad.lname[0][0] && !importedPad.lname[2][0]);
    for (int engine = 0; engine < Plugin::kEngines; ++engine) {
      assert(!p->seqs[engine].editorView && !p->engName[engine][0]);
      for (int pat = 0; pat < Sequencer::kPatterns; ++pat) {
        const auto& lane = p->seqs[engine].pats[pat].melody;
        assert(!lane.count && !lane.root && !lane.scale && !lane.fold && !lane.generationSaved);
      }
    }

    const Str defaultPath = Str::fmt("%s.reset.heistpreset", argv[1]);
    FILE* defaultFile = fopen(defaultPath.c(), "w");
    assert(defaultFile);
    fputs("HEIST 2\nmview 1\npadname 32 Default melodic pad\n", defaultFile);
    assert(fclose(defaultFile) == 0);
    a.settings.defaultPreset = defaultPath;
    resetFromTools();
    assert(a.melodyView == 1 && p->S().editorView == 1);
    assert(!strcmp(p->E().pads[32].name, "Default melodic pad"));
    a.settings.defaultPreset = "";
    fprintf(stderr, "Reset Heist clears melodic patterns, pad labels and editor state and reloads a saved default\n");

    a.waveGrow = 0;
    a.editorFull = a.pageFull = a.padOptions = false;
    a.padAction(32, 46);
    move(800, 170);
    assert(a.soundTab == App::SOUND_SYNTH && a.panel == App::PANEL_NONE && p->selPad == 32);
    const int editorTop = a.H - 851 + 447, editorLeft = 465;
    auto& synthPad = p->E().pads[32];
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SAMPLE);
    click(editorLeft + 332, editorTop + 12);
    assert(a.soundTab == App::SOUND_SYNTH && AtomicLoad(&synthPad.percussion.mode) == PS_HYBRID);
    click(editorLeft + 212, editorTop + 12);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SYNTH);
    click(editorLeft + 332, editorTop + 12);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SILENT);
    auto silentState = p->save();
    assert(strstr(silentState.c(), "psyn 32 2 3") && p->load(silentState.c(), LOAD_PRESET));
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SILENT);
    click(editorLeft + 145, editorTop + 12);
    assert(a.soundTab == App::SOUND_SAMPLES && AtomicLoad(&synthPad.percussion.mode) == PS_SILENT);
    [v displayIfNeeded];
    auto samplePreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:samplePreview];
    [[samplePreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/sample-editor.png" atomically:YES];

    {
      auto& seq = p->S();
      auto& lane = seq.pats[seq.current].melody;
      auto* oldLane = new Melody(lane);
      const int oldKeys = AtomicLoad(&seq.keyboardPitch), oldView = seq.editorView;
      const Rect chromaticPadRect = a.padRect(a.padsAll ? 32 : 0);
      assert(!a.padChromatic());
      click(chromaticPadRect.x + 8, chromaticPadRect.y + 7);
      assert(a.padChromatic() && lane.source == 32 && AtomicLoad(&seq.keyboardPitch) > 0);
      assert(seq.editorView == 1 && a.melodyView == 1);
      click(editorLeft + 270, editorTop + 12);
      assert(a.soundTab == App::SOUND_SYNTH && a.padChromatic());
      click(chromaticPadRect.x + 8, chromaticPadRect.y + 7);
      assert(!a.padChromatic() && seq.editorView == 0 && lane.count == oldLane->count);
      click(editorLeft + 145, editorTop + 12);
      const Rect padRect = a.padRect(a.padsAll ? 32 : 0);
      click(padRect.x + 8, padRect.y + 7);
      assert(a.padChromatic(32) && seq.editorView == 1 && p->selPad == 32);
      click(padRect.x + 8, padRect.y + 7);
      assert(!a.padChromatic(32) && seq.editorView == 0);
      lane = *oldLane;
      delete oldLane;
      p->setKeyboardPitch(p->cur, oldKeys);
      seq.editorView = a.melodyView = oldView;
      p->publishMelodies();
    }
    click(editorLeft + 85, editorTop + 12);  // Mix tab beside the Sound label.
    assert(a.soundTab == App::SOUND_MIX);
    click(a.W - 25, editorTop + 178);
    assert(synthPad.percussion.get(PS_PAD_ENV) == 1);
    assert(a.waveVisible && a.waveEngine == p->cur);
    synthPad.percussion.setSourceEnabled(true, true);
    p->E().triggerPad(32, 1);
    float waveLeft[1024], waveRight[1024];
    p->E().render(waveLeft, waveRight, 1024);
    move(800, 170);
    float visiblePeak = 0;
    for (const auto& peak : a.wavePeaks) visiblePeak = Max(visiblePeak, peak.high - peak.low);
    assert(visiblePeak > .01f);

    const int oldTheme = a.settings.theme;
    a.modSel = MS_NONE;
    for (int theme = 0; theme < THEME_COUNT; ++theme) {
      a.settings.theme = theme;
      SetTheme(theme);
      a.soundTab = App::SOUND_MIX;
      a.firstFrame = true;
      move(800, 170);
      assert(a.waveVisible);
      if (theme == THEME_STUDIO || theme == THEME_SPECTRUM || theme == THEME_SYNTHWAVE || theme == THEME_HIFI) {
        assert(theme == THEME_STUDIO ? Col.studio : theme == THEME_SPECTRUM ? Col.spectrum : theme == THEME_HIFI ? Col.hifi : Col.synthwave);
        if (theme == THEME_SYNTHWAVE) {
          assert(Col.waveFg == 0xFF24DDEB && Col.note == 0xFFFF3898);
          assert(Col.selectionInk == 0xFF24DDEB && Col.playheadInk == 0xFFFFAA55);
        }
        // Capture a representative Step view for visual review without changing the test state.
        auto& seq = p->S();
        auto& pat = seq.pats[seq.current];
        auto* savedPattern = new Pattern(pat);
        const int oldView = seq.editorView, oldMelodyView = a.melodyView;
        const int oldBank = p->bank, oldPad = p->selPad;
        const bool oldIdeas = a.genOpen;
        memset(pat.vel, 0, sizeof pat.vel);
        for (int step = 0; step < 16; ++step) {
          if (step % 4 == 0) pat.vel[0][step] = 110;
          if (step % 8 == 4) pat.vel[1][step] = 105;
          if (step % 2 == 0) pat.vel[2][step] = 85;
        }
        seq.editorView = a.melodyView = 0; p->bank = p->selPad = 0; a.genOpen = false;
        a.firstFrame = true; move(800, 170);
        [v displayIfNeeded];
        auto preview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
        [v cacheDisplayInRect:v.bounds toBitmapImageRep:preview];
        [[preview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
          writeToFile:(theme == THEME_STUDIO ? @"build/mac/studio-preview.png" : theme == THEME_SPECTRUM ? @"build/mac/spectrum-preview.png" : theme == THEME_HIFI ? @"build/mac/hifi-preview.png" : @"build/mac/synthwave-preview.png") atomically:YES];
        pat = *savedPattern; delete savedPattern;
        seq.editorView = oldView; a.melodyView = oldMelodyView;
        p->bank = oldBank; p->selPad = oldPad; a.genOpen = oldIdeas;
        a.firstFrame = true; move(800, 170);
        for (int engine = 0; engine < 8; ++engine) {
          auto& channel = p->mix.ech[engine];
          const bool mute = channel.mute, power = p->seqs[engine].power, solo = channel.solo;
          click(468 + engine * 73, 16); assert(bool(channel.mute) != mute);
          click(468 + engine * 73, 16); assert(bool(channel.mute) == mute);
          click(468 + engine * 73, 33); assert(bool(p->seqs[engine].power) != power);
          click(468 + engine * 73, 33); assert(bool(p->seqs[engine].power) == power);
          click(468 + engine * 73, 50); assert(bool(channel.solo) != solo);
          click(468 + engine * 73, 50); assert(bool(channel.solo) == solo);
        }
      }
      if (theme == THEME_HERTZ) {
        p->E().triggerPad(32, 1);
        for (int block = 0; block < 6; ++block) p->E().render(waveLeft, waveRight, 1024);
        move(800, 170);
        [v displayIfNeeded];
        auto hertzPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
        [v cacheDisplayInRect:v.bounds toBitmapImageRep:hertzPreview];
        [[hertzPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
          writeToFile:@"build/mac/sound-mix-hertz.png" atomically:YES];
      }
      a.soundTab = App::SOUND_SYNTH;
      a.percPage = 3;
      a.firstFrame = true;
      move(800, 170);
      for (int page = 1; page <= 3; ++page) {
        a.rightTab = page;
        a.firstFrame = true;
        move(800, 170);
      }
      a.rightTab = 0;
      const int keyboard = AtomicLoad(&p->S().keyboardPitch);
      for (int view = 0; view < 3; ++view) {
        p->S().editorView = view;
        a.firstFrame = true;
        move(700, 300);
        assert(a.melodyView == view && AtomicLoad(&p->S().keyboardPitch) == keyboard);
      }
      // Render both new synth modulation pages and both Ideas modes in every skin.
      a.soundTab = App::SOUND_SYNTH;
      for (int page = 3; page <= 4; ++page) {
        a.percDetail = page == 3 ? 0 : 3; a.firstFrame = true; move(800, 170);
        if (theme == THEME_STUDIO) {
          [v displayIfNeeded];
          auto shot = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
          [v cacheDisplayInRect:v.bounds toBitmapImageRep:shot];
          [[shot representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
            writeToFile:(page == 3 ? @"build/mac/studio-envelopes.png" : @"build/mac/studio-lfo.png") atomically:YES];
        }
      }
      a.percDetail = -1;
      const bool oldGen = a.genOpen;
      a.genOpen = true;
      for (int view = 1; view <= 2; ++view) {
        p->S().editorView = view; a.firstFrame = true; move(800, 170);
        const Rect ideas = a.genRect();
        assert(ideas.w >= 720 && ideas.h >= 450);
        if (theme == THEME_STUDIO && view == 1) {
          [v displayIfNeeded];
          auto shot = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
          [v cacheDisplayInRect:v.bounds toBitmapImageRep:shot];
          [[shot representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
            writeToFile:@"build/mac/studio-melody-ideas.png" atomically:YES];
        }
      }
      if (theme == THEME_STUDIO) {
        a.rightTab = 0; a.editorFull = false; a.ui.menu.open = false; a.ui.active = 0;
        a.drag = App::DRAG_NONE; a.stepDraw = 0; a.panel = App::PANEL_NONE;
        auto& lane = p->S().pats[p->S().current].melody;
        auto& ideaPat = p->S().pats[p->S().current];
        const auto oldLocked = ideaPat.locked; const auto oldLo = ideaPat.lockLo; const auto oldHi = ideaPat.lockHi;
        ideaPat.locked = false; ideaPat.lockLo = ideaPat.lockHi = 0;
        const Melody original = lane;
        p->S().editorView = 1; move(800, 170);
        const Rect ideas = a.genRect();
        const int mono = lane.mono;
        click(ideas.x + 540, ideas.y + 101);
        assert(bool(lane.mono) != bool(mono));
        a.ui.menu.resultOwner = HashId("idea.melodyKey"); a.ui.menu.result = 2;
        move(800, 170); assert(lane.key == 2);
        a.ui.menu.resultOwner = HashId("idea.melodyScale"); a.ui.menu.result = 3;
        move(800, 170); assert(lane.scale == 3);
        lane = original; ideaPat.locked = oldLocked; ideaPat.lockLo = oldLo; ideaPat.lockHi = oldHi; p->publishMelodies();
      }
      a.genOpen = oldGen; a.percPage = 0;
    }
    a.settings.theme = THEME_HERTZ;
    SetTheme(THEME_HERTZ);
    p->page = 0;
    a.pageFull = a.editorFull = false;
    a.waveGrow = 0;
    a.ui.menu.open = false;
    a.ui.active = 0;
    p->S().editorView = 1;
    move(700, 300);
    const int baseBottom = a.gridBottom();
    drag(840, baseBottom + 18, 840, baseBottom - 32);
    assert(a.waveGrow > 0 && !a.pageFull && !a.editorFull);
    Settings savedLayout;
    savedLayout.load();
    assert(savedLayout.patternSplit == a.waveGrow);
    drag(840, baseBottom - a.waveGrow + 18, 840, baseBottom + 18);
    assert(a.waveGrow == 0);
    click(350, 144);
    assert(p->S().editorView == 0);
    click(400, 144);
    assert(p->S().editorView == 1);
    const int keyboardBeforeToggle = AtomicLoad(&p->S().keyboardPitch);
    click(350, 160);
    assert((AtomicLoad(&p->S().keyboardPitch) > 0) != (keyboardBeforeToggle > 0));
    click(350, 160);
    assert((AtomicLoad(&p->S().keyboardPitch) > 0) == (keyboardBeforeToggle > 0));
    const bool quantizeBefore = p->recQuant;
    click(1190, 46);
    assert(p->recQuant != quantizeBefore);
    click(1190, 46);
    a.ui.menu.resultOwner = HashId("record.division");
    a.ui.menu.result = 3;
    move(700, 300);
    assert(p->recDivision == 3);
    [v displayIfNeeded];
    auto patternPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:patternPreview];
    [[patternPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/pattern-layout-hertz.png" atomically:YES];
    a.setSize(App::MINW, App::MINH);
    for (int view = 0; view < 3; ++view) {
      p->S().editorView = view;
      a.firstFrame = true;
      move(700, 300);
      assert(a.gridBottom() - a.waveGrowMax() >= 320);
    }
    a.setSize(App::BW, App::BH);
    a.waveGrow = 0;
    fprintf(stderr, "Pattern modes, MIDI Keys and input quantize controls, continuous divider and saved layout passed in every skin and minimum size\n");
    synthPad.percussion.setSourceEnabled(true, false);
    a.settings.theme = oldTheme;
    SetTheme(oldTheme);
    a.soundTab = App::SOUND_MIX;
    a.percPage = 0;
    fprintf(stderr, "Sound Mix, synth envelopes and the upper mixer pages rendered in every skin\n");

    a.rightTab = 2;
    a.mixView[2] = 2;
    a.fxScroll[2] = 0;
    auto& fetSlot = synthPad.pfx.s[0];
    FxSetType(fetSlot, FX_FET1176, p->sr, p->E().fxGy, AtomicLoad(&p->E().epoch));
    move(540, 209);
    assert(strstr(a.hint.c(), "gain reduction"));
    move(724, 203);
    assert(strstr(a.hint.c(), "Compression ratio"));
    a.in.down[0] = a.in.pressed[0] = true;
    move(724, 203);
    assert(a.ui.menu.open && a.ui.menu.items.n == 5 && a.ui.menu.items[2] == "12:1");
    a.in.down[0] = false;
    a.ui.menu.resultOwner = a.ui.menu.owner;
    a.ui.menu.result = 2;
    a.ui.menu.open = false;
    move(724, 203);
    assert(fetSlot.p[4] == 2);
    [v displayIfNeeded];
    auto fetPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:fetPreview];
    [[fetPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/1176-layout.png" atomically:YES];
    FxSetType(fetSlot, FX_NONE, p->sr, p->E().fxGy, AtomicLoad(&p->E().epoch));
    fprintf(stderr, "FET Compressor gain reduction and Ratio menu passed with separate hit areas\n");

    auto placeFx = [&](int type) {
      FxSetType(fetSlot, type, p->sr, p->E().fxGy, AtomicLoad(&p->E().epoch));
      a.firstFrame = true;
      move(800, 170);
    };
    placeFx(FX_TRANCEGATE);
    const unsigned beforeGate = (unsigned)fetSlot.p[3];
    move(570, 153);
    assert(strstr(a.hint.c(), "step 1"));
    click(570, 153);
    assert((unsigned)fetSlot.p[3] == (beforeGate ^ 1));
    placeFx(FX_DUCKER);
    move(461, 150);
    assert(strstr(a.hint.c(), "Trigger source"));
    placeFx(FX_TAPE_DELAY);
    click(458, 204);
    assert(fetSlot.p[4] == 0.f);
    move(504, 155);
    assert(strstr(a.hint.c(), "Right echo time in milliseconds"));
    placeFx(FX_NONE);
    fprintf(stderr, "Trance Gate pattern, Ducker source, and Tape Delay free-time controls passed\n");

    // Source balance is shared with the Pad Mixer; the Layer Mixer has
    // no Sources view.
    const float mixerBalance = synthPad.percussion.get(PS_BALANCE);
    p->bank = 2;
    a.padsAll = false;
    a.rightTab = 2;
    a.mixView[2] = 0;
    a.mixScroll[2] = 0;
    move(800, 170);
    const int padStripY = a.stripB - a.mixShift - 47;
    const auto& adjacentPad = p->E().pads[33];
    a.in.wheel = -10;
    move(527, padStripY);
    assert(adjacentPad.percussion.get(PS_BALANCE) < 0 && p->selPad == 32);
    assert(synthPad.percussion.get(PS_BALANCE) == mixerBalance);
    a.in.wheel = 10;
    move(438, padStripY);
    const float padMixerBalance = synthPad.percussion.get(PS_BALANCE);
    assert(padMixerBalance > mixerBalance);
    const float oldLevel = synthPad.p.padLevel;
    a.in.wheel = -1;
    move(386, 225);
    assert(synthPad.p.padLevel < oldLevel && a.mixScroll[2] == 0);
    const float afterFader = synthPad.p.padLevel;

    a.settings.reverseScroll = false;
    a.in.wheel = -1;
    move(442, 255);
    assert(a.mixScroll[2] == 89 && synthPad.p.padLevel == afterFader);
    a.settings.reverseScroll = true;
    a.in.wheel = -1;
    move(442, 255);
    assert(a.mixScroll[2] == 0);
    a.in.hwheel = 2;
    a.in.wheel = -1;
    move(386, 225);
    assert(a.mixScroll[2] == 0 && synthPad.p.padLevel == afterFader);
    a.settings.reverseScroll = false;
    a.in.hwheel = 2;
    a.in.wheel = -1;
    move(386, 225);
    assert(a.mixScroll[2] == 120 && synthPad.p.padLevel == afterFader);
    a.settings.reverseScroll = true;
    a.in.hwheel = 2;
    move(440, 255);
    assert(a.mixScroll[2] == 0);
    a.settings.reverseScroll = false;
    a.prefsTake();
    a.settings.reverseScroll = true;
    a.settings.save();
    Settings reloaded;
    reloaded.load();
    assert(reloaded.reverseScroll);
    a.prefsPutBack();
    assert(!a.settings.reverseScroll);
    fprintf(stderr, "Mixer horizontal direction and fader or knob wheel priority passed\n");
    [v displayIfNeeded];
    auto padMixerPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:padMixerPreview];
    [[padMixerPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/pad-mixer-balance.png" atomically:YES];
    a.rightTab = 0;
    move(800, 170);
    [v displayIfNeeded];
    auto mixPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:mixPreview];
    [[mixPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/sound-mix.png" atomically:YES];
    click(editorLeft + 258, editorTop + 12);
    assert(a.soundTab == App::SOUND_SYNTH && synthPad.percussion.get(PS_BALANCE) == padMixerBalance);
    click(editorLeft + 332, editorTop + 12);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SYNTH);
    // At default width the tools share the Sound header and AStransmod is below the envelopes.
    a.percDetail = -1;
    const int toolsX = editorLeft + 355, toolsY = editorTop + 12;
    click(a.W - 306, toolsY);
    assert(p->learnOn && a.soundTab == App::SOUND_SYNTH);
    click(a.W - 306, toolsY);
    assert(!p->learnOn);
    const int fastX = editorLeft + 137, srcY = editorTop + 349;
    click(fastX, srcY);
    assert(a.percSource == PS_SRC_FAST && a.modSel == MS_NONE);
    const int pitchX = editorLeft + 103, pitchY = editorTop + 64;
    const float oldPitch = synthPad.percussion.get(PS_PITCH);
    synthPad.percussion.setRoute(PS_SRC_FAST, PS_PITCH, 0);
    a.in.wheel = 60;
    move(pitchX, pitchY);
    assert(synthPad.percussion.depth(PS_SRC_FAST, PS_PITCH) > .25f);
    assert(synthPad.percussion.get(PS_PITCH) == oldPitch);
    click(fastX, srcY);
    assert(a.percSource == -1);
    // Source selection now lives on the strip below the faceplate.
    click(fastX, srcY);
    assert(a.percSource == PS_SRC_FAST);
    click(fastX, srcY);
    assert(a.percSource == -1);
    a.modSel = MS_MACRO1;
    a.in.wheel = 15;
    move(pitchX, pitchY);
    assert(synthPad.percussion.depth(kPercTransMod + MS_MACRO1, PS_PITCH) > .25f);
    assert(synthPad.percussion.depth(PS_SRC_FAST, PS_PITCH) > .25f);
    assert(synthPad.percussion.get(PS_PITCH) == oldPitch);
    a.modSel = MS_NONE;
    a.percDetail = 0;
    move(800, 170);
    a.percDetail = 3;
    move(800, 170);
    a.percDetail = -1;
    move(800, 170);
    [v displayIfNeeded];
    auto soundPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:soundPreview];
    [[soundPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/sound-editor.png" atomically:YES];
    const auto previousPresetPatch = synthPad.percussion;
    synthPad.percussion.set(PS_PITCH, -11.5f);
    synthPad.percussion.set(PS_LEVEL, .61f);
    synthPad.percussion.setRoute(PS_SRC_FAST, PS_PITCH, .37f);
    const auto savedSynth = synthPad.percussion;
    const auto presetItem = [&](const char* title) {
      click(toolsX + 58, toolsY);
      assert(a.ui.menu.open && a.ui.menu.owner == HashId("perc.presets"));
      int item = -1;
      for (int i = 0; i < a.ui.menu.items.n; ++i)
        if (a.ui.menu.items[i] == title) { item = i; break; }
      assert(item >= 0);
      a.ui.menu.resultOwner = a.ui.menu.owner;
      a.ui.menu.result = item;
      a.ui.menu.open = false;
      move(toolsX + 58, toolsY);
    };
    const auto saveMySynth = [&] {
      presetItem("Save preset...");
      assert(a.renameTarget == App::kNameSynthPreset);
      for (char c : "Test Synth") if (c) a.in.type(c);
      a.in.key(KEY_ENTER);
      move(800, 170);
      assert(a.renameTarget == -1);
    };
    saveMySynth();
    const Str synthFolder = HeistFolder("Synth Presets", false);
    const Str firstFile = JoinPath(synthFolder.c(), "Test Synth.heistsynth");
    assert(FileExists(firstFile.c()));
    synthPad.percussion.set(PS_PITCH, 22);
    saveMySynth();
    assert(FileExists(JoinPath(synthFolder.c(), "Test Synth (2).heistsynth").c()));

    presetItem("Deep Coil");
    assert(synthPad.percussion.get(PS_PITCH) != savedSynth.get(PS_PITCH));
    click(toolsX + 107, toolsY);
    auto& browser = a.synthBrowser[p->cur][p->selPad];
    assert(browser.factory >= 0 && !strcmp(PercPresetCategory(browser.factory), "Kicks"));
    click(toolsX + 126, toolsY);
    assert(browser.factory == 0);
    synthPad.p.dlock = 1;
    click(toolsX + 126, toolsY);
    assert(browser.factory == 0);
    synthPad.p.dlock = 0;
    synthPad.percussion.set(PS_SAMPLE_LEVEL, .42f);
    synthPad.percussion.set(PS_BALANCE, -.28f);
    synthPad.percussion.set(PS_PAD_ENV, 0);
    synthPad.percussion.setSourceEnabled(false, true);
    presetItem("Test Synth");
    assert(synthPad.percussion.get(PS_PITCH) == savedSynth.get(PS_PITCH));
    assert(synthPad.percussion.get(PS_LEVEL) == savedSynth.get(PS_LEVEL));
    assert(synthPad.percussion.depth(PS_SRC_FAST, PS_PITCH) == savedSynth.depth(PS_SRC_FAST, PS_PITCH));
    assert(synthPad.percussion.depth(kPercTransMod + MS_MACRO1, PS_PRE_MODE) == savedSynth.depth(kPercTransMod + MS_MACRO1, PS_PRE_MODE));
    assert(synthPad.percussion.get(PS_SAMPLE_LEVEL) == .42f && synthPad.percussion.get(PS_BALANCE) == -.28f);
    assert(synthPad.percussion.get(PS_PAD_ENV) == 0 && AtomicLoad(&synthPad.percussion.mode) == PS_HYBRID);
    click(toolsX + 126, toolsY);
    assert(!browser.userPath.empty() && strcmp(browser.userPath.c(), firstFile.c()));
    click(toolsX + 107, toolsY);
    assert(browser.userPath == firstFile.c());
    assert(!PercLoadSynthPreset("HEIST SYNTH 1\nparam 0 42\n", synthPad.percussion));
    assert(synthPad.percussion.get(PS_PITCH) == -11.5f);
    synthPad.percussion = previousPresetPatch;
    fprintf(stderr, "Synth Factory and User presets, named saves, duplicate names, and isolated patch recall passed\n");
    PercPreset(synthPad.percussion, 19);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SYNTH);
    synthPad.percussion.set(PS_PART_PITCH + 3, 5);
    synthPad.percussion.setRoute(PS_SRC_FAST, PS_PART_GAIN + 3, -.3f);
    const auto patch = synthPad.percussion;
    const auto state = p->save();
    assert(strstr(state.c(), "psyn 32 1 1") && strstr(state.c(), "psmod 32 1"));
    assert(p->load(state.c(), LOAD_PRESET));
    assert(synthPad.percussion.equals(patch));
    const auto padFile = p->savePart(Plugin::PART_PAD, 0, 32);
    assert(p->loadPart(Plugin::PART_PAD, 0, 19, padFile.c()));
    assert(p->engs[0].pads[19].percussion.equals(patch));
    p->modBank.s[0].type = MT_LFO;
    p->modBank.s[0].setDefaults();
    synthPad.percussion.setRoute(kPercTransMod + MS_SLOT1, PS_PITCH, .25f);
    const auto routedPadFile = p->savePart(Plugin::PART_PAD, 0, 32);
    p->modBank.s[0].type = MT_SH;
    assert(p->loadPart(Plugin::PART_PAD, 0, 19, routedPadFile.c()));
    const auto& loadedPatch = p->engs[0].pads[19].percussion;
    assert(!loadedPatch.depth(kPercTransMod + MS_SLOT1, PS_PITCH));
    bool slotRestored = false;
    for (int slot = 1; slot < ModBank::kSlots; ++slot)
      if (p->modBank.s[slot].type == MT_LFO && loadedPatch.depth(kPercTransMod + MS_SLOT1 + slot, PS_PITCH) > .24f)
        slotRestored = true;
    assert(slotRestored);
    fprintf(stderr, "Synth slider assignment and TransMod slot remapping in pad files passed\n");


    const int cutoffTarget = Plugin::PercTargetId(0, 32, PS_CUTOFF);
    p->bindMap(cutoffTarget, 0, 0, 0);
    p->hostParamChanged(0, .35f);
    assert(fabsf(synthPad.percussion.get(PS_CUTOFF) - PercFromUnit(PS_CUTOFF, .35f)) < .01f);
    assert(fabsf(p->mapValue(cutoffTarget) - .35f) < .001f);
    const int sampleSwitch = Plugin::PercTargetId(0, 32, Plugin::PERC_SAMPLE_SWITCH);
    const int synthSwitch = Plugin::PercTargetId(0, 32, Plugin::PERC_SYNTH_SWITCH);
    p->bindMap(sampleSwitch, 0, 0, 1);
    p->bindMap(synthSwitch, 0, 0, 2);
    p->hostParamChanged(1, 1);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_HYBRID);
    p->hostParamChanged(2, 0);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SAMPLE);
    p->hostParamChanged(1, 0);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SILENT);

    const auto automated = p->save();
    assert(p->load(automated.c(), LOAD_PRESET));
    assert(p->mapOfTarget(cutoffTarget) >= 0);

    // Use File > Save's real writer, including the optional sample collection path.
    auto& hybridPad = p->E().pads[19];
    p->selPad = 19;
    assert(p->loadPadFile(19, argv[1], 0));
    assert(p->loadPadFile(19, argv[1], 2));
    assert(p->loadPadFile(32, argv[1], 0));
    hybridPad.percussion.setSourceEnabled(false, true);
    hybridPad.percussion.set(PS_SAMPLE_LEVEL, .42f);
    hybridPad.percussion.set(PS_SAMPLE_PAN, -.31f);
    hybridPad.percussion.set(PS_BALANCE, -.45f);
    hybridPad.percussion.set(PS_PAD_ENV, 1);
    hybridPad.percussion.set(PS_PAD_ATTACK, .01f);
    hybridPad.percussion.set(PS_PAD_DECAY, .19f);
    hybridPad.layerP(2).tune = -3;
    snprintf(hybridPad.name, sizeof hybridPad.name, "Layered percussion");
    snprintf(hybridPad.lname[2], sizeof hybridPad.lname[2], "Transient");
    const auto hybridPatch = hybridPad.percussion;
    const auto disabledPatch = synthPad.percussion;
    assert(AtomicLoad(&hybridPatch.mode) == PS_HYBRID);
    assert(AtomicLoad(&disabledPatch.mode) == PS_SILENT);

    const bool packSamples = a.settings.saveSamples;
    a.settings.saveSamples = true;
    const char* const extensions[] = {"heistpreset", "heistengine", "heistkit", "heistpad"};
    Str filePaths[4];
    for (int kind = 0; kind < 4; ++kind) {
      filePaths[kind] = Str::fmt("%s.sound-%d.%s", argv[1], kind, extensions[kind]);
      assert(a.writeKind(kind, filePaths[kind].c()));
    }
    a.settings.saveSamples = packSamples;
    for (int kind = 0; kind < 4; ++kind) {
      assert(p->load("HEIST 2\n", LOAD_RESET));
      p->selPad = 19;
      a.presetNoAsk = true;
      assert(a.openHeistFile(filePaths[kind].c()));
      a.presetNoAsk = false;
      assert(hybridPad.percussion.equals(hybridPatch) && hybridPad.layerCount() == 2);
      assert(!strcmp(hybridPad.name, "Layered percussion") && !strcmp(hybridPad.lname[2], "Transient"));
      assert(hybridPad.layerP(2).tune == -3 && hybridPad.layerSample(2));
      assert(strcmp(hybridPad.layerSample(2)->path.c(), argv[1]));
      if (kind < 3) assert(synthPad.percussion.equals(disabledPatch) && synthPad.sample && !synthPad.hasSound());
    }
    fprintf(stderr, "Hybrid and disabled sources, sample layers, pad settings and packed audio survive kit, preset and engine saves; Hybrid also survives a pad file\n");
    assert(p->load("HEIST 2\n", LOAD_RESET));
    assert(!p->engs[0].pads[19].hasSynth() && !synthPad.hasSynth());
    assert(!synthPad.percussion.depth(PS_SRC_FAST, PS_PART_GAIN + 3));
    p->bank = 2;
    p->selPad = 34;
    p->selectEngine(4);
    assert(p->bank == 0 && p->selPad == 0);
    p->bank = 3;
    p->selPad = 58;
    const auto engineViewState = p->save();
    assert(p->load(engineViewState.c(), LOAD_PRESET));
    assert(p->cur == 4 && p->bank == 3 && p->selPad == 58);
    p->selectEngine(0);
    assert(p->bank == 2 && p->selPad == 34);
    p->selectEngine(4);
    assert(p->bank == 3 && p->selPad == 58);
    p->selectEngine(5);
    assert(p->bank == 0 && p->selPad == 0);
    assert(p->load("HEIST 2\nui 1 17 0 3 0\n", LOAD_PRESET));
    assert(p->cur == 3 && p->bank == 1 && p->selPad == 17);
    p->selectEngine(0);
    assert(p->bank == 0 && p->selPad == 0);
    fprintf(stderr, "Per-engine bank and pad restore after melodic import, switching and state reload passed\n");
    fprintf(stderr, "Percussion editor, synth pad state, pad copy, host automation, and legacy defaults passed\n");




    p->selPad = 0;
    a.selLayer[0] = 0;
    assert(p->loadPadFile(0, argv[1], 0));
    auto& loopParams = p->E().pads[0].p;
    auto* loopSample = p->E().pads[0].sample;
    loopParams.mode = MODE_LOOP;
    loopParams.lmS = .25f;
    loopParams.lmE = .75f;
    loopParams.xfade = .4f;
    loopParams.xcurve = 0;
    a.pageFull = a.editorFull = false;
    a.waveGrow = 0;
    a.rightTab = 0;
    a.soundTab = App::SOUND_SAMPLES;
    a.showAmpEnv = a.showFreeEnv = false;
    a.autoZoom = 0;
    a.viewA = 0; a.viewB = a.envExt = a.viewMaxPrev = 1;
    a.modSel = MS_NONE;
    for (int theme = 0; theme < THEME_COUNT; ++theme) {
      a.settings.theme = theme;
      SetTheme(theme);
      a.ui.active = 0;
      a.showLoopCrossfade = false;
      move(800, 170);
      const int crossfadeX = Col.hstyle ? 1274 : 1266;
      const int crossfadeY = Col.hstyle ? 611 : 608;
      click(crossfadeX, crossfadeY);
      assert(a.showLoopCrossfade && loopParams.xfade == .4f);
      click(crossfadeX, crossfadeY);
      assert(!a.showLoopCrossfade && loopParams.xfade == .4f);
    }
    // Test the same gesture helper used by both waveform renderers.
    const Rect overlay(500, 500, 700, 90);
    a.showLoopCrossfade = true;
    auto overlayFrame = [&](int x, int y, bool pressed, bool down) {
      a.in.setMouse(x, y);
      a.in.pressed[0] = pressed;
      a.in.down[0] = down;
      a.cv.pushClip(overlay);
      const bool hit = a.drawLoopCrossfade(overlay, loopParams, *loopSample);
      a.cv.popClip();
      return hit;
    };
    a.viewA = 0; a.viewB = 1;
    a.ui.active = 0;
    a.drag = App::DRAG_NONE;
    a.ui.menu.open = false;
    assert(overlayFrame(955, 509, true, true));
    assert(overlayFrame(920, 509, false, true));
    overlayFrame(920, 509, false, false);
    assert(loopParams.xfade > .59f && loopParams.xfade < .61f);
    assert(overlayFrame(972, 545, true, true));
    overlayFrame(972, 555, false, true);
    overlayFrame(972, 555, false, false);
    assert(loopParams.xcurve > .19f && loopParams.xcurve < .21f);
    loopParams.reverse = 1;
    loopParams.xfade = .4f;
    a.ui.active = 0;
    assert(overlayFrame(745, 509, true, true));
    overlayFrame(780, 509, false, true);
    overlayFrame(780, 509, false, false);
    assert(loopParams.xfade > .59f && loopParams.xfade < .61f);
    loopParams.loopAlt = 1;
    assert(!overlayFrame(780, 509, true, true) && a.ui.active == 0);
    loopParams.loopAlt = 0;
    a.showLoopCrossfade = false;
    const float crossfade = loopParams.xfade;
    assert(!overlayFrame(780, 509, true, true) && loopParams.xfade == crossfade);
    a.in.down[0] = a.in.pressed[0] = false;
    loopParams.sampleMono = 1;
    const Str loopState = p->save();
    loopParams.xfade = 0;
    loopParams.sampleMono = 0;
    assert(p->load(loopState.c()) && fabsf(loopParams.xfade - crossfade) < .001f);
    assert(loopParams.sampleMono == 1);
    a.settings.theme = THEME_HERTZ;
    SetTheme(THEME_HERTZ);
    a.showLoopCrossfade = true;
    a.showAmpEnv = a.showFreeEnv = false;
    a.viewA = 0; a.viewB = a.envExt = a.viewMaxPrev = 1;
    move(800, 170);
    [v displayIfNeeded];
    auto crossfadePreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:crossfadePreview];
    [[crossfadePreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/loop-crossfade-hertz.png" atomically:YES];
    fprintf(stderr, "Waveform crossfade X switch in every skin, forward/reverse length, curve, bypassed overlay and state recall passed\n");
    p->destroy();
    [window release];
  }
}
