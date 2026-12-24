// SPDX-License-Identifier: MIT
#include "tk/ui/tokens.h"

#include <QString>

#include <algorithm>
#include <cmath>

namespace tk::ui {

namespace {

QColor hex(const char* value)
{
    return QColor::fromString(QLatin1StringView(value));
}

QColor tint(const QColor& colour, double alpha)
{
    QColor c = colour;
    c.setAlphaF(static_cast<float>(alpha));
    return c;
}

double luminance(const QColor& c)
{
    const auto channel = [](int v) {
        const double s = v / 255.0;
        return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return (0.2126 * channel(c.red())) + (0.7152 * channel(c.green())) + (0.0722 * channel(c.blue()));
}

const QColor kWhite(255, 255, 255);
const QColor kBlack(0, 0, 0);
const QColor kInk(0x0E, 0x10, 0x12);
constexpr double kTextTarget = 4.5;

void setSurfaces(Tokens& t, bool dark)
{
    if (dark) {
        t.bg = hex("#17191C");
        t.bar = hex("#101214");
        t.panel = hex("#1F2125");
        t.elevated = hex("#282B30");
        t.sunk = hex("#0D0E10");
        t.input = hex("#141618");
        t.border = hex("#2F333A");
        t.outline = hex("#727A87");
        t.track = hex("#3A3F47");
        t.text = hex("#ECEEF1");
        t.muted = hex("#A3AAB5");
        t.faint = hex("#8B94A0");
        t.focus = hex("#B4BAC4");
        t.hover = tint(t.text, 0.07);
        t.pressed = tint(t.text, 0.12);
        t.fill = tint(t.text, 0.09);
        t.success = hex("#5CCB84");
        t.warning = hex("#F0B24C");
        t.danger = hex("#FF7B7B");
        t.info = hex("#7FB0F0");
        t.dangerStrong = hex("#D63A45");
        t.successSoft = hex("#223A2C");
        t.warningSoft = hex("#3E3320");
        t.dangerSoft = hex("#45282B");
        t.infoSoft = hex("#25344A");
        t.scrim = tint(kBlack, 0.55);
        return;
    }
    t.bg = hex("#F3F4F6");
    t.bar = hex("#E9EBEF");
    t.panel = hex("#FFFFFF");
    t.elevated = hex("#FFFFFF");
    t.sunk = hex("#E4E6EB");
    t.input = hex("#FFFFFF");
    t.border = hex("#DDE0E6");
    t.outline = hex("#8A919D");
    t.track = hex("#D3D7DE");
    t.text = hex("#16181C");
    t.muted = hex("#555D6A");
    t.faint = hex("#5F6776");
    t.focus = hex("#4E5665");
    t.hover = tint(t.text, 0.06);
    t.pressed = tint(t.text, 0.11);
    t.fill = tint(t.text, 0.07);
    t.success = hex("#19753A");
    t.warning = hex("#9C5400");
    t.danger = hex("#C01C28");
    t.info = hex("#1F5FAE");
    t.dangerStrong = hex("#C01C28");
    t.successSoft = hex("#E3F0E7");
    t.warningSoft = hex("#F6ECDF");
    t.dangerSoft = hex("#F9E4E5");
    t.infoSoft = hex("#E4ECF6");
    t.scrim = tint(QColor(16, 18, 22), 0.36);
}

void setStage(Tokens& t, bool dark)
{
    if (dark) {
        t.bg = hex("#121212");
        t.bar = hex("#000000");
        t.panel = hex("#181818");
        t.elevated = hex("#282828");
        t.sunk = hex("#000000");
        t.input = hex("#242424");
        t.border = hex("#2A2A2A");
        t.outline = hex("#7A7A7A");
        t.text = hex("#FFFFFF");
        t.muted = hex("#B3B3B3");
        t.faint = hex("#8F8F8F");
        return;
    }
    t.bg = hex("#FFFFFF");
    t.bar = hex("#F3F3F3");
    t.panel = hex("#F5F5F5");
    t.sunk = hex("#E6E6E6");
    t.input = hex("#FFFFFF");
    t.border = hex("#E2E2E2");
    t.outline = hex("#7D7D7D");
    t.text = hex("#000000");
    t.muted = hex("#5F5F5F");
    t.faint = hex("#6A6A6A");
}

} // namespace

QColor mix(const QColor& a, const QColor& b, double t)
{
    const auto channel = [t](int from, int to) {
        return static_cast<int>(std::floor(from + ((to - from) * t) + 0.5));
    };
    return {channel(a.red(), b.red()), channel(a.green(), b.green()), channel(a.blue(), b.blue())};
}

QColor over(const QColor& tintColour, const QColor& surface)
{
    return mix(surface, QColor(tintColour.red(), tintColour.green(), tintColour.blue()),
               static_cast<double>(tintColour.alphaF()));
}

double contrast(const QColor& a, const QColor& b)
{
    const double x = luminance(a);
    const double y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

bool isRedBrand(const QColor& brand)
{
    constexpr int kDangerHue = 356;
    constexpr int kWithin = 30;
    if (brand.hsvSaturation() < 60) {
        return false;
    }
    const int apart = std::abs(brand.hsvHue() - kDangerHue) % 360;
    return std::min(apart, 360 - apart) <= kWithin;
}

AccentFamily deriveAccent(const Brand& brand, bool dark, Mood mood)
{
    const QColor panel = dark ? hex("#1F2125") : kWhite;
    AccentFamily f;
    f.accentSoft = mix(panel, brand.brand, dark ? 0.24 : 0.12);

    f.accent = dark && brand.brandOnDark ? *brand.brandOnDark : brand.brand;
    for (int i = 0; i < 40 && contrast(f.accent, f.accentSoft) < kTextTarget; ++i) {
        f.accent = mix(f.accent, dark ? kWhite : kBlack, 0.04);
    }

    f.accentStrong = brand.brand;
    for (int i = 0; i < 3 && contrast(f.accentStrong, kWhite) < kTextTarget; ++i) {
        f.accentStrong = mix(f.accentStrong, kBlack, 0.04);
    }
    f.accentText = kWhite;
    if (contrast(f.accentStrong, kWhite) < kTextTarget) {
        f.accentStrong = brand.brand;
        f.accentText = kInk;
    }
    if (mood == Mood::Stage) {
        f.accentStrong = dark ? f.accent : (brand.brandOnDark ? *brand.brandOnDark : mix(brand.brand, kWhite, 0.3));
        f.accentText = kInk;
    }
    if (brand.fill) {
        f.accentStrong = *brand.fill;
        f.accentText = contrast(kWhite, f.accentStrong) >= kTextTarget ? kWhite : kInk;
    }
    // The sums above hold for the app colours in use. A colour they do not hold for (nearly
    // black or nearly white, given without a dark variant) is moved until it can be read.
    if (contrast(f.accentText, f.accentStrong) < kTextTarget) {
        f.accentText = contrast(kWhite, f.accentStrong) >= contrast(kInk, f.accentStrong) ? kWhite : kInk;
        for (int i = 0; i < 40 && contrast(f.accentText, f.accentStrong) < kTextTarget; ++i) {
            f.accentStrong = mix(f.accentStrong, f.accentText == kWhite ? kBlack : kWhite, 0.04);
        }
    }
    const bool whiteText = f.accentText == kWhite;
    f.accentHover = mix(f.accentStrong, whiteText ? kBlack : kWhite, whiteText ? 0.12 : 0.2);
    f.accentPressed = mix(f.accentStrong, whiteText ? kBlack : kWhite, whiteText ? 0.22 : 0.32);
    return f;
}

Tokens tokensFor(const Brand& brand, Mood mood, bool dark)
{
    Tokens t;
    t.dark = dark;
    t.mood = mood;
    setSurfaces(t, dark);
    if (mood == Mood::Stage) {
        setStage(t, dark);
    }
    // Hairlines on what floats stand out as much as `border` does on the page.
    t.borderRaised = !dark ? t.border : mood == Mood::Stage ? hex("#3A3A3A") : hex("#3A3F47");
    // Refined light draws panels and sheets in the same white, so the side of a sheet takes
    // the page's grey; everywhere else the panel colour is already a step below the sheet.
    t.sheetSide = (mood == Mood::Refined && !dark) ? t.bg : t.panel;
    if (brand.redBrand.value_or(isRedBrand(brand.brand))) {
        t.danger = dark ? hex("#F07ACB") : hex("#A3196F");
        t.dangerSoft = dark ? hex("#44263A") : hex("#F8E3EF");
        t.dangerStrong = dark ? hex("#B5307F") : hex("#A3196F");
    }
    AccentFamily f = deriveAccent(brand, dark, mood);
    // Holds already for the app colours in use; an unusual colour is moved until it reads on
    // this mood's own surfaces too.
    const auto reads = [&t, &f] {
        return contrast(f.accent, t.panel) >= kTextTarget && contrast(f.accent, t.bg) >= kTextTarget;
    };
    for (int i = 0; i < 40 && !reads(); ++i) {
        f.accent = mix(f.accent, dark ? kWhite : kBlack, 0.04);
    }
    t.accent = f.accent;
    t.accentStrong = f.accentStrong;
    t.accentHover = f.accentHover;
    t.accentPressed = f.accentPressed;
    t.accentSoft = f.accentSoft;
    t.accentText = f.accentText;
    // A link also sits in note boxes: on their soft state colours and on the fill over a page
    // or a panel. It is moved, like the accent above, until it reads on each.
    t.link = f.accent;
    const QColor linkBacks[] = {t.panel,       t.bg,          over(t.fill, t.panel), over(t.fill, t.bg),
                                t.successSoft, t.warningSoft, t.dangerSoft,          t.infoSoft};
    const auto linkReads = [&t, &linkBacks] {
        return std::ranges::all_of(linkBacks, [&t](const QColor& back) { return contrast(t.link, back) >= kTextTarget; });
    };
    for (int i = 0; i < 40 && !linkReads(); ++i) {
        t.link = mix(t.link, dark ? kWhite : kBlack, 0.04);
    }
    t.fieldFill = mood == Mood::Stage ? mix(t.panel, t.text, 0.09) : t.input;
    // In dark the chosen segment is a lift over its own track, so it stands out the same on a page,
    // a panel, a sheet or a bar.
    t.segmentOn = dark ? tint(t.text, 0.22) : t.elevated;
    // On a chosen segment the Pro mark follows the label: its word in text, its edge strong enough
    // to keep 3:1 on the lifted piece.
    t.proEdgeOn = tint(t.text, 0.65);
    if (mood == Mood::Stage) {
        t.washTop = mix(t.bg, t.accentStrong, dark ? 0.26 : 0.14);
    }
    return t;
}

} // namespace tk::ui
