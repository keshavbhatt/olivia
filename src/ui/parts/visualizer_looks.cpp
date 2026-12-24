#include "ui/parts/visualizer_looks.h"

#include "tk/ui/style.h"
#include "tk/ui/tokens.h"

#include <QPainter>
#include <QPainterPath>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

using namespace tk::ui;

namespace olivia::ui {

namespace {

// Bars, in px at the base text size where it says so.
constexpr int kGap = 3;
/// The bars' foot: the app colour at this strength.
constexpr float kFoot = 0.22F;
/// A bar never quite vanishes, so silence still shows where the bars stand.
constexpr float kLeast = 0.03F;
/// Rows of the bars' colour run, stretched over each bar.
constexpr int kStripRows = 128;
/// Seconds a peak waits at the top before it drops, and how fast it drops, heights a second.
constexpr double kPeakWait = 0.35;
constexpr double kPeakDrop = 0.8;
constexpr int kPeakLine = 2;
/// How near counts as there, for stopping when nothing moves.
constexpr float kNear = 0.002F;

// Wave, px at the base text size.
constexpr int kWaveLine = 2;
constexpr int kWaveGlow = 7;
constexpr double kWaveGlowAlpha = 0.3;
constexpr double kWaveLift = 1.8;

// Mirror: a column is at full strength from this height up, fainter below it, so that the band
// in the middle is bright only where there is sound and not one hard-edged strip; and the
// picture fades in and out over this share of its width at each end.
constexpr float kMirrorFullAt = 0.25F;
constexpr double kMirrorEnds = 0.04;
// The tallest a column stands, of its half, and the level up to which it stands as loud as it
// is; louder ones bend towards the tallest instead of being cut flat at the edge.
constexpr float kMirrorReach = 0.86F;
constexpr float kMirrorKnee = 0.6F;

// The bars' motion: how quickly the loudest remembered fades, and the time
// constants (seconds) to rise and to fall, in a box up to kShortUpTo px tall and in one from
// kTallFrom px up, eased between. A full
// screen bar covers several times the pixels for the same share, so it moves a little gentler.
constexpr double kLoudestFades = 3.0;
constexpr double kRise = 0.03;
constexpr double kRiseTall = 0.05;
constexpr double kFall = 0.14;
constexpr double kFallTall = 0.2;
constexpr int kShortUpTo = 240;
constexpr int kTallFrom = 720;

float clamped(float level)
{
    return std::isfinite(level) ? std::clamp(level, 0.0F, 1.0F) : 0.0F;
}

/// Premultiplied ARGB from colour parts 0 to 255 and a strength 0 to 1.
QRgb premultiplied(float alpha, float red, float green, float blue, float strength)
{
    const auto part = [strength](float x) { return static_cast<uint32_t>((x * strength) + 0.5F); };
    return (part(alpha) << 24U) | (part(red) << 16U) | (part(green) << 8U) | part(blue);
}

/// 0 in a short box, 1 in a tall one, eased between.
double tallness(int high)
{
    const double t = std::clamp(static_cast<double>(high - kShortUpTo) / (kTallFrom - kShortUpTo), 0.0, 1.0);
    return t * t * (3 - (2 * t));
}

} // namespace

// ---- BarHeights ----

void BarHeights::reset()
{
    m_shown.clear();
    m_loudest = 0;
    m_settled = true;
}

void BarHeights::listen(const QList<float>& levels, double dt, float leastLoudest)
{
    float loudestNow = 0;
    for (const float level : levels) {
        loudestNow = std::max(loudestNow, clamped(level));
    }
    m_loudest =
        std::max({loudestNow, m_loudest * static_cast<float>(std::exp(-dt / kLoudestFades)), leastLoudest});
}

float BarHeights::measured(float level) const
{
    return m_loudest > 0 ? std::min(kHeadroom, clamped(level) / m_loudest * kHeadroom) : 0.0F;
}

double BarHeights::riseTime(int high)
{
    return kRise + ((kRiseTall - kRise) * tallness(high));
}

double BarHeights::fallTime(int high)
{
    return kFall + ((kFallTall - kFall) * tallness(high));
}

void BarHeights::move(const QList<float>& targets, double dt, int high)
{
    if (m_shown.size() != targets.size()) {
        m_shown.assign(targets.size(), 0.0F);
    }
    const auto rise = static_cast<float>(1 - std::exp(-dt / riseTime(high)));
    const auto fall = static_cast<float>(1 - std::exp(-dt / fallTime(high)));
    bool settled = true;
    for (qsizetype i = 0; i < targets.size(); ++i) {
        const float target = std::min(kHeadroom, clamped(targets.at(i)));
        float& shown = m_shown[i];
        shown += (target - shown) * (target >= shown ? rise : fall);
        settled = settled && std::abs(shown - target) < kNear;
    }
    m_settled = settled;
}

float VisualizerLook::levelOf(const QList<float>& levels, int bar, int bars)
{
    if (levels.isEmpty()) {
        return 0;
    }
    const auto count = static_cast<int>(levels.size());
    if (count == 1 || bars <= 1) {
        return levels.constFirst();
    }
    if (count >= bars) {
        const int from = static_cast<int>(static_cast<qint64>(bar) * count / bars);
        const int to = std::max(from + 1, static_cast<int>(static_cast<qint64>(bar + 1) * count / bars));
        return *std::max_element(levels.cbegin() + from, levels.cbegin() + std::min(to, count));
    }
    const double at = static_cast<double>(bar) * (count - 1) / (bars - 1);
    const auto low = static_cast<qsizetype>(std::floor(at));
    const qsizetype high = std::min<qsizetype>(low + 1, count - 1);
    const auto t = static_cast<float>(at - static_cast<double>(low));
    return (levels.at(low) * (1 - t)) + (levels.at(high) * t);
}

// ---- Bars ----

void BarsLook::reset()
{
    m_heights.reset();
    m_peaks.clear();
    m_holds.clear();
    m_settled = true;
}

const QImage& BarsLook::capFor(int width, const QColor& colour)
{
    if (colour != m_capColour) {
        m_caps.clear();
        m_capColour = colour;
    }
    auto found = m_caps.find(width);
    if (found == m_caps.end()) {
        // The top half of a circle as wide as the bar.
        QImage cap(width, (width + 1) / 2, QImage::Format_ARGB32_Premultiplied);
        cap.fill(Qt::transparent);
        QPainter p(&cap);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(colour);
        p.drawEllipse(QRectF(0, 0, width, width));
        p.end();
        found = m_caps.insert(width, cap);
    }
    return found.value();
}

void BarsLook::paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double dt)
{
    const int count = bars();
    if (m_peaks.size() != static_cast<qsizetype>(count)) {
        m_heights.reset();
        m_peaks.assign(count, kLeast);
        m_holds.assign(count, 0.0F);
    }
    const int gap = scaled(kGap);
    const double step = static_cast<double>(box.width() + gap) / count;
    if (step - gap < 1) {
        return;
    }
    const QColor accent = tokens().accent;
    // Each bar runs from the faint foot to the full colour at its own top:
    // one strip of that run, made once, is stretched over each bar.
    if (m_strip.isNull() || m_stripColour != accent) {
        QColor foot = accent;
        foot.setAlphaF(static_cast<double>(kFoot));
        m_strip = QImage(1, kStripRows, QImage::Format_ARGB32_Premultiplied);
        QPainter strip(&m_strip);
        strip.setCompositionMode(QPainter::CompositionMode_Source);
        QLinearGradient run(0, kStripRows, 0, 0);
        run.setColorAt(0, foot);
        run.setColorAt(1, accent);
        strip.fillRect(m_strip.rect(), run);
        m_stripColour = accent;
    }
    m_heights.listen(frame.levels, dt);
    QList<float> targets(count);
    for (int i = 0; i < count; ++i) {
        targets[i] = std::max(kLeast, m_heights.measured(levelOf(frame.levels, i, count)));
    }
    m_heights.move(targets, dt, box.height());
    bool settled = m_heights.isSettled();
    for (int i = 0; i < count; ++i) {
        const float shown = m_heights.at(i);
        float& peak = m_peaks[i];
        float& wait = m_holds[i];
        if (shown >= peak) {
            peak = shown;
            wait = static_cast<float>(kPeakWait);
        } else if (wait > 0) {
            wait -= static_cast<float>(dt);
        } else {
            peak = std::max(shown, peak - static_cast<float>(kPeakDrop * dt));
        }
        settled = settled && peak - shown < kNear;
    }
    m_settled = settled;

    QColor peakColour = mix(accent, tokens().text, 0.3);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const int line = scaled(kPeakLine);
    const int bottom = box.top() + box.height();
    // The peak's line stands on top of the tallest bar, and stays in the box too.
    const int room = std::max(1, box.height() - line);
    for (int i = 0; i < count; ++i) {
        const int left = box.left() + static_cast<int>(std::lround(i * step));
        const int width =
            std::max(1, box.left() + static_cast<int>(std::lround((i * step) + step - gap)) - left);
        const int high =
            std::clamp(static_cast<int>(std::lround(static_cast<double>(m_heights.at(i)) * room)), 1, room);
        const QImage& cap = capFor(width, accent);
        if (high > cap.height()) {
            const double from = static_cast<double>(kStripRows) * cap.height() / high;
            painter.drawImage(QRectF(left, bottom - high + cap.height(), width, high - cap.height()), m_strip,
                              QRectF(0, from, 1, kStripRows - from));
            painter.drawImage(QPoint(left, bottom - high), cap);
        } else {
            painter.drawImage(QRect(left, bottom - high, width, high), m_strip);
        }
        if (m_peaks.at(i) > m_heights.at(i) + 0.01F) {
            const int y =
                bottom -
                std::min(room, static_cast<int>(std::lround(static_cast<double>(m_peaks.at(i)) * room)));
            painter.fillRect(QRect(left, y - line, width, line), peakColour);
        }
    }
}

