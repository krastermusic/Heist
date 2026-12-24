#include <initializer_list>

static const PercParam* percSliderParam = nullptr;
static bool percSliderSync = false, percSliderImported = false;
static void FormatPercRepeat(int v, char* out) { snprintf(out, 32, "%d", v); }

static void FormatPercSlider(float v, char* out) {
  const int i = int(percSliderParam - kPercParams);
  v = percSliderImported ? PercTremorFromUnit(i, v) : PercFromUnit(i, v);
  const char* unit = percSliderParam->unit;
  if (percSliderSync) { snprintf(out, 32, "%.3g cycles/beat", (percSliderImported ? PercImportedClockRate : PercClockRate)(v, true, 60.f)); return; }
  if (!strcmp(unit, " s") && v < 1.f) snprintf(out, 32, "%.2f ms", v * 1000.f);
  else if (!unit[0] && percSliderParam->lo >= -1.f && percSliderParam->hi <= 2.f) snprintf(out, 32, "%.0f%%", 100.f * v);
  else snprintf(out, 32, "%.3g%s", v, unit);
}

static void FormatSoundGain(float gain, char* out) {
  if (gain < .0001f) snprintf(out, 32, "−∞ dB");
  else snprintf(out, 32, "%+.1f dB", 20 * log10f(gain));
}

static void FormatSoundTime(float value, char* out) {
  if (value < 1.f) snprintf(out, 32, "%.3g ms", 1000.f * value);
  else snprintf(out, 32, "%.3g s", value);
}

static void FormatSoundBalance(float balance, char* out) {
  const int amount = (int)lroundf(fabsf(balance) * 100);
  if (!amount) snprintf(out, 32, "Even");
  else snprintf(out, 32, "%d%% %s", amount, balance < 0 ? "Samples" : "Synth");
}

static u32 SoundGraphBackground() { return Col.studio || Col.hifi ? Col.waveBg : MixColor(Col.panel2, Col.waveBg, .12f); }

static u32 SoundOutline(u32 background) { return MixColor(background, InkOn(background), .32f); }

static void SoundCard(Canvas& cv, Rect card, const char* title) {
  if (Col.hifi) {
    cv.metal(card, Col.panel); cv.frame(card, Col.line);
    Rect heading(card.x + 1, card.y + 1, card.w - 2, 24);
    cv.fill(heading, Col.engineBg);
    cv.textBox(FONT_BOLD, heading.inset(9, 0), title, Col.engineText);
    return;
  }
  cv.rrect(card, 4, Col.studio ? Col.panel : Col.panel2);
  cv.rrectStroke(card, 4, 1, Col.studio ? Col.line : SoundOutline(Col.panel2));
  const Rect heading(card.x + 1, card.y + 1, card.w - 2, 24);
  const u32 head = Col.studio ? Col.sectionHead : Col.raised;
  cv.fill(heading, head);
  cv.fill(Rect(heading.x, heading.b(), heading.w, 1), SoundOutline(head));
  cv.textBox(FONT_BOLD, heading.inset(9, 0), title, IcOn(head));
}

void App::drawSoundPower(Rect button, bool synth, bool mixer) {
  const int index = Clamp(p->selPad, 0, Engine::kPads - 1);
  Pad& pad = p->E().pads[index];
  const int mode = AtomicLoad(&pad.percussion.mode);
  const bool enabled = synth ? PercSynthEnabled(mode) : PercSamplesEnabled(mode);
  const char* name = synth ? "Synth power" : "Samples power";
  if (!pad.p.dlock && p->learnOn)
    learnSpot(button, Plugin::PercTargetId(p->cur, index, synth ? Plugin::PERC_SYNTH_SWITCH : Plugin::PERC_SAMPLE_SWITCH), name, 0, 1);
  else if (ui.mouseIn(button)) hint = Str::fmt("%s: %s", name, enabled ? "On" : "Off");
  btnSkipOnce = true;
  if (iconBtn(HashId(mixer ? "layer.source.power" : "sound.power", synth ? 1 : 0), button, ICON_POWER, enabled, !pad.p.dlock, name)) {
    const bool next = !enabled;
    if (applyAllPads || in.alt) {
      Engine& engine = p->E();
      for (int i = 0; i < Engine::kPads; ++i)
        if (!engine.pads[i].p.dlock)
          engine.pads[i].percussion.setSourceEnabled(synth, next);
    } else {
      pad.percussion.setSourceEnabled(synth, next);
    }
  }
}

// A pattern has one pitched source. The toggle addresses that source only when
// it is the selected pad; sample and synth share the same pitch routing.
bool App::padChromatic(int pad) const {
  const auto& seq = p->S();
  const auto& lane = seq.pats[seq.current].melody;
  if (pad < 0) pad = p->selPad;
  return AtomicLoad(&seq.keyboardPitch) > 0 && lane.source == pad;
}

bool App::canTogglePadChromatic(int pad) const {
  if (pad < 0 || pad >= Engine::kPads || p->E().pads[pad].p.dlock) return false;
  const auto& seq = p->S();
  const auto& pattern = seq.pats[seq.current];
  return !pattern.trackLocked(pad) &&
         (!pattern.melody.count || !pattern.trackLocked(pattern.melody.source));
}

void App::togglePadChromatic() {
  auto& seq = p->S();
  auto& pattern = seq.pats[seq.current];
  auto& lane = pattern.melody;
  const int pad = Clamp(p->selPad, 0, Engine::kPads - 1);
  if (!canTogglePadChromatic(pad)) return;
  const bool wasOn = padChromatic();
  undoCheck();
  if (wasOn) {
    const int root = AtomicLoad(&seq.keyboardPitch);
    p->setKeyboardPitch(p->cur, -root);
    seq.editorView = melodyView = 0;
    melodyFocus = false;
  } else {
    if (lane.source != pad || (!lane.count && !lane.root && !lane.nextId)) {
      lane.source = pad;
      lane.root = Clamp(p->E().pads[pad].p.note, 0, 127);
      lane.key = SpreadPitchClass(lane.root);
    }
    p->setKeyboardPitch(p->cur, lane.root + 1);
    seq.editorView = melodyView = 1;
    rightTab = 0;
    melodyFocus = true;
  }
  quickFx = 0;
  melodySelectionCount = melodyDrag = 0;
  melodyArpPanel = melodyVoicingPanel = chordRhythmPanel = false;
  p->publishMelodies();
  firstFrame = true;
}

void App::drawSoundHeader(Rect header) {
  const int index = Clamp(p->selPad, 0, Engine::kPads - 1);
  Pad& pad = p->E().pads[index];
  cv.fill(header, Col.panel2);
  cv.fill(Rect(header.x, header.b() - 1, header.w, 1), Col.line);
  const int compact = header.w < 510 ? 56 : 0;
  if (!compact) cv.textBox(FONT_BOLD, Rect(header.x + 9, header.y, 52, header.h), "Sound", IcOn(Col.panel2));
  auto tab = [&](int type, int offset, int width, const char* name, const char* tip) {
    const Rect r(header.x + offset - compact, header.y + 3, width, 19);
    btnSkipOnce = true;
    if (btn(HashId("sound.tab", type), r, name, false, true, tip)) { soundTab = type; quickFx = 0; fxDragSlot = -1; }
    if (soundTab == type) cv.fill(Rect(r.x + 3, r.b() - 2, r.w - 6, 2), Col.accent);
  };
  tab(SOUND_SAMPLES, 122, 75, "Samples", "Edit the selected sample layer");
  drawSoundPower(Rect(header.x + 201 - compact, header.y + 3, 25, 19), false);
  tab(SOUND_SYNTH, 231, 90, "Aftershock", "Edit the Aftershock percussion synth");
  drawSoundPower(Rect(header.x + 325 - compact, header.y + 3, 25, 19), true);
  if (kSoundMixEnabled) tab(SOUND_MIX, 355, 47, "Mix", "Pad source levels, balance and envelope");
  const Rect chromatic(header.x + (kSoundMixEnabled ? 407 : 355) - compact, header.y + 3, 73, 19);
  const bool canChromatic = canTogglePadChromatic(index);
  btnSkipOnce = true;
  if (btn(HashId("sound.chromatic"), chromatic, "Chromatic", padChromatic(), canChromatic,
          "Play this pad's samples and Aftershock chromatically")) togglePadChromatic();
  const int toolsStart = kSoundMixEnabled ? 486 : 434;
  const bool rightTools = header.w >= toolsStart + 275;
  const int fxX = rightTools ? header.r() - 267 : header.x + toolsStart - compact;
  const int fxW = rightTools ? 90 : Min(90, Max(24, (header.w - toolsStart + compact - 6) / 2));
  quickFxButton(Rect(fxX, header.y + 3, fxW, 19), 1);
  quickFxButton(Rect(fxX + fxW + 4, header.y + 3, fxW, 19), 3);
  if (!rightTools) return;
  btnSkipOnce = true;
  if (btn(HashId("sound.play"), Rect(header.r() - 77, header.y + 3, 70, 19), "Audition", false, pad.hasSound(),
          "Audition the enabled sources together")) p->E().post(MSG_TRIGGER, index, 110);
}

