#pragma once
#include "base.h"
#include "seq_lanes.h"

constexpr int kMelodyPPQ = 960;
constexpr int kMelodyEvents = 256;
constexpr int kMelodyTones = 8;
constexpr int kMelodyMaxTicks = 128 * 4 * kMelodyPPQ;
struct SpreadScale { const char* name; int count; const int semitones[12]; };
inline constexpr SpreadScale kSpreadScales[] = {
    {"Chromatic", 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
    {"Major (Ionian)", 7, {0, 2, 4, 5, 7, 9, 11}},
    {"Natural Minor (Aeolian)", 7, {0, 2, 3, 5, 7, 8, 10}},
    {"Dorian", 7, {0, 2, 3, 5, 7, 9, 10}},
    {"Phrygian", 7, {0, 1, 3, 5, 7, 8, 10}},
    {"Lydian", 7, {0, 2, 4, 6, 7, 9, 11}},
    {"Mixolydian", 7, {0, 2, 4, 5, 7, 9, 10}},
    {"Locrian", 7, {0, 1, 3, 5, 6, 8, 10}},
    {"Harmonic Minor", 7, {0, 2, 3, 5, 7, 8, 11}},
    {"Melodic Minor (ascending)", 7, {0, 2, 3, 5, 7, 9, 11}},
    {"Major Pentatonic", 5, {0, 2, 4, 7, 9}},
    {"Minor Pentatonic", 5, {0, 3, 5, 7, 10}},
    {"Blues", 6, {0, 3, 5, 6, 7, 10}},
};
constexpr int kSpreadScaleCount = sizeof kSpreadScales / sizeof *kSpreadScales;
inline int SpreadPitchClass(int n) { return (n % 12 + 12) % 12; }
inline int SpreadInterval(const SpreadScale& scale, int degree) {
  int octaves = degree / scale.count;
  int i = degree % scale.count;
  if (i < 0) { i += scale.count; --octaves; }
  return octaves * 12 + scale.semitones[i];
}

struct MelodyGeneration {
  int profile = 1, density = 65, complexity = 45, noteLength = 60, low = 48, high = 72;
  int movement = 60, rootBias = 45, repetition = 45, syncopation = 30, variation = 100;
  int legato = 20, dynamics = 24, bars = 1;
};
constexpr int kMelodyRanges = 8;
struct MelodyRange { int start, end; };

struct MelodyEvent {
  u32 id;
  int start, length;
  u8 pitch, velocity, probability, gate;
  u8 tones, locked, tied, quality;  // tones == 0 is an individual note
  short strum;                     // signed ticks per tone
  signed char intervals[kMelodyTones];
  signed char dynamics[kMelodyTones];
  u8 inversion, spread, voiceCount, velocitySpread, voiceLead, customCount;
  signed char custom[kMelodyTones];
  signed char edits[LANE_PFX1];             // graph values XOR their defaults
  signed char synthEdits[PS_COUNT];         // offsets in percent of parameter travel
  int editValue(int lane) const;
  void setEditValue(int lane, int value);
  bool hasSoundEdits() const;
};
struct Melody {
  int count, source, root, key, scale, fold, scaleLock, mono, glideMs;
  u32 seed, nextId;
  int generationSaved;
  MelodyGeneration generation;
  int rangeCount;
  MelodyRange protectedRanges[kMelodyRanges];
  MelodyEvent events[kMelodyEvents];
  bool add(MelodyEvent event);
  void erase(int index);
  bool hasPitch(int pitch) const;
  int nearestPitch(int pitch) const;
  int transposeDegree(int pitch, int degrees) const;
};
struct MelodyChord {
  const char* name;
  int count;
  signed char intervals[kMelodyTones];
};
inline constexpr MelodyChord kMelodyChords[] = {
  {"Major", 3, {0,4,7}}, {"Minor", 3, {0,3,7}}, {"Diminished", 3, {0,3,6}},
  {"Augmented", 3, {0,4,8}}, {"Sus2", 3, {0,2,7}}, {"Sus4", 3, {0,5,7}},
  {"Major 7", 4, {0,4,7,11}}, {"Minor 7", 4, {0,3,7,10}}, {"Dominant 7", 4, {0,4,7,10}},
  {"Minor 7 flat 5", 4, {0,3,6,10}}, {"Diminished 7", 4, {0,3,6,9}},
  {"Major 6", 4, {0,4,7,9}}, {"Minor 6", 4, {0,3,7,9}}, {"Add9", 4, {0,4,7,14}},
  {"Major 9", 5, {0,4,7,11,14}}, {"Minor 9", 5, {0,3,7,10,14}}, {"Dominant 9", 5, {0,4,7,10,14}},
  {"Dominant 11", 6, {0,4,7,10,14,17}}, {"Dominant 13", 7, {0,4,7,10,14,17,21}},
  {"Diatonic", 0, {}}, {"Custom", 0, {}},
};
constexpr int kMelodyChordCount = sizeof kMelodyChords / sizeof *kMelodyChords;
struct MelodyVoicing {
  int quality = 0, inversion = 0, spread = 0, voices = 0, strum = 0, dynamics = 0;
  bool lead = false;
  int customCount = 3;
  signed char custom[kMelodyTones] = {0, 4, 7};
};
void VoiceMelodyChord(const Melody& lane, MelodyEvent& event, const MelodyVoicing& voicing);
void GenerateMelody(Melody& lane, const MelodyGeneration& settings, int end, int grid, int barTicks = 4 * kMelodyPPQ);
bool ExpandMelodyChord(Melody& lane, int index, int end);
int MelodyToneStart(const MelodyEvent& e, int tone);
int MelodyGateTicks(const MelodyEvent& e);
int MelodyTiedTicks(const Melody& lane, const MelodyEvent& e);
bool MelodyTieContinuation(const Melody& lane, const MelodyEvent& e);

struct MelodyRoot {
  int filename = -1;        // MIDI note from an explicit octave, C4 = MIDI 60
  int filenameClass = -1;   // a pitch name in the filename without an octave
  int audio = -1;
  int suggested() const { return audio >= 0 ? audio : filename; }
};
struct Sample;
MelodyRoot DetectMelodyRoot(const char* path, const Sample* sample);
int MelodyPitchRows(const Melody& lane, bool chords, int end, int* pitches);
