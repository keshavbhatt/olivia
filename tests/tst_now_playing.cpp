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
#include "services/playback/sleep_timer.h"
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
#include "ui/parts/band_slider.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/cover.h"
#include "ui/parts/lyrics_sheet.h"
#include "ui/parts/lyrics_view.h"
#include "ui/parts/mood_grid.h"
#include "ui/parts/places.h"
#include "ui/parts/play_button.h"
#include "ui/parts/reach.h"
#include "ui/parts/seek_line.h"
#include "ui/parts/song_row.h"
#include "ui/shell/backdrop.h"
#include "ui/shell/full_visualizer.h"
#include "ui/shell/main_window.h"
#include "ui/shell/now_playing.h"
#include "ui/shell/picks_menu.h"
#include "ui/shell/player_bar.h"
#include "ui/shell/queue_column.h"
#include "ui/shell/suggestion_list.h"

#include <QApplication>
#include <QBuffer>
#include <QComboBox>
#include <QEnterEvent>
#include <QGraphicsOpacityEffect>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QPaintEvent>
#include <QPainter>
#include <QPushButton>
#include <QSignalSpy>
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
using Side = ui::NowPlaying::Side;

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

/// Where the cover was when all of the page under it was last drawn.
class PaintWatch : public QObject
{
public:
    explicit PaintWatch(const QWidget* cover)
        : m_cover(cover)
    {
    }
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        const auto* page = static_cast<QWidget*>(watched);
        if (event->type() == QEvent::Paint &&
            static_cast<QPaintEvent*>(event)->rect().contains(page->rect())) {
            last = QRect(m_cover->mapTo(page, QPoint()), m_cover->size());
        }
        return false;
    }
    QRect last;

private:
    const QWidget* m_cover;
};

} // namespace

