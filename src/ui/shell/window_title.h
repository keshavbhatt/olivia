#pragma once

class QWidget;

namespace olivia::services {
class Playback;
}

namespace olivia::ui {

/// Keeps the window's title, which the taskbar shows, on the song and its artists; the name of the
/// application alone while there is no song.
void nameAfterSong(QWidget* window, const services::Playback& playback);

} // namespace olivia::ui
