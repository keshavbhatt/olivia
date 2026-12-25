#include "app/parts.h"

#include "core/app_paths.h"
#include "core/settings/settings.h"
#include "services/engine/engine_release.h"

#include <QGuiApplication>
#include <QRandomGenerator>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::app {

using core::Settings;

namespace {

/// The queue is kept this long after it changed, also in case the computer stops.
constexpr std::chrono::seconds kKeepAfter(2);
/// Of the songs the picks may draw on.
constexpr int kMostKnown = 1000;

QString countryOf(const Settings& settings)
{
    const QString chosen = settings.country();
    return chosen.isEmpty() ? services::desktopCountry() : chosen;
}

/// In the engine's own words.
QString formatFor(Settings::Quality quality)
{
    switch (quality) {
    case Settings::Quality::Medium:
        return u"bestaudio[abr<=90]/bestaudio"_s;
    case Settings::Quality::Low:
        return u"worstaudio"_s;
    case Settings::Quality::Best:
        break;
    }
    return u"bestaudio"_s;
}

QString letterFor(Settings::Quality quality)
{
    switch (quality) {
    case Settings::Quality::Medium:
        return u"medium"_s;
    case Settings::Quality::Low:
        return u"low"_s;
    case Settings::Quality::Best:
        break;
    }
    return u"best"_s;
}

} // namespace

Parts::Parts(Settings& settings)
    : m_settings(settings)
    , m_engine(m_network, core::paths::largeDataDir() + u"/engine"_s, services::engine_release::home())
    , m_sounds(m_engine, core::paths::cacheDir() + u"/engine"_s)
    , m_online(m_network, countryOf(settings))
    , m_catalogue(m_online, m_connection)
    , m_covers(core::paths::cacheDir() + u"/covers"_s, core::paths::largeDataDir() + u"/offline/covers"_s)
    , m_library(core::paths::dataDir() + u"/library.db"_s)
    , m_files(m_library.store(), core::paths::largeDataDir() + u"/covers"_s)
    , m_offline(
          m_library.store(), m_sounds, [this](const QString& song) { m_sounds.prepareLast(song); },
          core::paths::largeDataDir() + u"/offline"_s)
    , m_liked(m_library, m_offline)
    , m_heard(core::paths::cacheDir() + u"/heard"_s)
    , m_lyricsService(m_network)
    , m_lyrics(m_library.store(), m_lyricsService)
    , m_allSounds(m_files, m_offline, m_sounds)
    , m_player(m_allSounds, qgetenv("OLIVIA_DEBUG_AUDIO"))
    , m_loudness(m_library.store())
    , m_notMusic(m_library.store(), m_network, m_player)
    , m_playback(m_player, m_catalogue,
                 [this](QStringList songs) {
                     std::ranges::for_each(songs, [this](const QString& id) { m_notMusic.look(id); });
                     songs.removeIf([this](const QString& id) {
                         return !core::isOnline(id) || m_offline.isKept(id) || m_heard.has(id);
                     });
                     if (m_connection.isTurnedOff()) {
                         songs.clear();
                     }
                     m_sounds.prepare(songs);
                 })
    , m_log(m_player, m_library)
    , m_music{.settings = settings,
              .catalogue = m_catalogue,
              .covers = m_covers,
              .library = m_library,
              .files = m_files,
              .offline = m_offline,
              .connection = m_connection,
              .lyrics = m_lyrics,
              .playback = m_playback,
              .engine = m_engine,
              .heard = m_heard,
              .proxies = m_proxies,
              .supporter = m_supporter,
              .places = m_places}
{
    m_playback.setTaste(taste());
    joinSound();
    joinConnection();
    followSettings();
    m_keeping.setSingleShot(true);
    m_keeping.setInterval(kKeepAfter);
    connect(&m_keeping, &QTimer::timeout, this, &Parts::keepSession);
    connect(&m_playback, &services::Playback::queueChanged, &m_keeping, qOverload<>(&QTimer::start));
}

Parts::~Parts() = default;

services::Playback::Taste Parts::taste()
{
    return {
        .heardToday =
            [this] {
                return m_settings.leavesOutToday() ? m_library.playedSince(QDate::currentDate().startOfDay())
                                                   : QList<core::Song>();
            },
        .never = [this](const core::Song& song) { return m_library.isNotForMe(song); },
        .favoured = [this](const core::Song& song) { return m_library.isFavoured(song); },
        .known = [this] { return m_library.known(kMostKnown); },
        .liked =
            [this] {
                QList<core::Song> liked = m_library.liked();
                std::ranges::shuffle(liked, *QRandomGenerator::global());
                return liked;
            },
        .files =
            [this] {
                QList<core::Song> songs = m_files.songs();
                std::ranges::shuffle(songs, *QRandomGenerator::global());
                return songs;
            },
        .here =
            [this] {
                QList<core::Song> songs = m_offline.keptSongs() + m_files.songs();
                std::ranges::shuffle(songs, *QRandomGenerator::global());
                return songs;
            },
    };
}

