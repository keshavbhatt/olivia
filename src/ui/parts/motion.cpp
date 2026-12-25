#include "ui/parts/motion.h"

#include "tk/ui/icons.h"
#include "tk/ui/style.h"

#include <QEasingCurve>
#include <QElapsedTimer>
#include <QPainter>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kFlight = 420;
constexpr int kTick = 8;
constexpr double kLongestStep = 20;
constexpr double kGrows = 2.4;
constexpr double kStartsAt = 0.7;

/// Stands over a part of the window for the time of one animation, and never takes a press.
class Passing : public QWidget
{
public:
    Passing(QWidget* over, int ms, QEasingCurve::Type curve)
        : QWidget(over)
        , m_time(ms)
        , m_curve(curve)
    {
        setObjectName(u"passing"_s);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setProperty("floating", true);
        m_tick.setTimerType(Qt::PreciseTimer);
        m_tick.setInterval(kTick);
        connect(&m_tick, &QTimer::timeout, this, &Passing::step);
    }

    void run()
    {
        show();
        raise();
        m_since.start();
        m_tick.start();
    }

protected:
    [[nodiscard]] double at() const { return m_curve.valueForProgress(std::min(1.0, m_gone / m_time)); }

private:
    void step()
    {
        if (m_gone >= m_time) {
            m_tick.stop();
            hide();
            deleteLater();
            return;
        }
        // What holds up the window makes it wait, not jump.
        m_gone += std::min(static_cast<double>(m_since.restart()), kLongestStep);
        // A page that came since may stand above it.
        raise();
        update();
    }

    double m_time;
    double m_gone = 0;
    QEasingCurve m_curve;
    QElapsedTimer m_since;
    QTimer m_tick;
};

/// A picture that lies over `area` and gives way to what is under it.
class Picture : public Passing
{
public:
    Picture(QWidget* area, const QPixmap& picture, int ms, QEasingCurve::Type curve)
        : Passing(area, ms, curve)
        , m_picture(picture)
    {
        setGeometry(area->rect());
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.setOpacity(1 - at());
        p.drawPixmap(0, 0, m_picture);
    }

private:
    QPixmap m_picture;
};

class FlyingHeart : public Passing
{
public:
    FlyingHeart(QWidget* window, QPoint middle)
        : Passing(window, kFlight, QEasingCurve::OutCubic)
    {
        const int side = qRound(tk::ui::size::icon() * kGrows);
        resize(side, side);
        move(middle - rect().center());
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.setOpacity(kStartsAt * (1 - at()));
        const double share = (1 + ((kGrows - 1) * at())) / kGrows;
        const QPointF middle = QRectF(rect()).center();
        const QSizeF size = QSizeF(rect().size()) * share;
        const QPixmap heart =
            tk::ui::icons::pixmap(u"heart-solid"_s, tk::ui::tokens().accent, width(), devicePixelRatioF());
        p.drawPixmap(QRectF(middle - QPointF(size.width(), size.height()) / 2, size), heart,
                     QRectF(heart.rect()));
    }
};

[[nodiscard]] bool isSeen(const QWidget* widget)
{
    return widget->isVisible() && !widget->window()->isMinimized();
}

/// Where `area` is in its window.
[[nodiscard]] QRect placeOf(const QWidget* area)
{
    return {area->mapTo(area->window(), QPoint()), area->size()};
}

/// The window without anything that stands on it.
[[nodiscard]] QPixmap groundUnder(const QWidget* area)
{
    const QRect place = placeOf(area);
    const double ratio = area->devicePixelRatioF();
    QPixmap ground(place.size() * ratio);
    ground.setDevicePixelRatio(ratio);
    ground.fill(tk::ui::tokens().bg);
    area->window()->render(&ground, QPoint(), place, QWidget::RenderFlags());
    return ground;
}

} // namespace

void fadeOver(QWidget* area, Pace pace)
{
    const int ms = tk::ui::duration(pace);
    if (ms > 0 && isSeen(area)) {
        // With the ground under it: a see-through picture would leave the new one in sight at once.
        (new Picture(area, area->window()->grab(placeOf(area)), ms, QEasingCurve::InOutQuad))->run();
    }
}

void fadeIn(QWidget* area, Pace pace)
{
    const int ms = tk::ui::duration(pace);
    if (ms > 0 && isSeen(area)) {
        (new Picture(area, groundUnder(area), ms, QEasingCurve::OutQuad))->run();
    }
}

void flyHeart(const QWidget* button)
{
    if (tk::ui::duration(kFlight) > 0 && isSeen(button)) {
        QWidget* window = button->window();
        (new FlyingHeart(window, button->mapTo(window, button->rect().center())))->run();
    }
}

} // namespace olivia::ui
