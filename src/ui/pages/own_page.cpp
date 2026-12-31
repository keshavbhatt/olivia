#include "ui/pages/own_page.h"

#include "services/catalogue/match.h"
#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "ui/parts/cover.h"
#include "ui/parts/hero.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/places.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/playlist_cards.h"
#include "ui/parts/playlist_sheets.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_list.h"
#include "ui/parts/time_text.h"

#include <QMenu>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Song;
using services::CatalogueError;
using services::Playlists;

namespace {

constexpr int kCover = 164;
/// Songs offered at a time.
constexpr qsizetype kOffered = 4;
constexpr int kMostKnown = 60;

} // namespace

OwnPage::OwnPage(const Music& music, qint64 id, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_playlist{.id = id}
    , m_update(music.catalogue)
    , m_hero(new Hero(music.covers, kCover))
    , m_keep(new KeepOffline(music, tr("the playlist"), this))
    , m_play(tk::ui::button(tr("Play"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"play-solid"_s))
    , m_shuffle(tk::ui::button(tr("Shuffle"), tk::ui::Kind::Default, tk::ui::Size::Default, u"shuffle"_s))
    , m_more(tk::ui::iconButton(u"ellipsis"_s, tr("More")))
    , m_songs(new SongList(music))
    , m_offerPart(new QWidget)
    , m_offerHead(new ShelfHead({}))
    , m_offers(new SongList(music))
{
    using namespace tk::ui;
    setObjectName(u"ownPage"_s);
    m_hero->cover().setStandIn(u"list-music"_s);
    addActions();
    m_songs->setOwn(true);
    m_songs->setFindShown(true);
    m_offers->setOffer([this](const Song& song) {
        m_found.removeOne(song);
        m_music.library.playlists().addSongs(m_playlist.id, {song});
    });
    m_offerHead->setAllText(tr("Other songs"));
    m_offerHead->setAllShown(true);
    auto* offers = new QVBoxLayout(m_offerPart);
    offers->setContentsMargins(0, 0, 0, 0);
    offers->setSpacing(gap::items());
    addInLine(offers, m_offerHead);
    offers->addWidget(m_offers);

    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    addInLine(column, m_hero);
    addInLine(column, m_keep->progress());
    column->addWidget(m_songs);
    column->addWidget(m_offerPart);
    column->addStretch();
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, gap::tight(), 0, 0);
    all->addWidget(scrolled(page, column));

    connect(m_songs, &SongList::songClicked, this,
            [this](int index) { m_music.playback.play(m_songs->songs(), index, m_playlist.name); });
    connect(m_songs, &SongList::moved, this, &OwnPage::move);
    connect(m_songs, &SongList::removeAsked, this, &OwnPage::takeOut);
    connect(m_offers, &SongList::songClicked, this,
            [this](int index) { m_music.playback.play(m_offers->songs().at(index)); });
    connect(m_offerHead, &ShelfHead::allClicked, this, [this] {
        m_found.remove(0, std::min(kOffered, m_found.size()));
        if (m_found.isEmpty()) {
            findOffers();
        } else {
            showOffers();
        }
    });
    connect(&m_update, &services::PlaylistImport::finished, this, &OwnPage::onUpdated);
    connect(&music.library.playlists(), &Playlists::changed, this, &OwnPage::refresh);
    connect(&music.playback.player(), &services::Player::stateChanged, this, &OwnPage::showPlaying);
    connect(&music.playback, &services::Playback::queueChanged, this, &OwnPage::showPlaying);
    m_offerPart->hide();
    refresh();
    findOffers();
}

OwnPage::~OwnPage() = default;

void OwnPage::addActions()
{
    m_play->setObjectName(u"playOwn"_s);
    m_more->setObjectName(u"ownMenu"_s);
    QToolButton* edit = tk::ui::iconButton(u"pencil"_s, tr("Name and picture"));
    edit->setObjectName(u"editPlaylist"_s);
    connect(m_play, &QPushButton::clicked, this, &OwnPage::onPlay);
    connect(m_shuffle, &QPushButton::clicked, this, [this] {
        shuffleAll(m_music,
                   {.songs = m_songs->songs(), .name = m_playlist.name, .subject = tr("The playlist")}, this);
    });
    connect(edit, &QToolButton::clicked, this, [this] { openSheet(false); });
    connect(m_more, &QToolButton::clicked, this, &OwnPage::openMenu);
    for (QWidget* action : {static_cast<QWidget*>(m_play), static_cast<QWidget*>(m_shuffle),
                            static_cast<QWidget*>(m_keep->button()), static_cast<QWidget*>(edit),
                            static_cast<QWidget*>(m_more)}) {
        m_hero->addAction(action);
    }
}

void OwnPage::refresh()
{
    const Playlists& playlists = m_music.library.playlists();
    const std::optional<Playlists::Playlist> now = playlists.playlist(m_playlist.id);
    if (!now) {
        m_music.places.leave(this);
        return;
    }
    m_playlist = *now;
    if (const QList<Song> songs = playlists.songs(m_playlist.id); songs != m_songs->songs()) {
        m_songs->setSongs(songs);
    }
    showHero();
    showOffers();
}

void OwnPage::showHero()
{
    const QList<Song>& songs = m_songs->songs();
    QString folder;
    const QList<Playlists::Folder> folders = m_music.library.playlists().folders();
    if (const auto in = std::ranges::find(folders, m_playlist.folder, &Playlists::Folder::id);
        in != folders.end()) {
        folder = in->name;
    }
    m_hero->setKind(folder.isEmpty() ? tr("Playlist") : tr("Playlist in %1").arg(folder));
    m_hero->setTitle(m_playlist.name);
    m_hero->setLine(songs.isEmpty() ? songCount(0) : songsInWords(songs));
    if (m_playlist.picture.isEmpty()) {
        QList<QUrl> covers;
        const QList<Song> faces = m_music.library.playlists().faces(m_playlist.id);
        for (const Song& song : faces) {
            covers.append(song.cover);
        }
        m_hero->cover().setCovers(covers);
    } else {
        m_hero->cover().setCover(m_playlist.picture);
    }
    m_keep->setSongs(songs, m_playlist.name);
    m_play->setVisible(!songs.isEmpty());
    m_shuffle->setVisible(songs.size() > 1);
    m_songs->setVisible(!songs.isEmpty());
    showPlaying();
}

bool OwnPage::isPlayingHere() const
{
    const Song& song = m_music.playback.player().song();
    return m_music.playback.queue().listName() == m_playlist.name &&
           std::ranges::any_of(m_songs->songs(), [&song](const Song& one) { return one.id == song.id; });
}

void OwnPage::showPlaying()
{
    const bool plays = isPlayingHere() && m_music.playback.player().isGoing();
    tk::ui::setButtonIcon(m_play, plays ? u"pause-solid"_s : u"play-solid"_s);
    m_play->setText(plays ? tr("Pause") : tr("Play"));
}

void OwnPage::onPlay()
{
    if (isPlayingHere()) {
        m_music.playback.player().toggle();
    } else {
        playAll(m_music, {.songs = m_songs->songs(), .name = m_playlist.name, .subject = tr("The playlist")},
                this);
    }
}

void OwnPage::openSheet(bool forFolder)
{
    auto* sheet = new PlaylistSheet(m_music, m_playlist, window());
    if (forFolder) {
        sheet->startWithFolder();
    }
    sheet->open(window());
}

void OwnPage::openMenu()
{
    using tk::ui::addMenuItem;
    auto* menu = new QMenu(m_more);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    connect(addMenuItem(menu, u"pin"_s, m_playlist.pinned ? tr("Unpin") : tr("Pin to the top")),
            &QAction::triggered, this, [this] {
                Playlists::Playlist changed = m_playlist;
                changed.pinned = !changed.pinned;
                m_music.library.playlists().change(changed);
                tk::ui::showToast(window(), changed.pinned
                                                ? tr("%1 stands first in Playlists").arg(changed.name)
                                                : tr("%1 is not pinned any more").arg(changed.name));
            });
    connect(addMenuItem(menu, u"folder"_s, tr("Move to a folder...")), &QAction::triggered, this,
            [this] { openSheet(true); });
    if (!m_songs->songs().isEmpty()) {
        connect(addMenuItem(menu, u"list-plus"_s, tr("Add to the queue")), &QAction::triggered, this, [this] {
            for (const Song& song : m_songs->songs()) {
                m_music.playback.playLast(song);
            }
            tk::ui::showToast(window(), tr("%1 is in your queue").arg(m_playlist.name));
        });
    }
    if (!m_playlist.link.isEmpty()) {
        connect(addMenuItem(menu, u"refresh-cw"_s, tr("Update from its link")), &QAction::triggered, this,
                &OwnPage::updateFromLink);
    }
    menu->addSeparator();
    connect(addMenuItem(menu, u"trash"_s, tr("Delete the playlist...")), &QAction::triggered, this,
            &OwnPage::askToDelete);
    tk::ui::popUnder(menu, m_more);
}

void OwnPage::askToDelete()
{
    tk::ui::confirmDestructive(
        window(), tr("Delete the playlist?"),
        tr("%1 and its order go. The songs stay where they are.").arg(m_playlist.name), tr("Delete"),
        [&playlists = m_music.library.playlists(), id = m_playlist.id] { playlists.remove(id); });
}

void OwnPage::move(int from, int to)
{
    QList<Song> songs = m_songs->songs();
    songs.move(from, to);
    m_music.library.playlists().setSongs(m_playlist.id, songs);
}

void OwnPage::takeOut(int index)
{
    const QList<Song> before = m_songs->songs();
    QList<Song> left = before;
    const Song gone = left.takeAt(index);
    Playlists& playlists = m_music.library.playlists();
    playlists.setSongs(m_playlist.id, left);
    tk::ui::showToast(window(), tr("%1 is out of %2").arg(gone.title, m_playlist.name), tr("Undo"),
                      [&playlists, id = m_playlist.id, before] { playlists.setSongs(id, before); });
}

void OwnPage::updateFromLink()
{
    tk::ui::showToast(window(), tr("Looking for new songs..."), {}, {}, tk::ui::State::Busy);
    m_update.readPage(m_playlist.link);
}

void OwnPage::onUpdated()
{
    if (m_update.error() != CatalogueError::None) {
        tk::ui::showToast(
            window(), tr("Could not reach the playlist behind the link."), tr("Try again"),
            [this] { updateFromLink(); }, tk::ui::State::Error);
        return;
    }
    const qsizetype added = m_music.library.playlists().addSongs(m_playlist.id, m_update.songs());
    tk::ui::showToast(window(), added == 0   ? tr("No new songs")
                                : added == 1 ? tr("1 new song")
                                             : tr("%1 new songs").arg(added));
}

void OwnPage::findOffers()
{
    const QList<Song>& songs = m_songs->songs();
    if (!songs.isEmpty()) {
        const Song& like = songs.at(QRandomGenerator::global()->bounded(songs.size()));
        services::songsLike(m_music.catalogue, like, this).then(this, [this](const services::SongPage& page) {
            takeOffers(page.songs);
        });
        return;
    }
    const QList<Song> known = m_music.library.known(kMostKnown);
    if (known.size() >= kOffered) {
        takeOffers(known);
        return;
    }
    m_music.catalogue.chart({}).then(this,
                                     [this](const services::ChartAnswer& chart) { takeOffers(chart.songs); });
}

void OwnPage::takeOffers(const QList<Song>& songs)
{
    m_found = songs;
    showOffers();
}

void OwnPage::showOffers()
{
    const QList<Song>& here = m_songs->songs();
    m_found.removeIf([this, &here](const Song& song) {
        return m_music.library.isNotForMe(song) ||
               std::ranges::any_of(here, [&song](const Song& one) { return one.id == song.id; });
    });
    m_offerHead->setTitle(here.isEmpty() ? tr("Songs to start with") : tr("Songs that would fit"));
    m_offers->setSongs(m_found.first(std::min(kOffered, m_found.size())));
    m_offerPart->setVisible(!m_found.isEmpty());
}

} // namespace olivia::ui
