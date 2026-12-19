#include "../src/kitbuilder.h"
#include <cassert>
#include <cstdio>
int main() {
  assert(KitRank(0, ST_KICK, "kick.wav") > 0);
  assert(!KitRank(0, ST_SNARE, "snare.wav"));
  assert(KitRank(1, ST_SNARE, "snare.wav") > 0);
  assert(KitRank(2, ST_HAT_CLOSED, "closed.wav") > KitRank(2, ST_HAT, "hat.wav"));
  assert(!KitRank(2, ST_HAT_OPEN, "open.wav"));
  assert(KitRank(3, ST_HAT_OPEN, "open.wav") && !KitRank(3, ST_HAT, "hat.wav"));
  assert(KitRank(4, ST_TOM, "LowTom.wav") > KitRank(4, ST_TOM, "tom.wav"));
  assert(!KitRank(4, ST_TOM, "high tom.wav"));
  assert(KitRank(5, ST_TOM, "mid tom.wav") && KitRank(5, ST_TOM, "high tom.wav"));
  assert(!KitRank(5, ST_TOM, "floor tom.wav"));
  assert(KitRank(6, ST_RIDE, "ride.wav") && !KitRank(6, ST_CRASH, "crash.wav"));
  assert(KitRank(7, ST_CRASH, "crash.wav") && KitRank(8, ST_SHAKER, "shaker.wav"));
  assert(KitCandidateRank(3, ST_HAT_OPEN, "open.wav") > KitCandidateRank(3, ST_HAT, "hat.wav"));
  assert(KitCandidateRank(3, ST_HAT, "hat.wav") > 0);
  assert(KitCandidateRank(6, ST_CYMBAL, "cymbal.wav") > 0);
  assert(KitCandidateRank(4, ST_TOM, "high tom.wav") > 0);
  assert(!KitCandidateRank(0, ST_SNARE, "snare.wav"));
  puts("Kit Builder role checks passed");
}
