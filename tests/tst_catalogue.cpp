#include "services/catalogue/youtube_music.h"
#include "services/catalogue/youtube_music_answers.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::Credit;
using olivia::core::Song;

namespace {

QByteArray data(const char* name)
{
    QFile file(QStringLiteral(OLIVIA_TEST_DATA "/catalogue/") + QString::fromLatin1(name));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/// Answers every request with one status and body, and keeps what it was asked.
class OneAnswerServer : public QTcpServer
{
public:
    OneAnswerServer(int status, QByteArray body)
        : m_status(status)
        , m_body(std::move(body))
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* socket = nextPendingConnection();
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { read(socket); });
        });
    }

    [[nodiscard]] QUrl address() const { return QUrl(u"http://127.0.0.1:%1/v1/"_s.arg(serverPort())); }
    [[nodiscard]] QByteArray head() const { return m_asked.left(m_asked.indexOf("\r\n\r\n")); }
    [[nodiscard]] QJsonObject question() const
    {
        return QJsonDocument::fromJson(m_asked.mid(m_asked.indexOf("\r\n\r\n") + 4)).object();
    }

private:
    void read(QTcpSocket* socket)
    {
        m_asked += socket->readAll();
        if (question().isEmpty()) {
            return;
        }
        socket->write("HTTP/1.1 " + QByteArray::number(m_status) +
                      " X\r\nConnection: close\r\nContent-Length: " + QByteArray::number(m_body.size()) +
                      "\r\n\r\n" + m_body);
        socket->disconnectFromHost();
    }

    int m_status;
    QByteArray m_body;
    QByteArray m_asked;
};

} // namespace

class CatalogueTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void readsSongsFromASearch()
    {
        const SongPage page = youtube_music::songsFromSearch(data("search.json"));
        QCOMPARE(page.error, CatalogueError::None);
        QCOMPARE(page.songs.size(), 2);
        const Song& first = page.songs.first();
        QCOMPARE(first.id, u"song0000001"_s);
        QCOMPARE(first.title, u"Lantern Season"_s);
        const QList<Credit> artists{
            {u"Mira Vale"_s, u"UCmira"_s}, {u"Kavi Anand"_s, u"UCkavi"_s}, {u"Juno Harrow"_s, {}}};
        QCOMPARE(first.artists, artists);
        QCOMPARE(first.artistNames(), u"Mira Vale, Kavi Anand, Juno Harrow"_s);
        QCOMPARE(first.album, (Credit{u"Harbour Lights"_s, u"MPREb_harbour"_s}));
        QCOMPARE(first.length, 249s);
        QVERIFY(first.cover.toString().contains(u"w120"_s));
        QVERIFY(first.explicitWords);
        // An artist without a page, no album, and longer than an hour.
        const Song& second = page.songs.last();
        QCOMPARE(second.artistNames(), u"Briar Finch"_s);
        QVERIFY(second.album.name.isEmpty());
        QCOMPARE(second.length, 3723s);
        QVERIFY(!second.explicitWords);
    }

    void aSearchThatFindsNothingIsNoError()
    {
        const SongPage page = youtube_music::songsFromSearch(data("search_nothing.json"));
        QCOMPARE(page.error, CatalogueError::None);
        QVERIFY(page.songs.isEmpty());
    }

    void readsSongsThatFollow()
    {
        const SongPage page = youtube_music::songsFromRadio(data("radio.json"));
        QCOMPARE(page.error, CatalogueError::None);
        QCOMPARE(page.next, u"page-two"_s);
        QCOMPARE(page.songs.size(), 3); // the one that cannot be played is left out
        QCOMPARE(page.songs.at(0).album.name, u"Harbour Lights"_s);
        QCOMPARE(page.songs.at(1).artistNames(), u"Juno Harrow"_s); // not the views and likes
        QCOMPARE(page.songs.at(1).length, 234s);
        QVERIFY(page.songs.at(2).explicitWords);

        const SongPage more = youtube_music::songsFromRadio(data("radio_more.json"));
        QCOMPARE(more.error, CatalogueError::None);
        QCOMPARE(more.songs.size(), 1);
        QVERIFY(more.next.isEmpty());
    }

    void readsSuggestions()
    {
        const QStringList words{u"lantern season"_s, u"land of rain"_s};
        QCOMPARE(youtube_music::suggestions(data("suggestions.json")).words, words);
    }

    void anUnknownAnswerIsSaidToBeOne()
    {
        for (const QByteArray& answer :
             {QByteArray(), QByteArray("<html>"), QByteArray("[]"), QByteArray("{}")}) {
            QCOMPARE(youtube_music::songsFromSearch(answer).error, CatalogueError::Changed);
            QCOMPARE(youtube_music::songsFromRadio(answer).error, CatalogueError::Changed);
        }
        QCOMPARE(youtube_music::suggestions("<html>").error, CatalogueError::Changed);
        // Rows are there, but none can be read as a song.
        QByteArray renamed = data("search.json");
        renamed.replace("playlistItemData", "somethingElse");
        QCOMPARE(youtube_music::songsFromSearch(renamed).error, CatalogueError::Changed);
    }

    void asksWithoutTellingWhoAsks()
    {
        const OneAnswerServer server(200, data("radio.json"));
        YouTubeMusic music(m_network, u"IN"_s, server.address());
        QFuture<SongPage> future = music.songsLike(u"song0000001"_s);
        QTRY_VERIFY(future.isFinished());
        QCOMPARE(future.result().songs.size(), 2); // without the song it began from
        QVERIFY(server.head().startsWith("POST /v1/next?"));
        QVERIFY(!server.head().toLower().contains("cookie"));
        QVERIFY(!server.head().toLower().contains("olivia"));
        const QJsonObject question = server.question();
        QCOMPARE(question.value(u"playlistId").toString(), u"RDAMVMsong0000001"_s);
        QCOMPARE(question.value(u"context")[u"client"][u"gl"].toString(), u"IN"_s);
    }

    void saysWhatWentWrong_data()
    {
        QTest::addColumn<int>("status");
        QTest::addColumn<CatalogueError>("error");
        QTest::newRow("too many") << 429 << CatalogueError::Refused;
        QTest::newRow("forbidden") << 403 << CatalogueError::Refused;
        QTest::newRow("their fault") << 503 << CatalogueError::Refused;
        QTest::newRow("moved away") << 404 << CatalogueError::Changed;
    }

    void saysWhatWentWrong()
    {
        QFETCH(const int, status);
        QFETCH(const CatalogueError, error);
        const OneAnswerServer server(status, "{}");
        YouTubeMusic music(m_network, {}, server.address());
        QFuture<SongPage> future = music.searchSongs(u"x"_s);
        QTRY_VERIFY(future.isFinished());
        QCOMPARE(future.result().error, error);
    }

    void saysWhenItCannotBeReached()
    {
        QUrl nobody;
        {
            const OneAnswerServer server(200, {});
            nobody = server.address();
        }
        YouTubeMusic music(m_network, {}, nobody);
        QFuture<Suggestions> future = music.suggest(u"x"_s);
        QTRY_VERIFY(future.isFinished());
        QCOMPARE(future.result().error, CatalogueError::Offline);
    }

    // Asks the real service; by hand, since it needs the internet: OLIVIA_LIVE=1.
    void theServiceStillAnswersThisWay()
    {
        if (!qEnvironmentVariableIsSet("OLIVIA_LIVE")) {
            QSKIP("set OLIVIA_LIVE=1 to ask the real service");
        }
        constexpr int kPatienceMs = 20000;
        YouTubeMusic music(m_network, u"IN"_s);
        QFuture<SongPage> found = music.searchSongs(u"get lucky daft punk"_s);
        QTRY_VERIFY_WITH_TIMEOUT(found.isFinished(), kPatienceMs);
        QCOMPARE(found.result().error, CatalogueError::None);
        QVERIFY(found.result().songs.size() > 5);
        const Song seed = found.result().songs.first();

        QFuture<SongPage> like = music.songsLike(seed.id);
        QFuture<Suggestions> words = music.suggest(u"daft"_s);
        QTRY_VERIFY_WITH_TIMEOUT(like.isFinished() && words.isFinished(), kPatienceMs);
        QVERIFY(words.result().words.size() > 2);
        const SongPage first = like.result();
        QVERIFY(first.songs.size() > 20);
        QVERIFY(!first.next.isEmpty());
        QFuture<SongPage> more = music.more(first.next);
        QTRY_VERIFY_WITH_TIMEOUT(more.isFinished(), kPatienceMs);
        const SongPage second = more.result();
        QCOMPARE(second.error, CatalogueError::None);
        QVERIFY(!second.songs.isEmpty());

        QSet<QString> ids;
        int albums = 0;
        for (const Song& song : first.songs + second.songs) {
            QVERIFY2(!song.artists.isEmpty() && song.length > 0s && song.cover.isValid(),
                     qPrintable(song.title));
            ids.insert(song.id);
            albums += song.album.name.isEmpty() ? 0 : 1;
        }
        qInfo().noquote() << "seed" << seed.title << "|" << seed.artistNames() << "| pages"
                          << first.songs.size() << second.songs.size() << "| different" << ids.size()
                          << "| with album" << albums;
        for (int i = 0; i < 6; ++i) {
            qInfo().noquote() << "  " << first.songs.at(i).title << "|" << first.songs.at(i).artistNames()
                              << "|" << first.songs.at(i).album.name << "|"
                              << first.songs.at(i).length.count();
        }
    }

private:
    QNetworkAccessManager m_network;
};

QTEST_GUILESS_MAIN(CatalogueTest)
#include "tst_catalogue.moc"
