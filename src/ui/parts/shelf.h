#pragma once

#include "core/music/page.h"
#include "ui/music.h"

#include <QWidget>

class QPushButton;
class QVBoxLayout;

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

    void setAllShown(bool shown);
    void setAllText(const QString& text);

Q_SIGNALS:
    void allClicked();

private:
    QPushButton* m_all;
};

/// One row of cards under their heading; "Show all" unfolds the rest in place.
class CardShelf : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(CardShelf)

public:
    CardShelf(const Music& music, const core::Shelf& shelf, QWidget* parent = nullptr);
    ~CardShelf() override;

private:
    bool m_open = false;
};

/// The column of a page that scrolls. What it holds stands in line with the page's title, song
/// lists reach out by the padding of their rows.
[[nodiscard]] QVBoxLayout* pageColumn(QWidget* page);
void addInLine(QVBoxLayout* column, QWidget* part);

} // namespace olivia::ui
