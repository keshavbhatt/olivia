#include "services/catalogue/youtube_music.h"

#include "services/catalogue/youtube_music_answers.h"
#include "services/logging.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPromise>

#include <chrono>
#include <memory>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kPatience = 15s;
/// Asks the search for songs alone, without videos, albums and artists.
constexpr QLatin1StringView kSongsOnly("EgWKAQIIAWoKEAkQBRAKEAMQBA==");
constexpr QLatin1StringView kAlbumsOnly("EgWKAQIYAWoKEAoQAxAEEAkQBQ==");
constexpr QLatin1StringView kArtistsOnly("EgWKAQIgAWoKEAoQAxAEEAkQBQ==");
constexpr QLatin1StringView kPlaylistsOnly("EgeKAQQoAEABagoQAxAEEAoQCRAF");
/// Results go on where they were found, pages where they were opened.
constexpr QLatin1StringView kInResults("search ");

QLatin1StringView only(core::Kind kind)
{
    switch (kind) {
    case core::Kind::Album:
        return kAlbumsOnly;
    case core::Kind::Artist:
        return kArtistsOnly;
    case core::Kind::Playlist:
        return kPlaylistsOnly;
    case core::Kind::Song:
    case core::Kind::Mood:
    case core::Kind::Own:
    case core::Kind::Folder:
        break;
    }
    return kSongsOnly;
}

QUrl serviceAddress()
{
    static const QString kInstead = qEnvironmentVariable("OLIVIA_DEBUG_CATALOGUE");
    return QUrl(kInstead.isEmpty() ? u"https://music.youtube.com/youtubei/v1/"_s : kInstead);
}

CatalogueError errorOf(const QNetworkReply& reply)
{
    if (reply.error() == QNetworkReply::NoError) {
        return CatalogueError::None;
    }
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 0) {
        return CatalogueError::Offline;
    }
    constexpr int kForbidden = 403;
    constexpr int kTooMany = 429;
    constexpr int kServerFault = 500;
    return status == kForbidden || status == kTooMany || status >= kServerFault ? CatalogueError::Refused
                                                                                : CatalogueError::Changed;
}

} // namespace

QString desktopCountry()
{
    const QString code = QLocale::territoryToCode(QLocale::system().territory());
    return code.size() == 2 ? code : QString();
}

YouTubeMusic::YouTubeMusic(QNetworkAccessManager& network, QString country, QObject* parent)
    : YouTubeMusic(network, std::move(country), serviceAddress(), parent)
{}

YouTubeMusic::YouTubeMusic(QNetworkAccessManager& network, QString country, QUrl address, QObject* parent)
    : QObject(parent)
    , m_network(network)
    , m_country(std::move(country))
    , m_address(std::move(address))
{}

YouTubeMusic::~YouTubeMusic() = default;

QFuture<SongPage> YouTubeMusic::searchSongs(const QString& words)
{
    return answerOf<SongPage>(post(u"search"_s, {{u"query"_s, words}, {u"params"_s, QString(kSongsOnly)}}),
                              youtube_music::songsFromSearch);
}

QFuture<PageAnswer> YouTubeMusic::searchAll(const QString& words)
{
    return answerOf<PageAnswer>(post(u"search"_s, {{u"query"_s, words}}), youtube_music::mixedResultsFrom);
}

QFuture<PageAnswer> YouTubeMusic::search(const QString& words, core::Kind kind)
{
    return answerOf<PageAnswer>(post(u"search"_s, {{u"query"_s, words}, {u"params"_s, QString(only(kind))}}),
                                [](const QByteArray& answer) {
                                    PageAnswer results = youtube_music::resultsFrom(answer);
                                    if (!results.page.next.isEmpty()) {
                                        results.page.next.prepend(kInResults);
                                    }
                                    return results;
                                });
}

QFuture<PageAnswer> YouTubeMusic::open(const QString& pageId)
{
    // A mood has a word of its own beside the page it is on.
    QJsonObject question{{u"browseId"_s, pageId.section(u' ', 0, 0)}};
    if (const QString word = pageId.section(u' ', 1); !word.isEmpty()) {
        question.insert(u"params"_s, word);
    }
    return answerOf<PageAnswer>(post(u"browse"_s, question), [pageId](const QByteArray& answer) {
        return youtube_music::pageFrom(answer, pageId);
    });
}

QFuture<ChartAnswer> YouTubeMusic::chart(const QString& country)
{
    struct Found
    {
        youtube_music::Charts charts;
        CatalogueError error = CatalogueError::None;
    };
    QJsonObject question{{u"browseId"_s, u"FEmusic_charts"_s}};
    if (const QString wanted = country.isEmpty() ? m_country : country; !wanted.isEmpty()) {
        question.insert(u"formData"_s, QJsonObject{{u"selectedValues"_s, QJsonArray{wanted}}});
    }
    return answerOf<Found>(post(u"browse"_s, question),
                           [](const QByteArray& answer) {
                               Found found{.charts = youtube_music::chartsFrom(answer)};
                               if (found.charts.songsPage.isEmpty()) {
                                   found.error = CatalogueError::Changed;
                               }
                               return found;
                           })
        .then(this,
              [this](const Found& found) {
                  if (found.error != CatalogueError::None) {
                      return QtFuture::makeReadyValueFuture(ChartAnswer{.error = found.error});
                  }
                  return open(found.charts.songsPage).then([found](const PageAnswer& answer) {
                      return ChartAnswer{.songs = answer.page.songs(),
                                         .country = found.charts.country,
                                         .countries = found.charts.countries,
                                         .error = answer.error};
                  });
              })
        .unwrap();
}

