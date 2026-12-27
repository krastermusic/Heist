#pragma once
#include "mod.h"

enum { PS_SAMPLE, PS_SYNTH, PS_HYBRID, PS_SILENT };
inline bool PercSamplesEnabled(int mode) { return mode == PS_SAMPLE || mode == PS_HYBRID; }
inline bool PercSynthEnabled(int mode) { return mode == PS_SYNTH || mode == PS_HYBRID; }
// Set to 0 for development builds without Sound Mix or source balance.
#ifndef HEIST_ENABLE_SOUND_MIX
#define HEIST_ENABLE_SOUND_MIX 1
#endif
inline constexpr bool kSoundMixEnabled = HEIST_ENABLE_SOUND_MIX != 0;
inline float PercBlendGain(int, float balance, bool synth) {
  if (!kSoundMixEnabled) return 1.f;
  balance = balance < -1.f ? -1.f : balance > 1.f ? 1.f : balance;
  // Centre leaves both source volumes unchanged.
  return synth ? (balance < 0.f ? 1.f + balance : 1.f)
               : (balance > 0.f ? 1.f - balance : 1.f);
}
enum { PS_MEMBRANE, PS_CLUSTER, PS_OVERTONES };
enum { PS_BYPASS, PS_LP12, PS_LP24, PS_HP12, PS_HP24, PS_BP, PS_NOTCH, PS_PEAK, PS_LP_BP, PS_HP_BP };
enum { PS_DRIVE_OFF, PS_DIODE, PS_OTA, PS_OPAMP, PS_HALF, PS_FOLD, PS_CLIP, PS_BIAS };
enum {
  PS_PITCH, PS_FINE, PS_SHAPE, PS_WIDTH, PS_SYNC, PS_FM, PS_PHASE,
  PS_SPECTRUM, PS_PEAK_PART, PS_ROLL, PS_SPACE, PS_DAMP,
  PS_CLOUD, PS_NOISE, PS_SUB, PS_SUB_OCT, PS_NOISE_TONE, PS_NOISE_BW, PS_STEREO,
  PS_PRE_MODE, PS_PRE, PS_MODEL, PS_FILTER, PS_CUTOFF, PS_RESO, PS_FILTER_DRIVE, PS_POST_MODE, PS_POST,
  PS_AMP_A, PS_AMP_H, PS_AMP_D, PS_AMP_C, PS_AMP_V,
  PS_FAST_A, PS_FAST_H, PS_FAST_D, PS_FAST_C, PS_FAST_V,
  PS_SLOW_A, PS_SLOW_H, PS_SLOW_D, PS_SLOW_C, PS_SLOW_V,
  PS_LFO1_RATE, PS_LFO1_WAVE, PS_LFO1_PHASE, PS_LFO1_SYNC, PS_LFO1_FREE, PS_LFO1_UNI,
  PS_LFO2_RATE, PS_LFO2_WAVE, PS_LFO2_PHASE, PS_LFO2_SYNC, PS_LFO2_FREE, PS_LFO2_UNI,
  PS_SH_RATE, PS_SH_SLEW, PS_SH_SYNC, PS_REPEATS, PS_INTERVAL,
  PS_LEVEL, PS_PAN, PS_SAMPLE_LEVEL, PS_QUALITY,
  PS_PART_PITCH, PS_PART_GAIN = PS_PART_PITCH + 8, PS_PART_DAMP = PS_PART_GAIN + 8,
  PS_PART_PHASE = PS_PART_DAMP + 8, PS_SAMPLE_PAN = PS_PART_PHASE + 8, PS_BALANCE, PS_PAD_ENV, PS_PAD_ATTACK, PS_PAD_HOLD, PS_PAD_DECAY, PS_PAD_CURVE, PS_PAD_SUSTAIN, PS_PAD_RELEASE, PS_PAD_AC, PS_PAD_DC, PS_PAD_RC, PS_PAD_ADHSR, PS_NOISE_PEAK,
  // Appended for compatibility with existing saved parameter indices.
  PS_PRE_BYPASS, PS_POST_BYPASS, PS_AS_MACRO1, PS_AS_MACRO2, PS_AS_MACRO3, PS_AS_MACRO4,
  PS_TREMOR_FADERS, PS_TREMOR_FILTER_MODE, PS_AS_POLARITY, PS_AS_INVERT, PS_COUNT
};
enum {
  PS_SRC_AMP, PS_SRC_FAST, PS_SRC_SLOW, PS_SRC_LFO1, PS_SRC_LFO2, PS_SRC_SH,
  PS_SRC_VEL, PS_SRC_NOTE, PS_SRC_RANDOM, PS_SRC_RAMP, PS_SRC_STEP,
  PS_SRC_MACRO1, PS_SRC_MACRO2, PS_SRC_MACRO3, PS_SRC_MACRO4,
  PS_SRC_AMPVEL, PS_SRC_FASTVEL, PS_SRC_SLOWVEL, PS_SOURCES
};

