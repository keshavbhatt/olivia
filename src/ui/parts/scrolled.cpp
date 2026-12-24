#include "ui/parts/scrolled.h"

#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"

#include <QScrollArea>

namespace olivia::ui {

QScrollArea* scrolled(QWidget* page, QLayout* column)
{
    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(page);
    if (column != nullptr) {
        // The rows reach out by their own padding.
        tk::ui::keepRightMargin(area, column, [] { return tk::ui::pad::page() - tk::ui::gap::related(); });
    }
    return area;
}

} // namespace olivia::ui
