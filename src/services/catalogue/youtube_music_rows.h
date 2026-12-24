#pragma once

#include "core/music/song.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <optional>

/// What every answer of the service is made of.
namespace olivia::services::youtube_music {

struct Found
{
    QString key;
    QJsonObject object;
};
/// Every object stored under one of these keys, in the order of the page; not those inside them.
[[nodiscard]] QList<Found> allOf(const QJsonValue& value, const QStringList& keys);
[[nodiscard]] QList<QJsonObject> all(const QJsonValue& value, const QString& key);

[[nodiscard]] QJsonArray runsOf(const QJsonValue& text);
[[nodiscard]] QString plain(const QJsonValue& text);
[[nodiscard]] std::optional<std::chrono::seconds> lengthFrom(const QString& text);
[[nodiscard]] bool isDot(const QString& text);
/// "MUSIC_PAGE_TYPE_ALBUM" and the like, of the page a run or a row leads to.
[[nodiscard]] QString pageType(const QJsonValue& endpoint);

/// The line under a title: "artist, artist & artist (dot) album (dot) length", where only names
/// with a page carry a link and any part but the first can be missing.
void readByline(const QJsonArray& runs, core::Song& song);
[[nodiscard]] QUrl largestPicture(const QJsonValue& thumbnail);
[[nodiscard]] bool hasExplicitBadge(const QJsonValue& badges);
[[nodiscard]] std::optional<core::Song> songFromRow(const QJsonObject& row);

} // namespace olivia::services::youtube_music
