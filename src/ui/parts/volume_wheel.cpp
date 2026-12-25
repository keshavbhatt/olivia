#include "ui/parts/volume_wheel.h"

#include "core/settings/settings.h"
#include "services/player/player.h"

#include <QToolTip>
#include <QWheelEvent>
#include <QWidget>

#include <cstdlib>

using namespace Qt::StringLiterals;

namespace olivia::ui {

VolumeWheel::VolumeWheel(services::Player& player, core::Settings& settings, QWidget* over)
    : QObject(over)
    , m_player(player)
    , m_settings(settings)
    , m_over(over)
{
    over->installEventFilter(this);
}

VolumeWheel::~VolumeWheel() = default;

bool VolumeWheel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_over || event->type() != QEvent::Wheel) {
        return QObject::eventFilter(watched, event);
    }
    event->accept();
    turn(*static_cast<QWheelEvent*>(event));
    return true;
}

void VolumeWheel::turn(const QWheelEvent& wheel)
{
    constexpr int kNotch = 120;
    constexpr int kStep = 5;
    const QPoint angle = wheel.angleDelta();
    const int delta = std::abs(angle.y()) >= std::abs(angle.x()) ? angle.y() : -angle.x();
    m_rest += wheel.inverted() ? -delta : delta;
    const int notches = m_rest / kNotch;
    m_rest -= notches * kNotch;
    if (notches == 0) {
        return;
    }
    if (!m_player.isMuted()) {
        m_player.setVolume(m_player.volume() + (notches * kStep));
        m_settings.setVolume(m_player.volume());
    } else if (notches > 0) {
        // The sound comes back as loud as it was.
        m_player.setMuted(false);
    }
    QToolTip::showText(wheel.globalPosition().toPoint(),
                       m_player.isMuted() ? tr("Sound off") : tr("Volume %1%").arg(m_player.volume()),
                       m_over);
}

} // namespace olivia::ui
