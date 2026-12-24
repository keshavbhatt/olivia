#pragma once

#include "core/music/song.h"
#include "ui/music.h"

#include <QWidget>

class QLabel;
class QPushButton;
class QToolButton;
class QStackedLayout;

namespace tk::ui {
class PageHead;
}

namespace olivia::ui {

class KeepOffline;
class SongList;
struct Playlist;

/// Every song the listener liked, the latest first.
class LikedPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LikedPage)

public:
    explicit LikedPage(const Music& music, QWidget* parent = nullptr);
    ~LikedPage() override;

Q_SIGNALS:
    void findMusicRequested();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void openSort();
    void showPlaying();
    void onPlay();
    [[nodiscard]] Playlist all() const;
    [[nodiscard]] QWidget* makeList();
    [[nodiscard]] QWidget* makeNone();

    Music m_music;
    tk::ui::PageHead* m_head;
    QPushButton* m_play;
    QPushButton* m_shuffle;
    KeepOffline* m_keep;
    QToolButton* m_sort;
    SongList* m_list;
    QStackedLayout* m_body;
    bool m_stale = true;
};

} // namespace olivia::ui
