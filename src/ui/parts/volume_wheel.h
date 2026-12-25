#pragma once

#include <QObject>

class QWheelEvent;

namespace olivia::core {
class Settings;
}

namespace olivia::services {
class Player;
}

namespace olivia::ui {

/// The wheel over a widget turns the volume up and down, and says at the pointer how loud it is.
class VolumeWheel : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(VolumeWheel)

public:
    VolumeWheel(services::Player& player, core::Settings& settings, QWidget* over);
    ~VolumeWheel() override;

    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void turn(const QWheelEvent& wheel);

    services::Player& m_player;
    core::Settings& m_settings;
    QWidget* m_over;
    int m_rest = 0;
};

} // namespace olivia::ui
