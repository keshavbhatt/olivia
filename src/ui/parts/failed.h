#pragma once

#include "services/catalogue/catalogue.h"
#include "ui/music.h"

#include <functional>

class QWidget;

namespace olivia::ui {

/// In place of what the catalogue could not give: why, and a button to ask again.
[[nodiscard]] QWidget* makeFailed(const Music& music, const QString& title, services::CatalogueError error,
                                  const std::function<void()>& again);

} // namespace olivia::ui
