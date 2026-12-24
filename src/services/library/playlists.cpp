#include "services/library/playlists.h"

#include "services/library/store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Song;

namespace {

constexpr int kPictureSide = 600;

/// A null string would be NULL, which the columns do not take.
QString text(const QString& value)
{
    return value.isNull() ? u""_s : value;
}

} // namespace

Playlists::Playlists(Store& store, QString pictures, QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_pictures(std::move(pictures))
{}

Playlists::~Playlists() = default;

QList<Playlists::Playlist> Playlists::read(const QString& where, qint64 id) const
{
    QList<Playlist> found;
    QSqlQuery query = m_store.prepared(
        u"SELECT id, name, folder, pinned, picture, link, imported, (SELECT count(*) FROM playlist_songs"
        u" WHERE playlist = playlists.id) FROM playlists "_s +
        where + u" ORDER BY id DESC"_s);
    if (id != 0) {
        query.addBindValue(id);
    }
    m_store.run(query);
    while (query.next()) {
        found.append({.id = query.value(0).toLongLong(),
                      .name = query.value(1).toString(),
                      .folder = query.value(2).toLongLong(),
                      .pinned = query.value(3).toBool(),
                      .picture = QUrl(query.value(4).toString()),
                      .link = query.value(5).toString(),
                      .imported = query.value(6).toBool(),
                      .songs = query.value(7).toLongLong()});
    }
    return found;
}

QList<Playlists::Playlist> Playlists::all() const
{
    return read({});
}

std::optional<Playlists::Playlist> Playlists::playlist(qint64 id) const
{
    const QList<Playlist> found = id == 0 ? QList<Playlist>() : read(u"WHERE id = ?"_s, id);
    return found.isEmpty() ? std::nullopt : std::optional(found.first());
}

QList<Playlists::Folder> Playlists::folders() const
{
    QList<Folder> found;
    QSqlQuery query = m_store.prepared(u"SELECT id, name, (SELECT count(*) FROM playlists WHERE folder ="
                                       " folders.id) FROM folders ORDER BY name COLLATE NOCASE"_s);
    m_store.run(query);
    while (query.next()) {
        found.append({.id = query.value(0).toLongLong(),
                      .name = query.value(1).toString(),
                      .playlists = query.value(2).toLongLong()});
    }
    return found;
}

QList<Song> Playlists::songs(qint64 id) const
{
    QSqlQuery query = m_store.prepared(u"SELECT songs.* FROM playlist_songs JOIN songs ON songs.id = song"
                                       " WHERE playlist = ? ORDER BY place"_s);
    query.addBindValue(id);
    return m_store.songsOf(query);
}

QList<Song> Playlists::faces(qint64 id) const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.*, min(place) AS first FROM playlist_songs JOIN songs ON songs.id = song"
        " WHERE playlist = ? AND cover <> '' GROUP BY cover ORDER BY first LIMIT 4"_s);
    query.addBindValue(id);
    return m_store.songsOf(query);
}

QSet<qint64> Playlists::with(const QString& songId) const
{
    QSet<qint64> found;
    QSqlQuery query = m_store.prepared(u"SELECT playlist FROM playlist_songs WHERE song = ?"_s);
    query.addBindValue(songId);
    m_store.run(query);
    while (query.next()) {
        found.insert(query.value(0).toLongLong());
    }
    return found;
}

qint64 Playlists::add(const Playlist& playlist, const QList<Song>& songs)
{
    m_store.begin();
    QSqlQuery query =
        m_store.prepared(u"INSERT INTO playlists (name, folder, pinned, picture, link, imported)"
                         " VALUES (?, ?, ?, ?, ?, ?)"_s);
    query.addBindValue(text(playlist.name));
    query.addBindValue(playlist.folder);
    query.addBindValue(playlist.pinned ? 1 : 0);
    query.addBindValue(text(playlist.picture.toString(QUrl::FullyEncoded)));
    query.addBindValue(text(playlist.link));
    query.addBindValue(playlist.imported ? 1 : 0);
    m_store.run(query);
    const qint64 id = query.lastInsertId().toLongLong();
    writeSongs(id, songs);
    m_store.commit();
    Q_EMIT changed();
    return id;
}

void Playlists::change(const Playlist& playlist)
{
    const std::optional<Playlist> before = this->playlist(playlist.id);
    if (!before) {
        return;
    }
    QSqlQuery query = m_store.prepared(
        u"UPDATE playlists SET name = ?, folder = ?, pinned = ?, picture = ? WHERE id = ?"_s);
    query.addBindValue(text(playlist.name));
    query.addBindValue(playlist.folder);
    query.addBindValue(playlist.pinned ? 1 : 0);
    query.addBindValue(text(playlist.picture.toString(QUrl::FullyEncoded)));
    query.addBindValue(playlist.id);
    m_store.run(query);
    if (before->picture != playlist.picture) {
        forgetPicture(before->picture);
    }
    Q_EMIT changed();
}

