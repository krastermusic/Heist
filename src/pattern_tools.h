#pragma once
#include <stdint.h>

// Deterministic circular distributions. Rotation is measured in pattern steps.
inline void MakeCircleSteps(uint8_t* out, int steps, int fills, int distribution, int rotate, uint32_t seed) {
  if (steps < 1 || steps > 128) return;
  for (int i = 0; i < steps; ++i) out[i] = 0;
  fills = fills < 0 ? 0 : fills > steps ? steps : fills;
  rotate = ((rotate % steps) + steps) % steps;
  if (distribution == 3) {
    // Partial Fisher-Yates gives unique, repeatable random positions.
    int order[128];
    for (int i = 0; i < steps; ++i) order[i] = i;
    for (int i = 0; i < fills; ++i) {
      seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
      int j = i + int(seed % uint32_t(steps - i));
      int t = order[i]; order[i] = order[j]; order[j] = t;
      out[(order[i] + rotate) % steps] = 100;
    }
  } else for (int i = 0; i < fills; ++i) {
    int pos = distribution == 1 ? i : distribution == 2 ? ((i & 1 ? (steps + 1) / 2 : 0) + i / 2) % steps : i * steps / fills;
    // Alternating offsets may collide for dense patterns.
    while (out[(pos + rotate) % steps]) pos = (pos + 1) % steps;
    out[(pos + rotate) % steps] = 100;
  }
}
