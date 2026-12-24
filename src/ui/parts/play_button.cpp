#include "ui/parts/play_button.h"

#include "tk/ui/buttons.h"
#include "tk/ui/icons.h"
#include "tk/ui/style.h"

#include <QKeySequence>
#include <QPainter>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kDisc = 40;
/// Room at the sides of the disc.
constexpr int kAside = 12;
constexpr qreal kRingWidth = 2.5;
constexpr int kTurnMs = 900;
constexpr int kFrameMs = 33;
constexpr int kStillAngle = 40;
constexpr int kCircle = 360;
/// QPainter counts sixteenths of a degree.
constexpr int kSixteenths = 16;
constexpr double kPopsFrom = 0.6;
constexpr int kPopMs = 180;

} // namespace

PlayButton::PlayButton(QWidget* parent)
    : QAbstractButton(parent)
    , m_disc(kDisc)
{
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAttribute(Qt::WA_Hover);
    m_turning.setInterval(kFrameMs);
    connect(&m_turning, &QTimer::timeout, this, [this] {
        m_angle = (m_angle + (kCircle * kFrameMs / kTurnMs)) % kCircle;
        update();
    });
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &QWidget::updateGeometry);
    m_growing.setStartValue(kPopsFrom);
    m_growing.setEndValue(1.0);
    m_growing.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_growing, &QVariantAnimation::valueChanged, this, qOverload<>(&QWidget::update));
    m_playing = true;
    setPlaying(false);
}

PlayButton::~PlayButton() = default;

QSize PlayButton::sizeHint() const
{
    return {tk::ui::scaled(m_disc + kAside), tk::ui::scaled(m_disc)};
}

void PlayButton::setDisc(int side)
{
    m_disc = side;
    updateGeometry();
    update();
}

void PlayButton::setPlaying(bool playing)
{
    if (playing == m_playing) {
        return;
    }
    m_playing = playing;
    nameIt();
}

void PlayButton::setStops(bool stops)
{
    if (stops != m_stops) {
        m_stops = stops;
        nameIt();
    }
}

void PlayButton::nameIt()
{
    const QString name = !m_playing ? tr("Play") : m_stops ? tr("Stop") : tr("Pause");
    setAccessibleName(name);
    setToolTip(tk::ui::tipWithKey(name, Qt::Key_Space));
    update();
}

void PlayButton::setBusy(bool busy)
{
    if (busy == m_busy) {
        return;
    }
    m_busy = busy;
    m_angle = kStillAngle;
    if (busy && tk::ui::duration(kTurnMs) > 0) {
        m_turning.start();
    } else {
        m_turning.stop();
    }
    update();
}

void PlayButton::showEvent(QShowEvent* event)
{
    QAbstractButton::showEvent(event);
    if (const int ms = tk::ui::duration(kPopMs); m_pops && ms > 0) {
        m_growing.setDuration(ms);
        m_growing.start();
    }
}

void PlayButton::paintEvent(QPaintEvent* /*event*/)
{
    using namespace tk::ui;
    const Tokens& t = tokens();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF middle = QRectF(rect()).center();
    if (m_growing.state() == QAbstractAnimation::Running) {
        const double share = m_growing.currentValue().toDouble();
        p.setOpacity(share);
        p.translate(middle);
        p.scale(share, share);
        p.translate(-middle);
    }
    qreal disc = scaled(m_disc);
    if (m_busy) {
        // The ring fits inside the button's height, so the disc steps back a little.
        const qreal line = kRingWidth * textScale();
        const QRectF ring = QRectF(rect()).adjusted(line / 2, line / 2, -line / 2, -line / 2);
        const qreal side = ring.height();
        const QRectF circle(middle.x() - (side / 2), middle.y() - (side / 2), side, side);
        QColor track = t.accent;
        track.setAlphaF(0.25F);
        p.setPen(QPen(track, line));
        p.drawEllipse(circle);
        p.setPen(QPen(t.accent, line, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(circle, -m_angle * kSixteenths, (kCircle / 4) * kSixteenths);
        disc = side - (line * 4);
    }
    QColor fill = t.text;
    if (isDown() || underMouse()) {
        fill = mix(t.text, t.bg, isDown() ? 0.24 : 0.12);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(isEnabled() ? fill : t.faint);
    p.drawEllipse(middle, disc / 2, disc / 2);
    const int side = size::iconNav();
    p.drawPixmap(middle - QPointF(side / 2.0, side / 2.0), icons::pixmap(!m_playing ? u"play-solid"_s
                                                                         : m_stops  ? u"square-solid"_s
                                                                                    : u"pause-solid"_s,
                                                                         t.bg, side, devicePixelRatioF()));
}

} // namespace olivia::ui
