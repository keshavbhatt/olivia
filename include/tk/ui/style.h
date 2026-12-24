// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/tokens.h"

#include <QFont>
#include <QList>
#include <QMargins>
#include <QObject>
#include <QString>

#include <functional>
#include <optional>

class QApplication;
class QPainter;
class QRectF;
class QWidget;

namespace tk::ui {

enum class Role
{
    Display,    ///< the number that matters on a card
    Title,      ///< the title of the page, one per page
    Heading,    ///< card, section and sheet titles
    Body,
    BodyStrong, ///< the name in a two-line row, the main button
    Small,      ///< second lines, help, table headings, badges
    Label,      ///< the heading of a group of controls
    Mono,       ///< ids, codes, diagnostics
};

/// The colour a text or icon is drawn in, by name, so it follows a theme switch.
enum class Tone
{
    Text,
    Muted,
    Faint,
    Accent,
    AccentText,
    Link,
    Success,
    Warning,
    Danger,
    Info,
    White,
};

enum class Theme
{
    System,
    Light,
    Dark,
};

struct Config
{
    Brand brand;
    Mood mood = Mood::Refined;
    QString appName;
    /// Whether menus, tooltips and list popups float on a drop shadow, which needs windows with
    /// see-through parts. Unset: decided from the desktop; where it cannot show such windows
    /// they keep a plain hairline edge.
    std::optional<bool> popupShadows;
    /// Called when the user picks another theme or another size of text and controls on the
    /// Settings sheet's Appearance page, for the app to store the choice. The module keeps no
    /// settings of its own: at the next start the app hands the stored values to `setTheme`
    /// and `setTextSize`, after `init`.
    std::function<void(Theme)> storeTheme;
    std::function<void(qreal)> storeTextSize;
    /// Called with the finished tokens each time they are worked out (the start, a theme switch,
    /// setConfig), before anything is drawn with them: for an app whose whole window takes its
    /// colours from what it shows, such as a record's cover. The app keeps the contrast itself.
    /// `Tokens::dark` says which theme is meant. Unset: the module's own colours.
    std::function<void(Tokens&)> adjustTokens = {};
    /// The pages and the rail leave their background to the window behind them, for an app whose
    /// window paints one picture under all of it. The app then paints `Tokens::bg` and what is
    /// under the rail itself, and keeps the contrast.
    bool seeThroughPages = false;
    /// The open rail's width at the base text size; unset: 232.
    std::optional<int> railWidth = std::nullopt;
};

/// Sets the look up: Fusion under a thin style of our own, the palette, the style sheet, the
/// text sizes from the desktop's font, and the theme from the desktop's colour scheme, which it
/// then follows while the app runs. Call once, after QApplication is made and before any window.
void init(QApplication& app, const Config& config);
/// Follows the desktop (the default), or holds light or dark. Native dialogs follow too.
void setTheme(Theme theme);
[[nodiscard]] Theme theme();
[[nodiscard]] bool isDark();
/// The app's own "Size of text and controls": 1.0 (the desktop's size, the default), 1.1, 1.25
/// or 1.5. It multiplies the text scale, so text, spacing and every size grow together, at
/// once, in windows that are already open. Values outside 1.0 to 1.5 are brought into it.
void setTextSize(qreal size);
[[nodiscard]] qreal textSize();
/// The sizes the setting offers, smallest first.
[[nodiscard]] const QList<qreal>& textSizeChoices();
/// Changes the brand or the mood while the app runs (the gallery does; an app has one of each).
void setConfig(const Config& config);
[[nodiscard]] const Config& config();
[[nodiscard]] const Tokens& tokens();
[[nodiscard]] QColor color(Tone tone);

/// A part of a window with an accent of its own, such as a player in the colours of its song:
/// `scope` and every widget in it draw their accent, links and main buttons from `brand`, worked
/// out for the theme and mood in use as the app's own brand is. Everything else stays the app's.
/// An invalid `brand.brand` gives the app's accent back. Called again with a nearby colour on
/// every frame of an animation, it fades the part from one accent to the next.
void setScopedBrand(QWidget* scope, const Brand& brand);
/// The tokens `widget` draws with: the app's, with the accent of the nearest scope around it
/// (setScopedBrand). A part that paints itself asks with itself, so it follows its scope.
[[nodiscard]] const Tokens& tokens(const QWidget* widget);
[[nodiscard]] QColor color(Tone tone, const QWidget* widget);

/// Tells when the theme, the brand, the mood, the desktop's font or the app's size of text and
/// controls changed. Colours, fonts,
/// the gaps and margins of every layout and the fixed sizes of every part follow by themselves,
/// so a window need not be rebuilt. `scaleChanged` is for code that keeps a size of its own.
class StyleNotifier : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

Q_SIGNALS:
    void changed();
    void scaleChanged();
};
[[nodiscard]] StyleNotifier* notifier();

