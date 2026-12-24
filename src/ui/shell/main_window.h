#pragma once

#include <QWidget>

class QStackedWidget;

namespace tk::ui {
class Rail;
}

namespace olivia::ui {

class InfoSheets;
class PlayerBar;

/// The window: the rail of places at the left, the open place beside it, and the player bar
/// under both.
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

    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    void openPlace(int place);
    [[nodiscard]] int place() const;
    [[nodiscard]] InfoSheets& info() const { return *m_info; }
    /// In front of the other windows, out of the taskbar if it was there.
    void bringForward();

private:
    tk::ui::Rail* m_rail;
    QStackedWidget* m_pages;
    PlayerBar* m_bar;
    InfoSheets* m_info;
};

} // namespace olivia::ui
