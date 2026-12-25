#pragma once

#include "core/settings/settings.h"
#include "ui/music.h"

#include <QWidget>

class QToolButton;
class QVBoxLayout;

namespace tk::ui {
class ElidedLabel;
class IconTile;
} // namespace tk::ui

namespace olivia::ui {

class Cover;
class LikeButton;
class LyricsLine;
class VisualizerView;

/// All of the small player: its own title bar, the song, the visualizer, every control of the
/// player bar, and the lyrics line and the next songs when they are wanted.
class SmallBody : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SmallBody)

public:
    explicit SmallBody(const Music& music, QWidget* parent = nullptr);
    ~SmallBody() override;

    void setEngineReady(bool ready);
    /// Shows the parts that are chosen in the settings.
    void follow();
    /// Without the controls, and with more of the visualizer. The size stays.
    void setResting(bool resting);
    [[nodiscard]] bool isResting() const { return m_resting; }
    /// The music plays, nothing about it has to be told, and the visualizer takes the room of the
    /// controls.
    [[nodiscard]] bool canRest() const;
    void toggleLike();

Q_SIGNALS:
    void fullWindowAsked();
    void closeAsked();

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    [[nodiscard]] QWidget* makeHead();
    void makeNext();
    [[nodiscard]] QWidget* makeSong();
    [[nodiscard]] QWidget* makeControls();
    void refresh();
    /// The visualizer and the lyrics line lie over the room the layout keeps for them.
    void place();

    Music m_music;
    QWidget* m_head;
    QToolButton* m_upNext;
    QToolButton* m_lyrics;
    QToolButton* m_pin;
    Cover* m_cover;
    tk::ui::IconTile* m_tile;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_line;
    QToolButton* m_heart;
    LikeButton* m_like;
    QWidget* m_viewRoom;
    VisualizerView* m_view;
    QWidget* m_wordsRoom;
    LyricsLine* m_words;
    QWidget* m_controls;
    QWidget* m_empty;
    /// The songs that follow.
    QWidget* m_next;
    bool m_resting = false;
    bool m_engineReady = true;
};

} // namespace olivia::ui
