#pragma once

#include "core/music/song.h"

#include <QFuture>
#include <QStringList>

namespace olivia::services {

enum class CatalogueError
{
    None,
    /// The catalogue could not be reached.
    Offline,
    /// It answered that it will not serve us now.
    Refused,
    /// It answered in a way this version does not understand.
    Changed,
};

struct SongPage
{
    QList<core::Song> songs{};
    /// Hand it to Catalogue::more() for the songs after these; empty at the end.
    QString next{};
    CatalogueError error = CatalogueError::None;
};

struct Suggestions
{
    QStringList words{};
    CatalogueError error = CatalogueError::None;
};

/// Where songs are found. Every call answers later, on the thread that asked.
class Catalogue
{
    Q_DISABLE_COPY_MOVE(Catalogue)

public:
    virtual ~Catalogue() = default;

    [[nodiscard]] virtual QFuture<SongPage> searchSongs(const QString& words) = 0;
    [[nodiscard]] virtual QFuture<Suggestions> suggest(const QString& typed) = 0;
    /// Songs that go well after this one, without the song itself.
    [[nodiscard]] virtual QFuture<SongPage> songsLike(const QString& songId) = 0;
    /// The songs after a page of songsLike().
    [[nodiscard]] virtual QFuture<SongPage> more(const QString& next) = 0;

protected:
    Catalogue() = default;
};

} // namespace olivia::services
