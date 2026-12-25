#pragma once

#include "core/music/song.h"

#include <QWidget>

class QHBoxLayout;

namespace olivia::services {
class Covers;
}

namespace tk::ui {
class ElidedLabel;
class NumberLabel;
} // namespace tk::ui

namespace olivia::ui {

/// A song in a list: its cover, title and artists, and in a wide list its album and length. The
/// whole row plays it.
class SongRow : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SongRow)

public:
    enum class Look
    {
        Wide,     ///< with the album and the length
        Narrow,   ///< in the queue
        Numbered, ///< in an album: its number stands for the cover
        Ranked,   ///< as Wide, with its number before the cover
    };

    SongRow(services::Covers& covers, const core::Song& song, Look look, int number = 0,
            QWidget* parent = nullptr);
    ~SongRow() override;

    [[nodiscard]] const core::Song& song() const { return m_song; }
    /// This song is the one that plays.
    void setCurrent(bool current);
    /// Adds a small button before the length, for the pointer and the keyboard.
    void addAction(QWidget* action);
    /// The same, but seen only while the pointer or the keyboard is on the row.
    void addQuietAction(QWidget* action);
    /// Something else than its artists under the title.
    void setLine(const QString& line);
    /// Why the song cannot be heard, in place of its artists.
    void setTrouble(const QString& trouble);
    /// The handle that moves the row, at its start.
    void addGrip(QWidget* grip);
    /// The song's menu, at the very end.
    void addMenu(QWidget* opener);

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

Q_SIGNALS:
    void clicked();
    /// The pointer came to rest on it.
    void hinted();

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void placeAlbum();
    void showQuiet();

    core::Song m_song;
    QHBoxLayout* m_actions;
    tk::ui::ElidedLabel* m_title;
    tk::ui::ElidedLabel* m_artists;
    tk::ui::ElidedLabel* m_album = nullptr;
    QWidget* m_quiet = nullptr;
    bool m_current = false;
    bool m_hover = false;
    bool m_pressed = false;
};

} // namespace olivia::ui
