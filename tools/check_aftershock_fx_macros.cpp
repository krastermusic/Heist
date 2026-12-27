#include "../src/tremor.h"
#include "../src/engine.h"
#include <cassert>
#include <cstdio>
#include <cmath>

int main() {
  const char* xml =
    "<root StateVersion=\"1\"><Engine name=\"Engine0\" SynVer=\"2.1\" Pitch_Actual=\"0.5\" C2Vaue=\"0.7\">"
    "<EffectChain name=\"EffectChain\"><Effect name=\"Effect0\" EffectType=\"Parametric EQ\" "
    "Parameter2=\"0.6\" Parameter2_C3=\"0.37\" Mix0_C1=\"0.2\"/>"
    "</EffectChain></Engine></root>";
  auto* sounds = new TremorSounds();
  assert(ReadTremorSounds(xml, *sounds));
  assert(sounds->count == 1 && sounds->voice[0].fx[0].nRoutes == 2);
  const auto& fx = sounds->voice[0].fx[0];
  assert(fx.routes[0].asMacro == 3 && fx.routes[0].src == MS_MACRO1 + 2);
  assert(fx.routes[1].asMacro == 1 && fx.routes[1].param == FXI_MIX);
  assert(std::fabs(sounds->voice[0].patch.get(PS_AS_MACRO1 + 2) - .7f) < .001f);
  auto* engine = new Engine();
  engine->pads[0].percussion.set(PS_AS_MACRO1 + 2, .7f);
  engine->asFxEnv[0][0] = .25f;
  float out = 0;
  assert(engine->xSrc(XK_PAD, 0, 3, MS_MACRO1 + 2, &out));
  assert(std::fabs(out - .175f) < .001f);
  delete engine;
  delete sounds;
  puts("Aftershock FX macro import and routing passed");
}
