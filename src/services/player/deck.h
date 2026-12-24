#pragma once

#include "services/player/mpv_handle.h"
#include "services/player/sound_chain.h"
#include "services/player/sound_source.h"
#include "services/player/visualizer.h"

#include <QObject>

#include <chrono>
#include <optional>

namespace olivia::services {

/// One of the two players a Player has: it loads one song at a time, sounding or silent, with its
/// own volume and measurements.
class Deck : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Deck)

public:
    struct Track
    {
        Sound sound{};
        std::chrono::milliseconds from{0};
        bool paused = false;
        /// Whether its sound is measured for the visualizer.
        bool measured = false;
        /// Known from the last time it was heard; else it begins with the gain of the song before
        /// it, as songs that follow each other are often alike.
        std::optional<double> loudness{};
        double guessedGainDb = 0;
        /// Where the song is written once all of it is here; empty for nowhere.
        QString copyTo{};
    };

    Deck(const Equalizer& equalizer, const QByteArray& audioOutput, QObject* parent = nullptr);
    ~Deck() override;

    [[nodiscard]] bool isUsable() const { return m_mpv.isValid(); }
    [[nodiscard]] MpvHandle& mpv() { return m_mpv; }
    [[nodiscard]] SoundChain& chain() { return m_chain; }
    [[nodiscard]] const SoundChain& chain() const { return m_chain; }
    [[nodiscard]] Visualizer& visualizer() { return m_visualizer; }

    void load(const Track& track);
    void stop();
    void setPaused(bool paused);
    void seek(std::chrono::milliseconds position);
    /// The song is open and sounds, or waits only for the end of the pause.
    [[nodiscard]] bool isLoaded() const { return m_loaded; }
    /// 0 until the sound says it.
    [[nodiscard]] std::chrono::milliseconds length() const { return m_length; }

Q_SIGNALS:
    void loaded();
    void positionChanged(double seconds);
    void lengthChanged();
    /// More of the song has to arrive first, or has arrived.
    void waitingChanged(bool waiting);
    void ended(bool broken);
    void copied(const QString& path, bool whole);

private:
    void onProperty(const QString& name, const QVariant& value);
    /// Writes the song to its place when no part of it is missing.
    void copyWhole(const QVariantMap& cache);
    void onEnded(const MpvHandle::EndFile& end);

    MpvHandle m_mpv;
    SoundChain m_chain;
    /// Goes before the player library it draws with.
    Visualizer m_visualizer;
    bool m_measured = false;
    /// The player library's number for the song it was given, once it has answered.
    quint64 m_loading = 0;
    qint64 m_entry = 0;
    bool m_loaded = false;
    std::chrono::milliseconds m_length{0};
    QString m_copyTo;
    /// The copy that is being written.
    quint64 m_copying = 0;
    QString m_copy;
};

} // namespace olivia::services
