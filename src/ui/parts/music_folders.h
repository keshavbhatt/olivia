#pragma once

#include "ui/music.h"

#include <QWidget>

class QVBoxLayout;

namespace olivia::ui {

/// The folders the listener's own files are in, with a way to add one and to stop using one.
class MusicFolders : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MusicFolders)

public:
    explicit MusicFolders(const Music& music, QWidget* parent = nullptr);
    ~MusicFolders() override;

private:
    void refresh();
    void remove(qint64 id);

    Music m_music;
    QVBoxLayout* m_rows;
    QWidget* m_list = nullptr;
};

/// Asks for a folder and adds it.
void chooseMusicFolder(const Music& music, QWidget* window);
/// Adds a folder the listener chose, and says so when it is one of theirs already.
void addMusicFolder(const Music& music, const QString& path, QWidget* window);
void openMusicFolders(const Music& music, QWidget* window);

/// "1,204 songs in 2 folders", of those that are there.
[[nodiscard]] QString musicFoldersText(const Music& music);
/// "1 song", "1,012 songs".
[[nodiscard]] QString songCountText(qsizetype songs);

} // namespace olivia::ui
