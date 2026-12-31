#include "core/settings/settings.h"
#include "fake_catalogue.h"
#include "fake_sounds.h"
#include "other_parts.h"
#include "services/covers/covers.h"
#include "services/files/own_files.h"
#include "services/library/library.h"
#include "services/lyrics/song_lyrics.h"
#include "services/offline/connection.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/overlays.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/testing.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/motion.h"
#include "ui/parts/places.h"
#include "ui/parts/reach.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/main_window.h"
#include "ui/support/support_sheets.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDesktopServices>
#include <QNetworkAccessManager>
#include <QPushButton>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <functional>
#include <memory>

using namespace Qt::StringLiterals;
using namespace olivia;

class SmokeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationVersion(QStringLiteral(OLIVIA_VERSION));
        QGuiApplication::setApplicationDisplayName(u"Olivia"_s);
        m_settings = std::make_unique<core::Settings>(m_dir.filePath(u"olivia.conf"_s));
        m_look = std::make_unique<ui::Look>(*qApp, *m_settings);
        tk::ui::setAnimationsOff(true);
        m_covers = std::make_unique<services::Covers>(m_dir.filePath(u"covers"_s));
        m_player = std::make_unique<services::Player>(m_sounds, "null");
        m_playback = std::make_unique<services::Playback>(*m_player, m_catalogue, [](const QStringList&) {});
        m_library = std::make_unique<services::Library>(u":memory:"_s);
        m_files = std::make_unique<services::OwnFiles>(m_library->store(), QString());
        m_offline = std::make_unique<services::OfflineSongs>(
            m_library->store(), m_sounds, [](const QString&) {}, m_dir.filePath(u"offline"_s));
        m_lyricsService =
            std::make_unique<services::LyricsService>(m_network, QUrl(u"http://127.0.0.1:1/"_s));
        m_lyrics = std::make_unique<services::SongLyrics>(m_library->store(), *m_lyricsService);
        m_window = std::make_unique<ui::MainWindow>(music(), *m_look);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    }

    void cleanupTestCase()
    {
        m_window.reset();
        m_playback.reset();
        m_player.reset();
        m_look.reset();
    }

    void everyPlaceOpensWithoutAFault()
    {
        for (const QSize size : {QSize(1280, 800), QSize(1024, 640), QSize(760, 520)}) {
            m_window->resize(size);
            for (int place = 0; place < ui::MainWindow::kPlaces; ++place) {
                m_window->openPlace(place);
                QCOMPARE(m_window->place(), place);
                const QStringList faults = settledFaults();
                QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u'\n')));
            }
        }
    }

    void theReminderWaitsAndComesOnceADay()
    {
        core::Settings settings(m_dir.filePath(u"reminder.conf"_s));
        const QDate first(2026, 3, 1);
        QVERIFY(!settings.mayRemind(first));
        for (int i = 0; i < 20; ++i) {
            settings.noteStart(first);
        }
        QVERIFY(!settings.mayRemind(first.addDays(20)));
        settings.noteStart(first.addDays(3));
        QCOMPARE(settings.firstDay(), first);
        QVERIFY(!settings.mayRemind(first.addDays(13)));
        QVERIFY(settings.mayRemind(first.addDays(14)));
        settings.noteReminded(first.addDays(14));
        QVERIFY(!settings.mayRemind(first.addDays(14)));
        QVERIFY(settings.mayRemind(first.addDays(15)));
    }

    void supportingOliviaPutsAStarOnIt()
    {
        QDesktopServices::setUrlHandler(u"https"_s, this, "onAddress");
        services::Supporter& supporter = m_others.supporter;
        supporter.pretend(false);
        const ui::Music music = this->music();
        const auto button = [this](const QString& name) {
            return openSheet()->findChild<QPushButton*>(name);
        };

        ui::openReminder(music, m_window.get());
        QCOMPARE(openSheet()->objectName(), u"reminderSheet"_s);
        QCOMPARE(qApp->focusWidget(), button(u"keepFree"_s));
        QVERIFY2(settledFaults().isEmpty(), qPrintable(settledFaults().join(u'\n')));
        openSheet()->primaryButton()->click();
        QTRY_COMPARE(openSheet()->objectName(), u"waitingSheet"_s);
        QVERIFY(m_address.toString().contains(u"slug=olivia"_s));
        QVERIFY(m_address.toString().contains(supporter.accountId()));
        QVERIFY2(settledFaults().isEmpty(), qPrintable(settledFaults().join(u'\n')));

        ui::openSupport(music, m_window.get());
        QTRY_COMPARE(openSheet()->objectName(), u"supportSheet"_s);
        auto* line = openSheet()->findChild<tk::ui::StatusLine*>(u"checkLine"_s);
        button(u"checkAgain"_s)->click();
        QTRY_COMPARE(line->state(), tk::ui::State::Warning);
        QVERIFY(button(u"checkAgain"_s)->isEnabled());
        QVERIFY2(settledFaults().isEmpty(), qPrintable(settledFaults().join(u'\n')));

        supporter.pretend(false, services::Supporter::Answer::Yes);
        button(u"checkAgain"_s)->click();
        QTRY_VERIFY(supporter.isSupporter());
        QTRY_COMPARE(openSheet()->objectName(), u"thanksSheet"_s);
        QVERIFY2(settledFaults().isEmpty(), qPrintable(settledFaults().join(u'\n')));
        QCOMPARE(m_window->findChild<QAction*>(u"support"_s)->text(), u"Supporter"_s);
        openSheet()->requestClose();
        QTRY_VERIFY(openSheet() == nullptr);
        supporter.pretend(false);
        QCOMPARE(m_window->findChild<QAction*>(u"support"_s)->text(), u"Support Olivia"_s);
        QDesktopServices::unsetUrlHandler(u"https"_s);
    }

    void aHeadFoldsItsButtonsBeforeItsTitle()
    {
        QWidget window;
        auto* head = new tk::ui::PageHead(u"A long title"_s, &window);
        QPushButton* first =
            tk::ui::button(u"Do the first"_s, tk::ui::Kind::Default, tk::ui::Size::Default, u"play"_s);
        QPushButton* second =
            tk::ui::button(u"Do the second"_s, tk::ui::Kind::Default, tk::ui::Size::Default, u"plus"_s);
        head->addAction(first);
        head->addAction(second);
        new ui::HeadFold(head);
        window.show();
        head->resize(1400, 60);
        QCoreApplication::processEvents();
        const int all =
            head->sizeHint().width() + head->findChild<QLabel*>(u"pageTitle"_s)->sizeHint().width();
        head->resize(all - 10, 60);
        QTRY_VERIFY(second->text().isEmpty());
        QCOMPARE(second->accessibleName(), u"Do the second"_s);
        QVERIFY(!first->text().isEmpty());
        head->resize(all - 120, 60);
        QTRY_VERIFY(first->text().isEmpty());
        head->resize(all + 10, 60);
        QTRY_COMPARE(first->text(), u"Do the first"_s);
        QCOMPARE(second->text(), u"Do the second"_s);
    }

    void whatMovesIsGoneAfterwards()
    {
        tk::ui::setAnimationsOff(false);
        const auto passing = [this] {
            const QList<QWidget*> all = m_window->findChildren<QWidget*>();
            return std::ranges::count_if(all, [](const QWidget* one) {
                return one->testAttribute(Qt::WA_TransparentForMouseEvents) &&
                       one->property("floating").toBool() && one->isVisible();
            });
        };
        m_window->openPlace(ui::MainWindow::Home);
        m_window->openPlace(ui::MainWindow::Browse);
        QVERIFY(passing() > 0);
        m_look->setRecord(ui::Dyestuff{.hue = 20, .saturation = 60, .second = 200});
        ui::flyHeart(m_window.get());
        QTRY_COMPARE(passing(), 0);
        QVERIFY2(settledFaults().isEmpty(), qPrintable(settledFaults().join(u'\n')));
        tk::ui::setAnimationsOff(true);
        m_window->openPlace(ui::MainWindow::Home);
        QCOMPARE(passing(), 0);
        m_look->setRecord({});
    }

    void anotherPageNeverShowsThroughTheOneBefore()
    {
        m_window->openPlace(ui::MainWindow::Home);
        tk::ui::setAnimationsOff(false);
        m_window->openPlace(ui::MainWindow::Browse);
        auto* pages = m_window->findChild<QStackedWidget*>();
        const QImage first =
            pages->window()->grab(QRect(pages->mapTo(m_window.get(), QPoint()), pages->size())).toImage();
        QTRY_VERIFY(m_window->findChildren<QWidget*>(u"passing"_s).isEmpty());
        tk::ui::setAnimationsOff(true);
        // The first picture is the ground of the window alone: no words of either page.
        const QRgb ground = first.pixel(1, 1);
        int words = 0;
        for (int y = 0; y < first.height(); y += 2) {
            for (int x = 0; x < first.width(); x += 2) {
                words += std::abs(qGray(first.pixel(x, y)) - qGray(ground)) > 60 ? 1 : 0;
            }
        }
        QCOMPARE(words, 0);
    }

    void everyInfoSheetOpensAndCloses()
    {
        ui::InfoSheets& info = m_window->info();
        const QList<QPair<QString, std::function<void()>>> sheets{
            {u"aboutSheet"_s, [&info] { info.openAbout(); }},
            {u"whatsNewSheet"_s, [&info] { info.openWhatsNew(); }},
            {u"reportSheet"_s, [&info] { info.openReport(); }},
            {u"shortcutSheet"_s, [&info] { info.openShortcuts(); }},
            {u"moreAppsSheet"_s, [&info] { info.openMoreApps(); }},
        };
        for (const QSize size : {QSize(1280, 800), QSize(760, 520)}) {
            m_window->resize(size);
            for (const auto& [name, open] : sheets) {
                open();
                QCoreApplication::processEvents();
                tk::ui::Sheet* sheet = openSheet();
                QVERIFY2(sheet != nullptr && sheet->objectName() == name, qPrintable(name));
                const QStringList faults = settledFaults();
                QVERIFY2(faults.isEmpty(), qPrintable(name + u'\n' + faults.join(u'\n')));
                sheet->requestClose();
                QTRY_VERIFY(openSheet() == nullptr);
            }
        }
    }

    void theKeysOfTheMenuWorkWithoutOpeningIt()
    {
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window.get()));
        QTest::keyClick(m_window.get(), Qt::Key_Question, Qt::ControlModifier);
        QTRY_VERIFY(openSheet() != nullptr);
        QCOMPARE(openSheet()->objectName(), u"shortcutSheet"_s);
        openSheet()->requestClose();
        QTRY_VERIFY(openSheet() == nullptr);
    }

    void aboutLeadsToWhatsNew()
    {
        m_window->info().openAbout();
        auto* about = qobject_cast<tk::ui::AboutSheet*>(openSheet());
        QVERIFY(about != nullptr);
        Q_EMIT about->whatsNewRequested();
        QTRY_VERIFY(qobject_cast<tk::ui::WhatsNewSheet*>(openSheet()) != nullptr);
        auto* news = qobject_cast<tk::ui::WhatsNewSheet*>(openSheet());
        // While the next version is written, its notes stand above those of this one.
        QVERIFY(news->versionList()->findText(QCoreApplication::applicationVersion(), Qt::MatchContains) >=
                0);
        news->requestClose();
        QTRY_VERIFY(openSheet() == nullptr);
    }

    void theWindowTakesTheRecordsColours()
    {
        const QColor own = pageColour();
        QCOMPARE(own, tk::ui::tokens().bg);
        m_look->setRecord(ui::Dyestuff{.hue = 160, .saturation = 60, .second = 30});
        const QColor green = pageColour();
        QVERIFY(green != own);
        QCOMPARE(green, tk::ui::tokens().bg);

        m_settings->setCoverColours(false);
        QCOMPARE(pageColour(), own);
        m_settings->setCoverColours(true);
        QCOMPARE(pageColour(), green);

        m_settings->setTheme(core::Settings::Theme::Black);
        QCOMPARE(pageColour(), QColor(0, 0, 0));
        m_settings->setTheme(core::Settings::Theme::Light);
        QVERIFY(pageColour().lightness() > 200);
        m_settings->setTheme(core::Settings::Theme::Dark);
        QCOMPARE(pageColour(), green);
        m_look->setRecord({});
        QCOMPARE(pageColour(), own);
    }

    void aLargerTextSizeReachesTheOpenWindow()
    {
        const int before = m_window->findChild<tk::ui::PageHead*>()->sizeHint().height();
        m_settings->setTextSize(1.5);
        QCoreApplication::processEvents();
        QVERIFY(m_window->findChild<tk::ui::PageHead*>()->sizeHint().height() > before);
        everyPlaceOpensWithoutAFault();
        m_settings->setTextSize(1.0);
    }

