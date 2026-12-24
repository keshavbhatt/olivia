#include "ui/parts/row_mover.h"

#include "tk/ui/style.h"
#include "ui/parts/grip.h"

#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>

#include <algorithm>
#include <chrono>
#include <utility>

namespace olivia::ui {

namespace {

constexpr int kLine = 2;
constexpr std::chrono::milliseconds kAlong(30);
constexpr int kSlower = 4;

class DropLine : public QWidget
{
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter(this).fillRect(rect(), tk::ui::tokens().accent);
    }
};

} // namespace

RowMover::RowMover(QWidget* list, Rows rows)
    : QObject(list)
    , m_list(list)
    , m_rows(std::move(rows))
    , m_line(new DropLine(list))
{
    m_line->hide();
    m_line->setProperty("floating", true);
    m_along.setInterval(kAlong);
    connect(&m_along, &QTimer::timeout, this, &RowMover::scrollAlong);
    list->installEventFilter(this);
}

RowMover::~RowMover()
{
    m_along.stop();
}

void RowMover::follow(Grip* grip, int index)
{
    connect(grip, &Grip::held, this, [this, index] { hold(index); });
    connect(grip, &Grip::stepped, this, [this, index](int by) {
        const int to = index + by;
        if (to >= 0 && to < m_rows.count()) {
            Q_EMIT stepped(index, to);
        }
    });
}

void RowMover::hold(int index)
{
    m_held = index;
    m_gap = index;
    // The list holds the pointer, not the row: that may be gone when the list has scrolled.
    m_list->grabMouse(Qt::ClosedHandCursor);
    m_list->grabKeyboard();
    m_along.start();
    placeLine();
}

void RowMover::drop(bool take)
{
    if (m_held < 0) {
        return;
    }
    const int from = std::exchange(m_held, -1);
    const int to = m_gap > from ? m_gap - 1 : m_gap;
    m_along.stop();
    m_line->hide();
    m_list->releaseMouse();
    m_list->releaseKeyboard();
    if (take && to != from) {
        Q_EMIT moved(from, to);
    }
}

void RowMover::placeLine()
{
    const int last = m_rows.count() - 1;
    const bool still = m_gap == m_held || m_gap == m_held + 1;
    const int y = m_gap > last ? m_rows.rect(last).bottom() + 1 : m_rows.rect(m_gap).top();
    m_line->setGeometry(0, std::clamp(y - (kLine / 2), 0, m_list->height() - kLine), m_list->width(), kLine);
    m_line->raise();
    m_line->setVisible(!still);
}

void RowMover::scrollAlong()
{
    QWidget* above = m_list->parentWidget();
    while (above != nullptr && qobject_cast<QScrollArea*>(above) == nullptr) {
        above = above->parentWidget();
    }
    const auto* area = qobject_cast<QScrollArea*>(above);
    if (area == nullptr) {
        return;
    }
    const int y = area->viewport()->mapFromGlobal(QCursor::pos()).y();
    const int edge = m_rows.rect(0).height();
    const int past = y < edge ? y - edge : std::max(0, y - (area->viewport()->height() - edge));
    if (past != 0) {
        QScrollBar* bar = area->verticalScrollBar();
        bar->setValue(bar->value() + std::clamp(past / kSlower, -edge, edge));
    }
}

void RowMover::follow(qreal y)
{
    const int count = m_rows.count();
    const int top = m_rows.rect(0).top();
    const int step = count > 1 ? m_rows.rect(1).top() - top : m_list->height();
    m_gap = std::clamp(static_cast<int>(y - top + (step / 2.0)) / step, 0, count);
    placeLine();
}

bool RowMover::eventFilter(QObject* watched, QEvent* event)
{
    if (m_held < 0 || watched != m_list) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseMove:
        follow(static_cast<QMouseEvent*>(event)->position().y());
        return true;
    case QEvent::MouseButtonRelease:
        drop(true);
        return true;
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            drop(false);
        }
        return true;
    case QEvent::Hide:
        drop(false);
        return false;
    default:
        return false;
    }
}

} // namespace olivia::ui
