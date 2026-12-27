// Original recording-amplifier circuit model, with voltages in analogue-equivalent units.
// A full-scale input corresponds to 4 V peak, so -18 dBFS is approximately 0.5 V peak.
// A 0.12 divider drives an effective 33 kOhm / 100 pF diode-feedback stage. The
// junction and collector tables are evaluated off the audio thread at device creation.
struct DupeCircuitTables {
  static constexpr int kDiodePoints = 129, kCollectorPoints = 257;
  static constexpr float kDiodeStep = 1.f / 32, kCollectorStep = 1.f / 64;
  enum { Silicon, Germanium, Stack };
  float diode[3][kDiodePoints] = {};
  float collector[3][kCollectorPoints] = {};

  DupeCircuitTables() {
    // Shockley current with series resistance, solved as V = nVt log(1 + I/Is) + Rs I.
    constexpr double saturation[] = {2.1e-9, 3.6e-7, 2.1e-9};
    constexpr double junction[] = {.0365, .033, .073};
    constexpr double series[] = {130, 105, 260};
    for (int kind = 0; kind < 3; ++kind) {
      for (int i = 1; i < kDiodePoints; ++i) {
        const double voltage = i * kDiodeStep;
        double lo = 0, hi = voltage / series[kind];
        for (int it = 0; it < 32; ++it) {
          const double current = (lo + hi) * .5;
          const double drop = junction[kind] * log1p(current / saturation[kind]) + series[kind] * current;
          if (drop < voltage) lo = current;
          else hi = current;
        }
        diode[kind][i] = (float)(33000 * (lo + hi) * .5); // Rf times the branch current
      }
    }

    // Forward-active common-emitter approximation with a degenerated emitter.
    // The collector's finite headroom is reached progressively near VCE saturation.
    constexpr double idle[] = {.00042, .00065, .00098};
    constexpr double emitter = 240, thermal = .031, load = 3300, rail = 8.4;
    for (int kind = 0; kind < 3; ++kind) {
      const double iq = idle[kind];
      const double gain = load / (emitter + thermal / iq);
      for (int i = 0; i < kCollectorPoints; ++i) {
        const double v = (i - 128) * kCollectorStep;
        double lo = iq * 1e-28, hi = iq + (fabs(v) + 1) / emitter;
        for (int it = 0; it < 42; ++it) {
          // Search in log current to resolve transistor cutoff as well as forward conduction.
          const double current = sqrt(lo * hi);
          const double base = thermal * log(current / iq) + emitter * (current - iq);
          if (base < v) lo = current;
          else hi = current;
        }
        const double excursion = (sqrt(lo * hi) - iq) * load;
        const double headroom = rail - iq * load;
        const double knee = headroom * .72;
        const double span = headroom - knee;
        const double limited = excursion > knee ? knee + span * (1 - exp(-(excursion - knee) / span)) : excursion;
        collector[kind][i] = i == 128 ? 0.f : (float)(limited / gain);
      }
    }
  }
};

struct FxDupe : FxDsp {
  struct Rate4 {
    Os2 first, second;
    void up(float x, float* s) {
      float even, odd;
      first.up(x, even, odd);
      second.up(even, s[0], s[1]);
      second.up(odd, s[2], s[3]);
    }
    float down(const float* s) {
      const float even = second.down(s[0], s[1]);
      const float odd = second.down(s[2], s[3]);
      return first.down(even, odd);
    }
    void clear() { first.clear(); second.clear(); }
  };
  struct Channel {
    Rate4 resample;
    float inputDc = 0, feedback = 0, collectorDc = 0, output = 0;
  } ch[2];
  Rate4 dry[2][2];
  const DupeCircuitTables& tables;
  float feedbackC = 0, dcIn = 0, dcOut = 0, bandwidth = 0, slew = 0;
  float glide = 0, attack = 0, slowAttack = 0, release = 0, slowRelease = 0;
  float envelope = 0, reservoir = 0, detector = 0, control = 1;
  float operating = 0, bias = 0, trim = 1;
  float levelTarget = 0, biasTarget = 0, trimTarget = 1, releaseMs = -1;
  bool started = false;

  static const DupeCircuitTables& circuit() {
    static const DupeCircuitTables model;
    return model;
  }
  explicit FxDupe(double rate) : tables(circuit()) {
    sr = rate;
    const double up = 4 * sr;
    feedbackC = (float)(up * 33000 * 100e-12);
    dcIn = OnePoleCoef(up, 8);
    dcOut = OnePoleCoef(up, 11);
    bandwidth = OnePoleCoef(up, 59000);
    slew = (float)(.9e6 / up); // V per internal sample, referenced to the equivalent output rail
    glide = TimeCoef(sr, 14);
    attack = TimeCoef(up, .24);
    slowAttack = TimeCoef(up, 12);
  }

  float feedbackAt(int index, int branch, float asymmetry) const {
    const float silicon = tables.diode[DupeCircuitTables::Silicon][index];
    return silicon + asymmetry * (tables.diode[branch][index] - silicon);
  }

