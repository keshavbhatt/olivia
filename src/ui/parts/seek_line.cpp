#include "ui/parts/seek_line.h"

#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>
#include <cmath>

namespace olivia::ui {

namespace {

constexpr int kLine = 4;
constexpr int kKnob = 12;

} // namespace

SeekLine::SeekLine(const QString& name, QWidget* parent)
    : LineSlider(name, parent)
{}

SeekLine::~SeekLine() = default;

void SeekLine::setMarks(const QList<std::pair<int, int>>& marks)
{
    if (marks != m_marks) {
        m_marks = marks;
        update();
    }
}

QRectF SeekLine::markRect(const std::pair<int, int>& mark, const QRectF& track) const
{
    const qreal from = positionOf(mark.first);
    const qreal to = positionOf(mark.second);
    return {std::min(from, to), track.top(), std::max(std::abs(to - from), track.height()), track.height()};
}

bool SeekLine::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const bool over = std::ranges::any_of(m_marks, [this, x = help->pos().x()](const auto& mark) {
            const QRectF at = markRect(mark, QRectF(rect()));
            return x >= at.left() && x <= at.right();
        });
        if (over) {
            QToolTip::showText(help->globalPos(), tk::ui::plainTip(tr("Not music: skipped")), this);
            return true;
        }
    }
    return LineSlider::event(event);
}

void SeekLine::paintEvent(QPaintEvent* /*event*/)
{
    using namespace tk::ui;
    const Tokens& t = tokens();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const qreal at = positionOf(value());
    const qreal middle = height() / 2.0;
    const qreal line = scaled(kLine);
    const QRectF track(0, middle - (line / 2), width(), line);
    p.setBrush(t.track);
    p.drawRoundedRect(track, line / 2, line / 2);
    p.setBrush(isEnabled() ? t.accentStrong : t.track);
    p.drawRoundedRect(isRightToLeft() ? track.adjusted(at, 0, 0, 0) : QRectF(0, track.top(), at, line),
                      line / 2, line / 2);
    p.setBrush(t.muted);
    for (const std::pair<int, int>& mark : m_marks) {
        p.drawRoundedRect(markRect(mark, track), line / 2, line / 2);
    }
    if (isEnabled()) {
        p.setBrush(t.text);
        p.drawEllipse(QPointF(at, middle), scaled(kKnob) / 2.0, scaled(kKnob) / 2.0);
    }
}

} // namespace olivia::ui
