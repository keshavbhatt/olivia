#pragma once

#include "tk/ui/tokens.h"

namespace olivia::ui {

/// What the window's colours are made from: a record's main hue and saturation, and its second
/// hue for what stands out (hues 0 to 360, saturation 0 to 100).
struct Dyestuff
{
    double hue;
    double saturation;
    double second;

    friend bool operator==(const Dyestuff&, const Dyestuff&) = default;
};

/// Olivia's own violet and gold: with nothing playing, or with cover colours turned off.
inline constexpr Dyestuff kOwnColours{.hue = 264, .saturation = 52, .second = 48};

/// Colours `t` from `stuff`, for the theme `t.dark` names; `black` gives a dark window a black
/// page. Surfaces have a ceiling of luminance (in light a floor), since a yellow is far brighter
/// than a blue of the same lightness; each ink then steps away from the surfaces until it reads
/// on all of them (WCAG AA), whatever the hue.
void dye(tk::ui::Tokens& t, const Dyestuff& stuff, bool black = false);

/// The colours of a mood's tile: a run from one to the other, dark enough for its light words.
struct MoodColours
{
    QColor from;
    QColor to;
    QColor ink;
};
[[nodiscard]] MoodColours moodColours(double hue);

} // namespace olivia::ui
