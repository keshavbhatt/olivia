#pragma once

#include "core/music/song.h"
#include "ui/music.h"

#include <QWidget>

class QLabel;
class QPushButton;
class QStackedLayout;

namespace tk::ui {
class LongList;
class PageHead;
} // namespace tk::ui

namespace olivia::ui {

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
    void showPlaying();
    void onPlay();
    [[nodiscard]] QWidget* makeRow(int index);
    [[nodiscard]] QWidget* makeList();
    [[nodiscard]] QWidget* makeNone();

    Music m_music;
    QList<core::Song> m_songs;
    tk::ui::PageHead* m_head;
    QPushButton* m_play;
    QPushButton* m_shuffle;
    tk::ui::LongList* m_list;
    QStackedLayout* m_body;
    bool m_stale = true;
};

} // namespace olivia::ui