QFuture<PageAnswer> YouTubeMusic::newMusic()
{
    return open(u"FEmusic_new_releases"_s);
}

QFuture<PageAnswer> YouTubeMusic::moods()
{
    return open(u"FEmusic_moods_and_genres"_s);
}

QFuture<PageAnswer> YouTubeMusic::morePage(const QString& next)
{
    const bool inResults = next.startsWith(kInResults);
    const QString from = inResults ? next.sliced(kInResults.size()) : next;
    return answerOf<PageAnswer>(post(inResults ? u"search"_s : u"browse"_s, {{u"continuation"_s, from}}),
                                [inResults](const QByteArray& answer) {
                                    PageAnswer results = youtube_music::morePageFrom(answer);
                                    if (inResults && !results.page.next.isEmpty()) {
                                        results.page.next.prepend(kInResults);
                                    }
                                    return results;
                                });
}

QFuture<SongPage> YouTubeMusic::radio(const QString& radio)
{
    const QString song = radio.section(u' ', 0, 0);
    QJsonObject question{{u"playlistId"_s, radio.section(u' ', 1)}, {u"isAudioOnly"_s, true}};
    if (!song.isEmpty()) {
        question.insert(u"videoId"_s, song);
    }
    return answerOf<SongPage>(post(u"next"_s, question), youtube_music::songsFromRadio);
}

QFuture<Suggestions> YouTubeMusic::suggest(const QString& typed)
{
    return answerOf<Suggestions>(post(u"music/get_search_suggestions"_s, {{u"input"_s, typed}}),
                                 youtube_music::suggestions);
}

QNetworkReply* YouTubeMusic::postFor(const QString& songId)
{
    return post(
        u"next"_s,
        {{u"videoId"_s, songId}, {u"playlistId"_s, QString(u"RDAMVM"_s + songId)}, {u"isAudioOnly"_s, true}});
}

QFuture<SongPage> YouTubeMusic::song(const QString& songId)
{
    return answerOf<SongPage>(postFor(songId), [songId](const QByteArray& answer) {
        SongPage page = youtube_music::songsFromRadio(answer);
        page.songs.removeIf([&songId](const core::Song& song) { return song.id != songId; });
        page.next.clear();
        return page;
    });
}

QFuture<SongPage> YouTubeMusic::songsLike(const QString& songId)
{
    return answerOf<SongPage>(postFor(songId), [songId](const QByteArray& answer) {
        SongPage page = youtube_music::songsFromRadio(answer);
        page.songs.removeIf([&songId](const core::Song& song) { return song.id == songId; });
        return page;
    });
}

QFuture<SongPage> YouTubeMusic::more(const QString& next)
{
    return answerOf<SongPage>(post(u"next"_s, {{u"continuation"_s, next}}), youtube_music::songsFromRadio);
}

QNetworkReply* YouTubeMusic::post(const QString& what, QJsonObject question)
{
    // The answers are read in English, whatever the desktop speaks; titles and names stay as the
    // artist wrote them.
    QJsonObject client{{u"clientName"_s, u"WEB_REMIX"_s},
                       {u"clientVersion"_s, QDate::currentDate().toString(u"'1.'yyyyMMdd'.01.00'"_s)},
                       {u"hl"_s, u"en"_s}};
    if (!m_country.isEmpty()) {
        client.insert(u"gl"_s, m_country);
    }
    question.insert(u"context"_s, QJsonObject{{u"client"_s, client}});

    QUrl address = m_address.resolved(QUrl(what));
    address.setQuery(u"prettyPrint=false"_s);
    QNetworkRequest request(address);
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    request.setHeader(QNetworkRequest::UserAgentHeader, u"Mozilla/5.0"_s);
    request.setRawHeader("Origin", "https://music.youtube.com");
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(kPatience);
    return m_network.post(request, QJsonDocument(question).toJson(QJsonDocument::Compact));
}

template <typename Answer, typename Read>
QFuture<Answer> YouTubeMusic::answerOf(QNetworkReply* reply, Read read)
{
    auto promise = std::make_shared<QPromise<Answer>>();
    promise->start();
    reply->setParent(this);
    connect(reply, &QNetworkReply::finished, this, [reply, promise, read] {
        reply->deleteLater();
        Answer answer;
        answer.error = errorOf(*reply);
        if (answer.error == CatalogueError::None) {
            answer = read(reply->readAll());
        }
        if (answer.error != CatalogueError::None) {
            qCWarning(lcCatalogue) << reply->url().path() << "failed:" << reply->error()
                                   << reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        }
        promise->addResult(std::move(answer));
        promise->finish();
    });
    return promise->future();
}

} // namespace olivia::services
