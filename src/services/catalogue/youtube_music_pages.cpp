#include "services/catalogue/youtube_music_answers.h"
#include "services/catalogue/youtube_music_rows.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <optional>

using namespace Qt::StringLiterals;

namespace olivia::services::youtube_music {

namespace {

using core::Card;
using core::Kind;
using core::Page;
using core::Shelf;
using core::Song;

const QString kRow = u"musicResponsiveListItemRenderer"_s;
const QString kTile = u"musicTwoRowItemRenderer"_s;
const QString kMood = u"musicNavigationButtonRenderer"_s;
const QString kCarousel = u"musicCarouselShelfRenderer"_s;

std::optional<Kind> kindOf(const QString& pageType)
{
    if (pageType == u"MUSIC_PAGE_TYPE_ALBUM"_s) {
        return Kind::Album;
    }
    if (pageType == u"MUSIC_PAGE_TYPE_ARTIST"_s) {
        return Kind::Artist;
    }
    if (pageType == u"MUSIC_PAGE_TYPE_PLAYLIST"_s) {
        return Kind::Playlist;
    }
    return std::nullopt; // podcasts, episodes and people
}

/// "Album (dot) Daft Punk (dot) 2013" without the word that only says what it is.
QString lineOf(const QJsonArray& runs)
{
    static const QStringList kKinds{u"Album"_s, u"Artist"_s, u"Playlist"_s, u"Song"_s, u"Video"_s};
    QString line;
    for (qsizetype i = 0; i < runs.size(); ++i) {
        const QString text = runs.at(i)[u"text"].toString();
        if (i == 0 && kKinds.contains(text)) {
            continue;
        }
        if (!line.isEmpty() || !isDot(text)) {
            line += text;
        }
    }
    // The service's own name says nothing about a list.
    line = line.trimmed();
    return line == u"YouTube Music"_s ? QString() : line;
}

QUrl pictureOf(const QJsonValue& thumbnail)
{
    return largestPicture(thumbnail[u"musicThumbnailRenderer"][u"thumbnail"]);
}

/// Something with a page, or nothing when it leads elsewhere.
std::optional<Card> cardOf(const QJsonValue& endpoint, const QString& title, const QJsonArray& line,
                           const QUrl& picture)
{
    const std::optional<Kind> kind = kindOf(pageType(endpoint));
    if (!kind || title.isEmpty()) {
        return std::nullopt;
    }
    return Card{.kind = *kind,
                .id = endpoint[u"browseEndpoint"][u"browseId"].toString(),
                .title = title,
                .line = lineOf(line),
                .picture = picture};
}

std::optional<Card> songCard(const QString& id, const QString& title, const QJsonArray& line,
                             const QUrl& picture)
{
    if (id.isEmpty() || title.isEmpty()) {
        return std::nullopt;
    }
    Song song;
    song.id = id;
    song.title = title;
    song.cover = picture;
    // "Song" or "Video" stands before the artists in some places.
    QJsonArray names = line;
    if (names.size() > 2 && isDot(names.at(1)[u"text"].toString()) &&
        !names.at(0).toObject().contains(u"navigationEndpoint")) {
        names.removeFirst();
        names.removeFirst();
    }
    readByline(names, song);
    return Card{.kind = Kind::Song,
                .id = id,
                .title = title,
                .line = song.artistNames(),
                .picture = picture,
                .song = song};
}

std::optional<Card> cardFromTile(const QJsonObject& tile)
{
    const QJsonValue endpoint = tile.value(u"navigationEndpoint");
    const QString title = plain(tile.value(u"title"));
    const QJsonArray line = runsOf(tile.value(u"subtitle"));
    const QUrl picture = pictureOf(tile.value(u"thumbnailRenderer"));
    if (const QString song = endpoint[u"watchEndpoint"][u"videoId"].toString(); !song.isEmpty()) {
        return songCard(song, title, line, picture);
    }
    return cardOf(endpoint, title, line, picture);
}

std::optional<Card> cardFromRow(const QJsonObject& row)
{
    const QJsonValue columns = row.value(u"flexColumns");
    const auto textOf = [&columns](int column) {
        return columns[column][u"musicResponsiveListItemFlexColumnRenderer"][u"text"];
    };
    return cardOf(row.value(u"navigationEndpoint"), plain(textOf(0)), runsOf(textOf(1)),
                  pictureOf(row.value(u"thumbnail")));
}

QString titleOf(const QJsonObject& shelf)
{
    const QString own = plain(shelf.value(u"title"));
    if (!own.isEmpty()) {
        return own;
    }
    const QJsonValue header = shelf.value(u"header");
    const QString carousel = plain(header[u"musicCarouselShelfBasicHeaderRenderer"][u"title"]);
    return carousel.isEmpty() ? plain(header[u"gridHeaderRenderer"][u"title"]) : carousel;
}

Shelf shelfOf(const QJsonObject& object)
{
    Shelf shelf{.title = titleOf(object).simplified()};
    const QList<Found> items = allOf(object, {kRow, kTile, kMood});
    for (const Found& item : items) {
        if (item.key == kMood) {
            const QJsonValue page = item.object.value(u"clickCommand")[u"browseEndpoint"];
            shelf.cards.append(
                {.kind = Kind::Mood,
                 .id = QString(page[u"browseId"].toString() + u' ' + page[u"params"].toString()),
                 .title = plain(item.object.value(u"buttonText"))});
            continue;
        }
        if (item.key == kRow) {
            if (const std::optional<Song> song = songFromRow(item.object)) {
                shelf.songs.append(*song);
                continue;
            }
        }
        if (const std::optional<Card> card =
                item.key == kRow ? cardFromRow(item.object) : cardFromTile(item.object)) {
            shelf.cards.append(*card);
        }
    }
    return shelf;
}

QString nextOf(const QJsonObject& shelf)
{
    const QList<QJsonObject> own = all(shelf.value(u"continuations"), u"nextContinuationData"_s);
    if (!own.isEmpty()) {
        return own.first().value(u"continuation").toString();
    }
    const QList<QJsonObject> rows = all(shelf.value(u"contents"), u"continuationItemRenderer"_s);
    const QList<QJsonObject> commands = all(rows.value(0), u"continuationCommand"_s);
    return commands.value(0).value(u"token").toString();
}

/// The shelves of an answer; a page's own song list may go on later, a carousel does not.
void readShelves(const QJsonValue& contents, Page& page)
{
    const QList<Found> found = allOf(contents, {u"musicShelfRenderer"_s, u"musicPlaylistShelfRenderer"_s,
                                                u"musicShelfContinuation"_s, kCarousel, u"gridRenderer"_s});
    for (const Found& one : found) {
        const Shelf shelf = shelfOf(one.object);
        if (!shelf.isEmpty()) {
            page.shelves.append(shelf);
        }
        if (one.key != kCarousel && page.next.isEmpty()) {
            page.next = nextOf(one.object);
        }
    }
}

void readHead(const QJsonObject& head, Page& page)
{
    page.about.title = plain(head.value(u"title"));
    page.artists.clear();
    Song names;
    readByline(runsOf(head.value(u"straplineTextOne")), names);
    page.artists = names.artists;
    page.about.line = lineOf(runsOf(head.value(u"subtitle")));
    page.about.picture = pictureOf(head.value(u"thumbnail"));
}

void readArtistHead(const QJsonObject& head, Page& page)
{
    page.about.title = plain(head.value(u"title"));
    page.about.line = plain(head.value(u"monthlyListenerCount"));
    page.about.picture = pictureOf(head.value(u"thumbnail"));
    const QJsonValue radio =
        head.value(u"startRadioButton")[u"buttonRenderer"][u"navigationEndpoint"][u"watchEndpoint"];
    if (const QString list = radio[u"playlistId"].toString(); !list.isEmpty()) {
        page.radio = QString(radio[u"videoId"].toString() + u' ' + list);
    }
}

/// The songs of an album come without what the page has already said.
void fillFromHead(Page& page)
{
    for (Shelf& shelf : page.shelves) {
        for (Song& song : shelf.songs) {
            if (song.artists.isEmpty()) {
                song.artists = page.artists;
            }
            if (page.about.kind == Kind::Album) {
                song.album = {.name = page.about.title, .id = page.about.id};
                song.cover = page.about.picture;
            }
        }
    }
}

PageAnswer checked(Page page)
{
    // An answer without anything in it is one that this version cannot read.
    const bool empty = page.shelves.isEmpty() && page.about.title.isEmpty();
    return {.page = std::move(page), .error = empty ? CatalogueError::Changed : CatalogueError::None};
}

std::optional<Card> bestOf(const QJsonObject& card)
{
    const QString title = plain(card.value(u"title"));
    const QJsonArray line = runsOf(card.value(u"subtitle"));
    const QUrl picture = pictureOf(card.value(u"thumbnail"));
    const QJsonValue endpoint = runsOf(card.value(u"title")).at(0)[u"navigationEndpoint"];
    if (const QString song = endpoint[u"watchEndpoint"][u"videoId"].toString(); !song.isEmpty()) {
        return songCard(song, title, line, picture);
    }
    return cardOf(endpoint, title, line, picture);
}

} // namespace

PageAnswer pageFrom(const QByteArray& answer, const QString& id)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    Page page;
    page.about.id = id;
    readShelves(root.value(u"contents"), page);

