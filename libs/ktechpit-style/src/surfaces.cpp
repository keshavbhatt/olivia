// SPDX-License-Identifier: MIT
#include "tk/ui/surfaces.h"

#include "paint.h"
#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/progress.h"
#include "tk/ui/text.h"

#include <QAction>
#include <QFontInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

// ---- Card ----

IconTile::IconTile(const QString& icon, int side, bool brand, QWidget* parent)
    : QWidget(parent)
    , m_icon(icon)
    , m_brand(brand)
{
    setFixedSize(scaled(side), scaled(side));
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

IconTile::~IconTile() = default;

void IconTile::setIcon(const QString& icon)
{
    m_icon = icon;
    update();
}

void IconTile::setPicture(const QIcon& picture)
{
    m_picture = picture;
    update();
}

void IconTile::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    if (!m_picture.isNull()) {
        m_picture.paint(&p, rect());
        return;
    }
    const bool large = width() >= scaled(48);
    paint::fillRounded(&p, QRectF(rect()), large ? radius::card() : radius::control, m_brand ? t.accentStrong : t.fill);
    const int side = large ? size::iconLarge() : size::icon();
    p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                 icons::pixmap(m_icon, m_brand ? t.accentText : t.muted, side, devicePixelRatioF(), large ? 1.75 : 2.0));
}

Pane::Pane(QWidget* parent, Qt::Edges edges, bool panelColour)
    : QWidget(parent)
    , m_edges(edges)
    , m_panel(panelColour)
{}

Pane::~Pane() = default;

void Pane::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    if (m_panel) {
        p.fillRect(rect(), t.panel);
    }
    const QRect r = rect();
    const QColor line = hairlineColor(this);
    if (m_edges.testFlag(Qt::LeftEdge)) {
        p.fillRect(QRect(r.left(), r.top(), 1, r.height()), line);
    }
    if (m_edges.testFlag(Qt::RightEdge)) {
        p.fillRect(QRect(r.right(), r.top(), 1, r.height()), line);
    }
    if (m_edges.testFlag(Qt::TopEdge)) {
        p.fillRect(QRect(r.left(), r.top(), r.width(), 1), line);
    }
    if (m_edges.testFlag(Qt::BottomEdge)) {
        p.fillRect(QRect(r.left(), r.bottom(), r.width(), 1), line);
    }
}

namespace {

QWidget* markAndName(const QString& appName, IconTile* tile, QWidget* parent)
{
    auto* mark = new QWidget(parent);
    auto* row = new QHBoxLayout(mark);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::items());
    row->addWidget(tile);
    QLabel* name = label(appName, Role::Heading, Tone::Text, mark);
    row->addWidget(name);
    mark->setAccessibleName(appName);
    return mark;
}

} // namespace

QWidget* brandMark(const QString& appName, const QString& markIcon, QWidget* parent)
{
    return markAndName(appName, new IconTile(markIcon, 28, true), parent);
}

QWidget* brandMark(const QString& appName, const QIcon& picture, QWidget* parent)
{
    auto* tile = new IconTile({}, 28, true);
    tile->setPicture(picture);
    return markAndName(appName, tile, parent);
}

Card::Card(QWidget* parent)
    : QFrame(parent)
    , m_body(new QVBoxLayout(this))
{
    setObjectName(u"card"_s);
    m_body->setContentsMargins(pad::card(), pad::card(), pad::card(), pad::card());
    m_body->setSpacing(gap::groups());
}

Card::~Card() = default;

QPushButton* Card::setTitle(const QString& title, const QString& link)
{
    auto* row = new QHBoxLayout;
    row->setSpacing(gap::items());
    auto* heading = new ElidedLabel(title, this);
    setRole(heading, Role::Heading);
    row->addWidget(heading, 1);
    QPushButton* go = nullptr;
    if (!link.isEmpty()) {
        go = button(link, Kind::Link, Size::Default, {}, this);
        row->addWidget(go, 0, Qt::AlignBaseline);
    }
    m_body->insertLayout(0, row);
    setAccessibleName(title);
    return go;
}

