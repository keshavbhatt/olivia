// SPDX-License-Identifier: MIT
#include "paint.h"
#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QEvent>
#include <QPainter>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr qreal kFoldBelow = 1100.0;

class RailItem : public QAbstractButton
{
public:
    RailItem(QString icon, const QString& name, QWidget* parent)
        : QAbstractButton(parent)
        , m_icon(std::move(icon))
    {
        setObjectName(u"railItem"_s);
        setText(name);
        setAttribute(Qt::WA_Hover);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setFolded(bool folded)
    {
        m_folded = folded;
        updateGeometry();
        update();
    }

    void setCount(const QString& count)
    {
        m_count = count;
        update();
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        if (m_folded) {
            return {scaled(40), scaled(36)};
        }
        const int words = QFontMetrics(ui::font(Role::BodyStrong)).horizontalAdvance(text());
        const int count = m_count.isEmpty() ? 0 : gap::related() + Badge::sizeFor(m_count, BadgeKind::Count).width();
        return {(2 * scaled(10)) + size::iconNav() + gap::items() + words + count, scaled(36)};
    }
    [[nodiscard]] QSize minimumSizeHint() const override { return {scaled(40), scaled(36)}; }

protected:
    bool event(QEvent* event) override
    {
        if (event->type() == QEvent::HoverEnter || event->type() == QEvent::HoverLeave) {
            update();
        }
        return QAbstractButton::event(event);
    }

    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        const bool on = isChecked();
        const bool hover = underMouse() || paint::forced(this) == u"hover";
        const QRectF box(rect());
        if (on) {
            paint::fillRounded(&p, box, radius::control, t.accentSoft);
        } else if (isDown()) {
            paint::fillRounded(&p, box, radius::control, t.pressed);
        } else if (hover) {
            paint::fillRounded(&p, box, radius::control, t.hover);
        }
        const int icon = size::iconNav();
        const QColor glyph = on ? t.accent : hover ? t.text : t.muted;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        if (m_folded) {
            p.drawPixmap(QPointF((width() - icon) / 2.0, (height() - icon) / 2.0),
                         icons::pixmap(m_icon, glyph, icon, devicePixelRatioF()));
            return;
        }
        const int edge = scaled(10);
        const int iconX = rtl ? width() - edge - icon : edge;
        p.drawPixmap(QPointF(iconX, (height() - icon) / 2.0), icons::pixmap(m_icon, glyph, icon, devicePixelRatioF()));
        QRect words = rect().adjusted(edge + icon + gap::items(), 0, -edge, 0);
        if (rtl) {
            words = rect().adjusted(edge, 0, -(edge + icon + gap::items()), 0);
        }
        if (!m_count.isEmpty()) {
            const QSize pill = Badge::sizeFor(m_count, BadgeKind::Count);
            const int x = rtl ? words.left() : words.right() + 1 - pill.width();
            Badge::paint(&p, QRectF(x, (height() - pill.height()) / 2.0, pill.width(), pill.height()), m_count,
                         BadgeKind::Count);
            words.adjust(rtl ? pill.width() + gap::related() : 0, 0, rtl ? 0 : -(pill.width() + gap::related()), 0);
        }
        const QFont f = ui::font(on ? Role::BodyStrong : Role::Body);
        p.setFont(f);
        p.setPen(on || hover ? t.text : t.muted);
        p.drawText(words, static_cast<int>(Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft)),
                   QFontMetrics(f).elidedText(text(), Qt::ElideRight, words.width()));
    }

private:
    QString m_icon;
    QString m_count;
    bool m_folded = false;
};

class RailBrand : public QWidget
{
public:
    RailBrand(QString name, QString mark, QWidget* parent)
        : QWidget(parent)
        , m_name(std::move(name))
        , m_mark(std::move(mark))
    {
        setAccessibleName(m_name);
        // Named, so an app can give it an accent of its own (setScopedBrand).
        setObjectName(u"railBrand"_s);
    }

    void setFolded(bool folded)
    {
        m_folded = folded;
        update();
    }

    void setPicture(const QIcon& picture)
    {
        m_picture = picture;
        update();
    }

    [[nodiscard]] QSize sizeHint() const override { return {scaled(40), scaled(4 + 28 + 18)}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens(this);
        QPainter p(this);
        const int tile = scaled(28);
        const int x = m_folded ? scaled(6) : scaled(10);
        const QRectF box(x, scaled(4), tile, tile);
        if (!m_picture.isNull()) {
            // A picture has air of its own around it.
            m_picture.paint(&p, box.translated(-scaled(2), 0).toRect());
        } else {
            paint::fillRounded(&p, box, radius::control, t.accentStrong);
            const int icon = size::icon();
            p.drawPixmap(QPointF(box.center().x() - (icon / 2.0), box.center().y() - (icon / 2.0)),
                         icons::pixmap(m_mark, t.accentText, icon, devicePixelRatioF()));
        }
        if (m_folded) {
            return;
        }
        const QFont f = ui::font(Role::Heading);
        p.setFont(f);
        p.setPen(t.text);
        const int start = x + tile + gap::items() - (m_picture.isNull() ? 0 : scaled(2));
        const QRect words(start, scaled(4), width() - start, tile);
        p.drawText(words, Qt::AlignVCenter | Qt::AlignLeft, QFontMetrics(f).elidedText(m_name, Qt::ElideRight, words.width()));
    }

private:
    QString m_name;
    QString m_mark;
    QIcon m_picture;
    bool m_folded = false;
};

class Dot : public QWidget
{
public:
    Dot(bool isGood, QWidget* parent)
        : QWidget(parent)
        , m_isGood(isGood)
    {
        setFixedSize(7, 7);
        setProperty("kFixed", true);
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        paint::fillRounded(&p, QRectF(rect()), 3.5, m_isGood ? tokens().success : tokens().warning);
    }

private:
    bool m_isGood;
};

} // namespace

