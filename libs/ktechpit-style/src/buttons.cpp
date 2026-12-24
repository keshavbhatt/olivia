// SPDX-License-Identifier: MIT
#include "tk/ui/buttons.h"

#include "internal.h"
#include "tk/ui/overlays.h"
#include "tk/ui/text.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr int kFrameMs = 33;

QString kindName(Kind kind)
{
    switch (kind) {
    case Kind::Primary:
        return u"primary"_s;
    case Kind::Flat:
        return u"flat"_s;
    case Kind::Link:
        return u"link"_s;
    case Kind::Destructive:
        return u"danger"_s;
    case Kind::Default:
        break;
    }
    return u""_s;
}

void dress(QAbstractButton* button, Kind kind, Size size, const QString& icon)
{
    button->setProperty("kind", kindName(kind));
    button->setProperty("ksize", size == Size::Small ? u"sm"_s : size == Size::Large ? u"lg"_s : u""_s);
    button->setProperty("glyph", icon);
    const bool strong = kind == Kind::Primary || kind == Kind::Destructive;
    setRole(button, size == Size::Small ? (strong ? Role::Label : Role::Small) : strong ? Role::BodyStrong : Role::Body);
    button->setProperty("tone", QVariant());
    button->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    button->setCursor(Qt::ArrowCursor);
}

} // namespace

QString buttonText(QString text)
{
    return text.replace(u'&', u"&&"_s);
}

QString keyText(const QKeySequence& key)
{
    if (key.count() > 1) {
        QStringList presses;
        for (int i = 0; i < key.count(); ++i) {
            presses << keyText(QKeySequence(key[static_cast<uint>(i)]));
        }
        return presses.join(u' ' + QCoreApplication::translate("tk::ui", "then") + u' ');
    }
    QStringList parts = key.toString(QKeySequence::NativeText).split(u'+');
    for (QString& part : parts) {
        if (part == u"Return") {
            part = u"Enter"_s;
        } else if (part == u"Del") {
            part = u"Delete"_s;
        } else if (part == u"Ins") {
            part = u"Insert"_s;
        }
    }
    return parts.join(u'+');
}

QString tipWithKey(const QString& name, const QKeySequence& key)
{
    return plainTip(key.isEmpty() ? name : name + u" ("_s + keyText(key) + u')');
}

QList<QKeySequence> keySequences(const QString& keys)
{
    QList<QKeySequence> out;
    for (const QString& key : keys.split(QRegularExpression(u"[;|]"_s), Qt::SkipEmptyParts)) {
        out << QKeySequence::fromString(key, QKeySequence::PortableText);
    }
    return out;
}

QString keysInWords(const QString& keys)
{
    QStringList pairs;
    for (const QString& pair : keys.split(u';', Qt::SkipEmptyParts)) {
        QStringList either;
        for (const QString& key : pair.split(u'|', Qt::SkipEmptyParts)) {
            either << keyText(QKeySequence::fromString(key, QKeySequence::PortableText));
        }
        pairs << either.join(u' ' + QCoreApplication::translate("tk::ui", "or") + u' ');
    }
    return pairs.join(u", "_s);
}

QString tipWithKeys(const QString& name, const QString& keys)
{
    return plainTip(keys.isEmpty() ? name : name + u" ("_s + keysInWords(keys) + u')');
}

QPushButton* button(const QString& text, Kind kind, Size size, const QString& icon, QWidget* parent)
{
    auto* b = new QPushButton(buttonText(text), parent);
    b->setAutoDefault(false);
    dress(b, kind, size, icon);
    return b;
}

QToolButton* iconButton(const QString& icon, const QString& tooltip, const QKeySequence& key, Kind kind, Size size,
                        QWidget* parent)
{
    Q_ASSERT_X(!tooltip.isEmpty(), "tk::ui::iconButton", "an icon-only button needs a tooltip");
    auto* b = new QToolButton(parent);
    dress(b, kind, size, icon);
    b->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    b->setToolTip(tipWithKey(tooltip, key));
    b->setAccessibleName(tooltip);
    if (!key.isEmpty()) {
        b->setShortcut(key);
    }
    return b;
}

