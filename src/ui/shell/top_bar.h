#pragma once

#include <QWidget>

class QMenu;

namespace olivia::ui {

/// The row over the open place, with the main menu at its end.
class TopBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TopBar)

public:
    explicit TopBar(QWidget* parent = nullptr);
    ~TopBar() override;

    /// For the window to fill.
    [[nodiscard]] QMenu* menu() const { return m_menu; }

    [[nodiscard]] QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QMenu* m_menu;
};

} // namespace olivia::ui
