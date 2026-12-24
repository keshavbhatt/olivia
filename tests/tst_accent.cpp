// SPDX-License-Identifier: MIT
#include "tk/ui/tokens.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace tk::ui;

namespace {

struct Expected
{
    const char* app;
    QRgb brand;
    QRgb brandOnDark;
    // accent, strong, hover, pressed, soft, on: Refined light, Refined dark, Stage light, Stage dark
    QRgb values[4][6];
};

// The reference values of the design's accent sums for the six app colours.
constexpr Expected kExpected[] = {
    {"invoicedesk", 0x0F7F5F, 0x3FC28F,
     {{0x0E7A5B, 0x0F7F5F, 0x0D7054, 0x0C634A, 0xE2F0EC, 0xFFFFFF},
      {0x3FC28F, 0x0F7F5F, 0x0D7054, 0x0C634A, 0x1B3833, 0xFFFFFF},
      {0x0E7A5B, 0x3FC28F, 0x65CEA5, 0x7CD6B3, 0xE2F0EC, 0x0E1012},
      {0x3FC28F, 0x3FC28F, 0x65CEA5, 0x7CD6B3, 0x1B3833, 0x0E1012}}},
    {"pdfsumo", 0xD32F2F, 0xFF6B66,
     {{0xC32B2B, 0xD32F2F, 0xBA2929, 0xA52525, 0xFAE6E6, 0xFFFFFF},
      {0xFF6B66, 0xD32F2F, 0xBA2929, 0xA52525, 0x4A2427, 0xFFFFFF},
      {0xC32B2B, 0xFF6B66, 0xFF8985, 0xFF9A97, 0xFAE6E6, 0x0E1012},
      {0xFF6B66, 0xFF6B66, 0xFF8985, 0xFF9A97, 0x4A2427, 0x0E1012}}},
    {"omnidict", 0x1C71D8, 0x62A0EA,
     {{0x1A68C7, 0x1C71D8, 0x1963BE, 0x1658A8, 0xE4EEFA, 0xFFFFFF},
      {0x62A0EA, 0x1C71D8, 0x1963BE, 0x1658A8, 0x1E3450, 0xFFFFFF},
      {0x1A68C7, 0x62A0EA, 0x81B3EE, 0x94BEF1, 0xE4EEFA, 0x0E1012},
      {0x62A0EA, 0x62A0EA, 0x81B3EE, 0x94BEF1, 0x1E3450, 0x0E1012}}},
    {"resumedesk", 0x0B6E63, 0x4FD1C1,
     {{0x0B6E63, 0x0B6E63, 0x0A6157, 0x09564D, 0xE2EEEC, 0xFFFFFF},
      {0x4FD1C1, 0x0B6E63, 0x0A6157, 0x09564D, 0x1A3334, 0xFFFFFF},
      {0x0B6E63, 0x4FD1C1, 0x72DACD, 0x87E0D5, 0xE2EEEC, 0x0E1012},
      {0x4FD1C1, 0x4FD1C1, 0x72DACD, 0x87E0D5, 0x1A3334, 0x0E1012}}},
    {"nightflap", 0xB86E12, 0xE9A13B,
     {{0x9C5E0E, 0xAA6610, 0x965A0E, 0x85500C, 0xF6EEE3, 0xFFFFFF},
      {0xE9A13B, 0xAA6610, 0x965A0E, 0x85500C, 0x443320, 0xFFFFFF},
      {0x9C5E0E, 0xE9A13B, 0xEDB462, 0xF0BF7A, 0xF6EEE3, 0x0E1012},
      {0xE9A13B, 0xE9A13B, 0xEDB462, 0xF0BF7A, 0x443320, 0x0E1012}}},
    {"paraphrase", 0x2747C9, 0x9DB0FF,
     {{0x2747C9, 0x2747C9, 0x223EB1, 0x1E379D, 0xE5E9F9, 0xFFFFFF},
      {0x9DB0FF, 0x2747C9, 0x223EB1, 0x1E379D, 0x212A4C, 0xFFFFFF},
      {0x2747C9, 0x9DB0FF, 0xB1C0FF, 0xBCC9FF, 0xE5E9F9, 0x0E1012},
      {0x9DB0FF, 0x9DB0FF, 0xB1C0FF, 0xBCC9FF, 0x212A4C, 0x0E1012}}},
};

QString hex(const QColor& colour)
{
    return colour.name(QColor::HexRgb).toUpper();
}

} // namespace

class AccentTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void matchesTheReference_data()
    {
        QTest::addColumn<int>("app");
        QTest::addColumn<int>("variant");
        const char* variants[] = {"refined-light", "refined-dark", "stage-light", "stage-dark"};
        for (int a = 0; a < 6; ++a) {
            for (int v = 0; v < 4; ++v) {
                QTest::addRow("%s %s", kExpected[a].app, variants[v]) << a << v;
            }
        }
    }

    void matchesTheReference()
    {
        QFETCH(int, app);
        QFETCH(int, variant);
        const Expected& e = kExpected[app];
        const Brand brand{QColor(e.brand), QColor(e.brandOnDark), {}};
        const AccentFamily f = deriveAccent(brand, variant % 2 == 1, variant >= 2 ? Mood::Stage : Mood::Refined);
        const QRgb* want = e.values[variant];
        QCOMPARE(hex(f.accent), hex(QColor(want[0])));
        QCOMPARE(hex(f.accentStrong), hex(QColor(want[1])));
        QCOMPARE(hex(f.accentHover), hex(QColor(want[2])));
        QCOMPARE(hex(f.accentPressed), hex(QColor(want[3])));
        QCOMPARE(hex(f.accentSoft), hex(QColor(want[4])));
        QCOMPARE(hex(f.accentText), hex(QColor(want[5])));
    }

    void tokensCarryTheFamily()
    {
        const Brand brand{QColor(0x0F7F5F), QColor(0x3FC28F), {}};
        const Tokens t = tokensFor(brand, Mood::Refined, false);
        const AccentFamily f = deriveAccent(brand, false, Mood::Refined);
        QCOMPARE(t.accent, f.accent);
        QCOMPARE(t.accentStrong, f.accentStrong);
        QCOMPARE(t.accentSoft, f.accentSoft);
        QCOMPARE(t.accentText, f.accentText);
    }

    void aRedBrandMovesDangerToMagenta()
    {
        QVERIFY(isRedBrand(QColor(0xD32F2F)));
        QVERIFY(!isRedBrand(QColor(0x0F7F5F)));
        QVERIFY(!isRedBrand(QColor(0xB86E12)));
        const Brand red{QColor(0xD32F2F), QColor(0xFF6B66), {}};
        QCOMPARE(hex(tokensFor(red, Mood::Refined, false).danger), u"#A3196F"_s);
        QCOMPARE(hex(tokensFor(red, Mood::Refined, false).dangerSoft), u"#F8E3EF"_s);
        QCOMPARE(hex(tokensFor(red, Mood::Refined, true).danger), u"#F07ACB"_s);
        QCOMPARE(hex(tokensFor(red, Mood::Refined, true).dangerSoft), u"#44263A"_s);
        const Brand green{QColor(0x0F7F5F), {}, {}};
        QVERIFY(hex(tokensFor(green, Mood::Refined, false).danger) != u"#A3196F"_s);
        const Brand forced{QColor(0x0F7F5F), {}, true};
        QCOMPARE(hex(tokensFor(forced, Mood::Refined, false).danger), u"#A3196F"_s);
    }

    void anAppCanKeepItsOwnFill()
    {
        const Brand brand{QColor(0xD01F36), QColor(0xFF6670), true, QColor(0xE0243B)};
        for (const bool dark : {false, true}) {
            const Tokens t = tokensFor(brand, Mood::Stage, dark);
            QCOMPARE(hex(t.accentStrong), u"#E0243B"_s);
            QCOMPARE(hex(t.accentText), u"#FFFFFF"_s);
            QVERIFY(contrast(t.accentText, t.accentHover) >= 4.5);
            QVERIFY(contrast(t.accentText, t.accentPressed) >= 4.5);
        }
    }

    void aBrandWithoutADarkVariantStillPasses()
    {
        for (const QRgb rgb : {0x0F7F5Fu, 0xD32F2Fu, 0x1C71D8u, 0xB86E12u, 0x2747C9u, 0x111111u, 0xF2F2F2u, 0xFFD400u}) {
            for (const bool dark : {false, true}) {
                for (const Mood mood : {Mood::Refined, Mood::Stage}) {
                    const Tokens t = tokensFor(Brand{QColor(rgb), {}, {}}, mood, dark);
                    const QString where = u"%1 %2 %3"_s.arg(QColor(rgb).name(), dark ? u"dark"_s : u"light"_s,
                                                            mood == Mood::Stage ? u"stage"_s : u"refined"_s);
                    QVERIFY2(contrast(t.accentText, t.accentStrong) >= 4.5, qPrintable(where));
                    QVERIFY2(contrast(t.accentText, t.accentHover) >= 4.5, qPrintable(where));
                    QVERIFY2(contrast(t.accent, t.panel) >= 4.5, qPrintable(where));
                    QVERIFY2(contrast(t.accent, t.accentSoft) >= 4.5, qPrintable(where));
                }
            }
        }
    }
};

QTEST_APPLESS_MAIN(AccentTest)
#include "tst_accent.moc"
