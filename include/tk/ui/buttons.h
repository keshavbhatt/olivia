// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QKeySequence>
#include <QList>
#include <QString>

#include <optional>

class QAbstractButton;
class QMenu;
class QPushButton;
class QToolButton;
class QWidget;

namespace tk::ui {

class StatusLine;

enum class Kind
{
    Default,     ///< every other action
    Primary,     ///< the one action the screen or sheet exists for; at most one visible at a time
    Flat,        ///< toolbars, Back, actions inside rows, Close
    Link,        ///< going somewhere
    Destructive, ///< only as the confirming button of a sheet that deletes for good
};

enum class Size
{
    Small,   ///< inside rows and panel sections
    Default,
    Large,   ///< the one main button at the foot of a tool
};

/// `text` for a button, whose "&" would otherwise mark a shortcut letter.
[[nodiscard]] QString buttonText(QString text);
/// A key as it is written on the keyboard: "Ctrl+P", "Enter", "Delete".
[[nodiscard]] QString keyText(const QKeySequence& key);
/// "Print (Ctrl+P)": an action's name and its key, as tooltips write it, shown as written
/// (plainTip).
[[nodiscard]] QString tipWithKey(const QString& name, const QKeySequence& key);

/// Keys written in portable text ("Ctrl+Shift+Z"), where '|' separates two keys that do the
/// same thing ("Enter|F2") and ';' the keys of two actions named in one line, such as "Zoom in,
/// zoom out" ("Ctrl++;Ctrl+-"). Every key sequence in `keys`.
[[nodiscard]] QList<QKeySequence> keySequences(const QString& keys);
/// Such `keys` as the desktop writes them: "Enter or F2", "Ctrl++, Ctrl+-".
[[nodiscard]] QString keysInWords(const QString& keys);
/// "Edit the line (Enter or F2)": an action's name and its keys written in portable text.
[[nodiscard]] QString tipWithKeys(const QString& name, const QString& keys);

/// A button with words: a verb, or verb and object, that says what happens. `icon` is a Lucide
/// name drawn before the words. The button grows to fit its label and never cuts it.
QPushButton* button(const QString& text, Kind kind = Kind::Default, Size size = Size::Default,
                    const QString& icon = {}, QWidget* parent = nullptr);
/// A button with an icon alone, for actions known by their icon (close, copy, search, more,
/// remove). The tooltip is required: it names the action, gives the accessible name, and shows
/// `key`, which is also set as the button's shortcut.
QToolButton* iconButton(const QString& icon, const QString& tooltip, const QKeySequence& key = {},
                        Kind kind = Kind::Flat, Size size = Size::Default, QWidget* parent = nullptr);
/// Changes the icon of a button, for one that shows a state (Save, then Saved). With a tone the icon
/// alone takes that colour; the words keep the button's.
void setButtonIcon(QAbstractButton* button, const QString& icon, std::optional<Tone> tone = {});
/// A chevron after the words of a button that opens a menu.
void setOpensMenu(QPushButton* button);
/// A button with a narrow second part that opens a menu of other ways to do the same thing:
/// "Copy text", and beside it the arrow to "Copy text with times". The main part does the usual
/// thing at a click; the two parts meet with square corners. The arrow's tooltip is required.
struct SplitButton
{
    QWidget* widget;   ///< both parts, to put in a layout
    QPushButton* main;
    QToolButton* more; ///< opens `menu` under itself, their right edges in line
    QMenu* menu;       ///< for the app to fill, with addMenuItem
};
SplitButton splitButton(const QString& text, const QString& icon, const QString& moreTooltip, Kind kind = Kind::Default,
                        Size size = Size::Default, QWidget* parent = nullptr);

/// The quiet Pro mark after the words of a control whose feature needs a paid plan.
void setProMark(QAbstractButton* button, bool shown);

/// The one main button of a screen or sheet, with the line that explains it when it is grey.
struct MainButton
{
    QPushButton* button;
    StatusLine* reason;
};
MainButton mainButton(const QString& text, QWidget* parent, Size size = Size::Default);
/// Greys the main button out and says why beside it; an empty reason makes it available again.
void setUnavailable(const MainButton& main, const QString& reason);
/// Shows a ring in place of the icon and `busyText` ("Saving...") in place of the label; the
/// button cannot be pressed again. An empty text ends it.
void setBusy(QAbstractButton* button, const QString& busyText);
/// Reserves room for `busyText`, so the button's width does not jump when it turns busy.
void setBusyWords(QAbstractButton* button, const QString& busyText);

} // namespace tk::ui
