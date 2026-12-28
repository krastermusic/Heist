void App::saveChordIdeasPreset(const char* name) {
  const Str folder = HeistFolder("Chord Sequences");
  if (folder.empty()) { p->setStatus("No folder for chord sequences"); return; }
  const Str base = SafeFileName(name), data = EncodeChordIdeasPreset(chordIdeasDraft);
  const Str path = JoinPath(folder.c(), Str::fmt("%s.heistchords", base.c()).c());
  const auto result = WriteNewFile(path.c(), data.c(), data.len);
  if (result == NewFileResult::Written) p->setStatus("Chord sequence saved to library");
  else p->setStatus(result == NewFileResult::Exists ? "A sequence with that name already exists" : "Could not save chord sequence");
}

void App::drawChordIdeasPresets(Rect r) {
  auto capture = [&]() {
    const auto& lane = p->S().pats[p->S().current].melody;
    ChordIdeasPreset preset;
    preset.ideas = lane.chordIdeas; preset.voicing = lane.chordKeyVoicing;
    preset.key = lane.key; preset.scale = lane.scale;
    return preset;
  };
  auto restore = [&](const ChordIdeasPreset& preset) {
    auto& lane = p->S().pats[p->S().current].melody;
    stopChordIdeaAudition();
    lane.chordIdeas = preset.ideas; lane.key = preset.key; lane.scale = preset.scale;
    lane.chordKeyVoicing = preset.voicing; melodyVoicing = preset.voicing;
    chordIdeaVoicingSource = nullptr; chordIdeaSelected = 0;
    chordIdeaScroll = 0; chordIdeaEnsureVisible = true;
    p->publishMelodies(); p->setStatus("Sequence loaded into Chord Ideas");
  };
  Rect control(r.x + r.w - 245, r.y + 31, 112, 22);
  if (in.pressed[0] && ui.mouseIn(control)) {
    chordIdeasPresetPaths.clear();
    Vec<DirEntry> files;
    const Str folder = HeistFolder("Chord Sequences", false);
    if (!folder.empty()) ListFolder(folder.c(), files, ".heistchords");
    for (int i = 0; i < files.n; ++i) if (!files[i].dir && files[i].name.c()[0] != '.') chordIdeasPresetPaths.push(files[i].path);
  }
  Vec<Str> labels;
  Vec<int> actions;
  auto add = [&](const char* title, int action = -1) { labels.push(Str(title)); actions.push(action); };
  add("Save to project", -2); add("Save to library...", -3);
  add("Copy sequence", -4); add(chordIdeasClipboardValid ? "Paste sequence" : "!Paste sequence", -5);
  add("-"); add(">Project sequences");
  for (int i = 0; i < kProjectChordSlots; ++i)
    if (p->chordSlots[i].name[0]) add(p->chordSlots[i].name, i);
  add("<"); add(">Rename project sequence");
  for (int i = 0; i < kProjectChordSlots; ++i)
    if (p->chordSlots[i].name[0]) add(p->chordSlots[i].name, 100 + i);
  add("<"); add(">Library sequences");
  for (int i = 0; i < chordIdeasPresetPaths.n; ++i) {
    const char* file = PathFileName(chordIdeasPresetPaths[i].c());
    const char* ext = strrchr(file, '.');
    if (ext) add(Str::fmt("%.*s", int(ext - file), file).c(), 200 + i);
  }
  add("<");
  Vec<const char*> items;
  for (int i = 0; i < labels.n; ++i) items.push(labels[i].c());
  int pick = dropdown(HashId("idea.sequencePresets"), control, "Sequences", items.d, items.n);
  if (pick < 0 || pick >= actions.n) return;
  int action = actions[pick];
  if (action == -2) {
    for (int i = 0; i < kProjectChordSlots; ++i) if (!p->chordSlots[i].name[0]) {
      int n = 1;
      for (;; ++n) {
        char name[32]; snprintf(name, sizeof name, "Sequence %d", n);
        bool used = false;
        for (const auto& slot : p->chordSlots) used |= !strcmp(slot.name, name);
        if (!used) { snprintf(p->chordSlots[i].name, sizeof p->chordSlots[i].name, "%s", name); break; }
      }
      p->chordSlots[i].preset = capture(); p->setStatus("Sequence saved to project"); return;
    }
    p->setStatus("Project sequence list is full");
  } else if (action == -3) {
    chordIdeasDraft = capture();
    const Str folder = HeistFolder("Chord Sequences");
    int n = 1;
    while (!folder.empty() && FileExists(JoinPath(folder.c(), Str::fmt("Sequence %d.heistchords", n).c()).c())) ++n;
    renameTarget = kNameChordIdeas; renameBuf = Str::fmt("Sequence %d", n);
    renameSelAll = true; renameSelFor = renameTarget;
  } else if (action == -4) {
    chordIdeasClipboard = capture(); chordIdeasClipboardValid = true; p->setStatus("Chord sequence copied");
  } else if (action == -5 && chordIdeasClipboardValid) restore(chordIdeasClipboard);
  else if (action >= 0 && action < kProjectChordSlots) restore(p->chordSlots[action].preset);
  else if (action >= 100 && action < 100 + kProjectChordSlots) {
    chordSlotRename = action - 100; renameTarget = kNameProjectChord;
    renameBuf = p->chordSlots[chordSlotRename].name; renameSelAll = true; renameSelFor = renameTarget;
  } else if (action >= 200 && action - 200 < chordIdeasPresetPaths.n) {
    Vec<u8> data;
    ChordIdeasPreset preset;
    Str text;
    if (ReadWholeFile(chordIdeasPresetPaths[action - 200].c(), data)) {
      text.set((const char*)data.d, data.n);
      if (DecodeChordIdeasPreset(text.c(), preset)) { restore(preset); return; }
    }
    p->setStatus("Could not read chord sequence");
  }
}

// The voicing controls are shared by free and scale-degree chords.
static void FmtIdeaInteger(float v, char* out) { snprintf(out, 32, "%d", (int)lroundf(v)); }
static void FmtIdeaAmount(float v, char* out) { snprintf(out, 32, "±%d", (int)lroundf(v)); }
static void FmtIdeaSubdivision(float v, char* out) {
  int n = Clamp((int)lroundf(v), 0, 64), d = 64;
  if (!n) { snprintf(out, 32, "None"); return; }
  while (!(n & 1) && !(d & 1)) { n /= 2; d /= 2; }
  snprintf(out, 32, "±%d/%d", n, d);
}
static void FmtIdeaLonger(float v, char* out) {
  char value[32]; FmtIdeaSubdivision(v, value);
  if (value[0] == 'N') snprintf(out, 32, "None");
  else snprintf(out, 32, "+%s", value + strlen("±"));
}
static void FmtIdeaShorter(float v, char* out) {
  char value[32]; FmtIdeaSubdivision(v, value);
  if (value[0] == 'N') snprintf(out, 32, "None");
  else snprintf(out, 32, "-%s", value + strlen("±"));
}
Rect App::voicingRect() const {
  return Rect(Clamp(voicingAnchorX, RX + 5, Max(RX + 5, RR - 300)), 189, 294, 164);
}

void App::drawVoicingPanel() {
  const Rect r = voicingRect();
  cv.fill(r, Col.panel);
  cv.frame(r, Col.frame);
  cv.textBox(FONT_BOLD, Rect(r.x + 10, r.y + 3, 170, 20), "Chord Voicing", Col.panelInk);
  if (btn(HashId("voice.close"), Rect(r.r() - 24, r.y + 3, 20, 18), "x")) { melodyVoicingPanel = false; return; }
  const auto before = melodyVoicing;
  auto row = [&](int n, const char* label) {
    cv.textBox(FONT_NORMAL, Rect(r.x + 10, r.y + 26 + n * 25, 115, 21), label, Col.panelInk);
    return Rect(r.x + 130, r.y + 26 + n * 25, 151, 21);
  };
  auto value = [&](const char* id, Rect b, int& v, int lo, int hi, const char* fmt) {
    double d = v;
    if (numBox(HashId(id), b, &d, .25, lo, hi, fmt)) v = (int)lround(d);
  };
  value("voice.inv", row(0, "Inversion"), melodyVoicing.inversion, 0, 7, "%.0f");
  static const char* const spreads[] = {"Close", "Open", "Wide"};
  int pick = dropdown(HashId("voice.spread"), row(1, "Octave spread"), spreads[Clamp(melodyVoicing.spread, 0, 2)], spreads, 3);
  if (pick >= 0) melodyVoicing.spread = pick;
  static const char* const bass[] = {"Off", "Root octave", "Follow inversion"};
  pick = dropdown(HashId("voice.bass"), row(2, "Bass"), bass[Clamp(int(melodyVoicing.bass), 0, 2)], bass, 3);
  if (pick >= 0) melodyVoicing.bass = pick;
  value("voice.count", row(3, "Voices (0 = auto)"), melodyVoicing.voices, 0, 8, "%.0f");
  if (btn(HashId("voice.lead"), row(4, "Voice leading"), melodyVoicing.lead ? "On" : "Off", melodyVoicing.lead))
    melodyVoicing.lead = !melodyVoicing.lead;
  const auto& v = melodyVoicing;
  if (v.inversion != before.inversion || v.spread != before.spread || v.bass != before.bass ||
      v.voices != before.voices || v.lead != before.lead) {
    auto& lane = p->S().pats[p->S().current].melody;
    // The popup edits voicing independently of chord identity. Each selected
    // chord may have a different quality, custom intervals or scale degree.
    auto applyVoicing = [&](MelodyVoicing& target) {
      if (v.inversion != before.inversion) target.inversion = v.inversion;
      if (v.spread != before.spread) target.spread = v.spread;
      if (v.bass != before.bass) target.bass = v.bass;
      if (v.voices != before.voices) target.voices = v.voices;
      if (v.lead != before.lead) target.lead = v.lead;
    };
    for (int i = 0; i < lane.count; ++i)
      if (lane.events[i].tones && !lane.events[i].locked && melodySelectedId(lane.events[i].id)) {
        auto chordVoicing = ReadMelodyVoicing(lane.events[i]);
        applyVoicing(chordVoicing);
        VoiceMelodyChord(lane, lane.events[i], chordVoicing);
      }
    applyVoicing(lane.chordKeyVoicing);
    p->publishMelodies();
  }
}

