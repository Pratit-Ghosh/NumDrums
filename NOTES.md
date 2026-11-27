# NumDrums: project notes

Handoff notes for continuing work in a new chat. Read this first, then the source files.

## What it is
A **JUCE C++ VST3 instrument** (no audio output, company "Past Tense Studios") that turns numpad keys
(0-9 and ".") into MIDI out for a drum plugin. It combines the HISE plugin "numkeys" (Hit mode) with the
JUCE proof of concept "PatternKeys" (Pattern mode). Tested in **Studio One**, MIDI out routed to a drum plugin.

## Behaviour (decisions made by the user)
- 11 keys (index 0-9 = digits, 10 = "."). Each has a note + octave dropdown (octave -2..8, midi = (oct+2)*12 + note).
  Defaults come from the user's numkeys screenshot.
- Each key is **Hit** (note on while the key is down, velocity 100) or **Pattern** (loops that key's pattern at that
  key's note while held), chosen per key in Edit mode. Several keys can sound at once.
- Pattern = 4 bars of exactly 1 beat. Per bar: on/off, subdivision 1-8, 8 note slots (on/off + velocity 1-127).
  A bar that is off is skipped (loop shortens); at least one bar stays on. Pattern restarts at key-down (not grid-locked),
  gate = 50% of a step, tempo from the host (120 BPM fallback). Note and mode are captured at key-down.
- Edit button: while on, clicking a key opens its pattern panel (key label, "Sends F#1" label, Hit|Pattern switch, Close)
  instead of playing it. The numpad keyboard still plays in Edit mode. In Hit mode the pattern rows are greyed out.
- Keyboard: matched by typed character ("0".."9", "."; top row or numpad), like the HISE version. Notes last while the
  physical key is held. Release = the OS says neither the top-row nor the numpad version of the key is down (checked on
  key-up events and 60x/s); if the OS couldn't confirm the key at press time, fall back to key-up events / 700 ms timeout.
  keyStateChanged returns true for our keys so JUCE doesn't forward them to the host.
  **Open bug (user report, 2026-11-27): holding a key stuttered / re-triggered under Studio One.** The first fix attempt
  is in; `Skin::showKeyDebug` (TEST BUILD, on) draws a key log at the bottom of the window to diagnose. Set it false when done.
- MIDI channel is fixed at 1. Incoming MIDI is ignored.
- Presets: Presets button opens a browser over the key grid. Files are `<name>.ndpreset` (the same XML as the host state)
  in `Documents/Past Tense Studios/NumDrums/Presets`. Overwrite/Delete need a second click (no pop-up windows in a DAW).
- All parameters are in the APVTS, so the DAW also saves them with the project. The pattern parameters (11 x 72) are
  non-automatable so they don't flood the host's parameter list (825 parameters in total).

## Skins
All layout numbers (key positions, sizes, spacing, button positions, preset panel) are in `Source/Skin.h`, in design
pixels at 720 x 620; everything scales with the window, which keeps a fixed aspect ratio so art isn't distorted.
- `Assets/numkey_0..9.png`, `numkey_period.png`: numpad keys, 2 frames top to bottom (up, pressed). Design size 90 x 90
  (`numkey_0.png` 210 x 90); the starter art is drawn at 2x. Any size works, the aspect ratio is kept.
- `Assets/btn_presets.png`, `btn_edit.png`: 3 frames (off, on, mouse-down), design size 100 x 38. Label and LED are in the art.
- `Assets/key_red|orange|yellow|white.png`: pattern keys, 4 frames (unused, off, on, running light).
- `Assets/bg_main.png` (the user's own 600x600 art), `bg_pattern.png`: window backgrounds, stretched to fill.
- No title / vertical bar on the numpad window: the right side is intentionally empty.
- Still drawn in code: note/octave dropdowns, velocity boxes, Hit|Pattern switch, tick boxes, preset panel.
- Numpad layout was measured from the user's HISE screenshot (scale 0.945): columns x = 32/152/272, rows y = 100/222/344/466.

## Code layout
```
CMakeLists.txt                 JUCE 8.0.8 via FetchContent; juce_add_plugin (IS_SYNTH, MIDI in+out, VST3 only);
                               juce_add_binary_data bakes Assets/*.png into the plugin
.github/workflows/build.yml    windows-latest build, uploads artifact NumDrums-VST3-Windows
Source/PluginProcessor.h/.cpp  parameters, per-key engine, key-event FIFO (UI -> audio thread), preset file helpers
Source/PluginEditor.h/.cpp     NumKey, LedButton, ModeSwitch, StepButton, VelocityBox, PresetPanel, PatternPanel, NumDrumsEditor
Source/Skin.h                  skin switches
Assets/*.png                   artwork
```
Parameter IDs: `k{0-10}Note|Oct|Mode`, `k{k}b{0-3}On|Sub`, `k{k}b{b}s{0-7}On|Vel` (helpers in `PluginProcessor.h`).
The editor sends key down/up to the processor with `keyEvent(key, down)` (lock-free `juce::AbstractFifo`); `processBlock`
drains it, so presses are never lost between blocks.

## Build and deploy workflow
1. Edit files in the GitHub repo (web upload or the pencil editor). Commit; "Build VST3" runs in the Actions tab.
2. Download artifact `NumDrums-VST3-Windows`, unzip, copy the `NumDrums.vst3` folder to
   `C:\Program Files\Common Files\VST3\` (admin prompt) with Studio One **closed**. Rescan.
3. If the build goes red, send the error text from the failed step.

## Verified / not verified
- Linux compile: clean, no warnings from our own code.
- Headless engine test (Linux): Hit note on/off, pattern timing at 120 BPM, Hit + Pattern together, stop on release,
  preset save/load round trip.
- Headless render of the editor to PNG (Linux): main window and pattern panel checked against the user's screenshot.
- NOT verified: mouse/keyboard behaviour, Studio One key forwarding, anything on Windows.

## Gotchas learned
- GitHub web upload drops/mangles dot-folders: create `.github/workflows/build.yml` with **Add file > Create new file**,
  typing the path with slashes.
- `BinaryData` symbols look like `BinaryData::numkey_0_png`.
- The sandbox build uses `-j2`; higher parallelism ran out of memory. Long builds must be started detached (`setsid nohup`).

## About the user (working style)
Pratit: musician and plugin developer, intermediate Java/Python but rusty, learning C++. Wants small testable steps,
complete files with exact placement, Java/Python analogies, and to be asked before design decisions are assumed.
Ask for build output before guessing at fixes.
