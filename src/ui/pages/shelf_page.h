#pragma once

#include "core/music/page.h"
#include "ui/music.h"

#include <QWidget>

class QPushButton;
class QStackedLayout;
class QVBoxLayout;

namespace tk::ui {
class PageHead;
}

namespace olivia::ui {

class SongList;

/// All of a shelf: its songs in rows with a way to play them all, or its cards.
class ShelfPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ShelfPage)

public:
    ShelfPage(const Music& music, const core::Shelf& shelf, QWidget* parent = nullptr);
    ~ShelfPage() override;

private:
    void addSongs(QVBoxLayout* column, const QList<core::Song>& songs);

    Music m_music;
    QString m_title;
    tk::ui::PageHead* m_head;
};

/// What was heard, the latest first, and the way to forget it.
class RecentPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(RecentPage)

public:
    explicit RecentPage(const Music& music, QWidget* parent = nullptr);
    ~RecentPage() override;

private:
    void refresh();
    void clear();

    Music m_music;
    QPushButton* m_clear;
    SongList* m_songs;
    QStackedLayout* m_body;
};

} // namespace olivia::ui
