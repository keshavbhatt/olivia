#pragma once

#include "ui/music.h"

#include <QObject>

namespace olivia::core {
struct Song;
}

namespace olivia::ui {

/// Plays files from anywhere: those dropped on the window, or handed to the app. They stay where
/// they are.
class FileDrop : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(FileDrop)

public:
    FileDrop(const Music& music, QWidget* window);
    ~FileDrop() override;

private:
    void play(const QList<core::Song>& songs, const QStringList& refused);
    void showRefused(const QStringList& refused);

    Music m_music;
    QWidget* m_window;
};

} // namespace olivia::ui
