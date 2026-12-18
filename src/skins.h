#pragma once

// Keep the editor chooser and the names persisted in Heist.cfg in sync.
enum { THEME_HEIST, THEME_HEIST_DARK, THEME_BRICKS, THEME_ARCADE, THEME_HEAT, THEME_BLUE_MATRIX, THEME_INDUSTRIAL, THEME_HERTZ, THEME_STUDIO, THEME_SPECTRUM, THEME_SYNTHWAVE, THEME_HIFI, THEME_COUNT };
static constexpr const char* kThemeNames[] = {
  "HEIST", "HEIST Dark", "Bricks", "Arcade", "Heat", "Midnight", "Industrial Light", "Hertz", "Studio", "Spectrum", "Synthwave", "HiFi"
};
static_assert(sizeof(kThemeNames) / sizeof(*kThemeNames) == THEME_COUNT, "Missing skin name");
