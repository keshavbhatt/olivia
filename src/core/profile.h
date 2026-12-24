#pragma once

#include <QString>

namespace olivia::core {

/// A profile keeps settings, data and cache apart from the default ones: every test run and
/// every experiment uses one, so the user's own are never touched.
///
/// A profile name is 1 to 64 letters, digits, '-' or '_', starting with a letter or digit.
[[nodiscard]] bool isValidProfileName(const QString& name);

/// "olivia" for the default profile (empty name), "olivia-<profile>" for another: the
/// application name QSettings and QStandardPaths file everything under.
[[nodiscard]] QString applicationNameFor(const QString& base, const QString& profile);

} // namespace olivia::core
