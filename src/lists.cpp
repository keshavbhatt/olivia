// SPDX-License-Identifier: MIT
#include "tk/ui/lists.h"

#include "paint.h"
#include "tk/ui/icons.h"
#include "tk/ui/progress.h"
#include "tk/ui/text.h"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

// The tile or thumbnail before a row's text.
class Tile : public QWidget
{
public:
    Tile(QString content, bool thumb, QWidget* parent)
        : QWidget(parent)
        , m_content(std::move(content))
        , m_thumb(thumb)
    {
        setFixedSize(scaled(36), scaled(thumb ? 44 : 36));
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    Tile(QIcon picture, QWidget* parent)
        : QWidget(parent)
        , m_picture(std::move(picture))
        , m_thumb(false)
    {
        setFixedSize(scaled(36), scaled(36));
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        if (!m_picture.isNull()) {
            // The picture is the whole tile, as it is: no fill behind it, faint when unusable.
            m_picture.paint(&p, rect(), Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
            return;
        }
        paint::fillRounded(&p, QRectF(rect()), m_thumb ? radius::xs : radius::control, m_thumb ? t.sunk : t.fill);
        const QColor fore = isEnabled() ? t.muted : t.faint;
        if (icons::exists(m_content)) {
            const int side = size::icon();
            p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                         icons::pixmap(m_content, fore, side, devicePixelRatioF()));
        } else {
            p.setFont(ui::font(Role::Label));
            p.setPen(fore);
            p.drawText(rect(), Qt::AlignCenter, m_content);
        }
    }

private:
    QString m_content;
    QIcon m_picture;
    bool m_thumb;
};

} // namespace

ListRow::ListRow(const QString& title, QWidget* parent)
    : QFrame(parent)
    , m_row(new QHBoxLayout(this))
    , m_text(new QVBoxLayout)
    , m_actions(new QHBoxLayout)
    , m_title(new ElidedLabel(title, this))
    , m_ring(new BusyRing(false, this))
    , m_meta(new NumberLabel({}, Role::Small, this))
    , m_amount(new NumberLabel({}, Role::Body, this))
{
    setObjectName(u"listRow"_s);
    m_row->setContentsMargins(pad::row(), scaled(8), pad::row(), scaled(8));
    m_row->setSpacing(gap::items());
    m_text->setSpacing(gap::tight());
    m_text->setContentsMargins(0, 0, 0, 0);
    m_actions->setSpacing(gap::small());
    m_actions->setContentsMargins(0, 0, 0, 0);
    setRole(m_title, Role::Body);
    m_title->setObjectName(u"rowTitle"_s);
    m_title->setMinimumWidth(m_title->fontMetrics().horizontalAdvance(u"mmmmm"_s));
    m_text->addWidget(m_title);
    m_row->addLayout(m_text, 1);
    setTone(m_meta, Tone::Muted);
    m_meta->setObjectName(u"rowMeta"_s);
    m_amount->setObjectName(u"rowAmount"_s);
    m_ring->hide();
    m_meta->hide();
    m_amount->hide();
    m_row->addWidget(m_ring);
    m_row->addWidget(m_meta);
    m_row->addWidget(m_amount);
    m_row->addLayout(m_actions);
    setAccessibleName(title);
}

ListRow::~ListRow() = default;

QSize ListRow::sizeHint() const
{
    return QFrame::sizeHint().expandedTo(QSize(0, size::row()));
}

QSize ListRow::minimumSizeHint() const
{
    return QFrame::minimumSizeHint().expandedTo(QSize(0, size::row()));
}

void ListRow::setTitle(const QString& title)
{
    m_title->setText(title);
    setAccessibleName(title);
}

QString ListRow::title() const
{
    return m_title->text();
}

void ListRow::setFileName(bool fileName)
{
    m_title->setElideMode(fileName ? Qt::ElideMiddle : Qt::ElideRight);
}

void ListRow::setTitleMark(QWidget* mark)
{
    if (m_titleLine == nullptr) {
        // The name takes only the room its words need, so the mark stands right after them.
        m_titleLine = new QHBoxLayout;
        m_titleLine->setContentsMargins(0, 0, 0, 0);
        m_titleLine->setSpacing(gap::related());
        m_text->removeWidget(m_title);
        m_text->insertLayout(0, m_titleLine);
        m_title->setSizePolicy(QSizePolicy::Preferred, m_title->sizePolicy().verticalPolicy());
        m_titleLine->addWidget(m_title);
        m_titleLine->addStretch(1);
    }
    if (m_mark != mark) {
        delete m_mark.data();
    }
    m_mark = mark;
    if (mark != nullptr) {
        mark->setParent(this);
        m_titleLine->insertWidget(1, mark, 0, Qt::AlignVCenter);
        mark->show();
    }
}

