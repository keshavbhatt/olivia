#pragma once

#include <QHash>
#include <QList>
#include <QObject>

#include <atomic>
#include <cstdint>
#include <vector>

struct mpv_render_context;

namespace olivia::services {

class MpvHandle;

/// Sound levels for the visualizer, from the player itself: an FFmpeg graph splits the sound,
/// one branch plays, the other is drawn by FFmpeg as a small picture that mpv times to the sound.
/// The picture holds both kinds of data: on top a constant-Q spectrum (showcqt: a musical
/// frequency scale, tilted towards the treble, each column coloured by how much of it is in the
/// left and the right channel), under it the wave (showwaves). It is read through mpv's software
/// render call and turned into numbers, and the app draws its own picture from them.
///
/// The graph never changes while a song plays: mpv rebuilds the whole sound path when
/// lavfi-complex changes, and the sound stops when it is cleared. The player sets it before a song
/// is loaded, and the mode here only says which part is read and whether numbers are sent.
class Visualizer : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Visualizer)

public:
    enum class Mode
    {
        Off,
        Spectrum,
        Wave,
    };
    Q_ENUM(Mode)

    /// The spectrum's columns, low to high, 40 Hz to 15 kHz on a musical scale: one value each.
    static constexpr int kColumns = 512;
    /// The rows its bars are drawn in, and under them the rows that hold each column's colour.
    static constexpr int kBarRows = 64;
    static constexpr int kColourRows = 2;
    /// The wave's columns and rows, under the spectrum.
    static constexpr int kWaveColumns = 64;
    static constexpr int kWaveRows = 64;
    /// Pictures a second. What shows them moves smoothly from one to the next.
    static constexpr int kRate = 30;

    explicit Visualizer(MpvHandle* mpv, QObject* parent = nullptr);
    /// Frees the render context; must happen before the player's handle goes.
    ~Visualizer() override;

    /// False when the libmpv in use has no render API.
    [[nodiscard]] bool isAvailable() const;
    /// Makes the render context, which mpv needs before a file with the graph is loaded. False
    /// when there is none to make, or FFmpeg refused the graph: then the player loads without it.
    bool prepare();
    /// FFmpeg refused the graph; the next load goes without it.
    [[nodiscard]] bool isRefused() const { return m_refused; }
    [[nodiscard]] Mode mode() const { return m_mode; }
    /// Which numbers `asker` wants from now on; Off when it wants none. Never touches the sound.
    void want(const QObject* asker, Mode mode);

    /// The latest frame. Spectrum: the height of each column of the spectrum, low to high frequency,
    /// 0 to 1 (a loud one can pass 1). Wave: the height of the wave in each column, 0 to 1 with
    /// silence at 0.5.
    [[nodiscard]] const QList<float>& levels() const { return m_levels; }
    /// Spectrum only: each column's colour as FFmpeg mixes it, the left channel's share in red and
    /// the right's in blue, both in green, as bright as the column is loud; 0xffRRGGBB, as
    /// Qt's QRgb.
    [[nodiscard]] const QList<uint>& colours() const { return m_colours; }
    /// The one graph mpv is given, for every mode.
    [[nodiscard]] static QString graph();

Q_SIGNALS:
    /// A new frame, kRate times a second while a song plays; `colours` is empty for the wave.
    void levelsChanged(const QList<float>& levels, const QList<uint>& colours);

private:
    static void renderWakeup(void* data);
    bool ensureContext();
    void freeContext();
    [[nodiscard]] const uint32_t* surface() const;
    void renderFrame();
    void readSpectrum();
    void readWave();

    MpvHandle* m_mpv = nullptr;
    mpv_render_context* m_context = nullptr;
    std::atomic_bool m_wakePending{false};
    Mode m_mode = Mode::Off;
    QHash<const QObject*, Mode> m_wanted;
    bool m_refused = false;
    std::vector<uint32_t> m_pixels;
    QList<float> m_levels;
    QList<uint> m_colours;
};

} // namespace olivia::services
