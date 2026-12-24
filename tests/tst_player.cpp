#include "fake_server.h"
#include "fake_sounds.h"
#include "services/player/player.h"

#include <QSignalSpy>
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
    song.title = id;
    return song;
}

} // namespace

class PlayerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_server = std::make_unique<FakeServer>();
        m_sounds = std::make_unique<FakeSounds>();
        m_player = std::make_unique<Player>(*m_sounds, "null");
        QVERIFY2(m_player->isUsable() || !qEnvironmentVariableIsSet("OLIVIA_LIBMPV"),
                 "libmpv is there and unusable");
        if (!m_player->isUsable()) {
            QSKIP("libmpv is not on this computer");
        }
        add(u"long"_s, tone(30));
        add(u"short"_s, tone(0.6));
        add(u"other"_s, tone(30));
    }

    void cleanup() { m_player.reset(); }

    void playsPausesAndSeeks()
    {
        m_player->play(song(u"long"_s));
        QCOMPARE(m_player->state(), Player::State::Starting);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_COMPARE(m_player->length(), 30s);
        QTRY_VERIFY(m_player->position() > 300ms);
        m_player->toggle();
        QCOMPARE(m_player->state(), Player::State::Paused);
        m_player->seek(20s);
        QCOMPARE(m_player->position(), 20s);
        QTest::qWait(300);
        QCOMPARE(m_player->position(), 20s);
        m_player->toggle();
        QTRY_VERIFY(m_player->position() > 20s);
        m_player->stop();
        QCOMPARE(m_player->state(), Player::State::Stopped);
        QVERIFY(m_player->song().id.isEmpty());
    }

    void theSoundIsMeasuredOnlyWhileSomebodyLooks()
    {
        Visualizer& visualizer = m_player->visualizer();
        if (!visualizer.isAvailable()) {
            QSKIP("this libmpv cannot draw");
        }
        const QSignalSpy frames(&visualizer, &Visualizer::levelsChanged);
        m_player->play(song(u"long"_s));
        QTRY_VERIFY(m_player->position() > 400ms);
        QCOMPARE(frames.count(), 0);
        visualizer.want(this, Visualizer::Mode::Spectrum);
        QTRY_VERIFY(frames.count() > 5);
        QCOMPARE(visualizer.levels().size(), Visualizer::kColumns);
        QCOMPARE(visualizer.colours().size(), Visualizer::kColumns);
        visualizer.want(this, Visualizer::Mode::Wave);
        QTRY_COMPARE(visualizer.levels().size(), Visualizer::kWaveColumns);
        QVERIFY(visualizer.colours().isEmpty());
        visualizer.want(this, Visualizer::Mode::Off);
        const qsizetype before = frames.count();
        QTest::qWait(200);
        QCOMPARE(frames.count(), before);
        QVERIFY(!visualizer.isRefused());
        m_player->seek(20s);
        QTRY_VERIFY(m_player->position() > 20100ms);
    }

    void aSongEndsByItselfMeasuredOrNot()
    {
        for (const bool measured : {true, false}) {
            m_player->setMeasures(measured);
            const QSignalSpy ended(m_player.get(), &Player::ended);
            m_player->play(song(u"short"_s));
            QTRY_COMPARE(ended.count(), 1);
        }
    }

    void theNextSongFollowsByItself()
    {
        const QSignalSpy next(m_player.get(), &Player::nextStarted);
        const QSignalSpy ended(m_player.get(), &Player::ended);
        m_player->play(song(u"short"_s));
        m_player->setNext(song(u"other"_s));
        m_sounds->prepare(u"other"_s);
        QTRY_COMPARE(next.count(), 1);
        QCOMPARE(m_player->song().id, u"other"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_VERIFY(m_player->position() > 200ms);
        QCOMPARE(ended.count(), 0);
        QCOMPARE(m_sounds->looked, QStringList{u"short"_s}); // it was queued, not looked for
    }

    void theNextSongFollowsAlsoWhenItWasNotPrepared()
    {
        m_player->play(song(u"short"_s));
        m_player->setNext(song(u"other"_s));
        QTRY_COMPARE(m_player->song().id, u"other"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
    }

    void theNextSongIsNotOpenedBeforeItsAddressWorks()
    {
        Sound late = sound(u"other"_s);
        late.readyAt = QDateTime::currentDateTime().addMSecs(900);
        m_sounds->sounds.insert(u"other"_s, late);
        m_sounds->ahead = {u"other"_s};
        m_player->play(song(u"long"_s));
        m_player->setNext(song(u"other"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTest::qWait(400);
        QVERIFY(!m_server->asked().contains(u"/other"_s));
        QTRY_VERIFY(QDateTime::currentDateTime() > late.readyAt);
        m_player->seek(29500ms);
        QTRY_COMPARE(m_player->song().id, u"other"_s);
        QTRY_VERIFY(m_player->position() > 200ms);
    }

    void aChangedNextSongIsTheOneThatPlays()
    {
        m_sounds->ahead = {u"other"_s, u"long"_s};
        m_player->play(song(u"short"_s));
        m_player->setNext(song(u"other"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        m_player->setNext(song(u"long"_s));
        QTRY_COMPARE(m_player->song().id, u"long"_s);
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QVERIFY(m_server->asked().contains(u"/long"_s));
    }

    void saysWhenNothingFollows()
    {
        const QSignalSpy ended(m_player.get(), &Player::ended);
        m_player->play(song(u"short"_s));
        QTRY_COMPARE(ended.count(), 1);
        QCOMPARE(m_player->state(), Player::State::Stopped);
    }

    void anotherSongTakesOverAtOnce()
    {
        m_player->play(song(u"long"_s));
        m_player->play(song(u"other"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QCOMPARE(m_player->song().id, u"other"_s);
        QTRY_VERIFY(m_player->position() > 300ms);
        QCOMPARE(m_player->state(), Player::State::Playing);
    }

    void aRefusedAddressIsLookedForOnceMore()
    {
        m_server->answer(u"/bad"_s, {.status = 403});
        m_sounds->sounds.insert(u"bad"_s, sound(u"bad"_s));
        m_player->play(song(u"bad"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Failed);
        QCOMPARE(m_sounds->forgotten, QStringList{u"bad"_s});
        QCOMPARE(m_sounds->looked.size(), 2);
        // It can be tried again, and plays once the address works.
        add(u"bad"_s, tone(30));
        m_player->resume();
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
    }

    void waitsUntilTheAddressWorks()
    {
        Sound late = sound(u"long"_s);
        late.readyAt = QDateTime::currentDateTime().addMSecs(2600);
        m_sounds->sounds.insert(u"long"_s, late);
        m_player->play(song(u"long"_s));
        QTest::qWait(200);
        QVERIFY(m_server->asked().isEmpty());
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QVERIFY(m_sounds->forgotten.isEmpty());
    }

    void aSongThatIsCutOffIsLookedForAgain()
    {
        const QByteArray whole = tone(30);
        add(u"cut"_s, whole);
        m_server->answer(u"/cut"_s, {.body = whole.first(20000), .promises = whole.size()});
        m_player->play(song(u"cut"_s));
        QTRY_VERIFY_WITH_TIMEOUT(m_sounds->forgotten.contains(u"cut"_s), 15000);
        QCOMPARE(m_player->song().id, u"cut"_s);
    }

    void saysWhyASongDoesNotPlay()
    {
        m_sounds->failing = {u"gone"_s};
        m_player->play(song(u"gone"_s));
        QCOMPARE(m_player->state(), Player::State::Failed);
        QCOMPARE(m_player->error(), SoundError::Unavailable);
    }

    void pausingWhileItStartsKeepsItQuiet()
    {
        m_player->play(song(u"long"_s));
        m_player->toggle();
        QTRY_COMPARE(m_player->state(), Player::State::Paused);
        QTest::qWait(300);
        QVERIFY(m_player->position() < 200ms);
        m_player->toggle();
        QTRY_VERIFY(m_player->position() > 200ms);
    }

    void keepsTheVolumeInItsRange()
    {
        const QSignalSpy changed(m_player.get(), &Player::volumeChanged);
        m_player->setVolume(140);
        QCOMPARE(m_player->volume(), 100);
        m_player->setVolume(-3);
        QCOMPARE(m_player->volume(), 0);
        m_player->setMuted(true);
        QCOMPARE(changed.count(), 2);
    }

private:
    [[nodiscard]] Sound sound(const QString& id) const
    {
        Sound sound;
        sound.songId = id;
        sound.url = m_server->address(u'/' + id);
        return sound;
    }
    void add(const QString& id, const QByteArray& wav)
    {
        m_server->answer(u'/' + id, {.body = wav});
        m_sounds->sounds.insert(id, sound(id));
    }

    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<Player> m_player;
};

QTEST_GUILESS_MAIN(PlayerTest)
#include "tst_player.moc"
