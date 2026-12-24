# Heist for macOS

**[Download Heist 11.28-macos.135 Universal ZIP](https://github.com/krastermusic/Heist/releases/download/v11.28-macos.135/Heist-11.28-macos.135-Universal.zip)**

The ZIP includes VST3, CLAP and AUv2 bundles for both Intel (x86_64) and Apple
Silicon (arm64), plus installation instructions, the changelog and license notices.
The bundles are ad hoc signed. In Live, use VST3 if you need to route MIDI from Heist.

See [installation and troubleshooting](#install-on-macos) and the
[release notes](https://github.com/krastermusic/Heist/releases/tag/v11.28-macos.135).

Heist is a drum sampler and step sequencer. Load sounds onto pads, program a beat,
and shape it with mixers, effects and modulation. This fork builds VST3, CLAP
and native AUv2 instruments for macOS.

The [original Heist project](https://github.com/heistaudio/Heist) created the instrument and provides the Windows and Linux builds.

## What it does

- **8 engines in one plug-in** — eight kits, 64 pads each, running at once
- **Slice a loop** — it finds the hits and sorts kicks, snares and hats onto pads, pattern included
- **Generate** — a beat in the genre you pick, roll the dice until you like it
- **Sequence it** — 24 patterns per engine, scenes to trigger live, a song to arrange
- **Mix it** — mixers, sends, 62 effects, modulation, per-pad outputs to your DAW
- **Export it** — song, patterns, stems or one-shots, straight to WAV
- **Your packs, sorted** — Heist listens to your samples and groups them by type

## Install on macOS

Unzip the release and copy each whole bundle you want to use. Create the user plug-in
folders if they are missing.

| Bundle | User plug-in folder |
|---|---|
| `Heist.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| `Heist.clap` | `~/Library/Audio/Plug-Ins/CLAP/` |
| `Heist.component` (AUv2) | `~/Library/Audio/Plug-Ins/Components/` |

Restart your DAW or rescan its plug-ins. Ableton Live can load Heist as VST3 or AUv2.

### If macOS blocks Heist

The release is ad hoc signed and has no Apple notarization. If your DAW reports that
macOS blocked Heist during the scan, check **System Settings → Privacy & Security** for
an **Open Anyway** option for Heist. You may need to restart or rescan your DAW after
allowing it. [Apple’s guidance on opening software](https://support.apple.com/en-us/102445)

**Security note.** Removing quarantine bypasses a macOS protection for the affected
bundle. It does not notarize it or establish that it is safe. Only consider this
for a copy downloaded from this repository's release page after checking the ZIP's
SHA-256 against the [published checksum](https://github.com/krastermusic/Heist/releases/tag/v11.28-macos.135).
In Terminal, type `shasum -a 256`, add a space, then drag the downloaded ZIP into
the window and press Return. If the hash differs, discard that download.

If **Open Anyway** is unavailable, quit your DAW and run only the command for the
bundle you installed. These paths assume the user folders listed above.

```sh
xattr -r -d com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/Heist.vst3"
xattr -r -d com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/CLAP/Heist.clap"
xattr -r -d com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/Components/Heist.component"
```

A “No such xattr” message means the quarantine attribute is already absent on that
item. Reopen your DAW and rescan. Keep Gatekeeper enabled and apply this step only
to the installed Heist bundle.

### If Heist can’t see your samples

Open **System Settings → Privacy & Security → Files and Folders** and look for your
DAW, such as Ableton Live. If macOS lists a permission for the location where you
keep samples, enable only that location. macOS may also ask when you first open a
protected folder or drive from the DAW. Heist does not require Full Disk Access
for normal use. [Apple’s guide to file and folder permissions](https://support.apple.com/guide/mac-help/mchld5a35146/mac)

### Build from source

Install the Apple Command Line Tools, then run `./build_mac.sh` from the checkout.
The script builds and signs all three bundles in `build/mac/`. It installs VST3
and CLAP in your user Library and AU in `/Library/Audio/Plug-Ins/Components`.
Previous builds are kept in `~/Library/Application Support/Heist/Plug-in Backups`.
Use `./build_mac.sh --no-install` for a build without installation.

### Package a macOS release

After building, run `./tools/package_mac.sh build/mac docs/Install-macOS.txt build/release`.
The script stages the bundles and licenses, creates the ZIP with Apple's `ditto`,
then extracts it and checks package recognition, executables, and signatures.
Use the printed SHA-256 in the release notes. The script includes the AUv2 bundle
and verifies its version metadata.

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

To edit a loop you already sliced, click **Reslice** below the Pattern grid.
If the pattern uses more than one candidate source, pick the loop from the
menu. Opening Reslice leaves the pads and pattern as they are until you
click **Audio**, **Pattern** or **Audio+Ptn**. Choose **Revert slices** to
restore the markers and settings you opened with, or **Cancel** to undo
extraction changes from the current slicer session. **Done** keeps the result.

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

## Battery 4 kits

Browse to a Battery 4 `.nbkt` file and double-click it to load its visible
cells into the current engine. You can also drag the kit onto the pad bank.
This replaces the engine's kit while keeping its patterns. Keep the original
sample folders alongside the kit library so the stored paths can be found.

The importer currently loads the first sample zone per cell. Battery effects,
envelopes, tuning, and additional zones are not yet translated. The status
line reports missing files and extra zones. Cells beyond Heist's 64 pads are
skipped. Save the result as a Heist kit to reuse it.

## Melody and Chord

Open **Pattern**, then click **Melody** at the left of the ruler. **Step** returns to the drum grid. All three views share the same pattern and play together.

- **Import a melodic instrument.** Select an engine and layer, right-click an audio file in Heist's Browser, and choose **Import Melodic…**. Pick Chromatic or a scale to spread the sample into that layer. The first pad in Bank C becomes the root, with lower pitches below it and higher pitches above it. The import skips locked destinations and pitches outside Heist's tuning range. It detects the sample root from a steady pitch in the audio or a filename note tag and tunes added layers to the bound pad's root. Each Melody or Chord note plays all loaded sample layers and the pad synth, according to the **Samples** and **Synth** switches. Click **Pad** in the Melody editor to bind a different pad.
- **Edit notes.** Click to place, drag to move, and drag the right edge to resize. Shift-drag to select a group. Right-click or use **Delete** to remove a note. **Duplicate** copies the selected phrase after itself. Option/Alt bypasses snapping while dragging. Scroll over the roll to change register. Shift-scroll or swipe sideways to pan when zoomed in.
- **Drag Edit.** Turn on **Drag Edit** above the piano roll and drag a note or chord up or down. Velocity is the default. Use the toolbar's **Drag Edits** menu to choose another parameter, including sample filter controls and synth parameters. Shift gives finer adjustment during the drag. The right edge still resizes the event. Repeats divide the event's gated length, and Shift offsets its timing by a share of the pattern's step length. Edits save with the pattern.
- **Transpose notes and chords.** Use Up/Down to move the selection by a semitone, Shift–Up/Down for an octave, or Control–Up/Down for a scale degree. The **Transpose** menu applies semitone and octave shifts to the selection or the whole melodic pattern. **Fold** hides unused non-scale pitches and **Scale Lock** keeps drawn and dragged notes in key.
- **Shape playback.** The inspector sets velocity, gate, and probability for selected events. **Tie** joins adjacent notes of the same pitch. **Mono** plays one pitched note at a time. The outgoing note gets a 1 ms fade before the next starts, including when the old note is releasing. **Legato** reuses a sustained voice where possible. A chord plays its root in Mono or Legato. Glide is measured in milliseconds. One-shot samples retain their normal envelope behavior.
- **Generate a phrase.** Open **Generate**, set **Low** and **High**, then generate a phrase in that register. **Regenerate** produces a new variation. **Protect** keeps selected notes.
- **Sequence chords.** In **Chord**, pick a quality or choose **Diatonic** to build from the selected scale. The voicing controls adjust inversion, spread, voice count, strum, and velocity spread. Positive strum goes low to high. For **Custom**, enter comma-separated semitone intervals. **Expand to Notes** turns selected chord voicings into editable notes in one undo action.

Pitched events use musical ticks and have their own lengths. The pattern's Steps and Step Length still define the shared loop span. Notes past a shortened loop stay in the pattern and become accessible again if the loop is extended. Held notes release at pattern and transport boundaries.


## Percussion Synth

Select a pad and open **Synth** in the **Sound** editor. Use the independent **Samples** and **Synth** switches to choose which sources play. Open **Mix** to see the pad output waveform, set source levels and pan, adjust the balance, or enable the pad amp envelope. The **Synth → Oscillator** page previews one oscillator cycle. **Synth → Partials** shows how pitch, phase, level and damping shape the selected partial. **Layer Mixer → Sources** has the same source mix. In the upper **Pad Mixer**, adjust each pad’s Balance below its fader. In **Tools → Preferences**, enable **Reverse scroll direction** to flip wheel and trackpad navigation across Heist, including slicer pan and zoom. The vertical wheel adjusts a fader when the pointer is over it. Each engine remembers its own bank and selected pad. **Synth → Presets** includes 20 factory percussion, bass and texture patches and lets you save your own. Any pad in any engine can use the synth. See the [percussion synth reference](docs/percussion-synthesis.md) for controls, modulation, routing and the DSP test harness.

Studio uses Barlow Condensed under the [SIL Open Font License](tools/fonts/OFL.txt).
