#include "fake_server.h"
#include "fake_sounds.h"
#include "services/library/store.h"
#include "services/player/player.h"
#include "services/skips/not_music.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;

namespace {

const QString kSong = u"abcdefghijk"_s;

QByteArray segment(double from, double to, double length = 30)
{
    return R"({"category":"music_offtopic","actionType":"skip","segment":[)" + QByteArray::number(from) +
           ',' + QByteArray::number(to) + R"(],"videoDuration":)" + QByteArray::number(length) + '}';
}

QByteArray answer(const QByteArray& segments)
{
    return R"([{"videoID":"other_song_","segments":[)" + segment(1, 9) + R"(]},{"videoID":")" +
           kSong.toUtf8() + R"(","segments":[)" + segments + "]}]";
}

Cuts cutsIn(const QByteArray& segments)
{
    return NotMusic::cutsOf(QJsonDocument::fromJson(answer(segments)).array(), kSong, 30s);
}

} // namespace

class SkipsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_server = std::make_unique<FakeServer>();
        m_sounds = std::make_unique<FakeSounds>();
        m_store = std::make_unique<Store>(u":memory:"_s);
        m_player = std::make_unique<Player>(*m_sounds, "null");
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        m_server->answer(u"/song"_s, {.body = tone(30)});
        m_sounds->sounds.insert(kSong, {.songId = kSong, .url = m_server->address(u"/song"_s)});
        m_song.id = kSong;
        m_song.length = 30s;
        const QByteArray hash = QCryptographicHash::hash(kSong.toUtf8(), QCryptographicHash::Sha256);
        m_path = QString(u"/skips/"_s + QString::fromLatin1(hash.toHex().first(4)));
        m_skips = std::make_unique<NotMusic>(*m_store, m_network, *m_player, m_server->address(u"/skips/"_s));
    }

    void cleanup()
    {
        m_skips.reset();
        m_player.reset();
    }

    void onlyWhatFitsTheSongIsTaken()
    {
        QCOMPARE(cutsIn(segment(0, 5)), (Cuts{{.from = 0ms, .to = 5s}}));
        QCOMPARE(cutsIn(segment(20, 25) + ',' + segment(0, 5) + ',' + segment(4, 7)),
                 (Cuts{{.from = 0ms, .to = 7s}, {.from = 20s, .to = 25s}}));
        QVERIFY(cutsIn(segment(3, 3.5)).isEmpty());
        QVERIFY(cutsIn(segment(0, 5, 90)).isEmpty());
        QCOMPARE(cutsIn(segment(0, 5, 0)).size(), 1);
        QVERIFY(cutsIn(segment(0, 28)).isEmpty());
        QVERIFY(NotMusic::cutsOf({}, kSong, 30s).isEmpty());
    }

    void theStartIsPassedOver()
    {
        m_server->answer(m_path, {.body = answer(segment(0, 12))});
        m_player->play(m_song);
        QTRY_VERIFY(m_player->position() >= 12s);
        QCOMPARE(m_player->cuts().size(), 1);
        QCOMPARE(m_server->asked().count(m_path), 1);

        // Moving into the part is the listener's wish.
        m_player->seek(5s);
        QTRY_VERIFY(m_player->position() > 5500ms);
        QVERIFY(m_player->position() < 10s);

        m_player->play(m_song);
        QTRY_VERIFY(m_player->position() >= 12s);
        QCOMPARE(m_server->asked().count(m_path), 1);
    }

    void theEndLetsTheNextSongFollow()
    {
        m_server->answer(m_path, {.body = answer(segment(20, 30))});
        m_player->play(m_song);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_COMPARE(m_player->cuts().size(), 1);
        const QSignalSpy ended(m_player.get(), &Player::ended);
        m_player->seek(19500ms);
        QTRY_COMPARE(ended.size(), 1);
    }

    void turnedOffItPlaysEverything()
    {
        m_server->answer(m_path, {.body = answer(segment(0, 12))});
        m_skips->setOn(false);
        m_player->play(m_song);
        QTRY_VERIFY(m_player->position() > 500ms);
        QVERIFY(m_player->position() < 10s);
        QVERIFY(!m_server->asked().contains(m_path));
        m_skips->setOn(true);
        QTRY_VERIFY(m_player->position() >= 12s);
    }

    void whatIsKnownIsKeptAndNothingIsAskedOffline()
    {
        m_server->answer(m_path, {.body = answer(segment(0, 12))});
        m_skips->look(kSong);
        QTRY_VERIFY(m_server->asked().contains(m_path));
        QTest::qWait(100);
        m_skips = std::make_unique<NotMusic>(*m_store, m_network, *m_player, m_server->address(u"/skips/"_s));
        m_skips->setOffline(true);
        m_skips->look(u"another"_s);
        m_player->play(m_song);
        QTRY_VERIFY(m_player->position() >= 12s);
        QCOMPARE(m_server->asked().count(m_path), 1);
        QVERIFY(std::ranges::count_if(m_server->asked(),
                                      [](const QString& path) { return path.startsWith(u"/skips"_s); }) == 1);
    }

private:
    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<Store> m_store;
    std::unique_ptr<Player> m_player;
    QNetworkAccessManager m_network;
    std::unique_ptr<NotMusic> m_skips;
    olivia::core::Song m_song;
    QString m_path;
};

QTEST_GUILESS_MAIN(SkipsTest)
#include "tst_skips.moc"
