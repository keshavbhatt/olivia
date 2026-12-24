#pragma once

#include <QString>

/// Where the app keeps its files, always from QStandardPaths, so a profile (a different
/// application name) and the test mode of QStandardPaths move all of them together.
namespace olivia::core::paths {

/// What the app keeps: on Linux ~/.local/share/ktechpit/<application name>.
[[nodiscard]] QString dataDir();
/// What can be fetched again: on Linux ~/.cache/ktechpit/<application name>.
[[nodiscard]] QString cacheDir();
/// The settings file: on Linux ~/.config/ktechpit/<application name>.conf.
[[nodiscard]] QString settingsFile();
/// Makes the data and cache folders; false when one of them cannot be made.
[[nodiscard]] bool ensure();

} // namespace olivia::core::paths
