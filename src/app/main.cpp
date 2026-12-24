#include "app/debug_hooks.h"
#include "app/version.h"
#include "core/app_paths.h"
#include "core/profile.h"
#include "core/settings/settings.h"
#include "core/single_instance.h"
#include "ui/look.h"
#include "ui/shell/main_window.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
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

    const core::SingleInstance instance(core::instanceKeyFor(QCoreApplication::applicationName()));
    if (instance.isSecondary()) {
        return instance.sendToPrimary({{u"command"_s, u"activate"_s}}) ? 0 : 1;
    }

    if (!core::paths::ensure()) {
        printLine(stderr, words(QT_TRANSLATE_NOOP(
                              "main", "Olivia cannot write to its folders. Nothing will be kept.")));
    }
    core::Settings settings;
    app::applyDebugFont();
    ui::Look look(app, settings);
    ui::MainWindow window;
    window.restoreGeometry(settings.windowGeometry());
    QObject::connect(&instance, &core::SingleInstance::commandReceived, &window,
                     [&window](const QJsonObject& /*command*/) { window.bringForward(); });
    app::installDebugHooks(window, look);
    window.show();
    const int code = QApplication::exec();
    settings.setWindowGeometry(window.saveGeometry());
    return code;
}
