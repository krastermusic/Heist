#include "seq.h"

const char* const kResNames[RES_COUNT] = {"1/8", "1/16", "1/32", "1/8T", "1/16T", "1/32T", "1", "1T", "1/2", "1/2T", "1/4", "1/4T", "1/64", "1/64T"};
const int kResMenu[RES_COUNT] = {RES_1, RES_1T, RES_2, RES_2T, RES_4, RES_4T, RES_8, RES_8T, RES_16, RES_16T, RES_32, RES_32T, RES_64, RES_64T};

const char* const kTempoModNames[kTempoMods] = {"1 / 4", "1 / 3", "1 / 2", "2 / 3", "3 / 4", "1 / 1", "4 / 3", "3 / 2", "2 / 1", "3 / 1", "4 / 1"};
const double kTempoModRatio[kTempoMods] = {0.25, 1.0 / 3, 0.5, 2.0 / 3, 0.75, 1, 4.0 / 3, 1.5, 2, 3, 4};

// the classic graph types, ranges as measured in the demo (pitch, shift, repeats...) or its tooltips
const LaneInfo kLanes[LANE_COUNT] = {
    {"No graph", "", 0, 0, 0, false, LK_INT},
    {"Velocity", "v", 1, 127, 127, false, LK_INT},
    {"Pan", "n", -100, 100, 0, true, LK_PAN},
    {"Repeats", "r", 1, 8, 1, false, LK_REP},
    {"Shift", "sh", -100, 100, 0, true, LK_SHIFT},
    {"Reverse", "rv", 0, 1, 0, false, LK_REV},
    {"Octave", "oc", -4, 4, 0, true, LK_OCT},
    {"Coarse Pitch", "cp", -12, 12, 0, true, LK_SEMI},
    {"Fine Pitch", "fp", -100, 100, 0, true, LK_CENT},
    {"Filter Cutoff", "fc", -100, 100, 0, true, LK_SPCT},
    {"Filter Resonance", "fr", -100, 100, 0, true, LK_SPCT},
    {"Filter Type", "ft", 0, 3, 0, false, LK_FTYPE},
    {"Filter Drive", "fd", -100, 100, 0, true, LK_SPCT},
    {"Start Point", "s", -100, 100, 0, true, LK_SPCT},
    {"Force Layer", "fl", 0, 8, 0, false, LK_FORCE},
    {"Probability", "b", 0, 100, 100, false, LK_PCT},
    {"Loop Start", "ls", -100, 100, 0, true, LK_SPCT},
    {"Loop End", "le", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Attack", "aa", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Decay", "ad", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Sustain", "as", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Hold", "ah", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Release", "ar", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Attack Curve", "aac", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Decay Curve", "adc", -100, 100, 0, true, LK_SPCT},
    {"Amp Env Release Curve", "arc", -100, 100, 0, true, LK_SPCT},
    {"Send 1", "sd1", -100, 100, 0, true, LK_SPCT},
    {"Send 2", "sd2", -100, 100, 0, true, LK_SPCT},
    {"Send 3", "sd3", -100, 100, 0, true, LK_SPCT},
    {"Send 4", "sd4", -100, 100, 0, true, LK_SPCT},
    {"Free Env Attack", "fea", -100, 100, 0, true, LK_SPCT},
    {"Free Env Decay", "fed", -100, 100, 0, true, LK_SPCT},
    {"Free Env Sustain", "fes", -100, 100, 0, true, LK_SPCT},
    {"Free Env Hold", "feh", -100, 100, 0, true, LK_SPCT},
    {"Free Env Release", "fer", -100, 100, 0, true, LK_SPCT},
    {"Free Env Attack Curve", "feac", -100, 100, 0, true, LK_SPCT},
    {"Free Env Decay Curve", "fedc", -100, 100, 0, true, LK_SPCT},
    {"Free Env Release Curve", "ferc", -100, 100, 0, true, LK_SPCT},
    // 9.29: Pad FX 1-6, a graph per parameter (keys x<slot><a..l = knobs 1-12, m = Mix>; before 9.29 "px1".."px6", one each)
#define PFXL(n, c) {"Pad FX " #n, "x" #n #c, -100, 100, 0, true, LK_SPCT}
#define PFXS(n) PFXL(n, a), PFXL(n, b), PFXL(n, c), PFXL(n, d), PFXL(n, e), PFXL(n, f), PFXL(n, g), PFXL(n, h), PFXL(n, i), PFXL(n, j), \
                PFXL(n, k), PFXL(n, l), PFXL(n, m)
    PFXS(1), PFXS(2), PFXS(3), PFXS(4), PFXS(5), PFXS(6),
#undef PFXS
#undef PFXL
#define SYNTH_LANE(id, title) {"Synth " title, "sy" #id, -100, 100, 0, true, LK_SPCT}
    SYNTH_LANE(0, "Pitch"),
    SYNTH_LANE(1, "Fine"),
    SYNTH_LANE(2, "Shape"),
    SYNTH_LANE(3, "Pulse width"),
    SYNTH_LANE(4, "Hard sync"),
    SYNTH_LANE(5, "FM"),
    SYNTH_LANE(6, "Phase"),
    SYNTH_LANE(7, "Spectrum"),
    SYNTH_LANE(8, "Peak"),
    SYNTH_LANE(9, "Roll"),
    SYNTH_LANE(10, "Space"),
    SYNTH_LANE(11, "Partial decay"),
    SYNTH_LANE(12, "Cloud"),
    SYNTH_LANE(13, "Noise"),
    SYNTH_LANE(14, "Sub"),
    SYNTH_LANE(15, "Sub octave"),
    SYNTH_LANE(16, "Noise tone"),
    SYNTH_LANE(17, "Noise width"),
    SYNTH_LANE(18, "Stereo"),
    SYNTH_LANE(19, "Pre model"),
    SYNTH_LANE(20, "Pre drive"),
    SYNTH_LANE(21, "Filter model"),
    SYNTH_LANE(22, "Response"),
    SYNTH_LANE(23, "Cutoff"),
    SYNTH_LANE(24, "Resonance"),
    SYNTH_LANE(25, "Filter drive"),
    SYNTH_LANE(26, "Post model"),
    SYNTH_LANE(27, "Post drive"),
    SYNTH_LANE(28, "Amp attack"),
    SYNTH_LANE(29, "Amp hold"),
    SYNTH_LANE(30, "Amp decay"),
    SYNTH_LANE(31, "Amp curve"),
    SYNTH_LANE(32, "Amp velocity"),
    SYNTH_LANE(33, "Fast attack"),
    SYNTH_LANE(34, "Fast hold"),
    SYNTH_LANE(35, "Fast decay"),
    SYNTH_LANE(36, "Fast curve"),
    SYNTH_LANE(37, "Fast velocity"),
    SYNTH_LANE(38, "Slow attack"),
    SYNTH_LANE(39, "Slow hold"),
    SYNTH_LANE(40, "Slow decay"),
    SYNTH_LANE(41, "Slow curve"),
    SYNTH_LANE(42, "Slow velocity"),
    SYNTH_LANE(43, "LFO 1 rate"),
    SYNTH_LANE(44, "LFO 1 wave"),
    SYNTH_LANE(45, "LFO 1 phase"),
    SYNTH_LANE(46, "LFO 1 sync"),
    SYNTH_LANE(47, "LFO 1 free"),
    SYNTH_LANE(48, "LFO 1 unipolar"),
    SYNTH_LANE(49, "LFO 2 rate"),
    SYNTH_LANE(50, "LFO 2 wave"),
    SYNTH_LANE(51, "LFO 2 phase"),
    SYNTH_LANE(52, "LFO 2 sync"),
    SYNTH_LANE(53, "LFO 2 free"),
    SYNTH_LANE(54, "LFO 2 unipolar"),
    SYNTH_LANE(55, "S&H rate"),
    SYNTH_LANE(56, "S&H slew"),
    SYNTH_LANE(57, "S&H sync"),
    SYNTH_LANE(58, "Repeats"),
    SYNTH_LANE(59, "Interval"),
    SYNTH_LANE(60, "level"),
    SYNTH_LANE(61, "pan"),
    SYNTH_LANE(63, "Oversampling"),
    SYNTH_LANE(64, "Partial 1 pitch"),
    SYNTH_LANE(65, "Partial 2 pitch"),
    SYNTH_LANE(66, "Partial 3 pitch"),
    SYNTH_LANE(67, "Partial 4 pitch"),
    SYNTH_LANE(68, "Partial 5 pitch"),
    SYNTH_LANE(69, "Partial 6 pitch"),
    SYNTH_LANE(70, "Partial 7 pitch"),
    SYNTH_LANE(71, "Partial 8 pitch"),
    SYNTH_LANE(72, "Partial 1 level"),
    SYNTH_LANE(73, "Partial 2 level"),
    SYNTH_LANE(74, "Partial 3 level"),
    SYNTH_LANE(75, "Partial 4 level"),
    SYNTH_LANE(76, "Partial 5 level"),
    SYNTH_LANE(77, "Partial 6 level"),
    SYNTH_LANE(78, "Partial 7 level"),
    SYNTH_LANE(79, "Partial 8 level"),
    SYNTH_LANE(80, "Partial 1 damping"),
    SYNTH_LANE(81, "Partial 2 damping"),
    SYNTH_LANE(82, "Partial 3 damping"),
    SYNTH_LANE(83, "Partial 4 damping"),
    SYNTH_LANE(84, "Partial 5 damping"),
    SYNTH_LANE(85, "Partial 6 damping"),
    SYNTH_LANE(86, "Partial 7 damping"),
    SYNTH_LANE(87, "Partial 8 damping"),
    SYNTH_LANE(88, "Partial 1 phase"),
    SYNTH_LANE(89, "Partial 2 phase"),
    SYNTH_LANE(90, "Partial 3 phase"),
    SYNTH_LANE(91, "Partial 4 phase"),
    SYNTH_LANE(92, "Partial 5 phase"),
    SYNTH_LANE(93, "Partial 6 phase"),
    SYNTH_LANE(94, "Partial 7 phase"),
    SYNTH_LANE(95, "Partial 8 phase"),
#undef SYNTH_LANE
};

// 9.21: graphs as MIDI CCs. The sound controllers where there is one (pan 10, cutoff 74, resonance 71, attack 73,
// release 72), the rest on CC numbers the MIDI spec leaves undefined (20-31, 102-119, 85-90, 14, 15, 3, 9)
int LaneCC(int lane) {
  static int table[LANE_COUNT];
  static bool built = false;
  if (!built) {
    static const int freeCC[] = {20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 102, 103, 104, 105, 106, 107, 108, 109, 110,
                                 111, 112, 113, 114, 115, 116, 117, 118, 119, 85, 86, 87, 89, 90, 14, 15, 3, 9};
    int k = 0;
    for (int l = 0; l < LANE_COUNT; l++) {
      int cc = -1;
      if (l == LANE_PAN) cc = 10;
      else if (l == LANE_CUTOFF) cc = 74;
      else if (l == LANE_RESO) cc = 71;
      else if (l == LANE_AATK) cc = 73;
      else if (l == LANE_AREL) cc = 72;
      else if (l > LANE_VEL && k < (int)(sizeof freeCC / sizeof freeCC[0])) cc = freeCC[k++];
      table[l] = cc;
    }
    built = true;
  }
  return lane > LANE_VEL && lane < LANE_COUNT ? table[lane] : -1;
}
int LaneToCC(int lane, int v) {
  const LaneInfo& L = kLanes[Clamp(lane, 0, LANE_COUNT - 1)];
  if (L.mx <= L.mn) return 0;
  if (L.bipolar && L.mn == -L.mx) return Clamp((int)lround(64 + v * (v > 0 ? 63.0 : 64.0) / L.mx), 0, 127);   // the middle is 64
  return Clamp((int)lround((v - L.mn) * 127.0 / (L.mx - L.mn)), 0, 127);
}
int LaneFromCC(int lane, int cc) {
  const LaneInfo& L = kLanes[Clamp(lane, 0, LANE_COUNT - 1)];
  if (L.mx <= L.mn) return L.def;
  if (L.bipolar && L.mn == -L.mx) return Clamp((int)lround((cc - 64) * L.mx / (cc > 64 ? 63.0 : 64.0)), L.mn, L.mx);
  return Clamp((int)lround(L.mn + cc * (L.mx - L.mn) / 127.0), L.mn, L.mx);
}

void FormatLane(int lane, int v, char* o) {
  switch (lane > 0 && lane < LANE_COUNT ? kLanes[lane].kind : LK_INT) {
    case LK_PAN: if (v == 0) strcpy(o, "C"); else sprintf(o, "%d%% %s", v < 0 ? -v : v, v < 0 ? "L" : "R"); break;
    case LK_SPCT: sprintf(o, "%c%d%%", v < 0 ? '-' : '+', v < 0 ? -v : v); break;
    case LK_PCT: sprintf(o, "%d%%", v); break;
    case LK_SEMI: sprintf(o, "%c%d st", v < 0 ? '-' : '+', v < 0 ? -v : v); break;
    case LK_OCT: sprintf(o, "%c%d oct", v < 0 ? '-' : '+', v < 0 ? -v : v); break;
    case LK_CENT: sprintf(o, "%c%d cents", v < 0 ? '-' : '+', v < 0 ? -v : v); break;
    case LK_REP: sprintf(o, "%d repeats", v); break;
    case LK_SHIFT: sprintf(o, "%c%d.%02d step", v < 0 ? '-' : '+', (v < 0 ? -v : v) / 100, (v < 0 ? -v : v) % 100); break;
    case LK_REV: strcpy(o, v ? "Reverse" : "Forward"); break;
    case LK_FTYPE: { static const char* t[4] = {"As layer", "LPF 2 pole", "HPF 2 pole", "BPF 2 pole"}; strcpy(o, t[Clamp(v, 0, 3)]); } break;
    case LK_FORCE: if (v <= 0) strcpy(o, "Off"); else sprintf(o, "Layer %d", v); break;
    default: sprintf(o, "%d", v); break;
  }
}

void Pattern::clear() {
  AtomicStore(&link, 0);
  melody = {};
  clearDrumSteps();
}

void Pattern::clearDrumSteps() {
  memset(stepGraphs, 0, sizeof stepGraphs);
  for (int r = 0; r < kRows; r++) clearRow(r), trackLen[r] = 0;
  muteLo = muteHi = soloLo = soloHi = 0;
  locked = false;
  lockLo = lockHi = 0;
  name[0] = 0;
}

void Pattern::clearRow(int r) {
  for (int s = 0; s < kMaxSteps; s++) vel[r][s] = 0, dur[r][s] = 0;
  for (int ln = LANE_VEL + 1; ln < LANE_PFX1; ln++) memset(gx[ln][r], 0, kMaxSteps);   // (the defaults)
  for (int ln = 0; ln < LANE_COUNT; ln++) variance[r][ln] = 0;
  clearSparseRow(r);
}

void Pattern::removeMutedTracks() {
  for (int r = 0; r < kRows; ++r) if (muted(r)) clearRow(r);
  if (melody.count && muted(Clamp(melody.source, 0, kRows - 1))) melody.count = 0;
  muteLo = muteHi = 0;
}

void Pattern::copyRowFrom(const Pattern& o, int r) {
  clearRow(r);
  for (int st = 0; st < kMaxSteps; st++) { vel[r][st] = o.vel[r][st]; dur[r][st] = o.dur[r][st]; }
  for (int ln = LANE_VEL + 1; ln < LANE_PFX1; ln++)
    for (int st = 0; st < kMaxSteps; st++) gx[ln][r][st] = o.gx[ln][r][st];
  for (int ln = 0; ln < LANE_COUNT; ln++) variance[r][ln] = o.variance[r][ln];
  trackLen[r] = o.trackLen[r];
  for (const StepGraph& q : o.stepGraphs)
    if (q.lane && q.row == r)
      if (auto* values = sparseRow(LANE_PFX1 + q.lane - 1, r, true))
        memcpy(values, q.v, sizeof q.v);
  if (r < 32) lockLo = (lockLo & ~(1u << r)) | (o.lockLo & (1u << r));
  else lockHi = (lockHi & ~(1u << (r - 32))) | (o.lockHi & (1u << (r - 32)));
}

const signed char* Pattern::sparseRow(int lane, int r) const {
  if (lane < LANE_PFX1 || lane >= LANE_COUNT) return nullptr;
  const u8 key = (u8)(1 + lane - LANE_PFX1);
  const int begin = IsSynthLane(lane) ? kPfxGraphs : 0;
  const int end = IsSynthLane(lane) ? kPfxGraphs + kSynthGraphs : kPfxGraphs;
  for (int i = begin; i < end; ++i) {
    const auto& graph = stepGraphs[i];
    if (graph.lane == key && graph.row == r) return graph.v;
  }
  return nullptr;
}
signed char* Pattern::sparseRow(int lane, int r, bool make) {
  auto* row = const_cast<signed char*>(static_cast<const Pattern*>(this)->sparseRow(lane, r));
  if (row || !make || lane < LANE_PFX1 || lane >= LANE_COUNT) return row;
  const int begin = IsSynthLane(lane) ? kPfxGraphs : 0;
  const int end = IsSynthLane(lane) ? kPfxGraphs + kSynthGraphs : kPfxGraphs;
  for (int i = begin; i < end; ++i) {
    auto& graph = stepGraphs[i];
    if (graph.lane) continue;
    graph.lane = (u8)(1 + lane - LANE_PFX1);
    graph.row = (u8)r;
    memset(graph.v, 0, sizeof graph.v);
    return graph.v;
  }
  return nullptr;
}
void Pattern::clearSparseRow(int r) {
  for (auto& graph : stepGraphs) if (graph.lane && graph.row == r) graph.lane = 0;
}
// 9.74 (as designed): Remix mode keeps one pad per step while editing - a new event at step s takes it from the other
// tracks (an event starting there is cleared, or starts a step later when it is long; a long one running over it ends
// there). 9.98: here, so recording and the pad mode's steps follow it too (the playback no longer filters)
void Pattern::remixClaim(int pad, int s) {
  if (!remix || s < 0 || s >= kMaxSteps) return;
  for (int r = 0; r < kRows; r++) {
    if (r == pad || trackLocked(r)) continue;
    if (vel[r][s]) {
      int d = dur[r][s];
      if (d > 16 && s + 1 < kMaxSteps && !vel[r][s + 1]) {
        vel[r][s + 1] = vel[r][s];
        dur[r][s + 1] = (u16)(d - 16 == 16 ? 0 : d - 16);
      }
      vel[r][s] = 0;
      dur[r][s] = 0;
      for (int ln = LANE_VEL + 1; ln < LANE_PFX1; ln++) gx[ln][r][s] = 0;   // (the default)
      for (StepGraph& q : stepGraphs) if (q.lane && q.row == r) q.v[s] = 0;
    }
    for (int k = s - 1; k >= 0; k--) {
      if (!vel[r][k]) continue;
      if (dur[r][k] && k * 16 + dur[r][k] > s * 16) dur[r][k] = (u16)((s - k) * 16 == 16 ? 0 : (s - k) * 16);
      break;
    }
  }
}
void Pattern::clearPfx(int r, int slot) {
  for (int i = 0; i < kPfxGraphs; ++i) {
    auto& q = stepGraphs[i];
    if (q.lane && q.row == r && (slot < 0 || PfxLaneSlot(LANE_PFX1 + q.lane - 1) == slot)) q.lane = 0;
  }
}

int Pattern::get(int lane, int r, int s) const {
  if (lane == LANE_VEL) return vel[r][s];
  if (lane <= LANE_NONE || lane >= LANE_COUNT) return 0;
  if (lane >= LANE_PFX1) { const signed char* v = sparseRow(lane, r); return v ? v[s] : 0; }
  return gv(lane, r, s);
}

void Pattern::set(int lane, int r, int s, int v) {
  if (lane <= LANE_NONE || lane >= LANE_COUNT) return;
  v = Clamp(v, kLanes[lane].mn, kLanes[lane].mx);
  if (lane == LANE_VEL) vel[r][s] = (u8)v;
  else if (lane >= LANE_PFX1) {
    signed char* row = sparseRow(lane, r, v != 0);
    if (!row) return;
    row[s] = (signed char)v;
    if (!v) {   // all back at 0: the entry is freed
      bool any = false;
      for (int k = 0; k < kMaxSteps; k++) any |= row[k] != 0;
      if (!any) for (StepGraph& q : stepGraphs) if (q.v == row) q.lane = 0;
    }
  } else gs(lane, r, s, v);
}

void Pattern::swapRows(int a, int b) {
  for (int s = 0; s < kMaxSteps; s++) {
    Swap(vel[a][s], vel[b][s]);
    Swap(dur[a][s], dur[b][s]);
    for (int ln = LANE_VEL + 1; ln < LANE_PFX1; ln++) Swap(gx[ln][a][s], gx[ln][b][s]);
  }
  for (StepGraph& q : stepGraphs)
    if (q.lane && (q.row == a || q.row == b)) q.row = (u8)(q.row == a ? b : a);
  for (int ln = 0; ln < LANE_COUNT; ln++) Swap(variance[a][ln], variance[b][ln]);
  Swap(trackLen[a], trackLen[b]);
  auto swapBit = [&](u32& lo, u32& hi) {
    bool ba = a < 32 ? (lo >> a) & 1 : (hi >> (a - 32)) & 1, bb = b < 32 ? (lo >> b) & 1 : (hi >> (b - 32)) & 1;
    auto setb = [&](int k, bool v) { u32& w = k < 32 ? lo : hi; u32 m = 1u << (k & 31); w = v ? (w | m) : (w & ~m); };
    setb(a, bb);
    setb(b, ba);
  };
  swapBit(muteLo, muteHi);
  swapBit(soloLo, soloHi);
  swapBit(lockLo, lockHi);
}

void Pattern::copyStep(int r, int from, int to) {
  vel[r][to] = vel[r][from];
  dur[r][to] = dur[r][from];
  for (int ln = LANE_VEL + 1; ln < LANE_PFX1; ln++) gx[ln][r][to] = gx[ln][r][from];
  for (StepGraph& q : stepGraphs) if (q.lane && q.row == r) q.v[to] = q.v[from];
}

bool Pattern::laneDefault(int lane, int r) const {
  if (lane >= LANE_PFX1) {
    const auto* values = sparseRow(lane, r);
    if (!values) return true;
    for (int step = 0; step < kMaxSteps; ++step) if (values[step]) return false;
    return true;
  }
  for (int step = 0; step < kMaxSteps; ++step)
    if (get(lane, r, step) != kLanes[lane].def) return false;
  return true;
}

double StepBeats(int res) {
  switch (res) {
    case RES_1: return 4.0;
    case RES_1T: return 8.0 / 3.0;
    case RES_2: return 2.0;
    case RES_2T: return 4.0 / 3.0;
    case RES_4: return 1.0;
    case RES_4T: return 2.0 / 3.0;
    case RES_8: return 0.5;
    case RES_8T: return 1.0 / 3.0;
    case RES_32: return 0.125;
    case RES_32T: return 1.0 / 12.0;
    case RES_64: return 0.0625;
    case RES_64T: return 1.0 / 24.0;
    case RES_16T: return 1.0 / 6.0;
    default: return 0.25;
  }
}

double Sequencer::stepBeats() const {
  const Pattern& P = pats[Clamp(current, 0, kPatterns - 1)];
  return StepBeats(P.res) / tmRatio();
}

bool Pattern::empty() const {   // 9.37: eight steps at a time
  if (AtomicLoad(&link)) return false;
  if (melody.count) return false;
  const u8* v = &vel[0][0];
  for (size_t i = 0; i < sizeof vel; i += 8) {   // (10.45: read with memcpy - vel need not sit on 8 bytes)
    uint64_t w;
    memcpy(&w, v + i, 8);
    if (w) return false;
  }
  return true;
}

bool Pattern::rowEmpty(int row) const {
  for (int s = 0; s < kMaxSteps; s++)
    if (vel[row][s]) return false;
  return true;
}

// a graph value with this track's Variance applied (a random amount per playback)
// 9.90 (measured, by ear and meter): the Variance knob goes -100 .. +100 %: above 0 a step's value only
// goes up, below 0 only down, by a random amount up to that share of the graph's range
static int VaryValue(const Pattern& P, int lane, int r, int v, u32& rng) {
  int va = P.variance[r][lane];
  if (va) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    const LaneInfo& li = kLanes[lane];
    float span = (float)(li.mx - li.mn) * va / 100.f;
    float d = (rng % 1001) / 1000.f * span;
    v = Clamp((int)lroundf(v + d), li.mn, li.mx);
  }
  return v;
}

