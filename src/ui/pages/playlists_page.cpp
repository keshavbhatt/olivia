#include "ui/pages/playlists_page.h"

#include "services/library/library.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/import_sheet.h"
#include "ui/parts/places.h"
#include "ui/parts/playlist_cards.h"
#include "ui/parts/playlist_sheets.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"

#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedLayout>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Playlists;

namespace {

/// The page's head above what scrolls.
QVBoxLayout* pageWithHead(QWidget* page, QWidget* head, QLayout* body)
{
    using namespace tk::ui;
    auto* row = new QHBoxLayout;
    row->setContentsMargins(pad::page(), 0, pad::page(), 0);
    row->addWidget(head);
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    column->addLayout(row);
    column->addLayout(body, 1);
    return column;
}

QWidget* headAndGrid(QWidget* head, QWidget* grid, QVBoxLayout* page)
{
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    column->addWidget(head);
    column->addWidget(grid);
    addInLine(page, part);
    return part;
}

} // namespace

PlaylistsPage::PlaylistsPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_actions(new QWidget)
    , m_pinnedHead(nullptr)
    , m_pinned(new CardGrid(music, {}, CardGrid::Rows::All))
    , m_allHead(nullptr)
    , m_all(new CardGrid(music, {}, CardGrid::Rows::All))
    , m_body(new QStackedLayout)
{
    setObjectName(u"playlistsPage"_s);
    pageWithHead(this, makeHead(), m_body);
    m_body->addWidget(makeNone());
    m_body->addWidget(makeCards());
    const auto changed = [this] {
        m_stale = true;
        if (isVisible()) {
            refresh();
        }
    };
    connect(&music.library.playlists(), &Playlists::changed, this, changed);
    connect(&music.library, &services::Library::likedPageChanged, this, changed);
    refresh();
}

PlaylistsPage::~PlaylistsPage() = default;

QWidget* PlaylistsPage::makeHead()
{
    using namespace tk::ui;
    QPushButton* fresh = button(tr("New playlist"), Kind::Primary, Size::Default, u"plus"_s);
    fresh->setObjectName(u"newPlaylist"_s);
    connect(fresh, &QPushButton::clicked, this, [this] { openNewPlaylist(m_music, {}, window()); });
    QPushButton* import = button(tr("Import"), Kind::Default, Size::Default, u"download"_s);
    import->setObjectName(u"importPlaylist"_s);
    connect(import, &QPushButton::clicked, this, [this] { openImport(m_music, window()); });
    QToolButton* folder = iconButton(u"folder-plus"_s, tr("New folder"));
    folder->setObjectName(u"newFolder"_s);
    connect(folder, &QToolButton::clicked, this, [this] { openFolderSheet(m_music, window()); });
    auto* row = new QHBoxLayout(m_actions);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::related());
    row->addWidget(fresh);
    row->addWidget(import);
    row->addWidget(folder);
    auto* head = new PageHead(tr("Playlists"));
    head->addAction(m_actions);
    new HeadFold(head);
    return head;
}

QWidget* PlaylistsPage::makeNone()
{
    using namespace tk::ui;
    auto* none = new EmptyState(u"list-music"_s, tr("No playlists yet"),
                                tr("Make one, or bring yours from YouTube or Spotify."));
    QPushButton* fresh = button(tr("New playlist"), Kind::Primary, Size::Default, u"plus"_s);
    connect(fresh, &QPushButton::clicked, this, [this] { openNewPlaylist(m_music, {}, window()); });
    QPushButton* import = button(tr("Import"), Kind::Default, Size::Default, u"download"_s);
    connect(import, &QPushButton::clicked, this, [this] { openImport(m_music, window()); });
    none->addAction(fresh);
    none->addAction(import);
    return scrolled(none);
}

QWidget* PlaylistsPage::makeCards()
{
    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    m_pinnedHead = headAndGrid(new ShelfHead(tr("Pinned")), m_pinned, column);
    m_allHead = headAndGrid(new ShelfHead(tr("All playlists")), m_all, column);
    column->addStretch();
    return scrolled(page, column);
}

void PlaylistsPage::showEvent(QShowEvent* event)
{
    if (m_stale) {
        refresh();
    }
    QWidget::showEvent(event);
}

