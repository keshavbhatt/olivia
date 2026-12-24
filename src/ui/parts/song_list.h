#pragma once

#include "core/music/song.h"
#include "ui/music.h"

#include <QWidget>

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

Q_SIGNALS:
    void songClicked(int index);

private:
    void showPlaying();
    [[nodiscard]] QWidget* makeRow(int index);

    Music m_music;
    Look m_look;
    bool m_addShown = false;
    QList<core::Song> m_songs;
    tk::ui::LongList* m_list;
};

} // namespace olivia::ui
