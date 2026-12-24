#include "core/music/recap.h"

#include <algorithm>
#include <iterator>
#include <tuple>
#include <utility>

namespace olivia::core {

namespace {

constexpr qsizetype kTopSongs = 5;
constexpr qsizetype kTopArtists = 6;
constexpr int kDays = 7;
constexpr int kMonths = 12;

} // namespace

Recap recapOf(const QList<Heard>& heard, const QList<Song>& songs, Span span)
{
    QHash<QString, Song> known;
    for (const Song& song : songs) {
        known.insert(song.id, song);
    }
    Recap recap;
    recap.parts.resize(span == Span::Month ? kDays : kMonths);
    QHash<QString, Recap::TopSong> bySong;
    QHash<QString, std::chrono::milliseconds> lengths;
    QHash<QString, Recap::TopArtist> byArtist;
    for (const Heard& one : heard) {
        const auto song = known.constFind(one.songId);
        if (song == known.cend()) {
            continue;
        }
        recap.length += one.length;
        const QDate day = one.at.date();
        recap.parts[(span == Span::Month ? day.dayOfWeek() : day.month()) - 1] += one.length;
        Recap::TopSong& top = bySong[one.songId];
        top.song = *song;
        ++top.times;
        lengths[one.songId] += one.length;
        if (!song->artists.isEmpty()) {
            Recap::TopArtist& artist = byArtist[song->artists.first().name.toCaseFolded()];
            // Not every list says which page an artist has.
            if (artist.artist.id.isEmpty()) {
                artist.artist = song->artists.first();
            }
            artist.length += one.length;
        }
    }
    recap.songs = bySong.size();
    recap.artists = byArtist.size();
    if (recap.length.count() > 0) {
        recap.most = static_cast<int>(
            std::distance(recap.parts.cbegin(), std::ranges::max_element(std::as_const(recap.parts))));
    }

    QList<Recap::TopSong> all = bySong.values();
    std::ranges::sort(all, [&lengths](const Recap::TopSong& a, const Recap::TopSong& b) {
        return std::tuple(-a.times, -lengths.value(a.song.id), a.song.id) <
               std::tuple(-b.times, -lengths.value(b.song.id), b.song.id);
    });
    for (Recap::TopArtist& artist : byArtist) {
        const auto song = std::ranges::find_if(all, [&artist](const Recap::TopSong& one) {
            return !one.song.artists.isEmpty() && !one.song.cover.isEmpty() &&
                   one.song.artists.first().name.compare(artist.artist.name, Qt::CaseInsensitive) == 0;
        });
        artist.picture = song != all.cend() ? song->song.cover : QUrl();
    }
    recap.topArtists = byArtist.values();
    std::ranges::sort(recap.topArtists, [](const Recap::TopArtist& a, const Recap::TopArtist& b) {
        return std::tuple(-a.length, a.artist.name) < std::tuple(-b.length, b.artist.name);
    });
    recap.topSongs = all.first(std::min(kTopSongs, all.size()));
    recap.topArtists.resize(std::min(kTopArtists, recap.topArtists.size()));
    return recap;
}

} // namespace olivia::core
