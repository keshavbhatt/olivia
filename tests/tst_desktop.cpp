#include "app/commands.h"
#include "app/desktop.h"
#include "core/settings/settings.h"
#include "fake_catalogue.h"
#include "fake_server.h"
#include "fake_sounds.h"
#include "other_parts.h"
#include "platform/autostart.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/library/library.h"
#include "services/lyrics/song_lyrics.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/style.h"
#include "ui/look.h"
#include "ui/parts/places.h"
#include "ui/shell/main_window.h"
#include "ui/shell/tray.h"
#include "ui/small/small_player.h"

#include <QApplication>
#include <QBuffer>
#include <QCommandLineParser>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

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

/// The desktop's own message service, on the test's bus.
class FakeMessages : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")

public Q_SLOTS:
    // NOLINTNEXTLINE(readability-identifier-naming): the name is the protocol's.
    uint Notify(const QString& /*app*/, uint replaces, const QString& /*icon*/, const QString& title,
                const QString& text, const QStringList& actions, const QVariantMap& /*hints*/, int /*ms*/)
    {
        titles.append(title);
        texts.append(text);
        buttons = actions;
        return replaces != 0 ? replaces : 7;
    }
    // NOLINTNEXTLINE(readability-identifier-naming)
    void CloseNotification(uint /*id*/) {}

Q_SIGNALS:
    // NOLINTNEXTLINE(readability-identifier-naming)
    void ActionInvoked(uint id, const QString& action);

public:
    QStringList titles;
    QStringList texts;
    QStringList buttons;
};

