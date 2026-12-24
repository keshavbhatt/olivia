#include "services/playback/sleep_timer.h"

#include "services/playback/playback.h"
#include "services/player/player.h"

#include <algorithm>

using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kStep = 500ms;

} // namespace

SleepTimer::SleepTimer(Playback& playback, QObject* parent, Clock clock)
    : QObject(parent)
    , m_playback(playback)
    , m_clock(clock ? std::move(clock) : Clock([] { return QDateTime::currentDateTime(); }))
{
    m_steps.setInterval(kStep);
    connect(&m_steps, &QTimer::timeout, this, &SleepTimer::look);
    connect(&playback, &Playback::stoppedAfterSong, this, [this] {
        if (m_mode == Mode::EndOfSong) {
            setMode(Mode::Off);
        }
    });
}

SleepTimer::~SleepTimer() = default;

void SleepTimer::start(std::chrono::minutes time)
{
    m_playback.setStopsAfterSong(false);
    m_endsAt = m_clock().addDuration(std::clamp<std::chrono::minutes>(time, 1min, kLongest));
    setMode(Mode::Time);
}

void SleepTimer::addTime(std::chrono::minutes more)
{
    if (m_mode == Mode::Time) {
        m_endsAt = std::min(m_endsAt.addDuration(more), m_clock().addDuration(kLongest));
        look();
        Q_EMIT changed();
    }
}

void SleepTimer::stopAfterSong()
{
    m_playback.player().setDimmed(1);
    m_playback.setStopsAfterSong(true);
    setMode(Mode::EndOfSong);
}

void SleepTimer::turnOff()
{
    m_playback.setStopsAfterSong(false);
    m_playback.player().setDimmed(1);
    setMode(Mode::Off);
}

bool SleepTimer::songEnds() const
{
    return !m_playback.player().isLive();
}

std::chrono::seconds SleepTimer::left() const
{
    const Player& player = m_playback.player();
    const std::chrono::milliseconds time = m_mode == Mode::Time
                                               ? std::chrono::milliseconds(m_clock().msecsTo(m_endsAt))
                                           : m_mode == Mode::EndOfSong ? player.length() - player.position()
                                                                       : 0ms;
    return std::chrono::ceil<std::chrono::seconds>(std::max(time, 0ms));
}

void SleepTimer::look()
{
    if (m_mode == Mode::Time) {
        const auto left = std::chrono::milliseconds(m_clock().msecsTo(m_endsAt));
        if (left <= 0ms) {
            m_playback.player().pause();
            turnOff();
            return;
        }
        m_playback.player().setDimmed(static_cast<double>(left.count()) /
                                      static_cast<double>(std::chrono::milliseconds(kFade).count()));
    }
    Q_EMIT changed();
}

void SleepTimer::setMode(Mode mode)
{
    m_mode = mode;
    if (mode == Mode::Off) {
        m_steps.stop();
    } else {
        m_steps.start();
    }
    Q_EMIT changed();
}

} // namespace olivia::services
