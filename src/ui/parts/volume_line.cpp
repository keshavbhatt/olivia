#include "ui/parts/volume_line.h"

#include "core/settings/settings.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/sliders.h"
#include "tk/ui/style.h"
#include "ui/parts/volume_wheel.h"

#include <QHBoxLayout>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace olivia::ui {

VolumeLine::VolumeLine(services::Player& player, core::Settings& settings, QWidget* parent)
    : QWidget(parent)
    , m_player(player)
    , m_mute(tk::ui::iconButton(u"volume-2"_s, tr("Mute")))
    , m_line(new tk::ui::LineSlider(tr("Volume")))
{
    constexpr int kFull = 100;
    m_mute->setObjectName(u"muteButton"_s);
    m_line->setObjectName(u"volumeLine"_s);
    m_line->setRange(0, kFull);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(tk::ui::gap::small());
    row->addWidget(m_mute);
    row->addWidget(m_line, 1);
    new VolumeWheel(player, settings, m_mute);
    new VolumeWheel(player, settings, m_line);
    connect(m_mute, &QToolButton::clicked, this, [this] { m_player.setMuted(!m_player.isMuted()); });
    connect(m_line, &QSlider::valueChanged, this, [this, &settings](int volume) {
        m_player.setMuted(false);
        m_player.setVolume(volume);
        settings.setVolume(volume);
    });
    connect(&player, &services::Player::volumeChanged, this, &VolumeLine::refresh);
    refresh();
}

VolumeLine::~VolumeLine() = default;

QString VolumeLine::iconFor(const services::Player& player)
{
    return player.isMuted() || player.volume() == 0 ? u"volume-x"_s : u"volume-2"_s;
}

void VolumeLine::refresh()
{
    const QSignalBlocker quiet(m_line);
    m_line->setValue(m_player.volume());
    tk::ui::setButtonIcon(m_mute, iconFor(m_player));
    const QString name = m_player.isMuted() ? tr("Sound on") : tr("Mute");
    m_mute->setToolTip(tk::ui::tipWithKey(name, Qt::Key_M));
    m_mute->setAccessibleName(name);
}

} // namespace olivia::ui
