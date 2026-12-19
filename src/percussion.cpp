#include "percussion.h"

const PercParam kPercParams[] = {
  {"Pitch", -72, 72, -24, " st"}, {"Fine", -100, 100, 0, " ct"}, {"Shape", 0, 1, 1, ""},
  {"Pulse width", .04f, .96f, .5f, ""}, {"Hard sync", 0, 1, 0, ""}, {"FM", 0, 48, 0, " st"},
  {"Phase", 0, 1, 0, ""}, {"Spectrum", 0, 2, 0, "", false, true}, {"Peak", 0, 1, 0, ""},
  {"Roll", 0, 1, .2f, ""}, {"Space", 0, 1, .5f, ""}, {"Partial decay", 0, 1, .45f, ""},
  {"Cloud", 0, 2, .8f, ""}, {"Noise", 0, 2, 0, ""}, {"Sub", 0, 2, .25f, ""},
  {"Sub octave", 1, 3, 1, "", false, true}, {"Noise tone", 20, 20000, 3200, " Hz", true},
  {"Noise width", 0, 1, .65f, ""}, {"Stereo", 0, 1, .55f, ""},
  {"Pre model", 0, 7, 0, "", false, true}, {"Pre drive", 0, 1, 0, ""},
  {"Filter model", 0, 1, 1, "", false, true}, {"Response", 0, 9, 0, "", false, true},
  {"Cutoff", 20, 22000, 7500, " Hz", true}, {"Resonance", 0, 1, .1f, ""}, {"Filter drive", 0, 1, 0, ""},
  {"Post model", 0, 7, 0, "", false, true}, {"Post drive", 0, 1, 0, ""},
  {"Attack", 0, 10, .0002f, " s", true}, {"Hold", 0, 5, 0, " s", true},
  {"Decay", .0001f, 10, .36f, " s", true}, {"Curve", 0, 1, .78f, ""}, {"Velocity", 0, 1, .7f, ""},
  {"Attack", 0, .5f, 0, " s", true}, {"Hold", 0, .25f, 0, " s", true},
  {"Decay", .0001f, .5f, .055f, " s", true}, {"Curve", 0, 1, .85f, ""}, {"Velocity", 0, 1, 0, ""},
  {"Attack", 0, 5, 0, " s", true}, {"Hold", 0, 2.5f, 0, " s", true},
  {"Decay", .0001f, 5, .45f, " s", true}, {"Curve", 0, 1, .6f, ""}, {"Velocity", 0, 1, 0, ""},
  {"LFO 1 rate", .01f, 1024, 10, " Hz", true}, {"LFO 1 wave", 0, 4, 0, "", false, true},
  {"LFO 1 phase", 0, 1, 0, ""}, {"LFO 1 sync", 0, 1, 0, "", false, true},
  {"LFO 1 free", 0, 1, 0, "", false, true}, {"LFO 1 unipolar", 0, 1, 0, "", false, true},
  {"LFO 2 rate", .01f, 64, 2, " Hz", true}, {"LFO 2 wave", 0, 4, 0, "", false, true},
  {"LFO 2 phase", 0, 1, 0, ""}, {"LFO 2 sync", 0, 1, 0, "", false, true},
  {"LFO 2 free", 0, 1, 0, "", false, true}, {"LFO 2 unipolar", 0, 1, 0, "", false, true},
  {"S&H rate", .01f, 128, 8, " Hz", true}, {"S&H slew", 0, .5f, .012f, " s", true},
  {"S&H sync", 0, 1, 0, "", false, true}, {"Repeats", 0, 12, 0, "", false, true},
  {"Interval", .001f, .5f, .012f, " s", true}, {"Synth level", 0, 2, .8f, ""}, {"Synth pan", -1, 1, 0, ""},
  {"Sample level", 0, 2, 1, ""}, {"Oversampling", 0, 3, 0, "", false, true},
  {"Partial 1 pitch", -24, 24, 0, " st"},
  {"Partial 2 pitch", -24, 24, 0, " st"},
  {"Partial 3 pitch", -24, 24, 0, " st"},
  {"Partial 4 pitch", -24, 24, 0, " st"},
  {"Partial 5 pitch", -24, 24, 0, " st"},
  {"Partial 6 pitch", -24, 24, 0, " st"},
  {"Partial 7 pitch", -24, 24, 0, " st"},
  {"Partial 8 pitch", -24, 24, 0, " st"},
  {"Partial 1 level", 0, 2, 1, ""},
  {"Partial 2 level", 0, 2, 1, ""},
  {"Partial 3 level", 0, 2, 1, ""},
  {"Partial 4 level", 0, 2, 1, ""},
  {"Partial 5 level", 0, 2, 1, ""},
  {"Partial 6 level", 0, 2, 1, ""},
  {"Partial 7 level", 0, 2, 1, ""},
  {"Partial 8 level", 0, 2, 1, ""},
  {"Partial 1 damping", 0, 250, 0, " /s"},
  {"Partial 2 damping", 0, 250, 0, " /s"},
  {"Partial 3 damping", 0, 250, 0, " /s"},
  {"Partial 4 damping", 0, 250, 0, " /s"},
  {"Partial 5 damping", 0, 250, 0, " /s"},
  {"Partial 6 damping", 0, 250, 0, " /s"},
  {"Partial 7 damping", 0, 250, 0, " /s"},
  {"Partial 8 damping", 0, 250, 0, " /s"},
  {"Partial 1 phase", 0, 1, 0, ""},
  {"Partial 2 phase", 0, 1, 0, ""},
  {"Partial 3 phase", 0, 1, 0, ""},
  {"Partial 4 phase", 0, 1, 0, ""},
  {"Partial 5 phase", 0, 1, 0, ""},
  {"Partial 6 phase", 0, 1, 0, ""},
  {"Partial 7 phase", 0, 1, 0, ""},
  {"Partial 8 phase", 0, 1, 0, ""},
  {"Sample pan", -1, 1, 0, ""},
  {"Sample / Synth balance", -1, 1, 0, ""},
  {"Pad amp envelope", 0, 1, 0, "", false, true},
  {"Pad attack", 0, 10, .002f, " s", true},
  {"Pad hold", 0, 60, .012f, " s", true},
  {"Pad decay", .0001f, 10, .24f, " s", true},
  {"Pad decay curve", 0, 1, .6f, ""},
  {"Pad sustain", 0, 1, 1, ""},
  {"Pad release", 0, 15, .1f, " s", true},
  {"Pad attack curve", -1, 1, 0, ""},
  {"Pad decay shape", -1, 1, 0, ""},
  {"Pad release curve", -1, 1, 0, ""},
  {"Pad envelope format", 0, 1, 1, "", false, true},

};
static_assert(__atomic_always_lock_free(sizeof(float), nullptr));
static_assert(sizeof kPercParams / sizeof *kPercParams == PS_COUNT);
const char* const kPercSources[] = {
  "Amp", "Fast", "Slow", "LFO 1", "LFO 2", "S&H", "Velocity", "MIDI note", "Random", "Repeat ramp", "Step cutoff",
  "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Amp × velocity", "Fast × velocity", "Slow × velocity"
};

