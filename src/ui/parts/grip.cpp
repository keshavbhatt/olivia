#include "ui/parts/grip.h"

#include "tk/ui/icons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

using namespace Qt::StringLiterals;

namespace olivia::ui {

Grip::Grip(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(u"grip"_s);
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::OpenHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    setAccessibleName(tr("Move this song"));
    setToolTip(tk::ui::plainTip(tr("Drag it to another place, or press Up or Down")));
}

Grip::~Grip() = default;

QSize Grip::sizeHint() const
{
    return {tk::ui::size::icon(), tk::ui::size::icon()};
}

void Grip::paintEvent(QPaintEvent* /*event*/)
{
    const int side = tk::ui::size::icon();
    QPainter p(this);
    p.drawPixmap(
        QPointF((width() - side) / 2.0, (height() - side) / 2.0),
        tk::ui::icons::pixmap(u"grip-vertical"_s, tk::ui::tokens().muted, side, devicePixelRatioF()));
}

void Grip::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        Q_EMIT held();
    }
}

void Grip::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down) {
        Q_EMIT stepped(event->key() == Qt::Key_Up ? -1 : 1);
    } else {
        QWidget::keyPressEvent(event);
    }
}

} // namespace olivia::ui
