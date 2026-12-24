// SPDX-License-Identifier: MIT
#include "gallery.h"
#include "sections.h"
#include "tk/ui/testing.h"
#include "tk/ui/ui.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog> // ui_lint: dialog allowed: what the guard must catch
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTest>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWindow>

using namespace Qt::StringLiterals;
using namespace tk::ui;

// The guards, run on the gallery: every part in every state, at a large desktop font in the
// smallest window an app must work in, in both moods.
class GuardsTest : public QObject
{
    Q_OBJECT

private:
    static QString listed(const QStringList& faults) { return faults.join(u'\n'); }

    static Sheet* openSheet(const QWidget* window)
    {
        const auto* scrim = window->findChild<QWidget*>(u"sheetScrim"_s);
        return scrim != nullptr ? scrim->findChild<Sheet*>() : nullptr;
    }

    static void useMood(Mood mood)
    {
        Config next = config();
        next.mood = mood;
        setConfig(next);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QFont desktop = QApplication::font();
        desktop.setPointSizeF(13.0);
        QApplication::setFont(desktop);
        Config config;
        config.brand = gallery::brands().first().brand;
        config.appName = u"Style gallery"_s;
        init(*qApp, config);
        setTheme(Theme::Light);
        setAnimationsOff(true);
    }

    // At some text sizes half of a field's height is not a whole number, and corners rounded by
    // more than half are drawn square.
    void fieldsKeepTheirRoundCorners()
    {
        useMood(Mood::Stage);
        setTheme(Theme::Dark);
        QFont desktop = QApplication::font();
        const QFont before = desktop;
        for (qreal points = 8; points <= 20; points += .5) {
            desktop.setPointSizeF(points);
            QApplication::setFont(desktop);
            QCoreApplication::processEvents();
            QWidget window;
            auto* column = new QVBoxLayout(&window);
            const QList<QWidget*> fields{new QLineEdit(&window), new QComboBox(&window), new QSpinBox(&window)};
            for (QWidget* field : fields) {
                column->addWidget(field);
            }
            window.resize(300, 300);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            for (const QWidget* field : fields) {
                const QImage image = window.grab().toImage();
                const QPoint corner = field->mapTo(&window, QPoint(1, 1));
                QVERIFY2(image.pixelColor(corner) == image.pixelColor(2, 2),
                         qPrintable(u"%1 is square at %2 pt"_s.arg(QLatin1StringView(field->metaObject()->className())).arg(points)));
            }
        }
        QApplication::setFont(before);
        QCoreApplication::processEvents();
    }

    void aToastStandsAboveTheBarAtTheFoot()
    {
        QWidget window;
        window.resize(600, 400);
        auto* bar = new QWidget(&window);
        bar->setGeometry(0, 340, 600, 60);
        keepToastsAbove(bar);
        window.show();
        const Toast* toast = showToast(&window, u"Saved"_s);
        const auto foot = [&] { return QRect(toast->mapTo(&window, QPoint(0, 0)), toast->size()).bottom(); };
        QTRY_VERIFY(foot() < 340);
        bar->hide();
        QTRY_VERIFY(foot() > 340);
    }

    void theWheelMovesThePageNotTheField()
    {
        QScrollArea area;
        auto* page = new QWidget;
        auto* column = new QVBoxLayout(page);
        auto* combo = new QComboBox(page);
        combo->addItems({u"One"_s, u"Two"_s, u"Three"_s});
        auto* number = new QSpinBox(page);
        number->setValue(5);
        column->addWidget(combo);
        column->addWidget(number);
        column->addStretch(1);
        page->setMinimumHeight(scaled(2000));
        area.setWidget(page);
        area.setWidgetResizable(true);
        area.resize(300, 300);
        area.show();
        QVERIFY(QTest::qWaitForWindowExposed(&area));
        QTRY_VERIFY(area.verticalScrollBar()->maximum() > 0);
        auto* slider = new LineSlider(u"Volume"_s, page);
        slider->setValue(50);
        column->insertWidget(2, slider);
        QCoreApplication::processEvents();
        for (QWidget* field : QList<QWidget*>{combo, number, slider}) {
            area.verticalScrollBar()->setValue(0);
            field->setFocus();
            QTest::wheelEvent(area.windowHandle(), field->mapTo(&area, field->rect().center()), {0, -120});
            QTRY_VERIFY2(area.verticalScrollBar()->value() > 0, field->metaObject()->className());
        }
        QCOMPARE(combo->currentIndex(), 0);
        QCOMPARE(number->value(), 5);
        QCOMPARE(slider->value(), 50);
    }

