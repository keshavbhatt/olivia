#pragma once

#include "core/music/picks.h"
#include "core/music/queue.h"
#include "services/catalogue/catalogue.h"
#include "services/player/player.h"

#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <memory>

namespace olivia::services {

class SleepTimer;

/// Plays the queue: a song the listener starts, and after it songs like it, found and prepared
/// before they are needed.
class Playback : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Playback)

public:
    /// `prepare` takes the ids of songs that may be wanted soon, the likeliest first.
    Playback(Player& player, Catalogue& catalogue, std::function<void(const QStringList&)> prepare,
             QObject* parent = nullptr);
    ~Playback() override;

    void play(const core::Song& song);
    /// `rest` is for Catalogue::morePage() when the list goes on: its other songs follow as they
    /// are read.
    void play(const QList<core::Song>& list, qsizetype from, const QString& name = {},
              const QString& rest = {});
    void playNext(const core::Song& song);
    void playLast(const core::Song& song);
    void remove(core::Queue::Part part, qsizetype index);
    void move(core::Queue::Part part, qsizetype from, qsizetype to);
    void clear(core::Queue::Part part);
    /// Goes to a song that is to come, leaving out the ones before it.
    void skipTo(core::Queue::Part part, qsizetype index);
    void next();
    /// The song from its start, or the one before when it has only just begun.
    void previous();
    /// The song previous() goes back to; none while it starts the current one again.
    [[nodiscard]] std::optional<core::Song> before() const;
    /// The pointer rests on this song: it may be wanted next.
    void hint(const core::Song& song);

    void setShuffled(bool shuffled);
    /// The song that plays starts again when it ends.
    void setRepeating(bool repeating);
    [[nodiscard]] bool isRepeating() const { return m_repeating; }
    /// The music ends with the song that plays; the one after it waits, silent. Only once.
    void setStopsAfterSong(bool stops);
    /// Stops the music for the night.
    [[nodiscard]] SleepTimer& sleepTimer() { return *m_sleepTimer; }
    /// Songs like this one follow it, whatever was to come.
    void goOnFrom(const core::Song& song);
    /// Takes the song, and what is by the same artist, out of the picks; if it plays, the next
    /// one takes its place.
    void turnAway(const core::Song& song);
    /// The queue and the song as they were left, silent until the listener goes on.
    void restore(const core::Queue::Songs& songs, std::chrono::milliseconds position);
    /// Says which songs may be picked now; when none of them may, any that `never` does not name.
    struct Taste
    {
        std::function<QList<core::Song>()> heardToday{};
        std::function<bool(const core::Song&)> never{};
        /// What the listener is known to like comes earlier.
        std::function<bool(const core::Song&)> favoured{};
        /// Songs the listener has heard or liked.
        std::function<QList<core::Song>()> known{};
        /// Songs to go on with when none like the chosen one can be found.
        std::function<QList<core::Song>()> liked{};
        /// The listener's own files, in an order for listening.
        std::function<QList<core::Song>()> files{};
        /// What can be heard without the internet, in an order for listening.
        std::function<QList<core::Song>()> here{};
    };
    void setTaste(Taste taste) { m_taste = std::move(taste); }

    /// Picks again from the songs already found: the share or the taste has changed.
    void pickAnew();
    /// Takes out what may not be picked any more. An order the listener gave the picks stays.
    void leaveOutNotForMe();
    void setShare(core::Share share) { m_share = share; }

    /// Whether songs like it follow what the listener chose.
    void setGoesOn(bool goesOn);
    [[nodiscard]] bool goesOn() const { return m_goesOn; }

    [[nodiscard]] const core::Queue& queue() const { return m_queue; }
    [[nodiscard]] Player& player() const { return m_player; }
    [[nodiscard]] bool isPicking() const { return m_picking; }
    /// Why no songs like it could be found; None when they were.
    [[nodiscard]] CatalogueError pickError() const { return m_pickError; }

    /// Liked songs stand in for those that could not be found.
    [[nodiscard]] bool isFillingIn() const { return m_fillingIn; }
    /// Songs on this computer follow, as no songs like this one are known.
    [[nodiscard]] bool goesOnWithFiles() const { return m_withFiles; }

    /// How many songs are found ahead, and how many of them are ready to be heard.
    static constexpr qsizetype kLeastAhead = 5;
    static constexpr qsizetype kPrepared = 2;
    /// A list is read to its end, but not one without an end.
    static constexpr qsizetype kMostInList = 1000;
    /// After this many songs in a row that cannot be heard it stops trying.
    static constexpr int kMostFailures = 3;
    /// How long a song that cannot be heard is shown before the next one.
    static constexpr int kSecondsShown = 5;
    void setSecondsShown(int seconds) { m_secondsShown = seconds; }
    /// Until the next song takes the place of one that cannot be heard; 0 when none will.
    [[nodiscard]] int secondsToNext() const { return m_secondsToNext; }
    /// Too many songs in a row could not be heard.
    [[nodiscard]] bool hasGivenUp() const
    {
        return m_failures >= kMostFailures && m_player.state() == Player::State::Failed;
    }

    /// Finds other songs like the one the listener chose.
    void pickAgain();

Q_SIGNALS:
    /// The current song, what comes, or how it stands with finding more.
    void queueChanged();
    void secondsToNextChanged();
    void stoppedAfterSong();

private:
    void start();
    void onNextStarted();
    void onEnded();
    void onState();
    void onFailed();
    void onSecond();
    void stopCounting();
    void refresh();
    void readRest();
    void onRest(const PageAnswer& answer);
    void forgetRest();
    void findPicks();
    void ask(const core::Song& song);
    void fillIn();
    void onPicks(const SongPage& page);
    [[nodiscard]] QList<core::Song> heard() const;
    [[nodiscard]] QList<core::Song> picks(QList<core::Song> candidates) const;

    Player& m_player;
    Catalogue& m_catalogue;
    std::function<void(const QStringList&)> m_prepare;
    std::unique_ptr<SleepTimer> m_sleepTimer;
    core::Queue m_queue;
    Taste m_taste;
    /// The listener moved the picks.
    bool m_inTheirOrder = false;
    bool m_repeating = false;
    bool m_stopsAfterSong = false;
    bool m_goesOn = true;
    bool m_picking = false;
    /// The listener is waiting for the picks, or the rest of the list: nothing else is left to play.
    bool m_waiting = false;
    CatalogueError m_pickError = CatalogueError::None;
    bool m_fillingIn = false;
    bool m_withFiles = false;
    core::Share m_share = core::Share::Mix;
    /// Where the list goes on; empty once all of it is here.
    QString m_rest;
    qsizetype m_inList = 0;
    int m_lists = 0;
    /// Every song found for the one the listener chose.
    QList<core::Song> m_found;
    /// The song the picks go on from, and where more of them are.
    QString m_pickedFrom;
    QString m_more;
    /// The song the catalogue was last asked about, and how often it was asked.
    QString m_seed;
    int m_asked = 0;
    QString m_hinted;
    int m_failures = 0;
    int m_secondsShown = kSecondsShown;
    int m_secondsToNext = 0;
    QTimer m_untilNext;
};

} // namespace olivia::services
