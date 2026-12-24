// SPDX-License-Identifier: MIT
#include "tk/ui/ui.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QGuiApplication>
#include <QWindow>
#include <QMenu>
#include <QTest>
#include <QToolTip>

#include <memory>

using namespace Qt::StringLiterals;
using namespace tk::ui;

// Menus, tooltips and list popups float on a shadow drawn inside their own window. The box
// must still land where the popup was asked to open, and the shadow must not take clicks.
class PopupsTest : public QObject
{
    Q_OBJECT

private:
    QWidget* m_window = nullptr;

    static void useShadows(bool on)
    {
        Config next = config();
        next.popupShadows = on;
        setConfig(next);
    }

    static QMenu* menuAt(QWidget* parent, const QPoint& at)
    {
        auto* menu = new QMenu(parent);
        menu->addAction(u"Open"_s);
        menu->addAction(u"Duplicate"_s);
        menu->addAction(u"Delete..."_s);
        menu->popup(at);
        return menu;
    }

    static QWidget* tipWindow()
    {
        const auto windows = QApplication::topLevelWidgets();
        for (QWidget* window : windows) {
            if (window->inherits("QTipLabel") && window->isVisible()) {
                return window;
            }
        }
        return nullptr;
    }

private Q_SLOTS:
    void initTestCase()
    {
        Config config;
        config.appName = u"Popups"_s;
        config.popupShadows = true;
        init(*qApp, config);
        setTheme(Theme::Light);
        setAnimationsOff(true);
        m_window = new QWidget;
        m_window->setGeometry(40, 40, 480, 360);
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
    }

    void cleanupTestCase() { delete m_window; }

    void aMenuBoxLandsWhereItWasAsked()
    {
        useShadows(true);
        const QPoint at = m_window->mapToGlobal(QPoint(60, 60));
        QMenu* menu = menuAt(m_window, at);
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        const QMargins around = shadowMargins();
        QVERIFY(around.left() > 0 && around.bottom() > around.top());
        QVERIFY(menu->testAttribute(Qt::WA_TranslucentBackground));
        QCOMPARE(menu->geometry().topLeft() + QPoint(around.left(), around.top()), at);
        QCOMPARE(menu->contentsMargins(), around);

        QAction* first = menu->actions().constFirst();
        const QRect row = menu->actionGeometry(first);
        QVERIFY2(menu->rect().marginsRemoved(around).contains(row), "the items sit inside the box, not on the shadow");
        QCOMPARE(menu->actionAt(row.center()), first);
        QCOMPARE(menu->actionAt(QPoint(around.left() / 2, around.top() / 2)), nullptr);
        menu->close();
        delete menu;
    }

