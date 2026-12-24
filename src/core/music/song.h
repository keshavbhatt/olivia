#pragma once

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <chrono>

namespace olivia::core {

/// A name that leads to a page of its own in the catalogue; without an id it is only a name.
struct Credit
{
    QString name;
    QString id;

    friend bool operator==(const Credit&, const Credit&) = default;
};

/// A song as the catalogue lists it.
struct Song
{
    QString id;
    QString title;
    QList<Credit> artists;
    Credit album;
    std::chrono::seconds length{0};
    /// The largest cover the catalogue named; a wide picture when the song is a video.
    QUrl cover;
    bool explicitWords = false;

    [[nodiscard]] QString artistNames() const
    {
        QStringList names;
        names.reserve(artists.size());
        for (const Credit& artist : artists) {
            names.append(artist.name);
        }
        return names.join(QStringLiteral(", "));
    }

    friend bool operator==(const Song&, const Song&) = default;
};

/// Whether a song is a file on this computer; the catalogue does not know its id.
[[nodiscard]] inline bool isFile(const QString& songId)
{
    return songId.startsWith(QStringLiteral("file:"));
}

/// Whether it is a live station, which has no end: nothing follows it by itself.
[[nodiscard]] inline bool isRadio(const QString& songId)
{
    return songId.startsWith(QStringLiteral("radio:"));
}

/// Whether the catalogue knows it.
[[nodiscard]] inline bool isOnline(const QString& songId)
{
    return !songId.isEmpty() && !isFile(songId) && !isRadio(songId);
}

} // namespace olivia::core

Q_DECLARE_METATYPE(olivia::core::Song)
