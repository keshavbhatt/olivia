#include "app/debug_hooks.h"

#include "tk/ui/style.h"
#include "tk/ui/testing.h"
#include "ui/look.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/main_window.h"

#include <QApplication>
#include <QFont>
#include <QPixmap>
#include <QStringList>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace olivia::app {

namespace {

constexpr int kSettleMs = 700;

void grab(ui::MainWindow& window, const QString& file)
{
    for (const QString& fault : tk::ui::testing::allFaults(&window)) {
        qWarning("fault: %s", qPrintable(fault));
    }
    QCoreApplication::exit(window.grab().save(file) ? 0 : 3);
}

void openSheet(ui::InfoSheets& info, const QString& name)
{
    if (name == u"about"_s) {
        info.openAbout();
    } else if (name == u"news"_s) {
        info.openWhatsNew();
    } else if (name == u"report"_s) {
        info.openReport();
    } else if (name == u"shortcuts"_s) {
        info.openShortcuts();
    } else if (name == u"apps"_s) {
        info.openMoreApps();
    }
}

} // namespace

void applyDebugFont()
{
    if (const double pt = qEnvironmentVariable("OLIVIA_DEBUG_DESKTOP_PT").toDouble(); pt > 0) {
        QFont font = QApplication::font();
        font.setPointSizeF(pt);
        QApplication::setFont(font);
    }
}

void installDebugHooks(ui::MainWindow& window, ui::Look& look)
{
    const QStringList dye = qEnvironmentVariable("OLIVIA_DEBUG_DYE").split(u',');
    if (dye.size() == 3) {
        look.setRecord(ui::Dyestuff{
            .hue = dye.at(0).toDouble(), .saturation = dye.at(1).toDouble(), .second = dye.at(2).toDouble()});
    }
    const QStringList size = qEnvironmentVariable("OLIVIA_DEBUG_WINDOW_SIZE").split(u'x');
    if (size.size() == 2) {
        window.resize(size.first().toInt(), size.last().toInt());
    }
    bool given = false;
    if (const int place = qEnvironmentVariableIntValue("OLIVIA_DEBUG_OPEN", &given); given) {
        window.openPlace(place);
    }
    if (const QString sheet = qEnvironmentVariable("OLIVIA_DEBUG_SHEET"); !sheet.isEmpty()) {
        tk::ui::setAnimationsOff(true);
        QTimer::singleShot(0, &window, [&window, sheet] { openSheet(window.info(), sheet); });
    }
    if (const QString file = qEnvironmentVariable("OLIVIA_DEBUG_GRAB"); !file.isEmpty()) {
        tk::ui::setAnimationsOff(true);
        QTimer::singleShot(kSettleMs, &window, [&window, file] { grab(window, file); });
    }
}

} // namespace olivia::app
