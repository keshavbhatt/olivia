#include "services/player/player.h"

#include "services/logging.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

/// An address often works a little before the time it names.
constexpr auto kNear = 1s;
constexpr auto kLongestMove = 5s;
constexpr auto kEarly = 2s;
/// A song that ends this long before its end was cut off.
constexpr auto kCutOff = 8s;
/// The position is told in steps, not for every piece of sound.
constexpr auto kStep = 200ms;
/// The next song is opened this long before it is needed.
constexpr auto kOpenBefore = 40s;
/// A song that goes out is stopped this long after its end was due.
constexpr auto kGrace = 500ms;
constexpr auto kLongestLead = 300ms;
/// A station that went silent is tried again after this long, then twice as long, and so on.
constexpr auto kTryStationAfter = 2s;
constexpr int kMostStationTries = 5;
/// It is there again once it was heard for this long.
constexpr auto kStationIsBack = 10s;

std::chrono::milliseconds fromSeconds(double seconds)
{
    return std::chrono::milliseconds(std::llround(seconds * 1000));
}

} // namespace

Player::Player(SoundSource& sounds, const QByteArray& audioOutput, QObject* parent)
    : QObject(parent)
    , m_sounds(sounds)
    , m_decks{new Deck(m_equalizer, audioOutput, this), new Deck(m_equalizer, audioOutput, this)}
{
    m_untilReady.setSingleShot(true);
    connect(&m_untilReady, &QTimer::timeout, this, &Player::load);
    m_untilNextReady.setSingleShot(true);
    connect(&m_untilNextReady, &QTimer::timeout, this, &Player::openNext);
    m_untilChange.setSingleShot(true);
    m_untilChange.setTimerType(Qt::PreciseTimer);
    connect(&m_untilChange, &QTimer::timeout, this, &Player::change);
    m_outgoing.setSingleShot(true);
    connect(&m_outgoing, &QTimer::timeout, this, &Player::endOutgoing);
    connect(&m_sounds, &SoundSource::found, this, &Player::onFound);
    connect(&m_sounds, &SoundSource::prepared, this, [this](const QString& songId) {
        if (m_next && m_next->id == songId) {
            openNext();
        }
    });
    connect(&m_sounds, &SoundSource::failed, this, [this](const QString& songId, SoundError error) {
        if (m_state == State::Starting && songId == m_song.id) {
            fail(error);
        }
    });
    for (Deck* deck : m_decks) {
        connectDeck(deck);
    }
    m_feed.setSource(&deck().visualizer());
    MpvHandle& mpv = deck().mpv();
    connect(&mpv, &MpvHandle::propertyChanged, this, [this](const QString& name, const QVariant& value) {
        if (name == u"audio-device-list") {
            onOutputs(value);
        }
    });
    mpv.observe("audio-device-list");
}

Player::~Player()
{
    m_feed.setSource(nullptr);
}

void Player::connectDeck(Deck* deck)
{
    connect(deck, &Deck::loaded, this, [this, deck] { onLoaded(deck); });
    connect(deck, &Deck::ended, this, [this, deck](bool broken) { onEnded(deck, broken); });
    connect(deck, &Deck::positionChanged, this, [this, deck](double seconds) {
        if (deck == &this->deck()) {
            onPosition(seconds);
        }
    });
    connect(deck, &Deck::lengthChanged, this, [this, deck] {
        if (deck == &this->deck()) {
            Q_EMIT lengthChanged();
        }
    });
    connect(deck, &Deck::copied, this, [this](const QString& place, bool whole) {
        if (m_copies.done) {
            m_copies.done(place, whole);
        }
    });
    connect(deck, &Deck::waitingChanged, this, [this, deck](bool waiting) {
        if (deck == &this->deck()) {
            onWaiting(waiting);
        }
    });
}

std::chrono::milliseconds Player::length() const
{
    const std::chrono::milliseconds said = deck().length();
    return said > 0ms ? said : std::chrono::milliseconds(m_song.length);
}

bool Player::isSounding() const
{
    return m_state == State::Playing || m_state == State::Paused || m_state == State::Waiting;
}