static constexpr float pi = 3.14159265358979323846f;
static constexpr int controlPeriod = 16;
static float Wrap(float p) { return p - floorf(p); }
static float Mix(float a, float b, float t) { return a + (b - a) * t; }
static float Tiny(float x) { return fabsf(x) >= 1e-20f ? x : 0.f; }
static float Fit(int i, float x) {
  const auto& p = kPercParams[i];
  if (!isfinite(x)) return p.initial;
  x = Clamp(x, p.lo, p.hi);
  return p.option ? roundf(x) : x;
}

PercPatch::PercPatch() {
  for (int i = 0; i < PS_COUNT; ++i) value[i] = kPercParams[i].initial;
}
PercPatch& PercPatch::operator=(const PercPatch& p) {
  if (this == &p) return *this;
  for (int i = 0; i < PS_COUNT; ++i) set(i, p.get(i));
  for (int i = 0; i < kRoutes; ++i) AtomicStore(&route[i], AtomicLoad(&p.route[i]));
  AtomicStore(&mode, AtomicLoad(&p.mode));
  return *this;
}
void PercPatch::setSourceEnabled(bool synth, bool enabled) {
  int previous = AtomicLoad(&mode);
  int next;
  do {
    const bool samples = synth ? PercSamplesEnabled(previous) : enabled;
    const bool synthesis = synth ? enabled : PercSynthEnabled(previous);
    next = samples ? (synthesis ? PS_HYBRID : PS_SAMPLE) : (synthesis ? PS_SYNTH : PS_SILENT);
  } while (!__atomic_compare_exchange_n(&mode, &previous, next, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE));
}
float PercPatch::get(int i) const {
  float result;
  __atomic_load(&value[i], &result, __ATOMIC_RELAXED);
  return result;
}
void PercPatch::set(int i, float x) {
  x = Fit(i, x);
  __atomic_store(&value[i], &x, __ATOMIC_RELAXED);
}
static unsigned RouteKey(int src, int dst) { return (unsigned)((dst + 1) << 8) | (unsigned)src; }
static float RouteDepth(unsigned w) { return (int(w >> 16) - 32768) / 32767.f; }
void PercPatch::setRoute(int src, int dst, float d) {
  if (src < 0 || src == kPercTransMod || src >= kPercTransMod + MS_COUNT || !PercSynthParam(dst) || !isfinite(d)) return;
  const unsigned key = RouteKey(src, dst);
  const int amount = (int)lroundf(32767 * Clamp(d, -1.f, 1.f));
  const unsigned packed = amount ? key | (unsigned(amount + 32768) << 16) : 0;
  unsigned* free = nullptr;
  for (auto& slot : route) {
    unsigned w = AtomicLoad(&slot);
    if ((w & 0xFFFFu) == key) { AtomicStore(&slot, packed); return; }
    if (!w && !free) free = &slot;
  }
  if (free && packed) AtomicStore(free, packed);
}
bool PercPatch::routeAt(int slot, int& src, int& dst, float& depth) const {
  unsigned w = AtomicLoad(&route[slot]);
  if (!w) return false;
  src = (int)(w & 255);
  dst = (int)((w >> 8) & 255) - 1;
  depth = RouteDepth(w);
  return true;
}
float PercPatch::depth(int src, int dst) const {
  for (const auto& slot : route) {
    unsigned w = AtomicLoad(&slot);
    if ((w & 0xFFFFu) == RouteKey(src, dst)) return RouteDepth(w);
  }
  return 0;
}
void PercPatch::removeRoutes(int source, int destination) {
  for (int i = 0; i < kRoutes; ++i) {
    int src, dst;
    float amount;
    if (routeAt(i, src, dst, amount) && (source < 0 || src == source) && (destination < 0 || dst == destination))
      AtomicStore(&route[i], 0u);
  }
}
u32 PercPatch::transModSources(int destination) const {
  u32 sources = 0;
  for (int i = 0; i < kRoutes; ++i) {
    int src, dst;
    float amount;
    if (routeAt(i, src, dst, amount) && src > kPercTransMod && (destination < 0 || dst == destination))
      sources |= 1u << (src - kPercTransMod);
  }
  return sources;
}
bool PercPatch::modified() const {
  if (AtomicLoad(&mode) != PS_SAMPLE) return true;
  for (int i = 0; i < PS_COUNT; ++i) if (get(i) != kPercParams[i].initial) return true;
  for (const auto& slot : route) if (AtomicLoad(&slot)) return true;
  return false;
}
bool PercPatch::equals(const PercPatch& p) const {
  if (AtomicLoad(&mode) != AtomicLoad(&p.mode)) return false;
  for (int i = 0; i < PS_COUNT; ++i) if (get(i) != p.get(i)) return false;
  int a = 0, b = 0;
  for (int i = 0; i < kRoutes; ++i) {
    int src, dst;
    float amount;
    if (routeAt(i, src, dst, amount)) {
      if (p.depth(src, dst) != amount) return false;
      ++a;
    }
    b += AtomicLoad(&p.route[i]) != 0;
  }
  return a == b;
}
static const char kSynthPresetHeader[] = "HEIST SYNTH 1\n";

