// SPDX-License-Identifier: MIT
#include "tk/ui/fields.h"

#include "internal.h"
#include "paint.h"
#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/text.h"

#include <QAbstractItemView>
#include <QAbstractTextDocumentLayout>
#include <QComboBox>
#include <QGuiApplication>
#include <QWindow>
#include <QEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

int fieldPadX()
{
    return tokens().mood == Mood::Stage ? pad::control() : scaled(10);
}

void repolish(QWidget* widget)
{
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

// Places a leading icon and a trailing widget inside a line edit and keeps the text clear of both.
class Adornments : public QObject
{
public:
    explicit Adornments(QLineEdit* edit)
        : QObject(edit)
        , m_edit(edit)
    {
        setObjectName(u"adornments"_s);
        edit->installEventFilter(this);
        connect(notifier(), &StyleNotifier::scaleChanged, this, [this] { place(); }, Qt::QueuedConnection);
    }

    static Adornments* of(QLineEdit* edit)
    {
        auto* a = static_cast<Adornments*>(edit->findChild<QObject*>(u"adornments"_s, Qt::FindDirectChildrenOnly));
        return a != nullptr ? a : new Adornments(edit);
    }

    void setLead(QWidget* widget)
    {
        if (m_lead != nullptr && m_lead != widget) {
            delete m_lead;
        }
        m_lead = widget;
        if (widget != nullptr) {
            widget->setParent(m_edit);
            widget->setCursor(Qt::ArrowCursor);
            widget->show();
        }
        place();
    }

    void setTrail(QWidget* widget)
    {
        if (m_trail != nullptr && m_trail != widget) {
            m_trail->deleteLater();
        }
        m_trail = widget;
        if (widget != nullptr) {
            widget->setParent(m_edit);
            widget->setCursor(Qt::ArrowCursor);
            widget->show();
        }
        place();
    }

    void place()
    {
        const bool rtl = m_edit->layoutDirection() == Qt::RightToLeft;
        const int pad = fieldPadX();
        int start = 0;
        int end = 0;
        if (QWidget* lead = m_lead.data(); lead != nullptr) {
            const QSize s = lead->sizeHint().expandedTo(lead->minimumSize()).boundedTo(lead->maximumSize());
            const int inset = qobject_cast<Icon*>(lead) != nullptr ? pad : std::max(pad - scaled(4), 3);
            const int x = rtl ? m_edit->width() - inset - s.width() : inset;
            lead->setGeometry(x, (m_edit->height() - s.height()) / 2, s.width(), s.height());
            start = s.width() + gap::related() - (pad - inset);
        }
        if (QWidget* trail = m_trail.data(); trail != nullptr && !trail->isHidden()) {
            const QSize s = trail->sizeHint();
            const int inset = qobject_cast<QToolButton*>(trail) != nullptr ? std::max(pad - scaled(6), 3) : pad;
            const int x = rtl ? inset : m_edit->width() - inset - s.width();
            trail->setGeometry(x, (m_edit->height() - s.height()) / 2, s.width(), s.height());
            end = s.width() + gap::related() - (pad - inset);
        }
        m_edit->setTextMargins(rtl ? end : start, 0, rtl ? start : end, 0);
    }

protected:
    bool eventFilter(QObject* /*watched*/, QEvent* event) override
    {
        if (event->type() == QEvent::Resize || event->type() == QEvent::LayoutDirectionChange) {
            place();
        }
        return false;
    }

private:
    QLineEdit* m_edit;
    QPointer<QWidget> m_lead;
    QPointer<QWidget> m_trail;
};

// Grows a text area from 2 to 6 lines with its content.
void fitArea(QPlainTextEdit* area)
{
    const QFontMetrics fm(area->font());
    const int wanted = static_cast<int>(area->document()->size().height());
    const int lines = std::clamp(wanted, 2, 6);
    area->setVerticalScrollBarPolicy(wanted > 6 ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
    const int frame = (2 * scaled(7)) + 2 + qRound(2 * area->document()->documentMargin());
    area->setFixedHeight((lines * fm.lineSpacing()) + frame);
}

class IdleStart : public QObject
{
public:
    explicit IdleStart(QLineEdit* edit)
        : QObject(edit)
        , m_edit(edit)
    {
        edit->installEventFilter(this);
        connect(edit, &QLineEdit::textChanged, this, [this] { settle(); });
    }

    void settle()
    {
        if (m_edit->hasFocus() && !m_edit->isReadOnly()) {
            return;
        }
        m_edit->setCursorPosition(0);
        const QMargins margins = m_edit->textMargins();
        const int room = m_edit->contentsRect().width() - margins.left() - margins.right() - (2 * fieldPadX());
        const bool cut = m_edit->echoMode() == QLineEdit::Normal &&
                         m_edit->fontMetrics().horizontalAdvance(m_edit->text()) > room;
        m_edit->setToolTip(cut ? plainTip(m_edit->text()) : QString());
    }

protected:
    bool eventFilter(QObject* /*watched*/, QEvent* event) override
    {
        if (event->type() == QEvent::Resize) {
            settle();
        } else if (event->type() == QEvent::FocusOut) {
            // Queued: a field being deleted with the keyboard in it loses it halfway through, when
            // it is no longer a line edit; this filter goes with it, and so does the call.
            QMetaObject::invokeMethod(this, &IdleStart::settle, Qt::QueuedConnection);
        }
        return false;
    }

private:
    QLineEdit* m_edit;
};

} // namespace

// ---- Field ----

Field::Field(const QString& label, QWidget* control, QWidget* parent)
    : QWidget(parent)
    , m_label(tk::ui::label(label, Role::Small, Tone::Muted, this))
    , m_control(control)
    , m_help(tk::ui::label({}, Role::Small, Tone::Muted, this))
    , m_error(new StatusLine(State::Error, {}, {}, this))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::small());
    control->setParent(this);
    m_label->setBuddy(control);
    m_label->setVisible(!label.isEmpty());
    m_label->setObjectName(u"fieldLabel"_s);
    m_help->setObjectName(u"fieldHelp"_s);
    m_error->setObjectName(u"fieldError"_s);
    m_help->setWordWrap(true);
    m_help->hide();
    m_error->hide();
    control->setAccessibleName(label);
    column->addWidget(m_label);
    column->addWidget(control);
    column->addWidget(m_help);
    column->addWidget(m_error);
    if (auto* edit = lineEdit()) {
        showStartWhenIdle(edit);
        connect(edit, &QLineEdit::textEdited, this, [this] {
            if (hasError()) {
                setError({});
            }
        });
    }
}