// ---- Wave ----

void WaveLook::paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double /*dt*/)
{
    const QList<float>& levels = frame.levels;
    const int count = std::max<int>(2, static_cast<int>(levels.size()));
    QList<QPointF> points;
    points.reserve(count);
    for (int i = 0; i < count; ++i) {
        const qreal x = box.left() + (static_cast<qreal>(i) * box.width() / (count - 1));
        // Lifted, and rounded off as it nears the edges: a song seldom swings
        // past a third of the way out, and a wave that small looked flat.
        const qreal swing =
            levels.size() == count ? (static_cast<qreal>(clamped(levels.at(i))) - 0.5) * 2.0 : 0.0;
        const qreal level = 0.5 + (0.5 * std::tanh(swing * kWaveLift));
        points << QPointF(x, box.top() + ((1.0 - level) * box.height()));
    }
    // Through the middle of each step, curving at each point: smooth, and still on the sound.
    // Flattened once into a line of short steps, which the painter strokes far quicker than
    // curves.
    QPainterPath curve(points.constFirst());
    for (int i = 1; i + 1 < count; ++i) {
        curve.quadTo(points.at(i), (points.at(i) + points.at(i + 1)) / 2);
    }
    curve.lineTo(points.constLast());
    const QList<QPolygonF> parts = curve.toSubpathPolygons();
    if (parts.isEmpty()) {
        return;
    }
    QPolygonF wave = parts.constFirst();
    // The polygon may come closed; the line is not.
    if (wave.size() > 2 && wave.constFirst() == wave.constLast()) {
        wave.removeLast();
    }
    // Drawn with hairlines only, a few times over with small offsets: the painter draws a
    // hairline about twenty times quicker than a wider line, which on a tall zigzag took
    // several milliseconds a paint. Two faint ones on either side of it, across, give the soft
    // light (four, one on each side, cost a third more for a light that looked the same); two
    // strong ones close together, the line itself. The cost grows with the line's length.
    const QColor accent = tokens().accent;
    const qreal px = 1.0 / (painter.device() != nullptr ? painter.device()->devicePixelRatioF() : 1.0);
    const qreal reach = scaled(kWaveGlow) * 0.2;
    QColor soft = accent;
    soft.setAlphaF(static_cast<float>(kWaveGlowAlpha));
    QPen pen(soft, 0);
    pen.setCosmetic(true);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(Qt::NoBrush);
    const auto at = [&painter, &wave](qreal dx, qreal dy) {
        painter.translate(dx, dy);
        painter.drawPolyline(wave);
        painter.translate(-dx, -dy);
    };
    painter.setPen(pen);
    at(-reach, -reach);
    at(reach, reach);
    pen.setColor(accent);
    painter.setPen(pen);
    const qreal line = std::max(px, static_cast<qreal>(scaled(kWaveLine)) - px);
    at(0, 0);
    at(line / 2, line / 2);
}

