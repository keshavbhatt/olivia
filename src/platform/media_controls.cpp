#include "platform/media_controls.h"

#ifdef OLIVIA_HAVE_DBUS
#include "platform/mpris.h"

#include <QDBusConnection>
#endif

namespace olivia::platform {

MediaControls::MediaControls(QObject* parent)
    : QObject(parent)
{
#ifdef OLIVIA_HAVE_DBUS
    new Mpris(*this, QDBusConnection::sessionBus());
#endif
}

MediaControls::~MediaControls() = default;

void MediaControls::setState(const MediaState& state)
{
    if (state != m_state) {
        m_state = state;
        Q_EMIT changed();
    }
}

void MediaControls::setPosition(std::function<std::chrono::microseconds()> position)
{
    m_position = std::move(position);
}

std::chrono::microseconds MediaControls::position() const
{
    return m_position ? m_position() : std::chrono::microseconds(0);
}

} // namespace olivia::platform
