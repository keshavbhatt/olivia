#pragma once

#include "core/music/song.h"

#include <QString>

#include <chrono>

namespace olivia::ui {

/// "3:58", or "1:02:07" from an hour on.
[[nodiscard]] QString timeText(std::chrono::seconds time);
/// "8 songs, 32 minutes".
[[nodiscard]] QString songsInWords(const QList<core::Song>& songs);

} // namespace olivia::ui
