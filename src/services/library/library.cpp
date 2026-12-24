#include "services/library/library.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Queue;
using core::Song;

namespace {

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
    case core::Kind::Own:
    case core::Kind::Folder:
        break;
    }
    return u"song"_s;
}

const QString kPosition = u"position"_s;
const QString kListName = u"listName"_s;
const QString kLearnsFrom = u"learnsFrom"_s;

} // namespace

Library::Library(const QString& file, QObject* parent)
    : QObject(parent)
    , m_store(file)
    , m_playlists(m_store, QFileInfo(file).dir().filePath(u"pictures"_s))
{
    m_liked = idsIn(u"likes"_s, u"song"_s);
    m_gone = idsIn(u"gone_songs"_s, u"song"_s);
    m_notForMe = idsIn(u"not_for_me"_s, u"song"_s);
    m_likedPages = idsIn(u"liked_pages"_s, u"page"_s);
    readArtistsNotForMe();
    m_learnsFrom = state(kLearnsFrom).toLongLong();
}

Library::~Library() = default;

QSet<QString> Library::idsIn(const QString& table, const QString& column) const
{
    QSet<QString> ids;
    QSqlQuery query = m_store.prepared(u"SELECT "_s + column + u" FROM "_s + table);
    m_store.run(query);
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
        m_store.keepSong(song);
        QSqlQuery query = m_store.prepared(u"INSERT INTO likes VALUES (?, ?)"_s);
        query.addBindValue(song.id);
        query.addBindValue(QDateTime::currentMSecsSinceEpoch());
        m_store.run(query);
        m_liked.insert(song.id);
        takeBackNotForMe(song.id);
    } else {
        QSqlQuery query = m_store.prepared(u"DELETE FROM likes WHERE song = ?"_s);
        query.addBindValue(song.id);
        m_store.run(query);
        m_liked.remove(song.id);
    }
    m_likedArtists.reset();
    Q_EMIT likedChanged(song.id, liked);
}

void Library::setGone(const QString& songId, bool gone)
{
    if (songId.isEmpty() || gone == isGone(songId)) {
        return;
    }
    QSqlQuery query = m_store.prepared(gone ? u"INSERT INTO gone_songs VALUES (?)"_s
                                            : u"DELETE FROM gone_songs WHERE song = ?"_s);
    query.addBindValue(songId);
    m_store.run(query);
    if (gone) {
        m_gone.insert(songId);
    } else {
        m_gone.remove(songId);
    }
    Q_EMIT goneChanged(songId);
}

void Library::swapSong(const Song& song, const Song& other)
{
    if (song.id == other.id || other.id.isEmpty()) {
        return;
    }
    m_store.keepSong(other);
    if (isLiked(song.id)) {
        const bool both = isLiked(other.id);
        QSqlQuery query = m_store.prepared(both ? u"DELETE FROM likes WHERE song = ?"_s
                                                : u"UPDATE likes SET song = ? WHERE song = ?"_s);
        if (!both) {
            query.addBindValue(other.id);
        }
        query.addBindValue(song.id);
        m_store.run(query);
        m_liked.remove(song.id);
        m_liked.insert(other.id);
        m_likedArtists.reset();
        Q_EMIT likedChanged(song.id, false);
        Q_EMIT likedChanged(other.id, true);
    }
    const QSet<qint64> lists = m_playlists.with(song.id);
    for (const qint64 list : lists) {
        QList<Song> songs = m_playlists.songs(list);
        const bool both = std::ranges::find(songs, other.id, &Song::id) != songs.end();
        const auto place = std::ranges::find(songs, song.id, &Song::id);
        if (place != songs.end() && both) {
            songs.erase(place);
        } else if (place != songs.end()) {
            *place = other;
        }
        m_playlists.setSongs(list, songs);
    }
}

qsizetype Library::likedCount() const
{
    return std::ranges::count_if(m_liked, [](const QString& id) { return !core::isRadio(id); });
}

QList<Song> Library::liked() const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM likes JOIN songs ON songs.id = song WHERE song NOT LIKE 'radio:%' ORDER BY at DESC, likes.rowid DESC"_s);
    return m_store.songsOf(query);
}

void Library::setLiked(const core::Card& card, bool liked)
{
    if (card.id.isEmpty() || liked == isPageLiked(card.id)) {
        return;
    }
    if (liked) {
        const auto text = [](const QString& value) { return value.isNull() ? u""_s : value; };
        QSqlQuery query = m_store.prepared(u"INSERT INTO liked_pages VALUES (?, ?, ?, ?, ?, ?)"_s);
        query.addBindValue(card.id);
        query.addBindValue(nameOf(card.kind));
        query.addBindValue(text(card.title));
        query.addBindValue(text(card.line));
        query.addBindValue(text(card.picture.toString(QUrl::FullyEncoded)));
        query.addBindValue(QDateTime::currentMSecsSinceEpoch());
        m_store.run(query);
        m_likedPages.insert(card.id);
    } else {
        QSqlQuery query = m_store.prepared(u"DELETE FROM liked_pages WHERE page = ?"_s);
        query.addBindValue(card.id);
        m_store.run(query);
        m_likedPages.remove(card.id);
    }
    m_likedArtists.reset();
    Q_EMIT likedPageChanged(card.id, liked);
}

