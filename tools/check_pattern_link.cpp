#include "../src/seq.h"
#include <cassert>

int main() {
  auto* sequencer = new Sequencer;
  auto* source = new Pattern;
  source->length = 4;
  source->res = RES_16;
  source->vel[3][0] = 100;
  sequencer->pats[0].length = 16;
  sequencer->pats[0].res = RES_8;
  SeqHit hits[64] = {};
  int count = sequencer->collect(0, 100, 24000, 0, hits, 64, -1, nullptr, source);
  bool found = false;
  for (int i = 0; i < count; ++i) if (hits[i].pad == 3 && hits[i].vel == 100) found = true;
  assert(found);
  source->vel[3][0] = 0;
  count = sequencer->collect(0, 100, 24000, 0, hits, 64, -1, nullptr, source);
  for (int i = 0; i < count; ++i) assert(hits[i].pad != 3);
  assert(sequencer->pats[0].empty());
  sequencer->pats[0].link = 1;
  assert(!sequencer->pats[0].empty());
  sequencer->pats[0].clear();
  assert(!sequencer->pats[0].link);
  delete source;
  delete sequencer;
}
