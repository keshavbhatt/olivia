#include "services/offline/offline_songs.h"

#include "core/music/song_search.h"
#include "services/library/store.h"
#include "services/logging.h"

#include <QDateTime>
#include <QDir>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QStorageInfo>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

using core::Song;

namespace {

/// The servers slow down whoever asks for all of a song at once.
constexpr qint64 kPart = 4LL * 1024 * 1024;
constexpr qint64 kMostBytes = 1024LL * 1024 * 1024;
/// The disk is not filled to its last byte for a song.
constexpr qint64 kSpareBytes = 100LL * 1024 * 1024;
constexpr auto kPatience = 30s;
/// An address may stop working; a new one is asked for this many times.
constexpr int kMostTries = 2;

} // namespace

OfflineSongs::OfflineSongs(Store& store, SoundSource& sounds, std::function<void(const QString&)> prepare,
                           QString folder, QObject* parent)
    : QObject(parent)
    , m_store(store)
    , m_sounds(sounds)
    , m_prepare(std::move(prepare))
    , m_folder(std::move(folder))
{
    m_again.setSingleShot(true);
    connect(&m_again, &QTimer::timeout, this, qOverload<>(&OfflineSongs::retry));
    const auto onKnown = [this](const QString& songId) {
        if (songId == m_current && m_reply == nullptr) {
            if (const std::optional<Sound> sound = m_sounds.known(songId)) {
                fetch(*sound);
            }
        }
    };
    connect(&sounds, &SoundSource::prepared, this, onKnown);
    // The listener may have started the same song meanwhile.
    connect(&sounds, &SoundSource::found, this, [onKnown](const Sound& sound) { onKnown(sound.songId); });
    const auto onNotKnown = [this](const QString& songId, SoundError error) {
        if (songId == m_current && m_reply == nullptr) {
            fail(error);
        }
    };
    connect(&sounds, &SoundSource::notPrepared, this, onNotKnown);
    connect(&sounds, &SoundSource::failed, this, onNotKnown);
    load();
    QTimer::singleShot(0, this, &OfflineSongs::next);
}

OfflineSongs::~OfflineSongs()
{
    drop();
}

void OfflineSongs::load()
{
    QSqlQuery query = m_store.prepared(u"SELECT song, state, name, place, bytes FROM offline"_s);
    if (!m_store.run(query)) {
        return;
    }
    while (query.next()) {
        Entry entry{.state = static_cast<State>(query.value(1).toInt()),
                    .name = query.value(2).toString(),
                    .place = query.value(3).toLongLong(),
                    .bytes = query.value(4).toLongLong()};
        const QString id = query.value(0).toString();
        if (entry.state == State::Kept && !QFile::exists(fileOf(id))) {
            entry.state = State::Waiting;
        }
        m_lastPlace = std::max(m_lastPlace, entry.place);
        m_songs.insert(id, entry);
    }
}

QString OfflineSongs::fileOf(const QString& songId, bool whole) const
{
    // An id is letters, digits, - and _; anything else never becomes a path.
    static const QRegularExpression kOther(u"[^A-Za-z0-9_-]"_s);
    return m_folder + u'/' + QString(songId).remove(kOther) + (whole ? u".song"_s : u".part"_s);
}

QString OfflineSongs::pathOf(const QString& songId) const
{
    const QString file = isKept(songId) ? fileOf(songId) : QString();
    return QFile::exists(file) ? file : QString();
}

void OfflineSongs::write(const QString& songId, const Entry& entry)
{
    m_songs.insert(songId, entry);
    QSqlQuery query = m_store.prepared(u"INSERT OR REPLACE INTO offline VALUES (?, ?, ?, ?, ?)"_s);
    query.addBindValue(songId);
    query.addBindValue(static_cast<int>(entry.state));
    query.addBindValue(entry.name.isNull() ? u""_s : entry.name);
    query.addBindValue(entry.place);
    query.addBindValue(entry.bytes);
    m_store.run(query);
}

void OfflineSongs::keep(const QList<Song>& songs, const QString& name)
{
    m_store.begin();
    for (const Song& song : songs) {
        const State known = state(song.id);
        if (!core::isOnline(song.id) || known == State::Kept || known == State::Waiting) {
            continue;
        }
        m_store.keepSong(song);
        write(song.id, {.state = State::Waiting, .name = name, .place = ++m_lastPlace});
    }
    m_store.commit();
    Q_EMIT changed();
    next();
}

