# Heist for Apple Silicon

**[Download Heist 11.28 for Apple Silicon macOS](https://github.com/krastermusic/Heist/releases/download/v11.28-macos/Heist-11.28-macOS-Apple-Silicon.zip)**

The ZIP includes native ARM64 VST3 and CLAP bundles, installation instructions,
and license notices. Both bundles are ad hoc signed and have no Apple notarization.
See the [release notes](https://github.com/krastermusic/Heist/releases/tag/v11.28-macos).

Heist is a drum sampler and step sequencer. Load sounds onto pads, program a beat,
and shape it with mixers, effects and modulation. This fork builds native ARM64 VST3
and CLAP instruments for macOS.

The [original Heist project](https://github.com/heistaudio/Heist) created the instrument and provides the Windows and Linux builds.

## What it does

- **8 engines in one plug-in** — eight kits, 64 pads each, running at once
- **Slice a loop** — it finds the hits and sorts kicks, snares and hats onto pads, pattern included
- **Generate** — a beat in the genre you pick, roll the dice until you like it
- **Sequence it** — 24 patterns per engine, scenes to trigger live, a song to arrange
- **Mix it** — mixers, sends, 47 effects, modulation, per-pad outputs to your DAW
- **Export it** — song, patterns, stems or one-shots, straight to WAV
- **Your packs, sorted** — Heist listens to your samples and groups them by type

## Build and install on macOS

Install the Apple Command Line Tools, then run this from the checkout:

```sh
./build_mac.sh
```

The script compiles and ad hoc signs both Apple Silicon bundles. Copy the entire
bundle for each format you use.

| Built bundle | User plug-in folder |
|---|---|
| `build/mac/Heist.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `build/mac/Heist.clap` | `~/Library/Audio/Plug-Ins/CLAP/` |

If your DAW is open, restart it or rescan your plug-ins. For Ableton Live, use VST3.

### Test locally

Run `./test_mac.sh` in a graphical macOS session. The smoke host opens both editors,
loads a generated WAV, and checks audio output from a MIDI note. Editor checks cover
pattern shortcuts, slicer zoom and pan, and pattern randomisation. The test also checks
VST3 discovery using Ableton Live 12 Suite's scanner when available. Set `LIVE_SCANNER`
to use a different scanner executable. The tests use a temporary configuration and a
separate scanner database.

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

## License

Heist and this fork are licensed under the GNU General Public License v3.
See [LICENSE](LICENSE). The fork retains the upstream project history and attribution.

The bundled CLAP headers use the [MIT license](third_party/clap/LICENSE). Steinberg's
VST3 C API header uses the [BSD license](third_party/vst3/LICENSE.txt). The bundled
fonts use the LGPL 2.1 or later. See [FONT_LICENSE.txt](FONT_LICENSE.txt).

[CHANGELOG.txt](CHANGELOG.txt) records the upstream project history.

## macOS editor controls

Use the **Skin** menu to choose Industrial Light, Hertz, or an upstream skin.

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
