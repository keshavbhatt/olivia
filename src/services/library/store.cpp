#include "services/library/store.h"

#include "services/logging.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Song;

namespace {

/// Each entry takes the file one version further; released ones never change.
const QList<QStringList>& versions()
{
    static const QList<QStringList> kVersions{
        {
            u"CREATE TABLE songs (id TEXT PRIMARY KEY, title TEXT NOT NULL, artists TEXT NOT NULL, album "
            u"TEXT "
            u"NOT NULL,"
            " album_id TEXT NOT NULL, seconds INTEGER NOT NULL, cover TEXT NOT NULL, explicit INTEGER NOT NULL)"_s,
            u"CREATE TABLE likes (song TEXT PRIMARY KEY REFERENCES songs(id), at INTEGER NOT NULL)"_s,
            u"CREATE TABLE not_for_me (song TEXT PRIMARY KEY REFERENCES songs(id), at INTEGER NOT NULL)"_s,
            u"CREATE TABLE plays (song TEXT NOT NULL REFERENCES songs(id), at INTEGER NOT NULL, heard INTEGER NOT NULL)"_s,
            u"CREATE INDEX plays_at ON plays(at)"_s,
            u"CREATE TABLE queue (part TEXT NOT NULL, place INTEGER NOT NULL, song TEXT NOT NULL REFERENCES songs(id))"_s,
            u"CREATE TABLE state (name TEXT PRIMARY KEY, value TEXT NOT NULL)"_s,
        },
        {
            u"CREATE TABLE liked_pages (page TEXT PRIMARY KEY, kind TEXT NOT NULL, title TEXT NOT NULL,"
            " line TEXT NOT NULL, picture TEXT NOT NULL, at INTEGER NOT NULL)"_s,
        },
        {
            u"CREATE TABLE lists (name TEXT NOT NULL, at INTEGER NOT NULL, place INTEGER NOT NULL,"
            " song TEXT NOT NULL REFERENCES songs(id))"_s,
        },
        {
            u"CREATE TABLE folders (id INTEGER PRIMARY KEY, name TEXT NOT NULL)"_s,
            u"CREATE TABLE playlists (id INTEGER PRIMARY KEY, name TEXT NOT NULL, folder INTEGER NOT NULL,"
            " pinned INTEGER NOT NULL, picture TEXT NOT NULL, link TEXT NOT NULL, imported INTEGER NOT NULL)"_s,
            u"CREATE TABLE playlist_songs (playlist INTEGER NOT NULL, place INTEGER NOT NULL,"
            " song TEXT NOT NULL REFERENCES songs(id), PRIMARY KEY (playlist, song))"_s,
        },
        {
            u"CREATE TABLE music_folders (id INTEGER PRIMARY KEY, path TEXT NOT NULL UNIQUE)"_s,
            u"CREATE TABLE files (path TEXT PRIMARY KEY, song TEXT NOT NULL REFERENCES songs(id),"
            " folder INTEGER NOT NULL, size INTEGER NOT NULL, changed INTEGER NOT NULL,"
            " album_artist TEXT NOT NULL, disc INTEGER NOT NULL, track INTEGER NOT NULL)"_s,
        },
        {
            u"CREATE TABLE offline (song TEXT PRIMARY KEY REFERENCES songs(id), state INTEGER NOT NULL,"
            " name TEXT NOT NULL, place INTEGER NOT NULL, bytes INTEGER NOT NULL)"_s,
        },
        {
            u"CREATE TABLE lyrics (song TEXT PRIMARY KEY REFERENCES songs(id), kind INTEGER NOT NULL,"
            " words TEXT NOT NULL, at INTEGER NOT NULL, chosen INTEGER NOT NULL)"_s,
        },
        {
            u"CREATE TABLE loudness (song TEXT PRIMARY KEY, lufs REAL NOT NULL)"_s,
        },
        {
            u"CREATE TABLE artists_not_for_me (page TEXT PRIMARY KEY, title TEXT NOT NULL,"
            " picture TEXT NOT NULL, at INTEGER NOT NULL)"_s,
        },
        {
            u"CREATE TABLE gone_songs (song TEXT PRIMARY KEY)"_s,
        },
        {
            u"CREATE TABLE not_music (song TEXT PRIMARY KEY, cuts TEXT NOT NULL, at INTEGER NOT NULL)"_s,
        },
        {
            u"CREATE INDEX plays_song ON plays(song, at)"_s,
            u"CREATE INDEX playlist_songs_song ON playlist_songs(song)"_s,
        },
        {
            u"CREATE TABLE hidden_on_home (name TEXT PRIMARY KEY, at INTEGER NOT NULL)"_s,
        }};
    return kVersions;
}

QString written(const QList<core::Credit>& artists)
{
    QJsonArray array;
    for (const core::Credit& artist : artists) {
        array.append(QJsonObject{{u"name"_s, artist.name}, {u"id"_s, artist.id}});
    }
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

QList<core::Credit> readArtists(const QString& written)
{
    QList<core::Credit> artists;
    const QJsonArray array = QJsonDocument::fromJson(written.toUtf8()).array();
    for (const QJsonValue& artist : array) {
        artists.append({.name = artist[u"name"].toString(), .id = artist[u"id"].toString()});
    }
    return artists;
}

} // namespace

Store::Store(const QString& file)
    : m_name(u"library-"_s + QUuid::createUuid().toString(QUuid::Id128))
{
    m_kept = open(file);
    if (!m_kept) {
        qCWarning(lcLibrary) << "the library is not kept:" << m_store.lastError().text();
        m_store.close();
        open(u":memory:"_s);
    }
}

Store::~Store()
{
    m_store.close();
    m_store = {};
    QSqlDatabase::removeDatabase(m_name);
}

bool Store::open(const QString& file)
{
    m_store = QSqlDatabase::addDatabase(u"QSQLITE"_s, m_name);
    m_store.setDatabaseName(file);
    if (!m_store.open() || !run(u"PRAGMA journal_mode = WAL"_s) || !run(u"PRAGMA synchronous = NORMAL"_s)) {
        return false;
    }
    QSqlQuery asked(u"PRAGMA user_version"_s, m_store);
    const qsizetype known = asked.next() ? asked.value(0).toLongLong() : -1;
    asked.finish();
    if (known < 0 || known > versions().size()) {
        return false; // damaged, or written by a newer Olivia
    }
    for (qsizetype version = known; version < versions().size(); ++version) {
        bool done = m_store.transaction();
        for (const QString& statement : versions().at(version)) {
            done = done && run(statement);
        }
        done = done && run(u"PRAGMA user_version = "_s + QString::number(version + 1));
        if (!done || !m_store.commit()) {
            m_store.rollback();
            return false;
        }
    }
    return true;
}

bool Store::run(const QString& statement) const
{
    QSqlQuery query(m_store);
    if (query.exec(statement)) {
        return true;
    }
    tellRefused(query.lastError());
    return false;
}

bool Store::run(QSqlQuery& query) const
{
    if (query.exec()) {
        return true;
    }
    tellRefused(query.lastError());
    return false;
}

QSqlQuery Store::prepared(const QString& statement) const
{
    QSqlQuery query(m_store);
    query.setForwardOnly(true);
    query.prepare(statement);
    return query;
}

void Store::begin()
{
    m_store.transaction();
}

bool Store::commit()
{
    if (m_store.commit()) {
        return true;
    }
    tellRefused(m_store.lastError());
    m_store.rollback();
    return false;
}

void Store::tellRefused(const QSqlError& error) const
{
    qCWarning(lcLibrary) << "refused:" << error.text();
    // SQLite's numbers for a file it may not or cannot write.
    static const QStringList kNotWritten{u"8"_s, u"10"_s, u"13"_s, u"778"_s, u"1034"_s};
    if (m_refused && kNotWritten.contains(error.nativeErrorCode())) {
        m_refused();
    }
}

void Store::keepSong(const Song& song, bool anew)
{
    if (anew) {
        QSqlQuery emptied = prepared(u"UPDATE songs SET album = '', seconds = 0, cover = '' WHERE id = ?"_s);
        emptied.addBindValue(song.id);
        run(emptied);
    }
    keepSongs({song});
}

void Store::keepSongs(const QList<Song>& songs)
{
    // A list may come without the album or the length.
    QSqlQuery query =
        prepared(u"INSERT INTO songs VALUES (?, ?, ?, ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET title = "
                 u"excluded.title,"
                 " artists = excluded.artists, album = iif(excluded.album = '', album, excluded.album),"
                 " album_id = iif(excluded.album_id = '', album_id, excluded.album_id),"
                 " seconds = iif(excluded.seconds = 0, seconds, excluded.seconds),"
                 " cover = iif(excluded.cover = '', cover, excluded.cover), explicit = excluded.explicit"_s);
    // A null string would be NULL, which the columns do not take.
    const auto text = [](const QString& value) { return value.isNull() ? u""_s : value; };
    for (const Song& song : songs) {
        query.addBindValue(song.id);
        query.addBindValue(text(song.title));
        query.addBindValue(written(song.artists));
        query.addBindValue(text(song.album.name));
        query.addBindValue(text(song.album.id));
        query.addBindValue(static_cast<qint64>(song.length.count()));
        query.addBindValue(text(song.cover.toString(QUrl::FullyEncoded)));
        query.addBindValue(song.explicitWords ? 1 : 0);
        run(query);
    }
}

QList<Song> Store::songsOf(QSqlQuery& query) const
{
    QList<Song> songs;
    if (!run(query)) {
        return songs;
    }
    while (query.next()) {
        Song song;
        song.id = query.value(0).toString();
        song.title = query.value(1).toString();
        song.artists = readArtists(query.value(2).toString());
        song.album = {.name = query.value(3).toString(), .id = query.value(4).toString()};
        song.length = std::chrono::seconds(query.value(5).toLongLong());
        song.cover = QUrl(query.value(6).toString());
        song.explicitWords = query.value(7).toBool();
        songs.append(song);
    }
    return songs;
}

} // namespace olivia::services
