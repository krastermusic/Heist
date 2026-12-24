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
  char patternNames[Sequencer::kPatterns][24];
  const char* patterns[Sequencer::kPatterns];
  for (int i = 0; i < Sequencer::kPatterns; ++i) {
    snprintf(patternNames[i], sizeof patternNames[i], "Pattern %d", i + 1);
    patterns[i] = patternNames[i];
  }
  auto send = [&](int engine, int pattern, int preferredPad, int view, const MelodyEvent* notes, int count, bool editableChords = false) {
    auto& targetSeq = p->seqs[engine];
    auto& targetPat = targetSeq.pats[pattern];
    auto& dest = targetPat.melody;
    const bool bound = dest.count || dest.nextId || dest.root || dest.source || dest.seed;
    const int pad = Clamp(bound ? dest.source : preferredPad, 0, Pattern::kRows - 1);
    const double step = StepBeats(targetPat.res) * kMelodyPPQ;
    int last = 0;
    for (int i = 0; i < count; ++i) last = Max(last, notes[i].start + notes[i].length);
    const int steps = (int)ceil(last / step);
    if (count < 1 || AtomicLoad(&targetPat.link) || targetPat.trackLocked(pad) || dest.count + count > kMelodyEvents ||
        steps > Pattern::kMaxSteps || (engine == p->cur && pattern == seq.current)) return false;
    if (!bound) {
      dest.source = pad;
      dest.root = Clamp(p->engs[engine].pads[pad].p.note, 0, 127);
      dest.key = SpreadPitchClass(dest.root);
    }
    const bool hadDestinationNotes = dest.count != 0;
    if (editableChords && !hadDestinationNotes) {
      // Pattern-level chord settings must travel with the chord definitions.
      dest.rhythm[1] = lane.rhythm[1];
      dest.key = lane.key; dest.scale = lane.scale;
      dest.chordKeys = lane.chordKeys;
      dest.chordDegree = lane.chordDegree; dest.chordRoot = lane.chordRoot;
      dest.chordKeyVoicing = lane.chordKeyVoicing;
      dest.renderedPlayback = 1;
    }
    for (int i = 0; i < count; ++i) {
      auto note = notes[i]; note.id = 0;
      if (editableChords && hadDestinationNotes && !note.chordRhythm.steps) {
        // Keep the destination's pattern rhythm intact when appending.
        note.chordRhythm = lane.rhythm[1];
        if (!note.chordRhythm.steps) { note.chordRhythm = {}; note.chordRhythm.steps = 1; }
      }
      dest.add(note);
    }
    if (steps > targetPat.length) targetPat.setSteps(steps);
    targetSeq.current = pattern; targetSeq.editorView = view;
    // An explicit transfer selects the destination editor even on its first visit.
    engineVisited[engine] = true;
    engineMelodicBrowse[engine] = true;
    p->selectEngine(engine);
    browseEngine = engine; settings.melodicBrowse = true;
    p->publishMelodies();
    genOpen = false; melodyUtility = 0; firstFrame = true;
    return true;
  };
  cv.fill(r, Col.panel); cv.frame(r, Col.frame);
  cv.textBox(FONT_TITLE, box(14, 5, r.w - 60, 25), melodyUtility == 2 ? "EXTRACT BASS" : "COPY PHRASE", Col.panelInk);
  if (button(melodyUtility == 2 ? "bass.close" : "rh.close", r.w - 39, 7, 27, "x")) {
    if (melodyUtility == 2 && bassFromIdeas) { bassFromIdeas = false; melodyUtility = 0; }
    else { genOpen = false; melodyUtility = 0; }
    return;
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
    if (button("bass.sustained", 535, 75, 145, "Sustained", bassSustained)) bassSustained = !bassSustained;
    section(115, "DESTINATION");
    label(22, 148, 120, "Send to engine");
    bassTarget = Clamp(bassTarget, 0, Plugin::kEngines - 1);
    pick = menu("bass.target", 150, 148, 140, engines[bassTarget], engines, Plugin::kEngines);
    if (pick >= 0) {
      bassTarget = pick;
      bassPad = bassTarget == p->cur ? p->selPad : p->enginePadView[bassTarget].pad;
      bassPattern = p->seqs[bassTarget].current;
    }
    auto& targetSeq = p->seqs[bassTarget];
    bassPattern = Clamp(bassPattern, 0, Sequencer::kPatterns - 1);
    label(22, 303, 95, "Destination");
    pick = menu("bass.pattern", 120, 303, 140, patterns[bassPattern], patterns, Sequencer::kPatterns);
    if (pick >= 0) bassPattern = pick;
    auto& targetPat = targetSeq.pats[bassPattern];
    const auto& target = targetPat.melody;
    const bool bound = target.count || target.nextId || target.root || target.source || target.seed;
    label(22, 180, 120, bound ? "Pattern source" : "Source pad (1–64)");
    double padNumber = Clamp(bassPad, 0, Pattern::kRows - 1) + 1;
    if (!bound && numBox(HashId("bass.pad"), box(150, 180, 70), &padNumber, 1, 1, Pattern::kRows, "%.0f"))
      bassPad = Clamp((int)lround(padNumber) - 1, 0, Pattern::kRows - 1);
    const int pad = Clamp(bound ? target.source : bassPad, 0, Pattern::kRows - 1);
    char padName[12]; PadLabel(pad, padName);
    label(240, 180, r.w - 262, Str::fmt("Pattern %d   |   %s   |   Existing notes are kept",
          bassPattern + 1, padName).c());
    label(22, 209, r.w - 44, "Chord timing, duration, velocity and probability are retained.");
    if (bassSustained) label(22, 237, r.w - 44, "One sustained note per chord. Enable Melody Rhythm to reshape it.");
    else label(22, 237, r.w - 44, "Chord rhythm is rendered into the bass notes.");
    MelodyEvent notes[kMelodyEvents];
    const Melody& bassSource = bassFromIdeas ? bassIdeaSource : lane;
    const int sourceEnd = bassFromIdeas ? bassIdeaEnd : end;
    const int count = ExtractRhythmicBass(bassSource, notes, kMelodyEvents, bassLowest, bassOctaves, sourceEnd, bassSustained);
    label(22, 255, r.w - 44, count >= 0 ? Str::fmt("%d bass notes", count).c() : "Rhythm exceeds the note limit.");
    if (button("bass.copy", 22, 280, 125, "Copy to buffer", false, count > 0)) {
      memcpy(melodyClipboard, notes, sizeof(MelodyEvent) * count);
      melodyClipboardCount = count; melodyClipboardView = 1;
      p->setStatus("Bass copied to pattern buffer");
    }
    const bool canSend = count > 0 && !(bassTarget == p->cur && bassPattern == seq.current);
    if (button("bass.send", r.w - 164, 280, 142, "Send to engine", true, canSend)) {
      if (send(bassTarget, bassPattern, pad, 1, notes, count)) p->setStatus("Bass copied to the destination pattern");
      else p->setStatus("Destination is locked, full, or too short");
    }
    return;
  }
  if (melodyUtility == 3) {
    section(43, "SOURCE PHRASE");
    label(22, 75, r.w - 44, phraseFrom == 2 ? "Current chord pattern" : "Current melody pattern");
    static const char* const formats[] = {"Melody notes", "Chords"};
    label(22, 105, 120, "Copy as");
    int pick = menu("phrase.format", 150, 105, 170, formats[phraseTo - 1], formats, 2);
    if (pick >= 0) phraseTo = pick + 1;
    section(140, "DESTINATION");
    label(22, 172, 120, "Engine");
    phraseTarget = Clamp(phraseTarget, 0, Plugin::kEngines - 1);
    pick = menu("phrase.engine", 150, 172, 140, engines[phraseTarget], engines, Plugin::kEngines);
    if (pick >= 0) { phraseTarget = pick; phrasePattern = p->seqs[pick].current; }
    label(22, 202, 120, "Pattern");
    phrasePattern = Clamp(phrasePattern, 0, Sequencer::kPatterns - 1);
    pick = menu("phrase.pattern", 150, 202, 140, patterns[phrasePattern], patterns, Sequencer::kPatterns);
    if (pick >= 0) phrasePattern = pick;
    const auto& dest = p->seqs[phraseTarget].pats[phrasePattern].melody;
    const bool bound = dest.count || dest.nextId || dest.root || dest.source || dest.seed;
    const int pad = bound ? dest.source : p->enginePadView[phraseTarget].pad;
    char padName[12]; PadLabel(Clamp(pad, 0, Pattern::kRows - 1), padName);
    label(22, 232, r.w - 44, Str::fmt("%s  •  Existing destination notes are kept", padName).c());
    MelodyEvent notes[kMelodyEvents];
    const bool editableChords = phraseFrom == 2 && phraseTo == 2;
    const int count = editableChords ? CopyEditableChordPhrase(lane, notes, kMelodyEvents, end)
                                     : CopyMelodyPhrase(lane, phraseFrom, phraseTo, notes, kMelodyEvents, end);
    label(22, 260, r.w - 44, count >= 0 ? Str::fmt("%d %s to copy", count, editableChords ? "editable chords" : "events").c() : "Phrase exceeds the note limit.");
    if (phraseFrom == 1 && phraseTo == 2)
      label(22, 282, r.w - 200, "Simultaneous notes become chords.");
    const bool canSend = count > 0 && !(phraseTarget == p->cur && phrasePattern == seq.current);
    if (button("phrase.send", r.w - 164, 310, 142, "Copy to engine", true, canSend)) {
      if (send(phraseTarget, phrasePattern, pad, phraseTo, notes, count, editableChords)) p->setStatus("Phrase copied to the destination pattern");
      else p->setStatus("Destination is locked, full, or too short");
    }
    return;
  }

  genOpen = false; melodyUtility = 0;
}
