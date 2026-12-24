#include "services/playback/playback.h"

#include "core/music/picks.h"

#include <utility>

using namespace std::chrono_literals;

namespace olivia::services {

using core::Queue;
using core::Song;

namespace {

/// Previous starts the song again once it has played this long.
constexpr auto kJustBegun = 4s;

} // namespace

Playback::Playback(Player& player, Catalogue& catalogue, std::function<void(const QStringList&)> prepare,
                   QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_catalogue(catalogue)
    , m_prepare(std::move(prepare))
{
    connect(&m_player, &Player::nextStarted, this, &Playback::onNextStarted);
    connect(&m_player, &Player::ended, this, &Playback::onEnded);
    connect(&m_player, &Player::stateChanged, this, &Playback::onState);
    m_untilNext.setInterval(1s);
    connect(&m_untilNext, &QTimer::timeout, this, &Playback::onSecond);
}

Playback::~Playback() = default;

void Playback::play(const Song& song)
{
    m_queue.play(song);
    m_failures = 0;
    start();
}

void Playback::play(const QList<Song>& list, qsizetype from)
{
    if (from >= 0 && from < list.size()) {
        m_queue.play(list, from);
        m_failures = 0;
        start();
    }
}

void Playback::start()
{
    m_waiting = false;
    stopCounting();
    m_player.play(*m_queue.current());
    refresh();
}

void Playback::playNext(const Song& song)
{
    m_queue.playNext(song);
    refresh();
}

void Playback::playLast(const Song& song)
{
    m_queue.playLast(song);
    refresh();
}

void Playback::remove(Queue::Part part, qsizetype index)
{
    m_queue.removeAt(part, index);
    refresh();
}

void Playback::skipTo(Queue::Part part, qsizetype index)
{
    if (index < 0 || index >= m_queue.part(part).size()) {
        return;
    }
    const Song song = m_queue.part(part).at(index);
    for (qsizetype before = 0; before <= index; ++before) {
        m_queue.removeAt(part, 0);
    }
    m_queue.playNext(song);
    next();
}

void Playback::next()
{
    if (m_queue.next()) {
        start();
    }
}

void Playback::previous()
{
    if (m_player.position() > kJustBegun || !m_queue.previous()) {
        m_player.seek(0ms);
        return;
    }
    start();
}

void Playback::hint(const Song& song)
{
    if (song.id != m_hinted) {
        m_hinted = song.id;
        refresh();
    }
}

void Playback::setGoesOn(bool goesOn)
{
    if (goesOn == m_goesOn) {
        return;
    }
    m_goesOn = goesOn;
    if (!goesOn) {
        m_queue.setPicked({});
        m_pickedFrom.clear();
        m_more.clear();
        m_picking = false;
    }
    refresh();
}

void Playback::onNextStarted()
{
    // The player has gone on to the first song that was to come.
    m_queue.next();
    refresh();
}

void Playback::onEnded()
{
    if (m_queue.next()) {
        start();
    } else {
        m_waiting = m_picking;
        refresh();
    }
}

void Playback::onState()
{
    if (m_player.state() == Player::State::Failed) {
        onFailed();
        return;
    }
    stopCounting();
    if (m_player.state() == Player::State::Playing) {
        m_failures = 0;
    }
}

void Playback::onFailed()
{
    // What is wrong with one song leaves the next one; what is wrong with all of them does not.
    const bool onlyThis =
        m_player.error() == SoundError::Unavailable || m_player.error() == SoundError::Unknown;
    ++m_failures;
    if (!onlyThis || m_failures >= kMostFailures || m_queue.coming().isEmpty()) {
        return;
    }
    m_secondsToNext = m_secondsShown;
    if (m_secondsToNext == 0) {
        next();
        return;
    }
    m_untilNext.start();
    Q_EMIT secondsToNextChanged();
}

void Playback::onSecond()
{
    if (m_secondsToNext > 1) {
        --m_secondsToNext;
        Q_EMIT secondsToNextChanged();
    } else {
        next();
    }
}

void Playback::stopCounting()
{
    m_untilNext.stop();
    if (std::exchange(m_secondsToNext, 0) != 0) {
        Q_EMIT secondsToNextChanged();
    }
}

void Playback::pickAgain()
{
    if (m_goesOn && m_queue.chosen()) {
        m_pickedFrom.clear();
        refresh();
    }
}

void Playback::refresh()
{
    const QList<Song> coming = m_queue.coming();
    m_player.setNext(coming.isEmpty() ? std::nullopt : std::optional(coming.first()));
    QStringList ahead;
    for (const Song& song : coming.first(qMin(kPrepared, coming.size()))) {
        ahead.append(song.id);
    }
    if (!m_hinted.isEmpty()) {
        ahead.insert(qMin(1, ahead.size()), m_hinted);
    }
    m_prepare(ahead);
    findPicks();
    Q_EMIT queueChanged();
}

QList<Song> Playback::heard() const
{
    QList<Song> songs = m_queue.played();
    if (m_queue.current()) {
        songs.append(*m_queue.current());
    }
    songs.append(m_queue.coming());
    return songs;
}

void Playback::findPicks()
{
    if (!m_goesOn || !m_queue.chosen()) {
        return;
    }
    const QString chosen = m_queue.chosen()->id;
    const bool another = chosen != m_pickedFrom;
    if (!another &&
        (m_picking || m_more.isEmpty() || m_queue.part(Queue::Part::Picked).size() >= kLeastAhead)) {
        return;
    }
    // Songs of a list come before the picks, so these are found once the list nears its end.
    if (another && m_queue.part(Queue::Part::List).size() >= kLeastAhead) {
        return;
    }
    if (another) {
        m_pickedFrom = chosen;
        m_more.clear();
        m_queue.setPicked({});
    }
    m_picking = true;
    m_pickError = CatalogueError::None;
    (m_more.isEmpty() ? m_catalogue.songsLike(chosen) : m_catalogue.more(m_more))
        .then(this, [this, chosen](const SongPage& page) { onPicks(chosen, page); });
}

void Playback::onPicks(const QString& chosenId, const SongPage& page)
{
    if (chosenId != m_pickedFrom) {
        return;
    }
    m_picking = false;
    m_pickError = page.error;
    m_more = page.next;
    m_queue.addPicked(core::picksFrom(page.songs, heard()));
    if (std::exchange(m_waiting, false) && m_queue.next()) {
        start();
    } else {
        refresh();
    }
}

} // namespace olivia::services
