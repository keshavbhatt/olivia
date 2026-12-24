// SPDX-License-Identifier: MIT
#pragma once

#include <QList>
#include <QString>

class QWidget;

namespace gallery {

struct Section
{
    QString id;
    QString title;
    QString why;
    QWidget* body;
};

/// Every part in every state, in the order a designer reads them.
[[nodiscard]] QList<Section> buildSections(QWidget* parent);

/// The real overlays, opened over `window`: "sheet", "form", "confirm", "toast", "menu".
void openOverlay(QWidget* window, const QString& which);

} // namespace gallery
