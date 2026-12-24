#include "services/player/player.h"

#include "services/logging.h"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

/// An address often works a little before the time it names.
constexpr auto kEarly = 2s;
/// A song that ends this long before its end was cut off.
constexpr auto kCutOff = 8s;
/// The position is told in steps, not for every piece of sound.
constexpr auto kStep = 200ms;

MpvHandle::Options options(const QByteArray& audioOutput)
{
    MpvHandle::Options options{
        {"config", "no"},
        {"terminal", "no"},
        {"idle", "yes"},
        {"?ytdl", "no"},
        {"?load-scripts", "no"},
        {"?load-stats-overlay", "no"},
        {"?load-console", "no"},
        {"?load-select", "no"},
        {"?load-positioning", "no"},
        {"?load-commands", "no"},
        {"?load-context-menu", "no"},
        {"?load-auto-profiles", "no"},
        {"input-default-bindings", "no"},
        {"audio-display", "no"},
        {"vid", "no"},
        {"sid", "no"},
        {"vo", "libmpv"},
        {"gapless-audio", "weak"},
        {"prefetch-playlist", "yes"},
        {"volume-max", "100"},
        {"network-timeout", "15"},
        {"stream-lavf-o", "reconnect=1,reconnect_on_network_error=1,reconnect_delay_max=5"},
        {"cache", "yes"},
        {"demuxer-max-bytes", "32MiB"},
        {"demuxer-max-back-bytes", "32MiB"},
        {"audio-client-name", QCoreApplication::applicationName().toUtf8()},
    };
    if (!audioOutput.isEmpty()) {
        options.append({"ao", audioOutput});
    }
    return options;
}

std::chrono::milliseconds fromSeconds(double seconds)
{
    return std::chrono::milliseconds(std::llround(seconds * 1000));
}

qint64 entryIn(const QVariant& result)
{
    return result.toMap().value(u"playlist_entry_id"_s).toLongLong();
}

} // namespace

Player::Player(SoundSource& sounds, const QByteArray& audioOutput, QObject* parent)
    : QObject(parent)
    , m_sounds(sounds)
    , m_visualizer(&m_mpv)
{
    m_untilReady.setSingleShot(true);
    connect(&m_untilReady, &QTimer::timeout, this, &Player::load);
    m_untilNextReady.setSingleShot(true);
    connect(&m_untilNextReady, &QTimer::timeout, this, &Player::queueNext);
    connect(&m_sounds, &SoundSource::found, this, &Player::onFound);
    connect(&m_sounds, &SoundSource::prepared, this, [this](const QString& songId) {
        if (m_next && m_next->id == songId) {
            queueNext();
        }
    });
    connect(&m_sounds, &SoundSource::failed, this, [this](const QString& songId, SoundError error) {
        if (m_state == State::Starting && songId == m_song.id) {
            fail(error);
        }
    });

    connect(&m_mpv, &MpvHandle::propertyChanged, this, &Player::onProperty);
    connect(&m_mpv, &MpvHandle::commandFinished, this,
            [this](quint64 id, int /*error*/, const QVariant& result) { onCommandFinished(id, result); });
    connect(&m_mpv, &MpvHandle::fileLoaded, this, &Player::onFileLoaded);
    connect(&m_mpv, &MpvHandle::fileEnded, this, &Player::onFileEnded);
    if (!m_mpv.create(options(audioOutput))) {
        qCWarning(lcPlayer) << "no player:" << m_mpv.errorText();
        return;
    }
    m_mpv.requestLog("warn");
    m_visualizer.prepare();
    m_mpv.observe("time-pos");
    m_mpv.observe("duration");
    m_mpv.observe("paused-for-cache");
}

Player::~Player() = default;

std::chrono::milliseconds Player::length() const
{
    return m_length > 0ms ? m_length : std::chrono::milliseconds(m_song.length);
}

void Player::play(const core::Song& song)
{
    dropQueued();
    m_next.reset();
    m_wantsPause = false;
    m_untilReady.stop();
    m_entry = 0;
    m_loading = 0;
    m_mpv.command({u"stop"_s});
    begin(song);
    look();
}

void Player::await(const core::Song& song, std::chrono::milliseconds position)
{
    stop();
    begin(song);
    m_resumeAt = length() > 0ms ? std::clamp(position, 0ms, length()) : position;
    m_position = m_resumeAt;
    Q_EMIT positionChanged();
    Q_EMIT stateChanged();
}

void Player::begin(const core::Song& song)
{
    m_song = song;
    m_sound.reset();
    m_attempt = Attempt::First;
    m_resumeAt = 0ms;
    m_position = 0ms;
    m_length = 0ms;
    Q_EMIT songChanged();
    Q_EMIT positionChanged();
    Q_EMIT lengthChanged();
}

