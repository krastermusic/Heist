// Fixed tables constructed at module load. The audio thread only interpolates.
// The step and ramp residuals share the same four-sample alignment.
namespace {
struct AftershockTables {
  float sine[2049], sat[2049], diode[8193], feedback[8193], asym[8193];
  float step[17][8], slope[17][8];

  static double window(double z) {
    double sum = 1, term = 1;
    for (int k = 1; k <= 64; ++k) {
      term *= z * z / (k * k);
      sum += term;
      if (term <= 1.e-6) break;
    }
    return sum;
  }
  AftershockTables() {
    constexpr double pi64 = 3.14159265358979323846;
    for (int j = 0; j <= 2048; ++j) {
      sine[j] = (float)sin(pi64 * j / 1024);
      sat[j] = 3.3f * tanhf((j - 1024) / (32.f * 3.3f));
    }
    for (int j = 0; j <= 8192; ++j) {
      const float x = (j - 4096) / 64.f;
      diode[j] = TremorDiode(x);
      feedback[j] = TremorFilterDiode(x);
      asym[j] = TremorAsym(x * 105.6f) / 105.6f;
    }
    double kernel[144] = {}, S[144], R[144], sum = 0, acc = 0, integral = 0;
    for (int j = 0; j < 144; ++j) {
      const double x = (j - 64) / 17., z = pi64 * .5 * x;
      if (fabs(x) < 4)
        kernel[j] = (z ? sin(z) / z : 1.) * window(8 * sqrt(1 - x * x / 16)) / window(8);
      sum += kernel[j];
    }
    for (int j = 0; j < 144; ++j) {
      S[j] = (acc += kernel[j]) / sum;
      R[j] = (integral += S[j] / 16);
    }
    for (int r = 0; r <= 16; ++r) for (int j = 0; j < 8; ++j) {
      const int i = Max(0, 16 * j + 15 - r);
      step[r][j] = (float)(S[i] - (j >= 4 ? 1 : 0));
      slope[r][j] = (float)(R[i] - (j >= 4 ? j - 3 - r / 16. + R[120] - 3.5625 : 0));
    }
  }
  template<int N> static float read(const float (&table)[N], float x) {
    if (!(x > 0)) return table[0];
    if (x >= N - 1) return table[N - 1];
    const int i = (int)x;
    return Mix(table[i], table[i + 1], x - i);
  }
  float sinCycle(float phase) const { return read(sine, 2048 * phase); }
  float soft(float x) const { return read(asym, 4096 + 64 * x); }
  void edge(float* pending, float t, float jump, float bend) const {
    if (!jump && !bend) return;
    const float row = Clamp(t, 0.f, 1.f) * 16;
    const int r = Min((int)row, 15);
    for (int j = 0; j < 8; ++j)
      pending[j] += jump * Mix(step[r][j], step[r+1][j], row-r)
                  + bend * Mix(slope[r][j], slope[r+1][j], row-r);
  }
};
const AftershockTables asTables;
float TremorSat(float x) { return asTables.read(asTables.sat, 1024 + x * 32); }
float AftershockExp(float x) {
  const float k = floorf(x - .5f), t = x - k;
  return ldexpf(1 + t * (.696066f + t * (.224494f + .0794402f * t)), (int)k);
}
float AftershockRandom(unsigned& state) {
  state = state * 0x0bb38433u + 0x3619636bu;
  return (state >> 9) * (2.f / 8388608.f) - 1.f;
}

// Solve events in chronological order, including both sides of a hard sync.
// All increments are fractions of a cycle per local sample.
float CloudSample(PercVoice::Partial& osc, float master, float audible, float width,
                  float saw, float pulse, float triangle) {
  float p = osc.phase, q = osc.master, t = 0;
  const float dw = width - osc.width;
  auto raw = [&]() {
    return p * saw + (osc.pulse ? pulse : 0.f) + triangle * (osc.falling ? 2 - 2*p : 2*p);
  };
  // At most two audible cycles and one master wrap per sample. Include
  // coincident resets and moving-width crossings in the iteration bound.
  for (int count = 0; count < 16; ++count) {
    float dt = 1 - t;
    int event = 0;
    auto consider = [&](int id, float distance, float speed) {
      if (speed > 0 && distance >= 0 && distance < dt * speed) {
        dt = distance / speed;
        event = id;
      }
    };
    consider(1, 1 - p, audible);
    const float w = osc.width + t * dw;
    if (osc.pulse) consider(2, p - w, dw - audible);
    else consider(2, w - p, audible - dw);
    if (!osc.falling) consider(3, .5f - p, audible);
    consider(4, 1 - q, master);
    p = Min(1.f, p + audible * dt);
    q = Min(1.f, q + master * dt);
    t += dt;
    if (!event) break;
    if (event == 2) {
      asTables.edge(osc.pending, t, osc.pulse ? -pulse : pulse, 0);
      osc.pulse = !osc.pulse;
    } else if (event == 3) {
      asTables.edge(osc.pending, t, 0, -4 * audible * triangle);
      osc.falling = true;
    } else {
      asTables.edge(osc.pending, t, -raw(), osc.falling ? 4 * audible * triangle : 0);
      p = 0;
      if (event == 4) q = 0;
      osc.falling = osc.pulse = false;
    }
  }
  osc.phase = p;
  osc.master = q;
  osc.width = width;
  osc.pending[4] += raw();
  const float result = osc.pending[0] - .5f;
  for (int j = 0; j < 7; ++j) osc.pending[j] = osc.pending[j+1];
  osc.pending[7] = 0;
  return result;
}
}
