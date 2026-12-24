#include "fake_server.h"
#include "fake_sounds.h"
#include "services/player/player.h"

#include <QDir>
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
        VisualizerFeed& visualizer = m_player->visualizer();
        if (!visualizer.isAvailable()) {
            QSKIP("this libmpv cannot draw");
        }
        const QSignalSpy frames(&visualizer, &VisualizerFeed::levelsChanged);
        m_player->play(song(u"long"_s));
        QTRY_VERIFY(m_player->position() > 400ms);
        QCOMPARE(frames.count(), 0);
        visualizer.want(this, Visualizer::Mode::Spectrum);
        QTRY_VERIFY(frames.count() > 5);
        QCOMPARE(frames.last().at(0).value<QList<float>>().size(), Visualizer::kColumns);
        QCOMPARE(frames.last().at(1).value<QList<uint>>().size(), Visualizer::kColumns);
        visualizer.want(this, Visualizer::Mode::Wave);
        QTRY_COMPARE(frames.last().at(0).value<QList<float>>().size(), Visualizer::kWaveColumns);
        QVERIFY(frames.last().at(1).value<QList<uint>>().isEmpty());
        visualizer.want(this, Visualizer::Mode::Off);
        const qsizetype before = frames.count();
        QTest::qWait(200);
        QCOMPARE(frames.count(), before);
        QVERIFY(!visualizer.isRefused());
        m_player->seek(20s);
        QTRY_VERIFY(m_player->position() > 20100ms);
    }

    void aSongThatArrivedWholeIsCopied()
    {
        const QTemporaryDir dir;
        const QString place = dir.filePath(u"copy.mka"_s);
        QList<bool> copied;
        m_player->setCopies({.placeFor = [&place](const QString&) { return place; },
                             .done = [&copied](const QString&, bool whole) { copied.append(whole); }});
        m_player->play(song(u"long"_s));
        QTRY_COMPARE(copied, QList<bool>{true});
        QCOMPARE(m_player->state(), Player::State::Playing);
        m_sounds->sounds.insert(u"copy"_s, {.songId = u"copy"_s, .url = QUrl::fromLocalFile(place)});
        m_player->play(song(u"copy"_s));
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_VERIFY(std::chrono::abs(m_player->length() - 30s) < 100ms);
        // Begun in the middle its start is not there, and a file is here already.
        QTest::qWait(300);
        QCOMPARE(copied.size(), 1);
    }

    void aStationStopsInsteadOfPausing()
    {
        add(u"radio:x"_s, tone(30));
        int copies = 0;
        m_player->setCopies({.placeFor =
                                 [&copies](const QString&) {
                                     ++copies;
                                     return QString();
                                 },
                             .done = {}});
        m_player->play(song(u"radio:x"_s));
        QTRY_VERIFY(m_player->position() > 300ms);
        QVERIFY(m_player->isLive());
        QCOMPARE(copies, 0);
        m_player->seek(20s);
        QVERIFY(m_player->position() < 10s);
        m_player->toggle();
        QCOMPARE(m_player->state(), Player::State::Stopped);
        QCOMPARE(m_player->song().id, u"radio:x"_s);
        m_player->toggle();
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
    }

    void aStationThatGoesSilentIsTriedAgain()
    {
        add(u"radio:x"_s, tone(0.6));
        const QSignalSpy ended(m_player.get(), &Player::ended);
        m_player->play(song(u"radio:x"_s));
        QTRY_VERIFY(m_player->isTryingAgain());
        QVERIFY(m_player->isGoing());
        QTRY_COMPARE(m_player->state(), Player::State::Playing);
        QTRY_VERIFY(m_player->isTryingAgain());
        m_player->toggle();
        QCOMPARE(m_player->state(), Player::State::Stopped);
        QVERIFY(!m_player->isTryingAgain());
        QCOMPARE(ended.count(), 0);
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

    void theNextSongFollowsWithoutAPause()
    {
        // Two songs of 0.6 and 30 seconds: what passes between them is what is too much.
        m_sounds->ahead = {u"other"_s};
        for (int round = 0; round < 3; ++round) {
            m_player->play(song(u"short"_s));
            m_player->setNext(song(u"other"_s));
            QTRY_VERIFY(m_player->position() > 100ms);
            const auto began = std::chrono::steady_clock::now() - m_player->position();
            QTRY_COMPARE(m_player->song().id, u"other"_s);
            QTRY_VERIFY(m_player->position() > 300ms);
            const auto gap = std::chrono::steady_clock::now() - began - 600ms - m_player->position();
            qInfo() << "gap" << std::chrono::duration_cast<std::chrono::milliseconds>(gap).count() << "ms";
            QVERIFY(std::chrono::abs(gap) < 250ms);
        }
    }

    /// Plays two files on a real sound server, for a recording to be looked at.
    void playsForARecording()
    {
        const QString folder = qEnvironmentVariable("OLIVIA_RECORDED_FILES");
        if (folder.isEmpty()) {
            QSKIP("only by hand");
        }
        m_player = std::make_unique<Player>(*m_sounds, "pipewire");
        m_player->setSameLoudness(false);
        m_player->setFades(qEnvironmentVariableIsSet("OLIVIA_RECORDED_FADE"));
        QStringList names = QDir(folder).entryList({u"*.wav"_s});
        names.replaceInStrings(u".wav"_s, QString());
        for (const QString& name : names) {
            m_sounds->sounds.insert(
                name, {.songId = name, .url = QUrl::fromLocalFile(folder + u'/' + name + u".wav"_s)});
        }
        m_sounds->ahead = names;
        m_player->play(song(names.first()));
        qsizetype at = 0;
        const auto follow = [&] {
            m_player->setNext(++at < names.size() ? std::optional(song(names.at(at))) : std::nullopt);
        };
        follow();
        connect(m_player.get(), &Player::nextStarted, this, follow);
        QSignalSpy ended(m_player.get(), &Player::ended);
        QVERIFY(ended.wait(200000));
        disconnect(m_player.get(), nullptr, this, nullptr);
    }

    void songsFadeIntoEachOther()
    {
        m_player->setFades(true);
        m_sounds->ahead = {u"other"_s};
        const QSignalSpy next(m_player.get(), &Player::nextStarted);
        m_player->play(song(u"long"_s));
        m_player->setNext(song(u"other"_s));
        QTRY_VERIFY(m_player->position() > 200ms);
        QTRY_VERIFY(m_server->asked().contains(u"/other"_s));
        m_player->seek(23500ms);
        QTRY_COMPARE(next.count(), 1);
        // It comes in while the one before has six seconds left.
        QCOMPARE(m_player->song().id, u"other"_s);
        QCOMPARE(m_player->state(), Player::State::Playing);
        QTRY_VERIFY(m_player->position() > 500ms);
        m_player->pause();
        QTest::qWait(300);
        const auto rests = m_player->position();
        QTest::qWait(300);
        QCOMPARE(m_player->position(), rests);
        m_player->resume();
        QTRY_VERIFY(m_player->position() > rests);
        QCOMPARE(m_player->song().id, u"other"_s);
    }

    void aSongTakenBackDoesNotFollow()
    {
        m_sounds->ahead = {u"other"_s};
        const QSignalSpy ended(m_player.get(), &Player::ended);
        m_player->play(song(u"short"_s));
        m_player->setNext(song(u"other"_s));
        QTRY_VERIFY(m_player->position() > 100ms);
        m_player->setNext(std::nullopt);
        QTRY_COMPARE(ended.count(), 1);
        QCOMPARE(m_player->song().id, u"short"_s);
    }

    void aSongOfKnownLoudnessKeepsOneGain()
    {
        Leveller leveller;
        leveller.start(-8.0, 0);
        QCOMPARE(leveller.gainDb(), -6.0);
        leveller.measure(-20, 60);
        QCOMPARE(leveller.gainDb(), -6.0);
        QCOMPARE(leveller.learned(), std::optional(-20.0));
        leveller.start(-60.0, 0);
        QCOMPARE(leveller.gainDb(), Leveller::kMostGainDb);
    }

    void anUnknownSongGetsQuieterSoonAndLouderLate()
    {
        Leveller leveller;
        leveller.start(std::nullopt, 0);
        leveller.measure(-8, 1);
        QCOMPARE(leveller.gainDb(), 0.0);
        QVERIFY(!leveller.learned());
        for (int second = 0; second < 10; ++second) {
            leveller.measure(-8, 1);
        }
        QCOMPARE(leveller.gainDb(), -6.0);
        leveller.start(std::nullopt, 0);
        for (int second = 0; second < 25; ++second) {
            leveller.measure(-20, 1);
        }
        QCOMPARE(leveller.gainDb(), 0.0);
        for (int second = 0; second < 30; ++second) {
            leveller.measure(-20, 1);
        }
        QCOMPARE(leveller.gainDb(), Leveller::kMostGainDb);
        leveller.measure(-90, 1);
        QCOMPARE(leveller.learned(), std::optional(-20.0));
    }

    void eachOutputIsNamedOnce()
    {
        const auto device = [](const QString& id, const QString& name) {
            return QVariant(QVariantMap{{u"name"_s, id}, {u"description"_s, name}});
        };
        const QVariantList devices{device(u"auto"_s, u"Autoselect device"_s),
                                   device(u"pipewire/one"_s, u"Speakers"_s),
                                   device(u"pipewire"_s, u"Default"_s), device(u"pulse/one"_s, u"Speakers"_s),
                                   device(u"alsa/hw0"_s, u"Speakers"_s)};
        const QList<Output> only{{.id = u"pipewire/one"_s, .name = u"Speakers"_s}};
        QCOMPARE(outputsFrom(devices), only);
        QCOMPARE(outputsFrom(devices.sliced(4)).size(), 1);
        QVERIFY(outputsFrom({}).isEmpty());
    }

    void theEqualizerKeepsWhatWasChosen()
    {
        Equalizer first;
        const QSignalSpy changed(&first, &Equalizer::changed);
        QCOMPARE(first.preset(), 0);
        first.setGain(0, 40);
        QCOMPARE(first.gain(0), Equalizer::kMostGainDb);
        QCOMPARE(first.heardGain(0), 0.0);
        QCOMPARE(first.preset(), -1);
        first.applyPreset(1);
        first.setEnabled(true);
        QCOMPARE(changed.count(), 3);
        QCOMPARE(first.heardGain(0), 4.0);
        Equalizer second;
        second.fromText(first.toText());
        QVERIFY(second.isEnabled());
        QCOMPARE(second.preset(), 1);
        second.fromText(u"on 1 2"_s);
        QCOMPARE(second.preset(), 1);
    }

    void theEqualizerWorksWhileASongPlays()
    {
        m_player->play(song(u"long"_s));
        QTRY_VERIFY(m_player->position() > 200ms);
        m_player->equalizer().setEnabled(true);
        m_player->equalizer().applyPreset(2);
        m_player->setSameLoudness(false);
        m_player->setDimmed(0.5);
        QTRY_VERIFY(m_player->position() > 900ms);
        QCOMPARE(m_player->state(), Player::State::Playing);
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
