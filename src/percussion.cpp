#include "percussion.h"

const PercParam kPercParams[] = {
  {"Pitch", -72, 72, -24, " st"}, {"Fine", -100, 100, 0, " ct"}, {"Shape", 0, 1, 1, ""},
  {"Pulse width", .04f, .96f, .5f, ""}, {"Hard sync", 0, 1, 0, ""}, {"FM", 0, 48, 0, " st"},
  {"Phase", 0, 1, 0, ""}, {"Harmonics mode", 0, 2, 0, "", false, true}, {"Peak", 0, 1, 0, ""},
  {"Roll", 0, 1, .2f, ""}, {"Space", 0, 1, .5f, ""}, {"Harmonic decay", 0, 1, .45f, ""},
  {"Oscillator level", 0, 2, .8f, ""}, {"Noise", 0, 2, 0, ""}, {"Sub", 0, 2, .25f, ""},
  {"Sub octave", 1, 3, 1, "", false, true}, {"Noise tone", 6.875f, 28160, 3200, " Hz", true},
  {"Noise width", 0, 1, .65f, ""}, {"Stereo", 0, 1, .55f, ""},
  {"Pre model", 0, 7, 0, "", false, true}, {"Pre drive", 0, 1, 0, ""},
  {"Filter model", 0, 1, 1, "", false, true}, {"Response", 0, 9, 0, "", false, true},
  {"Cutoff", 6.875f, 28160, 7500, " Hz", true}, {"Resonance", 0, 1, .1f, ""}, {"Filter drive", 0, 1, 0, ""},
  {"Post model", 0, 7, 0, "", false, true}, {"Post drive", 0, 1, 0, ""},
  {"Attack", 0, 10, .0002f, " s", true}, {"Hold", 0, 5, 0, " s", true},
  {"Decay", .0001f, 10, .36f, " s", true}, {"Curve", 0, 1, .78f, ""}, {"Velocity", 0, 1, .7f, ""},
  {"Attack", 0, 10, 0, " s", true}, {"Hold", 0, .25f, 0, " s", true},
  {"Decay", .0001f, 10, .055f, " s", true}, {"Curve", 0, 1, .85f, ""}, {"Velocity", 0, 1, 0, ""},
  {"Attack", 0, 10, 0, " s", true}, {"Hold", 0, 2.5f, 0, " s", true},
  {"Decay", .0001f, 10, .45f, " s", true}, {"Curve", 0, 1, .6f, ""}, {"Velocity", 0, 1, 0, ""},
  {"LFO 1 rate", .01f, 1024, 10, " Hz", true}, {"LFO 1 shape", 0, 4, 0, ""},
  {"LFO 1 phase", 0, 1, 0, ""}, {"LFO 1 sync", 0, 1, 0, "", false, true},
  {"LFO 1 free", 0, 1, 0, "", false, true}, {"LFO 1 unipolar", 0, 1, 0, "", false, true},
  {"LFO 2 rate", .01f, 1024, 2, " Hz", true}, {"LFO 2 shape", 0, 4, 0, ""},
  {"LFO 2 phase", 0, 1, 0, ""}, {"LFO 2 sync", 0, 1, 0, "", false, true},
  {"LFO 2 free", 0, 1, 0, "", false, true}, {"LFO 2 unipolar", 0, 1, 0, "", false, true},
  {"S&H rate", .01f, 1024, 8, " Hz", true}, {"S&H slew", 0, .5f, .012f, " s", true},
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
  {"Noise peak", 0, 1, 0, ""},
  {"Pre bypass", 0, 1, 0, "", false, true},
  {"Post bypass", 0, 1, 0, "", false, true},
  {"Aftershock control 1", 0, 1, .5f, ""},
  {"Aftershock control 2", 0, 1, .5f, ""},
  {"Aftershock control 3", 0, 1, .5f, ""},
  {"Aftershock control 4", 0, 1, .5f, ""},
  {"Tremor fader response", 0, 1, 0, "", false, true},
  {"Tremor filter mode", -1, 1, -1, ""},
  {"Source polarity flags", 0, 4194303, 0, "", false, true},
  {"Aftershock phase invert", 0, 1, 0, "", false, true},

};
static_assert(__atomic_always_lock_free(sizeof(float), nullptr));
static_assert(sizeof kPercParams / sizeof *kPercParams == PS_COUNT);
const char* const kPercSources[] = {
  "Amp", "Fast", "Slow", "LFO 1", "LFO 2", "S&H", "Velocity", "MIDI note", "Random", "Repeat ramp", "Step cutoff",
  "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Amp × velocity", "Fast × velocity", "Slow × velocity"
};
const char* PercLocalSourceName(int source) {
  if (source >= 0 && source < PS_SOURCES) return kPercSources[source];
  if (source == kPercGlfo1) return "GLFO 1";
  if (source == kPercGlfo2) return "GLFO 2";
  static const char* const macros[] = {"AS control 1", "AS control 2", "AS control 3", "AS control 4"};
  static const char* const graphs[] = {"Graph 1", "Graph 2", "Graph 3", "Graph 4"};
  if (source >= kPercAsMacro1 && source <= kPercAsMacro4) return macros[source - kPercAsMacro1];
  if (source >= kPercGraph1 && source <= kPercGraph4) return graphs[source - kPercGraph1];
  return "Source";
}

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
static bool TremorFader(int i) {
  return i == PS_CLOUD || i == PS_NOISE || i == PS_SUB || i == PS_LEVEL;
}
static float TremorFaderGain(float travel) {
  travel = Clamp(travel, 0.f, 1.f);
  return 2 * travel * travel * travel;
}
static float TremorFaderTravel(float gain) {
  return cbrtf(Clamp(gain / 2, 0.f, 1.f));
}

