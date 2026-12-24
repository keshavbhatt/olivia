// SPDX-License-Identifier: MIT
#include "paint.h"

#include "internal.h"
#include "tk/ui/icons.h"

#include <QDateTime>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOption>
#include <QWidget>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace tk::ui::paint {

namespace {

constexpr int kRingTurnMs = 900;
constexpr qreal kStillAngle = 40.0;
constexpr qreal kOffOpacity = 0.55;

QString shown(QString text)
{
    text.replace(u"&&"_s, u"\x01"_s);
    text.remove(u'&');
    text.replace(u'\x01', u'&');
    return text;
}

struct Spec
{
    QString kind;
    QString size;
    QString glyph;
    QColor glyphColor; ///< invalid: the button's own
    QString trail;
    QString text;
    bool pro = false;
    bool busy = false;
    QFont font;
    int height = 0;
    int padX = 0;
    int icon = 0;
    int gap = 0;

    [[nodiscard]] bool link() const { return kind == u"link"; }
    [[nodiscard]] bool segment() const { return kind == u"segment"; }
    [[nodiscard]] bool iconOnly() const { return text.isEmpty() && (!glyph.isEmpty() || busy); }
    [[nodiscard]] bool hasLead() const { return busy || !glyph.isEmpty(); }

    [[nodiscard]] int contentWidth() const
    {
        const QFontMetrics fm(font);
        int w = fm.horizontalAdvance(text);
        if (hasLead()) {
            w += icon + (text.isEmpty() ? 0 : gap);
        }
        if (!trail.isEmpty()) {
            w += gap + icon;
        }
        if (pro) {
            w += gap + proSize().width();
        }
        return w;
    }
};

Spec specOf(const QWidget* widget, const QString& text)
{
    Spec s;
    s.kind = widget->property("kind").toString();
    s.size = widget->property("ksize").toString();
    s.glyph = widget->property("glyph").toString();
    if (const QVariant tone = widget->property("glyphTone"); tone.isValid() && widget->isEnabled()) {
        s.glyphColor = color(static_cast<Tone>(tone.toInt()), widget);
    }
    s.trail = widget->property("trail").toString();
    s.pro = widget->property("pro").toBool();
    s.busy = widget->property("busy").toBool();
    s.text = shown(text);
    s.font = widget->font();
    if (s.segment()) {
        s.font.setWeight(ui::font(Role::BodyStrong).weight());
    }
    s.icon = size::icon();
    s.gap = gap::related();
    const bool small = s.size == u"sm";
    if (s.size == u"field") {
        s.height = scaled(24);
    } else if (s.segment()) {
        s.height = (small ? size::controlSmall() : size::control()) - 6;
    } else {
        s.height = small ? size::controlSmall() : s.size == u"lg" ? size::controlLarge() : size::control();
    }
    s.padX = s.link() ? gap::small() : s.segment() ? scaled(small ? 10 : 12) : small ? scaled(10)
                                             : s.size == u"lg" ? scaled(20) : pad::control();
    return s;
}

struct Colours
{
    QColor back;
    QColor fore;
};

Colours coloursOf(const Spec& s, const QWidget* widget, bool enabled, bool hover, bool pressed, bool checked)
{
    const Tokens& t = tokens(widget);
    const QColor none(Qt::transparent);
    const bool quiet = s.kind == u"flat" || s.link() || s.segment();
    if (!enabled) {
        return {quiet ? none : t.fill, t.faint};
    }
    if (s.kind == u"primary") {
        return {pressed ? t.accentPressed : hover ? t.accentHover : t.accentStrong, t.accentText};
    }
    if (s.kind == u"danger") {
        const QColor black(0, 0, 0);
        return {pressed ? mix(t.dangerStrong, black, 0.24) : hover ? mix(t.dangerStrong, black, 0.14) : t.dangerStrong,
                QColor(255, 255, 255)};
    }
    if (s.link()) {
        return {none, t.link};
    }
    if (s.segment()) {
        return {!checked && (hover || pressed) ? t.hover : none, checked || hover ? t.text : t.muted};
    }
    if (s.kind == u"flat") {
        return {pressed ? t.pressed : hover ? t.hover : none, t.text};
    }
    QColor deep = t.text;
    deep.setAlphaF(0.17F);
    return {pressed ? deep : hover ? t.pressed : t.fill, t.text};
}

} // namespace

QString forced(const QWidget* widget)
{
    return widget != nullptr ? widget->property("kstate").toString() : QString();
}

