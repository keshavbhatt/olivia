#pragma once

class QScrollArea;

namespace olivia::ui {

/// The scroll bar of `area` shows while it scrolls or the pointer is on it, and fades away after.
/// Its room stays, so nothing moves.
void quietBar(QScrollArea* area);

} // namespace olivia::ui
