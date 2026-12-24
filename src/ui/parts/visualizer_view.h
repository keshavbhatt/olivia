#pragma once

#include "core/settings/settings.h"
#include "ui/parts/visualizer_motion.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QWidget>

#include <memory>

namespace olivia::services {
class VisualizerFeed;
}

namespace tk::ui {
class SegmentBox;
}

namespace olivia::ui {

class VisualizerLook;

/// The sound that plays, in the look the listener chose. It asks for the sound's levels only while
/// it is in sight, paints at the screen's rate while something moves, and rests otherwise.
class VisualizerView : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(VisualizerView)

public:
    /// `bars` across the width, for the look that has them.
    VisualizerView(services::VisualizerFeed& levels, const core::Settings& settings, int bars,
                   QWidget* parent = nullptr);
    ~VisualizerView() override;

    /// This look whatever the settings say.
    void setFixed(core::Settings::Visualizer look);
    /// Shows these levels, as if the player had sent them.
    void showLevels(const QList<float>& levels, const QList<QRgb>& colours = {});
    /// Something moves now.
    [[nodiscard]] bool isMoving() const { return m_tick.isActive(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    [[nodiscard]] core::Settings::Visualizer chosen() const;
    [[nodiscard]] bool isInSight() const;
    void takeLook();
    void ask();
    void tick();
    void watchWindow();

    services::VisualizerFeed& m_source;
    const core::Settings& m_settings;
    int m_bars;
    std::optional<core::Settings::Visualizer> m_fixed;
    std::unique_ptr<VisualizerLook> m_look;
    VisualizerMotion m_motion;
    QPointer<QWidget> m_window;
    QTimer m_tick;
    QElapsedTimer m_clock;
    qint64 m_lastPaint = -1;
};

/// Chooses the look; `off` offers none as well.
[[nodiscard]] tk::ui::SegmentBox* visualizerChoice(core::Settings& settings, bool off);

} // namespace olivia::ui