Str PercSaveSynthPreset(const PercPatch& patch) {
  Str text(kSynthPresetHeader);
  char line[64];
  for (int parameter = 0; parameter < PS_COUNT; ++parameter) {
    if (!PercSynthParam(parameter)) continue;
    snprintf(line, sizeof line, "param %d %.9g\n", parameter, patch.get(parameter));
    text += line;
  }
  for (int i = 0; i < PercPatch::kRoutes; ++i) {
    int source, destination;
    float depth;
    if (!patch.routeAt(i, source, destination, depth)) continue;
    snprintf(line, sizeof line, "route %d %d %.9g\n", source, destination, depth);
    text += line;
  }
  text += "end\n";
  return text;
}

bool PercLoadSynthPreset(const char* text, PercPatch& patch) {
  constexpr int headerLength = sizeof kSynthPresetHeader - 1;
  if (strncmp(text, kSynthPresetHeader, headerLength)) return false;
  PercPatch next(patch);
  next.removeRoutes();
  for (int parameter = 0; parameter < PS_COUNT; ++parameter)
    if (PercSynthParam(parameter)) next.set(parameter, kPercParams[parameter].initial);

  for (const char* line = text + headerLength; *line;) {
    if (!strcmp(line, "end\n")) {
      patch = next;
      return true;
    }
    const char* end = strchr(line, '\n');
    if (!end) break;
    int parameter, source, count = 0;
    float value;
    if (sscanf(line, "param %d %f%n", &parameter, &value, &count) == 2 && line + count == end &&
        PercSynthParam(parameter) && isfinite(value)) {
      next.set(parameter, value);
    } else if (sscanf(line, "route %d %d %f%n", &source, &parameter, &value, &count) == 3 && line + count == end &&
               source >= 0 && source != kPercTransMod && source < kPercTransMod + MS_COUNT &&
               PercSynthParam(parameter) && isfinite(value)) {
      next.setRoute(source, parameter, value);
      if (value != 0 && next.depth(source, parameter) == 0) return false;
    } else return false;
    line = end + 1;
  }
  return false;
}

float PercToUnit(int i, float value) {
  auto& p = kPercParams[i];
  value = Fit(i, value);
  if (!p.log) return (value - p.lo) / (p.hi - p.lo);
  const float offset = p.lo == 0 ? .0001f : 0;
  return logf((value + offset) / (p.lo + offset)) / logf((p.hi + offset) / (p.lo + offset));
}
float PercFromUnit(int i, float t) {
  auto& p = kPercParams[i];
  t = Clamp(t, 0.f, 1.f);
  if (!p.log) return Mix(p.lo, p.hi, t);
  const float offset = p.lo == 0 ? .0001f : 0;
  return (p.lo + offset) * powf((p.hi + offset) / (p.lo + offset), t) - offset;
}
void PercSpectrum(int mode, float peak, float roll, float space, float decay,
                  float* ratios, float* weights, float* damping) {
  constexpr float membrane[8] = {1, 1.593341f, 2.135549f, 2.295417f, 2.653066f, 2.917295f, 3.155465f, 3.500147f};
  const float centre = peak * 7;
  const float sigma = .25f + 4.f * roll;
  const float norm = (1.f - roll) / (2 * sigma * sigma);
  float sum = 0;
  for (int i = 0; i < 8; ++i) {
    const float d = i - centre;
    const float oct = mode == PS_CLUSTER ? i / 8.f : log2f(mode == PS_OVERTONES ? float(i + 1) : membrane[i]);
    ratios[i] = exp2f(2 * space * oct);
    weights[i] = expf(-norm * d * d);
    damping[i] = decay * decay * (14 * fabsf(d) + 2 * d * d);
    sum += weights[i];
  }
  for (int i = 0; i < 8; ++i) weights[i] /= sum;
}
float PercEnvelope(float seconds, float a, float h, float d, float curve) {
  if (seconds < a) return seconds / a;
  float x = 1 - (seconds - a - h) / Max(d, .0001f);
  if (x >= 1) return 1;
  if (x <= 0) return 0;
  const float x2 = x * x;
  return Mix(x, x2 * x2 * x2, curve);
}
float PercDrive(int type, float x) {
  switch (type) {
    case PS_DIODE: {
      // Monotone series resistance plus antiparallel exponential conduction.
      const float mag = Min(fabsf(x), 48.f);
      float y = log1pf(6 * mag) / 6;
      for (int i = 0; i < 3; ++i) {
        const float k = expf(6 * y);
        y -= (y + .038f * (k - 1 / k) - mag) / (1 + .228f * (k + 1 / k));
        y = Clamp(y, 0.f, 1.5f);
      }
      return copysignf(y * 1.456f, x);
    }
    case PS_OTA: return x / sqrtf(1 + x * x);
    case PS_OPAMP: {
      const float rail = x >= 0 ? 1.f : .78f;
      return rail * atanf(x / rail);
    }
    case PS_HALF: {
      const float excess = Max(0.f, x - 1);
      return Clamp(x, 0.f, 1.f) + excess / (1 + excess);
    }
    case PS_FOLD: return sinf(Clamp(x, -32.f, 32.f)) * .8f + .2f * x / (1 + fabsf(x));
    case PS_CLIP: return Clamp(x, -1.f, 1.f);
    case PS_BIAS: return (x + .42f) / (1.f + fabsf(x + .42f)) - .42f / 1.42f;
    default: return x;
  }
}
float PercVoice::Filter::run(float x, float g, float k, int response, bool fat, float drive) {
  if (response == PS_BYPASS) return x;
  if (fat) {
    const float gain = 1 + 4 * drive;
    x *= gain;
    x /= sqrtf(1 + .12f * x * x * drive);
    k += .55f * drive * fabsf(a) / (1 + fabsf(a));
    if (k < .12f) k += .6f * a * a / (.4f + a * a);
    const float hp = (x - (k + g) * a - b) / (1 + g * (k + g));
    const float bp = hp * g + a, lp = bp * g + b;
    a = Tiny(Clamp(2 * bp - a, -32.f, 32.f));
    b = Tiny(Clamp(2 * lp - b, -32.f, 32.f));
    if (response == PS_BP) return bp;
    if (response == PS_NOTCH) return lp + hp;
    if (response == PS_PEAK) return lp - hp;
    if (response == PS_LP12) return lp;
    if (response == PS_HP12) return hp;
    if (response == PS_LP_BP) return lp + .65f * bp;
    if (response == PS_HP_BP) return hp + .65f * bp;
    x = response == PS_LP24 ? lp : hp;
    const float high = (x - (1.414214f + g) * c - d) / (1 + g * (1.414214f + g));
    const float band = high * g + c, low = band * g + d;
    c = Tiny(2 * band - c);
    d = Tiny(2 * low - d);
    return response == PS_LP24 ? low : high;
  }

  // Four trapezoidal one-poles. Solve the linear loop before applying input-stage compression.
  const float G = g / (1 + g), H = 1 - G;
  const float fb = Clamp((1.414214f - k) * 2.65f, 0.f, 3.7f) * (1 - .5f * drive);
  x *= 1 + 4 * drive;
  if (drive > 0) x /= sqrtf(1 + .25f * drive * x * x);
  const float gg = G * G;
  const float u = (x - fb * H * (d + G * c + gg * b + gg * G * a)) / (1 + fb * gg * gg);
  const float p1 = G * (u - a) + a, p2 = G * (p1 - b) + b;
  const float p3 = G * (p2 - c) + c, p4 = G * (p3 - d) + d;
  a = Tiny(2 * p1 - a); b = Tiny(2 * p2 - b); c = Tiny(2 * p3 - c); d = Tiny(2 * p4 - d);
  const float hp = u - 2 * p1 + p2, bp = 2 * (p1 - p2);
  switch (response) {
    case PS_LP12: return p2;
    case PS_LP24: return p4;
    case PS_HP12: return hp;
    case PS_HP24: return u - 4 * p1 + 6 * p2 - 4 * p3 + p4;
    case PS_BP: return bp;
    case PS_NOTCH: return p2 + hp;
    case PS_PEAK: return p2 - hp;
    case PS_LP_BP: return p4 + 2 * (p3 - p4);
    case PS_HP_BP: return hp + bp;
    default: return u;
  }
}

