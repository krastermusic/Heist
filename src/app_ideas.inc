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
    for (int i = 0; i < lane.count; ++i)
      if (lane.events[i].tones && !lane.events[i].locked && melodySelectedId(lane.events[i].id))
        VoiceMelodyChord(lane, lane.events[i], v);
    lane.chordKeyVoicing = v;
    p->publishMelodies();
  }
}

void App::stopChordIdeaAudition() {
  if (chordIdeaAuditionEngine >= 0 && chordIdeaAuditionEngine < Plugin::kEngines)
    p->engs[chordIdeaAuditionEngine].post(MSG_CHORD_PREVIEW, 0, -1);
  chordIdeaAudition = false;
  chordIdeaPreviewValid = false;
  chordIdeaAuditionEngine = chordIdeaAuditionIndex = -1;
}

void App::drawMelodicGenerate() {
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
  cv.textBox(FONT_TITLE, box(14, 5, r.w - 60, 25), seq.editorView == 1 ? "MELODY IDEAS" : "CHORD IDEAS", Col.panelInk);
  if (button("gen.close", r.w - 39, 7, 27, "x")) { genOpen = false; stopChordIdeaAudition(); return; }
  cv.fill(box(12, 34, r.w - 24, 1), Col.frame);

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
    ReadChordIdeas(ci, lane, end);
    // Silence after the last chord is outside the editable sequence.
    while (ci.count && ci.blocks[ci.count - 1].rest) --ci.count;
    if (!ci.count) {
      ChordIdeaBlock b;
      b.length = Min(ci.rate, Max(1, end)); b.rest = false;
      b.pitch = Clamp(60 + lane.key, 0, 127);
      b.quality = lane.chordKeyVoicing.quality;
      if (lane.chordKeyVoicing.scaleDegrees && lane.scale) SetChordIdeaDegree(b, lane, 0, 5);
      ci.blocks[ci.count++] = b;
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
      b.voices = v.voices; b.bass = v.bass; b.lead = v.lead;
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
  if (button("idea.free", 20, 55, 96, "Free Chord", !lane.chordKeyVoicing.scaleDegrees, editable)) {
    lane.chordKeyVoicing.scaleDegrees = false; lane.chordKeyVoicing.quality = 0; melodyVoicing = lane.chordKeyVoicing;
    for (int i = 0; i < ci.count; ++i) { ci.blocks[i].degree = -1; ci.blocks[i].quality = 0; }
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
  if (lane.chordKeyVoicing.scaleDegrees) {
    label(240, 55, 32, "Key");
    int key = menu("idea.key", 272, 55, 48, kNoteNames[Clamp(lane.key, 0, 11)], kNoteNames, 12);
    if (key >= 0) lane.key = key;
    const char* names[kSpreadScaleCount];
    for (int i = 0; i < kSpreadScaleCount; ++i) names[i] = kSpreadScales[i].name;
    int scale = Clamp(lane.scale, 1, kSpreadScaleCount - 1);
    int pick = menu("idea.scalePick", 326, 55, 160, names[scale], names + 1, kSpreadScaleCount - 1);
    if (pick >= 0) lane.scale = pick + 1;
    else if (!lane.scale) lane.scale = 1;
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
  label(500, 55, 45, "Roll rate");
  char rateName[32]; durationName(ci.rate, rateName, sizeof rateName);
  int rate = menu("idea.rate", 548, 55, 110, rateName, shortRates, 9);
  if (rate >= 0) ci.rate = rateTicks[rate];

  const Rect strip = box(20, 82, r.w - 40, 62);
  cv.fill(strip, MixColor(Col.panel, Col.frame, .12f)); cv.frame(strip, Col.frame);
  int widths[kChordIdeaBlocks], offsets[kChordIdeaBlocks + 1]; offsets[0] = 0;
  for (int i = 0; i < ci.count; ++i) {
    widths[i] = Clamp((int)lround(100.0 * ci.blocks[i].length / kMelodyPPQ), 84, 220);
    offsets[i + 1] = offsets[i] + widths[i];
  }
  if (offsets[ci.count] < strip.w) {
    const int baseWidth = offsets[ci.count];
    for (int i = 0; i < ci.count; ++i) {
      int extra = (int)((long long)(strip.w - baseWidth) * (i + 1) / ci.count) -
                  (int)((long long)(strip.w - baseWidth) * i / ci.count);
      widths[i] += extra; offsets[i + 1] = offsets[i] + widths[i];
    }
  }
  const int maxScroll = Max(0, offsets[ci.count] - strip.w);
  chordIdeaScroll = Clamp(chordIdeaScroll, 0.f, (float)maxScroll);
  if (chordIdeaEnsureVisible) {
    if (offsets[chordIdeaSelected] < chordIdeaScroll) chordIdeaScroll = (float)offsets[chordIdeaSelected];
    if (offsets[chordIdeaSelected + 1] > chordIdeaScroll + strip.w)
      chordIdeaScroll = (float)Max(0, offsets[chordIdeaSelected + 1] - strip.w);
    chordIdeaEnsureVisible = false;
  }
  if (strip.contains(in.mx, in.my) && in.wheel) chordIdeaScroll = Clamp(chordIdeaScroll - in.wheel * 50, 0.f, (float)maxScroll);
  int insertion = ci.count;
  if (chordIdeaDrag >= 0) {
    const int local = in.mx - strip.x + (int)chordIdeaScroll;
    insertion = 0;
    while (insertion < ci.count && local >= offsets[insertion] + widths[insertion] / 2) ++insertion;
    if (in.down[0] && maxScroll && in.mx < strip.x + 18) chordIdeaScroll = Max(0.f, chordIdeaScroll - 3);
    if (in.down[0] && maxScroll && in.mx > strip.r() - 18) chordIdeaScroll = Min((float)maxScroll, chordIdeaScroll + 3);
  }
  cv.pushClip(strip);
  for (int i = 0; i < ci.count; ++i) {
    const auto& b = ci.blocks[i];
    Rect q(strip.x + offsets[i] - (int)chordIdeaScroll, strip.y + 1, widths[i] - 2, strip.h - 2);
    cv.fill(q, i == chordIdeaSelected ? Col.accent : b.rest ? Col.raised : MixColor(Col.raised, Col.accent, .28f));
    cv.frame(q, Col.frame);
    if (b.rest) {
      cv.pushClip(q.inset(2));
      const u32 hatch = i == chordIdeaSelected ? MixColor(Col.accent, Col.accentText, .27f) : MixColor(Col.raised, Col.frame, .35f);
      for (int hx = q.x - q.h; hx < q.r(); hx += 9) cv.line(hx, q.b(), hx + q.h, q.y, 1.f, hatch);
      cv.popClip();
    }
    const u32 ink = i == chordIdeaSelected ? Col.accentText : Col.panelInk;
    char heading[40], length[32]; durationName(b.length, length, sizeof length);
    if (b.rest) snprintf(heading, sizeof heading, "Rest");
    else if (lane.chordKeyVoicing.scaleDegrees && lane.scale) {
      static const char* const roman[] = {"I","II","III","IV","V","VI","VII","VIII","IX","X","XI","XII"};
      snprintf(heading, sizeof heading, "%s  %s", roman[Clamp(b.degree, 0, 11)], kNoteNames[SpreadPitchClass(b.pitch)]);
    } else snprintf(heading, sizeof heading, "%s %s", kNoteNames[SpreadPitchClass(b.pitch)],
                    kMelodyChords[Clamp(b.quality, 0, kMelodyChordCount - 1)].name);
    cv.pushClip(q.inset(2));
    cv.textBox(FONT_SMALL, Rect(q.x + 4, q.y + 1, 18, 14), "||", ink);
    cv.textBox(FONT_CAP, Rect(q.x + 18, q.y + 3, q.w - 22, 24), heading, ink);
    cv.fill(Rect(q.x + 1, q.y + 35, q.w - 2, 1), Col.frame);
    cv.textBox(FONT_SMALL, Rect(q.x + 3, q.y + 37, q.w - 6, 20), length, ink);
    cv.popClip();
    if (strip.contains(in.mx, in.my) && q.contains(in.mx, in.my) && in.pressed[0]) {
      chordIdeaSelected = i; chordIdeaDrag = i; chordIdeaDragX = in.mx;
      ui.active = HashId("idea.blockDrag");
    }
  }
  if (chordIdeaDrag >= 0 && abs(in.mx - chordIdeaDragX) > 5) {
    int x = strip.x + offsets[Clamp(insertion, 0, ci.count)] - (int)chordIdeaScroll;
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
  if (button("idea.restToggle", 20, 193, 72, selected.rest ? "Rest" : "Chord", selected.rest)) selected.rest = !selected.rest;
  if (button("idea.lock", 96, 193, 80, selected.locked ? "Locked" : "Lock", selected.locked)) selected.locked = !selected.locked;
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
      const char* names[kMelodyChordCount - 2];
      for (int i = 0; i < kMelodyChordCount - 2; ++i) names[i] = kMelodyChords[i].name;
      int q = menu("idea.quality", 238, 193, 95, names[Clamp(selected.quality, 0, kMelodyChordCount - 3)], names, kMelodyChordCount - 2);
      if (q >= 0) selected.quality = q;
    }
    label(340, 193, 46, "Octave");
    int octave = lane.chordKeyVoicing.scaleDegrees ? selected.octave : selected.pitch / 12;
    int oldOctave = octave;
    ui.stepper(HashId("idea.oct"), box(387, 193, 54, 21), &octave, 0, 9, [](int n, char* out) { snprintf(out, 32, "%d", n); });
    if (octave != oldOctave) {
      if (lane.chordKeyVoicing.scaleDegrees) SetChordIdeaDegree(selected, lane, selected.degree, octave);
      else selected.pitch = Clamp(selected.pitch + 12 * (octave - oldOctave), 0, 127);
    }
    if (!selected.voiced) {
      auto v = lane.chordKeyVoicing; selected.voiced = true; selected.inversion = v.inversion;
      selected.spread = v.spread; selected.voices = v.voices; selected.bass = v.bass; selected.lead = v.lead;
    }
    label(20, 222, 65, "Inversion");
    auto stepFmt = [](int n, char* out) { snprintf(out, 32, "%d", n); };
    ui.stepper(HashId("idea.inv"), box(86, 222, 54, 21), &selected.inversion, 0, 7, stepFmt);
    static const char* const spreads[] = {"Close", "Open", "Wide"};
    int sp = menu("idea.spread", 148, 222, 74, spreads[Clamp(selected.spread, 0, 2)], spreads, 3);
    if (sp >= 0) selected.spread = sp;
    static const char* const bass[] = {"Off", "Root octave", "Follow inversion"};
    int ba = menu("idea.bass", 228, 222, 115, bass[Clamp(selected.bass, 0, 2)], bass, 3);
    if (ba >= 0) selected.bass = ba;
    label(350, 222, 44, "Voices");
    ui.stepper(HashId("idea.voices"), box(395, 222, 54, 21), &selected.voices, 0, 8, stepFmt);
    if (button("idea.lead", 455, 222, 52, "Lead", selected.lead)) selected.lead = !selected.lead;
    if (button("idea.rollOne", 512, 222, 84, "Roll Chord")) RollChordIdea(selected, lane, ci);
    if (button("idea.voiceAll", 600, 222, 116, "Voicing to all")) copyEditorVoicing();
  }

  section(258, 150, "CHORD GENERATION");
  dial("idea.move", 85, 337, "Movement", ci.movement, 0, 12, FmtIdeaInteger);
  dial("idea.cvar", 225, 337, "Move variation", ci.movementVariation, 0, 12, FmtIdeaAmount);
  dial("idea.vvar", 365, 337, "Voice variation", ci.voicingVariation, 0, 100, FmtIdeaInteger);
  dial("idea.rest", 505, 337, "Rest amount %", ci.restAmount, 0, 100, FmtIdeaInteger);
  dial("idea.count", 645, 337, "Chord count", ci.chordCount, 1, 32, FmtIdeaInteger);
  char rollLength[100];
  const long long rollTicks = (long long)ci.rate * ci.chordCount;
  if (rollTicks > kMelodyMaxTicks) snprintf(rollLength, sizeof rollLength, "Roll length exceeds maximum");
  else snprintf(rollLength, sizeof rollLength, "Roll: %d chords  /  %.2f beats", ci.chordCount, rollTicks / (double)kMelodyPPQ);
  cv.textBox(FONT_BOLD, box(20, 383, r.w - 40, 20), rollLength, Col.text, 0);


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
  if (button("idea.audition", 365, 424, 100, chordIdeaAudition ? "Stop audition" : "Audition", chordIdeaAudition)) {
    if (chordIdeaAudition) stopChordIdeaAudition();
    else { chordIdeaAudition = true; chordIdeaAuditionEngine = p->cur; chordIdeaAuditionIndex = -1; chordIdeaAuditionStart = ui.now; }
  }
  if (button("idea.apply", r.w - 112, 424, 100, "Apply", true, editable && ci.count)) {
    int needed = (int)ceil(totalTicks() / (StepBeats(pat.res) * kMelodyPPQ));
    if (needed > Pattern::kMaxSteps) p->setStatus("Sequence exceeds 128 steps. Choose a longer pattern step length.");
    else {
      if (!lane.count && !lane.nextId && !lane.root && !lane.source) {
        lane.source = source; lane.root = Clamp(p->E().pads[source].p.note, 0, 127);
      }
      if (ApplyChordIdeas(lane, ci, Max(end, totalTicks()))) {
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
    mix(v.quality); mix(v.inversion); mix(v.spread); mix(v.voices); mix(v.bass); mix(v.lead);
    mix(v.customCount); for (int j = 0; j < kMelodyTones; ++j) mix(v.custom[j]);
    mix(lane.count); mix(lane.nextId); mix(ci.count); mix(sequenceEnd);
    int duration = 0;
    for (int i = 0; i < ci.count; ++i) {
      const auto& b = ci.blocks[i];
      mix(b.length); mix(b.pitch); mix(b.quality); mix(b.rest); mix(b.locked);
      mix(b.voiced); mix(b.inversion); mix(b.spread); mix(b.voices); mix(b.bass); mix(b.lead);
      duration = Min(sequenceEnd, duration + b.length);
    }
    if (!chordIdeaPreviewValid || hash != chordIdeaPreviewHash) {
      p->E().post(MSG_CHORD_PREVIEW, 0, -1);
      chordIdeaPreview = lane;
      chordIdeaPreviewValid = ApplyChordIdeas(chordIdeaPreview, ci, Max(end, sequenceEnd));
      chordIdeaPreviewHash = hash;
      chordIdeaAuditionStart = ui.now;
      chordIdeaAuditionIndex = -1;
    }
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
