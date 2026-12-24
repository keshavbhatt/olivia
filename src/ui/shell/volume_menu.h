#pragma once

#include <QMenu>

class QComboBox;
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

/// The volume over its button: a line to set it, Mute, and where the sound
/// comes out.
class VolumeMenu : public QMenu
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(VolumeMenu)

public:
    VolumeMenu(services::Player& player, core::Settings& settings, QWidget* parent = nullptr);
    ~VolumeMenu() override;

    /// The button that opens it and shows how loud it is.
    [[nodiscard]] QToolButton* opener() const { return m_opener; }

private:
    void onVolume();
    void onOutputs();

    services::Player& m_player;
    core::Settings& m_settings;
    QComboBox* m_output;
    QToolButton* m_opener;
    QToolButton* m_mute;
    tk::ui::LineSlider* m_line;
};

} // namespace olivia::ui
