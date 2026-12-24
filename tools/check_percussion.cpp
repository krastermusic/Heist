#include "../src/percussion.h"
#include <cassert>
#include <chrono>
#include <complex>
#include <cstdio>
#include <vector>

using Samples = std::vector<float>;
static constexpr double Pi = 3.14159265358979323846;

static void fft(std::vector<std::complex<double>>& x) {
  const size_t n = x.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n / 2;
    for (; j & bit; bit /= 2) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(x[i], x[j]);
  }
  for (size_t size = 2; size <= n; size *= 2) {
    auto root = std::polar(1.0, -2 * Pi / size);
    for (size_t base = 0; base < n; base += size) {
      std::complex<double> w = 1;
      for (size_t j = 0; j < size / 2; ++j) {
        const auto even = x[base + j], odd = w * x[base + j + size / 2];
        x[base + j] = even + odd;
        x[base + j + size / 2] = even - odd;
        w *= root;
      }
    }
  }
}
static std::vector<double> spectrum(const Samples& signal, size_t start, size_t length) {
  std::vector<std::complex<double>> bins(length);
  for (size_t i = 0; i < length; ++i)
    bins[i] = double(signal[start + i]) * (.5 - .5 * cos(2 * Pi * i / length));
  fft(bins);
  std::vector<double> spec(length / 2);
  for (size_t i = 0; i < spec.size(); ++i) spec[i] = std::norm(bins[i]);
  return spec;
}
static size_t strongest(const std::vector<double>& s, size_t first, size_t last) {
  size_t best = first;
  for (size_t i = first + 1; i < last; ++i) if (s[i] > s[best]) best = i;
  return best;
}
static double difference(const Samples& a, const Samples& b) {
  double sum = 0;
  for (size_t i = 0; i < a.size(); ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
  return sum;
}
static Samples render(const PercPatch& p, int sr, int count, int block, Samples* right = nullptr, float transpose = 0) {
  Samples l(count);
  if (right) right->resize(count);
  PercVoice v;
  v.start(p, (float)sr, 1, 60, 0, 0, 101, 0, 122);
  const float macros[4] = {.4f, .2f, .1f, 0};
  for (int k = 0; k < count; k += block)
    for (int i = k; i < Min(count, k + block); ++i) {
      float r;
      v.render(p, transpose, 122, macros, l[i], r);
      assert(std::isfinite(l[i]) && std::isfinite(r) && fabsf(l[i]) < 32 && fabsf(r) < 32);
      if (right) (*right)[i] = r;
    }
  return l;
}
static PercPatch steady() {
  PercPatch p;
  p.mode = PS_SYNTH;
  p.set(PS_PITCH, 0);
  p.set(PS_ROLL, 0);
  p.set(PS_DAMP, 0);
  p.set(PS_SUB, 0);
  p.set(PS_AMP_A, 0);
  p.set(PS_AMP_H, .5f);
  p.set(PS_AMP_D, .1f);
  return p;
}
static void checkSpectrum() {
  float r[8], w[8], d[8];
  PercSpectrum(PS_MEMBRANE, .5f, 0, .5f, .6f, r, w, d);
  assert(fabsf(r[1] - 1.59f) < 1e-6f && fabsf(r[7] - 3.50f) < 1e-6f);
  assert(w[3] > .49f && w[4] > .49f && w[1] < .001f);
  assert(d[0] > d[1] && d[1] > d[2] && d[2] > d[3] && d[3] == d[4]);
  PercSpectrum(PS_CLUSTER, 0, 1, 1, 0, r, w, d);
  assert(fabsf(r[1] - exp2f(3.f / 12)) < 1e-6f); // Reserved Cluster uses Harmonic
  for (int i = 0; i < 8; ++i) assert(w[i] == .125f && d[i] == 0);
  PercSpectrum(PS_OVERTONES, 0, .5f, .5f, 1, r, w, d);
  const float semitones[8] = {0, 3, -3, 6, -6, 9, -9, 12};
  for (int i = 0; i < 8; ++i) assert(fabsf(r[i] - exp2f(.5f * semitones[i] / 12)) < 5e-5f);
  PercSpectrum(PS_MEMBRANE, .5f, 1, 1, 1, r, w, d);
  assert(fabsf(r[7] - 6.f) < 1e-5f);
  for (int i = 0; i < 8; ++i) assert(fabsf(w[i] - .125f) < 1e-6f);
  PercSpectrum(PS_OVERTONES, 0, 1, 1, 0, r, w, d);
  for (int i = 0; i < 8; ++i) assert(fabsf(r[i] - exp2f(semitones[i] / 12)) < 5e-5f);
  PercSpectrum(PS_OVERTONES, 0, .5f, 0, 1, r, w, d);
  for (float ratio : r) assert(ratio == 1);
  assert(PercEnvelope(.005f, .01f, .01f, .01f, 0) == .5f);
  assert(PercEnvelope(.015f, .01f, .01f, .01f, 1) == 1);
  assert(PercEnvelope(.025f, .01f, .01f, .01f, 1) < PercEnvelope(.025f, .01f, .01f, .01f, 0));
  assert(PercEnvelope(.031f, .01f, .01f, .01f, 0) == 0);
}

static void checkRate(int sr) {
  const int count = 16384, win = 8192;
  auto p = steady();
  const auto triangle = render(p, sr, count, 17);
  const auto spec = spectrum(triangle, 2000, win);
  const double fundamental = 440 * exp2((60.0 - 69) / 12);
  const double measured = strongest(spec, 5, 100) * (double)sr / win;
  assert(fabs(measured - fundamental) < (double)sr / win);
  assert(triangle == render(p, sr, count, 512));
  p.set(PS_SHAPE, .5f);
  const auto square = render(p, sr, count, 32);
  assert(difference(triangle, square) > 5);
  p.set(PS_WIDTH, .19f);
  const auto pulse = render(p, sr, count, 32);
  assert(difference(square, pulse) > 5);
  p.set(PS_SYNC, .65f);
  const auto sync = render(p, sr, count, 32);
  assert(difference(sync, pulse) > 5);
  p.set(PS_FM, 11);
  p.set(PS_LFO1_RATE, 997);
  assert(difference(sync, render(p, sr, count, 32)) > 5);

  // Base-rate versus selective oversampling. Measure the strongest folded
  // second harmonic of a high saw whose fundamental is on an FFT bin.
  p = steady();
  p.set(PS_SHAPE, 0);
  const int bin = 2401;
  const float transpose = float(12 * log2((double)bin * sr / (win * fundamental)));
  p.set(PS_QUALITY, 1);
  const auto saw1 = spectrum(render(p, sr, count, 19, nullptr, transpose), 2000, win);
  p.set(PS_QUALITY, 3);
  const auto saw4 = spectrum(render(p, sr, count, 129, nullptr, transpose), 2000, win);
  const int alias = win - 2 * bin;
  fprintf(stderr, "%d alias relative powers %.6g %.6g\n", sr, saw1[alias] / saw1[bin], saw4[alias] / saw4[bin]);
  assert(saw4[alias] / saw4[bin] < .1 * (saw1[alias] / saw1[bin]));

  for (int model = 0; model < 2; ++model) {
    p = steady();
    p.set(PS_CLOUD, 0); p.set(PS_NOISE, 1);
    p.set(PS_STEREO, 0);
    Samples right;
    const auto mono = render(p, sr, count, 32, &right);
    assert(mono == right);
    p.set(PS_STEREO, 1);
    const auto stereo = render(p, sr, count, 32, &right);
    assert(difference(stereo, right) > 20);
    p.set(PS_MODEL, model);
    p.set(PS_CUTOFF, 600);
    p.set(PS_FILTER, PS_LP24);
    const auto low = spectrum(render(p, sr, count, 13), 2000, win);
    p.set(PS_FILTER, PS_HP24);
    const auto high = spectrum(render(p, sr, count, 13), 2000, win);
    const int bin200 = (int)lround(200.0 * win / sr), bin5000 = (int)lround(5000.0 * win / sr);
    assert(low[bin200] > 4 * high[bin200] && high[bin5000] > 4 * low[bin5000]);
    p.set(PS_RESO, 1);
    p.set(PS_FILTER_DRIVE, 1);
    p.set(PS_PRE_MODE, PS_DIODE); p.set(PS_PRE, 1);
    p.set(PS_POST_MODE, PS_HALF); p.set(PS_POST, 1);
    p.set(PS_LFO2_RATE, 64);
    p.setRoute(PS_SRC_LFO2, PS_CUTOFF, 1);
    p.setRoute(PS_SRC_MACRO1, PS_NOISE_TONE, -.3f);
    const auto extreme = render(p, sr, sr * 3 / 5, 13);
    double dc = 0;
    for (int i = sr / 10; i < sr / 2; ++i) dc += extreme[i];
    fprintf(stderr, "%d model %d stressed DC %.6f\n", sr, model, dc / (sr * .4));
    assert(fabs(dc / (sr * .4)) < .04);
  }

  p = steady();
  p.set(PS_CLOUD, 0); p.set(PS_MODEL, 1); p.set(PS_FILTER, PS_LP12);
  p.set(PS_CUTOFF, 660); p.set(PS_RESO, 1);
  const auto self = spectrum(render(p, sr, sr / 2, 128), sr / 4, win);
  const double ring = strongest(self, 15, 160) * double(sr) / win;
  assert(fabs(ring - 660) < 30);
  assert(self[strongest(self, 15, 160)] > 10);

  p = steady();
  p.set(PS_AMP_H, 0);
  p.set(PS_AMP_D, .005f);
  p.set(PS_INTERVAL, .013f);
  p.set(PS_REPEATS, 3);
  const auto repeat = render(p, sr, sr / 10, 64);
  for (int i = 0; i < 4; ++i) {
    const int start = (int)lround((i * .013 + .001) * sr);
    double energy = 0;
    for (int j = 0; j < sr / 500; ++j) energy += repeat[start + j] * repeat[start + j];
    assert(energy > .01);
    assert(repeat[start + (int)(.007 * sr)] == 0);
  }
  assert(fabsf(PercDrive(PS_DIODE, .4f) + PercDrive(PS_DIODE, -.4f)) < .00001f);
  assert(PercDrive(PS_HALF, -.5f) == 0 && PercDrive(PS_HALF, .5f) == .5f);
  assert(PercDrive(PS_CLIP, 7) == 1 && PercDrive(PS_CLIP, -7) == -1);
  for (int i = 0; i < kPercPresetCount; ++i) {
    PercPreset(p, i);
    assert(p.get(PS_FAST_D) >= .0002f && p.get(PS_FAST_D) <= 10.f);
    assert(p.get(PS_SLOW_D) >= .002f && p.get(PS_SLOW_D) <= 10.f);
    if (i == 0) {
      auto checkHalf = [&](int first, float duration, float oldCurve) {
        float lo = 0, hi = 1;
        for (int j = 0; j < 20; ++j) {
          float x = (lo + hi) * .5f;
          if (x + (powf(x, 6) - x) * oldCurve < .5f) lo = x; else hi = x;
        }
        float c = p.get(first + 3);
        float half = p.get(first + 2) * (1 - powf(.5f, 1 / (1 + 9 * c * c * c)));
        assert(fabsf(half - duration * (1 - (lo + hi) * .5f)) < .00001f);
      };
      checkHalf(PS_FAST_A, .48f * .16f, .85f);
      checkHalf(PS_SLOW_A, .48f * .70f, .6f);
    }
    assert(p.get(PS_TREMOR_FADERS) == 1 && p.get(PS_FILTER_DRIVE) > .6f);
    const auto audio = render(p, sr, sr / 5, 227);
    double energy = 0;
    for (float v : audio) energy += v * v;
    assert(energy > .01);
  }
  printf("Percussion DSP at %d Hz passed\n", sr);
}
static void checkAftershockMacros() {
  PercPatch patch;
  patch.set(PS_TREMOR_FADERS, 1);
  for (int i = 0; i < 4; ++i) patch.set(PS_AS_MACRO1 + i, .8f);
  patch.setRoute(kPercAsMacro1, PS_PITCH, .5f);
  patch.setRoute(kPercAsMacro1 + 1, PS_FINE, .5f);
  patch.setRoute(kPercAsMacro1 + 2, PS_CUTOFF, .5f);
  patch.setRoute(kPercAsMacro1 + 3, PS_RESO, .5f);
  PercVoice voice;
  voice.env[1] = .25f; voice.env[2] = .5f;
  float macros[4] = {}, lfo[2] = {}, amounts[PS_COUNT] = {};
  voice.modulation(patch, macros, nullptr, lfo, amounts);
  assert(fabsf(amounts[PS_PITCH] - .4f) < .001f);
  assert(fabsf(amounts[PS_FINE] - .4f) < .001f);
  assert(fabsf(amounts[PS_CUTOFF] - .1f) < .001f);
  assert(fabsf(amounts[PS_RESO] - .2f) < .001f);
}

int main() {
  checkAftershockMacros();
  {
    PercGlobalLfo global;
    global.set(0, 0, 2);
    global.advance(12000, 48000, 120);
    assert(fabsf(global.output(0)) < .0001f);
    global.set(0, 2, .25f);
    assert(fabsf(global.output(0) + 1) < .0001f);
    PercPatch p;
    p.setRoute(kPercGlfo1, PS_CUTOFF, .5f);
    PercTransModInputs shared;
    shared.glfo[0] = global.output(0);
    PercVoice v;
    float macros[4] = {}, lfo[2] = {}, amounts[PS_COUNT] = {};
    v.modulation(p, macros, &shared, lfo, amounts);
    assert(fabsf(amounts[PS_CUTOFF] + .5f) < .0001f);
    PercPatch restored;
    const Str saved = PercSaveSynthPreset(p);
    assert(PercLoadSynthPreset(saved.c(), restored));
    assert(fabsf(restored.depth(kPercGlfo1, PS_CUTOFF) - .5f) < .0001f);
  }
  {
    // Fractional shape values must change the waveform continuously.
    const float a = PercLfoShape(.19f, 0), b = PercLfoShape(.19f, 1);
    assert(fabsf(PercLfoShape(.19f, .5f) - (a + b) * .5f) < 1e-5f);
    for (int i = 0; i < 5; ++i)
      for (int j = 0; j < 100; ++j) assert(isfinite(PercLfoShape(j / 100.f, i)));
    PercPatch p = steady();
    p.set(PS_CLOUD, 0); p.set(PS_NOISE, 1); p.set(PS_NOISE_BW, .25f);
    const auto plain = render(p, 48000, 4800, 64);
    p.set(PS_NOISE_PEAK, .8f);
    assert(difference(plain, render(p, 48000, 4800, 64)) > .01);
  }
  {
    const char* cats[] = {"Kicks", "Snares", "Hats", "Toms", "Cymbals", "Shakers", "Claps and percussion", "Bass and textures"};
    const int expected[] = {41, 38, 38, 37, 39, 36, 35, 32};
    for (int c = 0; c < 8; ++c) {
      int count = 0;
      for (int i = 0; i < kPercPresetCount; ++i) if (!strcmp(PercPresetCategory(i), cats[c])) ++count;
      assert(count == expected[c]);
    }
    for (int i = 0; i < kPercPresetCount; ++i)
      for (int j = 0; j < i; ++j) assert(strcmp(kPercPresets[i], kPercPresets[j]));
  }
  checkSpectrum();
  {
    // Imported Tremor voices use the reference tuning. Native voices retain
    // their original concert-pitch mapping.
    PercPatch p = steady();
    p.set(PS_CLOUD, 1);
    p.set(PS_SHAPE, 1);
    const auto native = spectrum(render(p, 48000, 16384, 64), 1000, 8192);
    p.set(PS_TREMOR_FADERS, 1);
    const auto imported = spectrum(render(p, 48000, 16384, 64), 1000, 8192);
    const double ratio = double(strongest(imported, 10, 160)) / strongest(native, 10, 160);
    assert(fabs(ratio - 1) < .04);
  }
  {
    PercPatch patch;
    patch.setRoute(kPercTransMod + MS_MACRO1, PS_CUTOFF, .5f);
    patch.setRoute(PS_SRC_LFO1, PS_PITCH, -.25f);
    PercVoice voice;
    float macros[4] = {}, lfo[2] = {.4f, 0}, amounts[PS_COUNT] = {};
    PercTransModInputs shared;
    shared.source[MS_MACRO1] = .8f;
    voice.modulation(patch, macros, &shared, lfo, amounts);
    assert(fabsf(amounts[PS_CUTOFF] - .4f) < 5e-5f);
    assert(fabsf(amounts[PS_PITCH] + .1f) < 5e-5f);
    PercPatch restored;
    Str preset = PercSaveSynthPreset(patch);
    assert(PercLoadSynthPreset(preset.c(), restored));
    assert(fabsf(restored.depth(kPercTransMod + MS_MACRO1, PS_CUTOFF) - .5f) < 5e-5f);
  }
  for (int rate : {44100, 48000, 88200, 96000}) checkRate(rate);
  PercPatch p;
  PercPreset(p, 19);
  p.set(PS_QUALITY, 2);
  float macros[4] = {};
  PercVoice v[16];
  for (unsigned i = 0; i < 16; ++i) v[i].start(p, 48000, 1, 60, 0, 0, 19 + i, 0, 120);
  auto start = std::chrono::steady_clock::now();
  double energy = 0;
  for (int frame = 0; frame < 9600; ++frame)
    for (auto& voice : v) {
      float l, r;
      voice.render(p, 0, 120, macros, l, r);
      energy += l * l + r * r;
    }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  assert(energy > 1);
  printf("16 simultaneous modulated voices, 200 ms at 48 kHz, rendered in %.1f ms\n", ms);
}
