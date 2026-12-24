#include "ui/pages/files_page.h"

#include "services/files/own_files.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/music_folders.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_list.h"

#include <QButtonGroup>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedLayout>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::OwnFiles;

namespace {

enum Body
{
    Songs,
    Cards,
    NoFolder,
    NoSongs,
    NoNames,
    /// Being read, or away: what is above says so.
    Nothing,
};

enum By
{
    BySong,
    ByAlbum,
    ByArtist,
    ByFolder,
};

} // namespace

FilesPage::FilesPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead(tr("Your files")))
    , m_play(tk::ui::button(tr("Play"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"play"_s))
    , m_foldersButton(
          tk::ui::button(tr("Folders"), tk::ui::Kind::Default, tk::ui::Size::Default, u"folder"_s))
    , m_notes(new QVBoxLayout)
    , m_reading(new tk::ui::ProgressLine(tr("Reading your music")))
    , m_by(new tk::ui::SegmentBox({tr("Songs"), tr("Albums"), tr("Artists"), tr("Folders")}, BySong))
    , m_songs(new SongList(music))
    , m_cards(new CardGrid(music, {}, CardGrid::Rows::All))
    , m_body(new QStackedLayout)
{
    using namespace tk::ui;
    setObjectName(u"filesPage"_s);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    makeHead(column);
    makeBody(column);
    connect(m_play, &QPushButton::clicked, this, [this] {
        playAll(m_music,
                {.songs = m_music.files.songs(), .name = tr("your files"), .subject = tr("Your files")},
                this);
    });
    connect(m_foldersButton, &QPushButton::clicked, this, [this] { openMusicFolders(m_music, window()); });
    connect(m_by->group(), &QButtonGroup::idToggled, this, [this](int /*by*/, bool on) {
        if (on) {
            showSongs();
        }
    });
    connect(m_songs, &SongList::songClicked, this,
            [this](int index) { m_music.playback.play(m_songs->songs(), index, tr("your files")); });
    connect(&music.files, &OwnFiles::changed, this, &FilesPage::refresh);
    connect(&music.files, &OwnFiles::moved, this, &FilesPage::showReading);
    refresh();
}

FilesPage::~FilesPage() = default;

void FilesPage::makeHead(QVBoxLayout* column)
{
    using namespace tk::ui;
    m_play->setObjectName(u"playFiles"_s);
    m_foldersButton->setObjectName(u"musicFolders"_s);
    m_head->addAction(m_play);
    m_head->addAction(m_foldersButton);
    new HeadFold(m_head);
    m_reading->setRing(true);
    m_notes->setSpacing(gap::related());
    auto* head = new QVBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->setSpacing(gap::groups());
    head->addWidget(m_head);
    head->addLayout(m_notes);
    head->addWidget(m_reading);
    head->addWidget(m_by, 0, Qt::AlignLeading);
    column->addLayout(head);
}

void FilesPage::makeBody(QVBoxLayout* column)
{
    using namespace tk::ui;
    column->addLayout(m_body, 1);
    auto* songs = new QWidget;
    QVBoxLayout* rows = pageColumn(songs);
    rows->addWidget(m_songs);
    rows->addStretch();
    m_body->addWidget(scrolled(songs, rows));
    auto* cards = new QWidget;
    QVBoxLayout* grid = pageColumn(cards);
    addInLine(grid, m_cards);
    grid->addStretch();
    m_body->addWidget(scrolled(cards, grid));

    auto* none = new EmptyState(
        u"folder"_s, tr("Play the music you already have"),
        tr("Choose a folder. Olivia reads the names and covers, and leaves the files as they are."));
    QPushButton* choose =
        button(tr("Choose a folder"), tk::ui::Kind::Primary, Size::Default, u"folder-open"_s);
    choose->setObjectName(u"chooseMusicFolder"_s);
    connect(choose, &QPushButton::clicked, this, [this] { chooseMusicFolder(m_music, window()); });
    none->addAction(choose);
    m_body->addWidget(scrolled(none));
    m_body->addWidget(scrolled(
        new EmptyState(u"music"_s, tr("No music found"),
                       tr("There are no music files in your folders. Choose others with Folders."))));
    m_body->addWidget(
        scrolled(new EmptyState(u"disc-3"_s, tr("No names in these files"),
                                tr("Your files do not say which album or artist they are of."))));
    m_body->addWidget(new QWidget);
}

void FilesPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (m_stale) {
        refresh();
    }
}

void FilesPage::refresh()
{
    m_stale = !isVisible();
    if (m_stale) {
        return;
    }
    const bool some = !m_music.files.songs().isEmpty();
    m_head->setSubtitle(musicFoldersText(m_music));
    m_play->setVisible(some);
    m_foldersButton->setVisible(!m_music.files.folders().isEmpty());
    showNotes();
    showReading();
    showSongs();
}

void FilesPage::showNotes()
{
    while (const QLayoutItem* item = m_notes->takeAt(0)) {
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    for (const OwnFiles::Folder& folder : m_music.files.folders()) {
        if (!folder.there) {
            const QString text =
                folder.songs == 0 ? tr("The folder %1 is not connected.").arg(folder.name())
                : folder.songs == 1
                    ? tr("The folder %1 is not connected. Its song comes back with it.").arg(folder.name())
                    : tr("The folder %1 is not connected. Its %L2 songs come back with it.")
                          .arg(folder.name())
                          .arg(folder.songs);
            m_notes->addWidget(new tk::ui::NoteBox(tk::ui::State::Note, text));
        }
    }
}

void FilesPage::showReading()
{
    const OwnFiles& files = m_music.files;
    const bool reading = files.isReading() && files.total() > 0;
    const bool was = m_reading->isVisibleTo(this);
    if (reading) {
        m_reading->setFraction(static_cast<qreal>(files.done()) / static_cast<qreal>(files.total()));
        m_reading->setCount(tr("%L1 of %L2 files").arg(files.done()).arg(files.total()));
    }
    m_reading->setVisible(reading);
    m_by->setVisible(!reading && !files.songs().isEmpty());
    if (was != reading || files.songs().isEmpty()) {
        showSongs();
    }
}

void FilesPage::showSongs()
{
    const OwnFiles& files = m_music.files;
    if (files.folders().isEmpty()) {
        m_body->setCurrentIndex(NoFolder);
        return;
    }
    if (files.songs().isEmpty()) {
        const bool away =
            std::ranges::any_of(files.folders(), [](const OwnFiles::Folder& one) { return !one.there; });
        m_body->setCurrentIndex(files.isReading() || away ? Nothing : NoSongs);
        return;
    }
    const int by = m_by->isVisibleTo(this) ? m_by->current() : BySong;
    if (by == BySong) {
        m_songs->setSongs(files.songs());
        m_body->setCurrentIndex(Songs);
        return;
    }
    const QList<core::Card> cards = by == ByAlbum    ? files.albums()
                                    : by == ByArtist ? files.artists()
                                                     : files.subfolders();
    m_cards->setCards(cards);
    m_body->setCurrentIndex(cards.isEmpty() ? NoNames : Cards);
}

} // namespace olivia::ui
