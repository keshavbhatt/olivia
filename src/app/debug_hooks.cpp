#include "app/debug_hooks.h"

#include "services/catalogue/catalogue.h"
#include "services/files/own_files.h"
#include "services/playback/playback.h"
#include "services/radio/stations.h"
#include "tk/ui/choices.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/testing.h"
#include "ui/look.h"
#include "ui/pages/browse_page.h"
#include "ui/pages/recap_page.h"
#include "ui/parts/backup_sheet.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/import_sheet.h"
#include "ui/parts/reach.h"
#include "ui/settings/settings_sheet.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/main_window.h"
#include "ui/small/small_player.h"
#include "ui/support/credits_sheet.h"
#include "ui/support/support_sheets.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QElapsedTimer>
#include <QFont>
#include <QLineEdit>
#include <QPainter>
#include <QPixmap>
#include <QStringList>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <memory>

using namespace Qt::StringLiterals;

namespace olivia::app {

namespace {

constexpr int kSettleMs = 700;

/// The one in sight.
QWidget& shownWindow(ui::MainWindow& window)
{
    ui::SmallPlayer* small = window.smallPlayer();
    return small != nullptr && small->isVisible() ? static_cast<QWidget&>(*small) : window;
}

/// Pictures of the window while it takes the colours of another record, or while the place given in
/// OLIVIA_DEBUG_FILM_PLACE opens, and how long that and each picture on the way held it up.
void filmChange(ui::MainWindow& window, ui::Look& look, const QString& film)
{
    constexpr int kFrames = 12;
    const bool opens = qEnvironmentVariableIsSet("OLIVIA_DEBUG_FILM_PLACE");
    const int every = opens ? 20 : 60;
    constexpr int kOnceLoaded = 4000;
    QTimer::singleShot(kOnceLoaded, &window, [&window, &look, film, opens, every] {
        QElapsedTimer spent;
        spent.start();
        if (opens) {
            window.openPlace(qEnvironmentVariableIntValue("OLIVIA_DEBUG_FILM_PLACE"));
        } else {
            look.setRecord(ui::Dyestuff{.hue = 20, .saturation = 70, .second = 330});
        }
        const qint64 change = spent.restart();
        window.repaint();
        qInfo("change: %lld ms, painting: %lld ms", change, spent.elapsed());
        // Saved at the end: writing a file would hold up what is filmed.
        auto pictures = std::make_shared<QList<QPixmap>>();
        spent.restart();
        for (int i = 0; i < kFrames; ++i) {
            QTimer::singleShot(i * every, &window, [&window, film, i, pictures, spent] {
                const qint64 at = spent.elapsed();
                pictures->append(window.grab());
                qInfo("picture %d: at %lld ms, drawn in %lld ms", i, at, spent.elapsed() - at);
                for (int one = 0; i == kFrames - 1 && one < kFrames; ++one) {
                    pictures->at(one).save(film + QString::number(one) + u".png"_s);
                }
            });
        }
    });
}

/// Tells how long the window stands still for each place, twice, and for the page of each playlist
/// named in `lists`.
void timePlaces(ui::MainWindow& window, const QStringList& lists)
{
    constexpr int kOnceLoaded = 4000;
    QTimer::singleShot(kOnceLoaded, &window, [&window, lists] {
        const auto time = [&window](const QString& what, const std::function<void()>& open) {
            QElapsedTimer spent;
            spent.start();
            open();
            QCoreApplication::processEvents();
            window.repaint();
            qInfo("%s: %lld ms", qPrintable(what), spent.elapsed());
        };
        for (int round = 0; round < 2; ++round) {
            for (int place = 0; place < ui::MainWindow::kPlaces; ++place) {
                time(u"place "_s + QString::number(place), [&window, place] { window.openPlace(place); });
            }
        }
        for (const QString& list : lists) {
            time(u"playlist "_s + list, [&window, list] {
                window.openPage({.kind = core::Kind::Own, .id = list, .title = u"..."_s});
            });
        }
        QCoreApplication::quit();
    });
}

void grab(ui::MainWindow& main, const QString& file)
{
    QWidget& window = shownWindow(main);
    for (const QString& fault : tk::ui::testing::allFaults(&window)) {
        qWarning("fault: %s", qPrintable(fault));
    }
    for (const QString& fault : ui::outOfReach(&window)) {
        qWarning("fault: %s", qPrintable(fault));
    }
    QPixmap picture = window.grab();
    // A menu is a window of its own.
    if (QWidget* menu = QApplication::activePopupWidget()) {
        QPainter(&picture).drawPixmap(window.mapFromGlobal(menu->pos()), menu->grab());
    }
    QCoreApplication::exit(picture.save(file) ? 0 : 3);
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

void openPage(ui::MainWindow& window, const QString& what, const QString& which)
{
    if (what == u"browse"_s) {
        window.openBrowse(static_cast<ui::BrowsePage::Tab>(which.toInt()));
        return;
    }
    const core::Kind kind = what == u"own"_s      ? core::Kind::Own
                            : what == u"folder"_s ? core::Kind::Folder
                            : what == u"artist"_s ? core::Kind::Artist
                            : what == u"album"_s  ? core::Kind::Album
                            : what == u"mood"_s   ? core::Kind::Mood
                                                  : core::Kind::Playlist;
    window.openPage({.kind = kind, .id = which, .title = u"..."_s});
}

/// A button by its name, or "field=words" for a field.
void press(ui::MainWindow& main, const QString& what)
{
    QWidget& window = shownWindow(main);
    const QString name = what.section(u'=', 0, 0);
    if (name == u"cardMenu"_s) {
        QList<ui::CardTile*> tiles = window.findChildren<ui::CardTile*>();
        tiles.removeIf([](const QWidget* tile) { return !tile->isVisible(); });
        if (QWidget* tile = tiles.value(what.section(u'=', 1).toInt())) {
            QContextMenuEvent asked(QContextMenuEvent::Keyboard, QPoint(), tile->mapToGlobal(QPoint()));
            QApplication::sendEvent(tile, &asked);
        }
    } else if (name == u"visualizerChoice"_s) {
        for (auto* choice : window.findChildren<tk::ui::SegmentBox*>(name)) {
            choice->segment(what.section(u'=', 1).toInt())->click();
        }
    } else if (auto* field = window.findChild<QLineEdit*>(name)) {
        field->setText(what.section(u'=', 1));
    } else if (auto* sheet = window.findChild<ui::ImportSheet*>(); sheet != nullptr && name == u"file"_s) {
        sheet->takeFile(what.section(u'=', 1));
    } else if (auto* recap = window.findChild<ui::RecapPage*>(); recap != nullptr && name == u"picture"_s) {
        const QString problem = recap->savePicture(what.section(u'=', 1));
        if (!problem.isEmpty()) {
            qWarning() << problem;
        }
    } else if (auto* backup = window.findChild<ui::BackupSheet*>();
               backup != nullptr && (name == u"save"_s || name == u"restore"_s)) {
        const QString file = what.section(u'=', 1);
        name == u"save"_s ? backup->saveTo(file) : backup->restoreFrom(file);
    } else if (auto* action = window.findChild<QAction*>(name)) {
        action->trigger();
    } else {
        const QList<QAbstractButton*> buttons = window.findChildren<QAbstractButton*>(name);
        const auto shown = std::ranges::find_if(buttons, &QWidget::isVisible);
        if (shown != buttons.end()) {
            (*shown)->click();
        }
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

void installDebugHooks(ui::MainWindow& window, ui::Look& look, const ui::Music& music)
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
        QTimer::singleShot(0, &window, [&window, music, sheet] {
            if (sheet.startsWith(u"settings"_s)) {
                ui::openSettings(music, &window, static_cast<ui::SettingsPlace>(sheet.last(1).toInt()));
            } else if (sheet == u"credits"_s) {
                window.info().openAbout();
                ui::openCredits(window.findChild<tk::ui::Sheet*>(u"aboutSheet"_s));
            } else if (sheet == u"support"_s) {
                ui::openSupport(music, &window);
            } else if (sheet == u"reminder"_s) {
                ui::openReminder(music, &window);
            } else {
                openSheet(window.info(), sheet);
            }
        });
    }
    if (const QStringList folders =
            qEnvironmentVariable("OLIVIA_DEBUG_FOLDERS").split(u':', Qt::SkipEmptyParts);
        !folders.isEmpty()) {
        for (const QString& folder : folders) {
            music.files.addFolder(folder);
        }
    }
    if (const QStringList opened = qEnvironmentVariable("OLIVIA_DEBUG_FILES").split(u':', Qt::SkipEmptyParts);
        !opened.isEmpty()) {
        music.files.open(opened);
    }
    if (const QString words = qEnvironmentVariable("OLIVIA_DEBUG_SEARCH"); !words.isEmpty()) {
        window.search(words);
    }
    if (const QStringList page = qEnvironmentVariable("OLIVIA_DEBUG_PAGE").split(u' '); page.size() > 1) {
        openPage(window, page.first(), page.mid(1).join(u' '));
    }
    if (const QString words = qEnvironmentVariable("OLIVIA_DEBUG_PLAY"); !words.isEmpty()) {
        if (core::isRadio(words)) {
            music.playback.play(services::station(words).song());
        } else {
            music.catalogue.searchSongs(words).then(
                &window, [&playback = music.playback](const services::SongPage& page) {
                    if (!page.songs.isEmpty()) {
                        playback.play(page.songs.first());
                    }
                });
        }
    }
    const QStringList buttons = qEnvironmentVariable("OLIVIA_DEBUG_PRESS").split(u',', Qt::SkipEmptyParts);
    for (qsizetype i = 0; i < buttons.size(); ++i) {
        constexpr int kOnceLoaded = 2500;
        constexpr int kBetween = 500;
        const int when = kOnceLoaded + (kBetween * static_cast<int>(i));
        QTimer::singleShot(when, &window, [&window, what = buttons.at(i)] { press(window, what); });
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
    if (const QString lists = qEnvironmentVariable("OLIVIA_DEBUG_TIMES"); !lists.isEmpty()) {
        timePlaces(window, lists.split(u','));
    }
    if (const QString film = qEnvironmentVariable("OLIVIA_DEBUG_FILM"); !film.isEmpty()) {
        filmChange(window, look, film);
    }
    if (const QString file = qEnvironmentVariable("OLIVIA_DEBUG_GRAB"); !file.isEmpty()) {
        tk::ui::setAnimationsOff(!qEnvironmentVariableIsSet("OLIVIA_DEBUG_FILM"));
        const int settle = qEnvironmentVariableIntValue("OLIVIA_DEBUG_SETTLE");
        QTimer::singleShot(settle > 0 ? settle : kSettleMs, &window, [&window, file] { grab(window, file); });
    }
}

} // namespace olivia::app
