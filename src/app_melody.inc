// Bake the current arpeggiator settings while retaining the source events.
static bool RenderRecordedArp(Melody& lane, int end, const KeyboardArp& settings, const u32* selection, int selected) {
  Melody result = lane;
  MelodyArp arp = settings.settings;
  if (arp.mode == ARP_OFF) arp.mode = ARP_UP;
  arp.rate = Clamp(int(arp.rate), 0, kArpRates - 1);
  arp.octaves = Clamp(int(arp.octaves), 1, 4);
  bool used[kMelodyEvents] = {};
  bool changed = false;
  auto eligible = [&](int i) {
    const auto& e = lane.events[i];
    if (e.locked || e.expandedNote || e.hasExpandedNotes || e.start >= end || !e.probability) return false;
    if (!selected) return true;
    for (int j = 0; j < selected; ++j) if (selection[j] == e.id) return true;
    return false;
  };
  for (;;) {
    int first = -1;
    for (int i = 0; i < lane.count; ++i)
      if (!used[i] && eligible(i) && (first < 0 || lane.events[i].start < lane.events[first].start)) first = i;
    if (first < 0) break;
    const int start = lane.events[first].start;
    int members[kMelodyEvents], count = 0, finish = start;
    for (int i = 0; i < lane.count; ++i) if (!used[i] && eligible(i)) {
      const auto& e = lane.events[i];
      if (e.start < start || e.start > start + 60) continue;
      used[i] = true; members[count++] = i;
      finish = Max(finish, Min(end, e.start + MelodyTiedTicks(lane, e)));
      result.events[i].hasExpandedNotes = true;
    }
    if (finish <= start) continue;
    int step = 0, tick = start, heldBass = -1;
    while (tick < finish) {
      int pitches[128], velocities[128] = {}, n = 0;
      for (int j = 0; j < count; ++j) {
        const auto& e = lane.events[members[j]];
        if (e.start > tick || e.start + MelodyTiedTicks(lane, e) <= tick) continue;
        const int voices = e.tones ? e.tones : 1;
        for (int v = 0; v < voices; ++v) {
          const int pitch = Clamp(int(e.pitch) + (e.tones ? int(e.intervals[v]) : 0), 0, 127);
          if (!velocities[pitch]) pitches[n++] = pitch;
          velocities[pitch] = Max(velocities[pitch], Clamp(int(e.velocity) + (e.tones ? int(e.dynamics[v]) : 0), 1, 127));
        }
        const int bass = e.tones ? MelodyBassPitch(e) : -1;
        if (bass >= 0 && bass < 128) {
          if (!velocities[bass]) pitches[n++] = bass;
          velocities[bass] = Max(velocities[bass], int(e.velocity));
        }
      }
      const auto& shape = settings.shape;
      const int cell = shape.steps[step % Clamp(int(shape.length), 1, 32)];
      const int divisions = (cell & 3) + 1;
      const double swing = Clamp(int(shape.swing), 0, 100) * .005;
      const double duration = kArpRateTicks[arp.rate] * (step % 2 ? 1 - swing : 1 + swing);
      if (n) {
        if (arp.keepBass && n) {
          if (!step && n > 1) {
            int low = 0;
            for (int j = 1; j < n; ++j) if (pitches[j] < pitches[low]) low = j;
            heldBass = pitches[low];
            MelodyEvent bass = lane.events[first];
            bass.id = 0; bass.start = start; bass.length = finish - start; bass.pitch = pitches[low];
            bass.velocity = Clamp(velocities[pitches[low]], 1, 127);
            bass.tones = bass.tied = bass.bass = bass.arpBass = 0;
            bass.arp = {}; bass.chordRhythm = {}; bass.scaleDegrees = false;
            bass.hasExpandedNotes = false; bass.expandedNote = bass.rhythmBypass = true;
            bass.gate = 100; bass.setEditValue(LANE_REPEAT, 1);
            if (!result.add(bass)) return false;
            changed = true;
          }
          for (int j = 0; j < n; ++j) if (pitches[j] == heldBass) {
            for (int k = j; k + 1 < n; ++k) pitches[k] = pitches[k + 1];
            --n; break;
          }
        }
        if (n && arp.mode != ARP_AS_PLAYED) std::sort(pitches, pitches + n);
        for (int sub = 0; n && sub < divisions; ++sub) {
          const int at = tick + (int)lround(duration * sub / divisions);
          if (at >= finish) break;
          const int pitch = ArpPitch(pitches, n, arp, step);
          const int baseVel = velocities[pitch] ? velocities[pitch] : velocities[pitches[step % n]];
          double gate = ArpGate(arp, step * 4 + sub) / 100.0;
          if (shape.envelope == ARP_ENV_SHORT) gate *= .5;
          if (shape.envelope == ARP_ENV_LEGATO) gate = 1.05;
          MelodyEvent note = lane.events[first];
          note.id = 0; note.start = at;
          note.length = Min(finish - at, Max(1, (int)lround(duration / divisions * gate)));
          note.pitch = pitch;
          note.velocity = ArpVelocity(Clamp(baseVel, 1, 127), shape.velocityVariation, shape.accentAmount, (cell & 4) && !sub, step * 4 + sub);
          note.tones = note.tied = note.bass = note.arpBass = 0;
          note.arp = {}; note.chordRhythm = {}; note.scaleDegrees = false;
          note.hasExpandedNotes = false; note.expandedNote = true; note.rhythmBypass = true;
          note.gate = 100; note.setEditValue(LANE_REPEAT, 1);
          if (!result.add(note)) return false;
          changed = true;
        }
      }
      ++step;
      tick = start + (int)lround((step / 2) * 2.0 * kArpRateTicks[arp.rate] +
                                 (step % 2 ? kArpRateTicks[arp.rate] * (1 + swing) : 0));
    }
  }
  if (!changed) return false;
  result.renderedPlayback = 2; lane = result; return true;
}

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

void App::captureChordClipboardContext(const Melody& lane) {
  melodyClipboardChordRhythm = lane.rhythm[1];
  melodyClipboardKey = lane.key;
  melodyClipboardScale = lane.scale;
  melodyClipboardEngine = p->cur;
  melodyClipboardPattern = p->S().current;
}

