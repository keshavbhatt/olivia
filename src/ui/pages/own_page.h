#pragma once

#include "core/music/song.h"
#include "services/library/playlist_import.h"
#include "services/library/playlists.h"
#include "ui/music.h"

#include <QWidget>

class QPushButton;
class QToolButton;

namespace olivia::ui {

class Hero;
class KeepOffline;
class ShelfHead;
class SongList;

/// A playlist of the listener's own: its songs in the order they are given here, and songs that
/// would go with them.
class OwnPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OwnPage)

public:
    OwnPage(const Music& music, qint64 id, QWidget* parent = nullptr);
    ~OwnPage() override;

    [[nodiscard]] qint64 id() const { return m_playlist.id; }

private:
    void addActions();
    void refresh();
    void showHero();
    void showPlaying();
    void onPlay();
    void openMenu();
    void openSheet(bool forFolder);
    void askToDelete();
    void move(int from, int to);
    void takeOut(int index);
    void updateFromLink();
    void onUpdated();
    [[nodiscard]] bool isPlayingHere() const;

    /// Songs to add: some at a time from those that were found.
    void findOffers();
    void takeOffers(const QList<core::Song>& songs);
    void showOffers();

    Music m_music;
    services::Playlists::Playlist m_playlist;
    services::PlaylistImport m_update;
    Hero* m_hero;
    KeepOffline* m_keep;
    QPushButton* m_play;
    QPushButton* m_shuffle;
    QToolButton* m_more;
    SongList* m_songs;
    QWidget* m_offerPart;
    ShelfHead* m_offerHead;
    SongList* m_offers;
    QList<core::Song> m_found;
};

} // namespace olivia::ui
