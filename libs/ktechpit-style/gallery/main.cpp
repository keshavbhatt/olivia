// SPDX-License-Identifier: MIT
#include "gallery.h"
#include "sections.h"
#include "tk/ui/testing.h"
#include "tk/ui/ui.h"

#include <QApplication>
#include <QTextStream>
#include <QTimer>

using namespace Qt::StringLiterals;
using namespace tk::ui;

// Debug hooks, for grabs without a desktop:
//   KSTYLE_DEBUG_THEME=light|dark        KSTYLE_DEBUG_MOOD=refined|stage
//   KSTYLE_DEBUG_BRAND=<key>             KSTYLE_DEBUG_FONT_PT=<points>
//   KSTYLE_DEBUG_WINDOW_SIZE=<w>x<h>     KSTYLE_DEBUG_GRAB=<png>, then quit
//   KSTYLE_DEBUG_GRAB_FULL=1             the window as tall as its content
//   KSTYLE_DEBUG_GRAB_SECTIONS=1         also one png per section
//   KSTYLE_DEBUG_OPEN=form|confirm|sheet|settings|appearance|whatsnew|about|report|drop|droprefuse|toast|menu|list|tip  an overlay or popup, opened before the grab
//   KSTYLE_DEBUG_LIVE_FONT_PT=<points>   change the desktop's text size once the window is up
//   KSTYLE_DEBUG_TEXT_SIZE=<1.0 to 1.5>  the app's own size of text and controls, from the start
//   KSTYLE_DEBUG_LIVE_TEXT_SIZE=<...>    the same, changed once the window is up
//   KSTYLE_DEBUG_FAULTS=1                print what the guards find, exit 1 if anything
int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(u"ktechpit-style-gallery"_s);
    QApplication::setApplicationDisplayName(u"Style gallery"_s);

    if (const double pt = qEnvironmentVariable("KSTYLE_DEBUG_FONT_PT").toDouble(); pt > 0.0) {
        QFont f = QApplication::font();
        f.setPointSizeF(pt);
        QApplication::setFont(f);
    }

    Config config;
    config.appName = u"Style gallery"_s;
    config.brand = gallery::brands().first().brand;
    const QString brand = qEnvironmentVariable("KSTYLE_DEBUG_BRAND");
    for (const gallery::BrandChoice& choice : gallery::brands()) {
        if (choice.key == brand) {
            config.brand = choice.brand;
        }
    }
    config.mood = qEnvironmentVariable("KSTYLE_DEBUG_MOOD") == u"stage" ? Mood::Stage : Mood::Refined;
    init(app, config);
    if (const double size = qEnvironmentVariable("KSTYLE_DEBUG_TEXT_SIZE").toDouble(); size > 0.0) {
        setTextSize(size);
    }

    const QString theme = qEnvironmentVariable("KSTYLE_DEBUG_THEME");
    if (theme == u"light") {
        setTheme(Theme::Light);
    } else if (theme == u"dark") {
        setTheme(Theme::Dark);
    }

    const QString grabPath = qEnvironmentVariable("KSTYLE_DEBUG_GRAB");
    const bool faults = qEnvironmentVariableIsSet("KSTYLE_DEBUG_FAULTS");
    if (!grabPath.isEmpty() || faults) {
        setAnimationsOff(true);
    }

    gallery::Gallery window;
    QSize size(1280, 860);
    const QStringList asked = qEnvironmentVariable("KSTYLE_DEBUG_WINDOW_SIZE").split(u'x');
    if (asked.size() == 2 && asked.at(0).toInt() > 0 && asked.at(1).toInt() > 0) {
        size = QSize(asked.at(0).toInt(), asked.at(1).toInt());
    }
    window.resize(size);
    window.show();
    if (const double larger = qEnvironmentVariable("KSTYLE_DEBUG_LIVE_TEXT_SIZE").toDouble(); larger > 0.0) {
        QTimer::singleShot(150, &window, [larger] { setTextSize(larger); });
    }
    if (const double pt = qEnvironmentVariable("KSTYLE_DEBUG_LIVE_FONT_PT").toDouble(); pt > 0.0) {
        // After the window has been shown and styled, as a change of the desktop's setting is.
        QTimer::singleShot(150, &window, [pt] {
            QFont live = QApplication::font();
            live.setPointSizeF(pt);
            QApplication::setFont(live);
        });
    }

    if (!grabPath.isEmpty() || faults) {
        QTimer::singleShot(300, &window, [&window] {
            if (qEnvironmentVariableIsSet("KSTYLE_DEBUG_GRAB_FULL")) {
                window.growToContent();
            }
            gallery::openOverlay(&window, qEnvironmentVariable("KSTYLE_DEBUG_OPEN"));
        });
        // Once more when everything has settled: a late change of size needs the room too.
        QTimer::singleShot(1200, &window, [&window] {
            if (qEnvironmentVariableIsSet("KSTYLE_DEBUG_GRAB_FULL")) {
                window.growToContent();
            }
        });
        // A popup is a window of its own: grabbed to "<png>.popup.png".
        QTimer::singleShot(700, &window, [grabPath] {
            QWidget* popup = QApplication::activePopupWidget();
            const auto windows = QApplication::topLevelWidgets();
            for (QWidget* top : windows) {
                if (popup == nullptr && top->isVisible() && top->inherits("QTipLabel")) {
                    popup = top;
                }
            }
            if (popup != nullptr && !grabPath.isEmpty()) {
                popup->grab().save(grabPath + u".popup.png"_s);
            }
        });
        QTimer::singleShot(1700, &window, [&window, grabPath, faults] {
            int code = 0;
            if (faults) {
                const QStringList found = testing::allFaults(&window);
                QTextStream out(stdout);
                for (const QString& fault : found) {
                    out << fault << '\n';
                }
                out << found.size() << " faults\n";
                code = found.isEmpty() ? 0 : 1;
            }
            if (!grabPath.isEmpty() && !window.grab(grabPath, qEnvironmentVariableIsSet("KSTYLE_DEBUG_GRAB_SECTIONS"))) {
                code = 2;
            }
            QApplication::exit(code);
        });
    } else if (qEnvironmentVariableIsSet("KSTYLE_DEBUG_OPEN")) {
        // Opened and left open, to be looked at on a real desktop.
        QTimer::singleShot(300, &window, [&window] { gallery::openOverlay(&window, qEnvironmentVariable("KSTYLE_DEBUG_OPEN")); });
    }
    return QApplication::exec();
}
