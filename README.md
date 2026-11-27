# NumDrums

Past Tense Studios. VST3 instrument, no audio: numpad keys (0-9 and ".") -> MIDI out for a drum plugin.

- 11 keys, each with a note + octave dropdown (saved in presets).
- Each key is either **Hit** (note on while the key is down) or **Pattern** (a looping rhythm pattern at that
  key's note while the key is held), chosen per key in Edit mode.
- **Edit** button: while on, clicking a key opens its pattern panel instead of playing it.
- **Presets** button: simple preset browser (files in `Documents/Past Tense Studios/NumDrums/Presets`).
- Skins: key filmstrips and both window backgrounds are PNGs in `Assets/`, baked in at build time (see NOTES.md and `Source/Skin.h`).

## Get the .vst3 (no local build needed)
1. Repo > Actions tab > "Build VST3" > wait for the green check.
2. Download the artifact "NumDrums-VST3-Windows" and unzip it.
3. Close Studio One. Copy the NumDrums.vst3 FOLDER to `C:\Program Files\Common Files\VST3\` (admin prompt).
4. Studio One: rescan plugins, add NumDrums as an Instrument, route its MIDI out to your drum plugin.
