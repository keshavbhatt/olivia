#include "ui/pages/search_page.h"

#include "services/files/own_files.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/cover.h"
#include "ui/parts/failed.h"
#include "ui/parts/motion.h"
#include "ui/parts/music_folders.h"
#include "ui/parts/places.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/play_button.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_list.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Kind;
using services::CatalogueError;

namespace {

constexpr int kBestCover = 132;
/// Of the songs, beside everything else that was found.
constexpr qsizetype kFirstSongs = 4;
constexpr qsizetype kFirstFiles = 3;

Kind kindOf(int tab)
{
    switch (tab) {
    case SearchPage::Albums:
        return Kind::Album;
    case SearchPage::Artists:
        return Kind::Artist;
    case SearchPage::Playlists:
        return Kind::Playlist;
    default:
        return Kind::Song;
    }
}

} // namespace

SearchPage::SearchPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead({}))
    , m_tabs(new tk::ui::SegmentBox(
          {tr("All"), tr("Songs"), tr("Albums"), tr("Artists"), tr("Playlists"), tr("Your files")}, All))
    , m_column(new QVBoxLayout(this))
{
    using namespace tk::ui;
    setObjectName(u"searchPage"_s);
    m_column->setContentsMargins(0, gap::tight(), 0, 0);
    m_column->setSpacing(gap::groups());
    auto* head = new QVBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->setSpacing(gap::groups());
    head->addWidget(m_head);
    head->addWidget(m_tabs, 0, Qt::AlignLeading);
    m_column->addLayout(head);
    connect(m_tabs->group(), &QButtonGroup::idToggled, this, [this](int /*tab*/, bool on) {
        if (on) {
            find();
        }
    });
    connect(&m_music.files, &services::OwnFiles::changed, this, [this] {
        if (m_tabs->current() == Files && !m_words.isEmpty()) {
            showFiles();
        }
    });
}

SearchPage::~SearchPage() = default;

void SearchPage::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    // Six names in a large text size are wider than the smallest window.
    m_tabs->setSmall(false);
    m_tabs->setSmall(m_tabs->sizeHint().width() > width() - (2 * tk::ui::pad::page()));
}

void SearchPage::search(const QString& words)
{
    m_words = words;
    m_head->setTitle(tr("\u201c%1\u201d").arg(words));
    if (m_tabs->current() == All) {
        find();
    } else {
        m_tabs->setCurrent(All);
    }
}

void SearchPage::find()
{
    if (m_words.isEmpty()) {
        return;
    }
    if (m_tabs->current() == Files) {
        ++m_asked;
        showFiles();
        return;
    }
    showBody(waiting());
    const int asked = ++m_asked;
    if (m_tabs->current() == All) {
        findAll(asked);
        return;
    }
    m_music.catalogue.search(m_words, kindOf(m_tabs->current()))
        .then(this, [this, asked](const services::PageAnswer& answer) {
            if (asked == m_asked) {
                onKind(answer);
            }
        });
}

void SearchPage::showFiles()
{
    const QList<core::Song> songs = m_music.files.find(m_words);
    if (songs.isEmpty() && m_music.files.folders().isEmpty()) {
        auto* none = new tk::ui::EmptyState(
            u"folder"_s, tr("Play the music you already have"),
            tr("Choose a folder. Olivia reads the names and covers, and leaves the files as they are."));
        QPushButton* choose = tk::ui::button(tr("Choose a folder"), tk::ui::Kind::Primary,
                                             tk::ui::Size::Default, u"folder-open"_s);
        connect(choose, &QPushButton::clicked, this, [this] { chooseMusicFolder(m_music, window()); });
        none->addAction(choose);
        showBody(scrolled(none));
        return;
    }
    if (songs.isEmpty()) {
        showBody(nothing());
        return;
    }
    auto* page = new QWidget;
    auto* column = pageColumn(page);
    column->addWidget(songList(songs));
    column->addStretch();
    showBody(scrolled(page, column));
}

QWidget* SearchPage::onlyHere(const QList<core::Song>& songs)
{
    const QString words = tr("Offline: only songs on this computer are searched.");
    auto* page = new QWidget;
    auto* column = pageColumn(page);
    if (m_music.connection.isTurnedOff()) {
        auto* line = new tk::ui::Paragraph(words);
        tk::ui::setTone(line, tk::ui::Tone::Muted);
        addInLine(column, line);
    } else {
        auto* note = new tk::ui::NoteBox(tk::ui::State::Note, words, tr("Try again"));
        connect(note, &tk::ui::NoteBox::actionTriggered, this, &SearchPage::find);
        addInLine(column, note);
    }
    column->addWidget(songs.isEmpty() ? nothing() : songList(songs), songs.isEmpty() ? 1 : 0);
    if (!songs.isEmpty()) {
        column->addStretch();
    }
    return scrolled(page, column);
}