    void aPressOnTheShadowClosesTheMenu()
    {
        useShadows(true);
        QMenu* menu = menuAt(m_window, m_window->mapToGlobal(QPoint(60, 60)));
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        QVERIFY(menu->isVisible());
        QTest::mousePress(menu, Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
        QTRY_VERIFY(!menu->isVisible());
        delete menu;
    }

    void aMenuTellsWaylandWhereItsShadowIs()
    {
        if (!QGuiApplication::platformName().startsWith(u"wayland"_s)) {
            QSKIP("Only Wayland places popups itself");
        }
        useShadows(true);
        QMenu* menu = menuAt(m_window, m_window->mapToGlobal(QPoint(60, 60)));
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        // Near the bottom of the screen the compositor flips the menu above the point: told
        // where the shadow is, it flips the box, not the window with its shadow.
        QCOMPARE(menu->windowHandle()->property("kWaylandShadow").value<QMargins>(), shadowMargins());
        QCOMPARE(menu->size(), menu->sizeHint());
        menu->close();
        delete menu;
    }

    void aMenuOpensRightAboveItsButton_data()
    {
        QTest::addColumn<bool>("shadows");
        QTest::addColumn<bool>("right");
        QTest::addColumn<bool>("atTheFoot");
        for (const bool shadows : {true, false}) {
            for (const bool right : {true, false}) {
                for (const bool foot : {true, false}) {
                    QTest::addRow("%s, %s edges, %s", shadows ? "shadow" : "hairline", right ? "right" : "left",
                                  foot ? "at the foot of the screen" : "mid-screen")
                        << shadows << right << foot;
                }
            }
        }
    }

    void aMenuOpensRightAboveItsButton()
    {
        QFETCH(const bool, shadows);
        QFETCH(const bool, right);
        QFETCH(const bool, atTheFoot);
        const bool wayland = QGuiApplication::platformName().startsWith(u"wayland"_s);
        if (atTheFoot && wayland) {
            QSKIP("A window cannot place itself on Wayland");
        }
        useShadows(shadows);
        const QRect before = m_window->geometry();
        if (atTheFoot) {
            m_window->move(before.x(), m_window->screen()->availableGeometry().bottom() + 1 - before.height());
        }
        QWidget button(m_window);
        button.setGeometry(240, m_window->height() - 34, 40, 30);
        button.show();
        auto* menu = new QMenu(m_window);
        for (const QString& words : {u"1080p"_s, u"720p"_s, u"480p"_s}) {
            menu->addAction(words);
        }
        popOver(menu, &button, right ? Qt::AlignRight : Qt::AlignLeft);
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        const QRect box = menu->geometry().marginsRemoved(shadows ? shadowMargins() : QMargins());
        const QRect from(button.mapToGlobal(QPoint(0, 0)), button.size());
        QCOMPARE(from.top() - 1 - box.bottom(), gap::small());
        QCOMPARE(right ? box.right() : box.left(), right ? from.right() : from.left());
        menu->close();
        delete menu;
        m_window->setGeometry(before);
        useShadows(true);
    }

    void withoutSeeThroughWindowsAMenuKeepsItsHairline()
    {
        useShadows(false);
        const QPoint at = m_window->mapToGlobal(QPoint(60, 60));
        QMenu* menu = menuAt(m_window, at);
        QVERIFY(QTest::qWaitForWindowExposed(menu));
        QVERIFY(!menu->testAttribute(Qt::WA_TranslucentBackground));
        QCOMPARE(menu->geometry().topLeft(), at);
        QVERIFY(menu->contentsMargins().left() < shadowMargins().left());
        menu->close();
        delete menu;
        useShadows(true);
    }

    // A hairline on what floats takes the raised colour, so that it shows in dark too.
    void hairlinesStandOutOnWhatFloats()
    {
        setTheme(Theme::Dark);
        const Tokens& t = tokens();
        QVERIFY(t.borderRaised != t.border);
        auto* onPage = new QWidget(m_window);
        QCOMPARE(hairlineColor(onPage), t.border);
        auto* pageLine = hairline(onPage);
        pageLine->setFixedWidth(size::control());
        QCOMPARE(pageLine->grab().toImage().pixelColor(size::control() / 2, 0).rgb(), t.border.rgb());
        auto* sheet = new Sheet(u"Lines"_s);
        auto* inSheet = new QWidget(sheet);
        QCOMPARE(hairlineColor(inSheet), t.borderRaised);
        auto* sheetLine = hairline(inSheet);
        sheetLine->setFixedWidth(size::control());
        QCOMPARE(sheetLine->grab().toImage().pixelColor(size::control() / 2, 0).rgb(), t.borderRaised.rgb());
        QMenu menu;
        menu.setWindowFlag(Qt::Popup);
        QCOMPARE(hairlineColor(&menu), t.borderRaised);
        delete sheet;
        delete onPage;
        setTheme(Theme::Light);
    }

    // A film in full screen holds toasts back; let go, the last three come one after another.
    void heldToastsComeLaterOneAfterAnother()
    {
        const auto shown = [this]() -> QString {
            const auto hosts = m_window->findChildren<QWidget*>(u"toastHost"_s, Qt::FindDirectChildrenOnly);
            for (QWidget* host : hosts) {
                if (const Toast* toast = host->findChild<Toast*>(); host->isVisible() && toast->isVisible()) {
                    return toast->text();
                }
            }
            return {};
        };
        showToast(m_window, u"before"_s);
        QCOMPARE(shown(), u"before"_s);
        holdToasts(m_window, true);
        QVERIFY(areToastsHeld(m_window));
        QTRY_COMPARE(shown(), QString());
        for (const QString& words : {u"one"_s, u"two"_s, u"three"_s, u"four"_s}) {
            QVERIFY(showToast(m_window, words) != nullptr);
        }
        QCoreApplication::processEvents();
        QCOMPARE(shown(), QString());
        holdToasts(m_window, false);
        QTRY_COMPARE(shown(), u"two"_s);
        for (const QString& words : {u"three"_s, u"four"_s}) {
            delete m_window->findChild<QWidget*>(u"toastHost"_s, Qt::FindDirectChildrenOnly);
            QTRY_COMPARE(shown(), words);
        }
        delete m_window->findChild<QWidget*>(u"toastHost"_s, Qt::FindDirectChildrenOnly);
        QCoreApplication::processEvents();
        QCOMPARE(shown(), QString());
        showToast(m_window, u"now"_s);
        QCOMPARE(shown(), u"now"_s);
        // One showing when the hold begins comes back when it ends.
        holdToasts(m_window, true);
        QTRY_COMPARE(shown(), QString());
        holdToasts(m_window, false);
        QTRY_COMPARE(shown(), u"now"_s);
        delete m_window->findChild<QWidget*>(u"toastHost"_s, Qt::FindDirectChildrenOnly);
    }

    void aListPopupKeepsItsPlaceEachTimeItOpens()
    {
        useShadows(true);
        auto* list = new QComboBox(m_window);
        list->addItems({u"Net 14"_s, u"Net 30"_s, u"Due on receipt"_s});
        styleComboPopup(list);
        list->setGeometry(60, 60, 200, list->sizeHint().height());
        list->show();
        const QMargins around = shadowMargins();

        list->showPopup();
        QWidget* popup = list->view()->window();
        QVERIFY(QTest::qWaitForWindowExposed(popup));
        const QRect first = popup->geometry();
        const QRect box = first.marginsRemoved(around);
        QCOMPARE(box.left(), list->mapToGlobal(QPoint(0, 0)).x());
        QVERIFY(box.width() >= list->width());
        QVERIFY2(popup->rect().marginsRemoved(around).contains(list->view()->geometry()),
                 "the rows sit inside the box, not on the shadow");
        if (QGuiApplication::platformName().startsWith(u"wayland"_s)) {
            // The compositor places the list from the field's rectangle, and knows the shadow is
            // not part of the list: under the field or right above it, never a shadow away.
            const QRect field(list->mapTo(list->window(), QPoint(0, 0)), list->size());
            QCOMPARE(popup->windowHandle()->property("_q_waylandPopupAnchorRect").toRect(), field);
            QCOMPARE(popup->windowHandle()->property("kWaylandShadow").value<QMargins>(), around);
        }
        list->hidePopup();
        QTRY_VERIFY(!popup->isVisible());

        list->showPopup();
        QVERIFY(QTest::qWaitForWindowExposed(popup));
        QCOMPARE(popup->geometry(), first);
        list->hidePopup();
        delete list;
    }

    void aListSeparatorIsAHairlineNotAnEmptyRow()
    {
        auto* list = new QComboBox(m_window);
        list->addItems({u"Detect automatically"_s, u"English"_s, u"Spanish"_s});
        list->insertSeparator(1);
        styleComboPopup(list);
        list->setGeometry(60, 60, 200, list->sizeHint().height());
        list->show();
        list->showPopup();
        QWidget* popup = list->view()->window();
        QVERIFY(QTest::qWaitForWindowExposed(popup));
        QAbstractItemView* view = list->view();
        const int choice = view->visualRect(list->model()->index(0, 0)).height();
        const int separator = view->visualRect(list->model()->index(1, 0)).height();
        QVERIFY2(separator * 3 <= choice, qPrintable(u"separator %1 px, choice %2 px"_s.arg(separator).arg(choice)));
        // The arrow keys still step over it.
        view->setCurrentIndex(list->model()->index(0, 0));
        QTest::keyClick(view, Qt::Key_Down);
        QCOMPARE(view->currentIndex().row(), 2);
        list->hidePopup();
        delete list;
    }

    void aMenuMakesRoomForItsProMark()
    {
        // Wider than a menu's least width, so the room the mark needs has to be added.
        const QString words = u"Export every page as a spreadsheet"_s;
        QMenu plain;
        plain.addAction(words);
        QMenu marked;
        setProMark(marked.addAction(words), true);
        const int room = marked.sizeHint().width() - plain.sizeHint().width();
        std::unique_ptr<QWidget> mark(proMark());
        const int needed = mark->sizeHint().width() + gap::related();
        QVERIFY2(room >= needed, qPrintable(u"%1 px added, %2 px needed"_s.arg(room).arg(needed)));
    }

    void aTooltipLetsClicksThrough()
    {
        useShadows(true);
        QToolTip::showText(m_window->mapToGlobal(QPoint(80, 80)), u"Print"_s, m_window);
        QTRY_VERIFY(tipWindow() != nullptr);
        const QWidget* tip = tipWindow();
        QVERIFY(tip->testAttribute(Qt::WA_TranslucentBackground));
        QVERIFY(tip->testAttribute(Qt::WA_TransparentForMouseEvents));
        QVERIFY(tip->contentsMargins().left() > 0);
        QToolTip::hideText();
    }

    void aTooltipsWordsFollowTheAppsTheme()
    {
        // The desktop's tooltip colours (here dark) must not reach a tooltip of a light app.
        QPalette desktop = QToolTip::palette();
        desktop.setColor(QPalette::ToolTipText, Qt::white);
        desktop.setColor(QPalette::ToolTipBase, Qt::black);
        QToolTip::setPalette(desktop);
        for (const Theme theme : {Theme::Light, Theme::Dark, Theme::Light}) {
            setTheme(theme);
            QCOMPARE(QToolTip::palette().color(QPalette::ToolTipText), tokens().text);
            QCOMPARE(QToolTip::palette().color(QPalette::ToolTipBase), tokens().elevated);
        }
        QToolTip::showText(m_window->mapToGlobal(QPoint(80, 80)), u"Print"_s, m_window);
        QTRY_VERIFY(tipWindow() != nullptr);
        QCOMPARE(tipWindow()->palette().color(QPalette::ToolTipText), tokens().text);
        QToolTip::hideText();
    }
};

QTEST_MAIN(PopupsTest)
#include "tst_popups.moc"
