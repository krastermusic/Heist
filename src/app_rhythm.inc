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
    if (button("bass.sustained", 535, 75, 145, "Sustained", bassSustained)) bassSustained = !bassSustained;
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
    if (bassSustained) label(22, 237, r.w - 44, "One sustained note per chord. Destination rhythm is bypassed for these notes.");
    else if (target.rhythm[0].enabled) label(22, 237, r.w - 44, "Destination Melody rhythm will also apply.");
    Melody source = lane;
    const bool valid = bassSustained || ApplyMelodyRhythm(source, 1, end);
    MelodyEvent notes[kMelodyEvents];
    const int count = valid ? ExtractBass(source, notes, kMelodyEvents, bassLowest, bassOctaves, end) : -1;
    if (bassSustained) for (int i = 0; i < count; ++i) {
      notes[i].gate = 100;
      notes[i].rhythmBypass = true;
    }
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

  genOpen = false; melodyUtility = 0;
}
