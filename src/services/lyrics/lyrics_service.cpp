#include "services/lyrics/lyrics_service.h"

#include "services/catalogue/match.h"
#include "services/logging.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

using core::Song;

namespace {

constexpr auto kPatience = 20s;
constexpr auto kFirstRest = 30s;
constexpr auto kLongestRest = 3600s;
/// Two versions this near in length are the same recording.
constexpr auto kSameLength = 3s;
constexpr int kTooMany = 429;
constexpr int kBusy = 503;

FoundLyrics readOne(const QJsonObject& one)
{
    FoundLyrics found{.title = one.value(u"trackName"_s).toString(),
                      .artist = one.value(u"artistName"_s).toString(),
                      .album = one.value(u"albumName"_s).toString(),
                      .length = std::chrono::seconds(qRound64(one.value(u"duration"_s).toDouble())),
                      .lyrics = {}};
    const QString timed = one.value(u"syncedLyrics"_s).toString();
    found.lyrics = core::lyricsOf(timed.isEmpty() ? one.value(u"plainLyrics"_s).toString() : timed);
    found.lyrics.instrumental = one.value(u"instrumental"_s).toBool();
    return found;
}

LyricsAnswer read(QNetworkReply& reply)
{
    if (reply.error() != QNetworkReply::NoError) {
        const bool answered = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid();
        qCWarning(lcLyrics) << "no answer:" << reply.error();
        return {.found = {}, .error = answered ? LyricsError::Failed : LyricsError::Offline};
    }
    const QJsonDocument document = QJsonDocument::fromJson(reply.readAll());
    if (!document.isArray()) {
        return {.found = {}, .error = LyricsError::Failed};
    }
    LyricsAnswer answer;
    for (const QJsonValue& one : document.array()) {
        FoundLyrics found = readOne(one.toObject());
        if (!found.lyrics.isEmpty() || found.lyrics.instrumental) {
            answer.found.append(std::move(found));
        }
    }
    return answer;
}

/// Without what other lists add to it, "(feat. ...)" or "- Remastered 2011".
QString plainTitle(const QString& title)
{
    static const QRegularExpression kAdded(
        uR"(\s*[\(\[][^\)\]]*(feat|ft\.|with|remaster|official|video|audio|lyric)[^\)\]]*[\)\]]|\s+-\s+[^-]*remaster[^-]*$)"_s,
        QRegularExpression::CaseInsensitiveOption);
    const QString plain = QString(title).remove(kAdded).trimmed();
    return plain.isEmpty() ? title : plain;
}

} // namespace

LyricsService::LyricsService(QNetworkAccessManager& network, const QUrl& address, QObject* parent)
    : QObject(parent)
    , m_network(network)
    , m_address(address.isEmpty() ? QUrl(u"https://lrclib.net/api/"_s) : address)
{}

LyricsService::~LyricsService()
{
    if (QNetworkReply* reply = m_reply.data(); reply != nullptr) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

QFuture<LyricsAnswer> LyricsService::versionsOf(const Song& song)
{
    const QString artist = song.artists.isEmpty() ? QString() : firstArtist(song.artists.constFirst().name);
    if (artist.isEmpty()) {
        return search(plainTitle(song.title));
    }
    return ask({{u"track_name"_s, plainTitle(song.title)}, {u"artist_name"_s, artist}});
}

QFuture<LyricsAnswer> LyricsService::search(const QString& words)
{
    return ask({{u"q"_s, words}});
}

QFuture<LyricsAnswer> LyricsService::ask(const QList<std::pair<QString, QString>>& query)
{
    QUrlQuery asked;
    for (const auto& [name, value] : query) {
        asked.addQueryItem(name, QString::fromUtf8(QUrl::toPercentEncoding(value)));
    }
    QUrl address = m_address.resolved(QUrl(u"search"_s));
    address.setQuery(asked);
    Question question{.address = address, .promise = {}};
    question.promise.start();
    const QFuture<LyricsAnswer> future = question.promise.future();
    m_questions.push_back(std::move(question));
    askNext();
    return future;
}

void LyricsService::askNext()
{
    if (m_reply != nullptr || m_questions.empty()) {
        return;
    }
    if (m_resting.isValid() && m_resting.durationElapsed() < m_rest) {
        for (Question& question : std::exchange(m_questions, {})) {
            question.promise.addResult(LyricsAnswer{.found = {}, .error = LyricsError::Failed});
            question.promise.finish();
        }
        return;
    }
    QNetworkRequest request(m_questions.front().address);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QString(u"Olivia/"_s + QCoreApplication::applicationVersion()));
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(kPatience);
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::finished, this, &LyricsService::onAnswer);
}

void LyricsService::onAnswer()
{
    QNetworkReply* reply = std::exchange(m_reply, nullptr);
    reply->deleteLater();
    Question question = std::move(m_questions.front());
    m_questions.pop_front();
    rest(*reply);
    question.promise.addResult(read(*reply));
    question.promise.finish();
    askNext();
}

void LyricsService::rest(const QNetworkReply& reply)
{
    const int status = reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != kTooMany && status != kBusy) {
        m_resting.invalidate();
        m_rest = 0s;
        return;
    }
    const std::chrono::seconds named(reply.rawHeader("Retry-After").toInt());
    m_rest = std::clamp<std::chrono::seconds>(std::max(named, m_rest * 2), kFirstRest, kLongestRest);
    m_resting.start();
}

std::optional<core::Lyrics> bestLyrics(const Song& song, const QList<FoundLyrics>& found)
{
    QList<Song> timed;
    QList<Song> near;
    QList<Song> others;
    for (qsizetype i = 0; i < found.size(); ++i) {
        const FoundLyrics& one = found.at(i);
        const Song version{.id = QString::number(i),
                           .title = one.title,
                           .artists = {{.name = one.artist, .id = {}}},
                           .album = {.name = one.album, .id = {}},
                           .length = one.length,
                           .cover = {}};
        const bool fits = song.length == 0s || one.length == 0s ||
                          std::chrono::abs(one.length - song.length) <= kSameLength;
        (!fits ? others : one.lyrics.timed ? timed : near).append(version);
    }
    const core::NamedSong wanted{.title = song.title, .artist = song.artistNames(), .length = song.length};
    for (const QList<Song>& some : {timed, near}) {
        if (const std::optional<Song> best = bestFor(wanted, some)) {
            return found.at(best->id.toLongLong()).lyrics;
        }
    }
    if (const std::optional<Song> best = bestFor(wanted, others)) {
        const core::Lyrics& lyrics = found.at(best->id.toLongLong()).lyrics;
        return lyrics.instrumental ? lyrics : core::lyricsOf(lyrics.plain());
    }
    return std::nullopt;
}

} // namespace olivia::services
