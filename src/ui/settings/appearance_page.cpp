#include "core/settings/settings.h"
#include "tk/ui/choices.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"
#include "ui/parts/visualizer_view.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_sheet.h"

#include <QCoreApplication>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace olivia::ui::settings_pages {

using core::Settings;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Settings", text);
}

constexpr std::array kThemes{Settings::Theme::Dark, Settings::Theme::Light, Settings::Theme::Black,
                             Settings::Theme::System};

tk::ui::SegmentBox* themeChoice(Settings& settings)
{
    const auto now = [&settings] {
        return static_cast<int>(std::ranges::find(kThemes, settings.theme()) - kThemes.begin());
    };
    auto* choice = new tk::ui::SegmentBox(
        {words("Dark"), words("Light"), words("Black"), words("As the desktop")}, now());
    choice->setObjectName(u"theme"_s);
    QObject::connect(choice, &tk::ui::SegmentBox::currentChanged, &settings,
                     [&settings](int index) { settings.setTheme(kThemes.at(static_cast<size_t>(index))); });
    QObject::connect(&settings, &Settings::themeChanged, choice,
                     [choice, now] { choice->setCurrent(now()); });
    return choice;
}

tk::ui::SegmentBox* sizeChoice(Settings& settings)
{
    const QList<qreal>& sizes = tk::ui::textSizeChoices();
    QStringList names;
    for (const qreal size : sizes) {
        names << words("%1%").arg(qRound(size * 100));
    }
    const auto now = [&settings, &sizes] {
        const auto nearest = std::ranges::min_element(
            sizes, {}, [wanted = settings.textSize()](qreal size) { return qAbs(size - wanted); });
        return static_cast<int>(nearest - sizes.begin());
    };
    auto* choice = new tk::ui::SegmentBox(names, now());
    choice->setObjectName(u"textSize"_s);
    // Queued: the row that was clicked is laid out anew by the change.
    QObject::connect(
        choice, &tk::ui::SegmentBox::currentChanged, &settings,
        [&settings, &sizes](int index) { settings.setTextSize(sizes.at(index)); }, Qt::QueuedConnection);
    QObject::connect(&settings, &Settings::textSizeChanged, choice,
                     [choice, now] { choice->setCurrent(now()); });
    return choice;
}

} // namespace

void fillAppearance(const Music& music, tk::ui::SettingsPage& page)
{
    using tk::ui::Switch;
    Settings& settings = music.settings;
    tk::ui::SettingsSection* section = onlySection(page, words("Appearance"));
    section->addRow(new SettingRow(words("Theme"), {}, themeChoice(settings)),
                    words("Theme Dark Light Black As the desktop"));
    Switch* colours =
        section->addSwitch(words("Colours from the cover"), words("Off: Olivia's own violet all the time"));
    colours->setMiddle(true);
    colours->setObjectName(u"coverColours"_s);
    colours->setChecked(settings.coverColours());
    QObject::connect(colours, &QAbstractButton::toggled, &settings, &Settings::setCoverColours);
    section->addRow(new SettingRow(words("Text and controls"), {}, sizeChoice(settings)),
                    words("Text and controls size"));
    tk::ui::SegmentBox* looks = visualizerChoice(settings, true);
    looks->setSmall(false);
    section->addRow(new SettingRow(words("Visualizer"), {}, looks), words("Visualizer Mirror Bars Wave Off"));
    Switch* moves = section->addSwitch(words("Moving background and fades"));
    moves->setObjectName(u"moves"_s);
    moves->setChecked(settings.moves());
    QObject::connect(moves, &QAbstractButton::toggled, &settings, &Settings::setMoves);
}

} // namespace olivia::ui::settings_pages