void ListRow::setLead(QWidget* lead)
{
    delete m_lead;
    m_lead = lead;
    m_row->insertWidget(m_grip != nullptr ? 1 : 0, lead, 0, Qt::AlignVCenter);
    restyle();
}

void ListRow::setLeadingIcon(const QString& icon)
{
    setLead(new Icon(icon, Tone::Muted, size::icon(), this));
}

void ListRow::setTile(const QString& iconOrLetters)
{
    setLead(new Tile(iconOrLetters, false, this));
}

void ListRow::setPicture(const QIcon& picture)
{
    setLead(new Tile(picture, this));
}

void ListRow::setThumb(const QString& icon)
{
    setLead(new Tile(icon, true, this));
}

void ListRow::setNote(const QString& note, State state, bool wraps)
{
    m_idleNote = note;
    m_noteState = state;
    m_noteWraps = wraps;
    // Words that change often, such as a download's progress, keep their label: a new one would
    // flash in before the layout places it, and the rows under it would jump.
    if (m_note != nullptr && !note.isEmpty() && (qobject_cast<ElidedLabel*>(m_note) == nullptr) == wraps) {
        if (m_note->text() != note) {
            m_note->setText(note);
        }
        setTone(m_note, stateTone(state));
        setAccessibleDescription(note);
        restyle();
        return;
    }
    delete m_note;
    m_note = nullptr;
    if (!note.isEmpty()) {
        if (wraps) {
            m_note = new QLabel(this);
            m_note->setTextFormat(Qt::PlainText);
            m_note->setText(note);
            m_note->setWordWrap(true);
        } else {
            m_note = new ElidedLabel(note, this);
        }
        m_note->setObjectName(u"rowNote"_s);
        setRole(m_note, Role::Small);
        setTone(m_note, stateTone(state));
        m_text->addWidget(m_note);
        setAccessibleDescription(note);
    }
    restyle();
}

void ListRow::setMeta(const QString& meta)
{
    m_meta->setText(meta);
    m_meta->setVisible(!meta.isEmpty());
}

void ListRow::setAmount(const QString& amount)
{
    m_amount->setText(amount);
    m_amount->setVisible(!amount.isEmpty());
}

void ListRow::setBadge(const QString& text, BadgeKind kind)
{
    if (m_badge == nullptr) {
        m_badge = new Badge(text, kind, this);
        m_row->insertWidget(m_row->indexOf(m_amount) + 1, m_badge);
    }
    m_badge->setText(text);
    m_badge->setKind(kind);
    m_badge->setVisible(!text.isEmpty());
}

void ListRow::addAction(QWidget* action)
{
    action->setParent(this);
    m_actions->addWidget(action);
}

void ListRow::setGrip(bool grip)
{
    if (grip && m_grip == nullptr) {
        auto* handle = new Icon(u"grip-vertical"_s, Tone::Faint, size::icon(), this);
        handle->setAttribute(Qt::WA_TransparentForMouseEvents, false);
        handle->setObjectName(u"rowGrip"_s);
        handle->setCursor(Qt::OpenHandCursor);
        handle->setToolTip(tr("Drag to reorder"));
        m_grip = handle;
        m_row->insertWidget(0, handle);
    } else if (!grip) {
        delete m_grip;
        m_grip = nullptr;
    }
}

QWidget* ListRow::gripHandle() const
{
    return m_grip;
}

void ListRow::setSelected(bool selected)
{
    m_selected = selected;
    restyle();
}

void ListRow::setBusy(const QString& words)
{
    const bool busy = !words.isEmpty();
    m_ring->setVisible(busy);
    const QString idle = m_idleNote;
    const State state = m_noteState;
    const bool wraps = m_noteWraps;
    if (busy) {
        setNote(words, State::Note, false);
        m_idleNote = idle;
        m_noteState = state;
        m_noteWraps = wraps;
    } else {
        setNote(idle, state, wraps);
    }
}

void ListRow::setUnavailable(const QString& reason)
{
    m_unavailable = !reason.isEmpty();
    setMeta(reason);
    restyle();
}

void ListRow::setClickable(bool clickable)
{
    m_clickable = clickable;
    setFocusPolicy(clickable ? Qt::StrongFocus : Qt::NoFocus);
}

void ListRow::setFilled(bool filled)
{
    m_filled = filled;
    update();
}

