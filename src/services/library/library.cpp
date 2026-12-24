#include "services/library/library.h"

#include "services/logging.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Queue;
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
        }};
    return kVersions;
}

QString nameOf(core::Kind kind)
{
    switch (kind) {
    case core::Kind::Album:
        return u"album"_s;
    case core::Kind::Artist:
        return u"artist"_s;
    case core::Kind::Playlist:
        return u"playlist"_s;
    case core::Kind::Mood:
        return u"mood"_s;
    case core::Kind::Song:
        break;
    }
    return u"song"_s;
}

const QString kPosition = u"position"_s;
const QString kListName = u"listName"_s;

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

Library::Library(const QString& file, QObject* parent)
    : QObject(parent)
    , m_name(u"library-"_s + QUuid::createUuid().toString(QUuid::Id128))
{
    m_kept = open(file);
    if (!m_kept) {
        qCWarning(lcLibrary) << "the library is not kept:" << m_store.lastError().text();
        m_store.close();
        open(u":memory:"_s);
    }
    m_liked = idsIn(u"likes"_s, u"song"_s);
    m_notForMe = idsIn(u"not_for_me"_s, u"song"_s);
    m_likedPages = idsIn(u"liked_pages"_s, u"page"_s);
}

Library::~Library()
{
    m_store.close();
    m_store = {};
    QSqlDatabase::removeDatabase(m_name);
}

bool Library::open(const QString& file)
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

bool Library::run(const QString& statement) const
{
    QSqlQuery query(m_store);
    if (query.exec(statement)) {
        return true;
    }
    qCWarning(lcLibrary) << "refused:" << query.lastError().text();
    return false;
}

bool Library::run(QSqlQuery& query)
{
    if (query.exec()) {
        return true;
    }
    qCWarning(lcLibrary) << "refused:" << query.lastError().text();
    return false;
}

QSqlQuery Library::prepared(const QString& statement) const
{
    QSqlQuery query(m_store);
    query.setForwardOnly(true);
    query.prepare(statement);
    return query;
}

