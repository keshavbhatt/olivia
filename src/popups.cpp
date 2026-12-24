// SPDX-License-Identifier: MIT
#include "internal.h"
#include "paint.h"
#include "tk/ui/style.h"

#include <QCursor>
#include <QEvent>
#include <QGuiApplication>
#include <QPainter>
#include <QPixmap>
#include <QPixmapCache>
#include <QVariant>
#include <QWidget>
#include <QWindow>
#include <qpa/qplatformwindow.h>
#include <qpa/qplatformwindow_p.h>

#include <array>
#include <cmath>
#include <numbers>

#ifdef KSTYLE_HAVE_XCB
#include <xcb/xcb.h>
#endif

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

constexpr char kShadowed[] = "kShadow";
constexpr char kPlacedAt[] = "kPlacedAt";
constexpr char kWaylandShadow[] = "kWaylandShadow";

struct Layer
{
    int drop;
    double sigma;
    double alpha;
};

std::array<Layer, 2> layersOf(paint::Lift lift, bool dark)
{
    if (lift == paint::Lift::Tip) {
        return {{{4, 7.0, 0.18}, {0, 1.0, 0.0}}};
    }
    return dark ? std::array<Layer, 2>{{{12, 18.0, 0.55}, {2, 3.0, 0.30}}}
                : std::array<Layer, 2>{{{10, 16.0, 0.18}, {2, 3.0, 0.08}}};
}

// How much of a blurred edge is left `distance` px outside it.
double falloff(double distance, double sigma)
{
    return 0.5 * std::erfc(distance / (sigma * std::numbers::sqrt2));
}

QPixmap renderShadow(const QSize& boxSize, qreal corner, paint::Lift lift, bool dark, qreal dpr)
{
    const QMargins m = paint::shadowMargins(lift);
    const QSize whole = boxSize.grownBy(m);
    QPixmap pixmap(whole * dpr);
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(Qt::NoBrush);
    const QColor base = dark || lift == paint::Lift::Tip ? QColor(0, 0, 0) : QColor(16, 24, 40);
    const QRectF box(m.left(), m.top(), boxSize.width(), boxSize.height());
    const int reach = std::max({m.left(), m.top(), m.right(), m.bottom()});
    for (const Layer& layer : layersOf(lift, dark)) {
        if (layer.alpha <= 0.0) {
            continue;
        }
        const QRectF cast = box.translated(0, layer.drop);
        for (int i = -layer.drop - 1; i < reach; ++i) {
            const double grow = i + 0.5;
            const QRectF ring = cast.adjusted(-grow, -grow, grow, grow);
            if (ring.width() <= 0 || ring.height() <= 0) {
                continue;
            }
            QColor c = base;
            c.setAlphaF(static_cast<float>(layer.alpha * falloff(grow, layer.sigma)));
            p.setPen(QPen(c, 1.0));
            const qreal r = std::max(0.0, corner + grow);
            p.drawRoundedRect(ring, r, r);
        }
    }
    return pixmap;
}

#ifdef KSTYLE_HAVE_XCB
bool x11Composited()
{
    const auto* x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    if (x11 == nullptr || x11->connection() == nullptr) {
        return false;
    }
    xcb_connection_t* connection = x11->connection();
    static xcb_atom_t owner = XCB_ATOM_NONE;
    if (owner == XCB_ATOM_NONE) {
        constexpr char kName[] = "_NET_WM_CM_S0";
        xcb_intern_atom_reply_t* atom =
            xcb_intern_atom_reply(connection, xcb_intern_atom(connection, 0, sizeof(kName) - 1, kName), nullptr);
        if (atom == nullptr) {
            return false;
        }
        owner = atom->atom;
        free(atom);
    }
    xcb_get_selection_owner_reply_t* reply =
        xcb_get_selection_owner_reply(connection, xcb_get_selection_owner(connection, owner), nullptr);
    if (reply == nullptr) {
        return false;
    }
    const bool composited = reply->owner != XCB_WINDOW_NONE;
    free(reply);
    return composited;
}
#endif

} // namespace

