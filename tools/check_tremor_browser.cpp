#include "../src/tremor.h"
#include "../src/files.h"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstdio>

int main(int argc, char** argv) {
  assert(argc == 2);
  // Check mixer scopes and normalized parameter order independently of
  // whether the local factory library contains this specific combination.
  TremorSounds fixture;
  assert(ReadTremorSounds(R"(<root KitVer="1">
    <MasterChannel Gain="0.7" Pan="0.4"><EffectChain/></MasterChannel>
    <Engine SynVer="2.1" Gain="0.732477" Pan="0.5" OutputLevel_Actual="0.293701"
            OutputLevel_Velocity="0.552778">
      <EffectChain>
        <Effect name="Effect0" EffectType="Parametric EQ" Parameter0="0.510148"
          Parameter1="0.2582" Parameter2="0.860207" Parameter3="0.35994" Parameter4="0" Parameter5="0.305"/>
        <Effect name="Effect1" EffectType="Channel Compressor" Parameter0="0.53"
          Parameter1="0.49" Parameter2="0.135" Parameter3="0" Parameter4="0.666761" Level="0.87" Mix0="0.405"/>
      </EffectChain>
    </Engine></root>)", fixture));
  const auto& kick = fixture.voice[0];
  assert(fixture.master.hasMixer && fixture.master.gain == .7f && fixture.master.pan == .4f);
  assert(kick.hasMixer && kick.gain == .732477f && kick.nFx == 2);
  assert(kick.patch.mode == PS_SYNTH && kick.patch.get(PS_PAD_ENV) == 0);
  assert(PercBlendGain(kick.patch.mode, -1, true) == 1);
  const auto& eq = kick.fx[0];
  const auto& comp = kick.fx[1];
  assert(eq.type == FX_PEQ && eq.p[0] > 90 && eq.p[0] < 100 && eq.p[1] > 8);
  assert(eq.p[3] == 600 && eq.p[4] < 0);
  assert(comp.type == FX_CHCOMP && comp.p[2] == 0 && fabsf(comp.p[1] - .00566f) < .001f);
  assert(comp.p[3] > .14f && comp.p[3] < .16f && comp.p[4] > 76 && comp.p[4] < 78);
  assert(comp.level == .87f && comp.mix == .405f);
  int files[4] = {}, effects = 0, routes = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(argv[1])) {
    if (!entry.is_regular_file()) continue;
    const int kind = TremorFileKind(entry.path().string().c_str());
    if (!kind) continue;
    std::ifstream in(entry.path());
    const std::string xml((std::istreambuf_iterator<char>(in)), {});
    TremorSounds sounds;
    if (!ReadTremorSounds(xml.c_str(), sounds) || sounds.count != (kind == 1 ? 1 : 8)) {
      fprintf(stderr, "Cannot import %s\n", entry.path().string().c_str());
      return 1;
    }
    ++files[kind];
    for (int i = 0; i < sounds.count; ++i) {
      const auto& voice = sounds.voice[i];
      for (int p = 0; p < PS_COUNT; ++p) assert(std::isfinite(voice.patch.get(p)));
      for (int k = 0; k < voice.nFx; ++k) {
        const auto& fx = voice.fx[k];
        if (!fx.type) continue;
        ++effects; routes += fx.nRoutes;
        assert(fx.type > 0 && fx.type < FX_TYPES);
        for (int p = 0; p < kFxParams; ++p) if (fx.has[p]) assert(std::isfinite(fx.p[p]));
      }
    }
  }
  fprintf(stderr, "Tremor drums %d, kits %d, presets %d, effects %d, routes %d\n",
          files[1], files[2], files[3], effects, routes);
  return files[1] && files[2] && files[3] ? 0 : 1;
}
