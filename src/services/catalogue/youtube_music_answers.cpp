#include "services/catalogue/youtube_music_answers.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <optional>

using namespace Qt::StringLiterals;

namespace olivia::services::youtube_music {

namespace {

using core::Credit;
using core::Song;

/// Collects every object stored under this key, in the order of the page.
void collect(const QJsonValue& value, const QString& key, QList<QJsonObject>& found)
{
    if (value.isArray()) {
        const QJsonArray array = value.toArray();
        for (const QJsonValue& item : array) {
            collect(item, key, found);
        }
        return;
    }
    const QJsonObject object = value.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (it.key() == key) {
            found.append(it.value().toObject());
        } else {
            collect(it.value(), key, found);
        }
    }
}

QList<QJsonObject> all(const QJsonValue& value, const QString& key)
{
    QList<QJsonObject> found;
    collect(value, key, found);
    return found;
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

bool isSeparator(const QString& text)
{
    const QString sign = text.trimmed();
    return sign == u","_s || sign == u"&"_s;
}

/// The line under a title: "artist, artist & artist (dot) album (dot) length", where only names
/// with a page carry a link and any part but the first can be missing.
void readByline(const QJsonArray& runs, Song& song)
{
    bool inArtists = true;
    for (const QJsonValue& run : runs) {
        const QString text = run[u"text"].toString();
        if (text.trimmed() == u"\u2022"_s) {
            inArtists = song.artists.isEmpty();
            continue;
        }
        const QJsonValue page = run[u"navigationEndpoint"][u"browseEndpoint"];
        const QString id = page[u"browseId"].toString();
        const QString kind =
            page[u"browseEndpointContextSupportedConfigs"][u"browseEndpointContextMusicConfig"][u"pageType"]
                .toString();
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
    song.cover = largestPicture(row.value(u"thumbnail")[u"musicThumbnailRenderer"][u"thumbnail"]);
    song.explicitWords = hasExplicitBadge(row.value(u"badges"));
    return song;
}

std::optional<Song> songFromPanel(const QJsonObject& row)
{
    Song song;
    song.id = row.value(u"videoId").toString();
    song.title = plain(row.value(u"title"));
    if (song.id.isEmpty() || song.title.isEmpty() || row.contains(u"unplayableText")) {
        return std::nullopt;
    }
    readByline(runsOf(row.value(u"longBylineText")), song);
    song.length = lengthFrom(plain(row.value(u"lengthText"))).value_or(song.length);
    song.cover = largestPicture(row.value(u"thumbnail"));
    song.explicitWords = hasExplicitBadge(row.value(u"badges"));
    return song;
}

template <typename Read>
SongPage pageFrom(const QList<QJsonObject>& rows, Read read)
{
    SongPage page;
    for (const QJsonObject& row : rows) {
        if (std::optional<Song> song = read(row)) {
            page.songs.append(*std::move(song));
        }
    }
    if (page.songs.isEmpty() && !rows.isEmpty()) {
        page.error = CatalogueError::Changed;
    }
    return page;
}

SongPage notUnderstood()
{
    return {.songs = {}, .next = {}, .error = CatalogueError::Changed};
}

} // namespace

SongPage songsFromSearch(const QByteArray& answer)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    if (all(root.value(u"contents"), u"sectionListRenderer"_s).isEmpty()) {
        return notUnderstood();
    }
    return pageFrom(all(root.value(u"contents"), u"musicResponsiveListItemRenderer"_s), songFromRow);
}

SongPage songsFromRadio(const QByteArray& answer)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    QList<QJsonObject> panels = all(root.value(u"contents"), u"playlistPanelRenderer"_s);
    panels.append(all(root.value(u"continuationContents"), u"playlistPanelContinuation"_s));
    if (panels.isEmpty()) {
        return notUnderstood();
    }
    const QJsonObject& panel = panels.constFirst();
    SongPage page = pageFrom(all(panel.value(u"contents"), u"playlistPanelVideoRenderer"_s), songFromPanel);
    const QList<QJsonObject> next = all(panel.value(u"continuations"), u"nextRadioContinuationData"_s);
    if (!next.isEmpty()) {
        page.next = next.constFirst().value(u"continuation").toString();
    }
    return page;
}

Suggestions suggestions(const QByteArray& answer)
{
    const QJsonDocument document = QJsonDocument::fromJson(answer);
    Suggestions found;
    if (!document.isObject()) {
        found.error = CatalogueError::Changed;
        return found;
    }
    const QList<QJsonObject> rows = all(document.object().value(u"contents"), u"searchSuggestionRenderer"_s);
    for (const QJsonObject& row : rows) {
        if (const QString words = plain(row.value(u"suggestion")); !words.isEmpty()) {
            found.words.append(words);
        }
    }
    return found;
}

} // namespace olivia::services::youtube_music
