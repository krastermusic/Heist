#pragma once
#include "library.h"

static bool KitWord(const char* path, const char* word) {
  const size_t n = strlen(word);
  for (const char* p = path; *p; ++p) {
    if (p != path && ((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= '0' && p[-1] <= '9'))) continue;
    if (strncmp(p, word, n)) continue;
    char c = p[n];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) return true;
  }
  return false;
}
static int KitRank(int slot, int type, const char* path) {
  switch (slot) {
    case 0: return type == ST_KICK ? 2 : 0;
    case 1: return type == ST_SNARE ? 2 : 0;
    case 2: return type == ST_HAT_CLOSED ? 2 : type == ST_HAT ? 1 : 0;
    case 3: return type == ST_HAT_OPEN ? 2 : 0;
    case 4: case 5: {
      if (type != ST_TOM) return 0;
      // Use the filename first, then its folder names for labelled tom folders.
      char lower[1024]; size_t n = Min(strlen(path), sizeof lower - 1);
      for (size_t i = 0; i < n; ++i) lower[i] = path[i] >= 'A' && path[i] <= 'Z' ? path[i] + 32 : path[i];
      lower[n] = 0;
      bool low = KitWord(lower, "low") || KitWord(lower, "floor") || strstr(lower, "lowtom");
      bool upper = KitWord(lower, "mid") || KitWord(lower, "middle") || KitWord(lower, "high") || KitWord(lower, "rack") ||
                   strstr(lower, "midtom") || strstr(lower, "hightom");
      if (slot == 4) return low ? 3 : upper ? 0 : 1;
      return upper ? 3 : low ? 0 : 1;
    }
    case 6: return type == ST_RIDE ? 2 : 0;
    case 7: return type == ST_CRASH ? 3 : type == ST_CYMBAL ? 2 : 0;
    case 8: return type == ST_SHAKER ? 2 : 0;
  }
  return 0;
}

// Prefer the requested role, then compatible general categories.
static int KitCandidateRank(int slot, int type, const char* path) {
  int rank = KitRank(slot, type, path);
  if (rank) return 10 + rank;
  if ((slot == 2 || slot == 3) && type == ST_HAT) return 2;
  if ((slot == 4 || slot == 5) && type == ST_TOM) return 1;
  if ((slot == 6 || slot == 7) && type == ST_CYMBAL) return 2;
  return 0;
}
