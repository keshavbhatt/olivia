#include "ui/parts/engine_words.h"

#include <QLocale>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Engine;

QString EngineWords::trouble(Engine::Problem problem)
{
    switch (problem) {
    case Engine::Problem::Damaged:
        return tr("Olivia could not get its playback engine. What arrived was damaged.");
    case Engine::Problem::Disk:
        return tr("Olivia could not store its playback engine. Check the room on your disk.");
    case Engine::Problem::Unsupported:
        return tr("Olivia cannot play songs on this kind of computer.");
    case Engine::Problem::None:
    case Engine::Problem::Offline:
    case Engine::Problem::Unknown:
        break;
    }
    return tr("Olivia could not get its playback engine. Check the internet connection.");
}

QString EngineWords::fetched(const Engine::Status& engine)
{
    constexpr double kMegabyte = 1000.0 * 1000.0;
    if (engine.total <= 0) {
        return {};
    }
    return tr("%1 of %2 MB")
        .arg(qRound(static_cast<double>(engine.fetched) / kMegabyte))
        .arg(qRound(static_cast<double>(engine.total) / kMegabyte));
}

QString EngineWords::state(const Engine::Status& engine)
{
    if (engine.total > 0 && engine.looking) {
        return tr("Getting it: %1").arg(fetched(engine));
    }
    if (engine.looking) {
        return tr("Looking for a newer one...");
    }
    if (engine.state != Engine::State::Ready) {
        return trouble(engine.problem);
    }
    if (engine.problem == Engine::Problem::Offline) {
        return tr("Could not look for a newer one. Check the internet connection.");
    }
    if (engine.problem != Engine::Problem::None) {
        return tr("Could not get a newer one. The one that is here works on.");
    }
    const QDate checked = engine.checked.date();
    const qint64 days = checked.daysTo(QDate::currentDate());
    if (days <= 0) {
        return tr("Up to date, checked today");
    }
    return days == 1 ? tr("Up to date, checked yesterday")
                     : tr("Checked on %1").arg(QLocale().toString(checked, QLocale::LongFormat));
}

} // namespace olivia::ui
