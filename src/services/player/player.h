#pragma once

#include "core/music/song.h"
#include "services/player/mpv_handle.h"
#include "services/player/sound_source.h"
#include "services/player/visualizer.h"

#include <QObject>
#include <QTimer>

#include <chrono>
#include <optional>

namespace olivia::services {

/// Plays songs, one after another without a gap when the next one is known in time.
class Player : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Player)

public:
    enum class State
    {
        Stopped,
        /// Looking for the song's sound, or waiting for its first part.
        Starting,
        Playing,
        Paused,
        /// It played, and waits for more of the song to arrive.
        Waiting,
        /// The song cannot be played; error() says why.
        Failed,
    };
    Q_ENUM(State)

    /// `audioOutput` is for tests: "null" plays without a sound.
    explicit Player(SoundSource& sounds, const QByteArray& audioOutput = {}, QObject* parent = nullptr);
    ~Player() override;

    /// False when the player library is missing; nothing plays then.
    [[nodiscard]] bool isUsable() const { return m_mpv.isValid(); }

    void play(const core::Song& song);
    /// Has the song ready where it was left, without a sound until resume().
    void await(const core::Song& song, std::chrono::milliseconds position);
    /// What follows by itself when the song ends; nothing stops the music there.
    void setNext(const std::optional<core::Song>& next);
    void pause();
    /// Goes on after a pause, tries a song that failed again, or plays one that ended once more.
    void resume();
    void toggle();
    void stop();
    void seek(std::chrono::milliseconds position);
    /// 0 to 100, by the ear.
    void setVolume(int volume);
    void setMuted(bool muted);
    /// Whether the sound is measured for the visualizer, from the next song on.
    void setMeasures(bool measures) { m_measures = measures; }
    [[nodiscard]] Visualizer& visualizer() { return m_visualizer; }

    [[nodiscard]] State state() const { return m_state; }
    /// It plays, or will as soon as it can: what a press on Pause would end.
    [[nodiscard]] bool isGoing() const;
    [[nodiscard]] SoundError error() const { return m_error; }
    [[nodiscard]] const core::Song& song() const { return m_song; }
    [[nodiscard]] std::chrono::milliseconds position() const { return m_position; }
    /// As the sound says it; as the catalogue said until then.
    [[nodiscard]] std::chrono::milliseconds length() const;
    [[nodiscard]] int volume() const { return m_volume; }
    [[nodiscard]] bool isMuted() const { return m_muted; }

Q_SIGNALS:
    void stateChanged();
    /// Another song is the current one, also when it followed by itself.
    void songChanged();
    void positionChanged();
    void lengthChanged();
    void volumeChanged();
    /// The song set with setNext() plays now: set the one after it.
    void nextStarted();
    /// The song ended and nothing follows.
    void ended();

private:
    /// How often the current song was tried, to try each remedy once.
    enum class Attempt
    {
        First,
        WhenReady,
        NewAddress,
    };

    void look();
    void onFound(const Sound& sound);
    void load();
    void onProperty(const QString& name, const QVariant& value);
    void onPosition(double seconds);
    void onCommandFinished(quint64 id, const QVariant& result);
    void onFileLoaded();
    void onFileEnded(const MpvHandle::EndFile& end);
    void onBroken();
    [[nodiscard]] bool endedEarly() const;
    void queueNext();
    void dropQueued();
    void begin(const core::Song& song);
    void setState(State state);
    void fail(SoundError error);
    [[nodiscard]] QVariantList loadCommand(const Sound& sound, bool after) const;

    SoundSource& m_sounds;
    MpvHandle m_mpv;
    /// Goes before the player library it draws with.
    Visualizer m_visualizer;
    bool m_measures = true;
    bool m_measuring = false;
    State m_state = State::Stopped;
    SoundError m_error = SoundError::Unknown;
    core::Song m_song;
    std::optional<core::Song> m_next;
    std::optional<Sound> m_sound;
    Attempt m_attempt = Attempt::First;
    QTimer m_untilReady;
    QTimer m_untilNextReady;
    /// The player library's numbers for the entries it was given: this song's and the next one's.
    quint64 m_loading = 0;
    quint64 m_queueing = 0;
    qint64 m_entry = 0;
    qint64 m_queuedEntry = 0;
    bool m_wantsPause = false;
    std::chrono::milliseconds m_position{0};
    std::chrono::milliseconds m_length{0};
    std::chrono::milliseconds m_resumeAt{0};
    int m_volume = 100;
    bool m_muted = false;
};

} // namespace olivia::services
