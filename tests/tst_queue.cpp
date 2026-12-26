#include "core/music/picks.h"
#include "core/music/queue.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace olivia::core;

namespace {

Song song(const QString& id, const QString& artist = u"Mira Vale"_s, const QString& title = {})
{
    Song song;
    song.id = id;
    song.title = title.isEmpty() ? id : title;
    song.artists = {{artist, {}}};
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

} // namespace

class QueueTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void queuedSongsThenTheListThenThePicks()
    {
        Queue queue;
        queue.play({song(u"a"_s), song(u"b"_s), song(u"c"_s)}, 1);
        queue.setPicked({song(u"p"_s)});
        queue.playLast(song(u"q1"_s));
        queue.playLast(song(u"q2"_s));
        queue.playNext(song(u"q0"_s));
        QCOMPARE(queue.current()->id, u"b"_s);
        const QStringList coming{u"q0"_s, u"q1"_s, u"q2"_s, u"c"_s, u"p"_s};
        QCOMPARE(ids(queue.coming()), coming);
        for (const QString& id : coming) {
            QVERIFY(queue.next());
            QCOMPARE(queue.current()->id, id);
        }
        QVERIFY(!queue.next());
        QCOMPARE(queue.current()->id, u"p"_s);
        // The pick was not chosen by the listener.
        QCOMPARE(queue.chosen()->id, u"c"_s);
    }

    void aMixedListHoldsEverySongAndFindsItsOrderAgain()
    {
        QList<Song> list;
        for (int i = 0; i < 40; ++i) {
            list.append(song(QString::number(i)));
        }
        Queue queue;
        queue.play(list, 10);
        queue.setShuffled(true);
        const QStringList ordered = ids(list.sliced(11));
        QVERIFY(ids(queue.coming()) != ordered);
        QStringList sorted = ids(queue.coming());
        QCOMPARE(QSet(sorted.begin(), sorted.end()), QSet(ordered.begin(), ordered.end()));
        const QString heard = queue.coming().first().id;
        QVERIFY(queue.next());
        queue.setShuffled(false);
        QStringList left = ordered;
        left.removeOne(heard);
        QCOMPARE(ids(queue.coming()), left);
        // Started mixed, the songs before it have their turn as well.
        queue.setShuffled(true);
        queue.play(list, 10);
        QCOMPARE(queue.coming().size(), 39);
        QCOMPARE(queue.current()->id, u"10"_s);
    }

    void aSingleSongLeavesTheQueuedSongsAlone()
    {
        Queue queue;
        queue.play(song(u"a"_s));
        queue.playLast(song(u"q"_s));
        queue.setPicked({song(u"p"_s)});
        queue.play(song(u"b"_s));
        QCOMPARE(ids(queue.coming()), QStringList{u"q"_s});
    }

    void previousGoesBackAndNextReturns()
    {
        Queue queue;
        QVERIFY(!queue.previous());
        queue.play(song(u"a"_s));
        queue.play(song(u"b"_s));
        QVERIFY(queue.previous());
        QCOMPARE(queue.current()->id, u"a"_s);
        QVERIFY(queue.next());
        QCOMPARE(queue.current()->id, u"b"_s);
        QCOMPARE(ids(queue.played()), QStringList{u"a"_s});
    }

    void versionsOfASongAreTheSameSong_data()
    {
        QTest::addColumn<QString>("title");
        QTest::newRow("radio edit") << u"Paper Suns (Radio Edit)"_s;
        QTest::newRow("with a guest") << u"Paper Suns (feat. Kavi Anand) [Official Video]"_s;
        QTest::newRow("guest without brackets") << u"Paper Suns ft. Kavi Anand"_s;
        QTest::newRow("remaster") << u"Paper Suns - 2011 Remaster"_s;
        QTest::newRow("signs and case") << u"PAPER-SUNS!"_s;
    }

    void versionsOfASongAreTheSameSong()
    {
        QFETCH(const QString, title);
        const QString artist = u"Mira Vale"_s;
        QCOMPARE(songKey(song(u"x"_s, artist, title)), songKey(song(u"y"_s, artist, u"Paper Suns"_s)));
        QVERIFY(songKey(song(u"x"_s, u"Juno"_s, title)) != songKey(song(u"y"_s, artist, u"Paper Suns"_s)));
    }