Field::~Field() = default;

Field* Field::line(const QString& label, const QString& placeholder, QWidget* parent)
{
    auto* edit = new QLineEdit;
    edit->setPlaceholderText(placeholder);
    return new Field(label, edit, parent);
}

Field* Field::area(const QString& label, QWidget* parent)
{
    auto* area = new QPlainTextEdit;
    area->setTabChangesFocus(true);
    area->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QObject::connect(area->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, area,
                     [area] { fitArea(area); });
    QObject::connect(notifier(), &StyleNotifier::scaleChanged, area, [area] { fitArea(area); }, Qt::QueuedConnection);
    fitArea(area);
    return new Field(label, area, parent);
}

Field* Field::combo(const QString& label, const QStringList& choices, QWidget* parent)
{
    auto* box = new QComboBox;
    box->addItems(choices);
    styleComboPopup(box);
    fitToPanel(box);
    return new Field(label, box, parent);
}

QLineEdit* Field::lineEdit() const
{
    return qobject_cast<QLineEdit*>(m_control);
}

QPlainTextEdit* Field::textArea() const
{
    return qobject_cast<QPlainTextEdit*>(m_control);
}

QComboBox* Field::comboBox() const
{
    return qobject_cast<QComboBox*>(m_control);
}

void Field::describe()
{
    const QString error = m_error->text();
    m_help->setText(m_reason.isEmpty() ? m_helpText : m_reason);
    m_help->setVisible(error.isEmpty() && !m_help->text().isEmpty());
    m_error->setVisible(!error.isEmpty());
    m_control->setAccessibleDescription(!error.isEmpty() ? error : m_help->text());
}

