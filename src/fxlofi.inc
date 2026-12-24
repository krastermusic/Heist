// Stereo tape and tube coloration, shared transport, band limiting and a linked compressor.
#include "filter.h"
struct FxLofi : FxDsp {
  using Settings = FxLofiSettings;
  struct Route {
    int filters = Settings::BeforeCompressor;
    int compressor = Settings::Post;
    int noise = Settings::Pre;
    int drive = Settings::FollowChain;
    int highModel = Settings::Sem, lowModel = Settings::Sem;
    bool operator==(const Route& other) const {
      return filters == other.filters && compressor == other.compressor && noise == other.noise
          && drive == other.drive && highModel == other.highModel && lowModel == other.lowModel;
    }
  } route, desiredRoute;
  struct OversampleDrive {
    Os2 base, upper;
    template <class Shape> float run(float x, const Shape& shape) {
      float halves[2];
      base.up(x, halves[0], halves[1]);
      for (float& sample : halves) {
        float first, second;
        upper.up(sample, first, second);
        first = shape(first);
        second = shape(second);
        sample = upper.down(first, second);
      }
      return base.down(halves[0], halves[1]);
    }
    void clear() { base.clear(); upper.clear(); }
  };
  struct Filter {
    VFilter vintage;
    BiquadT<double> sallen;
    int model = Settings::Sem;
    bool high = false;
    float g = 0, damping = 1.414f;
    float band[2] = {}, low[2] = {};

    void select(int type, bool highPass) {
      model = type;
      high = highPass;
      if (model == Settings::Ladder) vintage.setType(FALG_JAPAN, high ? 5 : 1);
      else if (model == Settings::Ms20) vintage.setType(FALG_MS20, high ? 2 : 0);
      clear();
    }
    void clear() {
      band[0] = band[1] = low[0] = low[1] = 0;
      vintage.reset();
      sallen.clear();
    }
    void set(double sr, float hz, float q) {
      if (model == Settings::Ladder) {
        vintage.set(hz * (high ? .72f : 1.45f), 0, (float)sr);
        const float resonance = Clamp(log2f(q / .7071f) / 3.5f, 0.f, 1.f);
        vintage.lk = 3.66f * resonance;
        vintage.outGain = high ? 1.f : 1.f + .60f * vintage.lk;
      } else if (model == Settings::Ms20) {
        vintage.set(hz, 0, (float)sr);
        vintage.st[0].q = 1 / q;
      } else if (model == Settings::SallenKey) {
        // Active two-pole response with rounded amplifier headroom.
        sallen.set(high ? 1 : 0, sr, hz, .7071 + .83 * (q - .7071));
      } else {
        g = (float)tan(kPi * Min((double)hz, .46 * sr) / sr);
        damping = 1 / q;
      }
    }
    void run(float* frame, float mix) {
      float shaped[2] = {frame[0], frame[1]};
      if (model == Settings::Ladder || model == Settings::Ms20) {
        vintage.run(shaped[0], shaped[1]);
        if (high && model == Settings::Ms20) {
          shaped[0] /= 1.1f;
          shaped[1] /= 1.1f;
        }
      } else for (int c = 0; c < 2; ++c) {
        if (model == Settings::SallenKey) {
          const float x = sallen.run(shaped[c], c);
          const float rail = x >= 0 ? 1.24f : 1.10f;
          const float beyond = fabsf(x) - rail;
          shaped[c] = beyond > 0 ? copysignf(rail + .68f * tanhf(beyond / .68f), x) : x;
        } else {
          // SEM-style state-variable core. A rising band voltage gently damps the resonant loop.
          const float b2 = band[c] * band[c];
          const float k = damping + .39f * b2 / (.85f + b2);
          const float a = 1 / (1 + g * (g + k));
          const float v = shaped[c] - low[c];
          const float b = a * (band[c] + g * v);
          const float l = low[c] + g * b;
          band[c] = Flush(2 * b - band[c]);
          low[c] = Flush(2 * l - low[c]);
          shaped[c] = high ? shaped[c] - k * b - l : l;
        }
      }
      frame[0] += mix * (shaped[0] - frame[0]);
      frame[1] += mix * (shaped[1] - frame[1]);
    }
  };
  enum Param { Tape, Tube, Wow, Flutter, HighPass, LowPass, Threshold, Ratio, Attack, Release, Makeup, Noise, Count };
  static_assert(Count <= kFxParams, "Lo-Fi controls exceed the effect slot capacity");
  struct Channel {
    DelayLine transport;
    OversampleDrive oversampler;
    Rng hiss;
    float tapeLow = 0, tapeBody = 0, tapeLevel = 0, flux = 0, tubeDc = 0, wearLow = 0;
    float hissLow = 0, hissHigh = 0;
    float noise(float lowCut, float highCut) {
      const float white = hiss.white();
      hissLow = Flush(hissLow + lowCut * (white - hissLow));
      hissHigh = Flush(hissHigh + highCut * (white - hissLow - hissHigh));
      return hissHigh;
    }
  } ch[2];
  OversampleDrive dry[2][2];
  Filter highPass, lowPass;
  Rng wear;
  float age = 0, targetAge = 0, drop = 0, dropDepth = 0, dropSkew = 0;
  float dropAttack = 0, dropRelease = 0, wearLowCut = 0;
  int dropFrames = 0;
  float p[Count] = {}, last[Count] = {};
  float glide = 0, attack = 1, release = 1;
  float tapeRoll = 0, tapeBody = 0, tapeAttack = 0, tapeRelease = 0, tapeMemory = 0, coupling = 0, grDb = 0;
  float noiseFollow = 1, noiseEnvelope = 0, noiseAttack = 0, noiseDecay = 0;
  int attackMs10 = 0, decayMs10 = 0;
  int noiseType = Settings::TapeHiss;
  float noiseWeights[Settings::NoiseTypes] = {};
  float hissLowCut = 0, hissHighCut = 0;
  Rng vinyl;
  float crackle = 0, crackleTail = 0, cracklePan = 0;
  float crackleFall = 0, crackleTailFall = 0, crackleChance = 0;
  double humPhase = 0;
  float targetHighQ = .7071f, targetLowQ = .7071f, highQ = .7071f, lowQ = .7071f;
  float routeWet = 1, routeStep = 0;
  // Incommensurate transport components avoid a regular vibrato cycle.
  static constexpr double rates[4] = {0.56, 1.53, 6.7, 12.31};
  double phase[4] = {};
  int filterClock = 0;
  bool configured = false;

