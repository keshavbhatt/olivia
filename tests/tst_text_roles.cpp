// SPDX-License-Identifier: MIT
#include "tk/ui/style.h"
#include "tk/ui/icons.h"
#include "tk/ui/text.h"
#include "tk/ui/progress.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/testing.h"

#include <QApplication>
#include <QImage>
#include <QLabel>
#include <QSignalSpy>
#include <QLayout>
#include <QMenu>
#include <QVBoxLayout>
#include <QTest>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>

using namespace Qt::StringLiterals;
using namespace tk::ui;

class TextRolesTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        Config config;
        config.brand = Brand{QColor(0x0F7F5F), {}, {}};
        config.appName = u"Test"_s;
        init(*qApp, config);
    }

    void scaleHasAFloorAndACap_data()
    {
        QTest::addColumn<double>("desktopPt");
        QTest::addColumn<double>("basePt");
        QTest::addColumn<double>("k");
        QTest::newRow("9 pt: the floor") << 9.0 << 10.0 << 1.0;
        QTest::newRow("10 pt") << 10.0 << 10.0 << 1.0;
        QTest::newRow("13 pt") << 13.0 << 13.0 << 1.3;
        QTest::newRow("20 pt: the cap") << 20.0 << 20.0 << 1.6;
    }

    void scaleHasAFloorAndACap()
    {
        QFETCH(double, desktopPt);
        QFETCH(double, basePt);
        QFETCH(double, k);
        const TextScale scale = textScaleFor(desktopPt);
        QCOMPARE(scale.basePt, basePt);
        QCOMPARE(scale.k, k);
    }

    void rolesAreRatiosOfTheBody_data()
    {
        QTest::addColumn<double>("desktopPt");
        QTest::addColumn<double>("display");
        QTest::addColumn<double>("title");
        QTest::addColumn<double>("heading");
        QTest::addColumn<double>("body");
        QTest::addColumn<double>("small");
        QTest::addColumn<double>("stageDisplay");
        QTest::addColumn<double>("stageTitle");
        QTest::newRow("9 pt") << 9.0 << 22.0 << 17.0 << 12.5 << 10.0 << 9.0 << 23.0 << 27.0;
        QTest::newRow("10 pt") << 10.0 << 22.0 << 17.0 << 12.5 << 10.0 << 9.0 << 23.0 << 27.0;
        QTest::newRow("13 pt") << 13.0 << 28.6 << 22.1 << 16.25 << 13.0 << 11.7 << 29.9 << 35.1;
        QTest::newRow("20 pt") << 20.0 << 44.0 << 34.0 << 25.0 << 20.0 << 18.0 << 46.0 << 54.0;
    }

    void rolesAreRatiosOfTheBody()
    {
        QFETCH(double, desktopPt);
        const double base = textScaleFor(desktopPt).basePt;
        const auto near = [](double a, double b) { return qAbs(a - b) < 0.001; };
        QFETCH(double, display);
        QFETCH(double, title);
        QFETCH(double, heading);
        QFETCH(double, body);
        QFETCH(double, small);
        QFETCH(double, stageDisplay);
        QFETCH(double, stageTitle);
        QVERIFY(near(rolePointSize(Role::Display, base, Mood::Refined), display));
        QVERIFY(near(rolePointSize(Role::Title, base, Mood::Refined), title));
        QVERIFY(near(rolePointSize(Role::Heading, base, Mood::Refined), heading));
        QVERIFY(near(rolePointSize(Role::Body, base, Mood::Refined), body));
        QVERIFY(near(rolePointSize(Role::BodyStrong, base, Mood::Refined), body));
        QVERIFY(near(rolePointSize(Role::Small, base, Mood::Refined), small));
        QVERIFY(near(rolePointSize(Role::Label, base, Mood::Refined), small));
        QVERIFY(near(rolePointSize(Role::Mono, base, Mood::Refined), small));
        QVERIFY(near(rolePointSize(Role::Display, base, Mood::Stage), stageDisplay));
        QVERIFY(near(rolePointSize(Role::Title, base, Mood::Stage), stageTitle));
        QVERIFY(near(rolePointSize(Role::Heading, base, Mood::Stage), heading));
    }

    void theDesktopFontDrivesEverything_data()
    {
        QTest::addColumn<double>("desktopPt");
        QTest::newRow("9 pt") << 9.0;
        QTest::newRow("10 pt") << 10.0;
        QTest::newRow("13 pt") << 13.0;
        QTest::newRow("20 pt") << 20.0;
    }

    void theDesktopFontDrivesEverything()
    {
        QFETCH(double, desktopPt);
        QLabel title;
        setRole(&title, Role::Title);
        QFont desktop = QApplication::font();
        const QString family = desktop.family();
        desktop.setPointSizeF(desktopPt);
        QApplication::setFont(desktop);
        QCoreApplication::processEvents();

        const TextScale want = textScaleFor(desktopPt);
        QCOMPARE(QApplication::font().pointSizeF(), want.basePt);
        QCOMPARE(textScale(), want.k);
        QCOMPARE(font(Role::Body).pointSizeF(), want.basePt);
        QVERIFY(font(Role::Body).pointSizeF() >= 10.0);
        QVERIFY(textScale() <= 1.6);
        QCOMPARE(font(Role::Body).family(), family);
        QCOMPARE(font(Role::Title).family(), family);
        QCOMPARE(size::control(), qRound(32 * want.k));
        QCOMPARE(size::row(), qRound(40 * want.k));
        QCOMPARE(gap::related(), qRound(8 * want.k));
        QCOMPARE(scaled(100), qRound(100 * want.k));
        QVERIFY(qAbs(title.font().pointSizeF() - (want.basePt * 1.7)) < 0.001);
        QVERIFY(font(Role::Small).pointSizeF() >= 9.0);
        QVERIFY(font(Role::BodyStrong).weight() > font(Role::Body).weight());
        if (desktopPt <= 10.0) {
            QCOMPARE(size::control(), 32);
            QCOMPARE(font(Role::Body).pointSizeF(), 10.0);
        }
        if (desktopPt >= 20.0) {
            QCOMPARE(size::control(), 51);
        }
    }

    void theAppsSizeMultipliesTheScale_data()
    {
        QTest::addColumn<double>("desktopPt");
        QTest::addColumn<double>("size");
        QTest::addColumn<double>("k");
        QTest::addColumn<double>("bodyPt");
        QTest::newRow("10 pt at 100%") << 10.0 << 1.0 << 1.0 << 10.0;
        QTest::newRow("10 pt at 110%") << 10.0 << 1.1 << 1.1 << 11.0;
        QTest::newRow("10 pt at 125%") << 10.0 << 1.25 << 1.25 << 12.5;
        QTest::newRow("10 pt at 150%") << 10.0 << 1.5 << 1.5 << 15.0;
        QTest::newRow("9 pt at 150%: the floor first") << 9.0 << 1.5 << 1.5 << 15.0;
        QTest::newRow("11 pt at 125%") << 11.0 << 1.25 << 1.375 << 13.75;
        QTest::newRow("13 pt at 150%: the cap") << 13.0 << 1.5 << 1.6 << 16.0;
        QTest::newRow("20 pt at 150%: never under the desktop") << 20.0 << 1.5 << 1.6 << 20.0;
        QTest::newRow("under 100% counts as 100%") << 10.0 << 0.9 << 1.0 << 10.0;
        QTest::newRow("over 150% counts as 150%") << 10.0 << 2.0 << 1.5 << 15.0;
    }

    void theAppsSizeMultipliesTheScale()
    {
        QFETCH(double, desktopPt);
        QFETCH(double, size);
        QFETCH(double, k);
        QFETCH(double, bodyPt);
        const TextScale scale = textScaleFor(desktopPt, size);
        QVERIFY(qAbs(scale.k - k) < 0.0001);
        QVERIFY(qAbs(scale.basePt - bodyPt) < 0.0001);
    }

    // The guard the decision names: 150% on a 13 pt desktop gives 1.6, not 1.95.
    void at150PercentOnA13PtDesktopTheScaleIs1Point6()
    {
        QFont desktop = QApplication::font();
        desktop.setPointSizeF(13.0);
        QApplication::setFont(desktop);
        QCoreApplication::processEvents();
        QCOMPARE(textScale(), 1.3);

        QSignalSpy told(notifier(), &StyleNotifier::scaleChanged);
        setTextSize(1.5);
        QCOMPARE(textSize(), 1.5);
        QCOMPARE(textScale(), 1.6);
        QCOMPARE(told.count(), 1);
        QCOMPARE(size::control(), qRound(32 * 1.6));
        QCOMPARE(gap::groups(), scaled(16));
        QVERIFY(qAbs(font(Role::Body).pointSizeF() - 16.0) < 0.001);
        QVERIFY(qAbs(QApplication::font().pointSizeF() - 16.0) < 0.001);

        // The desktop's own size changes under it: still multiplied, still capped.
        desktop.setPointSizeF(10.0);
        QApplication::setFont(desktop);
        QCoreApplication::processEvents();
        QCOMPARE(textScale(), 1.5);
        QVERIFY(qAbs(font(Role::Body).pointSizeF() - 15.0) < 0.001);

        setTextSize(1.0);
        QCOMPARE(textScale(), 1.0);
        QVERIFY(qAbs(QApplication::font().pointSizeF() - 10.0) < 0.001);
        setTextSize(0.9);
        QCOMPARE(textSize(), 1.0);
        QCOMPARE(textSizeChoices(), QList<qreal>({1.0, 1.1, 1.25, 1.5}));
    }

    void stageTitlesAreBold()
    {
        Config stage = config();
        stage.mood = Mood::Stage;
        setConfig(stage);
        QCOMPARE(font(Role::Title).weight(), QFont::Bold);
        QCOMPARE(font(Role::BodyStrong).weight(), QFont::Bold);
        stage.mood = Mood::Refined;
        setConfig(stage);
        QCOMPARE(font(Role::BodyStrong).weight(), QFont::DemiBold);
    }

    void aRichNoteKeepsItsMarkupAndSendsItsLinks()
    {
        NoteBox note(State::Note, u"plain <b>not bold</b>"_s);
        QVERIFY(note.words()->text().contains(u"&lt;b&gt;"_s)); // plain text is escaped
        note.setRichText(u"<b>Lead.</b> More, %1."_s.arg(inlineLink(u"#more"_s, u"Read <this>"_s)));
        QVERIFY(note.words()->text().contains(u"<b>Lead.</b>"_s));
        QVERIFY(note.words()->text().contains(u"Read &lt;this&gt;"_s));
        QCOMPARE(note.accessibleName(), u"Lead. More, Read <this>."_s);
        QFont bigger = note.words()->font();
        bigger.setPointSizeF(bigger.pointSizeF() + 2);
        note.words()->setFont(bigger); // a font change keeps the markup
        QVERIFY(note.words()->text().contains(u"<b>Lead.</b>"_s));
        QSignalSpy links(&note, &NoteBox::linkActivated);
        Q_EMIT note.words()->linkActivated(u"#more"_s);
        QCOMPARE(links.count(), 1);
    }

    // A note can stand for work under way: its line becomes a progress line, its button stays.
    void aNoteCanShowProgress()
    {
        QWidget window;
        auto* layout = new QVBoxLayout(&window);
        auto* box = new NoteBox(State::Note, u"The model is not here yet."_s, u"Cancel"_s, &window);
        layout->addWidget(box);
        box->setProgressShown(true);
        box->progressLine()->setWords(u"Downloading the model"_s);
        box->progressLine()->setFraction(0.4);
        window.resize(600, 120);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(box->progressLine()->isVisible());
        QVERIFY(!box->words()->isVisible());
        QVERIFY(box->actionButton()->isVisible());
        QCOMPARE(testing::allFaults(&window), QStringList());
        box->setProgressShown(false);
        QVERIFY(!box->progressLine()->isVisible());
        QVERIFY(box->words()->isVisible());
    }

    void aNoteShownOnceCanBeDismissed()
    {
        QWidget window;
        window.resize(720, 200);
        auto* note = new NoteBox(State::Note, u"Your trial has ended."_s, u"What it adds"_s, &window);
        note->setGeometry(0, 0, 720, 80);
        QVERIFY(note->dismissButton() == nullptr);
        note->setDismissible(true);
        QToolButton* x = note->dismissButton();
        QVERIFY(x != nullptr);
        QCOMPARE(x->toolTip(), u"Dismiss"_s);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        // The action keeps its place before Dismiss, which ends the line.
        QVERIFY(note->actionButton()->geometry().right() < x->geometry().left());
        QSignalSpy gone(note, &NoteBox::dismissed);
        x->click();
        QCOMPARE(gone.count(), 1);
        QVERIFY(note->isHidden());
    }

    void aStyleChangeLeavesANotesWordsInPlace()
    {
        NoteBox note(State::Note, u"One purchase opens them all."_s, u"Get it"_s);
        const QMargins own = note.words()->contentsMargins();
        QVERIFY(own.top() > 0);
        // Before the layout gave the words their size, as for a sheet on its way up.
        for (const int height : {0, 4, 40}) {
            note.words()->resize(200, height);
            QEvent change(QEvent::StyleChange);
            QCoreApplication::sendEvent(note.words(), &change);
            QCOMPARE(note.words()->contentsMargins(), own);
        }
    }

    void aNoteDismissedOnceAndBackIsAsItWas()
    {
        // A plain note that gains Dismiss and loses it again keeps the padding it started with.
        NoteBox plain(State::Note, u"Saved in Documents."_s);
        NoteBox note(State::Note, u"Saved in Documents."_s);
        note.setDismissible(true);
        note.setDismissible(false);
        QVERIFY(note.dismissButton() == nullptr);
        QCOMPARE(note.layout()->contentsMargins(), plain.layout()->contentsMargins());
        QCOMPARE(note.words()->contentsMargins(), plain.words()->contentsMargins());
        QCOMPARE(note.sizeHint(), plain.sizeHint());
    }

    void aLinkInTextIsUnderlined()
    {
        QTextDocument doc;
        doc.setHtml(u"What Pro adds, or %1."_s.arg(inlineLink(u"#check"_s, u"Check again"_s)));
        QTextCursor at(&doc);
        at.setPosition(int(QStringLiteral("What Pro adds, or C").size()));
        QVERIFY(at.charFormat().isAnchor());
        QVERIFY(at.charFormat().fontUnderline());
        at.setPosition(3);
        QVERIFY(!at.charFormat().fontUnderline());
    }

    void aLinkTakesTheNewThemesColour()
    {
        setTheme(Theme::Dark);
        QWidget window;
        auto* line = label(u"or %1."_s.arg(inlineLink(u"#choose"_s, u"choose files"_s)), Role::Small, Tone::Muted, &window);
        line->setTextFormat(Qt::RichText);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(line->palette().color(QPalette::Link), tokens().link);
        setTheme(Theme::Light);
        QCoreApplication::processEvents();
        QCOMPARE(line->palette().color(QPalette::Link), tokens().link);
        const QImage shot = line->grab().toImage();
        bool dark = false;
        for (int y = 0; y < shot.height() && !dark; ++y) {
            for (int x = 0; x < shot.width() && !dark; ++x) {
                const QColor c = shot.pixelColor(x, y);
                dark = std::abs(c.red() - tokens().link.red()) + std::abs(c.green() - tokens().link.green()) +
                           std::abs(c.blue() - tokens().link.blue()) < 40;
            }
        }
        QVERIFY2(dark, "the link is drawn in the light theme's colour");
    }

    // Words from outside the app (a station's name, a song title) are shown as written: tags in
    // them are neither drawn bold nor made links or pictures, in labels, toasts, menu headings,
    // cut labels and their tooltips.
    void outsideWordsShowAsWritten()
    {
        const QString raw = u"<b>x</b><a href='http://e'>y</a><img src='z.png'>"_s;
        QWidget window;
        window.resize(scaled(640), scaled(400));
        auto* plain = label(raw, Role::Body, Tone::Text, &window);
        auto* cut = new ElidedLabel(raw, &window);
        cut->setGeometry(0, scaled(40), scaled(40), scaled(24));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        QCOMPARE(plain->textFormat(), Qt::PlainText);
        QVERIFY(plain->sizeHint().width() >= plain->fontMetrics().horizontalAdvance(raw));
        QCOMPARE(cut->textFormat(), Qt::PlainText);

        // The whole name in the cut label's tooltip, as written.
        cut->repaint();
        QVERIFY(cut->isCut());
        QTextDocument tip;
        QVERIFY(Qt::mightBeRichText(cut->toolTip()));
        tip.setHtml(cut->toolTip());
        QCOMPARE(tip.toPlainText(), raw);

        Toast* toast = showToast(&window, raw);
        bool toastPlain = false;
        for (const QLabel* words : toast->findChildren<QLabel*>()) {
            toastPlain = toastPlain || (words->text() == raw && words->textFormat() == Qt::PlainText);
        }
        QVERIFY2(toastPlain, "the toast reads its words as rich text");

        QMenu menu;
        addMenuHeading(&menu, raw);
        const auto* heading = menu.findChild<QLabel*>(u"menuHeading"_s);
        QVERIFY(heading != nullptr);
        QCOMPARE(heading->textFormat(), Qt::PlainText);
    }

    // `text` drawn on white in a line of `direction`.
    static QImage inkOf(const QString& text, Qt::LayoutDirection direction)
    {
        QImage image(240, 40, QImage::Format_ARGB32);
        image.fill(Qt::white);
        QPainter p(&image);
        p.setLayoutDirection(direction);
        p.setPen(Qt::black);
        p.drawText(image.rect(), Qt::AlignVCenter | Qt::AlignRight | Qt::AlignAbsolute, text);
        return image;
    }

    // In a right-to-left menu a key still reads "Ctrl+,", not ",+Ctrl"; the menu draws it so.
    void aKeyReadsLeftToRightInARightToLeftLine()
    {
        const QString key = u"Ctrl+,"_s;
        // Bare, a right-to-left line reorders it; in its run it reads as in an English line.
        QVERIFY(inkOf(key, Qt::RightToLeft) != inkOf(key, Qt::LeftToRight));
        QCOMPARE(inkOf(leftToRightRun(key), Qt::RightToLeft), inkOf(key, Qt::LeftToRight));
        // The menu draws its keys through it: in a right-to-left window the key's end of the menu
        // looks as it does in a left-to-right one.
        const auto keyEnd = [](Qt::LayoutDirection direction) {
            QMenu menu;
            menu.setLayoutDirection(direction);
            QAction* item = menu.addAction(u"Settings"_s);
            item->setShortcut(QKeySequence(u"Ctrl+,"_s));
            item->setShortcutVisibleInContextMenu(true);
            menu.setFixedWidth(scaled(260));
            const QImage shot = menu.grab().toImage();
            return shot.copy(shot.width() / 2, 0, shot.width() / 2, shot.height());
        };
        QCOMPARE(keyEnd(Qt::RightToLeft), keyEnd(Qt::LeftToRight));
    }

    // A cut Arabic name in an English line keeps its "..." at its own end, its left.
    void aCutNameKeepsItsOwnDirection()
    {
        const QString name = QString::fromUtf8("\u0625\u0630\u0627\u0639\u0629 99 \u0627\u0644\u0642\u0627\u0647\u0631\u0629");
        const QString cut = name.left(9) + QChar(0x2026);
        // Bare, the "..." takes the English line's direction; in its own run, the name's.
        QVERIFY(inkOf(cut, Qt::LeftToRight) != inkOf(cut, Qt::RightToLeft));
        QCOMPARE(inkOf(ownDirectionRun(cut), Qt::LeftToRight), inkOf(cut, Qt::RightToLeft));
        // And the label draws it so: as the run in its own direction, not as the bare cut text.
        ElidedLabel label(name);
        label.setStyleSheet(u"background: white; color: black;"_s);
        label.resize(label.fontMetrics().horizontalAdvance(name) * 2 / 3, label.fontMetrics().height() + 4);
        QVERIFY(label.isCut());
        const QImage drawn = label.grab().toImage();
        const auto inkOf = [&](const QString& text) {
            QImage expected(drawn.size(), drawn.format());
            expected.setDevicePixelRatio(drawn.devicePixelRatio());
            expected.fill(Qt::white);
            QPainter p(&expected);
            // As a widget's painter: in the widget's direction, not guessed from the words.
            p.setLayoutDirection(label.layoutDirection());
            p.setFont(label.font());
            p.setPen(Qt::black);
            p.drawText(label.contentsRect(), static_cast<int>(label.alignment()), text);
            return expected;
        };
        const QString shown = label.fontMetrics().elidedText(name, Qt::ElideRight, label.contentsRect().width());
        QVERIFY(inkOf(ownDirectionRun(shown)) != inkOf(shown));
        QCOMPARE(drawn, inkOf(ownDirectionRun(shown)));
    }

    void aTooltipShowsOutsideWordsAsWritten()
    {
        const QString raw = u"<span style='font-size:300px'>Big</span> & <a href='http://e'>link</a>"_s;
        QTextDocument doc;
        doc.setHtml(plainTip(raw));
        QCOMPARE(doc.toPlainText(), raw);
        QVERIFY(doc.toHtml().contains(u"&lt;span"_s));
        // Words with no tag stay as they are, and a key's name still follows.
        QCOMPARE(plainTip(u"Jazz FM"_s), u"Jazz FM"_s);
        QCOMPARE(tipWithKey(u"Play"_s, QKeySequence(Qt::Key_Space)), u"Play (Space)"_s);
        doc.setHtml(tipWithKey(raw, QKeySequence(Qt::Key_Space)));
        QCOMPARE(doc.toPlainText(), raw + u" (Space)"_s);
        // A two-line name keeps its lines.
        doc.setHtml(plainTip(u"<b>a</b>\nb"_s));
        QCOMPARE(doc.toPlainText(), u"<b>a</b>\nb"_s);
    }

    void aStatusLinesMarkStaysOnItsLineInAFontWithLowLines()
    {
        QWidget window;
        auto* column = new QVBoxLayout(&window);
        auto* line = new StatusLine(State::Success, u"Changes are saved as you make them."_s);
        column->addWidget(line);
        column->addStretch();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTest::qWait(50); // the look sets the fonts once more after the first show
        QFont low = line->words()->font();
        low.setPixelSize(8);
        line->words()->setFont(low);
        QTest::qWait(50);
        QVERIFY(QFontMetrics(line->words()->font()).height() + 4 < size::icon());
        const QStringList faults = testing::iconsOffTheFirstLine(&window);
        QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u'\n')));
    }

    void aStatusLineCanCarryAnIconOfItsOwn()
    {
        StatusLine line(State::Note, u"Saved as you speak, in Music."_s);
        auto* mark = qobject_cast<Icon*>(line.mark());
        QVERIFY(mark != nullptr);
        const QString stateIcon = mark->icon();
        line.setIcon(u"folder"_s);
        QCOMPARE(mark->icon(), u"folder"_s);
        line.setState(State::Warning); // a new state keeps the line's own icon
        QCOMPARE(mark->icon(), u"folder"_s);
        line.setState(State::Note);
        line.setIcon({});
        QCOMPARE(mark->icon(), stateIcon);
    }

    // An app may change the finished colours; it is asked again on every theme switch, and what
    // is drawn follows.
    void anAppAdjustsTheFinishedColours()
    {
        const Config before = config();
        const Theme theme = tk::ui::theme();
        Config dyed = before;
        dyed.adjustTokens = [](Tokens& t) { t.bg = t.dark ? QColor(0x1B1028) : QColor(0xE8DDF4); };
        setConfig(dyed);
        setTheme(Theme::Dark);
        QCOMPARE(tokens().bg, QColor(0x1B1028));
        QCOMPARE(QApplication::palette().color(QPalette::Window), QColor(0x1B1028));
        setTheme(Theme::Light);
        QCOMPARE(tokens().bg, QColor(0xE8DDF4));
        setConfig(before);
        setTheme(theme);
        QVERIFY(tokens().bg != QColor(0xE8DDF4));
    }
};

QTEST_MAIN(TextRolesTest)
#include "tst_text_roles.moc"