Rail::Rail(const QString& appName, const QString& markIcon, QWidget* parent)
    : QWidget(parent)
    , m_column(new QVBoxLayout(this))
    , m_places(new QButtonGroup(this))
    , m_brand(new RailBrand(appName, markIcon, this))
{
    setObjectName(u"rail"_s);
    m_places->setExclusive(true);
    m_column->setSpacing(gap::tight());
    m_column->addWidget(m_brand);
    connect(m_places, &QButtonGroup::idToggled, this, [this](int id, bool on) {
        if (on) {
            Q_EMIT currentChanged(id);
        }
    });
    connect(m_places, &QButtonGroup::idClicked, this, &Rail::placeClicked);
    applyFold();
}

Rail::~Rail() = default;

void Rail::setPicture(const QIcon& picture)
{
    static_cast<RailBrand*>(m_brand)->setPicture(picture);
}

QAbstractButton* Rail::addPlace(const QString& icon, const QString& name)
{
    auto* item = new RailItem(icon, name, this);
    item->setCheckable(true);
    const int index = static_cast<int>(m_places->buttons().size());
    QKeySequence key;
    if (index < 9) {
        key = QKeySequence(Qt::CTRL | static_cast<Qt::Key>(Qt::Key_1 + index));
        item->setShortcut(key);
    }
    item->setToolTip(tipWithKey(name, key));
    item->setAccessibleName(name);
    m_places->addButton(item, index);
    item->setChecked(index == 0);
    item->setFolded(m_folded);
    m_buttons.append(item);
    m_column->addWidget(item);
    return item;
}

QAbstractButton* Rail::addAction(const QString& icon, const QString& name)
{
    auto* item = new RailItem(icon, name, this);
    item->setToolTip(plainTip(name));
    item->setAccessibleName(name);
    item->setFolded(m_folded);
    m_buttons.append(item);
    m_column->addWidget(item);
    return item;
}

void Rail::addGap()
{
    m_column->addSpacing(gap::groups());
}

void Rail::addStretch()
{
    m_column->addStretch(1);
}

void Rail::setCount(QAbstractButton* place, const QString& count)
{
    static_cast<RailItem*>(place)->setCount(count);
}

void Rail::setStatus(const QString& name, const QString& line, bool well)
{
    delete m_status;
    m_status = new QWidget(this);
    auto* column = new QVBoxLayout(m_status);
    column->setContentsMargins(0, gap::related(), 0, 0);
    column->setSpacing(0);
    column->addWidget(hairline(m_status));
    auto* words = new QVBoxLayout;
    words->setContentsMargins(scaled(10), pad::row(), scaled(10), gap::small());
    words->setSpacing(gap::tight());
    auto* who = new ElidedLabel(name, m_status);
    setRole(who, Role::BodyStrong);
    words->addWidget(who);
    auto* where = new QHBoxLayout;
    where->setSpacing(scaled(6));
    where->addWidget(new Dot(well, m_status), 0, Qt::AlignVCenter);
    auto* said = new ElidedLabel(line, m_status);
    setRole(said, Role::Small);
    setTone(said, Tone::Muted);
    where->addWidget(said, 1);
    words->addLayout(where);
    column->addLayout(words);
    m_column->addWidget(m_status);
    m_status->setVisible(!m_folded);
}

void Rail::clearStatus()
{
    delete m_status;
    m_status = nullptr;
}

int Rail::current() const
{
    return m_places->checkedId();
}

void Rail::setCurrent(int index)
{
    if (QAbstractButton* place = m_places->button(index)) {
        place->setChecked(true);
    } else if (QAbstractButton* open = m_places->checkedButton()) {
        m_places->setExclusive(false);
        open->setChecked(false);
        m_places->setExclusive(true);
    }
}

void Rail::setFolded(bool folded)
{
    if (folded == m_folded) {
        return;
    }
    m_folded = folded;
    applyFold();
}

void Rail::setAutoFold(bool autoFold)
{
    m_autoFold = autoFold;
}

void Rail::applyFold()
{
    const int side = m_folded ? scaled(10) : scaled(12);
    m_column->setContentsMargins(side, scaled(16), side, scaled(12));
    setFixedWidth(m_folded ? size::railFolded() : size::railOpen());
    static_cast<RailBrand*>(m_brand)->setFolded(m_folded);
    for (QAbstractButton* item : std::as_const(m_buttons)) {
        static_cast<RailItem*>(item)->setFolded(m_folded);
    }
    if (m_status != nullptr) {
        m_status->setVisible(!m_folded);
    }
}

void Rail::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    window()->installEventFilter(this);
    if (m_autoFold) {
        setFolded(window()->width() < qRound(kFoldBelow * textScale()));
    }
}

void Rail::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fitBrand();
}

void Rail::fitBrand()
{
    // In a window too short for everything the mark goes before the places are cut.
    const int without = m_column->sizeHint().height() -
                        (m_brand->isHidden() ? 0 : m_brand->sizeHint().height() + m_column->spacing());
    m_brand->setVisible(without + m_brand->sizeHint().height() + m_column->spacing() <= height());
}

bool Rail::eventFilter(QObject* watched, QEvent* event)
{
    if (m_autoFold && event->type() == QEvent::Resize && watched == window()) {
        setFolded(window()->width() < qRound(kFoldBelow * textScale()));
    }
    return QWidget::eventFilter(watched, event);
}

void Rail::paintEvent(QPaintEvent* /*event*/)
{
    if (config().seeThroughPages) {
        return;
    }
    QPainter p(this);
    p.fillRect(rect(), tokens().bar);
}

} // namespace tk::ui
