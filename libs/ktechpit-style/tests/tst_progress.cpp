// SPDX-License-Identifier: MIT
#include "tk/ui/ui.h"

#include <QApplication>
#include <QLabel>
#include <QProxyStyle>
#include <QTimer>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace tk::ui;

// The parts for long or slow work: time in words, a rate beside the count, signs of life.
class ProgressTest : public QObject
{
    Q_OBJECT

private:
    static bool says(const QWidget* line, const QString& text)
    {
        const auto labels = line->findChildren<QLabel*>();
        return std::any_of(labels.begin(), labels.end(),
                           [&text](const QLabel* l) { return l->text() == text && !l->isHidden(); });
    }

private Q_SLOTS:
    void initTestCase()
    {
        Config config;
        config.appName = u"Progress"_s;
        init(*qApp, config);
        setAnimationsOff(true);
    }

    void timeIsSaidInRoundWords_data()
    {
        QTest::addColumn<qint64>("seconds");
        QTest::addColumn<QString>("words");
        QTest::newRow("moments") << qint64(4) << u"a few seconds"_s;
        QTest::newRow("tens") << qint64(27) << u"about 30 seconds"_s;
        QTest::newRow("a minute") << qint64(70) << u"about a minute"_s;
        QTest::newRow("minutes") << qint64(4 * 60 + 10) << u"about 4 minutes"_s;
        QTest::newRow("many minutes") << qint64(23 * 60) << u"about 25 minutes"_s;
        QTest::newRow("an hour") << qint64(62 * 60) << u"about an hour"_s;
        QTest::newRow("hours") << qint64(6 * 3600 + 400) << u"about 6 hours"_s;
        QTest::newRow("a day") << qint64(25 * 3600) << u"about a day"_s;
        QTest::newRow("days") << qint64(3 * 86400) << u"about 3 days"_s;
    }

    void timeIsSaidInRoundWords()
    {
        QFETCH(qint64, seconds);
        QFETCH(QString, words);
        QCOMPARE(aboutDuration(seconds), words);
        QString opening = words;
        opening[0] = opening.at(0).toUpper();
        QCOMPARE(aboutDuration(seconds, true), opening);
    }

    void theRateFollowsTheCount()
    {
        ProgressLine line;
        line.setWords(u"Downloading the dictionary"_s);
        line.setCount(u"3.2 of 574 MB"_s);
        line.show();
        QVERIFY(says(&line, u"3.2 of 574 MB"_s));
        line.setRate(u"26 kB/s"_s);
        QVERIFY(says(&line, u"3.2 of 574 MB · 26 kB/s"_s));
        line.setRate({});
        QVERIFY(says(&line, u"3.2 of 574 MB"_s));
    }

    void theCountGoesUnderTheWordsWhenBothDoNotFit()
    {
        ProgressLine line;
        line.setWords(u"Downloading the Balanced model"_s);
        line.setCount(u"212 of 488 MB · about 40 seconds"_s);
        line.setRing(true);
        line.resize(scaled(700), line.sizeHint().height());
        line.show();
        QVERIFY(QTest::qWaitForWindowExposed(&line));
        const auto* words = line.findChildren<QLabel*>().constFirst();
        QLabel* count = nullptr;
        for (QLabel* l : line.findChildren<QLabel*>()) {
            if (l->text().startsWith(u"212"_s)) {
                count = l;
            }
        }
        QVERIFY(count != nullptr);
        // Wide: one line, the count at the right.
        QTRY_COMPARE(count->geometry().center().y() > words->geometry().bottom(), false);
        // Narrow: the words keep their line and the count goes under them, whole.
        line.resize(scaled(360), line.heightForWidth(scaled(360)) > 0 ? line.heightForWidth(scaled(360)) : 120);
        QTRY_VERIFY(count->geometry().top() >= words->geometry().bottom());
        QVERIFY(count->width() >= count->sizeHint().width());
        QCOMPARE(words->height() < 2 * words->fontMetrics().height(), true);
    }

    void signsOfLifeAreOffUnlessAsked()
    {
        ProgressLine line;
        QVERIFY(!line.hasSweep());
        QVERIFY(line.findChildren<BusyRing*>().isEmpty() ||
                !line.findChildren<BusyRing*>().constFirst()->isVisibleTo(&line));
        line.setSweep(true);
        line.setRing(true);
        line.show();
        QVERIFY(line.hasSweep());
        QVERIFY(line.findChildren<BusyRing*>().constFirst()->isVisibleTo(&line));
    }

    // Last, as it leaves the desktop without animations.
    void whatSaysWaitTurnsWithTheDesktopsAnimationsOff()
    {
        // A desktop with animations off, as Plasma's "Animation speed: Instant".
        class Instant : public QProxyStyle
        {
        public:
            using QProxyStyle::QProxyStyle;
            int styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* returned) const override
            {
                return hint == SH_Widget_Animation_Duration ? 0 : QProxyStyle::styleHint(hint, option, widget, returned);
            }
        };
        QApplication::setStyle(new Instant(QApplication::style()));
        setAnimationsOff(false);
        BusyRing ring;
        ring.show();
        QVERIFY(ring.findChild<QTimer*>()->isActive());
        ProgressLine waiting;
        waiting.setFraction(-1);
        waiting.show();
        QVERIFY(std::ranges::any_of(waiting.findChildren<QTimer*>(), &QTimer::isActive));
        // The shine over a bar with an amount is ornament, and stops.
        ProgressLine counted;
        counted.setSweep(true);
        counted.setFraction(0.4);
        counted.show();
        QVERIFY(std::ranges::none_of(counted.findChildren<QTimer*>(), &QTimer::isActive));
        // The app's own switch, for grabs, still stops them all.
        setAnimationsOff(true);
        BusyRing still;
        still.show();
        QVERIFY(!still.findChild<QTimer*>()->isActive());
    }
};

QTEST_MAIN(ProgressTest)
#include "tst_progress.moc"
