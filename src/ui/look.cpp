#include "ui/look.h"

#include "core/settings/settings.h"
#include "tk/ui/style.h"

#include <QApplication>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Settings;

namespace {

constexpr int kRailWidth = 208;

} // namespace

Look::Look(QApplication& app, const Settings& settings)
    : m_settings(settings)
{
    tk::ui::Config config;
    config.appName = QGuiApplication::applicationDisplayName();
    config.mood = tk::ui::Mood::Stage;
    config.seeThroughPages = true;
    config.railWidth = kRailWidth;
    // The accent the module works out first; the dye replaces it with the record's.
    config.brand.brand = QColor(0x6F, 0x4B, 0xC4);
    config.adjustTokens = [this](tk::ui::Tokens& t) {
        dye(t, dyestuff(), m_settings.theme() == Settings::Theme::Black);
    };
    tk::ui::init(app, config);
    applyTheme();
    tk::ui::setTextSize(settings.textSize());

    connect(&settings, &Settings::themeChanged, this, [this] {
        Q_EMIT aboutToChange();
        applyTheme();
        setColours(); // from dark to black the module's own theme stays the same
    });
    connect(&settings, &Settings::textSizeChanged, this,
            [this] { tk::ui::setTextSize(m_settings.textSize()); });
    const auto applyMoves = [&settings] { tk::ui::setAnimationsOff(!settings.moves()); };
    connect(&settings, &Settings::movesChanged, this, applyMoves);
    applyMoves();
    connect(&settings, &Settings::coverColoursChanged, this, &Look::repaint);
}

Look::~Look()
{
    tk::ui::Config config = tk::ui::config();
    config.adjustTokens = {};
    tk::ui::setConfig(config);
}

bool Look::showsBackdrop() const
{
    return m_settings.coverColours() && m_settings.theme() != Settings::Theme::Black;
}

QColor Look::barOverBackdrop(double share)
{
    QColor bar = tk::ui::tokens().bar;
    bar.setAlphaF(static_cast<float>(share));
    return bar;
}

Dyestuff Look::dyestuff() const
{
    return m_settings.coverColours() ? m_record.value_or(kOwnColours) : kOwnColours;
}

void Look::setRecord(const std::optional<Dyestuff>& record)
{
    const Dyestuff before = dyestuff();
    m_record = record;
    if (dyestuff() != before) {
        repaint();
    }
}

void Look::applyTheme()
{
    using tk::ui::Theme;
    switch (m_settings.theme()) {
    case Settings::Theme::System:
        tk::ui::setTheme(Theme::System);
        break;
    case Settings::Theme::Light:
        tk::ui::setTheme(Theme::Light);
        break;
    case Settings::Theme::Dark:
    case Settings::Theme::Black:
        tk::ui::setTheme(Theme::Dark);
        break;
    }
}

void Look::repaint()
{
    Q_EMIT aboutToChange();
    setColours();
}

void Look::setColours()
{
    tk::ui::setConfig(tk::ui::Config(tk::ui::config()));
}

} // namespace olivia::ui
