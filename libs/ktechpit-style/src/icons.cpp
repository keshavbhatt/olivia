// SPDX-License-Identifier: MIT
#include "tk/ui/icons.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QIconEngine>
#include <QEvent>
#include <QPainter>
#include <QSvgRenderer>
#include <QTemporaryDir>

#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace icons {

namespace {

QByteArray tintedSvg(const QString& name, const QColor& color, qreal stroke)
{
    QFile file(u":/tk/icons/"_s + name + u".svg"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QByteArray svg = file.readAll();
    svg.replace("currentColor", color.name(QColor::HexRgb).toLatin1());
    if (!qFuzzyCompare(stroke, 2.0)) {
        svg.replace("stroke-width=\"2\"", QByteArray("stroke-width=\"" + QByteArray::number(stroke) + "\""));
    }
    return svg;
}

class GlyphEngine : public QIconEngine
{
public:
    GlyphEngine(QString name, Tone tone)
        : m_name(std::move(name))
        , m_tone(tone)
    {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        const qreal dpr = painter->device() != nullptr ? painter->device()->devicePixelRatioF() : 1.0;
        painter->drawPixmap(rect, scaledPixmap(rect.size(), mode, state, dpr));
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State /*state*/, qreal scale) override
    {
        QColor c = color(m_tone);
        if (mode == QIcon::Disabled) {
            c = color(Tone::Faint);
            c.setAlphaF(0.55F);
        }
        return icons::pixmap(m_name, c, std::min(size.width(), size.height()), scale);
    }

    [[nodiscard]] QIconEngine* clone() const override { return new GlyphEngine(*this); }
    [[nodiscard]] QString key() const override { return u"tk-glyph"_s; }

private:
    QString m_name;
    Tone m_tone;
};

} // namespace

bool exists(const QString& name)
{
    return QFile::exists(u":/tk/icons/"_s + name + u".svg"_s);
}

QPixmap pixmap(const QString& name, const QColor& color, int size, qreal devicePixelRatio, qreal stroke)
{
    static QHash<QString, QPixmap> cache;
    if (size <= 0 || name.isEmpty()) {
        return {};
    }
    const QString key = name + u'|' + color.name(QColor::HexArgb) + u'|' + QString::number(size) + u'|' +
                        QString::number(devicePixelRatio) + u'|' + QString::number(stroke);
    if (const auto it = cache.constFind(key); it != cache.constEnd()) {
        return it.value();
    }
    QSvgRenderer renderer(tintedSvg(name, color, stroke));
    QPixmap pm(QSize(size, size) * devicePixelRatio);
    pm.setDevicePixelRatio(devicePixelRatio);
    pm.fill(Qt::transparent);
    if (renderer.isValid()) {
        QPainter painter(&pm);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setOpacity(color.alphaF());
        renderer.render(&painter, QRectF(0, 0, size, size));
    }
    cache.insert(key, pm);
    return pm;
}

QIcon themed(const QString& name, Tone tone)
{
    return QIcon(new GlyphEngine(name, tone));
}

QString tintedFile(const QString& name, const QColor& color)
{
    static std::unique_ptr<QTemporaryDir> folder;
    if (!folder) {
        folder = std::make_unique<QTemporaryDir>();
    }
    const QString path = folder->path() + u'/' + name + u'-' + color.name(QColor::HexRgb).mid(1) + u".svg"_s;
    if (!QFile::exists(path)) {
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(tintedSvg(name, color, 2.0));
        }
    }
    return path;
}

} // namespace icons

// Sizes are kept as they would be at the base text size, so the icon follows the desktop's.
Icon::Icon(const QString& name, Tone tone, int size, QWidget* parent)
    : QWidget(parent)
    , m_name(name)
    , m_tone(tone)
    , m_size(size / textScale())
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

Icon::~Icon() = default;

void Icon::setIcon(const QString& name)
{
    m_name = name;
    update();
}

void Icon::setTone(Tone tone)
{
    m_tone = tone;
    update();
}

void Icon::setLineHeight(int height)
{
    m_line = height / textScale();
    m_words = nullptr;
    updateGeometry();
}

void Icon::setLineOf(const QWidget* words, int pad)
{
    m_words = words;
    m_pad = pad;
    const_cast<QWidget*>(words)->installEventFilter(this);
    updateGeometry();
}

bool Icon::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_words && event->type() == QEvent::FontChange) {
        updateGeometry();
    }
    return false;
}

int Icon::size() const
{
    return qRound(m_size * textScale());
}

int Icon::line() const
{
    if (const QWidget* words = m_words) {
        return QFontMetrics(words->font()).height() + (2 * scaled(m_pad));
    }
    return qRound(m_line * textScale());
}

QSize Icon::sizeHint() const
{
    return {size(), std::max(size(), line())};
}

void Icon::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    if (!isEnabled()) {
        p.setOpacity(0.55);
    }
    const int side = size();
    const qreal stroke = side >= size::iconLarge() ? 1.75 : 2.0;
    const QColor c = color(isEnabled() ? m_tone : Tone::Faint, this);
    p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                 icons::pixmap(m_name, c, side, devicePixelRatioF(), stroke));
}

} // namespace tk::ui
