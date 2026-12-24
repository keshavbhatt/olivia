#include "services/files/own_files.h"

#include "services/library/store.h"

#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QSqlQuery>
#include <QThread>
#include <QUuid>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Card;
using core::Kind;
using core::Song;

namespace {

/// A copy of many files is over before they are read.
constexpr std::chrono::seconds kSettled(3);
/// The system watches only so many folders for everyone.
constexpr qsizetype kMostWatched = 2000;

QCollator inOrder()
{
    QCollator order;
    order.setCaseSensitivity(Qt::CaseInsensitive);
    order.setNumericMode(true);
    order.setIgnorePunctuation(true);
    return order;
}

bool isIn(const QString& path, const QString& folder)
{
    return path == folder || path.startsWith(folder.endsWith(u'/') ? folder : folder + u'/');
}

void sortByTitle(QList<Card>& cards)
{
    const QCollator order = inOrder();
    std::ranges::stable_sort(
        cards, [&order](const Card& a, const Card& b) { return order.compare(a.title, b.title) < 0; });
}

QUrl firstCover(const QList<Song>& songs)
{
    const auto with = std::ranges::find_if(songs, [](const Song& song) { return !song.cover.isEmpty(); });
    return with == songs.end() ? QUrl() : with->cover;
}

} // namespace

QString OwnFiles::Folder::name() const
{
    const QString last = QFileInfo(path).fileName();
    return last.isEmpty() ? path : last;
}

OwnFiles::OwnFiles(Store& store, const QString& covers, QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_covers(covers)
{
    load();
    m_settled.setSingleShot(true);
    m_settled.setInterval(kSettled);
    connect(&m_settled, &QTimer::timeout, this, &OwnFiles::look);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_settled, qOverload<>(&QTimer::start));
}

OwnFiles::~OwnFiles()
{
    stop();
}

void OwnFiles::load()
{
    QSqlQuery folders = m_store.prepared(u"SELECT id, path FROM music_folders ORDER BY id"_s);
    if (Store::run(folders)) {
        while (folders.next()) {
            m_folders.append({.id = folders.value(0).toLongLong(), .path = folders.value(1).toString()});
        }
    }
    // Both read the files in the same order.
    QSqlQuery songs = m_store.prepared(
        u"SELECT songs.* FROM files JOIN songs ON songs.id = files.song ORDER BY files.path"_s);
    const QList<Song> known = m_store.songsOf(songs);
    QSqlQuery files = m_store.prepared(u"SELECT files.path, files.folder, files.size, files.changed,"
                                       " files.album_artist, files.disc, files.track FROM files"
                                       " JOIN songs ON songs.id = files.song ORDER BY files.path"_s);
    if (!Store::run(files)) {
        return;
    }
    for (const Song& song : known) {
        if (!files.next()) {
            break;
        }
        const QString path = files.value(0).toString();
        m_files.insert(path, {.disk = {.path = path,
                                       .size = files.value(2).toLongLong(),
                                       .changed = files.value(3).toLongLong()},
                              .song = song,
                              .folder = files.value(1).toLongLong(),
                              .albumArtist = files.value(4).toString(),
                              .disc = files.value(5).toInt(),
                              .track = files.value(6).toInt()});
        m_paths.insert(song.id, path);
    }
    for (Folder& folder : m_folders) {
        folder.there = QDir(folder.path).exists();
    }
    forgetLists();
}

void OwnFiles::forgetLists()
{
    m_songs.reset();
    for (Folder& folder : m_folders) {
        folder.songs =
            std::ranges::count_if(m_files, [&folder](const File& file) { return file.folder == folder.id; });
    }
}

bool OwnFiles::addFolder(const QString& path)
{
    const QString added = QDir::cleanPath(QFileInfo(path).absoluteFilePath());
    if (std::ranges::any_of(m_folders, [&added](const Folder& one) { return isIn(added, one.path); })) {
        return false;
    }
    // The folders inside it are read as a part of it.
    const QList<Folder> before = m_folders;
    for (const Folder& one : before) {
        if (isIn(one.path, added)) {
            removeFolder(one.id);
        }
    }
    QSqlQuery query = m_store.prepared(u"INSERT INTO music_folders (path) VALUES (?)"_s);
    query.addBindValue(added);
    if (!Store::run(query)) {
        return false;
    }
    m_folders.append({.id = query.lastInsertId().toLongLong(), .path = added});
    Q_EMIT changed();
    look();
    return true;
}

