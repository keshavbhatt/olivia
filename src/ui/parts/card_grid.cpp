#include "ui/parts/card_grid.h"

#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/places.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/play_button.h"

#include <QAbstractButton>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Kind;

namespace {

constexpr int kSide = 160;
constexpr int kWidest = 190;
constexpr int kGap = 20;
constexpr int kLeast = 4;
constexpr int kMost = 7;
constexpr int kNarrow = 500;
constexpr int kInNarrow = 3;
constexpr int kUnderCover = 10;
constexpr int kOnCover = 8;
constexpr int kMoreDisc = 32;

QList<QUrl> coversOf(const QList<core::Song>& songs)
{
    QList<QUrl> covers;
    for (const core::Song& song : songs) {
        if (!song.cover.isEmpty() && !covers.contains(song.cover)) {
            covers.append(song.cover);
        }
    }
    return covers;
}

} // namespace

/// Three dots on a dark disc, which can be read on any picture.
class MoreDisc : public QAbstractButton
{
public:
    using QAbstractButton::QAbstractButton;

    [[nodiscard]] QSize sizeHint() const override
    {
        return {tk::ui::scaled(kMoreDisc), tk::ui::scaled(kMoreDisc)};
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const tk::ui::Tokens& t = tk::ui::tokens();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(isDown() || underMouse() ? tk::ui::mix(t.text, t.bg, isDown() ? 0.24 : 0.12) : t.text);
        p.drawEllipse(rect());
        const int side = tk::ui::size::icon();
        p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                     tk::ui::icons::pixmap(u"ellipsis"_s, t.bg, side, devicePixelRatioF()));
    }
};

CardColumns cardColumns(int width)
{
    const int gap = tk::ui::scaled(kGap);
    const int count = width < tk::ui::scaled(kNarrow)
                          ? kInNarrow
                          : std::clamp(width / tk::ui::scaled(kWidest), kLeast, kMost);
    return {.count = count, .side = std::max(1, (width - (gap * (count - 1))) / count), .gap = gap};
}

CardTile::CardTile(const Music& music, const core::Card& card, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_card(card)
    , m_cover(new Cover(music.covers, kSide, this))
    , m_play(new PlayButton(this))
    , m_title(new tk::ui::ElidedLabel(card.title, this))
    , m_line(new tk::ui::ElidedLabel(card.kind == Kind::Artist && !card.lineShown ? tr("Artist") : card.line,
                                     this))
{
    using namespace tk::ui;
    setFocusPolicy(Qt::TabFocus);
    setCursor(Qt::PointingHandCursor);
    setAccessibleName((card.song ? tr("Play %1") : tr("Open %1")).arg(card.title));
    m_cover->setRound(card.kind == Kind::Artist);
    if (card.kind == Kind::Folder) {
        m_cover->setStandIn(u"folder"_s);
    } else if (card.kind == Kind::Own) {
        m_cover->setStandIn(u"list-music"_s);
    }
    setRole(m_title, Role::BodyStrong);
    setRole(m_line, Role::Small);
    setTone(m_line, Tone::Muted);
    if (card.kind == Kind::Artist) {
        m_title->setAlignment(Qt::AlignCenter);
        m_line->setAlignment(Qt::AlignCenter);
    }
    m_play->setCursor(Qt::ArrowCursor);
    m_play->setFocusPolicy(Qt::NoFocus);
    m_play->setAccessibleName(tr("Play %1").arg(card.title));
    m_play->setToolTip(tk::ui::plainTip(m_play->accessibleName()));
    m_play->setPops(true);
    m_play->hide();
    connect(m_play, &QAbstractButton::clicked, this, [this] { playCard(m_music, m_card, this); });
}

CardTile::~CardTile() = default;

void CardTile::setMenu(CardMenu fill)
{
    m_fill = std::move(fill);
    m_more = new MoreDisc(this);
    m_more->setObjectName(u"moreForCard"_s);
    m_more->setProperty("floating", true);
    m_more->setCursor(Qt::ArrowCursor);
    m_more->setFocusPolicy(Qt::TabFocus);
    m_more->setAccessibleName(tr("More for %1").arg(m_card.title));
    m_more->setToolTip(tk::ui::plainTip(m_more->accessibleName()));
    m_more->hide();
    connect(m_more, &QAbstractButton::clicked, this, &CardTile::openMenu);
}

void CardTile::openMenu()
{
    auto* menu = new QMenu(this);
    menu->setObjectName(u"cardMenu"_s);
    m_fill(menu, m_card);
    m_menuOpen = true;
    showButtons();
    connect(menu, &QMenu::aboutToHide, this, [this, menu] {
        menu->deleteLater();
        m_menuOpen = false;
        showButtons();
    });
    tk::ui::popUnder(menu, m_more);
}

void CardTile::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_fill) {
        openMenu();
    } else {
        QWidget::contextMenuEvent(event);
    }
}

int CardTile::heightAt(int width) const
{
    return width + tk::ui::scaled(kUnderCover) + m_title->sizeHint().height() + tk::ui::gap::tight() +
           m_line->sizeHint().height();
}

