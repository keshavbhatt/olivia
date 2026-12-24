#include "fake_catalogue.h"
#include "fake_server.h"
#include "fake_sounds.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/files/own_sounds.h"
#include "services/library/library.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"

#include <QBuffer>
#include <QImage>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace olivia;
using services::OfflineSongs;
using State = OfflineSongs::State;

class OfflineTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        m_server = std::make_unique<FakeServer>();
        m_sounds = std::make_unique<FakeSounds>();
        m_library = std::make_unique<services::Library>(m_dir->filePath(u"library.db"_s));
        m_prepared.clear();
        open();
    }

    void cleanup()
    {
        m_offline.reset();
        m_library.reset();
    }

    void songsAreFetchedOneAfterAnother()
    {
        // Larger than one part.
        const QByteArray large(9 * 1024 * 1024, 'a');
        offer(u"a"_s, large);
        offer(u"b"_s, "short");
        m_offline->keep({song(u"a"_s), song(u"b"_s)}, u"Late Hours"_s);
        QCOMPARE(m_offline->batch().name, u"Late Hours"_s);
        QCOMPARE(m_offline->batch().total, 2);
        QTRY_COMPARE(m_offline->keptCount(), 2);
        QCOMPARE(m_server->asked(), (QStringList{u"/a"_s, u"/a"_s, u"/a"_s, u"/b"_s}));
        QCOMPARE(m_offline->bytes(), large.size() + 5);
        QFile file(m_offline->pathOf(u"a"_s));
        QVERIFY(file.open(QIODevice::ReadOnly) && file.readAll() == large);
        QVERIFY(m_offline->current().isEmpty() && m_offline->batch().name.isEmpty());
        QCOMPARE(m_offline->songs().first().id, u"b"_s);
        // What is there is not fetched again; the listener's own files need no copy.
        m_offline->keep({song(u"a"_s), song(u"file:1"_s)}, u"Again"_s);
        QCOMPARE(m_offline->waiting(), 0);
        QCOMPARE(m_server->asked().size(), 4);
    }

    void aKeptSongIsHeardFromItsCopy()
    {
        offer(u"a"_s, "sound");
        m_offline->keep({song(u"a"_s)}, u"One"_s);
        QTRY_VERIFY(m_offline->isKept(u"a"_s));
        services::OwnFiles files(m_library->store(), {});
        services::OwnSounds all(files, *m_offline, *m_sounds);
        QSignalSpy found(&all, &services::SoundSource::found);
        all.find(u"a"_s);
        QCOMPARE(found.size(), 1);
        QVERIFY(found.first().first().value<services::Sound>().url.isLocalFile());
        QVERIFY(m_sounds->looked.isEmpty());
        QVERIFY(QFile::remove(m_offline->pathOf(u"a"_s)));
        all.find(u"a"_s);
        QCOMPARE(m_sounds->looked, QStringList{u"a"_s});
    }

    void itGoesOnAtTheNextStart()
    {
        m_offline->keep({song(u"a"_s), song(u"b"_s)}, u"Late Hours"_s);
        QCOMPARE(m_prepared, QStringList{u"a"_s});
        m_offline.reset();
        offer(u"a"_s, "one");
        offer(u"b"_s, "two");
        open();
        QTRY_COMPARE(m_offline->keptCount(), 2);
        // A copy that somebody deleted is fetched again.
        QVERIFY(QFile::remove(m_offline->pathOf(u"b"_s)));
        m_offline.reset();
        open();
        QTRY_COMPARE(m_offline->keptCount(), 2);
        QVERIFY(QFile::exists(m_offline->pathOf(u"b"_s)));
    }

    void aSongThatCannotBeHadLetsTheOthersPass()
    {
        offer(u"b"_s, "two");
        m_offline->keep({song(u"a"_s), song(u"b"_s), song(u"c"_s)}, u"Three"_s);
        Q_EMIT m_sounds->notPrepared(u"a"_s, services::SoundError::Unavailable);
        QTRY_VERIFY(m_offline->isKept(u"b"_s));
        QCOMPARE(m_offline->state(u"a"_s), State::Failed);
        // An address that is refused is asked for anew, once.
        sound(u"c"_s);
        Q_EMIT m_sounds->prepared(u"c"_s);
        QTRY_COMPARE(m_sounds->forgotten, QStringList{u"c"_s});
        Q_EMIT m_sounds->prepared(u"c"_s);
        QTRY_COMPARE(m_offline->state(u"c"_s), State::Failed);
        offer(u"a"_s, "one");
        m_offline->retry(u"a"_s);
        QTRY_VERIFY(m_offline->isKept(u"a"_s));
    }

    void aSongLookedForToBeHeardDoesNotHoldUpTheOthers()
    {
        offer(u"b"_s, "two");
        m_offline->keep({song(u"a"_s), song(u"b"_s)}, u"Two"_s);
        Q_EMIT m_sounds->failed(u"a"_s, services::SoundError::Unavailable);
        QTRY_VERIFY(m_offline->isKept(u"b"_s));
        QCOMPARE(m_offline->state(u"a"_s), State::Failed);
    }

    void withoutInternetItWaits()
    {
        m_offline->keep({song(u"a"_s)}, u"One"_s);
        Q_EMIT m_sounds->notPrepared(u"a"_s, services::SoundError::Offline);
        QCOMPARE(m_offline->problem(), OfflineSongs::Problem::Offline);
        QCOMPARE(m_offline->state(u"a"_s), State::Waiting);
        offer(u"a"_s, "one");
        m_offline->retry();
        QTRY_VERIFY(m_offline->isKept(u"a"_s));
        m_offline->setHeld(true);
        offer(u"b"_s, "two");
        m_offline->keep({song(u"b"_s)}, u"Two"_s);
        QTest::qWait(50);
        QCOMPARE(m_offline->state(u"b"_s), State::Waiting);
        m_offline->setHeld(false);
        QTRY_VERIFY(m_offline->isKept(u"b"_s));
    }

    void withoutRoomItWaits()
    {
        QFile inTheWay(m_dir->filePath(u"offline"_s));
        QVERIFY(inTheWay.open(QIODevice::WriteOnly));
        inTheWay.close();
        offer(u"a"_s, "one");
        m_offline->keep({song(u"a"_s)}, u"One"_s);
        QTRY_COMPARE(m_offline->problem(), OfflineSongs::Problem::DiskFull);
        QCOMPARE(m_offline->state(u"a"_s), State::Waiting);
        QVERIFY(inTheWay.remove());
        m_offline->retry();
        QTRY_VERIFY(m_offline->isKept(u"a"_s));
    }

    void songsAreTakenOffAgain()
    {
        offer(u"a"_s, "one");
        m_offline->keep({song(u"a"_s), song(u"b"_s), song(u"c"_s)}, u"Late Hours"_s);
        QTRY_VERIFY(m_offline->isKept(u"a"_s));
        const QString file = m_offline->pathOf(u"a"_s);
        m_offline->stop(u"Late Hours"_s);
        QCOMPARE(m_offline->waiting(), 0);
        QCOMPARE(m_offline->keptCount(), 1);
        m_offline->removeAll();
        QVERIFY(m_offline->songs().isEmpty());
        QVERIFY(!QFile::exists(file));
        QVERIFY(QDir(m_dir->filePath(u"offline"_s)).isEmpty());
    }

    void coversOfKeptSongsLast()
    {
        QImage image(20, 20, QImage::Format_RGB32);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        QVERIFY(image.save(&buffer, "PNG"));
        m_server->answer(u"/cover"_s, {.body = png});
        const QUrl cover = m_server->address(u"/cover"_s);
        const QString kept = m_dir->filePath(u"kept"_s);
        {
            services::Covers covers(m_dir->filePath(u"one"_s), kept);
            covers.keep(cover);
            QTRY_COMPARE(QDir(kept).entryList(QDir::Files).size(), 1);
        }
        m_server->close();
        services::Covers covers(m_dir->filePath(u"two"_s), kept);
        QSize size;
        covers.ask(cover, 100, this, [&size](const QImage& one) { size = one.size(); });
        QTRY_COMPARE(size, QSize(20, 20));
    }

    void workingOfflineAsksNothing()
    {
        FakeCatalogue catalogue;
        catalogue.found.songs = {song(u"a"_s)};
        services::Connection connection;
        services::ConnectedCatalogue all(catalogue, connection);
        QSignalSpy changed(&connection, &services::Connection::changed);
        const auto songs = [&all] {
            QFuture<services::SongPage> answer = all.searchSongs(u"words"_s);
            return QTest::qWaitFor([&answer] { return answer.isFinished(); }) ? answer.result()
                                                                              : services::SongPage();
        };
        QCOMPARE(songs().songs.size(), 1);
        QVERIFY(!connection.isOffline());
        connection.setTurnedOff(true);
        QCOMPARE(songs().error, services::CatalogueError::Offline);
        QCOMPARE(catalogue.searched.size(), 1);
        QVERIFY(connection.isOffline() && !connection.isLost());
        connection.setTurnedOff(false);
        catalogue.found = {.error = services::CatalogueError::Offline};
        songs();
        QVERIFY(connection.isLost());
        catalogue.found = {};
        songs();
        QVERIFY(!connection.isOffline());
        QCOMPARE(changed.size(), 4);
    }

private:
    static core::Song song(const QString& id)
    {
        core::Song song;
        song.id = id;
        song.title = u"Song "_s + id;
        return song;
    }
    void sound(const QString& id)
    {
        m_sounds->sounds.insert(id, {.songId = id, .url = m_server->address(u'/' + id)});
        m_sounds->ahead.append(id);
    }
    void offer(const QString& id, const QByteArray& body)
    {
        sound(id);
        m_server->answer(u'/' + id, {.body = body});
    }
    void open()
    {
        m_offline = std::make_unique<OfflineSongs>(
            m_library->store(), *m_sounds, [this](const QString& id) { m_prepared.append(id); },
            m_dir->filePath(u"offline"_s));
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<FakeSounds> m_sounds;
    std::unique_ptr<services::Library> m_library;
    std::unique_ptr<OfflineSongs> m_offline;
    QStringList m_prepared;
};

QTEST_GUILESS_MAIN(OfflineTest)
#include "tst_offline.moc"
