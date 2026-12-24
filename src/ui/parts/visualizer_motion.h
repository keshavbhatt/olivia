#pragma once

#include <QList>
#include <QRgb>

namespace olivia::ui {

/// One picture's numbers, as the player sends them.
struct VisualizerFrame
{
    QList<float> levels;
    /// May be empty: then each look picks its own colour.
    QList<QRgb> colours;
};

/// Moves the shown numbers from the last frame to the newest over the time one frame takes,
/// so the visualizer moves at the screen's rate whatever the player's rate, without jumps:
/// a new frame starts from where the numbers are shown at that moment. Times in nanoseconds,
/// from any steady clock.
class VisualizerMotion
{
public:
    /// The usual time between frames to start with, until frames have come.
    static constexpr qint64 kFirstInterval = 16'666'667;

    void push(const QList<float>& levels, const QList<QRgb>& colours, qint64 now);
    /// The numbers to show at `now`.
    [[nodiscard]] const VisualizerFrame& at(qint64 now);
    void clear();
    [[nodiscard]] bool isEmpty() const { return m_to.levels.isEmpty(); }
    /// When the newest frame came, or -1.
    [[nodiscard]] qint64 lastFrameAt() const { return m_toAt; }
    /// The time between frames, as it has been lately.
    [[nodiscard]] qint64 interval() const { return m_interval; }
    /// Still on its way to the newest frame at `now`.
    [[nodiscard]] bool isMoving(qint64 now) const { return m_toAt >= 0 && now - m_toAt < m_interval; }

private:
    VisualizerFrame m_from;
    VisualizerFrame m_to;
    VisualizerFrame m_now;
    qint64 m_toAt = -1;
    qint64 m_interval = kFirstInterval;
};

} // namespace olivia::ui
