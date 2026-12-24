#pragma once

#include "services/files/tags.h"

#include <QHash>
#include <QList>
#include <QUrl>

#include <functional>

namespace olivia::services {

/// A file as the disk has it.
struct FileOnDisk
{
    QString path{};
    qint64 size = 0;
    qint64 changed = 0;

    friend bool operator==(const FileOnDisk&, const FileOnDisk&) = default;
};

struct FileRead
{
    FileOnDisk file{};
    qint64 folder = 0;
    /// Without the picture, which is at `cover`.
    Tags tags{};
    QUrl cover{};
};

struct ReadJob
{
    struct Folder
    {
        qint64 id = 0;
        QString path{};
    };
    QList<Folder> folders{};
    /// Files the listener opened, wherever they are.
    QStringList files{};
    /// What is known already, by path; only what has changed is read again.
    QHash<QString, FileOnDisk> known{};
    /// Where covers found inside files are kept.
    QString covers{};
};

/// Told from the thread that reads.
struct ReadNews
{
    std::function<bool()> isStopped{};
    /// How many files there are to read.
    std::function<void(qsizetype)> total{};
    std::function<void(const QList<FileRead>&, qsizetype done)> read{};
};

struct ReadResult
{
    /// The folders that are there, and every music file in them.
    QList<qint64> there{};
    QHash<QString, qint64> found{};
    /// Files that are not music, or are damaged.
    QStringList refused{};
    /// Every folder below those that are there, to watch.
    QStringList folders{};
    bool stopped = false;
};

/// Reads folders of music; it takes as long as the disk does, so not on the window's thread.
[[nodiscard]] ReadResult readFolders(const ReadJob& job, const ReadNews& news);

} // namespace olivia::services
