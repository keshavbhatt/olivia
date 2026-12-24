#include "ui/parts/cover.h"

#include "services/covers/covers.h"
#include "tk/ui/icons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/motion.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kLargeSide = 200;
/// Covers are asked for sharp enough for any screen.
constexpr int kSharp = 2;
constexpr int kQuarters = 4;

} // namespace

Cover::Cover(services::Covers& covers, int side, QWidget* parent)
    : QWidget(parent)
    , m_covers(covers)
    , m_side(side)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &QWidget::updateGeometry);
}

Cover::~Cover() = default;

QSize Cover::sizeHint() const
{
    const int side = m_fixed > 0 ? m_fixed : tk::ui::scaled(m_side);
    return {side, side};
}

void Cover::setRound(bool round)
{
    m_round = round;
    update();
}

void Cover::setStandIn(const QString& glyph)
{
    m_standIn = glyph;
    update();
}

void Cover::setClickable(const QString& tip)
{
    m_clickable = true;
    setToolTip(tk::ui::plainTip(tip));
    setAccessibleName(tip);
    setCursor(Qt::PointingHandCursor);
}

void Cover::mousePressEvent(QMouseEvent* event)
{
    if (!m_clickable || event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
    }
}

void Cover::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_clickable && event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        Q_EMIT clicked();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void Cover::setSide(int px)
{
    m_fixed = px;
    updateGeometry();
    resize(px, px);
}

void Cover::setSong(const core::Song& song)
{
    setStandIn(core::isRadio(song.id) ? QStringLiteral("radio") : QStringLiteral("music"));
    setCover(song.cover);
}

void Cover::setCover(const QUrl& cover)
{
    if (cover == m_cover) {
        return;
    }
    m_cover = cover;
    m_quarters.clear();
    if (cover.isEmpty()) {
        take({});
        return;
    }
    // The old one stays until the new one is there, so nothing flashes.
    m_covers.ask(cover, tk::ui::scaled(m_side) * kSharp, this, [this, cover](const QImage& image) {
        if (cover == m_cover) {
            take(image);
        }
    });
}

void Cover::take(const QImage& image)
{
    fade();
    m_image = image;
    m_drawn = {};
    update();
    Q_EMIT imageChanged();
}

void Cover::fade()
{
    const int ms = tk::ui::duration(Pace::Calm);
    if (ms == 0 || !isVisible()) {
        return;
    }
    QPixmap before(size() * devicePixelRatioF());
    before.setDevicePixelRatio(devicePixelRatioF());
    before.fill(Qt::transparent);
    QPainter painter(&before);
    draw(painter);
    painter.end();
    m_before = before;
    m_coming = std::make_unique<QVariantAnimation>();
    m_coming->setStartValue(0.0);
    m_coming->setEndValue(1.0);
    m_coming->setDuration(ms);
    connect(m_coming.get(), &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    m_coming->start();
}

void Cover::setCovers(const QList<QUrl>& covers)
{
    if (covers.size() < kQuarters) {
        setCover(covers.value(0));
        return;
    }
    const int side = tk::ui::scaled(m_side) * kSharp / 2;
    m_cover.clear();
    m_quarters = covers.first(kQuarters);
    m_image = QImage(side * 2, side * 2, QImage::Format_ARGB32_Premultiplied);
    m_image.fill(tk::ui::tokens().fill);
    m_drawn = {};
    for (int i = 0; i < kQuarters; ++i) {
        const auto take = [this, i, side, asked = m_quarters](const QImage& image) {
            if (asked != m_quarters || image.isNull()) {
                return;
            }
            fade();
            const int least = std::min(image.width(), image.height());
            const QRect middle((image.width() - least) / 2, (image.height() - least) / 2, least, least);
            QPainter p(&m_image);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(QRect((i % 2) * side, (i / 2) * side, side, side), image, middle);
            m_drawn = {};
            update();
        };
        m_covers.ask(m_quarters.at(i), side, this, take);
    }
}

void Cover::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    const double there = m_coming != nullptr ? m_coming->currentValue().toDouble() : 1.0;
    if (there < 1.0) {
        p.drawPixmap(rect(), m_before);
        p.setOpacity(there);
    } else {
        m_before = {};
        m_coming.reset();
    }
    draw(p);
}

void Cover::draw(QPainter& p)
{
    using namespace tk::ui;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const qreal corner = m_round ? width() / 2.0 : m_side >= kLargeSide ? radius::card() : radius::control;
    QPainterPath shape;
    shape.addRoundedRect(QRectF(rect()), corner, corner);
    if (m_image.isNull()) {
        constexpr int kShare = 5;
        const int side = width() >= scaled(48) ? std::max(size::iconLarge(), width() / kShare) : size::icon();
        p.fillPath(shape, tokens().fill);
        p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                     icons::pixmap(m_standIn, tokens().muted, side, devicePixelRatioF()));
        return;
    }
    const QSize wanted = size() * devicePixelRatioF();
    if (m_drawn.size() != wanted) {
        const int side = std::min(m_image.width(), m_image.height());
        const QRect middle((m_image.width() - side) / 2, (m_image.height() - side) / 2, side, side);
        m_drawn = QPixmap::fromImage(
            m_image.copy(middle).scaled(wanted, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    }
    p.setClipPath(shape);
    p.drawPixmap(rect(), m_drawn);
}

} // namespace olivia::ui
