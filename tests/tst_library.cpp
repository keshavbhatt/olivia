#include "fake_server.h"
#include "fake_sounds.h"
#include "services/library/library.h"
#include "services/library/listening_log.h"
#include "services/player/player.h"

#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::Song;

namespace {

Song song(const QString& id)
{
    Song song;
    song.id = id;
    song.title = u"Title of "_s + id;
    song.artists = {{u"Mira \"Vale\""_s, u"artist1"_s}, {u"नूर"_s, {}}};
    song.album = {u"Low Tide Letters"_s, u"album1"_s};
    song.length = 238s;
    song.cover = QUrl(u"https://example.org/a%20b=w544-h544"_s);
    song.explicitWords = true;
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

class LibraryTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_file = m_dir->filePath(u"library.db"_s);
    }

    void likesAreThereAgain()
    {
        {
            Library library(m_file);
            QVERIFY(library.isKept());
            const QSignalSpy changed(&library, &Library::likedChanged);
            library.setLiked(song(u"a"_s), true);
            library.setLiked(song(u"b"_s), true);
            library.setLiked(song(u"b"_s), true);
            library.setLiked(song(u"c"_s), true);
            library.setLiked(song(u"a"_s), false);
            QCOMPARE(changed.count(), 4);
        }
        const Library library(m_file);
        const QStringList latestFirst{u"c"_s, u"b"_s};
        QCOMPARE(ids(library.liked()), latestFirst);
        QVERIFY(library.isLiked(u"b"_s));
        QVERIFY(!library.isLiked(u"a"_s));
        QCOMPARE(library.liked().last(), song(u"b"_s)); // with everything known of it
    }

    void whatIsKnownOfASongDoesNotGetLess()
    {
        Library library(m_file);
        library.setLiked(song(u"a"_s), true);
        Song bare;
        bare.id = u"a"_s;
        bare.title = u"Title of a"_s;
        bare.artists = song(u"a"_s).artists;
        library.addPlay(bare, 40s, QDateTime::currentDateTime());
        QCOMPARE(library.liked().first().album.name, u"Low Tide Letters"_s);
        QCOMPARE(library.liked().first().length, 238s);
    }

    void likingAndTurningAwayExcludeEachOther()
    {
        Library library(m_file);
        library.setLiked(song(u"a"_s), true);
        library.setNotForMe(song(u"a"_s));
        QVERIFY(!library.isLiked(u"a"_s));
        QVERIFY(library.isNotForMe(u"a"_s));
        library.setLiked(song(u"a"_s), true);
        QVERIFY(!library.isNotForMe(u"a"_s));
        library.setNotForMe(song(u"b"_s));
        library.takeBackNotForMe(u"b"_s);
        const Library again(m_file);
        QVERIFY(!again.isNotForMe(u"b"_s));
    }

    void likedPagesAreThereAgain()
    {
        const olivia::core::Card album{.kind = olivia::core::Kind::Album,
                                       .id = u"MPREb_1"_s,
                                       .title = u"Low Tide Letters"_s,
                                       .line = u"Mira Vale"_s,
                                       .picture = QUrl(u"https://example.org/a%20b"_s)};
        const olivia::core::Card artist{
            .kind = olivia::core::Kind::Artist, .id = u"UC1"_s, .title = u"Noor"_s};
        {
            Library library(m_file);
            const QSignalSpy changed(&library, &Library::likedPageChanged);
            library.setLiked(album, true);
            library.setLiked(album, true);
            library.setLiked(artist, true);
            QCOMPARE(changed.count(), 2);
        }
        Library library(m_file);
        QVERIFY(library.isPageLiked(u"UC1"_s));
        QCOMPARE(library.likedPages(olivia::core::Kind::Album), QList{album});
        QCOMPARE(library.likedPages(olivia::core::Kind::Artist).size(), 1);
        library.setLiked(artist, false);
        QVERIFY(library.likedPages(olivia::core::Kind::Artist).isEmpty());
    }

    void theKeptQueueFollowsEveryChange()
    {
        Library library(m_file);
        const auto check = [&](const QList<Song>& list) {
            library.keepSession({.songs = {.current = song(u"now"_s), .list = list}, .position = 1s});
            QCOMPARE(ids(library.session().songs.list), ids(list));
            QCOMPARE(ids(Library(m_file).session().songs.list), ids(list));
        };
        const QList<Song> four{song(u"a"_s), song(u"b"_s), song(u"a"_s), song(u"c"_s)};
        check(four);
        check(four);
        check(four.sliced(1));
        check(four.sliced(1) + QList{song(u"d"_s), song(u"e"_s)});
        check(four.sliced(3) + QList{song(u"d"_s), song(u"e"_s)});
        check({song(u"e"_s), song(u"c"_s)});
        check({});
        check(four);
    }

