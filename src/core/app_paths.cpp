#include "core/app_paths.h"

#include "core/logging.h"

#include <QCoreApplication>
#include <QDir>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace olivia::core::paths {

QString dataDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString largeDataDir()
{
    // The variables are also there when Olivia is started from the terminal of another snap.
    const QString shared = qEnvironmentVariable("SNAP_USER_COMMON");
    if (shared.isEmpty() || qEnvironmentVariable("SNAP_NAME") != u"olivia") {
        return dataDir();
    }
    return shared + u'/' + QCoreApplication::applicationName();
}

QString cacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
}

QString settingsFile()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return base + u'/' + QCoreApplication::organizationName() + u'/' + QCoreApplication::applicationName() +
           u".conf"_s;
}

bool ensure()
{
    bool made = true;
    for (const QString& dir : {dataDir(), largeDataDir(), cacheDir()}) {
        if (dir.isEmpty() || !QDir().mkpath(dir)) {
            qCWarning(lcCore) << "cannot make the folder" << dir;
            made = false;
        }
    }
    return made;
}

} // namespace olivia::core::paths
