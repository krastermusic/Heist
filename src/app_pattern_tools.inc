#include "pattern_tools.h"

void App::openPatternTool(int tool) {
  toolEngine = p->cur;
  toolPad = Clamp(p->selPad, 0, Pattern::kRows - 1);
  toolMode = 0;
  toolThreshold = 64;
  toolSlotA = toolSlotB = -1;
  auto& sq = p->S();
  for (int i = 0; i < Sequencer::kPatterns; ++i) {
    int k = (sq.current + i + 1) % Sequencer::kPatterns;
    if (sq.pats[k].locked || !sq.pats[k].empty()) continue;
    if (toolSlotA < 0) toolSlotA = k;
    else if (toolSlotB < 0) { toolSlotB = k; break; }
  }
  if (tool == 4) panel = PANEL_SPLIT;
  if (tool == 5) { panel = PANEL_COPY_TRACK; toolEngine = (p->cur + 1) % Plugin::kEngines; toolPad = 0; }
  if (tool == 6) {
    panel = PANEL_CIRCLE;
    circleEngine = p->cur;
    circlePattern = sq.current;
    circlePad = Clamp(p->selPad, 0, Pattern::kRows - 1);
    const auto& pat = sq.pats[circlePattern];
    memset(circleSteps, 0, sizeof circleSteps);
    circleFills = 0;
    for (int i = 0; i < pat.length; ++i) {
      circleSteps[i] = pat.vel[circlePad][i];
      circleFills += circleSteps[i] != 0;
    }
    circleDistribution = circleRotate = 0;
    circleLive = true;
    circleManual = true;
    circlePainting = false;
    circleLast = -1;
    updateCirclePreview();
  }
  firstFrame = true;
}

void App::updateCirclePreview() {
  if (panel == PANEL_CIRCLE && circleLive && circleEngine >= 0 &&
      !p->seqs[circleEngine].pats[circlePattern].trackLocked(circlePad))
    p->publishStepPreview(circleEngine, circlePattern, circlePad, circleSteps);
  else p->publishStepPreview(-1, -1, -1, nullptr);
  firstFrame = true;
}

void App::copyTrackToEngine(int engine, int pad) {
  const int from = p->cur, row = Clamp(p->selPad, 0, Pattern::kRows - 1);
  if (engine < 0 || engine >= Plugin::kEngines || engine == from || pad < 0 || pad >= Pattern::kRows) return;
  auto& src = p->seqs[from].pats[Clamp(p->seqs[from].current, 0, Sequencer::kPatterns - 1)];
  auto& dst = p->seqs[engine].pats[Clamp(p->seqs[engine].current, 0, Sequencer::kPatterns - 1)];
  if (dst.trackLocked(pad) || p->engs[engine].pads[pad].p.dlock) { p->setStatus("Destination is locked"); return; }
  bool melodic = src.melody.count && src.melody.source == row;
  if (melodic && dst.melody.count) { p->setStatus("Destination already contains melodic notes"); return; }
  Pattern* tmp = new Pattern;
  if (!tmp) { p->setStatus("Could not copy track"); return; }
  *tmp = src;
  if (row != pad) tmp->swapRows(row, pad);
  Str sound = p->savePart(Plugin::PART_PAD, from, row);
  if (!p->loadPart(Plugin::PART_PAD, engine, pad, sound.c())) { delete tmp; return; }
  dst.copyRowFrom(*tmp, pad);
  // A copied source's track lock does not lock the destination.
  if (pad < 32) dst.lockLo &= ~(1u << pad); else dst.lockHi &= ~(1u << (pad - 32));
  if (melodic) { dst.melody = src.melody; dst.melody.source = pad; p->publishMelodies(); }
  delete tmp;
  panel = PANEL_NONE;
  p->setStatus(Str::fmt("Track and pad copied to Engine %d, Pad %d", engine + 1, pad + 1).c());
}

