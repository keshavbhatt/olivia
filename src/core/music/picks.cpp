#include "core/music/picks.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::core {

namespace {

QString firstArtist(const Song& song)
{
    return song.artists.isEmpty() ? QString() : song.artists.first().name.toCaseFolded();
}

} // namespace

QString songKey(const Song& song)
{
    static const QRegularExpression kExtras(
        uR"(\s*[\(\[][^\)\]]*[\)\]]|\s+-\s+.*(remaster|version|edit|mix|live|mono|stereo|acoustic).*$|\s+(feat|ft)\.?\s.*$)"_s,
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression kSigns(uR"([^\p{L}\p{M}\p{N}]+)"_s,
                                           QRegularExpression::UseUnicodePropertiesOption);
    QString title = song.title;
    title.remove(kExtras);
    title.remove(kSigns);
    if (title.isEmpty()) {
        title = song.title;
    }
    return title.toCaseFolded() + u'\n' + firstArtist(song);
}

QList<Song> picksFrom(const QList<Song>& candidates, const QList<Song>& heard)
{
    QSet<QString> known;
    for (const Song& song : heard) {
        known.insert(songKey(song));
        known.insert(song.id);
    }
    QList<Song> left;
    for (const Song& song : candidates) {
        const QString key = songKey(song);
        if (!known.contains(key) && !known.contains(song.id)) {
            known.insert(key);
            known.insert(song.id);
            left.append(song);
        }
    }

    QList<Song> picks;
    QString last = heard.isEmpty() ? QString() : firstArtist(heard.last());
    while (!left.isEmpty()) {
        const auto other = std::find_if(left.begin(), left.end(),
                                        [&last](const Song& song) { return firstArtist(song) != last; });
        const qsizetype index = other == left.end() ? 0 : other - left.begin();
        picks.append(left.takeAt(index));
        last = firstArtist(picks.last());
    }
    return picks;
}

QList<Song> favouredFirst(const QList<Song>& songs, const std::function<bool(const Song&)>& isFavoured)
{
    constexpr qsizetype kForward = 8;
    QList<std::pair<qsizetype, Song>> placed;
    placed.reserve(songs.size());
    for (qsizetype i = 0; i < songs.size(); ++i) {
        placed.append({isFavoured(songs.at(i)) ? i - kForward : i, songs.at(i)});
    }
    std::stable_sort(placed.begin(), placed.end(),
                     [](const auto& one, const auto& other) { return one.first < other.first; });
    QList<Song> sorted;
    sorted.reserve(placed.size());
    for (const auto& [place, song] : std::as_const(placed)) {
        sorted.append(song);
    }
    return sorted;
}

} // namespace olivia::core