static float Random(unsigned& r) {
  r ^= r << 13; r ^= r >> 17; r ^= r << 5;
  return float(r >> 8) * (2.f / 16777216.f) - 1.f;
}
static float Blep(float phase, float dt) {
  if (phase < dt) { float x = 1 - phase / dt; return -x * x; }
  if (phase > 1 - dt) { float x = 1 - (1 - phase) / dt; return x * x; }
  return 0;
}
static float Blamp(float phase, float dt) {
  const float x = Max(0.f, 1 - Min(phase, 1 - phase) / dt);
  return dt * x * x * x / 6;
}
static float Wave(float p, float dt, float shape, float pw) {
  const float saw = 2 * p - 1 - Blep(p, dt);
  if (shape <= 0) return saw;
  const float pulse = (p < pw ? 2 * (1 - pw) : -2 * pw) + Blep(p, dt) - Blep(Wrap(p - pw), dt);
  if (shape <= .5f) return Mix(saw, pulse, 2 * shape);
  const float tri = 1 - 4 * fabsf(p - .5f) + 8 * (Blamp(p, dt) - Blamp(Wrap(p - .5f), dt));
  return Mix(pulse, tri, 2 * shape - 1);
}
float PercOscillatorShape(float phase, float shape, float pulseWidth) {
  return Wave(Wrap(phase), 1.f / 256, shape, pulseWidth);
}