  explicit FxLofi(double rate) {
    sr = rate;
    glide = (float)GlideK(sr);
    tapeRoll = OnePoleCoef(4 * sr, 3850);
    tapeBody = OnePoleCoef(4 * sr, 140);
    tapeMemory = OnePoleCoef(4 * sr, 750);
    tapeAttack = TimeCoef(4 * sr, 2.5);
    tapeRelease = TimeCoef(4 * sr, 42);
    coupling = OnePoleCoef(4 * sr, 13);
    wearLowCut = OnePoleCoef(sr, 2350);
    dropAttack = TimeCoef(sr, 2.2);
    dropRelease = TimeCoef(sr, 14);
    hissLowCut = OnePoleCoef(sr, 580);
    hissHighCut = OnePoleCoef(sr, Min(9700.0, sr * .45));
    crackleFall = 1 - TimeCoef(sr, .22);
    crackleTailFall = 1 - TimeCoef(sr, .91);
    crackleChance = (float)(1 - exp(-78.0 / sr));
    routeStep = (float)(1 / (.004 * sr));
    setLofiSettings({}, 1.f);
    for (auto& c : ch) c.transport.init((int)ceil(.032 * sr) + 2);
    reset();
  }

  void configure(const float* params) {
    memcpy(last, params, sizeof last);
    const auto& def = FxInfo(FX_LOFI);
    for (int i = 0; i < Count; ++i) last[i] = Clamp(last[i], def.p[i].mn, def.p[i].mx);
    attack = TimeCoef(sr, last[Attack]);
    release = TimeCoef(sr, last[Release]);
    if (!configured) {
      memcpy(p, last, sizeof p);
      applyRoute();
      age = targetAge;
      highQ = targetHighQ;
      lowQ = targetLowQ;
      noiseWeights[noiseType] = 1;
      configured = true;
    }
  }

  void applyRoute() {
    route = desiredRoute;
    highPass.select(route.highModel, true);
    lowPass.select(route.lowModel, false);
    filterClock = 0;
  }