void Library::keepSong(const Song& song)
{
    // What is known of a song never gets less: a list may come without its album or length.
    QSqlQuery query =
        prepared(u"INSERT INTO songs VALUES (?, ?, ?, ?, ?, ?, ?, ?) ON CONFLICT(id) DO UPDATE SET title = "
                 u"excluded.title,"
                 " artists = excluded.artists, album = iif(excluded.album = '', album, excluded.album),"
                 " album_id = iif(excluded.album_id = '', album_id, excluded.album_id),"
                 " seconds = iif(excluded.seconds = 0, seconds, excluded.seconds),"
                 " cover = iif(excluded.cover = '', cover, excluded.cover), explicit = excluded.explicit"_s);
    // A null string would be NULL, which the columns do not take.
    const auto text = [](const QString& value) { return value.isNull() ? u""_s : value; };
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

QList<Song> Library::songsOf(QSqlQuery& query) const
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

QSet<QString> Library::idsIn(const QString& table, const QString& column) const
{
    QSet<QString> ids;
    QSqlQuery query = prepared(u"SELECT "_s + column + u" FROM "_s + table);
    run(query);
    while (query.next()) {
        ids.insert(query.value(0).toString());
    }
    return ids;
}

void Library::setLiked(const Song& song, bool liked)
{
    if (song.id.isEmpty() || liked == isLiked(song.id)) {
        return;
    }
    if (liked) {
        keepSong(song);
        QSqlQuery query = prepared(u"INSERT INTO likes VALUES (?, ?)"_s);
        query.addBindValue(song.id);
        query.addBindValue(QDateTime::currentMSecsSinceEpoch());
        run(query);
        m_liked.insert(song.id);
        takeBackNotForMe(song.id);
    } else {
        QSqlQuery query = prepared(u"DELETE FROM likes WHERE song = ?"_s);
        query.addBindValue(song.id);
        run(query);
        m_liked.remove(song.id);
    }
    m_likedArtists.reset();
    Q_EMIT likedChanged(song.id, liked);
}

QList<Song> Library::liked() const
{
    QSqlQuery query = prepared(
        u"SELECT songs.* FROM likes JOIN songs ON songs.id = song ORDER BY at DESC, likes.rowid DESC"_s);
    return songsOf(query);
}

void Library::setLiked(const core::Card& card, bool liked)
{
    if (card.id.isEmpty() || liked == isPageLiked(card.id)) {
        return;
    }
    if (liked) {
        const auto text = [](const QString& value) { return value.isNull() ? u""_s : value; };
        QSqlQuery query = prepared(u"INSERT INTO liked_pages VALUES (?, ?, ?, ?, ?, ?)"_s);
        query.addBindValue(card.id);
        query.addBindValue(nameOf(card.kind));
        query.addBindValue(text(card.title));
        query.addBindValue(text(card.line));
        query.addBindValue(text(card.picture.toString(QUrl::FullyEncoded)));
        query.addBindValue(QDateTime::currentMSecsSinceEpoch());
        run(query);
        m_likedPages.insert(card.id);
    } else {
        QSqlQuery query = prepared(u"DELETE FROM liked_pages WHERE page = ?"_s);
        query.addBindValue(card.id);
        run(query);
        m_likedPages.remove(card.id);
    }
    m_likedArtists.reset();
    Q_EMIT likedPageChanged(card.id, liked);
}

QList<core::Card> Library::likedPages(core::Kind kind) const
{
    QList<core::Card> cards;
    QSqlQuery query = prepared(
        u"SELECT page, title, line, picture FROM liked_pages WHERE kind = ? ORDER BY at DESC, rowid DESC"_s);
    query.addBindValue(nameOf(kind));
    if (!run(query)) {
        return cards;
    }
    while (query.next()) {
        cards.append({.kind = kind,
                      .id = query.value(0).toString(),
                      .title = query.value(1).toString(),
                      .line = query.value(2).toString(),
                      .picture = QUrl(query.value(3).toString())});
    }
    return cards;
}

void Library::setNotForMe(const Song& song)
{
    if (song.id.isEmpty() || isNotForMe(song.id)) {
        return;
    }
    setLiked(song, false);
    keepSong(song);
    QSqlQuery query = prepared(u"INSERT INTO not_for_me VALUES (?, ?)"_s);
    query.addBindValue(song.id);
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    run(query);
    m_notForMe.insert(song.id);
}

void Library::takeBackNotForMe(const QString& songId)
{
    if (m_notForMe.remove(songId)) {
        QSqlQuery query = prepared(u"DELETE FROM not_for_me WHERE song = ?"_s);
        query.addBindValue(songId);
        run(query);
    }
}

void Library::addPlay(const Song& song, std::chrono::milliseconds heard, const QDateTime& at)
{
    if (song.id.isEmpty()) {
        return;
    }
    keepSong(song);
    QSqlQuery query = prepared(u"INSERT INTO plays VALUES (?, ?, ?)"_s);
    query.addBindValue(song.id);
    query.addBindValue(at.toMSecsSinceEpoch());
    query.addBindValue(static_cast<qint64>(heard.count()));
    run(query);
    Q_EMIT played();
}

QList<Song> Library::recentlyPlayed(int most) const
{
    QSqlQuery query = prepared(u"SELECT songs.* FROM (SELECT song, max(at) AS last FROM plays GROUP BY song)"
                               " JOIN songs ON songs.id = song ORDER BY last DESC LIMIT ?"_s);
    query.addBindValue(most);
    return songsOf(query);
}

QList<Song> Library::known(int most) const
{
    QSqlQuery query =
        prepared(u"SELECT songs.* FROM songs WHERE id IN (SELECT song FROM plays) OR id IN (SELECT song "
                 "FROM likes) ORDER BY random() LIMIT ?"_s);
    query.addBindValue(most);
    return songsOf(query);
}

QList<Song> Library::playedSince(const QDateTime& since) const
{
    QSqlQuery query =
        prepared(u"SELECT songs.* FROM songs WHERE id IN (SELECT song FROM plays WHERE at >= ?)"_s);
    query.addBindValue(since.toMSecsSinceEpoch());
    return songsOf(query);
}

QList<Song> Library::favourites(int most) const
{
    // A like weighs as much as three plays, and what was heard long ago weighs less.
    QSqlQuery query = prepared(u"SELECT songs.*, (SELECT total(CASE WHEN at > ? THEN 1.0 ELSE 0.3 END) FROM "
                               u"plays WHERE song = songs.id)"
                               " + 3 * (SELECT count(*) FROM likes WHERE song = songs.id) AS weight"
                               " FROM songs WHERE weight > 0 ORDER BY weight DESC, title LIMIT 200"_s);
    constexpr int kLately = 30;
    query.addBindValue(QDateTime::currentDateTime().addDays(-kLately).toMSecsSinceEpoch());
    QList<Song> chosen;
    QSet<QString> artists;
    const QList<Song> songs = songsOf(query);
    for (const Song& song : songs) {
        const QString artist = song.artists.isEmpty() ? QString() : song.artists.first().name.toCaseFolded();
        if (chosen.size() < most && !artists.contains(artist)) {
            artists.insert(artist);
            chosen.append(song);
        }
    }
    return chosen;
}

bool Library::isFavoured(const Song& song) const
{
    if (!m_likedArtists) {
        m_likedArtists.emplace();
        const QList<core::Card> artists = likedPages(core::Kind::Artist);
        for (const core::Card& artist : artists) {
            m_likedArtists->insert(artist.title.toCaseFolded());
        }
        const QList<Song> songs = liked();
        for (const Song& one : songs) {
            for (const core::Credit& artist : one.artists) {
                m_likedArtists->insert(artist.name.toCaseFolded());
            }
        }
    }
    return std::ranges::any_of(song.artists, [this](const core::Credit& artist) {
        return m_likedArtists->contains(artist.name.toCaseFolded());
    });
}

QList<Library::Play> Library::clearPlays()
{
    QList<Play> plays;
    QSqlQuery query = prepared(u"SELECT song, at, heard FROM plays"_s);
    run(query);
    while (query.next()) {
        plays.append({.songId = query.value(0).toString(),
                      .at = QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong()),
                      .heard = std::chrono::milliseconds(query.value(2).toLongLong())});
    }
    run(u"DELETE FROM plays"_s);
    // The mixes tell what was heard as well.
    run(u"DELETE FROM lists"_s);
    Q_EMIT played();
    return plays;
}

