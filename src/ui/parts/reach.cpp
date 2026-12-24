#include "ui/parts/reach.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QButtonGroup>
#include <QComboBox>
#include <QLineEdit>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

QString nameOf(const QWidget* widget)
{
    if (!widget->accessibleName().isEmpty()) {
        return widget->accessibleName();
    }
    if (const auto* button = qobject_cast<const QAbstractButton*>(widget)) {
        return button->text();
    }
    if (const auto* field = qobject_cast<const QLineEdit*>(widget)) {
        return field->placeholderText();
    }
    return {};
}

/// One of a group is reached with Tab, and the others from it with the arrow keys.
bool isOneOfMany(const QWidget* widget)
{
    const auto* button = qobject_cast<const QAbstractButton*>(widget);
    return button != nullptr && button->group() != nullptr && button->group()->exclusive();
}

bool isControl(const QWidget* widget)
{
    return qobject_cast<const QAbstractButton*>(widget) != nullptr ||
           qobject_cast<const QComboBox*>(widget) != nullptr ||
           qobject_cast<const QLineEdit*>(widget) != nullptr ||
           (qobject_cast<const QAbstractSlider*>(widget) != nullptr && !widget->inherits("QScrollBar"));
}

} // namespace

QStringList outOfReach(const QWidget* root)
{
    QStringList found;
    const QList<QWidget*> all = root->findChildren<QWidget*>();
    for (const QWidget* one : all) {
        if (!isControl(one) || !one->isVisible() || !one->isEnabled()) {
            continue;
        }
        const QString who = QString::fromLatin1(one->metaObject()->className()) + u' ' + one->objectName() +
                            u" \"" + nameOf(one) + u"\" in " + one->parentWidget()->objectName();
        if (nameOf(one).isEmpty()) {
            found.append(u"noName: "_s + who);
        }
        if ((one->focusPolicy() & Qt::TabFocus) == 0 && !isOneOfMany(one)) {
            found.append(u"noTab: "_s + who);
        }
    }
    return found;
}

} // namespace olivia::ui