PercPatch::PercPatch() {
  for (int i = 0; i < PS_COUNT; ++i) value[i] = kPercParams[i].initial;
}
PercPatch& PercPatch::operator=(const PercPatch& p) {
  if (this == &p) return *this;
  for (int i = 0; i < PS_COUNT; ++i) set(i, p.get(i));
  for (int i = 0; i < kRoutes; ++i) AtomicStore(&route[i], AtomicLoad(&p.route[i]));
  for (int i = 0; i < 4; ++i) setGraph(i, p.getGraph(i));
  AtomicStore(&mode, AtomicLoad(&p.mode));
  return *this;
}
void PercPatch::setGraph(int index, const PercGraph& graph) {
  if (index < 0 || index >= 4) return;
  auto& g = graphs[index];
  AtomicStore(&g.length, 0);
  float step = isfinite(graph.stepBeats) ? Clamp(graph.stepBeats, .001f, 64.f) : .25f;
  __atomic_store(&g.stepBeats, &step, __ATOMIC_RELAXED);
  for (int i = 0; i < 128; ++i) AtomicStore(&g.value[i], (u8)Min((int)graph.value[i], 127));
  AtomicStore(&g.length, Clamp(graph.length, 0, 128));
}
PercGraph PercPatch::getGraph(int index) const {
  PercGraph out;
  if (index < 0 || index >= 4) return out;
  const auto& g = graphs[index];
  out.length = AtomicLoad(&g.length);
  __atomic_load(&g.stepBeats, &out.stepBeats, __ATOMIC_RELAXED);
  for (int i = 0; i < 128; ++i) out.value[i] = AtomicLoad(&g.value[i]);
  return out;
}
float PercPatch::graphValue(int index, double beat) const {
  if (index < 0 || index >= 4 || !isfinite(beat)) return 0;
  const auto& g = graphs[index];
  const int length = AtomicLoad(&g.length);
  float step;
  __atomic_load(&g.stepBeats, &step, __ATOMIC_RELAXED);
  if (length <= 0 || length > 128 || step <= 0) return 0;
  double pos = fmod(floor(beat / step), (double)length);
  if (pos < 0) pos += length;
  return AtomicLoad(&g.value[(int)pos]) / 127.f;
}
Str PercGraphText(const PercGraph& graph) {
  char hex[257];
  const int n = Clamp(graph.length, 0, 128);
  for (int i = 0; i < n; ++i) snprintf(hex + 2 * i, 3, "%02x", (unsigned)graph.value[i]);
  hex[2 * n] = 0;
  char text[288];
  snprintf(text, sizeof text, "%.9g %s", graph.stepBeats, hex);
  return Str(text);
}
bool PercParseGraph(const char* text, PercGraph& graph) {
  float step; int used = 0;
  if (!text || sscanf(text, "%f %n", &step, &used) != 1 || !used ||
      !isfinite(step) || step < .001f || step > 64.f) return false;
  const char* hex = text + used;
  size_t n = strspn(hex, "0123456789abcdefABCDEF");
  if (!n || n > 256 || n % 2 || (hex[n] && hex[n] != '\n' && hex[n] != '\r')) return false;
  PercGraph next; next.stepBeats = step; next.length = (int)n / 2;
  for (int i = 0; i < next.length; ++i) {
    char pair[3] = {hex[2*i], hex[2*i+1], 0};
    int v = (int)strtol(pair, nullptr, 16);
    if (v > 127) return false;
    next.value[i] = (u8)v;
  }
  graph = next;
  return true;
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
  if (!PercValidSource(src) || !PercModDestination(dst) || !isfinite(d)) return;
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
    if (routeAt(i, src, dst, amount) && src > kPercTransMod && src < kPercTransMod + MS_COUNT && (destination < 0 || dst == destination))
      sources |= 1u << (src - kPercTransMod);
  }
  return sources;
}
bool PercPatch::modified() const {
  if (AtomicLoad(&mode) != PS_SAMPLE) return true;
  for (int i = 0; i < PS_COUNT; ++i) if (get(i) != kPercParams[i].initial) return true;
  for (int i = 0; i < 4; ++i) if (AtomicLoad(&graphs[i].length)) return true;
  for (const auto& slot : route) if (AtomicLoad(&slot)) return true;
  return false;
}
bool PercPatch::equals(const PercPatch& p) const {
  if (AtomicLoad(&mode) != AtomicLoad(&p.mode)) return false;
  for (int i = 0; i < PS_COUNT; ++i) if (get(i) != p.get(i)) return false;
  for (int i = 0; i < 4; ++i) {
    const PercGraph a = getGraph(i), b = p.getGraph(i);
    if (a.length != b.length || (a.length && (a.stepBeats != b.stepBeats || memcmp(a.value, b.value, a.length)))) return false;
  }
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
  for (int i = 0; i < 4; ++i) {
    const PercGraph g = patch.getGraph(i);
    if (g.length) {
      char graphLine[312];
      snprintf(graphLine, sizeof graphLine, "graph %d %s\n", i, PercGraphText(g).c());
      text += graphLine;
    }
  }
  text += "end\n";
  return text;
}

bool PercLoadSynthPreset(const char* text, PercPatch& patch) {
  constexpr int headerLength = sizeof kSynthPresetHeader - 1;
  if (strncmp(text, kSynthPresetHeader, headerLength)) return false;
  PercPatch next(patch);
  next.removeRoutes();
  for (int i = 0; i < 4; ++i) next.setGraph(i, PercGraph());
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
               PercValidSource(source) &&
               PercSynthParam(parameter) && isfinite(value)) {
      next.setRoute(source, parameter, value);
      if (value != 0 && next.depth(source, parameter) == 0) return false;
    } else if (sscanf(line, "graph %d %n", &source, &count) == 1 && count && source >= 0 && source < 4) {
      PercGraph graph;
      if (!PercParseGraph(line + count, graph)) return false;
      next.setGraph(source, graph);
    } else return false;
    line = end + 1;
  }
  return false;
}

// Tremor uses a shared time law with separate Amp, Fast and Slow multipliers.
static bool PercTremorTime(int i) {
  return i == PS_AMP_A || i == PS_AMP_H || i == PS_AMP_D ||
         i == PS_FAST_A || i == PS_FAST_H || i == PS_FAST_D ||
         i == PS_SLOW_A || i == PS_SLOW_H || i == PS_SLOW_D;
}
static bool PercTremorHold(int i) {
  return i == PS_AMP_H || i == PS_FAST_H || i == PS_SLOW_H;
}

static float PercTremorTimeScale(int i) {
  if (i >= PS_FAST_A && i <= PS_FAST_D) return .05f;
  if (i >= PS_SLOW_A && i <= PS_SLOW_D) return .5f;
  return 1.f;
}

float PercToUnit(int i, float value) {
  auto& p = kPercParams[i];
  value = Fit(i, value);
  if (PercTremorTime(i)) {
    const float seconds = value / PercTremorTimeScale(i);
    const float power = PercTremorHold(i) ? seconds / 5.f : (seconds - .004f) / 9.996f;
    return powf(Clamp(power, 0.f, 1.f), .4f);
  }
  if (!p.log) return (value - p.lo) / (p.hi - p.lo);
  const float offset = p.lo == 0 ? .0001f : 0;
  return logf((value + offset) / (p.lo + offset)) / logf((p.hi + offset) / (p.lo + offset));
}
float PercFromUnit(int i, float t) {
  auto& p = kPercParams[i];
  t = Clamp(t, 0.f, 1.f);
  if (PercTremorTime(i)) {
    const float power = powf(t, 2.5f);
    return PercTremorTimeScale(i) * (PercTremorHold(i) ? 5.f * power : .004f + 9.996f * power);
  }
  if (!p.log) return Mix(p.lo, p.hi, t);
  const float offset = p.lo == 0 ? .0001f : 0;
  return (p.lo + offset) * powf((p.hi + offset) / (p.lo + offset), t) - offset;
}

