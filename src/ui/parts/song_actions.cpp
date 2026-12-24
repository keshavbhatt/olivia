#include "ui/parts/song_actions.h"

#include "services/catalogue/match.h"
#include "services/library/library.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "ui/parts/motion.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/places.h"
#include "ui/parts/playlist_sheets.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMenu>
#include <QToolButton>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::SongMenu", text);
}

QString linkTo(const core::Song& song)
{
    return u"https://music.youtube.com/watch?v="_s + song.id;
}

} // namespace

LikeButton::LikeButton(const Music& music, const core::Song& song, QToolButton* button)
    : QObject(button)
    , m_music(music)
    , m_song(song)
    , m_button(button)
{
    button->setObjectName(u"likeButton"_s);
    connect(button, &QToolButton::clicked, this, &LikeButton::toggleLike);
    connect(&music.library, &services::Library::likedChanged, this, [this](const QString& songId) {
        if (songId.isEmpty() || songId == m_song.id) {
            refresh();
        }
    });
    refresh();
}

LikeButton::~LikeButton() = default;

void LikeButton::setSong(const core::Song& song)
{
    m_song = song;
    refresh();
}

void LikeButton::toggleLike()
{
    const bool liked = !m_music.library.isLiked(m_song.id);
    if (liked) {
        flyHeart(m_button);
    }
    m_music.library.setLiked(m_song, liked);
}

void LikeButton::refresh()
{
    const bool liked = m_music.library.isLiked(m_song.id);
    tk::ui::setButtonIcon(m_button, liked ? u"heart-solid"_s : u"heart"_s,
                          liked ? tk::ui::Tone::Accent : tk::ui::Tone::Muted);
    const QString name = liked ? tr("Unlike") : tr("Like");
    m_button->setAccessibleName(name);
    m_button->setToolTip(tk::ui::tipWithKey(name, m_button->shortcut()));
}

void turnAway(const Music& music, const core::Song& song, QWidget* window)
{
    const bool liked = music.library.isLiked(song.id);
    music.library.setNotForMe(song);
    music.playback.turnAway(song);
    tk::ui::showToast(window, words("Olivia will not pick %1 again").arg(song.title), words("Undo"),
                      [&library = music.library, song, liked] {
                          library.takeBackNotForMe(song.id);
                          library.setLiked(song, liked);
                      });
}

void turnAwayArtist(const Music& music, const core::Card& artist, bool away, QWidget* window)
{
    services::Library& library = music.library;
    const bool liked = library.isPageLiked(artist.id);
    if (!away) {
        library.takeBackArtist(artist.id);
        tk::ui::showToast(window, words("Olivia may pick %1 again").arg(artist.title));
        return;
    }
    library.setNotForMe(artist);
    tk::ui::showToast(window, words("Olivia will not pick %1 again").arg(artist.title), words("Undo"),
                      [&library, artist, liked] {
                          library.takeBackArtist(artist.id);
                          library.setLiked(artist, liked);
                      });
}

void findAnother(const Music& music, const core::Song& song, QWidget* window)
{
    const QString by = song.artists.isEmpty() ? QString() : song.artists.first().name;
    tk::ui::showToast(window, words("Looking for another %1...").arg(song.title));
    music.catalogue.searchSongs(QString(song.title + u' ' + by).trimmed())
        .then(window, [&library = music.library, song, by, window](const services::SongPage& page) {
            QList<core::Song> others = page.songs;
            others.removeIf([&library, &song](const core::Song& one) {
                return one.id == song.id || library.isGone(one.id);
            });
            const auto other =
                services::bestFor({.title = song.title, .artist = by, .length = song.length}, others);
            if (!other) {
                tk::ui::showToast(window, page.error == services::CatalogueError::None
                                              ? words("There is no other %1").arg(song.title)
                                              : words("Could not look for another one"));
                return;
            }
            library.swapSong(song, *other);
            tk::ui::showToast(window, words("Found another %1").arg(song.title), words("Undo"),
                              [&library, song, other] { library.swapSong(*other, song); });
        });
}