void OfflineSongs::remove(const QStringList& songIds)
{
    if (songIds.contains(m_current)) {
        drop();
        m_current.clear();
    }
    m_store.begin();
    for (const QString& id : songIds) {
        if (m_songs.remove(id) == 0) {
            continue;
        }
        QSqlQuery query = m_store.prepared(u"DELETE FROM offline WHERE song = ?"_s);
        query.addBindValue(id);
        m_store.run(query);
        for (const bool whole : {true, false}) {
            QFile::remove(fileOf(id, whole));
        }
    }
    m_store.commit();
    if (m_problem == Problem::DiskFull) {
        retry();
    }
    Q_EMIT changed();
    next();
}

void OfflineSongs::removeAll()
{
    remove(m_songs.keys());
}

void OfflineSongs::stop(const QString& name)
{
    QStringList left;
    for (auto song = m_songs.cbegin(); song != m_songs.cend(); ++song) {
        if (song->state == State::Waiting && song->name == name) {
            left.append(song.key());
        }
    }
    remove(left);
}

void OfflineSongs::retry(const QString& songId)
{
    if (state(songId) == State::Failed) {
        Entry entry = m_songs.value(songId);
        entry.state = State::Waiting;
        entry.place = ++m_lastPlace;
        write(songId, entry);
        Q_EMIT changed();
        next();
    }
}

void OfflineSongs::retry()
{
    m_again.stop();
    m_problem = Problem::None;
    Q_EMIT changed();
    next();
}

void OfflineSongs::setHeld(bool held)
{
    if (m_held == held) {
        return;
    }
    m_held = held;
    if (held) {
        drop();
        m_current.clear();
        Q_EMIT changed();
    } else {
        m_rest = kFirstRest;
        retry();
    }
}

QString OfflineSongs::firstWaiting() const
{
    QString first;
    qint64 place = 0;
    for (auto song = m_songs.cbegin(); song != m_songs.cend(); ++song) {
        if (song->state == State::Waiting && (first.isEmpty() || song->place < place)) {
            first = song.key();
            place = song->place;
        }
    }
    return first;
}

void OfflineSongs::next()
{
    if (!m_current.isEmpty() || m_held || m_problem != Problem::None) {
        return;
    }
    m_current = firstWaiting();
    if (m_current.isEmpty()) {
        return;
    }
    m_tries = 0;
    m_percent = 0;
    Q_EMIT changed();
    if (const std::optional<Sound> sound = m_sounds.known(m_current)) {
        fetch(*sound);
    } else {
        m_prepare(m_current);
    }
}

void OfflineSongs::fetch(const Sound& sound)
{
    if (!QDir().mkpath(m_folder) || QStorageInfo(m_folder).bytesAvailable() < kSpareBytes) {
        rest(Problem::DiskFull);
        return;
    }
    m_sound = sound;
    m_size = 0;
    m_file = std::make_unique<QFile>(fileOf(m_current, false));
    if (!m_file->open(QIODevice::WriteOnly)) {
        qCWarning(lcLibrary) << "a song cannot be kept:" << m_file->errorString();
        rest(Problem::DiskFull);
        return;
    }
    const qint64 wait = sound.readyAt.isValid() ? QDateTime::currentDateTime().msecsTo(sound.readyAt) : 0;
    if (wait > 0) {
        QTimer::singleShot(std::chrono::milliseconds(wait), this, [this, id = m_current] {
            if (m_current == id && m_file != nullptr && m_reply == nullptr) {
                askPart();
            }
        });
    } else {
        askPart();
    }
}

void OfflineSongs::askPart()
{
    QNetworkRequest request(m_sound.url);
    request.setHeader(QNetworkRequest::UserAgentHeader, m_sound.userAgent);
    request.setRawHeader("Accept-Encoding", "identity");
    const qint64 from = m_file->pos();
    request.setRawHeader("Range",
                         "bytes=" + QByteArray::number(from) + '-' + QByteArray::number(from + kPart - 1));
    request.setTransferTimeout(kPatience);
    m_reply = m_network.get(request);
    connect(m_reply, &QNetworkReply::readyRead, this, &OfflineSongs::onData);
    connect(m_reply, &QNetworkReply::finished, this, &OfflineSongs::onPart);
}

void OfflineSongs::onData()
{
    QNetworkReply* reply = m_reply;
    if (reply == nullptr || m_file == nullptr) {
        return;
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200 && status != 206) {
        return;
    }
    if (m_size == 0) {
        const QByteArray range = reply->rawHeader("Content-Range");
        m_size = status == 206 ? range.mid(range.indexOf('/') + 1).toLongLong()
                               : reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
    }
    const QByteArray data = reply->readAll();
    if (m_file->write(data) != data.size() || m_file->pos() > kMostBytes) {
        rest(Problem::DiskFull);
        return;
    }
    const int percent = m_size > 0 ? static_cast<int>(m_file->pos() * 100 / m_size) : 0;
    if (percent != m_percent) {
        m_percent = percent;
        Q_EMIT moved();
    }
}

