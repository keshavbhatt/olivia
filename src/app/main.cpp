#include "app/commands.h"
#include "app/debug_hooks.h"
#include "app/desktop.h"
#include "app/parts.h"
#include "app/version.h"
#include "core/app_paths.h"
#include "core/profile.h"
#include "core/settings/settings.h"
#include "core/single_instance.h"
#include "services/engine/engine.h"
#include "services/playback/playback.h"
#include "services/player/mpv_library.h"
#include "ui/look.h"
#include "ui/music.h"
#include "ui/parts/app_mark.h"
#include "ui/shell/main_window.h"
#include "ui/support/support_sheets.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDate>
#include <QJsonObject>

#include <cstdio>

using namespace Qt::StringLiterals;
using namespace olivia;

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("main", text);
}

void printLine(std::FILE* stream, const QString& text)
{
    std::fputs((text + u'\n').toLocal8Bit().constData(), stream);
}

/// For the packages: that the player library they carry loads and can draw the visualizer.
int checkPlayer()
{
    const services::MpvLibrary* player = services::MpvLibrary::instance();
    if (player == nullptr) {
        printLine(stderr, u"no player library: "_s + services::MpvLibrary::lastError());
        return 1;
    }
    const bool draws = player->api().hasRender();
    printLine(stdout,
              u"player library "_s + player->fileName() + (draws ? u", draws"_s : u", cannot draw"_s));
    return draws ? 0 : 1;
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
    QCommandLineOption checkPlayerOption(u"check-player"_s);
    checkPlayerOption.setFlags(QCommandLineOption::HiddenFromHelp);
    parser.addOption(checkPlayerOption);
    app::addCommandOptions(parser);
    parser.process(app);

    if (parser.isSet(versionOption)) {
        printLine(stdout, QGuiApplication::applicationDisplayName() + u' ' +
                              QCoreApplication::applicationVersion() + u" ("_s +
                              QString::fromLatin1(app::version::kGitRevision) + u')');
        return 0;
    }
    if (parser.isSet(checkPlayerOption)) {
        return checkPlayer();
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
    QGuiApplication::setWindowIcon(ui::windowPicture());

    app::Parts parts(settings);
    const ui::Music& all = parts.music();
    ui::MainWindow window(all, look);
    services::Engine& engine = all.engine;
    const auto tellReady = [&window, &engine] { window.setEngine(engine.status()); };
    QObject::connect(&engine, &services::Engine::changed, &window, tellReady);
    QObject::connect(&window, &ui::MainWindow::engineWanted, &engine, &services::Engine::look);
    parts.start();
    tellReady();
    window.restoreGeometry(settings.windowGeometry());
    app::Desktop desktop(all, window, core::paths::cacheDir() + u"/desktop"_s);
    QObject::connect(&desktop, &app::Desktop::openAsked, &window, [&all, &window](const QString& address) {
        const QUrl url(address);
        app::run({.open = {url.isLocalFile() ? url.toLocalFile() : address}}, all, window);
    });
    QObject::connect(
        &instance, &core::SingleInstance::commandReceived, &window,
        [&all, &window](const QJsonObject& json) { app::run(app::Command::from(json), all, window); });
    app::installDebugHooks(window, look, all);
    settings.noteStart(QDate::currentDate());
    const bool shown = !command.hidden || desktop.tray() == nullptr;
    if (shown) {
        window.show();
    }
    if (command.smallPlayer || command.action != app::Command::Action::None || !command.open.isEmpty()) {
        app::run(command, all, window);
    }
    if (settings.startsPlaying() && command.open.isEmpty() && command.action == app::Command::Action::None) {
        all.playback.player().resume();
    }
    const bool plain = command.open.isEmpty() && command.action == app::Command::Action::None &&
                       !command.smallPlayer && !settings.startsPlaying();
    if (shown && plain) {
        ui::remindOfSupport(all, &window);
    }
    const int code = QApplication::exec();
    parts.keepSession();
    settings.setWindowGeometry(window.saveGeometry());
    return code;
}
