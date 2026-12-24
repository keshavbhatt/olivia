#pragma once

#include "core/music/page.h"
#include "ui/music.h"
#include "ui/shell/backdrop.h"

#include <QWidget>

#include <optional>

class QStackedWidget;

namespace tk::ui {
class Rail;
}

namespace olivia::ui {

class InfoSheets;
class Look;
class PlayerBar;
class QueueColumn;
class TopBar;

/// The window: the rail of places at the left, the open place beside it, and the player bar
/// under both. What plays gives the window its colours.
class MainWindow : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MainWindow)

public:
    enum Place
    {
        Home,
        Browse,
        Liked,
        Playlists,
        AlbumsAndArtists,
        Offline,
        YourFiles,
        Recap,
    };
    static constexpr int kPlaces = Recap + 1;

    MainWindow(const Music& music, Look& look, QWidget* parent = nullptr);
    ~MainWindow() override;

    void openPlace(int place);
    [[nodiscard]] int place() const;
    /// Opens what is found for these words.
    void search(const QString& words);
    /// Opens the page of an album, an artist or a playlist.
    void openPage(const core::Card& card);
    /// To the page before this one; does nothing on a place of the rail.
    void goBack();
    void setEngineReady(bool ready);
    [[nodiscard]] InfoSheets& info() const { return *m_info; }
    /// In front of the other windows, out of the taskbar if it was there.
    void bringForward();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    [[nodiscard]] QWidget* makeLiked();
    [[nodiscard]] QWidget* makePlace(int place);
    void addVisit(QWidget* page);
    void onPageChanged();
    void placeQueue();

    Music m_music;
    Look& m_look;
    Backdrop m_backdrop;
    int m_lastPlace = Home;
    /// The pages opened since the place in the rail, the one in sight last.
    QList<QWidget*> m_trail;
    tk::ui::Rail* m_rail;
    QStackedWidget* m_pages;
    PlayerBar* m_bar;
    InfoSheets* m_info;
    TopBar* m_top;
    QueueColumn* m_queue;
    /// What the listener last chose; unset, a wide window shows it and a narrow one does not.
    std::optional<bool> m_queueWanted;
};

} // namespace olivia::ui
