#include "core/music/lyrics.h"
#include "fake_server.h"
#include "services/library/library.h"
#include "services/lyrics/song_lyrics.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;
using namespace olivia::services;
using olivia::core::Lyrics;
using olivia::core::lyricsOf;
using olivia::core::Song;
using State = SongLyrics::State;

namespace {

const QString kTimed = u"[00:01.50] First of all\n[00:04.00] Then the second"_s;

Song song(const QString& id = u"tide"_s)
{
    Song song;
    song.id = id;
    song.title = u"Low Tide (feat. Someone)"_s;
    song.artists = {{.name = u"The Fernlights"_s, .id = {}}};
    song.length = 200s;
    return song;
}

QJsonObject version(int seconds, const QString& timed, const QString& plain = {},
                    const QString& title = u"Low Tide"_s)
{
    return {{u"trackName"_s, title},      {u"artistName"_s, u"The Fernlights"_s},
            {u"albumName"_s, u"Shore"_s}, {u"duration"_s, seconds},
            {u"instrumental"_s, false},   {u"syncedLyrics"_s, timed},
            {u"plainLyrics"_s, plain}};
}

FakeAnswer answer(const QJsonArray& versions)
{
    return {.body = QJsonDocument(versions).toJson()};
}

} // namespace

class LyricsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_folder = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<FakeServer>();
        start();
    }

    void linesAreReadInTheOrderTheyAreSung()
    {
        const Lyrics lyrics = lyricsOf(u"[ar: Somebody]\n[length: 03:20]\n[00:10.5][01:20.250] Again\n"
                                       "[00:05.00] <00:05.00> Before <00:06.10> it\n\n[01:00.00]\n"_s);
        QVERIFY(lyrics.timed);
        QCOMPARE(lyrics.lines.size(), 4);
        QCOMPARE(lyrics.lines.at(0).words, u"Before it"_s);
        QCOMPARE(lyrics.lines.at(1).at, 10500ms);
        QCOMPARE(lyrics.lines.at(2).words, QString());
        QCOMPARE(lyrics.lines.at(3).at, 80250ms);
        QCOMPARE(lyricsOf(lyrics.text()), lyrics);
        QCOMPARE(lineAt(lyrics, 4s), -1);
        QCOMPARE(lineAt(lyrics, 5s), 0);
        QCOMPARE(lineAt(lyrics, 70s), 2);
        QCOMPARE(lineAt(lyrics, 1h), 3);
    }

    void textWithoutTimesStaysAsItIs()
    {
        const Lyrics lyrics = lyricsOf(u"\nOne\n\n\nTwo [quietly]\n"_s);
        QVERIFY(!lyrics.timed);
        QCOMPARE(lyrics.plain(), u"One\n\nTwo [quietly]"_s);
        QVERIFY(lyricsOf({}).isEmpty());
    }

    void theRecordingIsKnownByItsLength()
    {
        m_server->answer(
            u"/api/search"_s,
            answer({version(260, u"[00:09.00] Of the long one"_s), version(201, {}, u"Without times"_s),
                    version(199, kTimed), version(200, u"[00:01.00] Another song"_s, {}, u"High Tide"_s)}));
        m_lyrics->look(song());
        QCOMPARE(m_lyrics->state(u"tide"_s), State::Looking);
        QTRY_COMPARE(m_lyrics->state(u"tide"_s), State::Found);
        QCOMPARE(m_lyrics->lyrics(u"tide"_s), lyricsOf(kTimed));
        QVERIFY(m_server->lastHead().contains("track_name=Low%20Tide&artist_name=The%20Fernlights"));
    }

    void timesOfAnotherLengthAreNotUsed()
    {
        m_server->answer(u"/api/search"_s, answer({version(260, kTimed)}));
        m_lyrics->look(song());
        QTRY_COMPARE(m_lyrics->state(u"tide"_s), State::Found);
        QVERIFY(!m_lyrics->lyrics(u"tide"_s).timed);
        QCOMPARE(m_lyrics->lyrics(u"tide"_s).lines.size(), 2);
    }

    void theyAreKept()
    {
        m_server->answer(u"/api/search"_s, answer({version(200, kTimed)}));
        m_lyrics->look(song());
        QTRY_COMPARE(m_lyrics->state(u"tide"_s), State::Found);
        start();
        m_lyrics->setOffline(true);
        m_lyrics->look(song());
        QCOMPARE(m_lyrics->lyrics(u"tide"_s), lyricsOf(kTimed));
        m_lyrics->look(song(u"other"_s));
        QCOMPARE(m_lyrics->state(u"other"_s), State::Offline);
        QCOMPARE(m_server->asked().size(), 1);
        m_lyrics->setOffline(false);
        m_lyrics->look(song(u"other"_s));
        QTRY_COMPARE(m_lyrics->state(u"other"_s), State::Found);
    }

    void thatThereAreNoneIsKeptToo()
    {
        m_server->answer(u"/api/search"_s, answer({}));
        m_lyrics->look(song());
        QTRY_COMPARE(m_lyrics->state(u"tide"_s), State::None);
        start();
        m_lyrics->look(song());
        QCOMPARE(m_lyrics->state(u"tide"_s), State::None);
        QCOMPARE(m_server->asked().size(), 1);
    }

    void aSongWithoutWordsIsKnownAsOne()
    {
        QJsonObject one = version(200, {});
        one.insert(u"instrumental"_s, true);
        m_server->answer(u"/api/search"_s, answer({one}));
        m_lyrics->look(song());
        QTRY_COMPARE(m_lyrics->state(u"tide"_s), State::None);
        start();
        m_lyrics->look(song());
        QVERIFY(m_lyrics->lyrics(u"tide"_s).instrumental);
    }

    void theListenersChoiceStays()
    {
        const Lyrics own = lyricsOf(u"Other words"_s);
        m_lyrics->choose(song(), own);
        start();
        m_lyrics->look(song());
        QCOMPARE(m_lyrics->lyrics(u"tide"_s), own);
        QVERIFY(m_server->asked().isEmpty());
    }

    void oneQuestionAtATimeAndNoneAfterTooMany()
    {
        m_server->answer(u"/api/search"_s, {.status = 429});
        m_lyrics->look(song());
        m_lyrics->look(song(u"two"_s));
        m_lyrics->look(song(u"three"_s));
        QTRY_COMPARE(m_lyrics->state(u"three"_s), State::Failed);
        QCOMPARE(m_lyrics->state(u"tide"_s), State::Failed);
        QCOMPARE(m_server->asked().size(), 1);
        m_server->answer(u"/api/search"_s, answer({version(200, kTimed)}));
        m_lyrics->look(song());
        QTRY_COMPARE(m_lyrics->state(u"tide"_s), State::Failed);
        QCOMPARE(m_server->asked().size(), 1);
    }

private:
    void start()
    {
        m_lyrics.reset();
        m_library.reset();
        m_library = std::make_unique<Library>(m_folder->filePath(u"library.db"_s));
        m_service = std::make_unique<LyricsService>(m_network, m_server->address(u"/api/"_s));
        m_lyrics = std::make_unique<SongLyrics>(m_library->store(), *m_service);
    }

    QNetworkAccessManager m_network;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<Library> m_library;
    std::unique_ptr<LyricsService> m_service;
    std::unique_ptr<SongLyrics> m_lyrics;
};

QTEST_GUILESS_MAIN(LyricsTest)
#include "tst_lyrics.moc"
