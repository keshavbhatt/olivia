#include "ui/parts/visualizer_view.h"

#include "services/player/visualizer_feed.h"
#include "tk/ui/choices.h"
#include "ui/parts/visualizer_looks.h"

#include <QEvent>
#include <QPainter>
#include <QScreen>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using Look = core::Settings::Visualizer;

namespace {

/// The paint rate follows the screen's, within these.
constexpr int kLeastRate = 60;
constexpr int kMostRate = 120;
/// The longest step a look takes at once, in seconds, after a pause in painting.
constexpr double kLongestStep = 0.1;

std::unique_ptr<VisualizerLook> lookFor(Look look)
{
    switch (look) {
    case Look::Mirror:
        return std::make_unique<MirrorLook>();
    case Look::Bars:
        return std::make_unique<BarsLook>();
    case Look::Wave:
        return std::make_unique<WaveLook>();
    case Look::Off:
        break;
    }
    return nullptr;
}

} // namespace

VisualizerView::VisualizerView(services::VisualizerFeed& levels, const core::Settings& settings, int bars,
                               QWidget* parent)
    : QWidget(parent)
    , m_source(levels)
    , m_settings(settings)
    , m_bars(bars)
{
    setObjectName(u"visualizer"_s);
    setAccessibleName(tr("Visualizer"));
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_clock.start();
    m_tick.setTimerType(Qt::PreciseTimer);
    connect(&m_tick, &QTimer::timeout, this, &VisualizerView::tick);
    connect(&levels, &services::VisualizerFeed::levelsChanged, this,
            [this](const QList<float>& now, const QList<uint>& colours) {
                if (isInSight()) {
                    showLevels(now, colours);
                }
            });
    connect(&settings, &core::Settings::visualizerChanged, this, &VisualizerView::takeLook);
    takeLook();
}

VisualizerView::~VisualizerView()
{
    m_source.want(this, services::Visualizer::Mode::Off);
}

void VisualizerView::setFixed(Look look)
{
    m_fixed = look;
    takeLook();
}

Look VisualizerView::chosen() const
{
    return m_fixed.value_or(m_settings.visualizer());
}

bool VisualizerView::isInSight() const
{
    return isVisible() && !window()->isMinimized();
}

void VisualizerView::takeLook()
{
    m_motion.clear();
    m_tick.stop();
    m_look = lookFor(chosen());
    if (m_look != nullptr) {
        m_look->setBars(m_bars);
    }
    ask();
    update();
}

void VisualizerView::ask()
{
    using Mode = services::Visualizer::Mode;
    const Mode mode = chosen() == Look::Wave ? Mode::Wave : Mode::Spectrum;
    m_source.want(this, m_look != nullptr && isInSight() ? mode : Mode::Off);
}

void VisualizerView::showLevels(const QList<float>& levels, const QList<QRgb>& colours)
{
    m_motion.push(levels, colours, m_clock.nsecsElapsed());
    if (m_look != nullptr && !m_tick.isActive() && isInSight()) {
        const QScreen* shown = screen();
        const qreal rate = shown != nullptr ? shown->refreshRate() : kLeastRate;
        m_tick.start(1000 / std::clamp(static_cast<int>(std::lround(rate)), kLeastRate, kMostRate));
    }
}

void VisualizerView::tick()
{
    if (isInSight()) {
        update();
    } else {
        m_tick.stop();
    }
}

void VisualizerView::paintEvent(QPaintEvent* /*event*/)
{
    const qint64 now = m_clock.nsecsElapsed();
    const double dt = m_lastPaint < 0
                          ? 1.0 / kLeastRate
                          : std::clamp(static_cast<double>(now - m_lastPaint) / 1e9, 0.0, kLongestStep);
    m_lastPaint = now;
    if (m_look == nullptr) {
        return;
    }
    QPainter painter(this);
    m_look->paint(painter, rect(), m_motion.at(now), dt);
    if (!m_motion.isMoving(now) && m_look->isSettled()) {
        m_tick.stop();
    }
}

void VisualizerView::watchWindow()
{
    QWidget* top = window();
    if (top == m_window) {
        return;
    }
    if (m_window != nullptr) {
        m_window->removeEventFilter(this);
    }
    m_window = top;
    top->installEventFilter(this);
}

void VisualizerView::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    watchWindow();
    ask();
}

void VisualizerView::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    takeLook();
}

bool VisualizerView::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_window && event->type() == QEvent::WindowStateChange) {
        ask();
    }
    return QWidget::eventFilter(watched, event);
}

tk::ui::SegmentBox* visualizerChoice(core::Settings& settings, bool off)
{
    QStringList names{VisualizerView::tr("Mirror"), VisualizerView::tr("Bars"), VisualizerView::tr("Wave")};
    if (off) {
        names.append(VisualizerView::tr("Off"));
    }
    auto* choice = new tk::ui::SegmentBox(names, static_cast<int>(settings.visualizer()));
    choice->setObjectName(u"visualizerChoice"_s);
    choice->setAccessibleName(VisualizerView::tr("Visualizer"));
    choice->setSmall(true);
    QObject::connect(choice, &tk::ui::SegmentBox::currentChanged, &settings, [&settings](int index) {
        settings.setVisualizer(static_cast<core::Settings::Visualizer>(index));
    });
    QObject::connect(&settings, &core::Settings::visualizerChanged, choice, [choice, &settings, off] {
        const auto look = settings.visualizer();
        if (off || look != core::Settings::Visualizer::Off) {
            choice->setCurrent(static_cast<int>(look));
        }
    });
    return choice;
}

} // namespace olivia::ui
