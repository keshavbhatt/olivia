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

    void toggleShuffle();
    void toggleRepeat();

private:
    void refresh();

    services::Playback& m_playback;
    QToolButton* m_shuffle;
    PlayButton* m_play;
    QToolButton* m_next;
    QToolButton* m_repeat;
};

} // namespace olivia::ui
