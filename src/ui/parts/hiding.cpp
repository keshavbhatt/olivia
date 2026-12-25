#include "ui/parts/hiding.h"

#include "services/library/library.h"
#include "tk/ui/overlays.h"
#include "ui/parts/song_actions.h"

#include <QAction>
#include <QCoreApplication>
#include <QMenu>
#include <QWidget>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::HiddenSuggestions;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::Hiding", text);
}

/// The artist of a song or of a mix, when it is known which one that is.
std::optional<core::Card> artistOf(const core::Card& card)
{
    const core::Song song = card.song ? *card.song : card.songs.value(0);
    const auto one =
        std::ranges::find_if(song.artists, [](const core::Credit& artist) { return !artist.id.isEmpty(); });
    if (one == song.artists.end()) {
        return std::nullopt;
    }
    return core::Card{.kind = core::Kind::Artist, .id = one->id, .title = one->name};
}

} // namespace

void fillHideMenu(QMenu* menu, const Music& music, HiddenSuggestions::Shelf shelf, const QString& shelfTitle,
                  const core::Card& card, QWidget* home)
{
    using tk::ui::addMenuItem;
    HiddenSuggestions& hidden = music.library.hiddenOnHome();
    QObject::connect(addMenuItem(menu, u"eye-off"_s, words("Hide this suggestion")), &QAction::triggered,
                     home, [&hidden, card, home] {
                         hidden.setHidden(card, true);
                         tk::ui::showToast(home->window(), words("%1 is hidden from Home").arg(card.title),
                                           words("Undo"), [&hidden, card] { hidden.setHidden(card, false); });
                     });
    if (const std::optional<core::Card> artist = artistOf(card)) {
        QObject::connect(addMenuItem(menu, u"ban"_s, words("Never suggest %1").arg(artist->title)),
                         &QAction::triggered, home,
                         [music, artist, home] { turnAwayArtist(music, *artist, true, home->window()); });
    }
    menu->addSeparator();
    QObject::connect(addMenuItem(menu, u"x"_s, words("Hide the whole shelf")), &QAction::triggered, home,
                     [&hidden, shelf, shelfTitle, home] {
                         hidden.setHidden(shelf, true);
                         tk::ui::showToast(home->window(), words("%1 is hidden from Home").arg(shelfTitle),
                                           words("Undo"),
                                           [&hidden, shelf] { hidden.setHidden(shelf, false); });
                     });
}

} // namespace olivia::ui
