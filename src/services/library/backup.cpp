#include "services/library/backup.h"

#include "core/settings/settings.h"
#include "services/library/library.h"
#include "services/logging.h"
#include "services/offline/offline_songs.h"

#include <QBuffer>
#include <QDate>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSqlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services {

using core::Song;

namespace {

constexpr int kVersion = 1;
constexpr auto kMark = "oliviaBackup"_L1;
constexpr qint64 kLargest = 256LL * 1024 * 1024;
constexpr int kSongColumns = 8;

/// The rows of `what` as they stand.
QJsonArray rowsOf(const Store& store, const QString& what, int columns)
{
    QJsonArray rows;
    QSqlQuery query = store.prepared(what);
    if (!store.run(query)) {
        return rows;
    }
    while (query.next()) {
        QJsonArray row;
        for (int column = 0; column < columns; ++column) {
            row.append(QJsonValue::fromVariant(query.value(column)));
        }
        rows.append(row);
    }
    return rows;
}

QByteArray pictureData(const QUrl& picture)
{
    QFile file(picture.toLocalFile());
    return picture.isLocalFile() && file.open(QIODevice::ReadOnly) ? file.readAll().toBase64() : QByteArray();
}

} // namespace

Backup::Backup(Library& library, core::Settings& settings, OfflineSongs& offline)
    : m_library(library)
    , m_settings(settings)
    , m_offline(offline)
{}

QString Backup::fileName()
{
    return u"olivia-backup-"_s + QDate::currentDate().toString(Qt::ISODate) + u".json"_s;
}

QJsonArray Backup::playlists() const
{
    const Playlists& own = m_library.playlists();
    QHash<qint64, QString> folders;
    for (const Playlists::Folder& folder : own.folders()) {
        folders.insert(folder.id, folder.name);
    }
    QJsonArray lists;
    QList<Playlists::Playlist> all = own.all();
    // The latest is first here, and the last one added is the latest.
    std::ranges::reverse(all);
    for (const Playlists::Playlist& one : all) {
        QJsonArray songs;
        for (const Song& song : own.songs(one.id)) {
            songs.append(song.id);
        }
        lists.append(QJsonObject{{u"name"_s, one.name},
                                 {u"folder"_s, folders.value(one.folder)},
                                 {u"pinned"_s, one.pinned},
                                 {u"link"_s, one.link},
                                 {u"imported"_s, one.imported},
                                 {u"picture"_s, QString::fromLatin1(pictureData(one.picture))},
                                 {u"songs"_s, songs}});
    }
    return lists;
}

QJsonObject Backup::all() const
{
    const Store& store = m_library.store();
    QJsonArray folders;
    for (const Playlists::Folder& folder : m_library.playlists().folders()) {
        folders.append(folder.name);
    }
    return {
        {kMark, kVersion},
        {u"songs"_s, rowsOf(store,
                            u"SELECT * FROM songs WHERE id IN (SELECT song FROM likes UNION SELECT song FROM"
                            " not_for_me UNION SELECT song FROM plays UNION SELECT song FROM playlist_songs"
                            " UNION SELECT song FROM offline)"_s,
                            kSongColumns)},
        {u"likes"_s, rowsOf(store, u"SELECT * FROM likes ORDER BY at, rowid"_s, 2)},
        {u"not_for_me"_s, rowsOf(store, u"SELECT * FROM not_for_me"_s, 2)},
        {u"plays"_s, rowsOf(store, u"SELECT * FROM plays ORDER BY at"_s, 3)},
        {u"artists_not_for_me"_s, rowsOf(store, u"SELECT * FROM artists_not_for_me"_s, 4)},
        {u"hidden_on_home"_s, rowsOf(store, u"SELECT * FROM hidden_on_home"_s, 2)},
        {u"liked_pages"_s, rowsOf(store, u"SELECT * FROM liked_pages ORDER BY at, rowid"_s, 6)},
        {u"offline"_s, rowsOf(store, u"SELECT song, name FROM offline ORDER BY place"_s, 2)},
        {u"folders"_s, folders},
        {u"playlists"_s, playlists()},
        {u"settings"_s, m_settings.toBackup()}};
}

QString Backup::save(const QString& file) const
{
    QSaveFile out(file);
    const QByteArray data = QJsonDocument(all()).toJson(QJsonDocument::Compact);
    if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
        qCWarning(lcLibrary) << "the backup could not be saved:" << out.errorString();
        return out.errorString();
    }
    return {};
}

qsizetype Backup::addRows(const QString& table, const QJsonArray& rows, int columns) const
{
    QStringList places(columns, u"?"_s);
    QSqlQuery query = m_library.store().prepared(u"INSERT OR IGNORE INTO "_s + table + u" VALUES ("_s +
                                                 places.join(u", "_s) + u')');
    qsizetype added = 0;
    for (const QJsonValue& value : rows) {
        const QJsonArray row = value.toArray();
        if (row.size() != columns || row.first().toString().isEmpty()) {
            continue;
        }
        for (const QJsonValue& cell : row) {
            query.addBindValue(cell.isDouble() ? QVariant(cell.toInteger()) : cell.toVariant());
        }
        if (m_library.store().run(query)) {
            added += query.numRowsAffected();
        }
    }
    return added;
}

