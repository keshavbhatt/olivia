// SPDX-License-Identifier: MIT
#pragma once

#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/overlays.h"

#include <QIcon>
#include <QKeySequence>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>

class QComboBox;
class QLineEdit;
class QMimeData;
class QPlainTextEdit;
class QScrollArea;
class QVBoxLayout;

// The sheets every app has, already laid out and worded. An app gives each its content.
namespace tk::ui {

class EmptyState;
class ListRow;

/// A group of settings under its label.
class SettingsSection : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SettingsSection)

public:
    explicit SettingsSection(const QString& label, QWidget* parent = nullptr);
    ~SettingsSection() override;

    /// A setting that is on or off, with what it does as an optional second line.
    Switch* addSwitch(const QString& text, const QString& note = {});
    /// Up to two fields side by side.
    void addFields(const QList<Field*>& fields);
    /// A choice with its name, what it does as a second line, and its control under them.
    void addChoice(const QString& text, const QString& note, QWidget* control);
    /// Any other row. `words` is what the search finds it by.
    void addRow(QWidget* row, const QString& words);
    /// Shows the rows that hold `needle` and hides the others; returns how many show.
    int filter(const QString& needle);

private:
    struct Row
    {
        QWidget* widget;
        QString words;
    };
    QVBoxLayout* m_column;
    QList<Row> m_rows;
};

/// One page of Settings: sections, top to bottom.
class SettingsPage : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SettingsPage)

public:
    explicit SettingsPage(QWidget* parent = nullptr);
    ~SettingsPage() override;

    SettingsSection* addSection(const QString& label);
    [[nodiscard]] QList<SettingsSection*> sections() const { return m_sections; }
    /// What stands above the sections: a note about how things are now.
    void setTop(QWidget* widget);

private:
    QVBoxLayout* m_column;
    QList<SettingsSection*> m_sections;
};

/// Settings: the pages in a list at the left, the page at the right, a search over all of them.
/// Changes apply as they are made, so the app connects each control itself and the sheet has one
/// button, Close, with a line saying so.
class SettingsSheet : public Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SettingsSheet)

public:
    explicit SettingsSheet(QWidget* parent = nullptr);
    ~SettingsSheet() override;

    SettingsPage* addPage(const QString& icon, const QString& name);
    /// The Appearance page every app has: the theme (Same as the desktop, Light, Dark) and the
    /// size of text and controls (100%, 110%, 125%, 150%). Both apply at once and are handed to
    /// `Config::storeTheme` and `Config::storeTextSize` for the app to store. `themeNote` replaces the
    /// line under "Theme". The app may add rows to the page's section, and sections of its own.
    SettingsPage* addAppearancePage(const QString& themeNote = {});
    [[nodiscard]] int currentPage() const;
    void setCurrentPage(int index);
    [[nodiscard]] int pageCount() const { return static_cast<int>(m_pages.size()); }
    [[nodiscard]] QLineEdit* searchField() const { return m_search; }
    /// The height of the pages, in px at the base text size, for an app whose tallest page needs
    /// more than the usual 346 (the sheet is then that much taller, on every page alike).
    void setPagesHeightPx(int px);

Q_SIGNALS:
    void currentPageChanged(int index);

protected:
    /// The pages scroll by themselves, so they give way before the whole sheet has to scroll.
    void fitInto(int wanted, int room) override;

private:
    struct Entry
    {
        ListRow* row;
        SettingsPage* page;
    };
    void search(const QString& needle);
    void showPane(QWidget* pane);

    QLineEdit* m_search;
    QVBoxLayout* m_list;
    QVBoxLayout* m_panes;
    EmptyState* m_none;
    QScrollArea* m_scroll;
    QWidget* m_panesBox = nullptr;
    QWidget* m_side = nullptr;
    int m_pagesPx = 346;
    QList<Entry> m_pages;
    int m_current = -1;
};

/// One thing a version brought: an icon, a line in Semibold, and a line that explains it.
struct NewsItem
{
    QString icon;
    QString title;
    QString text;
};

/// A version and what it brought. Fixes go last, as one item titled "Fixed".
/// The changes of one kind a version brought, as a changelog writes them: a heading ("Added",
/// "Fixed") and one sentence for each change.
struct NewsGroup
{
    QString heading;
    QStringList items;
};

