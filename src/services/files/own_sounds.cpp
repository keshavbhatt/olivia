#include "services/files/own_sounds.h"

#include "core/music/song.h"
#include "services/files/own_files.h"

#include <QFileInfo>

namespace olivia::services {

OwnSounds::OwnSounds(const OwnFiles& files, SoundSource& others, QObject* parent)
    : SoundSource(parent)
    , m_files(files)
    , m_others(others)
{
    connect(&others, &SoundSource::found, this, &SoundSource::found);
    connect(&others, &SoundSource::failed, this, &SoundSource::failed);
    connect(&others, &SoundSource::prepared, this, &SoundSource::prepared);
}

OwnSounds::~OwnSounds() = default;

void OwnSounds::find(const QString& songId)
{
    if (!core::isFile(songId)) {
        m_others.find(songId);
        return;
    }
    m_others.stopFinding();
    if (const std::optional<Sound> sound = known(songId)) {
        Q_EMIT found(*sound);
    } else {
        Q_EMIT failed(songId, SoundError::NotThere);
    }
}

void OwnSounds::stopFinding()
{
    m_others.stopFinding();
}

void OwnSounds::forget(const QString& songId)
{
    if (!core::isFile(songId)) {
        m_others.forget(songId);
    }
}

std::optional<Sound> OwnSounds::known(const QString& songId) const
{
    if (!core::isFile(songId)) {
        return m_others.known(songId);
    }
    const QString path = m_files.pathOf(songId);
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return std::nullopt;
    }
    return Sound{.songId = songId, .url = QUrl::fromLocalFile(path)};
}

} // namespace olivia::services
