#include "core/settings/settings.h"
#include "fake_server.h"
#include "fake_sounds.h"
#include "services/library/library.h"
#include "services/network/proxies.h"
#include "services/network/proxy_door.h"
#include "services/offline/heard_songs.h"
#include "services/offline/liked_offline.h"
#include "services/offline/offline_songs.h"

#include <QFile>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia;
using core::Settings;
using core::Song;

namespace {

Song song(const QString& id, const QString& artist = u"Mira Vale"_s)
{
    Song song;
    song.id = id;
    song.title = id;
    song.artists = {{.name = artist, .id = {}}};
    return song;
}

void write(const QString& path, qsizetype bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write(QByteArray(bytes, 'x')) == bytes);
}

} // namespace

/// What the listener's choices in Settings do to the services behind them.
class ChoicesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init() { m_dir = std::make_unique<QTemporaryDir>(); }

    void aChoiceIsKeptAndTold()
    {
        const QString file = m_dir->filePath(u"olivia.conf"_s);
        {
            Settings settings(file);
            QCOMPARE(settings.quality(), Settings::Quality::Best);
            QCOMPARE(settings.heardSpace(), 1000);
            QVERIFY(settings.learns() && settings.moves() && !settings.keepsLiked());
            const QSignalSpy quality(&settings, &Settings::qualityChanged);
            const QSignalSpy proxy(&settings, &Settings::proxyChanged);
            settings.setQuality(Settings::Quality::Low);
            settings.setQuality(Settings::Quality::Low);
            QCOMPARE(quality.count(), 1);
            settings.setProxy(Settings::Proxy::ByHand, u"socks5://127.0.0.1:9050"_s);
            QCOMPARE(proxy.count(), 1);
            settings.setChartCountry(u"JP"_s);
            settings.setCountry(u"SE"_s);
            QVERIFY(settings.chartCountry().isEmpty());
        }
        const Settings settings(file);
        QCOMPARE(settings.quality(), Settings::Quality::Low);
        QCOMPARE(settings.proxy(), Settings::Proxy::ByHand);
        QCOMPARE(settings.country(), u"SE"_s);
        // It may hold a password.
        QVERIFY(!settings.toBackup().contains(u"internet/proxyAddress"_s));
    }

    void heardSongsStayUntilTheRoomIsUsedUp()
    {
        const QString folder = m_dir->filePath(u"heard"_s);
        services::HeardSongs heard(folder);
        QVERIFY(heard.placeFor(u"a"_s).isEmpty());
        heard.setMost(250);
        const QDateTime now = QDateTime::currentDateTime();
        int age = 10;
        for (const QString& id : {u"a"_s, u"b"_s}) {
            const QString place = heard.placeFor(id);
            write(place, 100);
            heard.take(place, true);
            QFile file(heard.use(id));
            QVERIFY(file.open(QIODevice::ReadWrite));
            file.setFileTime(now.addSecs(-age--), QFileDevice::FileModificationTime);
        }
        QCOMPARE(heard.bytes(), 200);
        QVERIFY(heard.placeFor(u"a"_s).isEmpty());
        // Heard again, a stays longer than b.
        QVERIFY(!heard.use(u"a"_s).isEmpty());
        const QString place = heard.placeFor(u"c"_s);
        write(place, 100);
        heard.take(place, true);
        QVERIFY(heard.has(u"a"_s) && !heard.has(u"b"_s) && heard.has(u"c"_s));
        // Half a song is none, and another quality is another file.
        write(heard.placeFor(u"d"_s), 10);
        heard.take(heard.placeFor(u"d"_s), false);
        QVERIFY(!heard.has(u"d"_s));
        heard.setQuality(u"low"_s);
        QVERIFY(!heard.has(u"a"_s));
        heard.empty();
        QCOMPARE(heard.bytes(), 0);
        QVERIFY(!QFile::exists(folder));
    }

    void whatWasLearnedCanBeForgotten()
    {
        services::Library library(m_dir->filePath(u"library.db"_s));
        const QDateTime before = QDateTime::currentDateTime().addSecs(-60);
        library.addPlay(song(u"heard"_s), 3min, before);
        library.setLiked(song(u"liked"_s, u"Asha"_s), true);
        QCOMPARE(library.known(10).size(), 2);
        library.setLearns(false);
        QVERIFY(library.known(10).isEmpty() && library.favourites(5).isEmpty());
        QVERIFY(!library.isFavoured(song(u"x"_s, u"Asha"_s)) && library.lastLearned().isEmpty());
        library.setLearns(true);
        const QSignalSpy told(&library, &services::Library::tasteChanged);
        library.forgetLearned();
        QCOMPARE(told.count(), 1);
        QCOMPARE(library.known(10).size(), 1);
        QVERIFY(library.lastLearned().isEmpty());
        QCOMPARE(library.recentlyPlayed(5).size(), 1);
        QVERIFY(library.isLiked(u"liked"_s));
        library.addPlay(song(u"heard"_s), 3min, QDateTime::currentDateTime().addSecs(1));
        QCOMPARE(library.known(10).size(), 2);
    }

    void anArtistCanBeTurnedAway()
    {
        const QString file = m_dir->filePath(u"library.db"_s);
        {
            services::Library library(file);
            library.setNotForMe({.kind = core::Kind::Artist, .id = u"UCx"_s, .title = u"Station Four"_s});
            library.setNotForMe(song(u"a"_s));
        }
        services::Library library(file);
        QVERIFY(library.isNotForMe(song(u"z"_s, u"station four"_s)));
        QVERIFY(library.isNotForMe(song(u"a"_s)) && !library.isNotForMe(song(u"b"_s)));
        QCOMPARE(library.artistsNotForMe().first().title, u"Station Four"_s);
        QCOMPARE(library.notForMe().first().id, u"a"_s);
        library.takeBackArtist(u"UCx"_s);
        QVERIFY(!library.isNotForMe(song(u"z"_s, u"Station Four"_s)));
    }

    void likedSongsAreKeptOfflineWhileItIsOn()
    {
        services::Library library(m_dir->filePath(u"library.db"_s));
        FakeSounds sounds;
        services::OfflineSongs offline(
            library.store(), sounds, [](const QString&) {}, m_dir->filePath(u"offline"_s));
        offline.setHeld(true);
        services::LikedOffline liked(library, offline);
        library.setLiked(song(u"a"_s), true);
        QVERIFY(offline.songs().isEmpty());
        liked.setOn(true);
        library.setLiked(song(u"b"_s), true);
        QCOMPARE(offline.songs().size(), 2);
        offline.keep({song(u"c"_s)}, u"Late Hours"_s);
        library.setLiked(song(u"c"_s), true);
        library.setLiked(song(u"a"_s), false);
        library.setLiked(song(u"c"_s), false);
        QCOMPARE(offline.state(u"a"_s), services::OfflineSongs::State::None);
        QCOMPARE(offline.state(u"c"_s), services::OfflineSongs::State::Waiting);
    }

    void readsTheAddressOfAProxy()
    {
        const auto socks = services::proxyFrom(u" socks5://me:p%40ss@10.0.0.1 "_s);
        QVERIFY(socks && socks->type() == QNetworkProxy::Socks5Proxy);
        QCOMPARE(socks->port(), 1080);
        QCOMPARE(socks->password(), u"p@ss"_s);
        const auto plain = services::proxyFrom(u"proxy.example:3128"_s);
        QVERIFY(plain && plain->type() == QNetworkProxy::HttpProxy);
        QCOMPARE(plain->port(), 3128);
        for (const QString& wrong :
             {QString(), u"ftp://x"_s, u"http://"_s, u"two words"_s, u"http://a/b/c"_s}) {
            QVERIFY2(!services::proxyFrom(wrong), qPrintable(wrong));
        }
    }

    void theDoorLetsInWhoKnowsThePassword()
    {
        const FakeServer server({.status = 200, .body = QByteArray(2'000'000, 'm')});
        services::ProxyDoor door;
        QVERIFY(door.address().isEmpty());
        QVERIFY(door.open(QNetworkProxy(QNetworkProxy::NoProxy)));
        const QUrl address(door.address());
        const auto ask = [&](const QByteArray& password) {
            QTcpSocket socket;
            socket.setProxy(QNetworkProxy::NoProxy);
            QByteArray all;
            connect(&socket, &QTcpSocket::readyRead, &socket, [&] {
                const bool first = all.isEmpty();
                all += socket.readAll();
                if (first && all.startsWith("HTTP/1.1 200")) {
                    socket.write("GET /song HTTP/1.1\r\n\r\n");
                }
            });
            socket.connectToHost(address.host(), static_cast<quint16>(address.port()));
            const QByteArray target = "127.0.0.1:" + QByteArray::number(server.serverPort());
            socket.write("CONNECT " + target + " HTTP/1.1\r\nProxy-Authorization: Basic " +
                         QByteArray("olivia:" + password).toBase64() + "\r\n\r\n");
            QSignalSpy gone(&socket, &QTcpSocket::disconnected);
            gone.wait();
            return all;
        };
        QVERIFY(ask("wrong").startsWith("HTTP/1.1 407"));
        QVERIFY(server.asked().isEmpty());
        QCOMPARE(ask(address.password().toLatin1()).count('m'), 2'000'000);
        door.close();
        QVERIFY(door.address().isEmpty());
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
};

QTEST_GUILESS_MAIN(ChoicesTest)
#include "tst_choices.moc"
