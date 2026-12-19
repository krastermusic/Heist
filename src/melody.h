#pragma once
#include "base.h"
#include "seq_lanes.h"

constexpr int kMelodyPPQ = 960;
constexpr int kMelodicImportPad = 32;  // Bank C, Pad 1
constexpr int kMelodyEvents = 256;
constexpr int kRhythmSteps = 128;
struct RhythmStep {
  u8 enabled = 0, length = 75, tie = 0;
};
struct MelodyRhythm {
  int initialized = 0, enabled = 0, mode = 1, rate = 240, count = 16;
  RhythmStep steps[kRhythmSteps];
};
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
inline int NearestPitchClass(int pitch, int pitchClass) {
  const int up = SpreadPitchClass(pitchClass - pitch);
  const int lower = pitch + up - 12, upper = pitch + up;
  return upper > 127 || (lower >= 0 && up >= 6) ? lower : upper;
}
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
  int rangeVariation = 0, densityVariation = 0, lengthLonger = 0, lengthShorter = 0, movementVariation = 0;
  int useScale = 1;
  int detailed = 0, lengthTicks = 480, step = 2;
};
constexpr int kMelodyRanges = 8;
struct MelodyRange { int start, end; };

enum { ARP_OFF, ARP_UP, ARP_DOWN, ARP_UP_DOWN, ARP_DOWN_UP, ARP_RANDOM, ARP_OUTSIDE_IN, ARP_INSIDE_OUT, ARP_MODES };
inline constexpr int kArpRateTicks[] = {240, 480, 320, 160, 120, 80, 60};
inline constexpr int kArpRates = sizeof kArpRateTicks / sizeof *kArpRateTicks;
struct MelodyArp {
  u8 mode = ARP_OFF, rate = 0, octaves = 1, gate = 75;
};
int ArpPitch(const int* sortedPitches, int count, const MelodyArp& arp, int step);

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
  u8 bass = 0, arpBass = 0;   // bass: 1 chord root, 2 lowest voiced note
  bool scaleDegrees = false;
  bool hasExpandedNotes = false, expandedNote = false;
  MelodyArp arp;
  signed char edits[LANE_PFX1];             // graph values XOR their defaults
  signed char synthEdits[PS_COUNT];         // offsets in percent of parameter travel
  int editValue(int lane) const;
  void setEditValue(int lane, int value);
  bool hasSoundEdits() const;
};
struct MelodyVoicing {
  int quality = 0, inversion = 0, spread = 0, voices = 0, strum = 0, dynamics = 0;
  bool lead = false, scaleDegrees = false;
  int customCount = 3;
  signed char custom[kMelodyTones] = {0, 4, 7};
  u8 bass = 0, arpBass = 0;
  MelodyArp arp;
};
constexpr int kChordIdeaBlocks = 64;
struct ChordIdeaBlock {
  int length = kMelodyPPQ, pitch = 60, quality = 0;
  bool rest = false, locked = false;
  int degree = -1, octave = 5, inversion = 0, spread = 0, voices = 0, bass = 0;
  bool lead = false, voiced = false;
};
struct ChordIdeas {
  int initialized = 0, count = 0, rate = kMelodyPPQ, movement = 2, movementVariation = 1, restAmount = 15;
  int chordCount = 4, voicingVariation = 0;
  u32 seed = 1;
  ChordIdeaBlock blocks[kChordIdeaBlocks];
};
struct Melody {
  int count, source, root, key, scale, fold, scaleLock, mono, glideMs;
  u32 seed, nextId;
  int generationSaved;
  MelodyGeneration generation;
  int rangeCount;
  MelodyRange protectedRanges[kMelodyRanges];
  bool chordKeys = false;
  int chordDegree = 0, chordRoot = 0;
  MelodyVoicing chordKeyVoicing;
  ChordIdeas chordIdeas;
  MelodyRhythm rhythm[2];  // melody and chord articulation, independently enabled
  MelodyEvent events[kMelodyEvents];
  bool add(MelodyEvent event);
  void erase(int index);
  bool hasPitch(int pitch) const;
  int nearestPitch(int pitch) const;
  int transposeDegree(int pitch, int degrees) const;
};
// Builds a playback/render copy. Returns false if the result exceeds the event limit.
bool ApplyMelodyRhythm(Melody& lane, int kind, int end);
int ExtractBass(const Melody& lane, MelodyEvent* out, int capacity, bool lowest, int octaves, int end);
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
void QuantizeMelodyEvent(const Melody& lane, MelodyEvent& event);
MelodyVoicing ReadMelodyVoicing(const MelodyEvent& event);
void VoiceMelodyChord(const Melody& lane, MelodyEvent& event, const MelodyVoicing& voicing);
void GenerateMelody(Melody& lane, const MelodyGeneration& settings, int end, int grid, int barTicks = 4 * kMelodyPPQ);
void ReadChordIdeas(ChordIdeas& ideas, const Melody& lane, int end);
void GenerateChordIdeas(ChordIdeas& ideas, const Melody& lane, int end, bool regenerate);
bool ApplyChordIdeas(Melody& lane, const ChordIdeas& ideas, int end);
void SetChordIdeaDegree(ChordIdeaBlock& block, const Melody& lane, int degree, int octave);
void SetChordIdeaPitch(ChordIdeaBlock& block, const Melody& lane);
MelodyVoicing ChordIdeaVoicing(const Melody& lane, const ChordIdeaBlock& block);
void RollChordIdea(ChordIdeaBlock& block, const Melody& lane, ChordIdeas& ideas);
bool ExpandMelodyChord(Melody& lane, int index, int end);
bool ForkMelodyChords(Melody& lane, int end, int only = -1);
int MelodyToneStart(const MelodyEvent& e, int tone);
int MelodyGateTicks(const MelodyEvent& e);
int MelodyBassPitch(const MelodyEvent& e);
struct MelodyTone { int start, end, pitch, velocity; };
// Shared by playback, MIDI export and Expand to Notes.
struct MelodyTones {
  const MelodyEvent& event;
  int end, first, last, index = 0, pulse = 0, pitchCount = 0;
  int sorted[kMelodyTones + 1];
  bool chord, bassPending;
  MelodyTones(const MelodyEvent& e, bool mono, int length, int firstTick, int lastTick, bool legacyArp = true);
  bool next(MelodyTone& tone);
};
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