void App::drawPadWave(Rect box) {
  waveVisible = true;
  const u32 source = (u32)Clamp(p->selPad, 0, Engine::kPads - 1);
  auto& capture = p->E().padWave;
  if (waveEngine != p->cur || (waveSelection & 255u) != source) {
    if (waveEngine >= 0) AtomicStore(&p->engs[waveEngine].padWave.request, 0u);
    waveEngine = p->cur;
    waveSelection = ((waveSelection & ~255u) + 256u) | source;
    if (waveSelection < 256u) waveSelection |= 256u;
    waveSeen = AtomicLoad(&capture.revision);
    memset(wavePeaks, 0, sizeof wavePeaks);
    AtomicStore(&capture.request, waveSelection);
  }
  capture.read(waveSelection, wavePeaks, waveSeen);
  const u32 background = SoundGraphBackground();
  cv.rrect(box, 3, background);
  cv.rrectStroke(box, 3, 1, SoundOutline(background));
  const Rect plot = box.inset(7, 5);
  const int centre = plot.y + plot.h / 2;
  const u32 ink = InkOn(background);
  const u32 trace = MixColor(Col.accent, ink, .4f);
  cv.fill(Rect(plot.x, centre, plot.w, 1), MixColor(background, ink, .32f));
  for (int i = 1; i < 4; ++i)
    cv.fill(Rect(plot.x + plot.w * i / 4, plot.y, 1, plot.h), MixColor(background, ink, .14f));
  for (int x = 0; x < plot.w; ++x) {
    const int first = x * Engine::PadWave::kPoints / plot.w;
    const int last = Max(first + 1, (x + 1) * Engine::PadWave::kPoints / plot.w);
    float low = 0, high = 0;
    for (int i = first; i < last; ++i) {
      low = Min(low, wavePeaks[i].low);
      high = Max(high, wavePeaks[i].high);
    }
    const int top = centre - (int)lroundf(high * (plot.h / 2 - 1));
    const int bottom = centre - (int)lroundf(low * (plot.h / 2 - 1));
    if (top != bottom) cv.fill(Rect(plot.x + x, top, 1, bottom - top + 1), trace);
  }
  if (ui.mouseIn(box)) hint = "Pad waveform after pad effects and fader, before the engine mixer";
}

static u32 OscillatorGraph(Canvas& cv, Rect box) {
  const u32 background = SoundGraphBackground();
  cv.rrect(box, 3, background);
  cv.rrectStroke(box, 3, 1, SoundOutline(background));
  return background;
}

static void DrawOscillatorShape(Canvas& cv, Rect box, float shape, float pulseWidth, float phase,
                                float cycles = 1.f, float level = 1.f) {
  const u32 background = OscillatorGraph(cv, box);
  const Rect plot = box.inset(7, 5);
  const float centre = plot.y + plot.h * .5f;
  cv.hline(plot.x, plot.r(), (int)centre, SoundOutline(background));
  const float pulsePeak = 2 * Max(pulseWidth, 1.f - pulseWidth);
  const float peak = 1 + (pulsePeak - 1) * (1 - fabsf(2 * shape - 1));
  const float scale = (plot.h * .5f - 1) * level / peak;
  const u32 ink = MixColor(Col.accent, InkOn(background), .4f);
  float last = centre - scale * PercOscillatorShape(phase, shape, pulseWidth);
  for (int i = 1; i < plot.w; ++i) {
    const float at = phase + cycles * i / (plot.w - 1);
    const float y = centre - scale * PercOscillatorShape(at, shape, pulseWidth);
    cv.line(plot.x + i - 1.f, last, plot.x + i, y, 1.4f, ink);
    last = y;
  }
}