static int Vary(const Pattern& P, int lane, int r, int s, u32& rng) {
  return VaryValue(P, lane, r, P.get(lane, r, s), rng);
}
// a step's graphs as what they do to its hit (shared by the sequencer and by MIDI from the host - 10.38)
template <typename Get>
static void FillSoundEdits(Get get, HitMods& m) {
  m.pitch = (float)(get(LANE_OCTAVE) * 12 + get(LANE_COARSE) + get(LANE_FINE) / 100.0);
  m.pan = get(LANE_PAN) / 100.f;
  m.start = get(LANE_START) / 100.f;
  m.reverse = get(LANE_REVERSE);
  m.cutoff = get(LANE_CUTOFF) / 100.f;
  m.reso = get(LANE_RESO) / 100.f;
  m.drive = get(LANE_DRIVE) / 100.f;
  m.ftype = get(LANE_FTYPE);
  m.force = get(LANE_FORCE);
  m.loopS = get(LANE_LOOPS) / 100.f;
  m.loopE = get(LANE_LOOPE) / 100.f;
  for (int e = 0; e < 8; e++) m.env[e] = get(LANE_AATK + e) / 100.f;
  for (int e = 0; e < 8; e++) m.fenv[e] = get(LANE_FATK + e) / 100.f;
  for (int e = 0; e < 4; e++) m.send[e] = get(LANE_SEND1 + e) / 100.f;
}

