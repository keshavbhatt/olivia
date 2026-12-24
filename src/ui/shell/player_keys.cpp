#include "ui/shell/player_keys.h"

#include "core/settings/settings.h"
#include "services/playback/playback.h"
#include "ui/music.h"

#include <QKeyEvent>

#include <chrono>

namespace olivia::ui {

bool pressPlayerKey(const Music& music, const QKeyEvent& event)
{
    constexpr int kLouder = 5;
    constexpr std::chrono::seconds kStep(5);
    if ((event.modifiers() & ~Qt::KeypadModifier) != Qt::NoModifier) {
        return false;
    }
    services::Playback& playback = music.playback;
    services::Player& player = playback.player();
    switch (event.key()) {
    case Qt::Key_Space:
        player.toggle();
        return true;
    case Qt::Key_S:
        playback.setShuffled(!playback.queue().isShuffled());
        return true;
    case Qt::Key_R:
        playback.setRepeating(!playback.isRepeating());
        return true;
    case Qt::Key_M:
        player.setMuted(!player.isMuted());
        return true;
    case Qt::Key_Right:
        player.seek(player.position() + kStep);
        return true;
    case Qt::Key_Left:
        player.seek(player.position() - kStep);
        return true;
    case Qt::Key_Up:
    case Qt::Key_Down:
        player.setVolume(player.volume() + (event.key() == Qt::Key_Up ? kLouder : -kLouder));
        music.settings.setVolume(player.volume());
        return true;
    default:
        return false;
    }
}

} // namespace olivia::ui
