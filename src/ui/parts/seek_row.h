#pragma once

#include <QWidget>

namespace olivia::services {
class Player;
}

namespace tk::ui {
class NumberLabel;
}

namespace olivia::ui {

class SeekLine;

/// Where the song is and how long it takes, with the line to move in it between them.
class SeekRow : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SeekRow)

public:
    explicit SeekRow(services::Player& player, QWidget* parent = nullptr);
    ~SeekRow() override;

private:
    void refresh();
    void markCuts();

    services::Player& m_player;
    tk::ui::NumberLabel* m_at;
    SeekLine* m_line;
    tk::ui::NumberLabel* m_length;
};

} // namespace olivia::ui
