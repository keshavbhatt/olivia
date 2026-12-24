#include "services/player/deck.h"

#include "services/logging.h"

#include <QCoreApplication>

#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::services {

namespace {

MpvHandle::Options options(const QByteArray& audioOutput)
{
    MpvHandle::Options options{
        {"config", "no"},
        {"terminal", "no"},
        {"idle", "yes"},
        {"?ytdl", "no"},
        {"?load-scripts", "no"},
        {"?load-stats-overlay", "no"},
        {"?load-console", "no"},
        {"?load-select", "no"},
        {"?load-positioning", "no"},
        {"?load-commands", "no"},
        {"?load-context-menu", "no"},
        {"?load-auto-profiles", "no"},
        {"input-default-bindings", "no"},
        {"audio-display", "no"},
        {"vid", "no"},
        {"sid", "no"},
        {"vo", "libmpv"},
        // "Gapless" tells the end of a song before its last piece was heard.
        {"gapless-audio", "no"},
        {"volume-max", "100"},
        {"network-timeout", "15"},
        {"stream-lavf-o", "reconnect=1,reconnect_on_network_error=1,reconnect_delay_max=5"},
        {"cache", "yes"},
        {"demuxer-max-bytes", "32MiB"},
        {"demuxer-max-back-bytes", "32MiB"},
        {"audio-client-name", QCoreApplication::applicationName().toUtf8()},
    };
    if (!audioOutput.isEmpty()) {
        options.append({"ao", audioOutput});
    }
    return options;
}

} // namespace

Deck::Deck(const Equalizer& equalizer, const QByteArray& audioOutput, QObject* parent)
    : QObject(parent)
    , m_chain(m_mpv, equalizer)
    , m_visualizer(&m_mpv)
{
    connect(&m_mpv, &MpvHandle::propertyChanged, this, &Deck::onProperty);
    connect(&m_mpv, &MpvHandle::commandFinished, this, [this](quint64 id, int error, const QVariant& result) {
        if (id == m_loading) {
            m_loading = 0;
            m_entry = result.toMap().value(u"playlist_entry_id"_s).toLongLong();
        } else if (id == m_copying) {
            m_copying = 0;
            Q_EMIT copied(std::exchange(m_copy, {}), error >= 0);
        }
    });
    connect(&m_mpv, &MpvHandle::fileLoaded, this, [this] {
        // Without a number yet it is a song given up for this one.
        if (m_entry != 0) {
            m_loaded = true;
            Q_EMIT loaded();
        }
    });
    connect(&m_mpv, &MpvHandle::fileEnded, this, &Deck::onEnded);
    if (!m_mpv.create(options(audioOutput))) {
        qCWarning(lcPlayer) << "no player:" << m_mpv.errorText();
        return;
    }
    m_mpv.requestLog("warn");
    m_visualizer.prepare();
    // Not the time of the visualizer's pictures, which "time-pos" would be.
    m_mpv.observe("audio-pts");
    m_mpv.observe("duration");
    m_mpv.observe("paused-for-cache");
    m_mpv.observe("demuxer-cache-state");
    m_chain.watch();
}

Deck::~Deck() = default;

void Deck::load(const Track& track)
{
    m_entry = 0;
    m_loaded = false;
    m_length = 0ms;
    // Only here: a change while a song plays would interrupt it.
    const bool measured = track.measured && m_visualizer.prepare();
    if (measured != m_measured) {
        m_measured = measured;
        m_mpv.setProperty("lavfi-complex", measured ? Visualizer::graph() : QString());
    }
    m_copyTo = track.copyTo;
    m_chain.prepare(track.loudness, track.guessedGainDb);
    m_mpv.setProperty("pause", track.paused);
    QVariantMap forThis{{u"user-agent"_s, track.sound.userAgent}};
    if (track.from > 0ms) {
        forThis.insert(u"start"_s, QString::number(static_cast<double>(track.from.count()) / 1000));
    }
    m_loading = m_mpv.command(
        {u"loadfile"_s, QString::fromUtf8(track.sound.url.toEncoded()), u"replace"_s, -1, forThis});
}

void Deck::stop()
{
    m_entry = 0;
    m_loading = 0;
    m_loaded = false;
    m_mpv.command({u"stop"_s});
}

void Deck::setPaused(bool paused)
{
    m_mpv.setProperty("pause", paused);
}

void Deck::seek(std::chrono::milliseconds position)
{
    m_mpv.command({u"seek"_s, static_cast<double>(position.count()) / 1000, u"absolute"_s});
}

void Deck::onProperty(const QString& name, const QVariant& value)
{
    if (m_entry == 0) {
        return;
    }
    if (name == u"audio-pts" && value.isValid() && m_loaded) {
        Q_EMIT positionChanged(value.toDouble());
    } else if (name == u"duration" && value.isValid()) {
        m_length = std::chrono::milliseconds(std::llround(value.toDouble() * 1000));
        Q_EMIT lengthChanged();
    } else if (name == u"paused-for-cache" && m_loaded) {
        Q_EMIT waitingChanged(value.toBool());
    } else if (name == u"demuxer-cache-state" && m_loaded && !m_copyTo.isEmpty() && m_copying == 0) {
        copyWhole(value.toMap());
    }
}

void Deck::copyWhole(const QVariantMap& cache)
{
    const QVariantList ranges = cache.value(u"seekable-ranges"_s).toList();
    if (!cache.value(u"bof-cached"_s).toBool() || !cache.value(u"eof-cached"_s).toBool() ||
        ranges.size() != 1) {
        return;
    }
    m_copy = std::exchange(m_copyTo, {});
    const double end = ranges.first().toMap().value(u"end"_s).toDouble();
    m_copying = m_mpv.command({u"dump-cache"_s, 0.0, end + 1, m_copy});
}

void Deck::onEnded(const MpvHandle::EndFile& end)
{
    if (m_entry == 0 || end.entryId != m_entry ||
        (end.reason != MPV_END_FILE_REASON_ERROR && end.reason != MPV_END_FILE_REASON_EOF)) {
        return;
    }
    m_entry = 0;
    m_loaded = false;
    Q_EMIT ended(end.reason == MPV_END_FILE_REASON_ERROR);
}

} // namespace olivia::services
