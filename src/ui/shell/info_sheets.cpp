#include "ui/shell/info_sheets.h"

#include "AppCatalog.h"
#include "AppLinks.h"
#include "core/release_notes.h"
#include "services/licensing/supporter.h"
#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/shared.h"
#include "ui/parts/app_mark.h"
#include "ui/support/credits_sheet.h"
#include "ui/support/support_sheets.h"

#include <QAction>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFile>
#include <QGuiApplication>
#include <QMenu>
#include <QUrlQuery>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kAppIcon = 64;
constexpr int kAppsInAbout = 2;

const QKeySequence kShortcutsKey(Qt::CTRL | Qt::Key_Question);
const QKeySequence kQuitKey(Qt::CTRL | Qt::Key_Q);

QString nameAndVersion()
{
    return QGuiApplication::applicationDisplayName() + u' ' + QCoreApplication::applicationVersion();
}

void openAddress(const QUrl& url)
{
    if (url.scheme() == u"https"_s) {
        QDesktopServices::openUrl(url);
    }
}

ktechpit::Package package()
{
    if (qEnvironmentVariableIsSet("SNAP")) {
        return ktechpit::Package::Snap;
    }
    if (qEnvironmentVariableIsSet("FLATPAK_ID")) {
        return ktechpit::Package::Flatpak;
    }
    return qEnvironmentVariableIsSet("APPIMAGE") ? ktechpit::Package::AppImage : ktechpit::Package::Native;
}

ktechpit::AppCatalog& otherAppsCatalog()
{
    ktechpit::CatalogConfig config;
    config.hostAppId = u"olivia"_s;
    config.source = u"olivia"_s;
    config.package = package();
    ktechpit::AppCatalog::init(config);
    return *ktechpit::AppCatalog::instance();
}

tk::ui::OtherApp rowFor(const ktechpit::AppInfo& app, const QString& place, bool installed)
{
    const ktechpit::AppCatalog& catalog = otherAppsCatalog();
    return {.icon = u"app-window"_s,
            .name = app.name,
            .line = app.summary,
            .url = ktechpit::AppLinks::pageUrl(app, catalog.config().source, place),
            .picture = QIcon(catalog.icon(app, kAppIcon)),
            .id = app.id,
            .installed = installed};
}

QList<tk::ui::OtherApp> everyOtherApp()
{
    const QList<ktechpit::AppInfo> missing = otherAppsCatalog().apps();
    const QList<ktechpit::AppInfo> all = otherAppsCatalog().allApps();
    QList<tk::ui::OtherApp> rows;
    for (const ktechpit::AppInfo& app : all) {
        const bool installed = std::none_of(missing.begin(), missing.end(),
                                            [&app](const auto& other) { return other.id == app.id; });
        rows.append(rowFor(app, u"menu"_s, installed));
    }
    return rows;
}

QList<tk::ui::Release> releases()
{
    QFile file(u":/olivia/CHANGELOG.md"_s);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QList<tk::ui::Release> shown;
    const QList<core::ReleaseNotes> notes = core::releaseNotesFrom(QString::fromUtf8(file.readAll()));
    for (const core::ReleaseNotes& one : notes) {
        tk::ui::Release release{.version = one.version, .items = {}, .intro = one.intro, .groups = {}};
        for (const core::ReleaseChanges& group : one.groups) {
            release.groups.append(tk::ui::NewsGroup{.heading = group.kind, .items = group.changes});
        }
        shown.append(release);
    }
    return shown;
}

QUrl reportAddress(const QString& report)
{
    QUrlQuery query;
    query.addQueryItem(u"body"_s, QString::fromLatin1(QUrl::toPercentEncoding(report)));
    QUrl url(u"https://github.com/keshavbhatt/olivia/issues/new"_s);
    url.setQuery(query);
    return url;
}

} // namespace

QKeySequence mainMenuKey()
{
    return QKeySequence(Qt::Key_F10);
}

InfoSheets::InfoSheets(const Music& music, QWidget* window)
    : QObject(window)
    , m_music(music)
    , m_window(window)
{}

InfoSheets::~InfoSheets() = default;