void Field::setHelp(const QString& help)
{
    m_helpText = help;
    describe();
}

void Field::setError(const QString& error)
{
    m_error->setText(error);
    m_control->setProperty("state", error.isEmpty() ? QVariant() : QVariant(u"error"_s));
    repolish(m_control);
    describe();
}

bool Field::hasError() const
{
    return !m_error->text().isEmpty();
}

void Field::setUnavailable(const QString& reason)
{
    m_reason = reason;
    m_control->setEnabled(reason.isEmpty());
    describe();
}

void Field::setReadOnly(bool readOnly)
{
    if (auto* edit = lineEdit()) {
        edit->setReadOnly(readOnly);
        repolish(edit);
    } else if (auto* area = textArea()) {
        area->setReadOnly(readOnly);
    }
}

// ---- line edit helpers ----

void setLeadingIcon(QLineEdit* edit, const QString& icon)
{
    Adornments::of(edit)->setLead(new Icon(icon, Tone::Muted, size::icon(), edit));
}

void setLeadingWidget(QLineEdit* edit, QWidget* widget)
{
    Adornments::of(edit)->setLead(widget);
}

void setTrailingWidget(QLineEdit* edit, QWidget* widget)
{
    Adornments::of(edit)->setTrail(widget);
}

QToolButton* fieldButton(const QString& icon, const QString& tooltip, const QKeySequence& key)
{
    QToolButton* b = iconButton(icon, tooltip, {}, Kind::Flat, Size::Default);
    b->setProperty("ksize", u"field"_s);
    b->setToolTip(tipWithKey(tooltip, key));
    b->setFocusPolicy(Qt::TabFocus);
    return b;
}

void setUnit(QLineEdit* edit, const QString& unit)
{
    edit->setProperty("numeric", true);
    setRole(edit, Role::Body);
    auto* words = label(unit, Role::Body, Tone::Muted);
    words->setObjectName(u"fieldUnit"_s);
    words->setAttribute(Qt::WA_TransparentForMouseEvents);
    setTrailingWidget(edit, words);
}

void showStartWhenIdle(QLineEdit* edit)
{
    (new IdleStart(edit))->settle();
}

void addSearchIcon(QLineEdit* field)
{
    setLeadingIcon(field, u"search"_s);
}

QLineEdit* searchField(const QString& placeholder, const QKeySequence& key, QWidget* parent)
{
    auto* edit = new QLineEdit(parent);
    edit->setObjectName(u"searchField"_s);
    edit->setPlaceholderText(placeholder);
    edit->setAccessibleName(placeholder);
    edit->setAccessibleDescription(
        key.isEmpty() ? placeholder : placeholder + u" ("_s + key.toString(QKeySequence::NativeText) + u')');
    addSearchIcon(edit);
    const auto dress = [edit, key] {
        if (!edit->text().isEmpty()) {
            if (edit->findChild<QToolButton*>(u"searchClear"_s) != nullptr) {
                return;
            }
            QToolButton* clear =
                fieldButton(u"x"_s, QCoreApplication::translate("tk::ui", "Clear search"), QKeySequence(Qt::Key_Escape));
            clear->setObjectName(u"searchClear"_s);
            QObject::connect(clear, &QToolButton::clicked, edit, [edit] {
                edit->clear();
                edit->setFocus();
            });
            setTrailingWidget(edit, clear);
        } else if (!key.isEmpty()) {
            setTrailingWidget(edit, keyCaps(key.toString(QKeySequence::NativeText)));
        } else {
            setTrailingWidget(edit, nullptr);
        }
    };
    QObject::connect(edit, &QLineEdit::textChanged, edit, dress);
    dress();

    class EscClears : public QObject
    {
    public:
        using QObject::QObject;

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            auto* field = static_cast<QLineEdit*>(watched);
            const bool esc = (event->type() == QEvent::KeyPress || event->type() == QEvent::ShortcutOverride) &&
                             static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape && !field->text().isEmpty();
            if (!esc) {
                return false;
            }
            // Asked first whether a shortcut may have the key: no, the text goes first. Esc on an
            // empty field goes on to the window (a page's Back).
            if (event->type() == QEvent::ShortcutOverride) {
                event->accept();
                return true;
            }
            field->clear();
            return true;
        }
    };
    edit->installEventFilter(new EscClears(edit));
    return edit;
}