    void aSliderFollowsThePointerAndTheKeys()
    {
        QWidget window;
        auto* column = new QVBoxLayout(&window);
        auto* slider = new LineSlider(u"Red"_s, &window);
        slider->setRange(0, 255);
        column->addWidget(slider);
        window.resize(400, 80);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QSignalSpy pressed(slider, &QSlider::sliderPressed);
        const QSignalSpy released(slider, &QSlider::sliderReleased);
        const auto at = [&](int value) { return QPoint(qRound(slider->positionOf(value)), slider->height() / 2); };
        for (const int value : {0, 1, 100, 254, 255}) {
            QCOMPARE(slider->valueAt(slider->positionOf(value)), value);
        }
        QTest::mousePress(slider, Qt::LeftButton, {}, at(100));
        QVERIFY(std::abs(slider->value() - 100) <= 1);
        QTest::mouseMove(slider, {slider->width() + 50, 0});
        QCOMPARE(slider->value(), 255);
        QTest::mouseRelease(slider, Qt::LeftButton, {}, {slider->width() + 50, 0});
        QCOMPARE(pressed.count(), 1);
        QCOMPARE(released.count(), 1);
        QTest::mouseMove(slider, at(10));
        QCOMPARE(slider->value(), 255);
        QTest::keyClick(slider, Qt::Key_Left);
        QCOMPARE(slider->value(), 254);
        QTest::keyClick(slider, Qt::Key_Home);
        QCOMPARE(slider->value(), 0);
        QTest::keyClick(slider, Qt::Key_Right);
        QCOMPARE(slider->value(), 1);

        slider->setLayoutDirection(Qt::RightToLeft);
        QVERIFY(slider->positionOf(0) > slider->positionOf(255));
        QCOMPARE(slider->valueAt(slider->positionOf(200)), 200);
    }

    void theWheelTurnsNoChoiceAnywhere()
    {
        QWidget window;
        auto* column = new QVBoxLayout(&window);
        auto* combo = new QComboBox(&window);
        combo->addItems({u"One"_s, u"Two"_s, u"Three"_s});
        auto* number = new QSpinBox(&window);
        number->setValue(5);
        auto* other = new QPushButton(u"Other"_s, &window);
        column->addWidget(combo);
        column->addWidget(number);
        column->addWidget(other);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.activateWindow();
        const auto turn = [&window](const QWidget* field) {
            QTest::wheelEvent(window.windowHandle(), field->mapTo(&window, field->rect().center()), {0, -120});
            QCoreApplication::processEvents();
        };
        other->setFocus();
        turn(combo);
        turn(number);
        QCOMPARE(combo->currentIndex(), 0);
        QCOMPARE(number->value(), 5);
        combo->setFocus();
        turn(combo);
        QCOMPARE(combo->currentIndex(), 0);
        number->setFocus();
        QTRY_VERIFY(number->hasFocus());
        turn(number);
        QCOMPARE(number->value(), 4);
    }

    void galleryHasNoFaults_data()
    {
        QTest::addColumn<bool>("stage");
        QTest::addColumn<bool>("dark");
        QTest::newRow("refined light") << false << false;
        QTest::newRow("refined dark") << false << true;
        QTest::newRow("stage light") << true << false;
        QTest::newRow("stage dark") << true << true;
    }

    void galleryHasNoFaults()
    {
        QFETCH(bool, stage);
        QFETCH(bool, dark);
        useMood(stage ? Mood::Stage : Mood::Refined);
        setTheme(dark ? Theme::Dark : Theme::Light);
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.growToContent();

        QTRY_VERIFY2(testing::deadButtons(&window).isEmpty(), qPrintable(listed(testing::deadButtons(&window))));
        QTRY_VERIFY2(testing::iconButtonsWithoutTooltip(&window).isEmpty(),
                 qPrintable(listed(testing::iconButtonsWithoutTooltip(&window))));
        QTRY_VERIFY2(testing::unnamedFields(&window).isEmpty(), qPrintable(listed(testing::unnamedFields(&window))));
        QTRY_VERIFY2(testing::greyMainButtonsWithoutReason(&window).isEmpty(),
                 qPrintable(listed(testing::greyMainButtonsWithoutReason(&window))));
        QTRY_VERIFY2(testing::clippedText(&window).isEmpty(), qPrintable(listed(testing::clippedText(&window))));
        QTRY_VERIFY2(testing::overlaps(&window).isEmpty(), qPrintable(listed(testing::overlaps(&window))));
        QTRY_VERIFY2(testing::touchingNeighbours(&window).isEmpty(),
                 qPrintable(listed(testing::touchingNeighbours(&window))));
        QTRY_VERIFY2(testing::iconsOffTheFirstLine(&window).isEmpty(),
                 qPrintable(listed(testing::iconsOffTheFirstLine(&window))));
        QTRY_VERIFY2(testing::overflowWithoutBar(&window).isEmpty(), qPrintable(listed(testing::overflowWithoutBar(&window))));
        QTRY_VERIFY2(testing::overlaysWithoutClose(&window).isEmpty(),
                 qPrintable(listed(testing::overlaysWithoutClose(&window))));
        useMood(Mood::Refined);
        setTheme(Theme::Light);
    }

