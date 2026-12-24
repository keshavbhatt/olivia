// SPDX-License-Identifier: MIT
#include "tk/ui/tokens.h"

#include <QTest>

using namespace Qt::StringLiterals;
using namespace tk::ui;

namespace {

struct App
{
    const char* name;
    QRgb brand;
    QRgb brandOnDark;
};

constexpr App kApps[] = {
    {"invoicedesk", 0x0F7F5F, 0x3FC28F}, {"pdfsumo", 0xD32F2F, 0xFF6B66},    {"omnidict", 0x1C71D8, 0x62A0EA},
    {"resumedesk", 0x0B6E63, 0x4FD1C1},  {"nightflap", 0xB86E12, 0xE9A13B},  {"paraphrase", 0x2747C9, 0x9DB0FF},
};

} // namespace

// Every pair of colours that carries text, an edge or a state, in both moods and both themes,
// for each app colour, against WCAG 2.2 AA.
class ContrastTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void everyPairPasses()
    {
        QStringList failures;
        int checked = 0;
        const auto check = [&](const QString& where, const char* fore, const char* back, const QColor& a,
                               const QColor& b, double needed) {
            QVERIFY2(a.isValid() && b.isValid(), qPrintable(where + u' ' + QLatin1StringView(fore)));
            QCOMPARE(a.alpha(), 255);
            QCOMPARE(b.alpha(), 255);
            ++checked;
            const double ratio = contrast(a, b);
            if (ratio < needed) {
                failures << u"%1: %2 %3 on %4 %5 = %6 (needs %7)"_s.arg(where, QLatin1StringView(fore), a.name(),
                                                                         QLatin1StringView(back), b.name())
                                .arg(ratio, 0, 'f', 2)
                                .arg(needed);
            }
        };
        for (const Mood mood : {Mood::Refined, Mood::Stage}) {
            for (const bool dark : {false, true}) {
                for (const App& app : kApps) {
                    const Brand brand{QColor(app.brand), QColor(app.brandOnDark), {}};
                    const Tokens t = tokensFor(brand, mood, dark);
                    const QString where = u"%1/%2/%3"_s.arg(mood == Mood::Stage ? u"stage"_s : u"refined"_s,
                                                              dark ? u"dark"_s : u"light"_s, QLatin1StringView(app.name));
                    const std::pair<const char*, QColor> surfaces[] = {
                        {"bg", t.bg}, {"panel", t.panel}, {"elevated", t.elevated}, {"sheetSide", t.sheetSide}, {"input", t.input}, {"bar", t.bar}};
                    const std::pair<const char*, QColor> texts[] = {{"text", t.text}, {"muted", t.muted}, {"faint", t.faint}};
                    const std::pair<const char*, QColor> states[] = {
                        {"success", t.success}, {"warning", t.warning}, {"danger", t.danger}, {"info", t.info}};
                    const QColor softs[] = {t.successSoft, t.warningSoft, t.dangerSoft, t.infoSoft};
                    for (const auto& [surface, back] : surfaces) {
                        for (const auto& [name, fore] : texts) {
                            check(where, name, surface, fore, back, 4.5);
                        }
                    }
                    for (const auto& [surface, back] : {std::pair{"panel", t.panel}, std::pair{"bg", t.bg}}) {
                        check(where, "accent", surface, t.accent, back, 4.5);
                        for (const auto& [name, fore] : states) {
                            check(where, name, surface, fore, back, 4.5);
                        }
                    }
                    // Links in note boxes: on each soft state colour and on the fill.
                    const std::pair<const char*, QColor> linkBacks[] = {
                        {"panel", t.panel},
                        {"bg", t.bg},
                        {"fill over panel", over(t.fill, t.panel)},
                        {"fill over bg", over(t.fill, t.bg)},
                        {"successSoft", t.successSoft},
                        {"warningSoft", t.warningSoft},
                        {"dangerSoft", t.dangerSoft},
                        {"infoSoft", t.infoSoft}};
                    for (const auto& [surface, back] : linkBacks) {
                        check(where, "link", surface, t.link, back, 4.5);
                    }
                    check(where, "accent", "accentSoft", t.accent, t.accentSoft, 4.5);
                    check(where, "text", "accentSoft", t.text, t.accentSoft, 4.5);
                    check(where, "accentText", "accentStrong", t.accentText, t.accentStrong, 4.5);
                    check(where, "accentText", "accentHover", t.accentText, t.accentHover, 4.5);
                    check(where, "accentText", "accentPressed", t.accentText, t.accentPressed, 4.5);
                    if (mood == Mood::Refined) {
                        for (int i = 0; i < 4; ++i) {
                            check(where, states[i].first, "its soft", states[i].second, softs[i], 4.5);
                        }
                    }
                    check(where, "outline", "panel", t.outline, t.panel, 3.0);
                    check(where, "outline", "input", t.outline, t.input, 3.0);
                    check(where, "focus", "panel", t.focus, t.panel, 3.0);
                    check(where, "focus", "bg", t.focus, t.bg, 3.0);
                    check(where, "switch off", "panel", t.outline, t.panel, 3.0);
                }
            }
        }
        QCOMPARE(checked, 1152);
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join(u'\n')));
    }

    // Hairlines are decoration, but one that cannot be seen is a line missing: on the page and on
    // what floats (sheets, menus, tooltips, toasts), in every mood and theme.
    void hairlinesShowOnTheirSurface()
    {
        for (const Mood mood : {Mood::Refined, Mood::Stage}) {
            for (const bool dark : {false, true}) {
                const Tokens t = tokensFor(Brand{QColor(kApps[0].brand), {}, {}}, mood, dark);
                const QString where = u"%1/%2"_s.arg(mood == Mood::Stage ? u"stage"_s : u"refined"_s, dark ? u"dark"_s : u"light"_s);
                QVERIFY2(contrast(t.borderRaised, t.elevated) >= 1.25,
                         qPrintable(where + u" raised hairline %1"_s.arg(contrast(t.borderRaised, t.elevated))));
                QVERIFY2(contrast(t.border, t.panel) >= 1.15, qPrintable(where + u" hairline on panel %1"_s.arg(contrast(t.border, t.panel))));
                QVERIFY2(contrast(t.border, t.bg) >= 1.15, qPrintable(where + u" hairline on page %1"_s.arg(contrast(t.border, t.bg))));
            }
        }
    }

    // The pages of Settings must stand apart from the sheet they sit in, in every mood and theme.
    void aSheetsSideIsAStepBelowIt()
    {
        for (const Mood mood : {Mood::Refined, Mood::Stage}) {
            for (const bool dark : {false, true}) {
                const Tokens t = tokensFor(Brand{QColor(kApps[0].brand), {}, {}}, mood, dark);
                QVERIFY2(t.sheetSide != t.elevated, dark ? "dark" : "light");
                QVERIFY(t.sheetSide.lightness() < t.elevated.lightness());
            }
        }
    }

    // In dark the chosen segment has no shadow, so its colour alone must stand clear of the track
    // and of a segment under the pointer, wherever a segment box sits: a page, a panel, a sheet, a bar.
    void aChosenSegmentStandsOutInDark()
    {
        for (const Mood mood : {Mood::Refined, Mood::Stage}) {
            const Tokens t = tokensFor(Brand{QColor(kApps[0].brand), {}, {}}, mood, true);
            for (const QColor& back : {t.panel, t.bg, t.elevated, t.sheetSide, t.bar}) {
                const QColor track = over(t.fill, back);
                const QColor hovered = over(t.hover, track);
                const QColor chosen = over(t.segmentOn, track);
                const QString where = (mood == Mood::Stage ? u"stage "_s : u"refined "_s) + back.name();
                QVERIFY2(contrast(chosen, track) >= 1.8, qPrintable(where + u" against the track"_s));
                QVERIFY2(contrast(chosen, hovered) >= 1.4, qPrintable(where + u" against a hovered segment"_s));
                QVERIFY2(contrast(t.text, chosen) >= 4.5, qPrintable(where + u" words on it"_s));
            }
        }
    }

    // The Pro mark on a chosen segment reads like the label beside it: its word as text, its edge
    // at 3:1 like any other edge, in both themes and wherever the segment box sits.
    void aProMarkReadsOnAChosenSegment()
    {
        for (const Mood mood : {Mood::Refined, Mood::Stage}) {
            for (const bool dark : {false, true}) {
                const Tokens t = tokensFor(Brand{QColor(kApps[0].brand), {}, {}}, mood, dark);
                for (const QColor& back : {t.panel, t.bg, t.elevated, t.sheetSide, t.bar}) {
                    const QColor chosen = over(t.segmentOn, over(t.fill, back));
                    const QString where = u"%1 %2 %3"_s.arg(mood == Mood::Stage ? u"stage"_s : u"refined"_s,
                                                            dark ? u"dark"_s : u"light"_s, back.name());
                    QVERIFY2(contrast(over(t.proEdgeOn, chosen), chosen) >= 3.0, qPrintable(where + u" edge"_s));
                    QVERIFY2(contrast(t.text, chosen) >= 4.5, qPrintable(where + u" word"_s));
                }
            }
        }
    }

    void whiteOnBlackIsTwentyOne()
    {
        QCOMPARE(qRound(contrast(QColor(Qt::white), QColor(Qt::black)) * 100), 2100);
        QCOMPARE(qRound(contrast(QColor(0x777777), QColor(Qt::white)) * 100), 448);
    }
};

QTEST_APPLESS_MAIN(ContrastTest)
#include "tst_contrast.moc"