void App::stopChordIdeaAudition() {
  if (chordIdeaSync) {
    p->previewChordEngine = p->previewChordPattern = -1;
    chordIdeaSync = false;
    p->publishMelodies();
  }
  if (chordIdeaAuditionEngine >= 0 && chordIdeaAuditionEngine < Plugin::kEngines)
    p->engs[chordIdeaAuditionEngine].post(MSG_CHORD_PREVIEW, 0, -1);
  chordIdeaAudition = false;
  chordIdeaPreviewValid = false;
  chordIdeaAuditionEngine = chordIdeaAuditionIndex = -1;
}

void App::drawRhythmEditor(Rect r) {
  auto& grid = p->previewRhythm;
  const MelodyRhythm before = grid;
  bool followed = false, rhythmToggled = false;
  const int extra = !rhythmPreviewChord ? Clamp(r.h - 470, 0, 156) : 0;
  const bool expanded = extra >= 100;
  const int shift = expanded ? extra : 0;
  auto box = [&](int x, int y, int w, int h) { return Rect(r.x + x, r.y + y + (y >= 304 ? shift : 0), w, h); };
  auto label = [&](int x, int y, int w, const char* text) {
    cv.textBox(FONT_NORMAL, box(x, y, w, 22), text, Col.panelInk);
  };
  auto button = [&](const char* id, int x, int y, int w, const char* text, bool on = false) {
    return btn(HashId(id), box(x, y, w, 23), text, on, true, nullptr, FONT_NORMAL);
  };
  auto integer = [](int n, char* out) { snprintf(out, 32, "%d", n); };
  cv.fill(box(12, 42, r.w - 24, 25), Col.studio ? Col.accentDim : MixColor(Col.panel, Col.frame, .23f));
  cv.textBox(FONT_BOLD, box(20, 43, r.w - 40, 23), "RHYTHM SEQUENCER", Col.panelInk);
  if (rhythmPreviewChord) {
    if (button("rhythm.sustain", r.w - 245, 43, 105, grid.enabled ? "Rhythm Off" : "Rhythm On", grid.enabled != 0)) {
      grid.enabled = !grid.enabled; chordRhythmInherit = false; rhythmToggled = true;
    }
    if (button("rhythm.follow", r.w - 132, 43, 112, "Follow pattern", chordRhythmInherit)) {
      grid = p->S().pats[rhythmPreviewPattern].melody.rhythm[1];
      if (!grid.steps) {
        grid = {}; grid.rate = 3; grid.steps = 16;
        for (int i = 0; i < 16; i += 4) grid.length[i] = 1;
      }
      chordRhythmInherit = true; followed = true;
    }
  }
  if (button("rhythm.enable", 20, 76, 80, grid.enabled ? "Enabled" : "Bypass", grid.enabled != 0)) grid.enabled = !grid.enabled;
  static const char* const rates[] = {"1/4","1/8","1/8T","1/16","1/16T","1/32","1/64"};
  label(112, 76, 42, "Rate");
  int rate = dropdown(HashId("rhythm.rate"), box(155, 76, 82, 23), rates[Clamp(grid.rate, 0, kRhythmRates - 1)], rates, kRhythmRates);
  if (rate >= 0) grid.rate = rate;
  static const int sizes[] = {4,8,12,16,24,32,48,64,96,128};
  static const char* const sizeNames[] = {"4","8","12","16","24","32","48","64","96","128"};
  char sizeText[32]; snprintf(sizeText, sizeof sizeText, "%d", grid.steps);
  label(248, 76, 52, "Steps");
  int size = dropdown(HashId("rhythm.size"), box(300, 76, 78, 23), sizeText, sizeNames, 10);
  if (size >= 0) {
    grid.steps = sizes[size]; rhythmPageIndex = 0;
    for (int i = grid.steps; i < kRhythmCells; ++i) { grid.length[i] = 0; grid.duration[i] = 0; }
  }
  if (button("rhythm.rotateL", 394, 76, 70, "Rotate <") || button("rhythm.rotateR", 468, 76, 70, "Rotate >")) {
    // The direction is determined by the pointer position on the two buttons.
    const bool right = in.mx >= r.x + 468;
    MelodyRhythm copy = grid;
    memset(grid.length, 0, sizeof grid.length); memset(grid.duration, 0, sizeof grid.duration); memset(grid.ties, 0, sizeof grid.ties);
    for (int i = 0; i < grid.steps; ++i) {
      const int dest = (i + (right ? 1 : grid.steps - 1)) % grid.steps;
      grid.length[dest] = copy.length[i]; grid.duration[dest] = copy.duration[i]; grid.setTie(dest, copy.tied(i));
      grid.velocityOffset[dest] = copy.velocityOffset[i]; grid.pitchOffset[dest] = copy.pitchOffset[i];
    }
  }
  if (button("rhythm.clear", 546, 76, 70, "Clear")) {
    memset(grid.velocityOffset, 0, sizeof grid.velocityOffset); memset(grid.pitchOffset, 0, sizeof grid.pitchOffset);
    memset(grid.length, 0, sizeof grid.length); memset(grid.duration, 0, sizeof grid.duration); memset(grid.ties, 0, sizeof grid.ties);
  }
  static const char* const fills[] = {"Quarter pulses","Eighth pulses","Every step","Offbeats","Sparse"};
  int fill = dropdown(HashId("rhythm.fill"), box(623, 76, 94, 23), "Fill...", fills, 5);
  if (fill >= 0) {
    memset(grid.length, 0, sizeof grid.length); memset(grid.duration, 0, sizeof grid.duration); memset(grid.ties, 0, sizeof grid.ties);
    int spacing = fill == 0 ? 4 : fill == 1 ? 2 : fill == 2 ? 1 : 4;
    for (int i = fill == 3 ? 2 : 0; i < grid.steps; i += spacing)
      if (fill != 4 || (i % 12 != 4)) grid.length[i] = 1;
  }
  const int pages = Max(1, (grid.steps + 15) / 16);
  rhythmPageIndex = Clamp(rhythmPageIndex, 0, pages - 1);
  label(20, 110, 60, "Length");
  static const char* const snaps[] = {"Free","1/32","1/16","1/8","1/4","1/2"};
  static const int snapTicks[] = {1,120,240,480,960,1920};
  int snap = dropdown(HashId("rhythm.snap"), box(82, 110, 78, 22), snaps[Clamp(grid.snap, 0, 5)], snaps, 6);
  if (snap >= 0) grid.snap = snap;
  if (pages > 1) {
    label(175, 110, 46, "Page");
    ui.stepper(HashId("rhythm.pageNum"), box(220, 110, 65, 22), &rhythmPageIndex, 0, pages - 1,
      [](int n, char* out) { snprintf(out, 32, "%d", n + 1); });
  }
  rhythmSelected = Clamp(rhythmSelected, 0, grid.steps - 1);
  if (!rhythmPreviewChord) {
    static const char* const modes[] = {"Semitones", "Octaves", "Scale degrees"};
    label(460, 110, 50, "Pitch");
    int mode = dropdown(HashId("rhythm.pitchMode"), box(512, 110, 130, 22), modes[Clamp(grid.pitchMode, 0, 2)], modes, 3);
    if (mode >= 0) {
      grid.pitchMode = mode;
      const int limit = mode == 0 ? 24 : mode == 1 ? 3 : 7;
      for (int i = 0; i < kRhythmCells; ++i) grid.pitchOffset[i] = Clamp(int(grid.pitchOffset[i]), -limit, limit);
    }
    if (!expanded) {
      static const char* const lanes[] = {"Length", "Velocity", "Pitch"};
      int pick = dropdown(HashId("rhythm.lane"), box(292, 110, 100, 22), lanes[rhythmCompactLane], lanes, 3);
      if (pick >= 0) { rhythmCompactLane = pick; rhythmDrag = -1; }
    }
  }
  const int mainLane = !rhythmPreviewChord && !expanded ? rhythmCompactLane : 0;
  const Rect area = box(20, 140, r.w - 40, 105);
  cv.fill(area, Col.waveBg); cv.frame(area, Col.frame);
  const int first = rhythmPageIndex * 16;
  const int visible = Min(16, grid.steps - first);
  const int tick = kRhythmTicks[Clamp(grid.rate, 0, kRhythmRates - 1)];
  auto maxTicks = [&](int index) {
    int limit = grid.steps - index;
    for (int i = index + 1; i < grid.steps; ++i) if (grid.length[i]) { limit = i - index; break; }
    return Max(1, limit * tick);
  };
  const int top = area.y + 23, bottom = area.b() - 7;
  for (int j = 0; j < visible; ++j) {
    const int index = first + j;
    const int x = area.x + j * area.w / visible, nx = area.x + (j + 1) * area.w / visible;
    Rect cell(x, area.y, nx - x, area.h);
    if ((index / 4) % 2 == 0) cv.fill(cell, MixColor(Col.waveBg, Col.frame, .20f));
    cv.fill(Rect(x, area.y, index % 4 == 0 ? 2 : 1, area.h), Col.frame);
    char n[12]; snprintf(n, sizeof n, "%d", index + 1);
    cv.textBox(FONT_SMALL, Rect(x + 2, area.y + 2, nx - x - 4, 17), n, Col.panelInk, ALIGN_CENTER);
    if (mainLane != 0) continue;
    const int cx = (x + nx) / 2, limit = maxTicks(index);
    const int value = grid.gateTicks(index);
    const int y = bottom - (bottom - top) * value / limit;
    const auto color = grid.length[index] ? Col.accent : MixColor(Col.frame, Col.panelInk, .25f);
    cv.fill(Rect(cx - 2, top, 4, bottom - top), Col.frame);
    cv.fill(Rect(cx - 3, y, 6, Max(2, bottom - y)), color);
    cv.fill(Rect(cx - 11, y - 3, 22, 7), color);
    cv.frame(Rect(cx - 11, y - 3, 22, 7), Col.frame);
    if (cell.contains(in.mx, in.my) && in.pressed[0]) { rhythmDrag = rhythmSelected = index; rhythmDragLane = 0; }
  }
  if (rhythmDrag >= 0 && rhythmDragLane == 0) {
    if (in.down[0] && rhythmDrag < grid.steps) {
      int limit = maxTicks(rhythmDrag);
      int value = (int)lroundf((float)(bottom - in.my) * limit / Max(1, bottom - top));
      int quantum = snapTicks[Clamp(grid.snap, 0, 5)];
      value = (int)lroundf((float)value / quantum) * quantum;
      grid.setGateTicks(rhythmDrag, Clamp(value, 1, limit));
    } else rhythmDrag = -1;
  }
  for (int j = 0; j < visible; ++j) {
    const int index = first + j;
    const int x = 20 + j * (r.w - 40) / visible, nx = 20 + (j + 1) * (r.w - 40) / visible;
    if (btn(HashId("rhythm.step", index), box(x + 3, 251, nx - x - 6, 22),
            grid.length[index] ? "On" : "Off", grid.length[index] != 0)) {
      rhythmSelected = index;
      if (grid.length[index]) {
        if (!grid.duration[index]) grid.setGateTicks(index, grid.gateTicks(index));
        grid.length[index] = 0;
      } else grid.length[index] = 1;
    }
  }
  for (int j = 0; j < visible; ++j) {
    const int index = first + j;
    const int x = 20 + j * (r.w - 40) / visible, nx = 20 + (j + 1) * (r.w - 40) / visible;
    if (btn(HashId("rhythm.tieStep", index), box(x + 3, 275, nx - x - 6, 22),
            "Tie", grid.tied(index) && grid.length[index], grid.length[index] && index + 1 < grid.steps,
            "Sustain into the next step without retriggering"))
      grid.setTie(index, !grid.tied(index));
  }
  auto drawShapeLane = [&](int lane, int y, int height, bool compact) {
    const int x0 = r.x + 20, w = r.w - 40;
    const int top = r.y + y, trackTop = top + 19, trackBottom = top + height - 18;
    const int bound = lane == 1 ? 127 : grid.pitchMode == 0 ? 24 : grid.pitchMode == 1 ? 3 : 7;
    const char* title = lane == 1 ? "VELOCITY OFFSET" : "PITCH OFFSET";
    cv.fill(Rect(x0, top, w, height), Col.waveBg);
    cv.frame(Rect(x0, top, w, height), Col.frame);
    cv.textBox(FONT_SMALL, Rect(x0 + 5, top + 1, 150, 17), title, Col.panelInk);
    for (int j = 0; j < visible; ++j) {
      int index = first + j, x = x0 + j * w / visible, nx = x0 + (j + 1) * w / visible;
      int cx = (x + nx) / 2;
      int value = lane == 1 ? grid.velocityOffset[index] : grid.pitchOffset[index];
      int mid = (trackTop + trackBottom) / 2;
      int yy = mid - (trackBottom - trackTop) * value / (2 * bound);
      u32 ink = grid.length[index] ? Col.accent : MixColor(Col.frame, Col.panelInk, .35f);
      cv.fill(Rect(x, trackTop, 1, trackBottom - trackTop), Col.frame);
      cv.fill(Rect(cx - 1, trackTop, 2, trackBottom - trackTop), Col.frame);
      cv.fill(Rect(x + 2, mid, nx - x - 4, 1), Col.frame);
      cv.fill(Rect(cx - 9, yy - 3, 18, 7), ink);
      char valueText[16]; snprintf(valueText, sizeof valueText, "%+d", value);
      cv.textBox(FONT_SMALL, Rect(x + 1, trackBottom + 1, nx - x - 2, 16), valueText, Col.panelInk, ALIGN_CENTER);
      if (Rect(x, trackTop, nx - x, trackBottom - trackTop).contains(in.mx, in.my) && in.pressed[0]) {
        rhythmDrag = rhythmSelected = index; rhythmDragLane = lane;
      }
    }
    if (rhythmDrag >= 0 && rhythmDragLane == lane) {
      if (in.down[0] && rhythmDrag < grid.steps) {
        const int value = Clamp((int)lroundf(((trackTop + trackBottom) * .5f - in.my) * (2.f * bound) /
                                            Max(1, trackBottom - trackTop)), -bound, bound);
        if (lane == 1) grid.velocityOffset[rhythmDrag] = value;
        else grid.pitchOffset[rhythmDrag] = value;
      } else rhythmDrag = -1;
    }
  };
  if (!rhythmPreviewChord) {
    if (expanded) {
      const int h = shift / 2;
      drawShapeLane(1, 300, h, false); drawShapeLane(2, 300 + h, shift - h, false);
    } else if (mainLane) drawShapeLane(mainLane, 140, 105, true);
  }
  cv.fill(box(12, 304, r.w - 24, 25), Col.studio ? Col.accentDim : MixColor(Col.panel, Col.frame, .23f));
  cv.textBox(FONT_BOLD, box(20, 305, r.w - 40, 23), "COPY DRUM RHYTHM", Col.panelInk);
  static const char* const engines[] = {"Engine 1","Engine 2","Engine 3","Engine 4","Engine 5","Engine 6","Engine 7","Engine 8"};
  int eng = dropdown(HashId("rhythm.source"), box(20, 337, 112, 23), engines[rhythmSourceEngine], engines, Plugin::kEngines);
  if (eng >= 0) { rhythmSourceEngine = eng; rhythmSourcePattern = p->seqs[eng].current; }
  label(145, 337, 58, "Pattern");
  ui.stepper(HashId("rhythm.pattern"), box(204, 337, 65, 23), &rhythmSourcePattern, 0, Sequencer::kPatterns - 1,
    [](int n, char* out) { snprintf(out, 32, "%d", n + 1); });
  label(280, 337, 38, "Pad");
  ui.stepper(HashId("rhythm.pad"), box(320, 337, 78, 23), &rhythmSourcePad, 0, Pattern::kRows,
    [](int n, char* out) { if (!n) snprintf(out, 32, "All"); else snprintf(out, 32, "%d", n); });
  if (button("rhythm.copy", 413, 316, 112, "Copy rhythm")) {
    const auto& sq = p->seqs[rhythmSourceEngine];
    const auto& pat = sq.pats[rhythmSourcePattern];
    const double tick = StepBeats(pat.res) * kMelodyPPQ * p->S().tmRatio() / sq.tmRatio();
    int bestRate = -1; double error = 1e30;
    for (int i = 0; i < kRhythmRates; ++i) {
      int steps = (int)lround(pat.length * tick / kRhythmTicks[i]);
      if (steps < 1 || steps > kRhythmCells) continue;
      double e = fabs(kRhythmTicks[i] - tick);
      if (e < error) { error = e; bestRate = i; }
    }
    if (bestRate < 0) p->setStatus("Source rhythm is too long for 128 steps.");
    else {
      MelodyRhythm copied = {}; copied.enabled = 1; copied.rate = bestRate;
      copied.steps = Clamp((int)lround(pat.length * tick / kRhythmTicks[bestRate]), 1, kRhythmCells);
      for (int s = 0; s < pat.length; ++s) {
        bool hit = false;
        for (int pad = 0; pad < Pattern::kRows; ++pad) {
          if (rhythmSourcePad && pad != rhythmSourcePad - 1) continue;
          if (!rhythmSourcePad && (pat.muted(pad) || (pat.anySolo() && !pat.soloed(pad)))) continue;
          if (pat.vel[pad][s % pat.tlen(pad)]) { hit = true; break; }
        }
        int pos = (int)lround(s * tick / kRhythmTicks[bestRate]);
        if (hit && pos < copied.steps) copied.length[pos] = 1;
      }
      grid = copied;
    }
  }
  label(20, 365, r.w - 40, "All combines audible drum pads. Timing is mapped to the nearest grid division.");
  cv.fill(box(12, 378, r.w - 24, 1), Col.frame);
  label(20, 390, 470, rhythmPreviewChord ? "Previewing original chords. Rendered melody stays unchanged." :
                                         "Apply renders the rhythm as editable melody notes.");
  if (rhythmPreviewChord && memcmp(&before, &grid, sizeof grid) != 0 && !followed)
    chordRhythmInherit = false;
  if (rhythmToggled) chordRhythmInherit = false;
  if (rhythmPreviewChord) p->previewRhythmInherit = chordRhythmInherit;
  if (button("rhythm.cancel", r.w - 226, 424, 96, "Cancel")) { cancelRhythmPreview(); return; }
  else if (button("rhythm.apply", r.w - 120, 424, 100, "Apply", true)) {
    auto& lane = p->S().pats[rhythmPreviewPattern].melody;
    if (rhythmPreviewChord) {
      for (int i = 0; i < lane.count; ++i) if (lane.events[i].id == rhythmPreviewChord) {
        lane.events[i].chordRhythm = chordRhythmInherit ? MelodyRhythm{} : grid;
        break;
      }
    } else if (rhythmPreviewKind == 0 && grid.enabled && grid.steps) {
      auto& pat = p->S().pats[rhythmPreviewPattern];
      const int end = (int)lround(Clamp(pat.length, 1, Pattern::kMaxSteps) * StepBeats(pat.res) * kMelodyPPQ);
      Melody rendered = lane;
      rendered.rhythm[0] = grid;
      // Explicit Apply also reshapes copied notes that previously bypassed rhythm.
      for (int i = 0; i < rendered.count; ++i)
        if (!rendered.events[i].tones && !rendered.events[i].locked) rendered.events[i].rhythmBypass = false;
      if (!ApplyMelodyRhythm(rendered, 0, end)) {
        p->setStatus("Rhythm exceeds the melody note limit. Reduce the number of slices.");
        return;
      }
      lane = rendered;
    } else lane.rhythm[rhythmPreviewKind] = grid;
    p->previewRhythmEngine = -1; p->previewRhythmChord = 0; p->previewRhythmInherit = false;
    rhythmPreviewEngine = -1; rhythmPreviewChord = 0; chordRhythmPanel = false;
    rhythmPage = 0; rhythmDrag = -1;
    if (chordIdeaSync) chordIdeaPreviewValid = false;
    p->publishMelodies(); return;
  }
  if (memcmp(&before, &grid, sizeof grid) != 0) p->publishMelodies();
}