  float saturate(Channel& c, float x, float tapeDrive, float tapeTrim, float tubeDrive, float tubeTrim, float bias, float tubeZero) {
    if (p[Tape] > 0) {
      c.tapeLow = Flush(c.tapeLow + tapeRoll * (x - c.tapeLow));
      c.tapeBody = Flush(c.tapeBody + tapeBody * (x - c.tapeBody));
      const float level = fabsf(x);
      c.tapeLevel = Flush(c.tapeLevel + (level > c.tapeLevel ? tapeAttack : tapeRelease) * (level - c.tapeLevel));
      const float loss = p[Tape] * (.16f + .38f * Min(c.tapeLevel, 1.f));
      const float input = x + .19f * p[Tape] * c.tapeBody - loss * (x - c.tapeLow);
      const float memory = .18f * p[Tape] * c.flux;
      const float magnetized = tanhf(tapeDrive * input + memory);
      c.flux = Flush(c.flux + tapeMemory * (magnetized - c.flux));
      const float taped = (magnetized - tanhf(memory)) * tapeTrim;
      x += p[Tape] * (taped - x);
    }
    if (p[Tube] > 0) {
      // A biased transfer generates even harmonics; the coupling stage removes the DC shift.
      const float curve = (tanhf(tubeDrive * x + bias) - tubeZero) * tubeTrim;
      const float valve = p[Tube] * (curve - x);
      c.tubeDc = Flush(c.tubeDc + coupling * (valve - c.tubeDc));
      x += valve - c.tubeDc;
    }
    return x;
  }

  void updateWear() {
    if (dropFrames > 0) --dropFrames;
    else if (age > .02f && (wear.white() + 1.f) * .5f < (3.4f / sr) * age * age * age) {
      const float depth = (wear.white() + 1.f) * .5f;
      const float length = (wear.white() + 1.f) * .5f;
      dropDepth = age * (.19f + .78f * depth);
      dropFrames = Max(1, (int)(sr * (.012 + (.028 + .100 * age) * length * length)));
      dropSkew = .19f * wear.white();
    }
    const float target = dropFrames > 0 && age > .02f ? dropDepth : 0.f;
    drop = Flush(drop + (target > drop ? dropAttack : dropRelease) * (target - drop));
  }

  void color(float* frame) {
    for (int k = 0; k < 4; ++k) {
      phase[k] += rates[k] / sr;
      if (phase[k] >= 1) phase[k] -= 1;
    }
    updateWear();
    const float wearAmount = age * age;
    const double wow = .0088 * p[Wow] * p[Wow] + .0018 * wearAmount;
    const double flutter = .00135 * p[Flutter] * p[Flutter] + .00033 * wearAmount;
    // A shared read head preserves stereo. A dropout briefly drags the apparent tape speed.
    const double delay = 1 + sr * (wow * (1 + .72 * sin(kTwoPi * phase[0]) + .28 * sin(kTwoPi * phase[1]))
                                 + flutter * (1 + .72 * sin(kTwoPi * phase[2]) + .28 * sin(kTwoPi * phase[3]))
                                 + .0014 * drop * age);
    const float tapeDrive = 1 + 11 * p[Tape] * p[Tape];
    const float tubeDrive = 1 + 15 * p[Tube] * p[Tube];
    const float tapeTrim = .29f + .71f / tapeDrive;
    const float tubeTrim = .35f + .65f / tubeDrive;
    const float bias = .79f * p[Tube];
    const float tubeZero = p[Tube] > 0 ? tanhf(bias) : 0.f;
    for (int c = 0; c < 2; ++c) {
      auto& channel = ch[c];
      const float driven = channel.oversampler.run(frame[c], [&](float x) {
        return saturate(channel, x, tapeDrive, tapeTrim, tubeDrive, tubeTrim, bias, tubeZero);
      });
      channel.transport.push(driven);
      const float read = channel.transport.at(delay);
      channel.wearLow = Flush(channel.wearLow + wearLowCut * (read - channel.wearLow));
      const float dull = Clamp(.58f * wearAmount + .38f * drop, 0.f, 1.f);
      const float depth = Clamp(drop * (1 + (c == 0 ? dropSkew : -dropSkew)), 0.f, .98f);
      frame[c] = (read + dull * (channel.wearLow - read)) * (1 - depth);
    }
  }

  void filter(float* frame) {
    highPass.run(frame, Clamp((p[HighPass] - 20.f) / 5.f, 0.f, 1.f));
    lowPass.run(frame, Clamp((20000.f - p[LowPass]) / 1500.f, 0.f, 1.f));
  }

