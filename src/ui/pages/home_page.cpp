#include "ui/pages/home_page.h"

#include "core/settings/settings.h"
#include "services/files/own_files.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/country.h"
#include "ui/parts/import_sheet.h"
#include "ui/parts/mood_grid.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/places.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::CatalogueError;
using services::Engine;

namespace {

/// Songs on a shelf of what is on this computer.
constexpr qsizetype kOnShelf = 7;
constexpr int kMoodRows = 2;

QString engineTrouble(Engine::Problem problem)
{
    switch (problem) {
    case Engine::Problem::Damaged:
        return HomePage::tr("Olivia could not get its playback engine. What arrived was damaged.");
    case Engine::Problem::Disk:
        return HomePage::tr("Olivia could not store its playback engine. Check the room on your disk.");
    case Engine::Problem::Unsupported:
        return HomePage::tr("Olivia cannot play songs on this kind of computer.");
    case Engine::Problem::None:
    case Engine::Problem::Offline:
    case Engine::Problem::Unknown:
        break;
    }
    return HomePage::tr("Olivia could not get its playback engine. Check the internet connection.");
}

} // namespace

HomePage::HomePage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_home(music.catalogue, music.library)
    , m_head(new tk::ui::PageHead(tr("Home")))
    , m_busy(tk::ui::busyLine(tr("Getting your music...")))
    , m_fetching(new tk::ui::ProgressLine(tr("Getting ready to play")))
    , m_noEngine(new tk::ui::NoteBox(tk::ui::State::Error, {}, tr("Try again")))
    , m_noSound(new tk::ui::NoteBox(tk::ui::State::Error,
                                    tr("Three songs in a row could not be played. The music service may "
                                       "have changed something."),
                                    tr("Check for an update")))
    , m_noAnswer(new tk::ui::NoteBox(tk::ui::State::Error, {}, tr("Try again")))
    , m_offline(new tk::ui::NoteBox(tk::ui::State::Note, {}, tr("Try again")))
    , m_mixes(new CardShelf(music))
    , m_because(new CardShelf(music))
    , m_new(new CardShelf(music))
    , m_recent(new CardShelf(music))
    , m_popular(new CardShelf(music))
    , m_kept(new CardShelf(music))
    , m_files(new CardShelf(music))
    , m_moodShelf(new QWidget)
    , m_moods(new MoodGrid(music, {}, kMoodRows))
    , m_bring(new QWidget)
{
    setObjectName(u"homePage"_s);
    m_head->addAction(m_busy);
    auto* page = new QWidget;
    QVBoxLayout* column = pageColumn(page);
    addInLine(column, m_head);
    addNotes(column);
    addShelves(column);
    column->addStretch();
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, tk::ui::gap::tight(), 0, 0);
    all->addWidget(scrolled(page, column));

    connect(&m_home, &services::HomeMusic::changed, this, &HomePage::showShelves);
    connect(&music.playback.player(), &services::Player::stateChanged, this, &HomePage::showNotes);
    connect(&music.connection, &services::Connection::changed, this, [this] {
        if (!m_music.connection.isOffline() && m_home.error() != CatalogueError::None) {
            m_home.refresh();
        }
        showShelves();
    });
    connect(&music.offline, &services::OfflineSongs::changed, this, &HomePage::showOffline);
    connect(&music.files, &services::OwnFiles::changed, this, &HomePage::showOffline);
    showEngine();
    showShelves();
}

HomePage::~HomePage() = default;

void HomePage::addNotes(QVBoxLayout* column)
{
    m_noEngine->setObjectName(u"noEngine"_s);
    m_noSound->setObjectName(u"noSound"_s);
    m_noAnswer->setObjectName(u"noAnswer"_s);
    for (QWidget* part : {static_cast<QWidget*>(m_fetching), static_cast<QWidget*>(m_noEngine),
                          static_cast<QWidget*>(m_noSound), static_cast<QWidget*>(m_noAnswer),
                          static_cast<QWidget*>(m_offline)}) {
        addInLine(column, part);
    }
    connect(m_noEngine->actionButton(), &QPushButton::clicked, this, &HomePage::engineWanted);
    connect(m_noSound->actionButton(), &QPushButton::clicked, this, [this] {
        Q_EMIT engineWanted();
        tk::ui::showToast(window(), tr("Looking for an update. Try a song again in a moment."));
    });
    m_offline->setObjectName(u"offlineNote"_s);
    connect(m_offline->actionButton(), &QPushButton::clicked, this, [this] {
        if (m_music.connection.isTurnedOff()) {
            setWorksOffline(m_music, false);
        } else {
            m_home.refresh();
        }
    });
    connect(m_noAnswer->actionButton(), &QPushButton::clicked, &m_home, &services::HomeMusic::refresh);
}

