// SPDX-License-Identifier: MIT
#include "tk/ui/sliders.h"

#include "paint.h"

#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace tk::ui {

namespace {

constexpr int kHeight = 20;
constexpr int kWidth = 160;
constexpr int kLeastWidth = 80;
constexpr int kLine = 4;
constexpr int kKnob = 12;
constexpr int kPaintedLine = 8;
constexpr int kPaintedKnob = 16;
constexpr int kCheck = 5;

} // namespace

void paintChecks(QPainter* painter, const QRectF& box, qreal corner)
{
    painter->save();
    QPainterPath shape;
    shape.addRoundedRect(box, corner, corner);
    painter->setClipPath(shape, Qt::IntersectClip);
    painter->fillRect(box, Qt::white);
    const int side = scaled(kCheck);
    int row = 0;
    for (qreal y = box.top(); y < box.bottom(); y += side, ++row) {
        for (qreal x = box.left() + ((row % 2) * side); x < box.right(); x += 2 * side) {
            painter->fillRect(QRectF(x, y, side, side), QColor(0xCC, 0xCC, 0xCC));
        }
    }
    painter->restore();
}

LineSlider::LineSlider(const QString& name, QWidget* parent)
    : QSlider(Qt::Horizontal, parent)
{
    setAccessibleName(name);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(notifier(), &StyleNotifier::scaleChanged, this, &QWidget::updateGeometry);
}

LineSlider::~LineSlider() = default;

void LineSlider::setPaint(const QGradientStops& stops, const QColor& knob)
{
    if (stops == m_stops && knob == m_knob) {
        return;
    }
    m_stops = stops;
    m_knob = knob;
    update();
}

int LineSlider::knobSize() const
{
    return scaled(m_stops.isEmpty() ? kKnob : kPaintedKnob);
}

QSize LineSlider::sizeHint() const
{
    return {scaled(kWidth), scaled(kHeight)};
}

QSize LineSlider::minimumSizeHint() const
{
    return {scaled(kLeastWidth), scaled(kHeight)};
}

// The knob stops half its size short of each end, so it is whole at the first and last value.
qreal LineSlider::positionOf(int value) const
{
    const qreal knob = knobSize();
    const qreal span = std::max(1, maximum() - minimum());
    qreal share = (value - minimum()) / span;
    if (isRightToLeft()) {
        share = 1.0 - share;
    }
    return (knob / 2) + (std::max(0.0, width() - knob) * share);
}

int LineSlider::valueAt(qreal x) const
{
    const qreal knob = knobSize();
    qreal share = std::clamp((x - (knob / 2)) / std::max(1.0, width() - knob), 0.0, 1.0);
    if (isRightToLeft()) {
        share = 1.0 - share;
    }
    return minimum() + qRound(share * (maximum() - minimum()));
}

void LineSlider::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    setSliderDown(true);
    setValue(valueAt(event->position().x()));
}

void LineSlider::mouseMoveEvent(QMouseEvent* event)
{
    if (isSliderDown()) {
        setValue(valueAt(event->position().x()));
    }
}

void LineSlider::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && isSliderDown()) {
        setSliderDown(false);
    }
}

void LineSlider::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens(this);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal at = positionOf(value());
    const qreal middle = height() / 2.0;
    const qreal knob = knobSize();
    const QRectF knobBox(at - (knob / 2), middle - (knob / 2), knob, knob);
    if (m_stops.isEmpty()) {
        const qreal line = scaled(kLine);
        const QRectF track(0, middle - (line / 2), width(), line);
        const QColor ink = isEnabled() ? t.text : t.faint;
        paint::fillRounded(&p, track, line / 2, t.track);
        paint::fillRounded(&p, isRightToLeft() ? QRectF(at, track.top(), width() - at, line) : QRectF(0, track.top(), at, line),
                           line / 2, ink);
        paint::fillRounded(&p, knobBox, knob / 2, ink);
        return;
    }
    const qreal line = scaled(kPaintedLine);
    const QRectF track(0, middle - (line / 2), width(), line);
    if (!isEnabled()) {
        p.setOpacity(0.5);
    }
    if (std::ranges::any_of(m_stops, [](const QGradientStop& stop) { return stop.second.alpha() < 255; })) {
        paintChecks(&p, track, line / 2);
    }
    QLinearGradient colours(isRightToLeft() ? track.topRight() : track.topLeft(),
                            isRightToLeft() ? track.topLeft() : track.topRight());
    colours.setStops(m_stops);
    p.setPen(Qt::NoPen);
    p.setBrush(colours);
    p.drawRoundedRect(track, line / 2, line / 2);
    QColor edge = t.text;
    edge.setAlphaF(0.22F);
    paint::strokeRounded(&p, track, line / 2, edge, 1.0);
    // A dark hairline, a white ring, then the colour: seen on any track.
    paint::fillRounded(&p, knobBox, knob / 2, QColor(0, 0, 0, 140));
    paint::fillRounded(&p, knobBox.adjusted(1, 1, -1, -1), (knob / 2) - 1, Qt::white);
    const qreal ring = scaled(3);
    paint::fillRounded(&p, knobBox.adjusted(ring, ring, -ring, -ring), (knob / 2) - ring, m_knob);
}

} // namespace tk::ui
