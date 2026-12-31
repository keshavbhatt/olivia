#pragma once

#include "ui/music.h"

#include <QMenu>
#include <QObject>

class QSystemTrayIcon;

namespace olivia::ui {

/// Olivia by the clock: a click brings the window, and the menu drives what plays.
class Tray : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Tray)

public:
    explicit Tray(const Music& music, QObject* parent = nullptr);
    ~Tray() override;

    /// Whether this desktop has a place for it.
    [[nodiscard]] static bool isThere();
    [[nodiscard]] QMenu& menu() { return m_menu; }
    /// Whether there is a window to hide.
    void setWindowShown(bool shown);

Q_SIGNALS:
    void clicked();
    void openAsked();
    void hideAsked();
    void smallPlayerAsked();

private:
    void fill();
    void refresh();

    Music m_music;
    QMenu m_menu;
    QSystemTrayIcon* m_icon;
    QAction* m_song = nullptr;
    QAction* m_play = nullptr;
    QAction* m_next = nullptr;
    QAction* m_previous = nullptr;
    QAction* m_like = nullptr;
    QAction* m_hide = nullptr;
};

} // namespace olivia::ui