void HomePage::addShelves(QVBoxLayout* column)
{
    auto* head = new ShelfHead(tr("Start from a mood"));
    head->setAllText(tr("All moods"));
    head->setAllShown(true);
    connect(head, &ShelfHead::allClicked, this, [this] { m_music.places.showMoods(); });
    auto* moods = new QVBoxLayout(m_moodShelf);
    moods->setContentsMargins(0, 0, 0, 0);
    moods->setSpacing(tk::ui::gap::items());
    moods->addWidget(head);
    moods->addWidget(m_moods);
    m_recent->setAll([this] { m_music.places.showRecent(); });
    m_kept->setAll([this] { m_music.places.showOffline(); });
    m_files->setAll([this] { m_music.places.showFiles(); });
    for (QWidget* shelf :
         {static_cast<QWidget*>(m_mixes), static_cast<QWidget*>(m_because), static_cast<QWidget*>(m_new),
          static_cast<QWidget*>(m_recent), static_cast<QWidget*>(m_popular), static_cast<QWidget*>(m_kept),
          static_cast<QWidget*>(m_files), m_moodShelf}) {
        addInLine(column, shelf);
    }
    QPushButton* import =
        tk::ui::button(tr("Import a playlist"), tk::ui::Kind::Default, tk::ui::Size::Default, u"download"_s);
    connect(import, &QPushButton::clicked, this, [this] { openImport(m_music, window()); });
    QPushButton* files =
        tk::ui::button(tr("Add your music files"), tk::ui::Kind::Default, tk::ui::Size::Default, u"folder"_s);
    files->setObjectName(u"addFiles"_s);
    connect(files, &QPushButton::clicked, this, [this] { m_music.places.showFiles(); });
    auto* row = new QHBoxLayout(m_bring);
    row->setContentsMargins(0, 0, 0, 0);
    row->addWidget(files);
    row->addWidget(import);
    row->addStretch();
    addInLine(column, m_bring);
}

void HomePage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    m_home.refresh();
}

void HomePage::setEngine(const Engine::Status& engine)
{
    m_engine = engine;
    showEngine();
}

void HomePage::showEngine()
{
    constexpr double kMegabyte = 1000.0 * 1000.0;
    const bool fetching = m_engine.state == Engine::State::Fetching;
    m_fetching->setVisible(fetching);
    m_noEngine->setVisible(m_engine.state == Engine::State::Missing &&
                           m_engine.problem != Engine::Problem::None);
    m_noEngine->setText(engineTrouble(m_engine.problem));
    m_noEngine->actionButton()->setVisible(m_engine.problem != Engine::Problem::Unsupported);
    const auto fetched = static_cast<double>(m_engine.fetched);
    const auto total = static_cast<double>(m_engine.total);
    m_fetching->setFraction(total > 0 ? fetched / total : -1);
    m_fetching->setCount(
        total > 0 ? tr("%1 of %2 MB").arg(qRound(fetched / kMegabyte)).arg(qRound(total / kMegabyte))
                  : QString());
    showNotes();
}

void HomePage::showNotes()
{
    m_noSound->setVisible(m_music.playback.hasGivenUp());
    const CatalogueError error = m_home.error();
    m_noAnswer->setVisible(error != CatalogueError::None && !m_music.connection.isOffline());
    m_noAnswer->setText(error == CatalogueError::Offline
                            ? tr("Could not get new music. Check the internet connection.")
                            : tr("Could not get new music. The music service answered in a way Olivia "
                                 "cannot use."));
}

void HomePage::showOffline()
{
    const services::Connection& connection = m_music.connection;
    const bool offline = connection.isOffline();
    m_offline->setVisible(offline);
    const bool nothing = m_music.offline.keptCount() == 0 && m_music.files.songs().isEmpty();
    const QString state = connection.isTurnedOff() ? tr("You are working offline.") : tr("No internet.");
    m_offline->setText(nothing ? tr("%1 Nothing is kept on this computer yet.").arg(state)
                       : connection.isTurnedOff()
                           ? state
                           : tr("%1 Olivia plays what you keep on this computer.").arg(state));
    m_offline->actionButton()->setText(connection.isTurnedOff() ? tr("Go online") : tr("Try again"));
    const auto cards = [offline](const QList<core::Song>& songs) {
        QList<core::Card> all;
        for (const core::Song& song : songs.first(std::min(offline ? kOnShelf : 0, songs.size()))) {
            all.append(core::cardOf(song));
        }
        return all;
    };
    m_kept->setShelf({.title = tr("Kept offline"), .cards = cards(m_music.offline.keptSongs())}, false);
    m_files->setShelf({.title = tr("Your files"), .cards = cards(m_music.files.songs())}, false);
    if (!offline) {
        return;
    }
    m_head->setTitle(tr("Home"));
    m_head->setSubtitle({});
    m_busy->hide();
    for (CardShelf* shelf : {m_mixes, m_because, m_new, m_recent, m_popular}) {
        shelf->setShelf({}, false);
    }
    m_moodShelf->hide();
    m_bring->hide();
}

void HomePage::showShelves()
{
    const bool first = m_home.isFirstTime();
    m_head->setTitle(first ? tr("Welcome to Olivia") : tr("Home"));
    m_head->setSubtitle(first ? tr("Play one song. Olivia goes on with songs like it.") : QString());
    m_busy->setVisible(m_home.isWaiting());
    showNotes();

    const auto show = [first](CardShelf* shelf, bool forFirst, const QString& title,
                              const QList<core::Card>& cards, bool awaited) {
        const bool here = first == forFirst;
        shelf->setShelf({.title = title, .cards = here ? cards : QList<core::Card>()}, here && awaited);
    };
    const bool asking = m_home.isWaiting();
    show(m_mixes, false, tr("Mixes made for you"), m_home.mixes(), m_home.isWaitingForMixes());
    show(m_because, false, tr("Because you played %1").arg(m_home.becauseOf()), m_home.because(),
         m_home.isWaitingForBecause());
    show(m_new, false, tr("New this week"), m_home.newMusic(), asking);
    show(m_recent, false, tr("Recently played"), m_home.recent(), false);
    const QString country = m_home.popularIn();
    show(m_popular, true,
         isEverywhere(country) ? tr("Popular now") : tr("Popular in %1").arg(countryName(country)),
         m_home.popular(), asking);
    m_moods->setMoods(m_home.moods());
    m_moodShelf->setVisible(first && !m_home.moods().isEmpty());
    m_bring->setVisible(first);
    showOffline();
}

} // namespace olivia::ui