static float Lfo(float p, int wave) {
  switch (wave) {
    case 1: return 1 - 4 * fabsf(p - .5f);
    case 2: return 2 * p - 1;
    case 3: return 1 - 2 * p;
    case 4: return p < .5f ? 1.f : -1.f;
    default: return sinf(2 * pi * p);
  }
}
float PercLfoShape(float phase, int wave) { return Lfo(Wrap(phase), wave); }
float PercClockRate(float v, bool sync, float bpm) {
  if (!sync) return v;
  constexpr float divisions[] = {.0625f, .125f, .25f, .333333f, .5f, .666667f, 1, 1.5f, 2, 3, 4, 6, 8, 12, 16, 24, 32};
  const int i = Clamp((int)lroundf(log2f(v) * 2) + 6, 0, 16);
  return bpm * divisions[i] / 60.f;
}
void PercVoice::start(const PercPatch& patch, float rate, float vel, float midiNote, float graph, float repeat,
                      unsigned seed, double clock, float bpm, const PercTransModInputs* transMod, const signed char* offsets) {
  *this = {};
  if (offsets) memcpy(stepOffsets, offsets, sizeof stepOffsets);
  sr = Clamp(rate, 8000.f, 384000.f);
  velocity = vel;
  note = midiNote;
  step = graph;
  ramp = repeat;
  rng[0] = seed | 1; rng[1] = (seed ^ 0xA29ED29Bu) | 1; rng[2] = (seed ^ 0x9E3779B9u) | 1;
  random = Random(rng[2]);
  shValue = shTarget = Random(rng[2]);
  float macros[4] = {};
  if (transMod) for (int i = 0; i < 4; ++i) macros[i] = transMod->source[MS_MACRO1 + i];
  float onsetMod[PS_COUNT] = {};
  const float initialLfo[2] = {};
  modulation(patch, macros, transMod, initialLfo, onsetMod);
  const auto initial = [&](int parameter) {
    const float base = patch.get(parameter), amount = onsetMod[parameter];
    return amount ? Fit(parameter, PercFromUnit(parameter, PercToUnit(parameter, base) + amount)) : base;
  };
  repeats = (int)initial(PS_REPEATS);
  nextRepeat = initial(PS_INTERVAL);
  ramp = repeats ? 1.f : repeat;
  if (initial(PS_RESO) > .94f && initial(PS_FILTER) > 0) {
    // A small analogue-style startup perturbation excites the high-resonance limit cycle.
    filter[0].a = filter[1].a = 1e-6f;
  }
  const int quality = (int)initial(PS_QUALITY);
  os = quality ? (1 << (quality - 1)) : (initial(PS_SYNC) > 0 || initial(PS_FM) > 0 ||
       initial(PS_FILTER) > 0 || initial(PS_PRE_MODE) > 0 || initial(PS_POST_MODE) > 0 ? 2 : 1);
  if (!quality) for (const auto& slot : patch.route) {
    const unsigned route = AtomicLoad(&slot);
    if (!route) continue;
    const int dst = int((route >> 8) & 255) - 1;
    if (dst == PS_SYNC || dst == PS_FM || dst == PS_PRE_MODE || dst == PS_POST_MODE || dst == PS_FILTER) os = 2;
  }
  for (int i = 0; i < 2; ++i) {
    const int j = PS_LFO1_RATE + i * 6;
    if (initial(j + 4)) {
      const double cycles = clock * PercClockRate(initial(j), initial(j + 3) != 0, bpm);
      lfoPhase[i] = (float)(cycles - floor(cycles));
    }
  }
  const float ph = initial(PS_PHASE);
  for (int i = 0; i < 8; ++i) {
    auto& p = partial[i];
    p.phaseOffset = ph * (i + 1) + initial(PS_PART_PHASE + i);
    p.phase = Wrap(p.phaseOffset);
  }
  decimationG = tanf(pi * .43f / os);
  dcPole = expf(-2 * pi * 8 / sr);
}
void PercVoice::modulation(const PercPatch& patch, const float* macros, const PercTransModInputs* transMod,
                           const float* lfo, float* amounts) const {
  for (int i = 0; i < PS_COUNT; ++i) amounts[i] = stepOffsets[i] * .01f;
  const float local[PS_SOURCES] = {env[0], env[1], env[2], lfo[0], lfo[1], shValue, velocity,
    Clamp((note - 60) / 48, -1.f, 1.f), random, ramp, step,
    macros[0], macros[1], macros[2], macros[3], env[0] * velocity, env[1] * velocity, env[2] * velocity};
  const float voice[] = {0, env[0], env[1], velocity, (random + 1.f) * .5f};
  for (int i = 0; i < PercPatch::kRoutes; ++i) {
    int source, destination;
    float depth;
    if (!patch.routeAt(i, source, destination, depth)) continue;
    if (source < PS_SOURCES) amounts[destination] += depth * local[source];
    else if (transMod) {
      const int src = source - kPercTransMod;
      const float value = src >= MS_SLOT1 ? transMod->source[src]
        : transMod->bipolar[src] ? voice[src] * 2.f - 1.f : voice[src];
      amounts[destination] += depth * value;
    }
  }
}

