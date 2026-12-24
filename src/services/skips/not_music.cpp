#include "services/skips/not_music.h"

#include "core/music/song.h"
#include "services/library/store.h"
#include "services/logging.h"
#include "services/player/player.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSqlQuery>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

using Time = std::chrono::milliseconds;

constexpr auto kPatience = 15s;
/// After the service said that it was asked too much, or broke down.
constexpr auto kRest = 10min;
constexpr int kNothingKnown = 404;
constexpr int kDaysUntilAgain = 14;
constexpr qsizetype kHashLetters = 4;
/// Less is not worth a jump.
constexpr auto kLeast = 1s;
/// Marks for another version of the sound do not fit this one.
constexpr auto kSameLength = 3s;
/// Two looks this near each other are the song going on, not a move in it.
constexpr auto kStep = 2s;
/// The end is left to come by itself, so that what follows a song follows.
constexpr auto kEnd = 200ms;

Time timeOf(const QJsonValue& seconds)
{
    return Time(qRound64(seconds.toDouble() * 1000));
}

QString textOf(const Cuts& cuts)
{
    QStringList parts;
    for (const Cut& cut : cuts) {
        parts.append(QString(QString::number(cut.from.count()) + u'-' + QString::number(cut.to.count())));
    }
    return parts.isEmpty() ? u""_s : parts.join(u';');
}

Cuts cutsIn(const QString& text)
{
    Cuts cuts;
    const QStringList parts = text.split(u';', Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        const QStringList ends = part.split(u'-');
        cuts.append({.from = Time(ends.first().toLongLong()), .to = Time(ends.last().toLongLong())});
    }
    return cuts;
}

const Cut* cutAt(const Cuts& cuts, Time position)
{
    const auto cut = std::ranges::find_if(
        cuts, [position](const Cut& one) { return position >= one.from && position < one.to; });
    return cut == cuts.end() ? nullptr : &*cut;
}

} // namespace

NotMusic::NotMusic(Store& store, QNetworkAccessManager& network, Player& player, const QUrl& address,
                   QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_network(network)
    , m_player(player)
    , m_address(address.isEmpty() ? QUrl(u"https://sponsor.ajay.app/api/skipSegments/"_s) : address)
{
    connect(&player, &Player::songChanged, this, &NotMusic::onSong);
    connect(&player, &Player::positionChanged, this, &NotMusic::onPosition);
}

NotMusic::~NotMusic() = default;

void NotMusic::setOn(bool on)
{
    if (on != m_on) {
        m_on = on;
        onSong();
    }
}

void NotMusic::onSong()
{
    m_last.reset();
    if (!m_on) {
        m_player.setCuts({});
        return;
    }
    look(m_player.song().id);
    show(m_player.song().id);
}

void NotMusic::look(const QString& songId)
{
    if (!m_on || !core::isOnline(songId) || m_known.contains(songId) || m_asking.contains(songId)) {
        return;
    }
    if (const std::optional<Cuts> cuts = read(songId)) {
        m_known.insert(songId, *cuts);
        return;
    }
    if (m_offline || (m_refused.isValid() && m_refused.durationElapsed() < kRest)) {
        return;
    }
    const QByteArray hash = QCryptographicHash::hash(songId.toUtf8(), QCryptographicHash::Sha256).toHex();
    QUrl address = m_address.resolved(QUrl(QString::fromLatin1(hash.first(kHashLetters))));
    address.setQuery(QUrlQuery{{u"categories"_s, u"[\"music_offtopic\"]"_s}});
    QNetworkRequest request(address);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QString(u"Olivia/"_s + QCoreApplication::applicationVersion()));
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(kPatience);
    m_asking.insert(songId);
    QNetworkReply* reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, songId] { onAnswer(reply, songId); });
}