void OfflineSongs::onPart()
{
    onData();
    QNetworkReply* reply = std::exchange(m_reply, nullptr);
    if (reply == nullptr) {
        return;
    }
    reply->deleteLater();
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError) {
        m_file.reset();
        if (status == 0) {
            rest(Problem::Offline);
        } else if (++m_tries < kMostTries) {
            m_sounds.forget(m_current);
            m_prepare(m_current);
        } else {
            fail(status == 429 ? SoundError::Refused : SoundError::Unknown);
        }
        return;
    }
    if (status == 206 && m_file->pos() < m_size) {
        askPart();
    } else {
        finish();
    }
}

void OfflineSongs::finish()
{
    Entry entry = m_songs.value(m_current);
    entry.bytes = m_file->pos();
    const bool whole = entry.bytes > 0 && (m_size == 0 || entry.bytes == m_size);
    const QString file = fileOf(m_current);
    if (!whole || !m_file->flush()) {
        fail(SoundError::Unknown);
        return;
    }
    QFile::remove(file);
    if (!m_file->rename(file)) {
        qCWarning(lcLibrary) << "a song cannot be kept:" << m_file->errorString();
        rest(Problem::DiskFull);
        return;
    }
    m_file.reset();
    m_rest = kFirstRest;
    entry.state = State::Kept;
    const QString id = std::exchange(m_current, {});
    write(id, entry);
    if (const std::optional<Song> song = songOf(id)) {
        Q_EMIT kept(*song);
    }
    Q_EMIT changed();
    next();
}

void OfflineSongs::fail(SoundError error)
{
    if (error == SoundError::Offline || error == SoundError::Refused || error == SoundError::Engine) {
        rest(Problem::Offline);
        return;
    }
    drop();
    const QString id = std::exchange(m_current, {});
    Entry entry = m_songs.value(id);
    entry.state = State::Failed;
    write(id, entry);
    Q_EMIT changed();
    next();
}

void OfflineSongs::rest(Problem problem)
{
    drop();
    m_current.clear();
    m_problem = problem;
    if (problem == Problem::Offline) {
        m_again.start(m_rest);
        m_rest = std::min(m_rest * 2, kLongestRest);
    }
    Q_EMIT changed();
}

void OfflineSongs::drop()
{
    if (QNetworkReply* reply = std::exchange(m_reply, nullptr)) {
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    if (m_file != nullptr) {
        m_file->remove();
        m_file.reset();
    }
    m_percent = 0;
}

std::optional<Song> OfflineSongs::songOf(const QString& songId) const
{
    QSqlQuery query = m_store.prepared(u"SELECT * FROM songs WHERE id = ?"_s);
    query.addBindValue(songId);
    const QList<Song> found = m_store.songsOf(query);
    return found.isEmpty() ? std::nullopt : std::optional(found.constFirst());
}

QList<Song> OfflineSongs::songs() const
{
    QSqlQuery query = m_store.prepared(
        u"SELECT songs.* FROM offline JOIN songs ON songs.id = offline.song"
        " ORDER BY offline.state <> 1, iif(offline.state = 1, offline.place, -offline.place)"_s);
    return m_store.songsOf(query);
}

QList<Song> OfflineSongs::keptSongs() const
{
    QList<Song> kept = songs();
    kept.removeIf([this](const Song& song) { return !isKept(song.id); });
    return kept;
}

QList<Song> OfflineSongs::find(const QString& words) const
{
    return core::songsWith(keptSongs(), words);
}

qsizetype OfflineSongs::keptCount() const
{
    return std::ranges::count_if(m_songs, [](const Entry& one) { return one.state == State::Kept; });
}

qsizetype OfflineSongs::waiting() const
{
    return std::ranges::count_if(m_songs, [](const Entry& one) { return one.state == State::Waiting; });
}

qint64 OfflineSongs::bytes() const
{
    qint64 all = 0;
    for (const Entry& one : m_songs) {
        all += one.state == State::Kept ? one.bytes : 0;
    }
    return all;
}

OfflineSongs::Batch OfflineSongs::batch() const
{
    const QString id = m_current.isEmpty() ? firstWaiting() : m_current;
    if (id.isEmpty()) {
        return {};
    }
    Batch batch{.name = m_songs.value(id).name};
    for (const Entry& one : m_songs) {
        if (one.name == batch.name) {
            ++batch.total;
            batch.kept += one.state == State::Kept ? 1 : 0;
        }
    }
    return batch;
}

} // namespace olivia::services
