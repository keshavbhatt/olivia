#pragma once

#include "core/music/song.h"

#include <QDateTime>
#include <QHash>

#include <chrono>

namespace olivia::core {

/// One time a song was heard.
struct Heard
{
    QString songId;
    QDateTime at;
    std::chrono::milliseconds length;
};

/// What was heard in a month or a year.
struct Recap
{
    struct TopSong
    {
        Song song{};
        int times = 0;
    };
    struct TopArtist
    {
        Credit artist{};
        QUrl picture{};
        std::chrono::milliseconds length{};
    };

    std::chrono::milliseconds length{};
    qsizetype songs = 0;
    qsizetype artists = 0;
    /// Monday to Sunday of a month, January to December of a year.
    QList<std::chrono::milliseconds> parts{};
    /// The part with the most, -1 when nothing was heard.
    int most = -1;
    QList<TopSong> topSongs{};
    QList<TopArtist> topArtists{};
};

enum class Span
{
    Month,
    Year,
};

[[nodiscard]] Recap recapOf(const QList<Heard>& heard, const QList<Song>& songs, Span span);

} // namespace olivia::core