void SearchPage::findAll(int asked)
{
    // The mixed answer names songs without their album and length, so those are asked for too.
    const QFuture<services::SongPage> songs = m_music.catalogue.searchSongs(m_words);
    const QFuture<services::PageAnswer> mixed = m_music.catalogue.searchAll(m_words);
    QtFuture::whenAll(songs, mixed).then(this, [this, asked, songs, mixed](const auto& /*both*/) {
        if (asked == m_asked) {
            onAll(songs.result(), mixed.result());
        }
    });
}

void SearchPage::onAll(const services::SongPage& songs, const services::PageAnswer& mixed)
{
    if (songs.songs.isEmpty() && mixed.page.shelves.isEmpty()) {
        const CatalogueError error = songs.error != CatalogueError::None ? songs.error : mixed.error;
        if (error != CatalogueError::None) {
            showBody(failed(error));
            return;
        }
        if (m_music.files.find(m_words).isEmpty()) {
            showBody(nothing());
            return;
        }
    }
    auto* page = new QWidget;
    auto* column = pageColumn(page);
    std::optional<core::Card> best = mixed.page.best;
    if (!best && !songs.songs.isEmpty()) {
        const core::Song& first = songs.songs.first();
        best = core::Card{.kind = Kind::Song,
                          .id = first.id,
                          .title = first.title,
                          .line = first.artistNames(),
                          .picture = first.cover,
                          .song = first};
    }
    if (best) {
        addInLine(column, bestMatch(*best));
    }
    if (!songs.songs.isEmpty()) {
        m_music.playback.hint(best && best->song ? *best->song : songs.songs.first());
        auto* part = new QVBoxLayout;
        part->setSpacing(tk::ui::gap::items());
        auto* head = new ShelfHead(tr("Songs"));
        head->setAllShown(songs.songs.size() > kFirstSongs);
        connect(head, &ShelfHead::allClicked, this, [this] { m_tabs->setCurrent(Songs); });
        addInLine(part, head);
        part->addWidget(songList(songs.songs.first(qMin(kFirstSongs, songs.songs.size()))));
        column->addLayout(part);
    }
    addFiles(column);
    for (const core::Shelf& shelf : mixed.page.shelves) {
        addInLine(column, new CardShelf(m_music, shelf));
    }
    column->addStretch();
    showBody(scrolled(page, column));
}

void SearchPage::onKind(const services::PageAnswer& answer)
{
    if (answer.error != CatalogueError::None) {
        showBody(failed(answer.error));
        return;
    }
    const QList<core::Song> songs = answer.page.songs();
    m_cards = answer.page.shelves.isEmpty() ? QList<core::Card>() : answer.page.shelves.first().cards;
    if (songs.isEmpty() && m_cards.isEmpty()) {
        showBody(nothing());
        return;
    }
    auto* page = new QWidget;
    auto* column = pageColumn(page);
    SongList* list = nullptr;
    CardGrid* grid = nullptr;
    if (!songs.isEmpty()) {
        list = songList(songs);
        column->addWidget(list);
    } else {
        grid = new CardGrid(m_music, m_cards, CardGrid::Rows::All);
        addInLine(column, grid);
    }
    QPushButton* more = tk::ui::button(tr("Show more"));
    connect(more, &QPushButton::clicked, this, &SearchPage::loadMore);
    column->addWidget(more, 0, Qt::AlignHCenter);
    column->addStretch();
    showBody(scrolled(page, column));
    m_songs = list;
    m_grid = grid;
    m_more = more;
    m_next = answer.page.next;
    m_more->setVisible(!m_next.isEmpty());
}

void SearchPage::loadMore()
{
    m_more->setEnabled(false);
    m_music.catalogue.morePage(m_next).then(this,
                                            [this, asked = m_asked](const services::PageAnswer& answer) {
                                                if (asked != m_asked) {
                                                    return;
                                                }
                                                m_more->setEnabled(true);
                                                if (answer.error != CatalogueError::None) {
                                                    return; // the button stays, to try again
                                                }
                                                m_next = answer.page.next;
                                                m_more->setVisible(!m_next.isEmpty());
                                                if (m_songs != nullptr) {
                                                    m_songs->addSongs(answer.page.songs());
                                                } else if (!answer.page.shelves.isEmpty()) {
                                                    m_cards += answer.page.shelves.first().cards;
                                                    m_grid->setCards(m_cards);
                                                }
                                            });
}

void SearchPage::showBody(QWidget* body)
{
    fadeOver(this, Pace::Quick);
    m_songs = nullptr;
    m_grid = nullptr;
    m_more = nullptr;
    if (m_body != nullptr) {
        m_body->hide();
        m_body->deleteLater();
    }
    m_body = body;
    m_column->addWidget(body, 1);
}

