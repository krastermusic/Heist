// An original electromechanical plate model. The sparse low-frequency bending modes
// use the geometry of a 2 m by 1 m, 0.5 mm steel sheet. Above them, a dense delay
// network approximates the overlapping modes so the effect can run on pad sends.
// The dimensions, suspended sheet and separate pickups are discussed in Riccardo Russo,
// Physical Modeling and Optimisation of a EMT 140 Plate Reverb (Aalborg University).
struct FxSteelPlate : FxDsp {
  static constexpr int kLines = 16, kModes = 28, kDiffusers = 4, kDispersion = 6;
  struct Line {
    DelayLine delay;
    int length = 0, pickup = 0;
    float phase = 0, phaseStep = 0;
    float low = 0, highShelf = 0;
    float bassGain = 0, midGain = 0, trebleGain = 0;
    float bassTarget = 0, midTarget = 0, trebleTarget = 0;
  };
  struct Mode {
    float hz = 0, cosine = 0, sine = 0;
    float left = 0, right = 0;
    float real = 0, imag = 0, loss = 0, lossTarget = 0;
  };
  DelayLine pre, diff[kDiffusers];
  Line lines[kLines];
  Mode modes[kModes];
  int diffLength[kDiffusers] = {};
  float dispersion[kDispersion] = {};
  float last[5] = {-1, -1, -1, -1, -1};
  float driveLow = 0, driveHigh = 0, modeInput = 0;
  float pickupLow[2] = {}, presenceLow[2] = {};
  float preSamples = 1, predelay = 1, width = 1, widthTarget = 1;
  float hp = 0, hpTarget = 0, pickupFilter = 0, pickupFilterTarget = 0;
  float driverFilter = 0, modalFilter = 0, bassSplit = 0, trebleSplit = 0, presenceSplit = 0, glide = 0;
  bool configured = false;

  float onePole(double hz) const { return (float)(1.0 - exp(-kTwoPi * Min(hz, sr * 0.45) / sr)); }

  explicit FxSteelPlate(double rate) {
    sr = rate;
    glide = (float)GlideK(sr);
    pre.init((int)ceil(0.180 * sr) + 2);
    driverFilter = onePole(10500);
    modalFilter = onePole(1150);
    bassSplit = onePole(320);
    trebleSplit = onePole(3200);
    presenceSplit = onePole(1350);
    static constexpr float diffMs[kDiffusers] = {1.19f, 2.71f, 4.93f, 7.73f};
    for (int i = 0; i < kDiffusers; ++i) {
      diffLength[i] = Max(1, (int)lround(diffMs[i] * sr * 0.001));
      diff[i].init(diffLength[i]);
    }
    static constexpr float loopMs[kLines] = {13.1f, 16.7f, 19.9f, 23.3f, 27.1f, 29.9f, 32.7f, 35.9f,
                                           39.1f, 42.7f, 46.3f, 49.9f, 53.3f, 57.1f, 61.3f, 66.7f};
    for (int i = 0; i < kLines; ++i) {
      auto& line = lines[i];
      line.length = Max(2, (int)lround(loopMs[i] * sr * 0.001));
      line.pickup = Max(1, (int)lround(line.length * (0.32 + 0.025 * ((i * 5) % 7))));
      line.delay.init(line.length + (int)ceil(sr * 0.00006) + 2);
      line.phaseStep = (float)((0.10 + ((i * 7) % 17) * 0.017) / sr);
    }
    designModes();
    reset();
  }