void openSongMenu(const Music& music, const core::Song& song, QWidget* button,
                  const std::function<void()>& remove, const std::function<void(QMenu*)>& addMore)
{
    using tk::ui::addMenuItem;
    auto* menu = new QMenu(button);
    QObject::connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    services::Playback& playback = music.playback;
    const bool plays = playback.player().song().id == song.id;
    if (core::isRadio(song.id)) {
        const bool likes = music.library.isLiked(song.id);
        QObject::connect(addMenuItem(menu, u"heart"_s, likes ? words("Unlike") : words("Like")),
                         &QAction::triggered, &music.library,
                         [&library = music.library, song, likes] { library.setLiked(song, !likes); });
        if (addMore) {
            addMore(menu);
        }
        tk::ui::popOver(menu, button, Qt::AlignLeft);
        return;
    }
    if (!plays) {
        QObject::connect(addMenuItem(menu, u"skip-forward"_s, words("Play next")), &QAction::triggered,
                         &playback, [&playback, song] { playback.playNext(song); });
        QObject::connect(addMenuItem(menu, u"list-plus"_s, words("Add to the queue")), &QAction::triggered,
                         &playback, [&playback, song] { playback.playLast(song); });
    }
    if (remove) {
        QObject::connect(addMenuItem(menu, u"x"_s, words("Remove from this playlist")), &QAction::triggered,
                         button->window(), remove);
    }
    QObject::connect(
        addMenuItem(menu, u"list-music"_s, words("Add to a playlist...")), &QAction::triggered, button,
        [music, song, button] { openAddToPlaylist(music, {song}, music.places.windowFor(button)); });
    QObject::connect(addMenuItem(menu, u"radio"_s, words("Start radio from this song")), &QAction::triggered,
                     &playback, [&playback, song] { playback.goOnFrom(song); });
    menu->addSeparator();
    const bool liked = music.library.isLiked(song.id);
    QObject::connect(addMenuItem(menu, u"heart"_s, liked ? words("Unlike") : words("Like")),
                     &QAction::triggered, &music.library,
                     [&library = music.library, song, liked] { library.setLiked(song, !liked); });
    QWidget* window = button->window();
    QObject::connect(addMenuItem(menu, u"ban"_s, words("Not for me")), &QAction::triggered, window,
                     [music, song, window] { turnAway(music, song, window); });
    if (!core::isFile(song.id)) {
        using State = services::OfflineSongs::State;
        services::OfflineSongs& offline = music.offline;
        const State state = offline.state(song.id);
        const QString text = state == State::Kept      ? words("Remove from offline")
                             : state == State::Waiting ? words("Stop keeping offline")
                                                       : words("Keep offline");
        QObject::connect(addMenuItem(menu, u"download"_s, text), &QAction::triggered, window,
                         [music, song, window, state] {
                             if (state == State::Kept) {
                                 removeFromOffline(music, {song}, window);
                             } else if (state == State::Waiting) {
                                 music.offline.remove({song.id});
                             } else {
                                 music.offline.keep({song}, song.title);
                                 tk::ui::showToast(window, words("Keeping %1 offline").arg(song.title));
                             }
                         });
    }
    menu->addSeparator();
    Places& places = music.places;
    if (!song.album.id.isEmpty()) {
        const core::Card album{.kind = core::Kind::Album,
                               .id = song.album.id,
                               .title = song.album.name,
                               .line = song.artistNames(),
                               .picture = song.cover};
        QObject::connect(addMenuItem(menu, u"disc-3"_s, words("Go to the album")), &QAction::triggered,
                         &places, [&places, album] { places.open(album); });
    }
    const auto artist =
        std::ranges::find_if(song.artists, [](const core::Credit& one) { return !one.id.isEmpty(); });
    if (artist != song.artists.end()) {
        const core::Card card{.kind = core::Kind::Artist, .id = artist->id, .title = artist->name};
        QObject::connect(addMenuItem(menu, u"user"_s, words("Go to the artist")), &QAction::triggered,
                         &places, [&places, card] { places.open(card); });
    }
    if (!core::isFile(song.id)) {
        QObject::connect(addMenuItem(menu, u"copy"_s, words("Copy link")), &QAction::triggered, window,
                         [song, window] {
                             QGuiApplication::clipboard()->setText(linkTo(song));
                             tk::ui::showToast(window, words("Link copied"));
                         });
    }
    if (addMore) {
        addMore(menu);
        tk::ui::popOver(menu, button, Qt::AlignLeft);
        return;
    }
    tk::ui::popUnder(menu, button);
}

QToolButton* likeButton(const Music& music, const core::Song& song)
{
    QToolButton* button =
        tk::ui::iconButton(u"heart"_s, words("Like"), {}, tk::ui::Kind::Flat, tk::ui::Size::Small);
    new LikeButton(music, song, button);
    return button;
}

QToolButton* moreButton(const Music& music, const core::Song& song, const std::function<void()>& remove)
{
    QToolButton* more = tk::ui::iconButton(u"ellipsis"_s, words("More for this song"), {}, tk::ui::Kind::Flat,
                                           tk::ui::Size::Small);
    more->setObjectName(u"songMenuButton"_s);
    QObject::connect(more, &QToolButton::clicked, more,
                     [music, song, more, remove] { openSongMenu(music, song, more, remove); });
    return more;
}

} // namespace olivia::ui
