#pragma once

#include <QList>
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
class Switch;
}

namespace olivia::ui {

class BandSlider;

/// The equalizer over its button, with what else is done to every song: the same loudness, and
/// fades between them. What is changed here is heard at once.
class EqualizerMenu : public QMenu
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(EqualizerMenu)

public:
    EqualizerMenu(services::Player& player, core::Settings& settings, QWidget* parent = nullptr);
    ~EqualizerMenu() override;

    /// The button that opens it and shows whether the equalizer is on.
    [[nodiscard]] QToolButton* opener() const { return m_opener; }
    [[nodiscard]] bool isOn() const;

Q_SIGNALS:
    /// On or off.
    void turned();

private:
    [[nodiscard]] QWidget* makeBody();
    [[nodiscard]] QWidget* makeBands();
    void follow();
    void showBands();

    services::Player& m_player;
    core::Settings& m_settings;
    QToolButton* m_opener;
    QComboBox* m_presets;
    QList<BandSlider*> m_bands;
    tk::ui::Switch* m_on;
    tk::ui::Switch* m_same;
    tk::ui::Switch* m_fades;
    QWidget* m_body;
};

} // namespace olivia::ui
