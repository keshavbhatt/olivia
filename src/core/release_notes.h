#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace olivia::core {

/// The changes of one kind in a version: "Added", "Fixed".
struct ReleaseChanges
{
    QString kind;
    QStringList changes;
};

struct ReleaseNotes
{
    QString version;
    QString intro;
    QList<ReleaseChanges> groups;
};

/// The versions of a changelog in the Keep a Changelog form, newest first, as plain words.
[[nodiscard]] QList<ReleaseNotes> releaseNotesFrom(const QString& changelog);

} // namespace olivia::core
