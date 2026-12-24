// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/style.h"

#include <QColor>
#include <QGradientStops>
#include <QSlider>
#include <QString>

namespace tk::ui {

/// A value set by eye along a line: a volume, an opacity, one channel of a colour. A thin line, the
/// part before the knob in the text colour. A press anywhere on it takes the knob there and drags
/// on; the arrows, Page Up and Down, Home and End move it. The wheel moves it too, but on a page
/// that scrolls it scrolls the page. Put a number box beside it where the exact value matters.
class LineSlider : public QSlider
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LineSlider)

public:
    /// `name` says what it sets, for screen readers.
    explicit LineSlider(const QString& name, QWidget* parent = nullptr);
    ~LineSlider() override;

    /// Draws the line as a wider track painted with `stops`, from the lowest value to the highest, so
    /// it shows what each place on it gives; the knob is a white ring around `knob`. Empty stops give
    /// the plain line back. See-through stops show the usual checks.
    void setPaint(const QGradientStops& stops, const QColor& knob);
    [[nodiscard]] QGradientStops paintStops() const { return m_stops; }

    /// Where the middle of the knob is at `value`, in the widget.
    [[nodiscard]] qreal positionOf(int value) const;
    [[nodiscard]] int valueAt(qreal x) const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    [[nodiscard]] int knobSize() const;

    QGradientStops m_stops;
    QColor m_knob;
};

/// The grey and white checks that stand for "nothing here", behind colours that are see-through.
void paintChecks(QPainter* painter, const QRectF& box, qreal corner);

} // namespace tk::ui
