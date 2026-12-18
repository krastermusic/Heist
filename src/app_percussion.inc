#include <initializer_list>

static const PercParam* percSliderParam = nullptr;
static bool percSliderSync = false;
static void FormatPercRepeat(int v, char* out) { snprintf(out, 32, "%d", v); }

static void FormatPercSlider(float v, char* out) {
  const int i = int(percSliderParam - kPercParams);
  v = PercFromUnit(i, v);
  const char* unit = percSliderParam->unit;
  if (percSliderSync) { snprintf(out, 32, "%.3g cycles/beat", PercClockRate(v, true, 60.f)); return; }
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
  if (iconBtn(HashId(mixer ? "layer.source.power" : "sound.power", synth ? 1 : 0), button, ICON_POWER, enabled, !pad.p.dlock, name))
    pad.percussion.setSourceEnabled(synth, !enabled);
}

void App::drawSoundHeader(Rect header) {
  const int index = Clamp(p->selPad, 0, Engine::kPads - 1);
  Pad& pad = p->E().pads[index];
  cv.fill(header, Col.panel2);
  cv.fill(Rect(header.x, header.b() - 1, header.w, 1), Col.line);
  cv.textBox(FONT_BOLD, Rect(header.x + 9, header.y, 52, header.h), "Sound", IcOn(Col.panel2));
  auto tab = [&](int type, int offset, int width, const char* name, const char* tip) {
    const Rect r(header.x + offset, header.y + 3, width, 19);
    btnSkipOnce = true;
    if (btn(HashId("sound.tab", type), r, name, false, true, tip)) soundTab = type;
    if (soundTab == type) cv.fill(Rect(r.x + 3, r.b() - 2, r.w - 6, 2), Col.accent);
  };
  tab(SOUND_MIX, 62, 52, "Mix", "Balance, level, pan and pad amp envelope");
  tab(SOUND_SAMPLES, 122, 75, "Samples", "Edit the selected sample layer");
  drawSoundPower(Rect(header.x + 201, header.y + 3, 25, 19), false);
  tab(SOUND_SYNTH, 231, 62, "Synth", "Edit the synth patch");
  drawSoundPower(Rect(header.x + 297, header.y + 3, 25, 19), true);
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
      float knobValue = PercToUnit(parameter, v);
      if (ui.knob(id, cx, cy, nullptr, &knobValue, 0.f, 1.f, PercToUnit(parameter, param.initial), bipolar, FmtPct, 1.f, size)) {
        v = PercFromUnit(parameter, knobValue);
        patch.set(parameter, v);
      }
      ui.knobTight = tight;
      ui.knobNoMenu = noMenu;
    } else {
      KnobLook(cv, (float)cx, (float)cy, size, PercToUnit(parameter, v), bipolar ? .5f : 0.f, false, false, false);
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
  SoundCard(cv, synth, "Synth");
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
  const Rect bar(hit.x + 2, hit.b() - 3, hit.w - 4, 2);
  const int centre = bar.x + bar.w / 2;
  const int x = centre + (int)lroundf(bar.w * .5f * depth);
  cv.fill(Rect(Min(x, centre), bar.y, abs(x - centre), bar.h), MixColor(Col.accent, ink, .25f));
  cv.textBox(FONT_SMALL, hit, Str::fmt("%+.0f%%", depth * 100).c(), ink, ALIGN_CENTER);
  if (enabled && ui.mouseIn(hit))
    hint = Str::fmt("%s → %s: %+.0f%%. Drag to set depth. Double-click clears.", srcTipName(modSel), name, depth * 100);
  return true;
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
    add("-");
    add(locked ? ">!Factory" : ">Factory");
    for (int i = 0; i < kPercPresetCount; ++i) add(kPercPresets[i], i);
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
  if (picked < 0 || picked >= synthPresetActions.n) return;
  const int action = synthPresetActions[picked];
  if (action == -2) {
    synthPresetDraft = PercSaveSynthPreset(patch);
    renameTarget = kNameSynthPreset;
    renameBuf = "My Synth";
    renameSelAll = true;
    renameSelFor = renameTarget;
  } else if (locked) {
    return;
  } else if (action >= 0 && action < kPercPresetCount) {
    PercPreset(patch, action);
    p->setStatus(kPercPresets[action]);
  } else if (action >= kPercPresetCount && action - kPercPresetCount < synthPresetPaths.n) {
    const Str& file = synthPresetPaths[action - kPercPresetCount];
    Vec<u8> data;
    long long length = 0;
    if (ReadFileHead(file.c(), data, 16384, &length) && length > 0 && length == data.n) {
      data.push(0);
      Plugin::AudioPause pause(p);
      if (PercLoadSynthPreset((const char*)data.d, patch)) {
        const char* name = PathFileName(file.c());
        p->setStatus(Str::fmt("Loaded synth preset %.*s", (int)(strrchr(name, '.') - name), name).c());
        return;
      }
    }
    p->setStatus("Could not load the synth preset");
  }
}

