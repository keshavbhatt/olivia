#pragma once

#include "ui/music.h"

#include <QWidget>

class QPushButton;
class QStackedLayout;

namespace tk::ui {
class NoteBox;
class PageHead;
class ProgressLine;
} // namespace tk::ui

namespace olivia::ui {

class SongList;

/// The songs kept offline, those on their way first.
class OfflinePage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OfflinePage)

public:
    explicit OfflinePage(const Music& music, QWidget* parent = nullptr);
    ~OfflinePage() override;

Q_SIGNALS:
    void likedRequested();

protected:
    void showEvent(QShowEvent* event) override;

private:
    void refresh();
    void showProgress();
    void showTrouble();

    Music m_music;
    tk::ui::PageHead* m_head;
    QPushButton* m_play;
    tk::ui::NoteBox* m_trouble;
    tk::ui::NoteBox* m_off;
    QWidget* m_working;
    tk::ui::ProgressLine* m_progress;
    SongList* m_songs;
    QStackedLayout* m_body;
};

} // namespace olivia::ui
