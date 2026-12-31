#include "ui/shell/main_window.h"

#include "core/settings/settings.h"
#include "services/catalogue/catalogue.h"
#include "services/library/library.h"
#include "services/licensing/supporter.h"
#include "services/offline/connection.h"
#include "services/playback/playback.h"
#include "services/player/player.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/cover_colours.h"
#include "ui/look.h"
#include "ui/pages/catalogue_page.h"
#include "ui/pages/files_page.h"
#include "ui/pages/home_page.h"
#include "ui/pages/liked_page.h"
#include "ui/pages/mood_page.h"
#include "ui/pages/offline_page.h"
#include "ui/pages/own_page.h"
#include "ui/pages/playlists_page.h"
#include "ui/pages/recap_page.h"
#include "ui/pages/saved_page.h"
#include "ui/pages/search_page.h"
#include "ui/pages/shelf_page.h"
#include "ui/parts/app_mark.h"
#include "ui/parts/backup_sheet.h"
#include "ui/parts/cover.h"
#include "ui/parts/import_sheet.h"
#include "ui/parts/motion.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/places.h"
#include "ui/settings/settings_sheet.h"
#include "ui/shell/file_drop.h"
#include "ui/shell/full_visualizer.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/now_playing.h"
#include "ui/shell/player_bar.h"
#include "ui/shell/player_keys.h"
#include "ui/shell/queue_column.h"
#include "ui/shell/search_box.h"
#include "ui/shell/top_bar.h"
#include "ui/shell/window_title.h"
#include "ui/small/small_player.h"

#include <QAbstractButton>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <array>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr QKeyCombination kSettingsKey(Qt::ControlModifier, Qt::Key_Comma);
constexpr QSize kStartSize(1280, 800);
constexpr QSize kLeastSize(760, 520);
constexpr QSize kLeastLarge(1000, 660);
/// Pages kept to go back to.
constexpr qsizetype kLongestTrail = 30;
/// From this width on the queue has room beside the page.
constexpr int kQueueFrom = 1180;

struct PlaceInfo
{
    const char* glyph;
    const char* name;
};