void InfoSheets::fillMenu(QMenu* menu)
{
    const auto add = [this, menu](const QString& icon, const QString& text, auto open,
                                  const QKeySequence& key = {}) {
        QAction* item = tk::ui::addMenuItem(menu, icon, text, key);
        connect(item, &QAction::triggered, this, open);
        m_window->addAction(item);
    };
    add(u"keyboard"_s, tr("Keyboard shortcuts"), &InfoSheets::openShortcuts, kShortcutsKey);
    add(u"sparkles"_s, tr("What's new"), &InfoSheets::openWhatsNew);
    add(u"bug"_s, tr("Report a problem"), &InfoSheets::openReport);
    menu->addSeparator();
    QAction* support = tk::ui::addMenuItem(menu, u"heart"_s, tr("Support Olivia"));
    support->setObjectName(u"support"_s);
    connect(support, &QAction::triggered, this, [this] { openSupport(m_music, m_window); });
    const auto showSupporter = [this, support] {
        const bool supporter = m_music.supporter.isSupporter();
        support->setText(supporter ? tr("Supporter") : tr("Support Olivia"));
        support->setIcon(tk::ui::icons::themed(supporter ? u"star"_s : u"heart"_s, tk::ui::Tone::Muted));
    };
    connect(&m_music.supporter, &services::Supporter::changed, support, showSupporter);
    showSupporter();
    add(u"layout-grid"_s, tr("More apps from Ktechpit"), &InfoSheets::openMoreApps);
    add(u"info"_s, tr("About Olivia"), &InfoSheets::openAbout);
    add(u"power"_s, tr("Quit"), [] { QCoreApplication::quit(); }, kQuitKey);
}

void InfoSheets::openAbout()
{
    tk::ui::AboutInfo about;
    about.appName = QGuiApplication::applicationDisplayName();
    about.version = QCoreApplication::applicationVersion();
    about.mark = u"headphones"_s;
    const bool supporter = m_music.supporter.isSupporter();
    about.picture = appPicture(supporter);
    about.versionDetails = tk::ui::reportDetails(nameAndVersion()).join(u'\n');
    about.line = tr("Music that goes on by itself, in the colours of what you hear.");
    if (supporter) {
        about.line.prepend(tr("Supporter. Thank you.") + u'\n');
    }
    about.madeBy = tr("Made by Keshav Bhatt (Ktechpit).");
    about.shortcutsKey = kShortcutsKey;
    about.links = {
        {.icon = u"external-link"_s,
         .text = tr("Product page"),
         .url = QUrl(u"https://ktechpit.com/USS/public/product.php?slug=olivia"_s)},
        {.icon = u"code"_s,
         .text = tr("Source code"),
         .url = QUrl(u"https://github.com/keshavbhatt/olivia"_s)},
        {.icon = u"heart"_s,
         .text = tr("Donate"),
         .url = QUrl(u"https://ktechpit.com/USS/public/donate.php"_s)},
    };
    const QList<ktechpit::AppInfo> some = otherAppsCatalog().randomApps(kAppsInAbout);
    for (const ktechpit::AppInfo& app : some) {
        about.moreApps.append(rowFor(app, u"about"_s, false));
    }
    about.allApps = true;
    about.legalNotices = true;

    auto* sheet = new tk::ui::AboutSheet(about, m_window);
    sheet->setObjectName(u"aboutSheet"_s);
    connect(sheet, &tk::ui::AboutSheet::whatsNewRequested, this, &InfoSheets::openWhatsNew);
    connect(sheet, &tk::ui::AboutSheet::reportRequested, this, &InfoSheets::openReport);
    connect(sheet, &tk::ui::AboutSheet::shortcutsRequested, this, &InfoSheets::openShortcuts);
    connect(sheet, &tk::ui::AboutSheet::allAppsRequested, this, &InfoSheets::openMoreApps);
    connect(sheet, &tk::ui::AboutSheet::linkActivated, this, &openAddress);
    connect(sheet, &tk::ui::AboutSheet::legalNoticesRequested, sheet, [sheet] { openCredits(sheet); });
    sheet->open(m_window);
}

void InfoSheets::openWhatsNew()
{
    auto* sheet = new tk::ui::WhatsNewSheet(releases(), m_window);
    sheet->setObjectName(u"whatsNewSheet"_s);
    sheet->open(m_window);
}

void InfoSheets::openReport()
{
    auto* sheet = new tk::ui::ReportSheet({.details = tk::ui::reportDetails(nameAndVersion()),
                                           .leftOut = tr("nothing about your songs or searches")},
                                          m_window);
    sheet->setObjectName(u"reportSheet"_s);
    connect(sheet, &tk::ui::ReportSheet::openPageRequested, sheet, [sheet](const QString& report) {
        openAddress(reportAddress(report));
        sheet->finish(true);
    });
    sheet->open(m_window);
}

