#pragma once

#include "core/music/song.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QString>

#include <functional>

class QSqlQuery;

namespace olivia::services {

/// The file behind the library, and the songs in it, which every other table names by their id.
class Store
{
    Q_DISABLE_COPY_MOVE(Store)

public:
    explicit Store(const QString& file);
    ~Store();

    /// False when the file cannot be used; everything then lasts until the app is closed.
    [[nodiscard]] bool isKept() const { return m_kept; }

    [[nodiscard]] QSqlQuery prepared(const QString& statement) const;
    bool run(const QString& statement) const;
    bool run(QSqlQuery& query) const;
    /// Called when a change cannot be written.
    void onRefused(std::function<void()> refused) { m_refused = std::move(refused); }
    /// Several changes that belong together.
    void begin();
    bool commit();

    /// What is known of a song never gets less, unless `anew` says that this is all of it.
    void keepSong(const core::Song& song, bool anew = false);
    void keepSongs(const QList<core::Song>& songs);
    /// From a query whose first columns are those of `songs`.
    [[nodiscard]] QList<core::Song> songsOf(QSqlQuery& query) const;

private:
    bool open(const QString& file);
    void tellRefused(const QSqlError& error) const;

    QString m_name;
    QSqlDatabase m_store;
    bool m_kept = false;
    std::function<void()> m_refused;
};

} // namespace olivia::services
