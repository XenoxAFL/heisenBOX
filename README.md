# heisenBOX – Granular Buffer Effect

**Particular Sound** · VST3 / AU / CLAP / Standalone · macOS (Universal) & Windows

Eine Open-Source-Hommage an den alten *Heizenbox*-Granulizer von SXP (2005), ein einfacher Granular-Effekt, der das Eingangssignal laufend in einen Puffer aufnimmt und in Scheiben (Grains) wieder abspielt. Nach jeder Wiederholung verschiebt sich der Loop-Punkt.

## Funktionen

### Grain-Engine (wie bei der Heizenbox)
| Bereich | Regler | Funktion |
|---|---|---|
| **Timing** | Free / Sync | Free: Grain-Länge in Samples (1–10000). Sync: Notenwerte (1/128 … 1 Takt). Grains und Modulatoren rasten dann am Host-Tempo ein |
| **Direction** | Fwd / Rev / Bounce / Rnd | Abspielrichtung der Grains. Bounce wechselt bei jedem Grain |
| **Shape** | Smooth / Perc / Swell / Square | Hüllkurve der Grains |
| **Filter** | Off / LP / BP / HP | Resonanzfilter auf dem Effektsignal |
| **Freeze** | Schalter | stoppt die Aufnahme, der Puffer wird „eingefroren“ und weiter granuliert |
| **Grain** | Length, Repeats, Offset | Grain-Länge, Wiederholungen pro Grain, Verschiebung des Loop-Punkts danach (in % des Grain-Abstands) |
| **Playback** | X-Fade, Buffer, Transient | Überblendung (No-Click), Länge des Loop-Fensters, Neustart der Grains bei jedem Schlag im Eingang |
| **Pitch & Chaos** | Pitch, Random, Shuffle, Scale | Tonhöhe ±24 Halbtöne, Zufall bei Länge/Pitch, zufällige Puffer-Positionen. *Scale* rastet alle Tonhöhen auf Chromatisch, Dur, Moll, Pentatonik, Quinten oder Oktaven ein |
| **Cloud** | Density, Spray, Width | bis zu 16 überlappende Grain-Ströme, zufälliger Startversatz, Stereo-Verteilung |
| **Space** | Feedback, Diffusion | Rückkopplung in den Puffer, Allpass-Diffusion für flächige Klänge |
| **Output** | Mix, Output | Dry/Wet und Ausgangspegel |

### Modern
- **Interaktive Buffer-Ansicht:** Die Grains erscheinen als Partikel (Position im Puffer, Stereo-Lage, Hüllkurve). Ein Klick oder Ziehen in die Wellenform setzt die Abspielposition (Scrubbing). Der Punkt neben „BUFFER“ blinkt bei erkannten Transienten.
- **Morph A ↔ B:** Mit „→ B“ wird der aktuelle Klang als B gespeichert. Der Morph-Regler blendet stufenlos von A (aktuelle Regler) nach B und ist automatisierbar. „A ⇄ B“ tauscht beide Klänge zum Vergleichen.
- **Würfel:** erzeugt einen zufälligen, musikalisch sinnvollen Klang. Ein Rechtsklick auf einen Knob sperrt ihn für den Würfel (Schloss-Symbol).
- **Undo/Redo:** Pfeile oben in der Buffer-Ansicht oder Ctrl/Cmd+Z bzw. Ctrl/Cmd+Shift+Z
- **Unterer Bereich mit drei Tabs:**
  - *Modulation:* Length Mod, Pitch Mod, Gate, Filter und Filter-LFO
  - *Matrix:* LFO 1, LFO 2 (Sine/Tri/Saw/Square/S&H), Envelope-Follower und Random. Das orange Symbol einer Quelle per Drag & Drop auf einen Knob ziehen. Es gibt 8 Slots mit bipolarer Stärke. Modulierte Knobs zeigen einen weißen Ring.
  - *Sequencer:* 16-Step-Stutter-Sequenzer mit den Spuren Trig, Repeat, Pitch und Reverse, Rate 1/32–1/4 und 4–16 Steps. Auf inaktiven Steps läuft das trockene Signal. Das Muster wird mit dem Projekt und den Presets gespeichert.