    void otherSongsStayApart()
    {
        const QString artist = u"Mira Vale"_s;
        QVERIFY(songKey(song(u"x"_s, artist, u"(Intro)"_s)) != songKey(song(u"y"_s, artist, u"(Outro)"_s)));
        QVERIFY(songKey(song(u"x"_s, artist, u"नमस्ते"_s)) != songKey(song(u"y"_s, artist, u"नमस्कार"_s)));
        QVERIFY(songKey(song(u"x"_s, artist, u"Suns - Part One"_s)) !=
                songKey(song(u"y"_s, artist, u"Suns"_s)));
    }

    void songsAddedToAMixedListAreMixedToo()
    {
        QList<Song> songs;
        for (int i = 0; i < 60; ++i) {
            songs.append(song(QString::number(i)));
        }
        Queue queue;
        queue.setShuffled(true);
        queue.play(songs.first(20), 0);
        const QString next = queue.part(Queue::Part::List).first().id;
        queue.addToList(songs.sliced(20));
        const QStringList mixed = ids(queue.part(Queue::Part::List));
        QCOMPARE(mixed.size(), 59);
        // The next one may be prepared already.
        QCOMPARE(mixed.first(), next);
        QVERIFY(mixed.sliced(19) != ids(songs.sliced(20)));
        queue.setShuffled(false);
        QCOMPARE(ids(queue.part(Queue::Part::List)), ids(songs.sliced(1)));
    }

    void picksLeaveOutWhatWasHeard()
    {
        const QList<Song> heard{song(u"h1"_s, u"A"_s, u"One"_s)};
        const QList<Song> candidates{song(u"h1"_s, u"B"_s, u"Renamed"_s),
                                     song(u"x1"_s, u"A"_s, u"One (Live)"_s), song(u"x2"_s, u"B"_s, u"Two"_s),
                                     song(u"x3"_s, u"B"_s, u"Two (Remix)"_s),
                                     song(u"x4"_s, u"C"_s, u"Two"_s)};
        const QStringList left{u"x2"_s, u"x4"_s};
        QCOMPARE(ids(picksFrom(candidates, heard)), left);
    }

    void whatIsFavouredComesEarlierButNotAlone()
    {
        QList<Song> songs;
        for (int i = 0; i < 20; ++i) {
            songs.append(song(QString::number(i), i % 10 == 9 ? u"Liked"_s : u"Other"_s));
        }
        const QStringList sorted =
            ids(favouredFirst(songs, [](const Song& one) { return one.artists.first().name == u"Liked"_s; }));
        QCOMPARE(sorted.size(), 20);
        QCOMPARE(sorted.indexOf(u"9"_s), 2);
        QCOMPARE(sorted.indexOf(u"19"_s), 12);
        QCOMPARE(sorted.first(), u"0"_s);
    }

    void theShareSaysHowManyAreKnown()
    {
        const QList<Song> found{song(u"n1"_s, u"A"_s), song(u"k1"_s, u"B"_s), song(u"n2"_s, u"C"_s),
                                song(u"n3"_s, u"D"_s)};
        const QList<Song> known{song(u"k1"_s, u"B"_s), song(u"k2"_s, u"A"_s), song(u"far"_s, u"Z"_s)};
        const QStringList familiar{u"k1"_s, u"k2"_s, u"n1"_s, u"n2"_s, u"n3"_s};
        const QStringList mix{u"n1"_s, u"k1"_s, u"n2"_s, u"k2"_s, u"n3"_s};
        const QStringList fresh{u"n1"_s, u"n2"_s, u"n3"_s};
        QCOMPARE(ids(sharedOut(found, known, Share::Familiar)), familiar);
        QCOMPARE(ids(sharedOut(found, known, Share::Mix)), mix);
        QCOMPARE(ids(sharedOut(found, known, Share::New)), fresh);
        // Known songs are better than none.
        QCOMPARE(sharedOut(found, found, Share::New).size(), 4);
        QCOMPARE(sharedOut(found, {}, Share::Mix), found);
    }

    void noArtistFollowsItself()
    {
        const QList<Song> heard{song(u"h"_s, u"A"_s)};
        const QList<Song> candidates{song(u"1"_s, u"A"_s), song(u"2"_s, u"A"_s), song(u"3"_s, u"B"_s),
                                     song(u"4"_s, u"C"_s)};
        const QStringList order{u"3"_s, u"1"_s, u"4"_s, u"2"_s};
        QCOMPARE(ids(picksFrom(candidates, heard)), order);
        // With nobody to go between, it still plays.
        QCOMPARE(picksFrom({song(u"1"_s, u"A"_s), song(u"2"_s, u"A"_s)}, heard).size(), 2);
    }
};

QTEST_APPLESS_MAIN(QueueTest)
#include "tst_queue.moc"
