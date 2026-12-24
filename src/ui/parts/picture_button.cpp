#include "ui/parts/picture_button.h"

#include "services/covers/covers.h"
#include "tk/ui/icons.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kSide = 96;
constexpr int kSharp = 2;

} // namespace

PictureButton::PictureButton(services::Covers& covers, QWidget* parent)
    : QAbstractButton(parent)
    , m_covers(covers)
{
    setObjectName(u"playlistPicture"_s);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
    setAccessibleName(tr("Choose a picture"));
    setToolTip(tk::ui::plainTip(accessibleName()));
}

PictureButton::~PictureButton() = default;

void PictureButton::setPicture(const QUrl& picture)
{
    if (picture.isEmpty()) {
        setPicture(QImage());
        return;
    }
    m_covers.ask(picture, tk::ui::scaled(kSide) * kSharp, this,
                 [this](const QImage& image) { setPicture(image); });
}

void PictureButton::setPicture(const QImage& picture)
{
    m_picture = picture;
    update();
}

QSize PictureButton::sizeHint() const
{
    return {tk::ui::scaled(kSide), tk::ui::scaled(kSide)};
}

void PictureButton::paintEvent(QPaintEvent* /*event*/)
{
    using namespace tk::ui;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(rect()), radius::control, radius::control);
    p.fillPath(shape, underMouse() ? tokens().hover : tokens().fill);
    if (m_picture.isNull()) {
        const int side = size::iconLarge();
        p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                     icons::pixmap(u"image"_s, tokens().muted, side, devicePixelRatioF()));
        return;
    }
    const int side = std::min(m_picture.width(), m_picture.height());
    const QRect middle((m_picture.width() - side) / 2, (m_picture.height() - side) / 2, side, side);
    p.setClipPath(shape);
    p.drawImage(rect(), m_picture, middle);
}

} // namespace olivia::ui
