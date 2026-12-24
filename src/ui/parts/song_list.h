#pragma once

#include "core/music/song.h"
#include "ui/music.h"

#include <QTimer>
#include <QWidget>

#include <functional>
#include <utility>

namespace tk::ui {
class LongList;
}

namespace olivia::ui {

class SongRow;

/// Songs in rows, of any number, with the heart and the menu of each. The one that plays is
/// marked. It belongs into an area that scrolls.
class SongList : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SongList)

public:
    enum class Look
    {
        Covers,
        /// For an album, whose songs share their cover.
        Numbers,
        /// For a chart.
        Ranks,
    };

    explicit SongList(const Music& music, Look look = Look::Covers, QWidget* parent = nullptr);
    ~SongList() override;

    void setSongs(const QList<core::Song>& songs);
    void addSongs(const QList<core::Song>& songs);
    [[nodiscard]] const QList<core::Song>& songs() const { return m_songs; }
    /// Puts "Add to the queue" on every row.
    void setAddShown(bool shown) { m_addShown = shown; }
    /// For a playlist of the listener's own: a handle on every row, and a way out in its menu.
    void setOwn(bool own) { m_own = own; }
    /// Offers each song with a button that says Add, for `add`.
    void setOffer(std::function<void(const core::Song&)> add) { m_offer = std::move(add); }

    /// Words for under the titles, by the songs' ids, instead of the artists.
    void setLines(const QHash<QString, QString>& lines) { m_lines = lines; }
    /// Says on the row which songs could not be kept offline, with a way to try again.
    void setTroubleShown(bool shown) { m_troubleShown = shown; }

Q_SIGNALS:
    void songClicked(int index);
    /// The song at `from` is to stand at `to`.
    void moved(int from, int to);
    void removeAsked(int index);

protected:
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void showPlaying();
    [[nodiscard]] QWidget* makeRow(int index);
    void addGrip(SongRow* row, int index);
    void hold(int index);
    void drop(bool take);
    void placeLine();
    void scrollAlong();

    Music m_music;
    Look m_look;
    bool m_addShown = false;
    bool m_own = false;
    bool m_troubleShown = false;
    std::function<void(const core::Song&)> m_offer;
    QHash<QString, QString> m_lines;
    QList<core::Song> m_songs;
    tk::ui::LongList* m_list;
    /// Where the row that is held would go.
    QWidget* m_line;
    int m_held = -1;
    int m_gap = -1;
    QTimer m_along;
};

} // namespace olivia::ui