QList<core::Card> Library::likedPages(core::Kind kind) const
{
    QList<core::Card> cards;
    QSqlQuery query = m_store.prepared(
        u"SELECT page, title, line, picture FROM liked_pages WHERE kind = ? ORDER BY at DESC, rowid DESC"_s);
    query.addBindValue(nameOf(kind));
    if (!m_store.run(query)) {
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
    m_store.keepSong(song);
    QSqlQuery query = m_store.prepared(u"INSERT INTO not_for_me VALUES (?, ?)"_s);
    query.addBindValue(song.id);
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    m_store.run(query);
    m_notForMe.insert(song.id);
    Q_EMIT notForMeChanged();
}

void Library::takeBackNotForMe(const QString& songId)
{
    if (m_notForMe.remove(songId)) {
        QSqlQuery query = m_store.prepared(u"DELETE FROM not_for_me WHERE song = ?"_s);
        query.addBindValue(songId);
        m_store.run(query);
        Q_EMIT notForMeChanged();
    }
}

QList<Song> Library::notForMe() const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM not_for_me JOIN songs ON songs.id = song ORDER BY at DESC, not_for_me.rowid DESC"_s);
    return m_store.songsOf(query);
}

void Library::readArtistsNotForMe()
{
    m_artistsNotForMe.clear();
    const QList<core::Card> artists = artistsNotForMe();
    for (const core::Card& artist : artists) {
        m_artistsNotForMe.insert(artist.title.toCaseFolded(), artist.id);
    }
}

void Library::setNotForMe(const core::Card& artist)
{
    if (artist.id.isEmpty() || isArtistNotForMe(artist.id)) {
        return;
    }
    setLiked(artist, false);
    const auto text = [](const QString& value) { return value.isNull() ? u""_s : value; };
    QSqlQuery query = m_store.prepared(u"INSERT INTO artists_not_for_me VALUES (?, ?, ?, ?)"_s);
    query.addBindValue(artist.id);
    query.addBindValue(text(artist.title));
    query.addBindValue(text(artist.picture.toString(QUrl::FullyEncoded)));
    query.addBindValue(QDateTime::currentMSecsSinceEpoch());
    m_store.run(query);
    m_artistsNotForMe.insert(artist.title.toCaseFolded(), artist.id);
    Q_EMIT notForMeChanged();
}

void Library::takeBackArtist(const QString& pageId)
{
    QSqlQuery query = m_store.prepared(u"DELETE FROM artists_not_for_me WHERE page = ?"_s);
    query.addBindValue(pageId);
    m_store.run(query);
    readArtistsNotForMe();
    Q_EMIT notForMeChanged();
}

QList<core::Card> Library::artistsNotForMe() const
{
    QList<core::Card> artists;
    QSqlQuery query = m_store.prepared(
        u"SELECT page, title, picture FROM artists_not_for_me ORDER BY at DESC, rowid DESC"_s);
    m_store.run(query);
    while (query.next()) {
        artists.append({.kind = core::Kind::Artist,
                        .id = query.value(0).toString(),
                        .title = query.value(1).toString(),
                        .picture = QUrl(query.value(2).toString())});
    }
    return artists;
}

bool Library::isArtistNotForMe(const QString& pageId) const
{
    return std::ranges::find(m_artistsNotForMe, pageId) != m_artistsNotForMe.end();
}

bool Library::isNotForMe(const Song& song) const
{
    return m_notForMe.contains(song.id) ||
           (!m_artistsNotForMe.isEmpty() &&
            std::ranges::any_of(song.artists, [this](const core::Credit& one) {
                return m_artistsNotForMe.contains(one.name.toCaseFolded());
            }));
}

void Library::setLearns(bool learns)
{
    if (learns != m_learns) {
        m_learns = learns;
        Q_EMIT tasteChanged();
    }
}

void Library::forgetLearned()
{
    m_learnsFrom = QDateTime::currentMSecsSinceEpoch();
    keepState(kLearnsFrom, QString::number(m_learnsFrom));
    // The mixes were made of it.
    m_store.run(u"DELETE FROM lists"_s);
    Q_EMIT tasteChanged();
}

