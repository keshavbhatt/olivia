#include "services/library/kept_queue.h"

#include "services/library/store.h"

#include <QSqlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Song;

KeptQueue::KeptQueue(Store& store)
    : m_store(store)
{}

void KeptQueue::add(const QString& part, const QList<Song>& songs, qint64 from)
{
    m_store.keepSongs(songs);
    QSqlQuery query = m_store.prepared(u"INSERT INTO queue VALUES (?, ?, ?)"_s);
    for (const Song& song : songs) {
        query.addBindValue(part);
        query.addBindValue(from++);
        query.addBindValue(song.id);
        m_store.run(query);
    }
}

void KeptQueue::keep(const QString& part, const QList<Song>& songs)
{
    const auto known = m_parts.find(part);
    if (known != m_parts.end()) {
        QList<Song>& before = known->songs;
        const qsizetype gone = before.size() - songs.size();
        if (gone >= 0 && std::equal(songs.begin(), songs.end(), before.begin() + gone)) {
            if (gone > 0) {
                known->first += gone;
                QSqlQuery query = m_store.prepared(u"DELETE FROM queue WHERE part = ? AND place < ?"_s);
                query.addBindValue(part);
                query.addBindValue(known->first);
                m_store.run(query);
                before = songs;
            }
            return;
        }
        if (gone < 0 && std::equal(before.begin(), before.end(), songs.begin())) {
            add(part, songs.sliced(before.size()), known->first + before.size());
            before = songs;
            return;
        }
    }
    QSqlQuery query = m_store.prepared(u"DELETE FROM queue WHERE part = ?"_s);
    query.addBindValue(part);
    m_store.run(query);
    add(part, songs, 0);
    m_parts.insert(part, {.songs = songs, .first = 0});
}

QList<Song> KeptQueue::songs(const QString& part) const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM queue JOIN songs ON songs.id = song WHERE part = ? ORDER BY place"_s);
    query.addBindValue(part);
    return m_store.songsOf(query);
}

} // namespace olivia::services
