#pragma once

class QLayout;
class QScrollArea;
class QWidget;

namespace olivia::ui {

/// `page` in an area that scrolls up and down when the window is too low for it. A list's
/// `column` keeps the page's margin at the right, with and without the scroll bar.
[[nodiscard]] QScrollArea* scrolled(QWidget* page, QLayout* column = nullptr);

} // namespace olivia::ui