void FillHitMods(const Pattern& P, int pad, int s, u32& vr, HitMods& m) {
  FillSoundEdits([&](int lane) { return Vary(P, lane, pad, s, vr); }, m);
  m.pfxPat = &P; m.pfxRow = (short)pad; m.pfxStep = (short)s; m.pfxRng = vr;   // 9.29: read by the engine (every parameter)
  m.seq = true;
}

void FillMelodyEdits(const MelodyEvent& note, HitMods& mods) {
  if (!note.hasSoundEdits()) return;
  FillSoundEdits([&](int lane) { return note.editValue(lane); }, mods);
  mods.melodyPitchOffset = mods.pitch;
  mods.melodyEdits = &note;
}

void Pattern::pfxValues(int r, int s, float out[6][kPfxParams], u32 rng) const {
  memset(out, 0, sizeof(float) * 6 * kPfxParams);
  bool done[6][kPfxParams] = {};
  for (int i = 0; i < kPfxGraphs; ++i) {
    const auto& q = stepGraphs[i];
    if (!q.lane || q.row != r) continue;
    int lane = LANE_PFX1 + q.lane - 1;
    out[PfxLaneSlot(lane)][PfxLaneParam(lane)] = VaryValue(*this, lane, r, q.v[s], rng) / 100.f;
    done[PfxLaneSlot(lane)][PfxLaneParam(lane)] = true;
  }
  // 9.90: Variance on a Pad FX graph with no values yet (all at 0) varies it too
  for (int lane = LANE_PFX1; lane < LANE_SYNTH1; lane++)
    if (variance[r][lane] && !done[PfxLaneSlot(lane)][PfxLaneParam(lane)])
      out[PfxLaneSlot(lane)][PfxLaneParam(lane)] = Vary(*this, lane, r, s, rng) / 100.f;
}