// ---- combo ----

namespace {

constexpr int kProMarkRole = Qt::UserRole + 4300;

class ComboDelegate : public QStyledItemDelegate
{
public:
    explicit ComboDelegate(QComboBox* combo)
        : QStyledItemDelegate(combo)
        , m_combo(combo)
    {}

    // QComboBox::insertSeparator marks its row this way. It is drawn as a menu's separator is:
    // a hairline in a short row, not a row of choice height left empty.
    [[nodiscard]] static bool isSeparator(const QModelIndex& index)
    {
        return index.data(Qt::AccessibleDescriptionRole).toString() == u"separator"_s;
    }

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& /*option*/, const QModelIndex& index) const override
    {
        if (isSeparator(index)) {
            return {0, 1 + (2 * gap::small())};
        }
        const QFontMetrics fm(ui::font(Role::BodyStrong));
        int width = (2 * pad::row()) + size::icon() + gap::items() +
                    fm.horizontalAdvance(index.data(Qt::DisplayRole).toString());
        if (index.data(kProMarkRole).toBool()) {
            width += gap::related() + paint::proSize().width();
        }
        return {width, size::control() + gap::tight()};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const Tokens& t = tokens();
        if (isSeparator(index)) {
            painter->fillRect(QRect(option.rect.left() + pad::row(), option.rect.center().y(),
                                    option.rect.width() - (2 * pad::row()), 1),
                              t.borderRaised);
            return;
        }
        const int half = gap::tight() / 2;
        const QRect row = option.rect.adjusted(0, half, 0, -(gap::tight() - half));
        const bool current = index.row() == m_combo->currentIndex();
        const bool enabled = option.state.testFlag(QStyle::State_Enabled);
        painter->save();
        if (enabled && (option.state.testFlag(QStyle::State_Selected) || option.state.testFlag(QStyle::State_MouseOver))) {
            paint::fillRounded(painter, row, radius::control, t.hover);
        }
        int left = row.left() + pad::row();
        if (current) {
            painter->drawPixmap(left, row.center().y() + 1 - (size::icon() / 2),
                                icons::pixmap(u"check"_s, t.accent, size::icon(), painter->device()->devicePixelRatioF()));
        }
        left += size::icon() + gap::items();
        painter->setFont(font(current ? Role::BodyStrong : Role::Body));
        painter->setPen(enabled ? t.text : t.faint);
        painter->drawText(QRect(left, row.top(), row.right() + 1 - pad::row() - left, row.height()),
                          Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, index.data(Qt::DisplayRole).toString());
        if (index.data(kProMarkRole).toBool()) {
            const QSize mark = paint::proSize();
            const int after = left + painter->fontMetrics().horizontalAdvance(index.data(Qt::DisplayRole).toString());
            paint::proMark(painter, QRectF(after + gap::related(), row.center().y() + 1 - (mark.height() / 2.0), mark.width(),
                                           mark.height()));
        }
        painter->restore();
    }

private:
    QComboBox* m_combo;
};

