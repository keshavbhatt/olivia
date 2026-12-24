// SPDX-License-Identifier: MIT
#include "tk/ui/testing.h"

#include "tk/ui/ui.h"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QButtonGroup>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDialog> // ui_lint: dialog allowed: the guard that finds them
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMetaMethod>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QToolButton>

#include <cmath>

using namespace Qt::StringLiterals;

namespace tk::ui::testing {

namespace {

struct Listened : QObject
{
    using QObject::isSignalConnected;
};

bool listened(const QObject* object, const QMetaMethod& signal)
{
    return signal.isValid() && static_cast<const Listened*>(object)->isSignalConnected(signal);
}

bool doesSomething(const QAbstractButton* button)
{
    if (button->isCheckable()) {
        return true;
    }
    for (const QMetaMethod& signal :
         {QMetaMethod::fromSignal(&QAbstractButton::clicked), QMetaMethod::fromSignal(&QAbstractButton::pressed),
          QMetaMethod::fromSignal(&QAbstractButton::released), QMetaMethod::fromSignal(&QAbstractButton::toggled)}) {
        if (listened(button, signal)) {
            return true;
        }
    }
    if (const auto* push = qobject_cast<const QPushButton*>(button); push != nullptr && push->menu() != nullptr) {
        return true;
    }
    if (const auto* tool = qobject_cast<const QToolButton*>(button);
        tool != nullptr && (tool->menu() != nullptr || tool->defaultAction() != nullptr)) {
        return true;
    }
    if (const QButtonGroup* group = button->group()) {
        for (const QMetaMethod& signal :
             {QMetaMethod::fromSignal(&QButtonGroup::buttonClicked), QMetaMethod::fromSignal(&QButtonGroup::idClicked),
              QMetaMethod::fromSignal(&QButtonGroup::buttonToggled), QMetaMethod::fromSignal(&QButtonGroup::idToggled)}) {
            if (listened(group, signal)) {
                return true;
            }
        }
    }
    return false;
}

QString nameOf(const QWidget* widget)
{
    QString name;
    if (const auto* button = qobject_cast<const QAbstractButton*>(widget)) {
        name = button->text();
    } else if (const auto* words = qobject_cast<const QLabel*>(widget)) {
        name = words->text();
    }
    if (name.isEmpty()) {
        name = widget->accessibleName();
    }
    if (name.isEmpty()) {
        name = widget->toolTip();
    }
    if (name.isEmpty()) {
        name = widget->objectName();
    }
    return QString::fromLatin1(widget->metaObject()->className()) + u" \""_s + name.left(48) + u'"';
}

bool shown(const QWidget* widget, const QWidget* root)
{
    return widget->isVisibleTo(root) && !widget->visibleRegion().isEmpty();
}

// Parts that float over others by design, or belong to Qt's own controls.
bool floats(const QWidget* widget)
{
    static const QStringList names = {u"focusRing"_s, u"sheetScrim"_s, u"toastHost"_s, u"qt_scrollarea_viewport"_s,
                                      u"qt_scrollarea_hcontainer"_s, u"qt_scrollarea_vcontainer"_s};
    return names.contains(widget->objectName()) || qobject_cast<const QScrollBar*>(widget) != nullptr ||
           qobject_cast<const QMenu*>(widget) != nullptr || qobject_cast<const DropArea*>(widget) != nullptr ||
           widget->isWindow() || widget->property("floating").toBool();
}

bool ownsItsChildren(const QWidget* parent)
{
    return qobject_cast<const QLineEdit*>(parent) != nullptr || qobject_cast<const QComboBox*>(parent) != nullptr ||
           qobject_cast<const QAbstractItemView*>(parent) != nullptr ||
           qobject_cast<const QPlainTextEdit*>(parent) != nullptr || qobject_cast<const QMenu*>(parent) != nullptr ||
           parent->objectName() == u"qt_scrollarea_viewport";
}

QList<const QWidget*> under(const QWidget* root)
{
    QList<const QWidget*> all{root};
    const auto children = root->findChildren<QWidget*>();
    for (const QWidget* child : children) {
        all.append(child);
    }
    return all;
}

} // namespace

QStringList deadButtons(const QWidget* root)
{
    QStringList faults;
    const auto buttons = root->findChildren<QAbstractButton*>();
    for (const QAbstractButton* button : buttons) {
        if (!shown(button, root) || !button->isEnabled() || button->inherits("QLineEditIconButton")) {
            continue;
        }
        if (!doesSomething(button)) {
            faults << nameOf(button) + u" does nothing"_s;
        }
        if (button->text().isEmpty() && button->toolTip().isEmpty() && button->accessibleName().isEmpty()) {
            faults << nameOf(button) + u" has no words"_s;
        }
    }
    return faults;
}

QStringList iconButtonsWithoutTooltip(const QWidget* root)
{
    QStringList faults;
    const auto buttons = root->findChildren<QAbstractButton*>();
    for (const QAbstractButton* button : buttons) {
        const bool iconOnly = button->text().isEmpty() && (qobject_cast<const QToolButton*>(button) != nullptr ||
                                                           qobject_cast<const QPushButton*>(button) != nullptr);
        if (shown(button, root) && iconOnly && !button->inherits("QLineEditIconButton") &&
            (button->toolTip().isEmpty() || button->accessibleName().isEmpty())) {
            faults << nameOf(button) + u" has no tooltip or no accessible name"_s;
        }
    }
    return faults;
}

QStringList unnamedFields(const QWidget* root)
{
    QStringList faults;
    for (const QWidget* widget : under(root)) {
        const bool input = qobject_cast<const QLineEdit*>(widget) != nullptr ||
                           qobject_cast<const QPlainTextEdit*>(widget) != nullptr ||
                           qobject_cast<const QComboBox*>(widget) != nullptr ||
                           qobject_cast<const QAbstractSpinBox*>(widget) != nullptr;
        // The text part of a combo box or a number box speaks with the box's name.
        const QWidget* box = widget->parentWidget();
        const bool part = qobject_cast<const QComboBox*>(box) != nullptr ||
                          qobject_cast<const QAbstractSpinBox*>(box) != nullptr;
        if (!input || !shown(widget, root) || part) {
            continue;
        }
        if (widget->accessibleName().isEmpty()) {
            faults << nameOf(widget) + u" has no accessible name"_s;
        }
        const auto* field = qobject_cast<const Field*>(widget->parentWidget());
        if (field == nullptr) {
            continue;
        }
        const QString said = field->hasError() ? field->errorLine()->text()
                             : field->helpLabel()->isVisibleTo(field) ? field->helpLabel()->text() : QString();
        if (said != widget->accessibleDescription()) {
            faults << nameOf(widget) + u" does not describe itself with \""_s + said + u'"';
        }
    }
    return faults;
}

QStringList greyMainButtonsWithoutReason(const QWidget* root)
{
    QStringList faults;
    for (const QString& name : {u"mainButton"_s, u"footPrimary"_s}) {
        const auto buttons = root->findChildren<QPushButton*>(name);
        for (const QPushButton* button : buttons) {
            if (!shown(button, root) || button->isEnabled() || button->property("busy").toBool()) {
                continue;
            }
            if (button->accessibleDescription().isEmpty()) {
                faults << nameOf(button) + u" is grey without a reason"_s;
            }
        }
    }
    return faults;
}

QStringList clippedText(const QWidget* root)
{
    QStringList faults;
    for (const QWidget* widget : under(root)) {
        if (!shown(widget, root)) {
            continue;
        }
        if (const auto* elided = qobject_cast<const ElidedLabel*>(widget)) {
            if (elided->isCut() && elided->toolTip().isEmpty()) {
                faults << nameOf(widget) + u" is cut without a tooltip"_s;
            }
            continue;
        }
        if (const auto* words = qobject_cast<const QLabel*>(widget)) {
            if (words->text().isEmpty() || qobject_cast<const QAbstractItemView*>(words->parentWidget()) != nullptr) {
                continue;
            }
            const QRect room = words->contentsRect();
            if (words->wordWrap()) {
                const int need = words->heightForWidth(words->width());
                if (need > words->height() + 1) {
                    faults << nameOf(widget) + u" needs %1 px of height and has %2"_s.arg(need).arg(words->height());
                }
            } else if (words->sizeHint().width() > words->width() + 1 && room.width() > 0) {
                faults << nameOf(widget) + u" needs %1 px and has %2"_s.arg(words->sizeHint().width()).arg(words->width());
            }
            continue;
        }
        if (const auto* button = qobject_cast<const QAbstractButton*>(widget)) {
            // A rail item cuts its name by design and a switch wraps its label.
            if (!button->text().isEmpty() && button->sizeHint().width() > button->width() + 1 &&
                button->objectName() != u"railItem" && !button->hasHeightForWidth()) {
                faults << nameOf(widget) + u" needs %1 px and has %2"_s.arg(button->sizeHint().width()).arg(button->width());
            }
        }
    }
    return faults;
}

QStringList overlaps(const QWidget* root)
{
    QStringList faults;
    for (const QWidget* parent : under(root)) {
        if (!shown(parent, root) || ownsItsChildren(parent)) {
            continue;
        }
        QList<const QWidget*> parts;
        const auto children = parent->findChildren<QWidget*>(Qt::FindDirectChildrenOnly);
        for (const QWidget* child : children) {
            if (!child->isHidden() && !floats(child) && child->objectName() != u"shadowHost") {
                parts.append(child);
            }
        }
        const bool scrolls = qobject_cast<const QAbstractScrollArea*>(parent) != nullptr;
        for (qsizetype i = 0; i < parts.size(); ++i) {
            const QRect box = parts.at(i)->geometry();
            if (!scrolls && !parent->rect().adjusted(-1, -1, 1, 1).contains(box)) {
                faults << nameOf(parts.at(i)) + u" lies outside "_s + nameOf(parent);
            }
            for (qsizetype j = i + 1; j < parts.size(); ++j) {
                if (box.intersects(parts.at(j)->geometry())) {
                    faults << nameOf(parts.at(i)) + u" overlaps "_s + nameOf(parts.at(j));
                }
            }
        }
    }
    return faults;
}

QStringList touchingNeighbours(const QWidget* root)
{
    QStringList faults;
    for (const QWidget* parent : under(root)) {
        const auto rows = parent->findChildren<ListRow*>(Qt::FindDirectChildrenOnly);
        for (qsizetype i = 0; i + 1 < rows.size(); ++i) {
            const QRect upper = rows.at(i)->geometry();
            const QRect lower = rows.at(i + 1)->geometry();
            const bool stacked = upper.left() <= lower.right() && lower.left() <= upper.right();
            if (stacked && shown(rows.at(i), root) && shown(rows.at(i + 1), root) &&
                lower.top() - upper.bottom() - 1 < 1) {
                faults << nameOf(rows.at(i)) + u" touches "_s + nameOf(rows.at(i + 1));
            }
        }
    }
    return faults;
}

QStringList iconsOffTheFirstLine(const QWidget* root)
{
    QStringList faults;
    const auto check = [&faults, root](const QWidget* owner, const QWidget* mark, const QLabel* words) {
        if (!shown(owner, root) || mark == nullptr || !shown(mark, root) || words->text().isEmpty()) {
            return;
        }
        const QMargins margins = words->contentsMargins();
        const qreal firstLine = words->mapTo(owner, QPoint(0, margins.top())).y() + (words->fontMetrics().height() / 2.0);
        const qreal middle = mark->mapTo(owner, QPoint(0, 0)).y() + (mark->height() / 2.0);
        if (std::abs(firstLine - middle) > 1.5) {
            faults << nameOf(owner) + u": the icon is %1 px off its first line"_s.arg(firstLine - middle);
        }
        const int iconWidth = mark->sizeHint().width();
        const int iconRight = mark->mapTo(owner, QPoint(0, 0)).x() + ((mark->width() + iconWidth) / 2);
        const int apart = owner->layoutDirection() == Qt::RightToLeft ? 6 : words->mapTo(owner, QPoint(0, 0)).x() - iconRight;
        if (apart < 6) {
            faults << nameOf(owner) + u": the icon is %1 px from its words"_s.arg(apart);
        }
    };
    const auto lines = root->findChildren<StatusLine*>();
    for (const StatusLine* line : lines) {
        check(line, line->mark(), line->words());
    }
    const auto notes = root->findChildren<NoteBox*>();
    for (const NoteBox* note : notes) {
        check(note, note->mark(), note->words());
    }
    return faults;
}

QStringList overflowWithoutBar(const QWidget* root)
{
    QStringList faults;
    const auto areas = root->findChildren<QScrollArea*>();
    for (const QScrollArea* area : areas) {
        if (!shown(area, root) || area->widget() == nullptr) {
            continue;
        }
        const bool taller = area->widget()->height() > area->viewport()->height() + 1;
        if (taller && !area->verticalScrollBar()->isVisible()) {
            faults << nameOf(area) + u" in "_s + nameOf(area->parentWidget()) +
                          u" holds %1 px in %2 and has no scroll bar"_s.arg(area->widget()->height())
                              .arg(area->viewport()->height());
        }
    }
    return faults;
}

QStringList overlaysWithoutClose(const QWidget* root)
{
    QStringList faults;
    const auto named = [](const QAbstractButton* button) {
        return button != nullptr && !button->isHidden() && !button->accessibleName().isEmpty() &&
               !button->toolTip().isEmpty();
    };
    const auto sheets = root->findChildren<Sheet*>();
    for (const Sheet* sheet : sheets) {
        if (shown(sheet, root) && !named(sheet->closeButton())) {
            faults << nameOf(sheet) + u" has no Close button with a name"_s;
        }
    }
    const auto toasts = root->findChildren<Toast*>();
    for (const Toast* toast : toasts) {
        if (shown(toast, root) && !named(toast->dismissButton())) {
            faults << nameOf(toast) + u" has no dismiss button with a name"_s;
        }
    }
    return faults;
}

QStringList dialogWindows()
{
    QStringList faults;
    const auto windows = QApplication::topLevelWidgets();
    for (const QWidget* window : windows) {
        const bool systems = window->inherits("QFileDialog") || window->inherits("QPrintDialog") ||
                             window->inherits("QPrintPreviewDialog") || window->inherits("QPageSetupDialog");
        if (qobject_cast<const QDialog*>(window) != nullptr && !systems && // ui_lint: dialog allowed: the guard
            window->isVisible()) {
            faults << nameOf(window) + u" is a dialog window: use a sheet"_s;
        }
    }
    return faults;
}

QStringList scrollBarsOffTheEdge(const QWidget* root)
{
    QStringList faults;
    const auto bars = root->findChildren<QScrollBar*>();
    for (const QScrollBar* bar : bars) {
        if (!shown(bar, root) || bar->maximum() <= bar->minimum()) {
            continue;
        }
        QStyleOptionSlider opt;
        opt.initFrom(bar);
        opt.subControls = QStyle::SC_All;
        opt.orientation = bar->orientation();
        opt.minimum = bar->minimum();
        opt.maximum = bar->maximum();
        opt.sliderPosition = bar->sliderPosition();
        opt.sliderValue = bar->value();
        opt.singleStep = bar->singleStep();
        opt.pageStep = bar->pageStep();
        opt.upsideDown = bar->invertedAppearance();
        if (bar->orientation() == Qt::Horizontal) {
            opt.state |= QStyle::State_Horizontal;
        }
        const QRect handle = bar->style()->subControlRect(QStyle::CC_ScrollBar, &opt, QStyle::SC_ScrollBarSlider, bar);
        const bool vertical = bar->orientation() == Qt::Vertical;
        const int across = vertical ? bar->width() : bar->height();
        for (int i = 0; i < across; ++i) {
            const QPoint at = vertical ? QPoint(i, handle.center().y()) : QPoint(handle.center().x(), i);
            if (bar->style()->hitTestComplexControl(QStyle::CC_ScrollBar, &opt, at, bar) != QStyle::SC_ScrollBarSlider) {
                faults << nameOf(bar) + u" in "_s + nameOf(bar->parentWidget()) +
                              u": the handle cannot be grabbed %1 px from the side"_s.arg(i);
                break;
            }
        }
        const QWidget* window = bar->window();
        const QRect box(bar->mapTo(window, QPoint(0, 0)), bar->size());
        const int shortBy = vertical ? (bar->layoutDirection() == Qt::RightToLeft ? box.left() : window->width() - 1 - box.right())
                                     : window->height() - 1 - box.bottom();
        if (shortBy > 0 && shortBy <= 6) {
            faults << nameOf(bar) + u" in "_s + nameOf(bar->parentWidget()) +
                          u" stops %1 px short of the window's edge"_s.arg(shortBy);
        }
    }
    return faults;
}

QStringList allFaults(const QWidget* root)
{
    QStringList faults;
    const auto add = [&faults](const QString& guard, const QStringList& found) {
        for (const QString& fault : found) {
            faults << guard + u": "_s + fault;
        }
    };
    add(u"deadButtons"_s, deadButtons(root));
    add(u"iconButtonsWithoutTooltip"_s, iconButtonsWithoutTooltip(root));
    add(u"unnamedFields"_s, unnamedFields(root));
    add(u"greyMainButtonsWithoutReason"_s, greyMainButtonsWithoutReason(root));
    add(u"clippedText"_s, clippedText(root));
    add(u"overlaps"_s, overlaps(root));
    add(u"touchingNeighbours"_s, touchingNeighbours(root));
    add(u"iconsOffTheFirstLine"_s, iconsOffTheFirstLine(root));
    add(u"overflowWithoutBar"_s, overflowWithoutBar(root));
    add(u"overlaysWithoutClose"_s, overlaysWithoutClose(root));
    add(u"dialogWindows"_s, dialogWindows());
    add(u"scrollBarsOffTheEdge"_s, scrollBarsOffTheEdge(root));
    return faults;
}

} // namespace tk::ui::testing