  void compress(float* frame) {
    const float peak = Max(fabsf(frame[0]), fabsf(frame[1]));
    const float above = GainDb(peak) - p[Threshold];
    const float knee = Clamp(above + 3.f, 0.f, 6.f);
    const float wanted = (1.f - 1.f / p[Ratio]) * (knee * knee / 12.f + Max(above - 3.f, 0.f));
    grDb = Flush(grDb + (wanted > grDb ? attack : release) * (wanted - grDb));
    const float gain = DbG(p[Makeup] - grDb);
    frame[0] *= gain;
    frame[1] *= gain;
  }

  void addNoise(float* frame, float inputPeak) {
    const float target = Clamp(noiseFollow < 0 ? inputPeak : noiseFollow, 0.f, 1.f);
    noiseEnvelope = Flush(noiseEnvelope + (target > noiseEnvelope ? noiseAttack : noiseDecay) * (target - noiseEnvelope));
    const float amount = .21f * p[Noise] * p[Noise] * noiseEnvelope;
    for (int mode = 0; mode < Settings::NoiseTypes; ++mode) {
      const float weight = mode == noiseType ? 1.f : 0.f;
      noiseWeights[mode] = Flush(noiseWeights[mode] + glide * (weight - noiseWeights[mode]));
    }
    if (amount <= 0) return;
    const float vinylWeight = noiseWeights[Settings::VinylCrackle];
    const float humWeight = noiseWeights[Settings::Hum];
    float clicks = 0, hum = 0;
    if (vinylWeight > 1e-5f) {
      if ((vinyl.white() + 1.f) * .5f < crackleChance) {
        const float pulse = vinyl.white();
        crackle += pulse * (.12f + .88f * pulse * pulse);
        crackleTail += pulse;
        cracklePan = .31f * vinyl.white();
      }
      clicks = Clamp(crackle - .23f * crackleTail, -1.f, 1.f);
      crackle = Flush(crackle * crackleFall);
      crackleTail = Flush(crackleTail * crackleTailFall);
    }
    if (humWeight > 1e-5f) {
      humPhase += 50.0 / sr;
      if (humPhase >= 1) humPhase -= 1;
      const double angle = kTwoPi * humPhase;
      hum = (float)(.57 * sin(angle) + .13 * sin(2 * angle + .43) + .07 * sin(3 * angle) + .025 * sin(5 * angle));
    }
    for (int c = 0; c < 2; ++c) {
      const float surface = ch[c].noise(hissLowCut, hissHighCut);
      const float pan = c ? 1.f + cracklePan : 1.f - cracklePan;
      frame[c] += amount * (noiseWeights[Settings::TapeHiss] * surface
                            + vinylWeight * (pan * clicks + .055f * surface) + humWeight * hum);
    }
  }

  void process(float* l, float* r, int n, const float* params, double) override {
    if (!configured || memcmp(last, params, sizeof last)) configure(params);
    for (int i = 0; i < n; ++i) {
      for (int k = Tape; k <= Ratio; ++k) p[k] += glide * (last[k] - p[k]);
      p[Makeup] += glide * (last[Makeup] - p[Makeup]);
      p[Noise] += glide * (last[Noise] - p[Noise]);
      highQ += glide * (targetHighQ - highQ);
      lowQ += glide * (targetLowQ - lowQ);
      age += glide * (targetAge - age);
      if (route == desiredRoute) routeWet = Min(1.f, routeWet + routeStep);
      else {
        // Fade through the dry input before reconnecting the stages.
        routeWet = Max(0.f, routeWet - routeStep);
        if (routeWet == 0) applyRoute();
      }
      if (filterClock == 0) {
        highPass.set(sr, p[HighPass], highQ);
        lowPass.set(sr, p[LowPass], lowQ);
      }
      filterClock = (filterClock + 1) & 15;
      const float inputPeak = Max(fabsf(l[i]), fabsf(r[i]));
      float frame[2] = {l[i], r[i]};
      const bool filtersFirst = route.filters == Settings::First || route.drive == Settings::AfterFilters;
      if (filtersFirst) filter(frame);
      if (route.compressor == Settings::Post) color(frame);
      if (route.noise == Settings::Pre) addNoise(frame, inputPeak);
      if (!filtersFirst && route.filters == Settings::BeforeCompressor) filter(frame);
      compress(frame);
      if (route.noise == Settings::Post) addNoise(frame, inputPeak);
      if (route.compressor == Settings::Pre) color(frame);
      if (route.filters == Settings::Last) filter(frame);
      if (routeWet < 1.f) {
        frame[0] = l[i] + routeWet * (frame[0] - l[i]);
        frame[1] = r[i] + routeWet * (frame[1] - r[i]);
      }
      l[i] = frame[0];
      r[i] = frame[1];
    }
    publishReduction(grDb);
  }

