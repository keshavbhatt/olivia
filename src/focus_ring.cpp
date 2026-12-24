// SPDX-License-Identifier: MIT
#include "internal.h"
#include "paint.h"
#include "tk/ui/style.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QStyle>
#include <QStyleOptionButton>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr int kOffset = 2;
constexpr int kWidth = 2;
constexpr int kReach = kOffset + kWidth;

// The 2 px ring drawn 2 px outside a part that took the focus from the keyboard. It is a child
// of the part's window (or of the part's parent when pinned), so the part itself never changes
// size and a scrolling parent does not clip the ring.
class FocusRing : public QWidget
{
public:
    explicit FocusRing(QWidget* parent)
        : QWidget(parent)
    {
        setObjectName(u"focusRing"_s);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        hide();
    }

    void setTarget(QWidget* target, bool pinned)
    {
        release();
        m_target = target;
        m_pinned = pinned;
        if (target == nullptr) {
            hide();
            return;
        }
        for (QWidget* w = target; w != nullptr && w != parentWidget(); w = w->parentWidget()) {
            w->installEventFilter(this);
            m_watched.append(w);
        }
        place();
    }

protected:
    bool eventFilter(QObject* /*watched*/, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::Move:
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::DynamicPropertyChange:
            QMetaObject::invokeMethod(this, [this] { place(); }, Qt::QueuedConnection);
            break;
        default:
            break;
        }
        return false;
    }

    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        paint::strokeRounded(&p, QRectF(rect()), m_corner + kReach, tokens().focus, kWidth);
    }

private:
    void release()
    {
        for (const QPointer<QWidget>& w : std::as_const(m_watched)) {
            if (w) {
                w->removeEventFilter(this);
            }
        }
        m_watched.clear();
    }

    void place()
    {
        QWidget* target = m_target;
        if (target == nullptr || parentWidget() == nullptr || !target->isVisibleTo(parentWidget())) {
            hide();
            return;
        }
        QRect box = target->rect();
        m_corner = radius::control;
        const QVariant own = target->property("focusRect");
        if (own.isValid()) {
            box = own.toRect();
            m_corner = target->property("focusCorner").toReal();
        } else if (qobject_cast<QCheckBox*>(target) != nullptr || qobject_cast<QRadioButton*>(target) != nullptr) {
            const bool radio = qobject_cast<QRadioButton*>(target) != nullptr;
            QStyleOptionButton option;
            option.initFrom(target);
            box = target->style()->subElementRect(radio ? QStyle::SE_RadioButtonIndicator : QStyle::SE_CheckBoxIndicator,
                                                  &option, target);
            m_corner = radio ? box.height() / 2.0 : radius::xs;
        } else if (qobject_cast<QPushButton*>(target) != nullptr || qobject_cast<QToolButton*>(target) != nullptr) {
            m_corner = target->property("kind").toString() == u"link" ? radius::xs : radius::button(box.height());
        }
        if (!m_pinned && target->visibleRegion().boundingRect() != target->rect()) {
            hide();
            return;
        }
        const QRect placed(target->mapTo(parentWidget(), box.topLeft()), box.size());
        setGeometry(placed.adjusted(-kReach, -kReach, kReach, kReach));
        show();
        raise();
        update();
    }

    QPointer<QWidget> m_target;
    QList<QPointer<QWidget>> m_watched;
    qreal m_corner = radius::control;
    bool m_pinned = false;
};

bool takesRing(const QWidget* widget)
{
    if (widget == nullptr || !showsFocusRing(widget)) {
        return false;
    }
    return qobject_cast<const QLineEdit*>(widget) == nullptr && qobject_cast<const QComboBox*>(widget) == nullptr &&
           qobject_cast<const QAbstractScrollArea*>(widget) == nullptr && qobject_cast<const QMenu*>(widget) == nullptr &&
           !widget->property("noFocusRing").toBool();
}

} // namespace

namespace {

// Keeps a pinned ring in the parent its part is in, which may be given after the pin.
class Pin : public QObject
{
public:
    explicit Pin(QWidget* widget)
        : QObject(widget)
        , m_widget(widget)
    {
        widget->installEventFilter(this);
        adopt();
    }
    ~Pin() override { delete m_ring; }

protected:
    bool eventFilter(QObject* /*watched*/, QEvent* event) override
    {
        // Not now: the parent is in the middle of showing or re-parenting its children.
        if (event->type() == QEvent::ParentChange || event->type() == QEvent::Show ||
            event->type() == QEvent::ShowToParent) {
            QMetaObject::invokeMethod(this, [this] { adopt(); }, Qt::QueuedConnection);
        }
        return false;
    }

private:
    void adopt()
    {
        QWidget* parent = m_widget->parentWidget();
        while (parent != nullptr && !parent->isWindow() && parent->parentWidget() != nullptr &&
               parent->parentWidget()->objectName() != u"qt_scrollarea_viewport") {
            parent = parent->parentWidget();
        }
        FocusRing* current = m_ring.data();
        if (parent == nullptr || (current != nullptr && current->parentWidget() == parent)) {
            return;
        }
        delete current;
        current = new FocusRing(parent);
        m_ring = current;
        current->setTarget(m_widget, true);
    }

    QWidget* m_widget;
    QPointer<FocusRing> m_ring;
};

} // namespace

void pinFocusRing(QWidget* widget)
{
    new Pin(widget);
}

namespace internal {

void installFocusRing(QApplication& app)
{
    QObject::connect(&app, &QApplication::focusChanged, &app, [](QWidget* /*old*/, QWidget* now) {
        static QPointer<FocusRing> ring;
        FocusRing* current = ring.data();
        if (!takesRing(now)) {
            if (current) {
                current->setTarget(nullptr, false);
            }
            return;
        }
        QWidget* window = now->window();
        if (!current || current->parentWidget() != window) {
            delete current;
            current = new FocusRing(window);
            ring = current;
        }
        current->setTarget(now, false);
    });
}

} // namespace internal

} // namespace tk::ui