  void designModes() {
    // Simply supported thin plate with a small tension term. Average each
    // pickup over a finite area and place the pair asymmetrically.
    constexpr double steelE = 2.0e11, density = 7850, thickness = 0.0005, poisson = 0.30;
    const double bending = sqrt(steelE * thickness * thickness / (12 * density * (1 - poisson * poisson)));
    constexpr double tensionSpeed = 17.0;  // effective tension for the model, in m/s
    for (int i = 0; i < kModes; ++i) {
      const double centre = 105 * pow(1100.0 / 105, (i + 0.5) / kModes);
      double bestError = 1e9, bestHz = centre;
      int mx = 1, my = 1;
      for (int y = 1; y <= 28; ++y) {
        for (int x = 1; x <= 56; ++x) {
          const double kx = x * kPi / 2.0, ky = y * kPi;
          // Slightly different stiffness in each direction splits exact rectangle degeneracies.
          const double waveNo2 = kx * kx + 1.018 * ky * ky;
          const double hz = sqrt(bending * bending * waveNo2 * waveNo2 + tensionSpeed * tensionSpeed * waveNo2) / kTwoPi;
          if (i && hz <= modes[i - 1].hz + 1.0) continue;
          const double error = fabs(hz - centre);
          if (error < bestError) { bestError = error; bestHz = hz; mx = x; my = y; }
        }
      }
      const auto shape = [&](double x, double y) {
        return sin(mx * kPi * x) * sin(my * kPi * y);
      };
      auto& mode = modes[i];
      mode.hz = (float)bestHz;
      const double angle = kTwoPi * bestHz / sr;
      mode.cosine = (float)cos(angle);
      mode.sine = (float)sin(angle);
      const double drive = shape(0.475, 0.454);
      const double area = exp(-0.0009 * (mx * mx + my * my));
      const double scale = 0.012 * sqrt(44100 / sr) * area * drive;
      mode.left = (float)(scale * (shape(0.264, 0.328) + shape(0.278, 0.341)) * 0.5);
      mode.right = (float)(scale * (shape(0.733, 0.641) + shape(0.747, 0.654)) * 0.5);
    }
  }

  void configure(const float* p) {
    const double rt = Clamp((double)p[0] * 0.001, 0.55, 5.5);
    const double tone = Clamp((double)p[2], 0.0, 1.0);
    predelay = 1.f + (float)(Clamp((double)p[1], 0.0, 180.0) * sr * 0.001);
    widthTarget = Clamp(p[4], 0.f, 1.f);
    hpTarget = onePole(Clamp((double)p[3], 35.0, 450.0));
    pickupFilterTarget = onePole(3500 * pow(3.55, tone));
    for (auto& line : lines) {
      const double travel = line.length / sr;
      // The shortest setting damps low modes harder. High modes lose energy
      // faster across the range, with a separate adjustment for the pickup tone.
      line.bassTarget = (float)pow(10.0, -3.0 * travel / (rt * (1.055 + rt * 0.026)));
      line.midTarget = (float)pow(10.0, -3.0 * travel / rt);
      const double highGain = pow(10.0, -3.0 * travel / (rt * (0.33 + tone * 0.42)));
      line.trebleTarget = (float)(highGain / line.midTarget);
      if (!configured) {
        line.bassGain = line.bassTarget;
        line.midGain = line.midTarget;
        line.trebleGain = line.trebleTarget;
      }
    }
    for (auto& mode : modes) {
      const double relativeRT = (1.055 + rt * 0.026) / (1 + mode.hz * (0.00011 + 0.00018 * (1 - tone)));
      mode.lossTarget = (float)pow(10.0, -3.0 / (sr * rt * relativeRT));
      if (!configured) mode.loss = mode.lossTarget;
    }
    if (!configured) {
      preSamples = predelay;
      width = widthTarget;
      hp = hpTarget;
      pickupFilter = pickupFilterTarget;
      configured = true;
    }
    memcpy(last, p, sizeof last);
  }

  static void reflect(float* x) {
    // An orthogonal Walsh–Hadamard matrix spreads each reflection over the plate.
    for (int span = 1; span < kLines; span *= 2)
      for (int a = 0; a < kLines; a += 2 * span)
        for (int b = a; b < a + span; ++b) {
          const float first = x[b], second = x[b + span];
          x[b] = first + second;
          x[b + span] = first - second;
        }
  }

