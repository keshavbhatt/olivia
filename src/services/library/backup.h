#pragma once

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace olivia::core {
class Settings;
}

namespace olivia::services {

class Library;
class OfflineSongs;

/// Likes, playlists, what was heard and the settings in one file, and back.
class Backup
{
    Q_DECLARE_TR_FUNCTIONS(Backup)

public:
    /// What a backup added.
    struct Added
    {
        /// In words, when it could not be read.
        QString problem{};
        qsizetype liked = 0;
        qsizetype playlists = 0;
        qsizetype plays = 0;
        /// Likes, playlists or anything else that was not here.
        bool anything = false;
    };

    Backup(Library& library, core::Settings& settings, OfflineSongs& offline);

    /// "olivia-backup-2026-12-24.json".
    [[nodiscard]] static QString fileName();
    /// Empty when it is kept, else why not.
    [[nodiscard]] QString save(const QString& file) const;
    /// Adds what is not here yet. Nothing here goes.
    [[nodiscard]] Added restore(const QString& file);

private:
    [[nodiscard]] QJsonObject all() const;
    [[nodiscard]] QJsonArray playlists() const;
    qsizetype addRows(const QString& table, const QJsonArray& rows, int columns) const;
    [[nodiscard]] qsizetype addPlays(const QJsonArray& rows) const;
    [[nodiscard]] qsizetype addPlaylists(const QJsonObject& from);
    [[nodiscard]] bool addOffline(const QJsonArray& rows);

    Library& m_library;
    core::Settings& m_settings;
    OfflineSongs& m_offline;
};

} // namespace olivia::services
