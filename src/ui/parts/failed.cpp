#include "ui/parts/failed.h"

#include "services/offline/connection.h"
#include "tk/ui/buttons.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/offline_parts.h"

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

QWidget* makeFailed(const Music& music, const QString& title, services::CatalogueError error,
                    const std::function<void()>& again)
{
    const bool off = music.connection.isTurnedOff();
    auto* failed =
        new tk::ui::EmptyState(u"wifi-off"_s, title,
                               off ? words("You are working offline.")
                               : error == services::CatalogueError::Offline
                                   ? words("The music service did not answer.")
                                   : words("The music service answered in a way Olivia cannot use."),
                               tk::ui::EmptyKind::Failed);
    QPushButton* button = tk::ui::button(off ? words("Go online") : words("Try again"), tk::ui::Kind::Primary,
                                         tk::ui::Size::Default, off ? u"wifi"_s : u"refresh-cw"_s);
    QObject::connect(button, &QPushButton::clicked, failed, [music, off, again] {
        if (off) {
            setWorksOffline(music, false);
        }
        again();
    });
    failed->addAction(button);
    return failed;
}

} // namespace olivia::ui