void fillRounded(QPainter* painter, const QRectF& box, qreal corner, const QColor& colour)
{
    if (colour.alpha() == 0) {
        return;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(colour);
    painter->drawRoundedRect(box, corner, corner);
    painter->restore();
}

void strokeRounded(QPainter* painter, const QRectF& box, qreal corner, const QColor& colour, qreal width)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(colour, width));
    painter->setBrush(Qt::NoBrush);
    const qreal half = width / 2.0;
    painter->drawRoundedRect(box.adjusted(half, half, -half, -half), std::max(0.0, corner - half),
                             std::max(0.0, corner - half));
    painter->restore();
}

qreal ringAngle()
{
    if (internal::isWaitStill()) {
        return kStillAngle;
    }
    return static_cast<qreal>(QDateTime::currentMSecsSinceEpoch() % kRingTurnMs) * 360.0 / kRingTurnMs;
}

void busyRing(QPainter* painter, const QRectF& box, const QColor& colour, qreal pen, qreal angle)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QRectF ring = box.adjusted(pen / 2, pen / 2, -pen / 2, -pen / 2);
    QColor rest = colour;
    rest.setAlphaF(colour.alphaF() * 0.28F);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(rest, pen));
    painter->drawEllipse(ring);
    painter->setPen(QPen(colour, pen, Qt::SolidLine, Qt::FlatCap));
    constexpr int kSixteenths = 16;
    painter->drawArc(ring, qRound((135.0 - angle) * kSixteenths), -90 * kSixteenths);
    painter->restore();
}

