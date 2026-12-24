#include "core/release_notes.h"

#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace olivia::core {

namespace {

QString plainWords(QString line)
{
    static const QRegularExpression kLink(uR"(\[([^\]]+)\]\([^)]+\))"_s);
    line.replace(kLink, u"\\1"_s);
    line.remove(u"**"_s);
    line.remove(u'`');
    return line.trimmed();
}

/// Adds a line that goes on with the text before it.
void goOn(QString& text, const QString& line)
{
    if (!text.isEmpty()) {
        text += u' ';
    }
    text += line;
}

void readLine(const QString& line, ReleaseNotes& notes)
{
    if (line.startsWith(u"### "_s)) {
        notes.groups.append(ReleaseChanges{.kind = plainWords(line.sliced(4)), .changes = {}});
    } else if (notes.groups.isEmpty()) {
        goOn(notes.intro, plainWords(line));
    } else if (QStringList& changes = notes.groups.last().changes; line.startsWith(u"- "_s)) {
        changes.append(plainWords(line.sliced(2)));
    } else if (!changes.isEmpty()) {
        goOn(changes.last(), plainWords(line));
    }
}

} // namespace

QList<ReleaseNotes> releaseNotesFrom(const QString& changelog)
{
    static const QRegularExpression kVersion(uR"(^## \[([^\]]+)\])"_s);
    QList<ReleaseNotes> releases;
    const QStringList lines = changelog.split(u'\n');
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (const QRegularExpressionMatch version = kVersion.match(line); version.hasMatch()) {
            releases.append(ReleaseNotes{.version = version.captured(1), .intro = {}, .groups = {}});
        } else if (!releases.isEmpty() && !line.isEmpty()) {
            readLine(line, releases.last());
        }
    }
    return releases;
}

} // namespace olivia::core
