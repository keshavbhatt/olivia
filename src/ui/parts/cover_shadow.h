#pragma once

class QPainter;
class QRect;

namespace olivia::ui {

/// The wide, soft shadow under the large cover; it grows with the cover.
void paintCoverShadow(QPainter& painter, const QRect& cover);

} // namespace olivia::ui