    void everyOverlayHasANamedClose_data()
    {
        QTest::addColumn<QString>("which");
        QTest::newRow("form") << u"form"_s;
        QTest::newRow("confirm") << u"confirm"_s;
        QTest::newRow("sheet") << u"sheet"_s;
        QTest::newRow("settings") << u"settings"_s;
        QTest::newRow("what's new") << u"whatsnew"_s;
        QTest::newRow("about") << u"about"_s;
        QTest::newRow("report") << u"report"_s;
    }

    void everyOverlayHasANamedClose()
    {
        QFETCH(QString, which);
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        gallery::openOverlay(&window, which);
        QTest::qWait(50);

        auto* scrim = window.findChild<QWidget*>(u"sheetScrim"_s);
        QVERIFY(scrim != nullptr);
        auto* sheet = scrim->findChild<Sheet*>();
        QVERIFY(sheet != nullptr);
        QVERIFY(sheet->isOpen());
        QCOMPARE(sheet->closeButton()->accessibleName(), u"Close"_s);
        QCOMPARE(sheet->closeButton()->toolTip(), u"Close (Esc)"_s);
        QVERIFY(sheet->closeButton()->isVisible());
        QVERIFY(window.rect().contains(sheet->geometry().translated(scrim->pos())));
        QVERIFY2(testing::allFaults(scrim).isEmpty(), qPrintable(listed(testing::allFaults(scrim))));

        if (sheet->primaryButton() != nullptr) {
            QVERIFY(sheet->cancelButton() != nullptr);
            QVERIFY(sheet->cancelButton()->geometry().right() < sheet->primaryButton()->geometry().left());
            const QPoint primaryEnd = sheet->primaryButton()->mapTo(sheet, QPoint(sheet->primaryButton()->width(), 0));
            QVERIFY(sheet->width() - primaryEnd.x() <= pad::sheet() + 2);
        }

        QTest::keyClick(sheet, Qt::Key_Escape);
        QTRY_VERIFY(window.findChild<QWidget*>(u"sheetScrim"_s) == nullptr || !window.findChild<QWidget*>(u"sheetScrim"_s)->isVisible());
    }

    void aDestructiveSheetStartsOnCancel()
    {
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        gallery::openOverlay(&window, u"confirm"_s);
        Sheet* sheet = openSheet(&window);
        QVERIFY(sheet != nullptr);
        QCOMPARE(sheet->primaryButton()->text(), u"Delete 3 invoices"_s);
        QCOMPARE(QApplication::focusWidget(), sheet->cancelButton());
        QTest::keyClick(sheet->cancelButton(), Qt::Key_Return);
        QVERIFY(sheet->isOpen());
        sheet->finish(false);
    }

    void enterPressesTheButtonWithTheFocus()
    {
        QWidget window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new Sheet(u"Quit while it downloads?"_s);
        auto* field = new QLineEdit(sheet);
        sheet->body()->addWidget(field);
        const FootButtons foot = sheet->setFoot(u"Quit"_s);
        QSignalSpy quit(foot.primary, &QPushButton::clicked);
        QSignalSpy kept(foot.cancel, &QPushButton::clicked);
        sheet->open(&window);

        field->setFocus();
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(quit.size(), 1);
        foot.cancel->setFocus();
        QTest::keyClick(foot.cancel, Qt::Key_Return);
        QCOMPARE(kept.size(), 1);
        QCOMPARE(quit.size(), 1);
    }

    // A sheet widens for a foot of long button names rather than cutting them; a number box
    // is named once, not once more for its text part.
    void aSheetFitsItsFootAndANumberBoxIsNamedOnce()
    {
        QWidget window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new Sheet(u"Transcribe 4 files with Pro"_s);
        sheet->setWidthPx(360);
        auto* number = new QSpinBox(sheet);
        number->setAccessibleName(u"Characters per line"_s);
        sheet->body()->addWidget(number);
        const FootButtons foot = sheet->setFoot(u"Choose a plan"_s);
        connect(foot.primary, &QPushButton::clicked, sheet, [sheet] { sheet->finish(true); });
        QPushButton* way = button(u"Transcribe the first file and leave the rest"_s);
        connect(way, &QPushButton::clicked, sheet, [sheet] { sheet->finish(false); });
        sheet->addFootLead(way);
        sheet->open(&window);
        QTRY_VERIFY2(testing::allFaults(&window).isEmpty(), qPrintable(listed(testing::allFaults(&window))));
        QVERIFY(sheet->width() > scaled(360));
        number->setAccessibleName({});
        QCOMPARE(testing::unnamedFields(&window).size(), 1);
        sheet->finish(false);
    }