/// In the order of MainWindow::Place.
constexpr std::array<PlaceInfo, MainWindow::kPlaces> kPlaceInfos{{
    {.glyph = "house", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Home")},
    {.glyph = "compass", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Browse")},
    {.glyph = "heart", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Liked")},
    {.glyph = "list-music", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Playlists")},
    {.glyph = "disc-3", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Albums and artists")},
    {.glyph = "download", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Offline")},
    {.glyph = "folder", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Your files")},
    {.glyph = "chart-column", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Recap")},
}};

} // namespace

MainWindow::MainWindow(const Music& music, Look& look, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_look(look)
    , m_rail(new tk::ui::Rail(QGuiApplication::applicationDisplayName(), u"headphones"_s))
    , m_pages(new QStackedWidget)
    , m_home(new HomePage(music))
    , m_browse(new BrowsePage(music))
    , m_shell(new QWidget)
    , m_now(new NowPlaying(music))
    , m_full(new FullVisualizer(music))
    , m_bar(new PlayerBar(music))
    , m_info(new InfoSheets(music, this))
    , m_top(new TopBar(music))
    , m_queue(new QueueColumn(music))
{
    nameAfterSong(this, music.playback);
    const auto fitLeast = [this] {
        // Larger text needs a larger window, as far as most screens have room for one.
        setMinimumSize((QSizeF(kLeastSize) * tk::ui::textScale()).toSize().boundedTo(kLeastLarge));
    };
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, fitLeast);
    fitLeast();
    followDisk();
    resize(kStartSize);
    const auto showSupporter = [this] { m_rail->setPicture(appMark(m_music.supporter.isSupporter())); };
    connect(&music.supporter, &services::Supporter::changed, this, showSupporter);
    showSupporter();

    for (const PlaceInfo& info : kPlaceInfos) {
        const QString name = tr(info.name);
        m_rail->addPlace(QString::fromLatin1(info.glyph), name);
        m_pages->addWidget(makePlace(m_pages->count()));
    }
    m_rail->addStretch();
    connect(m_rail->addAction(u"settings"_s, tr("Settings")), &QAbstractButton::clicked, this,
            [this] { openSettings(m_music, this); });
    connect(m_rail, &tk::ui::Rail::currentChanged, this, &MainWindow::openPlace);
    connect(m_pages, &QStackedWidget::currentChanged, this, &MainWindow::onPageChanged);
    connect(&music.places, &Places::asked, this, [this](const core::Card& card) {
        if (m_small != nullptr && m_small->isVisible()) {
            bringForward();
        }
        openPage(card);
    });
    connect(&music.places, &Places::shelfAsked, this,
            [this](const core::Shelf& shelf) { addVisit(new ShelfPage(m_music, shelf)); });
    connect(&music.places, &Places::recentAsked, this, [this] { addVisit(new RecentPage(m_music)); });
    connect(&music.places, &Places::offlineAsked, this, [this] { openPlace(Offline); });
    connect(&music.places, &Places::filesAsked, this, [this] { openPlace(YourFiles); });
    connect(&music.places, &Places::moodsAsked, this, [this] { openBrowse(BrowsePage::Moods); });
    connect(&music.places, &Places::left, this, &MainWindow::drop);
    connect(m_home, &HomePage::engineWanted, this, &MainWindow::engineWanted);

    QAction* import = tk::ui::addMenuItem(m_top->menu(), u"download"_s, tr("Import a playlist..."));
    connect(import, &QAction::triggered, this, [this] { openImport(m_music, this); });
    QAction* backup = tk::ui::addMenuItem(m_top->menu(), u"save"_s, tr("Back up or restore..."));
    backup->setObjectName(u"openBackup"_s);
    connect(backup, &QAction::triggered, this, [this] { openBackup(m_music, this); });
    QAction* offline = tk::ui::addMenuItem(m_top->menu(), u"wifi-off"_s, tr("Work offline"));
    offline->setObjectName(u"workOffline"_s);
    connect(offline, &QAction::triggered, this,
            [this] { setWorksOffline(m_music, !m_music.connection.isTurnedOff()); });
    const auto showConnection = [this, offline] {
        offline->setText(m_music.connection.isTurnedOff() ? tr("Go online") : tr("Work offline"));
        m_top->setOfflineShown(m_music.connection.isOffline());
    };
    connect(&music.connection, &services::Connection::changed, this, showConnection);
    showConnection();
    m_top->menu()->addSeparator();
    QAction* settings = tk::ui::addMenuItem(m_top->menu(), u"settings"_s, tr("Settings"), kSettingsKey);
    connect(settings, &QAction::triggered, this, [this] { openSettings(m_music, this); });
    addAction(settings);
    m_info->fillMenu(m_top->menu());
    connect(m_top, &TopBar::backClicked, this, &MainWindow::goBack);
    connect(&m_top->search(), &SearchBox::searched, this, &MainWindow::search);
    connect(m_bar, &PlayerBar::queueClicked, this, &MainWindow::onQueueButton);
    connect(m_bar, &PlayerBar::lyricsClicked, this, &MainWindow::onLyricsButton);
    connect(m_bar, &PlayerBar::nowPlayingClicked, this, [this] { setNowPlayingOpen(!isNowPlayingOpen()); });
    connect(m_queue, &QueueColumn::coverClicked, this, [this] { setNowPlayingOpen(true); });
    connect(m_now, &NowPlaying::closeAsked, this, [this] { setNowPlayingOpen(false); });
    connect(m_now, &NowPlaying::fullScreenAsked, this, [this] { setFullScreen(true); });
    connect(m_now, &NowPlaying::sideChanged, this, &MainWindow::showParts);
    connect(m_full, &FullVisualizer::leaveAsked, this, [this] { setFullScreen(false); });
    connect(&music.playback, &services::Playback::queueChanged, this, &MainWindow::placeQueue);
    connect(m_bar, &PlayerBar::smallPlayerClicked, this, &MainWindow::openSmallPlayer);
    music.places.setFullWindow(this);
    connect(&music.places, &Places::fullWindowAsked, this, &MainWindow::bringForward);
    connect(&m_bar->cover(), &Cover::imageChanged, this, [this] {
        const QImage& image = m_bar->cover().image();
        m_look.setRecord(image.isNull() ? std::nullopt : std::optional(coloursOf(image)));
        takeCover();
    });
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, &MainWindow::takeCover);
    connect(&look, &Look::aboutToChange, this, [this] {
        fadeOver(this, Pace::Slow);
        if (m_small != nullptr) {
            fadeOver(m_small.get(), Pace::Slow);
        }
    });

    auto* place = new QVBoxLayout;
    place->setSpacing(0);
    place->addWidget(m_top);
    place->addWidget(m_pages, 1);
    auto* top = new QHBoxLayout(m_shell);
    top->setContentsMargins(0, 0, 0, 0);
    top->setSpacing(0);
    top->addWidget(m_rail);
    top->addLayout(place, 1);
    top->addWidget(m_queue);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);
    all->addWidget(m_shell, 1);
    all->addWidget(m_now, 1);
    all->addWidget(m_bar);
    all->addWidget(m_full, 1);
    m_now->hide();
    m_full->hide();

    const auto followPicks = [this] {
        m_music.playback.setGoesOn(m_music.settings.goesOn());
        m_music.playback.setShare(m_music.settings.share());
        m_music.playback.pickAnew();
    };
    connect(&music.settings, &core::Settings::picksChanged, this, followPicks);
    connect(&music.library, &services::Library::tasteChanged, this, followPicks);
    connect(&music.library, &services::Library::notForMeChanged, &music.playback,
            &services::Playback::leaveOutNotForMe);
    followPicks();
    new FileDrop(music, this);
    tk::ui::keepToastsAbove(m_bar);
    openPlace(Home);
    placeQueue();
}

MainWindow::~MainWindow() = default;

QWidget* MainWindow::makePlace(int place)
{
    switch (place) {
    case Home:
        return m_home;
    case Browse:
        return m_browse;
    case Liked:
        return makeLiked();
    case Playlists:
        return new PlaylistsPage(m_music);
    case Offline: {
        auto* page = new OfflinePage(m_music);
        connect(page, &OfflinePage::likedRequested, this, [this] { openPlace(Liked); });
        return page;
    }
    case YourFiles:
        return new FilesPage(m_music);
    case AlbumsAndArtists:
        return new SavedPage(m_music);
    default:
        return new RecapPage(m_music);
    }
}

QWidget* MainWindow::makeLiked()
{
    auto* liked = new LikedPage(m_music);
    connect(liked, &LikedPage::findMusicRequested, this,
            [this] { m_top->search().field()->setFocus(Qt::OtherFocusReason); });
    return liked;
}

void MainWindow::openPlace(int place)
{
    setNowPlayingOpen(false);
    m_lastPlace = place;
    if (place != m_pages->currentIndex()) {
        m_pages->setCurrentIndex(place);
        fadeIn(m_pages, Pace::Quick);
    }
    m_rail->setCurrent(place);
    for (QWidget* page : std::exchange(m_trail, {})) {
        m_pages->removeWidget(page);
        page->deleteLater();
    }
}

int MainWindow::place() const
{
    return m_pages->currentIndex();
}

void MainWindow::followDisk()
{
    // One message for a whole row of changes.
    connect(&m_music.library, &services::Library::notWritten, this, [this] {
        constexpr qint64 kAgainAfter = 60000;
        if (!m_notWritten.isValid() || m_notWritten.elapsed() > kAgainAfter) {
            m_notWritten.start();
            tk::ui::showToast(this,
                              tr("Olivia cannot write its library: what you change now is lost when it "
                                 "closes. Is the disk full?"),
                              {}, {}, tk::ui::State::Error);
        }
    });
    if (!m_music.library.isKept()) {
        QTimer::singleShot(0, this, [this] {
            tk::ui::showToast(
                this, tr("Your library does not open: what you change now is lost when Olivia closes."), {},
                {}, tk::ui::State::Error);
        });
    }
}

void MainWindow::openLink(const services::Link& link)
{
    if (!link.isSong()) {
        openPage({.kind = *link.page, .id = link.id, .title = tr("From a link")});
        return;
    }
    m_music.catalogue.song(link.id).then(this, [this](const services::SongPage& answer) {
        if (!answer.songs.isEmpty()) {
            m_music.playback.play(answer.songs.first());
            return;
        }
        const bool offline = answer.error == services::CatalogueError::Offline;
        tk::ui::showToast(this,
                          offline ? tr("The link needs the internet.")
                                  : tr("There is no song to play behind this link."),
                          {}, {}, tk::ui::State::Error);
    });
}

void MainWindow::search(const QString& words)
{
    if (const std::optional<services::Link> link = services::linkIn(words)) {
        m_top->search().setWords({});
        openLink(*link);
        return;
    }
    // Other words on the results are the same step, not one more to go back over.
    auto* found = qobject_cast<SearchPage*>(m_pages->currentWidget());
    if (found == nullptr) {
        found = new SearchPage(m_music);
        connect(found, &SearchPage::otherAsked, this, &MainWindow::search);
        addVisit(found);
    }
    found->search(words);
    m_top->search().setWords(words);
    found->setFocus();
}

void MainWindow::openPage(const core::Card& card)
{
    if (card.id.isEmpty() && card.kind == core::Kind::Artist) {
        // Not every song says which page its artist has.
        search(card.title);
        return;
    }
    const auto* open = qobject_cast<CataloguePage*>(m_pages->currentWidget());
    if (card.id.isEmpty() || (open != nullptr && open->about().id == card.id)) {
        return;
    }
    if (card.kind == core::Kind::Own) {
        openOwn(card.id.toLongLong());
    } else if (!card.songs.isEmpty()) {
        addVisit(new ShelfPage(m_music, {.title = card.title, .songs = card.songs}));
    } else if (card.kind == core::Kind::Folder) {
        addVisit(new FolderPage(m_music, card.id.toLongLong()));
    } else if (card.kind == core::Kind::Mood) {
        addVisit(new MoodPage(m_music, card));
    } else {
        addVisit(new CataloguePage(m_music, card));
    }
}

void MainWindow::openOwn(qint64 id)
{
    const auto* open = qobject_cast<OwnPage*>(m_pages->currentWidget());
    if (open == nullptr || open->id() != id) {
        addVisit(new OwnPage(m_music, id));
    }
}

void MainWindow::drop(QWidget* page)
{
    if (page == m_pages->currentWidget()) {
        goBack();
    } else if (m_trail.removeOne(page)) {
        m_pages->removeWidget(page);
        page->deleteLater();
    }
}

void MainWindow::openBrowse(BrowsePage::Tab tab)
{
    m_browse->showTab(tab);
    openPlace(Browse);
}

void MainWindow::addVisit(QWidget* page)
{
    setNowPlayingOpen(false);
    if (m_trail.size() >= kLongestTrail) {
        QWidget* oldest = m_trail.takeFirst();
        m_pages->removeWidget(oldest);
        oldest->deleteLater();
    }
    m_trail.append(page);
    m_pages->addWidget(page);
    m_pages->setCurrentWidget(page);
    fadeIn(m_pages, Pace::Quick);
    m_rail->setCurrent(-1);
    page->setFocus();
}

void MainWindow::goBack()
{
    if (m_trail.isEmpty()) {
        return;
    }
    if (m_trail.size() == 1) {
        openPlace(m_lastPlace);
        return;
    }
    QWidget* left = m_trail.takeLast();
    m_pages->setCurrentWidget(m_trail.last());
    fadeIn(m_pages, Pace::Quick);
    m_pages->removeWidget(left);
    left->deleteLater();
}

void MainWindow::onPageChanged()
{
    m_top->setBackShown(m_pages->currentIndex() >= kPlaces);
    const auto* found = qobject_cast<SearchPage*>(m_pages->currentWidget());
    m_top->search().setWords(found != nullptr ? found->words() : QString());
}

void MainWindow::setEngine(const services::Engine::Status& engine)
{
    m_home->setEngine(engine);
    m_engineReady = engine.state == services::Engine::State::Ready;
    m_bar->setEngineReady(m_engineReady);
    if (m_small != nullptr) {
        m_small->setEngineReady(m_engineReady);
    }
}

void MainWindow::takeCover()
{
    const QImage cover = m_look.showsBackdrop() ? m_bar->cover().image() : QImage();
    m_backdrop.setCover(cover);
    if (m_small != nullptr) {
        m_small->setCover(cover);
    }
    update();
}

void MainWindow::openSmallPlayer()
{
    if (m_small == nullptr) {
        m_small = std::make_unique<SmallPlayer>(m_music);
        m_small->setEngineReady(m_engineReady);
        connect(m_small.get(), &SmallPlayer::fullWindowAsked, this, &MainWindow::bringForward);
        // Out of the way, but where it can be opened again.
        connect(m_small.get(), &SmallPlayer::closed, this, [this] {
            if (!m_trayThere) {
                showMinimized();
            }
        });
        takeCover();
    }
    m_small->show();
    m_small->raise();
    m_small->activateWindow();
    hide();
}

void MainWindow::placeQueue()
{
    const bool some = m_music.playback.queue().current().has_value();
    const bool shown = some && m_queueWanted.value_or(width() >= tk::ui::scaled(kQueueFrom));
    m_queue->setVisible(shown);
    showParts();
}

void MainWindow::showParts()
{
    const bool open = isNowPlayingOpen();
    m_bar->setQueueShown(open ? m_now->side() == NowPlaying::Side::Queue : !m_queue->isHidden());
    m_bar->setNowPlaying(open, m_now->side() == NowPlaying::Side::Lyrics);
}

bool MainWindow::isNowPlayingOpen() const
{
    return !m_now->isHidden() || !m_full->isHidden();
}

void MainWindow::setNowPlayingOpen(bool open)
{
    if (open == isNowPlayingOpen() || (open && m_music.playback.player().song().id.isEmpty())) {
        return;
    }
    if (!open) {
        setFullScreen(false);
    }
    m_shell->setVisible(!open);
    m_now->setVisible(open);
    layout()->activate();
    fadeIn(open ? m_now : m_shell, Pace::Calm);
    if (open) {
        m_now->setFocus();
    } else {
        m_pages->currentWidget()->setFocus();
    }
    showParts();
    update();
}

void MainWindow::setFullScreen(bool full)
{
    if (full == !m_full->isHidden()) {
        return;
    }
    m_now->setVisible(!full);
    m_bar->setVisible(!full);
    m_full->setVisible(full);
    if (full) {
        m_before = windowState();
        setWindowState(m_before | Qt::WindowFullScreen);
        m_full->setFocus();
    } else {
        setWindowState(m_before);
        m_now->setFocus();
    }
    update();
}

void MainWindow::onQueueButton()
{
    if (isNowPlayingOpen()) {
        const bool lyrics = m_music.settings.showsLyrics();
        m_now->setSide(m_now->side() != NowPlaying::Side::Queue ? NowPlaying::Side::Queue
                       : lyrics                                 ? NowPlaying::Side::Lyrics
                                                                : NowPlaying::Side::Song);
        return;
    }
    m_queueWanted = !m_queue->isVisible();
    placeQueue();
}

void MainWindow::onLyricsButton()
{
    const bool shown = isNowPlayingOpen() && m_now->side() == NowPlaying::Side::Lyrics;
    m_music.settings.setShowsLyrics(!shown);
    m_now->setSide(shown ? NowPlaying::Side::Song : NowPlaying::Side::Lyrics);
    setNowPlayingOpen(true);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    // The place and size that are kept are those of the window.
    setFullScreen(false);
    QWidget::closeEvent(event);
}

void MainWindow::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    m_backdrop.paint(p, size());
    if (!m_shell->isHidden()) {
        p.fillRect(m_rail->geometry(), Look::barOverBackdrop(Look::kSideBar));
    }
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    placeQueue();
}

void MainWindow::keyPressEvent(QKeyEvent* event)
{
    if (pressPlayerKey(m_music, *event)) {
        return;
    }
    if ((event->modifiers() & ~Qt::KeypadModifier) != Qt::NoModifier) {
        QWidget::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
    case Qt::Key_L:
        m_bar->toggleLike();
        break;
    case Qt::Key_Escape:
        if (!m_full->isHidden()) {
            setFullScreen(false);
        } else {
            setNowPlayingOpen(false);
        }
        break;
    case Qt::Key_F11:
        setFullScreen(false);
        break;
    case Qt::Key_Slash:
        setNowPlayingOpen(false);
        m_top->search().field()->setFocus(Qt::ShortcutFocusReason);
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}

void MainWindow::bringForward()
{
    setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    raise();
    activateWindow();
    if (m_small != nullptr) {
        m_small->hide();
    }
}

} // namespace olivia::ui