void App::drawPercussion(Rect box) {
  const int padIndex = Clamp(p->selPad, 0, Engine::kPads - 1);
  Pad& pad = p->E().pads[padIndex];
  auto& patch = pad.percussion;
  const bool locked = pad.p.dlock != 0;
  const auto& monitor = p->E().percussionMonitor;
  const bool sounding = AtomicLoad(&monitor.pad) == padIndex;
  cv.fill(box, Col.panel);
  auto panelButton = [&](u32 id, Rect r, const char* text, bool on = false, const char* tip = nullptr) {
    btnSkipOnce = true;
    return btn(id, r, text, on, true, tip);
  };
  const int x = box.x + 6, y = box.y + 5, width = box.w - 12;
  static const char* const tabs[] = {"Oscillator", "Noise & Mix", "Drive & Filter", "Envelopes", "LFO & S+H", "Trigger", "Partials"};
  static const char* const shortTabs[] = {"Osc", "Mix", "Filter", "Env", "LFO", "Trigger", "Partials"};
  const bool compact = width < 610;
  const int tabW = width / int(sizeof tabs / sizeof *tabs);
  for (int i = 0; i < int(sizeof tabs / sizeof *tabs); ++i)
    if (panelButton(HashId("perc.page", i), Rect(x + i * tabW, y, tabW - 3, 22), (compact ? shortTabs : tabs)[i], percPage == i))
      percPage = i;

  const int toolsY = y + 29;
  cv.fill(Rect(x, toolsY - 2, width, 25), Col.panel2);
  drawSynthPresets(Rect(x + 3, toolsY, 131, 20), patch, locked);
  cv.textBox(FONT_SMALL, Rect(x + 147, toolsY, 77, 20), "Edit controls", Col.text);
  const char* sources[PS_SOURCES + 1];
  sources[0] = "Base values";
  for (int i = 0; i < PS_SOURCES; ++i) sources[i + 1] = kPercSources[i];
  const Rect learn(box.r() - 70, toolsY, 61, 20);
  const int src = dropdown(HashId("perc.source"), Rect(x + 224, toolsY, Min(132, learn.x - x - 230), 20),
                           modSel != MS_NONE ? srcLabel(modSel, true) : sources[percSource + 1],
                           sources, PS_SOURCES + 1, modSel == MS_NONE);
  if (src >= 0) percSource = src - 1;
  if (panelButton(HashId("perc.learn"), learn, "Learn", p->learnOn,
                  "Map a synth control to MIDI or a host parameter")) {
    p->learnOn = !p->learnOn;
    AtomicStore(&p->learnTarget, -1);
  }

  static const char* const spectrum[] = {"Membrane", "Harmonic cluster", "Overtones"};
  static const char* const octave[] = {"1 octave down", "2 octaves down", "3 octaves down"};
  static const char* const octaveCompact[] = {"-1 oct", "-2 oct", "-3 oct"};
  static const char* const drive[] = {"Off", "Diode", "OTA", "Op-amp", "Half-wave", "Fold", "Clip", "Biased"};
  static const char* const models[] = {"Clean", "Fat"};
  static const char* const filter[] = {"Bypass", "LP 12 dB", "LP 24 dB", "HP 12 dB", "HP 24 dB", "Bandpass", "Notch", "Peak", "Low + Band", "High + Band"};
  static const char* const waves[] = {"Sine", "Triangle", "Rise", "Fall", "Square"};
  static const char* const quality[] = {"Auto", "1×", "2×", "4×"};
  static const char* const toggle[] = {"Off", "On"};

  auto field = [&](int parameter, Rect column, int ypos, const char* label = nullptr) {
    const auto& d = kPercParams[parameter];
    const int labelW = Min(126, (column.w - 16) / 2);
    const Rect control(column.x + 8 + labelW, ypos, column.w - 16 - labelW, 19);
    cv.pushClip(Rect(column.x + 8, ypos, labelW - 2, 19));
    cv.textBox(tabW < 89 ? FONT_CAP : FONT_SMALL, Rect(column.x + 8, ypos, labelW - 2, 19), label ? label : d.name, Col.text);
    cv.popClip();
    if (ui.mouseIn(control)) hint = label ? label : d.name;
    const u32 id = HashId("perc.param", parameter);
    if (drawPercDepth(id, control, patch, parameter, label ? label : d.name, !locked)) return;
    if (percSource >= 0) {
      float depth = patch.depth(percSource, parameter);
      if (!locked && ui.hslider(HashId("perc.depth", parameter), control, &depth, -1, 1, 0, FmtPct))
        patch.setRoute(percSource, parameter, depth);
      else if (locked)
        cv.textBox(FONT_SMALL, control, Str::fmt("%+.0f%%", depth * 100).c(), Col.text, ALIGN_CENTER);
      return;
    }
    if (!locked && p->learnOn)
      learnSpot(control, Plugin::PercTargetId(p->cur, padIndex, parameter), label ? label : d.name, 0, 1);
    if (d.option && parameter != PS_REPEATS) {
      auto names = toggle;
      switch (parameter) {
        case PS_SPECTRUM: names = spectrum; break;
        case PS_SUB_OCT: names = compact ? octaveCompact : octave; break;
        case PS_PRE_MODE: case PS_POST_MODE: names = drive; break;
        case PS_MODEL: names = models; break;
        case PS_FILTER: names = filter; break;
        case PS_LFO1_WAVE: case PS_LFO2_WAVE: names = waves; break;
        case PS_QUALITY: names = quality; break;
        default: break;
      }
      const int current = (int)(patch.get(parameter) - d.lo);
      const int picked = dropdown(id, control, names[current], names, (int)(1 + d.hi - d.lo), !locked);
      if (picked >= 0) patch.set(parameter, d.lo + picked);
      return;
    }
    if (locked) {
      cv.textBox(FONT_SMALL, control, Str::fmt("%.3g%s", patch.get(parameter), d.unit).c(), Col.text, ALIGN_CENTER);
      return;
    }
    float v = PercToUnit(parameter, patch.get(parameter));
    percSliderParam = &d;
    percSliderSync = (parameter == PS_LFO1_RATE && patch.get(PS_LFO1_SYNC)) ||
                     (parameter == PS_LFO2_RATE && patch.get(PS_LFO2_SYNC)) ||
                     (parameter == PS_SH_RATE && patch.get(PS_SH_SYNC));
    if (parameter == PS_REPEATS) {
      int count = (int)patch.get(parameter);
      if (ui.stepper(id, control, &count, 0, 12, FormatPercRepeat)) patch.set(parameter, (float)count);
    } else if (ui.hslider(id, control, &v, 0, 1, PercToUnit(parameter, d.initial), FormatPercSlider)) {
      patch.set(parameter, PercFromUnit(parameter, v));
    }
  };

  const int top = toolsY + 28, gap = 22;
  auto card = [&](int col, int count, const char* title) {
    const int left = x + (width + 6) * col / count;
    const int right = x + (width + 6) * (col + 1) / count - 6;
    Rect r(left, top, right - left, box.b() - top - 7);
    SoundCard(cv, r, title);
    return r;
  };
  auto fields = [&](Rect section, std::initializer_list<int> parameters, int start = 32) {
    for (int parameter : parameters) {
      field(parameter, section, section.y + start);
      start += gap;
    }
  };

  // Graphs use the same patch values, modulation destinations and Learn targets
  // as the controls above them. The drag span stays fixed until release.
  auto plot = [&](Rect section, int topY, const char* title) {
    const int bottom = section.b() - 9;
    if (bottom - (section.y + topY) < 15) return Rect();
    Rect g(section.x + 8, section.y + topY, section.w - 16, 1);
    g.h = bottom - g.y;
    if (g.h >= 40)
      cv.textBox(FONT_CAP, Rect(g.x, g.y - 17, g.w, 15), title, IcOn(Col.studio ? Col.panel : Col.panel2));
    const u32 bg = SoundGraphBackground(), edge = SoundOutline(bg);
    cv.fill(g, bg); cv.frame(g, edge);
    for (int i = 1; i < 4; ++i) {
      cv.vline(g.x + g.w * i / 4, g.y + 1, g.b() - 1, MixColor(bg, edge, .40f));
      cv.hline(g.x + 1, g.r() - 1, g.y + g.h * i / 4, MixColor(bg, edge, .40f));
    }
    return g.inset(6, 5);
  };
  auto handle = [&](Rect g, int parameter, float xh, float yh, bool vertical, float span = 0.f) {
    const u32 id = HashId("perc.graph", parameter);
    const int hx = (int)lroundf(xh), hy = (int)lroundf(yh);
    const Rect hit(hx - 6, hy - 6, 13, 13);
    const bool hot = ui.mouseIn(hit), active = ui.active == id;
    const auto& d = kPercParams[parameter];
    const bool base = percSource < 0 && modSel == MS_NONE;
    ModT target; target.percussion = &patch; target.dst = parameter;
    if (!locked && base) {
      tContext(hit, target);
      if (p->learnOn) learnSpot(hit, Plugin::PercTargetId(p->cur, padIndex, parameter), d.name, 0, 1);
      if (hot && in.pressed[0]) {
        ui.active = id;
        percGraphDrag = {id, in.mx, in.my, patch.get(parameter), span};
      }
      if (active && percGraphDrag.id == id) {
        if (!in.down[0]) { ui.active = 0; percGraphDrag.id = 0; }
        else {
          const float delta = vertical ? float(percGraphDrag.y - in.my) / Max(1, g.h)
                                       : float(in.mx - percGraphDrag.x) / Max(1, g.w);
          float value = span > 0 ? percGraphDrag.value + delta * percGraphDrag.span
            : PercFromUnit(parameter, Clamp(PercToUnit(parameter, percGraphDrag.value) + delta, 0.f, 1.f));
          patch.set(parameter, value);
        }
      }
    } else if (!locked && modSel != MS_NONE) {
      tContext(hit, target);
      tDrag(id, hit, target);
    }
    cv.circle(xh, yh, 5.f, MixColor(Col.panel, 0xFF000000, .35f));
    cv.circle(xh, yh, 3.5f, Col.studio || Col.hifi ? Col.waveFg : hot || active ? Col.accentHi : Col.accent);
    if (hot) hint = Str::fmt("%s · drag %s", d.name, vertical ? "vertically" : "horizontally").c();
  };

  if (percPage == 0) {
    const Rect osc = card(0, 2, "Cloud oscillator");
    fields(osc, {PS_SHAPE, PS_WIDTH, PS_PITCH, PS_FINE, PS_PHASE, PS_SYNC, PS_FM});
    static constexpr int steps[] = {-12, -1, 1, 12};
    static const char* const labels[] = {"−12 st", "−1 st", "+1 st", "+12 st"};
    static const char* const tips[] = {"Synth pitch down one octave", "Synth pitch down one semitone",
                                       "Synth pitch up one semitone", "Synth pitch up one octave"};
    const auto& pitch = kPercParams[PS_PITCH];
    const float current = patch.get(PS_PITCH);
    const int stepWidth = (osc.w - 12) / 4;
    for (int i = 0; i < 4; ++i) {
      const Rect step(osc.x + 8 + i * stepWidth, osc.y + 186, stepWidth - 4, 18);
      const float next = Clamp(current + steps[i], pitch.lo, pitch.hi);
      const bool enabled = !locked && modSel == MS_NONE && percSource < 0 && !p->learnOn && next != current;
      btnSkipOnce = true;
      if (btn(HashId("perc.pitch.step", i), step, labels[i], false, enabled, tips[i], FONT_CAP))
        patch.set(PS_PITCH, next);
    }
    const Rect wave(osc.x + 8, osc.y + 223, osc.w - 16, Min(58, osc.h - 231));
    if (wave.h >= 22) {
      cv.textBox(FONT_CAP, Rect(wave.x, wave.y - 16, wave.w, 14), "Oscillator shape", IcOn(Col.panel2));
      DrawOscillatorShape(cv, wave, patch.get(PS_SHAPE), patch.get(PS_WIDTH), patch.get(PS_PHASE));
      if (ui.mouseIn(wave)) hint = "One oscillator cycle at the base Shape, Pulse width and Phase settings";
    }
    const Rect harmonics = card(1, 2, "Harmonics");
    Rect graph(harmonics.x + 8, harmonics.y + 34, harmonics.w - 16, 77);
    const u32 background = SoundGraphBackground();
    cv.fill(graph, background);
    cv.frame(graph, SoundOutline(background));
    float ratios[8], weights[8], rates[8];
    float centre = patch.get(PS_PEAK_PART);
    PercSpectrum((int)patch.get(PS_SPECTRUM), centre, patch.get(PS_ROLL), patch.get(PS_SPACE), patch.get(PS_DAMP), ratios, weights, rates);
    for (int i = 0; i < 8; ++i) {
      ratios[i] *= exp2f(patch.get(PS_PART_PITCH + i) / 12);
      weights[i] *= patch.get(PS_PART_GAIN + i);
      rates[i] += patch.get(PS_PART_DAMP + i);
    }
    float maxWeight = 1e-8f;
    for (float a : weights) maxWeight = Max(maxWeight, a);
    for (int i = 0; i < 8; ++i) {
      const int left = graph.x + graph.w * i / 8;
      const int right = graph.x + graph.w * (i + 1) / 8;
      Rect cell(left, graph.y + 3, right - left, graph.h - 6);
      const float strength = weights[i] / maxWeight;
      const int bh = (int)lroundf(strength * 48);
      const bool peak = fabsf(centre * 7 - i) < .51f;
      cv.fill(Rect(cell.x + 3, cell.b() - 19 - bh, cell.w - 6, bh), peak ? Col.accent : MixColor(background, InkOn(background), .38f));
      if (sounding) {
        const float amount = Engine::PercMonitor::read(monitor.partial[i]);
        const float py = cell.b() - 19 - 48 * Clamp(amount / maxWeight, 0.f, 1.f);
        cv.line(cell.x + 2.f, py, cell.r() - 2.f, py, 1.5f, Col.good);
      }
      cv.textBox(FONT_CAP, Rect(cell.x, cell.b() - 16, cell.w, 16), Str::fmt("%.2f×", ratios[i]).c(), InkOn(background), ALIGN_CENTER);
      if (ui.mouseIn(cell))
        hint = Str::fmt("Partial %d · %.3f× frequency · %.1f%% weight · %.1f/s damping. Click to move Peak.", i + 1, ratios[i], 100 * weights[i], rates[i]);
      if (!locked && ui.mouseIn(cell) && in.pressed[0]) patch.set(PS_PEAK_PART, i / 7.f);
    }
    fields(harmonics, {PS_PEAK_PART, PS_ROLL, PS_SPACE, PS_DAMP, PS_SPECTRUM}, 119);
  } else if (percPage == 1) {
    fields(card(0, 3, "Noise"), {PS_NOISE_TONE, PS_NOISE_BW, PS_STEREO});
    fields(card(1, 3, "Sub oscillator"), {PS_SUB_OCT});
    fields(card(2, 3, "Mixer"), {PS_CLOUD, PS_NOISE, PS_SUB});
  } else if (percPage == 2) {
    fields(card(0, 3, "Pre-drive"), {PS_PRE_MODE, PS_PRE});
    fields(card(1, 3, "Filter"), {PS_MODEL, PS_FILTER, PS_CUTOFF, PS_RESO, PS_FILTER_DRIVE});
    fields(card(2, 3, "Post-drive"), {PS_POST_MODE, PS_POST, PS_QUALITY});
  } else if (percPage == 3) {
    static const char* const names[] = {"Amplitude envelope", "Fast envelope", "Slow envelope"};
    static const char* const shortNames[] = {"Amplitude", "Fast envelope", "Slow envelope"};
    for (int row = 0; row < 3; ++row) {
      Rect section = card(row, 3, (compact ? shortNames : names)[row]);
      int start = PS_AMP_A + row * 5;
      // Skin-aware vertical faders, as in the sample envelope editor.
      // Synth envelopes retain their attack/hold/decay, curve and velocity model.
      static const char* const labels[] = {"A", "H", "D", "C", "V"};
      const int sliderTop = section.y + 32;
      const int graphSpace = Min(92, Max(34, section.h / 3));
      const int sliderHeight = Max(20, Min(132, section.h - 82 - graphSpace));
      const int pitch = Max(16, (section.w - 12) / 5);
      for (int j = 0; j < 5; ++j) {
        const int parameter = start + j;
        const auto& d = kPercParams[parameter];
        const Rect r(section.x + 6 + j * pitch + (pitch - 12) / 2, sliderTop, 12, sliderHeight);
        const u32 id = HashId("perc.env.slider", parameter);
        ModT target; target.percussion = &patch; target.dst = parameter;
        const Rect hit(r.x - 3, r.y - 6, r.w + 6, r.h + 12);
        if (!locked) tContext(hit, target);
        if (!locked && p->learnOn)
          learnSpot(hit, Plugin::PercTargetId(p->cur, padIndex, parameter), d.name, 0, 1);
        if (modSel != MS_NONE) {
          float depth = patch.depth(kPercTransMod + modSel, parameter);
          if (!locked && tDrag(id, hit, target)) ui.hot = id;
          if (vslider(id, r, &depth, -1, 1, 0, 1, labels[j], FmtCurvePct, !locked))
            patch.setRoute(kPercTransMod + modSel, parameter, depth);
        } else {
          float value = PercToUnit(parameter, patch.get(parameter));
          percSliderParam = &d;
          if (vslider(id, r, &value, 0, 1, PercToUnit(parameter, d.initial), 1, labels[j], FormatPercSlider, !locked))
            patch.set(parameter, PercFromUnit(parameter, value));
        }
        if (ui.mouseIn(hit)) hint = Str::fmt("%s · %s", names[row], d.name).c();
      }
      const Rect g = plot(section, 32 + sliderHeight + 37, "Envelope · drag A / H / D / curve");
      if (g.w > 12 && g.h > 8) {
        const float a = patch.get(start), h = patch.get(start + 1), d = patch.get(start + 2), c = patch.get(start + 3);
        float span = Max(.001f, (a + h + d) * 1.18f);
        const u32 activeId = ui.active;
        for (int j = 0; j < 3; ++j)
          if (activeId == HashId("perc.graph", start + j) && percGraphDrag.id == activeId)
            span = percGraphDrag.span;
        const auto X = [&](float t) { return g.x + Clamp(t / span, 0.f, 1.f) * g.w; };
        const auto Y = [&](float v) { return g.b() - Clamp(v, 0.f, 1.f) * g.h; };
        const u32 ink = Col.studio ? Col.waveFg : MixColor(Col.accent, InkOn(SoundGraphBackground()), .20f);
        float lastX = X(0), lastY = Y(0);
        for (int i = 1; i <= 80; ++i) {
          const float t = span * i / 80, xx = X(t), yy = Y(PercEnvelope(t, a, h, d, c));
          cv.line(lastX, lastY, xx, yy, 1.5f, ink);
          lastX = xx; lastY = yy;
        }
        // Separate coincident attack/hold handles vertically when hold is zero.
        handle(g, start, X(a), Y(1) + 1, false, span);
        handle(g, start + 1, X(a + h), Y(1) + 14, false, span);
        handle(g, start + 2, X(a + h + d), Y(0) - 1, false, span);
        handle(g, start + 3, X(a + h + d * .5f), Y(PercEnvelope(a + h + d * .5f, a, h, d, c)), true);
        if (sounding) {
          const float level = Engine::PercMonitor::read(monitor.envelope[row]);
          cv.hline(g.x, g.r(), (int)Y(level), WithA(Col.good, 150));
        }
      }
    }
  } else if (percPage == 4) {
    for (int lfo = 0; lfo < 2; ++lfo) {
      const Rect section = card(lfo, 3, lfo ? "LFO 2" : "LFO 1");
      static const char* const labels[] = {"Rate", "Wave", "Phase", "Sync", "Free", "Unipolar"};
      // Two columns leave room for the waveform even in shorter editor windows.
      for (int j = 0; j < 6; ++j) {
        Rect col(section.x + (j % 2) * section.w / 2, section.y, section.w / 2, section.h);
        field(PS_LFO1_RATE + lfo * 6 + j, col, section.y + 28 + (j / 2) * 20, labels[j]);
      }
      const Rect g = plot(section, 108, "Waveform · drag phase");
      if (g.w > 12 && g.h > 8) {
        const int first = PS_LFO1_RATE + lfo * 6;
        const float phase = patch.get(first + 2);
        const int wave = (int)patch.get(first + 1);
        const auto Y = [&](float v) { return g.b() - (.5f + .5f * v) * g.h; };
        float lx = g.x, ly = Y(PercLfoShape(phase, wave));
        for (int i = 1; i <= 96; ++i) {
          const float xx = g.x + g.w * i / 96.f, yy = Y(PercLfoShape(phase + 2.f * i / 96, wave));
          cv.line(lx, ly, xx, yy, 1.5f, Col.studio ? Col.waveFg : Col.accent); lx = xx; ly = yy;
        }
        handle(g, first + 2, g.x + phase * g.w, g.y + 2, false);
      }
    }
    const Rect sh = card(2, 3, "Sample & hold");
    field(PS_SH_RATE, sh, sh.y + 30, "Rate");
    field(PS_SH_SLEW, sh, sh.y + 51, "Slew");
    field(PS_SH_SYNC, sh, sh.y + 72, "Sync");
    const Rect g = plot(sh, 115, "Steps · drag rate / slew");
    if (g.w > 12 && g.h > 8) {
      const float rate = PercToUnit(PS_SH_RATE, patch.get(PS_SH_RATE));
      const float slew = PercToUnit(PS_SH_SLEW, patch.get(PS_SH_SLEW));
      const int steps = 4 + (int)(rate * 8);
      float lastX = g.x, lastY = g.y + g.h * .5f;
      unsigned seed = 1987;
      for (int i = 0; i < steps; ++i) {
        seed = seed * 1664525u + 1013904223u;
        const float y = g.y + g.h * (.10f + .80f * ((seed >> 8) & 65535) / 65535.f);
        const float x = g.x + g.w * i / (float)steps, next = g.x + g.w * (i + 1) / (float)steps;
        const float ramp = (next - x) * slew * .85f;
        cv.line(lastX, lastY, x + ramp, y, 1.5f, Col.studio ? Col.waveFg : Col.accent);
        cv.line(x + ramp, y, next, y, 1.5f, Col.studio ? Col.waveFg : Col.accent);
        lastX = next; lastY = y;
      }
      handle(g, PS_SH_RATE, g.x + rate * g.w, g.y + 2, false);
      handle(g, PS_SH_SLEW, g.x + g.w * .5f, g.b() - slew * g.h, true);
    }
  } else if (percPage == 5) {
    fields(card(0, 2, "Trigger ramp"), {PS_REPEATS, PS_INTERVAL});
  } else {
    const Rect section = card(0, 2, "Partial trims");
    const int w = (section.w - 16) / 8;
    for (int i = 0; i < 8; ++i)
      if (panelButton(HashId("perc.pick.partial", i), Rect(section.x + 8 + i * w, section.y + 32, w - 3, 22),
                      Str::fmt("%d", i + 1).c(), i == percPartial)) percPartial = i;
    field(PS_PART_PITCH + percPartial, section, section.y + 62, "Pitch offset");
    field(PS_PART_GAIN + percPartial, section, section.y + 62 + gap, "Level");
    field(PS_PART_DAMP + percPartial, section, section.y + 62 + 2 * gap, "Extra damping");
    field(PS_PART_PHASE + percPartial, section, section.y + 62 + 3 * gap, "Phase offset");

    const Rect preview = card(1, 2, Str::fmt("Partial %d preview", percPartial + 1).c());
    float ratios[8], weights[8], rates[8];
    PercSpectrum((int)patch.get(PS_SPECTRUM), patch.get(PS_PEAK_PART), patch.get(PS_ROLL),
                 patch.get(PS_SPACE), patch.get(PS_DAMP), ratios, weights, rates);
    const float cycles = exp2f(patch.get(PS_PART_PITCH + percPartial) / 12);
    const float phase = patch.get(PS_PHASE) * (percPartial + 1) + patch.get(PS_PART_PHASE + percPartial);
    const float level = patch.get(PS_PART_GAIN + percPartial);
    const float damping = rates[percPartial] + patch.get(PS_PART_DAMP + percPartial);
    const Rect wave(preview.x + 8, preview.y + 52, preview.w - 16, 63);
    cv.textBox(FONT_SMALL, Rect(wave.x, wave.y - 20, wave.w, 17),
               Str::fmt("%.3fx fundamental", ratios[percPartial] * cycles).c(), IcOn(Col.panel2));
    DrawOscillatorShape(cv, wave, patch.get(PS_SHAPE), patch.get(PS_WIDTH), phase, cycles, level * .5f);
    if (ui.mouseIn(wave))
      hint = "Pitch changes the number of cycles, level changes the height, and phase shifts the starting point";
    const Rect decay(wave.x, wave.b() + 30, wave.w, 57);
    cv.textBox(FONT_SMALL, Rect(decay.x, decay.y - 20, decay.w, 17),
               Str::fmt("Damping %.1f/s over 300 ms", damping).c(), IcOn(Col.panel2));
    const u32 background = OscillatorGraph(cv, decay);
    const Rect plot = decay.inset(7, 6);
    cv.hline(plot.x, plot.r(), plot.b(), SoundOutline(background));
    const u32 ink = MixColor(Col.accent, InkOn(background), .4f);
    const float scale = plot.h * level * .5f;
    float last = plot.b() - scale;
    for (int i = 1; i < plot.w; ++i) {
      const float y = plot.b() - scale * expf(-.3f * damping * i / (plot.w - 1));
      cv.line(plot.x + i - 1.f, last, plot.x + i, y, 1.4f, ink);
      last = y;
    }
    if (ui.mouseIn(decay)) hint = "The selected partial's decay from its starting level, including the spectrum damping";

  }
}
