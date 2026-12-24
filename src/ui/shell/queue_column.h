#pragma once

#include "core/music/queue.h"
#include "ui/music.h"

#include <QWidget>

class QScrollArea;
class QToolButton;
class QVBoxLayout;

namespace olivia::ui {

class Cover;
class PicksMenu;

/// Beside the open place: the cover of what plays, the songs the listener queued, and those
/// Olivia goes on with.
class QueueColumn : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(QueueColumn)

public:
    enum class Place
    {
        Window,
        /// Without a cover and a ground of its own, as wide as there is room.
        NowPlaying,
        /// In the small player: the same, with the choice of how familiar the picks are in it.
        Small,
    };

    explicit QueueColumn(const Music& music, Place place = Place::Window, QWidget* parent = nullptr);
    ~QueueColumn() override;

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void coverClicked();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    /// What the column shows; it is built anew only when this changes.
    struct Shown
    {
        QStringList queued;
        QStringList list;
        QStringList picked;
        qsizetype queuedMore = 0;
        qsizetype listMore = 0;
        QString listName;
        QString chosen;
        bool picking = false;
        bool failed = false;
        bool fillsIn = false;
        bool files = false;
        bool offline = false;
        bool goesOn = true;
        bool repeats = false;
        bool live = false;
        friend bool operator==(const Shown&, const Shown&) = default;
    };

    void refresh();
    void fitWidth();
    void addHead(const QString& title, const QList<QWidget*>& actions = {});
    void addWords(QWidget* words, Qt::Alignment alignment = {});
    void addSongs(core::Queue::Part part, qsizetype most);
    /// A part the listener chose: its head, the first songs, and a way to the others.
    void addChosen(core::Queue::Part part, const QString& title, qsizetype& most);
    void addRepeats();
    void addLive();
    void showCover();
    void addPicks(const Shown& shown);
    void addShare();
    [[nodiscard]] QToolButton* tuneButton();

    Music m_music;
    Place m_place;
    Cover* m_cover;
    PicksMenu* m_menu;
    QScrollArea* m_body = nullptr;
    QVBoxLayout* m_bodyColumn = nullptr;
    QVBoxLayout* m_column;
    Shown m_shown;
    qsizetype m_queuedRows;
    qsizetype m_listRows;
};

} // namespace olivia::ui