struct Release
{
    QString version; ///< "2.4"
    QList<NewsItem> items;
    /// The line a changelog opens a version with, shown first.
    QString intro{};
    /// The version's changes as its changelog groups them, shown after the items, each group
    /// under its heading as a list without icons.
    QList<NewsGroup> groups{};
};

/// What's new: the newest version's items, with a list in the title row to read older ones.
class WhatsNewSheet : public Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(WhatsNewSheet)

public:
    /// `releases`: newest first.
    explicit WhatsNewSheet(const QList<Release>& releases, QWidget* parent = nullptr);
    ~WhatsNewSheet() override;

    [[nodiscard]] QComboBox* versionList() const { return m_versions; }
    void setCurrentRelease(int index);

private:
    QList<Release> m_releases;
    QComboBox* m_versions;
    QVBoxLayout* m_items;
};

/// A button of the About sheet that goes somewhere: the product page, the source, Donate.
struct AboutLink
{
    QString icon;
    QString text;
    QUrl url;
};

/// Another Ktechpit app, for the strip at the foot of About and for the whole list.
struct OtherApp
{
    QString icon; ///< a glyph, used while `picture` is null
    QString name;
    QString line;
    QUrl url; ///< its page; a click on the app asks for it with `linkActivated`
    /// The app's own icon, the one it has in the stores.
    QIcon picture{};
    QString id{}; ///< for the host to know which app a Get was for
    bool installed = false; ///< on this computer: Installed in place of Get
};

struct AboutInfo
{
    QString appName;
    QString version;
    QString mark; ///< the app's icon, as in its rail
    /// The app's own icon drawn as it is, in place of `mark` on the app's colour: for an icon that
    /// is a full picture already.
    QIcon picture{};
    /// What the Copy button beside the version puts on the clipboard: version, packaging and
    /// platform, for a problem report.
    QString versionDetails;
    QList<AboutLink> links;
    QList<OtherApp> moreApps;
    QKeySequence shortcutsKey = QKeySequence(Qt::CTRL | Qt::Key_Slash);
    /// One line under the name, before the links: what the app promises ("Your files stay on
    /// this computer.").
    QString line;
    /// Who made the app; "Made by Ktechpit" when empty.
    QString madeBy;
    /// Shows a Credits link at the left of the foot, for the parts the app is made with and
    /// their licences. It asks for them with `legalNoticesRequested`; who made the app then
    /// moves to the end of the body.
    bool legalNotices = false;
    /// Shows See all apps beside the heading of the other apps, which asks for the whole list
    /// with `allAppsRequested`.
    bool allApps = false;
};

/// About: the app's tile, name and version, its links, the rows that open What's new, Report a
/// problem and Keyboard shortcuts, and the other Ktechpit apps. The sheet only tells what was
/// asked for; the app opens the sheet or the address.
class AboutSheet : public Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AboutSheet)

public:
    explicit AboutSheet(const AboutInfo& info, QWidget* parent = nullptr);
    ~AboutSheet() override;

Q_SIGNALS:
    void whatsNewRequested();
    void reportRequested();
    void shortcutsRequested();
    void legalNoticesRequested();
    void allAppsRequested();
    void linkActivated(const QUrl& url);

private:
    AboutInfo m_info;
};

/// Every app from Ktechpit: a line on what Get does, a search with Refresh beside it, and a card
/// for each app with its own icon, its name, its line, and Get (or Installed). The cards scroll;
/// the search stays. The host fills it, says how many apps there are or what a Refresh did, and
/// acts on what is asked.
class MoreAppsSheet : public Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MoreAppsSheet)

public:
    explicit MoreAppsSheet(QWidget* parent = nullptr);
    ~MoreAppsSheet() override;

    void setApps(const QList<OtherApp>& apps);
    /// The line at the foot's left: "22 apps.", or what the last Refresh did.
    void setStatus(const QString& status);
    /// While a Refresh runs its button waits; the host says why in the status.
    void setRefreshing(bool refreshing);
    [[nodiscard]] QLineEdit* searchField() const { return m_search; }
    /// How many apps the search leaves.
    [[nodiscard]] int shownApps() const { return m_shown; }

