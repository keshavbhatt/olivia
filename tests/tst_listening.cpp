#include "core/settings/settings.h"
#include "fake_catalogue.h"
#include "fake_server.h"
#include "fake_sounds.h"
#include "other_parts.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/library/library.h"
#include "services/lyrics/song_lyrics.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/choices.h"
#include "tk/ui/lists.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/testing.h"
#include "tk/ui/text.h"
#include "ui/cover_colours.h"
#include "ui/look.h"
#include "ui/pages/browse_page.h"
#include "ui/pages/home_page.h"
#include "ui/pages/search_page.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/grip.h"
#include "ui/parts/mood_grid.h"
#include "ui/parts/places.h"
#include "ui/parts/play_button.h"
#include "ui/parts/reach.h"
#include "ui/parts/seek_line.h"
#include "ui/parts/seek_row.h"
#include "ui/parts/song_row.h"
#include "ui/shell/backdrop.h"
#include "ui/shell/main_window.h"
#include "ui/shell/now_playing.h"
#include "ui/shell/picks_menu.h"
#include "ui/shell/player_bar.h"
#include "ui/shell/queue_column.h"
#include "ui/shell/suggestion_list.h"

#include <QApplication>
#include <QBuffer>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDesktopServices>
#include <QEnterEvent>
#include <QImage>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QPainter>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QWheelEvent>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia;
using olivia::core::Song;
using services::CatalogueError;
using services::Player;

namespace {

QByteArray picture(const QColor& colour)
{
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(colour);
    QByteArray png;
    QBuffer buffer(&png);
    image.save(&buffer, "PNG");
    return png;
}

} // namespace

/// Notes every window that opens beside the one under test: a part shown before it has its place.
class StrayWindows : public QObject
{
public:
    QStringList seen;

    bool eventFilter(QObject* object, QEvent* event) override
    {
        const auto* widget = event->type() == QEvent::Show ? qobject_cast<QWidget*>(object) : nullptr;
        if (widget != nullptr && widget->windowType() == Qt::Window &&
            qobject_cast<const ui::MainWindow*>(widget) == nullptr) {
            seen.append(QString::fromLatin1(widget->metaObject()->className()));
        }
        return false;
    }
};