void Player::look()
{
    setState(State::Starting);
    if (isUsable()) {
        m_sounds.find(m_song.id);
    } else {
        fail(SoundError::Engine);
    }
}

void Player::onFound(const Sound& sound)
{
    if (m_state != State::Starting || sound.songId != m_song.id) {
        return;
    }
    m_sound = sound;
    const auto wait = QDateTime::currentDateTime().msecsTo(sound.readyAt.addDuration(-kEarly));
    if (sound.readyAt.isValid() && wait > 0) {
        m_untilReady.start(std::chrono::milliseconds(wait));
    } else {
        load();
    }
}

QVariantList Player::loadCommand(const Sound& sound, bool after) const
{
    QVariantMap forThis{{u"user-agent"_s, sound.userAgent}};
    if (!after && m_resumeAt > 0ms) {
        forThis.insert(u"start"_s, QString::number(static_cast<double>(m_resumeAt.count()) / 1000));
    }
    return {u"loadfile"_s, QString::fromUtf8(sound.url.toEncoded()), after ? u"append"_s : u"replace"_s, -1,
            forThis};
}

void Player::load()
{
    if (!m_sound) {
        return;
    }
    m_entry = 0;
    // Only here: a change while a song plays would interrupt it.
    const bool measures = m_measures && m_visualizer.prepare();
    if (measures != m_measuring) {
        m_measuring = measures;
        m_mpv.setProperty("lavfi-complex", measures ? Visualizer::graph() : QString());
    }
    m_mpv.setProperty("pause", m_wantsPause);
    m_loading = m_mpv.command(loadCommand(*m_sound, false));
}

void Player::onCommandFinished(quint64 id, const QVariant& result)
{
    if (id == m_loading) {
        m_loading = 0;
        m_entry = entryIn(result);
    } else if (id == m_queueing) {
        m_queueing = 0;
        m_queuedEntry = entryIn(result);
    }
}

void Player::onFileLoaded()
{
    if (m_state == State::Starting) {
        setState(m_wantsPause ? State::Paused : State::Playing);
        queueNext();
    }
}

void Player::onProperty(const QString& name, const QVariant& value)
{
    if (name == u"time-pos"_s && value.isValid()) {
        onPosition(value.toDouble());
    } else if (name == u"duration"_s && value.isValid()) {
        m_length = fromSeconds(value.toDouble());
        Q_EMIT lengthChanged();
    } else if (name == u"paused-for-cache"_s) {
        if (value.toBool() && m_state == State::Playing) {
            setState(State::Waiting);
        } else if (!value.toBool() && m_state == State::Waiting) {
            setState(State::Playing);
        }
    }
}

void Player::onPosition(double seconds)
{
    if (m_state == State::Starting || m_state == State::Stopped || m_state == State::Failed) {
        return;
    }
    const std::chrono::milliseconds position = std::max(0ms, fromSeconds(seconds));
    if (std::chrono::abs(position - m_position) >= kStep) {
        m_position = position;
        Q_EMIT positionChanged();
    }
}

bool Player::endedEarly() const
{
    // The length of a file is a guess when it does not say; nothing cuts it off.
    const bool isFile = m_sound && m_sound->url.isLocalFile();
    return !isFile && m_length > 0ms && m_length - m_position > kCutOff;
}

void Player::onFileEnded(const MpvHandle::EndFile& end)
{
    if (end.entryId != m_entry || m_entry == 0) {
        return;
    }
    if (end.reason == MPV_END_FILE_REASON_ERROR || (end.reason == MPV_END_FILE_REASON_EOF && endedEarly())) {
        onBroken();
        return;
    }
    if (end.reason != MPV_END_FILE_REASON_EOF) {
        return;
    }
    m_entry = 0;
    if (m_queuedEntry != 0 && m_next) {
        // The library has gone on to it by itself.
        const core::Song next = *std::exchange(m_next, std::nullopt);
        const std::optional<Sound> sound = m_sounds.known(next.id);
        m_entry = std::exchange(m_queuedEntry, 0);
        begin(next);
        m_sound = sound;
        setState(State::Starting);
        Q_EMIT nextStarted();
    } else if (m_next) {
        const core::Song next = *std::exchange(m_next, std::nullopt);
        begin(next);
        look();
        Q_EMIT nextStarted();
    } else {
        m_resumeAt = 0ms;
        setState(State::Stopped);
        Q_EMIT ended();
    }
}