namespace paint {

QMargins shadowMargins(Lift lift)
{
    return lift == Lift::Tip ? QMargins(14, 10, 14, 18) : QMargins(28, 18, 28, 38);
}

void shadow(QPainter* painter, const QRectF& box, qreal corner, Lift lift)
{
    const QRect whole = box.toAlignedRect();
    if (whole.isEmpty()) {
        return;
    }
    const bool dark = isDark();
    const qreal dpr = painter->device()->devicePixelRatioF();
    const QString key = u"tk-shadow/%1x%2/%3/%4/%5/%6"_s.arg(whole.width())
                            .arg(whole.height())
                            .arg(corner)
                            .arg(static_cast<int>(lift))
                            .arg(dark ? 1 : 0)
                            .arg(dpr);
    QPixmap pixmap;
    if (!QPixmapCache::find(key, &pixmap)) {
        pixmap = renderShadow(whole.size(), corner, lift, dark, dpr);
        QPixmapCache::insert(key, pixmap);
    }
    const QMargins m = shadowMargins(lift);
    painter->drawPixmap(whole.topLeft() - QPoint(m.left(), m.top()), pixmap);
}

} // namespace paint

namespace internal {

bool translucentPopups()
{
    if (const std::optional<bool> asked = config().popupShadows; asked.has_value()) {
        return *asked;
    }
    const QString platform = QGuiApplication::platformName();
    if (platform == u"xcb") {
#ifdef KSTYLE_HAVE_XCB
        return x11Composited();
#else
        return false;
#endif
    }
    // Every window is composited on these; anywhere else a see-through window may come out black.
    return platform.startsWith(u"wayland") || platform == u"windows" || platform == u"cocoa" ||
           platform == u"offscreen" || platform == u"minimal";
}

bool liftPopup(QWidget* popup)
{
    const QVariant decided = popup->property(kShadowed);
    if (decided.isValid()) {
        return decided.toBool();
    }
    const bool lifted = translucentPopups();
    popup->setProperty(kShadowed, lifted);
    if (lifted) {
        popup->setAttribute(Qt::WA_TranslucentBackground);
        popup->setWindowFlag(Qt::NoDropShadowWindowHint);
    }
    return lifted;
}

bool isLifted(const QWidget* popup)
{
    return popup != nullptr && popup->property(kShadowed).toBool();
}

QMargins popupMargins(const QWidget* popup, paint::Lift lift)
{
    return isLifted(popup) ? paint::shadowMargins(lift) : QMargins();
}

void shadowOnWayland(QWidget* popup, const QMargins& shadow)
{
#if QT_CONFIG(wayland)
    QWindow* window = popup->windowHandle();
    if (shadow.isNull() || window == nullptr || window->handle() == nullptr ||
        !QGuiApplication::platformName().startsWith(u"wayland") ||
        window->property(kWaylandShadow).value<QMargins>() == shadow) {
        return;
    }
    auto* wayland = window->nativeInterface<QNativeInterface::Private::QWaylandWindow>();
    if (wayland == nullptr) {
        return;
    }
    // Qt grows the window by the margins it is given; the caller has already made the room.
    QPlatformWindow* platform = window->handle();
    const QRect kept = platform->geometry();
    wayland->setCustomMargins(shadow);
    platform->setGeometry(kept);
    window->setProperty(kWaylandShadow, QVariant::fromValue(shadow));
#else
    Q_UNUSED(popup)
    Q_UNUSED(shadow)
#endif
}

void settleTip(QWidget* tip)
{
    if (!isLifted(tip)) {
        return;
    }
    const QPoint at = tip->pos();
    if (tip->property(kPlacedAt).toPoint() == at && tip->property(kPlacedAt).isValid()) {
        return;
    }
    // Qt puts the window's corner a little off the pointer; the box inside its shadow goes there.
    const QMargins m = paint::shadowMargins(paint::Lift::Tip);
    const QPoint pointer = QCursor::pos();
    const QPoint placed(at.x() + (at.x() >= pointer.x() ? -m.left() : m.right()),
                        at.y() + (at.y() >= pointer.y() ? -m.top() : m.bottom()));
    tip->setProperty(kPlacedAt, placed);
    tip->move(placed);
}

} // namespace internal

} // namespace tk::ui
