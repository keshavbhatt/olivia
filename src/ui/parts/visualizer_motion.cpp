#include "ui/parts/visualizer_motion.h"

#include <algorithm>

namespace olivia::ui {

namespace {

// A gap outside these is a pause (a song loading, the view hidden), not the rate.
constexpr qint64 kShortest = 4'000'000;
constexpr qint64 kLongest = 120'000'000;
/// How much of the newest gap goes into the rate.
constexpr double kFollow = 0.2;

QRgb mixed(QRgb a, QRgb b, float t)
{
    const auto one = [t](int x, int y) { return x + static_cast<int>(static_cast<float>(y - x) * t); };
    return qRgb(one(qRed(a), qRed(b)), one(qGreen(a), qGreen(b)), one(qBlue(a), qBlue(b)));
}

} // namespace

void VisualizerMotion::push(const QList<float>& levels, const QList<QRgb>& colours, qint64 now)
{
    const bool same =
        m_toAt >= 0 && levels.size() == m_to.levels.size() && colours.size() == m_to.colours.size();
    if (same) {
        const qint64 gap = now - m_toAt;
        if (gap >= kShortest && gap <= kLongest) {
            m_interval = static_cast<qint64>((static_cast<double>(m_interval) * (1 - kFollow)) +
                                             (static_cast<double>(gap) * kFollow));
        }
        m_from = at(now);
    } else {
        m_from = {.levels = levels, .colours = colours};
    }
    m_to = {.levels = levels, .colours = colours};
    m_toAt = now;
}

const VisualizerFrame& VisualizerMotion::at(qint64 now)
{
    if (m_toAt < 0 || now - m_toAt >= m_interval || m_from.levels.size() != m_to.levels.size()) {
        return m_to;
    }
    const float t = std::clamp(static_cast<float>(now - m_toAt) / static_cast<float>(m_interval), 0.0F, 1.0F);
    const qsizetype count = m_to.levels.size();
    m_now.levels.resize(count);
    for (qsizetype i = 0; i < count; ++i) {
        const float from = m_from.levels.at(i);
        m_now.levels[i] = from + ((m_to.levels.at(i) - from) * t);
    }
    if (m_from.colours.size() == m_to.colours.size()) {
        m_now.colours.resize(m_to.colours.size());
        for (qsizetype i = 0; i < m_to.colours.size(); ++i) {
            m_now.colours[i] = mixed(m_from.colours.at(i), m_to.colours.at(i), t);
        }
    } else {
        m_now.colours = m_to.colours;
    }
    return m_now;
}

void VisualizerMotion::clear()
{
    m_from = {};
    m_to = {};
    m_now = {};
    m_toAt = -1;
}

} // namespace olivia::ui
