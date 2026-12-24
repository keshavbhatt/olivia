#pragma once

#include "ui/music.h"

#include <QWidget>

class QLabel;
class QMenu;
class QPushButton;
class QToolButton;

namespace tk::ui {
class ElidedLabel;
class IconTile;
class NumberLabel;
} // namespace tk::ui

namespace olivia::ui {

class Cover;
class EqualizerMenu;
class LikeButton;
class SeekLine;
class SleepButton;
class Transport;
class VolumeMenu;

/// The bar under the window: what plays and its controls. With nothing playing it says how to
/// begin.
class PlayerBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayerBar)

public:
    explicit PlayerBar(const Music& music, QWidget* parent = nullptr);
    ~PlayerBar() override;

    /// Songs start once the playback engine is there; until then the bar says so.
    void setEngineReady(bool ready);
    /// Whether the queue is open, for its button.
    void setQueueShown(bool shown);
    /// Now playing is open above the bar and shows the cover itself; `lyrics` says whether it
    /// shows the words.
    void setNowPlaying(bool open, bool lyrics);
    void toggleLike();
    void toggleShuffle();
    void toggleRepeat();
    void openEqualizer();
    [[nodiscard]] Cover& cover() const { return *m_cover; }

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void queueClicked();
    void lyricsClicked();
    void nowPlayingClicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    QWidget* makeWho();
    QWidget* makeMiddle();
    QWidget* makeEnd();
    void onState();
    void onPosition();
    void showLine();
    void fitWords();
    /// Shares the width out between the parts.
    void arrange();
    /// Those that find no room are in the menu of the song.
    void arrangeEnd(int room);
    void addHidden(QMenu* menu);

    Music m_music;
    Cover* m_cover;
    tk::ui::IconTile* m_tile;
    QWidget* m_words = nullptr;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_line;
    QPushButton* m_skip;
    QToolButton* m_heart;
    LikeButton* m_like;
    QToolButton* m_more;
    Transport* m_controls;
    QWidget* m_middle;
    SeekLine* m_seek;
    tk::ui::NumberLabel* m_at;
    tk::ui::NumberLabel* m_length;
    SleepButton* m_sleep;
    QToolButton* m_lyrics;
    QToolButton* m_queue;
    EqualizerMenu* m_equalizer;
    VolumeMenu* m_volume;
    QToolButton* m_now;
    bool m_nowOpen = false;
    bool m_engineReady = true;
};

} // namespace olivia::ui
