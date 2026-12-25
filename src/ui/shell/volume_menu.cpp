#include "ui/shell/volume_menu.h"

#include "core/settings/settings.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "ui/parts/output_choice.h"
#include "ui/parts/volume_line.h"
#include "ui/parts/volume_wheel.h"

#include <QComboBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 260;

} // namespace

VolumeMenu::VolumeMenu(services::Player& player, core::Settings& settings, QWidget* parent)
    : QMenu(parent)
    , m_player(player)
    , m_settings(settings)
    , m_opener(tk::ui::iconButton(u"volume-2"_s, tr("Volume")))
{
    using namespace tk::ui;
    m_opener->setObjectName(u"volumeButton"_s);
    player.setVolume(settings.volume());
    new VolumeWheel(player, settings, m_opener);

    auto* body = new QWidget;
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(gap::groups(), gap::items(), gap::groups(), gap::items());
    column->setSpacing(gap::groups());
    column->addWidget(new VolumeLine(player, settings));
    Field* output = Field::combo(tr("Play through"));
    offerOutputs(output->comboBox(), player, settings);
    fitToPanel(output->comboBox());
    column->addWidget(output);
    connect(this, &QMenu::aboutToShow, body, [body] { body->setFixedWidth(scaled(kWidth)); });
    auto* content = new QWidgetAction(this);
    content->setDefaultWidget(body);
    addAction(content);

    connect(m_opener, &QToolButton::clicked, this, [this] { popOver(this, m_opener); });
    connect(&player, &services::Player::volumeChanged, this, &VolumeMenu::onVolume);
    connect(&player, &services::Player::outputsChanged, this, &VolumeMenu::takeOutput);
    connect(&settings, &core::Settings::soundChanged, this, &VolumeMenu::takeOutput);
    takeOutput();
    onVolume();
}

VolumeMenu::~VolumeMenu() = default;

void VolumeMenu::takeOutput()
{
    m_player.setOutput(m_settings.output());
}

void VolumeMenu::onVolume()
{
    tk::ui::setButtonIcon(m_opener, VolumeLine::iconFor(m_player));
}

} // namespace olivia::ui