    const QList<QJsonObject> heads = all(root.value(u"contents"), u"musicResponsiveHeaderRenderer"_s);
    const QJsonObject artist = root.value(u"header")[u"musicImmersiveHeaderRenderer"].toObject();
    const QJsonObject visual = root.value(u"header")[u"musicVisualHeaderRenderer"].toObject();
    if (!heads.isEmpty()) {
        page.about.kind = id.startsWith(u"MPRE") ? Kind::Album : Kind::Playlist;
        readHead(heads.first(), page);
    } else if (!artist.isEmpty() || !visual.isEmpty()) {
        page.about.kind = Kind::Artist;
        readArtistHead(artist.isEmpty() ? visual : artist, page);
        page.next.clear();
    } else if (id.contains(u' ')) {
        page.about.kind = Kind::Mood;
        page.about.title = plain(root.value(u"header")[u"musicHeaderRenderer"][u"title"]);
    }
    fillFromHead(page);
    return checked(std::move(page));
}

Charts chartsFrom(const QByteArray& answer)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    Charts charts;
    Page page;
    readShelves(root.value(u"contents"), page);
    // By what they are worth: a hundred songs, today's, the ones that rise.
    for (const QString& wanted : {u"Top 100 Music Videos"_s, u"Daily Top Music Videos"_s, u"Trending"_s}) {
        for (const Shelf& shelf : std::as_const(page.shelves)) {
            const auto found = std::ranges::find_if(shelf.cards, [&wanted](const Card& card) {
                return card.kind == Kind::Playlist && card.title.startsWith(wanted);
            });
            if (found != shelf.cards.end() && charts.songsPage.isEmpty()) {
                charts.songsPage = found->id;
            }
        }
    }
    const QList<QJsonObject> choices = all(root.value(u"frameworkUpdates"), u"musicFormBooleanChoice"_s);
    for (const QJsonObject& choice : choices) {
        const QString country = choice.value(u"opaqueToken").toString();
        if (!country.isEmpty() && !charts.countries.contains(country)) {
            charts.countries.append(country);
        }
        if (choice.value(u"selected").toBool()) {
            charts.country = country;
        }
    }
    return charts;
}

