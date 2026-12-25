#include "core/settings/settings.h"
#include "services/library/library.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/shared.h"
#include "ui/settings/not_for_me.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_sheet.h"
#include "ui/shell/picks_menu.h"

#include <QCoreApplication>
#include <QPushButton>

using namespace Qt::StringLiterals;

namespace olivia::ui::settings_pages {

using core::Settings;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Settings", text);
}

QString turnedAwayText(const services::Library& library)
{
    const qsizetype songs = library.notForMe().size();
    const qsizetype artists = library.artistsNotForMe().size();
    if (songs == 0 && artists == 0) {
        return words("Nothing is left out");
    }
    const QString some = songs == 1 ? words("1 song") : words("%L1 songs").arg(songs);
    const QString others = artists == 1 ? words("1 artist") : words("%L1 artists").arg(artists);
    if (artists == 0) {
        return songs == 1 ? words("1 song is left out") : words("%1 are left out").arg(some);
    }
    if (songs == 0) {
        return artists == 1 ? words("1 artist is left out") : words("%1 are left out").arg(others);
    }
    return words("%1 and %2 are left out").arg(some, others);
}

QString hiddenText(const services::HiddenSuggestions& hidden)
{
    const qsizetype cards = hidden.cards();
    const qsizetype shelves = hidden.shelves();
    const QString some = cards == 1 ? words("1 suggestion") : words("%L1 suggestions").arg(cards);
    const QString whole = shelves == 1 ? words("1 shelf") : words("%L1 shelves").arg(shelves);
    return cards == 0 && shelves == 0 ? words("Nothing is hidden")
           : shelves == 0             ? some
           : cards == 0               ? whole
                                      : words("%1 and %2").arg(some, whole);
}

void addHidden(services::HiddenSuggestions& hidden, tk::ui::SettingsSection& section)
{
    QPushButton* show = tk::ui::button(words("Show again"));
    show->setObjectName(u"showHidden"_s);
    QObject::connect(show, &QPushButton::clicked, &hidden, &services::HiddenSuggestions::showAll);
    auto* row = new SettingRow(words("Hidden on Home"), {}, show);
    const auto count = [row, show, &hidden] {
        row->setNote(hiddenText(hidden));
        show->setEnabled(hidden.cards() + hidden.shelves() > 0);
    };
    QObject::connect(&hidden, &services::HiddenSuggestions::changed, row, count);
    count();
    section.addRow(row, words("Hidden on Home Show again suggestions shelf"));
}

void addSwitches(Settings& settings, tk::ui::SettingsSection& section)
{
    using tk::ui::Switch;
    Switch* goesOn = section.addSwitch(words("Go on with similar songs when the queue ends"));
    auto* share = PicksMenu::shareChoice(settings, tk::ui::SegmentFit::Content);
    section.addRow(
        new SettingRow(words("What to pick"), words("Where Olivia starts. The queue can change it."), share),
        words("What to pick Familiar Mix New to me"));
    Switch* today = section.addSwitch(words("Leave out songs heard today"));
    Switch* learns =
        section.addSwitch(words("Learn from what I play"),
                          words("Likes, skips and songs heard to the end. Kept on this computer."));
    learns->setMiddle(true);
    learns->setObjectName(u"learns"_s);
    const auto follow = [goesOn, today, learns, &settings] {
        goesOn->setChecked(settings.goesOn());
        today->setChecked(settings.leavesOutToday());
        learns->setChecked(settings.learns());
    };
    QObject::connect(&settings, &Settings::picksChanged, goesOn, follow);
    follow();
    QObject::connect(goesOn, &QAbstractButton::toggled, &settings, &Settings::setGoesOn);
    QObject::connect(today, &QAbstractButton::toggled, &settings, &Settings::setLeavesOutToday);
    QObject::connect(learns, &QAbstractButton::toggled, &settings, &Settings::setLearns);
}

} // namespace

void fillRecommendations(const Music& music, tk::ui::SettingsSheet* sheet, tk::ui::SettingsPage& page)
{
    using namespace tk::ui;
    using services::Library;
    Library& library = music.library;
    SettingsSection* section = onlySection(page, words("Recommendations"));
    addSwitches(music.settings, *section);

    QPushButton* show = button(words("Show"));
    show->setObjectName(u"showNotForMe"_s);
    QObject::connect(show, &QPushButton::clicked, sheet, [music, sheet] { openNotForMe(music, sheet); });
    auto* away = new SettingRow(words("Not for me"), {}, show);
    const auto count = [away, show, &library] {
        away->setNote(turnedAwayText(library));
        show->setEnabled(!library.notForMe().isEmpty() || !library.artistsNotForMe().isEmpty());
    };
    QObject::connect(&library, &Library::notForMeChanged, away, count);
    count();
    section->addRow(away, words("Not for me Show left out"));
    addHidden(library.hiddenOnHome(), *section);

    QPushButton* forget = button(words("Forget"));
    forget->setObjectName(u"forget"_s);
    QObject::connect(forget, &QPushButton::clicked, sheet, [&library, sheet] {
        askOver(sheet, words("Forget what Olivia learned?"),
                words("Olivia starts over with its picks. Likes, playlists and history stay."),
                words("Forget"), [&library] { library.forgetLearned(); });
    });
    section->addRow(
        new SettingRow(words("Start over"), words("Forget what Olivia learned. Likes stay."), forget),
        words("Start over Forget what Olivia learned"));

    QPushButton* clear = button(words("Clear"));
    clear->setObjectName(u"clearHistory"_s);
    QObject::connect(clear, &QPushButton::clicked, sheet, [&library, sheet] {
        askOver(sheet, words("Clear the listening history?"),
                words("Recently played and Recap start empty. Likes and playlists stay."), words("Clear"),
                [&library] { library.clearPlays(); });
    });
    const auto some = [clear, &library] { clear->setEnabled(library.songsHeardCount() > 0); };
    QObject::connect(&library, &Library::played, clear, some);
    some();
    section->addRow(new SettingRow(words("Listening history"), words("For Recently played and Recap"), clear),
                    words("Listening history Clear Recently played Recap"));
}

} // namespace olivia::ui::settings_pages