void Library::restorePlays(const QList<Play>& plays)
{
    m_store.transaction();
    for (const Play& play : plays) {
        QSqlQuery query = prepared(u"INSERT INTO plays VALUES (?, ?, ?)"_s);
        query.addBindValue(play.songId);
        query.addBindValue(play.at.toMSecsSinceEpoch());
        query.addBindValue(static_cast<qint64>(play.heard.count()));
        run(query);
    }
    m_store.commit();
    Q_EMIT played();
}

void Library::keepList(const QString& name, const QList<Song>& songs)
{
    constexpr int kLongest = 7;
    const QDateTime now = QDateTime::currentDateTime();
    m_store.transaction();
    QSqlQuery old = prepared(u"DELETE FROM lists WHERE name = ? OR at < ?"_s);
    old.addBindValue(name);
    old.addBindValue(now.addDays(-kLongest).toMSecsSinceEpoch());
    run(old);
    for (qsizetype place = 0; place < songs.size(); ++place) {
        keepSong(songs.at(place));
        QSqlQuery query = prepared(u"INSERT INTO lists VALUES (?, ?, ?, ?)"_s);
        query.addBindValue(name);
        query.addBindValue(now.toMSecsSinceEpoch());
        query.addBindValue(place);
        query.addBindValue(songs.at(place).id);
        run(query);
    }
    if (!m_store.commit()) {
        m_store.rollback();
    }
}

QList<Song> Library::list(const QString& name, const QDateTime& since) const
{
    QSqlQuery query = prepared(
        u"SELECT songs.* FROM lists JOIN songs ON songs.id = song WHERE name = ? AND at >= ? ORDER BY place"_s);
    query.addBindValue(name);
    query.addBindValue(since.toMSecsSinceEpoch());
    return songsOf(query);
}

void Library::keepState(const QString& name, const QString& value)
{
    QSqlQuery query = prepared(u"INSERT OR REPLACE INTO state VALUES (?, ?)"_s);
    query.addBindValue(name);
    query.addBindValue(value.isNull() ? u""_s : value);
    run(query);
}

QString Library::state(const QString& name) const
{
    QSqlQuery query = prepared(u"SELECT value FROM state WHERE name = ?"_s);
    query.addBindValue(name);
    return run(query) && query.next() ? query.value(0).toString() : QString();
}

void Library::keepSession(const Session& session)
{
    m_store.transaction();
    run(u"DELETE FROM queue"_s);
    const auto keep = [this](const QString& part, const QList<Song>& songs) {
        for (qsizetype place = 0; place < songs.size(); ++place) {
            keepSong(songs.at(place));
            QSqlQuery query = prepared(u"INSERT INTO queue VALUES (?, ?, ?)"_s);
            query.addBindValue(part);
            query.addBindValue(place);
            query.addBindValue(songs.at(place).id);
            run(query);
        }
    };
    const auto one = [](const std::optional<Song>& song) {
        return song ? QList<Song>{*song} : QList<Song>();
    };
    keep(u"current"_s, one(session.songs.current));
    keep(u"chosen"_s, one(session.songs.chosen));
    keep(u"queued"_s, session.songs.queued);
    keep(u"list"_s, session.songs.list);
    keep(u"picked"_s, session.songs.picked);
    keepState(kPosition, QString::number(session.position.count()));
    keepState(kListName, session.songs.listName);
    if (!m_store.commit()) {
        m_store.rollback();
    }
}

Library::Session Library::session() const
{
    const auto part = [this](const QString& name) {
        QSqlQuery query = prepared(
            u"SELECT songs.* FROM queue JOIN songs ON songs.id = song WHERE part = ? ORDER BY place"_s);
        query.addBindValue(name);
        return songsOf(query);
    };
    const auto one = [&part](const QString& name) {
        const QList<Song> songs = part(name);
        return songs.isEmpty() ? std::nullopt : std::optional(songs.first());
    };
    Session session;
    session.songs = {.current = one(u"current"_s),
                     .chosen = one(u"chosen"_s),
                     .queued = part(u"queued"_s),
                     .list = part(u"list"_s),
                     .picked = part(u"picked"_s),
                     .listName = state(kListName)};
    session.position = std::chrono::milliseconds(qMax(0LL, state(kPosition).toLongLong()));
    return session;
}

} // namespace olivia::services
