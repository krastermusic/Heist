#pragma once
#include "base.h"

bool IsBatteryKit(const char* path);
// Convert a Battery 4 kit into Heist's kit text. No source files are modified.
bool ConvertBatteryKit(const u8* data, size_t size, const char* path, Str& out, Str& note);
