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
  for (int i = 0; i < articulated.count; ++i) articulated.events[i].gate = 100;
  auto& r = articulated.rhythm[1];
  r.enabled = 1; r.rate = 3; r.steps = 4;
  r.length[0] = 1; r.setGateTicks(0, 120);
  r.length[2] = 1; r.setGateTicks(2, 120); r.setTie(2, true);
  r.length[3] = 1; r.setGateTicks(3, 120);
  const MelodyRhythm savedRhythm = r;
  RhythmSlices slices(r, 0, 960, 0, 960);
  int a, b;
  assert(slices.next(a, b) && a == 0 && b == 120);
  assert(slices.next(a, b) && a == 480 && b == 840);
  assert(!slices.next(a, b));
  assert(ApplyMelodyRhythm(articulated, 1, 1920));
  assert(articulated.count == 4 && !articulated.rhythm[1].enabled);
  assert(articulated.events[0].start == 0 && articulated.events[0].length == 120);
  assert(articulated.events[1].start == 480 && articulated.events[1].length == 360);
  assert(source.count == 2 && source.events[0].length == 960);

  Melody locked = source;
  locked.events[0].locked = 1;
  locked.rhythm[1] = savedRhythm;
  assert(ApplyMelodyRhythm(locked, 1, 1920));
  assert(locked.events[0].locked && locked.events[0].length == 960);

  Melody overrides = source;
  overrides.rhythm[1] = savedRhythm;
  overrides.events[0].chordRhythm.steps = 1;
  overrides.events[0].chordRhythm.enabled = 0;
  assert(!ChordRhythm(overrides, overrides.events[0]).enabled);
  assert(ChordRhythm(overrides, overrides.events[1]).enabled);

  Melody full = source;
  full.count = 1; full.events[0].length = kMelodyMaxTicks - 1;
  full.rhythm[1] = savedRhythm;
  full.rhythm[1].rate = 6;
  full.rhythm[1].steps = 128;
  for (int i = 0; i < 128; ++i) full.rhythm[1].length[i] = 1;
  full.rhythm[1].rate = 5;
  assert(!ApplyMelodyRhythm(full, 1, kMelodyMaxTicks));
  assert(full.count == 1 && full.rhythm[1].enabled);
  std::puts("Bass extraction and rhythm checks passed");
}
