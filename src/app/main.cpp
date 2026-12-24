#include "app/commands.h"
#include "app/debug_hooks.h"
#include "app/desktop.h"
#include "app/version.h"
#include "core/app_paths.h"
#include "core/profile.h"
#include "core/settings/settings.h"
#include "core/single_instance.h"
#include "services/catalogue/youtube_music.h"
#include "services/covers/covers.h"
#include "services/engine/engine.h"
#include "services/engine/engine_release.h"
#include "services/engine/sound_finder.h"
#include "services/files/own_files.h"
#include "services/files/own_sounds.h"
#include "services/library/library.h"
#include "services/library/listening_log.h"
#include "services/library/loudness.h"
#include "services/lyrics/song_lyrics.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "ui/look.h"
#include "ui/parts/places.h"
#include "ui/shell/main_window.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QRandomGenerator>
#include <QTimer>

#include <algorithm>
#include <cstdio>

using namespace Qt::StringLiterals;
using namespace olivia;

namespace {

/// The queue is kept this long after it changed, also in case the computer stops.
constexpr std::chrono::seconds kKeepAfter(2);
/// Of the songs the picks may draw on.
constexpr int kMostKnown = 1000;

QString words(const char* text)
{
    return QCoreApplication::translate("main", text);
}

void printLine(std::FILE* stream, const QString& text)
{
    std::fputs((text + u'\n').toLocal8Bit().constData(), stream);
}

services::Playback::Taste tasteOf(services::Library& library, core::Settings& settings,
                                  services::OwnFiles& files, services::OfflineSongs& offline)
{
    return {
        .heardToday =
            [&library, &settings] {
                return settings.leavesOutToday() ? library.playedSince(QDate::currentDate().startOfDay())
                                                 : QList<core::Song>();
            },
        .never = [&library](const core::Song& song) { return library.isNotForMe(song.id); },
        .favoured = [&library](const core::Song& song) { return library.isFavoured(song); },
        .known = [&library] { return library.known(kMostKnown); },
        .liked =
            [&library] {
                QList<core::Song> liked = library.liked();
                std::ranges::shuffle(liked, *QRandomGenerator::global());
                return liked;
            },
        .files =
            [&files] {
                QList<core::Song> songs = files.songs();
                std::ranges::shuffle(songs, *QRandomGenerator::global());
                return songs;
            },
        .here =
            [&files, &offline] {
                QList<core::Song> songs = offline.keptSongs() + files.songs();
                std::ranges::shuffle(songs, *QRandomGenerator::global());
                return songs;
            },
    };
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    const QString name = QString::fromLatin1(app::version::kApplicationName);
    QCoreApplication::setOrganizationName(QString::fromLatin1(app::version::kOrganizationName));
    QCoreApplication::setOrganizationDomain(QString::fromLatin1(app::version::kOrganizationDomain));
    QCoreApplication::setApplicationName(name);
    QCoreApplication::setApplicationVersion(QString::fromLatin1(app::version::kVersion));
    QGuiApplication::setDesktopFileName(QString::fromLatin1(app::version::kDesktopId));
    QGuiApplication::setApplicationDisplayName(QString::fromLatin1(app::version::kDisplayName));

    QCommandLineParser parser;
    parser.setApplicationDescription(words(QT_TRANSLATE_NOOP("main", "Play music.")));
    parser.addHelpOption();
    const QCommandLineOption versionOption({u"v"_s, u"version"_s},
                                           words(QT_TRANSLATE_NOOP("main", "Show the version and exit.")));
    const QCommandLineOption profileOption(
        u"profile"_s,
        words(QT_TRANSLATE_NOOP("main", "Keep settings and data apart from the usual ones, under <name>.")),
        words(QT_TRANSLATE_NOOP("main", "name")));
    parser.addOptions({versionOption, profileOption});
    app::addCommandOptions(parser);
    parser.process(app);

    if (parser.isSet(versionOption)) {
        printLine(stdout, QGuiApplication::applicationDisplayName() + u' ' +
                              QCoreApplication::applicationVersion() + u" ("_s +
                              QString::fromLatin1(app::version::kGitRevision) + u')');
        return 0;
    }
    const QString profile = parser.value(profileOption);
    if (parser.isSet(profileOption) && !core::isValidProfileName(profile)) {
        printLine(stderr,
                  words(QT_TRANSLATE_NOOP("main", "A profile name is 1 to 64 letters, digits, - or _.")));
        return 2;
    }
    QCoreApplication::setApplicationName(core::applicationNameFor(name, profile));

    const app::Command command = app::commandIn(parser);
    const core::SingleInstance instance(core::instanceKeyFor(QCoreApplication::applicationName()));
    if (instance.isSecondary()) {
        return instance.sendToPrimary(command.toJson()) ? 0 : 1;
    }

    if (!core::paths::ensure()) {
        printLine(stderr, words(QT_TRANSLATE_NOOP(
                              "main", "Olivia cannot write to its folders. Nothing will be kept.")));
    }
    core::Settings settings;
    app::applyDebugFont();
    ui::Look look(app, settings);

    QNetworkAccessManager network;
    services::Engine engine(network, core::paths::dataDir() + u"/engine"_s, services::engine_release::home());
    services::SoundFinder sounds(engine, core::paths::cacheDir() + u"/engine"_s);
    services::YouTubeMusic music(network, services::desktopCountry());
    services::Connection connection;
    services::ConnectedCatalogue catalogue(music, connection);
    services::Covers covers(core::paths::cacheDir() + u"/covers"_s,
                            core::paths::dataDir() + u"/offline/covers"_s);
    services::Library library(core::paths::dataDir() + u"/library.db"_s);
    services::OwnFiles files(library.store(), core::paths::dataDir() + u"/covers"_s);
    services::OfflineSongs offline(
        library.store(), sounds, [&sounds](const QString& song) { sounds.prepareLast(song); },
        core::paths::dataDir() + u"/offline"_s);
    services::LyricsService lyricsService(network);
    services::SongLyrics lyrics(library.store(), lyricsService);
    QObject::connect(&offline, &services::OfflineSongs::kept, &covers,
                     [&covers, &lyrics](const core::Song& song) {
                         covers.keep(song.cover);
                         lyrics.look(song);
                     });
    services::OwnSounds allSounds(files, offline, sounds);
    services::Player player(allSounds, qgetenv("OLIVIA_DEBUG_AUDIO"));
    services::SongLoudness loudness(library.store());
    player.setLoudness(
        {.known = [&loudness](const QString& song) { return loudness.of(song); },
         .learned = [&loudness](const QString& song, double lufs) { loudness.keep(song, lufs); }});
    services::Playback playback(player, catalogue, [&sounds, &offline, &connection](QStringList songs) {
        songs.removeIf([&offline](const QString& id) { return core::isFile(id) || offline.isKept(id); });
        if (connection.isTurnedOff()) {
            songs.clear();
        }
        sounds.prepare(songs);
    });
    const services::ListeningLog log(player, library);
    playback.setTaste(tasteOf(library, settings, files, offline));
    const auto keepSession = [&library, &playback, &player] {
        library.keepSession({.songs = playback.queue().songs(), .position = player.position()});
    };
    QTimer keeping;
    keeping.setSingleShot(true);
    keeping.setInterval(kKeepAfter);
    QObject::connect(&keeping, &QTimer::timeout, &library, keepSession);
    QObject::connect(&playback, &services::Playback::queueChanged, &keeping, qOverload<>(&QTimer::start));
    const auto followConnection = [&] {
        const bool off = connection.isTurnedOff();
        allSounds.setOthersOff(off);
        covers.setOffline(off);
        engine.setOffline(off);
        lyrics.setOffline(off);
        offline.setHeld(off);
        if (off || playback.pickError() == services::CatalogueError::Offline) {
            playback.pickAgain();
        }
        if (!connection.isOffline() && offline.problem() == services::OfflineSongs::Problem::Offline) {
            offline.retry();
        }
    };
    connection.setTurnedOff(settings.worksOffline());
    connection.followNetwork();
    QObject::connect(&connection, &services::Connection::changed, &playback, followConnection);
    QObject::connect(&sounds, &services::SoundSource::failed, &connection,
                     [&connection](const QString& /*song*/, services::SoundError error) {
                         if (error == services::SoundError::Offline) {
                             connection.setLost(true);
                         }
                     });
    QObject::connect(&sounds, &services::SoundSource::found, &connection,
                     [&connection] { connection.setLost(false); });
    ui::Places places;
    const ui::Music all{.settings = settings,
                        .catalogue = catalogue,
                        .covers = covers,
                        .library = library,
                        .files = files,
                        .offline = offline,
                        .connection = connection,
                        .lyrics = lyrics,
                        .playback = playback,
                        .places = places};
    ui::MainWindow window(all, look);
    const auto tellReady = [&window, &engine] { window.setEngine(engine.status()); };
    QObject::connect(&engine, &services::Engine::changed, &window, tellReady);
    QObject::connect(&window, &ui::MainWindow::engineWanted, &engine, &services::Engine::look);
    files.setWatching(settings.looksForFiles());
    files.look();
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &files,
                     [&files, &settings](Qt::ApplicationState state) {
                         if (state == Qt::ApplicationActive && settings.looksForFiles()) {
                             files.look();
                         }
                     });
    engine.setOffline(connection.isTurnedOff());
    engine.start();
    tellReady();
    const services::Library::Session last = library.session();
    playback.restore(last.songs, last.position);
    followConnection();
    window.restoreGeometry(settings.windowGeometry());
    app::Desktop desktop(all, window, core::paths::cacheDir() + u"/desktop"_s);
    QObject::connect(&desktop, &app::Desktop::openAsked, &window, [&all, &window](const QString& address) {
        const QUrl url(address);
        app::run({.open = {url.isLocalFile() ? url.toLocalFile() : address}}, all, window);
    });
    QObject::connect(
        &instance, &core::SingleInstance::commandReceived, &window,
        [&all, &window](const QJsonObject& json) { app::run(app::Command::from(json), all, window); });
    app::installDebugHooks(window, look, playback, catalogue, files);
    if (!command.hidden || desktop.tray() == nullptr) {
        window.show();
    }
    if (command.smallPlayer || command.action != app::Command::Action::None || !command.open.isEmpty()) {
        app::run(command, all, window);
    }
    const int code = QApplication::exec();
    keepSession();
    settings.setWindowGeometry(window.saveGeometry());
    return code;
}
