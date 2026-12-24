#pragma once

#include "core/music/page.h"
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

struct PageAnswer
{
    core::Page page{};
    CatalogueError error = CatalogueError::None;
};

/// The songs most heard in a country, and the countries that have a list of their own; "ZZ" is the
/// whole world.
struct ChartAnswer
{
    QList<core::Song> songs{};
    QString country{};
    QStringList countries{};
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
    /// The best match, and artists, albums and playlists on a shelf each.
    [[nodiscard]] virtual QFuture<PageAnswer> searchAll(const QString& words) = 0;
    /// One kind on one shelf, which morePage() goes on with.
    [[nodiscard]] virtual QFuture<PageAnswer> search(const QString& words, core::Kind kind) = 0;
    [[nodiscard]] virtual QFuture<PageAnswer> open(const QString& pageId) = 0;
    /// `country` is two letters; empty is the listener's own.
    [[nodiscard]] virtual QFuture<ChartAnswer> chart(const QString& country) = 0;
    /// New albums and songs, on shelves.
    [[nodiscard]] virtual QFuture<PageAnswer> newMusic() = 0;
    /// Moods on one shelf, genres on the next; open() opens each.
    [[nodiscard]] virtual QFuture<PageAnswer> moods() = 0;
    [[nodiscard]] virtual QFuture<PageAnswer> morePage(const QString& next) = 0;
    /// Songs that go with a page, from its `radio`.
    [[nodiscard]] virtual QFuture<SongPage> radio(const QString& radio) = 0;
    [[nodiscard]] virtual QFuture<Suggestions> suggest(const QString& typed) = 0;
    /// The one song with this id; none when it cannot be had.
    [[nodiscard]] virtual QFuture<SongPage> song(const QString& songId) = 0;
    /// Songs that go well after this one, without the song itself.
    [[nodiscard]] virtual QFuture<SongPage> songsLike(const QString& songId) = 0;
    /// The songs after a page of songsLike().
    [[nodiscard]] virtual QFuture<SongPage> more(const QString& next) = 0;

protected:
    Catalogue() = default;
};

} // namespace olivia::services
