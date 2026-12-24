#pragma once

#include "core/music/song.h"

#include <QImage>
#include <QObject>
#include <QSet>
#include <QUrl>

#include <optional>

namespace olivia::services {

class Store;

/// The listener's own playlists and the folders they stand in. A song is in a playlist once.
class Playlists : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Playlists)

public:
    static constexpr qint64 kNoFolder = 0;

    struct Playlist
    {
        qint64 id = 0;
        QString name{};
        qint64 folder = kNoFolder;
        bool pinned = false;
        /// Chosen by the listener; without one its songs' covers stand for it.
        QUrl picture{};
        /// The page of the catalogue it came from.
        QString link{};
        bool imported = false;
        qsizetype songs = 0;
        friend bool operator==(const Playlist&, const Playlist&) = default;
    };
    struct Folder
    {
        qint64 id = 0;
        QString name{};
        qsizetype playlists = 0;
        friend bool operator==(const Folder&, const Folder&) = default;
    };

    /// Pictures the listener chose are kept in `pictures`.
    Playlists(Store& store, QString pictures, QObject* parent = nullptr);
    ~Playlists() override;

    /// The latest first.
    [[nodiscard]] QList<Playlist> all() const;
    [[nodiscard]] std::optional<Playlist> playlist(qint64 id) const;
    /// By their name.
    [[nodiscard]] QList<Folder> folders() const;
    [[nodiscard]] QList<core::Song> songs(qint64 id) const;
    /// The songs whose covers stand for the playlist, four at most.
    [[nodiscard]] QList<core::Song> faces(qint64 id) const;
    [[nodiscard]] QSet<qint64> with(const QString& songId) const;

    /// Keeps `playlist` as a new one and returns its id.
    qint64 add(const Playlist& playlist, const QList<core::Song>& songs = {});
    /// Its name, folder, pin and picture.
    void change(const Playlist& playlist);
    void remove(qint64 id);
    /// Those that are not in it yet, at its end; returns how many.
    qsizetype addSongs(qint64 id, const QList<core::Song>& songs);
    /// All of its songs, in this order.
    void setSongs(qint64 id, const QList<core::Song>& songs);

    /// The folder of this name, made when there is none.
    qint64 addFolder(const QString& name);
    void renameFolder(qint64 id, const QString& name);
    /// Its playlists stay, outside of any folder.
    void removeFolder(qint64 id);

    /// Keeps a picture for a playlist and returns where; empty when it cannot be kept.
    [[nodiscard]] QUrl keepPicture(const QImage& picture) const;

Q_SIGNALS:
    void changed();
    void songsChanged(qint64 id);

private:
    void writeSongs(qint64 id, const QList<core::Song>& songs);
    [[nodiscard]] QList<Playlist> read(const QString& where, qint64 id = 0) const;
    void forgetPicture(const QUrl& picture) const;

    Store& m_store;
    QString m_pictures;
};

} // namespace olivia::services
