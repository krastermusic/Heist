#include "../src/melody.h"
#include "../src/seq.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  {
    Pattern* original = new Pattern;
    Pattern* copy = new Pattern;
    original->vel[0][0] = 100;
    original->vel[33][4] = 90;
    original->dur[33][4] = 3;
    original->muteHi = 1u << 1;
    original->melody.source = 33;
    original->melody.count = 1;
    *copy = *original;
    copy->removeMutedTracks();
    assert(copy->vel[0][0] == 100 && !copy->vel[33][4] && !copy->dur[33][4]);
    assert(!copy->melody.count && !copy->muteLo && !copy->muteHi);
    assert(original->vel[33][4] == 90 && original->melody.count == 1 && original->muteHi);
    delete copy;
    delete original;
  }
  {
    Melody lane = {};
    lane.key = 0; lane.scale = 1;
    MelodyEvent note = {};
    note.pitch = 60; note.velocity = 100; note.probability = note.gate = 100;
    note.length = 960;
    assert(lane.add(note));
    auto& rhythm = lane.rhythm[0];
    rhythm.enabled = 1; rhythm.rate = 3; rhythm.steps = 4;
    rhythm.length[0] = rhythm.length[2] = 1;
    rhythm.pitchMode = 2; rhythm.pitchOffset[2] = 2; rhythm.velocityOffset[2] = -25;
    assert(ApplyMelodyRhythm(lane, 0, 960));
    assert(lane.count == 2 && !lane.rhythm[0].enabled);
    assert(lane.events[0].pitch == 60 && lane.events[0].velocity == 100);
    assert(lane.events[1].pitch == 64 && lane.events[1].velocity == 75);
  }

  {
    static Sequencer seq;
    seq.pats[0].clear(); seq.pats[0].length = 4; seq.pats[0].res = RES_16;
    seq.current = 0; seq.held = seq.power = seq.active = true; seq.origin = 0;
    seq.tmNum = seq.tmDen = 1;
    Melody preview = {};
    MelodyEvent note = {};
    note.start = 2880; note.length = 960; note.pitch = 60;
    note.tones = 1; note.velocity = note.probability = note.gate = 100;
    assert(preview.add(note));
    preview.auditionLengthTicks = 3840;
    SeqHit hits[8];
    assert(seq.collectMelody(preview, 3.0, 12000, 24000, 0, hits, 8, 2) == 1);
    assert(hits[0].melodicPitch == 60 && hits[0].offset == 0);
    preview.auditionLengthTicks = 0;
    assert(seq.collectMelody(preview, 3.0, 12000, 24000, 0, hits, 8, 2) == 0);
  }

  {
    ChordIdeasPreset a = {};
    a.key = 7; a.scale = 2; a.voicing.scaleDegrees = true;
    a.ideas.initialized = 1; a.ideas.count = 2;
    a.ideas.blocks[0].pitch = 67; a.ideas.blocks[0].locked = true;
    a.ideas.blocks[0].customCount = 3; a.ideas.blocks[0].custom[1] = 4;
    a.ideas.blocks[1].rest = true; a.ideas.blocks[1].length = 1920;
    Str encoded = EncodeChordIdeasPreset(a);
    ChordIdeasPreset b;
    assert(DecodeChordIdeasPreset(encoded.c(), b));
    assert(b.key == 7 && b.scale == 2 && b.voicing.scaleDegrees);
    assert(b.ideas.count == 2 && b.ideas.blocks[0].locked && b.ideas.blocks[0].custom[1] == 4);
    assert(b.ideas.blocks[1].rest && b.ideas.blocks[1].length == 1920);
    assert(!DecodeChordIdeasPreset("1 0", b));
  }

  {
    Melody phrase = {};
    for (int i = 0; i < 4; ++i) {
      MelodyEvent chord = {};
      chord.start = i * 960; chord.length = 960; chord.pitch = 60 + i * 2;
      chord.tones = 3; chord.intervals[1] = 4; chord.intervals[2] = 7;
      chord.velocity = chord.probability = chord.gate = 100;
      chord.hasExpandedNotes = i == 0;
      assert(phrase.add(chord));
    }
    auto& rhythm = phrase.rhythm[1];
    rhythm.enabled = 1; rhythm.rate = 3; rhythm.steps = 4;
    rhythm.length[0] = rhythm.length[2] = 1;
    rhythm.setGateTicks(0, 120); rhythm.setGateTicks(2, 120);
    MelodyEvent copied[kMelodyEvents], bass[kMelodyEvents];
    assert(CopyEditableChordPhrase(phrase, copied, kMelodyEvents, 3840) == 4);
    assert(copied[0].tones == 3 && !copied[0].rhythmBypass && !copied[0].hasExpandedNotes);
    assert(!copied[0].chordRhythm.steps && !copied[1].chordRhythm.steps);
    phrase.events[1].chordRhythm = rhythm;
    phrase.events[1].chordRhythm.enabled = 0;
    assert(CopyEditableChordPhrase(phrase, copied, kMelodyEvents, 3840) == 4);
    assert(copied[1].chordRhythm.steps == 4 && !copied[1].chordRhythm.enabled);
    assert(CopyEditableChordPhrase(phrase, copied, 2, 3840) == -1);
    phrase.events[1].chordRhythm = {};
    assert(CopyMelodyPhrase(phrase, 2, 2, copied, kMelodyEvents, 3840) == 8);
    assert(ExtractRhythmicBass(phrase, bass, kMelodyEvents, false, 1, 3840, false) == 8);
    assert(bass[0].pitch == 48 && bass[6].pitch == 54 && bass[6].start == 2880);
    assert(ExtractRhythmicBass(phrase, bass, kMelodyEvents, false, 1, 3840, true) == 4);
    assert(CopyMelodyPhrase(phrase, 2, 1, copied, kMelodyEvents, 3840) == 24);
    Melody melody = {};
    for (int i = 0; i < 24; ++i) assert(melody.add(copied[i]));
    assert(CopyMelodyPhrase(melody, 1, 2, copied, kMelodyEvents, 3840) == 8);
    assert(copied[0].tones == 3 && phrase.count == 4 && phrase.events[0].hasExpandedNotes);
    assert(CopyMelodyPhrase(phrase, 2, 1, copied, 2, 3840) == -1);
  }
  {
    Melody lane = {};
    lane.key = 2; lane.scale = 3;
    lane.chordKeyVoicing.scaleDegrees = true;
    lane.chordKeyVoicing.quality = kMelodyChordCount - 2;
    ChordIdeas ideas = {};
    ideas.count = 2;
    SetChordIdeaDegree(ideas.blocks[0], lane, 1, 5);
    SetChordIdeaDegree(ideas.blocks[1], lane, 4, 5);
    ideas.blocks[1].inversion = 1; ideas.blocks[1].voiced = true;
    MelodyEvent before[2] = {};
    for (int i = 0; i < 2; ++i) {
      before[i].pitch = ideas.blocks[i].pitch;
      VoiceMelodyChord(lane, before[i], ChordIdeaVoicing(lane, ideas.blocks[i]));
    }
    FreeChordIdeas(ideas, lane);
    lane.chordKeyVoicing.scaleDegrees = false;
    for (int i = 0; i < 2; ++i) {
      MelodyEvent after = {}; after.pitch = ideas.blocks[i].pitch;
      VoiceMelodyChord(lane, after, ChordIdeaVoicing(lane, ideas.blocks[i]));
      assert(after.pitch == before[i].pitch && after.tones == before[i].tones);
      assert(!std::memcmp(after.intervals, before[i].intervals, after.tones));
    }
  }
  {
    Melody scale = {};
    scale.key = 0; scale.scale = 1;
    MelodyEvent chord = {};
    chord.pitch = 62;
    MelodyVoicing v;
    v.quality = kMelodyChordCount - 2; v.scaleDegrees = true;
    VoiceMelodyChord(scale, chord, v);
    char name[96];
    FormatMelodyChord(chord, name, sizeof name);
    assert(!std::strcmp(name, "D Minor"));
    chord.pitch = 71;
    VoiceMelodyChord(scale, chord, v);
    FormatMelodyChord(chord, name, sizeof name);
    assert(!std::strcmp(name, "B Diminished"));
    chord.pitch = 60; v.inversion = 1;
    VoiceMelodyChord(scale, chord, v);
    FormatMelodyChord(chord, name, sizeof name);
    assert(!std::strcmp(name, "C Major/E"));
  }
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
