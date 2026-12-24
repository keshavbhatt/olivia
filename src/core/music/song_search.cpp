#include "core/music/song_search.h"

#include <algorithm>
#include <iterator>

namespace olivia::core {

QList<Song> songsWith(const QList<Song>& songs, const QString& words)
{
    const QStringList wanted = words.simplified().split(u' ', Qt::SkipEmptyParts);
    QList<Song> found;
    if (wanted.isEmpty()) {
        return found;
    }
    std::ranges::copy_if(songs, std::back_inserter(found), [&wanted](const Song& song) {
        const QString all = song.title + u' ' + song.artistNames() + u' ' + song.album.name;
        return std::ranges::all_of(
            wanted, [&all](const QString& word) { return all.contains(word, Qt::CaseInsensitive); });
    });
    return found;
}

} // namespace olivia::core
