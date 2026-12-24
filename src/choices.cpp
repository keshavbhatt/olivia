// SPDX-License-Identifier: MIT
#include "tk/ui/choices.h"

#include "paint.h"
#include "tk/ui/text.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QTextLayout>
#include <QToolTip>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr int kSlideMs = 120;
constexpr int kTrackPad = 3;

} // namespace

// ---- SegmentBox ----

SegmentBox::SegmentBox(const QStringList& names, int checked, QButtonGroup* group, QWidget* parent, SegmentFit fit,
                       const QStringList& icons)
    : QFrame(parent)
    , m_group(group != nullptr ? group : new QButtonGroup(this))
    , m_slide(new QVariantAnimation(this))
{
    setObjectName(u"segmentBox"_s);
    m_group->setExclusive(true);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(kTrackPad, kTrackPad, kTrackPad, kTrackPad);
    setProperty("kFixed", true);
    row->setSpacing(gap::tight());
    for (qsizetype i = 0; i < names.size(); ++i) {
        auto* segment = new QPushButton(names.at(i), this);
        segment->setObjectName(u"segment"_s);
        segment->setProperty("kind", u"segment"_s);
        if (i < icons.size()) {
            segment->setProperty("glyph", icons.at(i));
        }
        segment->setCheckable(true);
        segment->setAutoDefault(false);
        segment->setChecked(i == checked);
        segment->setSizePolicy(fit == SegmentFit::Equal ? QSizePolicy::Ignored : QSizePolicy::Minimum, QSizePolicy::Fixed);
        setRole(segment, Role::Body);
        m_group->addButton(segment, static_cast<int>(i));
        row->addWidget(segment, fit == SegmentFit::Equal ? 1 : 0);
    }
    setSizePolicy(fit == SegmentFit::Content ? QSizePolicy::Fixed : QSizePolicy::Expanding, QSizePolicy::Fixed);
    if (fit == SegmentFit::Row) {
        row->addStretch(1);
    }
    m_slide->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_piece = value.toRectF();
        update();
    });
    // One Tab stop, the chosen segment, so the keyboard lands on what is chosen and the arrows
    // move from there. Qt keeps the last segment focused as the stop, and at first every one.
    const auto oneStop = [this] {
        const QAbstractButton* chosen = m_group->checkedButton();
        const auto segments = m_group->buttons();
        for (QAbstractButton* each : segments) {
            const bool stop = chosen == nullptr ? each == segments.constFirst() : each == chosen;
            each->setFocusPolicy(stop ? Qt::StrongFocus : Qt::ClickFocus);
        }
    };
    oneStop();
    connect(m_group, &QButtonGroup::buttonToggled, this, [this, oneStop](QAbstractButton* segment, bool on) {
        if (on) {
            oneStop();
        }
        if (on && segment->parentWidget() == this) {
            slideTo(segment);
            Q_EMIT currentChanged(m_group->id(segment));
        }
    });
}

SegmentBox::~SegmentBox() = default;

void SegmentBox::setSmall(bool small)
{
    const auto segments = findChildren<QPushButton*>(u"segment"_s, Qt::FindDirectChildrenOnly);
    for (QPushButton* segment : segments) {
        segment->setProperty("ksize", small ? u"sm"_s : u""_s);
        setRole(segment, small ? Role::Small : Role::Body);
        segment->updateGeometry();
    }
}

int SegmentBox::current() const
{
    return m_group->checkedId();
}

void SegmentBox::setCurrent(int index)
{
    if (QAbstractButton* segment = m_group->button(index)) {
        segment->setChecked(true);
    }
}

QAbstractButton* SegmentBox::segment(int index) const
{
    return m_group->button(index);
}

void SegmentBox::slideTo(QAbstractButton* segment)
{
    const QRectF target(segment->geometry());
    const int ms = duration(kSlideMs);
    m_slide->stop();
    if (ms == 0 || !isVisible() || m_piece.isNull()) {
        m_piece = target;
        update();
        return;
    }
    m_slide->setDuration(ms);
    m_slide->setStartValue(m_piece);
    m_slide->setEndValue(target);
    m_slide->start();
}

void SegmentBox::resizeEvent(QResizeEvent* event)
{
    QFrame::resizeEvent(event);
    layout()->activate();
    if (const QAbstractButton* segment = m_group->checkedButton(); segment != nullptr && segment->parentWidget() == this) {
        m_slide->stop();
        m_piece = QRectF(segment->geometry());
    }
}

