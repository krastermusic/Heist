bool App::melodySelectedId(u32 id) const {
  for (int i = 0; i < melodySelectionCount; ++i) if (melodySelected[i] == id) return true;
  return false;
}

void App::melodyToggleSelection(u32 id) {
  for (int i = 0; i < melodySelectionCount; ++i) if (melodySelected[i] == id) {
    melodySelected[i] = melodySelected[--melodySelectionCount];
    return;
  }
  if (melodySelectionCount < kMelodyEvents) melodySelected[melodySelectionCount++] = id;
}

void App::drawMelodyButton() {
  if (btn(HashId("pattern.melody"), Rect(RX + 4, HEAD_Y, 65, GRID_Y - HEAD_Y),
          "Melody", false, true, "Open the Melody and Chord editors", FONT_CAP)) {
    p->S().editorView = melodyView = 1;
    melodyFocus = true;
    firstFrame = true;
  }
}

// A browser import resets one engine. The regular undo state already owns
// samples, pads, patterns and arrangement. Keep the extra engine mixer,
// clock and effect-chain settings only for this destructive operation.
App::UndoEngineReset* App::captureEngineReset(int engine) {
  auto* state = new UndoEngineReset();
  auto& seq = p->seqs[engine];
  state->out = p->mix.ech[engine].out;
  state->tmNum = seq.tmNum;
  state->tmDen = seq.tmDen;
  state->swingTpl = seq.swingTpl;
  state->editorView = seq.editorView;
  memcpy(state->swing, seq.swingT, sizeof state->swing);
  memcpy(state->swingName, seq.swingName, sizeof state->swingName);
  memcpy(state->trackColors, seq.trackCol, sizeof state->trackColors);
  auto saveChain = [&](const FxChain& chain, int pad, int layer) {
    if (!chain.any() && chain.power == 1 && chain.mix == 1.f && chain.preset == -1) return;
    UndoEngineReset::Chain item = {};
    item.pad = pad;
    item.layer = layer;
    item.power = chain.power;
    item.preset = chain.preset;
    item.mix = chain.mix;
    for (int slot = 0; slot < FxChain::kSlots; ++slot)
      if (chain.s[slot].type != FX_NONE) FxSaveSlot(chain.s[slot], item.slots[slot]);
    state->fx.push(item);
  };
  saveChain(p->mix.ech[engine].fx, -1, -1);
  for (int pad = 0; pad < Engine::kPads; ++pad) {
    auto& pd = p->engs[engine].pads[pad];
    saveChain(pd.pfx, pad, -1);
    for (int layer = 0; layer < Pad::kLayers; ++layer) saveChain(pd.layerFx(layer), pad, layer);
  }
  return state;
}

static void ClearMelodicImportChain(FxChain& chain, Engine& engine, double rate) {
  const int epoch = AtomicLoad(&engine.epoch);
  for (auto& slot : chain.s) if (slot.type != FX_NONE) FxSetType(slot, FX_NONE, rate, engine.fxGy, epoch);
  chain.power = 1;
  chain.mix = 1.f;
  chain.preset = -1;
  chain.cmRun = -1.f;
  chain.xmix = 0.f;
}

void App::restoreEngineReset(int index, const UndoEngineReset& state) {
  Plugin::AudioPause pause(p);
  auto& engine = p->engs[index];
  auto& mixer = p->mix.ech[index];
  auto& seq = p->seqs[index];
  const int epoch = AtomicLoad(&engine.epoch);
  mixer.out = state.out;
  seq.tmNum = state.tmNum;
  seq.tmDen = state.tmDen;
  seq.swingTpl = state.swingTpl;
  seq.editorView = state.editorView;
  memcpy(seq.swingT, state.swing, sizeof state.swing);
  memcpy(seq.swingName, state.swingName, sizeof state.swingName);
  memcpy(seq.trackCol, state.trackColors, sizeof state.trackColors);
  ClearMelodicImportChain(mixer.fx, engine, p->sr);
  for (auto& pad : engine.pads) {
    ClearMelodicImportChain(pad.pfx, engine, p->sr);
    for (int layer = 0; layer < Pad::kLayers; ++layer) ClearMelodicImportChain(pad.layerFx(layer), engine, p->sr);
  }
  for (int i = 0; i < state.fx.n; ++i) {
    const auto& item = state.fx[i];
    auto& chain = item.pad < 0 ? mixer.fx : item.layer < 0 ? engine.pads[item.pad].pfx
                                : engine.pads[item.pad].layerFx(item.layer);
    chain.power = item.power;
    chain.mix = item.mix;
    chain.preset = item.preset;
    for (int slot = 0; slot < FxChain::kSlots; ++slot)
      if (!item.slots[slot].empty()) FxLoadSlot(chain.s[slot], item.slots[slot].c(), p->sr, engine.fxGy, epoch);
  }
  p->publishMelodies();
}

