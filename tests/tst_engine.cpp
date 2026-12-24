#include "fake_server.h"
#include "services/engine/engine.h"
#include "services/engine/engine_release.h"
#include "services/engine/sound_finder.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QNetworkAccessManager>
#include <QSignalSpy>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace olivia::services;

namespace {

QByteArray script()
{
    QFile stand(QStringLiteral(OLIVIA_TEST_DATA "/engine.sh"));
    return stand.open(QIODevice::ReadOnly) ? stand.readAll() : QByteArray();
}

QString file()
{
    return engine_release::fileName(QSysInfo::currentCpuArchitecture());
}

/// A releases page with one version, made of `program`.
void publish(FakeServer& server, const QString& version, const QByteArray& program, const QByteArray& summed)
{
    const QByteArray sum = QCryptographicHash::hash(summed, QCryptographicHash::Sha256).toHex();
    server.answer(u"/r/latest"_s, {.status = 302, .location = "/r/tag/" + version.toUtf8()});
    server.answer(u"/r/download/"_s + version + u"/SHA2-256SUMS"_s,
                  {.body = "00ff  other\n" + sum + "  " + file().toUtf8() + '\n'});
    server.answer(u"/r/download/"_s + version + u'/' + file(), {.body = program});
}

} // namespace

class EngineTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init() { m_dir = std::make_unique<QTemporaryDir>(); }

    void readsAReleasePage()
    {
        QCOMPARE(engine_release::versionFrom(QUrl(u"https://x.org/r/releases/tag/2026.12.12"_s)),
                 u"2026.12.12"_s);
        QCOMPARE(engine_release::versionFrom(QUrl(u"https://x.org/r/releases"_s)), QString());
        QVERIFY(engine_release::isNewer(u"2026.12.12"_s, u"2026.9.30"_s));
        QVERIFY(engine_release::isNewer(u"2026.12.12.1"_s, u"2026.12.12"_s));
        QVERIFY(!engine_release::isNewer(u"2026.12.12"_s, u"2026.12.12"_s));
        const QByteArray sum(64, 'A');
        QCOMPARE(engine_release::sumFor("x  y\n" + sum + "  prog\n", u"prog"_s), sum.toLower());
        QCOMPARE(engine_release::sumFor(sum + "  prog.zip\n", u"prog"_s), QByteArray());
    }

    void fetchesTheFirstCopyAndUsesIt()
    {
        FakeServer server;
        publish(server, u"2026.12.12"_s, script(), script());
        Engine engine(m_network, folder(), server.address(u"/r"_s));
        engine.start();
        QCOMPARE(engine.state(), Engine::State::Fetching);
        QTRY_COMPARE(engine.state(), Engine::State::Ready);
        QCOMPARE(engine.version(), u"2026.12.12"_s);
        QVERIFY(QFileInfo(engine.program()).isExecutable());

        // The next start uses it without asking anybody.
        const qsizetype asked = server.asked().size();
        Engine again(m_network, folder(), server.address(u"/r"_s));
        again.start();
        QCOMPARE(again.state(), Engine::State::Ready);
        QTest::qWait(50);
        QCOMPARE(server.asked().size(), asked);

        // A newer one takes its place, and the old one works meanwhile.
        publish(server, u"2026.12.20"_s, script(), script());
        again.look();
        QCOMPARE(again.state(), Engine::State::Ready);
        QTRY_COMPARE(again.version(), u"2026.12.20"_s);
    }

    void neverUsesACopyThatWasChanged()
    {
        FakeServer server;
        publish(server, u"2026.12.12"_s, "#!/bin/sh\necho bad\n", script());
        Engine engine(m_network, folder(), server.address(u"/r"_s));
        engine.start();
        QTRY_COMPARE(engine.problem(), Engine::Problem::Damaged);
        QCOMPARE(engine.state(), Engine::State::Missing);
        QVERIFY(!QFile::exists(engine.program()));

        // It can be tried again.
        publish(server, u"2026.12.12"_s, script(), script());
        engine.look();
        QTRY_COMPARE(engine.state(), Engine::State::Ready);
        QCOMPARE(engine.problem(), Engine::Problem::None);
    }

    void saysWhenItCannotFetch()
    {
        QUrl nobody;
        {
            const FakeServer server;
            nobody = server.address(u"/r"_s);
        }
        Engine engine(m_network, folder(), nobody);
        SoundFinder finder(engine, folder());
        const QSignalSpy failed(&finder, &SoundFinder::failed);
        finder.find(u"song"_s);
        engine.start();
        QTRY_COMPARE(engine.problem(), Engine::Problem::Offline);
        QCOMPARE(failed.count(), 1);
        QCOMPARE(failed.first().at(1).value<SoundError>(), SoundError::Offline);
    }

    void findsASongOnceAndRemembersIt()
    {
        const auto engine = readyEngine();
        SoundFinder finder(*engine, folder());
        const QSignalSpy found(&finder, &SoundFinder::found);
        finder.find(u"one"_s);
        QTRY_COMPARE(found.count(), 1);
        const auto sound = found.first().first().value<Sound>();
        QCOMPARE(sound.songId, u"one"_s);
        QCOMPARE(sound.url.path(), u"/one"_s);
        QCOMPARE(sound.userAgent, u"UA"_s);
        QCOMPARE(sound.readyAt.toSecsSinceEpoch(), 1700000000);
        finder.find(u"one"_s);
        QCOMPARE(found.count(), 2);
        QCOMPARE(asked(), QStringList{u"one"_s});
        finder.forget(u"one"_s);
        QVERIFY(!finder.known(u"one"_s).has_value());
    }

    void whatIsWaitedForGoesFirst()
    {
        const auto engine = readyEngine();
        SoundFinder finder(*engine, folder());
        const QSignalSpy found(&finder, &SoundFinder::found);
        finder.prepare({u"slow1"_s, u"two"_s});
        QTRY_COMPARE(asked(), QStringList{u"slow1"_s});
        finder.find(u"wanted"_s);
        QTRY_COMPARE(found.count(), 1);
        QCOMPARE(found.first().first().value<Sound>().songId, u"wanted"_s);
        // Preparing goes on, without telling anybody.
        QTRY_VERIFY(finder.known(u"two"_s).has_value());
        QCOMPARE(found.count(), 1);
        const QStringList order{u"slow1"_s, u"wanted"_s, u"two"_s};
        QCOMPARE(asked(), order);
    }

    void aRefusalRestsPreparing()
    {
        const auto engine = readyEngine();
        SoundFinder finder(*engine, folder());
        const QSignalSpy found(&finder, &SoundFinder::found);
        const QSignalSpy failed(&finder, &SoundFinder::failed);
        finder.prepare({u"refused1"_s, u"later"_s});
        QTRY_VERIFY(finder.isResting());
        QTest::qWait(100);
        QCOMPARE(asked(), QStringList{u"refused1"_s});
        QCOMPARE(failed.count(), 0);
        // The listener is still served.
        finder.find(u"now"_s);
        QTRY_COMPARE(found.count(), 1);
    }

    void saysWhyASongCannotBeHeard()
    {
        const auto engine = readyEngine();
        SoundFinder finder(*engine, folder());
        const QSignalSpy failed(&finder, &SoundFinder::failed);
        finder.find(u"gone1"_s);
        QTRY_COMPARE(failed.count(), 1);
        QCOMPARE(failed.first().at(1).value<SoundError>(), SoundError::Unavailable);
        QCOMPARE(soundErrorFrom("urlopen error [Errno -3] Temporary failure in name resolution"),
                 SoundError::Offline);
        QCOMPARE(soundErrorFrom("Sign in to confirm you\u2019re not a bot"), SoundError::Refused);
        QCOMPARE(soundErrorFrom("Sign in to confirm your age"), SoundError::Unavailable);
        QCOMPARE(soundErrorFrom("KeyError"), SoundError::Unknown);
    }

    void anAddressNearItsEndIsAskedForAgain()
    {
        qputenv("EXPIRE", QByteArray::number(QDateTime::currentSecsSinceEpoch() + 60));
        const auto engine = readyEngine();
        SoundFinder finder(*engine, folder());
        const QSignalSpy found(&finder, &SoundFinder::found);
        finder.find(u"old"_s);
        QTRY_COMPARE(found.count(), 1);
        QVERIFY(!finder.known(u"old"_s).has_value());
        qunsetenv("EXPIRE");
    }

    void anAnswerWithoutAnAddressIsNoSound()
    {
        QVERIFY(!soundFrom(u"x"_s, "NA"));
        QVERIFY(!soundFrom(u"x"_s, "{}"));
        QVERIFY(!soundFrom(u"x"_s, "{\"url\":\"file:///etc/passwd\"}"));
    }

private:
    [[nodiscard]] QString folder() const { return m_dir->filePath(u"engine"_s); }

    [[nodiscard]] QStringList asked() const
    {
        QFile notes(folder() + u"/asked"_s);
        return notes.open(QIODevice::ReadOnly)
                   ? QString::fromUtf8(notes.readAll()).split(u'\n', Qt::SkipEmptyParts)
                   : QStringList();
    }

    std::unique_ptr<Engine> readyEngine()
    {
        QDir().mkpath(folder());
        QFile program(folder() + u"/engine"_s);
        if (program.open(QIODevice::WriteOnly)) {
            program.write(script());
            program.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        }
        QFile version(folder() + u"/version"_s);
        if (version.open(QIODevice::WriteOnly)) {
            version.write("2026.12.12\n");
        }
        version.close();
        auto engine = std::make_unique<Engine>(m_network, folder(), QUrl(u"http://127.0.0.1:1"_s));
        engine->start();
        return engine;
    }

    QNetworkAccessManager m_network;
    std::unique_ptr<QTemporaryDir> m_dir;
};

QTEST_GUILESS_MAIN(EngineTest)
#include "tst_engine.moc"