void checkMark(QPainter* painter, const QRectF& box, const QColor& colour, bool minus)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const qreal unit = box.width() / 24.0;
    painter->setPen(QPen(colour, 3.0 * unit, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const auto at = [&box, unit](qreal x, qreal y) { return QPointF(box.left() + (x * unit), box.top() + (y * unit)); };
    if (minus) {
        painter->drawLine(at(5, 12), at(19, 12));
    } else {
        painter->drawPolyline(QList<QPointF>{at(20, 6), at(9, 17), at(4, 12)});
    }
    painter->restore();
}

void indicator(QPainter* painter, const QRectF& box, bool radio, Qt::CheckState state, bool hover, bool enabled)
{
    const Tokens& t = tokens();
    const qreal corner = radio ? box.width() / 2.0 : radius::xs;
    painter->save();
    if (!enabled) {
        painter->setOpacity(0.45);
    }
    if (state == Qt::Unchecked) {
        fillRounded(painter, box, corner, t.input);
        strokeRounded(painter, box, corner, hover && enabled ? t.text : t.outline, 1.5);
    } else {
        fillRounded(painter, box, corner, hover && enabled ? t.accentHover : t.accentStrong);
        if (radio) {
            const qreal dot = box.width() * 0.44;
            fillRounded(painter, QRectF(box.center().x() - (dot / 2), box.center().y() - (dot / 2), dot, dot), dot / 2,
                        t.accentText);
        } else {
            const qreal mark = box.width() * 12.0 / 18.0;
            checkMark(painter, QRectF(box.center().x() - (mark / 2), box.center().y() - (mark / 2), mark, mark),
                      t.accentText, state == Qt::PartiallyChecked);
        }
    }
    painter->restore();
}

QFont proFont()
{
    QFont f = ui::font(Role::Label);
    f.setPointSizeF(f.pointSizeF() * 0.92);
    return f;
}

QSize proSize()
{
    return {QFontMetrics(proFont()).horizontalAdvance(u"Pro"_s) + (2 * scaled(6)), scaled(18)};
}

void proMark(QPainter* painter, const QRectF& box, bool onChosen)
{
    const Tokens& t = tokens();
    strokeRounded(painter, box, radius::xs, onChosen ? t.proEdgeOn : t.outline, 1.0);
    painter->save();
    painter->setFont(proFont());
    painter->setPen(onChosen ? t.text : t.muted);
    painter->drawText(box, Qt::AlignCenter, u"Pro"_s);
    painter->restore();
}

QSize buttonSize(const QWidget* button, const QString& text)
{
    const Spec s = specOf(button, text);
    const QFontMetrics fm(s.font);
    if (s.link()) {
        return {s.contentWidth() + (2 * s.padX), fm.height() + 2};
    }
    const int height = std::max(s.height, fm.height() + (s.segment() ? 2 : 8));
    if (s.iconOnly()) {
        return {height, height};
    }
    int width = s.contentWidth() + (2 * s.padX);
    const QString busyWords = button->property("busyWords").toString();
    if (!busyWords.isEmpty()) {
        Spec busy = s;
        busy.text = busyWords;
        busy.busy = true;
        width = std::max(width, busy.contentWidth() + (2 * s.padX));
    }
    const bool free = s.segment() || s.size == u"sm" || s.size == u"field";
    return {free ? width : std::max(width, scaled(72)), height};
}

void button(QPainter* painter, const QStyleOption* option, const QWidget* widget, const QString& text)
{
    const Spec s = specOf(widget, text);
    const QString frozen = forced(widget);
    const bool enabled = option->state.testFlag(QStyle::State_Enabled);
    const bool hover = enabled && !s.busy && (option->state.testFlag(QStyle::State_MouseOver) || frozen == u"hover");
    const bool pressed = enabled && !s.busy && (option->state.testFlag(QStyle::State_Sunken) || frozen == u"pressed");
    const bool checked = option->state.testFlag(QStyle::State_On);
    const Colours c = coloursOf(s, widget, enabled, hover, pressed, checked);
    const QRectF box(option->rect);

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    if (!enabled) {
        painter->setOpacity(kOffOpacity);
    }
    qreal corner = radius::button(option->rect.height());
    if (s.link()) {
        corner = radius::xs;
    } else if (s.segment()) {
        corner = std::max(corner - 3.0, 4.0);
    } else if (s.size == u"field") {
        corner = std::max(radius::field(size::control()) - 2.0, 4.0);
    }
    // The two parts of a split button meet with square corners on the side they share.
    const QString join = widget->property("join").toString();
    if (join.isEmpty() || c.back.alpha() == 0) {
        fillRounded(painter, box, corner, c.back);
    } else {
        const bool squareRight = (join == u"end") != (option->direction == Qt::RightToLeft);
        QPainterPath shape;
        shape.addRoundedRect(box, corner, corner);
        QPainterPath square;
        square.addRect(squareRight ? box.adjusted(box.width() / 2.0, 0, 0, 0) : box.adjusted(0, 0, -box.width() / 2.0, 0));
        painter->setPen(Qt::NoPen);
        painter->setBrush(c.back);
        painter->drawPath(shape.united(square));
    }

    QFont f = s.font;
    if (s.segment() && !checked) {
        f.setWeight(QFont::Normal);
    }
    if (!enabled && !s.segment()) {
        f.setWeight(QFont::Normal);
    }
    if (s.link() && (hover || widget->property("underline").toBool())) {
        f.setUnderline(true);
    }
    painter->setFont(f);
    painter->setPen(c.fore);

    const qreal dpr = widget->devicePixelRatioF();
    const qreal middle = box.center().y();
    qreal x = box.center().x() - (s.contentWidth() / 2.0);
    if (option->direction == Qt::RightToLeft) {
        painter->translate(box.width(), 0);
        painter->scale(-1, 1);
    }
    const bool mirrored = option->direction == Qt::RightToLeft;
    const auto drawText = [&](const QRectF& where, const QString& words) {
        if (!mirrored) {
            painter->drawText(where, Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, words);
            return;
        }
        painter->save();
        painter->translate(where.center().x(), 0);
        painter->scale(-1, 1);
        painter->translate(-where.center().x(), 0);
        painter->drawText(where, Qt::AlignVCenter | Qt::AlignRight | Qt::TextSingleLine, words);
        painter->restore();
    };
    if (s.hasLead()) {
        const QRectF spot(x, middle - (s.icon / 2.0), s.icon, s.icon);
        if (s.busy) {
            busyRing(painter, spot, c.fore, 2.0, ringAngle());
        } else {
            painter->drawPixmap(spot.topLeft(), icons::pixmap(s.glyph, s.glyphColor.isValid() ? s.glyphColor : c.fore, s.icon, dpr));
        }
        x += s.icon + (s.text.isEmpty() ? 0 : s.gap);
    }
    if (!s.text.isEmpty()) {
        const qreal w = QFontMetricsF(s.font).horizontalAdvance(s.text) + 1;
        drawText(QRectF(x, box.top(), w, box.height()), s.text);
        x += QFontMetrics(s.font).horizontalAdvance(s.text);
    }
    if (!s.trail.isEmpty()) {
        x += s.gap;
        painter->drawPixmap(QPointF(x, middle - (s.icon / 2.0)), icons::pixmap(s.trail, c.fore, s.icon, dpr));
        x += s.icon;
    }
    if (s.pro) {
        x += s.gap;
        const QSize mark = proSize();
        if (mirrored) {
            painter->save();
            painter->translate(x + (mark.width() / 2.0), 0);
            painter->scale(-1, 1);
            painter->translate(-(x + (mark.width() / 2.0)), 0);
        }
        proMark(painter, QRectF(x, middle - (mark.height() / 2.0), mark.width(), mark.height()), s.segment() && checked);
        if (mirrored) {
            painter->restore();
        }
    }
    painter->restore();
}

} // namespace tk::ui::paint
