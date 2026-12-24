#pragma once

#include "core/music/page.h"
#include "services/files/folder_reader.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <atomic>
#include <memory>

class QThread;

namespace olivia::services {

class Store;

/// The listener's own music files: the folders they are in, read in the background and looked at
/// again when something changes there. The files are never written to. A song keeps its id, and
/// so its place in likes and playlists, when its folder is away or its file moves inside one.
class OwnFiles : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OwnFiles)

public:
    struct Folder
    {
        qint64 id = 0;
        QString path{};
        qsizetype songs = 0;
        /// False while its drive is not connected.
        bool there = true;

        [[nodiscard]] QString name() const;
    };

    /// `covers` is a folder for the covers found inside files.
    OwnFiles(Store& store, const QString& covers, QObject* parent = nullptr);
    ~OwnFiles() override;

    [[nodiscard]] const QList<Folder>& folders() const { return m_folders; }
    /// False when it is one of the folders, or in one of them.
    bool addFolder(const QString& path);
    void removeFolder(qint64 id);

    /// Songs in the folders that are there, by their title.
    [[nodiscard]] const QList<core::Song>& songs() const;
    [[nodiscard]] QList<core::Card> albums() const;
    [[nodiscard]] QList<core::Card> artists() const;
    [[nodiscard]] QList<core::Card> subfolders() const;
    /// Those with every one of the words in their title, artists or album.
    [[nodiscard]] QList<core::Song> find(const QString& words) const;

    /// Where a song's file is, or was; empty for a song that is not a file.
    [[nodiscard]] QString pathOf(const QString& songId) const { return m_paths.value(songId); }

    /// Looks for new, changed and lost files; one that watches goes on looking by itself.
    void look();
    void setWatching(bool watches);

    /// Reads files and folders from anywhere without keeping them; opened() follows.
    void open(const QStringList& paths);

    [[nodiscard]] bool isReading() const { return m_thread != nullptr && m_forFolders; }
    [[nodiscard]] qsizetype done() const { return m_done; }
    [[nodiscard]] qsizetype total() const { return m_total; }

Q_SIGNALS:
    /// The folders or the songs in them.
    void changed();
    /// How far the reading is.
    void moved();
    void opened(const QList<olivia::core::Song>& songs, const QStringList& refused);

private:
    struct File
    {
        FileOnDisk disk;
        core::Song song;
        qint64 folder = 0;
        QString albumArtist;
        int disc = 0;
        int track = 0;
    };

    void load();
    void start(ReadJob job, const std::function<void(const ReadResult&)>& then);
    void stop();
    void take(const QList<FileRead>& read);
    void takeResult(const ReadResult& result);
    [[nodiscard]] QString idFor(const FileOnDisk& file) const;
    void setFolderOf(const QString& path, qint64 folder);
    void forgetLists();
    [[nodiscard]] QList<const File*> listed() const;
    void finishOpening(const QStringList& paths, const ReadResult& result);
    void next();

    Store& m_store;
    QString m_covers;
    QList<Folder> m_folders;
    /// Every file ever read, by its path; those outside the folders have none.
    QHash<QString, File> m_files;
    QHash<QString, QString> m_paths;
    mutable std::optional<QList<core::Song>> m_songs;

    std::unique_ptr<QThread> m_thread;
    std::shared_ptr<std::atomic_bool> m_stopped;
    qsizetype m_done = 0;
    qsizetype m_total = 0;
    bool m_forFolders = false;
    bool m_lookAgain = false;
    QList<QStringList> m_toOpen;

    bool m_watches = false;
    QFileSystemWatcher m_watcher;
    QTimer m_settled;
};

} // namespace olivia::services
