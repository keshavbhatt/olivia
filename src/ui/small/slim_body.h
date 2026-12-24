#pragma once

#include "ui/music.h"

#include <QWidget>

namespace tk::ui {
class ElidedLabel;
class IconTile;
} // namespace tk::ui

namespace olivia::ui {

class Cover;
class VisualizerView;

/// The small player in one row: the song, the visualizer, and the buttons to play and go on.
class SlimBody : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SlimBody)

public:
    explicit SlimBody(const Music& music, QWidget* parent = nullptr);
    ~SlimBody() override;

    void setEngineReady(bool ready);
    void follow();

private:
    void grow();
    void refresh();

    Music m_music;
    Cover* m_cover;
    tk::ui::IconTile* m_tile;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_line;
    VisualizerView* m_view;
    bool m_engineReady = true;
};

} // namespace olivia::ui
