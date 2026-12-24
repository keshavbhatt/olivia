#pragma once

#include "core/music/song.h"

#include <QList>
#include <QString>
#include <QUrl>

#include <optional>

namespace olivia::core {

enum class Kind
{
    Song,
    Album,
    Artist,
    Playlist,
    /// A mood or a genre: a page of shelves.
    Mood,
    /// A playlist of the listener's own; its id is the library's.
    Own,
    /// A folder of those.
    Folder,
};

/// Something shown by its picture: an album, an artist or a playlist, which has a page of its
/// own, or a song.
struct Card
{
    Kind kind = Kind::Album;
    /// Of its page; of the song when it is one.
    QString id{};
    QString title{};
    /// What tells it from others: who made it and when.
    QString line{};
    /// An artist's card says no more than that it is one, unless this is set.
    bool lineShown = false;
    QUrl picture{};
    std::optional<Song> song{};
    /// Of a mix, which has no page in the catalogue; its picture is made of their covers.
    QList<Song> songs{};

    friend bool operator==(const Card&, const Card&) = default;
};

[[nodiscard]] inline Card cardOf(const Song& song)
{
    return {.kind = Kind::Song,
            .id = song.id,
            .title = song.title,
            .line = song.artistNames(),
            .picture = song.cover,
            .song = song};
}

struct Shelf
{
    QString title{};
    QList<Song> songs{};
    QList<Card> cards{};

    [[nodiscard]] bool isEmpty() const { return songs.isEmpty() && cards.isEmpty(); }
};

/// A page of the catalogue: what it is about, and shelves of songs and cards.
struct Page
{
    /// What the page is about; without an id it is only a collection of shelves.
    Card about{.kind = Kind::Playlist};
    QList<Credit> artists{};
    /// The best answer to a search.
    std::optional<Card> best{};
    QList<Shelf> shelves{};
    /// Hand it to Catalogue::morePage() for what comes after the last shelf; empty at the end.
    QString next{};
    /// Hand it to Catalogue::radio() for songs that go with the page.
    QString radio{};

    /// The songs of the first shelf that has some.
    [[nodiscard]] QList<Song> songs() const
    {
        for (const Shelf& shelf : shelves) {
            if (!shelf.songs.isEmpty()) {
                return shelf.songs;
            }
        }
        return {};
    }
};

} // namespace olivia::core

Q_DECLARE_METATYPE(olivia::core::Card)