void Pattern::synthValues(int r, int s, signed char (&out)[PS_COUNT], u32 rng) const {
  memset(out, 0, sizeof out);
  bool found[PS_COUNT] = {};
  for (int i = kPfxGraphs; i < kPfxGraphs + kSynthGraphs; ++i) {
    const auto& graph = stepGraphs[i];
    if (!graph.lane || graph.row != r) continue;
    const int lane = LANE_PFX1 + graph.lane - 1;
    const int parameter = SynthLaneParam(lane);
    out[parameter] = (signed char)VaryValue(*this, lane, r, graph.v[s], rng);
    found[parameter] = true;
  }
  for (int lane = LANE_SYNTH1; lane < LANE_COUNT; ++lane) {
    const int parameter = SynthLaneParam(lane);
    if (!found[parameter] && variance[r][lane])
      out[parameter] = (signed char)VaryValue(*this, lane, r, 0, rng);
  }
}

// 9.90: Variance draws once per step and pass of the pattern - the same in every audio block that looks at the step (a
// varied Shift or Repeats must not move a hit from one block into the next and play it twice or not at all)
// (10.30: salt - new at each transport start, so a replay from the top varies differently; the same all through one play)
static inline u32 StepSeed(long gi, int pad, u32 salt) {
  u32 h = (u32)gi * 2654435761u ^ (u32)(pad + 1) * 0x9E3779B9u ^ 0x5BD1E995u ^ salt;
  h ^= h >> 16;
  h *= 0x7FEB352Du;
  h ^= h >> 15;
  h *= 0x846CA68Bu;
  h ^= h >> 16;
  return h ? h : 0x1234567u;
}

