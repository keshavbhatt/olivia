#include "ui/dye.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace Qt::StringLiterals;
using namespace tk::ui;
using olivia::ui::dye;
using olivia::ui::Dyestuff;

namespace {

Tokens dyed(const Dyestuff& stuff, bool dark, bool black = false)
{
    Tokens t = tokensFor(Brand{QColor(0x6F4BC4), {}, {}}, Mood::Stage, dark);
    dye(t, stuff, black);
    return t;
}

} // namespace

class DyeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // data/dye.json holds the colours the design worked out for records all round the wheel.
    void matchesTheDesign()
    {
        const QHash<QString, QColor Tokens::*> names{
            {u"bg"_s, &Tokens::bg},
            {u"bar"_s, &Tokens::bar},
            {u"panel"_s, &Tokens::panel},
            {u"sheet-side"_s, &Tokens::sheetSide},
            {u"elevated"_s, &Tokens::elevated},
            {u"sunk"_s, &Tokens::sunk},
            {u"input"_s, &Tokens::input},
            {u"accent-soft"_s, &Tokens::accentSoft},
            {u"muted"_s, &Tokens::muted},
            {u"faint"_s, &Tokens::faint},
            {u"outline"_s, &Tokens::outline},
            {u"accent"_s, &Tokens::accent},
            {u"danger"_s, &Tokens::danger},
            {u"warning"_s, &Tokens::warning},
            {u"success"_s, &Tokens::success},
            {u"text"_s, &Tokens::text},
            {u"focus"_s, &Tokens::focus},
            {u"accent-text"_s, &Tokens::accentText},
            {u"border"_s, &Tokens::border},
            {u"border-raised"_s, &Tokens::borderRaised},
            {u"track"_s, &Tokens::track},
            {u"accent-strong"_s, &Tokens::accentStrong},
            {u"accent-hover"_s, &Tokens::accentHover},
            {u"accent-pressed"_s, &Tokens::accentPressed},
        };
        QFile file(QStringLiteral(OLIVIA_TEST_DATA "/dye.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QJsonArray cases = QJsonDocument::fromJson(file.readAll()).array();
        QCOMPARE(cases.size(), 288);
        for (const QJsonValue& value : cases) {
            const QJsonObject one = value.toObject();
            const Dyestuff stuff{.hue = one.value(u"hue"_s).toDouble(),
                                 .saturation = one.value(u"saturation"_s).toDouble(),
                                 .second = one.value(u"second"_s).toDouble()};
            const bool dark = one.value(u"dark"_s).toBool();
            const Tokens t = dyed(stuff, dark, one.value(u"black"_s).toBool());
            const QJsonObject colours = one.value(u"colours"_s).toObject();
            QCOMPARE(colours.size(), names.size());
            for (auto it = colours.begin(); it != colours.end(); ++it) {
                QVERIFY2(names.contains(it.key()), qPrintable(it.key()));
                const QString got = (t.*names.value(it.key())).name();
                const QString want = it.value().toString();
                QVERIFY2(got == want,
                         qPrintable(u"hue %1, saturation %2, dark %3: %4 is %5, not %6"_s.arg(stuff.hue)
                                        .arg(stuff.saturation)
                                        .arg(dark)
                                        .arg(it.key(), got, want)));
            }
        }
    }

    // What the module draws beyond the design's list reads too: a link in a note, words on a
    // hovered row, the text in a field.
    void everythingReadsForEveryHue()
    {
        for (int hue = 0; hue < 360; hue += 3) {
            for (const double saturation : {0.0, 30.0, 60.0, 100.0}) {
                for (const bool dark : {true, false}) {
                    const Tokens t = dyed(
                        {.hue = double(hue), .saturation = saturation, .second = double((hue + 200) % 360)},
                        dark);
                    const auto check = [&](const QColor& ink, const QColor& under, double need,
                                           const char* what) {
                        const double got = contrast(ink, under);
                        if (got < need) {
                            QTest::qFail(qPrintable(u"hue %1, saturation %2, dark %3: %4 has %5"_s.arg(hue)
                                                        .arg(saturation)
                                                        .arg(dark)
                                                        .arg(QString::fromLatin1(what))
                                                        .arg(got)),
                                         __FILE__, __LINE__);
                        }
                    };
                    for (const QColor& surface : {t.bg, t.bar, t.panel, t.elevated}) {
                        check(t.link, surface, 4.5, "a link");
                        check(t.text, over(t.pressed, surface), 4.5, "text on a pressed row");
                        check(t.muted, over(t.hover, surface), 4.5, "muted text on a hovered row");
                    }
                    check(t.text, t.fieldFill, 4.5, "text in a field");
                    check(t.faint, t.fieldFill, 4.5, "the hint in a field");
                    for (const QColor& note : {t.successSoft, t.warningSoft, t.dangerSoft, t.infoSoft}) {
                        check(t.text, note, 4.5, "text in a note");
                        check(t.link, note, 4.5, "a link in a note");
                    }
                    check(t.info, t.panel, 4.5, "info");
                    if (QTest::currentTestFailed()) {
                        return;
                    }
                }
            }
        }
    }
};

QTEST_APPLESS_MAIN(DyeTest)
#include "tst_dye.moc"