/// The song that plays, large: its words, the queue, the visualizer and the whole screen.
class NowPlayingTest : public QObject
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

    void opensAndClosesByEveryDoor()
    {
        QVERIFY(!part<QToolButton>(u"nowPlayingButton"_s)->isVisible());
        press(Qt::Key_L, Qt::ControlModifier);
        QVERIFY(!m_window->isNowPlayingOpen());
        play();
        press(Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(now()->isVisible());
        QTRY_VERIFY(m_server->asked().contains(u"/api/search"_s));
        press(Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(!now()->isVisible());
        m_window->findChild<ui::PlayerBar*>()->cover().clicked();
        QTRY_VERIFY(now()->isVisible());
        press(Qt::Key_Escape);
        QTRY_VERIFY(!now()->isVisible());
        part<QToolButton>(u"nowPlayingButton"_s)->click();
        QTRY_VERIFY(now()->isVisible());
        part<QPushButton>(u"closeNowPlaying"_s)->click();
        QTRY_VERIFY(!now()->isVisible());
        // Another page takes its place.
        press(Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(now()->isVisible());
        m_window->search(u"tide"_s);
        QTRY_VERIFY(!now()->isVisible());
    }

    void theWordsFollowTheSong()
    {
        play();
        m_window->setNowPlayingOpen(true);
        QTRY_VERIFY(lines() != nullptr);
        QTRY_COMPARE(lines()->current(), 0);
        noFaults();
        QTest::mouseClick(lines(), Qt::LeftButton, {}, lines()->boxOf(2).center());
        QCOMPARE(lines()->current(), 2);
        QCOMPARE(m_player->position(), 20s);
        const QRect box = lines()->boxOf(2);
        QVERIFY(std::abs(box.center().y() - (lines()->height() / 2)) <= 1);
        m_player->seek(12s);
        QTRY_COMPARE(lines()->current(), 1);
    }

    void otherLyricsAreOfferedToThePointerAndTheKeyboard()
    {
        play();
        m_window->setNowPlayingOpen(true);
        QTRY_VERIFY(part<QPushButton>(u"otherLyrics"_s) != nullptr);
        auto* other = part<QPushButton>(u"otherLyrics"_s);
        const auto* seen = qobject_cast<QGraphicsOpacityEffect*>(other->graphicsEffect());
        QVERIFY(seen != nullptr);
        QCOMPARE(seen->opacity(), 0.0);
        QWidget* side = other->parentWidget();
        QEnterEvent enter({5, 5}, {5, 5}, {5, 5});
        QCoreApplication::sendEvent(side, &enter);
        QCOMPARE(seen->opacity(), 1.0);
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(side, &leave);
        QCOMPARE(seen->opacity(), 0.0);
        for (int i = 0; i < 60 && !other->hasFocus(); ++i) {
            press(Qt::Key_Tab);
        }
        QVERIFY(other->hasFocus());
        QCOMPARE(seen->opacity(), 1.0);
        noFaults();
    }

    void theShadowGoesWithTheCover()
    {
        play();
        m_window->setNowPlayingOpen(true);
        auto* cover = now()->findChild<ui::Cover*>();
        QTRY_VERIFY(!cover->image().isNull());
        QTest::qWait(300);
        PaintWatch watch(cover);
        now()->installEventFilter(&watch);
        for (const QSize& size : {QSize(1500, 900), QSize(1000, 640), QSize(1280, 800)}) {
            m_window->resize(size);
            // As on Wayland, the window is drawn before the parts in it have their new places.
            m_window->repaint();
            QTest::qWait(60);
            // The last time the whole ground was drawn, the cover was where it is now.
            QCOMPARE(watch.last, QRect(cover->mapTo(now(), QPoint()), cover->size()));
        }
    }

    void theSkipButtonsNameTheirSongs()
    {
        play();
        const auto tip = [this](const QString& start) {
            const QList<QToolButton*> all = m_window->findChildren<QToolButton*>();
            return std::ranges::any_of(all, [&start](const QToolButton* one) {
                return one->isVisible() && one->toolTip().contains(start);
            });
        };
        QTRY_VERIFY(tip(u"Next: Lantern Season - Mira Vale"_s));
        QVERIFY(tip(u"Back to the start of this song"_s));
        m_playback->next();
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        QTRY_VERIFY(tip(u"Previous: Lantern Season - Mira Vale"_s));
        QCOMPARE(m_playback->before()->id, u"a"_s);
        m_player->seek(20s);
        QTRY_VERIFY(tip(u"Back to the start of this song"_s));
        QVERIFY(!m_playback->before());
        m_playback->previous();
        QCOMPARE(m_player->song().id, u"b"_s);
    }

    void aSongWithoutWordsLeadsToTheSearchAndOthersCanBeChosen()
    {
        sing({});
        play();
        m_window->setNowPlayingOpen(true);
        QTRY_VERIFY(part<QPushButton>(u"lyricsWay"_s) != nullptr);
        QVERIFY(part<QWidget>(u"noLyrics"_s) == nullptr);
        noFaults();
        sing({version(100, {}, u"Only the words\nof it"_s), version(238, u"[00:01.00] With times"_s)});
        part<QPushButton>(u"lyricsWay"_s)->click();
        auto* sheet = m_window->findChild<ui::LyricsSheet*>();
        QVERIFY(sheet != nullptr);
        QTRY_COMPARE(sheet->findChildren<tk::ui::ListRow*>().size(), 2);
        noFaults();
        QCOMPARE(sheet->findChildren<tk::ui::ListRow*>().first()->isSelected(), true);
        sheet->findChildren<tk::ui::ListRow*>().last()->clicked();
        part<QPushButton>(u"useLyrics"_s)->click();
        QTRY_VERIFY(part<QLabel>(u"plainLyrics"_s) != nullptr);
        QVERIFY(m_lyrics->lyrics(u"a"_s).plain().startsWith(u"Only the words"_s));
        noFaults();
        QTRY_VERIFY(m_window->findChild<ui::LyricsSheet*>() == nullptr);
        QVERIFY(now()->isVisible());
    }

    void lyricsAndQueueShareTheSide()
    {
        play();
        part<QToolButton>(u"lyricsButton"_s)->click();
        QVERIFY(now()->isVisible());
        QCOMPARE(now()->side(), Side::Lyrics);
        press(Qt::Key_U, Qt::ControlModifier);
        QTRY_COMPARE(now()->side(), Side::Queue);
        QTRY_VERIFY(now()->findChild<ui::QueueColumn*>() != nullptr);
        noFaults();
        press(Qt::Key_U, Qt::ControlModifier);
        QTRY_COMPARE(now()->side(), Side::Lyrics);
        part<QToolButton>(u"lyricsButton"_s)->click();
        QCOMPARE(now()->side(), Side::Song);
        QVERIFY(!m_settings->showsLyrics());
        QTRY_VERIFY(part<QLabel>(u"nowTitle"_s) != nullptr);
    }

    void theSoundIsMeasuredOnlyInSight()
    {
        using Mode = services::Visualizer::Mode;
        const services::VisualizerFeed& levels = m_player->visualizer();
        play();
        QCOMPARE(levels.mode(), Mode::Off);
        m_window->setNowPlayingOpen(true);
        QCOMPARE(levels.mode(), Mode::Spectrum);
        auto* choice = part<tk::ui::SegmentBox>(u"visualizerChoice"_s);
        choice->segment(2)->click();
        QCOMPARE(m_settings->visualizer(), Settings::Visualizer::Wave);
        QCOMPARE(levels.mode(), Mode::Wave);
        choice->segment(3)->click();
        QCOMPARE(levels.mode(), Mode::Off);
        QVERIFY(part<QWidget>(u"visualizer"_s) == nullptr);
        m_settings->setVisualizer(Settings::Visualizer::Bars);
        QCOMPARE(levels.mode(), Mode::Spectrum);
        m_window->setNowPlayingOpen(false);
        QCOMPARE(levels.mode(), Mode::Off);
    }

    void theEqualizerIsHeardAndKept()
    {
        play();
        press(Qt::Key_E, Qt::ControlModifier);
        auto* menu = m_window->findChild<QMenu*>(u"equalizerMenu"_s);
        QTRY_VERIFY(menu->isVisible());
        const services::Equalizer& equalizer = m_player->equalizer();
        auto* presets = menu->findChild<QComboBox*>(u"equalizerPresets"_s);
        QCOMPARE(presets->currentIndex(), 0);
        // Moving a band turns it on, and it is no preset any more.
        const QList<ui::BandSlider*> bands = menu->findChildren<ui::BandSlider*>();
        QCOMPARE(bands.size(), services::Equalizer::kBandCount);
        QTest::keyClick(bands.first(), Qt::Key_Up);
        QCOMPARE(equalizer.gain(0), 0.5);
        QVERIFY(equalizer.isEnabled());
        QCOMPARE(presets->currentIndex(), -1);
        QCOMPARE(m_settings->equalizer(), equalizer.toText());
        menu->findChild<QPushButton*>(u"bandsToMiddle"_s)->click();
        QCOMPARE(equalizer.gain(0), 0.0);
        QVERIFY(m_settings->sameLoudness());
        QVERIFY(m_settings->fades());
        menu->findChild<tk::ui::Switch*>(u"fadeSongs"_s)->click();
        QVERIFY(!m_settings->fades());
        QTest::keyClick(menu, Qt::Key_Escape);
        QTRY_VERIFY(!menu->isVisible());
        noFaults();
    }

    void theMusicStopsForTheNight()
    {
        play();
        services::SleepTimer& timer = m_playback->sleepTimer();
        const auto choose = [this](const QString& item) {
            QTRY_VERIFY(m_window->findChild<QMenu*>(u"sleepMenu"_s) != nullptr);
            auto* menu = m_window->findChild<QMenu*>(u"sleepMenu"_s);
            menu->findChild<QAction*>(item)->trigger();
            menu->close();
            QTRY_VERIFY(m_window->findChild<QMenu*>(u"sleepMenu"_s) == nullptr);
        };
        part<QToolButton>(u"sleepButton"_s)->click();
        choose(u"sleep30"_s);
        QCOMPARE(timer.mode(), services::SleepTimer::Mode::Time);
        QVERIFY(part<QToolButton>(u"sleepButton"_s) == nullptr);
        QVERIFY(part<QPushButton>(u"sleepRunning"_s)->text().startsWith(u"30:00"_s) ||
                part<QPushButton>(u"sleepRunning"_s)->text().startsWith(u"29:5"_s));
        part<QPushButton>(u"sleepRunning"_s)->click();
        choose(u"sleepOff"_s);
        QCOMPARE(timer.mode(), services::SleepTimer::Mode::Off);
        part<QToolButton>(u"sleepButton"_s)->click();
        choose(u"sleepOther"_s);
        QTRY_VERIFY(part<QWidget>(u"sleepSheet"_s) != nullptr);
        part<QPushButton>(u"startSleep"_s)->click();
        QCOMPARE(timer.mode(), services::SleepTimer::Mode::Time);
        QVERIFY(timer.left() > 44min);
        noFaults();
    }

    void whatFindsNoRoomInTheBarIsInTheMenuOfTheSong()
    {
        play();
        QVERIFY(part<QToolButton>(u"equalizerButton"_s) != nullptr);
        m_settings->setTextSize(1.5);
        m_window->resize(760, 520);
        QTRY_VERIFY(part<QToolButton>(u"equalizerButton"_s) == nullptr);
        QVERIFY(part<QToolButton>(u"queueButton"_s) != nullptr);
        part<QToolButton>(u"moreForSong"_s)->click();
        QWidget* menu = QApplication::activePopupWidget();
        QVERIFY(menu != nullptr);
        QStringList items;
        for (const QAction* item : menu->actions()) {
            items.append(item->text());
        }
        QVERIFY(items.contains(u"Equalizer"_s) || items.join(u'|').contains(u"Equalizer"_s));
        menu->close();
        m_settings->setTextSize(1);
        noFaults();
    }

    void theWholeScreenAndBack()
    {
        play();
        m_window->setNowPlayingOpen(true);
        press(Qt::Key_F11);
        const auto* full = m_window->findChild<ui::FullVisualizer*>();
        QTRY_VERIFY(full->isVisible());
        QVERIFY(m_window->isFullScreen());
        noFaults();
        QTRY_VERIFY(full->isResting());
        QVERIFY(part<QPushButton>(u"leaveFullScreen"_s) == nullptr);
        press(Qt::Key_Escape);
        QVERIFY(!full->isVisible());
        QVERIFY(!m_window->isFullScreen());
        QVERIFY(now()->isVisible());
        press(Qt::Key_F11);
        QTRY_VERIFY(full->isVisible());
        part<QPushButton>(u"leaveFullScreen"_s)->click();
        QVERIFY(now()->isVisible());
    }

    void everySizeHoldsEverything()
    {
        play();
        m_window->setNowPlayingOpen(true);
        for (const double text : {1.0, 1.5}) {
            m_settings->setTextSize(text);
            for (const Side side : {Side::Lyrics, Side::Song, Side::Queue}) {
                now()->setSide(side);
                for (const QSize size :
                     {QSize(1920, 1010), QSize(1280, 800), QSize(1024, 640), QSize(760, 520)}) {
                    m_window->resize(size);
                    QTest::qWait(30);
                    noFaults();
                }
            }
        }
        m_settings->setTextSize(1.0);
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
    [[nodiscard]] ui::NowPlaying* now() const { return m_window->findChild<ui::NowPlaying*>(); }
    [[nodiscard]] ui::LyricsView* lines() const { return part<ui::LyricsView>(u"lyricsView"_s); }
    /// The one in sight of this name.
    template <class Part>
    [[nodiscard]] Part* part(const QString& name) const
    {
        for (Part* one : m_window->findChildren<Part*>(name)) {
            if (one->isVisible() || name == u"nowPlayingButton"_s) {
                return one;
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

QTEST_MAIN(NowPlayingTest)
#include "tst_now_playing.moc"