QSize CardTile::sizeHint() const
{
    const int side = tk::ui::scaled(kSide);
    return {side, heightAt(side)};
}

void CardTile::resizeEvent(QResizeEvent* event)
{
    using tk::ui::scaled;
    QWidget::resizeEvent(event);
    m_cover->setSide(width());
    const int title = width() + scaled(kUnderCover);
    m_title->setGeometry(0, title, width(), m_title->sizeHint().height());
    m_line->setGeometry(0, m_title->geometry().bottom() + 1 + tk::ui::gap::tight(), width(),
                        m_line->sizeHint().height());
    const QSize play = m_play->sizeHint();
    const int in = scaled(kOnCover);
    m_play->setGeometry(QRect(QPoint(width() - in - play.width(), width() - in - play.height()), play));
    if (m_more != nullptr) {
        const QSize more = m_more->sizeHint();
        m_more->setGeometry(QRect(QPoint(width() - in - more.width(), in), more));
    }
}

void CardTile::paintEvent(QPaintEvent* event)
{
    QWidget::paintEvent(event);
    if (!std::exchange(m_seen, true)) {
        if (m_card.songs.isEmpty() || m_card.picture.isLocalFile()) {
            m_cover->setCover(m_card.picture);
        } else {
            m_cover->setCovers(coversOf(m_card.songs));
        }
    }
}

void CardTile::showButtons()
{
    const bool playable =
        (m_card.kind != Kind::Folder && m_card.kind != Kind::Own) || !m_card.songs.isEmpty();
    m_play->setVisible(playable && underMouse());
    m_play->raise();
    if (m_more != nullptr) {
        m_more->setVisible(underMouse() || m_menuOpen);
        m_more->raise();
    }
}

void CardTile::enterEvent(QEnterEvent* event)
{
    QWidget::enterEvent(event);
    showButtons();
}

void CardTile::leaveEvent(QEvent* event)
{
    QWidget::leaveEvent(event);
    showButtons();
}

void CardTile::open()
{
    if (m_card.song) {
        playCard(m_music, m_card, this);
    } else {
        m_music.places.open(m_card);
    }
}

void CardTile::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        open();
    }
}

void CardTile::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        open();
    } else {
        QWidget::keyPressEvent(event);
    }
}

CardGrid::CardGrid(const Music& music, const QList<core::Card>& cards, Rows rows, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_rows(rows)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setCards(cards);
}

CardGrid::~CardGrid() = default;

CardTile* CardGrid::makeTile(const core::Card& card)
{
    auto* tile = new CardTile(m_music, card, this);
    if (m_fill) {
        tile->setMenu(m_fill);
    }
    return tile;
}

void CardGrid::setMenu(const CardMenu& fill)
{
    m_fill = fill;
    for (CardTile* tile : std::as_const(m_tiles)) {
        tile->setMenu(fill);
    }
}

void CardGrid::setCards(const QList<core::Card>& cards)
{
    const qsizetype kept = std::min(m_tiles.size(), cards.size());
    for (qsizetype i = 0; i < kept; ++i) {
        if (m_tiles.at(i)->card() != cards.at(i)) {
            m_tiles.at(i)->deleteLater();
            m_tiles.at(i)->hide();
            m_tiles[i] = makeTile(cards.at(i));
        }
    }
    while (m_tiles.size() > cards.size()) {
        CardTile* gone = m_tiles.takeLast();
        gone->hide();
        gone->deleteLater();
    }
    for (qsizetype i = kept; i < cards.size(); ++i) {
        m_tiles.append(makeTile(cards.at(i)));
    }
    arrange();
}

void CardGrid::setRows(Rows rows)
{
    m_rows = rows;
    arrange();
}

bool CardGrid::isCut() const
{
    return m_rows == Rows::One && m_tiles.size() > cardColumns(width()).count;
}

void CardGrid::arrange()
{
    const auto [count, side, gap] = cardColumns(width());
    int bottom = 0;
    for (qsizetype i = 0; i < m_tiles.size(); ++i) {
        CardTile* tile = m_tiles.at(i);
        const bool shown = m_rows == Rows::All || i < count;
        if (shown) {
            const int height = tile->heightAt(side);
            const int row = static_cast<int>(i) / count;
            const int column = static_cast<int>(i) % count;
            const int x = column * (side + gap);
            tile->setGeometry(layoutDirection() == Qt::RightToLeft ? width() - x - side : x,
                              row * (height + gap), side, height);
            bottom = tile->geometry().bottom() + 1;
        }
        tile->setVisible(shown);
    }
    if (bottom != m_height) {
        m_height = bottom;
        updateGeometry();
    }
    Q_EMIT arranged();
}

QSize CardGrid::sizeHint() const
{
    return {tk::ui::scaled(kSide) * kLeast, m_height};
}

QSize CardGrid::minimumSizeHint() const
{
    return {0, m_height};
}

void CardGrid::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width()) {
        arrange();
    }
}

void CardGrid::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::FontChange) {
        QMetaObject::invokeMethod(this, &CardGrid::arrange, Qt::QueuedConnection);
    }
}

} // namespace olivia::ui