void App::pasteMelody(Pattern& pattern, int at) {
  auto& lane = pattern.melody;
  const bool unbound = !lane.count && !lane.seed && !lane.root && !lane.source && !lane.nextId;
  const int source = Clamp(unbound ? p->selPad : lane.source, 0, Pattern::kRows - 1);
  if (pattern.trackLocked(source) || lane.count >= kMelodyEvents) return;
  const bool emptyLane = !lane.count;
  const bool sameChordSource = p->cur == melodyClipboardEngine && p->S().current == melodyClipboardPattern;
  if (melodyClipboardView == 2 && emptyLane) {
    lane.rhythm[1] = melodyClipboardChordRhythm;
    lane.key = melodyClipboardKey;
    lane.scale = melodyClipboardScale;
    lane.renderedPlayback = 1;
  }
  const int end = (int)lround(pattern.length * StepBeats(pattern.res) * kMelodyPPQ);
  int first = melodyClipboard[0].start;
  for (int i = 1; i < melodyClipboardCount; ++i) first = Min(first, melodyClipboard[i].start);
  at = Clamp(at, 0, end - 1);
  if (unbound) {
    lane.source = source;
    lane.root = Clamp(p->E().pads[source].p.note, 0, 127);
    if (melodyClipboardView != 2) lane.key = SpreadPitchClass(lane.root);
  }
  melodySelectionCount = 0;
  for (int i = 0; i < melodyClipboardCount; ++i) {
    auto note = melodyClipboard[i];
    if (melodyClipboardView == 2 && !emptyLane && !sameChordSource && !note.chordRhythm.steps) {
      note.chordRhythm = melodyClipboardChordRhythm;
      if (!note.chordRhythm.steps) note.chordRhythm.steps = 1;
    }
    note.start = at + note.start - first;
    note.id = 0;
    note.locked = 0;
    note.hasExpandedNotes = note.expandedNote = false;
    if (note.start < end && lane.add(note)) melodyToggleSelection(lane.events[lane.count - 1].id);
  }
  p->S().editorView = melodyView = melodyClipboardView;
  melodyFocus = true;
  melodyVoicingSelection = 0;
  p->publishMelodies();
  firstFrame = true;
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

bool App::importMelodicInstrument(const char* path, int layerIndex) {
  if (layerIndex < 0 || layerIndex >= Pad::kLayers) return false;
  const int index = p->cur;
  constexpr int anchor = kMelodicImportPad;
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
  const int keyboardPitch = AtomicLoad(&seq.keyboardPitch);
  bool keepRoot = false;
  if (keyboardPitch || lane.source == anchor) {
    for (int layer = 0; layer < Pad::kLayers; ++layer)
      keepRoot |= layer != layerIndex && source.layerSample(layer) != nullptr;
  }
  const int root = keepRoot ? (keyboardPitch ? abs(keyboardPitch) - 1 : lane.root) : sampleRoot;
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
    const int offset = pad - anchor;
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
  p->setKeyboardPitch(index, root + 1);
  seq.editorView = melodyView = 1;
  applyAllPads = true;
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
  p->setStatus(Str::fmt("Engine %d layer %d: %s%d (%s), %d chromatic pads",
                         index + 1, layerIndex + 1, kNoteNames[sampleRoot % 12], sampleRoot / 12 + gOctBase, rootSource,
                         count).c());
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
    melodyVoicing = lane.chordKeyVoicing;
    melodyCustomIntervals.active = false;
    melodyOctave = lane.root ? Clamp(lane.root + 12, 12, 127) : 71;
  }
  // Step mode has its own established toolbar and grid layout. Do not paint
  // the melodic source/arp/key controls over it.
  if (!melodyView) {
    static const char* const views[] = {"Step", "Melody", "Chord"};
    int tx = RX + 5;
    for (int i = 0; i < 3; ++i) {
      const int tw = i == 1 ? 60 : 48;
      if (btn(HashId("melody.view", i), Rect(tx, PATTERN_CONTROLS_Y, tw, 18), views[i], i == 0, true, nullptr, FONT_CAP)) {
        sq.editorView = melodyView = i;
        patternTool = PatternTool::Notes;
        melodyDrag = melodySelectionCount = 0;
        melodyFocus = i != 0;
        firstFrame = true;
        return;
      }
      tx += tw + 4;
    }
    return;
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
      for (int j = 0; !note.scaleDegrees && j < note.tones; ++j)
        if (pitch + note.intervals[j] < 0 || pitch + note.intervals[j] > 127) return;
      pitches[i] = pitch;
    }
    for (int i = 0; i < lane.count; ++i) if (included(lane.events[i])) {
      auto& note = lane.events[i];
      note.pitch = (u8)pitches[i];
      if (note.tones && note.scaleDegrees) VoiceMelodyChord(lane, note, ReadMelodyVoicing(note));
    }
  };
  if (melodyView == 2) {
    auto* chord = chosen();
    if (chord && chord->id != melodyVoicingSelection) {
      melodyVoicingSelection = chord->id;
      melodyVoicing = ReadMelodyVoicing(*chord);
      if (chord->customCount) {
        Str intervals;
        for (int i = 0; i < chord->customCount; ++i)
          intervals += Str::fmt(i ? ",%d" : "%d", chord->custom[i]).c();
        melodyCustomIntervals.setText(intervals.c());
      }
    }
  }
  const int top = PATTERN_CONTROLS_Y;
  const int available = RR - RX;
  const int bottom = Max(top + 61, NAV_Y - 1);
  cv.fill(Rect(RX, top, available, melodyView ? bottom - top : HEAD_Y - top), Col.panel);
  for (int line : {151, 169, 187, 205, 224}) cv.fill(Rect(RX, line, available, 1), Col.frame);
  int x = RX + 5, y = top + 2;
  const int controlsW = RR - 3;
  auto slot = [&](int width) {
    if (x + width > controlsW) { x = RX + 5; y += 18; }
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
    if (melodyUtility && (i == 0 || (melodyUtility == 2 && i != 2) ||
                          (melodyUtility == 3 && i != phraseFrom))) { melodyUtility = 0; genOpen = false; }
    sq.editorView = melodyView = i;
    patternTool = PatternTool::Notes;
    // Chord mode starts in its explicit single-key input mode. Keep the
    // setting once the user has changed it, rather than silently forcing it
    // back on every frame.
    if (i == 2 && !lane.chordKeys) lane.chordKeys = true;
    melodyDrag = melodySelectionCount = 0;
    melodyFocus = i != 0;
    firstFrame = true;
    return;
  }
  // Keep the shared source controls left-aligned and use the open right side
  // of the header for the connected arpeggiator control.
  x = Max(RX + 5, controlsW - 214); y = 153;
  auto engineArp = sq.keyboardArp;
  Rect arpPower = slot(65);
  Rect arpSettings(arpPower.r(), arpPower.y, 145, arpPower.h);
  x = arpSettings.r() + 8;
  cv.frame(Rect(arpPower.x - 1, arpPower.y - 1, 212, 20), Col.frame);
  if (btn(HashId("melody.arpPower"), arpPower, engineArp.enabled ? "Arp On" : "Arp Off",
          engineArp.enabled, true, "Arpeggiator for pattern and incoming MIDI")) {
    engineArp.enabled = !engineArp.enabled;
    p->setKeyboardArp(p->cur, engineArp);
  }
  if (btn(HashId("melody.arpPanel"), arpSettings,
          "Arp Settings...", melodyArpPanel, true, "Open arpeggiator settings")) {
    melodyArpPanel = !melodyArpPanel;
    if (melodyArpPanel) {
      const int w = Min(560, W - 8), h = 280;
      arpAnchorX = Clamp(arpSettings.x + (arpSettings.w - w) / 2, 4, Max(4, W - w - 4));
      arpAnchorY = Clamp(189, 4, Max(4, H - h - 4));
    } else arpPanelDrag = false;
  }
  x = RX + 5; y = 153;
  const int root = rebinding ? Clamp(source.p.note, 0, 127) : lane.root;
  const int keyboardPitch = AtomicLoad(&sq.keyboardPitch);
  static const char* const snapNames[] = {"1/4", "1/4.", "1/4T", "1/8", "1/16", "1/8.", "1/8T", "1/16.", "1/16T", "1/32", "1/32.", "1/32T", "1/64", "1/64.", "1/64T", "Off"};
  static const int snapTicks[] = {960,1440,640,480,240,720,320,360,160,120,180,80,60,90,40,1};
  const int snap = snapTicks[melodySnap];
  if (button("melody.keyboard", "MIDI Keys", 70, keyboardPitch > 0, true,
             "Chromatic keyboard input for this source")) {
    bind();
    p->setKeyboardPitch(p->cur, keyboardPitch > 0 ? -keyboardPitch : root + 1);
  }
  if (melodyView == 2) {
    if (button("chord.singleKey", "Single Key", 78, lane.chordKeys, canEdit,
               "One MIDI key plays or records the selected chord voicing")) {
      lane.chordKeys = !lane.chordKeys;
      p->publishMelodies();
    }
  } else {
    static const char* const voiceModes[] = {"Poly", "Mono", "Legato"};
    int voice = menu("melody.voice", voiceModes[Clamp(lane.mono, 0, 2)], voiceModes, 3, 68, canEdit);
    if (voice >= 0) { bind(); lane.mono = voice; }
  }
  int picked = menu("melody.snap", Str::fmt("Snap %s", snapNames[melodySnap]).c(), snapNames,
                    int(sizeof snapTicks / sizeof *snapTicks), 76);
  if (picked >= 0) melodySnap = picked;
  MelodyEvent* selected = chosen();
  static const char* const selectionNames[] = {"Select All", "Invert Selection", "Select None"};
  picked = menu("melody.select", "Select", selectionNames, 3, 72, lane.count != 0);
  if (picked >= 0) {
    bool was[kMelodyEvents] = {};
    for (int i = 0; i < lane.count; ++i) was[i] = edited(lane.events[i]);
    melodySelectionCount = 0;
    for (int i = 0; i < lane.count; ++i)
      if (matching(lane.events[i]) && (picked == 0 || (picked == 1 && !was[i])))
        melodyToggleSelection(lane.events[i].id);
    selected = chosen();
    melodyFocus = true;
  }
  for (int amount : {-1, 1, -12, 12}) {
    if (amount == -1 || amount == -12) {
      Rect caption = slot(amount == -1 ? 51 : 42);
      cv.textBox(FONT_CAP, caption, amount == -1 ? "Semitone" : "Octave", Col.panelInk);
    }
    const char* id = amount == -1 ? "melody.semiDown" : amount == 1 ? "melody.semiUp" :
                     amount == -12 ? "melody.octDown" : "melody.octUp";
    Rect arrow = slot(20);
    if (btn(HashId(id), arrow, "", false, canEdit && selected, "Transpose selected notes")) {
      transpose(amount, false); melodyFocus = true;
    }
    const float cx = arrow.x + arrow.w * .5f, cy = arrow.y + arrow.h * .5f;
    const float dir = amount < 0 ? 1.f : -1.f;
    const u32 ink = canEdit && selected ? Col.text : Col.textDim;
    cv.line(cx, cy - dir * 4, cx, cy + dir * 4, 1.4f, ink);
    cv.line(cx, cy + dir * 4, cx - 3, cy + dir, 1.4f, ink);
    cv.line(cx, cy + dir * 4, cx + 3, cy + dir, 1.4f, ink);
  }
  const int oldZoom = melodyZoom;
  int requestedZoom = melodyZoom;
  x = RX + 5; y = 171;
  int scale = Clamp(lane.scale, 0, kSpreadScaleCount - 1);
  const bool chordMode = melodyView == 2;
  auto followScale = [&] {
    for (int i = 0; i < lane.count; ++i) {
      auto& chord = lane.events[i];
      if (chord.tones && chord.scaleDegrees && !chord.locked) VoiceMelodyChord(lane, chord, ReadMelodyVoicing(chord));
    }
  };
  if (chordMode) {
    static const char* const modes[] = {"Free Chord", "Scale Degree"};
    picked = menu("chord.mode", modes[melodyVoicing.scaleDegrees], modes, 2, 102, canEdit);
    if (picked >= 0) {
      bind();
      melodyVoicing.scaleDegrees = picked == 1;
      melodyVoicing.quality = picked ? kMelodyChordCount - 2 : 0;
      if (picked && !scale) lane.scale = scale = 1;
      forSelected([&](MelodyEvent& note) { if (!note.locked) VoiceMelodyChord(lane, note, melodyVoicing); });
    }
  }
  if (!chordMode || melodyVoicing.scaleDegrees) {
    const char* scaleNames[kSpreadScaleCount];
    for (int i = 0; i < kSpreadScaleCount; ++i) scaleNames[i] = kSpreadScales[i].name;
    picked = menu("melody.key", kNoteNames[lane.key], kNoteNames, 12, 48, canEdit);
    if (picked >= 0) { bind(); lane.key = picked; followScale(); }
    const int first = chordMode ? 1 : 0;
    picked = menu("melody.scale", scaleNames[scale], scaleNames + first, kSpreadScaleCount - first, 118, canEdit);
    if (picked >= 0) { bind(); lane.scale = scale = picked + first; followScale(); }
  }
  if (chordMode && melodyVoicing.scaleDegrees) {
    static const char* const degrees[] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII"};
    const int count = kSpreadScales[scale].count;
    picked = menu("chord.degree", degrees[Clamp(lane.chordDegree, 0, count - 1)], degrees, count, 56, canEdit);
    if (picked >= 0) {
      lane.chordDegree = picked;
      const int pc = SpreadPitchClass(lane.key + SpreadInterval(kSpreadScales[scale], picked));
      forSelected([&](MelodyEvent& note) {
        if (!note.locked) { note.pitch = NearestPitchClass(note.pitch, pc); VoiceMelodyChord(lane, note, melodyVoicing); }
      });
    }
  }
  if (chordMode && !melodyVoicing.scaleDegrees) {
    const char* names[kMelodyChordCount - 1];
    for (int i = 0; i < kMelodyChordCount - 2; ++i) names[i] = kMelodyChords[i].name;
    names[kMelodyChordCount - 2] = "Custom";
    int quality = melodyVoicing.quality == kMelodyChordCount - 1 ? kMelodyChordCount - 2 : Clamp(melodyVoicing.quality, 0, kMelodyChordCount - 3);
    picked = menu("melody.quality", names[quality], names, kMelodyChordCount - 1, 108, canEdit);
    if (picked >= 0) {
      melodyVoicing.quality = picked == kMelodyChordCount - 2 ? kMelodyChordCount - 1 : picked;
      forSelected([&](MelodyEvent& e) { if (!e.locked) VoiceMelodyChord(lane, e, melodyVoicing); });
    }
  }
  if (!chordMode) {
    bool hasSelection = false;
    for (int i = 0; i < lane.count; ++i) hasSelection |= edited(lane.events[i]) && !lane.events[i].locked;
    static const char* const normalTargets[] = {"Selected notes", "Entire pattern"};
    static const char* const noSelectionTargets[] = {"!Selected notes", "Entire pattern"};
    const auto* targets = hasSelection ? normalTargets : noSelectionTargets;
    picked = menu("melody.scaleQuantize", "Scale Quantize", targets, 2, 98, canEdit && lane.count && scale != 0);
    if (ui.menu.open && ui.menu.owner == HashId("melody.scaleQuantize") && !hasSelection) ui.menu.checked = 1;
    if (picked == 0 && !hasSelection) p->setStatus("Select notes to quantize");
    else if (picked >= 0) {
      for (int i = 0; i < lane.count; ++i)
        if (!lane.events[i].locked && (picked == 1 || edited(lane.events[i]))) QuantizeMelodyEvent(lane, lane.events[i]);
      p->publishMelodies();
    }
  }
  if (chordMode && button("chord.advanced", "Voicing...", 75, melodyVoicingPanel)) {
    melodyVoicingPanel = !melodyVoicingPanel;
    voicingAnchorX = x - 79;
  }
  if (chordMode && button("chord.patternRhythm", "Pattern Rhythm", 105,
                           genOpen && rhythmPage && !rhythmPreviewChord && rhythmPreviewKind == 1, canEdit,
                           "Edit the rhythm for the entire chord pattern")) {
    if (genOpen && rhythmPage && !rhythmPreviewChord && rhythmPreviewKind == 1) {
      cancelRhythmPreview(); genOpen = false;
    } else {
      melodyUtility = 0; genOpen = true; chordRhythmPanel = false;
      beginRhythmPreview(1);
    }
  }
  if (chordMode && button("chord.rhythm", "Chord Rhythm", 100, chordRhythmPanel, canEdit && chosen() && melodySelectionCount == 1,
                          "Edit the selected chord's rhythm")) {
    if (chordRhythmPanel) cancelRhythmPreview();
    else if (auto* chord = chosen()) {
      genOpen = false; melodyVoicingPanel = false;
      beginRhythmPreview(1, chord->id);
      chordRhythmPanel = true; chordRhythmAnchorX = x - 100;
    }
  }
  if (!chordMode && button("melody.rhythm", "Rhythm...", 72, genOpen && rhythmPage != 0, canEdit,
                          "Edit the melody rhythm")) {
    if (genOpen && rhythmPage) { cancelRhythmPreview(); genOpen = false; }
    else { melodyUtility = 0; genOpen = true; beginRhythmPreview(0); }
  }
  if (chordMode && button("chord.extractBass", "Extract Bass...", 99, genOpen && melodyUtility == 2, canEdit,
                          "Send a bassline from this chord pattern to another engine")) {
    if (genOpen && melodyUtility == 2) { genOpen = false; melodyUtility = 0; }
    else {
      if (rhythmPreviewEngine >= 0) cancelRhythmPreview();
      bassFromIdeas = false; melodyUtility = 2; genOpen = true; bassTarget = (p->cur + 1) % Plugin::kEngines;
      bassPad = p->enginePadView[bassTarget].pad;
      bassPattern = p->seqs[bassTarget].current;
    }
  }
  if (button("melody.copyEngine", "Copy to...", 76, genOpen && melodyUtility == 3, canEdit,
             "Copy this phrase to another engine or pattern")) {
    if (genOpen && melodyUtility == 3) { genOpen = false; melodyUtility = 0; }
    else {
      if (rhythmPreviewEngine >= 0) cancelRhythmPreview();
      phraseFrom = chordMode ? 2 : 1; phraseTo = phraseFrom;
      phraseTarget = (p->cur + 1) % Plugin::kEngines;
      phrasePattern = p->seqs[phraseTarget].current;
      melodyUtility = 3; genOpen = true;
    }
  }
  if (!chordMode) melodyVoicingPanel = false;
  // The shared voicing panel is drawn after the header.
  if (!chordMode && lane.mono) {
    int glide = number("melody.glide", "Portamento time in milliseconds", lane.glideMs, 0, 1000, 64, "%.0f ms");
    if (glide != lane.glideMs && canEdit) lane.glideMs = glide;
  }
  char padLabel[12]; PadLabel(baseSource, padLabel);
  if (button("melody.source", Str::fmt("Source %s", padLabel).c(), 80, false,
             canEdit && !pattern.trackLocked(Clamp(p->selPad, 0, Pattern::kRows - 1)),
             "Use the selected pad as the melodic source")) {
    bind(); lane.source = Clamp(p->selPad, 0, Pattern::kRows - 1);
    lane.root = Clamp(p->E().pads[lane.source].p.note, 0, 127);
    if (keyboardPitch) p->setKeyboardPitch(p->cur, keyboardPitch > 0 ? lane.root + 1 : -(lane.root + 1));
  }
  int newRoot = number("melody.root", "Source root pitch", root, 0, 127, 60, "%.0f root");
  if (newRoot != root && canEdit) {
    bind(); lane.root = newRoot;
    if (keyboardPitch) p->setKeyboardPitch(p->cur, keyboardPitch > 0 ? newRoot + 1 : -(newRoot + 1));
  }
  if (chordMode && melodyVoicing.quality == kMelodyChordCount - 1 && !melodyVoicing.scaleDegrees) {
    if (melodyCustomIntervals.text.empty()) melodyCustomIntervals.setText("0,4,7");
    Rect r = slot(100); cv.rrect(r, 2, Col.raised);
    if (textField(HashId("chord.custom"), melodyCustomIntervals, r, FONT_SMALL, Col.text, 40) == TEXT_ENTER) {
      const char* text = melodyCustomIntervals.text.c(); int n = 0;
      while (*text && n < kMelodyTones) {
        char* next; long value = strtol(text, &next, 10); if (next == text) break;
        melodyVoicing.custom[n++] = (signed char)Clamp(value, -36L, 48L);
        text = next; while (*text == ' ' || *text == ',') ++text;
      }
      if (n) { melodyVoicing.customCount = n; forSelected([&](MelodyEvent& e) { if (!e.locked) VoiceMelodyChord(lane, e, melodyVoicing); }); }
    }
  }
  {
    bool expanded = false, unrendered = false;
    for (int i = 0; i < lane.count; ++i) {
      expanded |= lane.events[i].hasExpandedNotes;
      unrendered |= lane.events[i].tones && !lane.events[i].hasExpandedNotes && lane.events[i].start < end;
    }
    if (expanded && button("chord.playPart", lane.renderedPlayback == 1 ? "Play Chords" : "Play Melody",
                           96, lane.renderedPlayback == 2, true,
                           "Switch playback between the original chords and rendered melody")) {
      lane.renderedPlayback = lane.renderedPlayback == 1 ? 2 : 1;
      p->publishMelodies();
    }
    if (melodyView == 2 && unrendered &&
        button("chord.render", "Render to Melody", 120, false, canEdit,
               "Bake chord rhythm into editable melody notes, keeping the original chords")) {
      if (ForkMelodyChords(lane, end, -1)) {
        sq.editorView = melodyView = 1;
        melodySelectionCount = 0; melodyFocus = true; firstFrame = true;
        p->publishMelodies();
        return;
      }
      p->setStatus("There isn't room for the rendered notes in this pattern.");
    }
  }
  if (melodyView == 2) {
    bool expanded = false;
    for (int i = 0; i < lane.count; ++i) expanded |= lane.events[i].hasExpandedNotes;
    if (expanded && button("chord.rebuild", "Rebuild Chords", 105, false, canEdit,
                           "Restore original chords and remove their expanded notes")) {
      for (int i = lane.count - 1; i >= 0; --i) {
        if (lane.events[i].expandedNote) lane.erase(i);
        else lane.events[i].hasExpandedNotes = false;
      }
      melodySelectionCount = 0;
      return;
    }
  }
    if (melodyView == 2 && melodyVoicing.quality == kMelodyChordCount - 1) {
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
  x = RX + 5; y = 189;
  const bool toggleDragEdit = false;
  const int editLane = melodyDragTarget;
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
    if (button("note.legato", "Legato", 56, false, canEdit,
               "Extend each selected note to the start of the next note")) {
      bind();
      // Legato is deliberately a one-shot edit: each selected event reaches
      // the next chronological event without changing its start or gate.
      for (int i = 0; i < lane.count; ++i) {
        MelodyEvent& note = lane.events[i];
        if (!edited(note) || note.locked) continue;
        int next = INT_MAX;
        for (int j = 0; j < lane.count; ++j) {
          if (j == i || lane.events[j].locked || lane.events[j].start <= note.start) continue;
          next = Min(next, lane.events[j].start);
        }
        if (next != INT_MAX)
          note.length = Clamp(Max(note.length, next - note.start), 1, kMelodyMaxTicks);
      }
    }
    if (button("note.duplicate", "Duplicate", 69, false, canEdit)) duplicate();
    if (button("note.delete", "Delete", 58, false, canEdit)) {
      for (int i = lane.count - 1; i >= 0; --i) if (edited(lane.events[i]) && !lane.events[i].locked) lane.erase(i);
      melodySelectionCount = 0;
    }
  }

  if (melodyView == 2 && canEdit) {
    auto voicing = melodyVoicing;
    voicing.arpBass = 0;
    voicing.arp = {};
    lane.chordKeyVoicing = voicing;
  }

  y = MELODY_GRID_Y - 34;
  const int fullHeight = Max(0, bottom - y - 34);
  const int navHeight = fullHeight >= 45 ? 17 : 0;
  const int graphHeight = fullHeight >= 115 ? (melodyGraphVisible ? 76 : 20) : 0;
  const Rect roll(RX + 48, y + 34, Max(20, RR - RX - 53), fullHeight - navHeight - graphHeight);
  const Rect keys(RX + 4, roll.y, 43, roll.h);
  if (roll.h < 10) return;
  if (in.pressed[0] && (in.my >= HEAD_Y || in.mx < RX))
    melodyFocus = Rect(keys.x, roll.y, RR - keys.x, roll.h + navHeight).contains(in.mx, in.my);
  if (toggleDragEdit) melodyFocus = true;
  auto visibleTicks = [&](int zoom) { return Max(1, (end + zoom - 1) / zoom); };
  double anchor = .5;
  if (navHeight && roll.w > 150) {
    auto nav = [&](const char* id, const char* label, int x, int w, bool enabled, const char* tip) {
      return btn(HashId(id), Rect(x, roll.b() + 1, w, 15), label, false, enabled, tip, FONT_CAP);
    };
    if (nav("melody.pitchLess", "P-", keys.x, 20, melodyPitchZoom > -3, "Zoom out on pitch")) --melodyPitchZoom;
    if (nav("melody.pitchMore", "P+", keys.x + 21, 20, melodyPitchZoom < 3, "Zoom in on pitch")) ++melodyPitchZoom;
    if (nav("melody.timeLess", "-", roll.r() - 70, 18, melodyZoom > 1, "Zoom out on time")) requestedZoom = melodyZoom - 1;
    if (nav("melody.timeMore", "+", roll.r() - 50, 18, melodyZoom < 16, "Zoom in on time")) requestedZoom = melodyZoom + 1;
    if (nav("melody.fit", "Fit", roll.r() - 30, 30, melodyZoom > 1 || melodyPitchZoom != 0, "Fit pattern width and reset pitch zoom")) {
      requestedZoom = 1;
      melodyPitchZoom = 0;
    }
  }
  if (graphHeight && IsMelodyEditLane(editLane)) {
    const int graphWindow = visibleTicks(melodyZoom);
    const Rect header(keys.x, roll.b() + navHeight, roll.r() - keys.x, 20);
    const Rect graph(roll.x, header.b(), roll.w, graphHeight - 20);
    const auto& info = kLanes[editLane];
    cv.fill(header, Col.labBg);
    if (btn(HashId("melody.graph.collapse"), Rect(header.x, header.y, 19, 19),
            melodyGraphVisible ? "v" : ">", false, true, "Expand or collapse the graph lane", FONT_CAP))
      melodyGraphVisible = !melodyGraphVisible;
    BuildGraphMenu(&p->E(), p->selPad, nullptr, true, false, true);
    const int graphPick = GraphMenuPick(dropdown(HashId("melody.graph.type"),
        Rect(header.x + 43, header.y, 130, 19), LaneTitle(p->E(), p->selPad, editLane), kGraphMenu, gGraphMenuCount));
    if (IsMelodyEditLane(graphPick)) melodyDragTarget = graphPick;
    if (btn(HashId("melody.graph.paint"), Rect(header.x + 177, header.y, 48, 19),
            "Paint", melodyGraphPaint, canEdit, "Paint graph values across notes", FONT_CAP))
      melodyGraphPaint = !melodyGraphPaint;
    const u32 shapeMenu = HashId("melody.graph.shapes");
    const Rect gear(header.x + 21, header.y, 20, 19);
    if (iconBtn(HashId("melody.graph.gear"), gear, ICON_GEAR, false, canEdit, "Graph shapes"))
      ui.openMenu(shapeMenu, gear.x, gear.b(), kShapeItems, 15);
    const int shape = ui.menuResult(shapeMenu);
    if (shape >= 0 && shape < 15 && canEdit) {
      u32 seed = (u32)(NowSeconds() * 1000) | 1u;
      const auto& li = kLanes[editLane];
      for (int i = 0; i < lane.count; ++i) {
        auto& n = lane.events[i];
        if (!matching(n) || n.locked || (melodySelectionCount && !edited(n))) continue;
        const float v = GearShape(shape, n.start, end, seed);
        n.setEditValue(editLane, (int)lround(li.mn + v * (li.mx - li.mn)));
      }
    }
    if (melodyGraphVisible) {
    cv.fill(graph, Col.gDark);
    const int span = Max(1, info.mx - info.mn);
    const u32 gid = HashId("melody.graph.drag");
    const u32 paintId = HashId("melody.graph.paintStroke");
    auto graphX = [&](const MelodyEvent& n) {
      return graph.x + (n.start - melodyPage) * graph.w / graphWindow;
    };
    cv.pushClip(graph);
    for (int i = 0; i < lane.count; ++i) {
      const auto& n = lane.events[i];
      if (!matching(n) || n.start < melodyPage || n.start >= melodyPage + graphWindow) continue;
      const int gx = graphX(n);
      const int gy = graph.b() - 3 - (graph.h - 6) * (n.editValue(editLane) - info.mn) / span;
      const u32 barInk = edited(n) ? Col.accentHi : Col.accent;
      cv.fill(Rect(gx, gy, 7, Max(1, graph.b() - 2 - gy)), barInk);
      cv.fill(Rect(gx, gy, 7, 2), MixColor(barInk, Col.text, .35f));
      if (!melodyGraphPaint && canEdit && !n.locked && ui.mouseIn(Rect(gx - 3, graph.y, 10, graph.h))) {
        hint = "Drag to edit this note's graph value";
        if (in.pressed[0] && !ui.active) {
          ui.active = gid; melodyGraphIndex = i;
          ui.dragY0 = (float)in.my;
          if (!edited(n)) { melodySelectionCount = 0; melodyToggleSelection(n.id); }
          melodyDragBase = lane;
        }
      }
    }
    cv.popClip();
    if (melodyGraphPaint && canEdit && !ui.active && ui.mouseIn(graph) && in.pressed[0]) {
      ui.active = paintId;
      melodyGraphPaintX = in.mx;
      melodyGraphPaintY = in.my;
    }
    if (ui.active == paintId) {
      if (melodyGraphPaint && canEdit && (in.down[0] || in.released[0])) {
        const int x0 = melodyGraphPaintX, y0 = melodyGraphPaintY;
        const int x1 = Clamp(in.mx, graph.x, graph.r() - 1);
        const int y1 = Clamp(in.my, graph.y, graph.b() - 1);
        const int left = Min(x0, x1), right = Max(x0, x1);
        for (int i = 0; i < lane.count; ++i) {
          auto& n = lane.events[i];
          if (!matching(n) || n.locked || n.start < melodyPage || n.start >= melodyPage + graphWindow) continue;
          const int gx = graphX(n);
          if (gx + 6 < left || gx > right) continue;
          const int at = Clamp(gx, left, right);
          const double fraction = x1 == x0 ? 1.0 : (at - x0) / double(x1 - x0);
          const double y = y0 + (y1 - y0) * fraction;
          const double level = Clamp((graph.b() - 3 - y) / Max(1, graph.h - 6), 0.0, 1.0);
          n.setEditValue(editLane, (int)lround(info.mn + level * span));
        }
        melodyGraphPaintX = x1;
        melodyGraphPaintY = y1;
      } else ui.active = 0;
    }
    if (ui.active == gid) {
      if (in.down[0] && canEdit) {
        const int delta = (int)lround((ui.dragY0 - in.my) * span / Max(1, graph.h - 6));
        for (int i = 0; i < lane.count && i < melodyDragBase.count; ++i)
          if (edited(lane.events[i]) && !lane.events[i].locked && lane.events[i].id == melodyDragBase.events[i].id)
            lane.events[i].setEditValue(editLane, melodyDragBase.events[i].editValue(editLane) + delta);
      } else { ui.active = 0; melodyGraphIndex = -1; }
    }
    }
  }
  const bool overRoll = ui.mouseIn(roll), overKeys = ui.mouseIn(keys);
  const bool canNavigate = !melodyDrag && !ui.menu.open && !ui.active;
  if (overRoll && canNavigate && in.ctrl && in.wheel) {
    anchor = Clamp((in.mx - roll.x) / (double)roll.w, 0.0, 1.0);
    requestedZoom = Clamp(melodyZoom + (in.scrollY() > 0 ? 1 : -1), 1, 16);
  }
  melodyZoom = requestedZoom;
  const int window = visibleTicks(melodyZoom);
  if (oldZoom != melodyZoom)
    melodyPage += (int)lround(anchor * (visibleTicks(oldZoom) - window));
  auto panBar = [&](const char* id, Rect track, bool vertical, int content, int span, int position, const char* tip) {
    const int maximum = Max(0, content - span);
    position = Clamp(position, 0, maximum);
    const int size = vertical ? track.h : track.w;
    if (size < 16) return position;
    const int extent = Clamp((int)lround(size * (double)span / Max(1, content)), 12, size);
    const int travel = size - extent;
    auto thumb = [&] { return maximum ? (int)lround(position * (double)travel / maximum) : 0; };
    const u32 barId = HashId(id);
    const bool hot = ui.mouseIn(track);
    const int at = vertical ? in.my - track.y : in.mx - track.x;
    if (hot && travel && canNavigate && in.pressed[0]) {
      if (at < thumb() || at >= thumb() + extent)
        position = Clamp((int)lround((at - extent * .5) * maximum / travel), 0, maximum);
      ui.active = barId;
      ui.dragY0 = (float)at;
      ui.dragV0 = (float)position;
    }
    if (ui.active == barId) {
      if (in.down[0] && travel)
        position = Clamp((int)lround(ui.dragV0 + (at - ui.dragY0) * maximum / travel), 0, maximum);
      else ui.active = 0;
    }
    cv.rrect(track, 2, MixColor(Col.panel, Col.navThumb, .25f));
    if (maximum) {
      const Rect hand = vertical ? Rect(track.x, track.y + thumb(), track.w, extent)
                                 : Rect(track.x + thumb(), track.y, extent, track.h);
      cv.rrect(hand, 2, hot || ui.active == barId ? Col.accent : Col.navThumb);
      if (hot || ui.active == barId) hint = tip;
    }
    return position;
  };
  int visible[128];
  const int count = MelodyPitchRows(lane, melodyView == 2, end, visible);
  if (!count) return;
  const int row = Max(5, Clamp(fullHeight / 12, 10, 17) + melodyPitchZoom * 3);
  const int wanted = Min(count, roll.h / row + 1);
  int topPitch = wanted - 1;
  for (int i = wanted; i < count && visible[i] <= melodyOctave; ++i) topPitch = i;
  if ((overRoll || overKeys) && canNavigate && !(overRoll && in.ctrl && in.wheel)) {
    if ((in.shift && in.wheel) || in.hwheel) {
      const double wheel = in.hwheel ? in.scrollX() : -in.scrollY();
      melodyPage += (int)lround(wheel * window / 7.0);
    } else if (in.wheel) {
      topPitch = Clamp(topPitch + (int)lround(in.scrollY() * 3), wanted - 1, count - 1);
    }
  }
  melodyPage = Clamp(melodyPage, 0, Max(0, end - window));
  if (navHeight && roll.w > 150)
    melodyPage = panBar("melody.timePan", Rect(roll.x, roll.b() + 4, roll.w - 76, 10), false,
                        end, window, melodyPage, "Drag to pan across the pattern");
  topPitch = count - 1 - panBar("melody.pitchPan", Rect(roll.r(), roll.y, 5, roll.h), true,
                               count, wanted, count - 1 - topPitch, "Drag to pan across pitches");
  melodyOctave = visible[topPitch];
  int pitches[128], rows = 0;
  for (int i = topPitch; i >= 0 && rows < wanted; --i) pitches[rows++] = visible[i];
  if (!rows) return;
  auto xp = [&](int t) { return roll.x + (int)lround((t - melodyPage) * (double)roll.w / window); };
  auto tick = [&](int px) { return melodyPage + (px - roll.x) * (double)window / roll.w; };
  if (ui.mouseIn(roll) && in.pressed[0]) patternEditTick = Clamp((int)lround(tick(in.mx)), 0, end - 1);
  auto snapped = [&](double t) { return (int)lround(t / (in.alt ? 1 : snap)) * (in.alt ? 1 : snap); };
  auto pitchAt = [&](int py) { return pitches[Clamp((py - roll.y) / row, 0, rows - 1)]; };
  auto audition = [&](const MelodyEvent& e) {
    if (p->songBeat >= 0) return;
    const bool chord = e.tones && !lane.mono;
    auto play = [&](int pitch, int velocity) {
      p->E().post(MSG_MELODY_AUDITION, baseSource,
                  Clamp(velocity, 1, 127) + 256 * (Clamp(pitch - root, -127, 127) + 128) +
                  65536 * lane.mono + (Clamp(pitch, 0, 127) + 1) * 262144, &e);
    };
    for (int i = 0; i < (chord ? e.tones : 1); ++i) {
      play(e.pitch + (chord ? e.intervals[i] : 0), e.velocity + (chord ? e.dynamics[i] : 0));
    }
    if (chord && MelodyBassPitch(e) >= 0) play(MelodyBassPitch(e), e.velocity);
  };
  if (!ui.menu.open && ui.mouseIn(keys) && (in.pressed[0] || (in.down[0] && melodyPreviewEngine == p->cur))) {
    const int pitch = pitchAt(in.my);
    if (p->songBeat < 0 && (melodyPreviewPitch != pitch || melodyPreviewEngine != p->cur)) {
      if (melodyPreviewEngine >= 0) p->engs[melodyPreviewEngine].post(MSG_MELODY_KEY, 0, -1);
      p->E().post(MSG_MELODY_KEY, baseSource, pitch);
      melodyPreviewPitch = pitch;
      melodyPreviewEngine = p->cur;
    }
  }
  auto rectangle = [&](const MelodyEvent& e) {
    int r = 0;
    while (r < rows && pitches[r] != e.pitch) ++r;
    const int left = xp(e.start), right = xp(e.start + e.length);
    return r < rows ? Rect(left, roll.y + r * row + 1, Max(4, right - left), row - 2) : Rect(0,0,0,0);
  };
  cv.fill(Rect(keys.x, roll.y - 13, RR - keys.x, 13), Col.gRulerBg);
  const Rect pasteRuler(roll.x, roll.y - 13, roll.w, 13);
  drawPatternSelectionTools(Rect(RX + 5, pasteRuler.y, 17, 13), Rect(RX + 25, pasteRuler.y, 17, 13));
  const bool marqueeMode = patternTool == PatternTool::Marquee;
  const bool rangeMode = patternTool == PatternTool::Range;
  if (rangeMode && !ui.menu.open && !ui.active && (ui.mouseIn(roll) || ui.mouseIn(pasteRuler))) {
    cursor = CURSOR_IBEAM;
    hint = "Drag across time to select notes at every pitch";
    if (!melodyDrag && in.pressed[0]) {
      melodyDrag = 5;
      melodyDragX = in.mx;
      melodyDragY = in.my;
      melodyFocus = true;
      in.pressed[0] = false;
    }
  }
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
    const bool held = AtomicLoad(&p->inputNotes[p->cur][pitch]) != 0;
    const bool previewing = melodyPreviewEngine == p->cur && melodyPreviewPitch == pitch;
    const u32 whiteKey = Col.synthwave ? MixColor(Col.raised, Col.tertiaryInk, .23f) : MixColor(Col.panel, 0xFFFFFFFF, .76f);
    const u32 blackKey = MixColor(Col.panel, 0xFF000000, .82f);
    const u32 keyFace = held || previewing ? (rootRow ? Col.accent : Col.accentHi) : rootRow ? MixColor(whiteKey, Col.accent, .46f)
                        : accidental ? blackKey : whiteKey;
    Rect keyBed(keys.x, laneRect.y, keys.w - 1, laneRect.h);
    cv.fill(keyBed, MixColor(whiteKey, blackKey, .22f));
    Rect keyRect(keys.x, laneRect.y, keys.w - (accidental ? 10 : 1), laneRect.h);
    cv.fill(keyRect, keyFace);
    cv.fill(Rect(keyRect.x, keyRect.b() - 1, keyRect.w, 1), MixColor(keyFace, blackKey, .35f));
    if (held || previewing) cv.fill(Rect(keys.x, laneRect.y, 3, laneRect.h), Col.accent);
    if (row >= 8)
      cv.textBox(FONT_CAP, keyRect.inset(3, 0), Str::fmt("%s%d", name, pitch / 12 + gOctBase).c(), InkOnShown(keyFace));

  }
  cv.popClip();
  const int guide = Max(1, snap == 1 ? 240 : snap);
  const int spacing = guide * Max(1, (int)ceil(window * 8.0 / (roll.w * guide)));
  cv.pushClip(roll);
  for (int i = 0; i < lane.rangeCount; ++i) {
    const auto& range = lane.protectedRanges[i];
    cv.fill(Rect(xp(range.start), roll.y, Max(1, xp(range.end) - xp(range.start)), roll.h), WithA(Col.accent, 41));
  }
  for (int t = melodyPage / spacing * spacing; t < melodyPage + window; t += spacing)
    cv.fill(Rect(xp(t), roll.y, 1, roll.h), Col.rulerLine);
  for (int t = melodyPage / kMelodyPPQ * kMelodyPPQ; t < melodyPage + window; t += kMelodyPPQ) {
    cv.fill(Rect(xp(t), roll.y, 1, roll.h), t % barTicks ? Col.frame : Col.gRulerText);
  }
  if (sq.playStep >= 0 && sq.playPattern == current) {
    const int play = AtomicLoad(&sq.playMelodyTick);
    cv.fill(Rect(xp(play), roll.y, 2, roll.h), Col.synthwave ? Col.playheadInk : Col.accent);
  }
  if (melodyView == 2) {
    for (int i = 0; i < lane.count; ++i) {
      const auto& chord = lane.events[i];
      if (!chord.tones) continue;
      MelodyTones tones(chord, false, MelodyGateTicks(chord), 0, Min(end, melodyPage + window), false);
      MelodyTone tone;
      while (tones.next(tone)) {
        if (tone.pitch == chord.pitch) continue;
        MelodyEvent preview = {};
        preview.pitch = (u8)tone.pitch;
        preview.start = tone.start;
        preview.length = Min(end, tone.end) - tone.start;
        if (preview.length < 1) continue;
        const Rect r = rectangle(preview);
        if (r.w) cv.rrect(Rect(r.x, r.y + r.h / 2, r.w, 2), 1, WithA(Col.accent, 166));
      }
    }
  } else {
    for (int i = 0; i < lane.count; ++i) {
      const auto& chord = lane.events[i];
      if (!chord.tones || chord.hasExpandedNotes) continue;
      MelodyTones tones(chord, false, MelodyGateTicks(chord), 0, end, false);
      MelodyTone tone;
      while (tones.next(tone)) {
        MelodyEvent preview = {};
        preview.pitch = tone.pitch;
        preview.start = tone.start;
        preview.length = Min(end, tone.end) - tone.start;
        const Rect r = rectangle(preview);
        if (!r.w) continue;
        cv.rrect(r, 2, MixColor(Col.laneEmpty, Col.accent, .30f));
        cv.frame(r, MixColor(Col.laneEmpty, Col.accent, .70f));
        if (ui.mouseIn(roll) && r.contains(in.mx, in.my)) {
          hint = "Double-click to expand this chord and edit its tones";
          if (in.dbl && canEdit && !chord.locked) {
            const int first = lane.count;
            if (ForkMelodyChords(lane, end, i)) {
              melodySelectionCount = 0;
              for (int j = first; j < lane.count; ++j)
                if (lane.events[j].pitch == tone.pitch && lane.events[j].start == tone.start) {
                  melodyToggleSelection(lane.events[j].id); break;
                }
              in.pressed[0] = false;
              return;
            }
            p->setStatus("There isn't room for the chord tones in this pattern");
          }
          if (in.pressed[0]) in.pressed[0] = false;
        }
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
    const u32 color = Col.synthwave && on ? Col.selectionInk : e.locked ? MixColor(Col.accent, Col.raised, 0.62f) : on ? Col.accent : MixColor(Col.accent, Col.raised, 0.28f);
    cv.rrect(r, 2, color);
    if (on) cv.frame(r, InkOnShown(color));
    if (melodyDragEdit && r.w > 10) {
      const auto& graph = kLanes[editLane];
      const int y = r.b() - 3 - (r.h - 5) * (e.editValue(editLane) - graph.mn) / (graph.mx - graph.mn);
      cv.fill(Rect(r.x + 2, y, Min(12, r.w - 8), 3), InkOnShown(color));
    }
    if (r.w > 8) cv.fill(Rect(r.r() - 3, r.y + 2, 1, Max(1, r.h - 4)), InkOnShown(color));
    if (r.w > 32 && (e.tones || e.tied)) {
      char chordName[96];
      if (e.tones) FormatMelodyChord(e, chordName, sizeof chordName);
      else snprintf(chordName, sizeof chordName, "Tie");
      cv.textBox(FONT_CAP, r.inset(3, 0), chordName, InkOnShown(color));
    }
    if (ui.mouseIn(roll) && r.contains(in.mx, in.my)) hovered = i;
  }
  if (melodyDrag == 3 && in.down[0]) {
    const Rect r(Min(melodyDragX,in.mx), Min(melodyDragY,in.my), abs(in.mx-melodyDragX)+1, abs(in.my-melodyDragY)+1);
    cv.fill(r, WithA(Col.accent, 51));
    cv.frame(r, Col.accent);
  } else if (melodyDrag == 5 && in.down[0]) {
    const Rect r(Min(melodyDragX,in.mx), roll.y, abs(in.mx-melodyDragX)+1, roll.h);
    cv.fill(r, WithA(Col.accent, 42)); cv.frame(r, Col.accent);
  }
  cv.popClip();
  cv.pushClip(Rect(roll.x, roll.y - 13, roll.w, 13));
  for (int t = melodyPage / kMelodyPPQ * kMelodyPPQ; t < melodyPage + window; t += kMelodyPPQ)
    cv.textBox(FONT_CAP, Rect(xp(t) + 3, roll.y - 13, 36, 13),
               Str::fmt("%d.%d", t / barTicks + 1, (t % barTicks) / kMelodyPPQ + 1).c(), Col.gRulerText);
  if (!rangeMode && !ui.menu.open && !ui.active && ui.mouseIn(pasteRuler)) {
    hint = "Click to set paste position";
    if (in.pressed[0]) {
      setPatternPasteTick(snapped(tick(in.mx)));
      melodyFocus = true;
      in.pressed[0] = false;
    }
  }
  drawPasteLocator(xp(patternPasteTick()), pasteRuler.y, pasteRuler.h);
  cv.popClip();

  if (melodyDrag == 5) cursor = CURSOR_IBEAM;
  if (marqueeMode && (ui.mouseIn(roll) || melodyDrag == 3) && !ui.menu.open) cursor = CURSOR_CROSS;
  if (!rangeMode && ui.mouseIn(roll) && in.my < NAV_Y && !melodyDrag && !ui.menu.open && !ui.active) {
    if (hovered >= 0) {
      const auto& e = lane.events[hovered];
      const Rect hit = rectangle(e);
      const bool edge = in.mx >= hit.r() - Min(7, hit.w / 3);
      if (!e.locked && !marqueeMode) cursor = edge ? CURSOR_WE : melodyDragEdit ? CURSOR_MODVAL : CURSOR_ARROW;
      if (melodyDragEdit && !edge) {
        char value[64];
        FormatLane(editLane, e.editValue(editLane), value);
        hint = Str::fmt("%s  %s", kLanes[editLane].name, value);
      } else if (e.tones) {
        char chordName[96];
        FormatMelodyChord(e, chordName, sizeof chordName);
        hint = Str::fmt("%s  Velocity %d  Gate %d%%  Probability %d%%", chordName, e.velocity, e.gate, e.probability);
      } else {
        hint = Str::fmt("%s%d  Velocity %d  Gate %d%%  Probability %d%%", kNoteNames[e.pitch % 12],
                        e.pitch / 12 + gOctBase, e.velocity, e.gate, e.probability);
      }
      if (in.pressed[1] && !marqueeMode && canEdit && !e.locked) lane.erase(hovered);
      else if (in.pressed[0]) {
        const bool moveSelection = marqueeMode && edited(e) && !in.shift && !in.ctrl && !e.locked && canEdit;
        if (marqueeMode && !moveSelection) {
          melodyToggleSelection(e.id);
          if (edited(e)) {
            patternBoxClearOnClick = false;
            melodyDrag = 3;
            melodyDragX = in.mx;
            melodyDragY = in.my;
          }
        }
        else if (in.shift || in.ctrl) melodyToggleSelection(e.id);
        else if (!edited(e)) { melodySelectionCount = 0; melodyToggleSelection(e.id); }
        if (moveSelection || (!marqueeMode && !in.shift && !in.ctrl && !e.locked && canEdit)) {
          if (!edge) audition(e);
          melodyDrag = moveSelection ? 1 : edge ? 2 : melodyDragEdit ? 4 : 1;
          melodyEditLane = editLane;
          melodyEditDelta = 0;
          melodyDragBase = lane;
          melodyAnchorPitch = pitchAt(in.my);
          melodyDragX = in.mx;
          melodyDragY = in.my;
        }
      }
    } else {
      cursor = marqueeMode ? CURSOR_CROSS : CURSOR_GRIDPEN;
      hint = marqueeMode ? "Drag to add notes to the selection" : "Click to place. Shift-drag to select. Option bypasses snap.";
      if (in.pressed[0]) {
        if (marqueeMode || in.shift || in.ctrl) {
          patternBoxClearOnClick = marqueeMode && !in.shift && !in.ctrl;
          if (!marqueeMode && !in.ctrl) melodySelectionCount = 0;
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
          if (melodyView == 2) {
            // Preserve the pitch row (including its octave) that was clicked.
            // Scale Degree voicing derives its degree from that pitch; the
            // degree selector is for editing selected chords, not for forcing
            // every newly drawn chord onto one row.
            if (!melodyVoicing.scaleDegrees && lane.chordRoot)
              e.pitch = NearestPitchClass(e.pitch, lane.chordRoot - 1);
            VoiceMelodyChord(lane, e, melodyVoicing);
            e.bass = melodyVoicing.bass;
          }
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
        for (int j = 0; !e.scaleDegrees && j < e.tones; ++j) { low = Max(low, -int(e.intervals[j])); high = Min(high, 127 - int(e.intervals[j])); }
        const int pitch = Clamp(was.pitch + dp, low, high);
        e.pitch = (u8)Clamp(lane.scaleLock && dp ? lane.nearestPitch(pitch) : pitch, low, high);
        if (e.tones && e.scaleDegrees) VoiceMelodyChord(lane, e, ReadMelodyVoicing(e));
      }
    }
  }
  if (melodyDrag && !in.down[0]) {
    if (melodyDrag == 5) {
      const bool dragged = abs(in.mx - melodyDragX) > 2;
      if (!dragged && melodyDragY < roll.y) {
        setPatternPasteTick(snapped(tick(melodyDragX)));
      } else {
        melodySelectionCount = 0;
        const double start = tick(melodyDragX), finish = dragged ? tick(in.mx) : start;
        const double a = Min(start, finish), b = Max(start, finish);
        for (int i = 0; i < lane.count; ++i) {
          const MelodyEvent& e = lane.events[i];
          if (matching(e) && e.start < end && e.start + e.length > a && e.start <= b) melodyToggleSelection(e.id);
        }
      }
    } else if (melodyDrag == 3) {
      if (patternBoxClearOnClick && abs(in.mx - melodyDragX) + abs(in.my - melodyDragY) <= 3)
        melodySelectionCount = 0;
      const Rect box(Min(melodyDragX,in.mx), Min(melodyDragY,in.my), abs(in.mx-melodyDragX)+1, abs(in.my-melodyDragY)+1);
      for (int i = 0; i < lane.count; ++i) if (matching(lane.events[i])) {
        const Rect hit = box.intersect(rectangle(lane.events[i]));
        if (hit.w > 0 && hit.h > 0 && !edited(lane.events[i])) melodyToggleSelection(lane.events[i].id);
      }
      patternBoxClearOnClick = false;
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
      if (melodyClipboardCount) {
        melodyClipboardView = melodyView;
        if (melodyView == 2) captureChordClipboardContext(lane);
      }
      if (key == KEY_CUT && canEdit) for (int i = lane.count - 1; i >= 0; --i)
        if (edited(lane.events[i]) && !lane.events[i].locked) lane.erase(i);
    } else if (key == KEY_PASTE && canEdit && melodyClipboardCount && melodyClipboardView) {
      pasteMelody(pattern, patternPasteTick());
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