void Player::play(const core::Song& song)
{
    endOutgoing();
    dropNext();
    m_next.reset();
    m_wantsPause = false;
    m_untilReady.stop();
    learn(deck(), m_song.id);
    deck().stop();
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
    m_cuts.clear();
    m_moving.invalidate();
    m_sound.reset();
    m_attempt = Attempt::First;
    m_brokeAt.reset();
    m_liveTries = 0;
    m_resumeAt = 0ms;
    m_position = 0ms;
    Q_EMIT songChanged();
    Q_EMIT positionChanged();
    Q_EMIT lengthChanged();
}

void Player::setCuts(const Cuts& cuts)
{
    if (cuts != m_cuts) {
        m_cuts = cuts;
        Q_EMIT cutsChanged();
    }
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

void Player::setProxy(const QString& address)
{
    for (Deck* deck : m_decks) {
        deck->mpv().setProperty("http-proxy", address);
    }
}

Deck::Track Player::trackOf(const Sound& sound)
{
    const bool copies = m_copies.placeFor && core::isOnline(sound.songId) && !sound.url.isLocalFile();
    return {.sound = sound,
            .measured = m_measures,
            .loudness = m_loudness.known ? m_loudness.known(sound.songId) : std::nullopt,
            .guessedGainDb = deck().chain().gainDb(),
            .copyTo = copies ? m_copies.placeFor(sound.songId) : QString()};
}

void Player::load()
{
    if (!m_sound) {
        return;
    }
    Deck::Track track = trackOf(*m_sound);
    track.from = m_resumeAt;
    track.paused = m_wantsPause;
    deck().chain().setFull();
    deck().load(track);
}

void Player::onLoaded(const Deck* deck)
{
    if (deck != &this->deck()) {
        if (m_nextIs == Next::Opening) {
            m_nextIs = Next::Open;
        }
    } else if (m_state == State::Starting) {
        setState(m_wantsPause ? State::Paused : State::Playing);
        openNext();
    }
}

void Player::onWaiting(bool waiting)
{
    if (waiting && m_state == State::Playing) {
        // The time left is not running down now.
        m_untilChange.stop();
        setState(State::Waiting);
    } else if (!waiting && m_state == State::Waiting) {
        setState(State::Playing);
    }
}

void Player::onPosition(double seconds)
{
    // In a pause it stays where it was put; the sound tells it a little short there.
    if (m_state != State::Playing && m_state != State::Waiting) {
        return;
    }
    const std::chrono::milliseconds position = std::max(0ms, fromSeconds(seconds));
    if (m_moving.isValid()) {
        // The sound still tells the place it left.
        if (std::chrono::abs(position - m_position) > kNear && m_moving.durationElapsed() < kLongestMove) {
            return;
        }
        m_moving.invalidate();
    }
    if (m_sinceChange.isValid() && position > 100ms) {
        const auto late = std::chrono::milliseconds(m_sinceChange.elapsed()) - position;
        m_lead = std::clamp<std::chrono::milliseconds>(late, 0ms, kLongestLead);
        m_sinceChange.invalidate();
    }
    if (isLive() && position > kStationIsBack) {
        m_liveTries = 0;
    }
    aim(position);
    if (std::chrono::abs(position - m_position) >= kStep) {
        m_position = position;
        Q_EMIT positionChanged();
        openNext();
    }
}

bool Player::endedEarly() const
{
    // The length of a file is a guess when it does not say; nothing cuts it off.
    const bool isFile = m_sound && m_sound->url.isLocalFile();
    return !isFile && deck().length() > 0ms && deck().length() - m_position > kCutOff;
}

void Player::onEnded(const Deck* deck, bool broken)
{
    if (deck != &this->deck()) {
        if (m_outgoing.isActive()) {
            endOutgoing();
        } else if (m_nextIs != Next::None) {
            m_nextIs = Next::Broken;
        }
        return;
    }
    if (isLive()) {
        onStationBroken();
        return;
    }
    if (broken || endedEarly()) {
        onBroken();
        return;
    }
    learn(*deck, m_song.id);
    if (m_nextIs == Next::Opening || m_nextIs == Next::Open) {
        change();
    } else if (m_next) {
        dropNext();
        const core::Song next = *std::exchange(m_next, std::nullopt);
        begin(next);
        // The queue goes on first: looking may fail at once.
        Q_EMIT nextStarted();
        look();
    } else {
        m_resumeAt = 0ms;
        setState(State::Stopped);
        Q_EMIT ended();
    }
}

void Player::onBroken()
{
    endOutgoing();
    dropNext();
    if (m_state != State::Starting) {
        // It played: go on from there, with every remedy open again.
        qCInfo(lcPlayer) << m_song.id << "broke off at" << m_position.count() << "ms";
        m_resumeAt = m_position;
        const bool sameSpot = m_brokeAt && std::chrono::abs(*m_brokeAt - m_position) < kNear;
        m_attempt = sameSpot ? Attempt::NewAddress : Attempt::First;
        m_brokeAt = m_position;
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

void Player::onStationBroken()
{
    if (m_liveTries >= kMostStationTries) {
        fail(SoundError::Unknown);
        return;
    }
    qCInfo(lcPlayer) << m_song.id << "went silent";
    m_untilReady.start(kTryStationAfter * (1 << m_liveTries));
    ++m_liveTries;
    m_state = State::Starting;
    Q_EMIT stateChanged();
}

void Player::setNext(const std::optional<core::Song>& next)
{
    if (next == m_next) {
        return;
    }
    dropNext();
    m_next = next;
    openNext();
}

void Player::openNext()
{
    if (!isSounding() || !m_next || m_nextIs != Next::None || m_outgoing.isActive() ||
        (deck().length() > 0ms && deck().length() - m_position > kOpenBefore)) {
        return;
    }
    const std::optional<Sound> sound = m_sounds.known(m_next->id);
    if (!sound) {
        return;
    }
    // It is opened at once, so the deck gets the address only when that works.
    const qint64 wait = sound->readyAt.isValid() ? QDateTime::currentDateTime().msecsTo(sound->readyAt) : 0;
    if (wait > 0) {
        m_untilNextReady.start(std::chrono::milliseconds(wait));
        return;
    }
    Deck::Track track = trackOf(*sound);
    track.paused = true;
    m_nextIs = Next::Opening;
    other().load(track);
}

void Player::dropNext()
{
    m_untilNextReady.stop();
    m_untilChange.stop();
    if (std::exchange(m_nextIs, Next::None) != Next::None) {
        other().stop();
    }
}

bool Player::fadesNow() const
{
    return m_fades && m_next && length() >= kLeastToFade &&
           (m_next->length == 0s || m_next->length >= kLeastToFade);
}

void Player::aim(std::chrono::milliseconds position)
{
    if (m_nextIs != Next::Open || m_state != State::Playing || deck().length() == 0ms) {
        return;
    }
    const std::chrono::milliseconds left = deck().length() - position;
    m_untilChange.start(std::max<std::chrono::milliseconds>(left - (fadesNow() ? kFade : m_lead), 0ms));
}

void Player::change()
{
    if (!m_next || (m_nextIs != Next::Open && m_nextIs != Next::Opening)) {
        return;
    }
    m_untilChange.stop();
    const bool fades = fadesNow() && deck().isLoaded();
    const std::chrono::milliseconds left =
        fades ? std::clamp<std::chrono::milliseconds>(length() - m_position, 1ms, kFade) : 0ms;
    const bool isOpen = m_nextIs == Next::Open;
    if (deck().isLoaded()) {
        m_outgoingId = m_song.id;
        m_outgoing.start(left + kGrace);
        if (fades) {
            deck().chain().fade(1, 0, left);
        }
    }
    m_current = 1 - m_current;
    m_nextIs = Next::None;
    if (fades) {
        deck().chain().fade(0, 1, left);
    } else {
        deck().chain().setFull();
    }
    deck().setPaused(m_wantsPause);
    m_sinceChange.start();
    m_feed.setSource(&deck().visualizer());

    const core::Song next = *std::exchange(m_next, std::nullopt);
    begin(next);
    m_sound = m_sounds.known(next.id);
    if (isOpen) {
        setState(m_wantsPause ? State::Paused : State::Playing);
    } else {
        setState(State::Starting);
    }
    Q_EMIT nextStarted();
}

void Player::endOutgoing()
{
    if (!m_outgoing.isActive() && m_outgoingId.isEmpty()) {
        return;
    }
    m_outgoing.stop();
    learn(other(), std::exchange(m_outgoingId, {}));
    other().stop();
    deck().chain().setFull();
    openNext();
}

void Player::learn(const Deck& deck, const QString& songId)
{
    const std::optional<double> loudness = deck.chain().learned();
    if (loudness && !songId.isEmpty() && !core::isRadio(songId) && m_loudness.learned) {
        m_loudness.learned(songId, *loudness);
    }
}

void Player::setFades(bool fades)
{
    m_fades = fades;
}

void Player::setSameLoudness(bool same)
{
    for (Deck* deck : m_decks) {
        deck->chain().setLevelling(same);
    }
}

void Player::setDimmed(double share)
{
    for (Deck* deck : m_decks) {
        deck->chain().setDimmed(share);
    }
}

void Player::onOutputs(const QVariant& devices)
{
    m_outputs = outputsFrom(devices);
    applyOutput();
    Q_EMIT outputsChanged();
}

void Player::setOutput(const QString& id)
{
    m_output = id;
    applyOutput();
}

void Player::applyOutput()
{
    const bool isThere =
        std::ranges::any_of(m_outputs, [this](const Output& one) { return one.id == m_output; });
    const QString use = isThere ? m_output : u"auto"_s;
    if (use != m_outputInUse) {
        m_outputInUse = use;
        for (Deck* deck : m_decks) {
            deck->mpv().setProperty("audio-device", use);
        }
    }
}

void Player::pause()
{
    if (isLive()) {
        if (isGoing()) {
            m_untilReady.stop();
            m_sounds.stopFinding();
            deck().stop();
            m_liveTries = 0;
            setState(State::Stopped);
        }
        return;
    }
    m_wantsPause = true;
    m_untilChange.stop();
    endOutgoing();
    deck().setPaused(true);
    if (m_state == State::Playing || m_state == State::Waiting) {
        setState(State::Paused);
    } else if (m_state == State::Starting || m_state == State::Failed) {
        Q_EMIT stateChanged();
    }
}

void Player::resume()
{
    m_wantsPause = false;
    if (m_state == State::Paused) {
        deck().setPaused(false);
        setState(State::Playing);
    } else if (m_state == State::Starting) {
        deck().setPaused(false);
        Q_EMIT stateChanged();
    } else if (m_state == State::Failed || (m_state == State::Stopped && !m_song.id.isEmpty())) {
        m_attempt = Attempt::First;
        m_brokeAt.reset();
        m_liveTries = 0;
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
    endOutgoing();
    dropNext();
    m_next.reset();
    m_untilReady.stop();
    m_sounds.stopFinding();
    learn(deck(), m_song.id);
    deck().stop();
    begin({});
    setState(State::Stopped);
}

void Player::seek(std::chrono::milliseconds position)
{
    const bool waits = m_state == State::Stopped && !m_song.id.isEmpty();
    if (isLive() || (!waits && !isSounding())) {
        return;
    }
    m_position = std::max(0ms, length() > 0ms ? std::min(position, length()) : position);
    if (waits) {
        m_resumeAt = m_position;
        Q_EMIT positionChanged();
        return;
    }
    m_untilChange.stop();
    m_moving.start();
    deck().seek(m_position);
    Q_EMIT positionChanged();
    openNext();
}

void Player::setVolume(int volume)
{
    const int wanted = std::clamp(volume, 0, 100);
    if (wanted != m_volume) {
        m_volume = wanted;
        for (Deck* deck : m_decks) {
            deck->chain().setVolume(wanted);
        }
        Q_EMIT volumeChanged();
    }
}

void Player::setMuted(bool muted)
{
    if (muted != m_muted) {
        m_muted = muted;
        for (Deck* deck : m_decks) {
            deck->chain().setMuted(muted);
        }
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