void Card::setClickable(bool clickable)
{
    m_clickable = clickable;
    setFocusPolicy(clickable ? Qt::StrongFocus : Qt::NoFocus);
    setProperty("focusCorner", static_cast<qreal>(radius::card()));
    setProperty("focusRect", QVariant());
}

void Card::setChosen(bool chosen)
{
    m_chosen = chosen;
    update();
}

void Card::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    const QRectF box(rect());
    const bool hover = m_clickable && (m_hover || paint::forced(this) == u"hover");
    const bool stage = t.mood == Mood::Stage;
    const QColor back = hover ? mix(t.panel, t.text, stage && t.dark ? 0.07 : 0.04) : t.panel;
    paint::fillRounded(&p, box, radius::card(), back);
    if (m_chosen) {
        paint::strokeRounded(&p, box, radius::card(), t.accentStrong, 2.0);
    } else if (hover && !stage) {
        paint::strokeRounded(&p, box, radius::card(), t.track, 1.0);
    }
}

void Card::enterEvent(QEnterEvent* event)
{
    QFrame::enterEvent(event);
    m_hover = true;
    update();
}

void Card::leaveEvent(QEvent* event)
{
    QFrame::leaveEvent(event);
    m_hover = false;
    update();
}

void Card::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_clickable && event->button() == Qt::LeftButton && rect().contains(event->pos())) {
        Q_EMIT clicked();
    }
}

void Card::keyPressEvent(QKeyEvent* event)
{
    const bool acts = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space;
    if (m_clickable && acts) {
        Q_EMIT clicked();
        return;
    }
    QFrame::keyPressEvent(event);
}

Card* card(QWidget* parent)
{
    return new Card(parent);
}

Card* statCard(const QString& name, const QString& figure, const QString& context, bool attention, QWidget* parent)
{
    auto* c = new Card(parent);
    c->body()->setSpacing(gap::small());
    c->body()->addWidget(label(name, Role::Small, Tone::Muted, c));
    auto* number = label(figure, Role::Display, attention ? Tone::Danger : Tone::Text, c);
    number->setObjectName(u"statFigure"_s);
    c->body()->addWidget(number);
    auto* why = label(context, Role::Small, Tone::Muted, c);
    why->setWordWrap(true);
    c->body()->addWidget(why);
    c->setAccessibleName(name + u": "_s + figure);
    c->setAccessibleDescription(context);
    return c;
}

// ---- EmptyState ----

namespace {

class Disc : public QWidget
{
public:
    Disc(QString icon, EmptyKind kind, QWidget* parent)
        : QWidget(parent)
        , m_icon(std::move(icon))
        , m_kind(kind)
    {
        setFixedSize(scaled(64), scaled(64));
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        const QColor back = m_kind == EmptyKind::Good ? t.successSoft : m_kind == EmptyKind::Failed ? t.dangerSoft : t.fill;
        const QColor fore = m_kind == EmptyKind::Good ? t.success : m_kind == EmptyKind::Failed ? t.danger : t.muted;
        paint::fillRounded(&p, QRectF(rect()), width() / 2.0, back);
        const int side = size::iconLarge();
        p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                     icons::pixmap(m_icon, fore, side, devicePixelRatioF(), 1.75));
    }

private:
    QString m_icon;
    EmptyKind m_kind;
};

} // namespace