/// From typing words to music that goes on, by the window's own controls.
class ListeningTest : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void onAddress(const QUrl& url) { m_address = url; }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QGuiApplication::setApplicationDisplayName(u"Olivia"_s);
        qApp->installEventFilter(&m_stray);
    }

    void init()
    {
        cleanup(); // Qt leaves it out after a test that was skipped before it began
        m_dir = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<FakeServer>(FakeAnswer{.body = tone(30)});
        m_server->answer(u"/green"_s, {.body = picture(QColor(20, 160, 90))});
        m_settings = std::make_unique<core::Settings>(m_dir->filePath(u"olivia.conf"_s));
        m_look = std::make_unique<ui::Look>(*qApp, *m_settings);
        tk::ui::setAnimationsOff(true);
        m_catalogue = std::make_unique<FakeCatalogue>();
        m_sounds = std::make_unique<FakeSounds>();
        for (const QString& id : {u"a"_s, u"b"_s, u"c"_s, u"d"_s}) {
            services::Sound sound;
            sound.songId = id;
            sound.url = m_server->address(u'/' + id);
            m_sounds->sounds.insert(id, sound);
        }
        m_catalogue->found.songs = {song(u"a"_s, u"Lantern Season"_s), song(u"b"_s, u"Paper Lanterns"_s),
                                    song(u"c"_s,
                                         u"A Lantern With a Name That Does Not Fit Into Any Row, However "
                                         u"Wide the Window Is Made by the One Who Looks for It"_s)};
        m_covers = std::make_unique<services::Covers>(m_dir->filePath(u"covers"_s));
        m_player = std::make_unique<Player>(*m_sounds, "null");
        m_playback = std::make_unique<services::Playback>(*m_player, *m_catalogue, [](const QStringList&) {});
        m_library = std::make_unique<services::Library>(u":memory:"_s);
        m_files = std::make_unique<services::OwnFiles>(m_library->store(), QString());
        m_offline = std::make_unique<services::OfflineSongs>(
            m_library->store(), *m_sounds, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        m_lyricsService = std::make_unique<services::LyricsService>(m_network, m_server->address(u"/api/"_s));
        m_lyrics = std::make_unique<services::SongLyrics>(m_library->store(), *m_lyricsService);
        m_window = std::make_unique<ui::MainWindow>(ui::Music{.settings = *m_settings,
                                                              .catalogue = *m_catalogue,
                                                              .covers = *m_covers,
                                                              .library = *m_library,
                                                              .files = *m_files,
                                                              .offline = *m_offline,
                                                              .connection = m_connection,
                                                              .lyrics = *m_lyrics,
                                                              .playback = *m_playback,
                                                              .engine = m_others.engine,
                                                              .heard = m_others.heard,
                                                              .proxies = m_others.proxies,
                                                              .supporter = m_others.supporter,
                                                              .places = m_places},
                                                    *m_look);
        m_window->resize(1280, 800);
        m_window->show();
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
    }

    void cleanup()
    {
        m_window.reset();
        m_playback.reset();
        m_player.reset();
        m_covers.reset();
        m_look.reset();
        const QStringList stray = std::exchange(m_stray.seen, {});
        QVERIFY2(stray.isEmpty(), qPrintable(stray.join(u' ')));
    }

    void fromWordsToMusicThatGoesOn()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        QTest::keyClick(m_window.get(), Qt::Key_K, Qt::ControlModifier);
        QTRY_VERIFY(field()->hasFocus());
        QTest::keyClicks(field(), u"lantern"_s);
        QTest::keyClick(field(), Qt::Key_Return);
        QCOMPARE(m_catalogue->searched, QStringList{u"lantern"_s});
        QTRY_COMPARE(rows().size(), 3);
        noFaults();

        QTest::mouseClick(rows().at(1), Qt::LeftButton);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QCOMPARE(m_player->song().id, u"b"_s);
        QVERIFY(playButton()->isPlaying());
        QVERIFY(!playButton()->isBusy());
        QCOMPARE(line(), u"Mira Vale"_s);
        QTRY_VERIFY(queue()->isVisible());
        m_catalogue->answer(0,
                            {.songs = {song(u"d"_s, u"Night Ferry"_s), song(u"a"_s, u"Lantern Season"_s)}});
        QTRY_COMPARE(queueRows().size(), 2);
        noFaults();

        // Space pauses, and plays on, wherever the keyboard is but in the search field.
        QTest::keyClick(m_window.get(), Qt::Key_Space);
        QTRY_COMPARE(m_player->state(), Player::State::Paused);
        QVERIFY(!playButton()->isPlaying());
        QTest::mouseClick(playButton(), Qt::LeftButton);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);

        QTest::mouseClick(queueRows().at(1), Qt::LeftButton);
        QTRY_COMPARE(m_player->song().id, u"a"_s);
    }

    void theWindowIsDyedByTheCover()
    {
        const QColor before = tk::ui::tokens().bg;
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        QTRY_VERIFY(tk::ui::tokens().bg != before);
        QVERIFY(qAbs(m_look->dyestuff().hue - 150) < 5);
    }

    void wordsReadOverAnyCover()
    {
        using tk::ui::contrast;
        ui::Backdrop backdrop;
        for (const core::Settings::Theme theme :
             {core::Settings::Theme::Dark, core::Settings::Theme::Light}) {
            m_settings->setTheme(theme);
            for (const QColor& colour : {QColor(255, 255, 255), QColor(0, 0, 0), QColor(255, 235, 0),
                                         QColor(0, 30, 255), QColor(255, 0, 0), QColor(0, 255, 120)}) {
                QImage cover(64, 64, QImage::Format_RGB32);
                cover.fill(colour);
                m_look->setRecord(ui::coloursOf(cover));
                backdrop.setCover(cover);
                QImage page(QSize(80, 80), QImage::Format_RGB32);
                QPainter p(&page);
                backdrop.paint(p, page.size());
                p.fillRect(0, 0, 40, 80, ui::Look::barOverBackdrop(ui::Look::kSideBar));
                p.end();
                const tk::ui::Tokens& t = tk::ui::tokens();
                for (const QColor& under : {page.pixelColor(10, 40), page.pixelColor(70, 40)}) {
                    for (const QColor& ink : {t.text, t.muted, t.accent, t.danger, t.warning}) {
                        QVERIFY2(
                            contrast(ink, under) >= 4.5,
                            qPrintable(colour.name() + u" ink "_s + ink.name() + u" on "_s + under.name()));
                    }
                }
            }
        }
    }

    void aPressOnTheLineMovesInTheSong()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        auto* seek = m_window->findChild<ui::SeekLine*>(u"seekLine"_s);
        QVERIFY(!seek->isEnabled());
        QTRY_VERIFY(seek->isEnabled());
        QTRY_COMPARE(m_player->length(), 30s);
        QTest::mouseClick(seek, Qt::LeftButton, {}, QPoint(seek->width() / 2, seek->height() / 2));
        QTRY_VERIFY(m_player->position() >= 14s);
        QVERIFY(m_player->position() < 18s);
    }

    void theBarSaysWhatIsWrong()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        m_playback->setSecondsShown(3);
        m_sounds->failing = {u"a"_s};
        m_playback->play({song(u"a"_s, u"Lantern Season"_s), song(u"b"_s, u"Paper Lanterns"_s)}, 0);
        QCOMPARE(line(), u"Cannot be played. Next in 3 s"_s);
        noFaults();
        auto* skip = button(u"Skip"_s);
        QVERIFY(skip != nullptr && skip->isVisible());
        skip->click();
        QCOMPARE(m_player->song().id, u"b"_s);
        QVERIFY(!skip->isVisible());

        m_window->setEngine({});
        m_sounds->sounds.clear();
        m_playback->play(song(u"b"_s, u"Paper Lanterns"_s));
        QCOMPARE(line(), u"Starts when Olivia is ready"_s);
        QVERIFY(playButton()->isBusy());
        m_window->setEngine({.state = services::Engine::State::Ready});
        QCOMPARE(line(), u"Getting the song..."_s);
    }

    void aSearchThatFailsCanBeTriedAgain()
    {
        m_catalogue->found = {.error = CatalogueError::Offline};
        m_window->search(u"lantern"_s);
        QTRY_VERIFY(button(u"Try again"_s) != nullptr);
        noFaults();
        m_catalogue->found = {};
        button(u"Try again"_s)->click();
        QTRY_VERIFY(m_window->findChildren<QPushButton*>().isEmpty() || button(u"Try again"_s) == nullptr);
        QCOMPARE(m_catalogue->searched.size(), 2);
        noFaults();
    }

    void theFieldSuggestsAndRemembers()
    {
        m_settings->addPastSearch(u"lantern season"_s);
        m_catalogue->suggested.words = {u"lantern festival"_s, u"lantern season"_s};
        field()->setFocus();
        QTest::keyClicks(field(), u"lan"_s);
        QTRY_VERIFY(list() != nullptr && list()->isVisible());
        noFaults();
        const auto* lines = list()->findChild<QListWidget*>();
        QTRY_COMPARE(lines->findItems(u"lantern festival"_s, Qt::MatchExactly).size(), 1);
        // The past search is not suggested twice.
        QCOMPARE(lines->findItems(u"lantern season"_s, Qt::MatchExactly).size(), 1);
        list()->step(1);
        list()->step(1);
        QCOMPARE(list()->marked(), u"lantern festival"_s);
        QTest::keyClick(field(), Qt::Key_Escape);
        QVERIFY(!list()->isVisible());
        QCOMPARE(field()->text(), u"lan"_s);
        QTest::keyClick(field(), Qt::Key_Down);
        QTest::keyClick(field(), Qt::Key_Down);
        QTest::keyClick(field(), Qt::Key_Return);
        QCOMPARE(m_catalogue->searched, QStringList{u"lantern season"_s});
        QCOMPARE(m_settings->pastSearches(), QStringList{u"lantern season"_s});
    }

    void ownSongsAreSuggestedAndPlayAtOnce()
    {
        m_library->setLiked(song(u"b"_s, u"Paper Lanterns"_s), true);
        QTest::keyClick(m_window.get(), Qt::Key_K, Qt::ControlModifier);
        QTest::keyClicks(field(), u"paper"_s);
        const auto own = [this] {
            const auto* rows = list()->findChild<QListWidget*>();
            const auto found = rows->findItems(u"Paper Lanterns, Mira Vale"_s, Qt::MatchExactly);
            return found.isEmpty() ? QPoint() : rows->visualItemRect(found.first()).center();
        };
        QTRY_VERIFY(!own().isNull());
        QTest::mouseClick(list()->findChild<QListWidget*>()->viewport(), Qt::LeftButton, {}, own());
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        QVERIFY(!list()->isVisible());
    }

    void wordsThatFindNothingLeadToOthers()
    {
        m_catalogue->found = {};
        m_catalogue->suggested.words = {u"lantern season"_s};
        m_window->search(u"lnatern sesson"_s);
        QTRY_VERIFY(m_window->findChild<QPushButton*>(u"searchInstead"_s) != nullptr);
        noFaults();
        m_window->findChild<QPushButton*>(u"searchInstead"_s)->click();
        QCOMPARE(m_catalogue->searched.last(), u"lantern season"_s);
        QCOMPARE(field()->text(), u"lantern season"_s);
    }

    void aSongThatIsGoneIsSwappedForAnother()
    {
        const core::Song gone = song(u"x"_s, u"Lantern Season"_s);
        m_library->setLiked(gone, true);
        const qint64 list = m_library->playlists().add({.name = u"Mine"_s}, {gone});
        m_window->openPlace(ui::MainWindow::Liked);
        QTRY_COMPARE(rows().size(), 1);
        QVERIFY(m_window->findChild<QPushButton*>(u"findAnother"_s) == nullptr);
        m_library->setGone(u"x"_s, true);
        QTRY_VERIFY(m_window->findChild<QPushButton*>(u"findAnother"_s) != nullptr);
        noFaults();
        m_window->findChild<QPushButton*>(u"findAnother"_s)->click();
        QTRY_VERIFY(m_library->isLiked(u"a"_s));
        QVERIFY(!m_library->isLiked(u"x"_s));
        QCOMPARE(m_library->playlists().songs(list).first().id, u"a"_s);
        QTRY_COMPARE(rows().size(), 1);
        QCOMPARE(rows().first()->song().id, u"a"_s);
    }

    void likedSongsAreSortedAsChosen()
    {
        m_library->setLiked(song(u"a"_s, u"Zephyr"_s), true);
        m_library->setLiked(song(u"b"_s, u"Amber"_s), true);
        m_library->setLiked(song(u"c"_s, u"Mist"_s), true);
        m_window->openPlace(ui::MainWindow::Liked);
        QTRY_COMPARE(rows().size(), 3);
        QCOMPARE(rows().first()->song().id, u"c"_s);
        m_settings->setLikedOrder(core::Settings::LikedOrder::Title);
        QTRY_COMPARE(rows().first()->song().id, u"b"_s);
        noFaults();
    }

    void queuedSongsAreMovedByTheirGrips()
    {
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        for (const QString& id : {u"b"_s, u"c"_s, u"d"_s}) {
            m_playback->playLast(song(id, id));
        }
        const auto queued = [this] {
            QStringList ids;
            const auto songs = m_playback->queue().part(core::Queue::Part::Queued);
            for (const core::Song& one : songs) {
                ids.append(one.id);
            }
            return ids.join(QString());
        };
        const auto grips = [this] { return queue()->findChildren<ui::Grip*>(); };
        QTRY_VERIFY(grips().size() == 3 && grips().first()->isVisible());
        noFaults();
        QTest::keyClick(grips().first(), Qt::Key_Down);
        QCOMPARE(queued(), u"cbd"_s);
        QTRY_VERIFY(queue()->findChild<QWidget*>(u"queuedSongs"_s)->isVisible());

        QTest::qWait(50);
        auto* list = queue()->findChildren<QWidget*>(u"queuedSongs"_s).last();
        const QList<ui::Grip*> held = list->findChildren<ui::Grip*>();
        QTest::mousePress(held.last(), Qt::LeftButton);
        QTest::mouseMove(list, QPoint(list->width() / 2, 4));
        QTest::mouseRelease(list, Qt::LeftButton, {}, QPoint(list->width() / 2, 4));
        QCOMPARE(queued(), u"dcb"_s);
    }

    void theRestOfAListIsMovedToo()
    {
        m_playback->play({song(u"a"_s, u"a"_s), song(u"b"_s, u"b"_s), song(u"c"_s, u"c"_s)}, 0,
                         u"Evenings"_s);
        m_playback->playLast(song(u"x"_s, u"x"_s));
        const auto grips = [this] {
            const QList<QWidget*> lists = queue()->findChildren<QWidget*>(u"listedSongs"_s);
            return lists.isEmpty() ? QList<ui::Grip*>() : lists.last()->findChildren<ui::Grip*>();
        };
        QTRY_VERIFY(grips().size() == 2 && grips().first()->isVisible());
        noFaults();
        QTest::keyClick(grips().first(), Qt::Key_Down);
        const auto list = m_playback->queue().part(core::Queue::Part::List);
        QCOMPARE(list.first().id, u"c"_s);
        QCOMPARE(list.last().id, u"b"_s);
        QTRY_VERIFY(grips().size() == 2 && grips().last()->hasFocus());
    }

    void theEmptyPartsOfTheBarOpenNowPlaying()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        auto* bar = m_window->findChild<ui::PlayerBar*>();
        const auto isOpen = [this] { return m_window->findChild<ui::NowPlaying*>()->isVisible(); };
        const QPoint empty(bar->width() / 4, bar->height() / 2);
        QTest::mouseClick(bar, Qt::LeftButton, {}, empty);
        QVERIFY(!isOpen()); // nothing plays
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        QTRY_COMPARE(m_player->state(), services::Player::State::Playing);
        QTest::mouseClick(bar, Qt::LeftButton, {}, empty);
        QVERIFY(isOpen());
        QTest::mouseClick(bar, Qt::LeftButton, {}, empty);
        QVERIFY(!isOpen());
        // Beside the line of the song, or on a button that is off, a press is a miss.
        auto* row = bar->findChild<ui::SeekRow*>();
        QTest::mouseClick(bar, Qt::LeftButton, {}, row->mapTo(bar, QPoint(2, row->height() / 2)));
        QVERIFY(!isOpen());
        auto* more = bar->findChild<QToolButton*>(u"moreForSong"_s);
        more->setEnabled(false);
        QTest::mouseClick(bar, Qt::LeftButton, {}, more->mapTo(bar, more->rect().center()));
        QVERIFY(!isOpen());
        more->setEnabled(true);
    }

    void backLeavesTheResults()
    {
        m_window->openPlace(ui::MainWindow::Liked);
        auto* back = m_window->findChild<QToolButton*>(u"backButton"_s);
        QVERIFY(!back->isVisible());
        m_window->search(u"lantern"_s);
        QVERIFY(back->isVisible());
        QCOMPARE(m_window->findChild<tk::ui::Rail*>()->current(), -1);
        back->click();
        QCOMPARE(m_window->place(), static_cast<int>(ui::MainWindow::Liked));
        QVERIFY(!back->isVisible());
        QVERIFY(field()->text().isEmpty());
    }

    void likedSongsAreInTheirPlace()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        m_window->openPlace(ui::MainWindow::Liked);
        QTRY_VERIFY(button(u"Find something to like"_s) != nullptr);
        noFaults();
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        QTest::keyClick(m_window.get(), Qt::Key_L);
        QVERIFY(m_library->isLiked(u"a"_s));
        m_library->setLiked(song(u"b"_s, u"Paper Lanterns"_s), true);
        QTRY_COMPARE(rows().size(), 2);
        QCOMPARE(rows().first()->song().id, u"b"_s);
        QTRY_VERIFY(button(u"Pause"_s) != nullptr);
        noFaults();
        QTest::mouseClick(rows().first(), Qt::LeftButton);
        QCOMPARE(m_player->song().id, u"b"_s);
        QCOMPARE(m_playback->queue().part(core::Queue::Part::List).size(), 1);
        rows().last()->findChild<QToolButton*>(u"likeButton"_s)->click();
        QTRY_COMPARE(rows().size(), 1);
        QVERIFY(!m_library->isLiked(u"a"_s));
    }

    void resultsLeadToPagesAndBack()
    {
        fillPages();
        m_window->openPlace(ui::MainWindow::Liked);
        m_window->search(u"lantern"_s);
        QTRY_COMPARE(rows().size(), 3);
        QCOMPARE(tiles().size(), 2);
        noFaults();
        QTest::mouseClick(tiles().first(), Qt::LeftButton);
        QTRY_COMPARE(rows().size(), 2); // the artist's songs
        noFaults();
        QTest::mouseClick(tiles().first(), Qt::LeftButton);
        QTRY_COMPARE(rows().size(), 3); // the album's
        noFaults();
        const QStringList opened{u"UCmira"_s, u"MPREb_tide"_s};
        QCOMPARE(m_catalogue->opened, opened);
        // A key presses its button for a moment before that acts.
        for (const int place : {9, 8, static_cast<int>(ui::MainWindow::Liked)}) {
            QTest::keyClick(m_window.get(), Qt::Key_Left, Qt::AltModifier);
            QTRY_COMPARE(m_window->place(), place);
        }
        QVERIFY(!m_window->findChild<QToolButton*>(u"backButton"_s)->isVisible());
    }

    void anAlbumPlaysInTheQueuesPlaceAndGivesItBack()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        fillPages();
        m_playback->play(song(u"d"_s, u"Sugar Static"_s));
        m_playback->playLast(song(u"b"_s, u"Paper Lanterns"_s));
        m_window->openPage(
            {.kind = core::Kind::Album, .id = u"MPREb_tide"_s, .title = u"Low Tide Letters"_s});
        auto* play = m_window->findChild<QPushButton*>(u"playPage"_s);
        QTRY_VERIFY(play->isEnabled());
        play->click();
        QCOMPARE(m_player->song().id, u"a"_s);
        QVERIFY(m_playback->queue().part(core::Queue::Part::Queued).isEmpty());
        QCOMPARE(m_playback->queue().part(core::Queue::Part::List).size(), 2);
        QCOMPARE(play->text(), u"Pause"_s);
        QTRY_VERIFY(button(u"Undo"_s) != nullptr);
        noFaults();
        button(u"Undo"_s)->click();
        QCOMPARE(m_player->song().id, u"d"_s);
        QCOMPARE(m_playback->queue().part(core::Queue::Part::Queued).size(), 1);
        QCOMPARE(play->text(), u"Play"_s);

        m_window->findChild<QToolButton*>(u"likePage"_s)->click();
        m_window->openPlace(ui::MainWindow::AlbumsAndArtists);
        QTRY_COMPARE(tiles().size(), 1);
        noFaults();
    }

    void aLongPlaylistPlaysToItsEndFromItsPageAndItsCard()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        fillBrowse();
        const core::Card list{.kind = core::Kind::Playlist, .id = u"VLquiet"_s, .title = u"Still water"_s};
        m_catalogue->pages[list.id] = {
            .page = {.about = list, .shelves = {{.songs = m_catalogue->found.songs}}, .next = u"rest"_s}};
        const services::PageAnswer rest{
            .page = {.shelves = {{.songs = {song(u"x"_s, u"Slow Harbour"_s), song(u"y"_s, u"Kites"_s)}}}}};
        const auto coming = [this] { return m_playback->queue().part(core::Queue::Part::List).size(); };

        // Played while the page still reads, and left before it is done.
        m_catalogue->holdsMore = true;
        m_window->openPage(list);
        QTRY_COMPARE(rows().size(), 3);
        button(u"Play"_s)->click();
        QCOMPARE(coming(), 2);
        m_window->openPlace(ui::MainWindow::Liked);
        m_catalogue->answerMore(rest);
        QTRY_COMPARE(coming(), 4);

        m_catalogue->holdsMore = false;
        m_catalogue->pages[u"rest"_s] = rest;
        m_window->openPage(list);
        QTRY_COMPARE(rows().size(), 5);
        QTest::mouseClick(rows().at(1), Qt::LeftButton);
        QCOMPARE(coming(), 3);

        m_playback->play(song(u"d"_s, u"Sugar Static"_s));
        m_window->openPage({.kind = core::Kind::Mood, .id = u"FEmood calm"_s, .title = u"Calm"_s});
        QTRY_COMPARE(tiles().size(), 1);
        tiles().first()->findChild<QAbstractButton*>()->click();
        QTRY_COMPARE(coming(), 4);
        QCOMPARE(m_player->song().id, u"a"_s);
    }

    void aPageThatDoesNotOpenSaysSoAndTriesAgain()
    {
        m_window->openPage(
            {.kind = core::Kind::Album, .id = u"MPREb_tide"_s, .title = u"Low Tide Letters"_s});
        QTRY_VERIFY(button(u"Try again"_s) != nullptr);
        noFaults();
        fillPages();
        button(u"Try again"_s)->click();
        QTRY_COMPARE(rows().size(), 3);
    }

    void oneKindOfResultsGoesOn()
    {
        fillPages();
        m_window->search(u"lantern"_s);
        auto* tabs = m_window->findChild<ui::SearchPage*>()->findChild<tk::ui::SegmentBox*>();
        QTRY_VERIFY(tabs != nullptr && tabs->isVisible());
        tabs->setCurrent(ui::SearchPage::Albums);
        QTRY_COMPARE(tiles().size(), 1);
        noFaults();
        button(u"Show more"_s)->click();
        QTRY_COMPARE(tiles().size(), 2);
        QVERIFY(button(u"Show more"_s) == nullptr);
        tabs->setCurrent(ui::SearchPage::Playlists);
        QTRY_VERIFY(tiles().isEmpty());
        noFaults();
    }

    void aFirstStartOffersMusicAtOnce()
    {
        fillBrowse();
        m_window->openPlace(ui::MainWindow::Liked);
        m_window->openPlace(ui::MainWindow::Home);
        QTRY_COMPARE(tiles().size(), 3);
        QVERIFY(heading(u"Welcome to Olivia"_s));
        QVERIFY(heading(u"Popular in India"_s));
        QCOMPARE(moods().size(), 2);
        noFaults();
        QTest::mouseClick(tiles().first(), Qt::LeftButton);
        QCOMPARE(m_player->song().id, u"a"_s);

        moods().first()->click();
        QTRY_VERIFY(heading(u"Quiet evenings"_s));
        QCOMPARE(tiles().size(), 1);
        noFaults();
        QTest::keyClick(m_window.get(), Qt::Key_Left, Qt::AltModifier);
        QTRY_COMPARE(m_window->place(), static_cast<int>(ui::MainWindow::Home));
        button(u"All moods"_s)->click();
        QCOMPARE(m_window->place(), static_cast<int>(ui::MainWindow::Browse));
        QTRY_COMPARE(moods().size(), 3);
        QVERIFY(heading(u"Calm"_s));
        QCOMPARE(tiles().size(), 1);
        noFaults();
    }

    void homeGrowsFromWhatWasHeard()
    {
        fillBrowse();
        const QDateTime now = QDateTime::currentDateTime();
        m_library->addPlay(song(u"a"_s, u"Lantern Season"_s), 60s, now.addSecs(-60));
        m_library->addPlay(song(u"b"_s, u"Paper Lanterns"_s), 60s, now);
        m_window->openPlace(ui::MainWindow::Liked);
        m_window->openPlace(ui::MainWindow::Home);
        QVERIFY(heading(u"Home"_s));
        QVERIFY(heading(u"Because you played Mira Vale"_s));
        noFaults();
        QCOMPARE(m_catalogue->asked.last(), u"b"_s);
        m_catalogue->answer(m_catalogue->asked.size() - 1,
                            {.songs = {song(u"c"_s, u"Monsoon Radio"_s), song(u"d"_s, u"Northbound"_s)}});
        QTRY_COMPARE(tiles().size(), 5); // two like it, one new album, two heard
        noFaults();
        m_window->resize(760, 520);
        noFaults();
    }

    void theWheelOverTheVolumeButtonSetsTheVolume()
    {
        auto* volume = m_window->findChild<QToolButton*>(u"volumeButton"_s);
        QVERIFY(volume != nullptr);
        const auto turn = [volume](int angle) {
            const QPointF middle = QRectF(volume->rect()).center();
            QWheelEvent wheel(middle, volume->mapToGlobal(middle), {}, {0, angle}, Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(volume, &wheel);
        };
        m_player->setVolume(50);
        turn(120);
        QCOMPARE(m_player->volume(), 55);
        QCOMPARE(m_settings->volume(), 55);
        turn(-60);
        QCOMPARE(m_player->volume(), 55);
        turn(-60);
        QCOMPARE(m_player->volume(), 50);
        m_player->setMuted(true);
        turn(-120);
        QVERIFY(m_player->isMuted());
        turn(120);
        QVERIFY(!m_player->isMuted());
        QCOMPARE(m_player->volume(), 50);
    }

    void aRowShowsItsQuietButtonOnlyWhenItIsPointedAt()
    {
        auto* row = new ui::SongRow(*m_covers, song(u"a"_s, u"Lantern Season"_s), ui::SongRow::Look::Narrow,
                                    0, m_window.get());
        auto* quiet = new QToolButton;
        row->addQuietAction(quiet);
        auto* menu = new QToolButton;
        row->addMenu(menu);
        row->resize(300, row->sizeHint().height());
        row->move(m_window->mapFromGlobal(QCursor::pos()) + QPoint(100, 100));
        row->show();
        QVERIFY(!quiet->isVisible());
        const QPoint place = menu->pos();
        QEnterEvent enter({5, 5}, {5, 5}, {5, 5});
        QApplication::sendEvent(row, &enter);
        QVERIFY(quiet->isVisible());
        QCOMPARE(menu->pos(), place);
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(row, &leave);
        QVERIFY(!quiet->isVisible());
        m_window->activateWindow();
        menu->setFocus();
        QTRY_VERIFY(quiet->isVisible());
        delete row;
    }

    void aSuggestionIsHiddenFromItsMenu()
    {
        const QDateTime now = QDateTime::currentDateTime();
        m_library->addPlay(song(u"a"_s, u"Lantern Season"_s), 60s, now.addSecs(-60));
        m_library->addPlay(song(u"b"_s, u"Paper Lanterns"_s), 60s, now);
        m_window->openPlace(ui::MainWindow::Liked);
        m_window->openPlace(ui::MainWindow::Home);
        m_catalogue->answer(m_catalogue->asked.size() - 1,
                            {.songs = {song(u"c"_s, u"Monsoon Radio"_s), song(u"d"_s, u"Northbound"_s)}});
        QTRY_VERIFY(tileOf(u"c"_s) != nullptr);
        const auto choose = [this](const QString& id, const QString& what) {
            QWidget* tile = tileOf(id);
            QContextMenuEvent asked(QContextMenuEvent::Keyboard, QPoint(), tile->mapToGlobal(QPoint()));
            QApplication::sendEvent(tile, &asked);
            auto* menu = tile->findChild<QMenu*>(u"cardMenu"_s);
            QVERIFY(menu != nullptr && menu->isVisible());
            const QList<QAction*> actions = menu->actions();
            const auto one =
                std::ranges::find_if(actions, [&what](const QAction* each) { return each->text() == what; });
            QVERIFY(one != actions.end());
            menu->close();
            (*one)->trigger();
        };
        choose(u"c"_s, u"Hide this suggestion"_s);
        QTRY_VERIFY(tileOf(u"c"_s) == nullptr);
        QVERIFY(tileOf(u"d"_s) != nullptr);
        button(u"Undo"_s)->click();
        QTRY_VERIFY(tileOf(u"c"_s) != nullptr);

        choose(u"d"_s, u"Hide the whole shelf"_s);
        QTRY_VERIFY(tileOf(u"c"_s) == nullptr && tileOf(u"d"_s) == nullptr);
        QVERIFY(!heading(u"Because you played Mira Vale"_s));
        // What was heard is no suggestion.
        QVERIFY(tileOf(u"a"_s) != nullptr);
        noFaults();
        m_library->hiddenOnHome().showAll();
        QTRY_VERIFY(tileOf(u"d"_s) != nullptr);
    }

    void whatWasHeardCanBeForgottenAndTakenBack()
    {
        m_library->addPlay(song(u"a"_s, u"Lantern Season"_s), 60s, QDateTime::currentDateTime());
        m_places.showRecent();
        QTRY_COMPARE(rows().size(), 1);
        noFaults();
        button(u"Clear"_s)->click();
        QTRY_VERIFY(rows().isEmpty());
        QVERIFY(button(u"Clear"_s) == nullptr);
        noFaults();
        button(u"Undo"_s)->click();
        QTRY_COMPARE(rows().size(), 1);
    }

    void browseShowsTheChartsOfACountry()
    {
        fillBrowse();
        m_window->openPlace(ui::MainWindow::Browse);
        QTRY_COMPARE(rows().size(), 3);
        noFaults();
        auto* country = m_window->findChild<QComboBox*>(u"chartCountry"_s);
        QCOMPARE(country->currentText(), u"India"_s);
        QCOMPARE(country->itemText(0), u"Everywhere"_s);
        const int norway = country->findText(u"Norway"_s);
        QVERIFY(norway > 0);
        country->setCurrentIndex(norway);
        Q_EMIT country->activated(norway);
        QCOMPARE(m_catalogue->charted.last(), u"NO"_s);
        QCOMPARE(m_settings->chartCountry(), u"NO"_s);

        QTRY_VERIFY(button(u"Play all"_s) != nullptr);
        button(u"Play all"_s)->click();
        QTRY_COMPARE(m_playback->queue().part(core::Queue::Part::List).size(), 2);

        auto* tabs = m_window->findChild<ui::BrowsePage*>()->findChild<tk::ui::Tabs*>();
        tabs->setCurrent(ui::BrowsePage::NewMusic);
        QTRY_COMPARE(tiles().size(), 1);
        QVERIFY(heading(u"New albums"_s));
        noFaults();
    }

    void aStationPlaysUntilSomethingElseIsChosen()
    {
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        const QString id = u"radio:fip"_s;
        m_sounds->sounds.insert(id, {.songId = id, .url = m_server->address(u"/station"_s)});
        fillBrowse();
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        m_window->openBrowse(ui::BrowsePage::Radio);
        const auto row = [this, id] { return m_window->findChild<tk::ui::ListRow*>(id); };
        QTRY_VERIFY(row() != nullptr && row()->isVisible());
        QTest::mouseClick(row(), Qt::LeftButton);
        QCOMPARE(m_player->song().id, id);
        QVERIFY(row()->isSelected());
        QVERIFY(m_playback->queue().coming().isEmpty());
        QVERIFY(m_catalogue->searched.isEmpty());
        QVERIFY(!m_window->findChild<ui::SeekLine*>()->isVisible());
        QVERIFY(!m_window->findChild<QToolButton*>(u"shuffleButton"_s)->isVisible());
        QVERIFY(!m_window->findChild<QToolButton*>(u"lyricsButton"_s)->isVisible());
        QTRY_COMPARE(line(), u"Live radio, 128 kbps"_s);
        noFaults();
        if (m_player->isUsable()) {
            QTRY_COMPARE(m_player->state(), Player::State::Playing);
            QCOMPARE(playButton()->accessibleName(), u"Stop"_s);
            QTest::mouseClick(playButton(), Qt::LeftButton);
            QCOMPARE(m_player->state(), Player::State::Stopped);
        }
        // It can be liked, and is still no song.
        row()->findChild<QToolButton*>(u"likeButton"_s)->click();
        QVERIFY(m_library->isLiked(id));
        QCOMPARE(m_library->likedCount(), 0);
        QVERIFY(m_library->liked().isEmpty());
        m_window->openPlace(ui::MainWindow::Home);
        m_window->openBrowse(ui::BrowsePage::Radio);
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        QTRY_VERIFY(m_window->findChild<ui::SeekLine*>()->isVisible());
        QVERIFY(!row()->isSelected());
    }

    void liveRadioLeadsToRadiobox()
    {
        const QStringList ways{u"snap"_s, u"https"_s};
        for (const QString& way : ways) {
            QDesktopServices::setUrlHandler(way, this, "onAddress");
        }
        m_window->openBrowse(ui::BrowsePage::Radio);
        const auto get = [this] { return m_window->findChild<QPushButton*>(u"getRadiobox"_s); };
        QTRY_VERIFY(get() != nullptr && get()->isVisible());
        noFaults();
        get()->click();
        QVERIFY2(m_address.toString().contains(u"radiobox"_s), qPrintable(m_address.toString()));
        for (const QString& way : ways) {
            QDesktopServices::unsetUrlHandler(way);
        }
    }

    void chartsThatDoNotComeCanBeAskedForAgain()
    {
        m_catalogue->charts.error = CatalogueError::Refused;
        m_window->openPlace(ui::MainWindow::Browse);
        QTRY_VERIFY(button(u"Try again"_s) != nullptr);
        noFaults();
        fillBrowse();
        button(u"Try again"_s)->click();
        QTRY_COMPARE(rows().size(), 3);
    }

    void homeSaysHowTheEngineIsComing()
    {
        using services::Engine;
        m_window->setEngine({.state = Engine::State::Fetching, .fetched = 14'000'000, .total = 34'000'000});
        auto* line = m_window->findChild<ui::HomePage*>()->findChild<tk::ui::ProgressLine*>();
        QVERIFY(line->isVisible());
        noFaults();
        m_window->setEngine({.state = Engine::State::Missing, .problem = Engine::Problem::Offline});
        QVERIFY(!line->isVisible());
        const QSignalSpy wanted(m_window.get(), &ui::MainWindow::engineWanted);
        m_window->findChild<tk::ui::NoteBox*>(u"noEngine"_s)->actionButton()->click();
        QCOMPARE(wanted.size(), 1);
        noFaults();
        m_window->setEngine({.state = Engine::State::Ready});
        QVERIFY(!m_window->findChild<tk::ui::NoteBox*>(u"noEngine"_s)->isVisible());
    }

    void howOliviaPicksIsChosenBesideThePicks()
    {
        m_playback->setTaste({.known = [this] { return QList<Song>{song(u"c"_s, u"Monsoon Radio"_s)}; }});
        m_playback->play(song(u"a"_s, u"Lantern Season"_s));
        m_catalogue->answer(m_catalogue->asked.size() - 1,
                            {.songs = {song(u"b"_s, u"Paper Lanterns"_s), song(u"c"_s, u"Monsoon Radio"_s)}});
        QTRY_VERIFY(m_window->findChild<QToolButton*>(u"tunePicks"_s) != nullptr);
        m_window->findChild<QToolButton*>(u"tunePicks"_s)->click();
        auto* menu = m_window->findChild<ui::PicksMenu*>();
        QTRY_VERIFY(menu->isVisible());
        noFaults();
        for (const int share : {0, 1, 2}) {
            menu->findChild<tk::ui::SegmentBox*>()->segment(share)->click();
            noFaults();
        }
        QCOMPARE(m_settings->share(), core::Share::New);
        QTRY_COMPARE(m_playback->queue().coming().size(), 1);
        QVERIFY(menu->isVisible());
        menu->findChild<tk::ui::Switch*>()->click();
        QVERIFY(!m_settings->goesOn());
        QVERIFY(m_playback->queue().coming().isEmpty());
        menu->close();
        QTRY_VERIFY(button(u"Go on with similar songs"_s) != nullptr);
        button(u"Go on with similar songs"_s)->click();
        QVERIFY(m_playback->goesOn());
    }

    void aLongListShowsItsNextSongsAndTheWayToTheRest()
    {
        QList<core::Song> list;
        for (int i = 0; i < 30; ++i) {
            list.append(song(u"long%1"_s.arg(i), u"Song %1"_s.arg(i)));
        }
        m_playback->play(list, 0, u"Liked songs"_s);
        QTRY_VERIFY(button(u"26 more songs"_s) != nullptr);
        const QList<tk::ui::Paragraph*> words = m_window->findChildren<tk::ui::Paragraph*>();
        QVERIFY(std::ranges::any_of(words, [](const tk::ui::Paragraph* one) {
            return one->isVisible() && one->paragraph().startsWith(u"Similar songs"_s);
        }));
        noFaults();
        button(u"26 more songs"_s)->click();
        QTRY_VERIFY(button(u"6 more songs"_s) != nullptr);
        m_playback->clear(core::Queue::Part::List);
        QTRY_VERIFY(button(u"6 more songs"_s) == nullptr);
        QCOMPARE(m_player->song().id, u"long0"_s);
    }

    void shuffleAndRepeatShowAndWork()
    {
        m_playback->play(m_catalogue->found.songs, 0);
        QTest::keyClick(m_window.get(), Qt::Key_S);
        QVERIFY(m_playback->queue().isShuffled());
        m_window->findChild<QToolButton*>(u"repeatButton"_s)->click();
        QVERIFY(m_playback->isRepeating());
        QTRY_VERIFY(button(u"Turn Repeat off"_s) != nullptr);
        noFaults();
        button(u"Turn Repeat off"_s)->click();
        QVERIFY(!m_playback->isRepeating());
    }

    void everySizeHoldsEverything()
    {
        m_window->search(u"lantern"_s);
        m_playback->play(m_catalogue->found.songs.last());
        m_playback->playLast(song(u"b"_s, u"Paper Lanterns"_s));
        for (const double text : {1.0, 1.5}) {
            m_settings->setTextSize(text);
            for (const QSize size :
                 {QSize(1920, 1010), QSize(1280, 800), QSize(1024, 640), QSize(760, 520)}) {
                m_window->resize(size);
                QTest::qWait(30);
                noFaults();
            }
        }
        m_settings->setTextSize(1.0);
    }

private:
    [[nodiscard]] ui::CardTile* tileOf(const QString& id) const
    {
        const auto all = m_window->findChildren<ui::CardTile*>();
        const auto one = std::ranges::find_if(
            all, [&id](const ui::CardTile* tile) { return tile->isVisible() && tile->card().id == id; });
        return one == all.end() ? nullptr : *one;
    }
    [[nodiscard]] Song song(const QString& id, const QString& title) const
    {
        Song song;
        song.id = id;
        song.title = title;
        song.artists = {{u"Mira Vale"_s, {}}};
        song.album.name = u"Low Tide Letters"_s;
        song.length = 238s;
        song.cover = m_server->address(u"/green"_s);
        return song;
    }
    [[nodiscard]] QLineEdit* field() const { return m_window->findChild<QLineEdit*>(u"searchField"_s); }
    [[nodiscard]] QString line() const
    {
        return m_window->findChild<tk::ui::ElidedLabel*>(u"playerLine"_s)->text();
    }
    [[nodiscard]] ui::PlayButton* playButton() const
    {
        return m_window->findChild<ui::PlayButton*>(u"playButton"_s);
    }
    [[nodiscard]] ui::QueueColumn* queue() const { return m_window->findChild<ui::QueueColumn*>(); }
    [[nodiscard]] ui::SuggestionList* list() const { return m_window->findChild<ui::SuggestionList*>(); }
    [[nodiscard]] QList<ui::SongRow*> queueRows() const
    {
        return shown(queue()->findChildren<ui::SongRow*>());
    }
    [[nodiscard]] QList<ui::SongRow*> rows() const
    {
        QList<ui::SongRow*> rows = shown(m_window->findChildren<ui::SongRow*>());
        rows.removeIf([this](const ui::SongRow* row) { return queue()->isAncestorOf(row); });
        return rows;
    }
    [[nodiscard]] static QList<ui::SongRow*> shown(QList<ui::SongRow*> rows)
    {
        rows.removeIf([](const ui::SongRow* row) { return !row->isVisible(); });
        return rows;
    }
    void fillBrowse()
    {
        const core::Card quiet{.kind = core::Kind::Mood, .id = u"FEmood calm"_s, .title = u"Calm"_s};
        const core::Card loud{.kind = core::Kind::Mood, .id = u"FEmood party"_s, .title = u"Party"_s};
        const core::Card folk{.kind = core::Kind::Mood, .id = u"FEmood folk"_s, .title = u"Folk"_s};
        const core::Card list{.kind = core::Kind::Playlist, .id = u"VLquiet"_s, .title = u"Still water"_s};
        const core::Card tide{.kind = core::Kind::Album,
                              .id = u"MPREb_tide"_s,
                              .title = u"Low Tide Letters"_s,
                              .line = u"Mira Vale"_s};
        m_catalogue->charts = {
            .songs = m_catalogue->found.songs, .country = u"IN"_s, .countries = {u"IN"_s, u"ZZ"_s, u"NO"_s}};
        m_catalogue->newest.page.shelves = {{.title = u"Albums & singles"_s, .cards = {tide}}};
        m_catalogue->moodPage.page.shelves = {{.title = u"Moods & moments"_s, .cards = {quiet, loud}},
                                              {.title = u"Genres"_s, .cards = {folk}}};
        m_catalogue->pages[quiet.id].page.shelves = {{.title = u"Quiet evenings"_s, .cards = {list}}};
    }
    [[nodiscard]] QList<ui::MoodTile*> moods() const
    {
        QList<ui::MoodTile*> shown = m_window->findChildren<ui::MoodTile*>();
        shown.removeIf([](const ui::MoodTile* one) { return !one->isVisible(); });
        return shown;
    }
    /// Whether these words stand as a title or a heading in sight.
    [[nodiscard]] bool heading(const QString& words) const
    {
        return std::ranges::any_of(
            m_window->findChildren<tk::ui::ElidedLabel*>(),
            [&words](const tk::ui::ElidedLabel* one) { return one->isVisible() && one->text() == words; });
    }
    void fillPages()
    {
        const core::Card mira{.kind = core::Kind::Artist, .id = u"UCmira"_s, .title = u"Mira Vale"_s};
        const core::Card tide{.kind = core::Kind::Album,
                              .id = u"MPREb_tide"_s,
                              .title = u"Low Tide Letters"_s,
                              .line = u"Mira Vale \u2022 2026"_s};
        core::Card blue = tide;
        blue.id = u"MPREb_blue"_s;
        m_catalogue->mixed.page = {
            .best = mira,
            .shelves = {{.title = u"Artists"_s, .cards = {mira}}, {.title = u"Albums"_s, .cards = {tide}}}};
        m_catalogue->kinds[core::Kind::Album].page = {.shelves = {{.cards = {tide}}},
                                                      .next = u"more-albums"_s};
        m_catalogue->pages[u"more-albums"_s] = {.page = {.shelves = {{.cards = {blue}}}}};
        m_catalogue->pages[u"UCmira"_s] = {
            .page = {.about = mira,
                     .shelves = {{.title = u"Top songs"_s, .songs = m_catalogue->found.songs.first(2)},
                                 {.title = u"Albums"_s, .cards = {tide, blue}}},
                     .radio = u"a RDEM1"_s}};
        m_catalogue->pages[u"MPREb_tide"_s] = {
            .page = {.about = tide,
                     .artists = {{.name = u"Mira Vale"_s, .id = u"UCmira"_s}},
                     .shelves = {{.songs = m_catalogue->found.songs}}}};
    }
    [[nodiscard]] QList<ui::CardTile*> tiles() const
    {
        QList<ui::CardTile*> tiles = m_window->findChildren<ui::CardTile*>();
        tiles.removeIf([](const ui::CardTile* tile) { return !tile->isVisible(); });
        return tiles;
    }
    [[nodiscard]] QPushButton* button(const QString& words) const
    {
        for (QPushButton* button : m_window->findChildren<QPushButton*>()) {
            if (button->text() == words && button->isVisible()) {
                return button;
            }
        }
        return nullptr;
    }
    void noFaults() const
    {
        QCoreApplication::processEvents();
        // Words given no room at all are not "clipped" to the guards.
        for (const tk::ui::ElidedLabel* label : m_window->findChildren<tk::ui::ElidedLabel*>()) {
            QVERIFY2(
                !label->isVisible() || label->text().isEmpty() || label->width() >= 24,
                qPrintable(u"no room for: %1 (%2 px in %3, window %4)"_s.arg(label->text().left(20))
                               .arg(label->width())
                               .arg(QString::fromLatin1(label->parentWidget()->metaObject()->className()))
                               .arg(m_window->width())));
        }
        // A grid of cards learns its height from its width, so the page settles in a second step.
        QStringList faults;
        QTRY_VERIFY2_WITH_TIMEOUT(
            (faults = (tk::ui::testing::allFaults(m_window.get()) + ui::outOfReach(m_window.get())))
                .isEmpty(),
            qPrintable(faults.join(u'\n')), 500);
    }

    StrayWindows m_stray;
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<core::Settings> m_settings;
    std::unique_ptr<ui::Look> m_look;
    std::unique_ptr<FakeCatalogue> m_catalogue;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<services::Covers> m_covers;
    std::unique_ptr<Player> m_player;
    std::unique_ptr<services::Playback> m_playback;
    std::unique_ptr<services::Library> m_library;
    std::unique_ptr<services::OwnFiles> m_files;
    services::Connection m_connection;
    std::unique_ptr<services::OfflineSongs> m_offline;
    QNetworkAccessManager m_network;
    std::unique_ptr<services::LyricsService> m_lyricsService;
    std::unique_ptr<services::SongLyrics> m_lyrics;
    ui::Places m_places;
    OtherParts m_others;
    QUrl m_address;
    std::unique_ptr<ui::MainWindow> m_window;
};

QTEST_MAIN(ListeningTest)
#include "tst_listening.moc"
