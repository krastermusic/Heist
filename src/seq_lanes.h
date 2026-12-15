#pragma once
#include "percussion.h"

// graphs (the classic graph types; per step per track)
enum {
  LANE_NONE, LANE_VEL, LANE_PAN, LANE_REPEAT, LANE_SHIFT, LANE_REVERSE, LANE_OCTAVE, LANE_COARSE, LANE_FINE,
  LANE_CUTOFF, LANE_RESO, LANE_FTYPE, LANE_DRIVE,
  LANE_START, LANE_FORCE, LANE_PROB, LANE_LOOPS, LANE_LOOPE,
  LANE_AATK, LANE_ADEC, LANE_ASUS, LANE_AHOLD, LANE_AREL, LANE_AAC, LANE_ADC, LANE_ARC,
  LANE_SEND1, LANE_SEND2, LANE_SEND3, LANE_SEND4,                                             // Sends... (pad sends 1-4)
  LANE_FATK, LANE_FDEC, LANE_FSUS, LANE_FHOLD, LANE_FREL, LANE_FAC, LANE_FDC, LANE_FRC,       // Free Envelope...
  // 9.29: Pad FX 1-6, one graph per device parameter (12 knobs + Mix); kept apart from gx (only the used ones are stored)
  LANE_PFX1,
  LANE_SYNTH1 = LANE_PFX1 + 6 * 13,
  LANE_COUNT = LANE_SYNTH1 + PS_SAMPLE_PAN - 1
};
static const int kPfxParams = 13;   // the device's knobs (kFxParams) + Mix
static inline int LanePfx(int slot, int param) { return LANE_PFX1 + slot * kPfxParams + param; }
static inline bool IsPfxLane(int lane) { return lane >= LANE_PFX1 && lane < LANE_SYNTH1; }
static inline int PfxLaneSlot(int lane) { return (lane - LANE_PFX1) / kPfxParams; }
static inline int PfxLaneParam(int lane) { return (lane - LANE_PFX1) % kPfxParams; }
static inline bool IsSynthLane(int lane) { return lane >= LANE_SYNTH1 && lane < LANE_COUNT; }
static inline bool IsMelodyEditLane(int lane) {
  return lane >= LANE_VEL && lane < LANE_COUNT && lane != LANE_FORCE && !IsPfxLane(lane);
}
static inline int LaneSynth(int param) { return LANE_SYNTH1 + param - (param > PS_SAMPLE_LEVEL); }
static inline int SynthLaneParam(int lane) {
  const int index = lane - LANE_SYNTH1;
  return index + (index >= PS_SAMPLE_LEVEL);
}
static_assert(LANE_COUNT - LANE_PFX1 <= 255);
enum { LK_INT, LK_PAN, LK_SPCT, LK_PCT, LK_SEMI, LK_OCT, LK_CENT, LK_REP, LK_SHIFT, LK_REV, LK_FTYPE, LK_FORCE };
struct LaneInfo { const char* name; const char* key; int mn, mx, def; bool bipolar; int kind; };
extern const LaneInfo kLanes[LANE_COUNT];
void FormatLane(int lane, int v, char* out);   // "127", "L30", "+12 st", "-0.50 step", "Reverse" ...
