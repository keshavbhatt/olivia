#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

/// The published builds of the playback engine: which file fits this computer, and its checksum.
namespace olivia::services::engine_release {

[[nodiscard]] QUrl home();
/// The file for this processor; empty when none is published for it.
[[nodiscard]] QString fileName(const QString& cpu);
/// Answers with a redirect to the newest release.
[[nodiscard]] QUrl latestUrl(const QUrl& home);
[[nodiscard]] QUrl fileUrl(const QUrl& home, const QString& version, const QString& file);
[[nodiscard]] QUrl sumsUrl(const QUrl& home, const QString& version);
/// "2026.12.12" from a release's address; empty when it has none.
[[nodiscard]] QString versionFrom(const QUrl& release);
/// The SHA-256 of `file` in the release's list, in lower case; empty when it is not listed.
[[nodiscard]] QByteArray sumFor(const QByteArray& sums, const QString& file);
/// Versions are dates, with a number after them for a second release of a day.
[[nodiscard]] bool isNewer(const QString& version, const QString& than);

} // namespace olivia::services::engine_release
