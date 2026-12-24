#include "../src/pattern_tools.h"
#include <cassert>
#include <cstring>

int main() {
  for (int steps = 1; steps <= 128; ++steps)
    for (int fills = 0; fills <= steps; ++fills)
      for (int distribution = 0; distribution < 4; ++distribution) {
        uint8_t a[128] = {}, rotated[128] = {}, repeat[128] = {};
        MakeCircleSteps(a, steps, fills, distribution, 0, 123);
        MakeCircleSteps(rotated, steps, fills, distribution, 1, 123);
        MakeCircleSteps(repeat, steps, fills, distribution, 0, 123);
        int count = 0;
        for (int i = 0; i < steps; ++i) {
          count += !!a[i];
          assert(rotated[(i + 1) % steps] == a[i]);
        }
        assert(count == fills && !memcmp(a, repeat, steps));
      }
}
