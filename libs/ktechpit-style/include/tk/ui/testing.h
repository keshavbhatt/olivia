// SPDX-License-Identifier: MIT
#pragma once

#include <QStringList>

class QWidget;

/// Guards an app's tests run on its own windows: each takes a shown window (or any part of
/// one) and returns one line per fault, empty when there is none.
namespace tk::ui::testing {

/// A visible, enabled button that nothing listens to, or that has no words, tooltip or
/// accessible name.
[[nodiscard]] QStringList deadButtons(const QWidget* root);
/// An icon-only button without a tooltip or an accessible name.
[[nodiscard]] QStringList iconButtonsWithoutTooltip(const QWidget* root);
/// A text field, text area or drop-down without an accessible name, or one in a Field whose
/// help, error or reason is shown but is not its accessible description.
[[nodiscard]] QStringList unnamedFields(const QWidget* root);
/// A disabled main button whose reason is empty or hidden.
[[nodiscard]] QStringList greyMainButtonsWithoutReason(const QWidget* root);
/// A label or button narrower than its text that is not an ElidedLabel, or an ElidedLabel that
/// is cut and has no tooltip.
[[nodiscard]] QStringList clippedText(const QWidget* root);
/// Two sibling parts whose rectangles intersect, or a part that lies outside its parent. A part
/// that is meant to lie over the others (an app's own floating list) has the property "floating".
[[nodiscard]] QStringList overlaps(const QWidget* root);
/// Two stacked list rows that touch.
[[nodiscard]] QStringList touchingNeighbours(const QWidget* root);
/// An icon beside words that is more than 1.5 px off the middle of their first line, or closer
/// to them than 6 px.
[[nodiscard]] QStringList iconsOffTheFirstLine(const QWidget* root);
/// A scroll area whose content is taller than it is and that shows no scroll bar.
[[nodiscard]] QStringList overflowWithoutBar(const QWidget* root);
/// A sheet whose Close button is hidden or has no name or tooltip, or a toast whose dismiss
/// button has none.
[[nodiscard]] QStringList overlaysWithoutClose(const QWidget* root);
/// A dialog window that is open, other than the system's own for files and printing: questions,
/// forms and messages belong in a sheet inside the window.
[[nodiscard]] QStringList dialogWindows();
/// A scroll bar whose handle cannot be grabbed on every pixel across its width, or that stops a
/// few pixels short of the window's edge: with the window maximized, the pointer pushed against
/// the screen's edge must land on the scroll bar.
[[nodiscard]] QStringList scrollBarsOffTheEdge(const QWidget* root);
/// Every guard above, each fault prefixed with its guard's name.
[[nodiscard]] QStringList allFaults(const QWidget* root);

} // namespace tk::ui::testing