Q_SIGNALS:
    void refreshRequested();
    void getRequested(const QString& id);
    void linkActivated(const QUrl& url);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void refresh();

    QList<OtherApp> m_apps;
    QScrollArea* m_list = nullptr;
    QLineEdit* m_search;
    QPushButton* m_refresh;
    QWidget* m_cards;
    EmptyState* m_none;
    QLabel* m_status;
    int m_shown = 0;
};

/// One line of the keyboard shortcuts sheet. `keys` is in portable text, as `keySequences`
/// reads it: "Enter|F2" for two keys that do the same thing.
struct ShortcutRow
{
    QString id; ///< for the app to look the keys up by
    QString text;
    QString keys;
};

/// The shortcuts that work in one place ("Editor"), under its name.
struct ShortcutGroup
{
    QString id;
    QString name;
    QList<ShortcutRow> rows;
};

/// Keyboard shortcuts: a search field in the title row over the groups, each shortcut's name
/// with its keys in key caps. A search that finds nothing says so and offers to clear it.
class ShortcutSheet : public Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ShortcutSheet)

public:
    /// The group with the id `first` (where the sheet was opened from) comes first.
    explicit ShortcutSheet(const QList<ShortcutGroup>& groups, const QString& first = {}, QWidget* parent = nullptr);
    ~ShortcutSheet() override;

    [[nodiscard]] QLineEdit* searchField() const { return m_search; }
    /// Filters the list as typing in the search field does.
    void search(const QString& text);
    /// How many shortcuts the search leaves.
    [[nodiscard]] int shownRows() const { return m_shown; }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void refresh();

    QList<ShortcutGroup> m_groups;
    QLineEdit* m_search;
    QWidget* m_list;
    QWidget* m_area = nullptr;
    EmptyState* m_none;
    int m_shown = 0;
};

struct ReportInfo
{
    /// The lines sent with a report, shown exactly as sent.
    QStringList details;
    /// What is never sent, in the user's words for their data: "nothing from your invoices".
    QString leftOut;
};

/// The lines most reports need: the app and its version with how it was installed, then the
/// desktop, the display scale and the language.
[[nodiscard]] QStringList reportDetails(const QString& appAndVersion);

/// Report a problem: one field for what happened, then a box showing exactly what goes with the
/// report. Nothing is sent by the sheet: the main button hands the report to the app, which
/// opens its report page.
class ReportSheet : public Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ReportSheet)

public:
    explicit ReportSheet(const ReportInfo& info, QWidget* parent = nullptr);
    ~ReportSheet() override;

    [[nodiscard]] QPlainTextEdit* textArea() const { return m_text; }
    /// What the user wrote, then the details.
    [[nodiscard]] QString report() const;

Q_SIGNALS:
    void openPageRequested(const QString& report);

private:
    ReportInfo m_info;
    QPlainTextEdit* m_text;
};

/// What a window says about files held over it.
struct DropVerdict
{
    bool takes = true;
    QString title; ///< "Drop to add 2 PDFs", or why not: "These files cannot be added"
    QString note;  ///< what will be left out, or what the app does take
};

/// The whole window as a drop target. While files are held over the window a panel covers it
/// and says what letting go will do, or that these files cannot be taken; letting go outside or
/// pressing Esc leaves nothing behind. Nothing shows while nothing is held over it.
class DropArea : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DropArea)

public:
    /// `judge` looks at what is held over the window and says what dropping it would do.
    DropArea(QWidget* window, std::function<DropVerdict(const QMimeData*)> judge);
    ~DropArea() override;

    /// Shows the panel with `verdict` without a drag, for a gallery; `clear` hides it again.
    void showVerdict(const DropVerdict& verdict);
    void clear();
    [[nodiscard]] bool isShown() const { return m_shown; }
    [[nodiscard]] DropVerdict verdict() const { return m_verdict; }

Q_SIGNALS:
    /// Files the window takes were let go over it.
    void dropped(const QMimeData* data);
    /// Files it cannot take were let go over it: say what was left out, in a toast.
    void refused(const QMimeData* data);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void place();

    std::function<DropVerdict(const QMimeData*)> m_judge;
    DropVerdict m_verdict;
    bool m_shown = false;
};

} // namespace tk::ui
