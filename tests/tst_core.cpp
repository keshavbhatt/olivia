#include "core/app_paths.h"
#include "core/profile.h"
#include "core/release_notes.h"
#include "core/settings/settings.h"
#include "core/single_instance.h"

#include <QJsonObject>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace olivia;
using namespace olivia::core;

class CoreTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void settingsStartWithTheirDefaults()
    {
        const Settings settings(m_dir.filePath(u"none.conf"_s));
        QCOMPARE(settings.theme(), Settings::Theme::Dark);
        QCOMPARE(settings.textSize(), 1.0);
        QVERIFY(settings.coverColours());
        QVERIFY(settings.windowGeometry().isEmpty());
    }

    void settingsAreKept()
    {
        const QString file = m_dir.filePath(u"kept.conf"_s);
        {
            Settings settings(file);
            const QSignalSpy changed(&settings, &Settings::themeChanged);
            settings.setTheme(Settings::Theme::Black);
            settings.setTheme(Settings::Theme::Black);
            QCOMPARE(changed.count(), 1);
            settings.setTextSize(1.25);
            settings.setCoverColours(false);
        }
        const Settings again(file);
        QCOMPARE(again.theme(), Settings::Theme::Black);
        QCOMPARE(again.textSize(), 1.25);
        QVERIFY(!again.coverColours());
    }

    void aValueThatMakesNoSenseReadsAsTheDefault()
    {
        const QString file = m_dir.filePath(u"odd.conf"_s);
        {
            QSettings raw(file, QSettings::IniFormat);
            raw.setValue(u"appearance/theme"_s, u"plaid"_s);
            raw.setValue(u"appearance/textSize"_s, u"huge"_s);
        }
        Settings settings(file);
        QCOMPARE(settings.theme(), Settings::Theme::Dark);
        QCOMPARE(settings.textSize(), 1.0);
        settings.setTextSize(9);
        QCOMPARE(settings.textSize(), 1.5);
    }

    void readsTheChangelog()
    {
        const QList<ReleaseNotes> notes = releaseNotesFrom(
            u"# Changelog\n\nNot part of a version.\n\n## [2.1.0] - unreleased\n\nTwo\nlines.\n\n### "
            u"Added\n\n"
            "- **Bold** and `code`,\n  going on.\n- A [link](https://example.com).\n\n### Fixed\n\n- One.\n\n"
            "## [2.0.0] - 2027-01-01\n\nFirst.\n"_s);
        QCOMPARE(notes.size(), 2);
        QCOMPARE(notes.first().version, u"2.1.0"_s);
        QCOMPARE(notes.first().intro, u"Two lines."_s);
        QCOMPARE(notes.first().groups.size(), 2);
        QCOMPARE(notes.first().groups.first().kind, u"Added"_s);
        const QStringList added{u"Bold and code, going on."_s, u"A link."_s};
        QCOMPARE(notes.first().groups.first().changes, added);
        QCOMPARE(notes.last().intro, u"First."_s);
        QVERIFY(releaseNotesFrom({}).isEmpty());
    }

    void profilesKeepApart()
    {
        QVERIFY(isValidProfileName(u"scratch"_s));
        QVERIFY(!isValidProfileName(u"../x"_s));
        QVERIFY(!isValidProfileName(QString()));
        QCOMPARE(applicationNameFor(u"olivia"_s, {}), u"olivia"_s);
        QCOMPARE(applicationNameFor(u"olivia"_s, u"scratch"_s), u"olivia-scratch"_s);
    }

    void aSnapSharesWhatIsLargeBetweenItsVersions()
    {
        const auto forget = qScopeGuard([] {
            qunsetenv("SNAP_USER_COMMON");
            qunsetenv("SNAP_NAME");
        });
        qunsetenv("SNAP_USER_COMMON");
        QCOMPARE(core::paths::largeDataDir(), core::paths::dataDir());
        qputenv("SNAP_USER_COMMON", "/somewhere/common");
        qputenv("SNAP_NAME", "terminal");
        QCOMPARE(core::paths::largeDataDir(), core::paths::dataDir());
        qputenv("SNAP_NAME", "olivia");
        QCOMPARE(core::paths::largeDataDir(),
                 QString(u"/somewhere/common/"_s + QCoreApplication::applicationName()));
    }

    void aSecondStartSpeaksToTheFirst()
    {
        const QString key = m_dir.filePath(u"instance"_s);
        const SingleInstance first(key);
        QVERIFY(first.isPrimary());
        QSignalSpy received(&first, &SingleInstance::commandReceived);
        const SingleInstance second(key);
        QVERIFY(second.isSecondary());
        QVERIFY(second.sendToPrimary({{u"command"_s, u"activate"_s}}));
        QTRY_COMPARE(received.count(), 1);
        QCOMPARE(received.first().first().toJsonObject().value(u"command"_s).toString(), u"activate"_s);
    }

private:
    QTemporaryDir m_dir;
};

QTEST_GUILESS_MAIN(CoreTest)
#include "tst_core.moc"