void App::drawSoundMix(Rect box, bool mixer) {
  const int padIndex = Clamp(p->selPad, 0, Engine::kPads - 1);
  Pad& pad = p->E().pads[padIndex];
  auto& patch = pad.percussion;
  const bool locked = pad.p.dlock != 0;
  cv.fill(box, Col.panel);
  const int left = box.x + 8, width = box.w - 16, top = box.y + 8;
  const int gap = 7, height = Min(mixer ? 144 : 125, box.h - 16);
  auto column = [&](int index) {
    const int start = left + (width + gap) * index / 3;
    const int end = left + (width + gap) * (index + 1) / 3 - gap;
    return Rect(start, top, end - start, height);
  };
  auto control = [&](Rect card, int cx, int parameter, const char* label, void (*fmt)(float, char*), int size = 40, int offset = 40, int labelWidth = 86) {
    const auto& param = kPercParams[parameter];
    const int cy = card.y + offset + size / 2;
    const u32 id = HashId(mixer ? "layer.source.knob" : "sound.mix.knob", parameter);
    const Rect hit(cx - size / 2 - 3, cy - size / 2 - 3, size + 6, size + 6);
    if (PercSynthParam(parameter) && drawPercDepth(id, hit, patch, parameter, param.name, !locked)) {
      if (label) cv.textBox(FONT_CAP, Rect(cx - labelWidth / 2, hit.b() + 17, labelWidth, 14), label, IcOn(Col.panel2), ALIGN_CENTER);
      return;
    }
    float v = patch.get(parameter);
    bool bipolar = param.lo < 0;
    if (!locked && p->learnOn)
      learnSpot(hit, Plugin::PercTargetId(p->cur, padIndex, parameter), param.name, 0, 1);
    if (!locked) {
      const bool tight = ui.knobTight, noMenu = ui.knobNoMenu;
      ui.knobTight = ui.knobNoMenu = true;
      float knobValue = patch.toUnit(parameter, v);
      if (ui.knob(id, cx, cy, nullptr, &knobValue, 0.f, 1.f, patch.toUnit(parameter, param.initial), bipolar, FmtPct, 1.f, size)) {
        v = patch.fromUnit(parameter, knobValue);
        patch.set(parameter, v);
      }
      ui.knobTight = tight;
      ui.knobNoMenu = noMenu;
    } else {
      KnobLook(cv, (float)cx, (float)cy, size, patch.toUnit(parameter, v), bipolar ? .5f : 0.f, false, false, false);
    }
    if (ui.mouseIn(hit) && !p->learnOn) {
      hint = parameter == PS_BALANCE
        ? "Balance the two enabled sources. Centre plays both at their set levels."
        : param.name;
    }
    char display[32];
    fmt(v, display);
    const Rect value(cx - labelWidth / 2, cy + size / 2 + 3, labelWidth, 16);
    cv.textBox(FONT_SMALL, value, display, IcOn(Col.panel2), ALIGN_CENTER);
    if (label) cv.textBox(FONT_CAP, Rect(value.x, value.b() + 1, value.w, 14), label, IcOn(Col.panel2), ALIGN_CENTER);
  };
  const Rect samples = column(0), balance = column(1), synth = column(2);
  SoundCard(cv, samples, "Samples");
  SoundCard(cv, balance, "Balance");
  SoundCard(cv, synth, "Aftershock");
  const int sourceSize = width < 510 ? 32 : 40;
  control(samples, samples.x + samples.w / 4, PS_SAMPLE_LEVEL, "Level", FormatSoundGain, sourceSize);
  control(samples, samples.x + 3 * samples.w / 4, PS_SAMPLE_PAN, "Pan", FmtPan, sourceSize);
  control(balance, balance.x + balance.w / 2, PS_BALANCE, nullptr, FormatSoundBalance, width < 510 ? 40 : 53);
  control(synth, synth.x + synth.w / 4, PS_LEVEL, "Level", FormatSoundGain, sourceSize);
  control(synth, synth.x + 3 * synth.w / 4, PS_PAN, "Pan", FmtPan, sourceSize);

  if (mixer) {
    drawSoundPower(Rect(samples.r() - 31, samples.y + 3, 24, 19), false, true);
    drawSoundPower(Rect(synth.r() - 31, synth.y + 3, 24, 19), true, true);
    return;
  }
  const int lowerTop = balance.b() + gap;
  const int lowerHeight = box.b() - lowerTop - 8;
  const int lowerWidth = width - gap;
  const int envelopeWidth = Max(lowerWidth * 2 / 5, Min(188, lowerWidth / 2));
  const Rect output(left, lowerTop, lowerWidth - envelopeWidth, lowerHeight);
  const Rect envelope(output.r() + gap, lowerTop, envelopeWidth, lowerHeight);
  SoundCard(cv, output, "Pad output");
  cv.textBox(FONT_CAP, Rect(output.r() - 80, output.y + 1, 70, 24), "384 ms", IcOn(Col.raised), ALIGN_RIGHT);
  if (output.h >= 45)
    drawPadWave(Rect(output.x + 7, output.y + 31, output.w - 14, output.h - 38));

  SoundCard(cv, envelope, "Pad envelope");
  const Rect power(envelope.r() - 31, envelope.y + 3, 24, 19);
  const bool on = patch.get(PS_PAD_ENV) != 0;
  if (!locked && p->learnOn)
    learnSpot(power, Plugin::PercTargetId(p->cur, padIndex, PS_PAD_ENV), "Pad envelope power", 0, 1);
  // Preserve old one-shot pad envelopes until the user edits them.
  auto modernize = [&]() {
    if (patch.get(PS_PAD_ADHSR) != 0) return;
    patch.set(PS_PAD_SUSTAIN, 0);
    patch.set(PS_PAD_RELEASE, 0);
    patch.set(PS_PAD_DC, 2 * patch.get(PS_PAD_CURVE) - 1);
    patch.set(PS_PAD_ADHSR, 1);
  };
  btnSkipOnce = true;
  if (iconBtn(HashId("sound.amp.power"), power, ICON_POWER, on, !locked, "Pad envelope power")) {
    if (!on && patch.get(PS_PAD_ADHSR) == 0) {
      // A previously bypassed legacy pad starts with the new envelope defaults.
      patch.set(PS_PAD_ADHSR, 1);
      patch.set(PS_PAD_SUSTAIN, 1);
      patch.set(PS_PAD_RELEASE, kPercParams[PS_PAD_RELEASE].initial);
      patch.set(PS_PAD_AC, 0); patch.set(PS_PAD_DC, 0); patch.set(PS_PAD_RC, 0);
    }
    patch.set(PS_PAD_ENV, on ? 0.f : 1.f);
  }
  static const int params[] = {PS_PAD_ATTACK, PS_PAD_DECAY, PS_PAD_HOLD, PS_PAD_SUSTAIN, PS_PAD_RELEASE};
  static const char* const labels[] = {"A", "D", "H", "S", "R"};
  static const float maxima[] = {10, 10, 60, 1, 15}, defaults[] = {0, 0, 4, 1, 0};
  static const float curves[] = {4, 4, 4, 1, 4};
  const int sliderTop = envelope.y + 32, sliderHeight = Max(20, envelope.h - 55);
  const int pitch = Max(12, (envelope.w - 48) / 5);
  for (int i = 0; i < 5; ++i) {
    const int parameter = params[i];
    float value = patch.get(parameter);
    if (patch.get(PS_PAD_ADHSR) == 0) {
      if (parameter == PS_PAD_SUSTAIN || parameter == PS_PAD_RELEASE) value = 0;
    }
    Rect r(envelope.x + 5 + i * pitch + (pitch - 12) / 2, sliderTop, 12, sliderHeight);
    if (!locked && p->learnOn)
      learnSpot(r, Plugin::PercTargetId(p->cur, padIndex, parameter), kPercParams[parameter].name, 0, maxima[i]);
    if (vslider(HashId("sound.pad.env.slider", i), r, &value, 0, maxima[i], defaults[i], curves[i],
                labels[i], i == 3 ? FmtPct3 : FmtSecs, !locked)) {
      modernize();
      patch.set(parameter, value);
    }
  }
  static const int shapes[] = {PS_PAD_AC, PS_PAD_DC, PS_PAD_RC};
  static const char* const shapeLabels[] = {"A-C", "D-C", "R-C"};
  const int cx = envelope.r() - 19, knobSize = Min(20, Max(12, sliderHeight / 5));
  for (int i = 0; i < 3; ++i) {
    float value = patch.get(shapes[i]);
    if (patch.get(PS_PAD_ADHSR) == 0 && shapes[i] == PS_PAD_DC)
      value = 2 * patch.get(PS_PAD_CURVE) - 1;
    if (knob(HashId("sound.pad.env.curve", i), cx,
             sliderTop + knobSize / 2 + i * Max(24, (sliderHeight - knobSize) / 3),
             knobSize, shapeLabels[i], &value, -1, 1, 0, true, FmtCurvePct, 1, !locked)) {
      modernize();
      patch.set(shapes[i], value);
    }
  }
}

bool App::drawPercDepth(u32 id, Rect hit, PercPatch& patch, int parameter, const char* name, bool enabled) {
  ModT target;
  target.percussion = &patch;
  target.dst = parameter;
  if (enabled) tContext(hit, target);
  if (modSel == MS_NONE) return false;

  if (enabled && tDrag(id, hit, target)) ui.hot = id;
  const float depth = patch.depth(kPercTransMod + modSel, parameter);
  const u32 ink = InkOn(Col.raised);
  cv.rrect(hit, 3, Col.raised);
  const Rect bar(hit.x + 3, hit.b() - 4, hit.w - 6, 3);
  const int centre = bar.x + bar.w / 2;
  const int x = centre + (int)lroundf(bar.w * .5f * depth);
  cv.fill(Rect(Min(x, centre), bar.y, abs(x - centre), bar.h), Col.accent);
  cv.fill(Rect(centre, bar.y - 1, 1, bar.h + 1), ink);
  cv.textBox(FONT_SMALL, hit, Str::fmt("%+.0f%%", depth * 100).c(), ink, ALIGN_CENTER);
  if (enabled && ui.mouseIn(hit))
    hint = Str::fmt("%s → %s: %+.0f%%. Drag to set depth. Double-click clears.", srcTipName(modSel), name, depth * 100);
  return true;
}

