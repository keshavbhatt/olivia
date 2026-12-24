#include "services/player/sound_chain.h"

#include "services/player/equalizer.h"
#include "services/player/mpv_handle.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kSound = "olivia";
constexpr auto kReading = "af-metadata/meter";
constexpr auto kFadeStep = 40ms;
/// Readings come many times a second; so many seconds apart are enough.
constexpr double kBetweenReadings = 0.25;
constexpr double kDownPerSecond = 2.0;
constexpr double kUpPerSecond = 0.5;
/// Under this the meter has heard only silence.
constexpr double kSilence = -70.0;

QString number(double value)
{
    return QString::number(value, 'f', 2);
}

QString bandName(int band)
{
    return u"equalizer@band"_s + QString::number(band);
}

} // namespace

double Leveller::gainFor(double lufs)
{
    return std::clamp(kTarget - lufs, kLeastGainDb, kMostGainDb);
}

void Leveller::start(std::optional<double> known, double guess)
{
    m_seconds = 0;
    m_measured = kSilence;
    m_isKnown = known.has_value();
    m_gain = known ? gainFor(*known) : guess;
}

void Leveller::measure(double lufs, double seconds)
{
    if (!std::isfinite(lufs) || lufs <= kSilence) {
        return;
    }
    m_seconds += seconds;
    m_measured = lufs;
    if (m_isKnown || m_seconds < kSettles) {
        return;
    }
    const double up = m_seconds < kLouderAfter ? 0 : kUpPerSecond * seconds;
    m_gain += std::clamp(gainFor(lufs) - m_gain, -kDownPerSecond * seconds, up);
}

std::optional<double> Leveller::learned() const
{
    return m_seconds >= kKnownAfter ? std::optional(m_measured) : std::nullopt;
}

SoundChain::SoundChain(MpvHandle& mpv, const Equalizer& equalizer, QObject* parent)
    : QObject(parent)
    , m_mpv(mpv)
    , m_equalizer(equalizer)
{
    m_fading.setInterval(kFadeStep);
    connect(&m_fading, &QTimer::timeout, this, &SoundChain::onFade);
    connect(&equalizer, &Equalizer::changed, this, &SoundChain::sendAll);
    // Filters made for a song that was still loading missed what was sent meanwhile.
    connect(&mpv, &MpvHandle::playbackRestarted, this, &SoundChain::sendAll);
    connect(&mpv, &MpvHandle::propertyChanged, this, [this](const QString& name, const QVariant& value) {
        if (name == QLatin1StringView(kReading) && value.isValid()) {
            onReading(value);
        }
    });
}

SoundChain::~SoundChain() = default;

void SoundChain::watch()
{
    m_mpv.observe(kReading);
}

QString SoundChain::filters() const
{
    // The meter comes first: it hears the song, not what is done to it. One rate for every song
    // lets each band sit at its own frequency whatever the song was made at. The limiter only
    // works where a raised band would pass full scale.
    QString chain = u"@meter:lavfi=[ebur128=metadata=1:peak=none],@"_s + QLatin1StringView(kSound) +
                    u":lavfi=[aresample=48000,volume@level=volume="_s +
                    number(m_levelling ? m_leveller.gainDb() : 0) + u"dB:precision=float"_s;
    for (int band = 0; band < Equalizer::kBandCount; ++band) {
        chain += u',' + bandName(band) + u"=f="_s +
                 QString::number(Equalizer::kFrequencies.at(static_cast<size_t>(band))) + u":t=o:w=1:g="_s +
                 number(m_equalizer.heardGain(band));
    }
    return QString(chain + u",alimiter=limit=1:level=disabled:latency=1]"_s);
}

void SoundChain::prepare(std::optional<double> loudness, double guess)
{
    m_leveller.start(loudness, guess);
    m_lastReading.invalidate();
    m_mpv.setProperty("af", filters());
}

void SoundChain::sendAll()
{
    for (int band = 0; band < Equalizer::kBandCount; ++band) {
        m_mpv.command({u"af-command"_s, QString::fromLatin1(kSound), u"g"_s,
                       number(m_equalizer.heardGain(band)), bandName(band)});
    }
    sendGain();
}

void SoundChain::sendGain()
{
    m_mpv.command({u"af-command"_s, QString::fromLatin1(kSound), u"volume"_s,
                   QString(number(m_levelling ? m_leveller.gainDb() : 0) + u"dB"_s), u"volume@level"_s});
}

void SoundChain::setLevelling(bool on)
{
    if (on != m_levelling) {
        m_levelling = on;
        sendGain();
    }
}

void SoundChain::onReading(const QVariant& reading)
{
    if (!m_lastReading.isValid()) {
        m_lastReading.start();
        return;
    }
    const double seconds = static_cast<double>(m_lastReading.elapsed()) / 1000;
    if (seconds < kBetweenReadings) {
        return;
    }
    m_lastReading.start();
    bool ok = false;
    const double lufs = reading.toMap().value(u"lavfi.r128.I"_s).toString().toDouble(&ok);
    if (!ok) {
        return;
    }
    const double before = m_leveller.gainDb();
    // After a pause the time between two readings says nothing.
    m_leveller.measure(lufs, std::min(seconds, 1.0));
    if (m_levelling && m_leveller.gainDb() != before) {
        sendGain();
    }
}

void SoundChain::setVolume(int volume)
{
    m_volume = volume;
    applyVolume();
}

void SoundChain::setMuted(bool muted)
{
    m_mpv.setProperty("mute", muted);
}

void SoundChain::setDimmed(double share)
{
    m_dimmed = std::clamp(share, 0.0, 1.0);
    applyVolume();
}

void SoundChain::applyVolume()
{
    // The player's volume goes by the ear, the third root of the strength of the sound; two songs
    // together stay as loud as one when the squares of their strengths add up to one.
    m_mpv.setProperty("volume", m_volume * m_dimmed * std::cbrt(std::sin(m_fade * std::acos(-1.0) / 2)));
}

void SoundChain::fade(double from, double to, std::chrono::milliseconds time)
{
    m_fadeFrom = from;
    m_fadeTo = to;
    m_fadeTime = std::max(time, 1ms);
    m_fade = from;
    m_fadeClock.start();
    m_fading.start();
    applyVolume();
}

void SoundChain::setFull()
{
    m_fading.stop();
    m_fade = 1;
    applyVolume();
}

void SoundChain::onFade()
{
    const double share =
        std::min(1.0, static_cast<double>(m_fadeClock.elapsed()) / static_cast<double>(m_fadeTime.count()));
    m_fade = m_fadeFrom + ((m_fadeTo - m_fadeFrom) * share);
    applyVolume();
    if (share >= 1) {
        m_fading.stop();
    }
}

} // namespace olivia::services