void App::drawMelodicGenerate() {
  moveIdeasWindow();
  const Rect r = genRect();
  auto& seq = p->S();
  auto& pat = seq.pats[Clamp(seq.current, 0, Sequencer::kPatterns - 1)];
  auto& lane = pat.melody;
  const int end = (int)lround(Clamp(pat.length, 1, Pattern::kMaxSteps) * StepBeats(pat.res) * kMelodyPPQ);
  const int bar = Max(1, (int)lround(p->barBeats * kMelodyPPQ * seq.tmRatio()));
  const int source = Clamp(lane.count || lane.nextId || lane.root || lane.source ? lane.source : p->selPad, 0, Pattern::kRows - 1);
  const bool editable = !pat.trackLocked(source);
  auto box = [&](int x, int y, int w, int h) { return Rect(r.x + x, r.y + y, w, h); };
  auto label = [&](int x, int y, int w, const char* s) {
    cv.textBox(FONT_NORMAL, box(x, y, w, 20), s, Col.panelInk);
  };
  auto number = [&](const char* id, int x, int y, int w, int& value, int lo, int hi) {
    float v = (float)value;
    if (ui.hslider(HashId(id), box(x, y, w, 21), &v, (float)lo, (float)hi,
                   (float)Clamp(0, lo, hi), FmtIdeaInteger)) value = (int)lroundf(v);
  };
  auto amount = [&](const char* id, int x, int y, int& value, int max, void (*fmt)(float, char*) = FmtIdeaAmount) {
    float v = (float)value;
    if (ui.hslider(HashId(id), box(x, y, 112, 21), &v, 0, (float)max, 0, fmt)) value = (int)lroundf(v);
  };
  auto menu = [&](const char* id, int x, int y, int w, const char* title, const char* const* items, int n) {
    return dropdown(HashId(id), box(x, y, w, 21), title, items, n);
  };
  auto button = [&](const char* id, int x, int y, int w, const char* title, bool on = false, bool enable = true) {
    return btn(HashId(id), box(x, y, w, 21), title, on, enable, nullptr, FONT_NORMAL);
  };
  cv.fill(r, Col.panel); cv.frame(r, Col.frame);
  cv.textBox(FONT_TITLE, box(14, 5, r.w - 155, 25), seq.editorView == 1 ? "MELODY IDEAS" : "CHORD IDEAS", Col.panelInk);
  if (button("rhythm.page", r.w - 125, 7, 78, "Rhythm", rhythmPage != 0)) {
    if (rhythmPage) cancelRhythmPreview();
    else if (editable) {
      if (!chordIdeaSync) stopChordIdeaAudition();
      beginRhythmPreview(seq.editorView - 1);
    }
  }
  if (button("gen.close", r.w - 39, 7, 27, "x")) { if (rhythmPage) cancelRhythmPreview(); genOpen = false; stopChordIdeaAudition(); return; }
  cv.fill(box(12, 34, r.w - 24, 1), Col.frame);

  if (rhythmPage) { drawRhythmEditor(r); return; }
  if (seq.editorView == 2 && chordIdeaPoolOpen) {
    auto& ci = lane.chordIdeas;
    cv.fill(r, Col.panel); cv.frame(r, Col.frame);
    cv.textBox(FONT_TITLE, box(14, 5, r.w - 155, 25), "CHORD IDEAS", Col.panelInk);
    cv.textBox(FONT_BOLD, box(20, 52, r.w - 40, 22), "FREE CHORD QUALITY POOL", Col.panelInk);
    cv.textBox(FONT_NORMAL, box(20, 75, r.w - 40, 20),
               "The first chord keeps its selected quality. Later rolls choose from these qualities.", Col.panelInk);
    if (button("idea.poolAll", 20, 103, 90, "All qualities")) ci.qualityPool = 0x7ffffu;
    if (button("idea.poolStart", 116, 103, 126, "Starting quality only")) ci.qualityPool = 0;
    if (button("idea.poolClose", r.w - 110, 103, 90, "Done", true)) chordIdeaPoolOpen = false;
    const int qualityCount = kMelodyChordCount - 2;
    const int cols = 4, gap = 6, left = 20, top = 138;
    const int cellW = (r.w - left * 2 - gap * (cols - 1)) / cols;
    for (int q = 0; q < qualityCount; ++q) {
      const int row = q / cols, col = q % cols;
      if (btn(HashId(Str::fmt("idea.pool.%d", q).c()), box(left + col * (cellW + gap), top + row * 27, cellW, 23),
              kMelodyChords[q].name, (ci.qualityPool & (1u << q)) != 0, editable, nullptr, FONT_NORMAL))
        ci.qualityPool ^= 1u << q;
    }
    return;
  }

  auto section = [&](int y, int h, const char* title) {
    cv.frame(box(10, y, r.w - 20, h), Col.frame);
    cv.fill(box(11, y + 1, r.w - 22, 23), Col.studio ? Col.accentDim : MixColor(Col.panel, Col.frame, .23f));
    cv.textBox(FONT_BOLD, box(20, y + 2, r.w - 40, 20), title, Col.studio ? Col.accentText : Col.panelInk);
  };
  auto dial = [&](const char* id, int x, int y, const char* title, int& value, int lo, int hi,
                  void (*fmt)(float, char*), int wheelIndex = -1) {
    float v = (float)value;
    // Keep captions clear of the section bar and the knob's top edge in every skin.
    y += 4;
    cv.textBox(FONT_SMALL, box(x - 60, y - 40, 120, 16), title, Col.panelInk, ALIGN_CENTER);
    const bool noRel = ui.knobNoRel;
    ui.knobNoRel = true;
    const u32 knobId = HashId(id);
    const float wheel = in.wheel;
    const bool over = ui.mouseIn(Rect(r.x + x - 28, r.y + y - 36, 56, 74));
    if (wheelIndex >= 0) in.wheel = 0;
    if (ui.knob(knobId, r.x + x, r.y + y, nullptr, &v, (float)lo, (float)hi,
                (float)Clamp(0, lo, hi), false, fmt, 1.f, 44)) value = (int)lroundf(v);
    if (wheelIndex >= 0) {
      in.wheel = wheel;
      if (over && wheel != 0 && ui.active != knobId) {
        float& remainder = ideaLengthWheel[wheelIndex];
        remainder += wheel;
        const int steps = (int)remainder;
        remainder -= steps;
        value = Clamp(value + steps, lo, hi);
        if ((value == lo && remainder < 0) || (value == hi && remainder > 0)) remainder = 0;
      }
    }
    ui.knobNoRel = noRel;
    char text[32]; fmt((float)value, text);
    cv.textBox(FONT_NORMAL, box(x - 45, y + 27, 90, 22), text, Col.panelInk, ALIGN_CENTER);
  };
  if (seq.editorView == 1) {
    if (chordIdeaAudition) stopChordIdeaAudition();
    MelodyGeneration cfg = lane.generationSaved ? lane.generation : MelodyGeneration();
    if (!cfg.detailed) {
      cfg.detailed = 1; cfg.useScale = 1; cfg.lengthTicks = 480; cfg.step = 2;
      cfg.bars = Clamp((end + bar - 1) / bar, 1, 32);
    }
    const auto old = cfg;
    section(30, 106, "PITCH AND TIME");
    label(20, 59, 90, "Low pitch");
    auto stepFmt = [](int n, char* out) { snprintf(out, 32, "%d", n); };
    ui.stepper(HashId("idea.low"), box(110, 59, 58, 21), &cfg.low, 0, 127, stepFmt);
    label(182, 59, 80, "High pitch");
    ui.stepper(HashId("idea.high"), box(264, 59, 58, 21), &cfg.high, 0, 127, stepFmt);
    cfg.high = Max(cfg.low, cfg.high);
    label(340, 59, 75, "Note length");
    static const char* const lengths[] = {"1/64","1/32","1/16","1/8","1/4","1/2","1 bar"};
    static const int ticks[] = {60,120,240,480,960,1920,3840};
    int best = 0; for (int i = 1; i < 7; ++i) if (abs(ticks[i] - cfg.lengthTicks) < abs(ticks[best] - cfg.lengthTicks)) best = i;
    int pick = menu("idea.length", 415, 59, 100, lengths[best], lengths, 7);
    if (pick >= 0) cfg.lengthTicks = ticks[pick];
    label(530, 59, 65, "Scale");
    if (button("idea.scale", 600, 59, 110, cfg.useScale && lane.scale ? "On" : "Off", cfg.useScale && lane.scale, lane.scale != 0))
      cfg.useScale = !cfg.useScale;
    // The Ideas controls share the pattern's key, scale and voice mode.
    auto initSource = [&]() {
      if (!lane.count && !lane.nextId && !lane.root && !lane.source) {
        lane.source = source;
        lane.root = Clamp(p->E().pads[source].p.note, 0, 127);
      }
    };
    bool voiceChanged = false;
    label(20, 91, 42, "Key");
    int key = menu("idea.melodyKey", 62, 91, 60, kNoteNames[Clamp(lane.key, 0, 11)], kNoteNames, 12);
    if (key >= 0) { initSource(); lane.key = key; voiceChanged = true; }
    label(140, 91, 48, "Scale");
    const char* scaleNames[kSpreadScaleCount];
    for (int i = 0; i < kSpreadScaleCount; ++i) scaleNames[i] = kSpreadScales[i].name;
    int scale = menu("idea.melodyScale", 190, 91, 220, scaleNames[Clamp(lane.scale, 0, kSpreadScaleCount - 1)],
                     scaleNames, kSpreadScaleCount);
    if (scale >= 0) { initSource(); lane.scale = scale; voiceChanged = true; }
    label(440, 91, 56, "Voices");
    if (button("idea.mono", 500, 91, 82, lane.mono ? "Mono" : "Poly", lane.mono != 0, editable)) {
      initSource(); lane.mono = lane.mono ? 0 : 1; voiceChanged = true;
    }
    if (voiceChanged) p->publishMelodies();
    section(145, 127, "MELODY GENERATION");
    dial("idea.density", 70, 206, "Density %", cfg.density, 0, 100, FmtIdeaInteger);
    dial("idea.dv", 190, 206, "Density variation", cfg.densityVariation, 0, 100, FmtIdeaInteger);
    dial("idea.rv", 310, 206, "Range variation", cfg.rangeVariation, 0, 24, FmtIdeaInteger);
    int longer = Clamp((cfg.lengthLonger + 30) / 60, 0, 64);
    int shorter = Clamp((cfg.lengthShorter + 30) / 60, 0, 64);
    dial("idea.longer", 430, 206, "Longer notes", longer, 0, 64, FmtIdeaLonger, 0);
    dial("idea.shorter", 550, 206, "Shorter notes", shorter, 0, 64, FmtIdeaShorter, 1);
    cfg.lengthLonger = longer * 60;
    cfg.lengthShorter = shorter * 60;
    dial("idea.step", 670, 206, "Movement ± st", cfg.step, 0, 24, FmtIdeaInteger);
    section(280, 130, "ADDITIONAL SETTINGS");
    dial("idea.mv", 85, 344, "Movement variation", cfg.movementVariation, 0, 24, FmtIdeaInteger);
    dial("idea.rep", 225, 344, "Repetition %", cfg.repetition, 0, 100, FmtIdeaInteger);
    dial("idea.sync", 365, 344, "Syncopation %", cfg.syncopation, 0, 100, FmtIdeaInteger);
    dial("idea.bias", 505, 344, "Root bias %", cfg.rootBias, 0, 100, FmtIdeaInteger);
    dial("idea.dyn", 645, 344, "Dynamics %", cfg.dynamics, 0, 100, FmtIdeaInteger);
    if (memcmp(&cfg, &old, sizeof cfg) != 0) { lane.generation = cfg; lane.generationSaved = 1; }
    bool generate = button("idea.generate", r.w - 244, 424, 105, "Generate", true, editable);
    bool reroll = button("idea.reroll", r.w - 132, 424, 120, "Regenerate", false, editable);
    if (generate || reroll) {
      if (!lane.count && !lane.nextId && !lane.root && !lane.source) {
        lane.source = source; lane.root = Clamp(p->E().pads[source].p.note, 0, 127); lane.key = lane.root % 12;
      }
      lane.generation = cfg; lane.generationSaved = 1;
      if (reroll || !lane.seed) ++lane.seed;
      MelodyGeneration run = cfg;
      if (generate) run.variation = 100;
      run.bars = Clamp((end + bar - 1) / bar, 1, 32);
      GenerateMelody(lane, run, end, 240, bar);
      lane.generation = cfg;
      melodySelectionCount = 0; p->publishMelodies();
    }
    return;
  }

  auto& ci = lane.chordIdeas;
  auto totalTicks = [&] {
    int n = 0;
    for (int i = 0; i < ci.count; ++i) n += ci.blocks[i].length;
    return n;
  };
  auto readSequence = [&] {
    const bool fresh = !ci.initialized;
    ReadChordIdeas(ci, lane, end);
    if (fresh) ci.closeLead = 1;
    ci.masterOctave = 0;  // Read the pattern's absolute register.
    // Silence after the last chord is outside the editable sequence.
    while (ci.count && ci.blocks[ci.count - 1].rest) --ci.count;
    if (!ci.count) {
      ci.rate = bar; ci.chordCount = 4;
      static constexpr int degrees[] = {0, 4, 5, 3};
      static constexpr int semitones[] = {0, 7, 9, 5};
      for (int i = 0; i < 4; ++i) {
        ChordIdeaBlock b; b.length = bar;
        b.pitch = Clamp(60 + lane.key + semitones[i], 0, 127);
        b.quality = i == 2 ? 1 : 0;
        if (lane.chordKeyVoicing.scaleDegrees && lane.scale) {
          const auto& scale = kSpreadScales[Clamp(lane.scale, 1, kSpreadScaleCount - 1)];
          if (scale.count == 7) SetChordIdeaDegree(b, lane, degrees[i], 5);
          else SetChordIdeaDegree(b, lane, i % scale.count, 5);
        }
        ci.blocks[ci.count++] = b;
      }
    }
    ci.initialized = 1;
    chordIdeaSelected = 0; chordIdeaScroll = 0; chordIdeaEnsureVisible = true;
  };
  if (!ci.initialized) readSequence();
  ci.count = Clamp(ci.count, 1, kChordIdeaBlocks);
  chordIdeaSelected = Clamp(chordIdeaSelected, 0, ci.count - 1);
  auto copyEditorVoicing = [&] {
    const auto& v = lane.chordKeyVoicing;
    for (int i = 0; i < ci.count; ++i) {
      auto& b = ci.blocks[i];
      if (b.rest) continue;
      b.voiced = true; b.inversion = v.inversion; b.spread = v.spread;
      b.voices = v.voices; b.bass = v.bass; b.lead = v.lead; b.strum = v.strum;
    }
  };
  const auto& currentVoice = lane.chordKeyVoicing;
  if (chordIdeaVoicingSource == &ci) {
    const auto& old = chordIdeaLastVoicing;
    if (old.inversion != currentVoice.inversion || old.spread != currentVoice.spread ||
        old.voices != currentVoice.voices || old.bass != currentVoice.bass || old.lead != currentVoice.lead)
      copyEditorVoicing();
  }
  chordIdeaVoicingSource = &ci; chordIdeaLastVoicing = currentVoice;

  // Separate the sequence editor from the generation settings.
  section(30, 220, "CHORD SEQUENCE");
  drawChordIdeasPresets(r);
  if (btn(HashId("idea.extractBass"), Rect(r.x + r.w - 128, r.y + 31, 116, 22),
          "Extract Bass...", false, editable, nullptr, FONT_NORMAL)) {
    bassIdeaSource = lane;
    bassIdeaSource.count = 0;
    int length = 0;
    for (int i = 0; i < ci.count; ++i) length = Min(kMelodyMaxTicks, length + ci.blocks[i].length);
    if (length > 0 && ApplyChordIdeas(bassIdeaSource, ci, length)) {
      stopChordIdeaAudition(); bassIdeaEnd = length; bassFromIdeas = true;
      bassTarget = (p->cur + 1) % Plugin::kEngines;
      bassPad = p->enginePadView[bassTarget].pad;
      bassPattern = p->seqs[bassTarget].current;
      melodyUtility = 2; genOpen = true;
    } else p->setStatus("Could not extract this chord sequence");
    return;
  }
  if (button("idea.free", 20, 55, 96, "Free Chord", !lane.chordKeyVoicing.scaleDegrees, editable) && lane.chordKeyVoicing.scaleDegrees) {
    FreeChordIdeas(ci, lane);
    lane.chordKeyVoicing.scaleDegrees = false; lane.chordKeyVoicing.quality = 0; melodyVoicing = lane.chordKeyVoicing;
  }
  if (button("idea.degree", 120, 55, 110, "Scale Degree", lane.chordKeyVoicing.scaleDegrees, editable)) {
    lane.chordKeyVoicing.scaleDegrees = true; lane.chordKeyVoicing.quality = kMelodyChordCount - 2;
    if (!lane.scale) lane.scale = 1;
    melodyVoicing = lane.chordKeyVoicing;
    for (int i = 0; i < ci.count; ++i) if (!ci.blocks[i].rest) SetChordIdeaPitch(ci.blocks[i], lane);
    if (ci.count == 1 && ci.blocks[0].rest && !lane.count) {
      ci.blocks[0].rest = false; SetChordIdeaDegree(ci.blocks[0], lane, 0, 5);
    }
  }
  label(240, 55, 32, "Key");
  int key = menu("idea.key", 272, 55, 48, kNoteNames[Clamp(lane.key, 0, 11)], kNoteNames, 12);
  if (key >= 0) lane.key = key;
  const char* names[kSpreadScaleCount];
  for (int i = 0; i < kSpreadScaleCount; ++i) names[i] = kSpreadScales[i].name;
  int scale = Clamp(lane.scale, 1, kSpreadScaleCount - 1);
  int pick = menu("idea.scalePick", 326, 55, 160, names[scale], names + 1, kSpreadScaleCount - 1);
  if (pick >= 0) lane.scale = pick + 1;
  else if (!lane.scale) lane.scale = 1;
  if (lane.chordKeyVoicing.scaleDegrees) {
    for (int i = 0; i < ci.count; ++i) {
      auto& b = ci.blocks[i];
      if (b.rest) continue;
      if (b.degree < 0) SetChordIdeaPitch(b, lane);
      else SetChordIdeaDegree(b, lane, b.degree, b.octave);
    }
  }
  static const char* const shortRates[] = {"1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars"};
  const int rateTicks[] = {240, 480, 960, 1920, bar, 2 * bar, 4 * bar, 8 * bar, 16 * bar};
  auto durationName = [&](int ticks, char* out, int size) {
    for (int i = 0; i < 9; ++i) if (ticks == rateTicks[i]) { snprintf(out, size, "%s", shortRates[i]); return; }
    snprintf(out, size, "%.2f beats", ticks / (double)kMelodyPPQ);
  };
  label(495, 55, 55, "Octave");
  ui.stepper(HashId("idea.masterOct"), box(550, 55, 68, 21), &ci.masterOctave, -3, 3,
    [](int n, char* out) { snprintf(out, 32, "%+d", n); });
  if (button("idea.closeLead", 625, 55, 94, "Voice lead", ci.closeLead != 0)) ci.closeLead = !ci.closeLead;
  char rateName[32]; durationName(ci.rate, rateName, sizeof rateName);

  const Rect strip = box(20, 82, r.w - 40, 62);
  cv.fill(strip, MixColor(Col.panel, Col.frame, .12f)); cv.frame(strip, Col.frame);
  // Reserve a small gutter so the final block's frame stays inside the clip.
  const Rect content(strip.x + 3, strip.y, strip.w - 6, strip.h);
  int widths[kChordIdeaBlocks], offsets[kChordIdeaBlocks + 1]; offsets[0] = 0;
  constexpr int minWidth = 112;
  int natural = 0;
  for (int i = 0; i < ci.count; ++i) {
    widths[i] = Clamp((int)lround(100.0 * ci.blocks[i].length / kMelodyPPQ), minWidth, 220);
    natural += widths[i];
  }
  if (natural > content.w && ci.count * minWidth <= content.w) {
    // Fit the whole sequence whenever every block can retain a readable width.
    const int room = content.w - ci.count * minWidth;
    const int weight = natural - ci.count * minWidth;
    int cumulative = 0, assigned = 0;
    for (int i = 0; i < ci.count; ++i) {
      cumulative += widths[i] - minWidth;
      const int next = weight ? (int)((long long)room * cumulative / weight) : 0;
      widths[i] = minWidth + next - assigned;
      assigned = next;
    }
  } else if (natural < content.w) {
    for (int i = 0; i < ci.count; ++i) {
      int extra = (int)((long long)(content.w - natural) * (i + 1) / ci.count) -
                  (int)((long long)(content.w - natural) * i / ci.count);
      widths[i] += extra;
    }
  }
  for (int i = 0; i < ci.count; ++i) offsets[i + 1] = offsets[i] + widths[i];
  const int maxScroll = Max(0, offsets[ci.count] - content.w);
  chordIdeaScroll = Clamp(chordIdeaScroll, 0.f, (float)maxScroll);
  if (chordIdeaEnsureVisible) {
    if (offsets[chordIdeaSelected] < chordIdeaScroll) chordIdeaScroll = (float)offsets[chordIdeaSelected];
    if (offsets[chordIdeaSelected + 1] > chordIdeaScroll + content.w)
      chordIdeaScroll = (float)Max(0, offsets[chordIdeaSelected + 1] - content.w);
    chordIdeaEnsureVisible = false;
  }
  if (content.contains(in.mx, in.my) && in.wheel) chordIdeaScroll = Clamp(chordIdeaScroll - in.wheel * 50, 0.f, (float)maxScroll);
  int insertion = ci.count;
  if (chordIdeaDrag >= 0) {
    const int local = in.mx - content.x + (int)chordIdeaScroll;
    insertion = 0;
    while (insertion < ci.count && local >= offsets[insertion] + widths[insertion] / 2) ++insertion;
    if (in.down[0] && maxScroll && in.mx < content.x + 18) chordIdeaScroll = Max(0.f, chordIdeaScroll - 3);
    if (in.down[0] && maxScroll && in.mx > content.r() - 18) chordIdeaScroll = Min((float)maxScroll, chordIdeaScroll + 3);
  }
  cv.pushClip(content);
  for (int i = 0; i < ci.count; ++i) {
    const auto& b = ci.blocks[i];
    Rect q(content.x + offsets[i] - (int)chordIdeaScroll, strip.y + 1, widths[i] - 2, strip.h - 2);
    cv.fill(q, i == chordIdeaSelected ? Col.accent : b.rest ? Col.raised : MixColor(Col.raised, Col.accent, .28f));
    cv.frame(q, Col.frame);
    if (b.rest) {
      cv.pushClip(q.inset(2));
      const u32 hatch = i == chordIdeaSelected ? MixColor(Col.accent, Col.accentText, .27f) : MixColor(Col.raised, Col.frame, .35f);
      for (int hx = q.x - q.h; hx < q.r(); hx += 9) cv.line(hx, q.b(), hx + q.h, q.y, 1.f, hatch);
      cv.popClip();
    }
    const u32 ink = i == chordIdeaSelected ? Col.accentText : Col.panelInk;
    char heading[96], length[32]; durationName(b.length, length, sizeof length);
    if (b.rest) snprintf(heading, sizeof heading, "Rest");
    else {
      MelodyEvent preview = {};
      preview.pitch = (u8)Clamp(b.pitch, 0, 127);
      VoiceMelodyChord(lane, preview, ChordIdeaVoicing(lane, b));
      FormatMelodyChord(preview, heading, sizeof heading);
    }
    cv.pushClip(q.inset(2));
    cv.textBox(FONT_SMALL, Rect(q.x + 4, q.y + 1, 18, 14), "||", ink);
    cv.textBox(FONT_CAP, Rect(q.x + 18, q.y + 3, q.w - 46, 24), heading, ink);
    const Rect lock(q.r() - 26, q.y + 4, 22, 24);
    cv.fill(lock, b.locked ? Col.accent : MixColor(Col.raised, Col.frame, .25f));
    cv.frame(lock, Col.frame);
    const u32 lockInk = b.locked ? Col.accentText : ink;
    cv.frame(Rect(lock.x + 7, lock.y + 10, 9, 8), lockInk);
    cv.line(lock.x + 9, lock.y + 10, lock.x + 9, lock.y + (b.locked ? 6 : 5), 1.5f, lockInk);
    cv.line(lock.x + 9, lock.y + (b.locked ? 6 : 5), lock.x + 14, lock.y + (b.locked ? 6 : 5), 1.5f, lockInk);
    if (b.locked) cv.line(lock.x + 14, lock.y + 6, lock.x + 14, lock.y + 10, 1.5f, lockInk);
    if (content.contains(in.mx, in.my) && lock.contains(in.mx, in.my) && in.pressed[0]) {
      ci.blocks[i].locked = !ci.blocks[i].locked;
    }
    cv.fill(Rect(q.x + 1, q.y + 35, q.w - 2, 1), Col.frame);
    cv.textBox(FONT_SMALL, Rect(q.x + 3, q.y + 37, q.w - 36, 20), length, ink);
    const Rect tie(q.r() - 32, q.y + 38, 28, 19);
    cv.fill(tie, b.tie ? Col.accent : MixColor(Col.raised, Col.frame, .25f));
    cv.textBox(FONT_SMALL, tie, "Tie", b.tie ? Col.accentText : ink, ALIGN_CENTER);
    if (!b.rest && content.contains(in.mx, in.my) && tie.contains(in.mx, in.my) && in.pressed[0])
      ci.blocks[i].tie = !ci.blocks[i].tie;
    cv.popClip();
    if (content.contains(in.mx, in.my) && q.contains(in.mx, in.my) && !lock.contains(in.mx, in.my) && !tie.contains(in.mx, in.my) && in.pressed[0]) {
      chordIdeaSelected = i; chordIdeaDrag = i; chordIdeaDragX = in.mx;
      ui.active = HashId("idea.blockDrag");
    }
  }
  if (chordIdeaDrag >= 0 && abs(in.mx - chordIdeaDragX) > 5) {
    int x = content.x + offsets[Clamp(insertion, 0, ci.count)] - (int)chordIdeaScroll;
    cv.fill(Rect(x - 1, strip.y, 3, strip.h), Col.accent);
  }
  cv.popClip();
  if (chordIdeaDrag >= 0 && !in.down[0]) {
    int from = chordIdeaDrag;
    if (from < ci.count && abs(in.mx - chordIdeaDragX) > 5) {
      int dest = Clamp(insertion - (insertion > from ? 1 : 0), 0, ci.count - 1);
      auto item = ci.blocks[from];
      for (int i = from; i < dest; ++i) ci.blocks[i] = ci.blocks[i + 1];
      for (int i = from; i > dest; --i) ci.blocks[i] = ci.blocks[i - 1];
      ci.blocks[dest] = item; chordIdeaSelected = dest; chordIdeaEnsureVisible = true;
    }
    chordIdeaDrag = -1;
    if (ui.active == HashId("idea.blockDrag")) ui.active = 0;
  }
  if (maxScroll) {
    float scroll = chordIdeaScroll;
    if (ui.hslider(HashId("idea.scroll"), box(20, 145, r.w - 40, 12), &scroll, 0, (float)maxScroll, 0, FmtIdeaInteger))
      chordIdeaScroll = scroll;
  }
  const int total = totalTicks();
  bool addChord = button("idea.add", 20, 163, 74, "+ Chord", false, editable && ci.count < kChordIdeaBlocks && total < kMelodyMaxTicks);
  bool addRest = button("idea.addRest", 98, 163, 68, "+ Rest", false, editable && ci.count < kChordIdeaBlocks && total < kMelodyMaxTicks);
  if (addChord || addRest) {
    int i = chordIdeaSelected;
    auto b = ci.blocks[i];
    b.length = Min(ci.rate, kMelodyMaxTicks - total); b.locked = false; b.rest = addRest;
    if (!addRest && ci.blocks[i].rest) {
      b.pitch = Clamp(60 + lane.key, 0, 127); b.quality = lane.chordKeyVoicing.quality; b.degree = -1;
      if (lane.chordKeyVoicing.scaleDegrees && lane.scale) SetChordIdeaDegree(b, lane, 0, 5);
    }
    for (int j = ci.count; j > i + 1; --j) ci.blocks[j] = ci.blocks[j - 1];
    ci.blocks[i + 1] = b; ++ci.count; chordIdeaSelected = i + 1; chordIdeaEnsureVisible = true;
  }
  if (button("idea.remove", 170, 163, 62, "Remove", false, editable && ci.count > 1)) {
    for (int i = chordIdeaSelected; i + 1 < ci.count; ++i) ci.blocks[i] = ci.blocks[i + 1];
    --ci.count; chordIdeaSelected = Clamp(chordIdeaSelected, 0, ci.count - 1); chordIdeaEnsureVisible = true;
  }
  auto& selected = ci.blocks[chordIdeaSelected];
  label(240, 163, 52, "Length");
  char lengthName[32]; durationName(selected.length, lengthName, sizeof lengthName);
  int len = menu("idea.length", 294, 163, 95, lengthName, shortRates, 9);
  if (len >= 0 && totalTicks() - selected.length + rateTicks[len] <= kMelodyMaxTicks) selected.length = rateTicks[len];
  char totalName[80];
  int ticks = totalTicks(), bars = ticks / bar, rem = ticks % bar;
  if (rem) {
    char part[32]; durationName(rem, part, sizeof part);
    snprintf(totalName, sizeof totalName, "Total %d bar%s + %s", bars, bars == 1 ? "" : "s", part);
  } else snprintf(totalName, sizeof totalName, "Total %d bar%s", bars, bars == 1 ? "" : "s");
  label(405, 163, 260, totalName);
  label(20, 193, 38, "Type");
  static const char* const types[] = {"Chord", "Rest"};
  int type = menu("idea.type", 60, 193, 105, types[selected.rest ? 1 : 0], types, 2);
  if (type >= 0) selected.rest = type == 1;
  if (!selected.rest) {
    if (lane.chordKeyVoicing.scaleDegrees && lane.scale) {
      const auto& scale = kSpreadScales[Clamp(lane.scale, 1, kSpreadScaleCount - 1)];
      static const char* const roman[] = {"I","II","III","IV","V","VI","VII","VIII","IX","X","XI","XII"};
      char names[12][32]; const char* items[12];
      for (int i = 0; i < scale.count; ++i) {
        snprintf(names[i], sizeof names[i], "%s %s", roman[i], kNoteNames[SpreadPitchClass(lane.key + scale.semitones[i])]);
        items[i] = names[i];
      }
      int d = menu("idea.degreePick", 180, 193, 86, items[Clamp(selected.degree, 0, scale.count - 1)], items, scale.count);
      if (d >= 0) SetChordIdeaDegree(selected, lane, d, selected.octave);
    } else {
      int pc = menu("idea.root", 180, 193, 55, kNoteNames[SpreadPitchClass(selected.pitch)], kNoteNames, 12);
      if (pc >= 0) selected.pitch = NearestPitchClass(selected.pitch, pc);
      const char* names[kMelodyChordCount - 1];
      for (int i = 0; i < kMelodyChordCount - 2; ++i) names[i] = kMelodyChords[i].name;
      names[kMelodyChordCount - 2] = "Custom";
      int current = selected.quality == kMelodyChordCount - 1 ? kMelodyChordCount - 2 : Clamp(selected.quality, 0, kMelodyChordCount - 3);
      int q = menu("idea.quality", 238, 193, 95, names[current], names, kMelodyChordCount - 1);
      if (q == kMelodyChordCount - 2 && current != q) {
        ChordIdeas single = {}; single.count = 1; single.blocks[0] = selected;
        FreeChordIdeas(single, lane); selected = single.blocks[0];
      } else if (q >= 0 && q < kMelodyChordCount - 2) { selected.quality = q; selected.customCount = 0; }
    }
    label(340, 193, 46, "Octave");
    int octave = lane.chordKeyVoicing.scaleDegrees ? selected.octave : selected.pitch / 12;
    int oldOctave = octave;
    ui.stepper(HashId("idea.oct"), box(387, 193, 54, 21), &octave, 0, 9, [](int n, char* out) { snprintf(out, 32, "%d", n); });
    if (octave != oldOctave) {
      if (lane.chordKeyVoicing.scaleDegrees) SetChordIdeaDegree(selected, lane, selected.degree, octave);
      else selected.pitch = Clamp(selected.pitch + 12 * (octave - oldOctave), 0, 127);
    }
    if (button("idea.voicingPanel", 458, 193, 112, chordIdeaVoicingOpen ? "Voicing" : "Voicing...", chordIdeaVoicingOpen))
      chordIdeaVoicingOpen = !chordIdeaVoicingOpen;
    if (button("idea.tie", 576, 193, 54, "Tie", selected.tie)) selected.tie = !selected.tie;
    if (button("idea.rollOne", 634, 193, 82, "Roll", false, !selected.locked && editable))
      RollChordIdea(selected, lane, ci);
  }

  if (chordIdeaVoicingOpen) {
    section(258, 150, "CHORD VOICING");
    if (button("idea.voicingClose", r.w - 100, 259, 80, "Close")) chordIdeaVoicingOpen = false;
    if (selected.rest) {
      label(20, 297, 360, "Select a chord block to edit its voicing.");
    } else {
      if (!selected.voiced) {
        const auto& v = lane.chordKeyVoicing;
        selected.voiced = true; selected.inversion = v.inversion; selected.spread = v.spread;
        selected.voices = v.voices; selected.bass = v.bass; selected.lead = v.lead; selected.strum = v.strum;
      }
      auto stepFmt = [](int n, char* out) { snprintf(out, 32, "%d", n); };
      label(20, 292, 68, "Inversion");
      ui.stepper(HashId("idea.inv"), box(90, 292, 62, 22), &selected.inversion, 0, 7, stepFmt);
      label(165, 292, 50, "Spread");
      static const char* const spreads[] = {"Close", "Open", "Wide"};
      int sp = menu("idea.spread", 218, 292, 83, spreads[Clamp(selected.spread, 0, 2)], spreads, 3);
      if (sp >= 0) selected.spread = sp;
      label(313, 292, 65, "Extension");
      static const char* const extensions[] = {"Quality", "Triad", "7th", "9th", "11th", "13th"};
      int ext = menu("idea.extension", 380, 292, 95, extensions[Clamp(selected.extension, 0, 5)], extensions, 6);
      if (ext >= 0) selected.extension = ext;
      label(486, 292, 38, "Bass");
      static const char* const bass[] = {"Off", "Root octave", "Follow inversion"};
      int ba = menu("idea.bass", 528, 292, 145, bass[Clamp(selected.bass, 0, 2)], bass, 3);
      if (ba >= 0) selected.bass = ba;
      label(20, 330, 48, "Voices");
      ui.stepper(HashId("idea.voices"), box(70, 330, 62, 22), &selected.voices, 0, 8, stepFmt);
      label(150, 330, 48, "Strum");
      ui.stepper(HashId("idea.strum"), box(200, 330, 78, 22), &selected.strum, -240, 240, stepFmt);
      if (button("idea.lead", 294, 330, 95, "Local lead", selected.lead, !ci.closeLead)) selected.lead = !selected.lead;
      if (button("idea.voiceAll", 405, 330, 112, "Copy to All")) {
        const auto v = selected;
        for (int i = 0; i < ci.count; ++i) {
          auto& b = ci.blocks[i];
          if (b.rest || b.locked) continue;
          b.voiced = true; b.inversion = v.inversion; b.spread = v.spread; b.voices = v.voices;
          b.bass = v.bass; b.lead = v.lead; b.extension = v.extension; b.strum = v.strum;
        }
      }
      if (selected.quality == kMelodyChordCount - 1 && selected.customCount > 0) {
        label(20, 370, 112, "Semitones");
        if (!chordIdeaIntervals.active) {
          char value[80] = {}; int pos = 0;
          for (int j = 0; j < selected.customCount; ++j)
            pos += snprintf(value + pos, sizeof value - pos, "%s%d", j ? "," : "", int(selected.custom[j]));
          chordIdeaIntervals.setText(value);
        }
        if (textField(HashId("idea.customIntervals"), chordIdeaIntervals, box(132, 370, 220, 22), FONT_SMALL, Col.text, 60) == TEXT_ENTER) {
          const char* text = chordIdeaIntervals.text.c(); int n = 0;
          while (*text && n < kMelodyTones) {
            char* next; long value = strtol(text, &next, 10); if (next == text) break;
            selected.custom[n++] = (signed char)Clamp(value, -36L, 48L);
            text = next; while (*text == ' ' || *text == ',') ++text;
          }
          if (n) { selected.customCount = n; selected.voices = n; selected.inversion = selected.spread = 0; }
        }
      } else label(20, 370, r.w - 40, ci.closeLead ? "Sequence voice leading chooses nearby inversions and registers." :
                                                       "Strum is in ticks. Local lead follows the previous chord.");
    }
  } else {
  section(258, 150, "CHORD GENERATION");
  label(220, 259, 44, "Style");
  int style = menu("idea.style", 266, 259, 150, kChordStyles[Clamp(ci.style, 0, kChordStylesCount - 1)], kChordStyles, kChordStylesCount);
  if (style >= 0) SetChordIdeaStyle(ci, style);
  label(478, 259, 65, "Roll rate");
  int rate = menu("idea.rate", 548, 259, 110, rateName, shortRates, 9);
  if (rate >= 0) ci.rate = rateTicks[rate];
  dial("idea.move", 85, 337, "Movement", ci.movement, 0, 12, FmtIdeaInteger);
  dial("idea.cvar", 225, 337, "Move variation", ci.movementVariation, 0, 12, FmtIdeaAmount);
  dial("idea.vvar", 365, 337, "Voice variation", ci.voicingVariation, 0, 100, FmtIdeaInteger);
  dial("idea.rest", 505, 337, "Rest amount %", ci.restAmount, 0, 100, FmtIdeaInteger);
  dial("idea.count", 645, 337, "Chord count", ci.chordCount, 1, 32, FmtIdeaInteger);
  char rollLength[100];
  const long long rollTicks = (long long)ci.rate * ci.chordCount;
  if (rollTicks > kMelodyMaxTicks) snprintf(rollLength, sizeof rollLength, "Roll length exceeds maximum");
  else snprintf(rollLength, sizeof rollLength, "Roll: %d chords  /  %.2f beats", ci.chordCount, rollTicks / (double)kMelodyPPQ);
  const bool freeChord = !lane.chordKeyVoicing.scaleDegrees;
  const int poolCount = __builtin_popcount(ci.qualityPool & 0x7ffffu);
  cv.textBox(FONT_BOLD, box(20, 383, r.w - (freeChord ? 330 : 180), 20), rollLength, Col.text, 0);
  if (freeChord && button("idea.poolOpen", r.w - 300, 382, 140,
                          poolCount ? Str::fmt("Quality pool %d/%d", poolCount, kMelodyChordCount - 2).c() : "Starting quality only",
                          chordIdeaPoolOpen, editable)) chordIdeaPoolOpen = true;
  if (button("idea.noRepeat", r.w - 152, 382, 132, ci.noRepeat ? "No repeats: On" : "No repeats: Off",
             ci.noRepeat != 0, editable))
    ci.noRepeat = !ci.noRepeat;

  }

  if (button("idea.read", 20, 424, 100, "Read Pattern")) readSequence();
  if (button("idea.new", 130, 424, 110, "Roll Sequence", true, editable)) {
    if ((long long)ci.chordCount * ci.rate > kMelodyMaxTicks)
      p->setStatus("This rate and chord count exceed the maximum sequence length.");
    else {
      GenerateChordIdeas(ci, lane, kMelodyMaxTicks, false); chordIdeaSelected = 0;
      chordIdeaScroll = 0; chordIdeaEnsureVisible = true;
    }
  }
  if (button("idea.again", 246, 424, 112, "Re-roll Unlocked", false, editable)) GenerateChordIdeas(ci, lane, kMelodyMaxTicks, true);
  if (button("idea.audition", 365, 424, 100, chordIdeaAudition && !chordIdeaSync ? "Stop audition" : "Audition",
             chordIdeaAudition && !chordIdeaSync)) {
    if (chordIdeaAudition && !chordIdeaSync) stopChordIdeaAudition();
    else {
      stopChordIdeaAudition();
      chordIdeaAudition = true; chordIdeaAuditionEngine = p->cur; chordIdeaAuditionSerial = p->stateSerial;
      chordIdeaAuditionIndex = -1; chordIdeaAuditionStart = ui.now;
    }
  }
  if (button("idea.syncAudition", 470, 424, 112, chordIdeaSync ? "Stop Sync" : "Sync Audition", chordIdeaSync, ci.count > 0)) {
    if (chordIdeaSync) stopChordIdeaAudition();
    else {
      stopChordIdeaAudition();
      chordIdeaAudition = chordIdeaSync = true; chordIdeaAuditionEngine = p->cur; chordIdeaAuditionSerial = p->stateSerial;
      chordIdeaAuditionIndex = -1; chordIdeaPreviewValid = false;
      p->setStatus("Sync Audition follows the running sequencer");
    }
  }
  if (ui.mouseIn(box(470, 424, 112, 22))) hint = "Preview in the current pattern while the sequencer runs";
  if (button("idea.apply", r.w - 112, 424, 100, "Apply", true, editable && ci.count)) {
    int needed = (int)ceil(totalTicks() / (StepBeats(pat.res) * kMelodyPPQ));
    if (needed > Pattern::kMaxSteps) p->setStatus("Sequence exceeds 128 steps. Choose a longer pattern step length.");
    else {
      if (!lane.count && !lane.nextId && !lane.root && !lane.source) {
        lane.source = source; lane.root = Clamp(p->E().pads[source].p.note, 0, 127);
      }
      if (ApplyChordIdeas(lane, ci, Max(end, totalTicks()))) {
        lane.renderedPlayback = 1;  // Play the original chord part after applying Ideas.
        if (needed > pat.length) pat.setSteps(needed);
        melodySelectionCount = 0; p->publishMelodies();
      } else p->setStatus("Not enough space for the chord sequence.");
      stopChordIdeaAudition();
    }
  }
  // Audition uses the full sequence duration, including long chords.
  const int sequenceEnd = Max(1, totalTicks());
  if (chordIdeaAudition && ci.count) {
    animNext = true;
    // Rebuild the preview when any chord or shared voicing setting changes.
    // Use the same application path so voice leading and protected chords match Apply.
    u32 hash = 2166136261u;
    auto mix = [&](int v) { hash = (hash ^ (u32)v) * 16777619u; };
    mix(lane.key); mix(lane.scale); mix(lane.chordKeyVoicing.scaleDegrees);
    const auto& v = lane.chordKeyVoicing;
    mix(v.quality); mix(v.inversion); mix(v.spread); mix(v.voices); mix(v.bass); mix(v.lead); mix(v.strum);
    mix(v.customCount); for (int j = 0; j < kMelodyTones; ++j) mix(v.custom[j]);
    mix(end); mix(pat.res); mix(seq.current); mix(lane.count); mix(lane.nextId); mix(ci.count); mix(sequenceEnd); mix(ci.masterOctave); mix(ci.closeLead);
    int duration = 0;
    for (int i = 0; i < ci.count; ++i) {
      const auto& b = ci.blocks[i];
      mix(b.length); mix(b.pitch); mix(b.quality); mix(b.rest); mix(b.locked);
      mix(b.voiced); mix(b.inversion); mix(b.spread); mix(b.voices); mix(b.bass); mix(b.lead); mix(b.extension); mix(b.strum);
      mix(b.tie); mix(b.degree); mix(b.octave); mix(b.customCount);
      for (int j = 0; j < kMelodyTones; ++j) mix(b.custom[j]);
      duration = Min(sequenceEnd, duration + b.length);
    }
    if (!chordIdeaPreviewValid || hash != chordIdeaPreviewHash) {
      if (!chordIdeaSync) p->E().post(MSG_CHORD_PREVIEW, 0, -1);
      chordIdeaPreview = lane;
      if (!lane.count && !lane.nextId && !lane.root && !lane.source) {
        chordIdeaPreview.source = source;
        chordIdeaPreview.root = Clamp(p->E().pads[source].p.note, 0, 127);
      }
      chordIdeaPreviewValid = ApplyChordIdeas(chordIdeaPreview, ci, Max(end, sequenceEnd));
      chordIdeaPreviewHash = hash;
      chordIdeaAuditionStart = ui.now;
      chordIdeaAuditionIndex = -1;
      if (chordIdeaSync) {
        if (chordIdeaPreviewValid) {
          chordIdeaPreview.renderedPlayback = 1;
          const double stepTicks = StepBeats(pat.res) * kMelodyPPQ;
          const int previewSteps = (int)ceil(Max(end, sequenceEnd) / stepTicks);
          if (previewSteps > Pattern::kMaxSteps) {
            p->previewChordEngine = p->previewChordPattern = -1;
            p->publishMelodies();
            p->setStatus("Sequence exceeds 128 steps. Choose a longer pattern step length.");
            return;
          }
          chordIdeaPreview.auditionLengthTicks = (int)lround(previewSteps * stepTicks);
          p->previewChordMelody = chordIdeaPreview;
          p->previewChordEngine = p->cur; p->previewChordPattern = seq.current;
        } else {
          p->previewChordEngine = p->previewChordPattern = -1;
          p->setStatus("Could not preview this chord sequence");
        }
        p->publishMelodies();
      }
    }
    // The sequencer schedules the staged lane against the host/internal clock.
    if (chordIdeaSync) return;
    const double ticks = (ui.now - chordIdeaAuditionStart) * Max(20.0, p->tempo) / 60.0 * kMelodyPPQ;
    int at = (int)fmod(ticks, Max(1, duration)), index = 0, start = 0;
    while (index + 1 < ci.count && at >= ci.blocks[index].length) {
      at -= ci.blocks[index].length; start += ci.blocks[index].length; ++index;
    }
    if (index != chordIdeaAuditionIndex && chordIdeaPreviewValid) {
      p->E().post(MSG_CHORD_PREVIEW, 0, -1);
      chordIdeaAuditionIndex = index;
      const auto& b = ci.blocks[index];
      const MelodyEvent* event = nullptr;
      if (!b.rest) for (int i = 0; i < chordIdeaPreview.count; ++i) {
        const auto& e = chordIdeaPreview.events[i];
        if (e.tones && e.start == start) { event = &e; break; }
      }
      if (event) {
        const int root = lane.count || lane.nextId || lane.root || lane.source ? lane.root : p->E().pads[source].p.note;
        MelodyEvent e = *event;
        e.length = Clamp((int)lround(Min(b.length, sequenceEnd - start) * 60000.0 / (Max(20.0, p->tempo) * kMelodyPPQ)), 1, 3600000);
        auto play = [&](int pitch) {
          pitch = Clamp(pitch, 0, 127);
          p->E().post(MSG_CHORD_PREVIEW, source, 100 + 256 * (Clamp(pitch - root, -127, 127) + 128) +
                      (pitch + 1) * 262144, &e);
        };
        for (int j = 0; j < e.tones; ++j) play(int(e.pitch) + e.intervals[j]);
        const int bass = MelodyBassPitch(e);
        if (bass >= 0) play(bass);
      }
    }
  }
}
