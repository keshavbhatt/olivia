// SPDX-FileCopyrightText: 2026 Keshav Bhatt (Ktechpit)
// SPDX-License-Identifier: MIT
#include "AppCatalog.h"
#include "AppLinks.h"
#include "AppStrip.h"
#include "MoreAppsView.h"

#include <QFile>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QRandomGenerator>
#include <QSet>
#include <QTest>
#include <QUrlQuery>

using namespace Qt::StringLiterals;
using ktechpit::AppCatalog;
using ktechpit::AppInfo;
using ktechpit::Package;

namespace {

AppInfo app(const QString& id)
{
    AppInfo a;
    a.id = id;
    a.name = id;
    return a;
}

QList<AppInfo> pool()
{
    return {app(u"wallpaper"_s), app(u"games"_s), app(u"dict"_s), app(u"paraphrase"_s), app(u"glate"_s)};
}

QStringList ids(const QList<AppInfo>& apps)
{
    QStringList out;
    for (const AppInfo& a : apps) {
        out << a.id;
    }
    return out;
}

} // namespace

class TestKtechpitApps : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parsesSchemaOne()
    {
        // Plain literals: moc reads "//" inside a raw string as a comment.
        const QByteArray json =
            "{\"schema\":1,\"apps\":["
            "{\"id\":\"glate\",\"name\":\"Glate\",\"summary\":\"Translate\","
            "\"tags\":[\"language\",\"text\"],\"trending\":2,\"snap\":\"glate\","
            "\"flatpak\":\"com.ktechpit.glate\",\"platforms\":[\"Linux\"]},"
            "{\"id\":\"\",\"name\":\"no id\"},"
            "{\"id\":\"x\",\"name\":\"X\",\"trending\":null,\"flatpak\":null}]}";
        bool ok = false;
        const QList<AppInfo> apps = AppCatalog::parse(json, &ok);
        QVERIFY(ok);
        QCOMPARE(apps.size(), 2);
        QCOMPARE(apps.at(0).platforms, QStringList({u"Linux"_s}));
        QCOMPARE(apps.at(0).trending, 2);
        QCOMPARE(apps.at(1).trending, 0);
        QCOMPARE(apps.at(0).flatpak, u"com.ktechpit.glate"_s);
        QVERIFY(apps.at(1).flatpak.isEmpty());
    }

    void refusesOtherSchemas()
    {
        bool ok = true;
        QVERIFY(AppCatalog::parse(R"({"schema":2,"apps":[{"id":"a","name":"A"}]})", &ok).isEmpty());
        QVERIFY(!ok);
        QVERIFY(AppCatalog::parse("not json", &ok).isEmpty());
        QVERIFY(!ok);
    }

    void bundledCatalogParses()
    {
        AppCatalog::init({}); // registers the resources
        QFile file(u":/ktechpit-apps/catalog.json"_s);
        QVERIFY(file.open(QIODevice::ReadOnly));
        bool ok = false;
        const QList<AppInfo> apps = AppCatalog::parse(file.readAll(), &ok);
        QVERIFY(ok);
        QVERIFY(apps.size() >= 10);
        for (const AppInfo& a : apps) {
            QVERIFY2(QFile::exists(u":/ktechpit-apps/icons/"_s + a.id + u".png"_s), qPrintable(a.id));
        }
    }

    void randomAppsVaryAndNeverRepeat()
    {
        const QList<AppInfo> apps = pool();
        QSet<QString> seen;
        QSet<QString> firsts;
        for (quint32 seed = 1; seed <= 200; ++seed) {
            QRandomGenerator random(seed);
            const QStringList got = ids(AppCatalog::randomApps(apps, 2, random));
            QCOMPARE(got.size(), 2);
            QCOMPARE(QSet<QString>(got.begin(), got.end()).size(), 2); // no app twice
            firsts.insert(got.first());
            for (const QString& id : got) {
                seen.insert(id);
            }
        }
        QCOMPARE(seen.size(), apps.size());   // every app comes up
        QCOMPARE(firsts.size(), apps.size()); // and any of them can lead
    }

    void trendingAppsComeUpMoreOften()
    {
        QList<AppInfo> apps = pool(); // 5 apps
        apps[2].trending = 1;         // "dict": weight 6 against 1 for each other app
        QCOMPARE(AppCatalog::weight(apps.at(2)), 6);
        QCOMPARE(AppCatalog::weight(apps.at(0)), 1);
        int first = 0;
        constexpr int kDraws = 2000;
        for (quint32 seed = 1; seed <= kDraws; ++seed) {
            QRandomGenerator random(seed);
            first += AppCatalog::randomApps(apps, 1, random).first().id == u"dict"_s ? 1 : 0;
        }
        // Expected share 6/10; an even draw would give 1/5.
        QVERIFY2(first > kDraws * 5 / 10 && first < kDraws * 7 / 10, qPrintable(QString::number(first)));
    }

    void appsTakeTurns_data()
    {
        QTest::addColumn<int>("size");
        QTest::addColumn<int>("count");
        QTest::newRow("5 apps, 2 at a time") << 5 << 2;
        QTest::newRow("6 apps, 2 at a time") << 6 << 2;
        QTest::newRow("21 apps, 2 at a time") << 21 << 2;
        QTest::newRow("7 apps, 3 at a time") << 7 << 3;
    }

    void appsTakeTurns()
    {
        QFETCH(int, size);
        QFETCH(int, count);
        QList<AppInfo> apps;
        for (int i = 0; i < size; ++i) {
            apps << app(u"app%1"_s.arg(i));
        }
        apps[2].trending = 1; // trending still waits for its turn
        apps[3].trending = 2;
        // A round takes size / count showings, rounded up. The order within a round is drawn
        // afresh, so an app first in one round may be last in the next: two rounds at most.
        const int window = 2 * ((size + count - 1) / count);
        for (quint32 seed = 1; seed <= 100; ++seed) {
            QRandomGenerator random(seed);
            QStringList shown;
            QList<QStringList> calls;
            for (int i = 0; i < 60; ++i) {
                calls << ids(AppCatalog::takeTurns(apps, count, shown, random));
                QCOMPARE(calls.last().size(), count);
                QCOMPARE(QSet<QString>(calls.last().begin(), calls.last().end()).size(), count);
            }
            for (qsizetype i = 1; i < calls.size(); ++i) {
                for (const QString& id : calls.at(i)) {
                    QVERIFY2(!calls.at(i - 1).contains(id), qPrintable(id + u" twice in a row"_s));
                }
            }
            for (qsizetype i = 0; i + window <= calls.size(); ++i) {
                QStringList seen;
                for (int k = 0; k < window; ++k) {
                    seen += calls.at(i + k);
                }
                QCOMPARE(QSet<QString>(seen.begin(), seen.end()).size(), size);
            }
        }
    }

    void turnsForgetAppsThatLeaveThePool()
    {
        QRandomGenerator random(7);
        QStringList shown{u"wallpaper"_s, u"gone"_s};
        const QStringList got = ids(AppCatalog::takeTurns(pool(), 2, shown, random));
        QVERIFY(!got.contains(u"wallpaper"_s));
        QVERIFY(!shown.contains(u"gone"_s));
        QStringList none;
        QVERIFY(AppCatalog::takeTurns({}, 2, none, random).isEmpty());
        QStringList one;
        QCOMPARE(AppCatalog::takeTurns(pool().mid(0, 1), 2, one, random).size(), 1);
        QCOMPARE(AppCatalog::takeTurns(pool().mid(0, 1), 2, one, random).size(), 1);
    }

    void randomAppsStopWhenThePoolRunsOut()
    {
        QRandomGenerator random(3);
        QCOMPARE(AppCatalog::randomApps(pool(), 50, random).size(), pool().size());
        QVERIFY(AppCatalog::randomApps(pool(), 0, random).isEmpty());
        QVERIFY(AppCatalog::randomApps({}, 3, random).isEmpty());
    }

    void iconsMissingOrMovedAreFetched()
    {
        const QUrl store(u"https://res.cloudinary.com/canonical/image/fetch/w_120/"
                         u"https%3A%2F%2Fdashboard.snapcraft.io%2Fsite_media%2Fappmedia%2F2026%2F12%2Ficon.png"_s);
        QList<AppInfo> apps{app(u"kept"_s), app(u"new"_s), app(u"moved"_s), app(u"none"_s)};
        apps[0].icon = store;
        apps[1].icon = store;
        apps[2].icon = QUrl(u"https://example.org/new-icon.png"_s);
        // The address read back from the cache matches the catalog's, however it is encoded.
        const QHash<QString, QUrl> onDisk{
            {u"kept"_s, QUrl(store.toString(QUrl::FullyEncoded))},
            {u"moved"_s, QUrl(u"https://example.org/old-icon.png"_s)},
        };
        QCOMPARE(ids(AppCatalog::iconsToFetch(apps, onDisk)), (QStringList{u"new"_s, u"moved"_s}));
    }

    void bundledAppsHaveTheirIcons()
    {
        QFile file(u":/ktechpit-apps/catalog.json"_s);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QList<AppInfo> apps = AppCatalog::parse(file.readAll());
        for (const AppInfo& a : apps) {
            QVERIFY2(QFile::exists(u":/ktechpit-apps/icons/"_s + a.id + u".png"_s), qPrintable(a.id));
        }
    }

    void getLinkFollowsThePackage()
    {
        AppInfo a = app(u"glate"_s);
        a.snap = u"glate"_s;
        a.flatpak = u"com.ktechpit.glate"_s;
        a.page = QUrl(u"https://ktechpit.com/USS/public/product.php?slug=glate"_s);

        QCOMPARE(ktechpit::AppLinks::getUrl(a, Package::Snap, u"red"_s, u"about"_s), QUrl(u"snap://glate"_s));
        QCOMPARE(ktechpit::AppLinks::getUrl(a, Package::Flatpak, u"red"_s, u"about"_s),
                 QUrl(u"appstream://com.ktechpit.glate"_s));
        QCOMPARE(ktechpit::AppLinks::getUrl(a, Package::Native, u"red"_s, u"about"_s),
                 QUrl(u"appstream://com.ktechpit.glate"_s));

        const QUrl web = ktechpit::AppLinks::getUrl(a, Package::AppImage, u"red"_s, u"about"_s);
        QCOMPARE(web.host(), u"ktechpit.com"_s);
        QCOMPARE(QUrlQuery(web).queryItemValue(u"slug"_s), u"glate"_s);
        QCOMPARE(QUrlQuery(web).queryItemValue(u"ref"_s), u"red-about"_s);

        // Not on Flathub: a Flatpak user gets the web page, a native user the snap.
        a.flatpak.clear();
        QCOMPARE(ktechpit::AppLinks::getUrl(a, Package::Flatpak, u"red"_s, u"about"_s).scheme(), u"https"_s);
        QCOMPARE(ktechpit::AppLinks::getUrl(a, Package::Native, u"red"_s, u"about"_s), QUrl(u"snap://glate"_s));
    }

    void pageUrlWithoutSource()
    {
        AppInfo a = app(u"red"_s);
        a.page = QUrl(u"https://ktechpit.com/USS/public/product.php?slug=red"_s);
        QCOMPARE(ktechpit::AppLinks::pageUrl(a, QString(), u"about"_s), a.page);
    }

    void stripCardsShareTheWidth()
    {
        AppCatalog::init({}); // the bundled catalog
        // The cards are drawn at random: enough strips that long names come up every run.
        for (int i = 0; i < 30; ++i) {
            ktechpit::AppStrip strip(u"test"_s, 2, ktechpit::AppStrip::Orientation::Horizontal);
            strip.resize(640, strip.sizeHint().height());
            strip.show();
            QVERIFY(QTest::qWaitForWindowExposed(&strip));
            const QList<QFrame*> cards = strip.findChildren<QFrame*>(u"ktechpitAppCard"_s);
            QCOMPARE(cards.size(), 2);
            const QString names = cards.at(0)->accessibleName() + u", "_s + cards.at(1)->accessibleName();
            QVERIFY2(qAbs(cards.at(0)->width() - cards.at(1)->width()) <= 1, qPrintable(names));
        }
    }

    void seeAllOpensTheHostsList()
    {
        AppCatalog::init({});
        QString askedFor;
        AppCatalog::instance()->setShowAll([&askedFor](const QString& place, QWidget*) { askedFor = place; });
        ktechpit::AppStrip strip(u"about"_s, 2, ktechpit::AppStrip::Orientation::Horizontal);
        auto* seeAll = strip.findChild<QLabel*>(u"ktechpitAppStripSeeAll"_s);
        QVERIFY(seeAll != nullptr);
        Q_EMIT seeAll->linkActivated(u"all"_s);
        QCOMPARE(askedFor, u"about"_s);
        AppCatalog::instance()->setShowAll({});
    }

    void theListFiltersAndSaysHowManyApps()
    {
        AppCatalog::init({});
        ktechpit::MoreAppsView view(u"menu"_s, 3);
        const int all = static_cast<int>(AppCatalog::instance()->allApps().size());
        QCOMPARE(view.findChildren<QFrame*>(u"ktechpitAppCard"_s).size(), all);
        QVERIFY(view.status().contains(QString::number(all)));
        auto* search = view.findChild<QLineEdit*>();
        search->setText(u"no app is called this"_s);
        QVERIFY(view.findChildren<QFrame*>(u"ktechpitAppCard"_s).isEmpty());
        search->clear();
        // Every card can be reached with Tab.
        for (QFrame* card : view.findChildren<QFrame*>(u"ktechpitAppCard"_s)) {
            QVERIFY(card->focusPolicy() & Qt::TabFocus);
        }
    }
};

QTEST_MAIN(TestKtechpitApps)
#include "tst_ktechpit_apps.moc"