/// What the desktop's font size and the app's own size setting mean for text and layout.
struct TextScale
{
    qreal basePt; ///< body text: 10 pt times the scale, never under the desktop's size or 10 pt
    qreal k;      ///< the layout scale: max(desktop pt, 10) / 10 times the size, never over 1.6
};
[[nodiscard]] TextScale textScaleFor(qreal desktopPt, qreal size = 1.0);
/// The point size of `role` at a body size of `basePt`.
[[nodiscard]] qreal rolePointSize(Role role, qreal basePt, Mood mood);
/// The layout scale in use (1.0 on a 10 pt desktop).
[[nodiscard]] qreal textScale();
/// `px` at the layout scale, rounded to whole pixels.
[[nodiscard]] int scaled(qreal px);

/// Space between things, by how closely they belong together.
namespace gap {
[[nodiscard]] int tight();    ///< rows of one list
[[nodiscard]] int small();    ///< a label and its field; a title and its second line
[[nodiscard]] int related();  ///< an icon and its words; buttons in a row
[[nodiscard]] int items();    ///< a picture and its text; the parts of a row
[[nodiscard]] int groups();   ///< rows of a form; the parts of a card or sheet
[[nodiscard]] int sections(); ///< sections of a page or panel
} // namespace gap

/// Space between an edge and what is inside it.
namespace pad {
[[nodiscard]] int list();    ///< a list card's edge to its rows
[[nodiscard]] int row();     ///< inside a row or menu item, left and right
[[nodiscard]] int control(); ///< inside a button, left and right
[[nodiscard]] int card();
[[nodiscard]] int panel(); ///< a pane of a split view, a side panel
[[nodiscard]] int sheet();
[[nodiscard]] int page();
} // namespace pad

namespace size {
[[nodiscard]] int control();      ///< 32
[[nodiscard]] int controlSmall(); ///< 26, inside rows and panel sections
[[nodiscard]] int controlLarge(); ///< 40, the one main button at the foot of a tool
[[nodiscard]] int row();          ///< 40
[[nodiscard]] int icon();         ///< 16, beside words
[[nodiscard]] int iconNav();      ///< 18, in the rail
[[nodiscard]] int iconMedium();   ///< 20, icon-only toolbar buttons
[[nodiscard]] int iconLarge();    ///< 28, empty states and tiles
[[nodiscard]] int railOpen();
[[nodiscard]] int railFolded();
[[nodiscard]] int sheetSmall();
[[nodiscard]] int sheetMedium();
[[nodiscard]] int sheetLarge();
} // namespace size

/// Corners, in pixels. They do not scale with the text.
namespace radius {
inline constexpr int xs = 4;
inline constexpr int control = 8;
inline constexpr int sheet = 16;
[[nodiscard]] int card();
/// A button or field `height` px tall: 8, or half the height where the mood draws pills.
[[nodiscard]] qreal button(int height);
[[nodiscard]] qreal field(int height);
} // namespace radius

[[nodiscard]] QFont font(Role role);
/// `font` with fixed-width digits, for numbers that are compared or change in place.
[[nodiscard]] QFont numeric(QFont font);
/// Gives `widget` the font of `role`; it follows a change of the desktop's font.
/// Draws a label of a role in the weight of a heading ("Best to watch now" above a name).
void setStrong(QWidget* widget, bool strong = true);
void setRole(QWidget* widget, Role role);
/// Draws a label's text in `tone`.
void setTone(QWidget* widget, Tone tone);

/// Whether `widget` should show that it has the focus: only when the focus came from the
/// keyboard (Tab, a shortcut), not from a click.
[[nodiscard]] bool showsFocusRing(const QWidget* widget);
/// The reason to give a part the keyboard on the user's behalf: one that shows the ring when
/// the keyboard was used last (Qt::ShortcutFocusReason), else Qt::OtherFocusReason. For a part
/// that takes the keyboard after the one that had it went away.
[[nodiscard]] Qt::FocusReason focusReasonNow();
/// Draws the keyboard focus ring around `widget` whether it has the focus or not: for a gallery
/// of states.
void pinFocusRing(QWidget* widget);
/// Holds every turning ring and slide still (grabs and tests), or lets them move again.
void setAnimationsOff(bool off);
/// `ms`, or 0 when the desktop has animations turned off.
[[nodiscard]] int duration(int ms);
/// A window title with the app's name after it, joined with a plain hyphen.
[[nodiscard]] QString titleWithApp(const QString& title);

/// The soft shadow of a floating part (a sheet, a toast) around `box`.
void paintShadow(QPainter* painter, const QRectF& box, qreal corner);
/// The room that shadow needs around the box: more below than above, since it falls downwards.
[[nodiscard]] QMargins shadowMargins();
/// How far the shadow reaches at the sides.
[[nodiscard]] int shadowReach();
/// The wash behind a page title in the Stage mood; nothing in Refined.
void paintWash(QPainter* painter, const QWidget* page);

} // namespace tk::ui