void OwnFiles::removeFolder(qint64 id)
{
    // Its files are still known, so that likes and playlists go on playing them.
    m_store.begin();
    QSqlQuery query = m_store.prepared(u"DELETE FROM music_folders WHERE id = ?"_s);
    query.addBindValue(id);
    Store::run(query);
    QSqlQuery files = m_store.prepared(u"UPDATE files SET folder = 0 WHERE folder = ?"_s);
    files.addBindValue(id);
    Store::run(files);
    m_store.commit();
    m_folders.removeIf([id](const Folder& one) { return one.id == id; });
    for (File& file : m_files) {
        file.folder = file.folder == id ? 0 : file.folder;
    }
    forgetLists();
    Q_EMIT changed();
    look();
}

void OwnFiles::setWatching(bool watches)
{
    m_watches = watches;
    if (!watches && !m_watcher.directories().isEmpty()) {
        m_watcher.removePaths(m_watcher.directories());
    }
    if (watches) {
        look();
    }
}

void OwnFiles::look()
{
    if (m_thread != nullptr) {
        m_lookAgain = true;
        return;
    }
    if (m_folders.isEmpty()) {
        return;
    }
    ReadJob job;
    for (const Folder& folder : std::as_const(m_folders)) {
        job.folders.append({.id = folder.id, .path = folder.path});
    }
    start(std::move(job), [this](const ReadResult& result) { takeResult(result); });
}

void OwnFiles::open(const QStringList& paths)
{
    if (m_thread != nullptr) {
        m_toOpen.append(paths);
        return;
    }
    ReadJob job;
    for (const QString& path : paths) {
        if (QFileInfo(path).isDir()) {
            job.folders.append({.path = QDir::cleanPath(path)});
        } else {
            job.files.append(path);
        }
    }
    start(std::move(job), [this, paths](const ReadResult& result) { finishOpening(paths, result); });
}

void OwnFiles::start(ReadJob job, const std::function<void(const ReadResult&)>& then)
{
    job.covers = m_covers;
    for (const File& file : std::as_const(m_files)) {
        // One that is known but in no folder is listed again by reading it.
        if (file.folder != 0) {
            job.known.insert(file.disk.path, file.disk);
        }
    }
    m_done = 0;
    m_total = 0;
    m_forFolders = job.files.isEmpty() &&
                   std::ranges::none_of(job.folders, [](const ReadJob::Folder& one) { return one.id == 0; });
    m_stopped = std::make_shared<std::atomic_bool>(false);
    // What comes from a thread that was stopped belongs to nobody.
    const auto stopped = m_stopped;
    const auto tell = [this, stopped](auto done) {
        QMetaObject::invokeMethod(
            this,
            [stopped, done] {
                if (!*stopped) {
                    done();
                }
            },
            Qt::QueuedConnection);
    };
    const ReadNews news{.isStopped = [stopped] { return stopped->load(); },
                        .total =
                            [this, tell](qsizetype total) {
                                tell([this, total] {
                                    m_total = total;
                                    Q_EMIT moved();
                                });
                            },
                        .read =
                            [this, tell](const QList<FileRead>& read, qsizetype done) {
                                tell([this, read, done] {
                                    m_done = done;
                                    take(read);
                                    Q_EMIT moved();
                                });
                            }};
    m_thread.reset(QThread::create([this, tell, then, news, work = std::move(job)] {
        const ReadResult result = readFolders(work, news);
        tell([this, then, result] {
            m_thread->wait();
            m_thread.reset();
            then(result);
            Q_EMIT moved();
            next();
        });
    }));
    m_thread->start(QThread::LowPriority);
    Q_EMIT moved();
}

void OwnFiles::stop()
{
    if (m_thread != nullptr) {
        *m_stopped = true;
        m_thread->wait();
        m_thread.reset();
    }
}

void OwnFiles::next()
{
    if (m_thread != nullptr) {
        return;
    }
    if (!m_toOpen.isEmpty()) {
        open(m_toOpen.takeFirst());
    } else if (std::exchange(m_lookAgain, false)) {
        look();
    }
}

QString OwnFiles::idFor(const FileOnDisk& file) const
{
    if (const auto known = m_files.constFind(file.path); known != m_files.cend()) {
        return known->song.id;
    }
    // The same name and size where another one is gone: it was moved.
    const QString name = QFileInfo(file.path).fileName();
    for (const File& other : m_files) {
        if (other.disk.size == file.size && QFileInfo(other.disk.path).fileName() == name &&
            !QFileInfo::exists(other.disk.path)) {
            return other.song.id;
        }
    }
    return u"file:"_s + QUuid::createUuid().toString(QUuid::Id128);
}