void Parts::joinSound()
{
    connect(&m_offline, &services::OfflineSongs::kept, this, [this](const core::Song& song) {
        m_covers.keep(song.cover);
        m_lyrics.look(song);
    });
    m_allSounds.setHeard(&m_heard);
    connect(&m_player, &services::Player::stateChanged, this, &Parts::noteGone);
    m_player.setLoudness(
        {.known = [this](const QString& song) { return m_loudness.of(song); },
         .learned = [this](const QString& song, double lufs) { m_loudness.keep(song, lufs); }});
    m_player.setCopies({.placeFor = [this](const QString& song) { return m_heard.placeFor(song); },
                        .done = [this](const QString& place, bool whole) { m_heard.take(place, whole); }});
}

void Parts::noteGone()
{
    const core::Song& song = m_player.song();
    if (!core::isOnline(song.id)) {
        return;
    }
    if (m_player.state() == services::Player::State::Playing) {
        m_library.setGone(song.id, false);
    } else if (m_player.state() == services::Player::State::Failed &&
               m_player.error() == services::SoundError::Unavailable) {
        m_library.setGone(song.id, true);
    }
}

void Parts::joinConnection()
{
    m_connection.setTurnedOff(m_settings.worksOffline());
    m_connection.followNetwork();
    connect(&m_connection, &services::Connection::changed, this, &Parts::followConnection);
    connect(&m_sounds, &services::SoundSource::failed, this,
            [this](const QString& /*song*/, services::SoundError error) {
                if (error == services::SoundError::Offline) {
                    m_connection.setLost(true);
                }
            });
    connect(&m_sounds, &services::SoundSource::found, this, [this] { m_connection.setLost(false); });
}

void Parts::followConnection()
{
    const bool off = m_connection.isTurnedOff();
    m_allSounds.setOthersOff(off);
    m_covers.setOffline(off);
    m_engine.setOffline(off);
    m_lyrics.setOffline(off);
    m_notMusic.setOffline(off);
    m_offline.setHeld(off);
    if (off || m_playback.pickError() == services::CatalogueError::Offline) {
        m_playback.pickAgain();
    }
    if (!m_connection.isOffline() && m_offline.problem() == services::OfflineSongs::Problem::Offline) {
        m_offline.retry();
    }
}

void Parts::followSettings()
{
    connect(&m_settings, &Settings::proxyChanged, this, &Parts::followProxy);
    connect(&m_proxies, &services::Proxies::doorChanged, this, [this] {
        m_sounds.setProxy(m_proxies.door());
        m_player.setProxy(m_proxies.door());
    });
    followProxy();
    connect(&m_settings, &Settings::countryChanged, this,
            [this] { m_online.setCountry(countryOf(m_settings)); });
    connect(&m_settings, &Settings::heardSpaceChanged, this, &Parts::followSpace);
    connect(&m_settings, &Settings::qualityChanged, this, &Parts::followSpace);
    followSpace();
    const auto skip = [this] { m_notMusic.setOn(m_settings.skipsOther()); };
    connect(&m_settings, &Settings::skipsOtherChanged, this, skip);
    skip();
    const auto learn = [this] { m_library.setLearns(m_settings.learns()); };
    connect(&m_settings, &Settings::learnsChanged, this, learn);
    learn();
    const auto keepLiked = [this] { m_liked.setOn(m_settings.keepsLiked()); };
    connect(&m_settings, &Settings::keepsLikedChanged, this, keepLiked);
    keepLiked();
}

void Parts::followSpace()
{
    const Settings::Quality quality = m_settings.quality();
    m_sounds.setFormat(formatFor(quality));
    m_heard.setQuality(letterFor(quality));
    constexpr qint64 kMegabyte = 1000LL * 1000;
    m_heard.setMost(m_settings.heardSpace() * kMegabyte);
}

void Parts::followProxy()
{
    m_proxies.use(m_settings.proxy(), m_settings.proxyAddress());
    // Those that are open go the old way.
    m_network.clearConnectionCache();
}

void Parts::start()
{
    m_files.setWatching(m_settings.looksForFiles());
    m_files.look();
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive && m_settings.looksForFiles()) {
            m_files.look();
        }
    });
    m_engine.setOffline(m_connection.isTurnedOff());
    m_engine.start();
    m_supporter.start(!m_connection.isTurnedOff());
    const services::Library::Session last = m_library.session();
    m_playback.restore(last.songs, last.position);
    followConnection();
}

void Parts::keepSession()
{
    m_library.keepSession({.songs = m_playback.queue().songs(), .position = m_player.position()});
}

} // namespace olivia::app
