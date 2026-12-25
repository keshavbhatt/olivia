#include "ui/parts/quiet_bar.h"

#include "tk/ui/style.h"
#include "ui/parts/motion.h"

#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVariantAnimation>

#include <chrono>

using namespace std::chrono_literals;

namespace olivia::ui {

namespace {

constexpr auto kStays = 900ms;

class QuietBar : public QObject
{
public:
    explicit QuietBar(QScrollBar* bar)
        : QObject(bar)
        , m_bar(bar)
        , m_shown(new QGraphicsOpacityEffect(bar))
    {
        m_shown->setOpacity(0);
        bar->setGraphicsEffect(m_shown);
        m_rest.setSingleShot(true);
        m_rest.setInterval(kStays);
        connect(&m_rest, &QTimer::timeout, this, &QuietBar::rest);
        connect(&m_run, &QVariantAnimation::valueChanged, m_shown,
                [this](const QVariant& at) { m_shown->setOpacity(at.toDouble()); });
        connect(bar, &QAbstractSlider::actionTriggered, this, &QuietBar::wake);
        bar->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Enter) {
            wake();
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void wake()
    {
        fadeTo(1);
        m_rest.start();
    }

    void rest()
    {
        if (m_bar->underMouse() || m_bar->isSliderDown()) {
            m_rest.start();
        } else {
            fadeTo(0);
        }
    }

    void fadeTo(double end)
    {
        if (m_end == end) {
            return;
        }
        m_end = end;
        m_run.stop();
        const int ms = tk::ui::duration(Pace::Quick);
        if (ms <= 0) {
            m_shown->setOpacity(end);
            return;
        }
        m_run.setStartValue(m_shown->opacity());
        m_run.setEndValue(end);
        m_run.setDuration(ms);
        m_run.start();
    }

    QScrollBar* m_bar;
    QGraphicsOpacityEffect* m_shown;
    QVariantAnimation m_run;
    QTimer m_rest;
    double m_end = 0;
};

} // namespace

void quietBar(QScrollArea* area)
{
    new QuietBar(area->verticalScrollBar());
}

} // namespace olivia::ui
