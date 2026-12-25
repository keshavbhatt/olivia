#include "ui/parts/app_mark.h"

#include "tk/ui/icons.h"
#include "tk/ui/style.h"

#include <QIconEngine>
#include <QPainter>
#include <QPixmap>
#include <QPointF>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

/// The rail moves a picture this far to the left, for the air pictures have; the glyph goes back
/// in line with the places under it.
constexpr int kRailShift = 2;
constexpr int kDisc = 13;
/// A starred tile is a little smaller, so the star can stand over its corner.
constexpr double kTileShare = 0.93;
constexpr double kDiscShare = 0.38;

/// The star's gold, and the dark of the icon on it: the same in every theme and on every record.
constexpr QColor kGold(0xFF, 0xD4, 0x4A);
constexpr QColor kOnGold(0x33, 0x20, 0x5F);
/// Of the disc the star is on.
constexpr double kStarShare = 0.66;

/// `box` is the disc; the star is in its middle.
void drawStar(QPainter& painter, const QRectF& box)
{
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(kGold);
    painter.drawEllipse(box);
    const double side = box.width() * kStarShare;
    const QPointF at = box.center() - QPointF(side / 2, side / 2);
    painter.drawPixmap(at, tk::ui::icons::pixmap(u"star-solid"_s, kOnGold, qRound(side),
                                                 painter.device()->devicePixelRatioF()));
}

/// Icons that are drawn when they are shown.
class DrawnEngine : public QIconEngine
{
public:
    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap picture(size);
        picture.fill(Qt::transparent);
        QPainter painter(&picture);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return picture;
    }
};

class MarkEngine : public DrawnEngine
{
public:
    explicit MarkEngine(bool star)
        : m_star(star)
    {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode /*mode*/, QIcon::State /*state*/) override
    {
        const int side = tk::ui::size::icon();
        const QPointF at(rect.x() + ((rect.width() - side) / 2.0) + tk::ui::scaled(kRailShift),
                         rect.y() + ((rect.height() - side) / 2.0));
        painter->drawPixmap(at, tk::ui::icons::pixmap(u"headphones"_s, tk::ui::tokens().accent, side,
                                                      painter->device()->devicePixelRatioF()));
        if (m_star) {
            // At the corner of the glyph, as the room around it would leave the star on its own.
            const double disc = tk::ui::scaled(kDisc);
            const QPointF corner = at + QPointF(side, side) - QPointF(disc, disc) / 2;
            drawStar(*painter, QRectF(corner, QSizeF(disc, disc)));
        }
    }

    [[nodiscard]] QIconEngine* clone() const override { return new MarkEngine(m_star); }

private:
    bool m_star;
};

class StarredEngine : public DrawnEngine
{
public:
    void paint(QPainter* painter, const QRect& rect, QIcon::Mode /*mode*/, QIcon::State /*state*/) override
    {
        const QSizeF tile = QSizeF(rect.size()) * kTileShare;
        picture().paint(painter, QRectF(rect.topLeft(), tile).toAlignedRect());
        const QSizeF disc = QSizeF(rect.size()) * kDiscShare;
        const QRectF whole(rect);
        drawStar(*painter, QRectF(whole.bottomRight() - QPointF(disc.width(), disc.height()), disc));
    }

    [[nodiscard]] QIconEngine* clone() const override { return new StarredEngine; }

private:
    static QIcon picture() { return QIcon(u":/olivia/olivia.svg"_s); }
};

} // namespace

QIcon appMark(bool star)
{
    return QIcon(new MarkEngine(star));
}

QIcon appPicture(bool star)
{
    return star ? QIcon(new StarredEngine) : QIcon(u":/olivia/olivia.svg"_s);
}

QIcon windowPicture()
{
    // Drawn ahead: a desktop that is handed the icon takes only the sizes it is told of.
    const QIcon picture = appPicture(false);
    QIcon icon;
    for (const int side : {16, 24, 32, 48, 64, 128, 256}) {
        icon.addPixmap(picture.pixmap(QSize(side, side), 1.0));
    }
    return icon;
}

} // namespace olivia::ui
