#pragma once

#include "core/music/page.h"
#include "ui/music.h"

#include <QString>

class QWidget;

namespace olivia::ui {

/// A list to play as a whole: its songs, what the queue calls it, and what a message does.
struct Playlist
{
    QList<core::Song> songs{};
    QString name{};
    /// "The album".
    QString subject{};
    /// Where the songs after these are.
    QString rest{};
};

/// Plays all of it in the queue's place, and offers the queue back when that held songs.
void playAll(const Music& music, const Playlist& list, QWidget* part);
void shuffleAll(const Music& music, const Playlist& list, QWidget* part);
/// Plays a song, or fetches what the card stands for and plays that.
void playCard(const Music& music, const core::Card& card, QWidget* part);
/// What a page's songs are called in the queue.
[[nodiscard]] Playlist playlistOf(const core::Page& page);

} // namespace olivia::ui