bool SegmentBox::event(QEvent* event)
{
    if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Show) {
        const bool handled = QFrame::event(event);
        if (const QAbstractButton* segment = m_group->checkedButton();
            segment != nullptr && segment->parentWidget() == this && m_slide->state() != QAbstractAnimation::Running) {
            m_piece = QRectF(segment->geometry());
            update();
        }
        return handled;
    }
    return QFrame::event(event);
}

void SegmentBox::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens(this);
    QPainter p(this);
    if (!isEnabled()) {
        p.setOpacity(0.5);
    }
    const qreal corner = radius::button(height());
    paint::fillRounded(&p, QRectF(rect()), corner, t.fill);
    if (m_piece.isNull()) {
        return;
    }
    const qreal inner = std::max(corner - kTrackPad, 4.0);
    if (!t.dark) {
        paint::fillRounded(&p, m_piece.adjusted(0, 0, 0, 1), inner, QColor(0, 0, 0, 30));
    }
    paint::fillRounded(&p, m_piece, inner, t.segmentOn);
}

SegmentBox* segmentBox(const QStringList& names, int checked, QButtonGroup* group, QWidget* parent, SegmentFit fit,
                       const QStringList& icons)
{
    return new SegmentBox(names, checked, group, parent, fit, icons);
}

void setSegmentName(QAbstractButton* segment, const QString& name)
{
    segment->setText(name);
    segment->updateGeometry();
}

// ---- Switch ----

struct Switch::Lines
{
    int textWidth = 0;
    int firstLine = 0;
    int titleHeight = 0;
    int noteHeight = 0;
    int height = 0;
};

namespace {

int wrappedHeight(const QString& text, const QFont& font, int width)
{
    if (text.isEmpty()) {
        return 0;
    }
    const QFontMetrics fm(font);
    return fm.boundingRect(QRect(0, 0, std::max(width, 1), 100000), Qt::TextWordWrap | Qt::AlignLeft, text).height();
}

QSize trackSize()
{
    return {scaled(36), scaled(20)};
}

} // namespace

Switch::Switch(const QString& text, const QString& note, QWidget* parent)
    : QAbstractButton(parent)
    , m_note(note)
    , m_slide(new QVariantAnimation(this))
{
    setObjectName(u"switch"_s);
    setText(text);
    setCheckable(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    setAccessibleDescription(note);
    m_slide->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_slide, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_at = value.toReal();
        update();
    });
}

Switch::~Switch() = default;

void Switch::setNote(const QString& note)
{
    m_note = note;
    setAccessibleDescription(note);
    updateGeometry();
    update();
}

void Switch::setProMark(bool shown)
{
    m_pro = shown;
    updateGeometry();
    update();
}

void Switch::setMiddle(bool middle)
{
    m_middle = middle;
    setProperty("focusRect", trackRect());
    update();
}

Switch::Lines Switch::lines(int width) const
{
    Lines l;
    const QFont body = ui::font(Role::Body);
    const int pro = m_pro ? gap::related() + paint::proSize().width() : 0;
    l.textWidth = std::max(width - trackSize().width() - gap::items(), 1);
    l.firstLine = std::max(QFontMetrics(body).height(), trackSize().height());
    l.titleHeight = std::max(wrappedHeight(text(), body, l.textWidth - pro), l.firstLine);
    l.noteHeight = wrappedHeight(m_note, ui::font(Role::Small), l.textWidth);
    l.height = l.titleHeight + (l.noteHeight > 0 ? gap::tight() + l.noteHeight : 0);
    return l;
}

QSize Switch::sizeHint() const
{
    const QFontMetrics body(ui::font(Role::Body));
    int words = body.horizontalAdvance(text()) + (m_pro ? gap::related() + paint::proSize().width() : 0);
    if (!m_note.isEmpty()) {
        words = std::max(words, std::min(QFontMetrics(ui::font(Role::Small)).horizontalAdvance(m_note), scaled(260)));
    }
    const int width = words + gap::items() + trackSize().width();
    return {width, lines(width).height};
}

QSize Switch::minimumSizeHint() const
{
    const int width = scaled(96) + gap::items() + trackSize().width();
    return {width, lines(std::max(width, this->width())).height};
}

int Switch::heightForWidth(int width) const
{
    return lines(width).height;
}

