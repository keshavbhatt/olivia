#include "platform/autostart.h"

#include "platform/logging.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QSaveFile>
#include <QStandardPaths>

#ifdef OLIVIA_HAVE_DBUS
#include "platform/autostart_portal.h"
#endif

using namespace Qt::StringLiterals;

namespace olivia::platform::autostart {

namespace {

const QString kProgram = u"olivia"_s;

/// "olivia-<profile>" is the name of the application under a profile.
QString profile()
{
    return QCoreApplication::applicationName().section(u'-', 1);
}

QStringList arguments()
{
    QStringList all{kArgument.toString()};
    if (!profile().isEmpty()) {
        all << u"--profile"_s << profile();
    }
    return all;
}

/// In a flatpak the desktop's folder is out of reach; the portal is asked and its answer kept.
QString grantedFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + u"/starts-with-computer"_s;
}

bool isInFlatpak()
{
    return qEnvironmentVariableIsSet("FLATPAK_ID");
}

bool write(const QString& path, const QString& text)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(text.toUtf8()) >= 0 && file.commit();
}

QString entry()
{
    // In a snap the program runs from a folder that changes with every update.
    const QString program =
        qEnvironmentVariableIsSet("SNAP") ? kProgram : QCoreApplication::applicationFilePath();
    return u"[Desktop Entry]\n"
           "Type=Application\n"
           "Name=%1\n"
           "Icon=%2\n"
           "Exec=\"%3\" %4\n"
           "X-GNOME-Autostart-enabled=true\n"_s.arg(QGuiApplication::applicationDisplayName(),
                                                    QGuiApplication::desktopFileName(), program,
                                                    arguments().join(u' '));
}

} // namespace

QString entryFile()
{
    // A profile has its own, so that trying one never changes how the usual one starts.
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
           u"/autostart/com.ktechpit."_s + QCoreApplication::applicationName() + u".desktop"_s;
}

bool isOn()
{
    return QFile::exists(isInFlatpak() ? grantedFile() : entryFile());
}

void set(bool on, QObject* asker, const std::function<void(bool)>& done)
{
#ifdef OLIVIA_HAVE_DBUS
    if (isInFlatpak()) {
        AutostartPortal::ask(on, QStringList{kProgram} + arguments(), asker, [done](bool granted) {
            if (granted) {
                std::ignore = write(grantedFile(), {});
            } else {
                QFile::remove(grantedFile());
            }
            done(isOn());
        });
        return;
    }
#endif
    const QString path = entryFile();
    const bool worked = on ? write(path, entry()) : !QFile::exists(path) || QFile::remove(path);
    if (!worked) {
        qCWarning(lcPlatform) << "cannot change" << path;
    }
    done(isOn());
}

} // namespace olivia::platform::autostart