EmptyState::EmptyState(const QString& icon, const QString& title, const QString& text, EmptyKind kind, QWidget* parent)
    : QWidget(parent)
    , m_disc(new Disc(icon, kind, this))
    , m_title(label(title, Role::Heading, Tone::Text, this))
    , m_text(new Paragraph(text, this))
    , m_actions(new QWidget(this))
    , m_actionRow(new QHBoxLayout(m_actions))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(pad::page(), pad::page(), pad::page(), pad::page());
    column->setSpacing(gap::related());
    column->addStretch(1);
    column->addWidget(m_disc, 0, Qt::AlignHCenter);
    column->addSpacing(gap::related());
    m_title->setAlignment(Qt::AlignHCenter);
    m_title->setWordWrap(true);
    column->addWidget(m_title);
    setTone(m_text, Tone::Muted);
    m_text->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_text->setVisible(!text.isEmpty());
    column->addWidget(m_text);
    m_actionRow->setContentsMargins(0, gap::items(), 0, 0);
    m_actionRow->setSpacing(gap::related());
    m_actions->hide();
    column->addWidget(m_actions, 0, Qt::AlignHCenter);
    column->addStretch(1);
    setAccessibleName(title);
    setAccessibleDescription(text);
}

EmptyState::~EmptyState() = default;

void EmptyState::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    const int widest = 46 * m_text->fontMetrics().horizontalAdvance(u'0');
    const int room = width() - (2 * pad::page());
    const int side = std::max(0, (room - widest) / 2);
    if (m_text->contentsMargins().left() != side) {
        m_text->setContentsMargins(side, 0, side, 0);
    }
    // Buttons that do not fit side by side go one under the other.
    int across = 0;
    for (int i = 0; i < m_actionRow->count(); ++i) {
        across += m_actionRow->itemAt(i)->sizeHint().width() + (i > 0 ? m_actionRow->spacing() : 0);
    }
    const QBoxLayout::Direction wanted = across > room ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    if (m_actionRow->direction() != wanted) {
        m_actionRow->setDirection(wanted);
    }
}

void EmptyState::addAction(QPushButton* action)
{
    action->setParent(m_actions);
    m_actionRow->addWidget(action, 0, Qt::AlignHCenter);
    m_actions->show();
}

void EmptyState::setLoading(const QString& words)
{
    delete m_loading;
    m_loading = nullptr;
    const bool loading = !words.isEmpty();
    m_disc->setVisible(!loading);
    m_title->setVisible(!loading);
    m_text->setVisible(!loading && !m_text->paragraph().isEmpty());
    m_actions->setVisible(!loading && m_actionRow->count() > 0);
    if (loading) {
        m_loading = busyLine(words, true, this);
        static_cast<QVBoxLayout*>(layout())->insertWidget(1, m_loading, 0, Qt::AlignHCenter);
    }
}

// ---- Page, PageHead ----

Page::Page(QWidget* parent)
    : QWidget(parent)
    , m_body(new QVBoxLayout(this))
{
    m_body->setContentsMargins(pad::page(), pad::page(), pad::page(), pad::page());
    m_body->setSpacing(gap::sections());
}

Page::~Page() = default;

void Page::paintEvent(QPaintEvent* /*event*/)
{
    if (config().seeThroughPages) {
        return;
    }
    QPainter p(this);
    p.fillRect(rect(), tokens().bg);
    paintWash(&p, this);
}

PageHead::PageHead(const QString& title, QWidget* parent)
    : QWidget(parent)
    , m_row(new QHBoxLayout(this))
    , m_title(new ElidedLabel(title, this))
    , m_sub(label({}, Role::Body, Tone::Muted, this))
{
    m_row->setContentsMargins(0, 0, 0, 0);
    m_row->setSpacing(gap::items());
    auto* words = new QVBoxLayout;
    m_words = words;
    setRole(m_title, Role::Title);
    m_title->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
    m_title->setObjectName(u"pageTitle"_s);
    words->addWidget(m_title);
    m_sub->hide();
    words->addWidget(m_sub);
    m_row->addLayout(words, 1);
    fitTitle();
    connect(notifier(), &StyleNotifier::scaleChanged, this, &PageHead::fitTitle);
}

PageHead::~PageHead() = default;