bool App::loadSynthBrowserPreset(PercPatch& patch, int factory, const char* userPath) {
  auto& pos = synthBrowser[Clamp(p->cur, 0, Plugin::kEngines - 1)][Clamp(p->selPad, 0, Engine::kPads - 1)];
  if (factory >= 0 && factory < kPercPresetCount) {
    PercPreset(patch, factory);
    pos.factory = factory;
    pos.userPath = "";
    pos.serial = p->stateSerial;
    p->setStatus(kPercPresets[factory]);
    return true;
  }
  if (!userPath || !*userPath) return false;
  Vec<u8> data;
  long long length = 0;
  if (ReadFileHead(userPath, data, 16384, &length) && length > 0 && length == data.n) {
    data.push(0);
    Plugin::AudioPause pause(p);
    if (PercLoadSynthPreset((const char*)data.d, patch)) {
      pos.factory = -1;
      pos.userPath = userPath;
      pos.serial = p->stateSerial;
      const char* name = PathFileName(userPath);
      const char* ext = strrchr(name, '.');
      p->setStatus(Str::fmt("Loaded synth preset %.*s", ext ? (int)(ext - name) : (int)strlen(name), name).c());
      return true;
    }
  }
  p->setStatus("Could not load the synth preset");
  return false;
}

void App::stepSynthPreset(PercPatch& patch, int direction) {
  auto& pos = synthBrowser[Clamp(p->cur, 0, Plugin::kEngines - 1)][Clamp(p->selPad, 0, Engine::kPads - 1)];
  if (pos.serial != p->stateSerial) {
    pos.serial = p->stateSerial;
    pos.factory = -1;
    pos.userPath = "";
  }
  // Recover the factory folder after loading a project with an unmodified patch.
  if (pos.factory < 0 && pos.userPath.empty()) {
    for (int i = 0; i < kPercPresetCount; ++i) {
      PercPatch candidate = patch;
      PercPreset(candidate, i);
      if (candidate.equals(patch)) { pos.factory = i; break; }
    }
  }
  if (pos.factory >= 0) {
    const char* category = PercPresetCategory(pos.factory);
    int first = -1, last = -1, next = -1;
    for (int i = 0; i < kPercPresetCount; ++i) {
      if (strcmp(PercPresetCategory(i), category)) continue;
      if (first < 0) first = i;
      last = i;
      if (direction > 0 && i > pos.factory && next < 0) next = i;
      if (direction < 0 && i < pos.factory) next = i;
    }
    if (next < 0) next = direction > 0 ? first : last;
    if (next >= 0) loadSynthBrowserPreset(patch, next, nullptr);
    return;
  }
  if (!pos.userPath.empty()) {
    Vec<DirEntry> files;
    const Str folder = HeistFolder("Synth Presets", false);
    if (!folder.empty()) ListFolder(folder.c(), files, ".heistsynth");
    int at = -1, count = 0;
    Vec<Str> paths;
    for (int i = 0; i < files.n; ++i) if (!files[i].dir && files[i].name.c()[0] != '.') {
      if (files[i].path == pos.userPath.c()) at = count;
      paths.push(files[i].path);
      ++count;
    }
    if (at >= 0 && count) {
      const Str path = paths[(at + direction + count) % count];
      loadSynthBrowserPreset(patch, -1, path.c());
      return;
    }
  }
  p->setStatus("Select a synth preset to choose its folder first");
}

void App::drawSynthPresets(Rect button, PercPatch& patch, bool locked) {
  Vec<Str> labels;
  Vec<const char*> items;
  if (in.pressed[0] && ui.mouseIn(button)) {
    constexpr int kUserPage = 160;
    const auto add = [&](const char* label, int action = -1) {
      labels.push(Str(label));
      synthPresetActions.push(action);
    };
    synthPresetActions.clear();
    synthPresetPaths.clear();
    add("Save preset...", -2);
    add(locked ? "!Import Tremor drum..." : "Import Tremor drum...", -3);
    add("-");
    add(locked ? ">!Factory" : ">Factory");
    static const char* const categories[] = {"Kicks", "Snares", "Hats", "Toms", "Cymbals", "Shakers",
                                             "Claps and percussion", "Bass and textures"};
    for (const char* category : categories) {
      add(Str::fmt(">%s", category).c());
      for (int i = 0; i < kPercPresetCount; ++i)
        if (!strcmp(PercPresetCategory(i), category)) add(kPercPresets[i], i);
      add("<");
    }
    add("<");
    add(locked ? ">!User" : ">User");
    Vec<DirEntry> files;
    const Str folder = HeistFolder("Synth Presets", false);
    if (!folder.empty()) ListFolder(folder.c(), files, ".heistsynth");
    for (int i = 0; i < files.n; ++i)
      if (!files[i].dir && files[i].name.c()[0] != '.') synthPresetPaths.push(files[i].path);
    if (!synthPresetPaths.n) add("!No saved presets");
    for (int start = 0; start < synthPresetPaths.n; start += kUserPage) {
      const int end = Min(synthPresetPaths.n, start + kUserPage);
      if (synthPresetPaths.n > kUserPage) add(Str::fmt(">Presets %d-%d", start + 1, end).c());
      for (int i = start; i < end; ++i) {
        const char* file = PathFileName(synthPresetPaths[i].c());
        const char* ext = strrchr(file, '.');
        // Quote names that could be interpreted as menu markup.
        const bool prefix = (unsigned char)file[0] < 32 || strchr("><!-=", file[0]) != nullptr;
        add(Str::fmt("%s%.*s", prefix ? " " : "", (int)(ext - file), file).c(), kPercPresetCount + i);
      }
      if (synthPresetPaths.n > kUserPage) add("<");
    }
    add("<");
    for (int i = 0; i < labels.n; ++i) items.push(labels[i].c());
  }
  const int picked = dropdown(HashId("perc.presets"), button, "Presets", items.d, items.n);
  Rect prev(button.r() + 2, button.y, 19, button.h), next(button.r() + 22, button.y, 19, button.h);
  if (iconBtn(HashId("perc.preset.prev"), prev, ICON_CHEVRON_LEFT, false, !locked, "Previous preset in this folder"))
    stepSynthPreset(patch, -1);
  if (iconBtn(HashId("perc.preset.next"), next, ICON_CHEVRON_RIGHT, false, !locked, "Next preset in this folder"))
    stepSynthPreset(patch, 1);
  if (picked < 0 || picked >= synthPresetActions.n) return;
  const int action = synthPresetActions[picked];
  if (action == -3 && !locked) {
    Str path;
    if (!fileDialog || !fileDialog(platform, false, "Import Tremor drum", "tremordrum", "", "", &path)) return;
    Vec<u8> data;
    long long length = 0;
    int routes = 0;
    if (ReadFileHead(path.c(), data, 1024 * 1024, &length) && length > 0 && length == data.n) {
      data.push(0);
      Plugin::AudioPause pause(p);
      if (PercImportTremorDrum((const char*)data.d, patch, &routes)) {
        patch.setSourceEnabled(true, true);
        p->setStatus(Str::fmt("Imported Tremor drum (%d modulation routes)", routes).c());
        return;
      }
    }
    p->setStatus("Could not import Tremor drum");
  } else if (action == -2) {
    synthPresetDraft = PercSaveSynthPreset(patch);
    renameTarget = kNameSynthPreset;
    renameBuf = "My Synth";
    renameSelAll = true;
    renameSelFor = renameTarget;
  } else if (!locked && action >= 0 && action < kPercPresetCount) {
    loadSynthBrowserPreset(patch, action, nullptr);
  } else if (!locked && action >= kPercPresetCount && action - kPercPresetCount < synthPresetPaths.n) {
    loadSynthBrowserPreset(patch, -1, synthPresetPaths[action - kPercPresetCount].c());
  }
}