/// Olivia among the parts of the desktop, on a session bus of the test's own.
class DesktopTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        // The daemon is the computer's own program and needs its own libraries.
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.remove(u"LD_LIBRARY_PATH"_s);
        m_daemon.setProcessEnvironment(environment);
        m_daemon.start(u"dbus-daemon"_s, {u"--session"_s, u"--nofork"_s, u"--print-address"_s});
        if (!m_daemon.waitForStarted() || !m_daemon.waitForReadyRead()) {
            QSKIP("dbus-daemon is not on this computer");
        }
        qputenv("DBUS_SESSION_BUS_ADDRESS", m_daemon.readLine().trimmed());
        QDBusConnection bus = QDBusConnection::connectToBus(
            QString::fromLocal8Bit(qgetenv("DBUS_SESSION_BUS_ADDRESS")), u"messages"_s);
        QVERIFY(bus.registerObject(u"/org/freedesktop/Notifications"_s, &m_messages,
                                   QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals));
        QVERIFY(bus.registerService(u"org.freedesktop.Notifications"_s));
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
        m_music = std::make_unique<ui::Music>(ui::Music{.settings = *m_settings,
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
                                                        .places = m_places});
        m_window = std::make_unique<ui::MainWindow>(*m_music, *m_look);
        m_desktop = std::make_unique<app::Desktop>(*m_music, *m_window, m_dir->filePath(u"desktop"_s));
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
        m_messages.titles.clear();
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
    }

    void cleanup()
    {
        m_desktop.reset();
        m_window.reset();
        m_music.reset();
        m_playback.reset();
        m_player.reset();
        m_covers.reset();
        m_look.reset();
    }

    void cleanupTestCase()
    {
        m_daemon.kill();
        m_daemon.waitForFinished();
    }

    void theSoundMenuShowsWhatPlays()
    {
        QCOMPARE(property(u"PlaybackStatus"_s).toString(), u"Stopped"_s);
        play();
        QTRY_COMPARE(property(u"PlaybackStatus"_s).toString(), u"Playing"_s);
        const auto metadata = [this] {
            return qdbus_cast<QVariantMap>(property(u"Metadata"_s).value<QDBusArgument>());
        };
        QCOMPARE(metadata().value(u"xesam:title"_s).toString(), u"Lantern Season"_s);
        QCOMPARE(metadata().value(u"xesam:artist"_s).toStringList(), QStringList{u"Mira Vale"_s});
        QTRY_VERIFY(metadata().contains(u"mpris:artUrl"_s));
        QVERIFY(QFile::exists(QUrl(metadata().value(u"mpris:artUrl"_s).toString()).toLocalFile()));
        QVERIFY(metadata().value(u"mpris:length"_s).toLongLong() > 0);
        QVERIFY(property(u"CanGoNext"_s).toBool());
        call(u"Pause"_s);
        QTRY_COMPARE(property(u"PlaybackStatus"_s).toString(), u"Paused"_s);
        call(u"PlayPause"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        call(u"Seek"_s, {qlonglong{12'000'000}});
        QTRY_VERIFY(property(u"Position"_s).toLongLong() >= 11'500'000);
        call(u"Next"_s);
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        call(u"SetPosition"_s, {QVariant::fromValue(QDBusObjectPath(u"/com/ktechpit/olivia/track/1"_s)),
                                qlonglong{20'000'000}});
        QTest::qWait(200);
        QVERIFY(m_player->position() < 10s);
    }

    void aSongIsToldWhileTheWindowIsAway()
    {
        m_window->hide();
        play();
        QTRY_COMPARE(m_messages.titles, QStringList{u"Lantern Season"_s});
        QCOMPARE(m_messages.texts.last(), u"Mira Vale"_s);
        QVERIFY(m_messages.buttons.contains(u"like"_s));
        Q_EMIT m_messages.ActionInvoked(7, u"like"_s);
        QTRY_VERIFY(m_library->isLiked(u"a"_s));
        Q_EMIT m_messages.ActionInvoked(7, u"skip"_s);
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        QTRY_COMPARE(m_messages.titles.size(), 2);
        Q_EMIT m_messages.ActionInvoked(7, u"default"_s);
        QTRY_VERIFY(m_window->isVisible());

        m_settings->setTellsSongs(false);
        m_window->hide();
        m_playback->previous();
        QTest::qWait(1500);
        QCOMPARE(m_messages.titles.size(), 2);
    }

    void theMusicGoesOnWithoutTheWindow()
    {
        play();
        m_window->close();
        QVERIFY(!m_window->isVisible());
        QCOMPARE(m_player->state(), Player::State::Playing);
        // Where it went is told once.
        QTRY_COMPARE(m_messages.titles.size(), 1);
        m_window->bringForward();
        m_window->close();
        QTest::qWait(300);
        QCOMPARE(m_messages.titles.size(), 1);
    }

    void aClickByTheClockHidesTheWindowAndBringsItBack()
    {
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
        m_desktop->toggleWindow();
        QVERIFY(!m_window->isVisible());
        m_desktop->toggleWindow();
        QVERIFY(m_window->isVisible());
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));

        // The panel takes the keyboard as it is clicked.
        QWidget panel;
        panel.show();
        panel.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&panel));
        m_desktop->toggleWindow();
        QVERIFY(!m_window->isVisible());
        m_desktop->toggleWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));

        // Behind another window for a while, it comes to the front.
        panel.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&panel));
        QTest::qWait(700);
        m_desktop->toggleWindow();
        QVERIFY(m_window->isVisible());
    }

    void aClickByTheClockHidesTheSmallPlayerToo()
    {
        play();
        m_window->openSmallPlayer();
        ui::SmallPlayer* small = m_window->smallPlayer();
        QVERIFY(QTest::qWaitForWindowActive(small));
        m_desktop->toggleWindow();
        QVERIFY(!small->isVisible());
        QVERIFY(!m_window->isVisible());
        QCOMPARE(m_player->state(), Player::State::Playing);
        m_desktop->toggleWindow();
        QVERIFY(small->isVisible());
        QVERIFY(!m_window->isVisible());

        QVERIFY(QTest::qWaitForWindowActive(small));
        m_desktop->toggleWindow();
        m_window->bringForward();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
        m_desktop->toggleWindow();
        m_desktop->toggleWindow();
        QVERIFY(m_window->isVisible());
        QVERIFY(!small->isVisible());
    }

    void theTrayMenuHidesTheWindow()
    {
        ui::Tray tray(*m_music);
        const auto hide = [&tray] {
            const QList<QAction*> all = tray.menu().actions();
            return *std::ranges::find_if(all, [](const QAction* one) { return one->text() == u"Hide the window"_s; });
        };
        QSignalSpy asked(&tray, &ui::Tray::hideAsked);
        hide()->trigger();
        QCOMPARE(asked.size(), 1);
        tray.setWindowShown(false);
        QVERIFY(!hide()->isVisible());
    }

    void aStartHandsItsWishesOver()
    {
        QCommandLineParser parser;
        app::addCommandOptions(parser);
        QVERIFY(parser.parse({u"olivia"_s, u"--next"_s, u"song.mp3"_s, u"https://youtu.be/fJ9rUzIMcZQ"_s}));
        const app::Command command = app::commandIn(parser);
        QCOMPARE(command.action, app::Command::Action::Next);
        QCOMPARE(command.open, QStringList({QDir::current().absoluteFilePath(u"song.mp3"_s),
                                            u"https://youtu.be/fJ9rUzIMcZQ"_s}));
        QCOMPARE(app::Command::from(command.toJson()), command);

        play();
        m_window->hide();
        app::run({.action = app::Command::Action::Next}, *m_music, *m_window);
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        QVERIFY(!m_window->isVisible());
        app::run({}, *m_music, *m_window);
        QVERIFY(m_window->isVisible());
        app::run({.smallPlayer = true}, *m_music, *m_window);
        QVERIFY(m_window->smallPlayer()->isVisible());
    }

    void aLinkPlaysItsSong()
    {
        Song song;
        song.id = u"a"_s;
        song.title = u"Behind the link"_s;
        m_catalogue->found = {.songs = {song}};
        app::run({.open = {u"https://music.youtube.com/watch?v=fJ9rUzIMcZQ&list=RDAMVMfJ9rUzIMcZQ"_s}},
                 *m_music, *m_window);
        QTRY_COMPARE(m_player->song().title, u"Behind the link"_s);
        QCOMPARE(m_catalogue->opened.last(), u"fJ9rUzIMcZQ"_s);
        m_window->search(u"https://music.youtube.com/channel/UCxxxxxxxxxxxxxxxxxxxxxx"_s);
        QTRY_COMPARE(m_catalogue->opened.last(), u"UCxxxxxxxxxxxxxxxxxxxxxx"_s);
    }

    void startsWithTheComputer()
    {
        using namespace platform;
        QVERIFY(!autostart::isOn());
        bool on = false;
        autostart::set(true, this, [&on](bool now) { on = now; });
        QVERIFY(on && autostart::isOn());
        QFile entry(autostart::entryFile());
        QVERIFY(entry.open(QIODevice::ReadOnly));
        QVERIFY(entry.readAll().contains(" --hidden\n"));
        entry.close();

        qputenv("APPIMAGE", "/home/me/Olivia.AppImage");
        qputenv("APPDIR", "/tmp/.mount_other");
        autostart::set(true, this, [](bool) {});
        QVERIFY(entry.open(QIODevice::ReadOnly));
        QVERIFY(!entry.readAll().contains("Olivia.AppImage"));
        entry.close();
        qputenv("APPDIR", QCoreApplication::applicationDirPath().toUtf8());
        autostart::set(true, this, [](bool) {});
        qunsetenv("APPIMAGE");
        qunsetenv("APPDIR");
        QVERIFY(entry.open(QIODevice::ReadOnly));
        QVERIFY(entry.readAll().contains("Exec=\"/home/me/Olivia.AppImage\" --hidden\n"));
        autostart::set(false, this, [&on](bool now) { on = now; });
        QVERIFY(!on && !autostart::isOn());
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
    [[nodiscard]] static QDBusMessage ask(const QString& interface, const QString& method,
                                          const QVariantList& arguments)
    {
        QDBusMessage call = QDBusMessage::createMethodCall(u"org.mpris.MediaPlayer2.olivia"_s,
                                                           u"/org/mpris/MediaPlayer2"_s, interface, method);
        call.setArguments(arguments);
        return QDBusConnection(u"messages"_s).call(call, QDBus::BlockWithGui);
    }
    [[nodiscard]] static QVariant property(const QString& name)
    {
        const QDBusMessage answer =
            ask(u"org.freedesktop.DBus.Properties"_s, u"Get"_s, {u"org.mpris.MediaPlayer2.Player"_s, name});
        return answer.arguments().value(0).value<QDBusVariant>().variant();
    }
    static void call(const QString& method, const QVariantList& arguments = {})
    {
        std::ignore = ask(u"org.mpris.MediaPlayer2.Player"_s, method, arguments);
    }

    QProcess m_daemon;
    FakeMessages m_messages;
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
    std::unique_ptr<ui::Music> m_music;
    OtherParts m_others;
    std::unique_ptr<ui::MainWindow> m_window;
    std::unique_ptr<app::Desktop> m_desktop;
};

QTEST_MAIN(DesktopTest)
#include "tst_desktop.moc"
