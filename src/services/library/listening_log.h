#pragma once

#include "core/music/song.h"

#include <QObject>

#include <chrono>

namespace olivia::services {

class Library;
class Player;

/// Notes in the library what was really heard: a song counts after half a minute, or half of it
/// when it is shorter. Moving in a song does not count as hearing it.
class ListeningLog : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ListeningLog)

public:
    ListeningLog(const Player& player, Library& library, QObject* parent = nullptr);
    /// Notes the song that plays.
    ~ListeningLog() override;

    [[nodiscard]] static bool counts(std::chrono::milliseconds heard, std::chrono::milliseconds length);

private:
    void onPosition();
    void onSong();
    void note();

    const Player& m_player;
    Library& m_library;
    core::Song m_song;
    std::chrono::milliseconds m_last{0};
    std::chrono::milliseconds m_heard{0};
    std::chrono::milliseconds m_length{0};
};

} // namespace olivia::services
