#pragma once

#include "core/music/page.h"

#include <QString>

#include <optional>

namespace olivia::services {

/// What a link to YouTube or YouTube Music shows: a song by its id, or the page of an album, an
/// artist or a playlist.
struct Link
{
    std::optional<core::Kind> page{};
    QString id{};

    [[nodiscard]] bool isSong() const { return !page.has_value(); }
};

/// Nothing for any other text. A song inside a playlist is the song.
[[nodiscard]] std::optional<Link> linkIn(const QString& text);

} // namespace olivia::services