QRect Switch::trackRect() const
{
    const Lines l = lines(width());
    const QSize track = trackSize();
    const int x = layoutDirection() == Qt::RightToLeft ? 0 : width() - track.width();
    const int line = m_middle ? std::max(l.height, l.firstLine) : l.firstLine;
    return {x, (line - track.height()) / 2, track.width(), track.height()};
}

void Switch::resizeEvent(QResizeEvent* event)
{
    QAbstractButton::resizeEvent(event);
    setProperty("focusRect", trackRect());
    setProperty("focusCorner", trackSize().height() / 2.0);
}

void Switch::slide()
{
    const qreal target = isChecked() ? 1.0 : 0.0;
    const int ms = duration(kSlideMs);
    m_slide->stop();
    if (ms == 0 || !isVisible()) {
        m_at = target;
        update();
        return;
    }
    m_slide->setDuration(ms);
    m_slide->setStartValue(m_at);
    m_slide->setEndValue(target);
    m_slide->start();
}

void Switch::checkStateSet()
{
    QAbstractButton::checkStateSet();
    slide();
}

void Switch::nextCheckState()
{
    QAbstractButton::nextCheckState();
    slide();
}

bool Switch::event(QEvent* event)
{
    if (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave) {
        update();
    }
    return QAbstractButton::event(event);
}

void Switch::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens(this);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const Lines l = lines(width());
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    const QRect track = trackRect();
    const int left = rtl ? track.width() + gap::items() : 0;
    const bool hover = isEnabled() && (underMouse() || paint::forced(this) == u"hover");
    const int align = static_cast<int>((rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignTop | Qt::TextWordWrap);

    const QFont body = ui::font(Role::Body);
    const QFontMetrics fm(body);
    p.setFont(body);
    p.setPen(isEnabled() ? t.text : t.faint);
    const int pro = m_pro ? gap::related() + paint::proSize().width() : 0;
    const int top = (l.firstLine - fm.height()) / 2;
    QRect drawn;
    p.drawText(QRect(left, top, l.textWidth - pro, l.titleHeight), align, text(), &drawn);
    if (m_pro) {
        const QSize mark = paint::proSize();
        const int x = rtl ? drawn.left() - gap::related() - mark.width() : drawn.right() + 1 + gap::related();
        paint::proMark(&p, QRectF(x, (l.firstLine - mark.height()) / 2.0, mark.width(), mark.height()));
    }
    if (!m_note.isEmpty()) {
        p.setFont(ui::font(Role::Small));
        p.setPen(isEnabled() ? t.muted : t.faint);
        p.drawText(QRect(left, l.titleHeight + gap::tight(), l.textWidth, l.noteHeight), align, m_note);
    }

    if (!isEnabled()) {
        p.setOpacity(0.4);
    }
    const QColor off = hover ? t.muted : t.outline;
    const QColor on = hover ? t.accentHover : t.accentStrong;
    paint::fillRounded(&p, QRectF(track), track.height() / 2.0, mix(off, on, m_at));
    const qreal knob = track.height() - 4.0;
    const qreal travel = track.width() - 4.0 - knob;
    const qreal at = rtl ? 1.0 - m_at : m_at;
    const QRectF thumb(track.left() + 2.0 + (travel * at), track.top() + 2.0, knob, knob);
    paint::fillRounded(&p, thumb, knob / 2.0, mix(QColor(255, 255, 255), t.accentText, m_at));
}

QWidget* withNote(QAbstractButton* option, const QString& note, QWidget* parent)
{
    auto* box = new QWidget(parent);
    auto* column = new QVBoxLayout(box);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    option->setParent(box);
    column->addWidget(option);
    auto* words = label(note, Role::Small, Tone::Muted, box);
    words->setObjectName(u"optionNote"_s);
    words->setWordWrap(true);
    words->setEnabled(option->isEnabled());
    const int indent = box->style()->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, option) +
                       box->style()->pixelMetric(QStyle::PM_CheckBoxLabelSpacing, nullptr, option);
    words->setContentsMargins(indent, 0, 0, 0);
    column->addWidget(words);
    option->setAccessibleDescription(note);
    return box;
}

// ---- Tabs ----

Tabs::Tabs(const QStringList& names, QWidget* parent)
    : QWidget(parent)
{
    for (const QString& name : names) {
        m_tabs.append({name, {}});
    }
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setAccessibleName(names.join(u", "_s));
}

Tabs::~Tabs() = default;

