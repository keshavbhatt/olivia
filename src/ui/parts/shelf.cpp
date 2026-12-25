#include "ui/parts/shelf.h"

#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/places.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

/// Cards that are not there yet, as tall as they will be.
class Ghosts : public QWidget
{
public:
    explicit Ghosts(const Music& music)
        : m_like(new CardTile(music, {.title = u"."_s, .line = u"."_s}, this))
    {
        m_like->hide();
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }

    [[nodiscard]] QSize sizeHint() const override { return {0, m_like->heightAt(cardColumns(width()).side)}; }
    [[nodiscard]] QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        updateGeometry();
    }
    void paintEvent(QPaintEvent* /*event*/) override
    {
        using namespace tk::ui;
        constexpr double kFirstLine = .8;
        constexpr double kSecondLine = .55;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(tokens().fill);
        const auto [count, side, gap] = cardColumns(width());
        const int line = scaled(12);
        for (int i = 0; i < count; ++i) {
            const int x = i * (side + gap);
            const qreal corner = radius::control;
            p.drawRoundedRect(QRectF(x, 0, side, side), corner, corner);
            const int first = side + scaled(12);
            p.drawRoundedRect(QRectF(x, first, side * kFirstLine, line), line / 2.0, line / 2.0);
            p.drawRoundedRect(QRectF(x, first + line + gap::related(), side * kSecondLine, line), line / 2.0,
                              line / 2.0);
        }
    }

private:
    CardTile* m_like;
};

} // namespace

ShelfHead::ShelfHead(const QString& title, QWidget* parent)
    : QWidget(parent)
    , m_title(new tk::ui::ElidedLabel(title))
    , m_all(tk::ui::button(tr("Show all"), tk::ui::Kind::Link))
{
    using namespace tk::ui;
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::items());
    setRole(m_title, Role::Heading);
    row->addWidget(m_title, 1);
    row->addWidget(m_all);
    m_all->setAccessibleDescription(title);
    m_all->hide();
    connect(m_all, &QPushButton::clicked, this, &ShelfHead::allClicked);
}

ShelfHead::~ShelfHead() = default;

void ShelfHead::setTitle(const QString& title)
{
    m_title->setText(title);
    m_all->setAccessibleDescription(title);
}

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
    , m_showAll([this, &places = music.places] { places.showAll(m_shelf); })
    , m_head(new ShelfHead(shelf.title))
    , m_grid(new CardGrid(music, {}, CardGrid::Rows::One))
    , m_ghosts(new Ghosts(music))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    column->addWidget(m_head);
    column->addWidget(m_grid);
    column->addWidget(m_ghosts);
    connect(m_grid, &CardGrid::arranged, m_head, [this] { m_head->setAllShown(m_grid->isCut()); });
    connect(m_head, &ShelfHead::allClicked, this, [this] { m_showAll(); });
    setShelf(shelf);
}

CardShelf::~CardShelf() = default;

void CardShelf::setMenu(const std::function<void(QMenu*, const core::Card&)>& fill)
{
    m_grid->setMenu(fill);
}

void CardShelf::setShelf(const core::Shelf& shelf, bool awaited)
{
    m_shelf = shelf;
    const bool some = !shelf.cards.isEmpty();
    m_head->setTitle(shelf.title);
    m_grid->setCards(shelf.cards);
    m_grid->setVisible(some);
    m_ghosts->setVisible(!some && awaited);
    // Without a parent it would open as a window of its own; it shows with its page then.
    if (parentWidget() != nullptr || !(some || awaited)) {
        setVisible(some || awaited);
    }
}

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
