#pragma once

#include <QWidget>

class QToolButton;

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Player;
}

namespace tk::ui {
class LineSlider;
}

namespace olivia::ui {

/// How loud it is: Mute, and a line to set it.
class VolumeLine : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(VolumeLine)

public:
    VolumeLine(services::Player& player, core::Settings& settings, QWidget* parent = nullptr);
    ~VolumeLine() override;

    /// The glyph for how loud the player is.
    [[nodiscard]] static QString iconFor(const services::Player& player);

private:
    void refresh();

    services::Player& m_player;
    QToolButton* m_mute;
    tk::ui::LineSlider* m_line;
};

} // namespace olivia::ui
