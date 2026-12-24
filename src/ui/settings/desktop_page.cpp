#include "core/settings/settings.h"
#include "platform/autostart.h"
#include "tk/ui/choices.h"
#include "tk/ui/shared.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_sheet.h"
#include "ui/small/small_menu.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace olivia::ui::settings_pages {

using core::Settings;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Settings", text);
}

void addAutostart(tk::ui::SettingsSection& section)
{
    namespace autostart = platform::autostart;
    tk::ui::Switch* starts = section.addSwitch(words("Start with the computer"));
    starts->setMiddle(true);
    starts->setObjectName(u"startsWithComputer"_s);
    starts->setChecked(autostart::isOn());
    QObject::connect(starts, &QAbstractButton::clicked, starts, [starts](bool wanted) {
        autostart::set(wanted, starts, [starts, wanted](bool on) {
            starts->setChecked(on);
            starts->setNote(on == wanted ? QString() : words("The desktop did not allow this."));
        });
    });
}

} // namespace

void fillDesktop(const Music& music, tk::ui::SettingsPage& page)
{
    using tk::ui::Switch;
    Settings& settings = music.settings;
    tk::ui::SettingsSection* section = onlySection(page, words("Desktop"));
    Switch* keeps = section->addSwitch(words("Keep playing when the window is closed"),
                                       words("Olivia comes back from the tray, or when it is opened again"));
    keeps->setMiddle(true);
    keeps->setChecked(settings.keepsPlaying());
    QObject::connect(keeps, &QAbstractButton::toggled, &settings, &Settings::setKeepsPlaying);
    Switch* tells = section->addSwitch(words("Tell me when the song changes"),
                                       words("Only while the window is not in front"));
    tells->setMiddle(true);
    tells->setChecked(settings.tellsSongs());
    QObject::connect(tells, &QAbstractButton::toggled, &settings, &Settings::setTellsSongs);
    addAutostart(*section);
    if (canStayOnTop()) {
        Switch* top = section->addSwitch(words("Small player stays on top"));
        top->setChecked(settings.smallPlayer().onTop);
        QObject::connect(top, &QAbstractButton::toggled, &settings, [&settings](bool on) {
            Settings::SmallPlayer small = settings.smallPlayer();
            small.onTop = on;
            settings.setSmallPlayer(small);
        });
    }
}

} // namespace olivia::ui::settings_pages
