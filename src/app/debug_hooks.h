#pragma once

namespace olivia::ui {
class Look;
class MainWindow;
} // namespace olivia::ui

namespace olivia::services {
class Catalogue;
class OwnFiles;
class Playback;
} // namespace olivia::services

namespace olivia::app {

/// For grabs and checks, read from the environment:
///   OLIVIA_DEBUG_DESKTOP_PT=13           stands in for the desktop's font size
///   OLIVIA_DEBUG_DYE=200,40,30           a record's hue, saturation and second hue
///   OLIVIA_DEBUG_WINDOW_SIZE=1280x800    the window's size
///   OLIVIA_DEBUG_OPEN=<place>            a place, counted from 0 (Home)
///   OLIVIA_DEBUG_SHEET=<name>           about, news, report, shortcuts or apps
///   OLIVIA_DEBUG_SEARCH=<words>          opens what is found for them
///   OLIVIA_DEBUG_PLAY=<words>            plays the first song found for them
///   OLIVIA_DEBUG_TYPE=<words>            types them in the search field
///   OLIVIA_DEBUG_AUDIO=null              plays without a sound
///   OLIVIA_DEBUG_SETTLE=<ms>             how long a grab waits
///   OLIVIA_DEBUG_GRAB=<file.png>         saves the window once it settles, then quits; faults the
///                                        style module's guards find are printed
/// The theme and the text size are settings: write them to the scratch profile.
///
/// Before the look is set up.
void applyDebugFont();
void installDebugHooks(ui::MainWindow& window, ui::Look& look, services::Playback& playback,
                       services::Catalogue& catalogue, services::OwnFiles& files);

} // namespace olivia::app
