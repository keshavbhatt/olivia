#include "ui/pages/shelf_page.h"

#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_list.h"

#include <QPushButton>
#include <QScrollArea>
#include <QStackedLayout>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kMostRecent = 200;

/// The songs of the shelf, when there is nothing else on it.
QList<core::Song> songsOf(const core::Shelf& shelf)
{
    QList<core::Song> songs = shelf.songs;
    if (songs.isEmpty()) {
        for (const core::Card& card : shelf.cards) {
            if (!card.song) {
                return {};
            }
            songs.append(*card.song);
        }
    }
    return songs;
}

/// A column with the page's title over what scrolls.
QVBoxLayout* titled(QWidget* page, QWidget* head)
{
    using namespace tk::ui;
    auto* above = new QHBoxLayout;
    above->setContentsMargins(pad::page(), 0, pad::page(), 0);
    above->addWidget(head);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    column->addLayout(above);
    return column;
}

} // namespace

ShelfPage::ShelfPage(const Music& music, const core::Shelf& shelf, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_title(shelf.title)
    , m_head(new tk::ui::PageHead(shelf.title))
{
    setObjectName(u"shelfPage"_s);
    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    if (const QList<core::Song> songs = songsOf(shelf); !songs.isEmpty()) {
        addSongs(column, songs);
    } else {
        addInLine(column, new CardGrid(music, shelf.cards, CardGrid::Rows::All));
    }
    column->addStretch();
    titled(this, m_head)->addWidget(scrolled(page, column), 1);
}

ShelfPage::~ShelfPage() = default;

void ShelfPage::addSongs(QVBoxLayout* column, const QList<core::Song>& songs)
{
    const Playlist list{.songs = songs, .name = m_title, .subject = m_title};
    QPushButton* play =
        tk::ui::button(tr("Play all"), tk::ui::Kind::Default, tk::ui::Size::Default, u"play"_s);
    connect(play, &QPushButton::clicked, this, [this, list] { playAll(m_music, list, this); });
    m_head->addAction(play);
    new HeadFold(m_head);
    auto* rows = new SongList(m_music);
    rows->setSongs(songs);
    connect(rows, &SongList::songClicked, this,
            [this, list](int index) { m_music.playback.play(list.songs, index, list.name); });
    column->addWidget(rows);
}

RecentPage::RecentPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_clear(tk::ui::button(tr("Clear"), tk::ui::Kind::Default, tk::ui::Size::Default, u"x"_s))
    , m_songs(new SongList(music))
    , m_body(new QStackedLayout)
{
    setObjectName(u"recentPage"_s);
    m_clear->setToolTip(tr("Clear the listening history"));
    auto* head = new tk::ui::PageHead(tr("Recently played"));
    head->addAction(m_clear);
    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    column->addWidget(m_songs);
    column->addStretch();
    titled(this, head)->addLayout(m_body, 1);
    m_body->addWidget(scrolled(page, column));
    m_body->addWidget(scrolled(new tk::ui::EmptyState(u"music"_s, tr("Nothing played yet"),
                                                      tr("Songs you play are here to find again."))));

    connect(m_clear, &QPushButton::clicked, this, &RecentPage::clear);
    connect(m_songs, &SongList::songClicked, this,
            [this](int index) { m_music.playback.play(m_songs->songs().at(index)); });
    connect(&music.library, &services::Library::played, this, &RecentPage::refresh);
    refresh();
}

RecentPage::~RecentPage() = default;

void RecentPage::refresh()
{
    m_songs->setSongs(m_music.library.recentlyPlayed(kMostRecent));
    const bool some = !m_songs->songs().isEmpty();
    m_clear->setVisible(some);
    m_body->setCurrentIndex(some ? 0 : 1);
}

void RecentPage::clear()
{
    const QList<services::Library::Play> plays = m_music.library.clearPlays();
    tk::ui::showToast(window(), tr("The listening history is cleared."), tr("Undo"),
                      [&library = m_music.library, plays] { library.restorePlays(plays); });
}

} // namespace olivia::ui