void Player::onBroken()
{
    dropQueued();
    m_entry = 0;
    if (m_state != State::Starting) {
        // It played: go on from there, with every remedy open again.
        qCInfo(lcPlayer) << m_song.id << "broke off at" << m_position.count() << "ms";
        m_resumeAt = m_position;
        m_attempt = Attempt::First;
    }
    setState(State::Starting);
    const qint64 untilReady =
        m_sound && m_sound->readyAt.isValid() ? QDateTime::currentDateTime().msecsTo(m_sound->readyAt) : 0;
    if (m_attempt == Attempt::First && untilReady > 0) {
        m_attempt = Attempt::WhenReady;
        m_untilReady.start(std::chrono::milliseconds(untilReady));
    } else if (m_attempt != Attempt::NewAddress) {
        m_attempt = Attempt::NewAddress;
        m_sounds.forget(m_song.id);
        look();
    } else {
        fail(SoundError::Unknown);
    }
}

void Player::setNext(const std::optional<core::Song>& next)
{
    if (next == m_next) {
        return;
    }
    dropQueued();
    m_next = next;
    queueNext();
}

void Player::queueNext()
{
    const bool plays = m_state == State::Playing || m_state == State::Paused || m_state == State::Waiting;
    if (!plays || !m_next || m_queuedEntry != 0 || m_queueing != 0) {
        return;
    }
    const std::optional<Sound> sound = m_sounds.known(m_next->id);
    if (!sound) {
        return;
    }
    // The library may open it at once, so it gets the address only when that works.
    const qint64 wait = sound->readyAt.isValid() ? QDateTime::currentDateTime().msecsTo(sound->readyAt) : 0;
    if (wait > 0) {
        m_untilNextReady.start(std::chrono::milliseconds(wait));
    } else {
        m_queueing = m_mpv.command(loadCommand(*sound, true));
    }
}

void Player::dropQueued()
{
    // Keeps the entry that plays.
    m_mpv.command({u"playlist-clear"_s});
    m_untilNextReady.stop();
    m_queueing = 0;
    m_queuedEntry = 0;
}

void Player::pause()
{
    m_wantsPause = true;
    m_mpv.setProperty("pause", true);
    if (m_state == State::Playing || m_state == State::Waiting) {
        setState(State::Paused);
    } else if (m_state == State::Starting) {
        Q_EMIT stateChanged();
    }
}

void Player::resume()
{
    m_wantsPause = false;
    if (m_state == State::Paused) {
        m_mpv.setProperty("pause", false);
        setState(State::Playing);
    } else if (m_state == State::Starting) {
        m_mpv.setProperty("pause", false);
        Q_EMIT stateChanged();
    } else if (m_state == State::Failed || (m_state == State::Stopped && !m_song.id.isEmpty())) {
        m_attempt = Attempt::First;
        m_position = m_resumeAt;
        look();
    }
}

bool Player::isGoing() const
{
    return (m_state == State::Starting && !m_wantsPause) || m_state == State::Playing ||
           m_state == State::Waiting;
}

void Player::toggle()
{
    if (isGoing()) {
        pause();
    } else {
        resume();
    }
}

void Player::stop()
{
    dropQueued();
    m_next.reset();
    m_untilReady.stop();
    m_entry = 0;
    m_loading = 0;
    m_sounds.stopFinding();
    m_mpv.command({u"stop"_s});
    begin({});
    setState(State::Stopped);
}

void Player::seek(std::chrono::milliseconds position)
{
    const bool waits = m_state == State::Stopped && !m_song.id.isEmpty();
    if (!waits && m_state != State::Playing && m_state != State::Paused && m_state != State::Waiting) {
        return;
    }
    m_position = std::max(0ms, length() > 0ms ? std::min(position, length()) : position);
    if (waits) {
        m_resumeAt = m_position;
        Q_EMIT positionChanged();
        return;
    }
    m_mpv.command({u"seek"_s, static_cast<double>(m_position.count()) / 1000, u"absolute"_s});
    Q_EMIT positionChanged();
}

void Player::setVolume(int volume)
{
    const int wanted = std::clamp(volume, 0, 100);
    if (wanted != m_volume) {
        m_volume = wanted;
        m_mpv.setProperty("volume", wanted);
        Q_EMIT volumeChanged();
    }
}

void Player::setMuted(bool muted)
{
    if (muted != m_muted) {
        m_muted = muted;
        m_mpv.setProperty("mute", muted);
        Q_EMIT volumeChanged();
    }
}

void Player::setState(State state)
{
    if (state != m_state) {
        m_state = state;
        Q_EMIT stateChanged();
    }
}

void Player::fail(SoundError error)
{
    m_error = error;
    m_state = State::Failed;
    Q_EMIT stateChanged();
}

} // namespace olivia::services
