#include "ui/parts/time_text.h"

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

} // namespace olivia::ui