void InfoSheets::openShortcuts()
{
    const auto keys = [](const QKeySequence& key) { return key.toString(QKeySequence::PortableText); };
    const tk::ui::ShortcutGroup window{
        .id = u"window"_s,
        .name = tr("Window"),
        .rows = {{.id = u"places"_s, .text = tr("First to last place"), .keys = u"Ctrl+1;Ctrl+8"_s},
                 {.id = u"search"_s, .text = tr("Search"), .keys = u"Ctrl+K|/"_s},
                 {.id = u"back"_s, .text = tr("Back"), .keys = u"Alt+Left"_s},
                 {.id = u"now"_s, .text = tr("Now playing"), .keys = u"Ctrl+L"_s},
                 {.id = u"queue"_s, .text = tr("Queue"), .keys = u"Ctrl+U"_s},
                 {.id = u"small"_s, .text = tr("Small player"), .keys = u"Ctrl+M"_s},
                 {.id = u"full"_s, .text = tr("Visualizer in full screen"), .keys = u"F11"_s},
                 {.id = u"menu"_s, .text = tr("Main menu"), .keys = keys(mainMenuKey())},
                 {.id = u"shortcuts"_s, .text = tr("Keyboard shortcuts"), .keys = keys(kShortcutsKey)},
                 {.id = u"quit"_s, .text = tr("Quit"), .keys = keys(kQuitKey)}}};
    const tk::ui::ShortcutGroup playing{
        .id = u"playing"_s,
        .name = tr("Playing"),
        .rows = {{.id = u"play"_s, .text = tr("Play or pause"), .keys = u"Space"_s},
                 {.id = u"next"_s, .text = tr("Next, previous"), .keys = u"Ctrl+Right;Ctrl+Left"_s},
                 {.id = u"seek"_s, .text = tr("Forward, back 5 seconds"), .keys = u"Right;Left"_s},
                 {.id = u"loud"_s, .text = tr("Louder, quieter"), .keys = u"Up;Down"_s},
                 {.id = u"mute"_s, .text = tr("Mute"), .keys = u"M"_s},
                 {.id = u"equalizer"_s, .text = tr("Equalizer"), .keys = u"Ctrl+E"_s},
                 {.id = u"like"_s, .text = tr("Like"), .keys = u"L"_s},
                 {.id = u"order"_s, .text = tr("Shuffle, repeat"), .keys = u"S;R"_s}}};
    auto* sheet = new tk::ui::ShortcutSheet({playing, window}, {}, m_window);
    sheet->setObjectName(u"shortcutSheet"_s);
    sheet->open(m_window);
}

void InfoSheets::openMoreApps()
{
    ktechpit::AppCatalog& catalog = otherAppsCatalog();
    auto* sheet = new tk::ui::MoreAppsSheet(m_window);
    sheet->setObjectName(u"moreAppsSheet"_s);
    const auto fill = [sheet] {
        const QList<tk::ui::OtherApp> apps = everyOtherApp();
        sheet->setApps(apps);
        sheet->setStatus(tr("%1 apps.").arg(apps.size()));
    };
    fill();
    connect(&catalog, &ktechpit::AppCatalog::changed, sheet, fill);
    connect(&catalog, &ktechpit::AppCatalog::iconReady, sheet, fill);
    connect(sheet, &tk::ui::MoreAppsSheet::refreshRequested, &catalog, [sheet, &catalog] {
        sheet->setRefreshing(true);
        sheet->setStatus(tr("Asking ktechpit.com for the list..."));
        catalog.refresh();
    });
    connect(&catalog, &ktechpit::AppCatalog::refreshFinished, sheet, [sheet, fill](bool ok) {
        sheet->setRefreshing(false);
        fill();
        if (!ok) {
            sheet->setStatus(tr("Could not reach ktechpit.com. The list is as it was."));
        }
    });
    connect(sheet, &tk::ui::MoreAppsSheet::getRequested, &catalog, [&catalog](const QString& id) {
        const QList<ktechpit::AppInfo> apps = catalog.allApps();
        const auto app =
            std::find_if(apps.begin(), apps.end(), [&id](const auto& one) { return one.id == id; });
        if (app != apps.end()) {
            ktechpit::AppLinks::openGet(*app, u"menu"_s);
        }
    });
    connect(sheet, &tk::ui::MoreAppsSheet::linkActivated, this, &openAddress);
    sheet->open(m_window);
}

} // namespace olivia::ui
