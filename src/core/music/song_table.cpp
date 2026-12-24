#include "core/music/song_table.h"

#include <QStringList>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::core {

namespace {

QList<QStringList> rowsOf(const QString& text, QChar separator)
{
    QList<QStringList> rows;
    QStringList row;
    QString cell;
    bool quoted = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar letter = text.at(i);
        if (quoted) {
            if (letter != u'"') {
                cell += letter;
            } else if (i + 1 < text.size() && text.at(i + 1) == u'"') {
                cell += letter;
                ++i;
            } else {
                quoted = false;
            }
        } else if (letter == u'"') {
            quoted = true;
        } else if (letter == separator) {
            row.append(std::exchange(cell, {}));
        } else if (letter == u'\n') {
            row.append(std::exchange(cell, {}));
            rows.append(std::exchange(row, {}));
        } else if (letter != u'\r') {
            cell += letter;
        }
    }
    if (!cell.isEmpty() || !row.isEmpty()) {
        row.append(cell);
        rows.append(row);
    }
    return rows;
}

qsizetype columnOf(const QStringList& heads, const QStringList& names)
{
    for (const QString& name : names) {
        const auto found = std::ranges::find_if(heads, [&name](const QString& head) {
            return head.trimmed().compare(name, Qt::CaseInsensitive) == 0;
        });
        if (found != heads.end()) {
            return found - heads.begin();
        }
    }
    return -1;
}

} // namespace

QList<NamedSong> songsInTable(const QByteArray& table)
{
    QString text = QString::fromUtf8(table);
    if (text.startsWith(QChar(QChar::ByteOrderMark))) {
        text.remove(0, 1);
    }
    const QString first = text.section(u'\n', 0, 0);
    const QChar separator = first.count(u';') > first.count(u',') ? u';' : u',';
    const QList<QStringList> rows = rowsOf(text, separator);
    if (rows.isEmpty()) {
        return {};
    }
    const QStringList& heads = rows.first();
    const qsizetype title = columnOf(heads, {u"Track Name"_s, u"Track"_s, u"Title"_s, u"Song"_s, u"Name"_s});
    const qsizetype artist =
        columnOf(heads, {u"Artist Name(s)"_s, u"Artist Name"_s, u"Artists"_s, u"Artist"_s});
    const qsizetype length =
        columnOf(heads, {u"Track Duration (ms)"_s, u"Duration (ms)"_s, u"Duration_ms"_s});
    QList<NamedSong> songs;
    if (title < 0) {
        return songs;
    }
    for (const QStringList& row : rows.sliced(1)) {
        const QString name = row.value(title).trimmed();
        if (!name.isEmpty()) {
            songs.append({.title = name,
                          .artist = row.value(artist).trimmed(),
                          .length = std::chrono::seconds(row.value(length).toLongLong() / 1000)});
        }
    }
    return songs;
}

} // namespace olivia::core