// The list's popup: at least as wide as its field and its longest choice, and floating on a
// shadow where the desktop can show one. Qt sizes and places the window for the list alone, so
// the shadow's room is added around that once it is known, and taken away again on hide.
class ListPopup : public QObject
{
public:
    ListPopup(QComboBox* combo, QWidget* popup)
        : QObject(combo)
        , m_combo(combo)
    {
        if (internal::liftPopup(popup)) {
            popup->setWindowFlag(Qt::FramelessWindowHint);
        } else {
            combo->view()->setProperty("square", true);
        }
        popup->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        auto* popup = static_cast<QWidget*>(watched);
        const QMargins shadow = internal::popupMargins(popup, paint::Lift::Floating);
        switch (event->type()) {
        case QEvent::Show: {
            const int rows = m_combo->view()->sizeHintForColumn(0) + (2 * scaled(4)) + 2;
            popup->setMinimumWidth(std::max(m_combo->width(), rows));
            const QRect list = popup->geometry();
            internal::shadowOnWayland(popup, shadow);
            anchorOnWayland(popup, shadow);
            popup->setMinimumWidth(list.width() + shadow.left() + shadow.right());
            popup->setContentsMargins(shadow);
            popup->setGeometry(list.marginsAdded(shadow));
            break;
        }
        case QEvent::Hide:
            popup->setContentsMargins(QMargins());
            popup->setMinimumWidth(0);
            break;
        case QEvent::Paint:
            if (!shadow.isNull()) {
                QPainter p(popup);
                paint::shadow(&p, QRectF(popup->rect().marginsRemoved(shadow)), radius::card(), paint::Lift::Floating);
            }
            break;
        case QEvent::MouseButtonPress:
            if (!shadow.isNull() &&
                !popup->rect().marginsRemoved(shadow).contains(static_cast<QMouseEvent*>(event)->position().toPoint())) {
                m_combo->hidePopup();
                return true;
            }
            break;
        default:
            break;
        }
        return false;
    }

private:
    // On Wayland the compositor places a drop-down's list from the field's rectangle and
    // ignores the window's position: under the field, or right above it when there is no room
    // below. The shadow is marked as not part of the list, so the list itself touches the field
    // either way.
    void anchorOnWayland(QWidget* popup, const QMargins& shadow) const
    {
        QWindow* handle = popup->windowHandle();
        if (handle == nullptr || shadow.isNull() || !QGuiApplication::platformName().startsWith(u"wayland")) {
            return;
        }
        handle->setProperty("_q_waylandPopupAnchorRect",
                            QRect(m_combo->mapTo(m_combo->window(), QPoint(0, 0)), m_combo->size()));
    }

    QComboBox* m_combo;
};

class CutChoice : public QObject
{
public:
    explicit CutChoice(QComboBox* combo)
        : QObject(combo)
        , m_combo(combo)
    {
        combo->installEventFilter(this);
        connect(combo, &QComboBox::currentTextChanged, this, [this] { settle(); });
        settle();
    }

    void settle()
    {
        const int room = m_combo->width() - (2 * fieldPadX()) - scaled(22);
        const bool cut = m_combo->fontMetrics().horizontalAdvance(m_combo->currentText()) > room;
        m_combo->setToolTip(cut ? plainTip(m_combo->currentText()) : QString());
    }

protected:
    bool eventFilter(QObject* /*watched*/, QEvent* event) override
    {
        if (event->type() == QEvent::Resize) {
            settle();
        }
        return false;
    }

private:
    QComboBox* m_combo;
};

} // namespace

void styleComboPopup(QComboBox* combo)
{
    combo->setItemDelegate(new ComboDelegate(combo));
    combo->view()->setMouseTracking(true);
    combo->view()->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    QWidget* popup = combo->view()->window();
    if (popup != nullptr && popup != combo->window()) {
        new ListPopup(combo, popup);
    }
}

void setProMark(QComboBox* list, int index, bool shown)
{
    list->setItemData(index, shown, kProMarkRole);
}

void fitToPanel(QComboBox* list)
{
    list->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    list->setMinimumContentsLength(6);
    list->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    new CutChoice(list);
}

} // namespace tk::ui