bool App::importMelodicInstrument(const char* path, int scale, int layerIndex) {
  if (scale < 0 || scale >= kSpreadScaleCount || layerIndex < 0 || layerIndex >= Pad::kLayers) return false;
  const int index = p->cur;
  constexpr int anchor = 32;  // Bank C, first pad
  auto& engine = p->E();
  auto& seq = p->S();
  auto& pattern = seq.pats[seq.current];
  Pad& source = engine.pads[anchor];
  if (pattern.locked || pattern.trackLocked(anchor) || source.p.dlock || source.layerP(layerIndex).llock) {
    p->setStatus("Unlock the current pattern and Bank C Pad 1 layer to import a melodic sample.");
    return false;
  }
  Str err;
  Sample* sample = LoadSampleFile(path, &err);
  if (!sample) {
    p->setStatus(Str::fmt("%s: %s", PathFileName(path), err.c()).c());
    return false;
  }
  const auto detected = DetectMelodyRoot(path, sample);
  const int suggestion = detected.suggested();
  const int sampleRoot = suggestion >= 0 ? suggestion : detected.filenameClass >= 0 ? 60 + detected.filenameClass : 60;
  auto& lane = pattern.melody;
  bool keepRoot = false;
  if (lane.source == anchor) {
    for (int layer = 0; layer < Pad::kLayers; ++layer)
      keepRoot |= layer != layerIndex && source.layerSample(layer) != nullptr;
  }
  const int root = keepRoot ? lane.root : sampleRoot;
  if (abs(root - sampleRoot) > 60) {
    delete sample;
    p->setStatus("The detected sample root is outside the tuning range of the layered pad.");
    return false;
  }
  undoCheck();
  Plugin::AudioPause pause(p);
  engine.releaseMelody();
  int count = 0;
  for (int pad = 0; pad < Engine::kPads; ++pad) {
    auto& dest = engine.pads[pad];
    auto& layer = dest.layerP(layerIndex);
    if (dest.p.dlock || layer.llock) continue;
    const int offset = SpreadInterval(kSpreadScales[scale], pad - anchor);
    const int pitch = root + offset;
    const int semitones = pitch - sampleRoot;
    if (pitch < 0 || pitch > 127 || abs(semitones) > 60) continue;
    engine.setLayerSample(pad, layerIndex, sample);
    dest.layerMissing(layerIndex) = "";
    dest.missMk[layerIndex][0] = -2;
    dest.percussion.setSourceEnabled(false, true);
    layer.mode = MODE_GATE;
    layer.start = 0;
    layer.end = 1;
    layer.startOff = layer.endOff = .5f;
    layer.sliceFadeMs = 0;
    layer.reverse = 0;
    layer.fine = 0;
    const int octaves = Clamp(semitones / 12, -4, 4);
    layer.octave = (float)octaves;
    layer.tune = (float)(semitones - octaves * 12);
    snprintf(dest.lname[layerIndex], sizeof dest.lname[layerIndex], "%s%d %.20s", kNoteNames[pitch % 12],
             pitch / 12 + gOctBase, sample->name.c());
    ++count;
  }
  lane.source = anchor;
  lane.root = root;
  lane.key = root % 12;
  lane.scale = scale;
  seq.editorView = melodyView = 1;
  p->selPad = anchor;
  p->bank = 2;
  p->padMode = 0;
  selLayer[anchor] = layerIndex;
  rightTab = 0;
  melodyFocus = true;
  melodySelectionCount = melodyDrag = 0;
  melodyOctave = Clamp(root + 10, 0, 127);
  const char* rootSource = detected.audio >= 0 ? "audio" : detected.filename >= 0 ? "filename"
                      : detected.filenameClass >= 0 ? "check octave" : "check root";
  p->setStatus(Str::fmt("Engine %d layer %d: %s%d (%s), %s, %d gated pads",
                         index + 1, layerIndex + 1, kNoteNames[sampleRoot % 12], sampleRoot / 12 + gOctBase, rootSource,
                         kSpreadScales[scale].name, count).c());
  loadWhat = Str::fmt("Imported melodic sample into engine %d layer %d", index + 1, layerIndex + 1);
  ++p->loadSerial;
  p->publishMelodies();
  undoCheck();
  firstFrame = true;
  return true;
}

