#include "core/music/lyrics.h"

#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::core {

namespace {

std::chrono::milliseconds timeOf(const QRegularExpressionMatch& stamp)
{
    // "5", "50" and "500" after the point are all half a second.
    const QString part = stamp.captured(3).leftJustified(3, u'0', true);
    return std::chrono::minutes(stamp.captured(1).toInt()) + std::chrono::seconds(stamp.captured(2).toInt()) +
           std::chrono::milliseconds(part.toInt());
}

QString stampOf(std::chrono::milliseconds at)
{
    const qint64 all = at.count();
    return u"[%1:%2.%3] "_s.arg(all / 60000, 2, 10, '0'_L1)
        .arg(all / 1000 % 60, 2, 10, '0'_L1)
        .arg(all % 1000, 3, 10, '0'_L1);
}

/// Empty lines at both ends say nothing, and two in a row no more than one.
void tidy(QList<LyricsLine>& lines)
{
    const auto empty = [](const LyricsLine& line) { return line.words.isEmpty(); };
    const auto both = [&empty](const LyricsLine& one, const LyricsLine& two) {
        return empty(one) && empty(two);
    };
    lines.erase(std::ranges::unique(lines, both).begin(), lines.end());
    while (!lines.isEmpty() && empty(lines.constLast())) {
        lines.removeLast();
    }
    while (!lines.isEmpty() && empty(lines.constFirst())) {
        lines.removeFirst();
    }
}

} // namespace

QString Lyrics::plain() const
{
    QStringList all;
    all.reserve(lines.size());
    for (const LyricsLine& line : lines) {
        all.append(line.words);
    }
    return all.join(u'\n');
}

QString Lyrics::text() const
{
    if (!timed) {
        return plain();
    }
    QStringList all;
    all.reserve(lines.size());
    for (const LyricsLine& line : lines) {
        all.append(stampOf(line.at) + line.words);
    }
    return all.join(u'\n');
}

Lyrics lyricsOf(const QString& text)
{
    static const QRegularExpression kStamp(uR"(\G\s*\[(\d{1,3}):(\d{1,2})(?:[.:](\d{1,3}))?\])"_s);
    /// Times of single words, "<00:12.30>", and what the file says of itself, "[ar: ...]".
    static const QRegularExpression kWordStamp(uR"(<\d{1,3}:\d{1,2}(?:[.:]\d{1,3})?>)"_s);
    static const QRegularExpression kAbout(uR"(^\s*\[[a-zA-Z#]+:.*\]\s*$)"_s);

    Lyrics timed{.lines = {}, .timed = true};
    Lyrics plain;
    for (const QString& line : text.split(u'\n')) {
        qsizetype from = 0;
        QList<std::chrono::milliseconds> times;
        for (QRegularExpressionMatch stamp = kStamp.match(line); stamp.hasMatch();
             stamp = kStamp.match(line, from)) {
            times.append(timeOf(stamp));
            from = stamp.capturedEnd();
        }
        if (times.isEmpty() && kAbout.match(line).hasMatch()) {
            continue;
        }
        QString words = line.mid(from);
        words = words.remove(kWordStamp).simplified();
        for (const std::chrono::milliseconds at : times) {
            timed.lines.append({.at = at, .words = words});
        }
        plain.lines.append({.at = {}, .words = words});
    }
    std::ranges::stable_sort(timed.lines, {}, &LyricsLine::at);
    tidy(timed.lines);
    tidy(plain.lines);
    return timed.lines.isEmpty() ? plain : timed;
}

qsizetype lineAt(const Lyrics& lyrics, std::chrono::milliseconds position)
{
    const auto after = std::ranges::upper_bound(lyrics.lines, position, {}, &LyricsLine::at);
    return std::distance(lyrics.lines.begin(), after) - 1;
}

} // namespace olivia::core