void PercVoice::render(const PercPatch& patch, float semitones, float bpm, const float* macros, float& left, float& right, const PercTransModInputs* transMod) {
  left = right = 0;
  if (ended) return;
  const float fs = sr * os;
  if (repeated < repeats && time + .5 / sr >= nextRepeat) {
    ++repeated;
    lastRepeat = nextRepeat;
    nextRepeat += value[PS_INTERVAL];
    for (auto& p : partial) p.damping = 1;
    // Keep signal and filter phase continuous through a repeated envelope.
    control = 0;
  }
  if (repeats) {
    const double progress = (time - lastRepeat) / (nextRepeat - lastRepeat);
    ramp = Clamp(1.f - ((float)repeated + (float)progress) / repeats, 0.f, 1.f);
  }
  float lfo[2];
  for (int j = 0; j < 2; ++j) {
    int i = PS_LFO1_RATE + j * 6;
    lfo[j] = Lfo(Wrap(lfoPhase[j] + value[i + 2]), (int)value[i + 1]);
    if (value[i + 5]) lfo[j] = .5f + .5f * lfo[j];
  }
  if (!control) {
    for (int i = 0; i < PS_COUNT; ++i) target[i] = patch.get(i);
    float mod[PS_COUNT] = {};
    modulation(patch, macros, transMod, lfo, mod);
    for (int i = 0; i < PS_COUNT; ++i) {
      if (mod[i] != 0) target[i] = Fit(i, PercFromUnit(i, PercToUnit(i, target[i]) + mod[i]));
      if (!initialized || kPercParams[i].option) value[i] = target[i];
      delta[i] = kPercParams[i].option ? 0.f : (target[i] - value[i]) / controlPeriod;
    }
    float r[8], w[8], d[8];
    PercSpectrum((int)target[PS_SPECTRUM], target[PS_PEAK_PART], target[PS_ROLL], target[PS_SPACE], target[PS_DAMP], r, w, d);
    for (int i = 0; i < 8; ++i) {
      d[i] = expf(-(d[i] + target[PS_PART_DAMP + i]) / fs);
      r[i] *= exp2f(target[PS_PART_PITCH + i] / 12);
      w[i] *= target[PS_PART_GAIN + i];
      if (!initialized) { ratio[i] = r[i]; weight[i] = w[i]; dampingStep[i] = d[i]; }
      ratioDelta[i] = (r[i] - ratio[i]) / controlPeriod;
      weightDelta[i] = (w[i] - weight[i]) / controlPeriod;
      dampDelta[i] = (d[i] - dampingStep[i]) / controlPeriod;
    }
    const float fg = tanf(pi * Min(target[PS_CUTOFF], sr * .45f) / fs);
    const float ng = tanf(pi * Min(target[PS_NOISE_TONE], sr * .45f) / fs);
    if (!initialized) { filterG = fg; noiseG = ng; }
    filterGDelta = (fg - filterG) / controlPeriod;
    noiseGDelta = (ng - noiseG) / controlPeriod;
    initialized = true;
  }
  control = (control + 1) % controlPeriod;
  for (int i = 0; i < PS_PART_PITCH; ++i) value[i] += delta[i];
  for (int i = PS_PART_PHASE; i < PS_SAMPLE_PAN; ++i) value[i] += delta[i];
  for (int i = 0; i < 8; ++i) {
    ratio[i] += ratioDelta[i];
    weight[i] += weightDelta[i];
    dampingStep[i] += dampDelta[i];
  }
  filterG += filterGDelta;
  noiseG += noiseGDelta;
  const float t = (float)Max(0.0, time - lastRepeat);
  for (int i = 0; i < 3; ++i) {
    const float* e = value + PS_AMP_A + 5 * i;
    env[i] = PercEnvelope(t, e[0], e[1], e[2], e[3]) * Mix(1.f, velocity, e[4]);
  }
  if (t >= value[PS_AMP_A] + value[PS_AMP_H] + value[PS_AMP_D] && repeated == repeats) {
    ended = true;
    return;
  }
  const float shInc = PercClockRate(value[PS_SH_RATE], value[PS_SH_SYNC] != 0, bpm) / sr;
  shPhase += shInc;
  if (shPhase >= 1) { shPhase = Wrap(shPhase); shTarget = Random(rng[2]); }
  shValue += (shTarget - shValue) / (1 + sr * value[PS_SH_SLEW]);
  const float base = Min(440 * exp2f((60 - 69 + value[PS_PITCH] + .01f * value[PS_FINE] + semitones) / 12), sr * .44f);
  const float subStep = base / (float)(1 << (int)value[PS_SUB_OCT]) / fs;
  const float lfoStep[2] = {
    PercClockRate(value[PS_LFO1_RATE], value[PS_LFO1_SYNC] != 0, bpm) / fs,
    PercClockRate(value[PS_LFO2_RATE], value[PS_LFO2_SYNC] != 0, bpm) / fs
  };
  const float sync = value[PS_SYNC], pwm = value[PS_WIDTH], shape = value[PS_SHAPE];
  const float preGain = 1 + 19 * value[PS_PRE] * value[PS_PRE], postGain = 1 + 19 * value[PS_POST] * value[PS_POST];
  const float width = .08f + 2.3f * value[PS_NOISE_BW];
  const float k = 1.414214f - 1.494214f * value[PS_RESO];
  const float filterDrive = value[PS_FILTER_DRIVE];
  float frame[2] = {};
  for (int j = 0; j < os; ++j) {
    float fm = Lfo(Wrap(lfoPhase[0] + value[PS_LFO1_PHASE]), (int)value[PS_LFO1_WAVE]);
    if (value[PS_LFO1_UNI]) fm = .5f + .5f * fm;
    const float cloudHz = base * exp2f(value[PS_FM] * fm / 12 + 3 * sync);
    const float sub = value[PS_SUB] * sinf(2 * pi * subPhase);
    const float nextSub = subPhase + subStep;
    const bool reset = sync > 0 && nextSub >= 1;
    const float fraction = reset ? (1 - subPhase) / subStep : 1;
    float cloud = 0;
    if (value[PS_CLOUD] > 0) for (int i = 0; i < 8; ++i) {
      auto& p = partial[i];
      const float phaseOffset = value[PS_PHASE] * (i + 1) + value[PS_PART_PHASE + i];
      p.phase = Wrap(p.phase + phaseOffset - p.phaseOffset);
      p.phaseOffset = phaseOffset;
      const float hz = cloudHz * ratio[i];
      const float dt = Clamp(hz / fs, .000001f, .45f);
      const float fade = Clamp((.48f - hz / sr) * 16, 0.f, 1.f);
      float s = Wave(p.phase, dt, shape, pwm) + p.syncResidual;
      p.syncResidual = 0;
      if (reset) {
        const float before = Wrap(p.phase + dt * fraction);
        const float after = Wrap(phaseOffset);
        const float jump = Wave(after, dt, shape, pwm) - Wave(before, dt, shape, pwm);
        s += .5f * jump * (1 - fraction) * (1 - fraction);
        p.syncResidual = -.5f * jump * fraction * fraction;
        p.phase = Wrap(after + dt * (1 - fraction));
      } else p.phase = Wrap(p.phase + dt);
      cloud += s * fade * weight[i] * p.damping;
      p.damping = Tiny(p.damping * dampingStep[i]);
    }
    subPhase = Wrap(nextSub);
    float white[2] = {};
    if (value[PS_NOISE] > 0) {
      white[0] = 2 * noise[0].run(Random(rng[0]), noiseG, width, PS_BP, true, 0);
      white[1] = 2 * noise[1].run(Random(rng[1]), noiseG, width, PS_BP, true, 0);
    }
    const float common = value[PS_CLOUD] * cloud + sub;
    const float mid = .5f * (white[0] + white[1]);
    for (int ch = 0; ch < 2; ++ch) {
      float x = .65f * (common + value[PS_NOISE] * Mix(mid, white[ch], value[PS_STEREO]));
      const int pre = (int)value[PS_PRE_MODE], post = (int)value[PS_POST_MODE];
      if (pre && value[PS_PRE] > 0) x = Mix(x, PercDrive(pre, x * preGain), Min(1.f, 8 * value[PS_PRE]));
      x = filter[ch].run(x, filterG, k, (int)value[PS_FILTER], value[PS_MODEL] != 0, filterDrive);
      if (post && value[PS_POST] > 0) x = Mix(x, PercDrive(post, x * postGain), Min(1.f, 8 * value[PS_POST]));
      if (os > 1) {
        constexpr float poles[] = {1.961571f, 1.662939f, 1.111140f, .390181f};
        for (int pole = 0; pole < 4; ++pole)
          x = lowpass[ch][pole].run(x, decimationG, poles[pole], PS_LP12, true, 0);
      }
      frame[ch] = x;
    }
    for (int i = 0; i < 2; ++i) lfoPhase[i] = Wrap(lfoPhase[i] + lfoStep[i]);
  }
  const float level = env[0] * value[PS_LEVEL];
  for (int ch = 0; ch < 2; ++ch) {
    float y = Tiny(frame[ch] - lastDC[ch] + dcPole * outDC[ch]);
    outDC[ch] = y;
    lastDC[ch] = frame[ch];
    frame[ch] = y * level;
  }
  left = frame[0] * (1 - Max(0.f, value[PS_PAN]));
  right = frame[1] * (1 + Min(0.f, value[PS_PAN]));
  if (!isfinite(left) || !isfinite(right)) { left = right = 0; ended = true; }
  time += 1.0 / sr;
}

