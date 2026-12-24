// SPDX-License-Identifier: MIT
#include "internal.h"

#include <QApplication>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QLayout>
#include <QWidget>

#include <cmath>

namespace tk::ui::internal {

namespace {

// A length made at one text scale, as it would have been made at another. Lengths that came from
// whole pixels times the scale, which is all of them in practice, come out exactly as a fresh
// build would give; 0 and 1 (no gap, a hairline) stay as they are.
int moved(int length, qreal from, qreal to)
{
    if (length < 2 || length >= QWIDGETSIZE_MAX) {
        return length;
    }
    const qreal exact = length / from;
    const qreal whole = std::round(exact);
    const qreal base = qRound(whole * from) == length ? whole : exact;
    return std::max(2, qRound(base * to));
}

QMargins moved(const QMargins& m, qreal from, qreal to)
{
    return {moved(m.left(), from, to), moved(m.top(), from, to), moved(m.right(), from, to), moved(m.bottom(), from, to)};
}

void rescale(QLayout* layout, qreal from, qreal to, bool plainMargins = false)
{
    if (!plainMargins) {
        layout->setContentsMargins(moved(layout->contentsMargins(), from, to));
    }
    if (auto* grid = qobject_cast<QGridLayout*>(layout)) {
        grid->setHorizontalSpacing(moved(grid->horizontalSpacing(), from, to));
        grid->setVerticalSpacing(moved(grid->verticalSpacing(), from, to));
        for (int i = 0; i < grid->columnCount(); ++i) {
            grid->setColumnMinimumWidth(i, moved(grid->columnMinimumWidth(i), from, to));
        }
        for (int i = 0; i < grid->rowCount(); ++i) {
            grid->setRowMinimumHeight(i, moved(grid->rowMinimumHeight(i), from, to));
        }
    } else if (auto* form = qobject_cast<QFormLayout*>(layout)) {
        form->setHorizontalSpacing(moved(form->horizontalSpacing(), from, to));
        form->setVerticalSpacing(moved(form->verticalSpacing(), from, to));
    } else if (layout->spacing() >= 0) {
        layout->setSpacing(moved(layout->spacing(), from, to));
    }
    for (int i = 0; i < layout->count(); ++i) {
        QLayoutItem* item = layout->itemAt(i);
        if (QLayout* inner = item->layout()) {
            rescale(inner, from, to);
        } else if (QSpacerItem* spacer = item->spacerItem()) {
            const QSize was = spacer->sizeHint();
            const QSize now(moved(was.width(), from, to), moved(was.height(), from, to));
            if (now != was) {
                const QSizePolicy policy = spacer->sizePolicy();
                spacer->changeSize(now.width(), now.height(), policy.horizontalPolicy(), policy.verticalPolicy());
            }
        }
    }
    layout->invalidate();
}

void rescale(QWidget* widget, qreal from, qreal to)
{
    // A window's own least size and a popup's room for its shadow are not text-sized, nor is a
    // part that says its size is in plain pixels.
    if (!widget->isWindow() && !widget->property("kFixed").toBool()) {
        const QSize least = widget->minimumSize();
        const QSize most = widget->maximumSize();
        widget->setMinimumSize(moved(least.width(), from, to), moved(least.height(), from, to));
        widget->setMaximumSize(moved(most.width(), from, to), moved(most.height(), from, to));
        const auto* frame = qobject_cast<const QFrame*>(widget);
        if (frame == nullptr || frame->frameWidth() == 0) {
            const QMargins inside = widget->contentsMargins();
            if (!inside.isNull()) {
                widget->setContentsMargins(moved(inside, from, to));
            }
        }
    }
    if (QLayout* layout = widget->layout()) {
        rescale(layout, from, to, widget->property("kFixed").toBool());
    }
    widget->updateGeometry();
}

} // namespace

void relayoutAll()
{
    const auto widgets = QApplication::allWidgets();
    // A part styled only when it is next measured would change its size after this pass.
    for (QWidget* widget : widgets) {
        widget->ensurePolished();
    }
    for (QWidget* widget : widgets) {
        if (QLayout* layout = widget->layout()) {
            layout->invalidate();
        }
        widget->updateGeometry();
    }
}

void rescaleLayouts(qreal from, qreal to)
{
    if (qFuzzyCompare(from, to) || from <= 0.0) {
        return;
    }
    const auto widgets = QApplication::allWidgets();
    for (QWidget* widget : widgets) {
        rescale(widget, from, to);
    }
}

} // namespace tk::ui::internal
