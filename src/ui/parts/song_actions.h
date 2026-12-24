#pragma once

#include "core/music/page.h"
#include "core/music/song.h"
#include "ui/music.h"

#include <QObject>

#include <functional>

class QMenu;
class QToolButton;
class QWidget;

namespace olivia::ui {

/// Makes a button like a song or take the like back, and shows which it is, wherever that
/// changes. It belongs to the button.
class LikeButton : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LikeButton)

public:
    LikeButton(const Music& music, const core::Song& song, QToolButton* button);
    ~LikeButton() override;

    void setSong(const core::Song& song);
    void toggleLike();

private:
    void refresh();

    Music m_music;
    core::Song m_song;
    QToolButton* m_button;
};

/// A small heart for a row.
[[nodiscard]] QToolButton* likeButton(const Music& music, const core::Song& song);
/// Opens the song's menu under `button`.
/// `remove` takes the song out of the listener's playlist it stands in. `addMore` puts further
/// items at its end: for the song that plays, whose button is at the foot of the window, so that
/// the menu opens above it.
void openSongMenu(const Music& music, const core::Song& song, QWidget* button,
                  const std::function<void()>& remove = {}, const std::function<void(QMenu*)>& addMore = {});
/// "More for this song", as small as a row needs.
[[nodiscard]] QToolButton* moreButton(const Music& music, const core::Song& song,
                                      const std::function<void()>& remove = {});
/// Looks for the same song elsewhere in the catalogue and puts it in this one's place.
void findAnother(const Music& music, const core::Song& song, QWidget* window);
/// Takes the song and what is like it out of what Olivia picks, and says so with a way back.
void turnAway(const Music& music, const core::Song& song, QWidget* window);
/// The same for all songs of an artist, or takes it back.
void turnAwayArtist(const Music& music, const core::Card& artist, bool away, QWidget* window);

} // namespace olivia::ui
