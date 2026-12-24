#pragma once

#include "core/music/song.h"

#include <QList>
#include <QString>
#include <QUrl>

namespace olivia::services {

/// A live station. It is played, liked and kept like a song, under an id of its own.
struct Station
{
    QString id{};
    QString name{};
    /// What it plays and where it is from.
    QString line{};
    QUrl url{};
    int kbps = 0;

    [[nodiscard]] core::Song song() const;
};

/// A short list of public stations, those of the listener's choice left to them.
[[nodiscard]] QList<Station> stations();
/// The one with this id; without an id when there is none.
[[nodiscard]] Station station(const QString& id);

} // namespace olivia::services
