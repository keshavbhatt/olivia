#include "fake_catalogue.h"
#include "fake_server.h"
#include "fake_sounds.h"
#include "services/playback/playback.h"
#include "services/playback/sleep_timer.h"

#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::Queue;
using olivia::core::Song;

namespace {

Song song(const QString& id)
{
    Song song;
    song.id = id;
    song.title = id;
    song.artists = {{u"Artist of "_s + id, {}}};
    return song;
}

QStringList ids(const QList<Song>& songs)
{
    QStringList ids;
    for (const Song& one : songs) {
        ids.append(one.id);
    }
    return ids;
}

PageAnswer rest(const QList<Song>& songs, const QString& next = {})
{
    PageAnswer answer;
    answer.page.shelves = {{.songs = songs}};
    answer.page.next = next;
    return answer;
}

} // namespace

class PlaybackTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_server = std::make_unique<FakeServer>(FakeAnswer{.body = tone(30)});
        m_server->answer(u"/short"_s, {.body = tone(0.5)});
        m_sounds = std::make_unique<FakeSounds>();
        for (const char16_t* id : {u"a", u"b", u"c", u"d", u"e", u"f", u"g", u"h", u"short"}) {
            Sound sound;
            sound.songId = QString::fromUtf16(id);
            sound.url = m_server->address(u'/' + sound.songId);
            m_sounds->sounds.insert(sound.songId, sound);
        }
        m_catalogue = std::make_unique<FakeCatalogue>();
        m_player = std::make_unique<Player>(*m_sounds, "null");
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        m_prepared.clear();
        m_playback = std::make_unique<Playback>(*m_player, *m_catalogue,
                                                [this](const QStringList& songs) { m_prepared = songs; });
        m_playback->setSecondsShown(0);
    }

    void cleanup()
    {
        m_playback.reset();
        m_player.reset();
    }

    void oneSongIsEnough()
    {
        m_playback->play(song(u"short"_s));
        QCOMPARE(m_catalogue->asked, QStringList{u"short"_s});
        QVERIFY(m_playback->isPicking());
        m_catalogue->answer(0, {.songs = {song(u"b"_s), song(u"c"_s), song(u"d"_s)}, .next = u"page2"_s});
        QTRY_VERIFY(!m_playback->isPicking() || m_catalogue->asked.size() == 2);
        const QStringList picked{u"b"_s, u"c"_s, u"d"_s};
        QCOMPARE(ids(m_playback->queue().coming()), picked);
        const QStringList prepared{u"b"_s, u"c"_s};
        QCOMPARE(m_prepared, prepared);
        // Few are left, so it asks for more; repeats are left out.
        QCOMPARE(m_catalogue->asked.last(), u"page2"_s);
        m_catalogue->answer(1, {.songs = {song(u"c"_s), song(u"e"_s), song(u"short"_s)}});
        QTRY_COMPARE(m_playback->queue().coming().size(), 4);
        QTRY_COMPARE(m_playback->queue().current()->id, u"b"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        // With no page left, it goes on from the last song that was to come.
        QCOMPARE(m_catalogue->asked.size(), 3);
        QCOMPARE(m_catalogue->asked.last(), u"e"_s);
    }

    void itWaitsForThePicksWhenTheSongIsShorter()
    {
        m_playback->play(song(u"short"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_COMPARE(m_player->state(), Player::State::Stopped);
        m_catalogue->answer(0, {.songs = {song(u"b"_s)}});
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QCOMPARE(m_player->song().id, u"b"_s);
    }

    void anotherSongForgetsTheOldPicks()
    {
        m_playback->play(song(u"a"_s));
        m_playback->play(song(u"b"_s));
        m_catalogue->answer(0, {.songs = {song(u"c"_s)}});
        QTest::qWait(20);
        QVERIFY(m_playback->queue().coming().isEmpty());
        m_catalogue->answer(1, {.songs = {song(u"d"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"d"_s});
    }

    void aLongListNeedsNoPicksYet()
    {
        QList<Song> list;
        for (const char16_t* id : {u"a", u"b", u"c", u"d", u"e", u"f", u"g"}) {
            list.append(song(QString::fromUtf16(id)));
        }
        m_playback->play(list, 0);
        QVERIFY(m_catalogue->asked.isEmpty());
        m_playback->next();
        QVERIFY(m_catalogue->asked.isEmpty());
        m_playback->next();
        QCOMPARE(m_catalogue->asked, QStringList{u"c"_s});
    }

    void aLongListIsReadToItsEnd()
    {
        m_catalogue->pages[u"n1"_s] = rest({song(u"c"_s), song(u"d"_s)}, u"n2"_s);
        m_catalogue->pages[u"n2"_s] = rest({song(u"e"_s), song(u"f"_s), song(u"g"_s), song(u"h"_s)});
        m_playback->play({song(u"a"_s), song(u"b"_s)}, 0, u"Long"_s, u"n1"_s);
        const QStringList all{u"b"_s, u"c"_s, u"d"_s, u"e"_s, u"f"_s, u"g"_s, u"h"_s};
        QTRY_COMPARE(ids(m_playback->queue().part(Queue::Part::List)), all);
        const QStringList read{u"n1"_s, u"n2"_s};
        QCOMPARE(m_catalogue->opened, read);
        // Nothing is picked while the list still has songs.
        QVERIFY(m_catalogue->asked.isEmpty());
    }

    void aListWithoutAnEndIsReadOnlySoFar()
    {
        m_catalogue->pages[u"again"_s] = rest(QList<Song>(100, song(u"b"_s)), u"again"_s);
        m_playback->play({song(u"a"_s)}, 0, {}, u"again"_s);
        QTRY_VERIFY(m_playback->queue().coming().size() >= Playback::kMostInList);
        QTest::qWait(50);
        QCOMPARE(m_playback->queue().coming().size(), Playback::kMostInList);
    }

    void theRestOfAnOldListIsForgotten()
    {
        m_catalogue->holdsMore = true;
        m_playback->play({song(u"a"_s), song(u"b"_s)}, 0, {}, u"n1"_s);
        m_playback->play(song(u"d"_s));
        m_catalogue->answerMore(rest({song(u"c"_s)}, u"n2"_s));
        QTest::qWait(20);
        QVERIFY(m_playback->queue().coming().isEmpty());
        QCOMPARE(m_catalogue->opened, QStringList{u"n1"_s});

        m_playback->play({song(u"a"_s), song(u"b"_s)}, 0, {}, u"n1"_s);
        m_playback->clear(Queue::Part::List);
        m_catalogue->answerMore(rest({song(u"c"_s)}));
        QTest::qWait(20);
        QVERIFY(m_playback->queue().part(Queue::Part::List).isEmpty());
    }

    void itWaitsForTheRestOfTheList()
    {
        m_catalogue->holdsMore = true;
        m_playback->play({song(u"short"_s)}, 0, {}, u"n1"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_COMPARE(m_player->state(), Player::State::Stopped);
        QVERIFY(m_catalogue->asked.isEmpty());
        m_catalogue->answerMore(rest({song(u"b"_s)}));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QCOMPARE(m_player->song().id, u"b"_s);
    }

    void withoutTheRestSongsLikeItFollow()
    {
        m_playback->play({song(u"short"_s)}, 0, {}, u"gone"_s);
        QTRY_COMPARE(m_catalogue->asked, QStringList{u"short"_s});
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_COMPARE(m_player->state(), Player::State::Stopped);
        m_catalogue->answer(0, {.songs = {song(u"b"_s)}});
        QTRY_COMPARE(m_player->song().id, u"b"_s);
    }

    void aSongThatIsGoneGivesWay()
    {
        m_sounds->failing = {u"b"_s};
        m_playback->play({song(u"b"_s), song(u"c"_s)}, 0);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QCOMPARE(m_player->song().id, u"c"_s);
    }

    void aSongThatIsGoneIsShownFirst()
    {
        m_playback->setSecondsShown(2);
        m_sounds->failing = {u"b"_s};
        m_playback->play({song(u"b"_s), song(u"c"_s)}, 0);
        QCOMPARE(m_player->state(), Player::State::Failed);
        QCOMPARE(m_playback->secondsToNext(), 2);
        QTRY_COMPARE(m_playback->secondsToNext(), 1);
        QTRY_COMPARE(m_player->song().id, u"c"_s);
        QCOMPARE(m_playback->secondsToNext(), 0);
    }

    void aPauseStopsTheCountdown()
    {
        m_playback->setSecondsShown(1);
        m_sounds->failing = {u"b"_s};
        m_playback->play({song(u"b"_s), song(u"c"_s)}, 0);
        QCOMPARE(m_playback->secondsToNext(), 1);
        m_player->pause();
        QCOMPARE(m_playback->secondsToNext(), 0);
        QTest::qWait(1300);
        QCOMPARE(m_player->song().id, u"b"_s);
        QCOMPARE(m_player->state(), Player::State::Failed);
    }

    void aLastSongThatIsGoneEndsTheMusic()
    {
        m_playback->setGoesOn(false);
        m_playback->setSecondsShown(1);
        m_sounds->failing = {u"b"_s};
        m_playback->play({song(u"short"_s), song(u"b"_s)}, 0);
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Failed);
        QCOMPARE(m_playback->queue().current()->id, u"b"_s);
        QCOMPARE(m_playback->secondsToNext(), 0);
    }

    void latePicksDoNotInterruptASongHeardAgain()
    {
        m_playback->play(song(u"short"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_COMPARE(m_player->state(), Player::State::Stopped);
        m_sounds->sounds[u"short"_s].url = m_server->address(u"/a"_s);
        m_player->resume();
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        m_catalogue->answer(0, {.songs = {song(u"b"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"b"_s});
        QCOMPARE(m_player->song().id, u"short"_s);
    }

    void aStationTakesNoPicksOfTheSongBefore()
    {
        m_playback->play(song(u"a"_s));
        m_playback->play(song(u"radio:fip"_s));
        m_catalogue->answer(0, {.songs = {song(u"b"_s)}});
        QTest::qWait(20);
        QVERIFY(m_playback->queue().coming().isEmpty());
        QVERIFY(!m_playback->isPicking());
    }

    void otherPicksReplaceTheFirstOnes()
    {
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.songs = {song(u"b"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"b"_s});
        m_playback->pickAgain();
        QVERIFY(m_playback->isPicking());
        m_catalogue->answer(2, {.songs = {song(u"c"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"c"_s});
    }

    void itDoesNotSkipForEver()
    {
        QList<Song> list;
        for (int i = 0; i < 12; ++i) {
            const QString id = u"gone"_s + QString::number(i);
            m_sounds->failing.append(id);
            list.append(song(id));
        }
        m_playback->play(list, 0);
        QCOMPARE(m_player->state(), Player::State::Failed);
        QCOMPARE(m_sounds->looked.size(), Playback::kMostFailures);
    }

    void skipsToASongThatIsToCome()
    {
        m_playback->play({song(u"a"_s), song(u"b"_s), song(u"c"_s), song(u"d"_s)}, 0);
        m_playback->skipTo(Queue::Part::List, 1);
        QCOMPARE(m_playback->queue().current()->id, u"c"_s);
        QCOMPARE(ids(m_playback->queue().coming()), QStringList{u"d"_s});
        m_playback->previous();
        QCOMPARE(m_playback->queue().current()->id, u"a"_s);
    }

    void goingOnCanBeTurnedOff()
    {
        m_playback->play(song(u"a"_s));
        m_playback->setGoesOn(false);
        m_catalogue->answer(0, {.songs = {song(u"b"_s)}});
        QTest::qWait(20);
        QVERIFY(m_playback->queue().coming().isEmpty());
        m_playback->play(song(u"c"_s));
        QCOMPARE(m_catalogue->asked.size(), 1);
        m_playback->setGoesOn(true);
        QCOMPARE(m_catalogue->asked.last(), u"c"_s);
    }

    void aRepeatedSongStartsAgain()
    {
        m_playback->play(song(u"short"_s));
        m_playback->playLast(song(u"b"_s));
        m_playback->setRepeating(true);
        const QSignalSpy again(m_player.get(), &Player::nextStarted);
        QTRY_COMPARE(again.count(), 2);
        QCOMPARE(m_playback->queue().current()->id, u"short"_s);
        QCOMPARE(m_player->song().id, u"short"_s);
        m_playback->setRepeating(false);
        QTRY_COMPARE(m_player->song().id, u"b"_s);
        QCOMPARE(m_playback->queue().current()->id, u"b"_s);
    }

    void theQueueComesBackSilently()
    {
        m_playback->restore({.current = song(u"a"_s), .chosen = song(u"a"_s), .queued = {song(u"b"_s)}}, 12s);
        QCOMPARE(m_player->state(), Player::State::Stopped);
        QCOMPARE(m_player->song().id, u"a"_s);
        QCOMPARE(m_player->position(), 12s);
        QCOMPARE(m_prepared.first(), u"a"_s);
        QVERIFY(m_sounds->looked.isEmpty());
        m_player->seek(20s);
        m_player->toggle();
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_VERIFY(m_player->position() > 20s);
        QVERIFY(m_player->position() < 23s);
    }

    void anotherShareChangesThePicksAtOnce()
    {
        m_playback->setTaste({.known = [] { return QList<Song>{song(u"c"_s)}; }});
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.songs = {song(u"b"_s), song(u"c"_s), song(u"d"_s)}});
        const QStringList mix{u"b"_s, u"c"_s, u"d"_s};
        QTRY_COMPARE(ids(m_playback->queue().coming()), mix);
        m_playback->setShare(olivia::core::Share::Familiar);
        m_playback->pickAnew();
        const QStringList familiar{u"c"_s, u"b"_s, u"d"_s};
        QCOMPARE(ids(m_playback->queue().coming()), familiar);
        m_playback->setShare(olivia::core::Share::New);
        m_playback->pickAnew();
        const QStringList fresh{u"b"_s, u"d"_s};
        QCOMPARE(ids(m_playback->queue().coming()), fresh);
    }

    void picksMovedByTheListenerStayInTheirOrder()
    {
        QStringList never;
        m_playback->setTaste({.never = [&never](const Song& one) { return never.contains(one.id); }});
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.songs = {song(u"b"_s), song(u"c"_s), song(u"d"_s), song(u"e"_s)}});
        QTRY_COMPARE(m_playback->queue().coming().size(), 4);
        m_playback->move(olivia::core::Queue::Part::Picked, 3, 0);
        const QStringList moved{u"e"_s, u"b"_s, u"c"_s, u"d"_s};
        QCOMPARE(ids(m_playback->queue().coming()), moved);
        never = {u"c"_s};
        m_playback->leaveOutNotForMe();
        const QStringList left{u"e"_s, u"b"_s, u"d"_s};
        QCOMPARE(ids(m_playback->queue().coming()), left);
        m_playback->pickAnew();
        const QStringList anew{u"b"_s, u"d"_s, u"e"_s};
        QCOMPARE(ids(m_playback->queue().coming()), anew);
        m_playback->setTaste({});
    }

    void likedSongsStandInWhenNoneAreFound()
    {
        m_playback->setTaste({.liked = [] { return QList<Song>{song(u"a"_s), song(u"b"_s), song(u"c"_s)}; }});
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.error = CatalogueError::Refused});
        const QStringList liked{u"b"_s, u"c"_s};
        QTRY_COMPARE(ids(m_playback->queue().coming()), liked);
        QVERIFY(m_playback->isFillingIn());
        QCOMPARE(m_catalogue->asked.size(), 1);
        m_playback->pickAgain();
        QCOMPARE(m_catalogue->asked.size(), 2);
        m_catalogue->answer(1, {.songs = {song(u"d"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"d"_s});
        QVERIFY(!m_playback->isFillingIn());
    }

    void withoutInternetItGoesOnWithWhatIsHere()
    {
        m_playback->setTaste({.liked = [] { return QList<Song>{song(u"b"_s)}; },
                              .here = [] { return QList<Song>{song(u"a"_s), song(u"c"_s)}; }});
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.error = CatalogueError::Offline});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"c"_s});
        QVERIFY(m_playback->goesOnWithFiles() && !m_playback->isFillingIn());
    }

    void picksFollowTheTaste()
    {
        m_playback->setTaste({.heardToday = [] { return QList<Song>{song(u"b"_s)}; },
                              .never = [](const Song& one) { return one.id == u"c"_s; }});
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.songs = {song(u"b"_s), song(u"c"_s), song(u"d"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"d"_s});
        // Songs heard today are better than silence; those turned away are not.
        m_playback->play(song(u"e"_s));
        m_catalogue->answer(m_catalogue->asked.size() - 1, {.songs = {song(u"b"_s), song(u"c"_s)}});
        QTRY_COMPARE(ids(m_playback->queue().coming()), QStringList{u"b"_s});
    }

    void aSongTurnedAwayTakesItsArtistAlong()
    {
        Song same = song(u"d"_s);
        same.artists = song(u"b"_s).artists;
        m_playback->play(song(u"a"_s));
        m_catalogue->answer(0, {.songs = {song(u"b"_s), song(u"c"_s), same, song(u"e"_s)}});
        QTRY_COMPARE(m_playback->queue().coming().size(), 4);
        m_playback->turnAway(song(u"b"_s));
        const QStringList left{u"c"_s, u"e"_s};
        QCOMPARE(ids(m_playback->queue().coming()), left);
        m_playback->turnAway(song(u"a"_s));
        QCOMPARE(m_player->song().id, u"c"_s);
    }

    void theMusicCanEndWithTheSong()
    {
        SleepTimer timer(*m_playback);
        m_playback->play({song(u"a"_s), song(u"b"_s)}, 0);
        QTRY_VERIFY(m_player->position() > 100ms);
        timer.stopAfterSong();
        QCOMPARE(timer.mode(), SleepTimer::Mode::EndOfSong);
        QVERIFY(timer.left() > 25s);
        m_player->seek(29500ms);
        QTRY_COMPARE(timer.mode(), SleepTimer::Mode::Off);
        // The next one waits, and the music goes on from there by itself.
        QCOMPARE(m_player->song().id, u"b"_s);
        QCOMPARE(m_player->state(), Player::State::Stopped);
        QCOMPARE(m_playback->queue().current()->id, u"b"_s);
        m_player->resume();
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
    }

    void theMusicStopsAfterATime()
    {
        QDateTime now = QDateTime::currentDateTime();
        SleepTimer timer(*m_playback, nullptr, [&now] { return now; });
        m_playback->play(song(u"a"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        timer.start(30min);
        QCOMPARE(timer.left(), 1800s);
        timer.addTime(15min);
        QCOMPARE(timer.endsAt(), now.addSecs(45 * 60));
        now = now.addSecs((45 * 60) - 20);
        timer.look();
        QCOMPARE(timer.left(), 20s);
        QCOMPARE(m_player->volume(), 100);
        QCOMPARE(m_player->state(), Player::State::Playing);
        now = now.addSecs(3600); // the computer slept
        timer.look();
        QCOMPARE(m_player->state(), Player::State::Paused);
        QCOMPARE(timer.mode(), SleepTimer::Mode::Off);
        timer.start(15min);
        timer.turnOff();
        QCOMPARE(timer.left(), 0s);
    }

    void theHintedSongIsPreparedAfterTheNextOne()
    {
        m_playback->play({song(u"a"_s), song(u"b"_s), song(u"c"_s)}, 0);
        m_playback->hint(song(u"h"_s));
        const QStringList prepared{u"b"_s, u"h"_s, u"c"_s};
        QCOMPARE(m_prepared, prepared);
    }

private:
    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<FakeCatalogue> m_catalogue;
    std::unique_ptr<Player> m_player;
    std::unique_ptr<Playback> m_playback;
    QStringList m_prepared;
};

QTEST_GUILESS_MAIN(PlaybackTest)
#include "tst_playback.moc"
