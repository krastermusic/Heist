# Heist

Heist is a drum sampler and step sequencer. You load sounds onto pads, program a beat,
and shape it with mixers, effects and modulation. It runs inside your DAW as a VST3 or
CLAP instrument on Windows, Linux and Apple Silicon macOS.

I built it for my own beats and kept adding to it until it did everything I needed, so
now I share it. Download the ready-to-use build below, or build it from the full source code here.

## What it does

- **8 engines in one plug-in** — eight kits, 64 pads each, running at once
- **Slice a loop** — it finds the hits and sorts kicks, snares and hats onto pads, pattern included
- **Generate** — a beat in the genre you pick, roll the dice until you like it
- **Sequence it** — 24 patterns per engine, scenes to trigger live, a song to arrange
- **Mix it** — mixers, sends, 47 effects, modulation, per-pad outputs to your DAW
- **Export it** — song, patterns, stems or one-shots, straight to WAV
- **Your packs, sorted** — Heist listens to your samples and groups them by type

## Download

Grab the ready-to-use build from the **[latest release](https://github.com/heistaudio/Heist/releases/latest)**.
64-bit, Windows and Linux.

## Install

Unzip, then copy the files for your system. If your DAW is open, restart it or rescan
your plug-ins.

**macOS on Apple Silicon (local build)**

With Apple Command Line Tools installed, `./build_mac.sh` builds and ad-hoc signs
both bundles. Copy the entire bundle for each format you use.

| Bundle | Goes in |
|---|---|
| `build/mac/Heist.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `build/mac/Heist.clap` | `~/Library/Audio/Plug-Ins/CLAP/` |

Run `./test_mac.sh` in a graphical session to build and exercise both formats.
The test opens each editor twice, saves PNGs in `build/mac`, drops a generated
WAV onto a pad and checks for audio after a MIDI note. It also checks discovery
with Live 12 Suite's scanner when available. Set `LIVE_SCANNER` to use another
scanner executable. Tests use a temporary home and a separate scanner database.

**Windows**

| File | Goes in |
|---|---|
| `Windows\Heist.vst3` | `C:\Program Files\Common Files\VST3\` |
| `Windows\Heist.clap` | `C:\Program Files\Common Files\CLAP\` |

**Linux**

| File | Goes in |
|---|---|
| `Linux/Heist.vst3` | `~/.vst3/` |
| `Linux/Heist.clap` | `~/.clap/` |

For everyone on the machine instead of just you, use `/usr/lib/vst3/` and `/usr/lib/clap/`.

Your presets, kits and engines are saved in `Documents/Heist`.

## First run — point Heist at your samples

The dice and Generate pick sounds from your Library, which starts empty. Point Heist at your
sample folders once:

1. Open the **Browser** tab on the left and find a folder of samples.
2. Right-click the folder, choose **Add this folder to the Library...**, then confirm with
   **Add … to the Library**.
3. Heist scans it and sorts what it finds by type — kick, snare, hat and so on. The count
   climbs as it goes; a big pack takes a minute.

Add as many folders as you like. Click **Library** in the tree on the left to browse
everything it found, or filter it by type.

Once the Library has sounds:

- **Dice** — rolls fresh sounds onto the pads. Open one pack under **Library** first to keep
  the roll inside that pack.
- **Generate** — builds a beat in the genre you pick. Its **Sounds** option draws from the
  Library; **Patterns** and **Swing** work without it.

A pad with a closed lock keeps its sound when you roll.

## Export

**File > Export audio...** writes WAV files. Pick what to render under **Source**:

- **All Engine Patterns** — every engine's current pattern together
- **Current Engine Pattern** — the pattern you are looking at
- **Song** — the whole arrangement
- **One-shots (pads)** — one file per pad with a sound, named after the pad

Then pick how it is written under **Files**:

- **Stereo Mixdown** — one file, everything mixed, exactly what you hear
- **Single Output** — one file holding only what you routed to the output you pick
- **All assigned outputs (multiple files)** — one file per output in use, named " - Master",
  " - Out 2" and so on. Outputs nothing plays through are skipped.

**For stems**, set each pad's **Out** in the PAD MIXER to its own sub-output, then export
with "All assigned outputs". Every file is the same length, so they line up in your DAW.

**Normalization mode** decides what happens when the mix clips. "Prompt if clipping
detected" asks you; the other two normalize for you. **Loop** renders two passes so the
tail of the last hit carries over, and **AutoCrop** trims the silence off the end.

## Build it yourself

```
bash build_linux.sh                          # Linux: clang and X11
WINE_DIR=/path/to/wine bash build_win.sh     # Windows: cross-compiled with clang + lld and Wine's Windows headers
```

The plug-ins land in `build/lin` and `build/win`.

## License

Heist is free software under the GNU General Public License v3 — see [LICENSE](LICENSE).
Use it, change it, share it. Anything you release built on it has to stay free the same way.

The code in `third_party/` isn't mine: the CLAP headers (MIT) and Steinberg's VST3 C API
header (BSD). The fonts are LGPL 2.1+ — see [FONT_LICENSE.txt](FONT_LICENSE.txt).

[CHANGELOG.txt](CHANGELOG.txt) has what changed in each version.

## macOS editor controls

With Heist focused and the pointer over the Pattern steps, use ⌘A to select
all events across all pad banks and ⇧⌘A to deselect. ⌘C copies, ⌘X cuts and
⌘V pastes with the block's top-left corner at the pointer. ⌘D duplicates
the selection, or the whole pattern when nothing is selected.

In the slicer, scroll vertically over the waveform to zoom around the pointer.
Swipe horizontally to pan a zoomed waveform. On a Magic Mouse, use one finger
for either direction. No modifier key is required. Shift-scroll also pans on a
single-axis wheel. Zoom leaves slice markers unchanged.

**Pattern variations** — Open the Pattern tab. Below the step grid, click
Randomise to rearrange triggers without changing samples or hit timing.
For sliced loops, extract Audio+Ptn and click Done first. Hand-entered patterns
work too. Locked rows and tracks with independent lengths stay unchanged.

Original restores the order before the first roll for the current engine and
pattern in this editor session. If you edit the hits, the next roll starts
from those edits. Save a copy of the pattern to keep the original across sessions.

Enable **Keep beats** to hold the original hits on steps 1, 5, 9 and 13 of
each 16-step bar. Enable **Allow repeats** to let any hit play more than
once on the remaining steps. Some hits may be skipped. With repeats off,
each eligible trigger is used once. Both options apply on the next roll.
