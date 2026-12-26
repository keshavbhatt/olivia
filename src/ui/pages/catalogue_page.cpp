#include "ui/pages/catalogue_page.h"

#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/failed.h"
#include "ui/parts/hero.h"
#include "ui/parts/motion.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/places.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_list.h"
#include "ui/parts/time_text.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Kind;
using services::CatalogueError;

namespace {

constexpr int kCover = 196;
constexpr int kPerson = 164;
/// A playlist is read to its end, but not one without an end.
constexpr qsizetype kMostSongs = services::Playback::kMostInList;

QString namesOf(const QList<core::Credit>& artists)
{
    core::Song song;
    song.artists = artists;
    return song.artistNames();
}

/// "72.4M monthly audience" in better words; anything else as it came.
QString listeners(const QString& line)
{
    static const QString kAudience = u" monthly audience"_s;
    return line.endsWith(kAudience)
               ? CataloguePage::tr("%1 listeners a month").arg(line.chopped(kAudience.size()))
               : line;
}

QString linkTo(const core::Card& about)
{
    const QString list = about.id.startsWith(u"VL") ? about.id.sliced(2) : about.id;
    return about.kind == Kind::Playlist ? QString(u"https://music.youtube.com/playlist?list="_s + list)
                                        : QString(u"https://music.youtube.com/browse/"_s + about.id);
}

} // namespace

