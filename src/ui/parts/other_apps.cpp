#include "ui/parts/other_apps.h"

#include "AppCatalog.h"
#include "AppLinks.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

ktechpit::Package package()
{
    if (qEnvironmentVariableIsSet("SNAP")) {
        return ktechpit::Package::Snap;
    }
    if (qEnvironmentVariableIsSet("FLATPAK_ID")) {
        return ktechpit::Package::Flatpak;
    }
    return qEnvironmentVariableIsSet("APPIMAGE") ? ktechpit::Package::AppImage : ktechpit::Package::Native;
}

} // namespace

ktechpit::AppCatalog& otherAppsCatalog()
{
    ktechpit::CatalogConfig config;
    config.hostAppId = u"olivia"_s;
    config.source = u"olivia"_s;
    config.package = package();
    ktechpit::AppCatalog::init(config);
    return *ktechpit::AppCatalog::instance();
}

void getOtherApp(const QString& id, const QString& place)
{
    const QList<ktechpit::AppInfo> apps = otherAppsCatalog().allApps();
    const auto app = std::ranges::find(apps, id, &ktechpit::AppInfo::id);
    if (app != apps.end()) {
        ktechpit::AppLinks::openGet(*app, place);
    }
}

} // namespace olivia::ui