struct AftershockPreset {
  const char* name;
  const char* category;
  int base;
  float pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack;
  int variant;
};
static constexpr AftershockPreset kAftershockPresets[] = {
#define AS_PRESET(name, category, base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack) \
  {name, category, base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack, -1},
#include "aftershock_presets.inc"
#undef AS_PRESET
#define AS_VARIANT(name, category, base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack, variant) \
  {name, category, base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack, variant},
#include "aftershock_expansion.inc"
#undef AS_VARIANT
};
static constexpr int kOriginalPercPresets = 20;
const char* const kPercPresets[] = {
  "Deep Coil", "Long Sub", "Punch Circuit", "Warehouse Kick", "Skin Tension",
  "Wire Snare", "Steel Snare", "Noise Hat", "FM Hat", "Alloy Cymbal",
  "Room Clap", "Short Rim", "Twin Bell", "Circuit Tom", "Hand Drum",
  "Glass Bell", "Sheet Impact", "Tuned Block", "Pulse Bass", "Moving Metal",
#define AS_PRESET(name, category, base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack) name,
#include "aftershock_presets.inc"
#undef AS_PRESET
#define AS_VARIANT(name, category, base, pitch, decay, sweep, cutoff, noise, cloud, sub, drive, attack, variant) name,
#include "aftershock_expansion.inc"
#undef AS_VARIANT
};
const int kPercPresetCount = sizeof kPercPresets / sizeof *kPercPresets;
const char* PercPresetCategory(int i) {
  static const char* const original[] = {
    "Kicks", "Kicks", "Kicks", "Kicks", "Kicks", "Snares", "Snares", "Hats", "Hats", "Cymbals",
    "Claps and percussion", "Claps and percussion", "Claps and percussion", "Toms", "Claps and percussion",
    "Cymbals", "Cymbals", "Claps and percussion", "Bass and textures", "Bass and textures"
  };
  if (i < 0 || i >= kPercPresetCount) return "";
  return i < kOriginalPercPresets ? original[i] : kAftershockPresets[i - kOriginalPercPresets].category;
}
void PercPreset(PercPatch& p, int i) {
  if (i >= kOriginalPercPresets && i < kPercPresetCount) {
    const auto& v = kAftershockPresets[i - kOriginalPercPresets];
    PercPreset(p, v.base);
    p.set(PS_PITCH, v.pitch); p.set(PS_AMP_D, v.decay); p.set(PS_AMP_A, v.attack);
    p.set(PS_CUTOFF, v.cutoff); p.set(PS_NOISE, v.noise); p.set(PS_CLOUD, v.cloud);
    p.set(PS_SUB, v.sub); p.set(PS_PRE, v.drive);
    p.setRoute(PS_SRC_FAST, PS_PITCH, v.sweep / 144.f);
    if (v.variant >= 0) {
      // Vary the excitation and resonances as well as the main envelope.
      static constexpr float width[] = {.50f, .38f, .61f, .44f, .70f, .32f};
      static constexpr float shape[] = {1.f, .91f, .76f, .98f, .84f, .68f};
      static constexpr float space[] = {.50f, .39f, .65f, .56f, .72f, .32f};
      static constexpr float damp[] = {.45f, .57f, .34f, .63f, .40f, .72f};
      static constexpr float curve[] = {.78f, .88f, .65f, .82f, .59f, .94f};
      const int j = Clamp(v.variant, 0, 5);
      p.set(PS_SHAPE, shape[j]);
      p.set(PS_WIDTH, width[j]);
      p.set(PS_SPACE, space[j]);
      p.set(PS_DAMP, damp[j]);
      p.set(PS_AMP_C, curve[j]);
      if (!strcmp(v.category, "Hats") || !strcmp(v.category, "Cymbals") || !strcmp(v.category, "Shakers")) {
        p.set(PS_SPECTRUM, (float)PS_CLUSTER);
        p.set(PS_NOISE_TONE, Min(20000.f, v.cutoff * (.81f + .035f * j)));
        p.set(PS_NOISE_BW, .45f + .09f * j);
        p.set(PS_STEREO, .25f + .10f * j);
      } else if (!strcmp(v.category, "Bass and textures")) {
        p.set(PS_LFO2_RATE, .4f + .65f * j);
        if (v.base == 19) p.setRoute(PS_SRC_LFO2, PS_SPACE, .12f + .04f * j);
      } else {
        p.set(PS_RESO, .06f + .035f * j);
        p.set(PS_FAST_D, .018f + .006f * j);
      }
    }
    return;
  }
  struct Sound { float pitch, shape, peak, roll, space, damp, cloud, noise, sub, decay, sweep, tone, cutoff, drive;
                 int spectrum, filter, distortion; };
  static constexpr Sound sounds[] = {
    {-26, 1, 0, .14f, .5f, .5f, .7f, .05f, .55f, .48f, 27, 1700, 3400, .1f, 0, PS_LP12, PS_OTA},
    {-27, 1, 0, 0, .5f, .75f, .4f, 0, .85f, 1.4f, 19, 650, 2000, .09f, 0, PS_LP12, PS_DIODE},
    {-25, .92f, 0, .22f, .53f, .55f, .95f, .17f, .2f, .31f, 38, 4100, 4200, .17f, 0, PS_LP12, PS_OPAMP},
    {-24, .81f, .15f, .38f, .53f, .35f, 1.1f, .18f, .45f, .57f, 35, 5100, 3000, .48f, 0, PS_LP24, PS_CLIP},
    {-22, 1, .14f, .48f, .5f, .72f, .95f, .23f, .22f, .32f, 19, 1500, 3800, .14f, 0, PS_LP12, PS_OTA},
    {-9, .88f, .18f, .55f, .43f, .81f, .6f, 1.36f, 0, .22f, 11, 2650, 8100, .14f, 0, PS_LP12, PS_DIODE},
    {-3, .48f, .69f, .61f, .81f, .58f, .8f, 1.32f, 0, .25f, 5, 3350, 3400, .26f, 1, PS_HP_BP, PS_OPAMP},
    {19, .56f, .6f, .8f, .76f, .32f, .12f, 1.65f, 0, .09f, 0, 9350, 4900, .13f, 1, PS_HP12, PS_OTA},
    {13, .52f, .68f, .88f, .64f, .23f, .85f, .62f, 0, .115f, 0, 8500, 5670, .21f, 1, PS_HP12, PS_FOLD},
    {17, .41f, .66f, .93f, .89f, .25f, .45f, 1.25f, 0, 1.34f, 0, 8500, 4680, .17f, 0, PS_HP_BP, PS_OTA},
    {-1, .9f, .21f, .54f, .6f, .33f, .11f, 1.51f, 0, .16f, 0, 1750, 1190, .22f, 0, PS_HP_BP, PS_HALF},
    {4, .45f, .36f, .33f, .54f, .63f, .94f, .18f, 0, .038f, 9, 3500, 1140, .24f, 0, PS_HP12, PS_DIODE},
    {2, .5f, .24f, .22f, .93f, .27f, .75f, .05f, 0, .43f, 0, 2550, 740, .1f, 1, PS_BP, PS_OTA},
    {-14, .94f, .21f, .39f, .45f, .51f, .83f, .11f, .21f, .37f, 18, 2400, 4350, .11f, 0, PS_LP12, PS_OTA},
    {-8, .97f, .3f, .51f, .52f, .73f, .94f, .2f, 0, .36f, 8, 1770, 5230, .1f, 0, PS_LP12, PS_DIODE},
    {9, 1, .33f, .53f, .62f, .33f, .9f, .02f, .04f, 1.8f, 0, 4100, 8400, .07f, 0, PS_LP12, PS_OPAMP},
    {-7, .15f, .83f, .91f, .76f, .33f, 1, 1.2f, .18f, .88f, 4, 2300, 2200, .38f, 2, PS_NOTCH, PS_FOLD},
    {0, 1, .16f, .34f, .5f, .48f, .86f, .15f, .05f, .23f, 1, 2600, 5550, .11f, 0, PS_LP12, PS_OTA},
    {-20, .5f, .09f, .25f, .17f, .1f, .68f, 0, .51f, 1.1f, 3, 1100, 1560, .19f, 1, PS_LP24, PS_OPAMP},
    {-2, .41f, .47f, .75f, .43f, .37f, .73f, .35f, .12f, 3.3f, 0, 6600, 6800, .2f, 0, PS_PEAK, PS_BIAS}
  };
  static_assert(sizeof sounds / sizeof *sounds == kOriginalPercPresets);
  if (i < 0 || i >= kPercPresetCount) return;
  auto& v = sounds[i];
  PercPatch next;
  next.mode = AtomicLoad(&p.mode);
  for (int slot = 0; slot < PercPatch::kRoutes; ++slot) {
    int source, destination;
    float depth;
    if (p.routeAt(slot, source, destination, depth) && source > kPercTransMod) next.setRoute(source, destination, depth);
  }
  next.set(PS_LEVEL, p.get(PS_LEVEL));
  next.set(PS_PAN, p.get(PS_PAN));
  next.set(PS_SAMPLE_LEVEL, p.get(PS_SAMPLE_LEVEL));
  next.set(PS_SAMPLE_PAN, p.get(PS_SAMPLE_PAN));
  for (int parameter = PS_BALANCE; parameter < PS_COUNT; ++parameter) next.set(parameter, p.get(parameter));
  next.set(PS_PITCH, v.pitch); next.set(PS_SHAPE, v.shape);
  next.set(PS_PEAK_PART, v.peak); next.set(PS_ROLL, v.roll); next.set(PS_SPACE, v.space); next.set(PS_DAMP, v.damp);
  next.set(PS_CLOUD, v.cloud); next.set(PS_NOISE, v.noise); next.set(PS_SUB, v.sub);
  next.set(PS_AMP_D, v.decay); next.set(PS_NOISE_TONE, v.tone); next.set(PS_CUTOFF, v.cutoff);
  next.set(PS_PRE, v.drive); next.set(PS_PRE_MODE, (float)v.distortion);
  next.set(PS_SPECTRUM, (float)v.spectrum); next.set(PS_FILTER, (float)v.filter);
  if (v.sweep) next.setRoute(PS_SRC_FAST, PS_PITCH, v.sweep / 144);
  if (i == 8 || i == 9 || i == 16 || i == 19) {
    next.set(PS_FM, i == 19 ? 8.f : 17.f);
    next.set(PS_LFO1_RATE, i == 19 ? 360.f : 920.f);
  }
  if (i == 10) {
    next.set(PS_AMP_A, .0006f); next.set(PS_AMP_C, .92f);
    next.set(PS_REPEATS, 3); next.set(PS_INTERVAL, .0105f);
    next.setRoute(PS_SRC_RAMP, PS_AMP_D, -.43f);
  }
  if (i == 12) next.set(PS_WIDTH, .39f);
  if (i == 18) next.set(PS_AMP_H, .11f);
  if (i == 19) {
    next.set(PS_SYNC, .31f); next.set(PS_AMP_A, .13f); next.set(PS_LFO2_RATE, 2.8f);
    next.setRoute(PS_SRC_LFO2, PS_PEAK_PART, .36f);
    next.setRoute(PS_SRC_SH, PS_SPACE, .31f);
    next.setRoute(PS_SRC_SLOW, PS_CUTOFF, -.31f);
  }
  p = next;
}
