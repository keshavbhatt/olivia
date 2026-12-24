#include "ui/parts/motion.h"

#include "tk/ui/icons.h"
#include "tk/ui/style.h"

#include <QPainter>
#include <QPixmap>
#include <QVariantAnimation>
#include <QWidget>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kFlight = 420;
constexpr double kGrows = 2.4;
constexpr double kStartsAt = 0.7;

/// Stands over a part of the window for the time of one animation, and never takes a press.
class Passing : public QWidget
{
public:
    Passing(QWidget* over, int ms, QEasingCurve::Type curve)
        : QWidget(over)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setProperty("floating", true);
        m_run.setStartValue(0.0);
        m_run.setEndValue(1.0);
        m_run.setDuration(ms);
        m_run.setEasingCurve(curve);
        connect(&m_run, &QVariantAnimation::valueChanged, this, [this] {
            // A page that came since may stand above it.
            raise();
            update();
        });
        connect(&m_run, &QVariantAnimation::finished, this, &QObject::deleteLater);
    }

    void run()
    {
        show();
        raise();
        m_run.start();
    }

protected:
    [[nodiscard]] double at() const { return m_run.currentValue().toDouble(); }

private:
    QVariantAnimation m_run;
};

class OldPicture : public Passing
{
public:
    OldPicture(QWidget* area, int ms)
        : Passing(area, ms, QEasingCurve::OutQuad)
        , m_picture(area->grab())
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

} // namespace

void fadeOver(QWidget* area, Pace pace)
{
    const int ms = tk::ui::duration(pace);
    if (ms > 0 && isSeen(area)) {
        (new OldPicture(area, ms))->run();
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
