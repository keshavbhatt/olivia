#pragma once

#include "core/music/page.h"
#include "services/library/playlists.h"

namespace olivia::ui {

/// "24 songs".
[[nodiscard]] QString songCount(qsizetype songs);
/// "24 songs, imported".
[[nodiscard]] QString lineOf(const services::Playlists::Playlist& playlist);
/// Its picture, or the covers of its first songs.
[[nodiscard]] core::Card cardOf(const services::Playlists& playlists,
                                const services::Playlists::Playlist& playlist);
[[nodiscard]] core::Card cardOf(const services::Playlists::Folder& folder);

} // namespace olivia::ui
