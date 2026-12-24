#pragma once

#include "core/music/song.h"

namespace olivia::core {

/// Those whose title, artists and album hold every one of the words.
[[nodiscard]] QList<Song> songsWith(const QList<Song>& songs, const QString& words);

} // namespace olivia::core
