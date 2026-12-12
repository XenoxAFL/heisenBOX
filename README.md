# heisenBOX – Granular Buffer Effect

**Particular Sound** · VST3 / AU / Standalone · macOS (Universal) & Windows

Eine Open-Source-Hommage an den alten *Heizenbox*-Granulizer von SXP (2005), ein einfacher Granular-Effekt, der das Eingangssignal laufend in einen Puffer aufnimmt und in Scheiben (Grains) wieder abspielt. Nach jeder Wiederholung verschiebt sich der Loop-Punkt.

## Bedienung

| Bereich | Regler | Funktion |
|---|---|---|
| **Timing** | Free / Sync | Free: Grain-Länge in Samples (1–10000). Sync: Notenwerte (1/128 … 1 Takt). Grains und alle Modulatoren rasten dann am Host-Tempo ein |
| **Direction** | Fwd / Rev / Bounce / Random | Abspielrichtung der Grains. Bounce wechselt bei jedem Grain |
| **Filter** | Off / LP / BP / HP | Resonanzfilter auf dem Effektsignal |
| **Freeze** | Schalter | stoppt die Aufnahme, der Puffer wird „eingefroren“ und weiter granuliert |
| **Grain** | Length, Repeats, Offset | Grain-Länge, Wiederholungen pro Grain, Verschiebung des Loop-Punkts nach den Wiederholungen (in % der Grain-Länge) |
| **Playback** | Pitch, X-Fade, Buffer | Tonhöhe ±24 Halbtöne, Überblendung zwischen Grains (No-Click), Länge des Loop-Fensters |
| **Length Mod / Pitch Mod** | Depth, Rate | LFO auf Grain-Länge (±2 Oktaven) bzw. Tonhöhe |
| **Chaos** | Shuffle, Random | Shuffle: Grains starten an zufälligen Puffer-Positionen. Random: zufällige Länge/Pitch/Panorama pro Grain |
| **Gate** | Depth, Rate | rhythmisches Gate |
| **LFO** | Depth, Rate | moduliert die Filter-Cutoff (±4 Oktaven) |
| **Output** | Mix, Output | Dry/Wet und Ausgangspegel |

Doppelklick auf einen Regler setzt ihn auf den Standardwert zurück. MIDI-Learn läuft über die Automations-/Controller-Zuweisung der DAW (alle Parameter sind automatisierbar).

### Faustregeln (wie bei der Heizenbox)
- **Offset 100 %, Repeats 1, Pitch 0**: nahezu unverändertes Signal (3 Samples Latenz)
- **Repeats 2 / 4**: Timestretch auf ½ / ¼ Geschwindigkeit
- **Pitch ±12** bei Offset 100 %: granularer Pitch-Shift
- **Length 1, Repeats 4, Offset 400 %**: Downsampling (Sample & Hold)
- **Sync + 1/16, Repeats 4**: Stutter

### Presets
20 Werks-Presets in den Kategorien STUTTER, STRETCH, PITCH, LO-FI, RHYTHM, TEXTURE und OTHER. Eigene Presets speichert man über das Disketten-Symbol. Sie landen hier:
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

Fertige Plugins liegen in `build/HeisenBox_artefacts/Release/` (VST3, AU, Standalone).

**Installieren**
- macOS: `heisenBOX.vst3` → `~/Library/Audio/Plug-Ins/VST3/`, `heisenBOX.component` → `~/Library/Audio/Plug-Ins/Components/`
- Windows: `heisenBOX.vst3` → `C:\Program Files\Common Files\VST3\`

**Ohne eigenen Mac/PC-Build:** Das Projekt in ein GitHub-Repository legen. Der Workflow `.github/workflows/build.yml` baut dann automatisch macOS- und Windows-Versionen, prüft sie mit pluginval und stellt sie unter *Actions → Artifacts* zum Download bereit. Die Mac-Builds sind nur ad-hoc signiert. Für die Weitergabe an andere braucht es eine Apple Developer ID plus Notarisierung.

**Offline-Test (optional):** `cmake -S . -B build -DHG_BUILD_TESTS=ON && cmake --build build --target HeisenBoxTest` und dann `HeisenBoxTest` starten. Der Test prüft Pass-Through, alle Presets, Parameter-Fuzz und das Speichern/Laden des Zustands und rendert alle Presets als WAV nach `test-output/`.

## Umbenennen
Produktname, Hersteller, Bundle-ID und Plugin-Codes stehen oben in `CMakeLists.txt`. Der Schriftzug im GUI steht in `Source/PluginEditor.cpp` (`paintRoot`).

## Hinweis
heisenBOX ist von der Heizenbox (SXP) inspiriert. Es ist ein unabhängiges Projekt, steht in keiner Verbindung zu SXP und enthält keinen Code des Originals.

## Lizenzen
- JUCE 8 (AGPLv3 oder kommerzielle JUCE-Lizenz – für einen kommerziellen Closed-Source-Vertrieb wird eine JUCE-Lizenz benötigt)
- Montserrat-Schrift: SIL Open Font License (`Resources/Montserrat-OFL.txt`)
- VST ist eine Marke der Steinberg Media Technologies GmbH
