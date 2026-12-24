#include "ui/parts/band_slider.h"

#include "services/player/equalizer.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "tk/ui/tokens.h"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kWidth = 34;
constexpr int kHeight = 129;
constexpr int kLine = 4;
constexpr int kKnob = 13;

} // namespace

BandSlider::BandSlider(const QString& name, QWidget* parent)
    : QAbstractSlider(parent)
    , m_name(name)
{
    setOrientation(Qt::Vertical);
    constexpr int kMost = static_cast<int>(services::Equalizer::kMostGainDb) * kStepsPerDb;
    setRange(-kMost, kMost);
    setSingleStep(1);
    setPageStep(3 * kStepsPerDb);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAccessibleName(name);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &QWidget::updateGeometry);
    tell();
}

BandSlider::~BandSlider() = default;

void BandSlider::setQuiet(bool quiet)
{
    m_quiet = quiet;
    update();
}

QSize BandSlider::sizeHint() const
{
    return {tk::ui::scaled(kWidth), tk::ui::scaled(kHeight)};
}

double BandSlider::knob() const
{
    return tk::ui::scaled(kKnob);
}

int BandSlider::valueAt(double y) const
{
    const double travel = std::max(1.0, height() - knob());
    const double share = 1 - std::clamp((y - (knob() / 2)) / travel, 0.0, 1.0);
    return minimum() + qRound(share * (maximum() - minimum()));
}

void BandSlider::sliderChange(SliderChange change)
{
    QAbstractSlider::sliderChange(change);
    tell();
}

void BandSlider::tell()
{
    const QString gain = QLocale().toString(static_cast<double>(value()) / kStepsPerDb, 'f', 1);
    const QString words = tr("%1 dB").arg(value() > 0 ? QString(u'+' + gain) : gain);
    setAccessibleDescription(words);
    setToolTip(tk::ui::plainTip(QString(m_name + u": "_s + words)));
}

void BandSlider::paintEvent(QPaintEvent* /*event*/)
{
    const tk::ui::Tokens& colours = tk::ui::tokens(this);
    const bool quiet = m_quiet && !hasFocus();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const double wide = tk::ui::scaled(kLine);
    const QRectF line((width() - wide) / 2, 0, wide, height());
    p.setBrush(colours.track);
    p.drawRoundedRect(line, wide / 2, wide / 2);
    const double share = static_cast<double>(value() - minimum()) / std::max(1, maximum() - minimum());
    const double y = height() - (knob() / 2) - (share * (height() - knob()));
    p.setBrush(quiet ? colours.faint : colours.accent);
    p.drawRoundedRect(QRectF(QPointF(line.left(), y), line.bottomRight()), wide / 2, wide / 2);
    if (hasFocus()) {
        p.setPen(QPen(colours.accent, 2));
    }
    p.setBrush(quiet ? colours.faint : colours.text);
    p.drawEllipse(QPointF(line.center().x(), y), knob() / 2, knob() / 2);
}

void BandSlider::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        setSliderDown(true);
        setValue(valueAt(event->position().y()));
    }
}

void BandSlider::mouseMoveEvent(QMouseEvent* event)
{
    if (isSliderDown()) {
        setValue(valueAt(event->position().y()));
    }
}

void BandSlider::mouseReleaseEvent(QMouseEvent* /*event*/)
{
    setSliderDown(false);
}

} // namespace olivia::ui