void PageHead::fitTitle()
{
    // A title is one line, and stands closer to what is under it than lines of text do.
    // The role's font, not the label's: a page that is not in view gets its own only when it shows.
    const QFont font = ui::font(Role::Title);
    const int high = qRound(1.2 * QFontInfo(font).pixelSize());
    // The tails of its letters reach below that line, into the space before the words under it.
    const int tails = std::max(0, (QFontMetrics(font).height() - high + 1) / 2);
    if (m_title->minimumHeight() != high + tails) {
        m_title->setFixedHeight(high + tails);
        m_words->setSpacing(std::max(0, gap::tight() - tails));
    }
}

bool PageHead::event(QEvent* event)
{
    if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Polish) {
        fitTitle();
    }
    return QWidget::event(event);
}

void PageHead::setTitle(const QString& title)
{
    m_title->setText(title);
}

void PageHead::setSubtitle(const QString& subtitle)
{
    m_sub->setText(subtitle);
    m_sub->setVisible(!subtitle.isEmpty());
}

void PageHead::setBack(QPushButton* back)
{
    back->setParent(this);
    m_row->insertWidget(0, back);
}

void PageHead::addAction(QWidget* action)
{
    action->setParent(this);
    m_row->addWidget(action);
}

// ---- scrolling ----

