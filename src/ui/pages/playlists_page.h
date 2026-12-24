#pragma once

#include "ui/music.h"

#include <QWidget>

class QStackedLayout;
class QToolButton;

namespace tk::ui {
class PageHead;
}

namespace olivia::ui {

class CardGrid;

/// The listener's own playlists, the pinned ones first, in their folders, and the ones of others
/// that were liked.
class PlaylistsPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistsPage)

public:
    explicit PlaylistsPage(const Music& music, QWidget* parent = nullptr);
    ~PlaylistsPage() override;

protected:
    void showEvent(QShowEvent* event) override;

private:
    [[nodiscard]] QWidget* makeHead();
    [[nodiscard]] QWidget* makeNone();
    [[nodiscard]] QWidget* makeCards();
    void refresh();

    Music m_music;
    QWidget* m_actions;
    QWidget* m_pinnedHead;
    CardGrid* m_pinned;
    QWidget* m_allHead;
    CardGrid* m_all;
    QStackedLayout* m_body;
    bool m_stale = true;
};

/// The playlists in one folder.
class FolderPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(FolderPage)

public:
    FolderPage(const Music& music, qint64 id, QWidget* parent = nullptr);
    ~FolderPage() override;

private:
    void refresh();
    void openMenu();

    Music m_music;
    qint64 m_id;
    tk::ui::PageHead* m_head;
    QToolButton* m_more;
    CardGrid* m_grid;
    QStackedLayout* m_body;
};

} // namespace olivia::ui