void OwnFiles::take(const QList<FileRead>& read)
{
    if (read.isEmpty()) {
        return;
    }
    m_store.begin();
    for (const FileRead& one : read) {
        Song song;
        song.id = idFor(one.file);
        song.title = one.tags.title;
        song.album.name = one.tags.album;
        song.length = one.tags.length;
        song.cover = one.cover;
        for (const QString& artist : one.tags.artists) {
            song.artists.append({artist, {}});
        }
        // It may have been taken away while its folder was read.
        const bool kept =
            std::ranges::any_of(m_folders, [&one](const Folder& folder) { return folder.id == one.folder; });
        const File file{.disk = one.file,
                        .song = song,
                        .folder = kept ? one.folder : m_files.value(one.file.path).folder,
                        .albumArtist = one.tags.albumArtist,
                        .disc = one.tags.disc,
                        .track = one.tags.track};
        if (const QString before = m_paths.value(song.id); !before.isEmpty() && before != one.file.path) {
            m_files.remove(before);
            QSqlQuery gone = m_store.prepared(u"DELETE FROM files WHERE path = ?"_s);
            gone.addBindValue(before);
            Store::run(gone);
        }
        m_store.keepSong(song, true);
        QSqlQuery query = m_store.prepared(u"INSERT OR REPLACE INTO files VALUES (?, ?, ?, ?, ?, ?, ?, ?)"_s);
        query.addBindValue(one.file.path);
        query.addBindValue(song.id);
        query.addBindValue(file.folder);
        query.addBindValue(one.file.size);
        query.addBindValue(one.file.changed);
        query.addBindValue(file.albumArtist.isNull() ? u""_s : file.albumArtist);
        query.addBindValue(file.disc);
        query.addBindValue(file.track);
        Store::run(query);
        m_files.insert(one.file.path, file);
        m_paths.insert(song.id, one.file.path);
    }
    m_store.commit();
    forgetLists();
    Q_EMIT changed();
}

void OwnFiles::setFolderOf(const QString& path, qint64 folder)
{
    m_files[path].folder = folder;
    QSqlQuery query = m_store.prepared(u"UPDATE files SET folder = ? WHERE path = ?"_s);
    query.addBindValue(folder);
    query.addBindValue(path);
    Store::run(query);
}

void OwnFiles::takeResult(const ReadResult& result)
{
    bool some = false;
    for (Folder& folder : m_folders) {
        // The place where a drive is connected often stays behind, empty.
        const bool there = result.there.contains(folder.id) &&
                           (folder.songs == 0 || std::ranges::any_of(result.found, [&folder](qint64 one) {
                                return one == folder.id;
                            }));
        some = some || folder.there != there;
        folder.there = there;
    }
    m_store.begin();
    const QStringList paths = m_files.keys();
    for (const QString& path : paths) {
        const qint64 id = m_files.value(path).folder;
        const auto folder =
            std::ranges::find_if(std::as_const(m_folders), [id](const Folder& one) { return one.id == id; });
        if (folder != m_folders.cend() && folder->there && !result.found.contains(path)) {
            setFolderOf(path, 0);
            some = true;
        }
    }
    m_store.commit();
    if (some) {
        forgetLists();
        Q_EMIT changed();
    }
    if (m_watches) {
        const QStringList watched = m_watcher.directories();
        if (!watched.isEmpty()) {
            m_watcher.removePaths(watched);
        }
        if (!result.folders.isEmpty()) {
            m_watcher.addPaths(result.folders.first(std::min(kMostWatched, result.folders.size())));
        }
    }
}

void OwnFiles::finishOpening(const QStringList& paths, const ReadResult& result)
{
    QStringList inside = result.found.keys();
    std::ranges::sort(inside, inOrder());
    QStringList files;
    for (const QString& path : paths) {
        if (!QFileInfo(path).isDir()) {
            files.append(QFileInfo(path).absoluteFilePath());
            continue;
        }
        const QString folder = QDir::cleanPath(path);
        std::ranges::copy_if(inside, std::back_inserter(files),
                             [&folder](const QString& one) { return isIn(one, folder); });
    }
    QList<Song> songs;
    for (const QString& path : std::as_const(files)) {
        const auto file = m_files.constFind(path);
        if (file != m_files.cend() && !result.refused.contains(path)) {
            songs.append(file->song);
        }
    }
    Q_EMIT opened(songs, result.refused);
}

