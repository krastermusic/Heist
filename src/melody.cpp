#include "melody.h"
#include "engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

bool Melody::add(MelodyEvent event) {
  if (count >= kMelodyEvents || event.start < 0 || event.start >= kMelodyMaxTicks) return false;
  if (!event.id) {
    // IDs travel with edits and copies. Zero means an unassigned ID.
    do {
      if (++nextId == 0) ++nextId;
      bool taken = false;
      for (int i = 0; i < count; ++i) taken |= events[i].id == nextId;
      if (!taken) break;
    } while (true);
    event.id = nextId;
  }
  events[count++] = event;
  return true;
}
void Melody::erase(int i) {
  if (i < 0 || i >= count) return;
  for (; i + 1 < count; ++i) events[i] = events[i + 1];
  events[--count] = {};
}
bool Melody::hasPitch(int pitch) const {
  const auto& intervals = kSpreadScales[Clamp(scale, 0, kSpreadScaleCount - 1)];
  for (int i = 0; i < intervals.count; ++i)
    if (intervals.semitones[i] == SpreadPitchClass(pitch - key)) return true;
  return false;
}
int Melody::nearestPitch(int pitch) const {
  pitch = Clamp(pitch, 0, 127);
  for (int d = 0; d < 12; ++d) {
    if (pitch - d >= 0 && hasPitch(pitch - d)) return pitch - d;
    if (pitch + d <= 127 && hasPitch(pitch + d)) return pitch + d;
  }
  return pitch;
}
void QuantizeMelodyEvent(const Melody& lane, MelodyEvent& note) {
  if (note.locked) return;
  const int oldPitch = note.pitch;
  const int newPitch = lane.nearestPitch(oldPitch);
  if (note.tones && !note.scaleDegrees) {
    for (int j = 0; j < note.tones; ++j) {
      const int tone = Clamp(oldPitch + int(note.intervals[j]), 0, 127);
      note.intervals[j] = (signed char)(lane.nearestPitch(tone) - newPitch);
    }
  }
  note.pitch = (u8)newPitch;
  if (note.tones && note.scaleDegrees) VoiceMelodyChord(lane, note, ReadMelodyVoicing(note));
}
void ShapeRhythmEvent(const Melody& lane, MelodyEvent& event, const MelodyRhythm& rhythm, int cell) {
  if (cell < 0 || cell >= kRhythmCells) return;
  const int amount = rhythm.pitchOffset[cell];
  if (amount) {
    const int pitch = rhythm.pitchMode == 2 ? lane.transposeDegree(event.pitch, amount)
                      : int(event.pitch) + amount * (rhythm.pitchMode == 1 ? 12 : 1);
    event.pitch = (u8)Clamp(pitch, 0, 127);
  }
  event.velocity = (u8)Clamp(int(event.velocity) + int(rhythm.velocityOffset[cell]), 1, 127);
}

int Melody::transposeDegree(int pitch, int degrees) const {
  pitch = nearestPitch(pitch);
  while (degrees != 0) {
    const int dir = degrees < 0 ? -1 : 1;
    int next = pitch + dir;
    while (next >= 0 && next <= 127 && !hasPitch(next)) next += dir;
    if (next < 0 || next > 127) break;
    pitch = next;
    degrees -= dir;
  }
  return pitch;
}

static u32 MelodyRandom(u32& state) {
  if (!state) state = 0x9E3779B9u;
  state ^= state << 13;
  state ^= state >> 17;
  state ^= state << 5;
  return state;
}

MelodyVoicing ReadMelodyVoicing(const MelodyEvent& event) {
  MelodyVoicing voicing;
  voicing.quality = event.quality;
  voicing.inversion = event.inversion;
  voicing.spread = event.spread;
  voicing.voices = event.voiceCount;
  voicing.strum = event.strum;
  voicing.dynamics = event.velocitySpread;
  voicing.lead = event.voiceLead;
  voicing.scaleDegrees = event.scaleDegrees;
  voicing.bass = event.bass;
  voicing.arpBass = event.arpBass;
  voicing.arp = event.arp;
  if (event.customCount) {
    voicing.customCount = event.customCount;
    memcpy(voicing.custom, event.custom, sizeof voicing.custom);
  }
  return voicing;
}