    void aVeryLongQueueIsKeptAtOnce()
    {
        Library library(m_file);
        QList<Song> songs;
        for (int i = 0; i < 20000; ++i) {
            songs.append(song(u"long"_s + QString::number(i)));
        }
        QElapsedTimer spent;
        spent.start();
        library.keepSession({.songs = {.list = songs}, .position = 1s});
        qInfo("the whole queue: %lld ms", spent.restart());
        library.keepSession({.songs = {.current = songs.first(), .list = songs.sliced(1)}, .position = 1s});
        qInfo("the next song: %lld ms", spent.elapsed());
        QVERIFY(spent.elapsed() < 500);
    }

    void aFileThatCannotBeWrittenIsTold()
    {
        {
            Library fills(m_file);
        }
        Library library(m_file);
        // No page may be added, as on a full disk.
        library.store().run(u"PRAGMA max_page_count = 1"_s);
        const QSignalSpy told(&library, &Library::notWritten);
        for (int i = 0; i < 2000 && told.isEmpty(); ++i) {
            library.setLiked(song(u"full"_s + QString::number(i)), true);
        }
        QVERIFY(!told.isEmpty());
    }

    void aLargeLibraryAnswersAtOnce()
    {
        Library library(u":memory:"_s);
        constexpr int kSongs = 3000;
        QList<Song> songs;
        for (int i = 0; i < kSongs; ++i) {
            songs.append(song(u"many"_s + QString::number(i)));
        }
        library.store().begin();
        for (const Song& one : songs) {
            library.setLiked(one, true);
        }
        QList<Library::Play> plays;
        const QDateTime now = QDateTime::currentDateTime();
        for (int i = 0; i < 6 * kSongs; ++i) {
            plays.append({.songId = songs.at(i % kSongs).id, .at = now.addSecs(-i), .heard = 60s});
        }
        library.store().commit();
        library.restorePlays(plays);
        QElapsedTimer spent;
        spent.start();
        QVERIFY(!library.favourites(14).isEmpty());
        // It took minutes while each song looked through all that was played.
        QVERIFY2(spent.elapsed() < 1000, qPrintable(QString::number(spent.elapsed())));
    }

    void favouritesAreOnePerArtist()
    {
        Library library(m_file);
        const auto by = [](const QString& id, const QString& artist) {
            Song one = song(id);
            one.artists = {{artist, {}}};
            return one;
        };
        const QDateTime now = QDateTime::currentDateTime();
        for (int i = 0; i < 2; ++i) {
            library.addPlay(by(u"a"_s, u"Mira Vale"_s), 60s, now.addSecs(-i));
        }
        library.addPlay(by(u"b"_s, u"Mira Vale"_s), 60s, now);
        library.setLiked(by(u"c"_s, u"Ida Berg"_s), true);
        library.addPlay(by(u"d"_s, u"Kavi Anand"_s), 60s, now.addDays(-90));
        const QStringList liked{u"c"_s, u"a"_s, u"d"_s};
        QCOMPARE(ids(library.favourites(5)), liked);
        QCOMPARE(library.favourites(1).size(), 1);
        QVERIFY(library.isFavoured(by(u"x"_s, u"IDA BERG"_s)));
        QVERIFY(!library.isFavoured(by(u"x"_s, u"Mira Vale"_s)));
        library.setLiked(by(u"c"_s, u"Ida Berg"_s), false);
        QVERIFY(!library.isFavoured(by(u"x"_s, u"Ida Berg"_s)));
    }

    void listsLastForAWhileAndGoWithTheHistory()
    {
        Library library(m_file);
        const QDateTime now = QDateTime::currentDateTime();
        library.addPlay(song(u"a"_s), 60s, now);
        library.keepList(u"mix 0"_s, {song(u"c"_s), song(u"b"_s)});
        const QStringList kept{u"c"_s, u"b"_s};
        QCOMPARE(ids(library.list(u"mix 0"_s, now.addSecs(-60))), kept);
        QVERIFY(library.list(u"mix 0"_s, now.addSecs(60)).isEmpty());
        QVERIFY(library.list(u"mix 1"_s, now.addSecs(-60)).isEmpty());
        library.keepList(u"mix 0"_s, {song(u"b"_s)});
        QCOMPARE(library.list(u"mix 0"_s, now.addSecs(-60)).size(), 1);

        const QList<Library::Play> plays = library.clearPlays();
        QVERIFY(library.recentlyPlayed(9).isEmpty());
        QVERIFY(library.list(u"mix 0"_s, now.addSecs(-60)).isEmpty());
        library.restorePlays(plays);
        QCOMPARE(ids(library.recentlyPlayed(9)), QStringList{u"a"_s});
    }