    void aMessageShownUnderTheFoldComesIntoView()
    {
        QWidget window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new Sheet(u"Export"_s);
        for (int i = 0; i < 14; ++i) {
            auto* field = new QLineEdit(sheet);
            field->setAccessibleName(u"Field %1"_s.arg(i));
            sheet->body()->addWidget(field);
        }
        auto* warning = new NoteBox(State::Warning, u"Notes.srt is already in this folder."_s, {}, sheet);
        warning->hide();
        sheet->body()->addWidget(warning);
        sheet->setCloseFoot();
        sheet->open(&window);
        QTRY_VERIFY(sheet->isVisible());
        auto* scroll = sheet->findChild<QScrollArea*>();
        QVERIFY(scroll != nullptr);
        QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0); // the body is taller than the room
        warning->show();
        sheet->reveal(warning);
        QTRY_VERIFY(scroll->viewport()->rect().contains(
            QRect(warning->mapTo(scroll->viewport(), QPoint(0, 0)), warning->size())));
        sheet->finish(false);
    }

    void fieldsShareOneHeightFocusedOrNot()
    {
        QWidget window;
        window.resize(400, 300);
        auto* column = new QVBoxLayout(&window);
        auto* line = new QLineEdit(&window);
        auto* number = new QSpinBox(&window);
        auto* choice = new QComboBox(&window);
        choice->addItem(u"2"_s);
        for (QWidget* field : std::initializer_list<QWidget*>{line, number, choice}) {
            column->addWidget(field);
        }
        column->addStretch();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        for (QWidget* field : std::initializer_list<QWidget*>{line, number, choice}) {
            const int before = field->height();
            field->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(field->hasFocus());
            QApplication::processEvents();
            QCOMPARE(field->height(), before);
        }
        QCOMPARE(number->height(), line->height());
        QCOMPARE(choice->height(), line->height());
    }

    // A field or drop-down shows its focus edge only when the keyboard brought the focus, as the
    // ring does: a click leaves the edge as it was, the caret saying where the typing goes
    // (2026-12-20 and 2026-12-21).
    void aClickedFieldShowsNoFocusEdge()
    {
        QWidget window;
        window.resize(400, 400);
        auto* column = new QVBoxLayout(&window);
        auto* start = new QPushButton(u"Start"_s, &window);
        auto* line = new QLineEdit(&window);
        auto* area = new QPlainTextEdit(&window);
        area->setFixedHeight(scaled(80));
        auto* number = new QSpinBox(&window);
        auto* choice = new QComboBox(&window);
        choice->addItems({u"Bars"_s, u"Fade"_s});
        column->addWidget(start);
        for (QWidget* field : std::initializer_list<QWidget*>{line, area, number, choice}) {
            column->addWidget(field);
        }
        column->addStretch();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // Only the edge: a clicked field gains a caret, which is right.
        const auto edge = [](QWidget* field) {
            const QImage image = field->grab().toImage();
            const int across = qRound(image.width() / image.devicePixelRatio());
            const int down = qRound(image.height() / image.devicePixelRatio());
            QList<QRgb> pixels;
            for (const QPoint at : {QPoint(1, down / 2), QPoint(across / 2, 1), QPoint(across / 2, down - 2)}) {
                pixels.append(image.pixel(at * image.devicePixelRatio()));
            }
            return pixels;
        };
        for (QWidget* field : std::initializer_list<QWidget*>{line, area, number, choice}) {
            const QString name = QString::fromLatin1(field->metaObject()->className());
            start->setFocus(Qt::MouseFocusReason);
            QTRY_VERIFY(start->hasFocus());
            QApplication::processEvents();
            const QList<QRgb> resting = edge(field);
            field->setFocus(Qt::MouseFocusReason);
            QTRY_VERIFY(field->hasFocus());
            QApplication::processEvents();
            QVERIFY2(edge(field) == resting, qPrintable(name + u" shows focus after a click"_s));
            start->setFocus(Qt::MouseFocusReason);
            // The Tab key as it arrives (ShortcutOverride, then the press that moves the focus).
            QKeyEvent tab(QEvent::ShortcutOverride, Qt::Key_Tab, Qt::NoModifier);
            QApplication::sendEvent(start, &tab);
            field->setFocus(Qt::TabFocusReason);
            QTRY_VERIFY(field->hasFocus());
            QApplication::processEvents();
            QVERIFY2(edge(field) != resting, qPrintable(name + u" shows no focus from Tab"_s));
        }
    }

    // Qt moves the focus "by Tab" on its own when the part that has it is hidden (a narrower
    // window folding it away). After a click that shows no ring on the part it lands on; after a
    // key it does (2026-12-21: a ring on the rail with no key pressed).
    void focusMovedByAHiddenPartShowsNoRingAfterAClick()
    {
        QWidget window;
        window.resize(300, 200);
        auto* column = new QVBoxLayout(&window);
        auto* first = new QPushButton(u"First"_s, &window);
        auto* folding = new QPushButton(u"Folding"_s, &window);
        auto* next = new QPushButton(u"Next"_s, &window);
        for (QPushButton* button : {first, folding, next}) {
            column->addWidget(button);
        }
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));

        QTest::mouseClick(folding, Qt::LeftButton);
        QTRY_VERIFY(folding->hasFocus());
        folding->hide();
        QTRY_VERIFY(next->hasFocus() || first->hasFocus());
        QWidget* landed = QApplication::focusWidget();
        QVERIFY2(!showsFocusRing(landed), "a ring after a click, where a hidden part passed the focus on");

        // From the keyboard the ring shows, on Tab and on a part hidden after a key.
        QTest::keyClick(landed, Qt::Key_Tab);
        QTRY_VERIFY(QApplication::focusWidget() != landed);
        QVERIFY2(showsFocusRing(QApplication::focusWidget()), "no ring after Tab");
        folding->show();
        folding->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(folding->hasFocus());
        folding->hide();
        QTRY_VERIFY(!folding->hasFocus());
        QVERIFY2(showsFocusRing(QApplication::focusWidget()), "no ring after a key, where a hidden part passed the focus on");

        // A key that does not move the focus (Esc closing a page, Enter, a letter) hides the part
        // that had it: the focus Qt passes on "by Tab" shows no ring
        // (2026-12-21: a ring on the rail's Home "at random", after Esc left Now playing).
        folding->show();
        QTest::mouseClick(folding, Qt::LeftButton);
        QTRY_VERIFY(folding->hasFocus());
        for (const Qt::Key key : {Qt::Key_Escape, Qt::Key_Return, Qt::Key_A}) {
            folding->show();
            folding->setFocus(Qt::MouseFocusReason);
            QTRY_VERIFY(folding->hasFocus());
            QTest::keyClick(folding, key);
            folding->hide();
            QTRY_VERIFY(!folding->hasFocus());
            QVERIFY2(!showsFocusRing(QApplication::focusWidget()),
                     qPrintable(u"a ring after a key that moves nothing: "_s + QKeySequence(key).toString()));
        }
        // The arrows move the focus as Tab does.
        QTest::keyClick(QApplication::focusWidget(), Qt::Key_Down);
        folding->show();
        folding->setFocus(Qt::TabFocusReason);
        QTRY_VERIFY(folding->hasFocus());
        QVERIFY2(showsFocusRing(folding), "no ring after an arrow key");
    }

    // A sheet closed with Esc gives its opener the ring back only if it showed one as the sheet
    // opened: clicked, then Esc, it shows none (2026-12-21: a ring on the rail's
    // Settings after its sheet closed); reached by Tab, it does.
    void aSheetGivesTheRingBackOnlyWhereItWas()
    {
        QWidget window;
        window.resize(640, 480);
        auto* column = new QVBoxLayout(&window);
        auto* first = new QPushButton(u"First"_s, &window);
        auto* opener = new QPushButton(u"Settings"_s, &window);
        column->addWidget(first);
        column->addWidget(opener);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        const auto openAndEscape = [&window] {
            auto* sheet = new Sheet(u"Settings"_s, &window);
            sheet->open(&window);
            QTRY_VERIFY(sheet->isOpen());
            bool closed = false;
            QObject::connect(sheet, &Sheet::closed, &window, [&closed] { closed = true; });
            QTest::keyClick(QApplication::focusWidget(), Qt::Key_Escape);
            QTRY_VERIFY(closed);
        };

        QTest::mouseClick(opener, Qt::LeftButton);
        QTRY_VERIFY(opener->hasFocus());
        openAndEscape();
        QTRY_VERIFY(opener->hasFocus());
        QVERIFY2(!showsFocusRing(opener), "a ring on a clicked opener after Esc closed its sheet");

        first->setFocus(Qt::MouseFocusReason);
        QTRY_VERIFY(first->hasFocus());
        QTest::keyClick(first, Qt::Key_Tab);
        QTRY_VERIFY(opener->hasFocus());
        QVERIFY(showsFocusRing(opener));
        openAndEscape();
        QTRY_VERIFY(opener->hasFocus());
        QVERIFY2(showsFocusRing(opener), "no ring on an opener reached by Tab after Esc closed its sheet");
    }

    // Esc closes only what is on top: an open sheet, or the text in a search field, before a
    // window-wide Esc shortcut (a page's Back) is used (2026-12-21: Esc on What's
    // new also left Now playing behind it).
    void escClosesOnlyWhatIsOnTop()
    {
        QWidget window;
        window.resize(640, 480);
        auto* column = new QVBoxLayout(&window);
        auto* back = new QPushButton(u"Back"_s, &window);
        back->setShortcut(QKeySequence(Qt::Key_Escape));
        QLineEdit* search = searchField(u"Search"_s, {}, &window);
        column->addWidget(back);
        column->addWidget(search);
        QSignalSpy backs(back, &QPushButton::clicked);
        window.show();
        window.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        QWindow* handle = window.windowHandle();
        // A button's shortcut clicks it a moment later (animateClick): wait that long before
        // saying it was not clicked.
        const auto settle = [] { QTest::qWait(250); };

        // A sheet: Esc closes it and nothing else, whichever part of it has the focus.
        for (int part = 0; part < 2; ++part) {
            auto* sheet = new Sheet(u"What's new"_s);
            auto* field = new QLineEdit(sheet);
            sheet->body()->addWidget(field);
            sheet->open(&window);
            QTRY_VERIFY(sheet->isAncestorOf(QApplication::focusWidget()));
            if (part == 1) {
                field->setFocus();
            }
            QTest::keyClick(handle, Qt::Key_Escape);
            QTRY_VERIFY(!sheet->isOpen());
            settle();
            QCOMPARE(backs.size(), 0);
        }

        // A search field with text: Esc clears it first; then, empty, Esc goes on to Back.
        search->setText(u"jazz"_s);
        search->setFocus();
        QTRY_VERIFY(search->hasFocus());
        QTest::keyClick(handle, Qt::Key_Escape);
        QVERIFY(search->text().isEmpty());
        settle();
        QCOMPARE(backs.size(), 0);
        QTest::keyClick(handle, Qt::Key_Escape);
        QTRY_COMPARE(backs.size(), 1);
    }

    void aToolBarKeepsHiddenWhatTheAppHid()
    {
        QWidget window;
        window.resize(1024, 640);
        auto* column = new QVBoxLayout(&window);
        auto* bar = new ToolBar(&window);
        column->addWidget(bar);
        column->addStretch();
        auto* tools = new QWidget(bar);
        auto* row = new QHBoxLayout(tools);
        row->setContentsMargins(0, 0, 0, 0);
        row->addWidget(button(u"Copy text"_s, Kind::Default, Size::Default, {}, tools));
        bar->addWidget(tools);
        auto* find = new QAction(u"Find"_s, bar);
        find->setProperty("glyph", u"search"_s);
        QToolButton* findButton = bar->addAction(find);
        bar->addSeparator();
        bar->addWidget(button(u"Export"_s, Kind::Primary));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        // Hidden by the app, while a narrow window folds and a wide one unfolds.
        tools->hide();
        findButton->hide();
        for (const int width : {300, 1024, 280, 900}) {
            window.resize(width, 640);
            QTest::qWait(30);
            QVERIFY2(tools->isHidden(), qPrintable(u"at %1 px"_s.arg(width)));
            QVERIFY2(findButton->isHidden(), qPrintable(u"at %1 px"_s.arg(width)));
            // Nothing to fold but what the app hid: no More button with an empty menu.
            QVERIFY(bar->moreButton()->isHidden());
        }
        // Shown again by the app, it folds and comes back as before.
        findButton->show();
        window.resize(200, 640);
        QTRY_VERIFY(bar->moreButton()->isVisible());
        QVERIFY(findButton->isHidden());
        window.resize(1024, 640);
        QTRY_VERIFY(findButton->isVisible());
        QVERIFY(bar->moreButton()->isHidden());

        // Hidden through its action while folded into More, it stays hidden when the bar
        // unfolds, and leaves the More menu.
        window.resize(200, 640);
        QTRY_VERIFY(findButton->isHidden());
        find->setVisible(false);
        window.resize(1024, 640);
        QTest::qWait(30);
        QVERIFY(findButton->isHidden());
        window.resize(200, 640);
        QTest::qWait(30);
        QVERIFY(!bar->moreButton()->menu()->actions().contains(find));
        find->setVisible(true);
        window.resize(1024, 640);
        QTRY_VERIFY(findButton->isVisible());
    }

    void aLongChoiceIsCutWithItsWholeNameInTheTip()
    {
        QWidget window;
        window.resize(1024, 640);
        auto* column = new QVBoxLayout(&window);
        auto* combo = new QComboBox(&window);
        combo->setAccessibleName(u"Microphone"_s);
        const QString long_ = u"Core Ultra 200H/200V Series Processors HD Audio Microphones"_s;
        combo->addItems({long_, u"Headset"_s});
        combo->setFixedWidth(scaled(220));
        column->addWidget(combo);
        column->addStretch();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE(combo->toolTip(), long_);
        combo->setCurrentIndex(1);
        QTRY_VERIFY(combo->toolTip().isEmpty());
        // A tooltip the app set is its own.
        combo->setToolTip(u"The microphone to record from"_s);
        combo->setCurrentIndex(0);
        QTest::qWait(50);
        QCOMPARE(combo->toolTip(), u"The microphone to record from"_s);
    }

    void aFormSaysWhyItsButtonIsGrey()
    {
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        gallery::openOverlay(&window, u"form"_s);
        Sheet* sheet = openSheet(&window);
        QVERIFY(sheet != nullptr);
        QVERIFY(!sheet->primaryButton()->isEnabled());
        QVERIFY(sheet->footLine()->isVisible());
        QCOMPARE(sheet->footLine()->text(), u"Add a name to save."_s);
        QCOMPARE(sheet->primaryButton()->accessibleDescription(), u"Add a name to save."_s);
        auto* name = qobject_cast<QLineEdit*>(QApplication::focusWidget());
        QVERIFY(name != nullptr);
        QCOMPARE(name->accessibleName(), u"Name or company"_s);
        QTest::keyClicks(name, u"Brightside Bakery"_s);
        QVERIFY(sheet->primaryButton()->isEnabled());
        QVERIFY(!sheet->footLine()->isVisible());
        sheet->finish(false);
    }

    void aToastHasUndoAndANamedDismiss()
    {
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        bool undone = false;
        Toast* toast = showToast(&window, u"3 invoices deleted"_s, u"Undo"_s, [&undone] { undone = true; });
        QTRY_VERIFY(toast->isVisible());
        QTRY_COMPARE(toast->dismissButton()->accessibleName(), u"Dismiss"_s);
        QTRY_VERIFY(!toast->dismissButton()->toolTip().isEmpty());
        QTRY_COMPARE(toast->actionButton()->text(), u"Undo"_s);
        const QRect box(toast->mapTo(&window, QPoint(0, 0)), toast->size());
        QVERIFY(window.rect().contains(box));
        QVERIFY(qAbs(box.center().x() - window.rect().center().x()) <= 1);
        QVERIFY2(testing::overlaysWithoutClose(&window).isEmpty(),
                 qPrintable(listed(testing::overlaysWithoutClose(&window))));
        toast->actionButton()->click();
        QVERIFY(undone);
    }

    // The desktop's text size changes while the app runs: spacing, margins and fixed sizes
    // follow at once, and going back gives the first layout again.
    void aLiveTextSizeChangeRelaysTheWindow()
    {
        const QFont before = QApplication::font();
        QFont small = before;
        small.setPointSizeF(10.0);
        QApplication::setFont(small);
        QTest::qWait(20);
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.growToContent();
        auto* probe = new QWidget(&window);
        auto* box = new QVBoxLayout(probe);
        box->setSpacing(gap::groups());
        box->setContentsMargins(pad::page(), pad::card(), pad::page(), pad::card());
        auto* knob = new QWidget(probe);
        knob->setFixedSize(scaled(36), scaled(36));
        box->addWidget(knob);
        const int spacing = box->spacing();
        const QMargins margins = box->contentsMargins();

        QApplication::setFont(before);
        QTest::qWait(100);
        window.growToContent();
        QTest::qWait(50);
        window.growToContent();
        QTRY_VERIFY(gap::groups() > spacing);
        QTRY_COMPARE(box->spacing(), gap::groups());
        QTRY_COMPARE(box->contentsMargins(), QMargins(pad::page(), pad::card(), pad::page(), pad::card()));
        QTRY_COMPARE(knob->size(), QSize(scaled(36), scaled(36)));
        QTRY_VERIFY2(testing::allFaults(&window).isEmpty(), qPrintable(listed(testing::allFaults(&window))));

        QApplication::setFont(small);
        QTRY_COMPARE(box->spacing(), spacing);
        QTRY_COMPARE(box->contentsMargins(), margins);
        QTRY_COMPARE(knob->size(), QSize(scaled(36), scaled(36)));
        QApplication::setFont(before);
        QTest::qWait(50);
    }

    void anOpenDialogWindowIsAFault()
    {
        QVERIFY(testing::dialogWindows().isEmpty());
        QDialog stray; // ui_lint: dialog allowed: what the guard must catch
        stray.show();
        QVERIFY(QTest::qWaitForWindowExposed(&stray));
        QCOMPARE(testing::dialogWindows().size(), 1);
        stray.close();
        QVERIFY(testing::dialogWindows().isEmpty());
    }

    void theGuardsCatchFaults()
    {
        QWidget window;
        window.resize(300, 200);
        auto* dead = new QPushButton(u"Does nothing"_s, &window);
        dead->setGeometry(10, 10, 120, 32);
        auto* nameless = new QToolButton(&window);
        nameless->setGeometry(20, 20, 32, 32);
        auto* field = new QLineEdit(&window);
        field->setGeometry(10, 100, 120, 32);
        auto* cut = new QLabel(u"A label that is far too long for the room it was given"_s, &window);
        cut->setGeometry(150, 100, 40, 20);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(!testing::deadButtons(&window).isEmpty());
        QVERIFY(!testing::iconButtonsWithoutTooltip(&window).isEmpty());
        QVERIFY(!testing::unnamedFields(&window).isEmpty());
        QVERIFY(!testing::clippedText(&window).isEmpty());
        QVERIFY(!testing::overlaps(&window).isEmpty());
        nameless->setProperty("floating", true);
        QVERIFY2(testing::overlaps(&window).isEmpty(), qPrintable(listed(testing::overlaps(&window))));
    }

    void aButtonsIconTakesItsOwnColour()
    {
        const auto has = [](QWidget* widget, const QColor& wanted) {
            const QImage picture = widget->grab().toImage();
            for (int y = 0; y < picture.height(); ++y) {
                for (int x = 0; x < picture.width(); ++x) {
                    const QColor c = picture.pixelColor(x, y);
                    if (qAbs(c.red() - wanted.red()) + qAbs(c.green() - wanted.green()) + qAbs(c.blue() - wanted.blue()) < 12) {
                        return true;
                    }
                }
            }
            return false;
        };
        QWidget window;
        QToolButton* mark = iconButton(u"bookmark"_s, u"Save"_s, {}, Kind::Flat, Size::Default, &window);
        window.resize(60, 60);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QColor accent = color(Tone::Accent);
        QVERIFY(!has(mark, accent));
        setButtonIcon(mark, u"bookmark-filled"_s, Tone::Accent);
        QVERIFY(has(mark, accent));
        setButtonIcon(mark, u"bookmark"_s);
        QVERIFY(!has(mark, accent));
    }

    // A part of a window in an accent of its own (a player in its song's colours): the widgets in
    // it draw with it, those beside it keep the app's, and an invalid colour gives the app's back.
    // The rail's app tile can take an accent of its own (2026-12-21: the tile
    // in the song's cover colours beside Now playing).
    void theRailsTileTakesAScopedAccent()
    {
        Rail rail(u"App"_s, u"radio"_s);
        rail.resize(rail.sizeHint().expandedTo(QSize(scaled(200), scaled(300))));
        rail.show();
        QVERIFY(QTest::qWaitForWindowExposed(&rail));
        auto* tile = rail.findChild<QWidget*>(u"railBrand"_s);
        QVERIFY(tile != nullptr);
        const auto tileColour = [tile] {
            const QImage image = tile->grab().toImage();
            // Just inside the tile's top left corner, past its rounding.
            return image.pixelColor(QPoint(scaled(16), scaled(10)) * image.devicePixelRatio());
        };
        QCOMPARE(tileColour().rgb(), tokens().accentStrong.rgb());
        const Brand green{QColor(0x2A, 0x8C, 0x4E), QColor(0x57, 0xE3, 0x89), {}, {}};
        setScopedBrand(tile, green);
        QCOMPARE(tileColour().rgb(), tokens(tile).accentStrong.rgb());
        QVERIFY(tokens(tile).accentStrong != tokens().accentStrong);
        setScopedBrand(tile, Brand{});
        QCOMPARE(tileColour().rgb(), tokens().accentStrong.rgb());
    }

    void aScopeDrawsInItsOwnAccent()
    {
        QWidget window;
        auto* row = new QHBoxLayout(&window);
        auto* scope = new QWidget(&window);
        auto* inner = new QHBoxLayout(scope);
        QToolButton* inside = iconButton(u"heart"_s, u"Favourite"_s, {}, Kind::Flat, Size::Default, scope);
        inner->addWidget(inside);
        QToolButton* outside = iconButton(u"heart"_s, u"Favourite"_s, {}, Kind::Flat, Size::Default, &window);
        row->addWidget(scope);
        row->addWidget(outside);
        setButtonIcon(inside, u"heart"_s, Tone::Accent);
        setButtonIcon(outside, u"heart"_s, Tone::Accent);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        const QColor app = color(Tone::Accent);
        const Brand green{QColor(0x2A, 0x8C, 0x4E), QColor(0x57, 0xE3, 0x89), {}, {}};
        setScopedBrand(scope, green);
        const QColor own = tokens(inside).accent;
        QVERIFY(own != app);
        QCOMPARE(own, tokensFor(green, config().mood, isDark()).accent);
        QCOMPARE(tokens(scope).link, tokensFor(green, config().mood, isDark()).link);
        QCOMPARE(tokens(outside).accent, app);
        QCOMPARE(tokens(&window).accent, app);
        QCOMPARE(color(Tone::Accent, inside), own);
        QCOMPARE(color(Tone::Accent), app);
        // Only the accent moves: the page's colours stay the app's.
        QCOMPARE(tokens(inside).bg, tokens().bg);
        QCOMPARE(tokens(inside).text, tokens().text);

        // Drawn: the heart in the scope is green, the one beside it the app's colour.
        const auto has = [](QWidget* widget, const QColor& wanted) {
            const QImage picture = widget->grab().toImage();
            for (int y = 0; y < picture.height(); ++y) {
                for (int x = 0; x < picture.width(); ++x) {
                    const QColor c = picture.pixelColor(x, y);
                    if (qAbs(c.red() - wanted.red()) + qAbs(c.green() - wanted.green()) + qAbs(c.blue() - wanted.blue()) < 12) {
                        return true;
                    }
                }
            }
            return false;
        };
        QVERIFY(has(inside, own));
        QVERIFY(!has(inside, app));
        QVERIFY(has(outside, app));

        // A change of theme works the scope's accent out again for the new theme.
        setTheme(Theme::Dark);
        QCOMPARE(tokens(inside).accent, tokensFor(green, config().mood, true).accent);
        setTheme(Theme::Light);

        setScopedBrand(scope, {});
        QCOMPARE(tokens(inside).accent, app);
        // A scope that goes away takes its accent with it.
        setScopedBrand(scope, green);
        delete scope;
        QCOMPARE(tokens(&window).accent, app);
    }
};

QTEST_MAIN(GuardsTest)
#include "tst_guards.moc"
