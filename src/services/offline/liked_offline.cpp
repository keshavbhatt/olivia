#include "services/offline/liked_offline.h"

#include "services/library/library.h"
#include "services/offline/offline_songs.h"

namespace olivia::services {

namespace {

/// What the songs are kept as; a song kept otherwise stays when it is not liked any more.
QString batchName()
{
    return LikedOffline::tr("Liked songs");
}

} // namespace

LikedOffline::LikedOffline(Library& library, OfflineSongs& offline, QObject* parent)
    : QObject(parent)
    , m_library(library)
    , m_offline(offline)
{
    connect(&library, &Library::likedChanged, this, [this](const QString& songId, bool liked) {
        if (!m_on) {
            return;
        }
        if (liked) {
            m_offline.keep(songId.isEmpty() ? m_library.liked() : m_library.song(songId), batchName());
        } else if (m_offline.nameOf(songId) == batchName()) {
            m_offline.remove({songId});
        }
    });
}

LikedOffline::~LikedOffline() = default;

void LikedOffline::setOn(bool on)
{
    if (on && !m_on) {
        m_offline.keep(m_library.liked(), batchName());
    }
    m_on = on;
}

} // namespace olivia::services
