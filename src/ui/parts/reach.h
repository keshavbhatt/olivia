#pragma once

#include <QStringList>

class QWidget;

namespace olivia::ui {

/// For the tests and the debug grabs: what in sight cannot be reached with the Tab key, or has no
/// name for a screen reader.
[[nodiscard]] QStringList outOfReach(const QWidget* root);

} // namespace olivia::ui
