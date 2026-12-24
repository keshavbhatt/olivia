#include "services/files/own_sounds.h"

#include "core/music/song.h"
#include "services/files/own_files.h"
#include "services/offline/heard_songs.h"
#include "services/offline/offline_songs.h"
#include "services/radio/stations.h"

#include <QFileInfo>

namespace olivia::services {

OwnSounds::OwnSounds(const OwnFiles& files, const OfflineSongs& offline, SoundSource& others, QObject* parent)
    : SoundSource(parent)
    , m_files(files)
    , m_offline(offline)
    , m_others(others)
{
    connect(&others, &SoundSource::found, this, &SoundSource::found);
    connect(&others, &SoundSource::failed, this, &SoundSource::failed);
    connect(&others, &SoundSource::prepared, this, &SoundSource::prepared);
    connect(&others, &SoundSource::notPrepared, this, &SoundSource::notPrepared);
}

OwnSounds::~OwnSounds() = default;

void OwnSounds::find(const QString& songId)
{
    const std::optional<Sound> sound = here(songId);
    if (!sound && core::isOnline(songId) && !m_othersOff) {
        m_others.find(songId);
        return;
    }
    m_others.stopFinding();
    if (sound) {
        Q_EMIT found(*sound);
    } else {
        const bool gone = core::isFile(songId) || (core::isRadio(songId) && !m_othersOff);
        Q_EMIT failed(songId, gone ? SoundError::NotThere : SoundError::Offline);
    }
}

void OwnSounds::stopFinding()
{
    m_others.stopFinding();
}

void OwnSounds::forget(const QString& songId)
{
    if (core::isOnline(songId)) {
        if (m_heard != nullptr) {
            m_heard->discard(songId);
        }
        m_others.forget(songId);
    }
}

std::optional<Sound> OwnSounds::here(const QString& songId) const
{
    if (core::isRadio(songId)) {
        const QUrl url = m_othersOff ? QUrl() : station(songId).url;
        return url.isEmpty() ? std::nullopt : std::optional(Sound{.songId = songId, .url = url});
    }
    QString path = core::isFile(songId) ? m_files.pathOf(songId) : m_offline.pathOf(songId);
    if (path.isEmpty() && m_heard != nullptr && !core::isFile(songId)) {
        path = m_heard->use(songId);
    }
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return std::nullopt;
    }
    return Sound{.songId = songId, .url = QUrl::fromLocalFile(path)};
}

std::optional<Sound> OwnSounds::known(const QString& songId) const
{
    const std::optional<Sound> sound = here(songId);
    return sound || !core::isOnline(songId) || m_othersOff ? sound : m_others.known(songId);
}

} // namespace olivia::services