// The local source IDs are stored in older patches. Append the strip sources.
constexpr int kPercTransMod = PS_SOURCES;
// Keep the existing AS/Htransmod source IDs unchanged in saved patches.
constexpr int kPercGlfo1 = kPercTransMod + MS_COUNT;
constexpr int kPercGlfo2 = kPercGlfo1 + 1;
constexpr int kPercAsMacro1 = kPercGlfo2 + 1;
constexpr int kPercAsMacro4 = kPercAsMacro1 + 3;
constexpr int kPercGraph1 = kPercAsMacro4 + 1;
constexpr int kPercGraph4 = kPercGraph1 + 3;
inline bool PercGlfoSource(int s) { return s == kPercGlfo1 || s == kPercGlfo2; }
inline bool PercValidSource(int s) {
  return (s >= 0 && s < kPercTransMod + MS_COUNT && s != kPercTransMod) ||
         PercGlfoSource(s) || (s >= kPercAsMacro1 && s <= kPercGraph4);
}
// Exact integer in the patch's float store. External TransMod retains its
// own polarity. The two velocity products are distinct local sources.
inline unsigned PercPolarityBit(int src) {
  if (src >= 0 && src <= PS_SRC_RAMP) return 1u << src;
  if (src == PS_SRC_AMPVEL || src == PS_SRC_FASTVEL) return 1u << (10 + src - PS_SRC_AMPVEL);
  if (src >= kPercGlfo1 && src <= kPercGraph4) return 1u << (12 + src - kPercGlfo1);
  return 0;
}
struct PercGlobalLfo {
  int imported = 0;
  // Engine-wide controls. Phase accumulators live on the audio thread.
  float settings[2][4] = {{1, 0, 0, 0}, {1, 0, 0, 0}}; // rate, shape, phase, sync
  double phase[2] = {};
  float get(int lfo, int param) const;
  void set(int lfo, int param, float value);
  float output(int lfo) const;
  void advance(int frames, double sampleRate, float bpm);
};
struct PercTransModInputs {
  float source[MS_COUNT] = {};
  bool bipolar[MS_SLOT1] = {};
  float glfo[2] = {};
  double beat = 0;
};

// A snapshot of the active Tremor graph pattern. Values are MIDI velocity
// units, with zero representing an inactive step.
struct PercGraph {
  int length = 0;
  float stepBeats = .25f;
  u8 value[128] = {};
};
inline bool PercSynthParam(int parameter) {
  return (parameter >= 0 && parameter < PS_SAMPLE_PAN && parameter != PS_SAMPLE_LEVEL) ||
         parameter == PS_NOISE_PEAK || (parameter >= PS_PRE_BYPASS && parameter <= PS_AS_INVERT);
}

// Legacy parameter slots remain reserved so host IDs do not shift.
inline bool PercModDestination(int parameter) {
  return PercSynthParam(parameter) &&
         !(parameter >= PS_PART_PITCH && parameter < PS_SAMPLE_PAN) &&
         parameter != PS_QUALITY && parameter != PS_PHASE && parameter != PS_AS_POLARITY &&
         parameter != PS_AS_INVERT && parameter != PS_TREMOR_FADERS;
}

struct PercParam { const char* name; float lo, hi, initial; const char* unit; bool log = false; bool option = false; };
extern const PercParam kPercParams[PS_COUNT];
extern const char* const kPercSources[PS_SOURCES];
const char* PercLocalSourceName(int source);
extern const char* const kPercPresets[];
extern const int kPercPresetCount;
const char* PercPresetCategory(int index);

struct PercPatch {
  int mode = PS_SAMPLE;
  static constexpr int kRoutes = 32;
  // A single atomic word publishes each route, including its signed depth.
  unsigned route[kRoutes] = {};
  PercGraph graphs[4];
  float value[PS_COUNT];
  PercPatch();
  PercPatch(const PercPatch& p) { *this = p; }
  PercPatch& operator=(const PercPatch& p);
  void setSourceEnabled(bool synth, bool enabled);
  float get(int i) const;
  void set(int i, float x);
  void setRoute(int src, int dst, float depth);
  float depth(int src, int dst) const;
  bool routeAt(int slot, int& src, int& dst, float& depth) const;
  void removeRoutes(int source = -1, int destination = -1);
  u32 transModSources(int destination = -1) const;
  bool modified() const;
  bool equals(const PercPatch& p) const;
  void setGraph(int index, const PercGraph& graph);
  PercGraph getGraph(int index) const;
  float graphValue(int index, double beat) const;
  float toUnit(int param, float v) const;
  float fromUnit(int param, float v) const;
};
Str PercGraphText(const PercGraph& graph);
bool PercParseGraph(const char* text, PercGraph& graph);
void PercPreset(PercPatch& patch, int index);
Str PercSaveSynthPreset(const PercPatch& patch);
bool PercLoadSynthPreset(const char* text, PercPatch& patch);
bool PercImportTremorDrum(const char* xml, PercPatch& patch, int* routesImported = nullptr, float ampDecayScale = 1.f);
void PercSpectrum(int mode, float peak, float roll, float space, float decay,
                  float* ratios, float* weights, float* damping);
