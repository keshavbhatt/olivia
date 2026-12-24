#include "app/debug_hooks.h"

#include "services/catalogue/catalogue.h"
#include "services/playback/playback.h"
#include "tk/ui/style.h"
#include "tk/ui/testing.h"
#include "ui/look.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/main_window.h"

#include <QApplication>
#include <QFont>
#include <QLineEdit>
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

void installDebugHooks(ui::MainWindow& window, ui::Look& look, services::Playback& playback,
                       services::Catalogue& catalogue)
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
    if (const QString words = qEnvironmentVariable("OLIVIA_DEBUG_SEARCH"); !words.isEmpty()) {
        window.search(words);
    }
    if (const QStringList page = qEnvironmentVariable("OLIVIA_DEBUG_PAGE").split(u' '); page.size() == 2) {
        const core::Kind kind = page.first() == u"artist"_s  ? core::Kind::Artist
                                : page.first() == u"album"_s ? core::Kind::Album
                                                             : core::Kind::Playlist;
        window.openPage({.kind = kind, .id = page.last(), .title = u"..."_s});
    }
    if (const QString words = qEnvironmentVariable("OLIVIA_DEBUG_PLAY"); !words.isEmpty()) {
        catalogue.searchSongs(words).then(&window, [&playback](const services::SongPage& page) {
            if (!page.songs.isEmpty()) {
                playback.play(page.songs.first());
            }
        });
    }
    if (const QString words = qEnvironmentVariable("OLIVIA_DEBUG_TYPE"); !words.isEmpty()) {
        QTimer::singleShot(0, &window, [&window, words] {
            auto* field = window.findChild<QLineEdit*>(u"searchField"_s);
            window.activateWindow();
            field->setFocus();
            field->insert(words);
            Q_EMIT field->textEdited(field->text());
        });
    }
    if (const QString file = qEnvironmentVariable("OLIVIA_DEBUG_GRAB"); !file.isEmpty()) {
        tk::ui::setAnimationsOff(true);
        const int settle = qEnvironmentVariableIntValue("OLIVIA_DEBUG_SETTLE");
        QTimer::singleShot(settle > 0 ? settle : kSettleMs, &window, [&window, file] { grab(window, file); });
    }
}

} // namespace olivia::app
