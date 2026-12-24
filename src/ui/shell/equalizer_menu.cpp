#include "ui/shell/equalizer_menu.h"

#include "core/settings/settings.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/band_slider.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Equalizer;

namespace {

constexpr int kWidth = 440;
constexpr int kPresets = 150;

QString hertz(int frequency)
{
    return frequency < 1000 ? QString::number(frequency) : QString(QString::number(frequency / 1000) + u'k');
}

} // namespace

EqualizerMenu::EqualizerMenu(services::Player& player, core::Settings& settings, QWidget* parent)
    : QMenu(parent)
    , m_player(player)
    , m_settings(settings)
    , m_opener(tk::ui::iconButton(u"sliders-vertical"_s, tr("Equalizer")))
    , m_presets(new QComboBox)
    , m_on(new tk::ui::Switch(tr("Use the equalizer")))
    , m_same(new tk::ui::Switch(tr("Same loudness for every song")))
    , m_fades(new tk::ui::Switch(tr("Fade songs into each other"), tr("Off: songs follow without a gap")))
    , m_body(makeBody())
{
    setObjectName(u"equalizerMenu"_s);
    m_opener->setObjectName(u"equalizerButton"_s);
    m_opener->setToolTip(tk::ui::tipWithKey(tr("Equalizer"), QKeySequence(Qt::CTRL | Qt::Key_E)));
    auto* content = new QWidgetAction(this);
    content->setDefaultWidget(m_body);
    addAction(content);

    Equalizer& equalizer = player.equalizer();
    connect(&equalizer, &Equalizer::changed, this, [this, &equalizer] {
        showBands();
        m_settings.setEqualizer(equalizer.toText());
    });
    connect(&settings, &core::Settings::soundChanged, this, &EqualizerMenu::follow);
    connect(this, &QMenu::aboutToShow, this, [this] {
        const int width = tk::ui::scaled(kWidth);
        m_body->setFixedSize(width, m_body->layout()->heightForWidth(width));
    });
    follow();
    showBands();
}

EqualizerMenu::~EqualizerMenu() = default;

bool EqualizerMenu::isOn() const
{
    return m_player.equalizer().isEnabled();
}

QWidget* EqualizerMenu::makeBody()
{
    using namespace tk::ui;
    m_presets->setObjectName(u"equalizerPresets"_s);
    m_presets->setAccessibleName(tr("Ready-made sound"));
    m_presets->setPlaceholderText(tr("Your own"));
    m_presets->addItems(Equalizer::presetNames());
    m_presets->setFixedWidth(scaled(kPresets));
    styleComboPopup(m_presets);
    m_on->setObjectName(u"useEqualizer"_s);
    m_same->setObjectName(u"sameLoudness"_s);
    m_fades->setObjectName(u"fadeSongs"_s);
    QToolButton* leave = iconButton(u"x"_s, tr("Close"));
    leave->setToolTip(tipWithKey(tr("Close"), QKeySequence(Qt::Key_Escape)));
    connect(leave, &QToolButton::clicked, this, &QWidget::close);
    QPushButton* middle = button(tr("All bands to the middle"), Kind::Default, Size::Small);
    middle->setObjectName(u"bandsToMiddle"_s);

    Equalizer& equalizer = m_player.equalizer();
    connect(m_presets, &QComboBox::activated, this, [&equalizer](int preset) {
        equalizer.applyPreset(preset);
        equalizer.setEnabled(true);
    });
    connect(m_on, &Switch::toggled, this, [&equalizer](bool on) { equalizer.setEnabled(on); });
    connect(middle, &QPushButton::clicked, this, [&equalizer] { equalizer.applyPreset(0); });
    connect(m_same, &Switch::toggled, this, [this](bool on) { m_settings.setSameLoudness(on); });
    connect(m_fades, &Switch::toggled, this, [this](bool on) { m_settings.setFades(on); });

    auto* body = new QWidget;
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(gap::groups(), gap::items(), gap::groups(), gap::items());
    column->setSpacing(gap::groups());
    auto* top = new QHBoxLayout;
    top->setSpacing(gap::related());
    top->addWidget(label(tr("Equalizer"), Role::Heading), 1);
    top->addWidget(m_presets);
    top->addWidget(leave);
    column->addLayout(top);
    column->addWidget(makeBands());
    column->addWidget(m_on);
    column->addWidget(m_same);
    column->addWidget(m_fades);
    column->addWidget(middle, 0, Qt::AlignLeft);
    return body;
}

QWidget* EqualizerMenu::makeBands()
{
    using namespace tk::ui;
    auto* bands = new QWidget;
    auto* row = new QHBoxLayout(bands);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    for (int band = 0; band < Equalizer::kBandCount; ++band) {
        const QString name = hertz(Equalizer::kFrequencies.at(static_cast<size_t>(band)));
        auto* slider = new BandSlider(tr("%1 Hz").arg(name));
        connect(slider, &QAbstractSlider::valueChanged, this, [this, band](int value) {
            Equalizer& equalizer = m_player.equalizer();
            equalizer.setGain(band, static_cast<double>(value) / BandSlider::kStepsPerDb);
            equalizer.setEnabled(true);
        });
        m_bands.append(slider);
        auto* column = new QVBoxLayout;
        column->setSpacing(gap::tight());
        column->addWidget(slider, 0, Qt::AlignHCenter);
        column->addWidget(label(name, Role::Small, Tone::Muted), 0, Qt::AlignHCenter);
        row->addLayout(column);
        if (band + 1 < Equalizer::kBandCount) {
            row->addStretch(1);
        }
    }
    return bands;
}

void EqualizerMenu::follow()
{
    const bool same = m_settings.sameLoudness();
    const bool fades = m_settings.fades();
    m_player.setSameLoudness(same);
    m_player.setFades(fades);
    m_player.equalizer().fromText(m_settings.equalizer());
    const QSignalBlocker quietSame(m_same);
    const QSignalBlocker quietFades(m_fades);
    m_same->setChecked(same);
    m_fades->setChecked(fades);
}

void EqualizerMenu::showBands()
{
    const Equalizer& equalizer = m_player.equalizer();
    const bool on = equalizer.isEnabled();
    m_presets->setCurrentIndex(equalizer.preset());
    for (int band = 0; band < Equalizer::kBandCount; ++band) {
        BandSlider* slider = m_bands.at(band);
        const QSignalBlocker quiet(slider);
        slider->setValue(qRound(equalizer.gain(band) * BandSlider::kStepsPerDb));
        slider->setQuiet(!on);
    }
    {
        const QSignalBlocker quiet(m_on);
        m_on->setChecked(on);
    }
    tk::ui::setButtonIcon(m_opener, u"sliders-vertical"_s, on ? tk::ui::Tone::Accent : tk::ui::Tone::Muted);
    Q_EMIT turned();
}

} // namespace olivia::ui
