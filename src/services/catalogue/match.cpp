#include "services/catalogue/match.h"

#include <QRegularExpression>

#include <algorithm>
#include <cstdlib>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::NamedSong;
using core::Song;

namespace {

constexpr int kSameLength = 12;

/// Only its letters and digits, and nothing in brackets or after a dash: "Fernlight (Live)" and
/// "Fernlight - Remastered" are looked for as "fernlight".
QString bare(const QString& words, bool whole)
{
    static const QRegularExpression kExtras(uR"(\s*[\(\[].*?[\)\]]|\s+-\s.*$)"_s);
    static const QRegularExpression kOther(uR"([^\p{L}\p{N}\p{M}]+)"_s);
    QString text = words;
    if (!whole) {
        const QString shorter = QString(words).remove(kExtras);
        text = shorter.trimmed().isEmpty() ? words : shorter;
    }
    return text.normalized(QString::NormalizationForm_KC).toCaseFolded().remove(kOther);
}

} // namespace

QString firstArtist(const QString& artists)
{
    static const QRegularExpression kBetween(uR"([,;])"_s);
    return artists.section(kBetween, 0, 0).trimmed();
}

std::optional<Song> bestFor(const NamedSong& wanted, const QList<Song>& found)
{
    const QString title = bare(wanted.title, false);
    const QString whole = bare(wanted.title, true);
    const QString artist = bare(firstArtist(wanted.artist), true);
    std::optional<Song> best;
    int most = 0;
    for (const Song& song : found) {
        const bool sameArtist =
            artist.isEmpty() || std::ranges::any_of(song.artists, [&artist](const core::Credit& one) {
                const QString name = bare(one.name, true);
                return !name.isEmpty() && (name.contains(artist) || artist.contains(name));
            });
        const QString name = bare(song.title, false);
        const bool sameTitle = !name.isEmpty() && (name == title || name.startsWith(title));
        if (!sameArtist || !sameTitle) {
            continue;
        }
        const bool sameLength =
            wanted.length.count() > 0 && std::abs((song.length - wanted.length).count()) <= kSameLength;
        // The plain song rather than a live one, unless that was asked for.
        const bool plain = bare(song.title, true) == name;
        const int points = 1 + (plain ? 1 : 0) + (name == title ? 1 : 0) +
                           (bare(song.title, true) == whole ? 2 : 0) + (sameLength ? 2 : 0);
        if (points > most) {
            most = points;
            best = song;
        }
    }
    return best;
}

QFuture<SongPage> songsLike(Catalogue& catalogue, const Song& song, QObject* asker)
{
    if (!core::isFile(song.id)) {
        return catalogue.songsLike(song.id);
    }
    const NamedSong wanted{.title = song.title, .artist = song.artistNames(), .length = song.length};
    return catalogue.searchSongs(QString(wanted.title + u' ' + wanted.artist).trimmed())
        .then(asker,
              [&catalogue, wanted](const SongPage& found) {
                  const std::optional<Song> same = bestFor(wanted, found.songs);
                  return same ? catalogue.songsLike(same->id)
                              : QtFuture::makeReadyValueFuture(SongPage{.error = found.error});
              })
        .unwrap();
}

} // namespace olivia::services
