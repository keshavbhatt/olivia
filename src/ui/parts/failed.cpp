#include "ui/parts/failed.h"

#include "tk/ui/buttons.h"
#include "tk/ui/surfaces.h"

#include <QCoreApplication>
#include <QPushButton>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Failed", text);
}

} // namespace

QWidget* makeFailed(const QString& title, services::CatalogueError error, const std::function<void()>& again)
{
    auto* failed =
        new tk::ui::EmptyState(u"wifi-off"_s, title,
                               error == services::CatalogueError::Offline
                                   ? words("The music service did not answer.")
                                   : words("The music service answered in a way Olivia cannot use."),
                               tk::ui::EmptyKind::Failed);
    QPushButton* button =
        tk::ui::button(words("Try again"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"refresh-cw"_s);
    QObject::connect(button, &QPushButton::clicked, failed, again);
    failed->addAction(button);
    return failed;
}

} // namespace olivia::ui