qsizetype Backup::addPlays(const QJsonArray& rows) const
{
    QSqlQuery query = m_library.store().prepared(
        u"INSERT INTO plays SELECT ?, ?, ? WHERE EXISTS (SELECT 1 FROM songs WHERE id = ?)"
        " AND NOT EXISTS (SELECT 1 FROM plays WHERE song = ? AND at = ?)"_s);
    qsizetype added = 0;
    for (const QJsonValue& value : rows) {
        const QJsonArray row = value.toArray();
        if (row.size() != 3) {
            continue;
        }
        query.bindValue(0, row.at(0).toString());
        query.bindValue(1, row.at(1).toInteger());
        query.bindValue(2, row.at(2).toInteger());
        query.bindValue(3, row.at(0).toString());
        query.bindValue(4, row.at(0).toString());
        query.bindValue(5, row.at(1).toInteger());
        if (m_library.store().run(query)) {
            added += query.numRowsAffected();
        }
    }
    return added;
}

qsizetype Backup::addPlaylists(const QJsonObject& from)
{
    Playlists& own = m_library.playlists();
    for (const QJsonValue& folder : from.value("folders"_L1).toArray()) {
        if (!folder.toString().isEmpty()) {
            own.addFolder(folder.toString());
        }
    }
    qsizetype added = 0;
    for (const QJsonValue& value : from.value("playlists"_L1).toArray()) {
        const QJsonObject one = value.toObject();
        const QString name = one.value("name"_L1).toString();
        if (name.isEmpty()) {
            continue;
        }
        QList<Song> songs;
        for (const QJsonValue& id : one.value("songs"_L1).toArray()) {
            songs += m_library.song(id.toString());
        }
        const QList<Playlists::Playlist> here = own.all();
        const auto same = std::ranges::find(here, name, &Playlists::Playlist::name);
        if (same != here.end()) {
            added += own.addSongs(same->id, songs) > 0 ? 1 : 0;
            continue;
        }
        const QString folder = one.value("folder"_L1).toString();
        const QImage picture =
            QImage::fromData(QByteArray::fromBase64(one.value("picture"_L1).toString().toLatin1()));
        own.add({.name = name,
                 .folder = folder.isEmpty() ? Playlists::kNoFolder : own.addFolder(folder),
                 .pinned = one.value("pinned"_L1).toBool(),
                 .picture = picture.isNull() ? QUrl() : own.keepPicture(picture),
                 .link = one.value("link"_L1).toString(),
                 .imported = one.value("imported"_L1).toBool()},
                songs);
        ++added;
    }
    return added;
}

bool Backup::addOffline(const QJsonArray& rows)
{
    bool added = false;
    for (const QJsonValue& value : rows) {
        const QList<Song> song = m_library.song(value.toArray().at(0).toString());
        if (!song.isEmpty() && m_offline.state(song.first().id) == OfflineSongs::State::None) {
            m_offline.keep(song, value.toArray().at(1).toString());
            added = true;
        }
    }
    return added;
}

Backup::Added Backup::restore(const QString& file)
{
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly)) {
        return {.problem = in.errorString()};
    }
    const QJsonObject from =
        in.size() > kLargest ? QJsonObject() : QJsonDocument::fromJson(in.readAll()).object();
    const int version = from.value(kMark).toInt();
    if (version < 1) {
        return {.problem = tr("This file is not a backup of Olivia.")};
    }
    if (version > kVersion) {
        return {.problem = tr("This backup was made by a newer Olivia. Update Olivia first.")};
    }

    const Store& store = m_library.store();
    Added added;
    m_library.store().begin();
    addRows(u"songs"_s, from.value("songs"_L1).toArray(), kSongColumns);
    added.liked = addRows(u"likes"_s, from.value("likes"_L1).toArray(), 2);
    qsizetype others = addRows(u"not_for_me"_s, from.value("not_for_me"_L1).toArray(), 2);
    // A like says more, whichever of the two was here.
    store.run(u"DELETE FROM not_for_me WHERE song IN (SELECT song FROM likes)"_s);
    others += addRows(u"artists_not_for_me"_s, from.value("artists_not_for_me"_L1).toArray(), 4);
    others += addRows(u"hidden_on_home"_s, from.value("hidden_on_home"_L1).toArray(), 2);
    others += addRows(u"liked_pages"_s, from.value("liked_pages"_L1).toArray(), 6);
    added.plays = addPlays(from.value("plays"_L1).toArray());
    if (!m_library.store().commit()) {
        return {.problem = tr("Olivia could not write its library. Is the disk full?")};
    }
    m_library.readAnew();
    added.playlists = addPlaylists(from);
    const bool fetches = addOffline(from.value("offline"_L1).toArray());
    m_settings.fromBackup(from.value("settings"_L1).toObject());
    added.anything = added.liked > 0 || added.playlists > 0 || added.plays > 0 || others > 0 || fetches;
    return added;
}

} // namespace olivia::services
