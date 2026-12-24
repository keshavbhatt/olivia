#pragma once

#include "services/catalogue/catalogue.h"

#include <QByteArray>

/// Reads what YouTube Music answers. An answer without the parts it always has is
/// CatalogueError::Changed; a row that is no playable song is left out.
namespace olivia::services::youtube_music {

[[nodiscard]] SongPage songsFromSearch(const QByteArray& answer);
[[nodiscard]] SongPage songsFromRadio(const QByteArray& answer);
/// `id` is the page that was asked for.
[[nodiscard]] PageAnswer pageFrom(const QByteArray& answer, const QString& id);
[[nodiscard]] PageAnswer morePageFrom(const QByteArray& answer);
[[nodiscard]] PageAnswer resultsFrom(const QByteArray& answer);
[[nodiscard]] PageAnswer mixedResultsFrom(const QByteArray& answer);
[[nodiscard]] Suggestions suggestions(const QByteArray& answer);

} // namespace olivia::services::youtube_music
