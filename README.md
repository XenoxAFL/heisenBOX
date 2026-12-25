
# heisenBOX – Granular Buffer Effect

**Particular-Sound** · VST3 / AU / CLAP / Standalone · macOS (Universal) & Windows

An open-source homage to the classic *Heizenbox* granulizer by SXP (2005): a simple granular effect that continuously records the incoming audio into a buffer and plays it back in slices (grains). After each repetition the loop point moves on.

<img width="1023" height="884" alt="Bildschirmfoto 2026-12-12 um 22 48 16" src="https://github.com/user-attachments/assets/d50dea1c-bb3c-4481-b994-e35c4d1075df" />

**Download:** ready-to-use packages for macOS and Windows are on the [Releases page](https://github.com/XenoxAFL/heisenBOX/releases/latest). On macOS, the installer (`.pkg`) is the easiest way: no Terminal commands needed, see `INSTALL-macOS.txt`.

If you like my work, buy me a coffee: https://buymeacoffee.com/xenox_particularsound

## Features

### Grain engine (as in the Heizenbox)
| Section | Controls | What it does |
|---|---|---|
| **Timing** | Free / Sync | Free: grain length in samples (1–10000). Sync: note values (1/128 … 1 bar); grains and modulators lock to the host tempo |
| **Direction** | Fwd / Rev / Bounce / Rnd | Playback direction of the grains. Bounce alternates with every grain |
| **Shape** | Smooth / Perc / Swell / Square | Grain envelope |
| **Filter** | Off / LP / BP / HP | Resonant filter on the wet signal |
| **Freeze** | Switch, *Freeze at* Now / Beat / Bar | Stops recording; the frozen buffer keeps being granulated. With the host playing, *Freeze at* Beat/Bar engages and releases exactly on the next beat or bar line and loops the last buffer window from the grid (shown as ARMED until then) |
| **Grain** | Length, Repeats, Offset | Grain length, repetitions per grain, shift of the loop point afterwards (in % of the grain spacing) |
| **Playback** | X-Fade, Buffer, Transient | Click-free cross-fade, length of the loop window (in Sync mode as note values: 1/4, 1/2, 1, 2 or 4 bars), restart of the grains on every hit in the input |
| **Pitch & Chaos** | Pitch, Random, Shuffle, Scale | Pitch ±24 semitones, random length/pitch, random buffer positions. *Scale* snaps all pitches to chromatic, major, minor, pentatonic, fifths or octaves |
| **Cloud** | Density, Spray, Width | Up to 16 overlapping grain streams, random start offset, stereo spread |
| **Space** | Feedback, Diffusion | Feedback into the buffer, allpass diffusion for washy textures |
| **Output** | Mix, Output | Dry/wet and output level |

### Modern additions
- **Interactive buffer view:** grains are drawn as particles (buffer position, stereo position, envelope). In Sync mode with the host playing, beat and bar lines are shown. Click or drag in the waveform to set the play position (scrubbing). The dot next to "BUFFER" flashes on detected transients.
- **Morph A ↔ B:** "→ B" stores the current sound as B. The morph slider blends continuously from A (the current controls) to B and can be automated. "A ⇄ B" swaps both sounds for comparison.
- **Dice:** creates a random, musically useful sound. Right-click a knob to lock it against the dice (lock icon). The **MTX**, **SEQ** and **FX** toggles next to the dice decide whether it also rolls the modulation matrix (sources, targets, amounts, LFO rates/shapes – locked knobs are never targeted), the step sequencer (new pattern, rate and length) and the FX section (effect knobs and FX grid). A roll is always a single undo step.
- **Undo/redo:** arrows in the buffer view, or Ctrl/Cmd+Z and Ctrl/Cmd+Shift+Z
- **Bottom section with three tabs:**
  - *Modulation:* Length Mod, Pitch Mod, Gate, Filter and Filter LFO
  - *Matrix:* LFO 1, LFO 2 (Sine/Tri/Saw/Square/S&H), envelope follower and random. Drag a source's orange handle onto any knob. 8 slots with bipolar amount; modulated knobs show a white ring.
  - *Sequencer:* 16-step stutter sequencer with Trig, Repeat, Pitch and Reverse lanes, rate 1/32–1/4, 4–16 steps. Inactive steps pass the dry signal. The pattern is saved with the project and with presets.
  - *P-LOCK* (parameter locks): switch on **P-LOCK**, click a step with TRIG on, then turn one of the orange-ringed knobs – Density, Spray, Width, Pitch, Cutoff, Reso, Feedback, Diffusion or Mix. The value is stored for that step only and replaces the knob value while the step plays (filter, feedback, diffusion and mix change click-free). Steps with locks show a small dot. Right-click a knob to clear its lock, or right-click a TRIG step to clear all locks of that step. Locks are saved with the pattern.
  - *FX:* an effect sequencer for spectacular moments – one row per effect (**Delay, Reverb, Crush, Drive, Chorus**) × the 16 steps, running on the sequencer clock (rate/steps) even when the step sequencer is off. Click a cell to cycle *off → half → full*; several effects can play on the same step. Delay and Reverb are **throws** (their tails ring out after the step), Crush, Drive and Chorus are **punch-ins** (active for the step only). **HOLD** pads switch an effect on at full strength while pressed. Click an effect name to show its knobs: two sound controls plus **Mix**, which sets what "full" means (half cells use 50 % of it). With an empty grid the plugin stays completely dry, and idle effects use no CPU. The FX grid is saved with the project and user presets; factory presets start dry.
- **MIDI mode** (Sequencer tab):
  - *Gate:* the effect is only audible while a key is held; every note restarts the grains.
  - *Pitch:* like Gate, and the note transposes relative to C3.
  - *Freeze:* a held key freezes the buffer.
  - Route a MIDI track to heisenBOX in your DAW. In Logic, insert it as a "MIDI-controlled effect".

The interface uses the same design system as outSIDer (layout grid, brushed panels, knobs, preset browser and save dialog), with a small output oscilloscope in the header. Click the Particular-Sound logo to open the credits; the version number is shown next to the product name. The window can be resized; its size is saved with the project and used as the default for new instances.

Double-click a control to reset it to its default. MIDI learn works through your DAW's controller assignment; all parameters are automatable.

### Rules of thumb (as in the Heizenbox)
- **Offset 100 %, Repeats 1, Pitch 0**: practically unchanged signal (3 samples latency)
- **Repeats 2 / 4**: time stretch to ½ / ¼ speed
- **Pitch ±12** at Offset 100 %: granular pitch shift
- **Length 1, Repeats 4, Offset 400 %**: downsampling (sample & hold)
- **Sync + 1/16, Repeats 4**: stutter

### Presets
38 factory presets in the categories CLOUD, STUTTER, STRETCH, PITCH, LO-FI, RHYTHM, TEXTURE and OTHER. Save your own presets with the disk icon. They are stored here:
- macOS: `~/Library/Application Support/Particular-Sound/heisenBOX/Presets`
- Windows: `%APPDATA%\Particular-Sound\heisenBOX\Presets`

**Adding factory presets:** every `.hgpreset` file in the repository's `Presets/` folder is embedded into the plugin at build time and shows up as a factory preset (category taken from the file). To add one, save it as a user preset in the plugin and copy the file from the user preset folder above into `Presets/`.

## Building on macOS

Requirements: Xcode (run it once after installing) and CMake (`brew install cmake`, or the CMake app from cmake.org).

```bash
cd heisenBOX
cmake -B ~/Builds/heisenBOX -G Xcode -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build ~/Builds/heisenBOX --config Release
```

CMake downloads JUCE and the CLAP extensions on the first run, so you need an internet connection. Use a build folder outside iCloud-synced folders such as Documents or Desktop. For a universal binary (Apple Silicon and Intel), leave out `-DCMAKE_OSX_ARCHITECTURES=arm64`.

When the build finishes, AU and VST3 are copied into `~/Library/Audio/Plug-Ins/` automatically. To install CLAP, copy it by hand:

```bash
mkdir -p ~/Library/Audio/Plug-Ins/CLAP
cp -R ~/Builds/heisenBOX/HeisenBox_artefacts/Release/CLAP/heisenBOX.clap ~/Library/Audio/Plug-Ins/CLAP/
```

**Troubleshooting**

- *CMake reports "No CMAKE_C_COMPILER could be found" or Xcode plug-in errors:* run `sudo xcodebuild -runFirstLaunch`, then delete the build folder and try again.
- *`cmake: command not found` although the CMake app is installed:* run `echo 'export PATH="/Applications/CMake.app/Contents/bin:$PATH"' >> ~/.zshrc && source ~/.zshrc`
- *Logic doesn't show the plugin:* restart Logic, or validate it by hand with `auval -v aumf Hbox PtSd`.
- *Logic still shows an old name or version:* macOS caches Audio Units by version number. Quit Logic, run `killall -9 AudioComponentRegistrar` in Terminal and start Logic again. If that is not enough, also delete `~/Library/Caches/AudioUnitCache` and use *Plug-in Manager → Reset & Rescan Selection*.
- *macOS blocks the unsigned plugin:* `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/heisenBOX.component`

## Building on Windows

Requirements: Visual Studio 2022 or newer with "Desktop development with C++", and CMake.

```bash
cmake -B build -A x64
cmake --build build --config Release
```

VST3 is copied into `C:\Program Files\Common Files\VST3\` after the build (this needs a terminal started as administrator; otherwise add `-DHG_COPY_AFTER_BUILD=OFF` and copy it by hand from `build/HeisenBox_artefacts/Release/`).

## Release packages (GitHub Actions)

The repository contains a workflow (`.github/workflows/build.yml`) that builds heisenBOX on GitHub's own machines whenever you push to GitHub:

- **macOS:** AU, VST3, CLAP and Standalone as a universal binary (Apple Silicon and Intel)
- **Windows:** VST3, CLAP and Standalone (64 bit)

Every build is validated with pluginval (strictness 10). After a push, open the repository on GitHub → **Actions** → the latest run → **Artifacts**, and download `heisenBOX-macOS`, `heisenBOX-macOS-Installer` (the `.pkg`, built by `tools/make-installer-macos.sh`) or `heisenBOX-Windows`. Each package contains an installation guide (`INSTALL-macOS.txt` / `INSTALL-Windows.txt`) and can be passed on as it is. The macOS builds are only ad-hoc signed; distributing them through the App Store or without the quarantine step requires an Apple Developer ID and notarization.

Publishing a GitHub Release with a version tag such as `v1.1.0` builds both packages again and attaches them to the release, with `RELEASE_NOTES.md` as description.

**Offline tests (optional):** `cmake -S . -B build -DHG_BUILD_TESTS=ON && cmake --build build --target HeisenBoxTest`, then run `HeisenBoxTest`. It checks pass-through, the grain cloud, scale quantisation, all presets, parameter fuzzing, state save/restore, morph, undo/redo, dice locks, the mod matrix, the sequencer and MIDI, and renders every preset as a WAV file into `test-output/`.

## Renaming
Product name, manufacturer, bundle ID, plugin codes and the version are at the top of `CMakeLists.txt`. Raise the version whenever the manufacturer or product name changes, otherwise hosts keep showing the cached name. The product name in the GUI is drawn by `drawProductName` in `Source/UI.cpp`; the layout lives in `Source/PluginEditor.cpp` (`layoutRoot`).

## Disclaimer
heisenBOX is inspired by the Heizenbox (SXP). It is an independent project, is not affiliated with SXP and contains no code from the original.

## Licenses
- heisenBOX: **GNU AGPL-3.0** (open source, intended as a non-commercial project)
- JUCE 8: AGPLv3
- clap-juce-extensions: MIT
- Barlow Semi Condensed font: SIL Open Font License (`Resources/Barlow-OFL.txt`)
- VST is a trademark of Steinberg Media Technologies GmbH
