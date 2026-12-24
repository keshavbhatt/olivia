#include "ui/shell/volume_menu.h"

#include "core/settings/settings.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/fields.h"
#include "tk/ui/overlays.h"
#include "tk/ui/sliders.h"
#include "tk/ui/style.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 260;
constexpr int kFull = 100;

} // namespace

VolumeMenu::VolumeMenu(services::Player& player, core::Settings& settings, QWidget* parent)
    : QMenu(parent)
    , m_player(player)
    , m_settings(settings)
    , m_output(nullptr)
    , m_opener(tk::ui::iconButton(u"volume-2"_s, tr("Volume")))
    , m_mute(tk::ui::iconButton(u"volume-2"_s, tr("Mute")))
    , m_line(new tk::ui::LineSlider(tr("Volume")))
{
    using namespace tk::ui;
    m_opener->setObjectName(u"volumeButton"_s);
    m_line->setRange(0, kFull);
    player.setVolume(settings.volume());

    auto* body = new QWidget;
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(gap::groups(), gap::items(), gap::groups(), gap::items());
    column->setSpacing(gap::groups());
    auto* row = new QHBoxLayout;
    row->setSpacing(gap::related());
    row->addWidget(m_mute);
    row->addWidget(m_line, 1);
    column->addLayout(row);
    Field* output = Field::combo(tr("Play through"));
    m_output = output->comboBox();
    m_output->setObjectName(u"soundOutput"_s);
    fitToPanel(m_output);
    column->addWidget(output);
    connect(this, &QMenu::aboutToShow, body, [body] { body->setFixedWidth(scaled(kWidth)); });
    auto* content = new QWidgetAction(this);
    content->setDefaultWidget(body);
    addAction(content);

    connect(m_opener, &QToolButton::clicked, this, [this] { popOver(this, m_opener); });
    connect(m_mute, &QToolButton::clicked, this, [this] { m_player.setMuted(!m_player.isMuted()); });
    connect(m_line, &QSlider::valueChanged, this, [this, &settings](int volume) {
        m_player.setMuted(false);
        m_player.setVolume(volume);
        settings.setVolume(volume);
    });
    connect(&player, &services::Player::volumeChanged, this, &VolumeMenu::onVolume);
    connect(&player, &services::Player::outputsChanged, this, &VolumeMenu::onOutputs);
    connect(&settings, &core::Settings::soundChanged, this, &VolumeMenu::onOutputs);
    connect(m_output, &QComboBox::activated, this,
            [this] { m_settings.setOutput(m_output->currentData().toString()); });
    onOutputs();
    onVolume();
}

VolumeMenu::~VolumeMenu() = default;

void VolumeMenu::onOutputs()
{
    const QString chosen = m_settings.output();
    m_player.setOutput(chosen);
    m_output->clear();
    m_output->addItem(tr("As the desktop says"), QString());
    const QList<services::Output> outputs = m_player.outputs();
    for (const services::Output& output : outputs) {
        m_output->addItem(output.name, output.id);
    }
    m_output->setCurrentIndex(qMax(0, m_output->findData(chosen)));
}

void VolumeMenu::onVolume()
{
    const QSignalBlocker quiet(m_line);
    m_line->setValue(m_player.volume());
    const bool silent = m_player.isMuted() || m_player.volume() == 0;
    const QString icon = silent ? u"volume-x"_s : u"volume-2"_s;
    tk::ui::setButtonIcon(m_opener, icon);
    tk::ui::setButtonIcon(m_mute, icon);
    const QString name = m_player.isMuted() ? tr("Sound on") : tr("Mute");
    m_mute->setToolTip(tk::ui::tipWithKey(name, Qt::Key_M));
    m_mute->setAccessibleName(name);
}

} // namespace olivia::ui