void PlaylistsPage::refresh()
{
    m_stale = false;
    const Playlists& playlists = m_music.library.playlists();
    QList<core::Card> pinned;
    QList<core::Card> rest;
    const QList<Playlists::Folder> folders = playlists.folders();
    for (const Playlists::Folder& folder : folders) {
        rest.append(cardOf(folder));
    }
    const QList<Playlists::Playlist> all = playlists.all();
    for (const Playlists::Playlist& playlist : all) {
        if (playlist.pinned) {
            pinned.append(cardOf(playlists, playlist));
        } else if (playlist.folder == Playlists::kNoFolder) {
            rest.append(cardOf(playlists, playlist));
        }
    }
    rest += m_music.library.likedPages(core::Kind::Playlist);
    m_pinned->setCards(pinned);
    m_all->setCards(rest);
    m_pinnedHead->setVisible(!pinned.isEmpty());
    m_allHead->setVisible(!rest.isEmpty());
    const bool some = !pinned.isEmpty() || !rest.isEmpty();
    m_actions->setVisible(some);
    m_body->setCurrentIndex(some ? 1 : 0);
}

FolderPage::FolderPage(const Music& music, qint64 id, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_id(id)
    , m_head(new tk::ui::PageHead({}))
    , m_more(tk::ui::iconButton(u"ellipsis"_s, tr("More")))
    , m_grid(new CardGrid(music, {}, CardGrid::Rows::All))
    , m_body(new QStackedLayout)
{
    using namespace tk::ui;
    setObjectName(u"folderPage"_s);
    m_more->setObjectName(u"folderMenu"_s);
    QPushButton* fresh = button(tr("New playlist"), Kind::Default, Size::Default, u"plus"_s);
    connect(fresh, &QPushButton::clicked, this, [this] { openNewPlaylist(m_music, {}, window(), m_id); });
    connect(m_more, &QToolButton::clicked, this, &FolderPage::openMenu);
    m_head->addAction(fresh);
    m_head->addAction(m_more);
    new HeadFold(m_head);
    pageWithHead(this, m_head, m_body);
    m_body->addWidget(scrolled(new EmptyState(u"folder"_s, tr("This folder is empty"),
                                              tr("Choose it for a playlist under Name and picture."))));
    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    addInLine(column, m_grid);
    column->addStretch();
    m_body->addWidget(scrolled(page, column));
    connect(&music.library.playlists(), &Playlists::changed, this, &FolderPage::refresh);
    refresh();
}

FolderPage::~FolderPage() = default;

void FolderPage::refresh()
{
    const Playlists& playlists = m_music.library.playlists();
    const QList<Playlists::Folder> folders = playlists.folders();
    const auto here = std::ranges::find(folders, m_id, &Playlists::Folder::id);
    if (here == folders.end()) {
        m_music.places.leave(this);
        return;
    }
    m_head->setTitle(here->name);
    QList<core::Card> cards;
    const QList<Playlists::Playlist> all = playlists.all();
    for (const Playlists::Playlist& playlist : all) {
        if (playlist.folder == m_id) {
            cards.append(cardOf(playlists, playlist));
        }
    }
    m_grid->setCards(cards);
    m_body->setCurrentIndex(cards.isEmpty() ? 0 : 1);
}

void FolderPage::openMenu()
{
    using tk::ui::addMenuItem;
    auto* menu = new QMenu(m_more);
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    connect(addMenuItem(menu, u"pencil"_s, tr("Rename the folder...")), &QAction::triggered, this, [this] {
        const QList<Playlists::Folder> folders = m_music.library.playlists().folders();
        const auto here = std::ranges::find(folders, m_id, &Playlists::Folder::id);
        if (here != folders.end()) {
            openFolderSheet(m_music, window(), *here);
        }
    });
    menu->addSeparator();
    connect(addMenuItem(menu, u"trash"_s, tr("Delete the folder...")), &QAction::triggered, this, [this] {
        tk::ui::confirmDestructive(
            window(), tr("Delete the folder?"), tr("Its playlists stay, without a folder."), tr("Delete"),
            [&playlists = m_music.library.playlists(), id = m_id] { playlists.removeFolder(id); });
    });
    tk::ui::popUnder(menu, m_more);
}

} // namespace olivia::ui
