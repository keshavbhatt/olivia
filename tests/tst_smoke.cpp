#include "core/settings/settings.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/testing.h"
#include "ui/look.h"
#include "ui/shell/main_window.h"

#include <QApplication>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace olivia;

class SmokeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QGuiApplication::setApplicationDisplayName(u"Olivia"_s);
        m_settings = std::make_unique<core::Settings>(m_dir.filePath(u"olivia.conf"_s));
        m_look = std::make_unique<ui::Look>(*qApp, *m_settings);
        tk::ui::setAnimationsOff(true);
        m_window = std::make_unique<ui::MainWindow>();
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window.get()));
    }

    void cleanupTestCase()
    {
        m_window.reset();
        m_look.reset();
    }

    void everyPlaceOpensWithoutAFault()
    {
        for (const QSize size : {QSize(1280, 800), QSize(1024, 640), QSize(760, 520)}) {
            m_window->resize(size);
            for (int place = 0; place < ui::MainWindow::kPlaces; ++place) {
                m_window->openPlace(place);
                QCOMPARE(m_window->place(), place);
                QCoreApplication::processEvents();
                const QStringList faults = tk::ui::testing::allFaults(m_window.get());
                QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u'\n')));
            }
        }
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

private:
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
    std::unique_ptr<ui::MainWindow> m_window;
};

QTEST_MAIN(SmokeTest)
#include "tst_smoke.moc"
