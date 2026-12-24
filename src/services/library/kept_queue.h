#pragma once

#include "core/music/song.h"

#include <QHash>
#include <QList>
#include <QString>

namespace olivia::services {

class Store;

/// The queue in the library's file. Only what changed is written: a queue may hold every song there
/// is, and it changes with each song.
class KeptQueue
{
public:
    explicit KeptQueue(Store& store);

    void keep(const QString& part, const QList<core::Song>& songs);
    [[nodiscard]] QList<core::Song> songs(const QString& part) const;
    /// What was written last may not be there.
    void forget() { m_parts.clear(); }

private:
    struct Part
    {
        QList<core::Song> songs;
        /// The number of its first song in the file.
        qint64 first = 0;
    };

    void add(const QString& part, const QList<core::Song>& songs, qint64 from);

    Store& m_store;
    QHash<QString, Part> m_parts;
};

} // namespace olivia::services
