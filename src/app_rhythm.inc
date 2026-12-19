// Pattern-level rhythm and bass tools. The source phrase stays in the editor
// until Render is explicitly requested.
void App::drawMelodyUtility() {
  const Rect r = genRect();
  auto& seq = p->S();
  auto& pat = seq.pats[Clamp(seq.current, 0, Sequencer::kPatterns - 1)];
  auto& lane = pat.melody;
  const int end = (int)lround(Clamp(pat.length, 1, Pattern::kMaxSteps) * StepBeats(pat.res) * kMelodyPPQ);
  auto box = [&](int x, int y, int w, int h = 22) { return Rect(r.x + x, r.y + y, w, h); };
  auto label = [&](int x, int y, int w, const char* text) {
    cv.textBox(FONT_NORMAL, box(x, y, w), text, Col.panelInk);
  };
  auto button = [&](const char* id, int x, int y, int w, const char* text, bool on = false, bool enable = true) {
    return btn(HashId(id), box(x, y, w), text, on, enable, nullptr, FONT_NORMAL);
  };
  auto menu = [&](const char* id, int x, int y, int w, const char* title, const char* const* names, int n) {
    return dropdown(HashId(id), box(x, y, w), title, names, n);
  };
  auto section = [&](int y, const char* title) {
    cv.fill(box(12, y, r.w - 24, 23), MixColor(Col.panel, Col.frame, .23f));
    cv.textBox(FONT_BOLD, box(20, y, r.w - 40, 23), title, Col.panelInk);
  };
  static const char* const engines[] = {"Engine 1", "Engine 2", "Engine 3", "Engine 4",
                                         "Engine 5", "Engine 6", "Engine 7", "Engine 8"};
  cv.fill(r, Col.panel); cv.frame(r, Col.frame);
  cv.textBox(FONT_TITLE, box(14, 5, r.w - 60, 25), melodyUtility == 2 ? "EXTRACT BASS" : "RHYTHM", Col.panelInk);
  if (button(melodyUtility == 2 ? "bass.close" : "rh.close", r.w - 39, 7, 27, "x")) {
    genOpen = false; melodyUtility = 0; return;
  }
  cv.fill(box(12, 34, r.w - 24, 1), Col.frame);
  if (melodyUtility == 2) {
    section(43, "SOURCE CHORDS");
    label(22, 75, 120, "Pitch source");
    static const char* const sources[] = {"Chord root", "Lowest voiced note"};
    int pick = menu("bass.lowest", 150, 75, 170, sources[bassLowest], sources, 2);
    if (pick >= 0) bassLowest = pick != 0;
    label(350, 75, 90, "Octave down");
    static const char* const octaves[] = {"0", "1", "2", "3"};
    pick = menu("bass.octave", 442, 75, 75, octaves[bassOctaves], octaves, 4);
    if (pick >= 0) bassOctaves = pick;
    section(115, "DESTINATION");
    label(22, 148, 120, "Send to engine");
    bassTarget = Clamp(bassTarget, 0, Plugin::kEngines - 1);
    pick = menu("bass.target", 150, 148, 140, engines[bassTarget], engines, Plugin::kEngines);
    if (pick >= 0) {
      bassTarget = pick;
      bassPad = bassTarget == p->cur ? p->selPad : p->enginePadView[bassTarget].pad;
    }
    auto& targetSeq = p->seqs[bassTarget];
    auto& targetPat = targetSeq.pats[Clamp(targetSeq.current, 0, Sequencer::kPatterns - 1)];
    const auto& target = targetPat.melody;
    const bool bound = target.count || target.nextId || target.root || target.source || target.seed;
    label(22, 180, 120, bound ? "Pattern source" : "Source pad (1–64)");
    double padNumber = Clamp(bassPad, 0, Pattern::kRows - 1) + 1;
    if (!bound && numBox(HashId("bass.pad"), box(150, 180, 70), &padNumber, 1, 1, Pattern::kRows, "%.0f"))
      bassPad = Clamp((int)lround(padNumber) - 1, 0, Pattern::kRows - 1);
    const int pad = Clamp(bound ? target.source : bassPad, 0, Pattern::kRows - 1);
    char padName[12]; PadLabel(pad, padName);
    label(240, 180, r.w - 262, Str::fmt("Pattern %d   |   %s   |   Existing notes are kept",
          targetSeq.current + 1, padName).c());
    label(22, 209, r.w - 44, "Chord timing, duration, velocity and probability are retained.");
    if (target.rhythm[0].enabled) label(22, 237, r.w - 44, "Destination Melody rhythm will also apply.");
    Melody source = lane;
    const bool valid = ApplyMelodyRhythm(source, 1, end);
    MelodyEvent notes[kMelodyEvents];
    const int count = valid ? ExtractBass(source, notes, kMelodyEvents, bassLowest, bassOctaves, end) : -1;
    label(22, 255, r.w - 44, count >= 0 ? Str::fmt("%d bass notes", count).c() : "Rhythm exceeds the note limit.");
    if (button("bass.copy", 22, 280, 125, "Copy to buffer", false, count > 0)) {
      memcpy(melodyClipboard, notes, sizeof(MelodyEvent) * count);
      melodyClipboardCount = count; melodyClipboardView = 1;
      p->setStatus("Bass copied to pattern buffer");
    }
    const bool canSend = count > 0 && !targetPat.trackLocked(pad) && !targetPat.locked &&
                         target.count + count <= kMelodyEvents;
    if (button("bass.send", r.w - 164, 280, 142, "Send to engine", true, canSend)) {
      auto& dest = targetPat.melody;
      if (!bound) {
        dest.source = pad;
        dest.root = Clamp(p->engs[bassTarget].pads[pad].p.note, 0, 127);
        dest.key = SpreadPitchClass(dest.root);
      }
      for (int i = 0; i < count; ++i) { notes[i].id = 0; dest.add(notes[i]); }
      targetSeq.editorView = 1;
      p->selectEngine(bassTarget);
      p->publishMelodies();
      genOpen = false; melodyUtility = 0; firstFrame = true;
      p->setStatus("Bass sent to the destination pattern");
    }
    return;
  }

  const int kind = seq.editorView == 2 ? 1 : 0;
  auto& rhythm = lane.rhythm[kind];
  if (!rhythm.initialized) {
    rhythm = {};
    rhythm.initialized = 1;
    for (int i = 0; i < kRhythmSteps; ++i) rhythm.steps[i] = {(u8)(i < 16), 75, 0};
  }
  const MelodyRhythm before = rhythm;
  if (button("rh.power", 20, 43, 95, rhythm.enabled ? "Rhythm On" : "Rhythm Off", rhythm.enabled)) {
    if (!rhythm.enabled) {
      Melody preview = lane;
      preview.rhythm[kind].enabled = 1;
      if (ApplyMelodyRhythm(preview, kind, end)) rhythm.enabled = 1;
      else p->setStatus("Rhythm exceeds the note limit");
    } else rhythm.enabled = 0;
  }
  label(130, 43, 55, "Rate");
  const char* rateNames[RES_COUNT];
  int rates[RES_COUNT], rate = -1;
  for (int i = 0; i < RES_COUNT; ++i) {
    const int res = kResMenu[i];
    rateNames[i] = kResNames[res];
    rates[i] = (int)lround(StepBeats(res) * kMelodyPPQ);
    if (rates[i] == rhythm.rate) rate = i;
  }
  int pick = menu("rh.rate", 181, 43, 80, rate < 0 ? "Custom" : rateNames[rate], rateNames, RES_COUNT);
  if (pick >= 0) rhythm.rate = rates[pick];
  label(277, 43, 52, "Steps");
  double n = Clamp(rhythm.count, 1, kRhythmSteps);
  if (numBox(HashId("rh.count"), box(330, 43, 58), &n, 1, 1, kRhythmSteps, "%.0f"))
    rhythm.count = Clamp((int)lround(n), 1, kRhythmSteps);
  static const char* const modes[] = {"Sequential", "Retrigger"};
  pick = menu("rh.mode", 410, 43, 125, modes[Clamp(rhythm.mode, 0, 1)], modes, 2);
  if (pick >= 0) rhythm.mode = pick;
  if (button("rh.play", 557, 43, 90, AtomicLoad(&p->internalPlay) ? "Stop" : "Play", AtomicLoad(&p->internalPlay), !p->hostRunning))
    AtomicStore(&p->internalPlay, !AtomicLoad(&p->internalPlay));
  section(76, "STEPS  /  LENGTH  /  TIE");
  const int pages = (Clamp(rhythm.count, 1, kRhythmSteps) + 15) / 16;
  rhythmPage = Clamp(rhythmPage, 0, pages - 1);
  if (button("rh.prev", 20, 104, 35, "<", false, rhythmPage > 0)) --rhythmPage;
  label(62, 104, 92, Str::fmt("%d / %d", rhythmPage + 1, pages).c());
  if (button("rh.next", 155, 104, 35, ">", false, rhythmPage + 1 < pages)) ++rhythmPage;
  for (int j = 0; j < 16; ++j) {
    const int i = rhythmPage * 16 + j;
    if (i >= rhythm.count) break;
    const int w = (r.w - 44) / 8;
    const int x = 20 + (j % 8) * w, y = 138 + (j / 8) * 79;
    auto& step = rhythm.steps[i];
    if (btn(HashId("rh.enable", i), box(x, y, w - 5, 21), Str::fmt("%d", i + 1).c(), step.enabled))
      step.enabled = !step.enabled;
    float length = Clamp((int)step.length, 1, 100);
    auto fmt = [](float v, char* out) { snprintf(out, 32, "%.0f%%", v); };
    if (ui.hslider(HashId("rh.slider", i), box(x, y + 24, w - 5, 21), &length, 1, 100, 75, fmt))
      step.length = (u8)Clamp((int)lroundf(length), 1, 100);
    if (btn(HashId("rh.tie", i), box(x, y + 47, w - 5, 20), "Tie", step.tie != 0)) step.tie = !step.tie;
  }
  section(301, "COPY RHYTHM");
  label(20, 331, 110, "From engine");
  rhythmSource = Clamp(rhythmSource, 0, Plugin::kEngines - 1);
  pick = menu("rh.source", 132, 331, 140, engines[rhythmSource], engines, Plugin::kEngines);
  if (pick >= 0) rhythmSource = pick;
  if (button("rh.copy", 284, 331, 105, "Copy")) {
    const auto& ss = p->seqs[rhythmSource];
    const auto& sp = ss.pats[Clamp(ss.current, 0, Sequencer::kPatterns - 1)];
    MelodyRhythm copied = rhythm;
    for (auto& s : copied.steps) s = {0, 75, 0};
    copied.rate = ss.editorView ? 240 : Max(1, (int)lround(StepBeats(sp.res) * kMelodyPPQ));
    copied.count = Clamp((int)ceil(sp.length * StepBeats(sp.res) * kMelodyPPQ / copied.rate), 1, kRhythmSteps);
    if (ss.editorView) {
      for (int i = 0; i < sp.melody.count; ++i) {
        const auto& e = sp.melody.events[i];
        if (bool(e.tones) != (ss.editorView == 2)) continue;
        int step = (e.start + copied.rate / 2) / copied.rate;
        if (step < copied.count) copied.steps[step].enabled = 1;
      }
    } else {
      for (int j = 0; j < copied.count && j < Pattern::kMaxSteps; ++j)
        for (int row = 0; row < Pattern::kRows; ++row)
          if (!sp.muted(row) && (!sp.anySolo() || sp.soloed(row)) && sp.vel[row][j]) copied.steps[j].enabled = 1;
    }
    rhythm = copied; rhythmPage = 0;
  }
  if (button("rh.clear", 401, 331, 85, "Clear")) {
    for (auto& s : rhythm.steps) s = {0, 75, 0};
  }
  label(20, 358, r.w - 40, "Sequential advances pitches on each hit. Retrigger repeats the current notes.");
  if (button("rh.render", r.w - 147, 397, 125, "Render", true, rhythm.enabled != 0)) {
    Melody rendered = lane;
    if (ApplyMelodyRhythm(rendered, kind, end)) {
      lane = rendered; melodySelectionCount = 0; p->publishMelodies();
      p->setStatus("Rhythm rendered to pattern"); genOpen = false; melodyUtility = 0;
      return;
    } else p->setStatus("Rhythm exceeds the note limit");
  }
  if (rhythm.enabled && memcmp(&before, &rhythm, sizeof rhythm)) {
    Melody preview = lane;
    if (!ApplyMelodyRhythm(preview, kind, end)) {
      rhythm = before;
      p->setStatus("Rhythm exceeds the note limit");
    }
  }
}
