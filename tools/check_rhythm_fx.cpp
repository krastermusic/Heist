#include "../src/fx.h"
#include <cassert>
#include <memory>

namespace {
void fill(float* l, float* r, int n, float value = 1.f) {
  for (int i = 0; i < n; ++i) l[i] = r[i] = value;
}
void checkRecall(const FxSlot& slot) {
  Str saved;
  FxSaveSlot(slot, saved);
  FxSlot reloaded;
  reloaded.type = slot.type;
  assert(FxApplyText(reloaded, saved.c()));
  for (int i = 0; i < FxInfo(slot.type).nParams; ++i)
    assert(fabsf(reloaded.p[i] - slot.p[i]) < .001f);
  assert(FxFactoryCount(slot.type) >= 3);
}

void gate() {
  FxSlot slot;
  slot.type = FX_TRANCEGATE;
  slot.setDefaults();
  slot.p[1] = .15f;
  slot.p[2] = 1;
  slot.p[3] = 0x8001;
  slot.p[4] = 2;
  std::unique_ptr<FxDsp> dsp(FxCreate(slot.type, 8000));
  float l[32], r[32];
  fill(l, r, 32);
  dsp->timing(nullptr, 0, 0.125);
  dsp->process(l, r, 32, slot.p, 120);
  assert(l[31] > .99f && r[31] < .01f);
  fill(l, r, 32);
  dsp->timing(nullptr, 0, 0.375);
  dsp->process(l, r, 32, slot.p, 120);
  assert(l[31] < .01f && r[31] > .99f);
  slot.p[2] = 0;
  fill(l, r, 32);
  dsp->timing(nullptr, 0, 3.875);
  dsp->process(l, r, 32, slot.p, 120);
  assert(l[31] > .99f && r[31] > .99f);

  checkRecall(slot);
}

void duck(int source) {
  FxSlot slot;
  slot.type = FX_DUCKER;
  slot.setDefaults();
  slot.p[0] = (float)source;
  slot.p[1] = 24;
  slot.p[2] = .15f;
  slot.p[3] = 8;
  slot.p[4] = 20;
  slot.p[7] = 2;
  slot.p[8] = (5 << 6) | 63;
  checkRecall(slot);
  std::unique_ptr<FxDsp> dsp(FxCreate(slot.type, 1000));
  FxTriggerHistory history{};
  float l[64], r[64], key[64]{};
  history.begin(31);
  history.hit(2, 20, uint64_t(1) << 63);
  key[20] = .9f;
  history.capture(5, key, key, 31);
  history.capture(FxTriggerHistory::Outputs, key, key, 31);
  history.advance(31);
  history.begin(37);
  fill(l, r, 37);
  dsp->timing(&history, 0, -1);
  dsp->process(l, r, 37, slot.p, 120);
  assert(l[36] == 1);  // No early duck when a host splits its renders.
  history.advance(37);
  history.begin(64);
  fill(l, r, 64);
  dsp->timing(&history, 0, -1);
  dsp->process(l, r, 64, slot.p, 120);
  assert(l[15] == 1 && l[17] < .08f && l[17] == r[17]);
  assert(l[63] > .999f);
}

void tape(bool pingPong, bool sync) {
  FxSlot slot;
  slot.type = FX_TAPE_DELAY;
  slot.setDefaults();
  slot.p[0] = 20;
  slot.p[1] = 30;
  slot.p[2] = 0;
  slot.p[3] = 3;
  slot.p[4] = sync ? 1.f : 0.f;
  slot.p[5] = slot.p[6] = .65f;
  slot.p[7] = slot.p[10] = 0;
  slot.p[11] = pingPong ? 1.f : 0.f;
  checkRecall(slot);
  std::unique_ptr<FxDsp> dsp(FxCreate(slot.type, 8000));
  float l[1400]{}, r[1400]{};
  l[0] = 1;
  dsp->process(l, r, 1400, slot.p, 120);
  const int left = sync ? 250 : 160;
  const int right = sync ? 500 : 240;
  assert(fabsf(l[left - 1]) < .001f && fabsf(l[left]) > .2f);
  if (pingPong) {
    assert(fabsf(r[left + right - 1]) < .001f && fabsf(r[left + right]) > .04f);
  } else {
    for (float sample : r) assert(sample == 0);
    assert(fabsf(l[left * 2]) > .06f);
  }
}
}

int main() {
  gate();
  for (int i = 0; i < 4; ++i) duck(i);
  assert(FxDuckCurve(1, .5f) > FxDuckCurve(0, .5f));
  assert(FxDuckCurve(2, .5f) < FxDuckCurve(0, .5f));
  tape(false, false);
  tape(true, false);
  tape(true, true);
  puts("Trance Gate, four Ducker sources, and Stereo Tape Delay passed");
}
