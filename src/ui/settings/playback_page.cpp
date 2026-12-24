#include "core/settings/settings.h"
#include "services/offline/heard_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/shared.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/output_choice.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_sheet.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QPushButton>

using namespace Qt::StringLiterals;

namespace olivia::ui::settings_pages {

using core::Settings;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Settings", text);
}

QString roomText(int megabytes)
{
    constexpr int kGigabyte = 1000;
    if (megabytes == 0) {
        return words("None");
    }
    return megabytes % kGigabyte == 0 ? words("%1 GB").arg(megabytes / kGigabyte)
                                      : words("%1 MB").arg(megabytes);
}

/// In MB.
constexpr int kSpaces[] = {0, 500, 1000, 2000, 5000, 10000};

void addHeard(const Music& music, tk::ui::SettingsSection& section)
{
    using namespace tk::ui;
    Settings& settings = music.settings;
    Field* space = Field::combo(words("Space for songs already heard"));
    QComboBox* list = space->comboBox();
    list->setObjectName(u"heardSpace"_s);
    for (const int megabytes : kSpaces) {
        list->addItem(roomText(megabytes), megabytes);
    }
    if (list->findData(settings.heardSpace()) < 0) {
        list->addItem(roomText(settings.heardSpace()), settings.heardSpace());
    }
    list->setCurrentIndex(list->findData(settings.heardSpace()));
    QObject::connect(list, &QComboBox::activated, &settings,
                     [list, &settings] { settings.setHeardSpace(list->currentData().toInt()); });
    QPushButton* empty = button(words("Empty"), Kind::Default, Size::Small);
    empty->setObjectName(u"emptyHeard"_s);
    QObject::connect(empty, &QPushButton::clicked, &music.heard, &services::HeardSongs::empty);
    const auto show = [space, empty, &heard = music.heard] {
        const qint64 bytes = heard.bytes();
        space->setHelp(bytes > 0
                           ? words("They start at once when played again. In use: %1.").arg(sizeText(bytes))
                           : words("They start at once when played again."));
        empty->setEnabled(bytes > 0);
    };
    QObject::connect(&music.heard, &services::HeardSongs::changed, space, show);
    show();
    section.addRow(space, words("Space for songs already heard cache"));
    auto* foot = new QWidget;
    auto* row = new QHBoxLayout(foot);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(empty);
    row->addStretch(1);
    section.addRow(foot, words("Empty the space for songs already heard cache"));
}

} // namespace

void fillPlayback(const Music& music, tk::ui::SettingsPage& page)
{
    using namespace tk::ui;
    Settings& settings = music.settings;
    SettingsSection* section = onlySection(page, words("Playback"));
    // In the order of Settings::Quality.
    Field* quality = Field::combo(words("Sound quality"), {words("Best"), words("Medium"), words("Low")});
    quality->setHelp(
        words("Best is about 1 MB a minute, Low a third of that. It counts from the next song on."));
    QComboBox* qualities = quality->comboBox();
    qualities->setObjectName(u"quality"_s);
    qualities->setCurrentIndex(static_cast<int>(settings.quality()));
    QObject::connect(qualities, &QComboBox::activated, &settings,
                     [&settings](int index) { settings.setQuality(static_cast<Settings::Quality>(index)); });
    section->addRow(quality, words("Sound quality"));
    Field* output = Field::combo(words("Play through"));
    offerOutputs(output->comboBox(), music.playback.player(), settings);
    section->addRow(output, words("Play through output device"));
    Switch* skips = section->addSwitch(words("Skip parts that are not music"),
                                       words("Talking and silence in music videos, from SponsorBlock"));
    skips->setObjectName(u"skipsOther"_s);
    skips->setMiddle(true);
    skips->setChecked(settings.skipsOther());
    QObject::connect(skips, &QAbstractButton::toggled, &settings, &Settings::setSkipsOther);
    Switch* starts = section->addSwitch(words("Start playing when Olivia opens"),
                                        words("Off: the last song waits where it stopped"));
    starts->setMiddle(true);
    starts->setChecked(settings.startsPlaying());
    QObject::connect(starts, &QAbstractButton::toggled, &settings, &Settings::setStartsPlaying);
    addHeard(music, *section);
}

} // namespace olivia::ui::settings_pages
