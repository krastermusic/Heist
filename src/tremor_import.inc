// Read the Engine attributes of a Tremor drum preset. The source stores
// normalized values and signed modulation amounts. Conversion is approximate
// where the two synthesis models differ.
bool PercImportTremorDrum(const char* xml, PercPatch& patch, int* routesImported, float ampDecayScale) {
  if (!xml || strlen(xml) > 1024 * 1024) return false;
  const char* root = strstr(xml, "<root");
  if (!root) return false;
  const char* engine = strstr(root, "<Engine");
  if (!engine) return false;
  const char* end = strchr(engine, '>');
  if (!end || end - engine > 65536) return false;
  auto attribute = [&](const char* key, float& value) {
    const size_t n = strlen(key);
    const char* p = engine + 7;
    while (p < end) {
      while (p < end && (unsigned char)*p <= 32) ++p;
      const char* start = p;
      while (p < end && *p != '=' && (unsigned char)*p > 32) ++p;
      size_t len = p - start;
      while (p < end && (unsigned char)*p <= 32) ++p;
      if (p >= end || *p++ != '=') return false;
      while (p < end && (unsigned char)*p <= 32) ++p;
      if (p >= end || (*p != '"' && *p != '\'')) return false;
      char quote = *p++;
      const char* val = p;
      while (p < end && *p != quote) ++p;
      if (p >= end) return false;
      if (len == n && !strncmp(start, key, n)) {
        char buf[64]; size_t size = p - val;
        if (size >= sizeof buf) return false;
        memcpy(buf, val, size); buf[size] = 0;
        char* tail = nullptr;
        float v;
        if (!strcmp(buf, "true") || !strcmp(buf, "True")) { v = 1; tail = buf + size; }
        else if (!strcmp(buf, "false") || !strcmp(buf, "False")) { v = 0; tail = buf + size; }
        else v = strtof(buf, &tail);
        if (!tail || *tail || !isfinite(v)) return false;
        value = v; return true;
      }
      ++p;
    }
    return false;
  };
  float version;
  if (!attribute("SynVer", version)) return false;
  PercPatch next(patch);
  next.removeRoutes();
  for (int i = 0; i < 4; ++i) next.setGraph(i, PercGraph());
  for (int i = 0; i < PS_COUNT; ++i)
    if (PercSynthParam(i)) next.set(i, kPercParams[i].initial);
  // Tremor omits values at their defaults. Use its documented oscillator
  // defaults for absent fields, independently of Heist's factory defaults.
  next.set(PS_SHAPE, .5f);
  // An omitted Tremor pitch is centred. Heist's new-patch default is -24 st.
  next.set(PS_PITCH, 3.5f);
  next.set(PS_SPACE, 1.f);
  next.set(PS_ROLL, 1.f);
  next.set(PS_DAMP, 0.f);
  next.set(PS_FILTER, PS_LP12);
  next.set(PS_TREMOR_FILTER_MODE, 0);
  next.set(PS_MODEL, 0);
  next.set(PS_TREMOR_FADERS, 1);
  next.set(PS_CLOUD, 1); next.set(PS_NOISE, 0); next.set(PS_SUB, 0); next.set(PS_LEVEL, 1);
  next.set(PS_NOISE_BW, .8f); next.set(PS_NOISE_PEAK, .2f); next.set(PS_STEREO, 1);
  next.set(PS_NOISE_TONE, PercTremorFromUnit(PS_NOISE_TONE, .5f));
  next.set(PS_CUTOFF, PercTremorFromUnit(PS_CUTOFF, .75f));
  next.set(PS_RESO, 0); next.set(PS_FILTER_DRIVE, .6f);
  // The host-facing power parameters use 1 for an enabled stage.
  next.set(PS_PRE_BYPASS, 0); next.set(PS_POST_BYPASS, 0);
  next.set(PS_PRE_MODE, PS_OPAMP); next.set(PS_POST_MODE, PS_OPAMP);
  next.set(PS_LFO1_SYNC, 1); next.set(PS_LFO2_SYNC, 1); next.set(PS_SH_SYNC, 1);
  next.set(PS_LFO1_RATE, 16); next.set(PS_LFO2_RATE, 16);
  next.set(PS_SH_RATE, 16); next.set(PS_SH_SLEW, .25f);
  next.set(PS_LFO1_WAVE, 2); next.set(PS_LFO2_WAVE, 2);
  for (int j = 0; j < 2; ++j) {
    char name[24]; float retrigger;
    snprintf(name, sizeof name, "RetriggersLFO%d", j);
    if (attribute(name, retrigger)) next.set(PS_LFO1_FREE + j * 6, retrigger < .5f);
  }
  next.set(PS_LFO1_PHASE, .5f); next.set(PS_LFO2_PHASE, .5f);
  // Tremor's Input Transformer repeats each incoming note trigger. Its
  // normalized count becomes 0..11 repeats (Tremor truncates 12*u - 0.5),
  // and its rate is a quadratic 10..120 ms interval.
  float transformerCount = 0.f, transformerRate = .5f;
  attribute("TransformerCount", transformerCount);
  attribute("TransformerRate", transformerRate);
  transformerCount = Clamp(transformerCount, 0.f, 1.f);
  transformerRate = Clamp(transformerRate, 0.f, 1.f);
  next.set(PS_REPEATS, Clamp(Max(0.f, floorf(transformerCount * 12.f - .5f)), 0.f, 12.f));
  next.set(PS_INTERVAL, .010f + .110f * transformerRate * transformerRate);
  for (int i = 0; i < 4; ++i) {
    char name[24]; float value;
    snprintf(name, sizeof name, "C%dValue", i);
    bool found = attribute(name, value);
    if (!found) {
      // Tremor's shipped drum presets spell this attribute "Vaue".
      snprintf(name, sizeof name, "C%dVaue", i);
      found = attribute(name, value);
    }
    next.set(PS_AS_MACRO1 + i, found ? Clamp(value, 0.f, 1.f) : .5f);
  }
  ampDecayScale = isfinite(ampDecayScale) ? Clamp(ampDecayScale, .5f, 4.f) : 1.f;
  // Derived from the original x86-64 ConvertToTimeInSamples routine.
  auto isTime = [](int p) {
    return p == PS_AMP_A || p == PS_AMP_H || p == PS_AMP_D ||
           p == PS_FAST_A || p == PS_FAST_H || p == PS_FAST_D ||
           p == PS_SLOW_A || p == PS_SLOW_H || p == PS_SLOW_D;
  };
  auto isDecay = [](int p) { return p == PS_AMP_D || p == PS_FAST_D || p == PS_SLOW_D; };
  auto timeValue = [&](int p, float unit) {
    const auto& d = kPercParams[p];
    const float seconds = PercFromUnit(p, unit);
    return Clamp(seconds * (p == PS_AMP_D ? ampDecayScale : 1.f), d.lo, d.hi);
  };
  // Omitted Tremor fields use its own defaults, not Heist's patch defaults.
  for (int first = PS_AMP_A; first <= PS_SLOW_A; first += 5) {
    next.set(first, timeValue(first, 0));
    next.set(first + 1, timeValue(first + 1, 0));
    next.set(first + 2, timeValue(first + 2, .5f));
    next.set(first + 3, .1f);
    // Tremor applies velocity through explicit modulation routes. Heist's
    // native envelope velocity default would attenuate imported voices again.
    next.set(first + 4, 0.f);
  }
  struct Mapping { const char* key; int param; };
  static const Mapping mapping[] = {
    {"Pitch",PS_PITCH}, {"Fine",PS_FINE}, {"PWM",PS_WIDTH}, {"Sync",PS_SYNC},
    {"Asymmetry",PS_SHAPE}, {"Tilt",PS_DAMP},
    {"LFOFM",PS_FM}, {"HarmonicMode",PS_SPECTRUM}, {"Peak",PS_PEAK_PART},
    {"RollOff",PS_ROLL}, {"Stretch",PS_SPACE}, {"OscLevel",PS_CLOUD},
    {"NoiseLevel",PS_NOISE}, {"SubOscLevel",PS_SUB}, {"SubOscOctave",PS_SUB_OCT},
    {"NoiseColour",PS_NOISE_TONE}, {"NoiseWidth",PS_STEREO}, {"NoisePeak",PS_NOISE_PEAK},
    {"PFDriveMode",PS_PRE_MODE}, {"PFDrive",PS_PRE}, {"FilterCutoff",PS_CUTOFF},
    {"FilterBypass",PS_FILTER}, {"FilterType",PS_MODEL},
    {"FilterRes",PS_RESO}, {"FilterDrive",PS_FILTER_DRIVE}, {"FilterMode",PS_TREMOR_FILTER_MODE}, {"OutputDriveMode",PS_POST_MODE},
    {"OutputDrive",PS_POST}, {"OutputLevel",PS_LEVEL}, {"OutputPan",PS_PAN},
    {"AmpEnvAttack",PS_AMP_A}, {"AmpEnvHold",PS_AMP_H}, {"AmpEnvDecay",PS_AMP_D},
    {"AmpEnvCurve",PS_AMP_C}, {"FastEnvAttack",PS_FAST_A}, {"FastEnvHold",PS_FAST_H},
    {"FastEnvDecay",PS_FAST_D}, {"FastEnvCurve",PS_FAST_C}, {"SlowEnvAttack",PS_SLOW_A},
    {"SlowEnvHold",PS_SLOW_H}, {"SlowEnvDecay",PS_SLOW_D}, {"SlowEnvCurve",PS_SLOW_C},
    {"LFO1Rate",PS_LFO1_RATE}, {"LFO1Shape",PS_LFO1_WAVE}, {"LFO1Phase",PS_LFO1_PHASE},
    {"LFO1Sync",PS_LFO1_SYNC}, {"LFO2Rate",PS_LFO2_RATE}, {"LFO2Shape",PS_LFO2_WAVE},
    {"LFO2Phase",PS_LFO2_PHASE}, {"LFO2Sync",PS_LFO2_SYNC},
    {"SandHRate",PS_SH_RATE}, {"SandHSlew",PS_SH_SLEW}, {"SandHSync",PS_SH_SYNC},
    {"PFBypass",PS_PRE_BYPASS}, {"OutputBypass",PS_POST_BYPASS}
  };
  struct Source { const char* suffix; int id; };
  static const Source sources[] = {
    {"AmpEnv",PS_SRC_AMP}, {"FastEnv",PS_SRC_FAST}, {"SlowEnv",PS_SRC_SLOW},
    {"LFO1",PS_SRC_LFO1}, {"LFO2",PS_SRC_LFO2},
    {"VLFO1",PS_SRC_LFO1}, {"VLFO2",PS_SRC_LFO2},
    {"GLFO1",kPercGlfo1}, {"GLFO2",kPercGlfo2}, {"SandH",PS_SRC_SH},
    {"Graph1",kPercGraph1}, {"Graph2",kPercGraph1 + 1}, {"Graph3",kPercGraph1 + 2}, {"Graph4",kPercGraph4},
    {"Velocity",PS_SRC_VEL}, {"Random",PS_SRC_RANDOM}, {"Ramp",PS_SRC_RAMP},
    {"FxVel",PS_SRC_FASTVEL}, {"AxVel",PS_SRC_AMPVEL},
    {"C1",kPercAsMacro1}, {"C2",kPercAsMacro1 + 1}, {"C3",kPercAsMacro1 + 2}, {"C4",kPercAsMacro4}
  };
  int values = 0, routes = 0;
  char key[96];
  unsigned bipolar = 0;
  for (const auto& src : sources) {
    float polar;
    snprintf(key, sizeof key, "Polar_%s", src.suffix);
    if (attribute(key, polar) && polar < .5f) bipolar |= PercPolarityBit(src.id);
  }
  next.set(PS_AS_POLARITY, (float)bipolar);
  for (const auto& m : mapping) {
    float v;
    snprintf(key, sizeof key, "%s_Actual", m.key);
    const bool hasActual = attribute(key, v);
    float timeBase = 0;
    if (isTime(m.param))
      timeBase = hasActual ? Clamp(v, 0.f, 1.f) : (isDecay(m.param) ? .5f : 0.f);
    if (hasActual) {
      if (m.param == PS_PRE_BYPASS || m.param == PS_POST_BYPASS) next.set(m.param, v >= .5f ? 0 : 1);
      else if (m.param == PS_SPECTRUM) next.set(m.param, v > .5f ? PS_OVERTONES : PS_MEMBRANE);
      else if (m.param == PS_PRE_MODE || m.param == PS_POST_MODE)
        next.set(m.param, 1 + (int)lroundf(6 * Clamp(v, 0.f, 1.f)));
      else if (m.param == PS_LFO1_WAVE || m.param == PS_LFO2_WAVE)
        next.set(m.param, 4 * Clamp(v, 0.f, 1.f));
      else if (m.param == PS_SH_SLEW) next.set(m.param, .5f * Clamp(v, 0.f, 1.f));
      else if (isTime(m.param)) next.set(m.param, timeValue(m.param, timeBase));
      else next.set(m.param, PercTremorFromUnit(m.param, v));
      ++values;
    }
    for (const auto& src : sources) {
      snprintf(key, sizeof key, "%s_%s", m.key, src.suffix);
      if (attribute(key, v) && v != 0 && routes < PercPatch::kRoutes) {
        float depth = Clamp(v, -1.f, 1.f);
        if (m.param == PS_PRE_BYPASS || m.param == PS_POST_BYPASS) depth = -depth;
        // Clamp the sum, never individual endpoints. Negative and bipolar
        // routes can bring a saturated destination back into range.
        next.setRoute(src.id, m.param, depth);
        if (next.depth(src.id, m.param) != 0) ++routes;
      }
    }
  }
  if (!values && !routes && !attribute("Gain", version)) return false;
  patch = next;
  if (routesImported) *routesImported = routes;
  return true;
}