void ListRow::setFlush(bool flush)
{
    m_flush = flush;
    const int side = flush ? 0 : pad::row();
    const QMargins was = m_row->contentsMargins();
    m_row->setContentsMargins(side, was.top(), side, was.bottom());
    update();
}

void ListRow::restyle()
{
    const bool strong = m_selected || m_note != nullptr;
    setRole(m_title, strong ? Role::BodyStrong : Role::Body);
    setTone(m_title, m_unavailable ? Tone::Faint : Tone::Text);
    if (auto* icon = qobject_cast<Icon*>(m_lead)) {
        icon->setTone(m_unavailable ? Tone::Faint : m_selected ? Tone::Accent : Tone::Muted);
    } else if (m_lead != nullptr) {
        m_lead->setEnabled(!m_unavailable);
    }
    update();
}

void ListRow::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    const QString frozen = paint::forced(this);
    QPainter p(this);
    if (m_filled) {
        paint::fillRounded(&p, QRectF(rect()), radius::control, t.fill);
    }
    QColor back(Qt::transparent);
    if (m_selected) {
        back = t.accentSoft;
    } else if (m_unavailable) {
        back = Qt::transparent;
    } else if ((m_pressed && m_clickable) || frozen == u"pressed") {
        back = t.pressed;
    } else if ((m_hover && !m_flush) || frozen == u"hover") {
        back = t.hover;
    }
    paint::fillRounded(&p, QRectF(rect()), radius::control, back);
}

void ListRow::enterEvent(QEnterEvent* event)
{
    QFrame::enterEvent(event);
    m_hover = true;
    update();
}

void ListRow::leaveEvent(QEvent* event)
{
    QFrame::leaveEvent(event);
    m_hover = false;
    m_pressed = false;
    update();
}

void ListRow::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_clickable && !m_unavailable) {
        m_pressed = true;
        update();
    }
}

void ListRow::mouseReleaseEvent(QMouseEvent* event)
{
    const bool was = m_pressed;
    m_pressed = false;
    update();
    if (was && rect().contains(event->pos())) {
        Q_EMIT clicked();
    }
}

void ListRow::keyPressEvent(QKeyEvent* event)
{
    const bool acts = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter || event->key() == Qt::Key_Space;
    if (acts && m_clickable && !m_unavailable) {
        Q_EMIT clicked();
        return;
    }
    QFrame::keyPressEvent(event);
}

DetailList::DetailList(QWidget* parent)
    : QWidget(parent)
    , m_column(new QVBoxLayout(this))
{
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(0);
}

DetailList::~DetailList() = default;

int DetailList::addRow(const QString& name, const QString& value)
{
    m_column->addWidget(hairline(this));
    auto* line = new QWidget(this);
    auto* row = new QHBoxLayout(line);
    row->setContentsMargins(0, scaled(5), 0, scaled(5));
    row->setSpacing(gap::items());
    QLabel* key = label(name, Role::Small, Tone::Muted, line);
    key->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    row->addWidget(key);
    auto* shown = new ElidedLabel(value, line);
    setRole(shown, Role::Small);
    shown->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    shown->setAccessibleName(name);
    row->addWidget(shown, 1);
    m_column->addWidget(line);
    m_values << shown;
    return static_cast<int>(m_values.size()) - 1;
}

void DetailList::setValue(int row, const QString& value)
{
    if (row >= 0 && row < m_values.size()) {
        m_values.at(row)->setText(value);
    }
}

QString DetailList::value(int row) const
{
    return row >= 0 && row < m_values.size() ? m_values.at(row)->text() : QString();
}

