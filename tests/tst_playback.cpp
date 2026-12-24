#include "fake_server.h"
#include "fake_sounds.h"
#include "services/playback/playback.h"

#include <QPromise>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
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

/// Answers when the test says so.
class FakeCatalogue : public Catalogue
{
public:
    QFuture<SongPage> searchSongs(const QString& /*words*/) override
    {
        return QtFuture::makeReadyValueFuture(SongPage{});
    }
    QFuture<Suggestions> suggest(const QString& /*typed*/) override
    {
        return QtFuture::makeReadyValueFuture(Suggestions{});
    }
    QFuture<SongPage> songsLike(const QString& songId) override { return ask(songId); }
    QFuture<SongPage> more(const QString& next) override { return ask(next); }

    void answer(qsizetype index, const SongPage& page)
    {
        waiting.at(static_cast<size_t>(index))->addResult(page);
        waiting.at(static_cast<size_t>(index))->finish();
    }

    QStringList asked;
    std::vector<std::unique_ptr<QPromise<SongPage>>> waiting;

private:
    QFuture<SongPage> ask(const QString& what)
    {
        asked.append(what);
        waiting.push_back(std::make_unique<QPromise<SongPage>>());
        waiting.back()->start();
        return waiting.back()->future();
    }
};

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
        // The picks go on from what the listener chose.
        QCOMPARE(m_catalogue->asked.size(), 2);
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

    void aSongThatIsGoneGivesWay()
    {
        m_sounds->failing = {u"b"_s};
        const QSignalSpy skipped(m_playback.get(), &Playback::skipped);
        m_playback->play({song(u"b"_s), song(u"c"_s)}, 0);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QCOMPARE(m_player->song().id, u"c"_s);
        QCOMPARE(skipped.count(), 1);
        QCOMPARE(skipped.first().first().value<Song>().id, u"b"_s);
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
        QCOMPARE(m_sounds->looked.size(), Playback::kMostSkips + 1);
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
