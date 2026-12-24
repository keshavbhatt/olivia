#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <chrono>

namespace olivia::core {

/// A song as another service names it.
struct NamedSong
{
    QString title{};
    /// Of several, the first stands first.
    QString artist{};
    std::chrono::seconds length{0};

    friend bool operator==(const NamedSong&, const NamedSong&) = default;
};

/// The songs in a table of comma separated values, as playlist exporters write them. Empty when
/// it has no column of titles.
[[nodiscard]] QList<NamedSong> songsInTable(const QByteArray& table);

} // namespace olivia::core
