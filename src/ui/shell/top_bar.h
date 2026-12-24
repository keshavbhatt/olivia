#pragma once

#include "ui/music.h"

#include <QWidget>

class QMenu;
class QToolButton;

namespace olivia::ui {

class SearchBox;

/// The row over the open place: the way back, the search field, and the main menu at its end.
class TopBar : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(TopBar)

public:
    explicit TopBar(const Music& music, QWidget* parent = nullptr);
    ~TopBar() override;

    /// For the window to fill.
    [[nodiscard]] QMenu* menu() const { return m_menu; }

    [[nodiscard]] SearchBox& search() const { return *m_search; }
    /// Whether there is a place to go back to.
    void setBackShown(bool shown);

    [[nodiscard]] QSize sizeHint() const override;

Q_SIGNALS:
    void backClicked();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QMenu* m_menu;
    QToolButton* m_back;
    SearchBox* m_search;
};

} // namespace olivia::ui
