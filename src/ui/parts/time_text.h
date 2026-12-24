#pragma once

#include <QString>

#include <chrono>

namespace olivia::ui {

/// "3:58", or "1:02:07" from an hour on.
[[nodiscard]] QString timeText(std::chrono::seconds time);

} // namespace olivia::ui