// Imported controls retain the original normalized travel where the native
// parameter uses different units. Routes must operate in that same travel.
float PercTremorToUnit(int i, float v) {
  if (TremorFader(i)) return TremorFaderTravel(v);
  if (i == PS_PRE_MODE || i == PS_POST_MODE) return Clamp((v - 1) / 6, 0.f, 1.f);
  if (i == PS_TREMOR_FILTER_MODE) return Clamp(v, 0.f, 1.f);
  if (i == PS_FILTER) return v == PS_BYPASS ? 0.f : 1.f;
  if (i == PS_SPECTRUM) return v == PS_OVERTONES ? 1.f : 0.f;
  if (i == PS_PITCH) return (v + 60.f) / 127.f;
  if (i == PS_NOISE_TONE) return powf(Clamp((v - 30) / 14970, 0.f, 1.f), .25f);
  if (i == PS_CUTOFF) return (log2f(Max(v, 1.f) / 440.f) + 6.f) / 12.f;
  if (i == PS_LFO1_RATE || i == PS_LFO2_RATE || i == PS_SH_RATE)
    return (log2f(Max(v, .001f)) + 2.f) / 12.f;
  return PercToUnit(i, v);
}
float PercTremorFromUnit(int i, float u) {
  u = Clamp(u, 0.f, 1.f);
  if (TremorFader(i)) return TremorFaderGain(u);
  if (i == PS_PRE_MODE || i == PS_POST_MODE) return 1 + roundf(6 * u);
  if (i == PS_TREMOR_FILTER_MODE) return u;
  if (i == PS_FILTER) return u >= .5f ? PS_LP12 : PS_BYPASS;
  if (i == PS_SPECTRUM) return u > .5f ? PS_OVERTONES : PS_MEMBRANE;
  if (i == PS_PITCH) return 127.f * u - 60.f;
  if (i == PS_NOISE_TONE) return 30 + 14970 * u * u * u * u;
  if (i == PS_CUTOFF) return Fit(i, 440.f * exp2f(12.f * u - 6.f));
  if (i == PS_LFO1_RATE || i == PS_LFO2_RATE || i == PS_SH_RATE)
    return Fit(i, exp2f(12.f * u - 2.f));
  return PercFromUnit(i, u);
}
float PercPatch::toUnit(int param, float v) const {
  return get(PS_TREMOR_FADERS) ? Clamp(PercTremorToUnit(param, v), 0.f, 1.f) : PercToUnit(param, v);
}
float PercPatch::fromUnit(int param, float v) const {
  return get(PS_TREMOR_FADERS) ? PercTremorFromUnit(param, v) : PercFromUnit(param, v);
}
void PercSpectrum(int mode, float peak, float roll, float space, float decay,
                  float* ratios, float* weights, float* damping) {
  // Tremor uses membrane or harmonic spacing. Legacy Cluster falls back to Membrane.
  constexpr float membrane[8] = {1, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.16f, 3.50f};
  constexpr float harmonic[8] = {0, 3, -3, 6, -6, 9, -9, 12};
  const float centre = peak * 7;
  const float rollSlope = 8 * (1 - roll) * (1 - roll);
  float sum = 0;
  for (int i = 0; i < 8; ++i) {
    const float distance = fabsf(i - centre);
    if (mode != PS_MEMBRANE) ratios[i] = exp2f(space * harmonic[i] / 12);
    else ratios[i] = 1 + 2 * space * (membrane[i] - 1);
    weights[i] = exp2f(-rollSlope * distance);
    // Convert exponential decay to the rate used by the per-sample smoother.
    damping[i] = 1.38629436f * decay * distance;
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
// Imported envelope decay uses the same power law in the display and voice.
float PercTremorEnvelope(float seconds, float a, float h, float d, float curve) {
  if (seconds < a) return seconds / a;
  const float x = Clamp(1 - (seconds - a - h) / Max(d, .0001f), 0.f, 1.f);
  return powf(x, 1 + 9 * curve * curve * curve);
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
  const float fb = Clamp((1.414214f - k) * 2.72f, 0.f, 4.08f) * (1 - .5f * drive);
  x *= 1 + 4 * drive;
  if (drive > 0) x /= sqrtf(1 + .25f * drive * x * x);
  const float gg = G * G;
  float u = (x - fb * H * (d + G * c + gg * b + gg * G * a)) / (1 + fb * gg * gg);
  if (fb > 3.8f) u /= sqrtf(1 + .12f * (fb - 3.8f) * u * u);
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

float PercVoice::Filter::tremorNoise(float x, float g, float k) {
  a = Tiny(a + g * b);
  b = Tiny(b + g * (x - k * b - a));
  const float first = b;
  a = Tiny(a + g * b);
  b = Tiny(b + g * (x - k * b - a));
  return .5f * (first + b);
}
static float TremorAsym(float x) {
  const float a = 2 * 5.0726f / (5.0726f + 4.234f);
  const float t = tanhf(x / 105.6f);
  return 105.6f * t / (1 + (a - 1) * t);
}
static float TremorDiode(float x) {
  const bool positive = x >= 0;
  const float v = Min(fabsf(x) * .728155f, 48.f);
  const float is = positive ? 5.09e-9f : 3.07e-9f;
  const float n = positive ? .05f : .049f;
  const float r = 4077.67f;
  float current = Max(0.f, (v - n * log1pf(v / (r * is))) / r);
  for (int j = 0; j < 3; ++j) {
    const float residual = r * current + n * log1pf(current / is) - v;
    current = Max(0.f, current - residual / (r + n / (current + is)));
  }
  return copysignf(1.37333f * Max(0.f, v - r * current), x);
}
static float TremorFilterDiode(float x) {
  const float v = .5f * fabsf(x), r = 1500.f, is = 5.09e-9f, n = .05f;
  float current = Max(0.f, (v - n * log1pf(v / (r * is))) / r);
  for (int j = 0; j < 3; ++j) {
    const float residual = r * current + n * log1pf(current / is) - v;
    current = Max(0.f, current - residual / (r + n / (current + is)));
  }
  return copysignf(2000 * current, x);
}
#include "aftershock_tables.inc"

static float TremorDrive(int mode, float x, float gain, float* state, const float* coeff) {
  const float z = x * gain;
  if (mode == 4) return Clamp(TremorSat(10 * z) / TremorSat(10 * gain), -1.f, 1.f);
  if (mode == 5) return .75f * Clamp(10 * z, -1.f, 1.f) / Clamp(10 * gain, -1.f, 1.f);
  if (mode == 6) {
    const float v = 10 * z;
    return TremorSat((3 * TremorSat(v) - 2 * v) / TremorSat(10 * gain));
  }
  const float high = coeff[0], low = coeff[1], dc = coeff[2];
  state[0] += high * (z - state[0]);
  state[1] += low * (state[0] - state[1]);
  float u = (state[0] - state[1]) * (1 - low);
  if (mode == 0) u = asTables.read(asTables.diode, 4096 + 64 * u);
  else if (mode == 1) u = asTables.soft(u);
  else {
    const float y = 20.1f * u;
    const float h = y < 0 ? (mode == 3 ? -1.f : -19.f) : 19.f;
    const float t = Clamp(y - h, -2.f, 2.f);
    if (y < (mode == 3 ? -1.f : -19.f) || y > 19.f)
      u = (h + t * (1 - .25f * t * t + .0625f * fabsf(t * t * t))) / 20.1f;
  }
  state[2] += high * (u - state[2]);
  const float out = state[2] - state[3];
  state[3] = Tiny(state[3] + dc * out);
  return out;
}

float PercVoice::Filter::tremor(float x, const float* k, int mode, bool fat, float dcStep) {
  const int key = mode + (fat ? 32 : 0);
  if (key != tremorMode) {
    a = b = c = d = dc = low2 = band2 = tap1 = tap2 = 0;
    tremorMode = key;
  }
  if (!fat) {
    auto limit = [](float y) { return 105.6f * asTables.soft(y / 105.6f); };
    static constexpr float weights[22][5] = {
      {0,0,1,0,0},{0,0,0,0,1},{0,-1,1,0,0},{0,0,2,-4,2},
      {1,-2,1,0,0},{1,-4,6,-4,1},{1,0,0,0,0},{1,-2,3,-2,1},
      {1,-2,1.25f,0,0},{0,0,4,-8,5},{0,-2,6,-6.5f,2.5f},
      {.25f,-.5f,1.25f,0,0},{1,-4,10,-12,5},{0,-.5f,1.5f,-3.5f,2.5f},
      {1,-4,10.25f,-12.5f,6.25f},{1,-2,2,0,0},{1,-4,8,-8,4},
      {0,0,1,-2,2},{1,-4,7,-6,2},{0,-2,6,-8,4},{.25f,-1,2.75f,-3.5f,2.5f},
      {1,-4,7.25f,-6.5f,2.5f}
    };
    const float input = 48 * x;
    const float u = input - dc - limit(k[1] * d);
    dc = Tiny(dc + dcStep * (input - dc));
    const float oa = a, ob = b, oc = c;
    a = Tiny(a + k[0] * limit(.74f * u + .26f * tap1 - a));
    b = Tiny(b + k[0] * limit(.74f * a + .26f * oa - b));
    c = Tiny(c + k[0] * limit(.74f * b + .26f * ob - c));
    d = Tiny(d + k[0] * limit(.74f * c + .26f * oc - d));
    tap1 = u;
    const float* w = weights[Clamp(mode, 0, 21)];
    return (w[0]*u + w[1]*a + w[2]*b + w[3]*c + w[4]*d) / 32;
  }
  float low = a + k[4] * TremorSat(b);
  float high = TremorSat(x) - low - k[2] * b - asTables.read(asTables.feedback, 4096 + 64 * b);
  float band = b + k[4] * TremorSat(high);
  a = Tiny(low); b = Tiny(band);
  const int kind = Clamp(mode, 0, 9) / 2;
  auto select = [kind](float l, float h, float v) {
    switch (kind) { case 0: return l; case 1: return h; case 2: return v;
      case 3: return l + h; default: return l - h; }
  };
  float out = select(low, high, band);
  const float smoothed = out + .25f * k[4] * (tap1 - out);
  tap1 = out;
  out = smoothed;
  if (mode & 1) {
    low = low2 + k[5] * TremorSat(band2);
    high = TremorSat(out) - low - k[3] * band2 - asTables.read(asTables.feedback, 4096 + 64 * band2);
    band = band2 + k[5] * TremorSat(high);
    low2 = Tiny(low); band2 = Tiny(band);
    out = select(low, high, band);
    const float v = out + .25f * k[5] * (tap2 - out);
    tap2 = out; out = v;
  }
  out = TremorSat(out);
  dc = Tiny(dc + dcStep * (out - dc));
  return out - dc;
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
float PercOscillatorShape(float phase, float shape, float pulseWidth, bool imported) {
  if (imported) {
    const float p = Wrap(phase), s = shape * 2 - 1;
    return 2 * (Max(-s, 0.f) * p + (1 - fabsf(s)) * (p > pulseWidth ? 1.f : 0.f) +
                Max(s, 0.f) * (1 - fabsf(2*p - 1))) - 1;
  }
  return Wave(Wrap(phase), 1.f / 256, shape, pulseWidth);
}

static float LfoAnchor(float p, int wave) {
  switch (wave) {
    case 1: return 1 - 4 * fabsf(p - .5f);
    case 2: return 2 * p - 1;
    case 3: return 1 - 2 * p;
    case 4: return p < .5f ? 1.f : -1.f;
    default: return sinf(2 * pi * p);
  }
}
static float Lfo(float p, float shape) {
  shape = Clamp(shape, 0.f, 4.f);
  const int a = (int)shape;
  const float t = shape - a;
  if (t == 0 || a == 4) return LfoAnchor(p, a);
  // Move the ramp's turning point through a triangle rather than cancelling
  // opposing saws halfway through the morph.
  if (a == 2) {
    const float peak = Clamp(t, .00001f, .99999f);
    return p < peak ? 1 - 2 * p / peak : -1 + 2 * (p - peak) / (1 - peak);
  }
  return Mix(LfoAnchor(p, a), LfoAnchor(p, a + 1), t);
}
float PercImportedLfoShape(float p, float shape) {
  p = Wrap(p);
  const float t = p < .25f ? p : p < .75f ? .5f - p : p - 1;
  const float anchors[] = {1 - 2 * p, p < .5f ? 1.f : -1.f,
    asTables.sinCycle(p), 4 * t, 2 * asinf(Clamp(4 * t, -1.f, 1.f)) / pi};
  shape = Clamp(shape, 0.f, 4.f);
  const int a = Min((int)shape, 3);
  return Mix(anchors[a], anchors[a + 1], shape - a);
}
float PercLfoShape(float phase, float wave) { return Lfo(Wrap(phase), wave); }
float PercGlobalLfo::get(int lfo, int param) const {
  float v;
  __atomic_load(&settings[lfo][param], &v, __ATOMIC_RELAXED);
  return v;
}
void PercGlobalLfo::set(int lfo, int param, float value) {
  if (lfo < 0 || lfo > 1 || param < 0 || param > 3 || !isfinite(value)) return;
  const float lo = param == 0 ? .01f : 0.f;
  const float hi = param == 0 ? (AtomicLoad(&imported) ? 1024.f : 128.f) : param == 1 ? 4.f : 1.f;
  value = Clamp(value, lo, hi);
  if (param == 3) value = roundf(value);
  __atomic_store(&settings[lfo][param], &value, __ATOMIC_RELAXED);
}
float PercGlobalLfo::output(int lfo) const {
  if (AtomicLoad(&imported)) return .5f + .5f * PercImportedLfoShape((float)phase[lfo] + get(lfo, 2), get(lfo, 1));
  return PercLfoShape((float)phase[lfo] + get(lfo, 2), get(lfo, 1));
}
void PercGlobalLfo::advance(int frames, double sampleRate, float bpm) {
  if (sampleRate <= 0) return;
  for (int i = 0; i < 2; ++i) {
    phase[i] += (AtomicLoad(&imported) ? PercImportedClockRate : PercClockRate)(get(i, 0), get(i, 3) != 0, bpm) * frames / sampleRate;
    phase[i] -= floor(phase[i]);
  }
}
float PercClockRate(float v, bool sync, float bpm) {
  if (!sync) return v;
  constexpr float divisions[] = {.0625f, .125f, .25f, .333333f, .5f, .666667f, 1, 1.5f, 2, 3, 4, 6, 8, 12, 16, 24, 32};
  const int i = Clamp((int)lroundf(log2f(v) * 2) + 6, 0, 16);
  return bpm * divisions[i] / 60.f;
}
float PercImportedClockRate(float hz, bool sync, float bpm) {
  if (!sync) return hz;
  const float u = Clamp((log2f(Max(hz, .001f)) + 2) / 12, 0.f, 1.f);
  const int i = Clamp((int)floorf(38 * u + .5f), 0, 38);
  const float m[] = {1.5f, 1.f, 2.f / 3};
  return bpm * exp2f((float)(i / 3 - 6)) / (240 * m[i % 3]);
}
void PercVoice::start(const PercPatch& patch, float rate, float vel, float midiNote, float graph, float repeat,
                      unsigned seed, double clock, float bpm, const PercTransModInputs* transMod, const signed char* offsets) {
  *this = {};
  if (offsets) memcpy(stepOffsets, offsets, sizeof stepOffsets);
  outputPolarity = patch.get(PS_AS_INVERT) >= .5f ? -1.f : 1.f;
  sr = Clamp(rate, 8000.f, 384000.f);
  velocity = vel;
  note = midiNote;
  step = graph;
  ramp = repeat;
  rng[0] = seed | 1; rng[1] = (seed ^ 0xA29ED29Bu) | 1; rng[2] = (seed ^ 0x9E3779B9u) | 1;
  rng[3] = (seed ^ 0x6C8E9CF5u) | 1;
  const bool imported = patch.get(PS_TREMOR_FADERS) != 0;
  random = imported ? AftershockRandom(rng[2]) : Random(rng[2]);
  shValue = shPrevious = shTarget = imported ? .5f + .5f * AftershockRandom(rng[2]) : Random(rng[2]);
  spanSh = shValue;
  float macros[4] = {};
  if (transMod) for (int i = 0; i < 4; ++i) macros[i] = transMod->source[MS_MACRO1 + i];
  float onsetMod[PS_COUNT] = {};
  const float initialLfo[2] = {};
  modulation(patch, macros, transMod, initialLfo, onsetMod);
  const auto initial = [&](int parameter) {
    const float base = patch.get(parameter), amount = onsetMod[parameter];
    if (imported && amount) return Fit(parameter, PercTremorFromUnit(parameter, PercTremorToUnit(parameter, base) + amount));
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
  os = quality ? (1 << (quality - 1)) : patch.get(PS_TREMOR_FADERS) ? 1 : (initial(PS_SYNC) > 0 || initial(PS_FM) > 0 ||
       initial(PS_FILTER) > 0 || initial(PS_PRE_MODE) > 0 || initial(PS_POST_MODE) > 0 ? 2 : 1);
  if (!quality && !patch.get(PS_TREMOR_FADERS)) for (const auto& slot : patch.route) {
    const unsigned route = AtomicLoad(&slot);
    if (!route) continue;
    const int dst = int((route >> 8) & 255) - 1;
    if (dst == PS_SYNC || dst == PS_FM || dst == PS_PRE_MODE || dst == PS_POST_MODE || dst == PS_FILTER) os = 2;
  }
  for (int i = 0; i < 2; ++i) {
    const int j = PS_LFO1_RATE + i * 6;
    if (initial(j + 4)) {
      const double cycles = clock * (imported ? PercImportedClockRate : PercClockRate)(initial(j), initial(j + 3) != 0, bpm);
      lfoPhase[i] = (float)(cycles - floor(cycles));
    }
  }
  const float ph = 0.f;
  for (int i = 0; i < 8; ++i) {
    auto& p = partial[i];
    p.phaseOffset = ph * (i + 1);
    p.phase = Wrap(p.phaseOffset);
  }
  decimationG = tanf(pi * .43f / os);
  dcPole = expf(-2 * pi * 8 / sr);
  const float fs = sr * os;
  filterDC = 1 - expf(-2 * pi * 10 / fs);
  driveCoeff[0] = 1 - expf(-2 * pi * 18000 / fs);
  driveCoeff[1] = 1 - expf(-2 * pi * 20 / fs);
  driveCoeff[2] = 1 - expf(-2 * pi * 2 / fs);
}
void PercVoice::modulation(const PercPatch& patch, const float* macros, const PercTransModInputs* transMod,
                           const float* lfo, float* amounts) const {
  for (int i = 0; i < PS_COUNT; ++i) amounts[i] = stepOffsets[i] * .01f;
  const bool imported = patch.get(PS_TREMOR_FADERS) != 0;
  const unsigned polarity = imported ? (unsigned)patch.get(PS_AS_POLARITY) : 0;
  const float local[PS_SOURCES] = {env[0], env[1], env[2], lfo[0], lfo[1], shValue, velocity,
    Clamp((note - 60) / 48, -1.f, 1.f), imported ? .5f + .5f * random : random, ramp, step,
    macros[0], macros[1], macros[2], macros[3], env[0] * velocity, env[1] * velocity, env[2] * velocity};
  const float voice[] = {0, env[0], env[1], velocity, (random + 1.f) * .5f};
  for (int i = 0; i < PercPatch::kRoutes; ++i) {
    int source, destination;
    float depth;
    if (!patch.routeAt(i, source, destination, depth)) continue;
    float x = 0;
    if (PercGlfoSource(source)) {
      if (!transMod) continue;
      x = transMod->glfo[source - kPercGlfo1];
    } else if (source >= kPercAsMacro1 && source <= kPercAsMacro4) {
      const int macro = source - kPercAsMacro1;
      x = patch.get(PS_AS_MACRO1 + macro);
      // Tremor's third and fourth macros scale the Fast and Slow envelopes.
      if (macro == 2) x *= env[1];
      if (macro == 3) x *= env[2];
    }
    else if (source >= kPercGraph1 && source <= kPercGraph4) {
      if (!transMod) continue;
      x = patch.graphValue(source - kPercGraph1, transMod->beat);
    } else if (source < PS_SOURCES) x = local[source];
    else {
      if (!transMod) continue;
      const int src = source - kPercTransMod;
      const float value = src >= MS_SLOT1 ? transMod->source[src]
        : transMod->bipolar[src] ? voice[src] * 2.f - 1.f : voice[src];
      amounts[destination] += depth * value;
      continue;
    }
    amounts[destination] += depth * ((polarity & PercPolarityBit(source)) ? 2 * x - 1 : x);
  }
}

// Compute the voice control buffers once, retaining the audio-rate LFO for
// FM and span maxima for modulation. Split interpolation at envelope corners.
void PercVoice::prepareControls(int n, int samples, float bpm) {
  const float fs = sr * os;
  const float start = (float)Max(0.0, time - lastRepeat) * fs;
  for (int j = 0; j < 3; ++j) {
    const float* e = target + PS_AMP_A + 5*j;
    const float attack = Max(16.f, fs * e[0]), holdEnd = attack + fs * e[1];
    const float decay = Max(16.f, fs * e[2]);
    const float a = Max(start, holdEnd), b = Min(start + samples, holdEnd + decay);
    auto tail = [&](float t) { return PercTremorEnvelope(t, attack, holdEnd - attack, decay, e[3]); };
    const float from = tail(a), slope = b > a ? (tail(b) - from) / (b - a) : 0;
    spanEnv[j] = 0;
    for (int i = 0; i < n; ++i) {
      const float t = start + i * os;
      float v = t < attack ? t / attack : t < holdEnd ? 1.f :
                t >= holdEnd + decay ? 0.f : from + slope * (t - a);
      controls[i].env[j] = v * Mix(1.f, velocity, e[4]);
      spanEnv[j] = Max(spanEnv[j], controls[i].env[j]);
    }
  }
  for (int j = 0; j < 2; ++j) {
    const int param = PS_LFO1_RATE + j * 6;
    const float inc = PercImportedClockRate(target[param], target[param+3] != 0, bpm) / fs;
    spanLfo[j] = 0;
    for (int i = 0; i < n; ++i) {
      for (int k = 0; k < os; ++k) {
        const float y = .5f + .5f * PercImportedLfoShape(lfoPhase[j] + target[param+2], target[param+1]);
        spanLfo[j] = Max(spanLfo[j], y);
        if (!k) controls[i].lfo[j] = y;
        lfoPhase[j] = Wrap(lfoPhase[j] + inc);
      }
    }
  }
  const int length = Max(1, (int)Min(1.e9f, fs / Max(.0001f, PercImportedClockRate(target[PS_SH_RATE], target[PS_SH_SYNC] != 0, bpm))));
  const float slew = Clamp(2 * target[PS_SH_SLEW], 0.f, 1.f);
  spanSh = 0;
  for (int i = 0; i < n; ++i) {
    if (shCounter >= length) {
      shCounter %= length;
      shPrevious = shTarget;
      shTarget = .5f + .5f * AftershockRandom(rng[2]);
    }
    shPhase = (float)shCounter / length;
    const float t = shTarget >= shPrevious ? shPhase : 1 - shPhase;
    controls[i].sh = Mix(shPrevious, Min(shPrevious, shTarget) +
        fabsf(shTarget - shPrevious) * powf(t, 1 + 4 * slew), slew);
    spanSh = Max(spanSh, controls[i].sh);
    shCounter += os;
  }
  frameIndex = 0;
}

static float ImportedFrequency(const float* params) {
  const float n = Clamp(params[PS_PITCH] + 60.f, 0.f, 127.f);
  const float q = Clamp(params[PS_FINE] / 100.f, -1.f, 1.f);
  const float h = 440 * exp2f((n - 69) / 12);
  const float adjacent = 440 * exp2f((Clamp(n + (q < 0 ? -1.f : 1.f), 0.f, 127.f) - 69) / 12);
  return Mix(h, adjacent, fabsf(q));
}
static float ImportedDriveGain(float v) {
  const float g = 1 + 5.812921f * v * v;
  return g * g * g;
}

void PercVoice::render(const PercPatch& patch, float semitones, float bpm, const float* macros, float& left, float& right, const PercTransModInputs* transMod, int remaining) {
  left = right = 0;
  if (ended) return;
  const bool imported = patch.get(PS_TREMOR_FADERS) != 0;
  if (importedMode != imported) {
    importedMode = imported;
    control = 0;
    initialized = false;
  }
  const int period = imported ? Clamp(remaining, 1, 32 / os) : controlPeriod;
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
  if (!control) {
    const float previousModel = value[PS_MODEL];
    control = period;
    const int samples = os * period;
    float lfo[2] = {};
    if (!imported) for (int j = 0; j < 2; ++j) {
      const int i = PS_LFO1_RATE + j * 6;
      lfo[j] = Lfo(Wrap(lfoPhase[j] + value[i + 2]), value[i + 1]);
      if (value[i + 5]) lfo[j] = .5f + .5f * lfo[j];
    }
    for (int i = 0; i < PS_COUNT; ++i) target[i] = patch.get(i);
    float mod[PS_COUNT] = {};
    auto snapshot = [&]() {
      memset(mod, 0, sizeof mod);
      if (imported) {
        for (int j = 0; j < 3; ++j) env[j] = spanEnv[j];
        shValue = spanSh;
      }
      modulation(patch, macros, transMod, imported ? spanLfo : lfo, mod);
    };
    auto apply = [&](int i) {
      if (!mod[i]) return;
      const float unit = imported ? PercTremorToUnit(i, target[i]) : PercToUnit(i, target[i]);
      target[i] = Fit(i, imported ? PercTremorFromUnit(i, unit + mod[i]) : PercFromUnit(i, unit + mod[i]));
    };
    snapshot();
    if (imported) {
      for (int i = PS_AMP_A; i <= PS_SH_SYNC; ++i) apply(i);
      prepareControls(period, samples, bpm);
      snapshot();
    }
    for (int i = 0; i < PS_COUNT; ++i) {
      if (!imported || i < PS_AMP_A || i > PS_SH_SYNC) apply(i);
      if (!initialized || kPercParams[i].option) value[i] = target[i];
      delta[i] = kPercParams[i].option ? 0.f : (target[i] - value[i]) / period;
    }
    float r[8], w[8], d[8];
    PercSpectrum((int)target[PS_SPECTRUM], target[PS_PEAK_PART], target[PS_ROLL], target[PS_SPACE], target[PS_DAMP], r, w, d);
    const float pitchHz = imported ? Min(ImportedFrequency(target) * exp2f(semitones / 12), fs * .5f)
                                   : 440 * exp2f((target[PS_PITCH] + 60 - 69) / 12);
    const float jitter = (.02f + .18f * Clamp((500 - pitchHz) / 400, 0.f, 1.f)) *
                         (.01f + .09f * (1 - powf(2 * pitchHz / fs, .25f)));
    for (int i = 0; i < 8; ++i) {
      if (imported) {
        // Interpolate final frequencies, not MIDI notes or detune ratios.
        r[i] = Clamp(pitchHz * r[i] * (1 + jitter * AftershockRandom(rng[3])), 0.f, .5f * fs);
        w[i] *= Clamp((21000 - r[i]) * .001f, 0.f, 1.f);
      }
      d[i] = expf(-d[i] / fs);
      if (!initialized) { ratio[i] = r[i]; weight[i] = imported ? .5f : w[i]; dampingStep[i] = d[i]; }
      ratioDelta[i] = (r[i] - ratio[i]) / period;
      weightDelta[i] = (w[i] - weight[i]) / period;
      dampDelta[i] = (d[i] - dampingStep[i]) / period;
    }
    const float fg = tanf(pi * Min(target[PS_CUTOFF], sr * .45f) / fs);
    const float noiseHz = 30 + (Min(15000.f, .49f * fs) - 30) * Clamp((target[PS_NOISE_TONE] - 30) / 14970, 0.f, 1.f);
    const float ng = imported ? 2 * sinf(pi * Min(noiseHz / (2 * fs), .25f))
                              : tanf(pi * Min(target[PS_NOISE_TONE], sr * .45f) / fs);
    if (!initialized) { filterG = fg; noiseG = ng; }
    filterGDelta = (fg - filterG) / period;
    noiseGDelta = (ng - noiseG) / period;
    if (imported) {
      const float k = Min(Min(2.f, 2 / Max(ng, .00001f) - ng / 2),
                          2 * (1 - powf(.7f * target[PS_NOISE_PEAK], .25f)));
      if (!initialized) noiseK = k;
      noiseKDelta = (k - noiseK) / period;
    }
    if (imported) {
      const float shape = 2 * target[PS_SHAPE] - 1;
      shapeMix[0].aim(Max(0.f, -shape), samples);
      shapeMix[1].aim(1 - fabsf(shape), samples);
      shapeMix[2].aim(Max(0.f, shape), samples);
      fmAmount.aim(target[PS_FM] / 48, samples);
      pulseWidth.aim(target[PS_WIDTH], samples);
      syncFactor.aim(2 * AftershockExp(target[PS_SYNC]), samples);
      masterFactor.aim(.5f, samples);
      const float increment = r[0] / (1 << Clamp((int)target[PS_SUB_OCT], 1, 3)) / fs;
      if (!initialized) subIncrement.current = increment;
      subIncrement.aim(increment, samples);
      subGain.aim(.5f * target[PS_SUB], samples);
      const float pan = .5f + .5f * target[PS_PAN];
      for (int ch = 0; ch < 2; ++ch) {
        const float gain = ImportedDriveGain(target[ch ? PS_POST : PS_PRE]);
        if (!initialized) driveGain[ch].current = gain;
        driveGain[ch].aim(gain, period);
        outputGain[ch].aim(target[PS_LEVEL] * sqrtf(ch ? pan : 1 - pan), period);
      }
      const float fgain = Max(0.f, AftershockExp(10 * target[PS_FILTER_DRIVE] - 6) - .0163678f);
      if (!initialized) filterGain.current = fgain;
      filterGain.aim(fgain, period);
      const float c = Min(440 * AftershockExp(log2f(target[PS_CUTOFF] / 440)) / fs, 1.f);
      const float r = target[PS_RESO];
      float coeff[6] = {};
      if (target[PS_MODEL] == 0) {
        coeff[0] = c;
        coeff[1] = 4.03f * 1.01f * r;
      } else {
        const float K = 2 * asTables.sinCycle(.5f * Min(c, .25f));
        const float d = 2 - 2 * sqrtf(1.01f * (.1f + .9f * r));
        const float p = 1 + d * d * .25f;
        coeff[0] = K; coeff[1] = d;
        coeff[2] = d * (1 - K * K / 8);
        coeff[3] = p * (1 - K * K / 8);
        coeff[4] = K - d * K * K / 8;
        coeff[5] = K - p * K * K / 8;
      }
      for (int i = 0; i < 6; ++i) {
        if (!initialized || value[PS_MODEL] != previousModel) tremorCoeff[i] = coeff[i];
        tremorDelta[i] = (coeff[i] - tremorCoeff[i]) / period;
      }
    }
    initialized = true;
  }
  --control;
  for (int i = 0; i < PS_PART_PITCH; ++i) value[i] += delta[i];
  for (int i = PS_PART_PHASE; i < PS_SAMPLE_PAN; ++i) value[i] += delta[i];
  value[PS_NOISE_PEAK] += delta[PS_NOISE_PEAK];
  value[PS_PRE_BYPASS] = target[PS_PRE_BYPASS];
  value[PS_POST_BYPASS] = target[PS_POST_BYPASS];
  value[PS_TREMOR_FILTER_MODE] += delta[PS_TREMOR_FILTER_MODE];
  float coeff[6] = {};
  if (imported) {
    for (int i = 0; i < 6; ++i) coeff[i] = (tremorCoeff[i] += tremorDelta[i]);
    if (value[PS_MODEL] == 0) {
      const float g = 1 - AftershockExp(-9.06472f * Clamp(coeff[0], 0.f, 1.f));
      coeff[0] = g * (.991549f + g * (.111105f + g * (-.131474f + .393442f * g)));
      coeff[1] *= 1.00175f + g * (-.0635353f + g * (-.0408209f - .22f * g));
    }
  }
  for (int i = 0; i < 8; ++i) {
    ratio[i] += ratioDelta[i];
    weight[i] += weightDelta[i];
    dampingStep[i] += dampDelta[i];
  }
  filterG += filterGDelta;
  noiseG += noiseGDelta;
  noiseK += noiseKDelta;
  const float t = (float)Max(0.0, time - lastRepeat);
  float base = 0, lfoStep[2] = {};
  if (imported) {
    const auto& frame = controls[frameIndex++];
    for (int i = 0; i < 3; ++i) env[i] = frame.env[i];
    shValue = frame.sh;
  } else {
    for (int i = 0; i < 3; ++i) {
      const float* e = value + PS_AMP_A + 5*i;
      env[i] = PercEnvelope(t, e[0], e[1], e[2], e[3]) * Mix(1.f, velocity, e[4]);
    }
    shPhase += PercClockRate(value[PS_SH_RATE], value[PS_SH_SYNC] != 0, bpm) / sr;
    if (shPhase >= 1) {
      shPhase = Wrap(shPhase);
      shPrevious = shTarget;
      shTarget = Random(rng[2]);
    }
    shValue += (shTarget - shValue) / (1 + sr * value[PS_SH_SLEW]);
    base = Min(440 * exp2f((60 - 69 + value[PS_PITCH] + .01f * value[PS_FINE] + semitones) / 12), sr * .49f);
    for (int j = 0; j < 2; ++j) {
      int i = PS_LFO1_RATE + 6*j;
      lfoStep[j] = PercClockRate(value[i], value[i + 3] != 0, bpm) / fs;
    }
  }
  const float duration = imported ? Max(16.f / fs, target[PS_AMP_A]) + target[PS_AMP_H] + Max(16.f / fs, target[PS_AMP_D])
                                  : value[PS_AMP_A] + value[PS_AMP_H] + value[PS_AMP_D];
  if (t >= duration && repeated == repeats) { ended = true; return; }
  const float sync = value[PS_SYNC], pwm = value[PS_WIDTH], shape = value[PS_SHAPE];
  const float preGain = imported ? driveGain[0].tick() : 1 + 19 * value[PS_PRE] * value[PS_PRE];
  const float postGain = imported ? driveGain[1].tick() : 1 + 19 * value[PS_POST] * value[PS_POST];
  const float inputGain = imported ? filterGain.tick() : 1.f;
  const float width = .08f + 2.3f * value[PS_NOISE_BW];
  const float noiseDamping = width * (1 - .82f * value[PS_NOISE_PEAK]);
  const float k = 1.414214f - 1.494214f * value[PS_RESO];
  const float filterDrive = value[PS_FILTER_DRIVE];
  float frame[2] = {};
  for (int j = 0; j < os; ++j) {
    const float subStep = imported ? subIncrement.tick() : base / (float)(1 << (int)value[PS_SUB_OCT]) / fs;
    const float sub = imported ? subGain.tick() * asTables.sinCycle(subPhase) : value[PS_SUB] * sinf(2 * pi * subPhase);
    const float nextSub = subPhase + subStep;
    const bool reset = sync > 0 && nextSub >= 1;
    const float fraction = reset ? (1 - subPhase) / subStep : 1;
    float cloud = 0;
    if (imported) {
      const float fm = controls[frameIndex-1].lfo[0];
      const float scale = masterFactor.tick() * (1 + fmAmount.tick() * fm) / fs;
      const float mult = syncFactor.tick(), pw = pulseWidth.tick();
      const float saw = shapeMix[0].tick(), pulse = shapeMix[1].tick(), tri = shapeMix[2].tick();
      if (value[PS_CLOUD] > 0) for (int i = 0; i < 8; ++i) {
        auto& p = partial[i];
        const float master = Clamp(ratio[i] * scale, 0.f, .5f);
        const float wave = CloudSample(p, master, master * mult, pw, saw, pulse, tri);
        cloud += wave * weight[i] * p.damping;
        p.damping = Tiny(p.damping * dampingStep[i]);
      }
    } else if (value[PS_CLOUD] > 0) {
      float fm = Lfo(Wrap(lfoPhase[0] + value[PS_LFO1_PHASE]), value[PS_LFO1_WAVE]);
      if (value[PS_LFO1_UNI]) fm = .5f + .5f * fm;
      const float cloudHz = base * exp2f(value[PS_FM] * fm / 12 + 3 * sync);
      for (int i = 0; i < 8; ++i) {
        auto& p = partial[i];
        const float phaseOffset = 0.f;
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
    }
    subPhase = Wrap(nextSub);
    float white[2] = {};
    if (value[PS_NOISE] > 0) {
      if (imported) {
        white[0] = noise[0].tremorNoise(AftershockRandom(rng[0]), noiseG, noiseK);
        white[1] = noise[1].tremorNoise(AftershockRandom(rng[1]), noiseG, noiseK);
      } else {
        white[0] = 2 * noise[0].run(Random(rng[0]), noiseG, noiseDamping, PS_BP, true, 0);
        white[1] = 2 * noise[1].run(Random(rng[1]), noiseG, noiseDamping, PS_BP, true, 0);
      }
    }
    const float common = value[PS_CLOUD] * cloud + sub;
    const float mid = .5f * (white[0] + white[1]);
    for (int ch = 0; ch < 2; ++ch) {
      float x = imported ? .7f * common + value[PS_NOISE] * Mix(mid, white[ch], value[PS_STEREO])
                         : .65f * (common + value[PS_NOISE] * Mix(mid, white[ch], value[PS_STEREO]));
      const int pre = (int)value[PS_PRE_MODE], post = (int)value[PS_POST_MODE];
      if (imported) {
        if (!value[PS_PRE_BYPASS] && pre) x = TremorDrive(pre - 1, x, preGain, driveState[0][ch], driveCoeff);
        if (value[PS_FILTER] != PS_BYPASS) {
          const bool fat = value[PS_MODEL] != 0;
          const float mode = value[PS_TREMOR_FILTER_MODE];
          const int index = mode < 0 ? (int)value[PS_FILTER] - 1 :
            (int)floorf(Clamp(mode, 0.f, 1.f) * (fat ? 9 : 21) + .5f);
          x = filter[ch].tremor(x * inputGain, coeff, index, fat, filterDC);
        }
        if (!value[PS_POST_BYPASS] && post) x = TremorDrive(post - 1, x, postGain, driveState[1][ch], driveCoeff);
      } else {
        if (!value[PS_PRE_BYPASS] && pre && value[PS_PRE] > 0) x = Mix(x, PercDrive(pre, x * preGain), Min(1.f, 8 * value[PS_PRE]));
        x = filter[ch].run(x, filterG, k, (int)value[PS_FILTER], value[PS_MODEL] != 0, filterDrive);
        if (!value[PS_POST_BYPASS] && post && value[PS_POST] > 0) x = Mix(x, PercDrive(post, x * postGain), Min(1.f, 8 * value[PS_POST]));
      }
      if (os > 1) {
        constexpr float poles[] = {1.961571f, 1.662939f, 1.111140f, .390181f};
        for (int pole = 0; pole < 4; ++pole)
          x = lowpass[ch][pole].run(x, decimationG, poles[pole], PS_LP12, true, 0);
      }
      frame[ch] = x;
    }
    if (!imported) for (int i = 0; i < 2; ++i) lfoPhase[i] = Wrap(lfoPhase[i] + lfoStep[i]);
  }
  if (imported) {
    // The filter and drive stages have their own DC trackers. Applying
    // Heist's additional 8 Hz high-pass here would also thin the sub.
    const float amp = Max(0.f, AftershockExp(-12 * (1 - env[0])) - 1.f / 4096);
    left = Tiny(frame[0] * amp * outputGain[0].tick());
    right = Tiny(frame[1] * amp * outputGain[1].tick());
  } else {
    for (int ch = 0; ch < 2; ++ch) {
      float y = Tiny(frame[ch] - lastDC[ch] + dcPole * outDC[ch]);
      outDC[ch] = y;
      lastDC[ch] = frame[ch];
      frame[ch] = y * env[0] * value[PS_LEVEL];
    }
    left = frame[0] * (1 - Max(0.f, value[PS_PAN]));
    right = frame[1] * (1 + Min(0.f, value[PS_PAN]));
  }
  if (!isfinite(left) || !isfinite(right)) { left = right = 0; ended = true; }
  const float polarityTarget = patch.get(PS_AS_INVERT) >= .5f ? -1.f : 1.f;
  outputPolarity += Clamp(polarityTarget - outputPolarity, -1.f / 32.f, 1.f / 32.f);
  left *= outputPolarity;
  right *= outputPolarity;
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
// Keep each patch's amp duration and tune its modulation envelopes to the
// sound's role. These are physical seconds, independent of knob travel.
static void FactoryEnvelopeTiming(PercPatch& p, const char* category, int variant = -1) {
  float fast = .20f, slow = .90f;
  if (!strcmp(category, "Kicks")) { fast = .16f; slow = .70f; }
  else if (!strcmp(category, "Hats")) { fast = .30f; slow = 1.10f; }
  else if (!strcmp(category, "Cymbals")) { fast = .24f; slow = 1.35f; }
  else if (!strcmp(category, "Claps and percussion")) { fast = .18f; slow = .95f; }
  else if (!strcmp(category, "Toms")) { fast = .25f; slow = .85f; }
  else if (!strcmp(category, "Bass and textures")) { fast = .40f; slow = 1.50f; }
  const float duration = p.get(PS_AMP_D);
  const float variation = variant < 0 ? 1.f : .85f + .06f * Clamp(variant, 0, 5);
  p.set(PS_FAST_D, Clamp(duration * fast * variation, .0002f, .5f));
  p.set(PS_SLOW_D, Clamp(duration * slow * variation, .002f, 5.f));
}

static void NativeFactoryPreset(PercPatch& p, int i) {
  if (i >= kOriginalPercPresets && i < kPercPresetCount) {
    const auto& v = kAftershockPresets[i - kOriginalPercPresets];
    NativeFactoryPreset(p, v.base);
    p.set(PS_PITCH, v.pitch); p.set(PS_AMP_D, v.decay); p.set(PS_AMP_A, v.attack);
    p.set(PS_CUTOFF, v.cutoff); p.set(PS_NOISE, v.noise); p.set(PS_CLOUD, v.cloud);
    p.set(PS_SUB, v.sub); p.set(PS_PRE, v.drive);
    p.setRoute(PS_SRC_FAST, PS_PITCH, v.sweep / 144.f);
    FactoryEnvelopeTiming(p, v.category, v.variant);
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
    if (p.routeAt(slot, source, destination, depth) && source > kPercTransMod && source < kPercTransMod + MS_COUNT)
      next.setRoute(source, destination, depth);
  }
  next.set(PS_LEVEL, p.get(PS_LEVEL));
  next.set(PS_PAN, p.get(PS_PAN));
  next.set(PS_SAMPLE_LEVEL, p.get(PS_SAMPLE_LEVEL));
  next.set(PS_SAMPLE_PAN, p.get(PS_SAMPLE_PAN));
  for (int parameter = PS_BALANCE; parameter < PS_NOISE_PEAK; ++parameter) next.set(parameter, p.get(parameter));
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
  FactoryEnvelopeTiming(next, PercPresetCategory(i));
  p = next;
}

// Factory sounds are authored in the original Heist units above. Translate
// their audible timing and gain into the newer oscillator/filter/amp path.
// User patches and imported presets keep their own stored response mode.
static void FactoryReferenceResponse(PercPatch& p) {
  const float oldAmpCurve = p.get(PS_AMP_C);
  const float oldDecay = p.get(PS_AMP_D);
  // Match the old envelope's half-amplitude time under the exponential VCA.
  float lo = 0, hi = 1;
  for (int j = 0; j < 20; ++j) {
    const float x = (lo + hi) * .5f;
    if (Mix(x, powf(x, 6), oldAmpCurve) < .5f) lo = x; else hi = x;
  }
  const float curve = .10f + .20f * oldAmpCurve;
  const float envHalf = 1 + logf(.5f + 1.f / 4096) / 12;
  const float newX = powf(envHalf, 1 / (1 + 9 * curve * curve * curve));
  p.set(PS_AMP_D, Clamp(oldDecay * (1 - (lo + hi) * .5f) / (1 - newX), .004f, 10.f));
  p.set(PS_AMP_C, curve);
  p.set(PS_AMP_V, 0);
  p.set(PS_FAST_V, 0);
  p.set(PS_SLOW_V, 0);
  for (int envelope = 0; envelope < 2; ++envelope) {
    const int first = envelope ? PS_SLOW_A : PS_FAST_A;
    const float oldCurve = p.get(first + 3);
    const float oldMid = Mix(.5f, 1.f / 64, oldCurve);
    const float exponent = -log2f(oldMid);
    const float newCurve = cbrtf(Clamp((exponent - 1) / 9, 0.f, 1.f));
    lo = 0; hi = 1;
    for (int j = 0; j < 20; ++j) {
      const float x = (lo + hi) * .5f;
      if (Mix(x, powf(x, 6), oldCurve) < .5f) lo = x; else hi = x;
    }
    const float newHalf = powf(.5f, 1 / (1 + 9 * newCurve * newCurve * newCurve));
    p.set(first + 2, Clamp(p.get(first + 2) * (1 - (lo + hi) * .5f) / (1 - newHalf),
                           .004f * (envelope ? .5f : .05f), envelope ? 5.f : .5f));
    p.set(first + 3, newCurve);
  }

  // The new filter has a calibrated input stage. Its neutral setting is 0.6.
  p.set(PS_FILTER_DRIVE, .6016f);
  const int filter = (int)p.get(PS_FILTER);
  static constexpr int filterModes[] = {0, 0, 1, 2, 3, 4, 6, 8, 1, 5};
  p.set(PS_MODEL, 1);
  p.set(PS_TREMOR_FILTER_MODE, filterModes[Clamp(filter, 0, 9)] / 9.f);
  for (int stage = 0; stage < 2; ++stage) {
    const int amount = stage ? PS_POST : PS_PRE;
    const int mode = stage ? PS_POST_MODE : PS_PRE_MODE;
    const float drive = p.get(amount);
    if (drive <= 0) p.set(mode, 0);
    else p.set(amount, sqrtf(Max(0.f, (cbrtf(1 + 19 * drive * drive) - 1) / 5.812921f)));
  }
  // Pitch modulation is expressed over 127 semitones in this response.
  const float sweep = p.depth(PS_SRC_FAST, PS_PITCH);
  if (sweep) p.setRoute(PS_SRC_FAST, PS_PITCH, Clamp(sweep * 144 / 127, -1.f, 1.f));
  p.set(PS_TREMOR_FADERS, 1);
}

void PercPreset(PercPatch& p, int i) {
  if (i < 0 || i >= kPercPresetCount) return;
  NativeFactoryPreset(p, i);
  FactoryReferenceResponse(p);
}

#include "tremor_import.inc"
