#include "services/playback/playback.h"

#include "core/music/picks.h"
#include "services/catalogue/match.h"
#include "services/playback/sleep_timer.h"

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
    , m_sleepTimer(std::make_unique<SleepTimer>(*this))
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
    forgetRest();
    m_queue.play(song);
    if (core::isRadio(song.id)) {
        m_queue.setPicked({});
    }
    m_failures = 0;
    start();
}

void Playback::play(const QList<Song>& list, qsizetype from, const QString& name, const QString& rest)
{
    if (from >= 0 && from < list.size()) {
        forgetRest();
        m_rest = rest;
        m_inList = list.size();
        m_queue.play(list, from, name);
        m_failures = 0;
        start();
        readRest();
    }
}

void Playback::readRest()
{
    if (m_rest.isEmpty()) {
        return;
    }
    m_catalogue.morePage(m_rest).then(this, [this, list = m_lists](const PageAnswer& answer) {
        if (list == m_lists) {
            onRest(answer);
        }
    });
}

void Playback::onRest(const PageAnswer& answer)
{
    const QList<Song> songs = answer.page.songs();
    m_queue.addToList(songs);
    m_inList += songs.size();
    m_rest = songs.isEmpty() || m_inList >= kMostInList ? QString() : answer.page.next;
    if (m_waiting && m_player.state() == Player::State::Stopped && m_queue.next()) {
        start();
    } else {
        refresh();
        m_waiting = m_waiting && (m_picking || !m_rest.isEmpty());
    }
    readRest();
}

void Playback::forgetRest()
{
    m_rest.clear();
    ++m_lists;
}

void Playback::start()
{
    if (std::exchange(m_picking, false)) {
        // Those were for what played before.
        ++m_asked;
        m_pickedFrom.clear();
    }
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

void Playback::move(Queue::Part part, qsizetype from, qsizetype to)
{
    m_queue.move(part, from, to);
    m_inTheirOrder = m_inTheirOrder || part == Queue::Part::Picked;
    refresh();
}

void Playback::clear(Queue::Part part)
{
    if (part == Queue::Part::List) {
        forgetRest();
    }
    m_queue.clear(part);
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
    } else {
        stopCounting();
    }
}

void Playback::previous()
{
    if (!before()) {
        m_player.seek(0ms);
        return;
    }
    m_queue.previous();
    start();
}

std::optional<core::Song> Playback::before() const
{
    const bool wellUnderWay = m_player.position() > kJustBegun && !m_player.isLive();
    if (wellUnderWay || m_queue.played().isEmpty()) {
        return std::nullopt;
    }
    return m_queue.played().last();
}

void Playback::hint(const Song& song)
{
    if (song.id != m_hinted) {
        m_hinted = song.id;
        refresh();
    }
}

void Playback::setShuffled(bool shuffled)
{
    m_queue.setShuffled(shuffled);
    refresh();
}

void Playback::setRepeating(bool repeating)
{
    m_repeating = repeating;
    refresh();
}

void Playback::setStopsAfterSong(bool stops)
{
    if (stops != m_stopsAfterSong) {
        m_stopsAfterSong = stops;
        refresh();
    }
}

void Playback::goOnFrom(const Song& song)
{
    if (!m_queue.current() || m_queue.current()->id != song.id) {
        play(song);
        return;
    }
    m_queue.chooseCurrent();
    pickAgain();
}

void Playback::turnAway(const Song& song)
{
    const auto isLikeIt = [&song](const Song& other) {
        return other.id == song.id || (!song.artists.isEmpty() && !other.artists.isEmpty() &&
                                       other.artists.first().name == song.artists.first().name);
    };
    QList<Song> left = m_queue.part(Queue::Part::Picked);
    left.removeIf(isLikeIt);
    m_queue.setPicked(left);
    if (m_queue.current() && m_queue.current()->id == song.id) {
        next();
    }
    refresh();
}

void Playback::restore(const Queue::Songs& songs, std::chrono::milliseconds position)
{
    if (songs.current) {
        forgetRest();
        m_queue.restore(songs);
        m_pickedFrom = songs.picked.isEmpty() || !songs.chosen ? QString() : songs.chosen->id;
        m_player.await(*songs.current, position);
        refresh();
    }
}

QList<Song> Playback::picks(QList<Song> candidates) const
{
    if (m_taste.never) {
        candidates.removeIf(m_taste.never);
    }
    if (m_taste.favoured) {
        candidates = core::favouredFirst(candidates, m_taste.favoured);
    }
    if (m_taste.known) {
        QList<Song> known = m_taste.known();
        if (m_taste.never) {
            known.removeIf(m_taste.never);
        }
        candidates = core::sharedOut(candidates, known, m_share);
    }
    if (m_taste.heardToday) {
        const QList<Song> fresh = core::picksFrom(candidates, m_taste.heardToday() + heard());
        if (!fresh.isEmpty()) {
            return fresh;
        }
    }
    return core::picksFrom(candidates, heard());
}

void Playback::pickAnew()
{
    if (m_fillingIn || !m_goesOn || (m_queue.chosen() && core::isRadio(m_queue.chosen()->id))) {
        return;
    }
    if (m_found.isEmpty()) {
        if (!m_picking) {
            pickAgain();
        }
        return;
    }
    m_inTheirOrder = false;
    m_queue.setPicked({});
    m_queue.addPicked(picks(m_found));
    refresh();
}

