#include "services/catalogue/youtube_music.h"

#include "services/catalogue/youtube_music_answers.h"
#include "services/logging.h"

#include <QDate>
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

QUrl serviceAddress()
{
    return QUrl(u"https://music.youtube.com/youtubei/v1/"_s);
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

QFuture<Suggestions> YouTubeMusic::suggest(const QString& typed)
{
    return answerOf<Suggestions>(post(u"music/get_search_suggestions"_s, {{u"input"_s, typed}}),
                                 youtube_music::suggestions);
}

QFuture<SongPage> YouTubeMusic::songsLike(const QString& songId)
{
    QNetworkReply* reply =
        post(u"next"_s,
             {{u"videoId"_s, songId}, {u"playlistId"_s, QString(u"RDAMVM"_s + songId)}, {u"isAudioOnly"_s, true}});
    return answerOf<SongPage>(reply, [songId](const QByteArray& answer) {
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