void App::drawMelody() {
  auto& sq = p->S();
  const int current = Clamp(sq.current, 0, Sequencer::kPatterns - 1);
  auto& pattern = sq.pats[current];
  auto& lane = pattern.melody;
  if (melodyEngine != p->cur || melodyPattern != current || melodySerial != p->stateSerial) {
    melodyEngine = p->cur;
    melodyPattern = current;
    melodySerial = p->stateSerial;
    melodySelectionCount = melodyDrag = melodyPage = 0;
    melodyVoicingSelection = 0;
    melodyCustomIntervals.active = false;
    melodyOctave = lane.root ? Clamp(lane.root + 12, 12, 127) : 71;
  }
  const int baseSource = lane.count || lane.seed || lane.root || lane.source || lane.nextId ? lane.source : p->selPad;
  const Pad& source = p->E().pads[Clamp(baseSource, 0, Pattern::kRows - 1)];
  const bool rebinding = !lane.count && !lane.seed && !lane.root && !lane.source && !lane.nextId;
  const int end = (int)lround(Clamp(pattern.length, 1, Pattern::kMaxSteps) * StepBeats(pattern.res) * kMelodyPPQ);
  const int barTicks = Max(1, (int)lround(p->barBeats * kMelodyPPQ * sq.tmRatio()));
  const bool canEdit = !pattern.trackLocked(Clamp(baseSource, 0, Pattern::kRows - 1));
  auto bind = [&] {
    if (!rebinding) return;
    lane.source = Clamp(p->selPad, 0, Pattern::kRows - 1);
    lane.root = Clamp(source.p.note, 0, 127);
    lane.key = SpreadPitchClass(lane.root);
  };
  auto matching = [&](const MelodyEvent& note) { return melodyView == 2 ? note.tones != 0 : note.tones == 0; };
  auto edited = [&](const MelodyEvent& note) { return matching(note) && melodySelectedId(note.id); };
  auto chosen = [&]() -> MelodyEvent* {
    for (int i = 0; i < lane.count; ++i) if (edited(lane.events[i])) return &lane.events[i];
    return nullptr;
  };
  auto forSelected = [&](auto fn) {
    if (canEdit) for (int i = 0; i < lane.count; ++i) if (edited(lane.events[i])) fn(lane.events[i]);
  };
  auto transpose = [&](int amount, bool wholePattern, bool scaleDegree = false) {
    if (!canEdit) return;
    auto included = [&](const MelodyEvent& note) { return !note.locked && (wholePattern || edited(note)); };
    int pitches[kMelodyEvents];
    for (int i = 0; i < lane.count; ++i) {
      const auto& note = lane.events[i];
      if (!included(note)) continue;
      const int pitch = scaleDegree ? lane.transposeDegree(note.pitch, amount) : note.pitch + amount;
      if (pitch < 0 || pitch > 127) return;
      for (int j = 0; j < note.tones; ++j)
        if (pitch + note.intervals[j] < 0 || pitch + note.intervals[j] > 127) return;
      pitches[i] = pitch;
    }
    for (int i = 0; i < lane.count; ++i)
      if (included(lane.events[i])) lane.events[i].pitch = (u8)pitches[i];
  };
  if (melodyView == 2) {
    auto* chord = chosen();
    if (chord && chord->id != melodyVoicingSelection) {
      melodyVoicingSelection = chord->id;
      melodyVoicing.quality = chord->quality;
      melodyVoicing.inversion = chord->inversion;
      melodyVoicing.spread = chord->spread;
      melodyVoicing.voices = chord->voiceCount;
      melodyVoicing.dynamics = chord->velocitySpread;
      melodyVoicing.strum = chord->strum;
      melodyVoicing.lead = chord->voiceLead != 0;
      if (chord->customCount) {
        melodyVoicing.customCount = chord->customCount;
        memcpy(melodyVoicing.custom, chord->custom, sizeof chord->custom);
        Str intervals;
        for (int i = 0; i < chord->customCount; ++i)
          intervals += Str::fmt(i ? ",%d" : "%d", chord->custom[i]).c();
        melodyCustomIntervals.setText(intervals.c());
      }
    }
  }
  const int top = HEAD_Y;
  const int available = RR - RX;
  const int bottom = Max(top + 61, NAV_Y - 1);
  cv.fill(Rect(RX, top, available, bottom - top), Col.panel);
  int x = RX + 5, y = top + 2;
  const int controlsW = RR - 3;
  auto slot = [&](int width) {
    if (x + width > controlsW) { x = RX + 5; y += 21; }
    Rect r(x, y, width, 18);
    x += width + 4;
    return r;
  };
  auto button = [&](const char* id, const char* title, int width, bool on = false, bool enable = true,
                    const char* why = nullptr) {
    return btn(HashId(id), slot(width), title, on, enable, why, FONT_CAP);
  };
  auto menu = [&](const char* id, const char* title, const char* const* names, int count, int width, bool enable = true) {
    return dropdown(HashId(id), slot(width), title, names, count, enable);
  };
  auto number = [&](const char* id, const char* label, int value, int lo, int hi, int width = 46, const char* format = "%.0f") {
    Rect r = slot(width);
    double n = value;
    if (ui.mouseIn(r)) hint = label;
    if (numBox(HashId(id), r, &n, 1, lo, hi, format)) return (int)lround(n);
    return value;
  };
  static const char* const views[] = {"Step", "Melody", "Chord"};
  for (int i = 0; i < 3; ++i) if (btn(HashId("melody.view", i), slot(i == 1 ? 60 : 48), views[i], melodyView == i, true, nullptr, FONT_CAP)) {
    sq.editorView = melodyView = i;
    melodyDrag = melodySelectionCount = 0;
    melodyFocus = i != 0;
    firstFrame = true;
    return;
  }
  char padLabel[12];
  PadLabel(baseSource, padLabel);
  if (button("melody.source", Str::fmt("Pad %s", padLabel).c(), 65, false,
             canEdit && !pattern.trackLocked(Clamp(p->selPad, 0, Pattern::kRows - 1)),
             "Use all sample layers and the enabled synth of the selected pad")) {
    bind();
    lane.source = Clamp(p->selPad, 0, Pattern::kRows - 1);
    lane.root = Clamp(p->E().pads[lane.source].p.note, 0, 127);
    p->setStatus("Melody source set. Root is the source sample's sounding pitch.");
  }
  const int root = rebinding ? Clamp(source.p.note, 0, 127) : lane.root;
  const int newRoot = number("melody.root", "Sample root MIDI note. Match the pitch at which the source sounds.", root, 0, 127, 62, "%.0f root");
  if (newRoot != root && canEdit) { bind(); lane.root = newRoot; }
  int scale = Clamp(lane.scale, 0, kSpreadScaleCount - 1);
  const char* scaleNames[kSpreadScaleCount];
  for (int i = 0; i < kSpreadScaleCount; ++i) scaleNames[i] = kSpreadScales[i].name;
  int picked = menu("melody.key", kNoteNames[lane.key], kNoteNames, 12, 48, canEdit);
  if (picked >= 0) { bind(); lane.key = picked; }
  picked = menu("melody.scale", scaleNames[scale], scaleNames, kSpreadScaleCount, 118, canEdit);
  if (picked >= 0) { bind(); lane.scale = picked; }
  if (button("melody.fold", "Fold", 44, scale && lane.fold, canEdit && scale,
             scale ? "Hide unused pitches outside the selected scale" : "Choose a scale other than Chromatic to fold")) {
    bind(); lane.fold = !lane.fold;
  }
  if (button("melody.lock", "Scale Lock", 72, lane.scaleLock != 0, canEdit, "Constrain new notes and pitch edits to the scale")) {
    bind(); lane.scaleLock = !lane.scaleLock;
  }
  static const char* const snapNames[] = {"1/4", "1/4.", "1/4T", "1/8", "1/16", "1/8.", "1/8T", "1/16.", "1/16T", "1/32", "1/32.", "1/32T", "1/64", "1/64.", "1/64T", "Off"};
  static const int snapTicks[] = {960,1440,640,480,240,720,320,360,160,120,180,80,60,90,40,1};
  picked = menu("melody.snap", snapNames[melodySnap], snapNames, int(sizeof snapTicks / sizeof *snapTicks), 63);
  if (picked >= 0) melodySnap = picked;
  const int snap = snapTicks[melodySnap];
  if (melodyView == 1) {
    static const char* const voiceModes[] = {"Poly", "Mono", "Legato"};
    picked = menu("melody.voice", voiceModes[lane.mono], voiceModes, 3, 68, canEdit);
    if (picked >= 0) { bind(); lane.mono = picked; }
    if (lane.mono) {
      const int glide = number("melody.glide", "Portamento time in milliseconds", lane.glideMs, 0, 1000);
      if (glide != lane.glideMs && canEdit) lane.glideMs = glide;
    }
    if (button("melody.generator", "Generate", 68, melodyGenerator)) melodyGenerator = !melodyGenerator;
  } else {
    const char* names[kMelodyChordCount];
    for (int i = 0; i < kMelodyChordCount; ++i) names[i] = kMelodyChords[i].name;
    picked = menu("melody.quality", names[melodyVoicing.quality], names, kMelodyChordCount, 108);
    if (picked >= 0) {
      melodyVoicing.quality = picked;
      forSelected([&](MelodyEvent& note) { if (!note.locked) VoiceMelodyChord(lane, note, melodyVoicing); });
    }
  }
  auto duplicate = [&] {
    const int count = lane.count;
    u32 copies[kMelodyEvents];
    int copied = 0;
    int first = end, last = 0;
    for (int i = 0; i < count; ++i) if (edited(lane.events[i])) {
      first = Min(first, lane.events[i].start);
      last = Max(last, lane.events[i].start + lane.events[i].length);
    }
    for (int i = 0; i < count; ++i) if (edited(lane.events[i])) {
      auto n = lane.events[i];
      n.start += last - first; n.id = 0; n.locked = 0;
      if (n.start < end && lane.add(n)) copies[copied++] = lane.events[lane.count - 1].id;
    }
    if (copied) { memcpy(melodySelected, copies, sizeof(u32) * copied); melodySelectionCount = copied; }
  };
  const int oldZoom = melodyZoom;
  melodyZoom = number("melody.zoom", "Horizontal zoom. Shift-scroll or swipe sideways to pan.", melodyZoom, 1, 16, 36, "%.0fx");
  if (oldZoom != melodyZoom) melodyPage = 0;
  MelodyEvent* selected = chosen();
  static const char* const transposeNames[] = {"Selection: octave down", "Selection: semitone down",
                                               "Selection: semitone up", "Selection: octave up",
                                               "Pattern: octave down", "Pattern: semitone down",
                                               "Pattern: semitone up", "Pattern: octave up"};
  static constexpr int transposeSteps[] = {-12, -1, 1, 12};
  picked = menu("melody.transpose", "Transpose", selected ? transposeNames : transposeNames + 4,
                selected ? 8 : 4, 102, canEdit && lane.count);
  if (picked >= 0) {
    transpose(transposeSteps[picked % 4], !selected || picked >= 4);
    melodyFocus = true;
  }
  // Keep the main gestures on the roll. Secondary parameters use one compact
  // inspector whose selector changes the value displayed next to it.
  x = RX + 5;
  y += 21;
  const bool toggleDragEdit = button("melody.dragEdit", "Drag Edit", 72, melodyDragEdit, true,
                                    "Drag notes up or down to edit the selected Drag Edits parameter. Edges resize notes.");
  if (toggleDragEdit) melodyDragEdit = !melodyDragEdit;
  const int editLane = melodyDragTarget;
  if (melodyView == 1 && melodyGenerator) {
    MelodyGeneration cfg = lane.generationSaved ? lane.generation : MelodyGeneration();
    auto pitchBound = [&](const char* id, const char* label, int pitch) {
      const Rect name = slot(62);
      cv.textBox(FONT_CAP, name, Str::fmt("%s %s%d", label, kNoteNames[pitch % 12], pitch / 12 + gOctBase).c(),
                 Col.panelInk);
      return number(id, label, pitch, 0, 127, 43);
    };
    const int low = pitchBound("melody.gen.low", "Low", cfg.low);
    const int high = pitchBound("melody.gen.high", "High", cfg.high);
    if (canEdit && (low != cfg.low || high != cfg.high)) {
      if (low != cfg.low) { cfg.low = low; cfg.high = Max(low, high); }
      else { cfg.high = high; cfg.low = Min(low, high); }
      bind();
      lane.generationSaved = 1;
      lane.generation = cfg;
    }
    if (button("melody.make", "Generate", 64, false, canEdit)) {
      bind();
      if (!lane.seed) lane.seed = 1;
      GenerateMelody(lane, cfg, end, snap == 1 ? 240 : snap, barTicks);
      melodySelectionCount = 0;
    }
    if (button("melody.roll", "Regenerate", 75, false, canEdit)) {
      bind();
      if (++lane.seed == 0) lane.seed = 1;
      GenerateMelody(lane, cfg, end, snap == 1 ? 240 : snap, barTicks);
      melodySelectionCount = 0;
    }
  } else if (melodyView == 2) {
    static const char* const params[] = {"Inversion", "Octave spread", "Voices (0 = auto)", "Strum ticks", "Tone dynamics"};
    picked = menu("chord.param", params[melodyChordParam], params, 5, 120);
    if (picked >= 0) melodyChordParam = picked;
    int* values[] = {&melodyVoicing.inversion,&melodyVoicing.spread,&melodyVoicing.voices,&melodyVoicing.strum,&melodyVoicing.dynamics};
    static const int low[] = {0,0,0,-240,0}, high[] = {7,2,8,240,40};
    int& value = *values[melodyChordParam];
    const int next = number("chord.value", params[melodyChordParam], value, low[melodyChordParam], high[melodyChordParam]);
    if (next != value) {
      value = next;
      forSelected([&](MelodyEvent& e) { if (!e.locked) VoiceMelodyChord(lane, e, melodyVoicing); });
    }
    if (button("chord.lead", "Voice Lead", 70, melodyVoicing.lead)) {
      melodyVoicing.lead = !melodyVoicing.lead;
      if (melodyVoicing.lead) forSelected([&](MelodyEvent& e) { if (!e.locked) VoiceMelodyChord(lane, e, melodyVoicing); });
    }
    if (melodyVoicing.quality == kMelodyChordCount - 1) {
      if (melodyCustomIntervals.text.empty()) melodyCustomIntervals.setText("0,4,7");
      const Rect intervals = slot(110);
      cv.rrect(intervals, 2, Col.raised);
      if (ui.mouseIn(intervals)) hint = "Custom intervals in semitones, separated by commas. Enter to apply.";
      if (textField(HashId("chord.custom"), melodyCustomIntervals, intervals, FONT_SMALL, Col.text, 40) == TEXT_ENTER) {
        const char* text = melodyCustomIntervals.text.c();
        int n = 0;
        while (*text && n < kMelodyTones) {
          char* nextToken;
          long v = strtol(text, &nextToken, 10);
          if (nextToken == text) break;
          melodyVoicing.custom[n++] = (signed char)Clamp(v, -36L, 48L);
          text = nextToken;
          while (*text == ' ' || *text == ',') ++text;
        }
        if (n) {
          melodyVoicing.customCount = n;
          forSelected([&](MelodyEvent& e) { if (!e.locked) VoiceMelodyChord(lane, e, melodyVoicing); });
        }
      }
    }
    if (button("chord.expand", "Expand to Notes", 104, false, selected && canEdit)) {
      for (int i = lane.count - 1; i >= 0; --i) if (edited(lane.events[i]) && !lane.events[i].locked)
        ExpandMelodyChord(lane, i, end);
      sq.editorView = melodyView = 1;
      melodySelectionCount = 0;
      firstFrame = true;
      return;
    }
  }
  if (selected) {
    static const char* const properties[] = {"Velocity", "Gate %", "Probability %"};
    picked = menu("note.property", properties[melodyInspector], properties, 3, 103);
    if (picked >= 0) melodyInspector = picked;
    u8 MelodyEvent::*members[] = {&MelodyEvent::velocity, &MelodyEvent::gate, &MelodyEvent::probability};
    auto member = members[melodyInspector];
    const int v = number("note.value", properties[melodyInspector], selected->*member, melodyInspector == 2 ? 0 : 1, melodyInspector ? 100 : 127);
    if (v != selected->*member) forSelected([&](MelodyEvent& note) { if (!note.locked) note.*member = (u8)v; });
    const bool lock = selected->locked != 0, tied = selected->tied != 0;
    if (button("note.lock", "Protect", 62, lock, canEdit, "Protect selected notes from editing and regeneration"))
      forSelected([&](MelodyEvent& note) { note.locked = !lock; });
    if (melodyView == 1 && button("note.tie", "Tie", 42, tied, canEdit, "Tie into the next adjacent note of the same pitch"))
      forSelected([&](MelodyEvent& note) { if (!note.locked) note.tied = !tied; });
    if (button("note.duplicate", "Duplicate", 69, false, canEdit)) duplicate();
    if (button("note.delete", "Delete", 58, false, canEdit)) {
      for (int i = lane.count - 1; i >= 0; --i) if (edited(lane.events[i]) && !lane.events[i].locked) lane.erase(i);
      melodySelectionCount = 0;
    }
  }

  const Rect roll(RX + 48, y + 34, Max(20, RR - RX - 53), Max(0, bottom - y - 34));
  const Rect keys(RX + 4, roll.y, 43, roll.h);
  if (roll.h < 10) return;
  if (in.pressed[0] && (in.my >= HEAD_Y || in.mx < RX))
    melodyFocus = roll.contains(in.mx, in.my) || keys.contains(in.mx, in.my);
  if (toggleDragEdit) melodyFocus = true;
  const int window = Max(1, (end + melodyZoom - 1) / melodyZoom);
  int visible[128];
  const int count = MelodyPitchRows(lane, melodyView == 2, end, visible);
  const int row = Clamp(roll.h / 12, 10, 17);
  const int wanted = Min(count, roll.h / row + 1);
  int topPitch = wanted - 1;
  for (int i = wanted; i < count && visible[i] <= melodyOctave; ++i) topPitch = i;
  if (ui.mouseIn(roll) || ui.mouseIn(keys)) {
    if ((in.shift && in.wheel) || in.hwheel) {
      const double wheel = in.hwheel ? in.scrollX() : -in.scrollY();
      melodyPage += (int)lround(wheel * window / 7.0);
    } else if (in.wheel) {
      topPitch = Clamp(topPitch + (int)lround(in.scrollY() * 3), wanted - 1, count - 1);
      melodyOctave = visible[topPitch];
    }
  }
  melodyPage = Clamp(melodyPage, 0, Max(0, end - window));
  int pitches[128], rows = 0;
  for (int i = topPitch; i >= 0 && rows < wanted; --i) pitches[rows++] = visible[i];
  if (!rows) return;
  auto xp = [&](int t) { return roll.x + (int)lround((t - melodyPage) * (double)roll.w / window); };
  auto tick = [&](int px) { return melodyPage + (px - roll.x) * (double)window / roll.w; };
  auto snapped = [&](double t) { return (int)lround(t / (in.alt ? 1 : snap)) * (in.alt ? 1 : snap); };
  auto pitchAt = [&](int py) { return pitches[Clamp((py - roll.y) / row, 0, rows - 1)]; };
  auto audition = [&](const MelodyEvent& e) {
    if (p->songBeat >= 0) return;
    const bool chord = e.tones && !lane.mono;
    for (int i = 0; i < (chord ? e.tones : 1); ++i) {
      const int pitch = e.pitch + (chord ? e.intervals[i] : 0);
      p->E().post(MSG_MELODY_AUDITION, baseSource,
                  Clamp(int(e.velocity) + (chord ? e.dynamics[i] : 0), 1, 127) + 256 * (Clamp(pitch - root, -127, 127) + 128) +
                  65536 * lane.mono + (Clamp(pitch, 0, 127) + 1) * 262144, &e);
    }
  };
  if (ui.mouseIn(keys) && in.pressed[0] && !ui.menu.open) {
    MelodyEvent preview = {};
    preview.pitch = (u8)pitchAt(in.my);
    preview.velocity = 100;
    audition(preview);
  }
  auto rectangle = [&](const MelodyEvent& e) {
    int r = 0;
    while (r < rows && pitches[r] != e.pitch) ++r;
    const int left = xp(e.start), right = xp(e.start + e.length);
    return r < rows ? Rect(left, roll.y + r * row + 1, Max(4, right - left), row - 2) : Rect(0,0,0,0);
  };
  cv.fill(Rect(keys.x, roll.y - 13, RR - keys.x, 13), Col.gRulerBg);
  cv.fill(roll, Col.laneEmpty);
  cv.pushClip(Rect(keys.x, roll.y, roll.r() - keys.x, roll.h));
  for (int r = 0; r < rows; ++r) {
    int pitch = pitches[r];
    const bool rootRow = SpreadPitchClass(pitch) == lane.key;
    const bool inScale = lane.hasPitch(pitch);
    const u32 ordinary = (r & 1) ? Col.laneEmpty : MixColor(Col.laneEmpty, Col.raised, 0.24f);
    const u32 color = rootRow ? MixColor(Col.laneEmpty, Col.accent, 0.19f)
                              : inScale && lane.scale ? MixColor(ordinary, Col.accent, 0.07f) : ordinary;
    Rect laneRect(keys.x, roll.y + r * row, roll.r() - keys.x, row - 1);
    cv.fill(laneRect, color);
    const char* name = kNoteNames[pitch % 12];
    const bool accidental = name[1] == '#';
    const u32 keyFace = rootRow ? MixColor(Col.raised, Col.accent, 0.30f) : accidental ? Col.raised : Col.panel;
    Rect keyRect(keys.x, laneRect.y, keys.w - (accidental ? 6 : 1), laneRect.h);
    cv.fill(keyRect, keyFace);
    cv.textBox(FONT_CAP, keyRect.inset(3, 0), Str::fmt("%s%d", name, pitch / 12 + gOctBase).c(), InkOnShown(keyFace));
  }
  cv.popClip();
  const int guide = Max(1, snap == 1 ? 240 : snap);
  const int spacing = guide * Max(1, (int)ceil(window * 8.0 / (roll.w * guide)));
  cv.pushClip(roll);
  for (int i = 0; i < lane.rangeCount; ++i) {
    const auto& range = lane.protectedRanges[i];
    cv.fill(Rect(xp(range.start), roll.y, Max(1, xp(range.end) - xp(range.start)), roll.h), WithA(Col.accent, 0.16f));
  }
  for (int t = melodyPage / spacing * spacing; t < melodyPage + window; t += spacing)
    cv.fill(Rect(xp(t), roll.y, 1, roll.h), Col.rulerLine);
  for (int t = melodyPage / kMelodyPPQ * kMelodyPPQ; t < melodyPage + window; t += kMelodyPPQ) {
    cv.fill(Rect(xp(t), roll.y, 1, roll.h), t % barTicks ? Col.frame : Col.gRulerText);
  }
  if (sq.playStep >= 0 && sq.playPattern == current) {
    const int play = AtomicLoad(&sq.playMelodyTick);
    cv.fill(Rect(xp(play), roll.y, 2, roll.h), Col.accent);
  }
  if (melodyView == 2) {
    for (int i = 0; i < lane.count; ++i) {
      const auto& chord = lane.events[i];
      for (int tone = 0; tone < chord.tones; ++tone) {
        if (!chord.intervals[tone]) continue;
        MelodyEvent preview = {};
        preview.pitch = (u8)(chord.pitch + chord.intervals[tone]);
        preview.start = MelodyToneStart(chord, tone);
        preview.length = Min(end, chord.start + MelodyGateTicks(chord)) - preview.start;
        if (preview.length < 1) continue;
        const Rect r = rectangle(preview);
        if (r.w) cv.rrect(Rect(r.x, r.y + r.h / 2, r.w, 2), 1, WithA(Col.accent, 0.65f));
      }
    }
  }
  int hovered = -1;
  for (int i = 0; i < lane.count; ++i) {
    const auto& e = lane.events[i];
    if (!matching(e) || e.start >= end) continue;
    const Rect r = rectangle(e);
    if (!r.w) continue;
    const bool on = edited(e);
    const u32 color = e.locked ? MixColor(Col.accent, Col.raised, 0.62f) : on ? Col.accent : MixColor(Col.accent, Col.raised, 0.28f);
    cv.rrect(r, 2, color);
    if (on) cv.frame(r, InkOnShown(color));
    if (melodyDragEdit && r.w > 10) {
      const auto& graph = kLanes[editLane];
      const int y = r.b() - 3 - (r.h - 5) * (e.editValue(editLane) - graph.mn) / (graph.mx - graph.mn);
      cv.fill(Rect(r.x + 2, y, Min(8, r.w - 8), 2), InkOnShown(color));
    }
    if (r.w > 8) cv.fill(Rect(r.r() - 3, r.y + 2, 1, Max(1, r.h - 4)), InkOnShown(color));
    if (r.w > 32 && (e.tones || e.tied))
      cv.textBox(FONT_CAP, r.inset(3, 0), e.tones ? kMelodyChords[e.quality].name : "Tie", InkOnShown(color));
    if (ui.mouseIn(roll) && r.contains(in.mx, in.my)) hovered = i;
  }
  if (melodyDrag == 3 && in.down[0]) {
    const Rect r(Min(melodyDragX,in.mx), Min(melodyDragY,in.my), abs(in.mx-melodyDragX)+1, abs(in.my-melodyDragY)+1);
    cv.fill(r, WithA(Col.accent, 0.2f));
    cv.frame(r, Col.accent);
  }
  cv.popClip();
  cv.pushClip(Rect(roll.x, roll.y - 13, roll.w, 13));
  for (int t = melodyPage / kMelodyPPQ * kMelodyPPQ; t < melodyPage + window; t += kMelodyPPQ)
    cv.textBox(FONT_CAP, Rect(xp(t) + 3, roll.y - 13, 36, 13),
               Str::fmt("%d.%d", t / barTicks + 1, (t % barTicks) / kMelodyPPQ + 1).c(), Col.gRulerText);
  cv.popClip();

  if (ui.mouseIn(roll) && in.my < NAV_Y && !melodyDrag && !ui.menu.open && !ui.active) {
    if (hovered >= 0) {
      const auto& e = lane.events[hovered];
      const Rect hit = rectangle(e);
      const bool edge = in.mx >= hit.r() - Min(7, hit.w / 3);
      if (!e.locked) cursor = edge ? CURSOR_WE : melodyDragEdit ? CURSOR_MODVAL : CURSOR_ARROW;
      if (melodyDragEdit && !edge) {
        char value[64];
        FormatLane(editLane, e.editValue(editLane), value);
        hint = Str::fmt("%s  %s", kLanes[editLane].name, value);
      } else {
        hint = Str::fmt("%s%d  Velocity %d  Gate %d%%  Probability %d%%", kNoteNames[e.pitch % 12],
                        e.pitch / 12 + gOctBase, e.velocity, e.gate, e.probability);
      }
      if (in.pressed[1] && canEdit && !e.locked) lane.erase(hovered);
      else if (in.pressed[0]) {
        if (in.shift || in.ctrl) melodyToggleSelection(e.id);
        else if (!edited(e)) { melodySelectionCount = 0; melodyToggleSelection(e.id); }
        if (!in.shift && !in.ctrl && !e.locked && canEdit) {
          if (!edge) audition(e);
          melodyDrag = edge ? 2 : melodyDragEdit ? 4 : 1;
          melodyEditLane = editLane;
          melodyEditDelta = 0;
          melodyDragBase = lane;
          melodyAnchorPitch = pitchAt(in.my);
          melodyDragX = in.mx;
          melodyDragY = in.my;
        }
      }
    } else {
      cursor = CURSOR_GRIDPEN;
      hint = "Click to place. Shift-drag to select. Option bypasses snap.";
      if (in.pressed[0]) {
        if (in.shift || in.ctrl) {
          if (!in.ctrl) melodySelectionCount = 0;
          melodyDrag = 3;
          melodyDragX = in.mx;
          melodyDragY = in.my;
        } else if (canEdit) {
          bind();
          MelodyEvent e = {};
          e.start = Clamp((int)floor(tick(in.mx) / (in.alt ? 1 : snap)) * (in.alt ? 1 : snap), 0, end - 1);
          e.length = Min(end - e.start, snap == 1 ? 240 : snap);
          e.pitch = (u8)(lane.scaleLock ? lane.nearestPitch(pitchAt(in.my)) : pitchAt(in.my));
          e.velocity = 100;
          e.gate = e.probability = 100;
          if (melodyView == 2) VoiceMelodyChord(lane, e, melodyVoicing);
          if (lane.add(e)) {
            audition(e);
            melodySelectionCount = 0;
            melodyToggleSelection(lane.events[lane.count - 1].id);
            melodyDrag = 2;
            melodyDragBase = lane;
            melodyDragX = in.mx;
            melodyDragY = in.my;
          }
        }
      }
    }
  }

  if (melodyDrag == 4 && in.down[0] && canEdit) {
    const auto& graph = kLanes[melodyEditLane];
    const float span = (float)(graph.mx - graph.mn);
    melodyEditDelta = Clamp(melodyEditDelta + (melodyDragY - in.my) * span / kDragEditPx * (in.shift ? .1f : 1.f), -span, span);
    melodyDragY = in.my;
    for (int i = 0; i < lane.count && i < melodyDragBase.count; ++i) {
      auto& note = lane.events[i];
      const auto& before = melodyDragBase.events[i];
      if (edited(note) && !note.locked && note.id == before.id)
        note.setEditValue(melodyEditLane, before.editValue(melodyEditLane) + (int)lroundf(melodyEditDelta));
    }
  } else if ((melodyDrag == 1 || melodyDrag == 2) && in.down[0] && (in.mx != melodyDragX || in.my != melodyDragY) && canEdit) {
    int dt = snapped(tick(in.mx) - tick(melodyDragX));
    int dp = pitchAt(in.my) - melodyAnchorPitch;
    if (melodyDrag == 1) {
      int first = end, last = 0;
      for (int i = 0; i < melodyDragBase.count; ++i) if (edited(melodyDragBase.events[i]) && !melodyDragBase.events[i].locked) {
        first = Min(first, melodyDragBase.events[i].start);
        last = Max(last, Min(end, melodyDragBase.events[i].start + melodyDragBase.events[i].length));
      }
      dt = Clamp(dt, -first, Max(-first, end - last));
    }
    for (int i = 0; i < lane.count && i < melodyDragBase.count; ++i) {
      auto& e = lane.events[i];
      if (!edited(e) || e.locked || e.id != melodyDragBase.events[i].id) continue;
      const auto& was = melodyDragBase.events[i];
      if (melodyDrag == 2) e.length = Clamp(was.length + dt, 1, Max(1, end - was.start));
      else {
        e.start = was.start + dt;
        e.length = was.length;
        int low = 0, high = 127;
        for (int j = 0; j < e.tones; ++j) { low = Max(low, -int(e.intervals[j])); high = Min(high, 127 - int(e.intervals[j])); }
        const int pitch = Clamp(was.pitch + dp, low, high);
        e.pitch = (u8)Clamp(lane.scaleLock && dp ? lane.nearestPitch(pitch) : pitch, low, high);
      }
    }
  }
  if (melodyDrag && !in.down[0]) {
    if (melodyDrag == 3) {
      const Rect box(Min(melodyDragX,in.mx), Min(melodyDragY,in.my), abs(in.mx-melodyDragX)+1, abs(in.my-melodyDragY)+1);
      for (int i = 0; i < lane.count; ++i) if (matching(lane.events[i])) {
        const Rect hit = box.intersect(rectangle(lane.events[i]));
        if (hit.w > 0 && hit.h > 0 && !edited(lane.events[i])) melodyToggleSelection(lane.events[i].id);
      }
    }
    melodyDrag = 0;
  }
  if (!melodyFocus || typingNow() || ui.menu.open || melodyDrag || panel != PANEL_NONE) return;
  for (int k = 0; k < in.nkeys; ++k) {
    const int key = in.keys[k];
    if (key == KEY_SELALL) {
      melodySelectionCount = 0;
      for (int i = 0; i < lane.count; ++i) if (matching(lane.events[i])) melodyToggleSelection(lane.events[i].id);
    } else if (key == KEY_DUPLICATE && canEdit) {
      duplicate();
    } else if (key == KEY_COPY || key == KEY_CUT) {
      melodyClipboardCount = 0;
      for (int i = 0; i < lane.count; ++i) if (edited(lane.events[i])) melodyClipboard[melodyClipboardCount++] = lane.events[i];
      if (key == KEY_CUT && canEdit) for (int i = lane.count - 1; i >= 0; --i)
        if (edited(lane.events[i]) && !lane.events[i].locked) lane.erase(i);
    } else if (key == KEY_PASTE && canEdit && melodyClipboardCount) {
      bind();
      int first = end;
      for (int i = 0; i < melodyClipboardCount; ++i) first = Min(first, melodyClipboard[i].start);
      const int at = ui.mouseIn(roll) ? Clamp(snapped(tick(in.mx)), 0, end - 1) : melodyPage;
      melodySelectionCount = 0;
      for (int i = 0; i < melodyClipboardCount; ++i) {
        auto n = melodyClipboard[i];
        if (!matching(n)) continue;
        n.start = at + n.start - first; n.id = 0; n.locked = 0;
        if (n.start < end && lane.add(n)) melodyToggleSelection(lane.events[lane.count - 1].id);
      }
    } else if ((key == KEY_DELETE || key == KEY_BACKSPACE) && canEdit) {
      for (int i = lane.count - 1; i >= 0; --i) if (edited(lane.events[i]) && !lane.events[i].locked) lane.erase(i);
      melodySelectionCount = 0;
    } else if (key == KEY_UP || key == KEY_DOWN) {
      const int dir = key == KEY_UP ? 1 : -1;
      transpose(in.shift ? 12 * dir : dir, false, !in.shift && in.ctrl);
    } else if (key == KEY_LEFT || key == KEY_RIGHT) {
      int first = end, last = 0;
      for (int i = 0; i < lane.count; ++i) if (edited(lane.events[i]) && !lane.events[i].locked) {
        first = Min(first, lane.events[i].start);
        last = Max(last, Min(end, lane.events[i].start + lane.events[i].length));
      }
      const int delta = Clamp(key == KEY_RIGHT ? snap : -snap, -first, Max(-first, end - last));
      forSelected([&](MelodyEvent& e) {
        if (!e.locked) e.start = Clamp(e.start + delta, 0, end - 1);
      });
    }
  }
}
