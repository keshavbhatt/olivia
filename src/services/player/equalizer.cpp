#include "services/player/equalizer.h"

#include <QCoreApplication>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace olivia::services {

namespace {

struct Preset
{
    const char* name;
    Equalizer::Gains gains;
};

constexpr std::array kPresets{
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Flat"),
           .gains = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Warm evening"),
           .gains = {4, 3.5, 2.5, 1, 0, -1, -0.5, 0.5, 1.5, 1}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "More bass"),
           .gains = {6, 5, 4, 2, 0, 0, 0, 0, 0, 0}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "More treble"),
           .gains = {0, 0, 0, 0, 0, 1, 2, 4, 5, 6}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Voices"),
           .gains = {-2, -2, -1, 1, 3, 4, 3, 1, 0, -1}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Rock"),
           .gains = {5, 4, 2, -1, -2, -1, 1, 3, 4, 4}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Pop"),
           .gains = {-1, 1, 3, 4, 3, 0, -1, -1, 0, 1}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Jazz"),
           .gains = {3, 4, 2, 0, -1, 0, 1, 2, 3, 2}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Classical"),
           .gains = {4, 3, 2, 1, -1, -1, 0, 2, 3, 4}},
    Preset{.name = QT_TRANSLATE_NOOP("olivia::services::Equalizer", "Electronic"),
           .gains = {5, 4, 1, 0, -2, 1, 0, 2, 4, 5}},
};

double inRange(double db)
{
    // In steps of half a decibel: finer is not heard.
    return std::isfinite(db)
               ? std::clamp(std::round(db * 2) / 2, -Equalizer::kMostGainDb, Equalizer::kMostGainDb)
               : 0.0;
}

} // namespace

Equalizer::Equalizer(QObject* parent)
    : QObject(parent)
{}

Equalizer::~Equalizer() = default;

void Equalizer::setEnabled(bool enabled)
{
    if (enabled != m_enabled) {
        m_enabled = enabled;
        Q_EMIT changed();
    }
}

double Equalizer::gain(int band) const
{
    return band >= 0 && band < kBandCount ? m_gains.at(static_cast<size_t>(band)) : 0.0;
}

void Equalizer::setGain(int band, double db)
{
    if (band >= 0 && band < kBandCount && gain(band) != inRange(db)) {
        m_gains.at(static_cast<size_t>(band)) = inRange(db);
        Q_EMIT changed();
    }
}

int Equalizer::preset() const
{
    const auto found = std::ranges::find(kPresets, m_gains, &Preset::gains);
    return found == kPresets.end() ? -1 : static_cast<int>(std::distance(kPresets.begin(), found));
}

void Equalizer::applyPreset(int preset)
{
    if (preset < 0 || preset >= static_cast<int>(kPresets.size())) {
        return;
    }
    const Gains& gains = kPresets.at(static_cast<size_t>(preset)).gains;
    if (gains != m_gains) {
        m_gains = gains;
        Q_EMIT changed();
    }
}

QStringList Equalizer::presetNames()
{
    QStringList names;
    for (const Preset& preset : kPresets) {
        names.append(QCoreApplication::translate("olivia::services::Equalizer", preset.name));
    }
    return names;
}

QString Equalizer::toText() const
{
    QStringList parts{m_enabled ? u"on"_s : u"off"_s};
    for (const double db : m_gains) {
        parts.append(QString::number(db));
    }
    return parts.join(u' ');
}

void Equalizer::fromText(const QString& text)
{
    const QStringList parts = text.split(u' ', Qt::SkipEmptyParts);
    if (parts.size() != kBandCount + 1) {
        return;
    }
    Gains gains{};
    for (int band = 0; band < kBandCount; ++band) {
        gains.at(static_cast<size_t>(band)) = inRange(parts.at(band + 1).toDouble());
    }
    const bool enabled = parts.first() == u"on";
    if (gains != m_gains || enabled != m_enabled) {
        m_gains = gains;
        m_enabled = enabled;
        Q_EMIT changed();
    }
}

} // namespace olivia::services