PageAnswer morePageFrom(const QByteArray& answer)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    Page page;
    readShelves(root.value(u"continuationContents"), page);
    const QList<QJsonObject> added =
        all(root.value(u"onResponseReceivedActions"), u"appendContinuationItemsAction"_s);
    for (const QJsonObject& items : added) {
        const QJsonObject shelf{{u"contents"_s, items.value(u"continuationItems")}};
        page.shelves.append(shelfOf(shelf));
        page.next = nextOf(shelf);
    }
    return checked(std::move(page));
}

PageAnswer resultsFrom(const QByteArray& answer)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    if (all(root.value(u"contents"), u"sectionListRenderer"_s).isEmpty()) {
        return {.page = {}, .error = CatalogueError::Changed};
    }
    Page page;
    readShelves(root.value(u"contents"), page);
    return {.page = std::move(page), .error = CatalogueError::None};
}

PageAnswer mixedResultsFrom(const QByteArray& answer)
{
    const QJsonObject root = QJsonDocument::fromJson(answer).object();
    if (all(root.value(u"contents"), u"sectionListRenderer"_s).isEmpty()) {
        return {.page = {}, .error = CatalogueError::Changed};
    }
    Page page;
    const QList<QJsonObject> best = all(root.value(u"contents"), u"musicCardShelfRenderer"_s);
    if (!best.isEmpty()) {
        page.best = bestOf(best.first());
    }
    Shelf artists{.title = u"Artists"_s};
    Shelf albums{.title = u"Albums"_s};
    Shelf playlists{.title = u"Playlists"_s};
    const QList<QJsonObject> rows = all(root.value(u"contents"), kRow);
    for (const QJsonObject& row : rows) {
        if (const std::optional<Card> card = cardFromRow(row)) {
            Shelf& shelf =
                card->kind == Kind::Artist ? artists : (card->kind == Kind::Album ? albums : playlists);
            shelf.cards.append(*card);
        }
    }
    for (const Shelf& shelf : {artists, albums, playlists}) {
        if (!shelf.isEmpty()) {
            page.shelves.append(shelf);
        }
    }
    return {.page = std::move(page), .error = CatalogueError::None};
}

} // namespace olivia::services::youtube_music
