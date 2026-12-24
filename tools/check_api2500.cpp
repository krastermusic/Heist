#include "../src/fx.h"
#include <cassert>
#include <cmath>
#include <memory>

static float render(float* p, bool stereo = false) {
  std::unique_ptr<FxDsp> fx(FxCreate(FX_API2500, 48000));
  float l[256], r[256], energy = 0;
  for (int block = 0; block < 400; ++block) {
    for (int i = 0; i < 256; ++i) {
      l[i] = .5f * sinf(6.2831853f * 1000 * (block * 256 + i) / 48000);
      r[i] = stereo ? 0 : l[i];
    }
    fx->process(l, r, 256, p, 120);
    for (int i = 0; i < 256; ++i) {
      assert(std::isfinite(l[i]) && std::isfinite(r[i]));
      if (block > 350) energy += l[i] * l[i];
    }
  }
  return sqrtf(energy / (49 * 256));
}
int main() {
  FxSlot slot;
  slot.type = FX_API2500;
  slot.setDefaults();
  float p[kFxParams];
  for (int i = 0; i < kFxParams; ++i) p[i] = slot.p[i];
  float compressed = render(p);
  assert(compressed > 0 && compressed < .35f);
  p[5] = 8; // parallel adds the dry signal
  assert(render(p) > compressed + .3f);
  for (int flags = 0; flags < 16; ++flags)
    for (int thrust = 0; thrust < 3; ++thrust) {
      p[5] = (float)flags; p[9] = (float)thrust;
      assert(std::isfinite(render(p, true)));
    }
  Str saved;
  slot.p[5] = 13; slot.p[9] = 2; slot.p[10] = .75f;
  FxSaveSlot(slot, saved);
  FxSlot restored; restored.type = FX_API2500;
  assert(FxApplyText(restored, saved.c()));
  assert(restored.p[5] == 13 && restored.p[9] == 2 && fabsf(restored.p[10] - .75f) < .001f);
}