// swing templates: offsets per step over 16 steps, in steps, at depth 100 %, measured from classic at 120 BPM
// (16th = 125 ms); depth scales them linearly
const float kSwingTpl[4][16] = {
    {0, .5f, 0, .5f, 0, .5f, 0, .5f, 0, .5f, 0, .5f, 0, .5f, 0, .5f},                                            // Default
    {0, .5104f, .0304f, .56f, .1f, .6504f, .2104f, .78f, .28f, .7104f, .1504f, .6f, .06f, .5304f, .0104f, .5f},  // Slightly Looser
    {0, .02f, .06f, .12f, .2f, .3f, .42f, .56f, .56f, .42f, .3f, .2f, .12f, .06f, .02f, 0},                     // Slower Faster
    {0, .3f, .6f, .3f, 0, .3f, .6f, .3f, 0, .3f, .6f, .3f, 0, .3f, .6f, .3f}};                                  // Triplet Feel
const char* const kSwingTplNames[kSwingTpls] = {"Default", "Slightly Looser", "Slower Faster", "Triplet Feel"};
void Sequencer::setTemplate(int k) {
  k = Clamp(k, 0, kSwingTpls - 1);
  swingTpl = k;
  for (int i = 0; i < 16; i++) swingT[i] = kSwingTpl[k][i];
  swingName[0] = 0;
}

