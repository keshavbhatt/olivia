// SPDX-License-Identifier: MIT
#pragma once

#include <QColor>

#include <optional>

namespace tk::ui {

/// The set of values an app is drawn with. An app has one mood, chosen once.
enum class Mood
{
    Refined, ///< calm, at home on the desktop: the default
    Stage,   ///< the media look: near-black page, heavy titles, pills
};

/// All an app gives: its one colour. The accent family is worked out from it.
struct Brand
{
    QColor brand;
    /// A lighter version for dark themes; worked out when not given.
    std::optional<QColor> brandOnDark;
    /// Whether errors move to magenta so they never look like the brand. Unset: decided from
    /// the brand's hue (within 30 degrees of the danger red).
    std::optional<bool> redBrand;
    /// The fill of main buttons and of what is on, when the mood's own is not the app's colour: a
    /// red that must stay red in Stage, say. Unset: worked out like the rest.
    std::optional<QColor> fill = std::nullopt;
};

struct AccentFamily
{
    QColor accent;        ///< the app colour as text or icon
    QColor accentStrong;  ///< fill of the main button, checked boxes, switches on
    QColor accentHover;
    QColor accentPressed;
    QColor accentSoft;    ///< background of a selected row, rail item, badge
    QColor accentText;    ///< text and icons on accentStrong
};

/// The colours of one mood in one theme for one brand.
struct Tokens
{
    QColor bg;
    QColor bar;
    QColor panel;
    QColor elevated;
    /// A list at the side of a sheet (the pages of Settings): one step below `elevated`.
    QColor sheetSide;
    QColor sunk;
    QColor input;
    QColor border;
    /// A hairline on what floats: sheets, menus, tooltips, toasts. In dark these are lighter than
    /// the page, and `border` would all but vanish on them.
    QColor borderRaised;
    QColor outline;
    QColor track;
    QColor scrim;

    QColor text;
    QColor muted;
    QColor faint;
    QColor focus;
    QColor link;

    QColor hover;   ///< see-through tints of text: one value works on every surface
    QColor pressed;
    QColor fill;

    QColor success;
    QColor warning;
    QColor danger;
    QColor info;
    QColor dangerStrong;
    QColor successSoft;
    QColor warningSoft;
    QColor dangerSoft;
    QColor infoSoft;

    QColor accent;
    QColor accentStrong;
    QColor accentHover;
    QColor accentPressed;
    QColor accentSoft;
    QColor accentText;

    QColor fieldFill;  ///< inside a field: input, or a filled pill in Stage
    QColor segmentOn;  ///< the raised piece of a segment box; in dark see-through, drawn over the track
    QColor proEdgeOn;  ///< the Pro mark's edge on a chosen segment, see-through over the piece
    QColor washTop;    ///< where the wash behind a page title starts; invalid without one
    bool dark = false;
    Mood mood = Mood::Refined;
};

/// Plain sRGB mixing of `a` toward `b` by `t` (0 to 1), each channel rounded.
[[nodiscard]] QColor mix(const QColor& a, const QColor& b, double t);
/// `tint` (a see-through colour) laid over the solid `surface`.
[[nodiscard]] QColor over(const QColor& tint, const QColor& surface);
/// The WCAG 2 contrast ratio of two solid colours, 1 to 21.
[[nodiscard]] double contrast(const QColor& a, const QColor& b);
[[nodiscard]] bool isRedBrand(const QColor& brand);
/// The accent family of `brand` for a theme and mood. Every member is checked for contrast as
/// it is made: text on the main button reaches 4.5:1, and so does accent on accentSoft.
[[nodiscard]] AccentFamily deriveAccent(const Brand& brand, bool dark, Mood mood);
/// Every token for a brand, mood and theme.
[[nodiscard]] Tokens tokensFor(const Brand& brand, Mood mood, bool dark);

} // namespace tk::ui
