#pragma once

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Catalogue;
class Connection;
class Covers;
class Engine;
class HeardSongs;
class Library;
class OfflineSongs;
class OwnFiles;
class Playback;
class Proxies;
class SongLyrics;
class Supporter;
} // namespace olivia::services

namespace olivia::ui {

class Places;

/// What the window shows and drives. It outlives every widget that is given it.
struct Music
{
    core::Settings& settings;
    services::Catalogue& catalogue;
    services::Covers& covers;
    services::Library& library;
    services::OwnFiles& files;
    services::OfflineSongs& offline;
    services::Connection& connection;
    services::SongLyrics& lyrics;
    services::Playback& playback;
    services::Engine& engine;
    services::HeardSongs& heard;
    services::Proxies& proxies;
    services::Supporter& supporter;
    Places& places;
};

} // namespace olivia::ui
