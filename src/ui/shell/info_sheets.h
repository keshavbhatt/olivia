#pragma once

#include "ui/music.h"

#include <QKeySequence>
#include <QObject>

namespace tk::ui {
struct OtherApp;
}
class QMenu;

namespace olivia::ui {

/// The sheets that tell about Olivia, over one window: About, What's new, Report a problem,
/// Keyboard shortcuts and the other apps from Ktechpit.
class InfoSheets : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(InfoSheets)

public:
    InfoSheets(const Music& music, QWidget* window);
    ~InfoSheets() override;

    /// Their items in the main menu; the keys work without opening it.
    void fillMenu(QMenu* menu);

    void openAbout();
    void openWhatsNew();
    void openReport();
    void openShortcuts();
    void openMoreApps();

private:
    Music m_music;
    QWidget* m_window;
};

/// The key that opens the main menu.
[[nodiscard]] QKeySequence mainMenuKey();

} // namespace olivia::ui