// ---- Mirror ----

void MirrorLook::paint(QPainter& painter, const QRect& box, const VisualizerFrame& frame, double /*dt*/)
{
    const qreal ratio = painter.device() != nullptr ? painter.device()->devicePixelRatioF() : 1.0;
    const auto width = static_cast<int>(std::lround(box.width() * ratio));
    const auto height = static_cast<int>(std::lround(box.height() * ratio));
    if (width < 2 || height < 4) {
        return;
    }
    if (m_picture.width() != width || m_picture.height() != height) {
        m_picture = QImage(width, height, QImage::Format_ARGB32_Premultiplied);
    }
    m_picture.setDevicePixelRatio(ratio);
    // Each half 184 of 400 rows, the band the rest.
    const int half = std::max(1, static_cast<int>(std::lround(height * kHalfShare)));
    const int band = height - (2 * half);

    // Each pixel column's height and colour, read between the spectrum's columns.
    const QList<float>& levels = frame.levels;
    const QList<QRgb>& colours = frame.colours;
    const auto count = static_cast<int>(levels.size());
    const bool coloured = colours.size() == levels.size();
    const bool dark = tokens().dark;
    const QColor text = tokens().text;
    // The light theme's inks for both channels alike, the left louder, the right louder.
    const std::array<float, 3> both{static_cast<float>(text.redF()), static_cast<float>(text.greenF()),
                                    static_cast<float>(text.blueF())};
    constexpr std::array<float, 3> kLeftInk{0.71F, 0.35F, 0.03F};
    constexpr std::array<float, 3> kRightInk{0.11F, 0.37F, 0.79F};
    m_heights.assign(width, 0.0F);
    m_inks.assign(qsizetype(width) * 4, 0.0F);
    for (int x = 0; x < width && count > 0; ++x) {
        const double at = count == 1 ? 0 : static_cast<double>(x) * (count - 1) / std::max(1, width - 1);
        const auto low = static_cast<int>(at);
        const int high = std::min(low + 1, count - 1);
        const auto t = static_cast<float>(at - low);
        const float level = (levels.at(low) * (1 - t)) + (levels.at(high) * t);
        const float heard = std::isfinite(level) ? std::max(0.0F, level) : 0.0F;
        const float bent =
            heard <= kMirrorKnee
                ? heard
                : kMirrorKnee + ((1 - kMirrorKnee) * std::tanh((heard - kMirrorKnee) / (1 - kMirrorKnee)));
        m_heights[x] = kMirrorReach * bent;
        float r = 0;
        float g = 0;
        float b = 0;
        if (coloured) {
            const QRgb one = colours.at(low);
            const QRgb two = colours.at(high);
            const auto between = [t](int a, int z) {
                return ((static_cast<float>(a) * (1 - t)) + (static_cast<float>(z) * t)) / 255.0F;
            };
            r = between(qRed(one), qRed(two));
            g = between(qGreen(one), qGreen(two));
            b = between(qBlue(one), qBlue(two));
        } else {
            r = g = b = std::min(1.0F, 0.3F + level);
        }
        // Fainter where quiet, and at the two ends of the picture.
        const double edge = std::min(x + 0.5, width - x - 0.5) / (width * kMirrorEnds);
        const auto ends = static_cast<float>(std::min(1.0, edge));
        const float presence = std::sqrt(std::min(1.0F, heard / kMirrorFullAt)) * ends * ends;
        const float strength = std::max({r, g, b}) * presence;
        r *= presence;
        g *= presence;
        b *= presence;
        float* ink = &m_inks[qsizetype(x) * 4];
        ink[0] = strength * 255;
        if (dark) {
            ink[1] = r * 255;
            ink[2] = g * 255;
            ink[3] = b * 255;
        } else if (strength > 0) {
            // How much is in both channels, and how much more in one of them.
            const float alike = std::min(r, b);
            const float left = r - alike;
            const float right = b - alike;
            const float total = std::max(alike + left + right, 1e-3F);
            for (size_t c = 0; c < 3; ++c) {
                const float mixed =
                    ((alike * both.at(c)) + (left * kLeftInk.at(c)) + (right * kRightInk.at(c))) / total;
                ink[c + 1] = mixed * strength * 255;
            }
        }
    }

    // The upper half, column by column: a column is as bright as its note at the band and
    // fades in a straight line to nothing at its tip.
    m_picture.fill(Qt::transparent);
    const auto stride = static_cast<qsizetype>(m_picture.bytesPerLine() / static_cast<int>(sizeof(QRgb)));
    auto* pixels = reinterpret_cast<QRgb*>(m_picture.bits());
    for (int x = 0; x < width; ++x) {
        const float level = m_heights.at(x);
        const float* ink = &m_inks.at(qsizetype(x) * 4);
        if (level <= 0 || ink[0] <= 0) {
            continue;
        }
        const int rows =
            std::min(half, static_cast<int>(std::ceil((level * static_cast<float>(half)) - 0.5F)));
        QRgb* at = pixels + (stride * (half - 1)) + x;
        for (int d = 0; d < rows; ++d, at -= stride) {
            const float reached = (static_cast<float>(d) + 0.5F) / static_cast<float>(half);
            *at = premultiplied(ink[0], ink[1], ink[2], ink[3], 1 - (reached / level));
        }
    }
    // The band, then the lower half as the upper one turned over.
    QRgb* bandRow = pixels + (stride * half);
    for (int x = 0; x < width; ++x) {
        const float* ink = &m_inks.at(qsizetype(x) * 4);
        bandRow[x] = m_heights.at(x) > 0 ? premultiplied(ink[0], ink[1], ink[2], ink[3], 1) : 0;
    }
    const auto rowBytes = static_cast<size_t>(width) * sizeof(QRgb);
    for (int y = 1; y < band; ++y) {
        std::memcpy(bandRow + (stride * y), bandRow, rowBytes);
    }
    for (int d = 0; d < half; ++d) {
        std::memcpy(pixels + (stride * (half + band + d)), pixels + (stride * (half - 1 - d)), rowBytes);
    }
    painter.drawImage(box.topLeft(), m_picture);
}

} // namespace olivia::ui
