#include "ui/parts/song_state.h"

#include "services/playback/playback.h"

#include <QCoreApplication>

namespace olivia::ui {

using services::Player;
using services::SoundError;
using tk::ui::Tone;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::SongState", text);
}

SongState failed(const services::Playback& playback)
{
    const SoundError error = playback.player().error();
    const bool lost = error == SoundError::NotThere;
    const bool onlyThis = lost || error == SoundError::Unavailable || error == SoundError::Unknown;
    QString text;
    if (const int seconds = playback.secondsToNext(); seconds > 0) {
        text = (lost ? words("The file is not there. Next in %1 s") : words("Cannot be played. Next in %1 s"))
                   .arg(seconds);
    } else if (lost) {
        text = words("The file is not there");
    } else if (onlyThis && playback.queue().coming().isEmpty()) {
        text = words("Cannot be played");
    } else {
        text = words("Songs cannot be played right now");
    }
    return {.words = text, .tone = Tone::Danger};
}

} // namespace

SongState songState(const services::Playback& playback, bool engineReady)
{
    const Player& player = playback.player();
    switch (player.state()) {
    case Player::State::Starting:
        return {.words = engineReady ? words("Getting the song...") : words("Starts when Olivia is ready"),
                .tone = Tone::Muted};
    case Player::State::Waiting:
        return {.words = words("The internet is slow. Loading more..."), .tone = Tone::Warning};
    case Player::State::Failed:
        return failed(playback);
    default:
        return {.words = player.song().artistNames(), .tone = Tone::Muted};
    }
}

} // namespace olivia::ui
