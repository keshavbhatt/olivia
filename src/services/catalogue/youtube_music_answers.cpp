#include "services/catalogue/youtube_music_answers.h"

#include "services/catalogue/youtube_music_rows.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <optional>

using namespace Qt::StringLiterals;

namespace olivia::services::youtube_music {

namespace {

using core::Song;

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
