#include "core/settings/settings.h"
#include "services/offline/offline_songs.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/shared.h"
#include "ui/parts/music_folders.h"
#include "ui/parts/offline_parts.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_sheet.h"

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

QString keptText(const services::OfflineSongs& offline)
{
    const qsizetype kept = offline.keptCount();
    return kept == 0 ? words("None yet")
                     : words("%1, %2").arg(songCountText(kept), sizeText(offline.bytes()));
}

} // namespace

void fillLibrary(const Music& music, tk::ui::SettingsSheet* sheet, tk::ui::SettingsPage& page)
{
    using namespace tk::ui;
    using services::OfflineSongs;
    OfflineSongs& offline = music.offline;
    SettingsSection* section = onlySection(page, words("Library"));
    section->addRow(new MusicFolders(music),
                    words("Music folders Add a folder Look for new files by itself"));

    QPushButton* removeAll = button(words("Remove all"));
    removeAll->setObjectName(u"removeAllOffline"_s);
    QObject::connect(removeAll, &QPushButton::clicked, sheet, [music, sheet] {
        const bool keeps = music.settings.keepsLiked();
        askOver(sheet, words("Remove all offline songs?"),
                words("%1. They can still be played online.").arg(keptText(music.offline)) +
                    (keeps ? u' ' + words("Liked songs are not kept offline from then on.") : QString()),
                words("Remove"), [music] {
                    music.settings.setKeepsLiked(false);
                    music.offline.removeAll();
                });
    });
    auto* kept = new SettingRow(words("Songs kept offline"), {}, removeAll);
    const auto count = [kept, removeAll, &offline] {
        kept->setNote(keptText(offline));
        removeAll->setEnabled(!offline.songs().isEmpty());
    };
    QObject::connect(&offline, &OfflineSongs::changed, kept, count);
    count();
    section->addRow(kept, words("Songs kept offline Remove all"));

    Settings& settings = music.settings;
    Switch* liked = section->addSwitch(words("Keep liked songs offline"));
    liked->setObjectName(u"keepsLiked"_s);
    const auto follow = [liked, &settings] { liked->setChecked(settings.keepsLiked()); };
    QObject::connect(&settings, &Settings::keepsLikedChanged, liked, follow);
    follow();
    QObject::connect(liked, &QAbstractButton::toggled, &settings, &Settings::setKeepsLiked);
}

} // namespace olivia::ui::settings_pages