  float diodeLoop(Channel& c, float input) const {
    // Backward-Euler capacitor companion plus Kirchhoff current balance. For each
    // candidate voltage, (1 + Rf*C/dt)*v + Rf*I(v) is monotonic. Invert it by
    // finding and solving the enclosing linear segment of the junction table.
    const float rhs = input + feedbackC * c.feedback;
    const float sign = rhs < 0 ? -1.f : 1.f;
    const float demand = fabsf(rhs), conductance = 1 + feedbackC;
    const bool softer = sign * bias < 0;
    const int branch = softer ? DupeCircuitTables::Germanium : DupeCircuitTables::Stack;
    const float asymmetry = fabsf(bias) * (softer ? .72f : .91f);
    constexpr float step = DupeCircuitTables::kDiodeStep;
    int lo = 0, hi = DupeCircuitTables::kDiodePoints - 1;
    float loValue = 0, hiValue = conductance * step * hi + feedbackAt(hi, branch, asymmetry);
    while (hi - lo > 1) {
      const int mid = (hi + lo) / 2;
      const float value = conductance * step * mid + feedbackAt(mid, branch, asymmetry);
      if (value < demand) { lo = mid; loValue = value; }
      else { hi = mid; hiValue = value; }
    }
    const float fraction = Clamp((demand - loValue) / (hiValue - loValue), 0.f, 1.f);
    c.feedback = Flush(sign * step * (lo + fraction));
    return c.feedback;
  }

  float collectorAt(float input, float tilt) const {
    const float pos = Clamp(input / DupeCircuitTables::kCollectorStep + 128.f, 0.f, 256.f);
    const int i = Min(255, (int)pos), branch = tilt >= 0 ? 2 : 0;
    const float fraction = pos - i, blend = fabsf(tilt);
    const auto sample = [&](int k) {
      const float center = tables.collector[1][k];
      return center + blend * (tables.collector[branch][k] - center);
    };
    const float a = sample(i), b = sample(i + 1);
    return a + fraction * (b - a);
  }

  void subSample(float& l, float& r, float preGain, float collectorDrive, float attenuation) {
    // The output rectifier charges a shared fast capacitor and slower reservoir.
    // A nonlinear shunt conductance reduces the next sample's amplifier gain.
    const float over = Max(0.f, detector - (.48f - .24f * operating));
    const float rectified = over * over / (.14f + over);
    envelope = Flush(envelope + (rectified > envelope ? attack : release) * (rectified - envelope));
    reservoir = Flush(reservoir + (rectified > reservoir ? slowAttack : slowRelease) * (rectified - reservoir));
    const float voltage = envelope + .38f * reservoir;
    const float shunt = (.22f + 4.1f * operating) * voltage;
    control = 1 / (1 + shunt + .43f * shunt * shunt);
    float frame[2] = {l, r};
    detector = 0;
    for (int i = 0; i < 2; ++i) {
      auto& c = ch[i];
      const float xin = frame[i] * 4;
      c.inputDc = Flush(c.inputDc + dcIn * (xin - c.inputDc));
      const float diode = diodeLoop(c, (xin - c.inputDc) * preGain);
      const float base = diode * control * collectorDrive;
      const float w = .5f + .43f * bias;
      const float output = w * collectorAt(base, bias) - (1 - w) * collectorAt(-base, -bias);
      detector = Max(detector, 1.62f * fabsf(output));
      c.collectorDc = Flush(c.collectorDc + dcOut * (output - c.collectorDc));
      const float ac = output - c.collectorDc;
      c.output = Flush(c.output + Clamp(bandwidth * (ac - c.output), -slew, slew));
      frame[i] = c.output * attenuation;
    }
    l = frame[0]; r = frame[1];
  }

  void process(float* l, float* r, int n, const float* p, double) override {
    levelTarget = Clamp(p[0], 0.f, 1.f);
    biasTarget = Clamp(p[1], -1.f, 1.f);
    trimTarget = DbG(Clamp(p[3], -24.f, 12.f));
    const float requested = Clamp(p[2], 5.f, 100.f);
    if (requested != releaseMs) {
      release = TimeCoef(4 * sr, requested);
      slowRelease = TimeCoef(4 * sr, 10 + .88 * requested);
      releaseMs = requested;
    }
    if (!started) {
      operating = levelTarget; bias = biasTarget; trim = trimTarget;
      started = true;
    }
    for (int i = 0; i < n; ++i) {
      operating += glide * (levelTarget - operating);
      bias += glide * (biasTarget - bias);
      trim += glide * (trimTarget - trim);
      const float preGain = .12f * DbG(36 * operating);
      const float collectorDrive = .55f + .95f * operating;
      const float attenuation = (trim / .264f) / (1 + 2.25f * operating);
      float left[4], right[4];
      ch[0].resample.up(l[i], left);
      ch[1].resample.up(r[i], right);
      for (int k = 0; k < 4; ++k) subSample(left[k], right[k], preGain, collectorDrive, attenuation);
      l[i] = ch[0].resample.down(left);
      r[i] = ch[1].resample.down(right);
    }
    gr = -GainDb(control);
  }

  bool aligns() const override { return true; }
  void alignDry(float* l, float* r, int n, int which) override {
    auto& align = dry[which & 1];
    for (int i = 0; i < n; ++i) {
      float left[4], right[4];
      align[0].up(l[i], left);
      align[1].up(r[i], right);
      l[i] = align[0].down(left);
      r[i] = align[1].down(right);
    }
  }

  void reset() override {
    for (auto& c : ch) {
      c.resample.clear();
      c.inputDc = c.feedback = c.collectorDc = c.output = 0;
    }
    for (auto& path : dry) for (auto& c : path) c.clear();
    envelope = reservoir = detector = gr = outPeak = 0;
    control = 1;
    started = false;
  }
};