QWidget* SearchPage::waiting() const
{
    auto* page = new QWidget;
    auto* column = new QVBoxLayout(page);
    column->addStretch();
    column->addWidget(tk::ui::busyLine(tr("Searching..."), true));
    column->addStretch();
    return page;
}

QWidget* SearchPage::nothing()
{
    auto* none = new tk::ui::EmptyState(u"search"_s, tr("Nothing found for \u201c%1\u201d").arg(m_words),
                                        tr("Check the spelling, or try fewer words."));
    if (m_music.connection.isOffline()) {
        return scrolled(none);
    }
    m_music.catalogue.suggest(m_words).then(none, [this, none](const services::Suggestions& answer) {
        const auto other = std::ranges::find_if(answer.words, [this](const QString& words) {
            return words.compare(m_words, Qt::CaseInsensitive) != 0;
        });
        if (other == answer.words.end()) {
            return;
        }
        QPushButton* instead = tk::ui::button(tr("Search for %1").arg(tk::ui::buttonText(*other)),
                                              tk::ui::Kind::Default, tk::ui::Size::Default, u"search"_s);
        instead->setObjectName(u"searchInstead"_s);
        connect(instead, &QPushButton::clicked, this, [this, words = *other] { Q_EMIT otherAsked(words); });
        none->addAction(instead);
    });
    return scrolled(none);
}

void SearchPage::addFiles(QVBoxLayout* column)
{
    const QList<core::Song> songs = m_music.files.find(m_words);
    if (songs.isEmpty()) {
        return;
    }
    auto* part = new QVBoxLayout;
    part->setSpacing(tk::ui::gap::items());
    auto* head = new ShelfHead(tr("Your files"));
    head->setAllShown(songs.size() > kFirstFiles);
    connect(head, &ShelfHead::allClicked, this, [this] { m_tabs->setCurrent(Files); });
    addInLine(part, head);
    part->addWidget(songList(songs.first(qMin(kFirstFiles, songs.size()))));
    column->addLayout(part);
}

QWidget* SearchPage::failed(CatalogueError error)
{
    const bool anySong = m_tabs->current() == All || m_tabs->current() == Songs;
    const QList<core::Song> songs = m_music.offline.find(m_words) + m_music.files.find(m_words);
    if (anySong && (!songs.isEmpty() || m_music.connection.isTurnedOff())) {
        return onlyHere(songs);
    }
    return scrolled(makeFailed(m_music, tr("Could not search"), error, [this] { find(); }));
}

QWidget* SearchPage::bestMatch(const core::Card& card)
{
    using namespace tk::ui;
    auto* cover = new Cover(m_music.covers, kBestCover);
    cover->setRound(card.kind == Kind::Artist);
    cover->setCover(card.picture);
    auto* title = new ElidedLabel(card.title);
    setRole(title, Role::Title);
    auto* by = new ElidedLabel(card.kind == Kind::Song     ? tr("Song by %1").arg(card.line)
                               : card.kind == Kind::Artist ? tr("Artist")
                                                           : card.line);
    setTone(by, Tone::Muted);
    auto* play = new PlayButton;
    play->setObjectName(u"playBest"_s);
    play->setAccessibleDescription(card.title);
    connect(play, &QAbstractButton::clicked, this, [this, card, play] { playCard(m_music, card, play); });
    auto* corner = new QVBoxLayout(cover);
    corner->setContentsMargins(0, 0, gap::tight(), gap::related());
    corner->addWidget(play, 0, Qt::AlignRight | Qt::AlignBottom);

    auto* words = new QVBoxLayout;
    words->setSpacing(gap::small());
    words->addStretch();
    words->addWidget(label(tr("Best match"), Role::Small, Tone::Muted));
    words->addWidget(title);
    words->addWidget(by);
    if (!card.song) {
        const QString open = card.kind == Kind::Artist  ? tr("Open the artist")
                             : card.kind == Kind::Album ? tr("Open the album")
                                                        : tr("Open the playlist");
        QPushButton* go = button(open, tk::ui::Kind::Link);
        connect(go, &QPushButton::clicked, this, [this, card] { m_music.places.open(card); });
        words->addWidget(go, 0, Qt::AlignLeading);
    }

    auto* best = new QWidget;
    auto* row = new QHBoxLayout(best);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::sections());
    row->addWidget(cover);
    row->addLayout(words, 1);
    return best;
}

SongList* SearchPage::songList(const QList<core::Song>& songs)
{
    auto* list = new SongList(m_music);
    list->setAddShown(true);
    list->setSongs(songs);
    connect(list, &SongList::songClicked, this,
            [this, list](int index) { m_music.playback.play(list->songs().at(index)); });
    return list;
}

} // namespace olivia::ui