void App::drawPatternTool() {
  const int w = Min(W - 16, panel == PANEL_CIRCLE ? 520 : 450);
  const int h = Min(H - 16, panel == PANEL_CIRCLE ? 410 : 258);
  Rect r((W - w) / 2, (H - h) / 2, w, h);
  auto box = [&](int x, int y, int a, int b) { return Rect(r.x + x, r.y + y, a, b); };
  auto label = [&](int x, int y, int a, const char* t) { cv.textBox(FONT_NORMAL, box(x, y, a, 22), t, Col.boxInk); };
  auto close = [&]() {
    if (panel == PANEL_CIRCLE) { circleEngine = -1; updateCirclePreview(); }
    panel = PANEL_NONE;
    firstFrame = true;
  };
  const char* title = panel == PANEL_SPLIT ? "Split Pattern" : panel == PANEL_COPY_TRACK ? "Copy Track to Engine" : "Euclidean Generator";
  PanelBox(cv, r, title);
  bool esc = false;
  for (int i = 0; i < in.nkeys; ++i) if (in.keys[i] == KEY_ESC) esc = true;
  if (esc && !ui.menu.open) { close(); return; }
  auto number = [&](const char* id, int x, int y, int width, int& val, int lo, int hi) {
    double v = val;
    bool changed = numBox(HashId(id), box(x, y, width, 22), &v, 1, lo, hi, "%.0f");
    val = Clamp((int)lround(v), lo, hi);
    return changed;
  };
  if (panel == PANEL_COPY_TRACK) {
    label(16, 40, 390, Str::fmt("Source   Engine %d / Pad %d", p->cur + 1, p->selPad + 1).c());
    label(16, 74, 120, "Destination engine");
    static const char* engines[Plugin::kEngines];
    static char en[Plugin::kEngines][16];
    for (int i = 0; i < Plugin::kEngines; ++i) { snprintf(en[i], 16, "Engine %d", i + 1); engines[i] = en[i]; }
    int pick = dropdown(HashId("pt.copy.engine"), box(150, 74, 130, 22), engines[toolEngine], engines, Plugin::kEngines);
    if (pick >= 0) toolEngine = pick;
    label(16, 105, 120, "Destination pad");
    // Display pads using their usual one-based number.
    double padNum = toolPad + 1;
    numBox(HashId("pt.copy.pad.display"), box(225, 105, 60, 22), &padNum, 1, 1, Pattern::kRows, "%.0f");
    if (padNum != toolPad + 1) toolPad = Clamp((int)lround(padNum) - 1, 0, Pattern::kRows - 1);
    label(16, 140, w - 32, "Copies the pad sound and the current pattern's track.");
    label(16, 160, w - 32, "The destination pad and track will be replaced.");
    if (btn(HashId("pt.copy.cancel"), box(w - 168, h - 36, 70, 24), "Cancel")) { close(); return; }
    if (btn(HashId("pt.copy.apply"), box(w - 90, h - 36, 74, 24), "Copy", false, toolEngine != p->cur))
      copyTrackToEngine(toolEngine, toolPad);
    return;
  }
  if (panel == PANEL_SPLIT) {
    auto& sq = p->S();
    const auto& src = sq.pats[sq.current];
    static const char* modes[] = {"Track", "Velocity", "Pitch"};
    label(16, 40, 100, "Split by");
    int pick = dropdown(HashId("pt.split.mode"), box(110, 40, 110, 22), modes[toolMode], modes, 3);
    if (pick >= 0) { toolMode = pick; toolThreshold = pick == 2 ? 60 : 64; }
    label(16, 70, 100, toolMode == 0 ? "Track" : "Threshold");
    if (toolMode == 0) {
      double v = toolPad + 1;
      numBox(HashId("pt.split.track"), box(110, 70, 70, 22), &v, 1, 1, Pattern::kRows, "%.0f");
      toolPad = Clamp((int)lround(v) - 1, 0, Pattern::kRows - 1);
    } else number("pt.split.threshold", 110, 70, 70, toolThreshold, 1, 127);
    int counts[2] = {};
    auto side = [&](int row, int velocity, int pitch) {
      return toolMode == 0 ? int(row != toolPad) : toolMode == 1 ? int(velocity >= toolThreshold) : int(pitch >= toolThreshold);
    };
    for (int row = 0; row < Pattern::kRows; ++row)
      for (int s = 0; s < src.tlen(row); ++s) if (src.vel[row][s])
        ++counts[side(row, src.vel[row][s], 60 + 12 * src.get(LANE_OCTAVE, row, s) + src.get(LANE_COARSE, row, s))];
    for (int i = 0; i < src.melody.count; ++i) {
      const auto& e = src.melody.events[i];
      ++counts[side(src.melody.source, e.velocity, e.pitch)];
    }
    label(16, 100, w - 32, Str::fmt("Preview   A: %d events     B: %d events", counts[0], counts[1]).c());
    const char* slots[Sequencer::kPatterns];
    char names[Sequencer::kPatterns][24];
    int ids[Sequencer::kPatterns], n = 0, ai = -1, bi = -1;
    for (int i = 0; i < Sequencer::kPatterns; ++i) if (i != sq.current && !sq.pats[i].locked && sq.pats[i].empty()) {
      ids[n] = i; snprintf(names[n], 24, "Pattern %d", i + 1); slots[n] = names[n];
      if (i == toolSlotA) ai = n;
      if (i == toolSlotB) bi = n;
      ++n;
    }
    label(16, 132, 90, "Destination A");
    if (n) {
      if (ai < 0) ai = 0;
      pick = dropdown(HashId("pt.split.a"), box(110, 132, 115, 22), slots[ai], slots, n);
      if (pick >= 0) ai = pick;
      toolSlotA = ids[ai];
    } else label(110, 132, 150, "No empty slots");
    label(16, 160, 90, "Destination B");
    if (n) {
      if (bi < 0) bi = n > 1 ? 1 : 0;
      pick = dropdown(HashId("pt.split.b"), box(110, 160, 115, 22), slots[bi], slots, n);
      if (pick >= 0) bi = pick;
      toolSlotB = ids[bi];
    }
    if (btn(HashId("pt.split.copy"), box(240, 132, 178, 24), "Copy track to engine...")) { openPatternTool(5); return; }
    if (btn(HashId("pt.split.cancel"), box(w - 168, h - 36, 70, 24), "Cancel")) { close(); return; }
    if (btn(HashId("pt.split.apply"), box(w - 90, h - 36, 74, 24), "Split", false, n >= 2 && toolSlotA != toolSlotB && !src.locked)) {
      for (int part = 0; part < 2; ++part) {
        auto& dst = sq.pats[part ? toolSlotB : toolSlotA];
        dst = src; dst.locked = false;
        for (int row = 0; row < Pattern::kRows; ++row) {
          for (int s = 0; s < Pattern::kMaxSteps; ++s) if (dst.vel[row][s] &&
            side(row, dst.vel[row][s], 60 + 12 * dst.get(LANE_OCTAVE, row, s) + dst.get(LANE_COARSE, row, s)) != part)
            dst.vel[row][s] = 0;
        }
        for (int i = dst.melody.count - 1; i >= 0; --i) {
          const auto& e = dst.melody.events[i];
          if (side(dst.melody.source, e.velocity, e.pitch) != part) dst.melody.erase(i);
        }
      }
      p->publishMelodies();
      p->setStatus(Str::fmt("Split into Patterns %d and %d", toolSlotA + 1, toolSlotB + 1).c());
      close();
    }
    return;
  }
  if (circleEngine != p->cur || circlePattern != p->S().current) { close(); return; }
  const auto& pat = p->S().pats[circlePattern];
  const int steps = Clamp(pat.length, 1, Pattern::kMaxSteps);
  circleFills = Clamp(circleFills, 0, steps);
  static const char* dist[] = {"Euclidean", "Clustered", "Alternating", "Random"};
  label(16, 38, 55, "Fills");
  bool regen = number("pt.circle.fills", 70, 38, 55, circleFills, 0, steps);
  label(140, 38, 85, "Distribution");
  int pick = dropdown(HashId("pt.circle.dist"), box(225, 38, 115, 22), dist[circleDistribution], dist, 4);
  if (pick >= 0) { circleDistribution = pick; regen = true; }
  label(16, 68, 55, "Rotate");
  int oldRotate = circleRotate;
  bool rotated = number("pt.circle.rotate", 70, 68, 55, circleRotate, 0, steps - 1);
  if (rotated && !regen) {
    u8 shifted[Pattern::kMaxSteps] = {};
    for (int i = 0; i < steps; ++i) shifted[(i + circleRotate - oldRotate + steps) % steps] = circleSteps[i];
    memcpy(circleSteps, shifted, steps);
    updateCirclePreview();
  } else regen |= rotated;
  if (btn(HashId("pt.circle.reroll"), box(140, 68, 95, 22), "Regenerate")) { ++circleSeed; regen = true; }
  bool live = circleLive;
  if (checkRow(HashId("pt.circle.live"), r.x + 250, r.y + 68, 150, "Live preview", &live, nullptr)) {
    circleLive = live; updateCirclePreview();
  }
  if (regen) {
    MakeCircleSteps(circleSteps, steps, circleFills, circleDistribution, circleRotate, (u32)Max(1, circleSeed));
    circleManual = false; updateCirclePreview();
  }
  label(16, 96, w - 32, Str::fmt("%d steps  |  Pad %d  |  Click or drag to edit hits", steps, circlePad + 1).c());
  float cx = r.x + w * .5f, cy = r.y + (112 + h - 42) * .5f;
  float radius = Min((w - 48) * .5f, (h - 160) * .5f);
  cv.ring(cx, cy, radius, 1.5f, Col.frame);
  const float tau = 6.28318530718f;
  for (int i = 0; i < steps; ++i) {
    float a = tau * i / steps - tau * .25f;
    float x = cx + cosf(a) * radius, y = cy + sinf(a) * radius;
    cv.circle(x, y, steps > 64 ? 2.4f : 4.f, circleSteps[i] ? Col.accent : Col.raised);
  }
  int play = p->S().playPattern == circlePattern ? p->S().playStep : -1;
  if (play >= 0 && play < steps) {
    float a = tau * play / steps - tau * .25f;
    cv.line(cx, cy, cx + cosf(a) * radius, cy + sinf(a) * radius, 1.5f, Col.accent);
  }
  float dx = in.mx - cx, dy = in.my - cy, d = sqrtf(dx * dx + dy * dy);
  if (in.pressed[0] && !ui.menu.open && fabsf(d - radius) < 14) {
    circlePainting = true;
    float a = atan2f(dy, dx) + tau * .25f;
    int i = ((int)lroundf(a * steps / tau) % steps + steps) % steps;
    circlePaintValue = !circleSteps[i];
  }
  if (!in.down[0]) { circlePainting = false; circleLast = -1; }
  if (circlePainting && d > radius * .4f) {
    float a = atan2f(dy, dx) + tau * .25f;
    int i = ((int)lroundf(a * steps / tau) % steps + steps) % steps;
    if (i != circleLast) {
      circleSteps[i] = circlePaintValue ? (circleSteps[i] ? circleSteps[i] : 100) : 0;
      circleLast = i; circleManual = true; circleFills = 0;
      for (int k = 0; k < steps; ++k) circleFills += circleSteps[k] != 0;
      updateCirclePreview();
    }
  }
  if (btn(HashId("pt.circle.cancel"), box(w - 168, h - 36, 70, 24), "Cancel")) { close(); return; }
  if (btn(HashId("pt.circle.apply"), box(w - 90, h - 36, 74, 24), "Apply", false, !pat.trackLocked(circlePad))) {
    auto& dst = p->S().pats[circlePattern];
    memcpy(dst.vel[circlePad], circleSteps, steps);
    dst.trackLen[circlePad] = 0;
    close(); p->setStatus("Circular pattern applied");
  }
}
