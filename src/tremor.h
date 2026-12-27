#pragma once
#include "percussion.h"
#include "fx.h"

// Tremor files contain one voice, eight kit voices, or a full project.
// The browser imports the sound portion of each format.
int TremorFileKind(const char* name); // 1 drum, 2 kit, 3 preset
struct TremorFx {
  int type = FX_NONE, active = 1;
  float mix = 1, level = 1;
  float p[kFxParams] = {};
  bool has[kFxParams] = {};
  struct Route { int src = 0, param = 0; float depth = 0; int asMacro = 0; };
  Route routes[32];
  int nRoutes = 0;
};
struct TremorVoice {
  PercPatch patch;
  char name[64] = {};
  TremorFx fx[FxChain::kSlots];
  int nFx = 0, fxActive = 1;
  float fxMix = 1;
  bool hasMixer = false, mute = false, solo = false, cutsSelf = true;
  float gain = .7937005f, pan = .5f, pitch = .5f;
  int chokeGroup = 0;
};
struct TremorSounds {
  TremorVoice voice[8];
  TremorVoice master;
  bool hasMaster = false;
  int count = 0, skippedFx = 0;
  bool hasGlobalLfo = false;
  float globalLfo[2][4] = {}; // Hz, shape, phase, sync
};
bool ReadTremorSounds(const char* xml, TremorSounds& out, float decayScale = 1);

struct Sequencer;
bool ReadTremorPatternBank(const char* xml, const int pads[8], const Sequencer& dest,
                           Str& text, bool present[24], int& current, int& quantized, int& clipped);