void Playlists::remove(qint64 id)
{
    const std::optional<Playlist> gone = playlist(id);
    if (!gone) {
        return;
    }
    m_store.begin();
    for (const QString& statement :
         {u"DELETE FROM playlist_songs WHERE playlist = ?"_s, u"DELETE FROM playlists WHERE id = ?"_s}) {
        QSqlQuery query = m_store.prepared(statement);
        query.addBindValue(id);
        m_store.run(query);
    }
    m_store.commit();
    forgetPicture(gone->picture);
    Q_EMIT changed();
}

void Playlists::writeSongs(qint64 id, const QList<Song>& songs)
{
    QSqlQuery old = m_store.prepared(u"DELETE FROM playlist_songs WHERE playlist = ?"_s);
    old.addBindValue(id);
    m_store.run(old);
    for (qsizetype place = 0; place < songs.size(); ++place) {
        m_store.keepSong(songs.at(place));
        QSqlQuery query = m_store.prepared(u"INSERT OR IGNORE INTO playlist_songs VALUES (?, ?, ?)"_s);
        query.addBindValue(id);
        query.addBindValue(place);
        query.addBindValue(songs.at(place).id);
        m_store.run(query);
    }
}

void Playlists::setSongs(qint64 id, const QList<Song>& songs)
{
    m_store.begin();
    writeSongs(id, songs);
    m_store.commit();
    Q_EMIT songsChanged(id);
    Q_EMIT changed();
}

qsizetype Playlists::addSongs(qint64 id, const QList<Song>& songs)
{
    QList<Song> all = this->songs(id);
    QSet<QString> known;
    for (const Song& song : std::as_const(all)) {
        known.insert(song.id);
    }
    const qsizetype before = all.size();
    for (const Song& song : songs) {
        if (!song.id.isEmpty() && !known.contains(song.id)) {
            known.insert(song.id);
            all.append(song);
        }
    }
    if (all.size() > before) {
        setSongs(id, all);
    }
    return all.size() - before;
}

qint64 Playlists::addFolder(const QString& name)
{
    const QList<Folder> known = folders();
    const auto same = std::ranges::find_if(
        known, [&name](const Folder& folder) { return folder.name.compare(name, Qt::CaseInsensitive) == 0; });
    if (same != known.end()) {
        return same->id;
    }
    QSqlQuery query = m_store.prepared(u"INSERT INTO folders (name) VALUES (?)"_s);
    query.addBindValue(text(name));
    m_store.run(query);
    const qint64 id = query.lastInsertId().toLongLong();
    Q_EMIT changed();
    return id;
}

void Playlists::renameFolder(qint64 id, const QString& name)
{
    QSqlQuery query = m_store.prepared(u"UPDATE folders SET name = ? WHERE id = ?"_s);
    query.addBindValue(text(name));
    query.addBindValue(id);
    m_store.run(query);
    Q_EMIT changed();
}

void Playlists::removeFolder(qint64 id)
{
    m_store.begin();
    for (const QString& statement :
         {u"UPDATE playlists SET folder = 0 WHERE folder = ?"_s, u"DELETE FROM folders WHERE id = ?"_s}) {
        QSqlQuery query = m_store.prepared(statement);
        query.addBindValue(id);
        m_store.run(query);
    }
    m_store.commit();
    Q_EMIT changed();
}

QUrl Playlists::keepPicture(const QImage& picture) const
{
    if (picture.isNull() || !QDir().mkpath(m_pictures)) {
        return {};
    }
    const int side = std::min(picture.width(), picture.height());
    const QImage square =
        picture.copy((picture.width() - side) / 2, (picture.height() - side) / 2, side, side);
    const QString file =
        QDir(m_pictures).filePath(QUuid::createUuid().toString(QUuid::WithoutBraces) + u".png"_s);
    const int kept = std::min(side, kPictureSide);
    return square.scaled(kept, kept, Qt::IgnoreAspectRatio, Qt::SmoothTransformation).save(file)
               ? QUrl::fromLocalFile(file)
               : QUrl();
}

void Playlists::forgetPicture(const QUrl& picture) const
{
    // Only a copy of Olivia's own.
    const QFileInfo file(picture.toLocalFile());
    if (picture.isLocalFile() && file.dir() == QDir(m_pictures)) {
        QFile::remove(file.filePath());
    }
}

} // namespace olivia::services
