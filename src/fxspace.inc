// Independent plate, hall and ambient reverberators. Delay storage is allocated
// at construction. Reset invalidates history without clearing large buffers.
struct SpaceDelay {
  float* data = nullptr;
  int mask = 0, pos = 0, valid = 0;
  void init(int length) {
    int n = 1; while (n < length + 4) n <<= 1;
    data = (float*)calloc(n, sizeof(float)); mask = n - 1;
  }
  ~SpaceDelay() { free(data); }
  void clear() { pos = valid = 0; }
  void push(float x) { data[pos] = Flush(x); pos = (pos + 1) & mask; if (valid < mask) ++valid; }
  float tap(float delay) const {
    delay = Clamp(delay, 1.f, (float)mask - 1);
    int d = (int)delay;
    float f = delay - d;
    if (d > valid) return 0;
    float a = data[(pos - d) & mask];
    float b = d + 1 <= valid ? data[(pos - d - 1) & mask] : 0;
    return a + f * (b - a);
  }
  float allpass(float x, float delay, float g) {
    float z = tap(delay), v = x + g * z;
    push(v); return z - g * v;
  }
};
struct SpaceDamp {
  float low = 0, high = 0;
  float run(float x, float a, float b, float gl, float gm, float gh) {
    low = Flush(low + a * (x - low));
    high = Flush(high + b * (x - high));
    return gl * low + gm * (high - low) + gh * (x - high);
  }
  void clear() { low = high = 0; }
};
struct FxSpace : FxDsp {
  enum { Plate, Hall, Ambient };
  static constexpr int N = 8;
  double rate;
  int mode;
  SpaceDelay pre[2], diff[2][4], tank[N], plateAp[2][2];
  SpaceDamp damp[N];
  float lowK, highK, slew, phase = 0, sm[kFxParams] = {}, delays[N] = {};
  float gain[N][3] = {};
  bool started = false;
  float sinOff[N], cosOff[N];
  FxSpace(double sr, int m) : rate(sr), mode(m) {
    for (int c = 0; c < 2; ++c) {
      pre[c].init((int)(sr * .55) + 32);
      for (int j = 0; j < 4; ++j) diff[c][j].init((int)(sr * .09) + 32);
      for (int j = 0; j < 2; ++j) plateAp[c][j].init((int)(sr * .09) + 32);
    }
    for (int k = 0; k < N; ++k) {
      tank[k].init((int)(sr * .70) + 32);
      float a = (float)(kTwoPi * k / N);
      sinOff[k] = sinf(a); cosOff[k] = cosf(a);
    }
    lowK = OnePoleCoef(sr, 250);
    highK = OnePoleCoef(sr, 4500);
    slew = (float)(1 - exp(-1 / (sr * .035)));
  }
  void reset() override {
    for (int c = 0; c < 2; ++c) {
      pre[c].clear();
      for (int j = 0; j < 4; ++j) diff[c][j].clear();
      for (int j = 0; j < 2; ++j) plateAp[c][j].clear();
    }
    for (int k = 0; k < N; ++k) { tank[k].clear(); damp[k].clear(); }
    memset(delays, 0, sizeof(delays)); memset(gain, 0, sizeof(gain));
    phase = 0; started = false;
  }
  void process(float* L, float* R, int n, const float* p, double) override {
    // Parameter order: RT60 ms, size, predelay ms, diffusion, damping,
    // low/high RT60 ratios, modulation Hz/depth, width, freeze.
    static const float dPlate[2] = {.0713f, .0897f};
    static const float dHall[N] = {.0311f,.0437f,.0599f,.0719f,.0893f,.1133f,.1399f,.1733f};
    static const float dAmbient[N] = {.0731f,.0917f,.1199f,.1439f,.1793f,.2137f,.2693f,.3191f};
    static const float dt[2][4] = {{.0047f,.0073f,.0113f,.0179f},{.0053f,.0089f,.0131f,.0197f}};
    float target[kFxParams];
    for (int j = 0; j < kFxParams; ++j) target[j] = p[j];
    target[0] = Clamp(p[0] * .001f, .2f, 60.f);
    target[1] = .45f + 1.65f * Clamp(p[1], 0.f, 1.f);
    target[2] = Clamp(p[2] * .001f, 0.f, .5f) * (float)rate;
    target[3] = .15f + .60f * Clamp(p[3], 0.f, 1.f);
    target[4] = Clamp(p[4], 0.f, 1.f);
    target[5] = Clamp(p[5], .5f, 2.f);
    target[6] = Clamp(p[6], .25f, 1.5f);
    target[7] = Clamp(p[7], .05f, 5.f);
    target[8] = Clamp(p[8], 0.f, 1.f);
    target[9] = Clamp(p[9], 0.f, 1.f);
    target[10] = p[10] > .5f ? 1.f : 0.f;
    if (!started) { memcpy(sm, target, sizeof(sm)); started = true; }
    int count = mode == Plate ? 2 : N;
    const float* times = mode == Ambient ? dAmbient : dHall;
    float lengths[N], want[N][3];
    for (int k = 0; k < count; ++k) {
      float seconds = mode == Plate ? dPlate[k] : times[k];
      // Plate's loop also includes its two serial allpasses.
      if (mode == Plate) seconds += .030f;
      lengths[k] = (mode == Plate ? dPlate[k] : times[k]) * (float)rate;
      float t = seconds * (.45f + 1.65f * Clamp(p[1], 0.f, 1.f));
      float rt = target[0];
      want[k][0] = expf(-6.907755f * t / (rt * target[5]));
      want[k][1] = expf(-6.907755f * t / rt);
      want[k][2] = expf(-6.907755f * t / (rt * target[6] * (1 - .65f * target[4])));
      if (delays[k] == 0) {
        delays[k] = lengths[k] * sm[1];
        for (int b = 0; b < 3; ++b) gain[k][b] = want[k][b];
      }
    }
    for (int i = 0; i < n; ++i) {
      for (int j = 1; j <= 10; ++j) sm[j] += slew * (target[j] - sm[j]);
      float in[2] = {L[i], R[i]};
      for (int c = 0; c < 2; ++c) {
        pre[c].push(in[c]);
        float x = pre[c].tap(1 + sm[2]) * (1 - sm[10]);
        int stages = mode == Ambient ? 4 : mode == Plate ? 4 : 2;
        for (int j = 0; j < stages; ++j)
          x = diff[c][j].allpass(x, dt[c][j] * (float)rate * (.65f + .35f * sm[1]), sm[3]);
        in[c] = x;
      }
      float sn = sinf(phase), cs = cosf(phase);
      float v[N] = {}, sum = 0, outL = 0, outR = 0;
      for (int k = 0; k < count; ++k) {
        delays[k] += slew * (lengths[k] * sm[1] - delays[k]);
        float mod = (sn * cosOff[k] + cs * sinOff[k]) * sm[8] * (1 - sm[10]) * .0012f * (float)rate;
        v[k] = tank[k].tap(delays[k] + mod);
        sum += v[k];
        for (int b = 0; b < 3; ++b) gain[k][b] += slew * (want[k][b] - gain[k][b]);
      }
      if (mode == Plate) {
        // Cross-coupled modulated plate tank, with stereo taps before feedback.
        for (int c = 0; c < 2; ++c) {
          float x = v[1-c];
          for (int j = 0; j < 2; ++j) {
            float t = (j ? .0211f : .0127f) * (1 + .21f * c) * (float)rate * sm[1];
            x = plateAp[c][j].allpass(x, t, j ? .50f : sm[3]);
          }
          float g[3]; for (int b = 0; b < 3; ++b) g[b] = gain[c][b] + sm[10] * (1 - gain[c][b]);
          x = damp[c].run(x, lowK, highK, g[0], g[1], g[2]);
          tank[c].push(x + .35f * (in[c] + .25f * in[1-c]));
        }
        outL = .65f * v[0] + .35f * v[1];
        outR = .65f * v[1] - .35f * v[0];
      } else {
        for (int k = 0; k < N; ++k) {
          float x = v[k] - .25f * sum; // orthogonal Householder matrix
          float g[3]; for (int b = 0; b < 3; ++b) g[b] = gain[k][b] + sm[10] * (1 - gain[k][b]);
          x = damp[k].run(x, lowK, highK, g[0], g[1], g[2]);
          float feed = .25f * ((k & 1 ? -in[0] : in[0]) + (k & 2 ? -in[1] : in[1]));
          tank[k].push(x + feed);
          outL += (k & 1 ? -1.f : 1.f) * v[k];
          outR += (k & 2 ? -1.f : 1.f) * v[k];
        }
        outL *= .35355339f; outR *= .35355339f;
      }
      float mid = .5f * (outL + outR), side = .5f * (outL - outR) * sm[9];
      L[i] = mid + side; R[i] = mid - side;
      phase += (float)(kTwoPi / rate) * sm[7];
      if (phase >= kTwoPi) phase -= (float)kTwoPi;
    }
  }
};
