#pragma once

#include "core/music/song.h"
#include "platform/media_controls.h"
#include "platform/notifier.h"
#include "ui/music.h"

#include <QElapsedTimer>
#include <QEvent>
#include <QObject>

#include <memory>

class QTimer;

namespace olivia::ui {
class MainWindow;
class Tray;
} // namespace olivia::ui

namespace olivia::app {

/// Olivia among the other parts of the desktop: the media keys and the sound menu, a message when
/// the song changes, the place by the clock, and what closing the window means.
class Desktop : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Desktop)

public:
    /// The covers it hands to the desktop are files in `folder`.
    Desktop(const ui::Music& music, ui::MainWindow& window, QString folder, QObject* parent = nullptr);
    ~Desktop() override;

    [[nodiscard]] platform::MediaControls& controls() { return m_controls; }
    /// Null on a desktop without a place for it.
    [[nodiscard]] ui::Tray* tray() const { return m_tray.get(); }

    /// A click on the icon by the clock: hides the window in front, or brings it.
    void toggleWindow();

Q_SIGNALS:
    /// Something to open that the desktop handed over.
    void openAsked(const QString& address);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void connectControls();
    void onSong();
    void onPosition();
    void showState();
    void tell();
    void onButton(const QString& button);
    /// Whether the window may go while Olivia stays.
    [[nodiscard]] bool staysWithout() const;
    void leaveWindow();
    /// The small player, or the window when that is the one in sight.
    void hideWindow();
    void followWindow(const QWidget& window, QEvent::Type event);

    ui::Music m_music;
    ui::MainWindow& m_window;
    QString m_folder;
    platform::MediaControls m_controls;
    platform::Notifier m_notifier;
    std::unique_ptr<ui::Tray> m_tray;
    QTimer* m_telling;
    /// The small player was hidden from the tray, and comes back from it.
    bool m_hidSmall = false;
    /// Since one of the two windows was last in front.
    QElapsedTimer m_left;
    int m_track = 0;
    QString m_song;
    QString m_told;
    /// The song of the message that is shown.
    core::Song m_shown;
    QString m_picture;
    /// Where the song was, and for how long that is.
    std::chrono::milliseconds m_at{0};
    QElapsedTimer m_since;
    bool m_quits = false;
};

} // namespace olivia::app
