#include "services/library/loudness.h"

#include "services/library/store.h"

#include <QSqlQuery>
#include <QVariant>

using namespace Qt::StringLiterals;

namespace olivia::services {

SongLoudness::SongLoudness(Store& store)
    : m_store(store)
{}

std::optional<double> SongLoudness::of(const QString& songId) const
{
    QSqlQuery query = m_store.prepared(u"SELECT lufs FROM loudness WHERE song = ?"_s);
    query.addBindValue(songId);
    if (!m_store.run(query) || !query.next()) {
        return std::nullopt;
    }
    return query.value(0).toDouble();
}

void SongLoudness::keep(const QString& songId, double lufs)
{
    QSqlQuery query = m_store.prepared(u"INSERT OR REPLACE INTO loudness (song, lufs) VALUES (?, ?)"_s);
    query.addBindValue(songId);
    query.addBindValue(lufs);
    m_store.run(query);
}

} // namespace olivia::services