static inline int PosMod(long a, int m) { long r = a % m; return (int)(r < 0 ? r + m : r); }

int Sequencer::collect(double beat0, int n, double spb, int offsetBase, SeqHit* out, int maxOut, int previewPad, const u8* preview, const Pattern* linked) {
  if (n <= 0 || spb <= 0) return 0;
  const Pattern& P = linked ? *linked : pats[Clamp(current, 0, kPatterns - 1)];
  int L = Clamp(P.length, 1, Pattern::kMaxSteps);
  double sb = StepBeats(P.res) / tmRatio();
  double swAmt = Clamp(swingDepth, 0.f, 1.f) * sb;
  int gate = Max(1, (int)(sb * spb));
  int count = 0;
  if (!held || !power || !active) return 0;
  double rel0 = beat0 - origin;   // pattern time (Restart moves the origin)
  double end = rel0 + n / spb;
  bool solo = P.anySolo();
  // 9.24: every step since the origin (g); the pattern step is g mod the pattern length, and a track with its own
  // length (polymeter) plays its step g mod that length. Shift moves hits by up to a step, so look a little wider.
  long g0 = (long)floor(rel0 / sb) - 2, g1 = (long)ceil(end / sb) + 1;
  for (long gi = g0; gi <= g1; gi++) {
    if (exEnd > 0 && gi * sb >= exEnd - 1e-9) break;   // 10.74: an export - the next pass isn't in it
    int ps = PosMod(gi, L);
    double t = gi * sb + swingT[ps & 15] * swAmt;
    // pattern (re)start marker for "Round robin reset"
    double x0 = (t - rel0) * spb + 1e-4;
    if (ps == 0 && x0 >= 0 && x0 < n && count < maxOut) out[count++] = {offsetBase + (int)x0, -1, 0, 0, HitMods()};
    // 9.98 (as designed, checked live): Remix is an editing rule only (RemixClaim) - every hit already there plays
    for (int pad = 0; pad < Pattern::kRows && count < maxOut; pad++) {
      bool audition = preview && pad == previewPad;
      int s = !audition && P.trackLen[pad] ? PosMod(gi, P.tlen(pad)) : ps;
      int v = audition ? preview[s] : P.vel[pad][s];
      if (!v) continue;
      if (P.muted(pad) || (solo && !P.soloed(pad))) continue;
      // 9.90: every graph through Variance (Shift, Repeats, Reverse, Filter Type and Force Layer too - the design: "for
      // each graph lane"), drawn from the step's own seed
      u32 vr = StepSeed(gi, pad, playSalt);
      double tt = t + Vary(P, LANE_SHIFT, pad, s, vr) / 100.0 * sb;
      // 10.74: an export's first step moved before its start: the whole step (its ratchets too) starts at the export's start
      //   (10.75: in every block - its later ratchets fall in the next ones; the export's origin is 0)
      if (exStart && gi >= 0 && tt < 0) tt = 0;
      if (tt >= end || tt + sb < rel0) continue;
      int reps = Clamp(Vary(P, LANE_REPEAT, pad, s, vr), 1, 8);
      HitMods m;
      FillHitMods(P, pad, s, vr, m);
      m.fromStep = true;
      int vel = Clamp(audition ? VaryValue(P, LANE_VEL, pad, v, vr) : Vary(P, LANE_VEL, pad, s, vr), 1, 127);
      int prob = Vary(P, LANE_PROB, pad, s, vr);
      // 9.24: a long event (Gated / Looping pads) holds for its own length
      int g = P.dur[pad][s] ? Max(1, (int)(P.dur[pad][s] / 16.0 * sb * spb)) : 0;
      // ratchets: 'reps' evenly spaced hits inside the step; the first one is the step itself
      for (int j = 0; j < reps && count < maxOut; j++) {
        double tk = tt + j * sb / reps;
        double xk = (tk - rel0) * spb + 1e-4;
        if (xk < 0 || xk >= n) continue;
        if (prob < 100) {   // each hit rolls its own dice
          rng ^= rng << 13;
          rng ^= rng >> 17;
          rng ^= rng << 5;
          if ((int)(rng % 100) >= prob) continue;
        }
        out[count] = {offsetBase + (int)xk, pad, vel, g ? g : Max(1, gate / reps), m};
        out[count].mods.repeatRamp = reps > 1 ? 1.f - float(j) / (reps - 1) : 0.f;
        out[count].step = (short)s;
        out[count].pat = (signed char)Clamp(current, 0, kPatterns - 1);
        count++;
      }
    }
  }
  // hits sorted by time (shift can reorder them)
  for (int i = 1; i < count; i++)
    for (int j = i; j > 0 && out[j].offset < out[j - 1].offset; j--) Swap(out[j], out[j - 1]);
  return count;
}