  void setLofiSettings(const Settings& settings, float follow) override {
    noiseFollow = follow;
    noiseType = settings.noiseType;
    const int drive = settings.filters == Settings::Last ? (int)Settings::FollowChain : settings.driveOrder;
    desiredRoute = {settings.filters, settings.compressor, settings.noisePosition, drive, settings.highModel, settings.lowModel};
    targetAge = settings.age * .0001f;
    targetHighQ = settings.highQ * .0001f;
    targetLowQ = settings.lowQ * .0001f;
    if (attackMs10 != settings.noiseAttack) {
      attackMs10 = settings.noiseAttack;
      noiseAttack = TimeCoef(sr, .1 * attackMs10);
    }
    if (decayMs10 != settings.noiseDecay) {
      decayMs10 = settings.noiseDecay;
      noiseDecay = TimeCoef(sr, .1 * decayMs10);
    }
  }

  bool aligns() const override { return true; }
  void alignDry(float* l, float* r, int n, int which) override {
    auto& align = dry[which & 1];
    for (int i = 0; i < n; ++i) {
      l[i] = align[0].run(l[i], [](float sample) { return sample; });
      r[i] = align[1].run(r[i], [](float sample) { return sample; });
    }
  }

  void reset() override {
    for (auto& c : ch) {
      c.transport.clear();
      c.oversampler.clear();
      c.tapeLow = c.tapeBody = c.tapeLevel = c.flux = c.tubeDc = c.wearLow = 0;
      c.hissLow = c.hissHigh = 0;
    }
    ch[0].hiss.s = 49211;
    ch[1].hiss.s = 95813;
    noiseEnvelope = 0;
    for (auto& weight : noiseWeights) weight = 0;
    vinyl.s = 62453;
    humPhase = 0;
    crackle = crackleTail = cracklePan = 0;
    routeWet = 1;
    wear.s = 39223;
    drop = dropDepth = dropSkew = 0;
    dropFrames = 0;
    for (auto& path : dry) for (auto& channel : path) channel.clear();
    highPass.clear();
    lowPass.clear();
    phase[0] = .37;
    phase[1] = .13;
    phase[2] = .61;
    phase[3] = .21;
    grDb = outPeak = 0;
    publishReduction(0);
    filterClock = 0;
    configured = false;
  }
};

// Standalone noise generator using the Lo-Fi effect's three noise textures.
// The same source follower can drive the noise level or its AM depth.
struct FxNoise : FxDsp {
  enum { TapeHiss, VinylCrackle, Hum, NoiseTypes };
  enum { AddNoise, Am, AmOnly };
  Rng hiss[2], vinyl;
  BiquadT<double> hp[2], lp[2];
  float hissLow[2] = {}, hissHigh[2] = {};
  float noiseFollow = 1.f, envelope = 0.f;
  float attack = 1.f, decay = 1.f;
  float weights[NoiseTypes] = {};
  float crackle = 0.f, crackleTail = 0.f, cracklePan = 0.f;
  float crackleFall = 0.f, crackleTailFall = 0.f, crackleChance = 0.f;
  double humPhase = 0.0;
  float glide = 0.f, hissLowCut = 0.f, hissHighCut = 0.f;
  float current[8] = {};
  bool configured = false;

