#pragma once

#include "services/catalogue/youtube_music.h"
#include "services/covers/covers.h"
#include "services/engine/engine.h"
#include "services/engine/sound_finder.h"
#include "services/files/own_files.h"
#include "services/files/own_sounds.h"
#include "services/library/library.h"
#include "services/library/listening_log.h"
#include "services/library/loudness.h"
#include "services/licensing/supporter.h"
#include "services/lyrics/song_lyrics.h"
#include "services/network/proxies.h"
#include "services/offline/connection.h"
#include "services/offline/heard_songs.h"
#include "services/offline/liked_offline.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "services/skips/not_music.h"
#include "ui/music.h"
#include "ui/parts/places.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>

namespace olivia::app {

/// Everything behind the window, joined: the services, what one tells the other, and what the
/// settings tell them.
class Parts : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Parts)

public:
    explicit Parts(core::Settings& settings);
    ~Parts() override;

    [[nodiscard]] const ui::Music& music() const { return m_music; }
    /// Looks for files and the engine, and has the last song ready; once the window is there.
    void start();
    void keepSession();

private:
    void joinSound();
    void joinConnection();
    void noteGone();
    void followConnection();
    void followSettings();
    void followSpace();
    void followProxy();
    [[nodiscard]] services::Playback::Taste taste();

    core::Settings& m_settings;
    QNetworkAccessManager m_network;
    services::Proxies m_proxies;
    services::Engine m_engine;
    services::SoundFinder m_sounds;
    services::YouTubeMusic m_online;
    services::Connection m_connection;
    services::ConnectedCatalogue m_catalogue;
    services::Covers m_covers;
    services::Library m_library;
    services::OwnFiles m_files;
    services::OfflineSongs m_offline;
    services::LikedOffline m_liked;
    services::HeardSongs m_heard;
    services::LyricsService m_lyricsService;
    services::SongLyrics m_lyrics;
    services::OwnSounds m_allSounds;
    services::Player m_player;
    services::SongLoudness m_loudness;
    services::NotMusic m_notMusic;
    services::Playback m_playback;
    services::ListeningLog m_log;
    services::Supporter m_supporter;
    ui::Places m_places;
    ui::Music m_music;
    QTimer m_keeping;
};

} // namespace olivia::app
