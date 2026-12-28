#pragma once
#include "base.h"
#include "seq_lanes.h"

constexpr int kMelodyPPQ = 960;
constexpr int kMelodicImportPad = 32;  // Bank C, Pad 1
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

enum { ARP_OFF, ARP_UP, ARP_DOWN, ARP_UP_DOWN, ARP_DOWN_UP, ARP_RANDOM, ARP_OUTSIDE_IN, ARP_INSIDE_OUT, ARP_AS_PLAYED, ARP_MODES };
inline constexpr int kArpRateTicks[] = {240, 480, 320, 160, 120, 80, 60};
inline constexpr int kArpRates = sizeof kArpRateTicks / sizeof *kArpRateTicks;
struct MelodyArp {
  u8 mode = ARP_OFF, rate = 0, octaves = 1, gate = 75;
  u8 gateVariation = 0, keepBass = 0;
};
int ArpPitch(const int* sortedPitches, int count, const MelodyArp& arp, int step);
int ArpGate(const MelodyArp& arp, int step);
int ArpVelocity(int velocity, int variation, int accent, bool accented, int step);

inline constexpr int kRhythmCells = 128;
inline constexpr int kRhythmTicks[] = {960, 480, 320, 240, 160, 120, 60};
inline constexpr int kRhythmRates = sizeof kRhythmTicks / sizeof *kRhythmTicks;
struct MelodyRhythm {
  int enabled = 0, rate = 0, steps = 0;
  u8 length[kRhythmCells] = {};
  // Zero uses the legacy grid length. Stored separately so bypassing a step
  // preserves its duration, including free-time edits.
  u16 duration[kRhythmCells] = {};  // units of two PPQ ticks
  u8 ties[(kRhythmCells + 7) / 8] = {};
  int snap = 0;
  // Per-trigger offsets. Pitch units follow pitchMode: semitones, octaves, degrees.
  int pitchMode = 0;
  signed char velocityOffset[kRhythmCells] = {}, pitchOffset[kRhythmCells] = {};
  bool tied(int cell) const { return (ties[cell / 8] & (1u << (cell % 8))) != 0; }
  void setTie(int cell, bool on) {
    const u8 bit = (u8)(1u << (cell % 8));
    if (on) ties[cell / 8] |= bit; else ties[cell / 8] &= (u8)~bit;
  }
  void setGateTicks(int cell, int ticks) { duration[cell] = (u16)Clamp((ticks + 1) / 2, 1, kRhythmCells * kRhythmTicks[0] / 2); }
  int gateTicks(int cell) const {
    const int tick = kRhythmTicks[Clamp(rate, 0, kRhythmRates - 1)];
    int limit = steps - cell;
    for (int i = cell + 1; i < steps; ++i) if (length[i]) { limit = i - cell; break; }
    return Clamp(duration[cell] ? (int)duration[cell] * 2 : Max(1, (int)length[cell]) * tick, 1, Max(1, limit * tick));
  }
};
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
  bool rhythmBypass = false;  // individual sustained notes ignore the pattern rhythm
  MelodyArp arp;
  MelodyRhythm chordRhythm;  // steps == 0 inherits the pattern's chord rhythm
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
  int extension = 0;  // 0 follows chord quality, 1..5 selects triad through 13th
  int strum = 0;
  bool tie = false;
  int customCount = 0;
  signed char custom[kMelodyTones] = {};
};
struct ChordIdeas {
  int initialized = 0, count = 0, rate = kMelodyPPQ, movement = 2, movementVariation = 1, restAmount = 15;
  int chordCount = 4, voicingVariation = 0, style = 0;
  int masterOctave = 0, closeLead = 1;
  int noRepeat = 0;
  u32 qualityPool = 0x7ffffu;
  u32 seed = 1;
  ChordIdeaBlock blocks[kChordIdeaBlocks];
};
// Portable chord-ideas snapshot, independent of the pattern's note list.
struct ChordIdeasPreset {
  ChordIdeas ideas;
  MelodyVoicing voicing;
  int key = 0, scale = 0;
};

constexpr int kProjectChordSlots = 32;
struct ProjectChordSlot {
  char name[32] = {};
  ChordIdeasPreset preset;
};
Str EncodeChordIdeasPreset(const ChordIdeasPreset& preset);
bool DecodeChordIdeasPreset(const char* text, ChordIdeasPreset& preset);