void Playback::leaveOutNotForMe()
{
    if (!m_inTheirOrder || !m_taste.never) {
        pickAnew();
        return;
    }
    QList<Song> left = m_queue.part(Queue::Part::Picked);
    left.removeIf(m_taste.never);
    m_queue.setPicked(left);
    refresh();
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
        ++m_asked;
    }
    refresh();
}

void Playback::onNextStarted()
{
    // The player has gone on to the first song that was to come.
    if (!m_repeating) {
        m_queue.next();
    }
    refresh();
}

void Playback::onEnded()
{
    if (std::exchange(m_stopsAfterSong, false)) {
        if (m_repeating || m_queue.next()) {
            m_player.await(*m_queue.current(), 0ms);
        }
        refresh();
        Q_EMIT stoppedAfterSong();
        return;
    }
    if (m_queue.next()) {
        start();
    } else {
        m_waiting = m_picking || !m_rest.isEmpty();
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
    if (m_player.wantsPause()) {
        stopCounting();
        return;
    }
    // What is wrong with one song leaves the next one; what is wrong with all of them does not.
    const bool onlyThis =
        m_player.error() == SoundError::Unavailable || m_player.error() == SoundError::NotThere ||
        m_player.error() == SoundError::Unknown || (m_player.error() == SoundError::Offline && m_withFiles);
    ++m_failures;
    if (m_player.isLive() || !onlyThis || m_failures >= kMostFailures || m_queue.coming().isEmpty()) {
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
    findPicks();
    const QList<Song> coming = m_queue.coming();
    const std::optional<Song> follows = coming.isEmpty() ? std::nullopt : std::optional(coming.first());
    const bool live = m_queue.current() && core::isRadio(m_queue.current()->id);
    m_player.setNext(m_stopsAfterSong || live ? std::nullopt : m_repeating ? m_queue.current() : follows);
    QStringList ahead;
    if (m_queue.current() && m_player.state() == Player::State::Stopped) {
        ahead.append(m_queue.current()->id);
    }
    for (const Song& song : coming.first(qMin(kPrepared, coming.size()))) {
        ahead.append(song.id);
    }
    if (!m_hinted.isEmpty()) {
        ahead.insert(qMin(1, ahead.size()), m_hinted);
    }
    m_prepare(ahead);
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
    if (!m_goesOn || !m_rest.isEmpty() || !m_queue.chosen() || core::isRadio(m_queue.chosen()->id)) {
        return;
    }
    const QString chosen = m_queue.chosen()->id;
    if (chosen != m_pickedFrom) {
        // Songs of a list come before the picks, so these are found once the list nears its end.
        if (m_queue.part(Queue::Part::List).size() < kLeastAhead) {
            m_pickedFrom = chosen;
            m_more.clear();
            m_found.clear();
            m_inTheirOrder = false;
            m_queue.setPicked({});
            ask(*m_queue.chosen());
        }
        return;
    }
    const qsizetype ahead = m_queue.part(Queue::Part::Picked).size();
    if (m_picking || ahead >= kLeastAhead ||
        ((m_fillingIn || m_pickError == CatalogueError::Offline) && ahead > 0)) {
        return;
    }
    // With no more songs like the chosen one, it goes on from the last song that is to come.
    const QList<Song> coming = m_queue.coming();
    const Song last = coming.isEmpty() ? *m_queue.current() : coming.last();
    if (!m_more.isEmpty() || last.id != m_seed) {
        ask(last);
    }
}

void Playback::ask(const Song& song)
{
    m_picking = true;
    m_pickError = CatalogueError::None;
    m_fillingIn = false;
    m_withFiles = false;
    const int asked = ++m_asked;
    if (m_more.isEmpty()) {
        m_seed = song.id;
    }
    (m_more.isEmpty() ? songsLike(m_catalogue, song, this) : m_catalogue.more(m_more))
        .then(this, [this, asked](const SongPage& page) {
            if (asked == m_asked) {
                onPicks(page);
            }
        });
}

void Playback::fillIn()
{
    // A file the catalogue does not know goes on with the other files, and any song without the
    // internet with what is on this computer; a song of the catalogue without others like it
    // ends there.
    const bool ofFiles = m_queue.current() && core::isFile(m_queue.current()->id);
    const bool offline = m_pickError == CatalogueError::Offline;
    QList<Song> songs;
    if (offline && m_taste.here) {
        songs = core::picksFrom(m_taste.here(), heard());
    } else if (ofFiles && m_taste.files) {
        songs = core::picksFrom(m_taste.files(), heard());
    }
    m_withFiles = !songs.isEmpty();
    m_fillingIn = false;
    if (songs.isEmpty() && m_pickError != CatalogueError::None && !offline && m_taste.liked) {
        songs = core::picksFrom(m_taste.liked(), heard());
        m_fillingIn = !songs.isEmpty();
    }
    m_queue.addPicked(songs);
}

void Playback::onPicks(const SongPage& page)
{
    m_picking = false;
    m_pickError = page.error;
    m_more = page.next;
    m_found += page.songs;
    m_queue.addPicked(picks(page.songs));
    if (m_queue.coming().isEmpty()) {
        fillIn();
    }
    const bool waits = std::exchange(m_waiting, false) && m_player.state() == Player::State::Stopped;
    if (waits && m_queue.next()) {
        start();
    } else {
        refresh();
    }
}

} // namespace olivia::services