void Library::addPlay(const Song& song, std::chrono::milliseconds heard, const QDateTime& at)
{
    if (song.id.isEmpty()) {
        return;
    }
    m_store.keepSong(song);
    QSqlQuery query = m_store.prepared(u"INSERT INTO plays VALUES (?, ?, ?)"_s);
    query.addBindValue(song.id);
    query.addBindValue(at.toMSecsSinceEpoch());
    query.addBindValue(static_cast<qint64>(heard.count()));
    m_store.run(query);
    Q_EMIT played();
}

QList<Song> Library::recentlyPlayed(int most) const
{
    QSqlQuery query =
        m_store.prepared(u"SELECT songs.* FROM (SELECT song, max(at) AS last FROM plays GROUP BY song)"
                         " JOIN songs ON songs.id = song ORDER BY last DESC LIMIT ?"_s);
    query.addBindValue(most);
    return m_store.songsOf(query);
}

QList<Song> Library::lastLearned() const
{
    if (!m_learns) {
        return {};
    }
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM plays JOIN songs ON songs.id = song WHERE at > ? ORDER BY at DESC LIMIT 1"_s);
    query.addBindValue(m_learnsFrom);
    return m_store.songsOf(query);
}

QList<Song> Library::known(int most) const
{
    if (!m_learns) {
        return {};
    }
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM songs WHERE id IN (SELECT song FROM plays WHERE at > ?) OR id IN (SELECT song "
        "FROM likes WHERE song NOT LIKE 'radio:%') ORDER BY random() LIMIT ?"_s);
    query.addBindValue(m_learnsFrom);
    query.addBindValue(most);
    return m_store.songsOf(query);
}

QList<Song> Library::playedSince(const QDateTime& since) const
{
    QSqlQuery query =
        m_store.prepared(u"SELECT songs.* FROM songs WHERE id IN (SELECT song FROM plays WHERE at >= ?)"_s);
    query.addBindValue(since.toMSecsSinceEpoch());
    return m_store.songsOf(query);
}

QList<Song> Library::favourites(int most) const
{
    if (!m_learns) {
        return {};
    }
    // A like weighs as much as three plays, and what was heard long ago weighs less.
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM (SELECT song, sum(points) AS weight FROM"
        " (SELECT song, CASE WHEN at > ? THEN 1.0 ELSE 0.3 END AS points FROM plays WHERE at > ?"
        " UNION ALL SELECT song, 3.0 FROM likes) GROUP BY song) JOIN songs ON songs.id = song"
        " WHERE id NOT LIKE 'radio:%' ORDER BY weight DESC, title LIMIT 200"_s);
    constexpr int kLately = 30;
    query.addBindValue(QDateTime::currentDateTime().addDays(-kLately).toMSecsSinceEpoch());
    query.addBindValue(m_learnsFrom);
    QList<Song> chosen;
    QSet<QString> artists;
    const QList<Song> songs = m_store.songsOf(query);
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
    if (!m_learns) {
        return false;
    }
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

QList<core::Heard> Library::heard(const QDateTime& from, const QDateTime& until) const
{
    QList<core::Heard> heard;
    QSqlQuery query = m_store.prepared(u"SELECT song, at, heard FROM plays WHERE at >= ? AND at < ?"_s);
    query.addBindValue(from.toMSecsSinceEpoch());
    query.addBindValue(until.toMSecsSinceEpoch());
    m_store.run(query);
    while (query.next()) {
        heard.append({.songId = query.value(0).toString(),
                      .at = QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong()),
                      .length = std::chrono::milliseconds(query.value(2).toLongLong())});
    }
    return heard;
}

QList<Song> Library::songsHeard(const QDateTime& from, const QDateTime& until) const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM songs WHERE id IN (SELECT song FROM plays WHERE at >= ? AND at < ?)"_s);
    query.addBindValue(from.toMSecsSinceEpoch());
    query.addBindValue(until.toMSecsSinceEpoch());
    return m_store.songsOf(query);
}

QList<QDate> Library::monthsHeard() const
{
    QList<QDate> months;
    QSqlQuery query = m_store.prepared(
        u"SELECT DISTINCT strftime('%Y-%m-01', at / 1000, 'unixepoch', 'localtime') AS month FROM plays"
        " ORDER BY month DESC"_s);
    m_store.run(query);
    while (query.next()) {
        months.append(QDate::fromString(query.value(0).toString(), Qt::ISODate));
    }
    return months;
}

int Library::songsHeardCount() const
{
    QSqlQuery query = m_store.prepared(u"SELECT count(DISTINCT song) FROM plays"_s);
    return m_store.run(query) && query.next() ? query.value(0).toInt() : 0;
}

QList<Song> Library::song(const QString& id) const
{
    QSqlQuery query = m_store.prepared(u"SELECT * FROM songs WHERE id = ?"_s);
    query.addBindValue(id);
    return m_store.songsOf(query);
}

