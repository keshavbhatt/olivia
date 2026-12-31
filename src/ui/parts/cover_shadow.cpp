#include "ui/parts/cover_shadow.h"

#include <QImage>
#include <QPainter>
#include <QPixmapCache>

#include <cmath>
#include <numbers>
#include <vector>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

/// Shares of the cover's side.
constexpr double kDrop = 30.0 / 420;
constexpr double kSigma = 35.0 / 420;
constexpr double kStrength = 0.42;
/// Past this many sigmas nothing of it is seen.
constexpr double kReach = 2.8;
/// It has no detail, so it is drawn small and stretched.
constexpr int kCoarse = 2;

/// How much of a blurred edge-to-edge bar from 0 to `side` is over each point, from `-reach` on.
std::vector<double> blurredBar(int points, double reach, double side, double sigma)
{
    std::vector<double> bar(static_cast<std::size_t>(points));
    const double wide = sigma * std::numbers::sqrt2;
    for (int i = 0; i < points; ++i) {
        const double at = ((i + 0.5) * kCoarse) - reach;
        bar[static_cast<std::size_t>(i)] = (std::erf(at / wide) - std::erf((at - side) / wide)) / 2;
    }
    return bar;
}

QPixmap drawn(int side, int reach)
{
    const int points = (side + (2 * reach)) / kCoarse;
    const std::vector<double> bar = blurredBar(points, reach, side, side * kSigma);
    QImage image(points, points, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < points; ++y) {
        auto* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        const double row = kStrength * 255 * bar[static_cast<std::size_t>(y)];
        for (int x = 0; x < points; ++x) {
            line[x] = qRgba(0, 0, 0, static_cast<int>(std::lround(row * bar[static_cast<std::size_t>(x)])));
        }
    }
    return QPixmap::fromImage(image);
}

} // namespace

void paintCoverShadow(QPainter& painter, const QRect& cover)
{
    const int side = cover.width();
    if (side <= 0) {
        return;
    }
    const int reach = static_cast<int>(std::ceil(side * kSigma * kReach / kCoarse)) * kCoarse;
    const QString key = u"olivia-cover-shadow/%1"_s.arg(side);
    QPixmap shadow;
    if (!QPixmapCache::find(key, &shadow)) {
        shadow = drawn(side, reach);
        QPixmapCache::insert(key, shadow);
    }
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawPixmap(cover.adjusted(-reach, -reach, reach, reach).translated(0, qRound(side * kDrop)), shadow);
    painter.restore();
}

} // namespace olivia::ui
