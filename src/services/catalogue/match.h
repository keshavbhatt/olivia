#pragma once

#include "core/music/song.h"
#include "core/music/song_table.h"
#include "services/catalogue/catalogue.h"

#include <optional>

namespace olivia::services {

/// Of several with commas or semicolons between them.
[[nodiscard]] QString firstArtist(const QString& artists);

/// The song that was found for a name, or none that is the same song.
[[nodiscard]] std::optional<core::Song> bestFor(const core::NamedSong& wanted,
                                                const QList<core::Song>& found);

/// Songs like this one. A file is looked up by its name first; what the catalogue does not know
/// has none. Nothing more is asked once `asker` is gone.
[[nodiscard]] QFuture<SongPage> songsLike(Catalogue& catalogue, const core::Song& song, QObject* asker);

} // namespace olivia::services
