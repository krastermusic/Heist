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
  auto play = [&](int mode, float* out) {
    for (auto& v : engine->voices) if (v.active) {
      if (v.s) --v.s->users;
      v.active = false;
    }
    engine->setRandState(15901);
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
  routed.setRoute(kPercTransMod + MS_SLOT1, PS_QUALITY, 1);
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
  assert(routed.depth(kPercTransMod + MS_SLOT1, PS_QUALITY) == 1.f);
  fprintf(stderr, "Synth TransMod updates stepped and continuous controls and sets per-hit quality and repeats\n");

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
  engine->triggerPad(4, 1, 0, &stepMods);
  int newVoice = -1;
  for (int i = 0; i < Engine::kVoices; ++i)
    if (engine->voices[i].active && engine->voices[i].synthesized) newVoice = i;
  assert(newVoice >= 0 && engine->percussionVoices[newVoice].os == 4);
  engine->render(hybrid, right, frames);
  for (float value : hybrid) assert(value == 0.f);
  assert(pad.percussion.get(PS_LEVEL) > 0.f && pad.percussion.get(PS_QUALITY) == 1.f);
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
  pad.percussion.set(PS_BALANCE, -1);
  play(PS_HYBRID, hybrid);
  assert(fabsf(dry[1] - hybrid[1]) < 1e-6f);
  pad.percussion.set(PS_SAMPLE_PAN, 1);
  play(PS_HYBRID, hybrid);
  for (float value : hybrid) assert(value == 0.f);
  assert(fabsf(right[10] - dry[10]) < 1e-6f);
  pad.percussion.set(PS_SAMPLE_PAN, 0);
  play(PS_SYNTH, synth);
  pad.percussion.set(PS_BALANCE, 1);
  play(PS_HYBRID, hybrid);
  for (int i = 0; i < frames; ++i) assert(fabsf(hybrid[i] - synth[i]) < 1e-6f);
  pad.percussion.set(PS_BALANCE, .5f);
  play(PS_HYBRID, hybrid);
  for (int i = 0; i < frames; ++i) assert(fabsf(hybrid[i] - (.5f * dry[i] + synth[i])) < .00001f);
  pad.percussion.set(PS_BALANCE, 0);
  pad.percussion.set(PS_PAD_ENV, 1);
  pad.percussion.set(PS_PAD_ATTACK, .005f);
  pad.percussion.set(PS_PAD_HOLD, .004f);
  pad.percussion.set(PS_PAD_DECAY, .005f);
  pad.percussion.set(PS_PAD_CURVE, 0);
  play(PS_HYBRID, hybrid);
  for (int i = 0; i < frames; ++i) {
    const float expected = (dry[i] + synth[i]) * PercEnvelope(i / float(rate), .005f, .004f, .005f, 0);
    assert(fabsf(hybrid[i] - expected) < .00001f);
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

  lane.generation = settings;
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
  const Str part = plugin.savePart(Plugin::PART_PATTERN, plugin.cur, 0);
  assert(strstr(part.c(), "mnote ") && plugin.loadPart(Plugin::PART_PATTERN, plugin.cur, 1, part.c()));
  auto& loaded = seq.pats[1].melody;
  assert(loaded.count == 4 && loaded.events[0].id == firstId && loaded.root == 60 && loaded.events[3].strum == -20);
  assert(loaded.events[3].voiceCount == 4 && loaded.generationSaved && loaded.generation.profile == 5);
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

int main(int argc, char** argv) {
  assert(argc == 2);
  checkSteelPlate();
  checkLofi();
  checkLofiNoise(argv[1]);
  checkLofiStages();
  checkDupe();
  checkRootDetection();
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
    a.in.down[0] = a.in.pressed[0] = true;
    move(855, 103);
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
    move(700, 200);
    const int synthLane = LaneSynth(PS_CUTOFF);
    assert(p->dragLane == synthLane);
    const int targetPad = a.hoverPad, targetStep = a.hoverStep;
    assert(targetPad >= 0 && targetStep >= 0);
    const int velocity = pat.vel[targetPad][targetStep];
    pat.vel[targetPad][targetStep] = 100;
    a.in.down[0] = a.in.pressed[0] = true;
    move(700, 200);
    move(700, 176);
    a.in.down[0] = false;
    a.in.released[0] = true;
    move(700, 176);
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
    sl.smoothingMs = 7.5;
    a.slicerExtract(true, false);
    assert(p->E().pads[0].p.sliceFadeMs == 7.5f);
    const auto smoothed = p->save();
    assert(strstr(smoothed.c(), "slfade=7.5"));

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
    a.rightTab = 0;
    a.sl.open = false;
    p->S().current = 0;
    p->S().pats[0].melody = {};
    click(350, 139);
    assert(a.melodyView == 1);
    click(650, 224);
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
    click(353, 164);
    assert(a.melodyDragEdit);
    drag(650, 231, 650, 211);
    const auto& edit = p->S().pats[0].melody.events[0];
    assert(edit.velocity > beforeDrag.velocity && edit.pitch == beforeDrag.pitch && edit.start == beforeDrag.start);
    a.melodyDragTarget = LaneSynth(PS_CUTOFF);
    drag(650, 231, 650, 251);
    assert(edit.editValue(a.melodyDragTarget) < 0 && edit.pitch == beforeDrag.pitch && edit.length == beforeDrag.length);
    a.melodyDragTarget = LANE_VEL;
    click(353, 164);
    assert(!a.melodyDragEdit);
    drag(680, 231, 745, 231);
    const auto afterResize = p->S().pats[0].melody.events[0];
    assert(afterResize.start == beforeDrag.start && afterResize.length > beforeDrag.length);
    drag(640, 231, 705, 207);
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
    auto transposeMenu = [&](int item) {
      a.ui.menu.resultOwner = HashId("melody.transpose");
      a.ui.menu.result = item;
      move(700, 200);
    };
    transposeMenu(3);
    assert(transposed.pitch == afterMove.pitch + 1);
    a.melodySelectionCount = 0;
    transposeMenu(1);
    assert(transposed.pitch == afterMove.pitch);
    click(458, 143);
    assert(a.melodyView == 2);
    click(650, 224);
    assert(p->S().pats[0].melody.count == 2 && p->S().pats[0].melody.events[1].tones == 3);
    [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.2]];
    move(900, 395);
    [v displayIfNeeded];
    auto chordPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:chordPreview];
    [[chordPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/chord-editor.png" atomically:YES];
    fprintf(stderr, "Melodic editor modes, note/chord creation, shortcut and Undo passed\n");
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
    auto& browserSample = a.entries.add();
    browserSample.path = argv[1];
    browserSample.name = "test.wav";
    a.filesMenu(0, 160, 220);
    int importAction = -1;
    for (int i = 0; i < a.ui.menu.items.n; ++i)
      if (a.ui.menu.items[i] == "Import Melodic...") importAction = i;
    assert(importAction >= 0);
    a.ui.menu.resultOwner = a.ui.menu.owner;
    a.ui.menu.result = importAction;
    a.ui.menu.open = false;
    a.filesMenuResult();
    assert(a.ui.menu.owner == HashId("br.import.melodic") && a.ui.menu.items[2] == "Major (Ionian)");
    a.ui.menu.resultOwner = a.ui.menu.owner;
    a.ui.menu.result = 2;
    a.ui.menu.open = false;
    a.libMenus();
    auto& imported = p->S().pats[2].melody;
    auto& importedPad = p->E().pads[32];
    assert(imported.source == 32 && imported.root == 70 && imported.key == 10 && p->bank == 2);
    assert(imported.scale == 1 && a.curLayer() == 2);
    assert(p->S().editorView == 1 && p->S().current == 2);
    assert(p->S().pats[2].vel[32][0] == 100 && p->seqs[otherEngine].pats[0].vel[32][0] == 94);
    assert(p->song.clips.n == 2 && engineEffects.s[0].type == FX_LOFI);
    assert(importedPad.layerP(2).mode == MODE_GATE && importedPad.layerCount() == 2 && importedPad.sample == originalSample);
    assert(importedPad.percussion.equals(originalPatch));
    assert(!p->E().pads[31].layerSample(2) && p->E().pads[33].layerP(2).tune == 2);
    assert(p->E().pads[33].layerSample(2) == importedPad.layerSample(2));
    a.undo();
    assert(p->S().current == 2 && p->S().pats[2].vel[32][0] == 100 && importedPad.sample == originalSample);
    assert(!importedPad.layerSample(2) && p->song.clips.n == 2 && p->seqs[otherEngine].editorView == 0);
    assert(engineEffects.s[0].type == FX_LOFI && fabsf(engineEffects.s[0].mix - .35f) < .001f);
    assert(p->S().tmNum == 3 && p->mix.ech[melodicEngineIndex].out == 2);
    a.redo();
    assert(p->S().editorView == 1 && importedPad.layerSample(2) && engineEffects.s[0].type == FX_LOFI);
    assert(importedPad.sample == originalSample);

    const Str layerWave = Str::fmt("%s-layer.wav", argv[1]);
    float tone[9600];
    for (int i = 0; i < 9600; ++i) tone[i] = .5f * sinf(2 * kPi * 440 * i / 48000);
    assert(WriteWav24(layerWave.c(), tone, nullptr, 9600, 48000));
    assert(imported.add(pitched(0, 480, 70)) && imported.add(pitched(0, 480, 74)));
    imported.events[1].setEditValue(LaneSynth(PS_CUTOFF), 40);
    for (int layer : {0, 2}) {
      const int otherLayer = 2 - layer;
      auto* preserved = importedPad.layerSample(otherLayer);
      assert(a.importMelodicInstrument(layerWave.c(), 1, layer));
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
    imported.scale = 0;
    click(813, 142);
    assert(!imported.fold);
    imported.scale = 1;
    click(813, 142);
    assert(imported.fold);
    click(813, 142);
    assert(!imported.fold);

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
    const int editorTop = a.H - 851 + 447, editorLeft = 437;
    auto& synthPad = p->E().pads[32];
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SAMPLE);
    click(editorLeft + 304, editorTop + 12);
    assert(a.soundTab == App::SOUND_SYNTH && AtomicLoad(&synthPad.percussion.mode) == PS_HYBRID);
    click(editorLeft + 212, editorTop + 12);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SYNTH);
    click(editorLeft + 304, editorTop + 12);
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

    click(editorLeft + 88, editorTop + 12);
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
    }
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

    a.rightTab = 1;
    move(800, 170);
    click(337, 163);
    assert(a.mixView[1] == 3);
    const int mixerBalanceX = (363 + a.W - 6) / 2;
    a.in.wheel = 14;
    move(mixerBalanceX, 160);
    assert(synthPad.percussion.get(PS_BALANCE) > 0);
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
    click(editorLeft + 304, editorTop + 12);
    assert(AtomicLoad(&synthPad.percussion.mode) == PS_SYNTH);
    click(editorLeft + 700, editorTop + 42);
    assert(a.percPage == 5);
    click(a.W - 42, editorTop + 68);
    assert(p->learnOn && a.soundTab == App::SOUND_SYNTH);
    click(a.W - 42, editorTop + 68);
    assert(!p->learnOn);
    click(editorLeft + 60, editorTop + 42);
    assert(a.percPage == 0 && !a.waveVisible && a.waveEngine == -1);
    move(editorLeft + 100, editorTop + 323);
    assert(strstr(a.hint.c(), "One oscillator cycle"));
    const float synthPitch = synthPad.percussion.get(PS_PITCH);
    click(editorLeft + 415, editorTop + 281);
    assert(synthPad.percussion.get(PS_PITCH) == synthPitch + 12);
    click(editorLeft + 185, editorTop + 281);
    assert(synthPad.percussion.get(PS_PITCH) == synthPitch + 11);
    click(editorLeft + 300, editorTop + 281);
    click(editorLeft + 70, editorTop + 281);
    assert(synthPad.percussion.get(PS_PITCH) == synthPitch);
    click(editorLeft + 195, editorTop + 42);
    assert(a.percPage == 1);
    a.in.down[0] = a.in.pressed[0] = true;
    move(editorLeft + 535, editorTop + 129);
    assert(a.ui.menu.open && a.ui.menu.items.n == 3 && a.ui.menu.items[0] == "1 octave down");
    a.in.down[0] = false;
    a.ui.menu.resultOwner = a.ui.menu.owner;
    a.ui.menu.result = 1;
    a.ui.menu.open = false;
    move(editorLeft + 535, editorTop + 129);
    assert(synthPad.percussion.get(PS_SUB_OCT) == 2);
    click(editorLeft + 866, editorTop + 42);
    assert(a.percPage == 6);
    move(editorLeft + 600, editorTop + 171);
    assert(strstr(a.hint.c(), "Pitch changes the number of cycles"));
    move(editorLeft + 600, editorTop + 257);
    assert(strstr(a.hint.c(), "partial's decay"));
    [v displayIfNeeded];
    auto partialPreview = [v bitmapImageRepForCachingDisplayInRect:v.bounds];
    [v cacheDisplayInRect:v.bounds toBitmapImageRep:partialPreview];
    [[partialPreview representationUsingType:NSBitmapImageFileTypePNG properties:@{}]
      writeToFile:@"build/mac/synth-partials.png" atomically:YES];
    fprintf(stderr, "Cloud oscillator and partial previews and Sub Oscillator labels passed\n");
    a.modSel = MS_MACRO1;
    a.percPage = 2;
    a.in.wheel = 15;
    move(editorLeft + 210, editorTop + 128);
    assert(synthPad.percussion.depth(kPercTransMod + MS_MACRO1, PS_PRE_MODE) > .25f);
    assert(synthPad.percussion.get(PS_PRE_MODE) == kPercParams[PS_PRE_MODE].initial);
    a.modSel = MS_NONE;
    a.percPage = 0;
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
      click(editorLeft + 58, editorTop + 69);
      assert(a.ui.menu.open && a.ui.menu.owner == HashId("perc.presets"));
      int item = -1;
      for (int i = 0; i < a.ui.menu.items.n; ++i)
        if (a.ui.menu.items[i] == title) { item = i; break; }
      assert(item >= 0);
      a.ui.menu.resultOwner = a.ui.menu.owner;
      a.ui.menu.result = item;
      a.ui.menu.open = false;
      move(editorLeft + 58, editorTop + 69);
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




    p->destroy();
    [window release];
  }
}
