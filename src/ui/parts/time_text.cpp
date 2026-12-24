#include "ui/parts/time_text.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace olivia::ui {

QString timeText(std::chrono::seconds time)
{
    const qint64 all = qMax<qint64>(0, time.count());
    const auto two = [](qint64 number) { return u"%1"_s.arg(number, 2, 10, u'0'); };
    const qint64 hours = all / 3600;
    const qint64 minutes = all / 60 % 60;
    const QString rest = u':' + two(all % 60);
    if (hours > 0) {
        return QString::number(hours) + u':' + two(minutes) + rest;
    }
    return QString::number(minutes) + rest;
}

QString songsInWords(const QList<core::Song>& songs)
{
    const auto number = [](qint64 count, const char* one, const char* many) {
        return count == 1 ? QCoreApplication::translate("olivia::ui::SongsInWords", one)
                          : QCoreApplication::translate("olivia::ui::SongsInWords", many).arg(count);
    };
    std::chrono::seconds length{0};
    for (const core::Song& song : songs) {
        length += song.length;
    }
    const qint64 minutes = length.count() / 60;
    const QString count = number(songs.size(), "1 song", "%1 songs");
    if (minutes == 0) {
        return count;
    }
    const QString rest = number(minutes % 60, "1 minute", "%1 minutes");
    if (minutes < 60) {
        return QString(count + u", "_s + rest);
    }
    const QString hours = number(minutes / 60, "1 hour", "%1 hours");
    return minutes % 60 == 0 ? QString(count + u", "_s + hours)
                             : QString(count + u", "_s + hours + u' ' + rest);
}

} // namespace olivia::ui
