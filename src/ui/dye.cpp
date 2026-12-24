#include "ui/dye.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace olivia::ui {

using tk::ui::contrast;
using tk::ui::Tokens;

namespace {

constexpr double kTextContrast = 4.5;
constexpr double kEdgeContrast = 3.0;

struct Rgb
{
    double r;
    double g;
    double b;
};

/// Hue 0 to 360, saturation and lightness 0 to 100.
struct Hsl
{
    double h;
    double s;
    double l;
};

Rgb toRgb(const Hsl& c)
{
    constexpr double kTurn = 12.0;
    const double s = c.s / 100;
    const double l = c.l / 100;
    const double a = s * std::min(l, 1 - l);
    const auto channel = [&](double n) {
        const double k = std::fmod(n + (c.h / 30), kTurn);
        return l - (a * std::max(-1.0, std::min({k - 3, 9 - k, 1.0})));
    };
    return {.r = channel(0), .g = channel(8), .b = channel(4)};
}

QColor toColor(const Hsl& c)
{
    const Rgb rgb = toRgb(c);
    const auto whole = [](double v) {
        return static_cast<int>(std::floor((std::clamp(v, 0.0, 1.0) * 255) + 0.5));
    };
    return {whole(rgb.r), whole(rgb.g), whole(rgb.b)};
}

double luminance(const Rgb& c)
{
    const auto linear = [](double v) {
        return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return (0.2126 * linear(c.r)) + (0.7152 * linear(c.g)) + (0.0722 * linear(c.b));
}

struct Surface
{
    QColor Tokens::* token;
    double share;     ///< of the record's saturation
    double lightness; ///< where it starts
    double limit;     ///< of luminance: a ceiling in dark, a floor in light
};

constexpr std::array kDarkSurfaces{
    Surface{.token = &Tokens::bg, .share = .85, .lightness = 14, .limit = .03},
    Surface{.token = &Tokens::bar, .share = .95, .lightness = 9, .limit = .013},
    Surface{.token = &Tokens::panel, .share = .7, .lightness = 20, .limit = .05},
    Surface{.token = &Tokens::sheetSide, .share = .7, .lightness = 16, .limit = .035},
    Surface{.token = &Tokens::elevated, .share = .62, .lightness = 22, .limit = .058},
    Surface{.token = &Tokens::sunk, .share = 1, .lightness = 7, .limit = .01},
    Surface{.token = &Tokens::input, .share = .7, .lightness = 15, .limit = .035},
    Surface{.token = &Tokens::accentSoft, .share = .55, .lightness = 27, .limit = .08},
};

constexpr std::array kLightSurfaces{
    Surface{.token = &Tokens::bg, .share = .9, .lightness = 92, .limit = .74},
    Surface{.token = &Tokens::bar, .share = .85, .lightness = 86, .limit = .64},
    Surface{.token = &Tokens::panel, .share = 1, .lightness = 96, .limit = .84},
    Surface{.token = &Tokens::sheetSide, .share = 1, .lightness = 94, .limit = .8},
    Surface{.token = &Tokens::elevated, .share = 1, .lightness = 98, .limit = .9},
    Surface{.token = &Tokens::sunk, .share = 1, .lightness = 82, .limit = .55},
    Surface{.token = &Tokens::input, .share = 1, .lightness = 98, .limit = .9},
    Surface{.token = &Tokens::accentSoft, .share = .8, .lightness = 81, .limit = .56},
};

struct Ink
{
    QColor Tokens::* token;
    Hsl colour;
    double contrast;
};

using Inks = std::array<Ink, 7>;

Hsl lightAccent(const Dyestuff& d)
{
    const double s = d.saturation > 0 ? std::clamp(d.saturation * 1.3, 40.0, 74.0) : 0;
    return {.h = d.hue, .s = s, .l = 23};
}

Inks inksFor(const Dyestuff& d, bool dark)
{
    const double h = d.hue;
    const double s = d.saturation;
    if (dark) {
        return {{{&Tokens::muted, {h, s * .5, 82}, kTextContrast},
                 {&Tokens::faint, {h, std::min(22.0, s), 76}, kTextContrast},
                 {&Tokens::outline, {h, std::min(24.0, s), 62}, kEdgeContrast},
                 {&Tokens::accent, {d.second, 90, 78}, kTextContrast},
                 {&Tokens::danger, {4, 100, 84}, kTextContrast},
                 {&Tokens::warning, {36, 100, 77}, kTextContrast},
                 {&Tokens::success, {141, 65, 79}, kTextContrast}}};
    }
    return {{{&Tokens::muted, {h, std::min(36.0, s), 24}, kTextContrast},
             {&Tokens::faint, {h, std::min(30.0, s), 28}, kTextContrast},
             {&Tokens::outline, {h, std::min(25.0, s), 42}, kEdgeContrast},
             {&Tokens::accent, lightAccent(d), kTextContrast},
             {&Tokens::danger, {356, 80, 31}, kTextContrast},
             {&Tokens::warning, {34, 100, 20}, kTextContrast},
             {&Tokens::success, {143, 68, 17}, kTextContrast}}};
}

void setSurfaces(Tokens& t, const Dyestuff& d, bool black)
{
    for (const Surface& surface : t.dark ? kDarkSurfaces : kLightSurfaces) {
        Hsl c{.h = d.hue, .s = d.saturation * surface.share, .l = surface.lightness};
        if (t.dark) {
            while (luminance(toRgb(c)) > surface.limit && c.l > 2) {
                c.l -= .5;
            }
        } else {
            while (luminance(toRgb(c)) < surface.limit && c.l < 99) {
                c.l += .5;
            }
        }
        t.*surface.token = toColor(c);
    }
    if (black && t.dark) {
        t.bg = QColor(0, 0, 0);
        t.bar = t.bg;
    }
}

void setInks(Tokens& t, const Dyestuff& d)
{
    const std::array under{t.bg, t.bar, t.panel, t.sheetSide, t.elevated, t.input, t.accentSoft};
    const double step = t.dark ? 1 : -1;
    for (const Ink& ink : inksFor(d, t.dark)) {
        Hsl c = ink.colour;
        const auto reads = [&] {
            const QColor colour = toColor(c);
            return std::ranges::all_of(under,
                                       [&](const QColor& s) { return contrast(colour, s) >= ink.contrast; });
        };
        while (!reads() && c.l > 0 && c.l < 100) {
            c.l += step;
        }
        t.*ink.token = toColor(c);
    }
    t.text =
        t.dark ? QColor(255, 255, 255) : toColor({.h = d.hue, .s = std::min(60.0, d.saturation), .l = 9});
    t.focus = t.text;
    t.accentText = t.dark ? QColor(0x10, 0x10, 0x10) : QColor(255, 255, 255);
}

/// The main button in its three states: its words read on each.
void setButton(Tokens& t, const Dyestuff& d)
{
    const Hsl base = t.dark ? Hsl{.h = d.second, .s = 90, .l = 76} : lightAccent(d);
    const auto fill = [&](double shift) {
        Hsl c = base;
        c.l += shift;
        while (contrast(toColor(c), t.accentText) < kTextContrast && c.l > 1 && c.l < 99) {
            c.l += t.dark ? 1 : -1;
        }
        return toColor(c);
    };
    t.accentStrong = fill(t.dark ? 0 : 3);
    t.accentHover = fill(t.dark ? 6 : -2);
    t.accentPressed = fill(t.dark ? -8 : -7);
}

QColor seeThrough(QColor colour, double alpha)
{
    colour.setAlphaF(static_cast<float>(alpha));
    return colour;
}

/// What the module works out from the colours above: worked out again from the dyed ones.
void setDerived(Tokens& t, const Dyestuff& d)
{
    const auto line = [&d](double most, double lightness) {
        return toColor({.h = d.hue, .s = std::min(most, d.saturation), .l = lightness});
    };
    t.border = t.dark ? line(30, 27) : line(34, 78);
    t.borderRaised = t.dark ? line(28, 36) : line(30, 84);
    t.track = t.dark ? line(26, 38) : line(26, 70);
    t.link = t.accent;
    t.hover = seeThrough(t.text, t.dark ? 0.07 : 0.06);
    t.pressed = seeThrough(t.text, t.dark ? 0.12 : 0.11);
    t.fill = seeThrough(t.text, t.dark ? 0.09 : 0.07);
    t.fieldFill = tk::ui::mix(t.panel, t.text, 0.09);
    t.segmentOn = t.dark ? seeThrough(t.text, 0.22) : t.elevated;
    t.proEdgeOn = seeThrough(t.text, 0.65);
    t.washTop = QColor();
}

} // namespace

void dye(Tokens& t, const Dyestuff& stuff, bool black)
{
    setSurfaces(t, stuff, black);
    setInks(t, stuff);
    setButton(t, stuff);
    setDerived(t, stuff);
}

MoodColours moodColours(double hue)
{
    constexpr double kFullTurn = 360;
    constexpr double kTurnTo = 34;
    const QColor ink(255, 255, 255);
    Hsl from{.h = std::fmod(hue, kFullTurn), .s = 55, .l = 36};
    while (contrast(ink, toColor(from)) < kTextContrast) {
        --from.l;
    }
    const Hsl to{.h = std::fmod(hue + kTurnTo, kFullTurn), .s = 55, .l = std::min(22.0, from.l)};
    return {.from = toColor(from), .to = toColor(to), .ink = ink};
}

} // namespace olivia::ui
