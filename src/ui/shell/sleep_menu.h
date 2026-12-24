#pragma once

#include "tk/ui/overlays.h"

#include <QWidget>

class QPushButton;
class QSpinBox;
class QToolButton;

namespace olivia::services {
class SleepTimer;
}

namespace olivia::ui {

/// The sleep timer in the bar: a button, and the time that is left while it runs. Its menu starts
/// it, adds time and turns it off.
class SleepButton : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SleepButton)

public:
    explicit SleepButton(services::SleepTimer& timer, QWidget* parent = nullptr);
    ~SleepButton() override;

    [[nodiscard]] bool isRunning() const;
    /// Opens the menu over `button`, or over this one.
    void openMenu(QWidget* button = nullptr);

Q_SIGNALS:
    /// Started or stopped: it takes more room while it runs.
    void turned();

private:
    void refresh();

    services::SleepTimer& m_timer;
    QToolButton* m_idle;
    QPushButton* m_running;
    bool m_wasRunning = false;
};

/// Any other time for the sleep timer.
class SleepSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SleepSheet)

public:
    explicit SleepSheet(services::SleepTimer& timer, QWidget* parent = nullptr);
    ~SleepSheet() override;

private:
    QSpinBox* m_minutes;
};

} // namespace olivia::ui