    void rememberWhatWasHeard()
    {
        Library library(m_file);
        const QDateTime now = QDateTime::currentDateTime();
        library.addPlay(song(u"a"_s), 200s, now.addDays(-2));
        library.addPlay(song(u"b"_s), 200s, now.addSecs(-60));
        library.addPlay(song(u"a"_s), 200s, now.addDays(-1));
        const QStringList latestFirst{u"b"_s, u"a"_s};
        QCOMPARE(ids(library.recentlyPlayed(10)), latestFirst);
        QCOMPARE(library.recentlyPlayed(1).size(), 1);
        QCOMPARE(ids(library.playedSince(now.addSecs(-3600))), QStringList{u"b"_s});
    }

    void theQueueIsThereAgain()
    {
        {
            Library library(m_file);
            library.keepSession({.songs = {.current = song(u"old"_s)}, .position = 1s});
            library.keepSession({.songs = {.current = song(u"a"_s),
                                           .chosen = song(u"c"_s),
                                           .queued = {song(u"q1"_s), song(u"q2"_s)},
                                           .list = {song(u"q1"_s)},
                                           .picked = {song(u"p"_s)},
                                           .listName = u"Liked songs"_s},
                                 .position = 83s});
        }
        const Library::Session session = Library(m_file).session();
        QCOMPARE(session.songs.current->id, u"a"_s);
        QCOMPARE(session.songs.chosen->id, u"c"_s);
        const QStringList queued{u"q1"_s, u"q2"_s};
        QCOMPARE(ids(session.songs.queued), queued);
        QCOMPARE(ids(session.songs.list), QStringList{u"q1"_s});
        QCOMPARE(ids(session.songs.picked), QStringList{u"p"_s});
        QCOMPARE(session.position, 83s);
        QCOMPARE(session.songs.listName, u"Liked songs"_s);
        QVERIFY(!Library(m_dir->filePath(u"new.db"_s)).session().songs.current);
    }

    void aDamagedFileIsLeftAloneAndTheAppGoesOn()
    {
        const QByteArray damaged(4096, 'x');
        QFile file(m_file);
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(damaged) == damaged.size());
        file.close();
        {
            Library library(m_file);
            QVERIFY(!library.isKept());
            library.setLiked(song(u"a"_s), true);
            QCOMPARE(library.liked().size(), 1);
        }
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), damaged);
    }

    void countsAfterHalfAMinuteOrHalfTheSong()
    {
        QVERIFY(!ListeningLog::counts(29s, 200s));
        QVERIFY(ListeningLog::counts(30s, 200s));
        QVERIFY(ListeningLog::counts(10s, 20s));
        QVERIFY(!ListeningLog::counts(9s, 20s));
        QVERIFY(!ListeningLog::counts(20s, 0s));
    }

    void onlyWhatWasHeardIsNoted()
    {
        FakeServer server(FakeAnswer{.body = tone(3)});
        FakeSounds sounds;
        for (const QString& id : {u"heard"_s, u"jumped"_s}) {
            Sound sound;
            sound.songId = id;
            sound.url = server.address(u'/' + id);
            sounds.sounds.insert(id, sound);
        }
        Player player(sounds, "null");
        if (!player.isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        Library library(m_file);
        const ListeningLog log(player, library);
        const QSignalSpy ended(&player, &Player::ended);
        player.play(song(u"jumped"_s));
        QTRY_COMPARE(player.length(), 3s);
        player.seek(2700ms);
        QTRY_COMPARE(ended.count(), 1);
        QVERIFY(library.recentlyPlayed(5).isEmpty());
        player.play(song(u"heard"_s));
        QTRY_COMPARE(ended.count(), 2);
        QCOMPARE(ids(library.recentlyPlayed(5)), QStringList{u"heard"_s});
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_file;
};

QTEST_GUILESS_MAIN(LibraryTest)
#include "tst_library.moc"