CataloguePage::CataloguePage(const Music& music, const core::Card& about, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_page{.about = about}
    , m_hero(new Hero(music.covers, about.kind == Kind::Artist ? kPerson : kCover))
    , m_keep(new KeepOffline(music, about.kind == Kind::Album ? tr("the album") : tr("the playlist"), this))
    , m_play(tk::ui::button(tr("Play"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"play-solid"_s))
    , m_second(
          about.kind == Kind::Artist
              ? tk::ui::button(tr("Start radio"), tk::ui::Kind::Default, tk::ui::Size::Default, u"radio"_s)
              : tk::ui::button(tr("Shuffle"), tk::ui::Kind::Default, tk::ui::Size::Default, u"shuffle"_s))
    , m_heart(tk::ui::iconButton(u"heart"_s, tr("Like")))
    , m_more(tk::ui::iconButton(u"ellipsis"_s, tr("More")))
    , m_column(nullptr)
{
    setObjectName(u"cataloguePage"_s);
    auto* page = new QWidget;
    m_column = pageColumn(page);
    m_hero->cover().setRound(about.kind == Kind::Artist);
    addActions();
    addInLine(m_column, m_hero);
    addInLine(m_column, m_keep->progress());
    m_column->addStretch();
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, tk::ui::gap::tight(), 0, 0);
    all->addWidget(scrolled(page, m_column));

    connect(&music.library, &services::Library::likedPageChanged, this, &CataloguePage::showLike);
    connect(&music.playback.player(), &services::Player::stateChanged, this, &CataloguePage::showPlaying);
    connect(&music.playback, &services::Playback::queueChanged, this, &CataloguePage::showPlaying);
    showHero();
    load();
}

CataloguePage::~CataloguePage() = default;

void CataloguePage::addActions()
{
    m_play->setObjectName(u"playPage"_s);
    m_heart->setObjectName(u"likePage"_s);
    connect(m_play, &QPushButton::clicked, this, &CataloguePage::onPlay);
    connect(m_second, &QPushButton::clicked, this, [this] {
        if (m_page.about.kind == Kind::Artist) {
            startRadio();
        } else {
            shuffleAll(m_music, playlistOf(m_page), this);
        }
    });
    connect(m_heart, &QToolButton::clicked, this, [this] {
        core::Card card = m_page.about;
        if (card.kind == Kind::Album && !m_page.artists.isEmpty()) {
            card.line = namesOf(m_page.artists);
        }
        m_music.library.setLiked(card, !m_music.library.isPageLiked(card.id));
    });
    connect(m_more, &QToolButton::clicked, this, &CataloguePage::openMenu);

    for (QWidget* action : {static_cast<QWidget*>(m_play), static_cast<QWidget*>(m_second),
                            static_cast<QWidget*>(m_keep->button()), static_cast<QWidget*>(m_heart),
                            static_cast<QWidget*>(m_more)}) {
        m_hero->addAction(action);
    }
}

void CataloguePage::showHero()
{
    const core::Card& about = m_page.about;
    const QList<core::Song> songs = m_page.songs();
    m_hero->cover().setCover(about.picture);
    m_hero->setTitle(about.title);
    if (about.kind == Kind::Artist) {
        m_hero->setLine(m_ready ? listeners(about.line) : QString());
    } else {
        const QString kind = about.kind == Kind::Album ? tr("Album") : tr("Playlist");
        m_hero->setKind(m_ready && !about.line.isEmpty() ? QString(kind + u", "_s + about.line) : kind);
        const QString by = namesOf(m_page.artists);
        const QString count = songs.isEmpty() ? QString() : songsInWords(songs);
        m_hero->setLine(by.isEmpty() || count.isEmpty() ? QString(by + count)
                                                        : QString(by + u" \u2022 "_s + count));
        if (!m_ready) {
            m_hero->setLine(about.line);
        }
    }
    if (about.kind != Kind::Artist) {
        m_keep->setSongs(songs, about.title);
    }
    m_play->setEnabled(!songs.isEmpty());
    m_second->setEnabled(about.kind == Kind::Artist ? !m_page.radio.isEmpty() : songs.size() > 1);
    m_more->setEnabled(m_ready);
    m_heart->setEnabled(m_ready);
    showLike();
    showPlaying();
}

void CataloguePage::showLike()
{
    const bool liked = m_music.library.isPageLiked(m_page.about.id);
    tk::ui::setButtonIcon(m_heart, liked ? u"heart-solid"_s : u"heart"_s,
                          liked ? tk::ui::Tone::Accent : tk::ui::Tone::Text);
    m_heart->setAccessibleName(liked ? tr("Unlike") : tr("Like"));
    m_heart->setToolTip(tk::ui::plainTip(m_heart->accessibleName()));
}

bool CataloguePage::isPlayingHere() const
{
    const core::Song& song = m_music.playback.player().song();
    const QList<core::Song> songs = m_page.songs();
    return !song.id.isEmpty() && m_music.playback.queue().listName() == playlistOf(m_page).name &&
           std::ranges::any_of(songs, [&song](const core::Song& one) { return one.id == song.id; });
}

void CataloguePage::showPlaying()
{
    const bool plays = isPlayingHere() && m_music.playback.player().isGoing();
    tk::ui::setButtonIcon(m_play, plays ? u"pause-solid"_s : u"play-solid"_s);
    m_play->setText(plays ? tr("Pause") : tr("Play"));
}

void CataloguePage::onPlay()
{
    if (isPlayingHere()) {
        m_music.playback.player().toggle();
    } else {
        playAll(m_music, playlistOf(m_page), this);
    }
}

void CataloguePage::startRadio()
{
    m_second->setEnabled(false);
    m_music.catalogue.radio(m_page.radio).then(this, [this](const services::SongPage& page) {
        m_second->setEnabled(true);
        if (page.songs.isEmpty()) {
            tk::ui::showToast(window(), tr("Could not start the radio."), {}, {}, tk::ui::State::Error);
            return;
        }
        playAll(
            m_music,
            {.songs = page.songs, .name = tr("%1 radio").arg(m_page.about.title), .subject = tr("The radio")},
            this);
    });
}

void CataloguePage::openMenu()
{
    using tk::ui::addMenuItem;
    auto* menu = new QMenu(m_more);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    const QList<core::Song> songs = m_page.songs();
    if (!songs.isEmpty()) {
        connect(addMenuItem(menu, u"list-plus"_s, tr("Add to the queue")), &QAction::triggered, this,
                [this, songs] {
                    for (const core::Song& song : songs) {
                        m_music.playback.playLast(song);
                    }
                    tk::ui::showToast(window(), songs.size() == 1
                                                    ? tr("1 song is in your queue")
                                                    : tr("%1 songs are in your queue").arg(songs.size()));
                });
    }
    if (!m_page.artists.isEmpty() && !m_page.artists.first().id.isEmpty()) {
        const core::Credit artist = m_page.artists.first();
        connect(addMenuItem(menu, u"user"_s, tr("Go to the artist")), &QAction::triggered, this,
                [this, artist] {
                    m_music.places.open({.kind = Kind::Artist, .id = artist.id, .title = artist.name});
                });
    }
    if (const core::Card& artist = m_page.about; artist.kind == Kind::Artist) {
        const bool away = m_music.library.isArtistNotForMe(artist.id);
        connect(addMenuItem(menu, u"ban"_s, away ? tr("Allow again") : tr("Not for me")), &QAction::triggered,
                this, [this, artist, away] { turnAwayArtist(m_music, artist, !away, window()); });
    }
    connect(addMenuItem(menu, u"copy"_s, tr("Copy link")), &QAction::triggered, this, [this] {
        QGuiApplication::clipboard()->setText(linkTo(m_page.about));
        tk::ui::showToast(window(), tr("Link copied"));
    });
    tk::ui::popUnder(menu, m_more);
}

void CataloguePage::load()
{
    showBody(tk::ui::busyLine(tr("Getting the songs..."), true));
    m_music.catalogue.open(m_page.about.id).then(this, [this](const services::PageAnswer& answer) {
        onAnswer(answer);
    });
}

void CataloguePage::onAnswer(const services::PageAnswer& answer)
{
    if (answer.error != CatalogueError::None) {
        showBody(makeFailed(m_music, tr("Could not open this page"), answer.error, [this] { load(); }));
        return;
    }
    const core::Card known = m_page.about;
    m_page = answer.page;
    m_page.about.kind = known.kind;
    if (m_page.about.title.isEmpty()) {
        m_page.about.title = known.title;
    }
    if (!m_page.about.picture.isValid()) {
        m_page.about.picture = known.picture;
    }
    m_ready = true;
    showHero();
    showBody(makeBody());
    if (const QList<core::Song> songs = m_page.songs(); !songs.isEmpty()) {
        m_music.playback.hint(songs.first());
    }
    loadMore();
}

void CataloguePage::loadMore()
{
    if (m_page.about.kind != Kind::Playlist || m_page.next.isEmpty() || m_songs == nullptr ||
        m_songs->songs().size() >= kMostSongs) {
        return;
    }
    m_music.catalogue.morePage(m_page.next).then(this, [this](const services::PageAnswer& answer) {
        const QList<core::Song> songs = answer.page.songs();
        m_page.next = answer.page.next;
        if (songs.isEmpty()) {
            return;
        }
        for (core::Shelf& shelf : m_page.shelves) {
            if (!shelf.songs.isEmpty()) {
                shelf.songs += songs;
                break;
            }
        }
        m_songs->addSongs(songs);
        showHero();
        loadMore();
    });
}

void CataloguePage::showBody(QWidget* body)
{
    fadeOver(this, Pace::Quick);
    if (m_body != nullptr) {
        m_body->hide();
        m_body->deleteLater();
    }
    m_body = body;
    m_column->insertWidget(1, body);
}

void CataloguePage::addSongs(QVBoxLayout* column)
{
    const Kind kind = m_page.about.kind;
    m_songs = new SongList(m_music, kind == Kind::Album ? SongList::Look::Numbers : SongList::Look::Covers);
    m_songs->setSongs(m_page.songs());
    connect(m_songs, &SongList::songClicked, this, [this](int index) {
        const Playlist list = playlistOf(m_page);
        m_music.playback.play(m_songs->songs(), index, list.name, list.rest);
    });
    column->addWidget(m_songs);
}

QWidget* CataloguePage::makeBody()
{
    auto* body = new QWidget;
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::sections());
    m_songs = nullptr;
    for (const core::Shelf& shelf : std::as_const(m_page.shelves)) {
        if (!shelf.songs.isEmpty() && m_songs == nullptr) {
            auto* songs = new QVBoxLayout;
            songs->setSpacing(tk::ui::gap::items());
            if (m_page.about.kind == Kind::Artist) {
                addInLine(songs, new ShelfHead(tr("Top songs")));
            }
            addSongs(songs);
            column->addLayout(songs);
        }
        if (!shelf.cards.isEmpty()) {
            core::Shelf shown = shelf;
            if (shown.title == u"Fans might also like"_s) {
                shown.title = tr("You may also like");
            } else if (shown.title == u"Releases for you"_s) {
                shown.title = tr("More to hear");
            }
            addInLine(column, new CardShelf(m_music, shown));
        }
    }
    if (m_page.shelves.isEmpty()) {
        addInLine(column, new tk::ui::Paragraph(tr("There is nothing to play here.")));
    }
    return body;
}

} // namespace olivia::ui
