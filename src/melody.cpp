#include "melody.h"
#include "engine.h"
#include <algorithm>
#include <cmath>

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
void VoiceMelodyChord(const Melody& lane, MelodyEvent& event, const MelodyVoicing& voicing) {
  const int quality = Clamp(voicing.quality, 0, kMelodyChordCount - 1);
  event.quality = (u8)quality;
  event.inversion = (u8)Clamp(voicing.inversion, 0, kMelodyTones - 1);
  event.spread = (u8)Clamp(voicing.spread, 0, 2);
  event.voiceCount = (u8)Clamp(voicing.voices, 0, kMelodyTones);
  event.velocitySpread = (u8)Clamp(voicing.dynamics, 0, 40);
  event.voiceLead = voicing.lead;
  event.customCount = (u8)Clamp(voicing.customCount, 1, kMelodyTones);
  memcpy(event.custom, voicing.custom, sizeof event.custom);
  event.strum = (short)Clamp(voicing.strum, -240, 240);
  int offsets[kMelodyTones] = {};
  int count = 0;
  if (quality == kMelodyChordCount - 2) {
    event.pitch = (u8)lane.nearestPitch(event.pitch);
    count = Clamp(voicing.voices ? voicing.voices : 3, 1, kMelodyTones);
    const auto& scale = kSpreadScales[Clamp(lane.scale, 0, kSpreadScaleCount - 1)];
    int degree = 0;
    while (degree + 1 < scale.count && scale.semitones[degree] != SpreadPitchClass(event.pitch - lane.key))
      ++degree;
    for (int i = 0; i < count; ++i) offsets[i] = SpreadInterval(scale, degree + i * 2) - scale.semitones[degree];
  } else {
    const auto& chord = kMelodyChords[quality];
    const bool custom = quality == kMelodyChordCount - 1;
    const int base = custom ? Clamp(voicing.customCount, 1, kMelodyTones) : chord.count;
    count = Clamp(voicing.voices ? voicing.voices : base, 1, kMelodyTones);
    for (int i = 0; i < count; ++i)
      offsets[i] = (custom ? voicing.custom[i % base] : chord.intervals[i % base]) + 12 * (i / base);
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
int MelodyToneStart(const MelodyEvent& e, int tone) {
  if (!e.tones) return e.start;
  return e.start + (e.strum < 0 ? int(e.tones) - 1 - tone : tone) * abs(e.strum);
}
int MelodyGateTicks(const MelodyEvent& e) { return Max(1, e.length * int(e.gate) / 100); }
static bool MelodyTies(const MelodyEvent& before, const MelodyEvent& after) {
  return !before.tones && !after.tones && before.tied && before.pitch == after.pitch &&
         before.start + before.length == after.start;
}
bool MelodyTieContinuation(const Melody& lane, const MelodyEvent& e) {
  if (e.tones) return false;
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
  if (!chord.tones || lane.count - 1 + chord.tones > kMelodyEvents) return false;
  lane.erase(index);
  for (int i = 0; i < chord.tones; ++i) {
    MelodyEvent note = chord;
    note.id = 0;
    note.tones = note.tied = 0;
    note.start = MelodyToneStart(chord, i);
    if (note.start >= end || note.start >= chord.start + chord.length) continue;
    note.length = Min(end, chord.start + MelodyGateTicks(chord)) - note.start;
    note.pitch = (u8)(chord.pitch + chord.intervals[i]);
    note.velocity = (u8)Clamp(int(chord.velocity) + chord.dynamics[i], 1, 127);
    note.gate = 100;
    if (note.length > 0) lane.add(note);
  }
  return true;
}
void GenerateMelody(Melody& lane, const MelodyGeneration& s, int end, int grid, int barTicks) {
  grid = Max(1, grid);
  end = Min(end, Clamp(s.bars, 1, 32) * Clamp(barTicks, 1, kMelodyMaxTicks));
  if (end < 1) return;
  int pitches[128], count = 0;
  const int lo = Clamp(Min(s.low, s.high), 0, 127), hi = Clamp(Max(s.low, s.high), 0, 127);
  for (int pitch = lo; pitch <= hi; ++pitch) if (lane.hasPitch(pitch)) pitches[count++] = pitch;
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
      if (!e.tones && e.start <= t && e.start + MelodyGateTicks(e) > t) occupied = true;
    }
    int density = s.density;
    if (beat) density += (s.profile == 6 ? 65 : s.syncopation) / 2 - 15;
    else if (s.profile == 0) density += 20;
    if (occupied || roll(100) >= Clamp(density, 0, 100)) continue;
    const int jump = roll(100) < s.movement ? 1 : 2 + roll(1 + s.complexity / 18);
    walk = Clamp(walk + (roll(2) ? jump : -jump), 0, count - 1);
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
    int length = Min(end - t, grid * (1 + roll(1 + s.noteLength / 18)));
    for (int i = 0; i < lane.count; ++i)
      if (!lane.events[i].tones && lane.events[i].start > t) length = Min(length, lane.events[i].start - t);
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

int MelodyPitchRows(const Melody& lane, bool chords, int end, int* pitches) {
  bool occupied[128] = {};
  for (int i = 0; i < lane.count; ++i) {
    const auto& note = lane.events[i];
    if ((note.tones != 0) != chords || note.start >= end) continue;
    occupied[note.pitch] = true;
    if (chords) for (int t = 0; t < note.tones; ++t)
      occupied[Clamp(int(note.pitch) + note.intervals[t], 0, 127)] = true;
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
