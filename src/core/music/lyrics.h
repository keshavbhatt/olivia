#pragma once

#include <QList>
#include <QMetaType>
#include <QString>

#include <chrono>

namespace olivia::core {

struct LyricsLine
{
    /// When it is sung.
    std::chrono::milliseconds at{0};
    QString words;

    friend bool operator==(const LyricsLine&, const LyricsLine&) = default;
};

/// The words of a song.
struct Lyrics
{
    QList<LyricsLine> lines;
    /// Each line knows when it is sung.
    bool timed = false;
    /// The song has no words.
    bool instrumental = false;

    [[nodiscard]] bool isEmpty() const { return lines.isEmpty(); }
    /// The lines without their times.
    [[nodiscard]] QString plain() const;
    /// As the text lyricsOf() reads.
    [[nodiscard]] QString text() const;

    friend bool operator==(const Lyrics&, const Lyrics&) = default;
};

/// Reads the LRC format, "[01:23.45] words", in the order of the times; text without times keeps
/// its lines as they are.
[[nodiscard]] Lyrics lyricsOf(const QString& text);

/// The line that is sung at this moment, or -1 before the first one.
[[nodiscard]] qsizetype lineAt(const Lyrics& lyrics, std::chrono::milliseconds position);

} // namespace olivia::core

Q_DECLARE_METATYPE(olivia::core::Lyrics)
