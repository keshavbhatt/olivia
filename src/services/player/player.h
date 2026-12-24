#pragma once

#include "core/music/song.h"
#include "services/player/cut.h"
#include "services/player/deck.h"
#include "services/player/equalizer.h"
#include "services/player/outputs.h"
#include "services/player/sound_source.h"
#include "services/player/visualizer_feed.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>

#include <array>
#include <chrono>
#include <functional>
#include <optional>

namespace olivia::services {

/// Plays songs, one after another without a pause. Two decks take turns: the next song is opened
/// in silence on the free one and starts at the moment the current one ends, or some seconds
/// before that, when songs fade into each other.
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
    [[nodiscard]] bool isUsable() const { return deck().isUsable(); }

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
    [[nodiscard]] VisualizerFeed& visualizer() { return m_feed; }
    [[nodiscard]] Equalizer& equalizer() { return m_equalizer; }

    /// Whether every song is made as loud as the others.
    void setSameLoudness(bool same);
    /// Whether the next song comes in while the current one goes out.
    void setFades(bool fades);
    static constexpr std::chrono::seconds kFade{6};
    /// Shorter songs than this do not fade.
    static constexpr std::chrono::seconds kLeastToFade{30};
    /// How loud songs are, from the last time they were heard to the next.
    struct Loudness
    {
        std::function<std::optional<double>(const QString& song)> known{};
        std::function<void(const QString& song, double lufs)> learned{};
    };
    void setLoudness(Loudness loudness) { m_loudness = std::move(loudness); }
    /// 0 to 1, times the volume, which stays what the listener set.
    void setDimmed(double share);

    /// Keeps the songs that arrived whole.
    struct Copies
    {
        /// Where to write a song; empty for nowhere.
        std::function<QString(const QString& songId)> placeFor{};
        std::function<void(const QString& place, bool whole)> done{};
    };
    void setCopies(Copies copies) { m_copies = std::move(copies); }
    /// An "http://" address all that is fetched goes through; empty for the straight way.
    void setProxy(const QString& address);

    [[nodiscard]] QList<Output> outputs() const { return m_outputs; }
    /// Empty for what the desktop says, which also stands in while the chosen one is away.
    void setOutput(const QString& id);

    [[nodiscard]] State state() const { return m_state; }
    /// It plays, or will as soon as it can: what a press on Pause would end.
    [[nodiscard]] bool isGoing() const;
    /// The listener paused, also while there is nothing to be heard.
    [[nodiscard]] bool wantsPause() const { return m_wantsPause; }
    [[nodiscard]] SoundError error() const { return m_error; }
    /// A station: it has no length and no place to go back to, so a pause stops it.
    [[nodiscard]] bool isLive() const { return core::isRadio(m_song.id); }
    /// The station went silent and is tried again.
    [[nodiscard]] bool isTryingAgain() const { return m_state == State::Starting && m_liveTries > 0; }
    [[nodiscard]] const core::Song& song() const { return m_song; }
    [[nodiscard]] std::chrono::milliseconds position() const { return m_position; }
    /// As the sound says it; as the catalogue said until then.
    [[nodiscard]] std::chrono::milliseconds length() const;
    /// Parts of the current song that are not music; another song starts without any.
    void setCuts(const Cuts& cuts);
    [[nodiscard]] const Cuts& cuts() const { return m_cuts; }
    [[nodiscard]] int volume() const { return m_volume; }
    [[nodiscard]] bool isMuted() const { return m_muted; }

Q_SIGNALS:
    void stateChanged();
    /// Another song is the current one, also when it followed by itself.
    void songChanged();
    void positionChanged();
    void lengthChanged();
    void cutsChanged();
    void volumeChanged();
    void outputsChanged();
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

    [[nodiscard]] Deck& deck() { return *m_decks.at(m_current); }
    [[nodiscard]] const Deck& deck() const { return *m_decks.at(m_current); }
    [[nodiscard]] Deck& other() { return *m_decks.at(1 - m_current); }
    void connectDeck(Deck* deck);
    [[nodiscard]] Deck::Track trackOf(const Sound& sound);
    void learn(const Deck& deck, const QString& songId);
    void look();
    void onFound(const Sound& sound);
    void load();
    void onLoaded(const Deck* deck);
    void onWaiting(bool waiting);
    void onPosition(double seconds);
    void onEnded(const Deck* deck, bool broken);
    void onBroken();
    void onStationBroken();
    void onOutputs(const QVariant& devices);
    void applyOutput();
    [[nodiscard]] bool isSounding() const;
    [[nodiscard]] bool endedEarly() const;
    /// Opens the next song in silence, once the current one is near its end.
    void openNext();
    void dropNext();
    /// Times the change to the next song by where the current one is.
    void aim(std::chrono::milliseconds position);
    [[nodiscard]] bool fadesNow() const;
    void change();
    /// The song that goes out is silent from here on.
    void endOutgoing();
    void begin(const core::Song& song);
    void setState(State state);
    void fail(SoundError error);

    SoundSource& m_sounds;
    Equalizer m_equalizer;
    std::array<Deck*, 2> m_decks;
    size_t m_current = 0;
    VisualizerFeed m_feed;
    Loudness m_loudness;
    Copies m_copies;
    bool m_measures = true;
    bool m_fades = false;
    State m_state = State::Stopped;
    SoundError m_error = SoundError::Unknown;
    core::Song m_song;
    Cuts m_cuts;
    std::optional<core::Song> m_next;
    std::optional<Sound> m_sound;
    Attempt m_attempt = Attempt::First;
    /// Where the sound broke off last.
    std::optional<std::chrono::milliseconds> m_brokeAt;
    int m_liveTries = 0;
    QTimer m_untilReady;
    QTimer m_untilNextReady;
    /// The next song was given to the other deck, and what became of it.
    enum class Next
    {
        None,
        Opening,
        Open,
        Broken,
    };
    Next m_nextIs = Next::None;
    QTimer m_untilChange;
    /// The song before still sounds on the other deck; its own end or this timer ends it.
    QTimer m_outgoing;
    QString m_outgoingId;
    /// How long a deck takes from the end of its pause to its first sound, as measured at the last
    /// change; it starts at what is common.
    std::chrono::milliseconds m_lead{20};
    QElapsedTimer m_sinceChange;
    bool m_wantsPause = false;
    std::chrono::milliseconds m_position{0};
    std::chrono::milliseconds m_resumeAt{0};
    /// Since a move in the song, until its sound is there.
    QElapsedTimer m_moving;
    int m_volume = 100;
    bool m_muted = false;
    QList<Output> m_outputs;
    QString m_output;
    QString m_outputInUse;
};

} // namespace olivia::services