void NotMusic::onAnswer(QNetworkReply* reply, const QString& songId)
{
    reply->deleteLater();
    m_asking.remove(songId);
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError && status != kNothingKnown) {
        qCInfo(lcSkips) << "no answer:" << reply->error();
        if (status != 0) {
            m_refused.start();
        }
        return;
    }
    const bool plays = m_player.song().id == songId;
    const auto length = plays ? std::chrono::duration_cast<std::chrono::seconds>(m_player.length()) : 0s;
    const Cuts cuts = status == kNothingKnown
                          ? Cuts()
                          : cutsOf(QJsonDocument::fromJson(reply->readAll()).array(), songId, length);
    keep(songId, cuts);
    m_known.insert(songId, cuts);
    if (plays) {
        m_last.reset();
    }
    show(songId);
}

Cuts NotMusic::cutsOf(const QJsonArray& answer, const QString& songId, std::chrono::seconds length)
{
    Cuts found;
    for (const QJsonValue& song : answer) {
        if (song[u"videoID"_s].toString() != songId) {
            continue;
        }
        const QJsonArray segments = song[u"segments"_s].toArray();
        for (const QJsonValue& one : segments) {
            const QJsonArray ends = one[u"segment"_s].toArray();
            const Time of = timeOf(one[u"videoDuration"_s]);
            const Cut cut{.from = timeOf(ends.at(0)), .to = timeOf(ends.at(1))};
            const bool fits = of <= 0ms || length <= 0s || std::chrono::abs(of - length) <= kSameLength;
            if (fits && one[u"actionType"_s].toString() == u"skip"_s && cut.to - cut.from >= kLeast) {
                found.append(cut);
            }
        }
    }
    std::ranges::sort(found, {}, &Cut::from);
    Cuts cuts;
    Time cutOff{0};
    for (const Cut& cut : std::as_const(found)) {
        if (!cuts.isEmpty() && cut.from <= cuts.last().to) {
            cuts.last().to = std::max(cuts.last().to, cut.to);
        } else {
            cuts.append(cut);
        }
    }
    for (const Cut& cut : std::as_const(cuts)) {
        cutOff += cut.to - cut.from;
    }
    return length > 0s && cutOff * 4 > Time(length) * 3 ? Cuts() : cuts;
}

void NotMusic::show(const QString& songId)
{
    if (m_on && songId == m_player.song().id) {
        m_player.setCuts(m_known.value(songId));
    }
}

void NotMusic::onPosition()
{
    if (m_player.state() != Player::State::Playing) {
        return;
    }
    const Cuts& cuts = m_player.cuts();
    const Time position = m_player.position();
    const Cut* cut = cutAt(cuts, position);
    const bool byItself = !m_last || (position >= *m_last && position - *m_last < kStep);
    const bool entered = cut != nullptr && (!m_last || cutAt(cuts, *m_last) != cut);
    m_last = position;
    if (byItself && entered) {
        const Time to = std::min(cut->to, m_player.length() - kEnd);
        if (to > position) {
            m_last = to;
            m_player.seek(to);
        }
    }
}

std::optional<Cuts> NotMusic::read(const QString& songId) const
{
    QSqlQuery query = m_store.prepared(u"SELECT cuts, at FROM not_music WHERE song = ?"_s);
    query.addBindValue(songId);
    if (!m_store.run(query) || !query.next()) {
        return {};
    }
    const QDateTime at = QDateTime::fromSecsSinceEpoch(query.value(1).toLongLong());
    if (!m_offline && at.daysTo(QDateTime::currentDateTime()) >= kDaysUntilAgain) {
        return {};
    }
    return cutsIn(query.value(0).toString());
}

void NotMusic::keep(const QString& songId, const Cuts& cuts)
{
    QSqlQuery query =
        m_store.prepared(u"INSERT OR REPLACE INTO not_music (song, cuts, at) VALUES (?, ?, ?)"_s);
    query.addBindValue(songId);
    query.addBindValue(textOf(cuts));
    query.addBindValue(QDateTime::currentSecsSinceEpoch());
    m_store.run(query);
}

} // namespace olivia::services