void Tabs::setCurrent(int index)
{
    if (index < 0 || index >= count() || index == m_current || !m_tabs.at(index).reason.isEmpty()) {
        return;
    }
    m_current = index;
    updateFocusRect();
    update();
    Q_EMIT currentChanged(index);
}

void Tabs::setTabText(int index, const QString& text)
{
    m_tabs[index].text = text;
    updateGeometry();
    update();
}

void Tabs::setTabUnavailable(int index, const QString& reason)
{
    m_tabs[index].reason = reason;
    update();
}

QRect Tabs::tabRect(int index) const
{
    const QFontMetrics fm(ui::font(Role::BodyStrong));
    const int height = scaled(38);
    int x = 0;
    for (int i = 0; i < count(); ++i) {
        const int w = fm.horizontalAdvance(m_tabs.at(i).text);
        if (i == index) {
            const QRect box(x, 0, w, height);
            return layoutDirection() == Qt::RightToLeft ? QRect(width() - box.right() - 1, 0, w, height) : box;
        }
        x += w + gap::sections();
    }
    return {};
}

QSize Tabs::sizeHint() const
{
    const QRect last = count() > 0 ? tabRect(count() - 1) : QRect();
    const int width = layoutDirection() == Qt::RightToLeft ? this->width() - last.left() : last.right() + 1;
    return {width, scaled(38)};
}

int Tabs::tabAt(const QPoint& pos) const
{
    for (int i = 0; i < count(); ++i) {
        if (tabRect(i).contains(pos)) {
            return i;
        }
    }
    return -1;
}

void Tabs::updateFocusRect()
{
    setProperty("focusRect", tabRect(m_current).adjusted(-2, 4, 2, -4));
    setProperty("focusCorner", static_cast<qreal>(radius::xs));
}

void Tabs::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateFocusRect();
}

void Tabs::focusInEvent(QFocusEvent* event)
{
    QWidget::focusInEvent(event);
    updateFocusRect();
}

void Tabs::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens(this);
    QPainter p(this);
    p.fillRect(QRect(0, height() - 1, width(), 1), hairlineColor(this));
    const int hover = property("hoverTab").isValid() ? property("hoverTab").toInt() : m_hover;
    for (int i = 0; i < count(); ++i) {
        const Tab& tab = m_tabs.at(i);
        const QRect box = tabRect(i);
        const bool off = !tab.reason.isEmpty();
        const bool on = i == m_current;
        p.setOpacity(off ? 0.6 : 1.0);
        p.setFont(ui::font(on ? Role::BodyStrong : Role::Body));
        p.setPen(off ? t.faint : on || i == hover ? t.text : t.muted);
        p.drawText(box, Qt::AlignVCenter | Qt::AlignLeft, tab.text);
        p.setOpacity(1.0);
        if (on) {
            p.fillRect(QRect(box.left(), height() - 2, box.width(), 2), t.accentStrong);
        } else if (i == hover && !off) {
            p.fillRect(QRect(box.left(), height() - 2, box.width(), 2), t.track);
        }
    }
}

void Tabs::mouseMoveEvent(QMouseEvent* event)
{
    const int at = tabAt(event->pos());
    if (at != m_hover) {
        m_hover = at;
        update();
    }
}

void Tabs::leaveEvent(QEvent* /*event*/)
{
    m_hover = -1;
    update();
}

void Tabs::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        setCurrent(tabAt(event->pos()));
    }
}

void Tabs::keyPressEvent(QKeyEvent* event)
{
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    int step = 0;
    if (event->key() == Qt::Key_Right) {
        step = rtl ? -1 : 1;
    } else if (event->key() == Qt::Key_Left) {
        step = rtl ? 1 : -1;
    } else {
        QWidget::keyPressEvent(event);
        return;
    }
    for (int i = m_current + step; i >= 0 && i < count(); i += step) {
        if (m_tabs.at(i).reason.isEmpty()) {
            setCurrent(i);
            return;
        }
    }
}

bool Tabs::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        const auto* help = static_cast<QHelpEvent*>(event);
        const int at = tabAt(help->pos());
        if (at >= 0 && !m_tabs.at(at).reason.isEmpty()) {
            QToolTip::showText(help->globalPos(), m_tabs.at(at).reason, this, tabRect(at));
        } else {
            QToolTip::hideText();
            event->ignore();
        }
        return true;
    }
    return QWidget::event(event);
}

} // namespace tk::ui