// The Lab faceplate, adapted to the Sound page's theme and modulation workflow.
static void AftershockKnob(Canvas& cv, int x, int y, int size, float value, bool hot) {
  const float r = size * .5f, start = -2.35f, sweep = 4.7f;
  const u32 metal = MixColor(Col.raised, Col.text, .16f);
  const u32 dark = MixColor(Col.panel, 0xff000000, .65f);
  cv.circle(x + 1, y + 2, r + 1, dark);
  for (int i = 0; i <= 10; ++i) {
    const float a = start + sweep * i / 10;
    const float reach = r + (i % 5 == 0 ? 4 : 3);
    cv.line(x + sinf(a) * (r + 1), y - cosf(a) * (r + 1),
            x + sinf(a) * reach, y - cosf(a) * reach, 1, MixColor(Col.text, Col.panel, .35f));
  }
  cv.circle(x, y, r, dark);
  cv.circle(x, y - 1, r - 1, MixColor(metal, Col.text, .38f));
  cv.circle(x, y, r - 2, metal);
  for (int i = 0; i < 24; ++i) {
    const float a = i * 6.2831853f / 24;
    cv.line(x + sinf(a) * (r - 3), y + cosf(a) * (r - 3),
            x + sinf(a) * (r - 5), y + cosf(a) * (r - 5), 1,
            MixColor(metal, i < 12 ? Col.text : dark, .32f));
  }
  for (int i = 0; i < 3; ++i)
    cv.circle(x, y - i * .4f, r - 5 - i * .5f, MixColor(metal, dark, .12f + i * .06f));
  const float a = start + sweep * Clamp(value, 0.f, 1.f);
  cv.line(x + sinf(a) * r * .25f, y - cosf(a) * r * .25f,
          x + sinf(a) * (r - 3), y - cosf(a) * (r - 3), hot ? 2.5f : 2, Col.accent);
}

static const char* AftershockLabel(int p) {
  switch (p) {
    case PS_PITCH: return "Pitch"; case PS_FINE: return "Fine"; case PS_SHAPE: return "Shape";
    case PS_WIDTH: return "PWM"; case PS_SYNC: return "Sync"; case PS_FM: return "FM";
    case PS_PHASE: return "Phase"; case PS_SPECTRUM: return "Mode"; case PS_PEAK_PART: return "Peak";
    case PS_DAMP: return "Decay"; case PS_CLOUD: return "Osc"; case PS_SUB_OCT: return "Oct";
    case PS_NOISE_TONE: return "Tone"; case PS_NOISE_BW: return "Width";
    case PS_PRE_MODE: case PS_POST_MODE: case PS_MODEL: case PS_FILTER: return "Mode";
    case PS_PRE: case PS_POST: case PS_FILTER_DRIVE: return "Drive";
    case PS_CUTOFF: return "Cutoff"; case PS_RESO: return "Res";
    case PS_AMP_A: case PS_FAST_A: case PS_SLOW_A: return "A";
    case PS_AMP_H: case PS_FAST_H: case PS_SLOW_H: return "H";
    case PS_AMP_D: case PS_FAST_D: case PS_SLOW_D: return "D";
    case PS_AMP_C: case PS_FAST_C: case PS_SLOW_C: return "Curve";
    case PS_AMP_V: case PS_FAST_V: case PS_SLOW_V: return "Vel";
    case PS_LFO1_RATE: case PS_LFO2_RATE: case PS_SH_RATE: return "Rate";
    case PS_LFO1_WAVE: case PS_LFO2_WAVE: return "Wave";
    case PS_LFO1_PHASE: case PS_LFO2_PHASE: return "Phase";
    case PS_LFO1_SYNC: case PS_LFO2_SYNC: case PS_SH_SYNC: return "Sync";
    case PS_LFO1_FREE: case PS_LFO2_FREE: return "Free";
    case PS_LFO1_UNI: case PS_LFO2_UNI: return "Uni";
    case PS_SH_SLEW: return "Slew"; case PS_INTERVAL: return "Time";
    case PS_REPEATS: return "Rpts"; case PS_QUALITY: return "OS";
    case PS_LEVEL: return "Level"; case PS_PAN: return "Pan";
    case PS_NOISE: return "Noise"; case PS_SUB: return "Sub"; case PS_STEREO: return "Stereo";
    case PS_ROLL: return "Roll"; case PS_SPACE: return "Space";
    default:
      if (p >= PS_PART_PITCH && p < PS_PART_GAIN) return "Pitch";
      if (p >= PS_PART_GAIN && p < PS_PART_DAMP) return "Level";
      if (p >= PS_PART_DAMP && p < PS_PART_PHASE) return "Damp";
      if (p >= PS_PART_PHASE && p < PS_SAMPLE_PAN) return "Phase";
      return kPercParams[p].name;
  }
}

#include "app_aftershock.inc"

