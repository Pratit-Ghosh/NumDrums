#pragma once

//==============================================================================
// Skin settings: the layout of the main window, in "design pixels".
//
// The window is Skin::defaultWidth x Skin::defaultHeight. All the numbers below are in those
// pixels; when the window is resized everything scales together (the window keeps this aspect
// ratio so your artwork is never distorted).
//
// Artwork lives in Assets/ (replace the PNGs and rebuild):
//   bg_main.png        background of the numpad window (stretched to fill the window)
//   bg_pattern.png     background of the pattern panel (stretched to fill the window)
//   numkey_0..9.png    numpad keys, 2 frames top to bottom: up, pressed.  Draw them at 90 x 90
//   numkey_period.png  (or twice that size for sharper art); numkey_0.png is 210 x 90.
//   btn_presets.png    Presets / Edit buttons, 3 frames top to bottom: off, on, mouse-down.
//   btn_edit.png       Draw them at 100 x 38 per frame (or twice that).
//   key_*.png          pattern keys, 4 frames: unused, note off, note on, running light
//==============================================================================
namespace Skin
{
    constexpr int defaultWidth  = 720;
    constexpr int defaultHeight = 620;

    // ---- numpad keys ----
    constexpr int keyW      = 90;
    constexpr int keyH      = 90;
    constexpr int wideKeyW  = 210;      // the "0" key
    constexpr int gridX     = 32;       // left edge of column 1 (7, 4, 1, 0)
    constexpr int gridY     = 100;      // top edge of row 1 (7, 8, 9)
    constexpr int pitchX    = 120;      // distance from one column's left edge to the next
    constexpr int pitchY    = 122;      // distance from one row's top edge to the next

    // ---- note / octave dropdowns under each key ----
    constexpr int comboGap  = 4;        // space between the key and its dropdowns
    constexpr int comboH    = 22;

    // ---- Presets and Edit buttons ----
    constexpr int buttonX   = 19;
    constexpr int buttonY   = 20;
    constexpr int buttonW   = 100;
    constexpr int buttonH   = 38;
    constexpr int buttonGap = 8;

    // ---- preset browser (covers the key grid while the Presets button is on) ----
    constexpr int presetX = 19, presetY = 70, presetW = 682, presetH = 520;

    // ---- pattern panel decorations drawn in code; switch off if painted into bg_pattern.png ----
    constexpr bool drawPatternStripe = true;   // 4-colour bar under the header
    constexpr bool drawPatternRows   = true;   // dark rounded plate behind each bar row

    // ---- TEST BUILD ONLY: shows a one-line key log at the bottom of the numpad window ----
    constexpr bool showKeyDebug = false;
}
