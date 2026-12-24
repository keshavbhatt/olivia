#pragma once

#include "ui/parts/visualizer_motion.h"

#include <QColor>
#include <QHash>
#include <QImage>
#include <QList>
#include <QRect>

#include <algorithm>

class QPainter;

namespace olivia::ui {

/// One look of the visualizer: draws a frame into a box, `dt` seconds after the last time it
/// drew. A look keeps what moves on its own between frames (a falling peak, a trail).
class VisualizerLook
{
public:
    VisualizerLook() = default;
    virtual ~VisualizerLook() = default;
    VisualizerLook(const VisualizerLook&) = delete;
    VisualizerLook& operator=(const VisualizerLook&) = delete;
    VisualizerLook(VisualizerLook&&) = delete;
    VisualizerLook& operator=(VisualizerLook&&) = delete;

    virtual void paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double dt) = 0;
    /// Nothing moves any more without a new frame.
    [[nodiscard]] virtual bool isSettled() const { return true; }
    /// Forgets what moved, as for another look.
    virtual void reset() {}
    void setBars(int bars) { m_bars = std::max(1, bars); }
    [[nodiscard]] int bars() const { return m_bars; }

protected:
    /// The level of bar `bar` of `bars`: the loudest of its columns when there are more columns
    /// than bars, else the columns' levels spread over the bars.
    [[nodiscard]] static float levelOf(const QList<float>& levels, int bar, int bars);

private:
    int m_bars = 1;
};

/// How bars move. Each column is measured against
/// the loudest of the last seconds, with headroom, so none runs out of its box; it rises quickly
/// and falls back more slowly. In a tall box, where the same share is many more pixels, both
/// are a little gentler, so the full-screen picture does not jump more than the small one.
class BarHeights
{
public:
    /// The most of its height a column reaches.
    static constexpr float kHeadroom = 0.9F;
    /// The least the loudest is taken to be, so near silence is not blown up to fill the box.
    static constexpr float kLeastLoudest = 0.3F;

    void reset();
    /// Hears `levels` (0 to 1), `dt` seconds after the last time, for the loudest.
    void listen(const QList<float>& levels, double dt, float leastLoudest = kLeastLoudest);
    /// A level as a share of the height, after listen(): at most kHeadroom.
    [[nodiscard]] float measured(float level) const;
    /// Moves the shown heights towards `targets` over `dt` seconds, in a box `high` px tall.
    void move(const QList<float>& targets, double dt, int high);
    [[nodiscard]] float at(qsizetype column) const { return m_shown.at(column); }
    [[nodiscard]] qsizetype size() const { return m_shown.size(); }
    [[nodiscard]] bool isSettled() const { return m_settled; }
    /// How quickly a column rises and falls (time constants, seconds) in a box this tall.
    [[nodiscard]] static double riseTime(int high);
    [[nodiscard]] static double fallTime(int high);

private:
    QList<float> m_shown;
    float m_loudest = 0;
    bool m_settled = true;
};

/// Bars in the app's colour rising from the bottom, from a faint foot to the full colour at a
/// rounded top, falling back more slowly than they rise (BarHeights), each with a small peak
/// that waits and then drops, all inside the box.
class BarsLook : public VisualizerLook
{
public:
    void paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double dt) override;
    [[nodiscard]] bool isSettled() const override { return m_settled; }
    void reset() override;

private:
    const QImage& capFor(int width, const QColor& colour);

    BarHeights m_heights;
    QList<float> m_peaks;
    QList<float> m_holds;
    bool m_settled = true;
    QImage m_strip;
    QColor m_stripColour;
    QHash<int, QImage> m_caps;
    QColor m_capColour;
};

/// The wave across the middle, a smooth line in the app's colour with a soft glow.
class WaveLook : public VisualizerLook
{
public:
    void paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double dt) override;
};

/// One thin column a pixel across the width, low notes on the left, each as
/// bright as its note is loud and fading from the middle to its tip, mirrored about a band
/// of full colour in the middle. In the dark theme the colours are FFmpeg's own: white where
/// both channels are alike, gold where the left is louder, blue where the right is; in the
/// light theme the text colour, a deep amber and a deep blue.
class MirrorLook : public VisualizerLook
{
public:
    /// How the height is split: each half's columns, and the band between.
    static constexpr double kHalfShare = 184.0 / 400.0;
    static constexpr double kBandShare = 32.0 / 400.0;

    void paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double dt) override;

private:
    QImage m_picture;
    QList<float> m_heights;
    QList<float> m_inks;
};

} // namespace olivia::ui
