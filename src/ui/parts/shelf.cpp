#include "ui/parts/shelf.h"

#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/card_grid.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

ShelfHead::ShelfHead(const QString& title, QWidget* parent)
    : QWidget(parent)
    , m_all(tk::ui::button(tr("Show all"), tk::ui::Kind::Link))
{
    using namespace tk::ui;
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::items());
    auto* name = new ElidedLabel(title);
    setRole(name, Role::Heading);
    row->addWidget(name, 1);
    row->addWidget(m_all);
    m_all->setAccessibleDescription(title);
    m_all->hide();
    connect(m_all, &QPushButton::clicked, this, &ShelfHead::allClicked);
}

ShelfHead::~ShelfHead() = default;

void ShelfHead::setAllShown(bool shown)
{
    m_all->setVisible(shown);
}

void ShelfHead::setAllText(const QString& text)
{
    m_all->setText(text);
}

CardShelf::CardShelf(const Music& music, const core::Shelf& shelf, QWidget* parent)
    : QWidget(parent)
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    auto* head = new ShelfHead(shelf.title);
    auto* grid = new CardGrid(music, shelf.cards, CardGrid::Rows::One);
    column->addWidget(head);
    column->addWidget(grid);
    connect(grid, &CardGrid::arranged, head,
            [this, head, grid] { head->setAllShown(m_open || grid->isCut()); });
    connect(head, &ShelfHead::allClicked, grid, [this, head, grid] {
        m_open = !m_open;
        grid->setRows(m_open ? CardGrid::Rows::All : CardGrid::Rows::One);
        head->setAllText(m_open ? tr("Show fewer") : tr("Show all"));
    });
}

CardShelf::~CardShelf() = default;

QVBoxLayout* pageColumn(QWidget* page)
{
    using namespace tk::ui;
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(pad::page() - gap::related(), 0, 0, pad::page());
    column->setSpacing(gap::sections());
    return column;
}

void addInLine(QVBoxLayout* column, QWidget* part)
{
    auto* row = new QHBoxLayout;
    row->setContentsMargins(tk::ui::gap::related(), 0, tk::ui::gap::related(), 0);
    row->addWidget(part);
    column->addLayout(row);
}

} // namespace olivia::ui
