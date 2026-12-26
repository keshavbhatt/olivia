#include "services/catalogue/youtube_music.h"
#include "services/engine/engine.h"
#include "services/engine/engine_release.h"
#include "services/engine/sound_finder.h"
#include "services/network/proxies.h"
#include "services/playback/playback.h"
#include "services/player/player.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;

/// One song and the one after it, from the real services, without a sound. By hand, since it
/// needs the internet: OLIVIA_LIVE=1.
class LiveTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aLongPlaylistIsReadToItsEnd()
    {
        if (!qEnvironmentVariableIsSet("OLIVIA_LIVE")) {
            QSKIP("set OLIVIA_LIVE=1 to ask the real services");
        }
        constexpr int kPatienceMs = 20000;
        QNetworkAccessManager network;
        YouTubeMusic music(network, u"IN"_s);
        const auto wait = [](const auto& answer) {
            return QTest::qWaitFor([&answer] { return answer.isFinished(); }, kPatienceMs);
        };
        for (const olivia::core::Kind kind : {olivia::core::Kind::Playlist, olivia::core::Kind::Album}) {
            const bool album = kind == olivia::core::Kind::Album;
            QFuture<PageAnswer> lists = music.search(
                album ? u"100 masterpieces classical complete"_s : u"500 songs all time"_s, kind);
            QVERIFY(wait(lists));
            QVERIFY(!lists.result().page.shelves.isEmpty());
            qsizetype longest = 0;
            for (const olivia::core::Card& card : lists.result().page.shelves.first().cards.first(3)) {
                QFuture<PageAnswer> page = music.open(card.id);
                QVERIFY(wait(page));
                const qsizetype first = page.result().page.songs().size();
                qsizetype all = first;
                QString next = page.result().page.next;
                const bool goesOn = !next.isEmpty();
                while (!next.isEmpty() && all < Playback::kMostInList) {
                    QFuture<PageAnswer> more = music.morePage(next);
                    QVERIFY(wait(more));
                    const qsizetype added = more.result().page.songs().size();
                    all += added;
                    next = added == 0 ? QString() : more.result().page.next;
                }
                qInfo("%s: %lld songs at first, goes on: %d, %lld in all, kind %d", qPrintable(card.title),
                      first, goesOn, all, int(page.result().page.about.kind));
                longest = std::max(longest, all - first);
            }
            QVERIFY(album || longest > 0);
        }
    }

    void oneSongIsEnough()
    {
        if (!qEnvironmentVariableIsSet("OLIVIA_LIVE")) {
            QSKIP("set OLIVIA_LIVE=1 to ask the real services");
        }
        constexpr int kPatienceMs = 40000;
        QTemporaryDir dir;
        QNetworkAccessManager network;
        QElapsedTimer clock;
        clock.start();
        const auto tell = [&clock](const char* what) {
            qInfo("%6.1f s  %s", static_cast<double>(clock.elapsed()) / 1000, what);
        };

        Engine engine(network, dir.filePath(u"engine"_s), engine_release::home());
        engine.start();
        YouTubeMusic music(network, u"IN"_s);
        QFuture<SongPage> search = music.searchSongs(u"get lucky daft punk"_s);
        QTRY_VERIFY_WITH_TIMEOUT(search.isFinished(), kPatienceMs);
        QVERIFY(!search.result().songs.isEmpty());
        const olivia::core::Song first = search.result().songs.first();
        tell("found the song");
        QTRY_COMPARE_WITH_TIMEOUT(engine.state(), Engine::State::Ready, kPatienceMs);
        tell("the engine is ready");

        SoundFinder finder(engine, dir.filePath(u"cache"_s));
        Player player(finder, "null");
        Proxies proxies;
        if (const QString address = qEnvironmentVariable("OLIVIA_LIVE_PROXY"); !address.isEmpty()) {
            QFuture<Proxies::Answer> test = proxies.test(address);
            QTRY_VERIFY_WITH_TIMEOUT(test.isFinished(), kPatienceMs);
            QCOMPARE(test.result(), Proxies::Answer::Works);
            proxies.use(olivia::core::Settings::Proxy::ByHand, address);
            finder.setProxy(proxies.door());
            player.setProxy(proxies.door());
        }
        const QString copy = dir.filePath(u"copy.mka"_s);
        player.setCopies(
            {.placeFor = [&copy](const QString&) { return copy; },
             .done =
                 [&copy, &tell](const QString&, bool) {
                     tell(qPrintable(QString::number(QFileInfo(copy).size()) + u" bytes copied"_s));
                 }});
        QVERIFY(player.isUsable());
        const QSignalSpy failed(&finder, &SoundFinder::failed);
        const QSignalSpy next(&player, &Player::nextStarted);
        clock.restart();
        player.play(first);
        QFuture<SongPage> like = music.songsLike(first.id);
        QTRY_VERIFY_WITH_TIMEOUT(player.position() > 500ms, kPatienceMs);
        tell("half a second of it has played");
        QVERIFY(std::chrono::abs(player.length() - first.length) < 5s);

        QTRY_VERIFY_WITH_TIMEOUT(like.isFinished(), kPatienceMs);
        const olivia::core::Song second = like.result().songs.first();
        player.setNext(second);
        finder.prepare({second.id});
        QTRY_VERIFY_WITH_TIMEOUT(finder.known(second.id).has_value(), kPatienceMs);
        tell("the next song is prepared");
        QTest::qWait(
            static_cast<int>(QDateTime::currentDateTime().msecsTo(finder.known(second.id)->readyAt)) + 1000);
        player.seek(player.length() - 4s);
        clock.restart();
        QTRY_COMPARE_WITH_TIMEOUT(next.count(), 1, kPatienceMs);
        tell("the first song ended, four seconds were left");
        QTRY_VERIFY_WITH_TIMEOUT(player.position() > 500ms, kPatienceMs);
        tell("half a second of the next one has played");
        QCOMPARE(player.song().id, second.id);
        player.seek(player.length() * 6 / 10);
        QTest::qWait(3000);
        QCOMPARE(player.state(), Player::State::Playing);
        QVERIFY(player.position() > player.length() * 6 / 10);
        QCOMPARE(failed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(LiveTest)
#include "tst_live.moc"
