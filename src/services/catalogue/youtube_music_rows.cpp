#include "services/catalogue/youtube_music_rows.h"

#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::services::youtube_music {

using core::Credit;
using core::Song;

namespace {

void collect(const QJsonValue& value, const QStringList& keys, QList<Found>& found)
{
    if (value.isArray()) {
        const QJsonArray array = value.toArray();
        for (const QJsonValue& item : array) {
            collect(item, keys, found);
        }
        return;
    }
    const QJsonObject object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (keys.contains(it.key())) {
            found.append({.key = it.key(), .object = it.value().toObject()});
        } else {
            collect(it.value(), keys, found);
        }
    }
}

bool isSeparator(const QString& text)
{
    const QString sign = text.trimmed();
    return sign == u","_s || sign == u"&"_s;
}

} // namespace

QList<Found> allOf(const QJsonValue& value, const QStringList& keys)
{
    QList<Found> found;
    collect(value, keys, found);
    return found;
}

QList<QJsonObject> all(const QJsonValue& value, const QString& key)
{
    QList<QJsonObject> objects;
    const QList<Found> found = allOf(value, {key});
    for (const Found& one : found) {
        objects.append(one.object);
    }
    return objects;
}

bool isDot(const QString& text)
{
    return text.trimmed() == u"\u2022"_s;
}

QString pageType(const QJsonValue& endpoint)
{
    return endpoint[u"browseEndpoint"][u"browseEndpointContextSupportedConfigs"]
                   [u"browseEndpointContextMusicConfig"][u"pageType"]
                       .toString();
}

QJsonArray runsOf(const QJsonValue& text)
{
    return text[u"runs"].toArray();
}

QString plain(const QJsonValue& text)
{
    QString words;
    const QJsonArray runs = runsOf(text);
    for (const QJsonValue& run : runs) {
        words += run[u"text"].toString();
    }
    return words;
}

std::optional<std::chrono::seconds> lengthFrom(const QString& text)
{
    static const QRegularExpression kLength(u"^(?:(\\d+):)?(\\d{1,2}):(\\d{2})$"_s);
    const QRegularExpressionMatch match = kLength.match(text.trimmed());
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    return std::chrono::hours(match.captured(1).toInt()) + std::chrono::minutes(match.captured(2).toInt()) +
           std::chrono::seconds(match.captured(3).toInt());
}

void readByline(const QJsonArray& runs, Song& song)
{
    bool inArtists = true;
    for (const QJsonValue& run : runs) {
        const QString text = run[u"text"].toString();
        if (isDot(text)) {
            inArtists = song.artists.isEmpty();
            continue;
        }
        const QJsonValue page = run[u"navigationEndpoint"];
        const QString id = page[u"browseEndpoint"][u"browseId"].toString();
        const QString kind = pageType(page);
        if (kind == u"MUSIC_PAGE_TYPE_ALBUM"_s) {
            song.album = Credit{.name = text, .id = id};
        } else if (const auto length = lengthFrom(text)) {
            song.length = *length;
        } else if (inArtists && !isSeparator(text) && !text.trimmed().isEmpty()) {
            song.artists.append(Credit{.name = text.trimmed(), .id = id});
        }
    }
}

QUrl largestPicture(const QJsonValue& thumbnail)
{
    const QJsonArray pictures = thumbnail[u"thumbnails"].toArray();
    const auto largest = std::max_element(pictures.begin(), pictures.end(), [](const auto& a, const auto& b) {
        return QJsonValue(a)[u"width"].toInt() < QJsonValue(b)[u"width"].toInt();
    });
    return largest == pictures.end() ? QUrl() : QUrl(QJsonValue(*largest)[u"url"].toString());
}

bool hasExplicitBadge(const QJsonValue& badges)
{
    const QList<QJsonObject> icons = all(badges, u"icon"_s);
    return std::any_of(icons.begin(), icons.end(), [](const QJsonObject& icon) {
        return icon.value(u"iconType").toString() == u"MUSIC_EXPLICIT_BADGE"_s;
    });
}

std::optional<Song> songFromRow(const QJsonObject& row)
{
    const QJsonArray columns = row.value(u"flexColumns").toArray();
    const auto textOf = [&columns](int column) {
        return columns.at(column)[u"musicResponsiveListItemFlexColumnRenderer"][u"text"];
    };
    Song song;
    song.id = row.value(u"playlistItemData")[u"videoId"].toString();
    song.title = plain(textOf(0));
    if (song.id.isEmpty() || song.title.isEmpty()) {
        return std::nullopt;
    }
    readByline(runsOf(textOf(1)), song);
    // Pages have columns of their own for the album and the length, and one for how often it was
    // played.
    for (int column = 2; column < columns.size(); ++column) {
        const QJsonArray runs = runsOf(textOf(column));
        if (pageType(runs.at(0)[u"navigationEndpoint"]) == u"MUSIC_PAGE_TYPE_ALBUM"_s) {
            readByline(runs, song);
        }
    }
    const QJsonValue fixed = row.value(u"fixedColumns")[0][u"musicResponsiveListItemFixedColumnRenderer"];
    song.length = lengthFrom(plain(fixed[u"text"])).value_or(song.length);
    song.cover = largestPicture(row.value(u"thumbnail")[u"musicThumbnailRenderer"][u"thumbnail"]);
    song.explicitWords = hasExplicitBadge(row.value(u"badges"));
    return song;
}

} // namespace olivia::services::youtube_music