QList<const OwnFiles::File*> OwnFiles::listed() const
{
    QSet<qint64> there;
    for (const Folder& folder : m_folders) {
        if (folder.there) {
            there.insert(folder.id);
        }
    }
    QList<const File*> files;
    for (const File& file : m_files) {
        if (there.contains(file.folder)) {
            files.append(&file);
        }
    }
    // As they stand on the record, and in the folder when nothing says how.
    std::ranges::sort(files, [](const File* a, const File* b) {
        return std::tie(a->disc, a->track, a->disk.path) < std::tie(b->disc, b->track, b->disk.path);
    });
    return files;
}

const QList<Song>& OwnFiles::songs() const
{
    if (!m_songs) {
        const QCollator order = inOrder();
        QList<std::pair<QCollatorSortKey, const File*>> sorted;
        const QList<const File*> files = listed();
        sorted.reserve(files.size());
        for (const File* file : files) {
            sorted.append({order.sortKey(file->song.title), file});
        }
        std::ranges::stable_sort(sorted, [](const auto& a, const auto& b) { return a.first < b.first; });
        m_songs.emplace();
        m_songs->reserve(sorted.size());
        for (const auto& one : std::as_const(sorted)) {
            m_songs->append(one.second->song);
        }
    }
    return *m_songs;
}

QList<Card> OwnFiles::albums() const
{
    QList<Card> albums;
    QHash<QString, qsizetype> known;
    for (const File* file : listed()) {
        if (file->song.album.name.isEmpty()) {
            continue;
        }
        // Two records may have one name; without the artist of the album, its folder tells them apart.
        const QString of =
            file->albumArtist.isEmpty() ? QFileInfo(file->disk.path).path() : file->albumArtist;
        const QString key = QString(file->song.album.name + u'\n' + of).toCaseFolded();
        if (!known.contains(key)) {
            known.insert(key, albums.size());
            albums.append(
                {.kind = Kind::Album,
                 .id = u"file:album:"_s + key,
                 .title = file->song.album.name,
                 .line = file->albumArtist.isEmpty() ? file->song.artistNames() : file->albumArtist});
        }
        Card& album = albums[known.value(key)];
        album.songs.append(file->song);
        if (file->albumArtist.isEmpty() && album.line != file->song.artistNames()) {
            album.line = tr("Various artists");
        }
    }
    for (Card& album : albums) {
        album.picture = firstCover(album.songs);
    }
    sortByTitle(albums);
    return albums;
}

QList<Card> OwnFiles::artists() const
{
    QList<Card> artists;
    QHash<QString, qsizetype> known;
    for (const File* file : listed()) {
        for (const core::Credit& artist : file->song.artists) {
            const QString key = artist.name.toCaseFolded();
            if (!known.contains(key)) {
                known.insert(key, artists.size());
                artists.append({.kind = Kind::Artist, .id = u"file:artist:"_s + key, .title = artist.name});
            }
            artists[known.value(key)].songs.append(file->song);
        }
    }
    for (Card& artist : artists) {
        artist.picture = firstCover(artist.songs);
    }
    sortByTitle(artists);
    return artists;
}

QList<Card> OwnFiles::subfolders() const
{
    QList<Card> folders;
    QHash<QString, qsizetype> known;
    for (const File* file : listed()) {
        const QString path = QFileInfo(file->disk.path).path();
        if (!known.contains(path)) {
            known.insert(path, folders.size());
            const QString name = QFileInfo(path).fileName();
            folders.append({.kind = Kind::Folder,
                            .id = u"file:folder:"_s + path,
                            .title = name.isEmpty() ? path : name});
        }
        folders[known.value(path)].songs.append(file->song);
    }
    for (Card& folder : folders) {
        folder.line = folder.songs.size() == 1 ? tr("1 song") : tr("%L1 songs").arg(folder.songs.size());
        folder.picture = firstCover(folder.songs);
    }
    sortByTitle(folders);
    return folders;
}

QList<Song> OwnFiles::find(const QString& words) const
{
    const QStringList wanted = words.simplified().split(u' ', Qt::SkipEmptyParts);
    QList<Song> found;
    if (wanted.isEmpty()) {
        return found;
    }
    std::ranges::copy_if(songs(), std::back_inserter(found), [&wanted](const Song& song) {
        const QString all = song.title + u' ' + song.artistNames() + u' ' + song.album.name;
        return std::ranges::all_of(
            wanted, [&all](const QString& word) { return all.contains(word, Qt::CaseInsensitive); });
    });
    return found;
}

} // namespace olivia::services