// A non-destructive rhythm grid. Each nonzero cell starts a gate lasting
// that many grid divisions. Grids repeat from the start of the pattern.
struct RhythmSlices {
  const MelodyRhythm& rhythm;
  int start, end, first, last, cycle = 0, cell = 0;
  bool done = false;
  int lastCell = -1;
  RhythmSlices(const MelodyRhythm& r, int a, int b, int lo, int hi, int origin = 0)
      : rhythm(r), start(a), end(b), first(lo), last(hi) {
    if (r.enabled && r.steps > 0) {
      const int span = r.steps * kRhythmTicks[Clamp(r.rate, 0, kRhythmRates - 1)];
      cycle = origin + Max(0, (Max(a, lo - span) - origin) / span) * span;
    }
  }
  bool next(int& a, int& b) {
    if (done) return false;
    if (!rhythm.enabled || rhythm.steps <= 0) {
      done = true; lastCell = -1; a = start; b = end;
      return a < last && b > first;
    }
    const int steps = Clamp(rhythm.steps, 1, kRhythmCells);
    const int tick = kRhythmTicks[Clamp(rhythm.rate, 0, kRhythmRates - 1)];
    const int span = steps * tick;
    while (cycle < end && cycle < last) {
      while (cell < steps) {
        const int c = cell++, pos = cycle + c * tick;
        if (!rhythm.length[c] || pos < start || pos >= end || pos >= last) continue;
        a = pos; b = pos + rhythm.gateTicks(c);
        int linked = c;
        while (rhythm.tied(linked) && linked + 1 < steps) {
          ++linked;
          const int nextPos = cycle + linked * tick;
          b = Max(b, nextPos + (rhythm.length[linked] ? rhythm.gateTicks(linked) : tick));
          cell = linked + 1;
          if (!rhythm.length[linked]) break;
        }
        b = Min(end, b);
        if (b > first) { lastCell = c; return true; }
      }
      cell = 0; cycle += span;
    }
    done = true; return false;
  }
};
struct Melody {
  int count, source, root, key, scale, fold, scaleLock, mono, glideMs;
  u32 seed, nextId;
  int generationSaved;
  MelodyGeneration generation;
  int rangeCount;
  MelodyRange protectedRanges[kMelodyRanges];
  bool chordKeys = false;
  int renderedPlayback = 0;  // 0 follows editor, 1 original chords, 2 rendered melody
  int auditionLengthTicks = 0;  // transient preview length, never serialized
  int chordDegree = 0, chordRoot = 0;
  MelodyVoicing chordKeyVoicing;
  ChordIdeas chordIdeas;
  MelodyRhythm rhythm[2];  // melody, chord
  MelodyEvent events[kMelodyEvents];
  bool add(MelodyEvent event);
  void erase(int index);
  bool hasPitch(int pitch) const;
  int nearestPitch(int pitch) const;
  int transposeDegree(int pitch, int degrees) const;
};
// Apply the trigger's pitch and velocity offsets to a temporary event.
void ShapeRhythmEvent(const Melody& lane, MelodyEvent& event, const MelodyRhythm& rhythm, int cell);
inline const MelodyRhythm& ChordRhythm(const Melody& lane, const MelodyEvent& chord) {
  return chord.chordRhythm.steps > 0 ? chord.chordRhythm : lane.rhythm[1];
}
inline bool MelodyEventAudible(const Melody& lane, const MelodyEvent& e, int view) {
  if (lane.renderedPlayback == 1) return !e.expandedNote;
  if (lane.renderedPlayback == 2) return !e.hasExpandedNotes;
  return view == 1 ? !e.hasExpandedNotes : !e.expandedNote;
}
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
void FormatMelodyChord(const MelodyEvent& event, char* out, size_t capacity);
void GenerateMelody(Melody& lane, const MelodyGeneration& settings, int end, int grid, int barTicks = 4 * kMelodyPPQ);
void ReadChordIdeas(ChordIdeas& ideas, const Melody& lane, int end);
void GenerateChordIdeas(ChordIdeas& ideas, const Melody& lane, int end, bool regenerate);
bool ApplyChordIdeas(Melody& lane, const ChordIdeas& ideas, int end);
void SetChordIdeaDegree(ChordIdeaBlock& block, const Melody& lane, int degree, int octave);
void SetChordIdeaPitch(ChordIdeaBlock& block, const Melody& lane);
void FreeChordIdeas(ChordIdeas& ideas, const Melody& lane);
MelodyVoicing ChordIdeaVoicing(const Melody& lane, const ChordIdeaBlock& block);
inline constexpr const char* kChordStyles[] = {"Pop","House","Trance","Jazz","Cinematic","Ambient","Soul / R&B","Experimental"};
inline constexpr int kChordStylesCount = sizeof kChordStyles / sizeof *kChordStyles;
void SetChordIdeaStyle(ChordIdeas& ideas, int style);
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

// Bass extraction from the main build.
int ExtractBass(const Melody& lane, MelodyEvent* out, int capacity, bool lowest, int octaves, int end);
// Copy a phrase without modifying its source. Views are 1 (melody), 2 (chords).
int CopyMelodyPhrase(const Melody& lane, int fromView, int toView, MelodyEvent* out, int capacity, int end);
// Copy chord definitions without materializing the rhythm into note slices.
int CopyEditableChordPhrase(const Melody& lane, MelodyEvent* out, int capacity, int end);
int ExtractRhythmicBass(const Melody& lane, MelodyEvent* out, int capacity, bool lowest, int octaves, int end, bool sustained);
bool ApplyMelodyRhythm(Melody& lane, int kind, int end);