double Sequencer::patternBeats(int pat) const {
  const Pattern& P = pats[Clamp(pat, 0, kPatterns - 1)];
  return Clamp(P.length, 1, Pattern::kMaxSteps) * StepBeats(P.res) / tmRatio();
}

void Sequencer::updatePlayhead(double beat) {
  const Pattern& P = pats[Clamp(current, 0, kPatterns - 1)];
  int L = Clamp(P.length, 1, Pattern::kMaxSteps);
  double sb = stepBeats();
  double patBeats = L * sb;
  double rel = beat - origin;
  double pos = rel - floor(rel / patBeats) * patBeats;
  AtomicStore(&playMelodyTick, Max(0, (int)lround(pos * tmRatio() * kMelodyPPQ)));
  playStep = held && power && active ? Clamp((int)(pos / sb), 0, L - 1) : -1;
  playAbs = playStep >= 0 ? floor(rel / sb + 1e-9) : -1;
  playPattern = current;
}

void Sequencer::melodyTiming(const Pattern& pattern, const MelodyEvent& note, int tick, int noteLength,
                             double& on, double& off, int previewTicks) const {
  // Interpolate the same swing template between swung step lines so notes off
  // the drum grid still follow the groove and don't jump at a grid boundary.
  const double stepLength = StepBeats(pattern.res);
  const double rate = 1.0 / (kMelodyPPQ * tmRatio());
  const double stepBeats = stepLength / tmRatio();
  const double grid = tick / (kMelodyPPQ * stepLength);
  const int step = (int)floor(grid);
  const int length = previewTicks > 0 ? Clamp((int)lround(previewTicks / (kMelodyPPQ * stepLength)), 1, Pattern::kMaxSteps)
                                      : Clamp(pattern.length, 1, Pattern::kMaxSteps);
  const double a = swingT[(step % length) & 15];
  const double b = swingT[((step + 1) % length) & 15];
  const double swing = (a + (b - a) * (grid - step)) * Clamp(swingDepth, 0.f, 1.f);
  const double offset = (swing + note.editValue(LANE_SHIFT) / 100.0) * stepBeats;
  const double cycle = length * stepBeats;
  on = Clamp(tick * rate + offset, 0.0, cycle);
  off = Min(cycle, (note.start + noteLength) * rate + offset);
}

