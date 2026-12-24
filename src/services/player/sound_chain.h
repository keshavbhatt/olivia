#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <chrono>
#include <optional>

namespace olivia::services {

class Equalizer;
class MpvHandle;

/// Works out how much louder or quieter a song is made so that all sound alike. A song whose
/// loudness is known gets one gain for all of it, so what is quiet in it stays quiet. For any
/// other the gain follows what was measured so far: down soon, up only slowly and late, as many
/// songs begin quietly.
class Leveller
{
public:
    /// In LUFS, the loudness of a whole song as people hear it (EBU R128).
    static constexpr double kTarget = -14.0;
    static constexpr double kLeastGainDb = -12.0;
    static constexpr double kMostGainDb = 6.0;
    /// Measured for so many seconds, a reading is trusted at all, may make a song louder, and is
    /// worth remembering.
    static constexpr double kSettles = 3.0;
    static constexpr double kLouderAfter = 30.0;
    static constexpr double kKnownAfter = 45.0;

    /// Without a known loudness it begins at `guess`, a gain in dB.
    void start(std::optional<double> known, double guess);
    /// What was measured so far, `seconds` of sound after the last reading.
    void measure(double lufs, double seconds);
    [[nodiscard]] double gainDb() const { return m_gain; }
    /// The song's loudness, once enough of it was heard.
    [[nodiscard]] std::optional<double> learned() const;
    [[nodiscard]] static double gainFor(double lufs);

private:
    double m_gain = 0;
    double m_seconds = 0;
    double m_measured = 0;
    bool m_isKnown = false;
};

/// What happens to the sound of one player on its way to the speakers: the same loudness for
/// every song, the equalizer, the volume and the fades. The filters are FFmpeg's. They are set
/// before a song is loaded and stay while it plays, as the player skips when they are replaced:
/// everything after that is a command to the ones that run.
class SoundChain : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SoundChain)

public:
    SoundChain(MpvHandle& mpv, const Equalizer& equalizer, QObject* parent = nullptr);
    ~SoundChain() override;

    /// Once the player is there.
    void watch();
    /// Before a song is loaded. `loudness` is known from the last time it was heard.
    void prepare(std::optional<double> loudness, double guess);
    [[nodiscard]] double gainDb() const { return m_leveller.gainDb(); }
    void setLevelling(bool on);
    [[nodiscard]] std::optional<double> learned() const { return m_leveller.learned(); }

    /// 0 to 100, by the ear.
    void setVolume(int volume);
    void setMuted(bool muted);
    /// 0 to 1, times the volume: for falling asleep.
    void setDimmed(double share);
    /// Lets the song come in or go out. Two songs that change places are equally loud together
    /// all the way.
    void fade(double from, double to, std::chrono::milliseconds time);
    void setFull();

private:
    [[nodiscard]] QString filters() const;
    void sendAll();
    void sendGain();
    void applyVolume();
    void onReading(const QVariant& reading);
    void onFade();

    MpvHandle& m_mpv;
    const Equalizer& m_equalizer;
    Leveller m_leveller;
    bool m_levelling = true;
    QElapsedTimer m_lastReading;
    int m_volume = 100;
    double m_dimmed = 1;
    double m_fade = 1;
    double m_fadeFrom = 1;
    double m_fadeTo = 1;
    std::chrono::milliseconds m_fadeTime{0};
    QElapsedTimer m_fadeClock;
    QTimer m_fading;
};

} // namespace olivia::services
