#pragma once

#include <QWidget>

class QToolButton;

namespace olivia::services {
class Playback;
}

namespace olivia::ui {

class PlayButton;

/// Shuffle, previous, play, next and repeat.
class Transport : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Transport)

public:
    explicit Transport(services::Playback& playback, QWidget* parent = nullptr);
    ~Transport() override;

    enum class Look
    {
        Bar,
        Small, ///< spread over the width of the small player
        Slim,  ///< previous, play and next only
    };
    void setLook(Look look);

private:
    void toggleShuffle();
    void toggleRepeat();
    void refresh();
    /// Their tooltips say which song they lead to.
    void nameSkips();

    services::Playback& m_playback;
    Look m_look = Look::Bar;
    QToolButton* m_shuffle;
    QToolButton* m_previous;
    PlayButton* m_play;
    QToolButton* m_next;
    QToolButton* m_repeat;
};

} // namespace olivia::ui
