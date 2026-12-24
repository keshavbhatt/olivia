#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

#include <array>

namespace olivia::services {

/// The ten-band equalizer as the listener sets it. It knows no player: SoundChain applies it to one.
class Equalizer : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Equalizer)

public:
    static constexpr int kBandCount = 10;
    static constexpr double kMostGainDb = 12.0;
    static constexpr std::array<int, kBandCount> kFrequencies{32,   64,   125,  250,  500,
                                                              1000, 2000, 4000, 8000, 16000};
    using Gains = std::array<double, kBandCount>;

    explicit Equalizer(QObject* parent = nullptr);
    ~Equalizer() override;

    [[nodiscard]] bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    [[nodiscard]] double gain(int band) const;
    /// What is heard: 0 while it is off.
    [[nodiscard]] double heardGain(int band) const { return m_enabled ? gain(band) : 0.0; }
    /// Moves one band; it is no preset any more then.
    void setGain(int band, double db);

    /// The chosen preset, or -1 when the bands were set by hand.
    [[nodiscard]] int preset() const;
    void applyPreset(int preset);
    [[nodiscard]] static QStringList presetNames();

    /// "on" or "off" and the ten gains, for the settings.
    [[nodiscard]] QString toText() const;
    /// Changes nothing when the text is none of its own.
    void fromText(const QString& text);

Q_SIGNALS:
    void changed();

private:
    bool m_enabled = false;
    Gains m_gains{};
};

} // namespace olivia::services
