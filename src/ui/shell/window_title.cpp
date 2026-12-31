#include "ui/shell/window_title.h"

#include "services/playback/playback.h"
#include "tk/ui/style.h"

#include <QGuiApplication>
#include <QWidget>

using namespace Qt::StringLiterals;

namespace olivia::ui {

void nameAfterSong(QWidget* window, const services::Playback& playback)
{
    const services::Player& player = playback.player();
    const auto name = [window, &player] {
        const core::Song& song = player.song();
        QStringList parts{song.title.simplified(), song.artistNames().simplified()};
        parts.removeAll(QString());
        window->setWindowTitle(parts.isEmpty() ? QGuiApplication::applicationDisplayName()
                                               : tk::ui::titleWithApp(parts.join(u" - "_s)));
    };
    QObject::connect(&player, &services::Player::songChanged, window, name);
    name();
}

} // namespace olivia::ui
