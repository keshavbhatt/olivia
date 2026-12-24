#pragma once

#include <QList>

#include <chrono>

namespace olivia::services {

/// A part of a song's sound that is not music.
struct Cut
{
    std::chrono::milliseconds from{0};
    std::chrono::milliseconds to{0};

    bool operator==(const Cut&) const = default;
};

using Cuts = QList<Cut>;

} // namespace olivia::services
