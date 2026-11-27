#pragma once

//==============================================================================
// Skin switches. The artwork itself lives in Assets/ (swap the PNGs and rebuild).
//
//   Assets/bg_main.png     background of the numpad window
//   Assets/bg_pattern.png  background of the pattern panel
//
// Both backgrounds are stretched to fill the window, and the window keeps a fixed
// aspect ratio (defaultWidth : defaultHeight) so your artwork is never distorted.
// Draw them at that ratio, e.g. 760 x 620, or any larger size with the same ratio.
//
// If you paint something into a background yourself (the title, the row plates...),
// switch the matching code-drawn decoration off here so it isn't drawn twice.
//==============================================================================
namespace Skin
{
    constexpr int defaultWidth  = 760;
    constexpr int defaultHeight = 620;

    constexpr bool drawTitle          = true;   // vertical "NUMDRUMS" text on the numpad window
    constexpr bool drawTitleStripe    = true;   // 4-colour bar beside it
    constexpr bool drawPatternStripe  = true;   // 4-colour bar under the pattern panel header
    constexpr bool drawPatternRows    = true;   // the dark rounded plate behind each bar row
}
