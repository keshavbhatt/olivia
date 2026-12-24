#pragma once

#include "core/music/page.h"
#include "services/catalogue/links.h"
#include "services/engine/engine.h"
#include "ui/music.h"
#include "ui/pages/browse_page.h"
#include "ui/shell/backdrop.h"

#include <QElapsedTimer>
#include <QWidget>

#include <memory>
#include <optional>

class QStackedWidget;

namespace tk::ui {
class Rail;
}

namespace olivia::ui {

class HomePage;
class FullVisualizer;
class InfoSheets;
class Look;
class NowPlaying;
class PlayerBar;
class QueueColumn;
class SmallPlayer;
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
    void openBrowse(BrowsePage::Tab tab);
    /// To the page before this one; does nothing on a place of the rail.
    void goBack();
    /// The song or the page behind a link.
    void openLink(const services::Link& link);
    /// With a place by the clock, closing the small player does not leave this window behind.
    void setTrayThere(bool there) { m_trayThere = there; }
    /// The small player in place of this window.
    void openSmallPlayer();
    [[nodiscard]] SmallPlayer* smallPlayer() const { return m_small.get(); }
    [[nodiscard]] bool isNowPlayingOpen() const;
    void setNowPlayingOpen(bool open);
    /// The visualizer over the whole screen, or back to the window as it was.
    void setFullScreen(bool full);
    void setEngine(const services::Engine::Status& engine);
    [[nodiscard]] InfoSheets& info() const { return *m_info; }
    /// In front of the other windows, out of the taskbar if it was there.
    void bringForward();

Q_SIGNALS:
    /// Look for the playback engine, or a newer one, now.
    void engineWanted();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

private:
    void followDisk();
    [[nodiscard]] QWidget* makeLiked();
    [[nodiscard]] QWidget* makePlace(int place);
    void addVisit(QWidget* page);
    void openOwn(qint64 id);
    /// Out of the trail; what it showed is no more.
    void drop(QWidget* page);
    void onPageChanged();
    void placeQueue();
    void onQueueButton();
    void onLyricsButton();
    void showParts();
    /// The cover of what plays, for the grounds and the colours.
    void takeCover();

    Music m_music;
    Look& m_look;
    Backdrop m_backdrop;
    int m_lastPlace = Home;
    /// The pages opened since the place in the rail, the one in sight last.
    QList<QWidget*> m_trail;
    tk::ui::Rail* m_rail;
    QStackedWidget* m_pages;
    HomePage* m_home;
    BrowsePage* m_browse;
    /// The rail, the open page and the queue.
    QWidget* m_shell;
    NowPlaying* m_now;
    FullVisualizer* m_full;
    Qt::WindowStates m_before;
    PlayerBar* m_bar;
    InfoSheets* m_info;
    TopBar* m_top;
    QueueColumn* m_queue;
    std::unique_ptr<SmallPlayer> m_small;
    bool m_engineReady = false;
    bool m_trayThere = false;
    /// What the listener last chose; unset, a wide window shows it and a narrow one does not.
    std::optional<bool> m_queueWanted;
    QElapsedTimer m_notWritten;
};

} // namespace olivia::ui