SplitButton splitButton(const QString& text, const QString& icon, const QString& moreTooltip, Kind kind, Size size,
                        QWidget* parent)
{
    auto* holder = new QWidget(parent);
    auto* row = new QHBoxLayout(holder);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(1);
    QPushButton* main = button(text, kind, size, icon, holder);
    main->setProperty("join", u"end"_s);
    QToolButton* more = iconButton(u"chevron-down"_s, moreTooltip, {}, kind, size, holder);
    more->setProperty("join", u"start"_s);
    more->setFixedWidth(scaled(size == Size::Small ? 22 : 28));
    auto* menu = new QMenu(more);
    QObject::connect(more, &QToolButton::clicked, more, [more, menu] { popUnder(menu, more); });
    row->addWidget(main);
    row->addWidget(more);
    holder->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    return {holder, main, more, menu};
}

void setButtonIcon(QAbstractButton* button, const QString& icon, std::optional<Tone> tone)
{
    button->setProperty("glyph", icon);
    button->setProperty("glyphTone", tone ? QVariant(static_cast<int>(*tone)) : QVariant());
    button->updateGeometry();
    button->update();
}

void setOpensMenu(QPushButton* button)
{
    button->setProperty("trail", u"chevron-down"_s);
    button->updateGeometry();
}

void setProMark(QAbstractButton* button, bool shown)
{
    button->setProperty("pro", shown);
    button->updateGeometry();
    button->update();
}

MainButton mainButton(const QString& text, QWidget* parent, Size size)
{
    MainButton main{button(text, Kind::Primary, size, {}, parent), new StatusLine(State::Note, {}, {}, parent)};
    main.button->setObjectName(u"mainButton"_s);
    main.reason->setObjectName(u"mainButtonReason"_s);
    main.reason->hide();
    return main;
}

void setUnavailable(const MainButton& main, const QString& reason)
{
    main.button->setEnabled(reason.isEmpty());
    main.button->setAccessibleDescription(reason);
    main.reason->setText(reason);
    main.reason->setVisible(!reason.isEmpty());
}

void setBusyWords(QAbstractButton* button, const QString& busyText)
{
    button->setProperty("busyWords", busyText);
    button->updateGeometry();
}

void setBusy(QAbstractButton* button, const QString& busyText)
{
    auto* timer = button->findChild<QTimer*>(u"busyTimer"_s, Qt::FindDirectChildrenOnly);
    const bool busy = !busyText.isEmpty();
    if (busy == button->property("busy").toBool()) {
        if (busy) {
            button->setText(buttonText(busyText));
        }
        return;
    }
    const int idleWidth = button->isVisible() ? button->width() : button->sizeHint().width();
    button->setProperty("busy", busy);
    button->setAttribute(Qt::WA_TransparentForMouseEvents, busy);
    if (busy) {
        button->setProperty("idleText", button->text());
        button->setMinimumWidth(idleWidth);
        button->setText(buttonText(busyText));
        button->setAccessibleDescription(busyText);
        if (timer == nullptr) {
            timer = new QTimer(button);
            timer->setObjectName(u"busyTimer"_s);
            timer->setInterval(kFrameMs);
            QObject::connect(timer, &QTimer::timeout, button, [button] { button->update(); });
            // The width kept from the idle label is in that label's font: take it again.
            QObject::connect(notifier(), &StyleNotifier::scaleChanged, timer, [button] {
                if (button->property("busy").toBool()) {
                    button->setProperty("busy", false);
                    const int idle = paint::buttonSize(button, button->property("idleText").toString()).width();
                    button->setProperty("busy", true);
                    button->setMinimumWidth(idle);
                }
            }, Qt::QueuedConnection);
        }
        if (!internal::isWaitStill()) {
            timer->start();
        }
    } else {
        button->setText(button->property("idleText").toString());
        button->setAccessibleDescription({});
        button->setMinimumWidth(0);
        if (timer != nullptr) {
            timer->stop();
        }
    }
    button->updateGeometry();
    button->update();
}

} // namespace tk::ui
