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
#include "tk/ui/style.h"
#include "tk/ui/testing.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/parts/cover.h"
#include "ui/parts/lyrics_line.h"
#include "ui/parts/places.h"
#include "ui/parts/reach.h"
#include "ui/parts/seek_line.h"
#include "ui/parts/song_row.h"
#include "ui/parts/visualizer_view.h"
#include "ui/shell/main_window.h"
#include "ui/shell/player_bar.h"
#include "ui/small/small_player.h"

#include <QApplication>
#include <QBuffer>
#include <QEnterEvent>
#include <QGraphicsOpacityEffect>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QScrollArea>
#include <QScrollBar>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia;
using core::Settings;
using core::Song;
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

/// The small player: its states, its controls, and the ways in and out of it.
class SmallPlayerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QGuiApplication::setApplicationDisplayName(u"Olivia"_s);
    }

    void init()
    {
        cleanup(); // Qt leaves it out after a test that was skipped before it began
        m_dir = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<FakeServer>(FakeAnswer{.body = tone(30)});
        m_server->answer(u"/green"_s, {.body = picture(QColor(20, 160, 90))});
        sing({version(
            238, u"[00:00.00] First of all\n[00:10.00] Then the second line\n[00:20.00] And a third"_s)});
        m_settings = std::make_unique<Settings>(m_dir->filePath(u"olivia.conf"_s));
        m_look = std::make_unique<ui::Look>(*qApp, *m_settings);
        tk::ui::setAnimationsOff(true);
        m_catalogue = std::make_unique<FakeCatalogue>();
        m_sounds = std::make_unique<FakeSounds>();
        for (const QString& id : {u"a"_s, u"b"_s}) {
            services::Sound sound;
            sound.songId = id;
            sound.url = m_server->address(u'/' + id);
            m_sounds->sounds.insert(id, sound);
        }
        m_covers = std::make_unique<services::Covers>(m_dir->filePath(u"covers"_s));
        m_player = std::make_unique<Player>(*m_sounds, "null");
        m_playback = std::make_unique<services::Playback>(*m_player, *m_catalogue, [](const QStringList&) {});
        m_library = std::make_unique<services::Library>(u":memory:"_s);
        m_files = std::make_unique<services::OwnFiles>(m_library->store(), QString());
        m_offline = std::make_unique<services::OfflineSongs>(
            m_library->store(), *m_sounds, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        m_service = std::make_unique<services::LyricsService>(m_network, m_server->address(u"/api/"_s));
        m_lyrics = std::make_unique<services::SongLyrics>(m_library->store(), *m_service);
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
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
    }

    void cleanup()
    {
        m_window.reset();
        m_playback.reset();
        m_player.reset();
        m_covers.reset();
        m_look.reset();
    }

    void bothWindowsAreNamedAfterTheSong()
    {
        QCOMPARE(m_window->windowTitle(), u"Olivia"_s);
        play();
        QCOMPARE(m_window->windowTitle(), u"Lantern Season - Mira Vale - Olivia"_s);
        open();
        QCOMPARE(small()->windowTitle(), m_window->windowTitle());

        Song file;
        file.id = u"b"_s;
        file.title = u"Field\nrecording"_s;
        m_playback->play(file);
        QTRY_COMPARE(m_window->windowTitle(), u"Field recording - Olivia"_s);
        QCOMPARE(small()->windowTitle(), m_window->windowTitle());
    }

    void takesThePlaceOfTheWindow()
    {
        play();
        press(Qt::Key_M, Qt::ControlModifier);
        QTRY_VERIFY(small() != nullptr && small()->isVisible());
        QVERIFY(!m_window->isVisible());
        QTest::keyClick(small(), Qt::Key_M, Qt::ControlModifier);
        QTRY_VERIFY(m_window->isVisible());
        QVERIFY(!small()->isVisible());

        open();
        part<QToolButton>(u"closeSmall"_s)->click();
        QTRY_VERIFY(!small()->isVisible());
        // Its window is still there to go back to, and the music goes on.
        QVERIFY(m_window->isMinimized());
        QCOMPARE(m_player->state(), Player::State::Playing);
    }

    void itsControlsLeaveWithThePointer()
    {
        play();
        open();
        point(true);
        auto* view = small()->findChild<ui::VisualizerView*>();
        const auto* cover = small()->findChild<ui::Cover*>();
        const QSize size = small()->size();
        const int height = view->height();
        const QPoint at = cover->mapTo(small(), QPoint());
        QVERIFY(part<QToolButton>(u"smallMore"_s) != nullptr);
        point(false);
        QTRY_VERIFY(small()->isResting());
        QVERIFY(part<QToolButton>(u"smallMore"_s) == nullptr);
        QVERIFY(part<ui::SeekLine>(u"seekLine"_s) == nullptr);
        QCOMPARE(small()->size(), size);
        QCOMPARE(cover->mapTo(small(), QPoint()), at);
        QVERIFY(view->height() > height);
        QTest::keyClick(small(), Qt::Key_Tab);
        QVERIFY(!small()->isResting());
        point(true);

        Settings::SmallPlayer always = m_settings->smallPlayer();
        always.rests = false;
        m_settings->setSmallPlayer(always);
        point(false);
        QTest::qWait(1100);
        QVERIFY(!small()->isResting());
    }

    void itsControlsStayWhileTheMusicIsPaused()
    {
        play();
        open();
        point(false);
        QTRY_VERIFY(small()->isResting());
        QTest::keyClick(small(), Qt::Key_Space);
        QTRY_VERIFY(!small()->isResting());
        QTest::qWait(1100);
        QVERIFY(!small()->isResting());
        QTest::keyClick(small(), Qt::Key_Space);
        QTRY_VERIFY(small()->isResting());
    }

    void withoutTheVisualizerItsControlsStay()
    {
        play();
        open();
        point(true);
        const int height = small()->height();
        QCOMPARE(small()->windowTitle(), m_window->windowTitle());
        Settings::SmallPlayer off = m_settings->smallPlayer();
        off.look = Settings::Visualizer::Off;
        m_settings->setSmallPlayer(off);
        QTRY_VERIFY(small()->height() < height);
        point(false);
        QTest::qWait(1100);
        QVERIFY(!small()->isResting());
        noFaults();
    }

    void theBarOfWhatFollowsShowsWhileItIsUsed()
    {
        play();
        open();
        point(true);
        part<QToolButton>(u"smallUpNext"_s)->click();
        QTRY_VERIFY(part<QWidget>(u"smallQueue"_s) != nullptr);
        const auto areas = part<QWidget>(u"smallQueue"_s)->findChildren<QScrollArea*>();
        QScrollBar* bar = areas.last()->verticalScrollBar();
        const auto* shown = qobject_cast<QGraphicsOpacityEffect*>(bar->graphicsEffect());
        QVERIFY(shown != nullptr);
        QCOMPARE(shown->opacity(), 0.0);
        bar->triggerAction(QAbstractSlider::SliderSingleStepAdd);
        QTRY_COMPARE(shown->opacity(), 1.0);
        QTRY_COMPARE(shown->opacity(), 0.0);
        part<QToolButton>(u"smallUpNext"_s)->click();
    }

    void showsWhatFollowsAndWhatIsSung()
    {
        play();
        open();
        point(true);
        const int height = small()->height();
        part<QToolButton>(u"smallLyrics"_s)->click();
        QTRY_VERIFY(small()->height() > height);
        const auto* line = part<ui::LyricsLine>(u"lyricsLine"_s);
        QVERIFY(line != nullptr);
        QTRY_COMPARE(line->words(), u"First of all"_s);
        m_player->seek(12s);
        QTRY_COMPARE(line->words(), u"Then the second line"_s);
        noFaults();
        const int withWords = small()->height();
        part<QToolButton>(u"smallUpNext"_s)->click();
        QTRY_VERIFY(small()->height() > withWords);
        QVERIFY(part<QWidget>(u"smallQueue"_s) != nullptr);
        const QList<ui::SongRow*> rows = small()->findChildren<ui::SongRow*>();
        QVERIFY(std::ranges::any_of(rows, [](const ui::SongRow* row) { return row->song().id == u"b"_s; }));
        noFaults();
        m_settings->setTextSize(1.5);
        noFaults();
        m_settings->setTextSize(1);
        point(true);
        part<QToolButton>(u"smallUpNext"_s)->click();
        part<QToolButton>(u"smallLyrics"_s)->click();
        QTRY_COMPARE(small()->height(), height);
    }

    void getsSlimAndLargeAgain()
    {
        play();
        open();
        const int height = small()->height();
        Settings::SmallPlayer slim = m_settings->smallPlayer();
        slim.slim = true;
        m_settings->setSmallPlayer(slim);
        QTRY_VERIFY(part<QToolButton>(u"largerPlayer"_s) != nullptr);
        QVERIFY(small()->height() < height);
        QVERIFY(part<QToolButton>(u"shuffleButton"_s) == nullptr);
        noFaults();
        part<QToolButton>(u"largerPlayer"_s)->click();
        QTRY_COMPARE(small()->height(), height);
        QVERIFY(!Settings(m_settings->fileName()).smallPlayer().slim);
    }

    void theDesktopShowsThroughUntilThePointerIsThere()
    {
        play();
        open();
        Settings::SmallPlayer clear = m_settings->smallPlayer();
        clear.clear = 40;
        m_settings->setSmallPlayer(clear);
        point(false);
        QCOMPARE(small()->clear(), 40);
        const QImage through = small()->grab().toImage();
        QCOMPARE(through.pixelColor(0, 0).alpha(), 0);
        QVERIFY(std::abs(through.pixelColor(through.rect().center()).alpha() - 153) < 5);
        point(true);
        QCOMPARE(small()->clear(), 0);
        QCOMPARE(small()->grab().toImage().pixelColor(small()->rect().center()).alpha(), 255);
    }

    void saysSoWhenNothingPlaysOrASongFails()
    {
        open();
        point(false);
        QTest::qWait(1100);
        QVERIFY(!small()->isResting());
        QVERIFY(part<ui::SeekLine>(u"seekLine"_s) == nullptr);
        noFaults();
        const int height = small()->height();
        Song lost;
        lost.id = u"lost"_s;
        lost.title = u"Half Past Violet"_s;
        m_sounds->failing.append(lost.id);
        m_playback->play(lost);
        QTRY_COMPARE(m_player->state(), Player::State::Failed);
        QTest::qWait(1100);
        QVERIFY(!small()->isResting());
        QVERIFY(!part<tk::ui::ElidedLabel>(u"smallLine"_s)->text().isEmpty());
        QCOMPARE(small()->height(), height);
        noFaults();
    }

    void itsKeysDriveTheMusic()
    {
        play();
        open();
        QTest::keyClick(small(), Qt::Key_Space);
        QTRY_COMPARE(m_player->state(), Player::State::Paused);
        QTest::keyClick(small(), Qt::Key_R);
        QVERIFY(m_playback->isRepeating());
        QTest::keyClick(small(), Qt::Key_L);
        QVERIFY(m_library->isLiked(u"a"_s));
    }

    void whatNeedsRoomOpensInTheFullWindow()
    {
        play();
        open();
        QCOMPARE(m_places.windowFor(small()), m_window.get());
        QTRY_VERIFY(m_window->isVisible());
        QVERIFY(!small()->isVisible());
        QCOMPARE(m_places.windowFor(m_window->findChild<ui::PlayerBar*>()), m_window.get());
        open();
        m_places.open({.kind = core::Kind::Artist, .id = u"UC1"_s, .title = u"Mira Vale"_s});
        QTRY_VERIFY(m_window->isVisible());
        QVERIFY(!small()->isVisible());
    }

private:
    static QJsonObject version(int seconds, const QString& timed, const QString& plain = {})
    {
        return {{u"trackName"_s, u"Lantern Season"_s},
                {u"artistName"_s, u"Mira Vale"_s},
                {u"albumName"_s, QString()},
                {u"duration"_s, seconds},
                {u"syncedLyrics"_s, timed},
                {u"plainLyrics"_s, plain}};
    }
    void sing(const QJsonArray& versions)
    {
        m_server->answer(u"/api/search"_s, {.body = QJsonDocument(versions).toJson()});
    }
    void play()
    {
        Song song;
        song.id = u"a"_s;
        song.title = u"Lantern Season"_s;
        song.artists = {{u"Mira Vale"_s, {}}};
        song.album.name = u"Low Tide Letters"_s;
        song.length = 238s;
        song.cover = m_server->address(u"/green"_s);
        Song next = song;
        next.id = u"b"_s;
        m_playback->play({song, next}, 0);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
    }
    void press(Qt::Key key, Qt::KeyboardModifiers with = {}) { QTest::keyClick(m_window.get(), key, with); }
    [[nodiscard]] ui::SmallPlayer* small() const { return m_window->smallPlayer(); }
    void open()
    {
        m_window->openSmallPlayer();
        QVERIFY(QTest::qWaitForWindowActive(small()));
    }
    /// The pointer comes to the small player, or leaves it.
    void point(bool there)
    {
        const QPointF at(20, 20);
        QEnterEvent enter(at, at, small()->mapToGlobal(at));
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(small(), there ? static_cast<QEvent*>(&enter) : &leave);
    }
    /// The one in sight of this name.
    template <class Part>
    [[nodiscard]] Part* part(const QString& name) const
    {
        for (Part* one : small()->findChildren<Part*>(name)) {
            if (one->isVisible()) {
                return one;
            }
        }
        return nullptr;
    }
    void noFaults() const
    {
        QCoreApplication::processEvents();
        QStringList faults;
        QTRY_VERIFY2_WITH_TIMEOUT(
            (faults = (tk::ui::testing::allFaults(small()) + ui::outOfReach(small()))).isEmpty(),
            qPrintable(faults.join(u'\n')), 500);
    }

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
    std::unique_ptr<services::LyricsService> m_service;
    std::unique_ptr<services::SongLyrics> m_lyrics;
    ui::Places m_places;
    OtherParts m_others;
    std::unique_ptr<ui::MainWindow> m_window;
};

QTEST_MAIN(SmallPlayerTest)
#include "tst_small_player.moc"
