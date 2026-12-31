#pragma once

#include <QString>

namespace ktechpit {
class AppCatalog;
}

namespace olivia::ui {

/// The other apps from Ktechpit, as this copy of Olivia knows them.
[[nodiscard]] ktechpit::AppCatalog& otherAppsCatalog();

/// Opens where another app is to be had: the software centre, else its page. `place` says where in
/// Olivia it was asked for.
void getOtherApp(const QString& id, const QString& place);

} // namespace olivia::ui
