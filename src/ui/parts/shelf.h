#pragma once

#include "core/music/page.h"
#include "ui/music.h"

#include <QWidget>

#include <functional>

class QMenu;
class QPushButton;
class QVBoxLayout;

namespace tk::ui {
class ElidedLabel;
}

namespace olivia::ui {

class CardGrid;

/// A heading, and "Show all" beside it when there is more than what stands under it.
class ShelfHead : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ShelfHead)

public:
    explicit ShelfHead(const QString& title, QWidget* parent = nullptr);
    ~ShelfHead() override;

    void setTitle(const QString& title);
    void setAllShown(bool shown);
    void setAllText(const QString& text);

Q_SIGNALS:
    void allClicked();

private:
    tk::ui::ElidedLabel* m_title;
    QPushButton* m_all;
};

/// One row of cards under their heading; "Show all" opens a page with the rest. While they are
/// on their way, grey shapes keep their place.
class CardShelf : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(CardShelf)

public:
    explicit CardShelf(const Music& music, const core::Shelf& shelf = {}, QWidget* parent = nullptr);
    ~CardShelf() override;

    /// Without cards the whole shelf is gone, unless they are awaited.
    void setShelf(const core::Shelf& shelf, bool awaited = false);
    /// Somewhere else for "Show all" to lead.
    void setAll(std::function<void()> showAll) { m_showAll = std::move(showAll); }

    /// What the menu of each card holds.
    void setMenu(const std::function<void(QMenu*, const core::Card&)>& fill);

private:
    core::Shelf m_shelf;
    std::function<void()> m_showAll;
    ShelfHead* m_head;
    CardGrid* m_grid;
    QWidget* m_ghosts;
};

/// The column of a page that scrolls. What it holds stands in line with the page's title, song
/// lists reach out by the padding of their rows.
[[nodiscard]] QVBoxLayout* pageColumn(QWidget* page);
void addInLine(QVBoxLayout* column, QWidget* part);

} // namespace olivia::ui