void App::drawPercussion(Rect box) {
  const int padIndex = Clamp(p->selPad, 0, Engine::kPads - 1);
  Pad& pad = p->E().pads[padIndex];
  auto& patch = pad.percussion;
  const bool locked = pad.p.dlock != 0;
  cv.fill(box, Col.panel);
  const int x = box.x + 6, width = box.w - 12;
  const bool inlineTools = box.w >= 852;
  const int toolbar = inlineTools ? box.y - SOUND_HEADER_H + 3 : box.y + 4;
  const int toolsX = inlineTools ? box.x + 355 : x;
  const int toolsRight = box.r() - (inlineTools ? 271 : 9);
  if (width < 100 || box.h < 55) return;

  // Modulation sources are selected from the internal and global source strips.
  if (!inlineTools) cv.fill(Rect(x, toolbar - 2, width, 26), Col.panel2);
  const bool narrow = width < 470;
  drawSynthPresets(Rect(toolsX + 3, toolbar, narrow ? 73 : 93, 19), patch, locked);
  auto button = [&](u32 id, Rect r, const char* name, bool on) {
    btnSkipOnce = true;
    return btn(id, r, name, on, true, nullptr, FONT_CAP);
  };
  if (button(HashId("perc.face.learn"), Rect(toolsRight - 54, toolbar, 54, 19), "Learn", p->learnOn)) {
    p->learnOn = !p->learnOn; AtomicStore(&p->learnTarget, -1);
  }

  const int viewTop = inlineTools ? box.y + 3 : toolbar + 28;
  const Rect view(x, viewTop, width, Max(1, box.b() - viewTop - 5));
  const int minimumW = percDetail < 0 ? 880 : 485;
  const int minimumH = percDetail < 0 ? 292 : 194;
  const int gutterY = view.h < minimumH + 4 + (view.w < minimumW + 4 ? 8 : 0) ? 8 : 0;
  const int gutterX = view.w < minimumW + 4 + gutterY ? 8 : 0;
  const Rect content(view.x, view.y, view.w - gutterY, view.h - gutterX);
  const int faceW = Max(minimumW, content.w - 4), faceH = Max(minimumH, content.h - 4);
  const int maxX = faceW - content.w + 4, maxY = faceH - content.h + 4;
  percFaceScrollX = Clamp(percFaceScrollX, 0, maxX);
  percFaceScrollY = Clamp(percFaceScrollY, 0, maxY);
  const int fx = view.x + 2 - percFaceScrollX, fy = view.y + 2 - percFaceScrollY;
  const Rect previousClip = ui.hitClip;
  ui.hitClip = previousClip.w < 0 ? content : content.intersect(previousClip);
  const u32 face = MixColor(Col.panel2, Col.panel, .35f);
  const u32 rule = SoundOutline(face), ink = IcOn(face);
  cv.pushClip(content);
  if (percDetail >= 0) {
    cv.fill(Rect(fx, fy, faceW, faceH), face);
    cv.fill(Rect(fx, fy, 3, faceH), Col.accent);
    cv.fill(Rect(fx + faceW - 3, fy, 3, faceH), rule);
  }

  static const char* const onOff[] = {"Off", "On"};
  static const char* const spectra[] = {"Membrane", "Cluster", "Harmonic"};
  static const char* const drives[] = {"Off", "Diode", "OTA", "Op-amp", "Half", "Fold", "Clip", "Biased"};
  static const char* const filters[] = {"Bypass", "LP 12", "LP 24", "HP 12", "HP 24", "BP", "Notch", "Peak", "Low+Band", "High+Band"};
  static const char* const waves[] = {"Sine", "Triangle", "Rise", "Fall", "Square"};
  static const char* const octaves[] = {"-1 oct", "-2 oct", "-3 oct"};
  static const char* const quality[] = {"Auto", "1x", "2x", "4x"};
  static const char* const models[] = {"Clean", "Fat"};
  auto control = [&](Rect tile, int parameter) {
    const auto& d = kPercParams[parameter];
    const int cx = tile.x + tile.w / 2, cy = tile.y + (tile.h - 14) / 2 + 3;
    const int size = Min(38, Min(tile.w - 10, tile.h - 32));
    if (size < 16 || !view.contains(cx, cy)) return;
    const Rect hit(cx - size / 2 - 2, cy - size / 2 - 2, size + 4, size + 4);
    const u32 id = HashId("perc.face.control", parameter);
    float v = patch.toUnit(parameter, patch.get(parameter));
    if (!locked && p->learnOn && percSource < 0 && modSel == MS_NONE)
      learnSpot(hit, Plugin::PercTargetId(p->cur, padIndex, parameter), d.name, 0, 1);
    if (drawPercDepth(id, hit, patch, parameter, d.name, !locked)) {
      // Shared TransMod depth is handled by the normal destination control.
    } else if (percSource >= 0) {
      float depth = patch.depth(percSource, parameter);
      const bool tight = ui.knobTight, noMenu = ui.knobNoMenu;
      ui.knobTight = ui.knobNoMenu = true;
      if (!locked && ui.knob(HashId("perc.face.depth", parameter), cx, cy, nullptr, &depth,
                              -1, 1, 0, true, FmtPct, 1, size))
        patch.setRoute(percSource, parameter, depth);
      ui.knobTight = tight; ui.knobNoMenu = noMenu;
      AftershockKnob(cv, cx, cy, size, (depth + 1) * .5f, ui.mouseIn(hit));
    } else if (d.option && parameter != PS_REPEATS) {
      const char* const* names = onOff;
      if (parameter == PS_SPECTRUM) names = spectra;
      else if (parameter == PS_SUB_OCT) names = octaves;
      else if (parameter == PS_PRE_MODE || parameter == PS_POST_MODE) names = drives;
      else if (parameter == PS_FILTER) names = filters;
      else if (parameter == PS_MODEL) names = models;
      else if (parameter == PS_LFO1_WAVE || parameter == PS_LFO2_WAVE) names = waves;
      else if (parameter == PS_QUALITY) names = quality;
      const int current = Clamp((int)(patch.get(parameter) - d.lo), 0, (int)(d.hi - d.lo));
      const Rect r(tile.x + 1, cy - 9, tile.w - 2, 19);
      const int choice = dropdown(id, r, names[current], names, (int)(d.hi - d.lo + 1), !locked, d.name);
      // The full names remain in the menu. Compact captions keep the faceplate readable.
      static const char* const filterShort[] = {"Off", "LP12", "LP24", "HP12", "HP24", "BP", "Not", "Pk", "L+B", "H+B"};
      static const char* const driveShort[] = {"Off", "Dio", "OTA", "Op", "Half", "Fold", "Clip", "Bias"};
      static const char* const waveShort[] = {"Sin", "Tri", "Rise", "Fall", "Sqr"};
      static const char* const spectrumShort[] = {"Mem", "Clus", "Harm"};
      static const char* const octaveShort[] = {"-1", "-2", "-3"};
      static const char* const qualityShort[] = {"A", "1x", "2x", "4x"};
      const char* caption = names == filters ? filterShort[current] :
        names == drives ? driveShort[current] : names == waves ? waveShort[current] :
        names == spectra ? spectrumShort[current] : names == octaves ? octaveShort[current] :
        names == quality ? qualityShort[current] : names[current];
      cv.fill(Rect(r.x, r.y + 2, r.w, r.h - 4), Col.panel2);
      cv.rrectStroke(r, 2, 1, rule);
      cv.textBox(FONT_CAP, Rect(r.x + 1, r.y, r.w - 6, r.h), caption, ink, ALIGN_CENTER);
      SmallDownTri(cv, r.r() - 7, r.y + r.h / 2 - 2, ink);
      if (choice >= 0) patch.set(parameter, d.lo + choice);
    } else {
      const bool tight = ui.knobTight, noMenu = ui.knobNoMenu;
      ui.knobTight = ui.knobNoMenu = true;
      if (parameter == PS_REPEATS) {
        int count = (int)patch.get(parameter);
        const Rect r(tile.x + 1, cy - 9, tile.w - 2, 19);
        if (!locked) {
          if (ui.stepper(id, r, &count, 0, 12, FormatPercRepeat)) patch.set(parameter, (float)count);
        } else cv.textBox(FONT_CAP, r, Str::fmt("%d", count).c(), ink, ALIGN_CENTER);
      } else {
        if (!locked && ui.knob(id, cx, cy, nullptr, &v, 0, 1, patch.toUnit(parameter, d.initial),
                                d.lo < 0, FmtPct, 1, size))
          patch.set(parameter, patch.fromUnit(parameter, v));
        AftershockKnob(cv, cx, cy, size, v, ui.mouseIn(hit));
      }
      ui.knobTight = tight; ui.knobNoMenu = noMenu;
    }
    cv.pushClip(Rect(tile.x, tile.y, tile.w, tile.h));
    cv.textBox(FONT_CAP, Rect(tile.x, tile.b() - 15, tile.w, 14), AftershockLabel(parameter), ink, ALIGN_CENTER);
    cv.popClip();
    if (ui.mouseIn(hit)) {
      percSliderParam = &d;
      percSliderImported = patch.get(PS_TREMOR_FADERS) != 0;
      percSliderSync = (parameter == PS_LFO1_RATE && patch.get(PS_LFO1_SYNC)) ||
                       (parameter == PS_LFO2_RATE && patch.get(PS_LFO2_SYNC)) ||
                       (parameter == PS_SH_RATE && patch.get(PS_SH_SYNC));
      char value[32]; FormatPercSlider(patch.toUnit(parameter, patch.get(parameter)), value);
      hint = Str::fmt("%s · %s", d.name, value).c();
    }
  };

  if (percDetail < 0) {
    drawAftershockFace(Rect(fx, fy, faceW, faceH), patch, padIndex, locked);
    if (percDetail >= 0) { percFaceScrollX = percFaceScrollY = 0; firstFrame = true; }
  } else if (percDetail == 11) {
    const int top = fy + 5;
    if (button(HashId("perc.controls.back"), Rect(fx + 9, top, 105, 21), "Back to Main", true)) {
      percDetail = -1; firstFrame = true;
    }
    cv.textBox(FONT_BOLD, Rect(fx + 123, top, 240, 21), "Aftershock Controls", ink);
    for (int j = 0; j < 4; ++j) {
      const Rect tile(fx + 14 + j * (faceW - 28) / 4, top + 28, (faceW - 28) / 4, faceH / 2 - 30);
      const int cx = tile.x + tile.w / 2, cy = tile.y + (tile.h - 16) / 2;
      const int size = Clamp(Min(tile.w - 8, tile.h - 20), 16, 38);
      float v = patch.get(PS_AS_MACRO1 + j);
      const bool tight = ui.knobTight, noMenu = ui.knobNoMenu;
      ui.knobTight = ui.knobNoMenu = true;
      if (!locked && ui.knob(HashId("perc.controls.knob", j), cx, cy, nullptr, &v, 0, 1, .5f, false, FmtPct, 1, size))
        patch.set(PS_AS_MACRO1 + j, v);
      ui.knobTight = tight; ui.knobNoMenu = noMenu;
      AftershockKnob(cv, cx, cy, size, v, ui.mouseIn(Rect(cx - size / 2, cy - size / 2, size, size)));
      cv.textBox(FONT_CAP, Rect(tile.x, tile.b() - 15, tile.w, 15), Str::fmt("Control %d", j + 1).c(), ink, ALIGN_CENTER);
      const Rect graphButton(tile.x + 3, fy + faceH / 2 + 12, tile.w - 6, 24);
      if (button(HashId("perc.controls.graph", j), graphButton, Str::fmt("Graph %d", j + 1).c(), percSource == kPercGraph1 + j)) {
        percSource = kPercGraph1 + j; modSel = MS_NONE; percDetail = -1; firstFrame = true;
      }
      const PercGraph graph = patch.getGraph(j);
      const Rect display(tile.x + 3, graphButton.b() + 4, tile.w - 6, Max(12, faceH / 2 - 46));
      cv.fill(display, SoundGraphBackground());
      if (graph.length) for (int k = 0; k < graph.length; ++k) {
        const int x = display.x + k * display.w / graph.length;
        const int r = display.x + (k + 1) * display.w / graph.length;
        const int h = graph.value[k] * display.h / 127;
        if (h) cv.fill(Rect(x, display.b() - h, Max(1, r - x - 1), h), Col.accent);
      }
    }
  } else if (percDetail == 9 || percDetail == 10) {
    const int lfo = percDetail - 9;
    auto& glfo = p->engs[p->cur].percussionGlfo;
    const bool importedGlfo = AtomicLoad(&glfo.imported) != 0;
    const int top = fy + 5;
    if (button(HashId("perc.glfo.back"), Rect(fx + 9, top, 105, 21), "Back to Main", true)) {
      percDetail = -1; firstFrame = true;
    }
    cv.textBox(FONT_BOLD, Rect(fx + 123, top, 200, 21), lfo ? "Global LFO 2" : "Global LFO 1", ink);
    const char* labels[] = {"Rate", "Shape", "Phase"};
    for (int j = 0; j < 3; ++j) {
      const Rect tile(fx + 14 + j * (faceW - 28) / 4, top + 28, (faceW - 28) / 4, faceH / 2 - 30);
      const int cx = tile.x + tile.w / 2, cy = tile.y + (tile.h - 16) / 2;
      const int size = Clamp(Min(tile.w - 8, tile.h - 20), 16, 38);
      float v = j == 0 ? (importedGlfo ? PercTremorToUnit(PS_LFO1_RATE, glfo.get(lfo,j)) : logf(glfo.get(lfo, j) / .01f) / logf(128.f / .01f))
                       : j == 1 ? glfo.get(lfo, j) / 4 : glfo.get(lfo, j);
      const bool tight = ui.knobTight, noMenu = ui.knobNoMenu;
      ui.knobTight = ui.knobNoMenu = true;
      if (!locked && ui.knob(HashId("perc.glfo.knob", lfo * 4 + j), cx, cy, nullptr, &v,
                             0, 1, j == 0 ? logf(100.f) / logf(12800.f) : 0, false, FmtPct, 1, size))
        glfo.set(lfo, j, j == 0 ? (importedGlfo ? PercTremorFromUnit(PS_LFO1_RATE, v) : .01f * powf(12800.f, v)) : j == 1 ? 4 * v : v);
      ui.knobTight = tight; ui.knobNoMenu = noMenu;
      AftershockKnob(cv, cx, cy, size, v, ui.mouseIn(Rect(cx - size / 2, cy - size / 2, size, size)));
      cv.textBox(FONT_CAP, Rect(tile.x, tile.b() - 15, tile.w, 15), labels[j], ink, ALIGN_CENTER);
    }
    const Rect sync(fx + 14 + 3 * (faceW - 28) / 4, top + 42, (faceW - 28) / 4 - 4, 23);
    if (button(HashId("perc.glfo.sync", lfo), sync, "Sync", glfo.get(lfo, 3) != 0) && !locked)
      glfo.set(lfo, 3, glfo.get(lfo, 3) == 0);
    if (ui.mouseIn(sync)) hint = "Sync rate to host tempo";
    const Rect graph(fx + 16, fy + faceH / 2 + 5, faceW - 32, faceH / 2 - 14);
    const u32 bg = SoundGraphBackground(), edge = SoundOutline(bg), trace = MixColor(Col.accent, InkOn(bg), .2f);
    cv.fill(graph, bg); cv.frame(graph, edge);
    const Rect g = graph.inset(8);
    cv.hline(g.x, g.r(), g.y + g.h / 2, edge);
    auto Y = [&](float t) { return g.y + g.h * (.5f - .43f * (importedGlfo ? PercImportedLfoShape : PercLfoShape)(t + glfo.get(lfo, 2), glfo.get(lfo, 1))); };
    float y = Y(0);
    for (int j = 1; j <= 120; ++j) {
      const float yy = Y(2.f * j / 120);
      cv.line(g.x + g.w * (j - 1) / 120, y, g.x + g.w * j / 120, yy, 1.7f, trace); y = yy;
    }
  } else {
    static const char* const titles[] = {"Amp envelope", "Fast envelope", "Slow envelope", "LFO 1", "LFO 2", "S+H",
                                         "Oscillator", "Harmonics"};
    const int detail = Clamp(percDetail, 0, 7);
    const int top = fy + 5;
    if (button(HashId("perc.face.back"), Rect(fx + 9, top, 105, 21), "Back to Main", true)) { percDetail = -1; firstFrame = true; }
    cv.textBox(FONT_BOLD, Rect(fx + 122, top, 180, 21), titles[detail], ink);
    const int first = detail < 3 ? PS_AMP_A + detail * 5 : detail < 5 ? PS_LFO1_RATE + (detail - 3) * 6 :
      detail == 5 ? PS_SH_RATE : detail == 6 ? PS_PITCH : PS_SPECTRUM;
    const int count = detail < 3 ? 5 : detail < 5 ? 6 : detail == 5 ? 3 : detail == 6 ? 7 : 5;
    const int knobTop = top + 25, knobH = faceH / 2 - 25;
    for (int j = 0; j < count; ++j) {
      const int left = fx + 10 + j * (faceW - 20) / count;
      const int right = fx + 10 + (j + 1) * (faceW - 20) / count;
      const int parameter = first + j;
      control(Rect(left, knobTop, right - left, knobH), parameter);
    }
    const Rect graph(fx + 16, fy + faceH / 2 + 5, faceW - 32, faceH / 2 - 14);
    const u32 bg = SoundGraphBackground(), edge = SoundOutline(bg);
    cv.fill(graph, bg); cv.frame(graph, edge);
    const Rect g = graph.inset(8);
    for (int j = 1; j < 4; ++j) {
      cv.vline(g.x + g.w * j / 4, g.y, g.b(), MixColor(bg, edge, .5f));
      cv.hline(g.x, g.r(), g.y + g.h * j / 4, MixColor(bg, edge, .5f));
    }
    const u32 trace = MixColor(Col.accent, InkOn(bg), .2f);
    auto handle = [&](int parameter, float hx, float hy, bool vertical, float span) {
      const int xx = (int)lroundf(hx), yy = (int)lroundf(hy);
      const Rect hit(xx - 6, yy - 6, 13, 13);
      const u32 id = HashId("perc.face.handle", parameter);
      if (!locked && percSource < 0 && modSel == MS_NONE) {
        if (ui.mouseIn(hit) && in.pressed[0]) {
          ui.active = id; percGraphDrag = {id, in.mx, in.my, patch.get(parameter), span};
        }
        if (ui.active == id && percGraphDrag.id == id) {
          if (!in.down[0]) { ui.active = 0; percGraphDrag.id = 0; }
          else {
            const float delta = vertical ? float(percGraphDrag.y - in.my) / Max(1, g.h)
                                         : float(in.mx - percGraphDrag.x) / Max(1, g.w);
            const float value = span > 0 ? percGraphDrag.value + delta * percGraphDrag.span
              : patch.fromUnit(parameter, Clamp(patch.toUnit(parameter, percGraphDrag.value) + delta, 0.f, 1.f));
            patch.set(parameter, value);
          }
        }
      }
      cv.circle(hx, hy, 5, edge); cv.circle(hx, hy, 3.5f, trace);
      if (ui.mouseIn(hit)) hint = Str::fmt("%s · drag %s", kPercParams[parameter].name, vertical ? "vertically" : "horizontally").c();
    };
    if (detail < 3) {
      const float a = patch.get(first), h = patch.get(first + 1), d = patch.get(first + 2), c = patch.get(first + 3);
      float span = Max(.001f, (a + h + d) * 1.18f);
      if (percGraphDrag.id && ui.active == percGraphDrag.id && percGraphDrag.span > 0) span = percGraphDrag.span;
      auto X = [&](float t) { return g.x + Clamp(t / span, 0.f, 1.f) * g.w; };
      auto Y = [&](float v) { return g.b() - Clamp(v, 0.f, 1.f) * g.h; };
      float lx = X(0), ly = Y(0);
      for (int j = 1; j <= 100; ++j) {
        const float t = span * j / 100, xx = X(t), yy = Y((patch.get(PS_TREMOR_FADERS) ? PercTremorEnvelope : PercEnvelope)(t, a, h, d, c));
        cv.line(lx, ly, xx, yy, 1.7f, trace); lx = xx; ly = yy;
      }
      handle(first, X(a), Y(1) + 1, false, span);
      handle(first + 1, X(a + h), Y(1) + 14, false, span);
      handle(first + 2, X(a + h + d), Y(0) - 1, false, span);
      handle(first + 3, X(a + h + d * .5f), Y((patch.get(PS_TREMOR_FADERS) ? PercTremorEnvelope : PercEnvelope)(a + h + d * .5f, a, h, d, c)), true, span);
    } else if (detail < 5) {
      const float phase = patch.get(first + 2);
      const float wave = patch.get(first + 1);
      auto Y = [&](float t) { return g.b() - (.5f + .5f * (patch.get(PS_TREMOR_FADERS) ? PercImportedLfoShape : PercLfoShape)(t, wave)) * g.h; };
      float lx = g.x, ly = Y(phase);
      for (int j = 1; j <= 100; ++j) {
        const float xx = g.x + g.w * j / 100.f, yy = Y(phase + 2.f * j / 100);
        cv.line(lx, ly, xx, yy, 1.7f, trace); lx = xx; ly = yy;
      }
      handle(first + 2, g.x + phase * g.w, g.y + 2, false, 0);
    } else if (detail == 5) {
      const float rate = patch.toUnit(PS_SH_RATE, patch.get(PS_SH_RATE));
      const float slew = patch.toUnit(PS_SH_SLEW, patch.get(PS_SH_SLEW));
      const int steps = 4 + (int)(rate * 8);
      unsigned seed = 1987;
      float lx = g.x, ly = g.y + g.h * .5f;
      for (int j = 0; j < steps; ++j) {
        seed = seed * 1664525u + 1013904223u;
        const float yy = g.y + g.h * (.1f + .8f * ((seed >> 8) & 65535) / 65535.f);
        const float next = g.x + g.w * (j + 1) / float(steps);
        const float ramp = lx + (next - lx) * slew * .85f;
        cv.line(lx, ly, ramp, yy, 1.7f, trace); cv.line(ramp, yy, next, yy, 1.7f, trace);
        lx = next; ly = yy;
      }
      handle(PS_SH_RATE, g.x + rate * g.w, g.y + 2, false, 0);
      handle(PS_SH_SLEW, g.x + g.w * .5f, g.b() - slew * g.h, true, 0);
    } else if (detail == 7) {
      float ratios[8], weights[8], rates[8];
      PercSpectrum((int)patch.get(PS_SPECTRUM), patch.get(PS_PEAK_PART), patch.get(PS_ROLL),
                   patch.get(PS_SPACE), patch.get(PS_DAMP), ratios, weights, rates);
      float maximum = 1e-8f;
      for (int j = 0; j < 8; ++j) {

        maximum = Max(maximum, weights[j]);
      }
      for (int j = 0; j < 8; ++j) {
        const Rect cell(g.x + j * g.w / 8, g.y, (j + 1) * g.w / 8 - j * g.w / 8, g.h);
        const int h = (int)(Max(0.f, weights[j] / maximum) * (cell.h - 19));
        cv.fill(Rect(cell.x + 4, cell.b() - 18 - h, cell.w - 8, h), trace);
        cv.textBox(FONT_CAP, Rect(cell.x, cell.b() - 17, cell.w, 16), Str::fmt("%d", j + 1).c(), InkOn(bg), ALIGN_CENTER);
        if (!locked && percSource < 0 && modSel == MS_NONE && ui.mouseIn(cell) && in.pressed[0])
          patch.set(PS_PEAK_PART, j / 7.f);
      }
    } else {
      const float cycles = 1.f;
      const float level = 1.f;
      const float phase = patch.get(PS_PHASE);
      auto Y = [&](float t) {
        return g.y + g.h * .5f - PercOscillatorShape(t, patch.get(PS_SHAPE), patch.get(PS_WIDTH), patch.get(PS_TREMOR_FADERS) != 0) * g.h * .35f * level;
      };
      float lx = g.x, ly = Y(phase);
      for (int j = 1; j <= 120; ++j) {
        const float xx = g.x + g.w * j / 120.f, yy = Y(phase + cycles * j / 120.f);
        cv.line(lx, ly, xx, yy, 1.7f, trace); lx = xx; ly = yy;
      }
    }
  }
  cv.popClip();
  ui.hitClip = previousClip;
  auto scrollBar = [&](Rect track, int& offset, int limit, bool vertical, u32 id) {
    if (!limit) return;
    const int length = vertical ? track.h : track.w;
    const int thumb = Max(10, length * length / (length + limit));
    const int travel = Max(1, length - thumb);
    const int at = travel * offset / limit;
    cv.fill(track, Col.panel2);
    cv.fill(vertical ? Rect(track.x, track.y + at, track.w, thumb)
                     : Rect(track.x + at, track.y, thumb, track.h), rule);
    if (ui.mouseIn(track) && in.pressed[0]) ui.active = id;
    if (ui.active == id) {
      if (!in.down[0]) ui.active = 0;
      else {
        const int pointer = vertical ? in.my - track.y : in.mx - track.x;
        offset = Clamp((pointer - thumb / 2) * limit / travel, 0, limit);
      }
    }
  };
  if (maxX) scrollBar(Rect(view.x + 3, view.b() - 6, content.w - 6, 5), percFaceScrollX, maxX, false, HashId("perc.face.scrollx"));
  if (maxY) scrollBar(Rect(view.r() - 6, view.y + 2, 5, content.h - 4), percFaceScrollY, maxY, true, HashId("perc.face.scrolly"));
  if (ui.mouseIn(view) && !ui.active) {
    if (maxX && in.hwheel) percFaceScrollX = Clamp(percFaceScrollX + (int)(in.scrollX() * 40), 0, maxX);
    if (in.wheel && !ui.hot) {
      if (maxY && !in.shift) percFaceScrollY = Clamp(percFaceScrollY - (int)(in.scrollY() * 32), 0, maxY);
      else if (maxX) percFaceScrollX = Clamp(percFaceScrollX - (int)(in.scrollY() * 40), 0, maxX);
    }
  }
}