void DetailList::clear()
{
    while (QLayoutItem* item = m_column->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    m_values.clear();
}

// ---- long lists ----

namespace {

// Rows kept made above and below the ones in sight, so a turn of the wheel or the Tab key finds them.
constexpr int kAround = 4;

} // namespace

LongList::LongList(std::function<QWidget*(int)> make, QWidget* parent)
    : QWidget(parent)
    , m_make(std::move(make))
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

LongList::~LongList() = default;

int LongList::step() const
{
    return m_rowHeight + gap::tight();
}

void LongList::setCount(int count)
{
    m_count = std::max(0, count);
    refresh();
}

void LongList::refresh()
{
    dropAll();
    measure();
    fill();
}

void LongList::dropAll()
{
    for (QWidget* row : std::as_const(m_rows)) {
        row->hide();
        row->deleteLater();
    }
    m_rows.clear();
}

void LongList::measure()
{
    m_rowHeight = 0;
    if (m_count > 0) {
        QWidget* first = m_make(0);
        first->setParent(this);
        first->ensurePolished();
        m_rowHeight = std::max(1, first->sizeHint().height());
        m_rows.insert(0, first);
        first->setGeometry(rowRect(0));
        first->show();
    }
    updateGeometry();
}

QRect LongList::rowRect(int index) const
{
    return {0, index * step(), width(), m_rowHeight};
}

QSize LongList::sizeHint() const
{
    return {0, m_count == 0 ? 0 : (m_count * step()) - gap::tight()};
}

void LongList::reveal(int index)
{
    if (m_area == nullptr || index < 0 || index >= m_count) {
        return;
    }
    const QRect wanted = rowRect(index).translated(mapTo(m_area->widget(), QPoint()));
    QScrollBar* bar = m_area->verticalScrollBar();
    const int room = m_area->viewport()->height();
    if (wanted.top() < bar->value()) {
        bar->setValue(wanted.top());
    } else if (wanted.bottom() >= bar->value() + room) {
        bar->setValue(wanted.bottom() + 1 - room);
    }
}

void LongList::attach()
{
    QScrollArea* area = nullptr;
    for (QWidget* up = parentWidget(); up != nullptr && area == nullptr; up = up->parentWidget()) {
        area = qobject_cast<QScrollArea*>(up);
    }
    if (area == m_area) {
        return;
    }
    if (m_area != nullptr) {
        m_area->viewport()->removeEventFilter(this);
        disconnect(m_area->verticalScrollBar(), nullptr, this, nullptr);
    }
    m_area = area;
    if (m_area != nullptr) {
        m_area->viewport()->installEventFilter(this);
        connect(m_area->verticalScrollBar(), &QScrollBar::valueChanged, this, &LongList::fill);
    }
}

void LongList::fill()
{
    if (m_filling || m_count == 0 || !isVisible()) {
        return;
    }
    const QScopedValueRollback filling(m_filling, true);
    int top = 0;
    int bottom = height();
    if (m_area != nullptr) {
        top = mapFrom(m_area->viewport(), QPoint()).y();
        bottom = top + m_area->viewport()->height();
    }
    const int first = std::clamp((top / step()) - kAround, 0, m_count - 1);
    const int last = std::clamp((bottom / step()) + kAround, 0, m_count - 1);
    bool changed = false;
    for (auto it = m_rows.begin(); it != m_rows.end();) {
        QWidget* row = it.value();
        // The row the keyboard is in stays, or the next key would go nowhere.
        if ((it.key() >= first && it.key() <= last) || row->isAncestorOf(focusWidget()) || row->hasFocus()) {
            ++it;
            continue;
        }
        row->hide();
        row->deleteLater();
        it = m_rows.erase(it);
        changed = true;
    }
    for (int i = first; i <= last; ++i) {
        if (!m_rows.contains(i)) {
            QWidget* row = m_make(i);
            row->setParent(this);
            m_rows.insert(i, row);
            row->setGeometry(rowRect(i));
            row->show();
            changed = true;
        }
    }
    if (changed) {
        chainFocus();
    }
}

// Rows are made in the order they come into sight; Tab still goes from top to bottom.
void LongList::chainFocus()
{
    QWidget* before = nullptr;
    for (QWidget* row : std::as_const(m_rows)) {
        QList<QWidget*> stops{row};
        stops += row->findChildren<QWidget*>();
        for (QWidget* stop : std::as_const(stops)) {
            if ((stop->focusPolicy() & Qt::TabFocus) != 0 && stop->focusProxy() == nullptr) {
                if (before != nullptr) {
                    setTabOrder(before, stop);
                }
                before = stop;
            }
        }
    }
}

void LongList::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    attach();
    fill();
}

void LongList::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    for (auto it = m_rows.cbegin(); it != m_rows.cend(); ++it) {
        it.value()->setGeometry(rowRect(it.key()));
    }
    fill();
}

void LongList::moveEvent(QMoveEvent* event)
{
    QWidget::moveEvent(event);
    fill();
}

void LongList::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange && m_count > 0) {
        QMetaObject::invokeMethod(this, &LongList::refresh, Qt::QueuedConnection);
    }
}

bool LongList::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Resize) {
        QMetaObject::invokeMethod(this, &LongList::fill, Qt::QueuedConnection);
    }
    return QWidget::eventFilter(watched, event);
}

QVBoxLayout* listColumn(QWidget* parent)
{
    auto* column = new QVBoxLayout(parent);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::tight());
    return column;
}

} // namespace tk::ui