  void process(float* l, float* r, int n, const float* p, double) override {
    if (!configured || memcmp(last, p, sizeof last)) configure(p);
    static constexpr float excite[kLines] = {1, -1, 1, 1, -1, 1, -1, -1, 1, 1, -1, 1, -1, 1, 1, -1};
    static constexpr float leftPickup[kLines] = {1, .6f, -1, .8f, -.7f, 1, -1, .6f, 1, -1, .8f, -.7f, -1, -.8f, .8f, 1};
    static constexpr float rightPickup[kLines] = {-.8f, 1, -.7f, 1, .8f, -1, .6f, 1, .8f, 1, -.6f, -.8f, 1, -.7f, -1, .8f};
    static constexpr float dispersive[kDispersion] = {-.84f, -.81f, -.76f, -.69f, -.57f, -.41f};
    for (int frame = 0; frame < n; ++frame) {
      preSamples += glide * (predelay - preSamples);
      hp += glide * (hpTarget - hp);
      width += glide * (widthTarget - width);
      pickupFilter += glide * (pickupFilterTarget - pickupFilter);
      // The physical plate has a single exciter and two different pickup positions.
      pre.push(0.5f * (l[frame] + r[frame]));
      const float input = pre.at(preSamples);
      driveLow = Flush(driveLow + hp * (input - driveLow));
      driveHigh = Flush(driveHigh + driverFilter * (input - driveLow - driveHigh));
      float drive = driveHigh;
      // Bending waves disperse. The lower frequencies pick up more delay on their path to the pickups.
      for (int i = 0; i < kDispersion; ++i) {
        const float y = dispersive[i] * drive + dispersion[i];
        dispersion[i] = Flush(drive - dispersive[i] * y);
        drive = y;
      }
      modeInput = Flush(modeInput + modalFilter * (drive - modeInput));
      float wetL = 0, wetR = 0;
      for (auto& mode : modes) {
        mode.loss += glide * (mode.lossTarget - mode.loss);
        const float real = mode.real, imag = mode.imag;
        mode.real = Flush(mode.loss * (mode.cosine * real - mode.sine * imag) + modeInput);
        mode.imag = Flush(mode.loss * (mode.sine * real + mode.cosine * imag));
        wetL += mode.left * mode.imag;
        wetR += mode.right * mode.imag;
      }
      for (int i = 0; i < kDiffusers; ++i) {
        const float tap = diff[i].tap(diffLength[i]);
        const float g = i & 1 ? -0.66f : 0.66f;
        const float in = drive + g * tap;
        diff[i].push(Flush(in));
        drive = tap - g * in;
      }
      float feedback[kLines];
      for (int i = 0; i < kLines; ++i) {
        auto& line = lines[i];
        line.phase += line.phaseStep;
        if (line.phase >= 1.f) line.phase -= 1.f;
        const float triangle = 4.f * fabsf(line.phase - 0.5f) - 1.f;
        // The small movement helps distribute the modes without an audible chorus.
        const float output = line.delay.at(line.length + triangle * (float)(sr * 0.000045));
        const float sense = output + 0.33f * line.delay.tap(line.pickup);
        wetL += 0.25f * leftPickup[i] * sense;
        wetR += 0.25f * rightPickup[i] * sense;
        line.bassGain += glide * (line.bassTarget - line.bassGain);
        line.midGain += glide * (line.midTarget - line.midGain);
        line.trebleGain += glide * (line.trebleTarget - line.trebleGain);
        line.low = Flush(line.low + bassSplit * (output - line.low));
        const float body = line.midGain * output + (line.bassGain - line.midGain) * line.low;
        line.highShelf = Flush(line.highShelf + trebleSplit * (body - line.highShelf));
        feedback[i] = line.highShelf + line.trebleGain * (body - line.highShelf);
      }
      reflect(feedback);
      for (int i = 0; i < kLines; ++i)
        lines[i].delay.push(Flush(0.25f * (feedback[i] + excite[i] * drive)));
      pickupLow[0] = Flush(pickupLow[0] + pickupFilter * (wetL - pickupLow[0]));
      pickupLow[1] = Flush(pickupLow[1] + pickupFilter * (wetR - pickupLow[1]));
      // A gentle presence lift at the pickups, outside the feedback path.
      for (int c = 0; c < 2; ++c) presenceLow[c] = Flush(presenceLow[c] + presenceSplit * (pickupLow[c] - presenceLow[c]));
      const float outL = pickupLow[0] + 0.40f * (pickupLow[0] - presenceLow[0]);
      const float outR = pickupLow[1] + 0.40f * (pickupLow[1] - presenceLow[1]);
      const float mid = 0.5f * (outL + outR);
      const float side = 0.5f * width * (outL - outR);
      l[frame] = 1.24f * (mid + side);
      r[frame] = 1.24f * (mid - side);
    }
  }

  void reset() override {
    pre.clear();
    for (auto& delay : diff) delay.clear();
    for (auto& stage : dispersion) stage = 0;
    driveLow = driveHigh = modeInput = pickupLow[0] = pickupLow[1] = presenceLow[0] = presenceLow[1] = 0;
    for (auto& mode : modes) mode.real = mode.imag = 0;
    for (int i = 0; i < kLines; ++i) {
      auto& line = lines[i];
      line.delay.clear();
      line.low = line.highShelf = 0;
      line.phase = (float)((i * 7) % kLines) / kLines;
    }
    configured = false;
  }
};
