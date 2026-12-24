#include "services/library/listening_log.h"

#include "services/library/library.h"
#include "services/player/player.h"

#include <algorithm>

using namespace std::chrono_literals;

namespace olivia::services {

namespace {

constexpr auto kEnough = 30s;
/// A larger step is a jump, not listening.
constexpr auto kLargestStep = 1500ms;

} // namespace

ListeningLog::ListeningLog(const Player& player, Library& library, QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_library(library)
{
    connect(&player, &Player::songChanged, this, &ListeningLog::onSong);
    connect(&player, &Player::positionChanged, this, &ListeningLog::onPosition);
    connect(&player, &Player::ended, this, &ListeningLog::note);
}

ListeningLog::~ListeningLog()
{
    note();
}

bool ListeningLog::counts(std::chrono::milliseconds heard, std::chrono::milliseconds length)
{
    return heard >= (length > 0ms ? std::min<std::chrono::milliseconds>(kEnough, length / 2) : kEnough);
}

void ListeningLog::onPosition()
{
    if (m_player.song().id != m_song.id) {
        return;
    }
    const std::chrono::milliseconds step = m_player.position() - m_last;
    m_last = m_player.position();
    m_length = m_player.length();
    if (step > 0ms && step <= kLargestStep) {
        m_heard += step;
    }
}

void ListeningLog::onSong()
{
    note();
    m_song = m_player.song();
    m_last = m_player.position();
}

void ListeningLog::note()
{
    if (m_heard > 0ms && !core::isRadio(m_song.id) && counts(m_heard, m_length)) {
        m_library.addPlay(m_song, m_heard, QDateTime::currentDateTime());
    }
    m_heard = 0ms;
}

} // namespace olivia::services