int Sequencer::collectMelody(const Melody& lane, double beat0, int n, double spb, int base,
                            SeqHit* out, int capacity, int view, bool legacyArp, bool resume, const Pattern* linked) const {
  if (!lane.count || n <= 0 || spb <= 0 || capacity <= 0 || !held || !power || !active) return 0;
  const Pattern& p = linked ? *linked : pats[Clamp(current, 0, kPatterns - 1)];
  const int pad = Clamp(lane.source, 0, Pattern::kRows - 1);
  if (p.muted(pad) || (p.anySolo() && !p.soloed(pad))) return 0;
  const double rate = 1.0 / (kMelodyPPQ * tmRatio());
  const double cycle = lane.auditionLengthTicks > 0 ? lane.auditionLengthTicks * rate : Clamp(p.length, 1, Pattern::kMaxSteps) * StepBeats(p.res) / tmRatio();
  const int limit = (int)lround(cycle / rate);
  const double end = beat0 + n / spb;
  const long first = (long)floor((beat0 - origin) / cycle) - 1;
  const long last = (long)floor((end - origin) / cycle);
  int count = 0;
  for (long pass = first; pass <= last && count < capacity; ++pass) {
    const double start = origin + pass * cycle;
    if (exEnd > 0 && start - origin >= exEnd - 1e-9) break;
    const double finish = start + cycle;
    for (int i = 0; i < lane.count && count < capacity; ++i) {
      const auto& e = lane.events[i];
      if (!MelodyEventAudible(lane, e, view)) continue;
      if (e.start >= limit || !e.probability) continue;
      const double window = 2 * StepBeats(p.res) / tmRatio();
      const double earliest = start + e.start * rate;
      const bool arp = legacyArp && e.tones && !lane.mono && e.arp.mode;
      const int reps = arp ? 1 : e.editValue(LANE_REPEAT);
      const auto& eventRhythm = e.tones ? ChordRhythm(lane, e) : lane.rhythm[0];
      const bool rhythmOn = !e.rhythmBypass && eventRhythm.enabled && eventRhythm.steps > 0;
      if (earliest > end + window || (!resume && !arp && reps == 1 && !rhythmOn && earliest + abs(e.strum) * kMelodyTones * rate < beat0 - window)) continue;
      if (MelodyTieContinuation(lane, e)) continue;
      u32 draw = StepSeed(pass, i, playSalt ^ e.id);
      if (draw % 100 >= e.probability) continue;
      const int length = Max(1, MelodyTiedTicks(lane, e));
      const bool chord = e.tones && (view == 2 || !lane.mono || (e.hasExpandedNotes && lane.renderedPlayback == 1));
      if ((exStart || (resume && beat0 <= origin + 1e-8)) && pass < 0) continue;
      const int firstTick = arp ? Max(0, (int)floor((beat0 - window - start) / rate)) : 0;
      const int lastTick = arp ? Min(limit, (int)ceil((end + window - start) / rate)) : limit;
      const MelodyRhythm noRhythm = {};
      const auto& rhythm = e.rhythmBypass ? noRhythm : eventRhythm;
      const int searchFirst = Max(0, (int)floor((beat0 - window - start) / rate) - abs(e.strum) * kMelodyTones);
      const int searchLast = Min(limit, (int)ceil((end + window - start) / rate) + abs(e.strum) * kMelodyTones);
      RhythmSlices slices(rhythm, e.start, e.start + length, searchFirst, searchLast,
                          e.tones && e.chordRhythm.steps ? e.start : 0);
      int sliceStart, sliceEnd;
      while (count < capacity && slices.next(sliceStart, sliceEnd)) {
      MelodyEvent shaped = e;
      if (rhythm.enabled && rhythm.steps > 0) {
        shaped.start = sliceStart; shaped.length = sliceEnd - sliceStart;
      }
      ShapeRhythmEvent(lane, shaped, rhythm, slices.lastCell);
      MelodyTones tones(shaped, !chord && lane.mono != 0, sliceEnd - sliceStart, firstTick, lastTick, legacyArp);
      MelodyTone tone;
      while (count < capacity && tones.next(tone)) {
        double on, off;
        melodyTiming(p, e, tone.start, tone.end - e.start, on, off, lane.auditionLengthTicks);
        on = Min(start + on, Max(start, finish - 1.0 / spb));
        off = Max(on + 1.0 / spb, start + off);
        if (on >= end || off <= beat0 || (!resume && reps == 1 && on < beat0 - 1e-8)) continue;
        const double interval = (off - on) / reps;
        const int pitch = tone.pitch;
        for (int repeat = 0; repeat < reps && count < capacity; ++repeat) {
          const double pulse = on + repeat * interval;
          const bool pickup = resume && pulse < beat0 && pulse + interval > beat0;
          const double offset = pickup ? 0 : (pulse - beat0) * spb + 1e-4;
          if (offset < 0 || offset >= n) continue;
          // A note squeezed into a single sample at the loop edge still starts once.
          if (repeat && offset < (on + (repeat - 1) * interval - beat0) * spb + 1.0001) continue;
          auto& hit = out[count++];
          hit = {};
          hit.offset = base + (int)offset;
          hit.pad = pad;
          hit.vel = tone.velocity;
          hit.melodicPitch = pitch;
          FillMelodyEdits(e, hit.mods);
          hit.mods.melodic = true;
          hit.mods.pitchedNote = pitch;
          hit.mods.melodyChord = chord;
          hit.mods.pitch += pitch - lane.root;
          hit.mods.repeatRamp = reps > 1 ? 1.f - float(repeat) / (reps - 1) : 0.f;
          hit.melodicEnd = on + (repeat + 1) * interval;
          hit.gate = Max(1, (int)lround((pickup ? hit.melodicEnd - beat0 : interval) * spb));
          hit.melodicMono = chord || e.expandedNote ? 0 : lane.mono == 2 && repeat > 0 ? 1 : (u8)lane.mono;
          hit.glideMs = (u16)lane.glideMs;
        }
      }
      }
    }
  }
  return count;
}
