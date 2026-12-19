#include "../src/melody.h"
#include <cassert>
#include <cstdio>

int main() {
  Melody source = {};
  MelodyEvent c = {};
  c.start = 0; c.length = 960; c.pitch = 60; c.velocity = 100; c.probability = 100; c.gate = 80;
  c.tones = 3; c.intervals[0] = 4; c.intervals[1] = 7; c.intervals[2] = 12;
  assert(source.add(c));
  c.start = 960; c.pitch = 65; c.intervals[0] = -3; c.intervals[1] = 4; c.intervals[2] = 7;
  assert(source.add(c));
  MelodyEvent bass[kMelodyEvents];
  assert(ExtractBass(source, bass, kMelodyEvents, false, 1, 1920) == 2);
  assert(bass[0].pitch == 48 && bass[1].pitch == 53 && !bass[0].tones);
  assert(bass[1].start == 960 && bass[1].length == 960 && bass[1].gate == 80);
  assert(ExtractBass(source, bass, kMelodyEvents, true, 1, 1920) == 2);
  assert(bass[1].pitch == 50);
  assert(ExtractBass(source, bass, 1, false, 0, 1920) == -1);

  Melody articulated = source;
  auto& r = articulated.rhythm[1];
  r.initialized = r.enabled = 1; r.mode = 1; r.rate = 240; r.count = 4;
  r.steps[0] = {1, 50, 0}; r.steps[1] = {0, 75, 0};
  r.steps[2] = {1, 50, 1}; r.steps[3] = {1, 50, 0};
  assert(ApplyMelodyRhythm(articulated, 1, 1920));
  assert(articulated.count == 4 && !articulated.rhythm[1].enabled);
  assert(articulated.events[0].start == 0 && articulated.events[0].length == 120);
  assert(articulated.events[1].start == 480 && articulated.events[1].length == 360);
  assert(articulated.events[2].start == 960 && articulated.events[2].pitch == 65);
  assert(source.count == 2 && source.events[0].length == 960);

  Melody seq = source;
  auto& q = seq.rhythm[1];
  q.enabled = 1; q.mode = 0; q.rate = 240; q.count = 2;
  q.steps[0] = {1, 100, 0}; q.steps[1] = {1, 100, 0};
  assert(ApplyMelodyRhythm(seq, 1, 960));
  assert(seq.count == 4);
  assert(seq.events[0].pitch == 60 && seq.events[1].pitch == 65 && seq.events[2].pitch == 60);

  Melody locked = source;
  locked.events[0].locked = 1;
  locked.rhythm[1] = q; locked.rhythm[1].enabled = 1;
  assert(ApplyMelodyRhythm(locked, 1, 960));
  assert(locked.events[0].locked && locked.events[0].length == 960);

  Melody full = source;
  full.rhythm[1] = q; full.rhythm[1].enabled = 1; full.rhythm[1].rate = 1;
  assert(!ApplyMelodyRhythm(full, 1, 1920));
  assert(full.count == 2 && full.rhythm[1].enabled);
  std::puts("Bass extraction and rhythm checks passed");
}