void VoiceMelodyChord(const Melody& lane, MelodyEvent& event, const MelodyVoicing& voicing) {
  const int quality = Clamp(voicing.quality, 0, kMelodyChordCount - 1);
  event.quality = (u8)quality;
  event.inversion = (u8)Clamp(voicing.inversion, 0, kMelodyTones - 1);
  event.spread = (u8)Clamp(voicing.spread, 0, 2);
  event.voiceCount = (u8)Clamp(voicing.voices, 0, kMelodyTones);
  event.velocitySpread = (u8)Clamp(voicing.dynamics, 0, 40);
  event.voiceLead = voicing.lead;
  event.bass = (u8)Clamp(int(voicing.bass), 0, 2);
  event.scaleDegrees = voicing.scaleDegrees;
  event.customCount = (u8)Clamp(voicing.customCount, 1, kMelodyTones);
  memcpy(event.custom, voicing.custom, sizeof event.custom);
  event.strum = (short)Clamp(voicing.strum, -240, 240);
  int offsets[kMelodyTones] = {};
  int count = 0;
  const bool degrees = voicing.scaleDegrees && lane.scale != 0;
  const auto& scale = kSpreadScales[Clamp(lane.scale, 0, kSpreadScaleCount - 1)];
  int degree = 0;
  if (degrees || quality == kMelodyChordCount - 2) {
    event.pitch = (u8)lane.nearestPitch(event.pitch);
    const int pc = SpreadPitchClass(event.pitch - lane.key);
    while (degree + 1 < scale.count && scale.semitones[degree] != pc) ++degree;
  }
  if (quality == kMelodyChordCount - 2) {
    count = Clamp(voicing.voices ? voicing.voices : 3, 1, kMelodyTones);
    for (int i = 0; i < count; ++i) offsets[i] = SpreadInterval(scale, degree + i * 2) - scale.semitones[degree];
  } else {
    const auto& chord = kMelodyChords[quality];
    const bool custom = quality == kMelodyChordCount - 1;
    const int base = custom ? Clamp(voicing.customCount, 1, kMelodyTones) : chord.count;
    count = Clamp(voicing.voices ? voicing.voices : base, 1, kMelodyTones);
    for (int i = 0; i < count; ++i)
      offsets[i] = (custom ? voicing.custom[i % base] : chord.intervals[i % base]) + 12 * (i / base);
    if (degrees) {
      // Preserve the interval's chord function, then take its pitch from the key.
      // A major or minor third both take the third degree above the root.
      static constexpr int generic[] = {0, 1, 1, 2, 2, 3, 4, 4, 4, 5, 6, 6};
      for (int i = 0; i < count; ++i) {
        const int pitchClass = SpreadPitchClass(offsets[i]);
        const int octave = (offsets[i] - pitchClass) / 12;
        offsets[i] = SpreadInterval(scale, degree + generic[pitchClass]) - scale.semitones[degree] + 12 * octave;
      }
    }
  }
  std::sort(offsets, offsets + count);
  for (int i = 0; i < Clamp(voicing.inversion, 0, count - 1); ++i) {
    offsets[0] += 12;
    std::sort(offsets, offsets + count);
  }
  for (int i = 1; i < count; i += 2) offsets[i] += 12 * Clamp(voicing.spread, 0, 2);
  std::sort(offsets, offsets + count);
  const MelodyEvent* previous = nullptr;
  for (int i = 0; voicing.lead && i < lane.count; ++i) {
    const auto& other = lane.events[i];
    if (other.tones && other.start < event.start && (!previous || other.start > previous->start)) previous = &other;
  }
  if (previous) {
    for (int i = 0; i < count; ++i) {
      const int target = previous->pitch + previous->intervals[Min(i, int(previous->tones) - 1)] - event.pitch;
      offsets[i] += 12 * (int)lround((target - offsets[i]) / 12.0);
    }
    std::sort(offsets, offsets + count);
  }
  event.tones = (u8)count;
  u32 random = lane.seed ^ (u32)event.start ^ (u32)event.pitch;
  const int range = Clamp(voicing.dynamics, 0, 40);
  for (int i = 0; i < count; ++i) {
    int note = event.pitch + offsets[i];
    while (note > 127) note -= 12;
    while (note < 0) note += 12;
    event.intervals[i] = (signed char)(note - event.pitch);
    event.dynamics[i] = (signed char)(int(MelodyRandom(random) % (2 * range + 1)) - range);
  }
}
void FormatMelodyChord(const MelodyEvent& event, char* out, size_t capacity) {
  if (!capacity) return;
  out[0] = 0;
  if (!event.tones) return;
  static const char* const names[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
  const int count = Clamp(int(event.tones), 1, kMelodyTones);
  unsigned mask = 0;
  int lowest = event.intervals[0];
  for (int i = 0; i < count; ++i) {
    mask |= 1u << SpreadPitchClass(event.intervals[i]);
    lowest = Min(lowest, int(event.intervals[i]));
  }
  const char* quality = nullptr;
  for (int q = 0; q < kMelodyChordCount - 2; ++q) {
    unsigned candidate = 0;
    for (int i = 0; i < kMelodyChords[q].count; ++i)
      candidate |= 1u << SpreadPitchClass(kMelodyChords[q].intervals[i]);
    if (candidate == mask) { quality = kMelodyChords[q].name; break; }
  }
  const int root = SpreadPitchClass(event.pitch);
  if (quality) {
    const int bass = SpreadPitchClass(root + lowest);
    if (bass != root) snprintf(out, capacity, "%s %s/%s", names[root], quality, names[bass]);
    else snprintf(out, capacity, "%s %s", names[root], quality);
  } else {
    // Unrecognized voicings are shown as their actual pitch classes.
    size_t used = 0;
    for (int i = 0; i < count; ++i) {
      const int written = snprintf(out + used, capacity - used, "%s%s", i ? " " : "", names[SpreadPitchClass(root + event.intervals[i])]);
      if (written < 0 || size_t(written) >= capacity - used) break;
      used += size_t(written);
    }
  }
}
int MelodyToneStart(const MelodyEvent& e, int tone) {
  if (!e.tones) return e.start;
  return e.start + (e.strum < 0 ? int(e.tones) - 1 - tone : tone) * abs(e.strum);
}
int MelodyGateTicks(const MelodyEvent& e) { return Max(1, e.length * int(e.gate) / 100); }
int MelodyBassPitch(const MelodyEvent& e) {
  if (!e.tones || !e.bass) return -1;
  int pitch = e.pitch;
  if (e.bass == 2) {
    pitch += *std::min_element(e.intervals, e.intervals + e.tones);
  }
  return pitch - 12;
}

int ArpGate(const MelodyArp& arp, int step) {
  u32 random = (u32(step) + 1u) * 0x9E3779B9u;
  const int reduction = arp.gateVariation ? int(MelodyRandom(random) % (int(arp.gateVariation) + 1)) : 0;
  return Max(1, int(arp.gate) * (100 - reduction) / 100);
}
int ArpVelocity(int velocity, int variation, int accent, bool accented, int step) {
  u32 random = (u32(step) + 1u) * 0x85EBCA6Bu;
  const int range = Clamp(variation, 0, 100) * 63 / 100;
  const int offset = range ? int(MelodyRandom(random) % (2 * range + 1)) - range : 0;
  return Clamp(velocity + offset + (accented ? Clamp(accent, 0, 100) * 63 / 100 : 0), 1, 127);
}
int ArpPitch(const int* pitches, int count, const MelodyArp& arp, int step) {
  int expanded[128];
  if (arp.octaves > 1) {
    bool included[128] = {};
    for (int oct = 0; oct < arp.octaves; ++oct)
      for (int i = 0; i < count && pitches[i] + oct * 12 < 128; ++i)
        included[pitches[i] + oct * 12] = true;
    count = 0;
    for (int pitch = 0; pitch < 128; ++pitch) if (included[pitch]) expanded[count++] = pitch;
    pitches = expanded;
  }
  const int total = count;
  const bool pingPong = arp.mode == ARP_UP_DOWN || arp.mode == ARP_DOWN_UP;
  const int period = pingPong && total > 1 ? 2 * total - 2 : total;
  int index = step % period;
  if (index >= total) index = period - index;
  switch (arp.mode) {
    case ARP_DOWN:
    case ARP_DOWN_UP:
      index = total - 1 - index;
      break;
    case ARP_RANDOM: {
      // Calculate from the pulse so that exports and seeks reproduce the order.
      u32 random = (u32(step) + 1u) * 0x9E3779B9u;
      index = MelodyRandom(random) % total;
      break;
    }
    case ARP_OUTSIDE_IN:
      index = index % 2 ? total - 1 - index / 2 : index / 2;
      break;
    case ARP_INSIDE_OUT: {
      const int middle = (total - 1) / 2;
      index = index % 2 ? middle + 1 + index / 2 : middle - index / 2;
      break;
    }
  }
  return pitches[index];
}

MelodyTones::MelodyTones(const MelodyEvent& e, bool mono, int length, int firstTick, int lastTick, bool legacyArp)
    : event(e), end(e.start + length), first(firstTick), last(lastTick), chord(e.tones && !mono),
      bassPending(chord && MelodyBassPitch(e) >= 0 && (!legacyArp || !e.arp.mode || !e.arpBass)) {
  if (!chord || !legacyArp || !e.arp.mode) return;
  for (int i = 0; i < e.tones; ++i) sorted[pitchCount++] = e.pitch + e.intervals[i];
  if (e.arpBass && MelodyBassPitch(e) >= 0) sorted[pitchCount++] = MelodyBassPitch(e);
  std::sort(sorted, sorted + pitchCount);
  pitchCount = (int)(std::unique(sorted, sorted + pitchCount) - sorted);
  pulse = Max(0, (first - e.start) / kArpRateTicks[e.arp.rate]);
}

bool MelodyTones::next(MelodyTone& tone) {
  if (bassPending) {
    bassPending = false;
    if (event.start >= first && event.start < last) {
      tone = {event.start, end, MelodyBassPitch(event), event.velocity};
      return true;
    }
  }
  if (pitchCount) {
    const int rate = kArpRateTicks[event.arp.rate];
    int start = event.start + pulse * rate;
    if (start < first) { start += rate; ++pulse; }
    if (start >= Min(end, last)) return false;
    const int pitch = ArpPitch(sorted, pitchCount, event.arp, pulse);
    int velocity = event.velocity;
    for (int i = 0; i < event.tones; ++i)
      if (event.pitch + event.intervals[i] == pitch) { velocity += event.dynamics[i]; break; }
    tone = {start, Min(end, start + Max(1, rate * ArpGate(event.arp, pulse++) / 100)), pitch, Clamp(velocity, 1, 127)};
    return true;
  }
  while (index < (chord ? event.tones : 1)) {
    const int i = index++;
    const int start = chord ? MelodyToneStart(event, i) : event.start;
    if (start < first || start >= Min(end, last)) continue;
    tone = {start, end, event.pitch + (chord ? event.intervals[i] : 0),
            Clamp((int)event.velocity + (chord ? event.dynamics[i] : 0), 1, 127)};
    return true;
  }
  return false;
}
static bool MelodyTies(const MelodyEvent& before, const MelodyEvent& after) {
  if (!before.tied || before.pitch != after.pitch || before.tones != after.tones ||
      before.start + before.length != after.start) return false;
  if (before.tones && (before.bass != after.bass ||
      memcmp(before.intervals, after.intervals, before.tones) != 0)) return false;
  return true;
}
bool MelodyTieContinuation(const Melody& lane, const MelodyEvent& e) {
  for (int i = 0; i < lane.count; ++i) if (MelodyTies(lane.events[i], e)) return true;
  return false;
}
int MelodyTiedTicks(const Melody& lane, const MelodyEvent& event) {
  const MelodyEvent* last = &event;
  for (int links = 0; last->tied && links < lane.count; ++links) {
    const MelodyEvent* next = nullptr;
    for (int i = 0; i < lane.count; ++i) if (MelodyTies(*last, lane.events[i])) { next = &lane.events[i]; break; }
    if (!next) break;
    last = next;
  }
  return last->start - event.start + MelodyGateTicks(*last);
}
int MelodyEvent::editValue(int lane) const {
  if (!IsMelodyEditLane(lane)) return 0;
  if (lane == LANE_VEL) return velocity;
  if (lane == LANE_PROB) return probability;
  if (IsSynthLane(lane)) return synthEdits[SynthLaneParam(lane)];
  return (signed char)(edits[lane] ^ (signed char)kLanes[lane].def);
}

void MelodyEvent::setEditValue(int lane, int value) {
  if (!IsMelodyEditLane(lane)) return;
  value = Clamp(value, kLanes[lane].mn, kLanes[lane].mx);
  if (lane == LANE_VEL) velocity = (u8)value;
  else if (lane == LANE_PROB) probability = (u8)value;
  else if (IsSynthLane(lane)) synthEdits[SynthLaneParam(lane)] = (signed char)value;
  else edits[lane] = (signed char)((signed char)value ^ (signed char)kLanes[lane].def);
}

bool MelodyEvent::hasSoundEdits() const {
  for (int i = LANE_PAN; i < LANE_PFX1; ++i)
    if (i != LANE_REPEAT && i != LANE_SHIFT && edits[i]) return true;
  for (signed char offset : synthEdits) if (offset) return true;
  return false;
}

bool ExpandMelodyChord(Melody& lane, int index, int end) {
  if (index < 0 || index >= lane.count) return false;
  const MelodyEvent chord = lane.events[index];
  if (!chord.tones) return false;
  MelodyTones tones(chord, false, MelodyGateTicks(chord), 0, end);
  MelodyTone tone;
  int count = 0;
  while (tones.next(tone)) if (++count > kMelodyEvents - lane.count + 1) return false;
  lane.erase(index);
  MelodyTones expansion(chord, false, MelodyGateTicks(chord), 0, end);
  while (expansion.next(tone)) {
    MelodyEvent note = chord;
    note.id = 0;
    note.tones = note.tied = 0;
    note.scaleDegrees = false;
    note.bass = note.arpBass = 0;
    note.arp = {};
    note.start = tone.start;
    note.length = Min(end, tone.end) - tone.start;
    note.pitch = (u8)tone.pitch;
    note.velocity = (u8)tone.velocity;
    note.gate = 100;
    if (chord.arp.mode) note.setEditValue(LANE_REPEAT, 1);
    if (note.length > 0) lane.add(note);
  }
  return true;
}

bool ForkMelodyChords(Melody& lane, int end, int only) {
  // Retain the chord events and bake their rhythm into independent note events.
  // Work on a copy so a full pattern cannot leave a partial render.
  Melody copy = lane;
  bool changed = false;
  for (int i = 0; i < lane.count; ++i) {
    if (only >= 0 && i != only) continue;
    const auto& chord = lane.events[i];
    if (!chord.tones || chord.hasExpandedNotes || chord.start >= end) continue;
    if (MelodyTieContinuation(lane, chord)) { copy.events[i].hasExpandedNotes = true; changed = true; continue; }
    const int stop = Min(end, chord.start + MelodyTiedTicks(lane, chord));
    RhythmSlices slices(ChordRhythm(lane, chord), chord.start, stop, 0, end,
                        chord.chordRhythm.steps ? chord.start : 0);
    int a, b;
    while (slices.next(a, b)) {
      MelodyEvent shaped = chord;
      shaped.start = a; shaped.length = b - a;
      ShapeRhythmEvent(lane, shaped, ChordRhythm(lane, chord), slices.lastCell);
      MelodyTones tones(shaped, false, b - a, 0, end, false);
      MelodyTone tone;
      while (tones.next(tone)) {
        const int repeats = Clamp(chord.editValue(LANE_REPEAT), 1, Max(1, tone.end - tone.start));
        for (int r = 0; r < repeats; ++r) {
          const int start = tone.start + (tone.end - tone.start) * r / repeats;
          const int finish = tone.start + (tone.end - tone.start) * (r + 1) / repeats;
          if (start >= finish || start >= end) continue;
          MelodyEvent note = chord;
          note.id = 0;
          note.tones = note.tied = note.bass = note.arpBass = 0;
          note.arp = {}; note.chordRhythm = {};
          note.scaleDegrees = note.hasExpandedNotes = false;
          note.expandedNote = true;
          note.pitch = (u8)Clamp(tone.pitch, 0, 127);
          note.velocity = (u8)Clamp(tone.velocity, 1, 127);
          note.start = start; note.length = Min(end, finish) - start; note.gate = 100;
          note.setEditValue(LANE_REPEAT, 1);
          if (!copy.add(note)) return false;
        }
      }
    }
    copy.events[i].hasExpandedNotes = true;
    changed = true;
  }
  if (!changed) return false;
  copy.renderedPlayback = 2;
  lane = copy;
  return true;
}

void GenerateMelody(Melody& lane, const MelodyGeneration& s, int end, int grid, int barTicks) {
  grid = Max(1, grid);
  end = Min(end, Clamp(s.bars, 1, 32) * Clamp(barTicks, 1, kMelodyMaxTicks));
  if (end < 1) return;
  int pitches[128], count = 0;
  const int lo = Clamp(Min(s.low, s.high), 0, 127), hi = Clamp(Max(s.low, s.high), 0, 127);
  for (int pitch = lo; pitch <= hi; ++pitch)
    if ((s.detailed && !s.useScale) || lane.hasPitch(pitch)) pitches[count++] = pitch;
  if (!count) return;
  lane.generation = s;
  lane.generationSaved = 1;
  auto protectedTime = [&](int start, int finish) {
    for (int i = 0; i < lane.rangeCount; ++i) {
      const auto& range = lane.protectedRanges[i];
      if (start < range.end && range.start < finish) return true;
    }
    return false;
  };
  if (s.variation == 0) {
    for (int i = 0; i < lane.count; ++i)
      if (!lane.events[i].tones && lane.events[i].start < end) return;
  }
  u32 random = lane.seed;
  auto roll = [&](int n) { return int(MelodyRandom(random) % Max(1, n)); };
  for (int i = lane.count - 1; i >= 0; --i) {
    const auto& e = lane.events[i];
    if (!e.tones && !e.locked && e.start < end && !protectedTime(e.start, e.start + e.length) && (s.variation >= 100 || (s.variation > 0 && roll(100) < s.variation))) lane.erase(i);
  }
  int walk = count / 2, motif[8] = {}, motifSize = 0;
  for (int t = 0, n = 0; t < end && lane.count < kMelodyEvents; t += grid) {
    bool occupied = protectedTime(t, t + 1);
    const MelodyEvent* chord = nullptr;
    const int beat = t % kMelodyPPQ;
    for (int i = 0; i < lane.count; ++i) {
      const auto& e = lane.events[i];
      if (e.tones && e.start <= t && e.start + e.length > t && (!chord || e.start > chord->start)) chord = &e;
      // In mono mode use the full drawn note length, including retained chords
      // and locked notes. Gate time can be shorter than the piano-roll rectangle.
      if ((lane.mono || !e.tones) && e.start <= t &&
          e.start + (lane.mono ? e.length : MelodyGateTicks(e)) > t) occupied = true;
    }
    int density = s.density;
    if (s.detailed && s.densityVariation) density += roll(2 * s.densityVariation + 1) - s.densityVariation;
    if (beat) density += (s.profile == 6 ? 65 : s.syncopation) / 2 - 15;
    else if (s.profile == 0) density += 20;
    if (occupied || roll(100) >= Clamp(density, 0, 100)) continue;
    const int jump = s.detailed ? Max(0, s.step + roll(2 * s.movementVariation + 1) - s.movementVariation)
                                : roll(100) < s.movement ? 1 : 2 + roll(1 + s.complexity / 18);
    if (s.detailed) {
      const int target = pitches[walk] + (roll(2) ? jump : -jump);
      int best = 0;
      for (int i = 1; i < count; ++i) if (abs(pitches[i] - target) < abs(pitches[best] - target)) best = i;
      walk = best;
      if (s.rangeVariation && roll(100) < 25) {
        const int registerTarget = pitches[walk] + roll(2 * s.rangeVariation + 1) - s.rangeVariation;
        for (int i = 0; i < count; ++i) if (abs(pitches[i] - registerTarget) < abs(pitches[walk] - registerTarget)) walk = i;
      }
    } else walk = Clamp(walk + (roll(2) ? jump : -jump), 0, count - 1);
    int target = pitches[walk];
    if (s.profile == 2) target = pitches[(n * 2) % count];
    else if (s.profile == 3 && motifSize) target = motif[0];
    else if (s.profile == 1 && roll(100) < s.complexity / 2) target = pitches[roll(count)];
    if (motifSize && roll(100) < (s.profile == 5 ? Max(s.repetition, 78) : s.repetition))
      target = motif[n % motifSize];
    if ((!beat || s.profile == 0) && roll(100) < s.rootBias) {
      int distance = 128;
      for (int i = 0; i < count; ++i) if (SpreadPitchClass(pitches[i]) == (chord ? chord->pitch % 12 : lane.key)) {
        const int d = abs(target - pitches[i]);
        if (d < distance) { target = pitches[i]; distance = d; }
      }
    } else if (chord && (!beat || s.profile == 2)) {
      int best = target, distance = 128;
      const int tone = n % chord->tones;
      for (int i = 0; i < count; ++i) for (int j = 0; j < chord->tones; ++j) {
        if (s.profile == 2 && j != tone) continue;
        if (SpreadPitchClass(pitches[i] - chord->pitch - chord->intervals[j])) continue;
        const int d = abs(target - pitches[i]);
        if (d < distance) { best = pitches[i]; distance = d; }
      }
      target = best;
    }
    if (motifSize < 8) motif[motifSize++] = target;
    int length = Min(end - t, s.detailed ? Max(1, s.lengthTicks - s.lengthShorter + roll(s.lengthShorter + s.lengthLonger + 1))
                                         : grid * (1 + roll(1 + s.noteLength / 18)));
    for (int i = 0; i < lane.count; ++i)
      if ((lane.mono || !lane.events[i].tones) && lane.events[i].start > t) length = Min(length, lane.events[i].start - t);
    for (int i = 0; i < lane.rangeCount; ++i)
      if (lane.protectedRanges[i].start > t) length = Min(length, lane.protectedRanges[i].start - t);
    MelodyEvent e = {};
    e.start = t;
    e.length = Max(1, length);
    e.pitch = (u8)target;
    e.velocity = (u8)Clamp(96 + roll(s.dynamics + 1) - s.dynamics / 2 + (!beat ? 5 : 0), 1, 127);
    e.gate = (u8)(55 + 45 * Clamp(s.legato, 0, 100) / 100);
    e.probability = 100;
    lane.add(e);
    ++n;
  }
}

void ReadChordIdeas(ChordIdeas& ideas, const Melody& lane, int end) {
  ideas.count = 0;
  int cursor = 0;
  while (cursor < end && ideas.count < kChordIdeaBlocks) {
    const MelodyEvent* next = nullptr;
    for (int i = 0; i < lane.count; ++i) {
      const auto& e = lane.events[i];
      if (e.tones && e.start >= cursor && e.start < end && (!next || e.start < next->start)) next = &e;
    }
    if (!next || next->start > cursor) {
      int stop = next ? next->start : end;
      ideas.blocks[ideas.count++] = {stop - cursor, 60, 0, true, false};
      cursor = stop;
    } else {
      int length = Clamp(next->length, 1, end - cursor);
      ideas.blocks[ideas.count++] = {length, next->pitch, next->quality, false, bool(next->locked)};
      auto& block = ideas.blocks[ideas.count - 1];
      block.inversion = next->inversion; block.spread = next->spread; block.voices = next->voiceCount;
      block.bass = next->bass; block.lead = next->voiceLead; block.strum = next->strum; block.tie = next->tied; block.voiced = true;
      if (next->quality == kMelodyChordCount - 1) {
        block.customCount = next->customCount;
        memcpy(block.custom, next->custom, sizeof block.custom);
      }
      if (lane.chordKeyVoicing.scaleDegrees && lane.scale) SetChordIdeaPitch(block, lane);
      cursor += length;
    }
  }
  ideas.initialized = 1;
}

void SetChordIdeaDegree(ChordIdeaBlock& b, const Melody& lane, int degree, int octave) {
  const auto& scale = kSpreadScales[Clamp(lane.scale, 1, kSpreadScaleCount - 1)];
  b.degree = Clamp(degree, 0, scale.count - 1);
  b.octave = Clamp(octave, -1, 9);
  b.pitch = Clamp(b.octave * 12 + lane.key + scale.semitones[b.degree], 0, 127);
  b.quality = kMelodyChordCount - 2;
  b.customCount = 0;
}

void SetChordIdeaPitch(ChordIdeaBlock& b, const Melody& lane) {
  const auto& scale = kSpreadScales[Clamp(lane.scale, 1, kSpreadScaleCount - 1)];
  int pitch = lane.nearestPitch(b.pitch);
  int pc = SpreadPitchClass(pitch - lane.key), degree = 0;
  while (degree + 1 < scale.count && scale.semitones[degree] != pc) ++degree;
  SetChordIdeaDegree(b, lane, degree, (pitch - lane.key - scale.semitones[degree]) / 12);
}

MelodyVoicing ChordIdeaVoicing(const Melody& lane, const ChordIdeaBlock& b) {
  auto v = lane.chordKeyVoicing;
  v.quality = Clamp(b.quality, 0, kMelodyChordCount - 1);
  if (v.quality == kMelodyChordCount - 1 && b.customCount > 0) {
    v.scaleDegrees = false;
    v.customCount = Clamp(b.customCount, 1, kMelodyTones);
    memcpy(v.custom, b.custom, sizeof v.custom);
  }
  if (b.extension) {
    const int count = 2 + Clamp(b.extension, 1, 5);
    v.voices = count;
    if (v.quality != kMelodyChordCount - 2 && v.quality != kMelodyChordCount - 1) {
      const auto& base = kMelodyChords[v.quality];
      v.custom[0] = base.intervals[0]; v.custom[1] = base.intervals[1]; v.custom[2] = base.intervals[2];
      const bool major7 = v.quality == 0 || v.quality == 6 || v.quality == 11 || v.quality == 13;
      v.custom[3] = major7 ? 11 : 10;
      v.custom[4] = 14; v.custom[5] = 17; v.custom[6] = 21;
      v.customCount = count; v.quality = kMelodyChordCount - 1;
    }
  }
  if (b.voiced) {
    v.inversion = b.inversion; v.spread = b.spread; v.voices = b.voices;
    v.bass = b.bass; v.lead = b.lead; v.strum = b.strum;
    if (!b.extension) v.voices = b.voices;
    else v.voices = 2 + Clamp(b.extension, 1, 5);
  }
  return v;
}

void FreeChordIdeas(ChordIdeas& ideas, const Melody& lane) {
  // Capture the pitches before changing the global chord mode.
  for (int i = 0; i < Clamp(ideas.count, 0, kChordIdeaBlocks); ++i) {
    auto& b = ideas.blocks[i];
    if (b.rest) continue;
    MelodyEvent chord = {};
    chord.pitch = (u8)Clamp(b.pitch, 0, 127);
    VoiceMelodyChord(lane, chord, ChordIdeaVoicing(lane, b));
    b.pitch = chord.pitch;
    b.degree = -1;
    b.quality = kMelodyChordCount - 1;
    b.customCount = chord.tones;
    memcpy(b.custom, chord.intervals, sizeof b.custom);
    b.voiced = true; b.inversion = 0; b.spread = 0; b.voices = chord.tones; b.extension = 0;
    b.bass = chord.bass; b.lead = false; b.strum = chord.strum;
  }
}

void SetChordIdeaStyle(ChordIdeas& ideas, int style) {
  // Curated generation settings. The user can adjust the amounts afterwards.
  static constexpr int settings[][4] = {
    {2,1,15,20}, {2,1,5,15}, {2,1,5,25}, {3,3,20,60},
    {3,2,15,45}, {2,2,10,35}, {3,2,15,55}, {5,5,25,75}
  };
  ideas.style = Clamp(style, 0, kChordStylesCount - 1);
  const auto& s = settings[ideas.style];
  ideas.movement = s[0]; ideas.movementVariation = s[1]; ideas.restAmount = s[2]; ideas.voicingVariation = s[3];
}

void RollChordIdea(ChordIdeaBlock& b, const Melody& lane, ChordIdeas& ideas) {
  b.customCount = 0;
  auto roll = [&](int n) { return int(MelodyRandom(ideas.seed) % Max(1, n)); };
  const auto& scale = kSpreadScales[Clamp(lane.scale, 1, kSpreadScaleCount - 1)];
    static constexpr int paths[kChordStylesCount][7][4] = {
      {{4,5,3,0},{4,6,3,1},{5,3,0,2},{0,4,1,3},{0,5,3,4},{3,4,1,5},{0,2,4,6}},
      {{5,3,4,0},{4,3,0,1},{5,3,4,2},{0,5,4,3},{5,0,3,4},{3,0,4,5},{0,4,5,6}},
      {{5,3,4,0},{3,4,0,1},{5,3,4,2},{0,4,5,3},{5,0,3,4},{3,0,4,5},{0,4,5,6}},
      {{1,3,5,4},{4,6,0,1},{5,1,3,2},{1,4,0,3},{0,5,1,4},{1,4,3,5},{0,2,4,6}},
      {{5,3,4,1},{4,6,3,0},{5,3,0,2},{0,5,1,4},{0,5,3,2},{3,0,4,1},{0,4,5,6}},
      {{3,5,0,4},{3,5,0,1},{5,3,0,2},{0,5,2,3},{5,0,3,4},{3,0,2,5},{0,3,5,6}},
      {{1,3,5,4},{4,6,0,1},{5,1,3,2},{1,0,4,3},{0,5,1,4},{1,4,3,5},{0,2,4,6}},
      {{1,2,4,6},{0,3,5,6},{1,4,6,0},{2,4,6,1},{1,3,5,0},{0,2,4,6},{0,2,4,5}}
    };
  if (lane.chordKeyVoicing.scaleDegrees && lane.scale) {
    int degree = b.degree >= 0 ? b.degree : 0;
    if (scale.count == 7 && roll(12) < Clamp(14 - abs(ideas.movement - 2) * 2 - ideas.movementVariation, 0, 12))
      degree = paths[Clamp(ideas.style, 0, kChordStylesCount - 1)][Clamp(degree, 0, 6)][roll(4)];
    else {
      int move = Max(1, ideas.movement + roll(2 * ideas.movementVariation + 1) - ideas.movementVariation);
      degree = (degree + (roll(2) ? move : -move) + scale.count * 8) % scale.count;
    }
    SetChordIdeaDegree(b, lane, degree, b.octave);
    if (ideas.style == 3 || ideas.style == 6) b.extension = 2 + roll(2);
    else if (ideas.style == 2 || ideas.style == 5) b.extension = roll(2) ? 2 : 1;
    else b.extension = 1;
  } else {
    int pc = SpreadPitchClass(b.pitch - lane.key), degree = 0;
    for (int i = 1; i < scale.count; ++i)
      if (abs(scale.semitones[i] - pc) < abs(scale.semitones[degree] - pc)) degree = i;
    if (scale.count == 7 && roll(12) < Clamp(14 - abs(ideas.movement - 2) * 2 - ideas.movementVariation, 0, 12))
      degree = paths[Clamp(ideas.style, 0, kChordStylesCount - 1)][degree][roll(4)];
    else {
      int move = Max(1, ideas.movement + roll(2 * ideas.movementVariation + 1) - ideas.movementVariation);
      degree = (degree + (roll(2) ? move : -move) + scale.count * 8) % scale.count;
    }
    const int root = b.pitch - pc;
    b.pitch = Clamp(root + scale.semitones[degree], 0, 127); b.degree = -1;
    const int third = SpreadInterval(scale, degree + 2) - scale.semitones[degree];
    const int fifth = SpreadInterval(scale, degree + 4) - scale.semitones[degree];
    b.quality = fifth == 6 ? 2 : fifth == 8 ? 3 : third == 3 ? 1 : 0;
    b.extension = ideas.style == 3 || ideas.style == 6 ? 2 + roll(2) : ideas.style == 2 || ideas.style == 5 ? 2 : 1;
    if (ideas.qualityPool) {
      int choices[kMelodyChordCount - 2], count = 0;
      for (int q = 0; q < kMelodyChordCount - 2; ++q)
        if (ideas.qualityPool & (1u << q)) choices[count++] = q;
      if (count) b.quality = choices[roll(count)];
      b.extension = 0;
    } else {
      b.quality = Clamp(lane.chordKeyVoicing.quality, 0, kMelodyChordCount - 3);
      b.extension = 0;
    }
  }
  auto v = lane.chordKeyVoicing;
  b.voiced = true; b.inversion = v.inversion; b.spread = v.spread; b.voices = v.voices;
  b.bass = v.bass; b.lead = v.lead; b.strum = v.strum;
  if (roll(100) < Clamp(ideas.voicingVariation, 0, 100)) {
    b.inversion = roll(3); if (!ideas.closeLead) b.spread = roll(3);
  }
  b.rest = false;
}

static bool SameChordIdentity(const ChordIdeaBlock& a, const ChordIdeaBlock& b) {
  return !a.rest && !b.rest && SpreadPitchClass(a.pitch) == SpreadPitchClass(b.pitch) &&
         a.quality == b.quality && a.extension == b.extension &&
         (a.quality != kMelodyChordCount - 1 ||
          (a.customCount == b.customCount && !memcmp(a.custom, b.custom, sizeof a.custom)));
}

void GenerateChordIdeas(ChordIdeas& ideas, const Melody& lane, int end, bool regenerate) {
  if (end < 1) return;
  auto roll = [&](int n) { return int(MelodyRandom(ideas.seed) % Max(1, n)); };
  if (regenerate && ideas.initialized && ideas.count > 0) {
    for (int i = 0; i < ideas.count; ++i) {
      auto& b = ideas.blocks[i];
      if (!b.locked && !b.rest) {
        const ChordIdeaBlock previous = i > 0 ? ideas.blocks[i - 1] : ChordIdeaBlock{};
        RollChordIdea(b, lane, ideas);
        for (int attempt = 0; ideas.noRepeat && i > 0 && SameChordIdentity(b, previous) && attempt < 31; ++attempt)
          RollChordIdea(b, lane, ideas);
      }
    }
    return;
  }
  const int count = Clamp(ideas.chordCount, 1, 32);
  const int rate = Max(1, ideas.rate);
  if ((long long)count * rate > end) return;
  ideas.count = 0;
  ChordIdeaBlock b;
  b.pitch = Clamp(60 + lane.key, 0, 127);
  if (lane.chordKeyVoicing.scaleDegrees && lane.scale) SetChordIdeaDegree(b, lane, 0, 5);
  else b.quality = Clamp(lane.chordKeyVoicing.quality, 0, kMelodyChordCount - 3);
  for (int i = 0; i < count; ++i) {
    if (i) {
      const ChordIdeaBlock previous = ideas.blocks[ideas.count - 1];
      RollChordIdea(b, lane, ideas);
      for (int attempt = 0; ideas.noRepeat && SameChordIdentity(b, previous) && attempt < 31; ++attempt)
        RollChordIdea(b, lane, ideas);
    }
    else {
      auto v = lane.chordKeyVoicing;
      b.voiced = true; b.inversion = v.inversion; b.spread = v.spread;
      b.voices = v.voices; b.bass = v.bass; b.lead = v.lead; b.strum = v.strum;
    }
    b.length = rate; b.rest = false; b.locked = false;
    if (rate >= 2 && roll(100) < ideas.restAmount) {
      b.length = Max(1, rate * 3 / 4);
      ideas.blocks[ideas.count++] = b;
      auto rest = b; rest.length = rate - b.length; rest.rest = true;
      ideas.blocks[ideas.count++] = rest;
    } else ideas.blocks[ideas.count++] = b;
  }
  ideas.initialized = 1;
}

bool ApplyChordIdeas(Melody& lane, const ChordIdeas& ideas, int end) {
  if (!ideas.initialized || ideas.count < 1 || end < 1) return false;
  Melody result = lane;
  for (int i = result.count - 1; i >= 0; --i) {
    const auto& e = result.events[i];
    if (e.tones && e.start < end && !e.locked) result.erase(i);
  }
  int at = 0;
  MelodyEvent previous = {};
  bool havePrevious = false;
  for (int i = 0; i < Clamp(ideas.count, 0, kChordIdeaBlocks) && at < end; ++i) {
    const auto& b = ideas.blocks[i];
    const int length = Clamp(b.length, 1, end - at);
    if (!b.rest) {
      bool protectedOverlap = false;
      for (int j = 0; j < result.count; ++j) {
        const auto& e = result.events[j];
        if (e.tones && e.locked && at < e.start + e.length && e.start < at + length) protectedOverlap = true;
      }
      if (!protectedOverlap) {
        MelodyEvent e = {};
        e.start = at; e.length = length;
        e.pitch = (u8)Clamp(b.pitch + 12 * Clamp(ideas.masterOctave, -3, 3), 0, 127);
        e.velocity = 100; e.gate = 100; e.probability = 100; e.tied = b.tie;
        auto voicing = ChordIdeaVoicing(lane, b);
        if (ideas.closeLead && !(b.quality == kMelodyChordCount - 1 && b.customCount > 0)) {
          // Choose a nearby inversion and register, keeping the chord's root identity.
          voicing.lead = false;
          VoiceMelodyChord(result, e, voicing);
          if (havePrevious) {
            MelodyEvent best = e;
            int bestScore = 0x7fffffff;
            const int voices = e.tones;
            for (int inv = 0; inv < voices; ++inv) for (int octave = -2; octave <= 2; ++octave) {
              MelodyEvent candidate = e;
              auto trial = voicing; trial.inversion = inv;
              VoiceMelodyChord(result, candidate, trial);
              int score = abs(inv - voicing.inversion) * 3 + abs(octave) * 4;
              bool valid = true;
              for (int t = 0; t < candidate.tones; ++t) {
                int interval = candidate.intervals[t] + octave * 12;
                int pitch = candidate.pitch + interval;
                if (pitch < 0 || pitch > 127 || interval < -128 || interval > 127) { valid = false; break; }
                candidate.intervals[t] = (signed char)interval;
                int ref = Min((t * Max(1, int(previous.tones) - 1) + Max(1, int(candidate.tones) - 1) / 2) /
                              Max(1, int(candidate.tones) - 1), int(previous.tones) - 1);
                int distance = abs(pitch - (int(previous.pitch) + previous.intervals[ref]));
                score += distance + Max(0, distance - 7) * 2;
              }
              if (valid && score < bestScore) { bestScore = score; best = candidate; }
            }
            e = best;
          }
        } else VoiceMelodyChord(result, e, voicing);
        if (havePrevious && i > 0 && previous.tied && previous.start + previous.length == e.start &&
            ideas.blocks[i - 1].quality == b.quality && ideas.blocks[i - 1].extension == b.extension &&
            previous.pitch == e.pitch && previous.tones == e.tones) {
          memcpy(e.intervals, previous.intervals, sizeof e.intervals);
          e.bass = previous.bass;
        }
        // Keep a chord's independent rhythm when the Ideas builder reapplies
        // a chord at the same sequence position.
        for (int j = 0; j < lane.count; ++j) {
          const auto& old = lane.events[j];
          if (old.tones && old.start == at && !old.locked) {
            e.chordRhythm = old.chordRhythm; e.id = old.id; break;
          }
        }
        previous = e; havePrevious = true;
        if (!result.add(e)) return false;
      }
    }
    at += length;
  }
  lane = result;
  return true;
}

int MelodyPitchRows(const Melody& lane, bool chords, int end, int* pitches) {
  bool occupied[128] = {};
  for (int i = 0; i < lane.count; ++i) {
    const auto& note = lane.events[i];
    if (note.start >= end || (chords && !note.tones) || (!chords && note.hasExpandedNotes)) continue;
    if (chords || !note.tones) occupied[note.pitch] = true;
    for (int t = 0; t < note.tones; ++t)
      occupied[Clamp(int(note.pitch) + note.intervals[t], 0, 127)] = true;
    const int bass = MelodyBassPitch(note);
    if (bass >= 0) occupied[bass] = true;
  }
  int rows = 0;
  for (int pitch = 0; pitch < 128; ++pitch)
    if (!lane.fold || !lane.scale || lane.hasPitch(pitch) || occupied[pitch]) pitches[rows++] = pitch;
  return rows;
}

static bool NameWord(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static MelodyRoot RootFromName(const char* path) {
  MelodyRoot result;
  const char* name = PathFileName(path);
  const char* end = strrchr(name, '.');
  if (!end || end == name) end = name + strlen(name);
  int exact = -1, pitchClass = -1;
  bool conflictingExact = false, conflictingClass = false;
  static const int natural[] = {9, 11, 0, 2, 4, 5, 7};
  for (const char* start = name; start < end; ++start) {
    if (start > name && NameWord(start[-1])) continue;
    const char letter = *start >= 'a' && *start <= 'g' ? *start - ('a' - 'A') : *start;
    if (letter < 'A' || letter > 'G') continue;
    const char* p = start + 1;
    int pitch = natural[letter - 'A'];
    if (p < end && (*p == '#' || *p == 'b')) { pitch += *p == '#' ? 1 : -1; ++p; }
    else if (end - p >= 3 && (unsigned char)p[0] == 0xe2 && (unsigned char)p[1] == 0x99 &&
             ((unsigned char)p[2] == 0xaf || (unsigned char)p[2] == 0xad)) {
      pitch += (unsigned char)p[2] == 0xaf ? 1 : -1;
      p += 3;
    }
    const bool negative = end - p >= 2 && *p == '-' && p[1] >= '0' && p[1] <= '9';
    if (negative) ++p;
    const char* digits = p;
    int octave = 0;
    while (p < end && *p >= '0' && *p <= '9') {
      octave = Min(100, octave * 10 + *p - '0');
      ++p;
    }
    if (p < end && NameWord(*p)) continue; // 'Am' and 'Acid' are words, not root-note tags.
    if (p != digits) {
      if (negative) octave = -octave;
      const int midi = 12 * (octave + 1) + pitch;
      if (midi < 0 || midi > 127) continue;
      if (exact >= 0 && exact != midi) conflictingExact = true;
      exact = midi;
    } else {
      const int pc = SpreadPitchClass(pitch);
      if (pitchClass >= 0 && pitchClass != pc) conflictingClass = true;
      pitchClass = pc;
    }
    start = p - 1;
  }
  if (!conflictingExact) result.filename = exact;
  if (!conflictingClass) result.filenameClass = pitchClass;
  return result;
}

static double AudioRoot(const Sample& sample) {
  if (!sample.ch[0] || sample.frames < 96 || sample.rate < 1000 || sample.rate > 768000) return -1;
  // Decimate for a bounded YIN analysis. Use the stronger stereo channel so a
  // phase-inverted sample does not cancel when estimating its fundamental.
  const int stride = Max(1, (int)(sample.rate / 8000));
  const double rate = sample.rate / stride;
  constexpr int kMaxAnalysis = 40000, kWindow = 1800, kMaxLag = 720;
  float signal[kMaxAnalysis];
  const int count = Min(kMaxAnalysis, sample.frames / stride);
  double energy[2] = {};
  float peak = 0;
  for (int ch = 0; ch < 2; ++ch) {
    const auto* data = sample.ch[ch] ? sample.ch[ch] : sample.ch[0];
    for (int i = 0; i < count; i += 4) {
      const float x = data[i * stride];
      if (!std::isfinite(x)) return -1;
      energy[ch] += x * x;
    }
  }
  const auto* data = energy[1] > energy[0] ? sample.ch[1] : sample.ch[0];
  for (int i = 0; i < count; ++i) {
    double sum = 0;
    for (int j = 0; j < stride; ++j) sum += data[i * stride + j];
    signal[i] = (float)(sum / stride);
    if (!std::isfinite(signal[i])) return -1;
    peak = Max(peak, fabsf(signal[i]));
  }
  if (peak < .0001f) return -1;
  int onset = 0, finish = count;
  while (onset < count && fabsf(signal[onset]) < peak * .08f) ++onset;
  while (finish > onset && fabsf(signal[finish - 1]) < peak * .06f) --finish;
  const int sounding = finish - onset;
  const int skip = Min((int)(.075 * rate), sounding / 5);
  const int length = Min(kWindow, sounding - skip);
  if (length < 96) return -1;
  const int lagMin = Max(3, (int)(rate / 2000));
  const int lagMax = Min(kMaxLag - 2, Min((int)(rate / 26.0), length / 3));
  if (lagMax <= lagMin) return -1;
  const int windows = 1 + Min(5, (sounding - skip - length) / Max(1, length / 3));
  double estimates[6];
  int good = 0;
  for (int w = 0; w < windows; ++w) {
    const int start = onset + skip + w * (sounding - skip - length) / Max(1, windows - 1);
    const float* x = signal + start;
    const int compare = length - lagMax - 1;
    double level = 0, mean = 0;
    for (int j = 0; j < compare; ++j) { level += x[j] * x[j]; mean += x[j]; }
    if (level / compare - (mean / compare) * (mean / compare) < peak * peak * .001) continue;
    double normalized[kMaxLag] = {1};
    double accumulated = 0;
    for (int lag = 1; lag <= lagMax + 1; ++lag) {
      double difference = 0;
      for (int j = 0; j < compare; ++j) {
        const double delta = x[j] - x[j + lag];
        difference += delta * delta;
      }
      accumulated += difference;
      normalized[lag] = accumulated > 1e-12 ? difference * lag / accumulated : 1;
    }
    const double threshold = windows == 1 ? .095 : .16;
    int lag = lagMin;
    while (lag <= lagMax && !(normalized[lag] < threshold && normalized[lag] <= normalized[lag + 1])) ++lag;
    if (lag > lagMax) continue;
    const double a = normalized[lag - 1], b = normalized[lag], c = normalized[lag + 1];
    const double divisor = a - 2 * b + c;
    const double shift = divisor > 1e-12 ? Clamp(.5 * (a - c) / divisor, -.5, .5) : 0;
    const double pitch = 69 + 12 * log2(rate / ((lag + shift) * 440.0));
    if (pitch >= 0 && pitch <= 127) estimates[good++] = pitch;
  }
  if (!good || good * 2 < windows) return -1;
  std::sort(estimates, estimates + good);
  const double middle = estimates[good / 2];
  int stable = 0;
  for (int i = 0; i < good; ++i) if (fabs(estimates[i] - middle) <= .55) ++stable;
  return stable * 2 >= windows && stable * 4 >= good * 3 ? middle : -1;
}

MelodyRoot DetectMelodyRoot(const char* path, const Sample* sample) {
  auto result = RootFromName(path);
  if (sample) {
    const double midi = AudioRoot(*sample);
    if (midi >= 0) result.audio = (int)lround(midi);
  }
  return result;
}

int ExtractBass(const Melody& lane, MelodyEvent* out, int capacity, bool lowest, int octaves, int end) {
  int n = 0;
  for (int i = 0; i < lane.count; ++i) {
    const auto& chord = lane.events[i];
    if (!chord.tones || chord.start < 0 || chord.start >= end) continue;
    if (n >= capacity) return -1;
    int pitch = chord.pitch;
    if (lowest) pitch += *std::min_element(chord.intervals, chord.intervals + chord.tones);
    pitch -= 12 * Clamp(octaves, 0, 3);
    while (pitch < 0) pitch += 12;
    while (pitch > 127) pitch -= 12;
    MelodyEvent note = {};
    note.start = chord.start;
    note.length = Min(chord.length, end - chord.start);
    note.pitch = (u8)pitch;
    note.velocity = chord.velocity; note.probability = chord.probability; note.gate = chord.gate;
    memcpy(note.edits, chord.edits, sizeof note.edits);
    memcpy(note.synthEdits, chord.synthEdits, sizeof note.synthEdits);
    int at = n;
    while (at > 0 && out[at - 1].start > note.start) { out[at] = out[at - 1]; --at; }
    out[at] = note;
    ++n;
  }
  return n;
}

int CopyEditableChordPhrase(const Melody& lane, MelodyEvent* out, int capacity, int end) {
  int count = 0;
  for (int i = 0; i < lane.count; ++i) {
    const auto& chord = lane.events[i];
    if (!chord.tones || chord.start < 0 || chord.start >= end) continue;
    if (count >= capacity) return -1;
    auto& copy = out[count++];
    copy = chord;
    copy.id = 0;
    copy.locked = 0;
    // The destination owns its chord definitions, without any rendered siblings.
    copy.hasExpandedNotes = copy.expandedNote = false;
  }
  return count;
}

int CopyMelodyPhrase(const Melody& lane, int fromView, int toView, MelodyEvent* out, int capacity, int end) {
  int count = 0;
  auto emit = [&](MelodyEvent note) {
    if (count >= Min(capacity, kMelodyEvents)) return false;
    note.id = 0; note.locked = 0;
    note.hasExpandedNotes = note.expandedNote = false;
    note.rhythmBypass = true;
    out[count++] = note;
    return true;
  };
  for (int i = 0; i < lane.count; ++i) {
    const auto& e = lane.events[i];
    if (bool(e.tones) != (fromView == 2) || e.start < 0 || e.start >= end ||
        (e.tones && MelodyTieContinuation(lane, e))) continue;
    const auto& rhythm = e.tones ? ChordRhythm(lane, e) : lane.rhythm[0];
    const MelodyRhythm bypass = {};
    RhythmSlices slices(e.rhythmBypass ? bypass : rhythm, e.start, Min(end, e.start + MelodyTiedTicks(lane, e)),
                        0, end, e.tones && e.chordRhythm.steps ? e.start : 0);
    int a, b;
    while (slices.next(a, b)) {
      MelodyEvent shaped = e;
      shaped.start = a; shaped.length = b - a; shaped.gate = 100; shaped.tied = false;
      ShapeRhythmEvent(lane, shaped, rhythm, slices.lastCell);
      shaped.chordRhythm = {};
      if (e.tones && toView == 1) {
        MelodyTones tones(shaped, false, b - a, 0, end);
        MelodyTone tone;
        while (tones.next(tone)) {
          int repeats = Clamp(e.editValue(LANE_REPEAT), 1, Max(1, tone.end - tone.start));
          for (int r = 0; r < repeats; ++r) {
            MelodyEvent note = shaped;
            note.start = tone.start + (tone.end - tone.start) * r / repeats;
            note.length = (tone.end - tone.start) * (r + 1) / repeats - (note.start - tone.start);
            note.pitch = Clamp(tone.pitch, 0, 127); note.velocity = tone.velocity;
            note.tones = note.bass = note.arpBass = 0; note.arp = {};
            note.scaleDegrees = false; note.setEditValue(LANE_REPEAT, 1);
            if (note.length > 0 && !emit(note)) return -1;
          }
        }
      } else if (!emit(shaped)) return -1;
    }
  }
  if (fromView != 1 || toView != 2) return count;
  // Group notes with matching timing into editable custom chords.
  bool consumed[kMelodyEvents] = {};
  int written = 0;
  for (int i = 0; i < count; ++i) {
    if (consumed[i]) continue;
    auto chord = out[i];
    int pitches[kMelodyTones], voices = 0;
    for (int j = i; j < count; ++j) {
      const auto& note = out[j];
      if (consumed[j] || note.start != chord.start || note.length != chord.length) continue;
      bool duplicate = false;
      for (int t = 0; t < voices; ++t) duplicate |= pitches[t] == note.pitch;
      if (!duplicate && voices == kMelodyTones) continue;
      if (!duplicate) pitches[voices++] = note.pitch;
      consumed[j] = true;
    }
    std::sort(pitches, pitches + voices);
    chord.pitch = pitches[0]; chord.tones = voices; chord.quality = kMelodyChordCount - 1;
    chord.customCount = chord.voiceCount = voices;
    chord.inversion = chord.spread = chord.scaleDegrees = chord.voiceLead = 0;
    for (int t = 0; t < voices; ++t) chord.intervals[t] = chord.custom[t] = pitches[t] - pitches[0];
    out[written++] = chord;
  }
  return written;
}

int ExtractRhythmicBass(const Melody& lane, MelodyEvent* out, int capacity, bool lowest, int octaves, int end, bool sustained) {
  MelodyEvent chords[kMelodyEvents];
  int count = 0;
  if (sustained) {
    for (int i = 0; i < lane.count; ++i) {
      const auto& e = lane.events[i];
      if (!e.tones || e.start >= end || MelodyTieContinuation(lane, e)) continue;
      if (count >= kMelodyEvents) return -1;
      chords[count] = e;
      chords[count].length = Min(end - e.start, MelodyTiedTicks(lane, e));
      chords[count++].gate = 100;
    }
  } else {
    count = CopyMelodyPhrase(lane, 2, 2, chords, kMelodyEvents, end);
    if (count < 0) return -1;
  }
  Melody materialized = {};
  for (int i = 0; i < count; ++i) materialized.events[materialized.count++] = chords[i];
  count = ExtractBass(materialized, out, capacity, lowest, octaves, end);
  for (int i = 0; i < count; ++i) { out[i].gate = 100; out[i].rhythmBypass = true; }
  return count;
}


// Materialize the non-destructive grid for tools that require a note list.
bool ApplyMelodyRhythm(Melody& lane, int kind, int end) {
  kind = Clamp(kind, 0, 1);
  Melody result = lane;
  result.count = 0;
  result.rhythm[kind] = {};
  for (int i = 0; i < lane.count; ++i) {
    const auto& e = lane.events[i];
    if (bool(e.tones) != bool(kind) || e.locked || e.rhythmBypass || e.start >= end) {
      if (!result.add(e)) return false;
      continue;
    }
    const auto& rhythm = e.tones ? ChordRhythm(lane, e) : lane.rhythm[0];
    if (!rhythm.enabled || !rhythm.steps) {
      if (!result.add(e)) return false;
      continue;
    }
    RhythmSlices slices(rhythm, e.start, Min(end, e.start + MelodyTiedTicks(lane, e)), 0, end,
                        e.tones && e.chordRhythm.steps ? e.start : 0);
    int a, b;
    while (slices.next(a, b)) {
      MelodyEvent shaped = e;
      shaped.id = 0; shaped.start = a; shaped.length = b - a; shaped.gate = 100;
      ShapeRhythmEvent(lane, shaped, rhythm, slices.lastCell);
      shaped.tied = false; shaped.chordRhythm = {};
      if (!result.add(shaped)) return false;
    }
  }
  lane = result;
  return true;
}

// Versioned, platform-independent chord-ideas files and project slots.
Str EncodeChordIdeasPreset(const ChordIdeasPreset& p) {
  const auto& c = p.ideas;
  const auto& v = p.voicing;
  Str s = Str::fmt("3 %d %d %d %d %d %d %d %d %d %d %d %u %d %d %u %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
    p.key, p.scale, c.count, c.rate, c.movement, c.movementVariation, c.restAmount, c.chordCount,
    c.voicingVariation, c.style, c.masterOctave, c.seed, c.closeLead, c.noRepeat, c.qualityPool,
    v.quality, v.inversion, v.spread, v.voices, v.strum, v.dynamics, v.lead, v.scaleDegrees,
    v.customCount, int(v.bass), int(v.arpBass), int(v.arp.mode), int(v.arp.rate), int(v.arp.octaves), int(v.arp.gate));
  s += Str::fmt(" %d %d", int(v.arp.gateVariation), int(v.arp.keepBass)).c();
  for (int t = 0; t < kMelodyTones; ++t) s += Str::fmt(" %d", int(v.custom[t])).c();
  for (int i = 0; i < Clamp(c.count, 0, kChordIdeaBlocks); ++i) {
    const auto& b = c.blocks[i];
    s += Str::fmt(" %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
      b.length, b.pitch, b.quality, b.rest, b.locked, b.degree, b.octave, b.inversion,
      b.spread, b.voices, b.bass, b.lead, b.voiced, b.extension, b.strum, b.tie, b.customCount, 0).c();
    for (int t = 0; t < kMelodyTones; ++t) s += Str::fmt(" %d", int(b.custom[t])).c();
  }
  return s;
}

bool DecodeChordIdeasPreset(const char* text, ChordIdeasPreset& out) {
  if (!text) return false;
  const char* p = text;
  bool ok = true;
  auto number = [&](long lo, long hi) -> long {
    while (*p == ' ' || *p == '\t') ++p;
    char* end = nullptr;
    long n = strtol(p, &end, 10);
    if (end == p || n < lo || n > hi) { ok = false; return 0; }
    p = end;
    return n;
  };
  const int version = (int)number(1, 3);
  ChordIdeasPreset tmp = {};
  auto& c = tmp.ideas; auto& v = tmp.voicing;
  tmp.key = number(0, 11); tmp.scale = number(0, kSpreadScaleCount - 1);
  c.count = number(1, kChordIdeaBlocks); c.rate = number(1, kMelodyMaxTicks);
  c.movement = number(0, 12); c.movementVariation = number(0, 12); c.restAmount = number(0, 100);
  c.chordCount = number(1, kChordIdeaBlocks); c.voicingVariation = number(0, 100);
  c.style = number(0, kChordStylesCount - 1); c.masterOctave = number(-3, 3);
  c.seed = (u32)number(0, 4294967295L); c.closeLead = number(0, 1); c.initialized = 1;
  if (version >= 2) c.noRepeat = (int)number(0, 1);
  if (version >= 3) c.qualityPool = (u32)number(0, 0x7ffff);
  v.quality = number(0, kMelodyChordCount - 1); v.inversion = number(0, 8);
  v.spread = number(0, 16); v.voices = number(0, kMelodyTones); v.strum = number(-32768, 32767);
  v.dynamics = number(-127, 127); v.lead = number(0, 1); v.scaleDegrees = number(0, 1);
  v.customCount = number(0, kMelodyTones); v.bass = number(0, 2); v.arpBass = number(0, 2);
  v.arp.mode = number(0, ARP_MODES - 1); v.arp.rate = number(0, kArpRates - 1);
  v.arp.octaves = number(0, 8); v.arp.gate = number(0, 100);
  v.arp.gateVariation = number(0, 100); v.arp.keepBass = number(0, 1);
  for (int t = 0; t < kMelodyTones; ++t) v.custom[t] = number(-128, 127);
  for (int i = 0; i < c.count && ok; ++i) {
    auto& b = c.blocks[i];
    b.length = number(1, kMelodyMaxTicks); b.pitch = number(0, 127);
    b.quality = number(0, kMelodyChordCount - 1); b.rest = number(0, 1); b.locked = number(0, 1);
    b.degree = number(-1, 127); b.octave = number(-2, 10); b.inversion = number(0, 8);
    b.spread = number(0, 16); b.voices = number(0, kMelodyTones); b.bass = number(0, 2);
    b.lead = number(0, 1); b.voiced = number(0, 1); b.extension = number(0, 5);
    b.strum = number(-32768, 32767); b.tie = number(0, 1); b.customCount = number(0, kMelodyTones);
    number(0, 0);
    for (int t = 0; t < kMelodyTones; ++t) b.custom[t] = number(-128, 127);
  }
  while (*p == ' ' || *p == '\r' || *p == '\n') ++p;
  if (!ok || *p) return false;
  out = tmp;
  return true;
}