float PercLfoShape(float phase, float wave);
float PercImportedLfoShape(float phase, float wave);
float PercEnvelope(float seconds, float attack, float hold, float decay, float curve);
float PercTremorEnvelope(float seconds, float attack, float hold, float decay, float curve);
float PercOscillatorShape(float phase, float shape, float pulseWidth, bool imported = false);
float PercDrive(int type, float x);
float PercImportedClockRate(float hz, bool sync, float bpm);
float PercClockRate(float value, bool sync, float bpm);
float PercToUnit(int index, float value);
float PercFromUnit(int index, float unit);
float PercTremorToUnit(int index, float value);
float PercTremorFromUnit(int index, float unit);

struct PercVoice {
  struct Filter {
    float a = 0, b = 0, c = 0, d = 0;
    float dc = 0, low2 = 0, band2 = 0, tap1 = 0, tap2 = 0;
    int tremorMode = -1;
    float run(float in, float g, float damping, int response, bool fat, float drive);
    float tremor(float in, const float* coeff, int mode, bool fat, float dcStep);
    float tremorNoise(float in, float g, float k);
  };
  struct Partial {
    float phase = 0, phaseOffset = 0, syncResidual = 0, damping = 1, master = 0;
    float pending[8] = {}, width = 0;
    bool pulse = false, falling = false;
  };
  struct Ramp {
    float current = 0, delta = 0;
    void aim(float end, int n) { delta = (end - current) / n; }
    float tick() { return current += delta; }
  };
  Ramp shapeMix[3], fmAmount, pulseWidth, syncFactor{.1f}, masterFactor{.1f};
  Ramp subIncrement, subGain, driveGain[2], filterGain, outputGain[2];
  float filterDC = 0, spanEnv[3] = {}, spanLfo[2] = {}, spanSh = 0;
  int shCounter = 0;
  struct ControlFrame { float env[3], lfo[2], sh; };
  ControlFrame controls[32] = {};
  int frameIndex = 0;
  void prepareControls(int n, int samples, float bpm);
  Partial partial[8];
  Filter noise[2], filter[2], lowpass[2][4];
  float target[PS_COUNT] = {}, value[PS_COUNT] = {}, delta[PS_COUNT] = {};
  signed char stepOffsets[PS_COUNT] = {};
  float ratio[8] = {}, weight[8] = {}, dampingStep[8] = {};
  float ratioDelta[8] = {}, weightDelta[8] = {}, dampDelta[8] = {};
  float outDC[2] = {}, lastDC[2] = {};
  double time = 0, nextRepeat = 0, lastRepeat = 0;
  float sr = 48000, subPhase = 0, lfoPhase[2] = {}, shPhase = 0, shValue = 0, shTarget = 0;
  float velocity = 1, note = 60, random = 0, step = 0, ramp = 0, shPrevious = 0;
  float noiseG = 0, filterG = 0, noiseGDelta = 0, filterGDelta = 0, decimationG = 0, dcPole = 0, env[3] = {};
  float driveState[2][2][4] = {};
  float tremorCoeff[6] = {}, tremorDelta[6] = {};
  float driveCoeff[3] = {};
  float noiseK = 0, noiseKDelta = 0;
  unsigned rng[4] = {1, 2, 3, 4};
  int os = 1, control = 0, repeats = 0, repeated = 0;
  float outputPolarity = 1.f;
  bool initialized = false, ended = false, importedMode = false;
  void start(const PercPatch& patch, float rate, float vel, float midiNote, float graph, float repeat,
             unsigned seed, double clock, float bpm, const PercTransModInputs* transMod = nullptr,
             const signed char* offsets = nullptr);
  void render(const PercPatch& patch, float semitones, float bpm, const float* macros, float& left, float& right, const PercTransModInputs* transMod = nullptr, int remaining = 32);
  void modulation(const PercPatch& patch, const float* macros, const PercTransModInputs* transMod,
                  const float* lfo, float* amounts) const;
};