void Library::readAnew()
{
    const QSet<QString> before = m_liked;
    const QSet<QString> pages = m_likedPages;
    m_liked = idsIn(u"likes"_s, u"song"_s);
    m_notForMe = idsIn(u"not_for_me"_s, u"song"_s);
    m_likedPages = idsIn(u"liked_pages"_s, u"page"_s);
    readArtistsNotForMe();
    m_likedArtists.reset();
    for (const QString& id : m_liked - before) {
        Q_EMIT likedChanged(id, true);
    }
    for (const QString& id : m_likedPages - pages) {
        Q_EMIT likedPageChanged(id, true);
    }
    Q_EMIT played();
}

QList<Library::Play> Library::clearPlays()
{
    QList<Play> plays;
    QSqlQuery query = m_store.prepared(u"SELECT song, at, heard FROM plays"_s);
    m_store.run(query);
    while (query.next()) {
        plays.append({.songId = query.value(0).toString(),
                      .at = QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong()),
                      .heard = std::chrono::milliseconds(query.value(2).toLongLong())});
    }
    m_store.run(u"DELETE FROM plays"_s);
    // The mixes tell what was heard as well.
    m_store.run(u"DELETE FROM lists"_s);
    Q_EMIT played();
    return plays;
}

int Library::playCount() const
{
    QSqlQuery query = m_store.prepared(u"SELECT count(*) FROM plays"_s);
    Store::run(query);
    return query.next() ? query.value(0).toInt() : 0;
}

void Library::restorePlays(const QList<Play>& plays)
{
    m_store.begin();
    for (const Play& play : plays) {
        QSqlQuery query = m_store.prepared(u"INSERT INTO plays VALUES (?, ?, ?)"_s);
        query.addBindValue(play.songId);
        query.addBindValue(play.at.toMSecsSinceEpoch());
        query.addBindValue(static_cast<qint64>(play.heard.count()));
        m_store.run(query);
    }
    m_store.commit();
    Q_EMIT played();
}

void Library::keepList(const QString& name, const QList<Song>& songs)
{
    constexpr int kLongest = 7;
    const QDateTime now = QDateTime::currentDateTime();
    m_store.begin();
    QSqlQuery old = m_store.prepared(u"DELETE FROM lists WHERE name = ? OR at < ?"_s);
    old.addBindValue(name);
    old.addBindValue(now.addDays(-kLongest).toMSecsSinceEpoch());
    m_store.run(old);
    for (qsizetype place = 0; place < songs.size(); ++place) {
        m_store.keepSong(songs.at(place));
        QSqlQuery query = m_store.prepared(u"INSERT INTO lists VALUES (?, ?, ?, ?)"_s);
        query.addBindValue(name);
        query.addBindValue(now.toMSecsSinceEpoch());
        query.addBindValue(place);
        query.addBindValue(songs.at(place).id);
        m_store.run(query);
    }
    m_store.commit();
}

QList<Song> Library::list(const QString& name, const QDateTime& since) const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM lists JOIN songs ON songs.id = song WHERE name = ? AND at >= ? ORDER BY place"_s);
    query.addBindValue(name);
    query.addBindValue(since.toMSecsSinceEpoch());
    return m_store.songsOf(query);
}

void Library::keepState(const QString& name, const QString& value)
{
    QSqlQuery query = m_store.prepared(u"INSERT OR REPLACE INTO state VALUES (?, ?)"_s);
    query.addBindValue(name);
    query.addBindValue(value.isNull() ? u""_s : value);
    m_store.run(query);
}

QString Library::state(const QString& name) const
{
    QSqlQuery query = m_store.prepared(u"SELECT value FROM state WHERE name = ?"_s);
    query.addBindValue(name);
    return m_store.run(query) && query.next() ? query.value(0).toString() : QString();
}

void Library::keepSession(const Session& session)
{
    m_store.begin();
    m_store.run(u"DELETE FROM queue"_s);
    const auto keep = [this](const QString& part, const QList<Song>& songs) {
        for (qsizetype place = 0; place < songs.size(); ++place) {
            m_store.keepSong(songs.at(place));
            QSqlQuery query = m_store.prepared(u"INSERT INTO queue VALUES (?, ?, ?)"_s);
            query.addBindValue(part);
            query.addBindValue(place);
            query.addBindValue(songs.at(place).id);
            m_store.run(query);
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
    m_store.commit();
}

Library::Session Library::session() const
{
    const auto part = [this](const QString& name) {
        QSqlQuery query = m_store.prepared(
            u"SELECT songs.* FROM queue JOIN songs ON songs.id = song WHERE part = ? ORDER BY place"_s);
        query.addBindValue(name);
        return m_store.songsOf(query);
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
