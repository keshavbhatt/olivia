#pragma once

#include <QDateTime>
#include <QObject>
#include <QTimer>

#include <chrono>
#include <functional>

namespace olivia::services {

class Playback;

/// Stops the music after a time, going quieter over the last minute, or at the end of the song.
/// It reads the clock at every step, so that a computer that slept past the time stops as it
/// wakes.
class SleepTimer : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SleepTimer)

public:
    using Clock = std::function<QDateTime()>;

    explicit SleepTimer(Playback& playback, QObject* parent = nullptr, Clock clock = {});
    ~SleepTimer() override;

    enum class Mode
    {
        Off,
        Time,
        EndOfSong,
    };
    [[nodiscard]] Mode mode() const { return m_mode; }
    void start(std::chrono::minutes time);
    void addTime(std::chrono::minutes more);
    void stopAfterSong();
    /// A station has no end to wait for.
    [[nodiscard]] bool songEnds() const;
    void turnOff();
    /// When it stops; only with a time.
    [[nodiscard]] QDateTime endsAt() const { return m_endsAt; }
    /// Until it stops: the time chosen, or what is left of the song.
    [[nodiscard]] std::chrono::seconds left() const;

    static constexpr std::chrono::seconds kFade{60};
    static constexpr std::chrono::hours kLongest{24};
    /// Looks at the clock now; the timer does it by itself every half second.
    void look();

Q_SIGNALS:
    /// Turned on or off, or a second passed.
    void changed();

private:
    void setMode(Mode mode);

    Playback& m_playback;
    Clock m_clock;
    QTimer m_steps;
    Mode m_mode = Mode::Off;
    QDateTime m_endsAt;
};

} // namespace olivia::services
