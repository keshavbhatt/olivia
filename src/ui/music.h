#pragma once

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Catalogue;
class Covers;
class Library;
class Playback;
} // namespace olivia::services

namespace olivia::ui {

/// What the window shows and drives. It outlives every widget that is given it.
struct Music
{
    core::Settings& settings;
    services::Catalogue& catalogue;
    services::Covers& covers;
    services::Library& library;
    services::Playback& playback;
};

} // namespace olivia::ui