public Q_SLOTS:
    void onAddress(const QUrl& address) { m_address = address; }

private:
    [[nodiscard]] ui::Music music()
    {
        return ui::Music{.settings = *m_settings,
                         .catalogue = m_catalogue,
                         .covers = *m_covers,
                         .library = *m_library,
                         .files = *m_files,
                         .offline = *m_offline,
                         .connection = m_connection,
                         .lyrics = *m_lyrics,
                         .playback = *m_playback,
                         .engine = m_others.engine,
                         .heard = m_others.heard,
                         .proxies = m_others.proxies,
                         .supporter = m_others.supporter,
                         .places = m_places};
    }

    /// What is still wrong once the page has had time to lay itself out.
    [[nodiscard]] QStringList settledFaults() const
    {
        QStringList faults;
        const bool clean = QTest::qWaitFor(
            [this, &faults] {
                faults = (tk::ui::testing::allFaults(m_window.get()) + ui::outOfReach(m_window.get()));
                return faults.isEmpty();
            },
            500);
        return clean ? QStringList() : faults;
    }

    [[nodiscard]] tk::ui::Sheet* openSheet() const
    {
        const QList<tk::ui::Sheet*> sheets = m_window->findChildren<tk::ui::Sheet*>();
        for (tk::ui::Sheet* sheet : sheets) {
            if (sheet->isOpen()) {
                return sheet;
            }
        }
        return nullptr;
    }

    /// A pixel of the open place, away from its words.
    QColor pageColour()
    {
        QCoreApplication::processEvents();
        const QImage image = m_window->grab().toImage();
        return image.pixelColor(image.width() - 20, image.height() / 2);
    }

    QTemporaryDir m_dir;
    std::unique_ptr<core::Settings> m_settings;
    std::unique_ptr<ui::Look> m_look;
    FakeSounds m_sounds;
    FakeCatalogue m_catalogue;
    std::unique_ptr<services::Covers> m_covers;
    std::unique_ptr<services::Player> m_player;
    std::unique_ptr<services::Playback> m_playback;
    std::unique_ptr<services::Library> m_library;
    std::unique_ptr<services::OwnFiles> m_files;
    services::Connection m_connection;
    std::unique_ptr<services::OfflineSongs> m_offline;
    QNetworkAccessManager m_network;
    std::unique_ptr<services::LyricsService> m_lyricsService;
    std::unique_ptr<services::SongLyrics> m_lyrics;
    ui::Places m_places;
    OtherParts m_others;
    QUrl m_address;
    std::unique_ptr<ui::MainWindow> m_window;
};

QTEST_MAIN(SmokeTest)
#include "tst_smoke.moc"
