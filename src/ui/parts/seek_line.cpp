#include "ui/parts/seek_line.h"

#include "tk/ui/style.h"

#include <QPainter>

namespace olivia::ui {

namespace {

constexpr int kLine = 4;
constexpr int kKnob = 12;

} // namespace

SeekLine::SeekLine(const QString& name, QWidget* parent)
    : LineSlider(name, parent)
{}

SeekLine::~SeekLine() = default;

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
    if (isEnabled()) {
        p.setBrush(t.text);
        p.drawEllipse(QPointF(at, middle), scaled(kKnob) / 2.0, scaled(kKnob) / 2.0);
    }
}

} // namespace olivia::ui