- **MIDI-Modus** (Sequencer-Tab):
  - *Gate:* Der Effekt ist nur hörbar, solange eine Taste gedrückt ist. Jeder Anschlag startet die Grains neu.
  - *Pitch:* wie Gate, zusätzlich transponiert die Note relativ zu C3.
  - *Freeze:* Eine gehaltene Taste friert den Puffer ein.
  - In der DAW die MIDI-Spur auf heisenBOX routen. In Logic wird es als „MIDI-gesteuerter Effekt“ eingesetzt.

Doppelklick auf einen Regler setzt ihn auf den Standardwert zurück. MIDI-Learn läuft über die Controller-Zuweisung der DAW, alle Parameter sind automatisierbar.

### Faustregeln (wie bei der Heizenbox)
- **Offset 100 %, Repeats 1, Pitch 0**: nahezu unverändertes Signal (3 Samples Latenz)
- **Repeats 2 / 4**: Timestretch auf ½ / ¼ Geschwindigkeit
- **Pitch ±12** bei Offset 100 %: granularer Pitch-Shift
- **Length 1, Repeats 4, Offset 400 %**: Downsampling (Sample & Hold)
- **Sync + 1/16, Repeats 4**: Stutter

### Presets
31 Werks-Presets in den Kategorien CLOUD, STUTTER, STRETCH, PITCH, LO-FI, RHYTHM, TEXTURE und OTHER. Eigene Presets speichert man über das Disketten-Symbol. Sie landen hier:
- macOS: `~/Library/Application Support/Particular Sound/heisenBOX/Presets`
- Windows: `%APPDATA%\Particular Sound\heisenBOX\Presets`

## Bauen

Voraussetzungen: CMake ≥ 3.22, Xcode (macOS) bzw. Visual Studio 2022 (Windows). JUCE 8 wird automatisch geladen.

```bash
# macOS (Universal Binary)
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release

# Windows
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Fertige Plugins liegen in `build/HeisenBox_artefacts/Release/` (VST3, AU, CLAP, Standalone).

**Installieren**
- macOS: `heisenBOX.vst3` → `~/Library/Audio/Plug-Ins/VST3/`, `heisenBOX.component` → `~/Library/Audio/Plug-Ins/Components/`
- macOS: `heisenBOX.clap` → `~/Library/Audio/Plug-Ins/CLAP/`
- Windows: `heisenBOX.vst3` → `C:\Program Files\Common Files\VST3\`, `heisenBOX.clap` → `C:\Program Files\Common Files\CLAP\`

**Ohne eigenen Mac/PC-Build:** Das Projekt in ein GitHub-Repository legen. Der Workflow `.github/workflows/build.yml` baut dann automatisch macOS- und Windows-Versionen, prüft sie mit pluginval und stellt sie unter *Actions → Artifacts* zum Download bereit. Die Mac-Builds sind nur ad-hoc signiert. Für die Weitergabe an andere braucht es eine Apple Developer ID plus Notarisierung.

**Offline-Test (optional):** `cmake -S . -B build -DHG_BUILD_TESTS=ON && cmake --build build --target HeisenBoxTest` und dann `HeisenBoxTest` starten. Der Test prüft Pass-Through, Grain-Wolke, Scale, alle Presets, Parameter-Fuzz, Zustand, Morph, Undo/Redo, Würfel-Locks, Mod-Matrix, Sequencer und MIDI und rendert alle Presets als WAV nach `test-output/`.

## Umbenennen
Produktname, Hersteller, Bundle-ID und Plugin-Codes stehen oben in `CMakeLists.txt`. Der Schriftzug im GUI steht in `Source/PluginEditor.cpp` (`paintRoot`).

## Hinweis
heisenBOX ist von der Heizenbox (SXP) inspiriert. Es ist ein unabhängiges Projekt, steht in keiner Verbindung zu SXP und enthält keinen Code des Originals.

## Lizenzen
- heisenBOX: **GNU AGPL-3.0** (Open Source, nicht-kommerziell gedacht)
- JUCE 8: AGPLv3
- clap-juce-extensions: MIT
- Montserrat-Schrift: SIL Open Font License (`Resources/Montserrat-OFL.txt`)
- VST ist eine Marke der Steinberg Media Technologies GmbH
