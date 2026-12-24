// Links refer to fixed engine/pattern slots. The destination owns its sounds.
void App::openPatternLink(int pattern) {
  linkSourceEngine = p->cur;
  linkSourcePattern = Clamp(pattern, 0, Sequencer::kPatterns - 1);
  linkDestEngine = (p->cur + 1) % Plugin::kEngines;
  linkDestPattern = 0;
  panel = PANEL_LINK;
  firstFrame = true;
}

void App::patternLinkAction(int action, int pattern) {
  const int e = p->cur;
  Pattern& q = p->seqs[e].pats[Clamp(pattern, 0, Sequencer::kPatterns - 1)];
  if (!AtomicLoad(&q.link)) return;
  int id = p->resolvePattern(e, pattern);
  if (action == 62) {
    if (id == e * Sequencer::kPatterns + pattern) { p->setStatus("Invalid pattern link"); return; }
    p->selectEngine(id / Sequencer::kPatterns);
    p->S().current = id % Sequencer::kPatterns;
  } else {
    if (q.locked) { p->setStatus("The pattern is locked"); return; }
    Plugin::AudioPause pause(p);
    if (action == 60) {
      if (id == e * Sequencer::kPatterns + pattern) { p->setStatus("Invalid pattern link"); return; }
      q = p->seqs[id / Sequencer::kPatterns].pats[id % Sequencer::kPatterns];
      AtomicStore(&q.link, 0);
      q.locked = false;
      p->publishMelodies();
      p->setStatus("Linked pattern rendered to editable notes");
    } else {
      q.clear();
      p->setStatus("Pattern unlinked");
    }
  }
  clearSel(); firstFrame = true;
}

void App::drawLinkedPattern() {
  const int pat = Clamp(p->S().current, 0, Sequencer::kPatterns - 1);
  const int id = p->resolvePattern(p->cur, pat);
  Rect r(320, 175, Max(250, RR - 330), 150);
  cv.fill(r, Col.panel2); cv.frame(r, Col.frame);
  cv.textBox(FONT_BOLD, Rect(r.x + 14, r.y + 10, r.w - 28, 22), "LINKED PATTERN", Col.panelInk);
  const bool valid = id != p->cur * Sequencer::kPatterns + pat;
  cv.textBox(FONT_NORMAL, Rect(r.x + 14, r.y + 38, r.w - 28, 22),
             valid ? Str::fmt("Engine %d  /  Pattern %d", id / Sequencer::kPatterns + 1, id % Sequencer::kPatterns + 1).c() : "Invalid link",
             Col.panelInk);
  cv.textBox(FONT_SMALL, Rect(r.x + 14, r.y + 62, r.w - 28, 20), "Plays the source notes with this engine's sounds.", Col.panelInk);
  if (btn(HashId("link.source"), Rect(r.x + 14, r.y + 100, 105, 24), "Go to Source", false, valid)) patternLinkAction(62, pat);
  else if (btn(HashId("link.render"), Rect(r.x + 125, r.y + 100, 145, 24), "Render Pattern", false, valid && !p->S().pats[pat].locked)) patternLinkAction(60, pat);
  else if (btn(HashId("link.remove"), Rect(r.x + 276, r.y + 100, 78, 24), "Unlink", false, !p->S().pats[pat].locked)) patternLinkAction(61, pat);
}

void App::drawPatternLink() {
  const int w = Min(460, W - 16), h = Min(230, H - 16);
  Rect r((W - w) / 2, (H - h) / 2, w, h);
  auto box = [&](int x, int y, int a, int b) { return Rect(r.x + x, r.y + y, a, b); };
  auto label = [&](int y, const char* t) { cv.textBox(FONT_NORMAL, box(16, y, 128, 22), t, Col.boxInk); };
  PanelBox(cv, r, "Link Pattern to Engine");
  cv.textBox(FONT_NORMAL, box(16, 36, w - 32, 22),
             Str::fmt("Source   Engine %d / Pattern %d", linkSourceEngine + 1, linkSourcePattern + 1).c(), Col.boxInk);
  static const char* engines[Plugin::kEngines];
  static char engineNames[Plugin::kEngines][20];
  for (int i = 0; i < Plugin::kEngines; ++i) { snprintf(engineNames[i], 20, "Engine %d", i + 1); engines[i] = engineNames[i]; }
  label(68, "Destination engine");
  int pick = dropdown(HashId("link.engine"), box(150, 68, 140, 22), engines[linkDestEngine], engines, Plugin::kEngines);
  if (pick >= 0) { linkDestEngine = pick; linkDestPattern = 0; }
  const char* names[Sequencer::kPatterns];
  char labels[Sequencer::kPatterns][24];
  int ids[Sequencer::kPatterns], count = 0, selected = -1;
  if (linkDestEngine != linkSourceEngine)
    for (int i = 0; i < Sequencer::kPatterns; ++i) {
      const auto& pat = p->seqs[linkDestEngine].pats[i];
      if (pat.locked || !pat.empty()) continue;
      ids[count] = i;
      snprintf(labels[count], 24, "Pattern %d", i + 1);
      names[count] = labels[count];
      if (i == linkDestPattern) selected = count;
      ++count;
    }
  label(100, "Empty slot");
  if (count) {
    if (selected < 0) selected = 0;
    pick = dropdown(HashId("link.pattern"), box(150, 100, 140, 22), names[selected], names, count);
    if (pick >= 0) selected = pick;
    linkDestPattern = ids[selected];
  } else cv.textBox(FONT_SMALL, box(150, 100, w - 166, 22),
                    linkDestEngine == linkSourceEngine ? "Choose another engine" : "No empty slots", Col.boxInk);
  cv.textBox(FONT_SMALL, box(16, 132, w - 32, 22), "Edits to the source follow live in the destination.", Col.boxInk);
  bool cancel = btn(HashId("link.cancel"), box(w - 168, h - 36, 70, 24), "Cancel");
  bool apply = btn(HashId("link.apply"), box(w - 90, h - 36, 74, 24), "Link", false, count > 0);
  for (int i = 0; i < in.nkeys; ++i) if (in.keys[i] == KEY_ESC && !ui.menu.open) cancel = true;
  if (apply && count) {
    auto& dest = p->seqs[linkDestEngine].pats[linkDestPattern];
    Plugin::AudioPause pause(p);
    if (!dest.locked && dest.empty()) {
      dest.clear();
      AtomicStore(&dest.link, 1 + linkSourceEngine * Sequencer::kPatterns + linkSourcePattern);
      p->setStatus(Str::fmt("Linked to Engine %d / Pattern %d", linkDestEngine + 1, linkDestPattern + 1).c());
    }
  }
  if (cancel || apply) { panel = PANEL_NONE; firstFrame = true; }
}
