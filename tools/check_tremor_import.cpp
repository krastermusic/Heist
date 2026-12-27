#include "../src/percussion.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstdio>

int main(int argc, char** argv) {
  assert(argc == 2);
  // Exercise every serialized destination independently, including its
  // modulation route. This catches accidental key swaps and missing mappings.
  struct Mapping { const char* key; int parameter; };
  const Mapping mappings[] = {
    {"Pitch",PS_PITCH},{"Fine",PS_FINE},{"PWM",PS_WIDTH},{"Sync",PS_SYNC},
    {"Asymmetry",PS_SHAPE},{"Tilt",PS_DAMP},{"LFOFM",PS_FM},
    {"HarmonicMode",PS_SPECTRUM},{"Peak",PS_PEAK_PART},{"RollOff",PS_ROLL},
    {"Stretch",PS_SPACE},{"OscLevel",PS_CLOUD},{"NoiseLevel",PS_NOISE},
    {"SubOscLevel",PS_SUB},{"SubOscOctave",PS_SUB_OCT},{"NoiseColour",PS_NOISE_TONE},
    {"NoiseWidth",PS_STEREO},{"NoisePeak",PS_NOISE_PEAK},{"PFDriveMode",PS_PRE_MODE},
    {"PFDrive",PS_PRE},{"FilterCutoff",PS_CUTOFF},{"FilterRes",PS_RESO},
    {"FilterBypass",PS_FILTER},{"FilterType",PS_MODEL},{"FilterMode",PS_TREMOR_FILTER_MODE},{"FilterDrive",PS_FILTER_DRIVE},{"OutputDriveMode",PS_POST_MODE},
    {"OutputDrive",PS_POST},{"OutputLevel",PS_LEVEL},{"OutputPan",PS_PAN},
    {"AmpEnvAttack",PS_AMP_A},{"AmpEnvHold",PS_AMP_H},{"AmpEnvDecay",PS_AMP_D},
    {"AmpEnvCurve",PS_AMP_C},{"FastEnvAttack",PS_FAST_A},{"FastEnvHold",PS_FAST_H},
    {"FastEnvDecay",PS_FAST_D},{"FastEnvCurve",PS_FAST_C},{"SlowEnvAttack",PS_SLOW_A},
    {"SlowEnvHold",PS_SLOW_H},{"SlowEnvDecay",PS_SLOW_D},{"SlowEnvCurve",PS_SLOW_C},
    {"LFO1Rate",PS_LFO1_RATE},{"LFO1Shape",PS_LFO1_WAVE},{"LFO1Phase",PS_LFO1_PHASE},
    {"LFO1Sync",PS_LFO1_SYNC},{"LFO2Rate",PS_LFO2_RATE},{"LFO2Shape",PS_LFO2_WAVE},
    {"LFO2Phase",PS_LFO2_PHASE},{"LFO2Sync",PS_LFO2_SYNC},{"SandHRate",PS_SH_RATE},
    {"SandHSlew",PS_SH_SLEW},{"SandHSync",PS_SH_SYNC},{"PFBypass",PS_PRE_BYPASS},
    {"OutputBypass",PS_POST_BYPASS}
  };
  for (const auto& m : mappings) {
    char xml[256];
    snprintf(xml, sizeof xml, "<root><Engine SynVer=\"2.1\" %s_Actual=\"0.37\" %s_FastEnv=\"0.2\"/></root>", m.key, m.key);
    PercPatch patch;
    assert(PercImportTremorDrum(xml, patch));
    assert(isfinite(patch.get(m.parameter)));
    if (patch.depth(PS_SRC_FAST, m.parameter) == 0) {
      fprintf(stderr, "%s: missing fast envelope route\n", m.key);
      return 1;
    }
    float expected = PercTremorFromUnit(m.parameter, .37f);
    if (kPercParams[m.parameter].option) expected = roundf(expected);
    if (m.parameter == PS_CLOUD || m.parameter == PS_NOISE || m.parameter == PS_SUB || m.parameter == PS_LEVEL)
      expected = 2 * .37f * .37f * .37f;
    else if (m.parameter == PS_SPECTRUM) expected = PS_MEMBRANE;
    else if (m.parameter == PS_PRE_MODE || m.parameter == PS_POST_MODE) expected = 3;
    else if (m.parameter == PS_PRE_BYPASS || m.parameter == PS_POST_BYPASS) expected = 1;
    else if (m.parameter == PS_LFO1_WAVE || m.parameter == PS_LFO2_WAVE) expected = 4 * .37f;
    if (fabsf(patch.get(m.parameter) - expected) >= .0002f) {
      fprintf(stderr, "%s: got %.8g, expected %.8g\n", m.key, patch.get(m.parameter), expected);
      return 1;
    }
  }
  int count = 0, routes = 0;
  for (const auto& file : std::filesystem::recursive_directory_iterator(argv[1])) {
    if (!file.is_regular_file() || file.path().extension() != ".tremordrum") continue;
    std::ifstream in(file.path());
    const std::string xml((std::istreambuf_iterator<char>(in)), {});
    PercPatch patch;
    patch.set(PS_SAMPLE_LEVEL, .37f);
    int n = 0;
    if (!PercImportTremorDrum(xml.c_str(), patch, &n)) {
      fprintf(stderr, "Import failed: %s\n", file.path().filename().string().c_str());
      return 1;
    }
    assert(patch.get(PS_SAMPLE_LEVEL) == .37f);
    for (int i = 0; i < PS_COUNT; ++i) assert(isfinite(patch.get(i)));
    const Str saved = PercSaveSynthPreset(patch);
    PercPatch restored;
    assert(PercLoadSynthPreset(saved.c(), restored));
    for (int i = 0; i < PS_COUNT; ++i)
      if (PercSynthParam(i)) assert(fabsf(restored.get(i) - patch.get(i)) < .0001f);
    routes += n;
    ++count;
  }
  PercPatch mapped;
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" OutputLevel_Actual=\"0.3\" OutputLevel_Velocity=\"0.55\"/></root>", mapped));
  assert(mapped.get(PS_AMP_V) == 0 && mapped.get(PS_FAST_V) == 0 && mapped.get(PS_SLOW_V) == 0);
  assert(fabsf(mapped.depth(PS_SRC_VEL, PS_LEVEL) - .55f) < .0001f);
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" Pitch_Actual=\"0.5\" Asymmetry_Actual=\"0.25\" Tilt_Actual=\"0.8\" Tilt_FastEnv=\"0.3\"/></root>", mapped));
  assert(fabsf(mapped.get(PS_SHAPE) - .25f) < .0001f);
  assert(fabsf(mapped.get(PS_DAMP) - .8f) < .0001f);
  assert(fabsf(mapped.depth(PS_SRC_FAST, PS_DAMP) - .3f) < .0001f);
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" LFO1Shape_Actual=\"0.5\" NoisePeak_Actual=\"0.7\" FilterType_Actual=\"1\" FilterMode_Actual=\"0.4\" FilterBypass_Actual=\"1\"/></root>", mapped));
  assert(mapped.get(PS_LFO1_WAVE) == 2);
  assert(fabsf(mapped.get(PS_NOISE_PEAK) - .7f) < .0001f);
  assert(mapped.get(PS_MODEL) == 1 && mapped.get(PS_FILTER) != PS_BYPASS && fabsf(mapped.get(PS_TREMOR_FILTER_MODE) - .4f) < .0001f);
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" OscLevel_Actual=\"0.7937005\" "
    "NoiseWidth_Actual=\"0\" HarmonicMode_Actual=\"1\" PFBypass_Actual=\"0\" "
    "OutputBypass_Actual=\"1\" SandHSync_Actual=\"true\" C0Vaue=\"0.2\" "
    "Pitch_VLFO1=\"0.25\" Pitch_GLFO2=\"-0.2\" Pitch_Graph1=\"0.3\" Pitch_C1=\"0.4\"/></root>", mapped));
  assert(fabsf(mapped.get(PS_CLOUD) - 1) < .0001f);
  assert(mapped.get(PS_STEREO) == 0 && mapped.get(PS_SPECTRUM) == PS_OVERTONES);
  assert(mapped.get(PS_PRE_BYPASS) == 1 && mapped.get(PS_POST_BYPASS) == 0);
  assert(mapped.get(PS_SH_SYNC) == 1 && fabsf(mapped.get(PS_AS_MACRO1) - .2f) < .0001f);
  assert(mapped.depth(PS_SRC_LFO1, PS_PITCH) > .24f);
  assert(mapped.depth(kPercGlfo2, PS_PITCH) < -.19f);
  assert(mapped.depth(kPercGraph1, PS_PITCH) > .29f);
  assert(mapped.depth(kPercAsMacro1, PS_PITCH) > .39f);
  PercGraph graph;
  graph.length = 3; graph.stepBeats = .25f; graph.value[0] = 127; graph.value[2] = 64;
  mapped.setGraph(0, graph);
  assert(mapped.graphValue(0, 0) == 1 && mapped.graphValue(0, .25) == 0);
  assert(fabsf(mapped.graphValue(0, .5) - 64.f / 127) < .0001f);
  const Str graphPreset = PercSaveSynthPreset(mapped);
  PercPatch graphRestored;
  assert(PercLoadSynthPreset(graphPreset.c(), graphRestored) && graphRestored.equals(mapped));
  // Verify the imported noise stereo control reaches the audio path.
  for (int stereo = 0; stereo <= 1; ++stereo) {
    char xml[512];
    snprintf(xml, sizeof xml, "<root><Engine SynVer=\"2.1\" OscLevel_Actual=\"0\" "
      "SubOscLevel_Actual=\"0\" NoiseLevel_Actual=\"0.7937005\" NoiseWidth_Actual=\"%d\" "
      "FilterBypass_Actual=\"0\" AmpEnvDecay_Actual=\"0.8\"/></root>", stereo);
    PercPatch noise;
    assert(PercImportTremorDrum(xml, noise));
    PercVoice voice;
    voice.start(noise, 48000, 1, 60, 0, 0, 123, 0, 120);
    float macros[4] = {}, difference = 0;
    for (int i = 0; i < 2048; ++i) {
      float l, r;
      voice.render(noise, 0, 120, macros, l, r);
      assert(isfinite(l) && isfinite(r));
      difference += fabsf(l - r);
    }
    assert(stereo ? difference > 1 : difference < .0001f);
  }
  for (int first = PS_AMP_A; first <= PS_SLOW_A; first += 5) {
    for (int step = 0; step <= 20; ++step) {
      const float u = step / 20.f;
      for (int j = 0; j < 3; ++j) {
        const int param = first + j;
        const float seconds = PercFromUnit(param, u);
        assert(fabsf(PercToUnit(param, seconds) - u) < .0001f);
      }
    }
    const float scale = first == PS_AMP_A ? 1.f : first == PS_FAST_A ? .05f : .5f;
    assert(fabsf(PercFromUnit(first, .5f) - 1.7710598f * scale) < .0001f);
    assert(fabsf(PercFromUnit(first + 1, .5f) - .8838835f * scale) < .000001f);
    assert(fabsf(PercFromUnit(first + 2, .5f) - 1.7710598f * scale) < .0001f);
  }
  const char* envelope = "<root><Engine SynVer=\"2.1\" AmpEnvAttack_Actual=\"0.1\" "
    "AmpEnvHold_Actual=\"0.2\" AmpEnvDecay_Actual=\"0.4\" FastEnvDecay_Actual=\"0.5\" "
    "SlowEnvDecay_Actual=\"0.5\" AmpEnvDecay_FastEnv=\"0.1\"/></root>";
  assert(PercImportTremorDrum(envelope, mapped));
  assert(fabsf(mapped.get(PS_AMP_A) - .03561013f) < .00001f);
  assert(fabsf(mapped.get(PS_AMP_H) - .0894427f) < .00001f);
  assert(fabsf(mapped.get(PS_AMP_D) - 1.0155241f) < .0001f);
  assert(fabsf(mapped.get(PS_FAST_D) - .08855299f) < .0001f);
  assert(fabsf(mapped.get(PS_SLOW_D) - .8855299f) < .0001f);
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" FastEnvAttack_Actual=\"1\" "
    "FastEnvHold_Actual=\"1\" FastEnvDecay_Actual=\"1\" SlowEnvAttack_Actual=\"1\" "
    "SlowEnvHold_Actual=\"1\" SlowEnvDecay_Actual=\"1\"/></root>", mapped));
  for (int first = PS_FAST_A; first <= PS_SLOW_A; first += 5) {
    assert(fabsf(mapped.get(first) - (first == PS_FAST_A ? .5f : 5.f)) < .0001f);
    assert(fabsf(mapped.get(first + 1) - (first == PS_FAST_A ? .25f : 2.5f)) < .00001f);
    assert(fabsf(mapped.get(first + 2) - (first == PS_FAST_A ? .5f : 5.f)) < .0001f);
  }
  assert(PercImportTremorDrum(envelope, mapped));
  assert(mapped.depth(PS_SRC_FAST, PS_AMP_D) > 0);
  assert(PercImportTremorDrum(envelope, mapped, nullptr, 2));
  assert(fabsf(mapped.get(PS_AMP_D) - 2.0310482f) < .0001f);
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" Pitch_Actual=\"0.5\"/></root>", mapped));
  assert(mapped.get(PS_SHAPE) == .5f && mapped.get(PS_DAMP) == 0 && mapped.get(PS_ROLL) == 1);
  assert(mapped.get(PS_PITCH) == 3.5f);
  assert(fabsf(mapped.get(PS_AMP_C) - .1f) < .0001f);
  assert(PercImportTremorDrum("<root><Engine SynVer=\"2.1\" AmpEnvCurve_Actual=\"0.37\"/></root>", mapped));
  assert(fabsf(mapped.get(PS_AMP_C) - .37f) < .0001f && mapped.get(PS_PITCH) == 3.5f);
  for (int i = 0; i < 8; ++i) {
    assert(mapped.get(PS_PART_PITCH + i) == 0);
    assert(mapped.get(PS_PART_GAIN + i) == 1);
    assert(mapped.get(PS_PART_DAMP + i) == 0);
    assert(mapped.get(PS_PART_PHASE + i) == 0);
  }
  assert(mapped.get(PS_SPACE) == 1 && mapped.get(PS_NOISE_PEAK) == .2f);
  assert(mapped.get(PS_LFO1_RATE) == 16 && mapped.get(PS_SH_SLEW) == .25f);
  assert(PercImportedClockRate(16, true, 120) == .5f);
  // A bipolar velocity input at 50% is neutral.
  assert(PercImportTremorDrum(R"(<root><Engine SynVer="2.1" Polar_Velocity="false"
      OutputLevel_Actual="0.5" OutputLevel_Velocity="0.4" RetriggersLFO0="false"/></root>)", mapped));
  assert(mapped.get(PS_LFO1_FREE) == 1 && mapped.get(PS_LEVEL) == .25f);
  assert(fabsf(mapped.toUnit(PS_LEVEL, .25f) - .5f) < 1e-6f);
  PercPatch restored;
  assert(PercLoadSynthPreset(PercSaveSynthPreset(mapped).c(), restored) && restored.equals(mapped));
  for (int rate : {44100, 48000, 96000}) {
    PercVoice v;
    v.start(restored, (float)rate, .5f, 60, 0, 0, 123, 0, 120);
    float macros[4] = {}, l, r;
    for (int n : {1, 7, 17, 32, 63, 512}) {
      for (int i = 0; i < n; ++i) {
        v.render(restored, 0, 120, macros, l, r, nullptr, n - i);
        assert(isfinite(l) && isfinite(r) && !v.ended);
        assert(fabsf(v.target[PS_LEVEL] - .25f) < .0001f);
      }
      assert(v.control == 0);
    }
  }
  PercVoice::Filter filter;
  assert(fabsf(filter.tremorNoise(1, .5f, 1) - .5625f) < 1e-6f);
  PercPatch unchanged, copy(unchanged);
  assert(!PercImportTremorDrum("<root><Engine/></root>", unchanged));
  assert(unchanged.equals(copy));
  fprintf(stderr, "Imported and round-tripped %d drums, %d modulation routes\n", count, routes);
  return count ? 0 : 1;
}
