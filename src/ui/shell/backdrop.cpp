#include "ui/shell/backdrop.h"

#include "tk/ui/style.h"

#include <QColor>
#include <QPainter>

#include <algorithm>

namespace olivia::ui {

namespace {

/// Small enough that no shape is left, large enough that the colours keep their places.
constexpr int kSmall = 32;
constexpr int kReach = 4;
/// On its way to the window's size it is smoothed once more, so no grid shows.
constexpr int kBetween = 160;
constexpr double kShownDark = 0.25;
constexpr double kShownLight = 0.16;
constexpr double kBrightnessDark = 0.62;
constexpr double kBrightnessLight = 1.35;

QImage averaged(const QImage& image)
{
    QImage out(image.size(), QImage::Format_RGB32);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            int red = 0;
            int green = 0;
            int blue = 0;
            int count = 0;
            for (int dy = -kReach; dy <= kReach; ++dy) {
                for (int dx = -kReach; dx <= kReach; ++dx) {
                    const QRgb from = image.pixel(std::clamp(x + dx, 0, image.width() - 1),
                                                  std::clamp(y + dy, 0, image.height() - 1));
                    red += qRed(from);
                    green += qGreen(from);
                    blue += qBlue(from);
                    ++count;
                }
            }
            out.setPixel(x, y, qRgb(red / count, green / count, blue / count));
        }
    }
    return out;
}

QImage brightened(QImage image, double by)
{
    const auto to = [by](int part) { return std::min(255, static_cast<int>(part * by)); };
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QRgb from = image.pixel(x, y);
            image.setPixel(x, y, qRgb(to(qRed(from)), to(qGreen(from)), to(qBlue(from))));
        }
    }
    return image;
}

} // namespace

void Backdrop::setCover(const QImage& cover)
{
    m_drawn = {};
    m_blurred = {};
    if (!cover.isNull()) {
        const QImage small = cover.scaled(kSmall, kSmall, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_blurred = averaged(averaged(small.convertToFormat(QImage::Format_RGB32)));
    }
}

void Backdrop::paint(QPainter& painter, const QSize& size)
{
    const tk::ui::Tokens& t = tk::ui::tokens();
    if (m_blurred.isNull()) {
        painter.fillRect(QRect({}, size), t.bg);
        return;
    }
    if (m_drawn.size() != size) {
        const QImage lit = brightened(m_blurred, t.dark ? kBrightnessDark : kBrightnessLight);
        m_drawn = QPixmap(size);
        m_drawn.fill(t.bg);
        QPainter p(&m_drawn);
        p.setOpacity(t.dark ? kShownDark : kShownLight);
        p.drawImage(QPoint(), lit.scaled(kBetween, kBetween, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                  .scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    }
    painter.drawPixmap(0, 0, m_drawn);
}

} // namespace olivia::ui
