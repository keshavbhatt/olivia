#pragma once

#include "core/music/song.h"
#include "services/library/playlists.h"
#include "tk/ui/overlays.h"
#include "ui/music.h"

#include <QImage>

class QComboBox;
class QLineEdit;

namespace tk::ui {
class Field;
class ListRow;
class Paragraph;
} // namespace tk::ui

namespace olivia::ui {

class PictureButton;

/// The name, the folder and the picture of a playlist, new or not.
class PlaylistSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistSheet)

public:
    PlaylistSheet(const Music& music, const services::Playlists::Playlist& playlist, QWidget* parent);
    ~PlaylistSheet() override;

    /// For a new one that starts with these.
    void setSongs(const QList<core::Song>& songs) { m_songs = songs; }
    void startWithFolder();

private:
    void fillFolders();
    void choosePicture();
    void takePicture(const QString& file);
    void openPictureMenu();
    void check();
    void save();
    [[nodiscard]] qint64 folder();

    Music m_music;
    services::Playlists::Playlist m_playlist;
    QList<core::Song> m_songs;
    /// Chosen here, and only kept when the sheet is saved.
    QImage m_chosen;
    PictureButton* m_picture;
    QLineEdit* m_name;
    QComboBox* m_folders;
    tk::ui::Field* m_newFolder;
};

/// Every playlist of the listener's own, for songs to be added to one.
class AddToSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AddToSheet)

public:
    AddToSheet(const Music& music, const QList<core::Song>& songs, QWidget* parent);
    ~AddToSheet() override;

private:
    void find(const QString& words);
    void add(const services::Playlists::Playlist& playlist);

    Music m_music;
    QList<core::Song> m_songs;
    QList<tk::ui::ListRow*> m_rows;
    tk::ui::Paragraph* m_none;
};

void openNewPlaylist(const Music& music, const QList<core::Song>& songs, QWidget* window,
                     qint64 folder = services::Playlists::kNoFolder);
void openAddToPlaylist(const Music& music, const QList<core::Song>& songs, QWidget* window);
/// A new folder, or another name for one that exists.
void openFolderSheet(const Music& music, QWidget* window, const services::Playlists::Folder& folder = {});

} // namespace olivia::ui
