// Galaxy: stereo modulated feedback delay network with an optional rising input diffuser.
// All delay storage is allocated when the device is created.
struct FxGalaxy : FxDsp {
  static constexpr int N = 8;
  DelayLine line[N], pre[2], ap[2][2];
  float lowState[N] = {}, lowCoef = 0, smooth = 0, freezeRun = 0;
  float delayRun[N] = {}, preRun = 0, phase = 0;
  float sinOff[N], cosOff[N];
  float shelfLow = 999, shelfHigh = 999, resonance = -1;
  Biquad lo, hi;
  explicit FxGalaxy(double rate) : rate(rate) {
    for (int k = 0; k < N; ++k) {
      line[k].init((int)(rate * .43) + 32);
      double a = kTwoPi * k / N;
      sinOff[k] = (float)sin(a); cosOff[k] = (float)cos(a);
    }
    for (int c = 0; c < 2; ++c) {
      pre[c].init((int)(rate * 4.1) + 32);
      for (int j = 0; j < 2; ++j) ap[c][j].init((int)(rate * .05) + 32);
    }
    lowCoef = OnePoleCoef(rate, 9000);
    smooth = (float)(1 - exp(-1 / (rate * .025)));
  }
  double rate;
  void process(float* L, float* R, int n, const float* p, double tempo) override {
    static const float times[N] = {.031f,.043f,.059f,.071f,.089f,.113f,.139f,.173f};
    static const float aTimes[2][2] = {{.0047f,.0131f},{.0061f,.0173f}};
    const float gravity = Clamp(p[0], -1.f, 1.f);
    const float size = .40f + 1.95f * Clamp(p[1], 0.f, 1.f);
    const double bpm = tempo > 1 && tempo < 1000 ? tempo : 120;
    const float pd = Clamp(p[3] > .5f ? (float)(kFxNoteBeats[Clamp((int)lroundf(p[4]), 0, kFxNotes-1)] * 60 / bpm)
                                        : p[2] * .001f, 0.f, 2.f) * (float)rate;
    const float depth = Clamp(p[7], 0.f, 1.f);
    const float inc = (float)(kTwoPi * Clamp(p[8], .05f, 5.f) / rate);
    const float fb = Clamp(p[9], 0.f, 1.f);
    const float decay = .30f + 12.f * gravity * gravity + 30.f * fb * fb;
    const float wantFreeze = p[11] > .5f ? 1.f : 0.f;
    float gains[N], targets[N];
    for (int k = 0; k < N; ++k) {
      targets[k] = times[k] * size * (float)rate;
      gains[k] = expf(-6.907755f * times[k] * size / decay);
      if (delayRun[k] == 0) delayRun[k] = targets[k];
    }
    if (preRun == 0) preRun = pd;
    if (shelfLow != p[5] || shelfHigh != p[6] || resonance != p[10]) {
      shelfLow = p[5]; shelfHigh = p[6]; resonance = p[10];
      const double q = .707 + 1.1 * Clamp(resonance, 0.f, 1.f);
      lo.set(4, rate, 350, q, shelfLow);
      hi.set(5, rate, 2000, q, shelfHigh);
    }
    const float inverse = Max(0.f, -gravity);
    const float invTime = (.12f + .82f * size) * (float)rate;
    for (int i = 0; i < n; ++i) {
      freezeRun += smooth * (wantFreeze - freezeRun);
      preRun += smooth * (pd - preRun);
      float input[2] = {L[i], R[i]};
      for (int c = 0; c < 2; ++c) {
        pre[c].push(input[c]);
        float x = pre[c].at(1 + preRun);
        if (inverse > 0) {
          float swell = 0;
          // Increasing taps produce a reverse-like build before the diffuse tail.
          for (int t = 1; t <= 8; ++t)
            swell += pre[c].at(1 + preRun + invTime * t / 8) * (float)t;
          x = x * (1 - inverse) + swell * (inverse / 14.282857f);
        }
        x *= 1 - freezeRun;
        for (int j = 0; j < 2; ++j) {
          const float d = ap[c][j].at(aTimes[c][j] * (float)rate);
          const float v = x + .62f * d;
          ap[c][j].push(Flush(v));
          x = d - .62f * v;
        }
        input[c] = x;
      }
      float v[N], sum = 0, outL = 0, outR = 0;
      const float sn = sinf(phase), cs = cosf(phase);
      for (int k = 0; k < N; ++k) {
        delayRun[k] += smooth * (targets[k] - delayRun[k]);
        float mod = (sn * cosOff[k] + cs * sinOff[k]) * depth * (1 - freezeRun) * .0018f * (float)rate;
        v[k] = line[k].at(delayRun[k] + mod);
        sum += v[k];
        outL += (k & 1 ? -1.f : 1.f) * v[k];
        outR += (k & 2 ? -1.f : 1.f) * v[k];
      }
      for (int k = 0; k < N; ++k) {
        // Householder reflection is energy preserving. Damping is bypassed while frozen.
        float mixed = v[k] - .25f * sum;
        lowState[k] += lowCoef * (mixed - lowState[k]);
        float damped = mixed + (1 - freezeRun) * (lowState[k] - mixed);
        float gain = gains[k] + freezeRun * (1 - gains[k]);
        float feed = .25f * ((k & 1 ? -input[0] : input[0]) + (k & 2 ? -input[1] : input[1]));
        line[k].push(Flush(damped * gain + feed));
      }
      float wet[2] = {outL * .35355339f, outR * .35355339f};
      for (int c = 0; c < 2; ++c) wet[c] = hi.run(lo.run(wet[c], c), c);
      L[i] = wet[0]; R[i] = wet[1];
      phase += inc;
      if (phase >= kTwoPi) phase -= (float)kTwoPi;
    }
  }
  void reset() override {
    for (int k = 0; k < N; ++k) { line[k].clear(); lowState[k] = delayRun[k] = 0; }
    for (int c = 0; c < 2; ++c) {
      pre[c].clear();
      for (int j = 0; j < 2; ++j) ap[c][j].clear();
    }
    lo.clear(); hi.clear();
    preRun = phase = freezeRun = 0;
  }
};
