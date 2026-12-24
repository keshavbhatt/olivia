#include "ui/parts/playlist_cards.h"

#include <QCoreApplication>

namespace olivia::ui {

namespace {

QString words(const char* text)
{
    return QCoreApplication::translate("olivia::ui::PlaylistCards", text);
}

} // namespace

QString songCount(qsizetype songs)
{
    return songs == 0 ? words("No songs yet") : songs == 1 ? words("1 song") : words("%1 songs").arg(songs);
}

QString lineOf(const services::Playlists::Playlist& playlist)
{
    const QString count = songCount(playlist.songs);
    return !playlist.link.isEmpty() ? words("%1, from a link").arg(count)
           : playlist.imported      ? words("%1, imported").arg(count)
                                    : count;
}

core::Card cardOf(const services::Playlists& playlists, const services::Playlists::Playlist& playlist)
{
    return {.kind = core::Kind::Own,
            .id = QString::number(playlist.id),
            .title = playlist.name,
            .line = lineOf(playlist),
            .picture = playlist.picture,
            .songs = playlists.faces(playlist.id)};
}

core::Card cardOf(const services::Playlists::Folder& folder)
{
    return {.kind = core::Kind::Folder,
            .id = QString::number(folder.id),
            .title = folder.name,
            .line = folder.playlists == 0   ? words("Folder, empty")
                    : folder.playlists == 1 ? words("Folder, 1 playlist")
                                            : words("Folder, %1 playlists").arg(folder.playlists)};
}

} // namespace olivia::ui
