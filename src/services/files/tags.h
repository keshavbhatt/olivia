#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <chrono>
#include <optional>

namespace olivia::services {

/// What a music file says about itself. Without a title or an artist, its name is read for them.
struct Tags
{
    QString title{};
    QStringList artists{};
    QString album{};
    QString albumArtist{};
    int disc = 0;
    int track = 0;
    std::chrono::seconds length{0};
    /// The picture in the file, as it stands there.
    QByteArray picture{};
};

/// Nothing when the file is not music or cannot be read.
[[nodiscard]] std::optional<Tags> readTags(const QString& file);

/// "*.mp3" and so on: the files looked for in a folder.
[[nodiscard]] QStringList musicFilePatterns();
[[nodiscard]] bool isMusicFile(const QString& file);

} // namespace olivia::services