namespace {

class MarginKeeper : public QObject
{
public:
    MarginKeeper(QScrollArea* area, QLayout* content, std::function<int()> margin)
        : QObject(area)
        , m_bar(area->verticalScrollBar())
        , m_content(content)
        , m_margin(std::move(margin))
    {
        m_bar->installEventFilter(this);
        connect(notifier(), &StyleNotifier::scaleChanged, this, [this] { fit(); });
        fit();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        // A scroll area shows and hides the bar's holder, not the bar alone, so any of these counts.
        if (event->type() == QEvent::Show || event->type() == QEvent::Hide || event->type() == QEvent::Resize) {
            fit();
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void fit()
    {
        const int bar = m_bar->isVisible() ? m_bar->sizeHint().width() : 0;
        QMargins margins = m_content->contentsMargins();
        const int right = std::max(0, m_margin() - bar);
        if (margins.right() != right) {
            margins.setRight(right);
            m_content->setContentsMargins(margins);
        }
    }

    QScrollBar* m_bar;
    QLayout* m_content;
    std::function<int()> m_margin;
};

} // namespace

void keepRightMargin(QScrollArea* area, QLayout* content, std::function<int()> margin)
{
    new MarginKeeper(area, content, std::move(margin));
}

// ---- ToolBar ----

QAction* action(const QString& icon, const QString& text, const QKeySequence& key, QObject* parent)
{
    auto* a = new QAction(icons::themed(icon, Tone::Muted), text, parent);
    a->setProperty("glyph", icon);
    a->setShortcut(key);
    return a;
}

ToolBar::ToolBar(QWidget* parent)
    : QWidget(parent)
    , m_row(new QHBoxLayout(this))
    , m_more(iconButton(u"ellipsis"_s, tr("More"), {}, Kind::Flat, Size::Default, this))
    , m_menu(new QMenu(this))
{
    setObjectName(u"toolBar"_s);
    m_row->setContentsMargins(scaled(16), 0, scaled(16), 0);
    m_row->setSpacing(gap::related());
    m_row->setSizeConstraint(QLayout::SetNoConstraint);
    setFixedHeight(scaled(52));
    m_more->setObjectName(u"toolBarMore"_s);
    m_more->setMenu(m_menu);
    m_more->setPopupMode(QToolButton::InstantPopup);
    m_more->hide();
    m_row->addWidget(m_more);
}

ToolBar::~ToolBar() = default;

QToolButton* ToolBar::addAction(QAction* action)
{
    QToolButton* b = iconButton(action->property("glyph").toString(), action->text(), {}, Kind::Flat, Size::Default, this);
    b->setToolTip(tipWithKey(action->text(), action->shortcut()));
    b->setEnabled(action->isEnabled());
    connect(b, &QToolButton::clicked, action, &QAction::trigger);
    connect(action, &QAction::enabledChanged, b, &QWidget::setEnabled);
    b->setVisible(action->isVisible());
    connect(action, &QAction::visibleChanged, this, [this, b, action] {
        b->setVisible(action->isVisible());
        fold();
    });
    QWidget::addAction(action);
    m_items.append({b, action, false, m_group});
    m_row->insertWidget(m_row->count() - 1, b);
    return b;
}

void ToolBar::addWidget(QWidget* widget)
{
    widget->setParent(this);
    m_items.append({widget, nullptr, false, m_group});
    m_row->insertWidget(m_row->count() - 1, widget);
}

void ToolBar::addSeparator()
{
    auto* holder = new QWidget(this);
    auto* box = new QHBoxLayout(holder);
    box->setContentsMargins(gap::small(), 0, gap::small(), 0);
    QFrame* line = hairline(holder, true);
    line->setFixedHeight(scaled(20));
    box->addWidget(line);
    m_items.append({holder, nullptr, true, m_group});
    m_row->insertWidget(m_row->count() - 1, holder);
    ++m_group;
}

void ToolBar::addStretch()
{
    m_row->insertStretch(m_row->count() - 1, 1);
    ++m_group;
}

QSize ToolBar::minimumSizeHint() const
{
    // What cannot go into the More menu must fit; the rest folds.
    const QMargins edge = m_row->contentsMargins();
    int width = edge.left() + edge.right() + m_more->sizeHint().width();
    for (const Item& item : m_items) {
        if (item.action == nullptr && !item.separator && !item.widget->isHidden()) {
            width += item.widget->sizeHint().width() + m_row->spacing();
        }
    }
    return {width, scaled(52)};
}

void ToolBar::fold()
{
    if (m_folding) {
        return;
    }
    m_folding = true;
    const auto wanted = [this](const QWidget* widget) {
        for (const Item& item : std::as_const(m_items)) {
            if (item.widget == widget && item.action != nullptr) {
                return item.action->isVisible();
            }
        }
        return true;
    };
    for (const QPointer<QWidget>& widget : std::as_const(m_folded)) {
        if (widget != nullptr && wanted(widget)) {
            widget->show();
        }
    }
    m_folded.clear();
    m_more->hide();
    m_menu->clear();
    const auto needed = [this] {
        int total = m_row->contentsMargins().left() + m_row->contentsMargins().right();
        int shown = 0;
        for (int i = 0; i < m_row->count(); ++i) {
            const QLayoutItem* item = m_row->itemAt(i);
            if (item->widget() != nullptr && !item->widget()->isHidden()) {
                total += item->widget()->sizeHint().width();
                ++shown;
            }
        }
        return total + (std::max(0, shown - 1) * m_row->spacing());
    };
    QList<QAction*> moved;
    for (int group = m_group; group >= 0 && needed() > width(); --group) {
        bool foldable = false;
        for (const Item& item : std::as_const(m_items)) {
            foldable = foldable || (item.group == group && item.action != nullptr && !item.widget->isHidden());
        }
        if (!foldable) {
            continue;
        }
        QList<QAction*> actions;
        for (const Item& item : std::as_const(m_items)) {
            if (item.group != group && !(item.separator && item.group == group - 1)) {
                continue;
            }
            if (item.widget->isHidden()) {
                continue; // hidden by the app: not ours to show again, nor to put in the menu
            }
            if (item.action != nullptr) {
                item.widget->hide();
                m_folded.append(item.widget);
                actions.append(item.action);
            } else if (item.separator) {
                item.widget->hide();
                m_folded.append(item.widget);
            }
        }
        moved = actions + moved;
    }
    m_more->setVisible(!moved.isEmpty());
    m_menu->addActions(moved);
    m_folding = false;
}

void ToolBar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    fold();
}

bool ToolBar::event(QEvent* event)
{
    if (event->type() == QEvent::LayoutRequest && !m_folding) {
        fold();
    }
    return QWidget::event(event);
}

void ToolBar::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    if (t.mood == Mood::Stage) {
        return;
    }
    QPainter p(this);
    p.fillRect(rect(), t.bar);
}

} // namespace tk::ui
