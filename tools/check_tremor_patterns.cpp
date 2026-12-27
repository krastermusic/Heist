#include "../src/plugin.h"
#include "../src/tremor.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstdio>

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  Plugin* p = new Plugin();
  p->init(false);
  Sequencer* dest = new Sequencer;
  int pads[8] = {0, 1, 2, 3, 4, 5, 6, 8};
  int files = 0, loaded = 0, rounded = 0, clipped = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(argv[1])) {
    if (!entry.is_regular_file() || TremorFileKind(entry.path().string().c_str()) != 3) continue;
    std::ifstream in(entry.path());
    std::string xml((std::istreambuf_iterator<char>(in)), {});
    bool present[24]; int current, q, c;
    Str bank;
    if (!ReadTremorPatternBank(xml.c_str(), pads, *dest, bank, present, current, q, c)) {
      fprintf(stderr, "Cannot convert %s\n", entry.path().string().c_str()); return 1;
    }
    assert(current >= 0 && current < 24);
    assert(strstr(bank.c(), "pat "));
    rounded += q; clipped += c; ++files;
    if (loaded < 3) {
      if (!p->loadPart(Plugin::PART_PATBANK, 0, 0, bank.c())) return 1;
      int hits = 0;
      for (int n = 0; n < 24; ++n)
        for (int r = 0; r < 64; ++r)
          for (int s = 0; s < 128; ++s) hits += p->seqs[0].pats[n].vel[r][s] != 0;
      fprintf(stderr, "Loaded %s: %d hits\n", entry.path().filename().string().c_str(), hits);
      assert(hits > 0);
      ++loaded;
    }
  }
  delete dest;
  p->destroy();
  fprintf(stderr, "Converted %d presets; %d loaded; %d rounded part grids, %d clipped steps\n", files, loaded, rounded, clipped);
  return files ? 0 : 1;
}
