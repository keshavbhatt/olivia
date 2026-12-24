#pragma once

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Catalogue;
class Covers;
class Playback;
} // namespace olivia::services

namespace olivia::ui {

/// What the window shows and drives. It outlives every widget that is given it.
struct Music
{
    core::Settings& settings;
    services::Catalogue& catalogue;
    services::Covers& covers;
    services::Playback& playback;
};

} // namespace olivia::ui
