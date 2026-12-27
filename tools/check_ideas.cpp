#include "../src/melody.h"
#include <cassert>
#include <cstdio>

int main() {
  // Quantization must use the selected tonic, including non-C keys.
  for (int key = 0; key < 12; ++key) {
    Melody keyed = {};
    keyed.key = key; keyed.scale = 1; // major
    constexpr int major[] = {0, 2, 4, 5, 7, 9, 11};
    for (int pitch = 12; pitch < 116; ++pitch) {
      auto inMajor = [&](int p) {
        int pc = (p - key + 120) % 12;
        for (int degree : major) if (pc == degree) return true;
        return false;
      };
      int expected = pitch;
      for (int distance = 0; distance < 12; ++distance) {
        if (inMajor(pitch - distance)) { expected = pitch - distance; break; }
        if (inMajor(pitch + distance)) { expected = pitch + distance; break; }
      }
      MelodyEvent note = {}; note.pitch = pitch;
      QuantizeMelodyEvent(keyed, note);
      assert(note.pitch == expected && inMajor(note.pitch));
    }
  }
  Melody dMajor = {}; dMajor.key = 2; dMajor.scale = 1;
  MelodyEvent f = {}; f.pitch = 65;
  QuantizeMelodyEvent(dMajor, f);
  assert(f.pitch == 64); // F natural becomes E in D major; C major would retain F.
  Melody lane = {};
  lane.key = 0;
  lane.scale = 1;
  MelodyGeneration cfg;
  cfg.detailed = 1;
  cfg.low = 48; cfg.high = 72; cfg.useScale = 1;
  cfg.density = 100; cfg.densityVariation = 0;
  cfg.lengthTicks = 240; cfg.lengthLonger = cfg.lengthShorter = 0;
  cfg.step = 2; cfg.movementVariation = 0;
  lane.seed = 123;
  GenerateMelody(lane, cfg, 3840, 240);
  assert(lane.count > 0);
  for (int i = 0; i < lane.count; ++i) {
    assert(lane.events[i].pitch >= 48 && lane.events[i].pitch <= 72);
    assert(lane.hasPitch(lane.events[i].pitch));
    assert(lane.events[i].length <= 240);
  }
  lane.events[0].locked = 1;
  const auto protectedId = lane.events[0].id;
  GenerateMelody(lane, cfg, 3840, 240);
  bool found = false;
  for (int i = 0; i < lane.count; ++i) found |= lane.events[i].id == protectedId && lane.events[i].locked;
  assert(found);

  // Length variation is directional and independent around the base length.
  for (int direction = 0; direction < 3; ++direction) {
    Melody varied = {};
    varied.scale = 1; varied.seed = 123;
    MelodyGeneration lengths = cfg;
    lengths.lengthTicks = 120;
    lengths.lengthLonger = direction == 1 ? 60 : 0;
    lengths.lengthShorter = direction == 2 ? 60 : 0;
    GenerateMelody(varied, lengths, 3840, 240);
    bool changed = false;
    assert(varied.count > 0);
    for (int i = 0; i < varied.count; ++i) {
      int length = varied.events[i].length;
      assert(length >= 120 - lengths.lengthShorter && length <= 120 + lengths.lengthLonger);
      changed |= length != 120;
    }
    assert(changed == (direction != 0));
  }

  // Mono uses the visible note lengths, even with short gates and retained notes.
  for (int seed = 1; seed <= 30; ++seed) {
    Melody mono = {};
    mono.mono = 1; mono.scale = 1; mono.seed = seed;
    MelodyEvent held = {};
    held.start = 510; held.length = 710; held.gate = 20; held.pitch = 60; held.locked = 1;
    assert(mono.add(held));
    MelodyGeneration longNotes = cfg;
    longNotes.lengthTicks = 780; longNotes.lengthLonger = 180; longNotes.lengthShorter = 180; longNotes.legato = 0;
    GenerateMelody(mono, longNotes, 3840, 120);
    for (int i = 0; i < mono.count; ++i)
      for (int j = i + 1; j < mono.count; ++j)
        assert(mono.events[i].start + mono.events[i].length <= mono.events[j].start ||
               mono.events[j].start + mono.events[j].length <= mono.events[i].start);
  }

  Melody chords = {};
  chords.key = 0; chords.scale = 1;
  chords.chordKeyVoicing.scaleDegrees = true;
  chords.chordKeyVoicing.quality = kMelodyChordCount - 2;
  ChordIdeas ideas;
  ideas.rate = 960; ideas.restAmount = 0;
  GenerateChordIdeas(ideas, chords, 3840, false);
  assert(ideas.count == 4);
  ideas.blocks[1].locked = true;
  int pitch = ideas.blocks[1].pitch;
  ideas.blocks[2].rest = true;
  assert(ApplyChordIdeas(chords, ideas, 3840));
  assert(chords.count == 3);
  for (int i = 0; i < chords.count; ++i) {
    assert(chords.events[i].tones == 3);
    assert(chords.hasPitch(chords.events[i].pitch));
    assert(chords.events[i].start != 1920);
  }
  GenerateChordIdeas(ideas, chords, 3840, true);
  assert(ideas.blocks[1].locked && ideas.blocks[1].pitch == pitch);
  ChordIdeas read;
  ReadChordIdeas(read, chords, 3840);
  assert(read.count == 4 && read.blocks[2].rest);
  read.chordCount = 7; read.rate = 1920;
  ReadChordIdeas(read, chords, 3840);
  assert(read.chordCount == 7 && read.rate == 1920);
  ChordIdeas longRoll;
  longRoll.chordCount = 4; longRoll.rate = 16 * 4 * kMelodyPPQ; longRoll.restAmount = 0;
  GenerateChordIdeas(longRoll, chords, kMelodyMaxTicks, false);
  assert(longRoll.count == 4);
  for (int i = 0; i < 4; ++i) assert(longRoll.blocks[i].length == longRoll.rate);
  longRoll.chordCount = 32; longRoll.rate = kMelodyMaxTicks;
  GenerateChordIdeas(longRoll, chords, kMelodyMaxTicks, false);
  assert(longRoll.count == 4); // invalid settings leave the sequence intact
  Melody minor = {};
  minor.key = 2; minor.scale = 2;
  minor.chordKeyVoicing.scaleDegrees = true;
  minor.chordKeyVoicing.quality = kMelodyChordCount - 2;
  ChordIdeas voiced;
  voiced.count = 2; voiced.initialized = 1;
  for (int i = 0; i < 2; ++i) {
    auto& b = voiced.blocks[i];
    b.length = 960; b.rest = false; b.voiced = true;
    SetChordIdeaDegree(b, minor, i, 5);
    b.inversion = 1; b.spread = 1; b.voices = 3; b.bass = 1;
  }
  assert(ApplyChordIdeas(minor, voiced, 1920));
  assert(minor.count == 2 && minor.events[0].pitch % 12 == 2 && minor.events[1].pitch % 12 == 4);
  assert(minor.events[0].inversion == 1 && minor.events[0].spread == 1);
  assert(MelodyBassPitch(minor.events[0]) == minor.events[0].pitch - 12);
  minor.key = 5;
  SetChordIdeaDegree(voiced.blocks[1], minor, voiced.blocks[1].degree, voiced.blocks[1].octave);
  assert(voiced.blocks[1].pitch % 12 == 7);
  std::puts("Melody generation, scale bounds, chord blocks, voicing and locking passed");
}
