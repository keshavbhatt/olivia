#pragma once

#include "ui/music.h"

#include <QWidget>

class QPushButton;
class QStackedLayout;
class QVBoxLayout;

namespace tk::ui {
class EmptyState;
class PageHead;
class ProgressLine;
class SegmentBox;
} // namespace tk::ui

namespace olivia::ui {

class CardGrid;
class SongList;

/// The listener's own music files: all songs, or by album, artist and folder.
class FilesPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(FilesPage)

public:
    explicit FilesPage(const Music& music, QWidget* parent = nullptr);
    ~FilesPage() override;

protected:
    void showEvent(QShowEvent* event) override;

private:
    void makeHead(QVBoxLayout* column);
    void makeBody(QVBoxLayout* column);
    void refresh();
    void showNotes();
    void showReading();
    void showSongs();

    Music m_music;
    tk::ui::PageHead* m_head;
    QPushButton* m_play;
    QPushButton* m_foldersButton;
    QVBoxLayout* m_notes;
    tk::ui::ProgressLine* m_reading;
    tk::ui::SegmentBox* m_by;
    SongList* m_songs;
    CardGrid* m_cards;
    QStackedLayout* m_body;
    /// What changed while the page was not seen is shown when it is.
    bool m_stale = true;
};

} // namespace olivia::ui
