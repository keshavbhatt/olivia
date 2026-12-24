// SPDX-License-Identifier: MIT
#pragma once

#include "paint.h"

#include <QMargins>
#include <QString>

class QApplication;
class QMenu;
class QRect;
class QStyle;
class QWidget;

namespace tk::ui::internal {

[[nodiscard]] QStyle* createStyle();
[[nodiscard]] QString buildSheet();
void installFocusRing(QApplication& app);
/// Turns the busy rings and slides off (grabs and tests) or back on.
void setStill(bool still);
/// The last press was a key: focus given back now shows its ring, as Tab's does.
bool keyboardWasLast();
[[nodiscard]] bool isStill();
/// Whether what tells the user to wait stands still: only when the app says so, for grabs and tests.
/// It turns while the desktop has animations off, as it says that work goes on, and its words
/// alone would look like a hang.
[[nodiscard]] bool isWaitStill();

/// Whether this desktop can show a window with see-through parts.
[[nodiscard]] bool translucentPopups();
/// Decides once whether `popup` (hidden still) gets a shadow of its own, and sets it up for one.
bool liftPopup(QWidget* popup);
[[nodiscard]] bool isLifted(const QWidget* popup);
/// The room around a lifted popup's box; none for one that is not lifted.
[[nodiscard]] QMargins popupMargins(const QWidget* popup, paint::Lift lift);
/// On Wayland, tells the compositor that `shadow` around a lifted popup is not part of it, so it
/// places and flips the box itself: a list or menu with no room below opens right above its
/// field or point, not a shadow's height away. Call while the window is not yet shown, with its
/// geometry already holding the shadow's room or not yet: the geometry is kept as it is.
void shadowOnWayland(QWidget* popup, const QMargins& shadow);
/// Opens `menu` with its box right above `from` (in screen coordinates), right or left edges in line.
void openMenuOver(QMenu* menu, const QRect& from, bool rightEdges);
/// Moves a tooltip so its box, not its shadow, sits where Qt put the window.
void settleTip(QWidget* tip);
/// Brings every layout and fixed size made at the old text scale to the new one.
void rescaleLayouts(qreal from, qreal to);
/// Has every layout ask its parts for their sizes again.
void relayoutAll();

} // namespace tk::ui::internal
