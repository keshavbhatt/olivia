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

class MarkEngine : public QIconEngine
{
public:
    void paint(QPainter* painter, const QRect& rect, QIcon::Mode /*mode*/, QIcon::State /*state*/) override
    {
        const int side = tk::ui::size::icon();
        const QPointF at(rect.x() + ((rect.width() - side) / 2.0) + tk::ui::scaled(kRailShift),
                         rect.y() + ((rect.height() - side) / 2.0));
        painter->drawPixmap(at, tk::ui::icons::pixmap(u"headphones"_s, tk::ui::tokens().accent, side,
                                                      painter->device()->devicePixelRatioF()));
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        QPixmap picture(size);
        picture.fill(Qt::transparent);
        QPainter painter(&picture);
        paint(&painter, QRect(QPoint(), size), mode, state);
        return picture;
    }

    [[nodiscard]] QIconEngine* clone() const override { return new MarkEngine; }
};

} // namespace

QIcon appMark()
{
    return QIcon(new MarkEngine);
}

} // namespace olivia::ui
