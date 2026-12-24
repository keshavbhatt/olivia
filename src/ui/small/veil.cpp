#include "ui/small/veil.h"

#include "tk/ui/style.h"
#include "tk/ui/tokens.h"

#include <QEvent>
#include <QPainter>
#include <QPainterPath>

namespace olivia::ui {

namespace {

constexpr double kFull = 100.0;

} // namespace

Veil::Veil(QWidget* window)
    : QWidget(window)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setProperty("floating", true);
    window->installEventFilter(this);
    setGeometry(window->rect());
}

Veil::~Veil() = default;

void Veil::setClear(int percent)
{
    if (percent != m_clear) {
        m_clear = percent;
        update();
    }
}

void Veil::paintEvent(QPaintEvent* /*event*/)
{
    const QRectF all = rect();
    const double line = 1;
    const QRectF edge = all.adjusted(line / 2, line / 2, -line / 2, -line / 2);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(tk::ui::tokens().borderRaised, line));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(edge, tk::ui::radius::sheet, tk::ui::radius::sheet);

    // What was painted under this is taken away again, at the corners and as far as it is clear.
    QPainterPath corners;
    corners.addRect(all);
    corners.addRoundedRect(all, tk::ui::radius::sheet, tk::ui::radius::sheet);
    QColor solid = tk::ui::tokens().text;
    solid.setAlphaF(1);
    p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    p.fillPath(corners, solid);
    if (m_clear > 0) {
        solid.setAlphaF(static_cast<float>(1 - (m_clear / kFull)));
        p.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        p.fillRect(all, solid);
    }
}

bool Veil::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Resize) {
        setGeometry(parentWidget()->rect());
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace olivia::ui