  explicit FxNoise(double rate) {
    sr = rate;
    glide = (float)GlideK(sr);
    hissLowCut = OnePoleCoef(sr, 580);
    hissHighCut = OnePoleCoef(sr, Min(9700.0, sr * .45));
    crackleFall = 1.f - TimeCoef(sr, .22);
    crackleTailFall = 1.f - TimeCoef(sr, .91);
    crackleChance = (float)(1.0 - exp(-78.0 / sr));
    hiss[0].s = 49211; hiss[1].s = 95813; vinyl.s = 62453;
  }
  void setLofiSettings(const FxLofiSettings& settings, float follow) override {
    (void)settings;
    noiseFollow = follow;
  }
  void updateFilters() {
    const float h = current[3], l = current[4], q = current[5];
    for (int c = 0; c < 2; ++c) {
      hp[c].set(1, sr, h, q);
      lp[c].set(0, sr, l, q);
    }
  }
  void process(float* L, float* R, int n, const float* p, double) override {
    if (!configured) {
      memcpy(current, p, sizeof current);
      for (int mode = 0; mode < NoiseTypes; ++mode) weights[mode] = mode == (int)lroundf(p[0]) ? 1.f : 0.f;
      updateFilters();
      configured = true;
    }
    attack = TimeCoef(sr, Max(.1f, p[6]));
    decay = TimeCoef(sr, Max(5.f, p[7]));
    const int selected = Clamp((int)lroundf(p[0]), 0, NoiseTypes - 1);
    const int mode = Clamp((int)lroundf(p[1]), 0, (int)AmOnly);
    for (int i = 0; i < n; ++i) {
      for (int k = 0; k < 8; ++k) {
        const float next = current[k] + (p[k] - current[k]) * glide;
        current[k] = next;
      }
      for (int t = 0; t < NoiseTypes; ++t) {
        const float want = t == selected ? 1.f : 0.f;
        weights[t] = Flush(weights[t] + glide * (want - weights[t]));
      }
      const float inputPeak = Max(fabsf(L[i]), fabsf(R[i]));
      const float target = Clamp(noiseFollow < 0.f ? inputPeak : noiseFollow, 0.f, 1.f);
      envelope = Flush(envelope + (target > envelope ? attack : decay) * (target - envelope));

      float clicks = 0.f, hum = 0.f;
      if (weights[VinylCrackle] > 1e-5f && (vinyl.white() + 1.f) * .5f < crackleChance) {
        const float pulse = vinyl.white();
        crackle += pulse * (.12f + .88f * pulse * pulse);
        crackleTail += pulse;
        cracklePan = .31f * vinyl.white();
      }
      if (weights[VinylCrackle] > 1e-5f) {
        clicks = Clamp(crackle - .23f * crackleTail, -1.f, 1.f);
        crackle = Flush(crackle * crackleFall);
        crackleTail = Flush(crackleTail * crackleTailFall);
      }
      if (weights[Hum] > 1e-5f) {
        humPhase += 50.0 / sr;
        if (humPhase >= 1.0) humPhase -= 1.0;
        const double a = kTwoPi * humPhase;
        hum = (float)(.57 * sin(a) + .13 * sin(2 * a + .43) + .07 * sin(3 * a) + .025 * sin(5 * a));
      }
      float noise[2];
      for (int c = 0; c < 2; ++c) {
        const float white = hiss[c].white();
        hissLow[c] = Flush(hissLow[c] + hissLowCut * (white - hissLow[c]));
        hissHigh[c] = Flush(hissHigh[c] + hissHighCut * (white - hissLow[c] - hissHigh[c]));
        const float pan = c ? 1.f + cracklePan : 1.f - cracklePan;
        noise[c] = weights[TapeHiss] * hissHigh[c] +
                   weights[VinylCrackle] * (pan * clicks + .055f * hissHigh[c]) +
                   weights[Hum] * hum;
        if (current[3] > 20.f) noise[c] = (float)hp[c].run(noise[c], c);
        if (current[4] < 20000.f) noise[c] = (float)lp[c].run(noise[c], c);
      }
      const float amount = .21f * current[2] * current[2] * envelope;
      if (mode == AddNoise) {
        L[i] += amount * noise[0];
        R[i] += amount * noise[1];
      } else {
        const float depth = current[2] * envelope;
        L[i] *= 1.f + depth * noise[0];
        R[i] *= 1.f + depth * noise[1];
      }
    }
    updateFilters();
  }
  void reset() override {
    hiss[0].s = 49211; hiss[1].s = 95813; vinyl.s = 62453;
    memset(hissLow, 0, sizeof hissLow); memset(hissHigh, 0, sizeof hissHigh);
    memset(weights, 0, sizeof weights);
    hp[0].clear(); hp[1].clear(); lp[0].clear(); lp[1].clear();
    envelope = crackle = crackleTail = cracklePan = 0.f;
    humPhase = 0.0;
    configured = false;
  }
};
