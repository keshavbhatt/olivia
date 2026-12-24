#pragma once

#include "tk/ui/style.h"

#include <QString>

namespace olivia::services {
class Playback;
}

namespace olivia::ui {

/// The line under the title of the song that plays.
struct SongState
{
    QString words;
    tk::ui::Tone tone = tk::ui::Tone::Muted;
};

/// Its artists, or what keeps it from being heard. `engineReady` says whether songs from the
/// internet can start at all yet.
[[nodiscard]] SongState songState(const services::Playback& playback, bool engineReady);

} // namespace olivia::ui
