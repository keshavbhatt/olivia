// SPDX-License-Identifier: MIT
#include "tk/ui/shared.h"

#include "paint.h"
#include "tk/ui/icons.h"
#include "tk/ui/lists.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace tk::ui {

namespace {

/// The list of pages at the side of Settings.
constexpr int kSideWidth = 190;
/// The least height of the settings panes in a short window: a few page names, the rest scrolls.
constexpr int kPanesLeastPx = 160;

// A square in a quiet fill or the app's colour, with an icon in its middle.
class Tile : public QWidget
{
public:
    Tile(QString icon, int side, bool brand, QWidget* parent)
        : QWidget(parent)
        , m_icon(std::move(icon))
        , m_brand(brand)
    {
        setFixedSize(scaled(side), scaled(side));
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    /// Draws `picture` as the whole tile, when there is one.
    void setPicture(const QIcon& picture) { m_picture = picture; }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        if (!m_picture.isNull()) {
            m_picture.paint(&p, rect());
            return;
        }
        paint::fillRounded(&p, QRectF(rect()), m_brand ? radius::card() : radius::control,
                           m_brand ? t.accentStrong : t.fill);
        const int side = m_brand ? size::iconLarge() : size::icon();
        p.drawPixmap(QPointF((width() - side) / 2.0, (height() - side) / 2.0),
                     icons::pixmap(m_icon, m_brand ? t.accentText : t.muted, side, devicePixelRatioF(),
                                   m_brand ? 1.75 : 2.0));
    }

private:
    QString m_icon;
    QIcon m_picture;
    bool m_brand;
};

// A panel in one of the theme's surface colours.
class Surface : public QWidget
{
public:
    enum class Kind
    {
        Panel,
        SheetSide,
        Fill,
    };

    Surface(Kind kind, QWidget* parent)
        : QWidget(parent)
        , m_kind(kind)
    {}

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const Tokens& t = tokens();
        QPainter p(this);
        if (m_kind == Kind::Panel) {
            p.fillRect(rect(), t.panel);
        } else if (m_kind == Kind::SheetSide) {
            p.fillRect(rect(), t.sheetSide);
        } else {
            paint::fillRounded(&p, QRectF(rect()), radius::control, t.fill);
        }
    }

private:
    Kind m_kind;
};

// The content of a scroll area whose words wrap. Its least height is the one its width gives,
// not the one it would need at its narrowest, which would make a page scroll that fits.
class Wrapping : public QWidget
{
public:
    using QWidget::QWidget;

    [[nodiscard]] QSize minimumSizeHint() const override
    {
        const QSize least = QWidget::minimumSizeHint();
        return layout() != nullptr && layout()->hasHeightForWidth() ? QSize(least.width(), 0) : least;
    }
};

// A list that asks for a good height but gives it up first when the window is short, so the
// sheet around it does not scroll as well.
class GivingScroll : public QScrollArea
{
public:
    GivingScroll(int wanted, int least, QWidget* parent)
        : QScrollArea(parent)
        , m_wanted(wanted)
        , m_least(least)
    {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    }

    [[nodiscard]] QSize sizeHint() const override { return {QScrollArea::sizeHint().width(), wanted() - m_give}; }
    [[nodiscard]] int wanted() const { return scaled(m_wanted); }
    [[nodiscard]] int spare() const { return scaled(m_wanted) - scaled(m_least); }
    /// How much of its wanted height it gives back, at most `spare()`.
    void setGive(int give)
    {
        if (give != m_give) {
            m_give = give;
            updateGeometry();
        }
    }
    [[nodiscard]] int give() const { return m_give; }
    [[nodiscard]] QSize minimumSizeHint() const override
    {
        return {QScrollArea::minimumSizeHint().width(), scaled(m_least)};
    }

private:
    int m_wanted;
    int m_least;
    int m_give = 0;
};

bool holds(const QString& words, const QString& needle)
{
    return needle.isEmpty() || words.contains(needle, Qt::CaseInsensitive);
}

void emptyLayout(QLayout* layout)
{
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        } else if (QLayout* inner = item->layout()) {
            emptyLayout(inner);
        }
        delete item;
    }
}

} // namespace

// ---- Settings ----

SettingsSection::SettingsSection(const QString& label, QWidget* parent)
    : QWidget(parent)
    , m_column(new QVBoxLayout(this))
{
    m_column->setContentsMargins(0, 0, 0, 0);
    m_column->setSpacing(gap::items());
    m_column->addWidget(sectionLabel(label, this));
    setAccessibleName(label);
}

SettingsSection::~SettingsSection() = default;

Switch* SettingsSection::addSwitch(const QString& text, const QString& note)
{
    auto* toggle = new Switch(text, note, this);
    addRow(toggle, text + u' ' + note);
    return toggle;
}

void SettingsSection::addFields(const QList<Field*>& fields)
{
    auto* holder = new QWidget(this);
    auto* grid = new QGridLayout(holder);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(gap::groups());
    grid->setVerticalSpacing(gap::groups());
    QString words;
    for (qsizetype i = 0; i < fields.size(); ++i) {
        grid->addWidget(fields.at(i), static_cast<int>(i / 2), static_cast<int>(i % 2));
        words += fields.at(i)->labelWidget()->text() + u' ';
    }
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    addRow(holder, words);
}

void SettingsSection::addChoice(const QString& text, const QString& note, QWidget* control)
{
    auto* holder = new QWidget(this);
    auto* column = new QVBoxLayout(holder);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::related());
    auto* words = new QVBoxLayout;
    words->setSpacing(0);
    auto* name = label(text, Role::Body, Tone::Text, holder);
    name->setWordWrap(true);
    words->addWidget(name);
    if (!note.isEmpty()) {
        auto* second = label(note, Role::Small, Tone::Muted, holder);
        second->setWordWrap(true);
        words->addWidget(second);
    }
    column->addLayout(words);
    control->setParent(holder);
    if (control->accessibleName().isEmpty()) {
        control->setAccessibleName(text);
    }
    control->setAccessibleDescription(note);
    auto* line = new QHBoxLayout;
    line->addWidget(control);
    line->addStretch(1);
    column->addLayout(line);
    addRow(holder, text + u' ' + note);
}

void SettingsSection::addRow(QWidget* row, const QString& words)
{
    auto* holder = new QWidget(this);
    auto* box = new QVBoxLayout(holder);
    box->setContentsMargins(0, 0, 0, 0);
    row->setParent(holder);
    box->addWidget(row);
    m_column->addWidget(holder);
    m_rows.append({holder, words});
}

int SettingsSection::filter(const QString& needle)
{
    int shown = 0;
    const bool whole = holds(accessibleName(), needle);
    for (const Row& row : std::as_const(m_rows)) {
        const bool show = whole || holds(row.words, needle);
        row.widget->setVisible(show);
        shown += show ? 1 : 0;
    }
    setVisible(shown > 0);
    return shown;
}

SettingsPage::SettingsPage(QWidget* parent)
    : QWidget(parent)
    , m_column(new QVBoxLayout(this))
{
    m_column->setContentsMargins(pad::sheet(), pad::sheet(), 0, pad::sheet());
    m_column->setSpacing(gap::sections());
    m_column->addStretch(1);
}

SettingsPage::~SettingsPage() = default;

SettingsSection* SettingsPage::addSection(const QString& label)
{
    auto* section = new SettingsSection(label, this);
    m_column->insertWidget(m_column->count() - 1, section);
    m_sections.append(section);
    return section;
}

void SettingsPage::setTop(QWidget* widget)
{
    m_column->insertWidget(0, widget);
}

SettingsSheet::SettingsSheet(QWidget* parent)
    : Sheet(tr("Settings"), parent, SheetWidth::Large)
    , m_search(ui::searchField(tr("Search settings")))
    , m_list(nullptr)
    , m_panes(nullptr)
    , m_none(nullptr)
    , m_scroll(new QScrollArea)
{
    m_search->setFixedWidth(scaled(200));
    titleRow()->insertWidget(titleRow()->count() - 1, m_search);
    QMargins head = titleRow()->contentsMargins();
    head.setBottom(scaled(14));
    titleRow()->setContentsMargins(head);

    body()->setContentsMargins(0, 0, 0, 0);
    body()->setSpacing(0);
    body()->addWidget(hairline());
    auto* panes = new QWidget;
    m_panesBox = panes;
    panes->setFixedHeight(scaled(m_pagesPx));
    auto* across = new QHBoxLayout(panes);
    across->setContentsMargins(0, 0, 0, 0);
    across->setSpacing(0);
    auto* side = new Surface(Surface::Kind::SheetSide, panes);
    m_side = side;
    side->setFixedWidth(scaled(kSideWidth));
    // The page list scrolls when it is taller than the room (large text, a short window), and
    // follows the keyboard down it.
    auto* sideColumn = new QVBoxLayout(side);
    sideColumn->setContentsMargins(0, 0, 0, 0);
    auto* sideScroll = new QScrollArea(side);
    sideScroll->setObjectName(u"settingsPageList"_s);
    sideScroll->setFrameShape(QFrame::NoFrame);
    sideScroll->setWidgetResizable(true);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideScroll->setFocusPolicy(Qt::NoFocus);
    sideScroll->setAutoFillBackground(false);
    sideScroll->viewport()->setAutoFillBackground(false);
    auto* names = new QWidget;
    names->setAutoFillBackground(false);
    m_list = listColumn(names);
    m_list->setContentsMargins(pad::list(), gap::items(), pad::list(), gap::items());
    m_list->addStretch(1);
    sideScroll->setWidget(names);
    sideColumn->addWidget(sideScroll);
    connect(qApp, &QApplication::focusChanged, sideScroll, [sideScroll, names](QWidget* /*old*/, QWidget* now) {
        if (now != nullptr && names->isAncestorOf(now)) {
            sideScroll->ensureWidgetVisible(now, 0, gap::items());
        }
    });
    across->addWidget(side);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* holder = new Wrapping;
    m_panes = new QVBoxLayout(holder);
    m_panes->setContentsMargins(0, 0, 0, 0);
    m_panes->setSpacing(0);
    m_scroll->setWidget(holder);
    across->addWidget(m_scroll, 1);
    keepRightMargin(m_scroll, m_panes, [] { return pad::sheet(); });
    body()->addWidget(panes);

    m_none = new EmptyState(u"search"_s, QString(), tr("Check the spelling, or look through the pages at the left."));
    QPushButton* clear = button(tr("Clear search"));
    connect(clear, &QPushButton::clicked, m_search, [this] {
        m_search->clear();
        m_search->setFocus();
    });
    m_none->addAction(clear);
    m_panes->addWidget(m_none);
    m_none->hide();

    setCloseFoot();
    setFootLine(State::Success, tr("Changes are saved as you make them."));
    connect(m_search, &QLineEdit::textChanged, this, &SettingsSheet::search);
}

SettingsSheet::~SettingsSheet() = default;

SettingsPage* SettingsSheet::addPage(const QString& icon, const QString& name)
{
    auto* page = new SettingsPage;
    page->setAccessibleName(name);
    auto* row = new ListRow(name);
    row->setLeadingIcon(icon);
    row->setClickable(true);
    const int index = static_cast<int>(m_pages.size());
    connect(row, &ListRow::clicked, this, [this, index] { setCurrentPage(index); });
    m_list->insertWidget(m_list->count() - 1, row);
    m_panes->addWidget(page);
    page->hide();
    m_pages.append({row, page});
    if (m_current < 0) {
        setCurrentPage(0);
    }
    return page;
}

// Only the pane that shows takes room, so a short page never scrolls because another is long.
void SettingsSheet::showPane(QWidget* pane)
{
    for (int i = 0; i < m_panes->count(); ++i) {
        QWidget* each = m_panes->itemAt(i)->widget();
        each->setVisible(each == pane);
    }
    // The pane scrolls from the keyboard too: it is a Tab stop, so it says which page it holds.
    m_scroll->setAccessibleName(pane != nullptr ? pane->accessibleName() : QString());
}

SettingsPage* SettingsSheet::addAppearancePage(const QString& themeNote)
{
    SettingsPage* page = addPage(u"sun"_s, tr("Appearance"));
    SettingsSection* look = page->addSection(tr("Look"));

    auto* themes = new SegmentBox({tr("Same as the desktop"), tr("Light"), tr("Dark")}, static_cast<int>(theme()),
                                  nullptr, look);
    look->addChoice(tr("Theme"), themeNote.isEmpty() ? tr("Light or dark, or the same as the desktop.") : themeNote, themes);
    connect(themes, &SegmentBox::currentChanged, this, [](int index) {
        const auto picked = static_cast<Theme>(index);
        if (picked == theme()) {
            return;
        }
        setTheme(picked);
        if (config().storeTheme) {
            config().storeTheme(picked);
        }
    });

    const QList<qreal>& choices = textSizeChoices();
    QStringList names;
    for (const qreal choice : choices) {
        names << tr("%1%").arg(qRound(choice * 100.0));
    }
    const auto indexOf = [&choices](qreal size) {
        int nearest = 0;
        for (int i = 1; i < choices.size(); ++i) {
            if (std::abs(choices.at(i) - size) < std::abs(choices.at(nearest) - size)) {
                nearest = i;
            }
        }
        return nearest;
    };
    auto* sizes = new SegmentBox(names, indexOf(textSize()), nullptr, look);
    look->addChoice(tr("Size of text and controls"),
                    tr("Makes everything in the app larger. 100% follows the desktop."), sizes);
    // Queued: the row that was clicked is laid out anew by the change.
    connect(
        sizes, &SegmentBox::currentChanged, this,
        [](int index) {
            const qreal picked = textSizeChoices().at(index);
            if (qFuzzyCompare(picked, textSize())) {
                return;
            }
            setTextSize(picked);
            if (config().storeTextSize) {
                config().storeTextSize(picked);
            }
        },
        Qt::QueuedConnection);

    // Changed from elsewhere (another window, the app's own menu): the page shows it.
    connect(notifier(), &StyleNotifier::changed, themes, [themes] { themes->setCurrent(static_cast<int>(theme())); });
    connect(notifier(), &StyleNotifier::scaleChanged, sizes, [sizes, indexOf] { sizes->setCurrent(indexOf(textSize())); });
    return page;
}

void SettingsSheet::setPagesHeightPx(int px)
{
    m_pagesPx = px;
    m_panesBox->setFixedHeight(scaled(px));
}

void SettingsSheet::fitInto(int wanted, int room)
{
    // In a narrow window the list takes what its names need, and the page gets the rest.
    const int side = scaled(kSideWidth);
    const bool narrow = sizeHint().width() < size::sheetLarge();
    int names = 0;
    const QFontMetrics chosen(ui::font(Role::BodyStrong));
    for (const Entry& entry : std::as_const(m_pages)) {
        names = std::max(names, chosen.horizontalAdvance(entry.row->title()));
    }
    const int around = 2 * (pad::list() + pad::row()) + size::icon() + gap::items() + gap::small();
    // The scroll bar of a list too long for the window stands beside the longest name.
    const int needs = names + around + style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    const int most = side * 5 / 4;
    m_side->setFixedWidth(narrow ? std::min(most, needs) : std::clamp(needs, side, most));
    const int full = scaled(m_pagesPx);
    const int rest = wanted - m_panesBox->minimumHeight();
    // The page list scrolls, so in a short window the panes give way down to a few rows.
    const int least = std::min(scaled(kPanesLeastPx), full);
    m_panesBox->setFixedHeight(std::clamp(room - rest, least, full));
}

int SettingsSheet::currentPage() const
{
    return m_current;
}

void SettingsSheet::setCurrentPage(int index)
{
    if (index < 0 || index >= m_pages.size()) {
        return;
    }
    for (qsizetype i = 0; i < m_pages.size(); ++i) {
        m_pages.at(i).row->setSelected(i == index);
    }
    showPane(m_pages.at(index).page);
    if (m_current != index) {
        m_current = index;
        Q_EMIT currentPageChanged(index);
    }
}

// Typing narrows every page to the rows that hold the words; pages with none leave the list.
void SettingsSheet::search(const QString& needle)
{
    const QString wanted = needle.trimmed();
    int first = -1;
    bool currentHolds = false;
    for (qsizetype i = 0; i < m_pages.size(); ++i) {
        const Entry& entry = m_pages.at(i);
        int shown = 0;
        const QList<SettingsSection*> sections = entry.page->sections();
        for (SettingsSection* section : sections) {
            shown += section->filter(holds(entry.row->title(), wanted) ? QString() : wanted);
        }
        entry.row->setVisible(shown > 0);
        if (shown > 0 && first < 0) {
            first = static_cast<int>(i);
        }
        currentHolds = currentHolds || (shown > 0 && i == m_current);
    }
    if (first < 0) {
        m_none->titleLabel()->setText(tr("No setting matches \"%1\"").arg(wanted));
        showPane(m_none);
        return;
    }
    const int show = currentHolds ? m_current : first;
    m_current = -1;
    setCurrentPage(show);
}

// ---- What's new ----

WhatsNewSheet::WhatsNewSheet(const QList<Release>& releases, QWidget* parent)
    : Sheet(tr("What's new"), parent, SheetWidth::Small)
    , m_releases(releases)
    , m_versions(new QComboBox)
    , m_items(new QVBoxLayout)
{
    for (const Release& release : releases) {
        m_versions->addItem(tr("Version %1").arg(release.version));
    }
    m_versions->setAccessibleName(tr("Version"));
    m_versions->setToolTip(tr("Read what an older version brought"));
    m_versions->setMinimumWidth(scaled(140));
    styleComboPopup(m_versions);
    titleRow()->insertWidget(titleRow()->count() - 1, m_versions);
    m_items->setContentsMargins(0, 0, 0, 0);
    m_items->setSpacing(gap::items());
    body()->addLayout(m_items);
    setCloseFoot(tr("Reopen this from About."));
    connect(m_versions, &QComboBox::currentIndexChanged, this, &WhatsNewSheet::setCurrentRelease);
    setCurrentRelease(0);
}

WhatsNewSheet::~WhatsNewSheet() = default;

void WhatsNewSheet::setCurrentRelease(int index)
{
    if (index < 0 || index >= m_releases.size()) {
        return;
    }
    if (m_versions->currentIndex() != index) {
        m_versions->setCurrentIndex(index);
        return;
    }
    emptyLayout(m_items);
    const QList<NewsItem> items = m_releases.at(index).items;
    for (const NewsItem& item : items) {
        auto* row = new QHBoxLayout;
        row->setSpacing(gap::items());
        row->addWidget(new Tile(item.icon, 36, false, this), 0, Qt::AlignTop);
        auto* words = new QVBoxLayout;
        words->setSpacing(0);
        auto* title = label(item.title, Role::BodyStrong, Tone::Text, this);
        title->setWordWrap(true);
        words->addWidget(title);
        auto* text = new Paragraph(item.text, this);
        setTone(text, Tone::Muted);
        words->addWidget(text);
        row->addLayout(words, 1);
        m_items->addLayout(row);
    }
    const Release& release = m_releases.at(index);
    if (!release.intro.isEmpty()) {
        m_items->insertWidget(0, new Paragraph(release.intro, this));
    }
    for (const NewsGroup& group : release.groups) {
        auto* part = new QVBoxLayout;
        part->setSpacing(gap::small());
        part->addWidget(sectionLabel(group.heading, this));
        auto* list = new QVBoxLayout;
        list->setSpacing(gap::related());
        for (const QString& item : group.items) {
            auto* line = new QHBoxLayout;
            line->setSpacing(gap::small());
            QLabel* bullet = label(u"\u2022"_s, Role::Body, Tone::Muted, this);
            bullet->setAccessibleName(QString());
            line->addWidget(bullet, 0, Qt::AlignTop);
            line->addWidget(new Paragraph(item, this), 1);
            list->addLayout(line);
        }
        part->addLayout(list);
        m_items->addLayout(part);
    }
}

// ---- About ----

AboutSheet::AboutSheet(const AboutInfo& info, QWidget* parent)
    : Sheet(tr("About %1").arg(info.appName), parent, SheetWidth::Small)
    , m_info(info)
{
    setWidthPx(460);
    // The rows' icons line up with the text above them, so their hover reaches past it.
    const int edge = pad::sheet() - pad::row();
    QMargins around = body()->contentsMargins();
    around.setLeft(edge);
    around.setRight(edge);
    body()->setContentsMargins(around);
    const auto inset = [](QLayout* part) { part->setContentsMargins(pad::row(), 0, pad::row(), 0); };
    auto* head = new QHBoxLayout;
    inset(head);
    head->setSpacing(gap::groups());
    auto* mark = new Tile(info.mark, 56, true, this);
    mark->setPicture(info.picture);
    head->addWidget(mark);
    auto* names = new QVBoxLayout;
    names->setSpacing(0);
    names->addWidget(label(info.appName, Role::Heading, Tone::Text, this));
    auto* version = new QHBoxLayout;
    version->setSpacing(gap::related());
    version->addWidget(label(tr("Version %1").arg(info.version), Role::Body, Tone::Muted, this));
    QToolButton* copy = iconButton(u"copy"_s, tr("Copy version details"), {}, Kind::Flat, Size::Small, this);
    connect(copy, &QToolButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_info.versionDetails.isEmpty()
                                               ? m_info.appName + u' ' + m_info.version
                                               : m_info.versionDetails);
        showToast(window(), tr("Version details copied"));
    });
    version->addWidget(copy);
    version->addStretch(1);
    names->addLayout(version);
    head->addLayout(names, 1);
    body()->addLayout(head);

    if (!info.line.isEmpty()) {
        auto* promise = new Paragraph(info.line, this);
        setTone(promise, Tone::Muted);
        auto* holder = new QVBoxLayout;
        inset(holder);
        holder->addWidget(promise);
        body()->addLayout(holder);
    }

    if (!info.links.isEmpty()) {
        auto* links = new QHBoxLayout;
        inset(links);
        links->setSpacing(gap::related());
        for (const AboutLink& link : info.links) {
            QPushButton* go = button(link.text, Kind::Default, Size::Default, link.icon, this);
            go->setToolTip(plainTip(link.url.toDisplayString()));
            connect(go, &QPushButton::clicked, this, [this, url = link.url] { Q_EMIT linkActivated(url); });
            links->addWidget(go);
        }
        links->addStretch(1);
        body()->addLayout(links);
    }

    auto* rows = new QWidget(this);
    QVBoxLayout* column = listColumn(rows);
    const auto way = [this, rows, column](const QString& icon, const QString& name, const QString& meta) {
        auto* row = new ListRow(name, rows);
        row->setLeadingIcon(icon);
        row->setMeta(meta);
        row->addAction(new Icon(u"chevron-right"_s, Tone::Text, size::icon(), row));
        row->setClickable(true);
        column->addWidget(row);
        return row;
    };
    connect(way(u"gift"_s, tr("What's new"), {}), &ListRow::clicked, this, &AboutSheet::whatsNewRequested);
    connect(way(u"bug"_s, tr("Report a problem"), {}), &ListRow::clicked, this, &AboutSheet::reportRequested);
    connect(way(u"keyboard"_s, tr("Keyboard shortcuts"), keyText(info.shortcutsKey)), &ListRow::clicked, this,
            &AboutSheet::shortcutsRequested);
    body()->addWidget(rows);

    if (!info.moreApps.isEmpty() || info.allApps) {
        auto* more = new QVBoxLayout;
        inset(more);
        more->setSpacing(gap::items());
        auto* heading = new QHBoxLayout;
        heading->setSpacing(gap::items());
        heading->addWidget(sectionLabel(tr("More apps from Ktechpit"), this), 1);
        if (info.allApps) {
            QPushButton* all = button(tr("See all apps"), Kind::Link, Size::Default, {}, this);
            all->setToolTip(tr("The whole list, with search"));
            connect(all, &QPushButton::clicked, this, &AboutSheet::allAppsRequested);
            heading->addWidget(all);
        }
        more->addLayout(heading);
        auto* grid = new QGridLayout;
        grid->setSpacing(gap::related());
        for (qsizetype i = 0; i < info.moreApps.size(); ++i) {
            const OtherApp& app = info.moreApps.at(i);
            auto* row = new ListRow(app.name, this);
            if (app.picture.isNull()) {
                row->setTile(app.icon);
            } else {
                row->setPicture(app.picture);
            }
            row->setNote(app.line);
            row->setFilled(true);
            row->setClickable(true);
            row->setToolTip(plainTip(app.url.toDisplayString()));
            connect(row, &ListRow::clicked, this, [this, url = app.url] { Q_EMIT linkActivated(url); });
            grid->addWidget(row, static_cast<int>(i / 2), static_cast<int>(i % 2));
        }
        grid->setColumnStretch(0, 1);
        grid->setColumnStretch(1, 1);
        more->addLayout(grid);
        body()->addLayout(more);
    }
    const QString madeBy = info.madeBy.isEmpty() ? tr("Made by Ktechpit") : info.madeBy;
    if (!info.legalNotices) {
        setCloseFoot(madeBy);
        return;
    }
    auto* maker = new QVBoxLayout;
    inset(maker);
    maker->addWidget(label(madeBy, Role::Small, Tone::Muted, this));
    body()->addLayout(maker);
    setCloseFoot();
    QPushButton* legal = button(tr("Credits"), Kind::Link, Size::Default, {}, this);
    connect(legal, &QPushButton::clicked, this, &AboutSheet::legalNoticesRequested);
    addFootLead(legal);
}

AboutSheet::~AboutSheet() = default;

// ---- More apps ----

MoreAppsSheet::MoreAppsSheet(QWidget* parent)
    : Sheet(tr("More apps from Ktechpit"), parent, SheetWidth::Medium)
    , m_search(tk::ui::searchField(tr("Search apps")))
    , m_refresh(button(tr("Refresh"), Kind::Default, Size::Default, u"refresh-cw"_s, this))
    , m_cards(new QWidget)
    , m_none(new EmptyState(u"search"_s, QString(), tr("Try another word."), EmptyKind::Neutral))
    , m_status(label({}, Role::Small, Tone::Muted, this))
{
    setWidthPx(640);
    body()->addWidget(new StatusLine(State::Note, tr("Other apps by the same developer. Get opens your software centre."),
                                     {}, this));
    auto* tools = new QHBoxLayout;
    tools->setSpacing(gap::items());
    m_search->setParent(this);
    tools->addWidget(m_search, 1);
    m_refresh->setToolTip(tr("Get the latest list of apps from ktechpit.com"));
    connect(m_refresh, &QPushButton::clicked, this, &MoreAppsSheet::refreshRequested);
    tools->addWidget(m_refresh);
    body()->addLayout(tools);

    // The cards scroll; the search above them stays where it is.
    auto* holder = new Wrapping;
    auto* column = new QVBoxLayout(holder);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(m_cards);
    column->addWidget(m_none);
    column->addStretch(1);
    auto* grid = new QGridLayout(m_cards);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(gap::related());
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    QPushButton* clear = button(tr("Clear the search"), Kind::Default, Size::Default, {}, m_none);
    connect(clear, &QPushButton::clicked, m_search, &QLineEdit::clear);
    m_none->addAction(clear);
    m_none->hide();
    auto* scroll = new GivingScroll(360, 140, this);
    m_list = scroll;
    scroll->setObjectName(u"moreAppsList"_s);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(holder);
    body()->addWidget(scroll);

    setCloseFoot();
    addFootLead(m_status);
    connect(m_search, &QLineEdit::textChanged, this, &MoreAppsSheet::refresh);
}

MoreAppsSheet::~MoreAppsSheet() = default;

// Placed shorter than it would like (a short window), the list gives up the difference rather
// than the whole sheet scrolling around it.
void MoreAppsSheet::resizeEvent(QResizeEvent* event)
{
    Sheet::resizeEvent(event);
    auto* list = static_cast<GivingScroll*>(m_list);
    const int natural = sizeHint().height() - list->sizeHint().height() + list->wanted();
    list->setGive(std::clamp(natural - height(), 0, list->spare()));
}

void MoreAppsSheet::setApps(const QList<OtherApp>& apps)
{
    m_apps = apps;
    refresh();
}

void MoreAppsSheet::setStatus(const QString& status)
{
    m_status->setText(status);
}

void MoreAppsSheet::setRefreshing(bool refreshing)
{
    m_refresh->setEnabled(!refreshing);
}

void MoreAppsSheet::refresh()
{
    const QString query = m_search->text().trimmed();
    auto* grid = static_cast<QGridLayout*>(m_cards->layout());
    emptyLayout(grid);
    m_shown = 0;
    for (const OtherApp& app : std::as_const(m_apps)) {
        if (!query.isEmpty() && !app.name.contains(query, Qt::CaseInsensitive) &&
            !app.line.contains(query, Qt::CaseInsensitive)) {
            continue;
        }
        auto* card = new ListRow(app.name, m_cards);
        if (app.picture.isNull()) {
            card->setTile(app.icon);
        } else {
            card->setPicture(app.picture);
        }
        // The whole line, as the stores have it: the card grows rather than cutting it.
        card->setNote(app.line, State::Note, true);
        card->setFilled(true);
        card->setClickable(true);
        card->setToolTip(plainTip(tr("%1: opens its page on ktechpit.com").arg(app.name)));
        connect(card, &ListRow::clicked, this, [this, url = app.url] { Q_EMIT linkActivated(url); });
        if (app.installed) {
            card->setBadge(tr("Installed"), BadgeKind::Neutral);
        } else {
            QPushButton* get = button(tr("Get"), Kind::Default, Size::Small, {}, card);
            get->setToolTip(plainTip(tr("Install %1 from your software centre").arg(app.name)));
            connect(get, &QPushButton::clicked, this, [this, id = app.id] { Q_EMIT getRequested(id); });
            card->addAction(get);
        }
        grid->addWidget(card, m_shown / 2, m_shown % 2);
        ++m_shown;
    }
    m_cards->setVisible(m_shown > 0);
    m_none->setVisible(m_shown == 0 && !m_apps.isEmpty());
    if (m_shown == 0) {
        m_none->titleLabel()->setText(tr("Nothing matches \u201c%1\u201d").arg(query));
    }
}

// ---- Keyboard shortcuts ----

namespace {

/// `text` with the first match of `query` in bold, as rich text.
QString marked(const QString& text, const QString& query)
{
    const qsizetype at = query.isEmpty() ? -1 : text.indexOf(query, 0, Qt::CaseInsensitive);
    if (at < 0) {
        return text.toHtmlEscaped();
    }
    return text.left(at).toHtmlEscaped() + u"<b>"_s + text.mid(at, query.size()).toHtmlEscaped() + u"</b>"_s +
           text.mid(at + query.size()).toHtmlEscaped();
}

bool matches(const ShortcutGroup& group, const ShortcutRow& row, const QString& query)
{
    return query.isEmpty() || row.text.contains(query, Qt::CaseInsensitive) ||
           group.name.contains(query, Qt::CaseInsensitive) || keysInWords(row.keys).contains(query, Qt::CaseInsensitive);
}

/// The keys of a row in caps: alternatives with "or" between them, the keys of a pair after a comma.
QWidget* capsOf(const QString& keys, QWidget* parent)
{
    auto* holder = new QWidget(parent);
    auto* row = new QHBoxLayout(holder);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::related());
    const QStringList pairs = keys.split(u';', Qt::SkipEmptyParts);
    for (qsizetype p = 0; p < pairs.size(); ++p) {
        QStringList either;
        for (const QString& key : pairs.at(p).split(u'|', Qt::SkipEmptyParts)) {
            either << keyText(QKeySequence::fromString(key, QKeySequence::PortableText));
        }
        if (p + 1 == pairs.size()) {
            row->addWidget(keyCaps(either.join(u", "_s), holder));
            continue;
        }
        // The comma that ends one pair's keys sits against them, as in running text.
        auto* pair = new QHBoxLayout;
        pair->setSpacing(scaled(2));
        pair->addWidget(keyCaps(either.join(u", "_s), holder));
        pair->addWidget(label(u","_s, Role::Body, Tone::Muted, holder));
        row->addLayout(pair);
    }
    return holder;
}

} // namespace

ShortcutSheet::ShortcutSheet(const QList<ShortcutGroup>& groups, const QString& first, QWidget* parent)
    : Sheet(tr("Keyboard shortcuts"), parent, SheetWidth::Small)
    , m_groups(groups)
    , m_search(tk::ui::searchField(tr("Search shortcuts")))
    , m_list(new QWidget(this))
    , m_none(new EmptyState(u"search"_s, tr("No shortcut found"), tr("Try another word."), EmptyKind::Neutral, this))
{
    const auto at = std::find_if(m_groups.begin(), m_groups.end(),
                                 [&first](const ShortcutGroup& group) { return group.id == first; });
    if (at != m_groups.end() && at != m_groups.begin()) {
        std::rotate(m_groups.begin(), at, at + 1);
    }
    m_search->setParent(this);
    m_search->setFixedWidth(scaled(170));
    titleRow()->insertWidget(titleRow()->count() - 1, m_search);
    m_list->setObjectName(u"shortcutList"_s);
    new QVBoxLayout(m_list);
    m_list->layout()->setContentsMargins(0, 0, 0, 0);
    QPushButton* clear = button(tr("Clear the search"), Kind::Default, Size::Default, {}, m_none);
    connect(clear, &QPushButton::clicked, m_search, &QLineEdit::clear);
    m_none->addAction(clear);
    // Keeps the height of the whole list, so the sheet does not jump while the search narrows it.
    auto* area = new QWidget(this);
    auto* stack = new QVBoxLayout(area);
    stack->setContentsMargins(0, 0, 0, 0);
    stack->setSpacing(0);
    stack->addWidget(m_list);
    stack->addWidget(m_none);
    stack->addStretch(1);
    body()->addWidget(area);
    setCloseFoot();
    connect(m_search, &QLineEdit::textChanged, this, &ShortcutSheet::refresh);
    refresh();
    m_area = area;
    m_list->installEventFilter(this);
}

ShortcutSheet::~ShortcutSheet() = default;

bool ShortcutSheet::eventFilter(QObject* watched, QEvent* event)
{
    // The names wrap, so the height of the whole list is only known at the width it is given.
    if (watched == m_list && event->type() == QEvent::Resize && m_search->text().isEmpty()) {
        m_area->setMinimumHeight(m_list->heightForWidth(m_list->width()));
    }
    return Sheet::eventFilter(watched, event);
}

void ShortcutSheet::search(const QString& text)
{
    m_search->setText(text);
}

void ShortcutSheet::refresh()
{
    const QString query = m_search->text().trimmed();
    auto* column = static_cast<QVBoxLayout*>(m_list->layout());
    emptyLayout(column);
    column->setSpacing(gap::groups());
    m_shown = 0;
    for (const ShortcutGroup& group : std::as_const(m_groups)) {
        QList<const ShortcutRow*> rows;
        for (const ShortcutRow& row : group.rows) {
            if (matches(group, row, query)) {
                rows << &row;
            }
        }
        if (rows.isEmpty()) {
            continue;
        }
        m_shown += static_cast<int>(rows.size());
        auto* part = new QVBoxLayout;
        part->setSpacing(gap::small());
        part->addWidget(sectionLabel(group.name, m_list));
        auto* lines = new QVBoxLayout;
        lines->setSpacing(gap::related());
        for (const ShortcutRow* row : std::as_const(rows)) {
            auto* line = new QHBoxLayout;
            line->setSpacing(gap::items());
            QLabel* name = label(marked(row->text, query), Role::Body, Tone::Text, m_list);
            name->setTextFormat(Qt::RichText);
            name->setWordWrap(true);
            line->addWidget(name, 1);
            line->addWidget(capsOf(row->keys, m_list), 0, Qt::AlignVCenter);
            lines->addLayout(line);
        }
        part->addLayout(lines);
        column->addLayout(part);
    }
    m_list->setVisible(m_shown > 0);
    m_none->setVisible(m_shown == 0);
    if (m_shown == 0) {
        m_none->titleLabel()->setText(tr("Nothing matches \u201c%1\u201d").arg(query));
    }
}

// ---- Report a problem ----

QStringList reportDetails(const QString& appAndVersion)
{
    QString packaging = u"native"_s;
    if (qEnvironmentVariableIsSet("SNAP")) {
        packaging = u"snap"_s;
    } else if (qEnvironmentVariableIsSet("FLATPAK_ID")) {
        packaging = u"flatpak"_s;
    } else if (qEnvironmentVariableIsSet("APPIMAGE")) {
        packaging = u"AppImage"_s;
    }
    const QString dot = u" · "_s;
    QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP");
    if (desktop.isEmpty()) {
        desktop = QSysInfo::prettyProductName();
    }
    QString session = QGuiApplication::platformName();
    if (session.startsWith(u"wayland")) {
        session = u"Wayland"_s;
    } else if (session == u"xcb") {
        session = u"X11"_s;
    }
    const QScreen* screen = QGuiApplication::primaryScreen();
    const QString scale = QString::number(screen != nullptr ? screen->devicePixelRatio() : 1.0, 'g', 3) + u'x';
    return {appAndVersion + dot + packaging + dot + u"Qt "_s + QString::fromLatin1(qVersion()),
            desktop + dot + session + dot + scale + dot + QLocale().name()};
}

ReportSheet::ReportSheet(const ReportInfo& info, QWidget* parent)
    : Sheet(tr("Report a problem"), parent, SheetWidth::Medium)
    , m_info(info)
    , m_text(nullptr)
{
    setWidthPx(520);
    Field* what = Field::area(tr("What happened, and what did you expect?"));
    m_text = what->textArea();
    body()->addWidget(what);

    auto* sent = new QVBoxLayout;
    sent->setSpacing(gap::small());
    const QString heading = info.leftOut.isEmpty() ? tr("Sent with your report")
                                                   : tr("Sent with your report (%1)").arg(info.leftOut);
    sent->addWidget(label(heading, Role::Small, Tone::Muted, this));
    auto* box = new Surface(Surface::Kind::Fill, this);
    auto* inside = new QVBoxLayout(box);
    inside->setContentsMargins(scaled(10), scaled(7), scaled(10), scaled(7));
    auto* lines = label(info.details.join(u'\n'), Role::Mono, Tone::Text, box);
    lines->setObjectName(u"reportDetails"_s);
    lines->setWordWrap(true);
    lines->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    lines->setAccessibleName(heading);
    inside->addWidget(lines);
    sent->addWidget(box);
    body()->addLayout(sent);

    const FootButtons foot = setFoot(tr("Open the report page"));
    foot.primary->setProperty("glyph", u"external-link"_s);
    QPushButton* copy = button(tr("Copy details"), Kind::Default, Size::Default, u"copy"_s, this);
    foot.row->insertWidget(0, copy);
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_info.details.join(u'\n'));
        showToast(window(), tr("Details copied"));
    });
    connect(foot.primary, &QPushButton::clicked, this, [this] { Q_EMIT openPageRequested(report()); });
}

ReportSheet::~ReportSheet() = default;

QString ReportSheet::report() const
{
    const QString said = m_text->toPlainText().trimmed();
    const QString details = m_info.details.join(u'\n');
    return said.isEmpty() ? details : said + u"\n\n"_s + details;
}

// ---- Dropping files ----

DropArea::DropArea(QWidget* window, std::function<DropVerdict(const QMimeData*)> judge)
    : QWidget(window)
    , m_judge(std::move(judge))
{
    setObjectName(u"dropArea"_s);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    window->setAcceptDrops(true);
    window->installEventFilter(this);
    hide();
}

DropArea::~DropArea() = default;

void DropArea::showVerdict(const DropVerdict& verdict)
{
    m_verdict = verdict;
    m_shown = true;
    setAccessibleName(verdict.note.isEmpty() ? verdict.title : verdict.title + u". "_s + verdict.note);
    place();
    show();
    raise();
    update();
}

void DropArea::clear()
{
    m_shown = false;
    hide();
}

void DropArea::place()
{
    // The whole window: the wash leaves no edge of the page bare; the box sits inside it.
    setGeometry(parentWidget()->rect());
}

bool DropArea::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != parentWidget()) {
        return false;
    }
    switch (event->type()) {
    case QEvent::Resize:
        if (m_shown) {
            place();
        }
        return false;
    case QEvent::DragEnter: {
        // Taken either way, so the window hears when the files leave again; a refusal shows in
        // the panel and in the pointer.
        auto* drag = static_cast<QDragEnterEvent*>(event);
        showVerdict(m_judge ? m_judge(drag->mimeData()) : DropVerdict{});
        drag->setDropAction(m_verdict.takes ? Qt::CopyAction : Qt::IgnoreAction);
        drag->accept();
        return true;
    }
    case QEvent::DragMove: {
        auto* drag = static_cast<QDragMoveEvent*>(event);
        drag->setDropAction(m_verdict.takes ? Qt::CopyAction : Qt::IgnoreAction);
        drag->accept();
        return true;
    }
    case QEvent::DragLeave:
        clear();
        return true;
    case QEvent::Drop: {
        auto* drop = static_cast<QDropEvent*>(event);
        const bool takes = m_verdict.takes;
        clear();
        if (takes) {
            drop->setDropAction(Qt::CopyAction);
            drop->accept();
            Q_EMIT dropped(drop->mimeData());
        } else {
            drop->setDropAction(Qt::IgnoreAction);
            drop->accept();
            Q_EMIT refused(drop->mimeData());
        }
        return true;
    }
    default:
        return false;
    }
}

void DropArea::paintEvent(QPaintEvent* /*event*/)
{
    const Tokens& t = tokens();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    // A wash over the whole window: the page stays faintly there, so it is clear what the files
    // land on, and the words stay readable over it.
    QColor wash = t.bg;
    wash.setAlphaF(0.9F);
    p.fillRect(rect(), wash);
    const qreal inset = scaled(12) + 1;
    const QRectF box = QRectF(rect()).adjusted(inset, inset, -inset, -inset);
    // Lighter than its colour by a quarter: fill is already see-through, so it keeps its own
    // faintness rather than taking a fixed one.
    QColor tint = m_verdict.takes ? t.accentSoft : t.fill;
    tint.setAlphaF(tint.alphaF() * 0.75F);
    p.setBrush(tint);
    QPen edge(m_verdict.takes ? t.accentStrong : t.outline, 2.0);
    edge.setStyle(Qt::DashLine);
    p.setPen(edge);
    p.drawRoundedRect(box, radius::card(), radius::card());

    const int icon = size::iconLarge();
    const QFont titleFont = ui::font(Role::Heading);
    const QFont noteFont = ui::font(Role::Body);
    const QFontMetrics titleMetrics(titleFont);
    const QFontMetrics noteMetrics(noteFont);
    const int room = width() - (2 * pad::page());
    const QRect noteBox = m_verdict.note.isEmpty()
                              ? QRect()
                              : noteMetrics.boundingRect(QRect(0, 0, room, height()),
                                                         Qt::AlignHCenter | Qt::TextWordWrap, m_verdict.note);
    const QRect titleBox = titleMetrics.boundingRect(QRect(0, 0, room, height()), Qt::AlignHCenter | Qt::TextWordWrap,
                                                     m_verdict.title);
    const int gap = gap::related();
    const int whole = icon + gap + titleBox.height() + (noteBox.isNull() ? 0 : gap + noteBox.height());
    int y = (height() - whole) / 2;
    p.drawPixmap(QPointF((width() - icon) / 2.0, y),
                 icons::pixmap(m_verdict.takes ? u"download"_s : u"ban"_s, m_verdict.takes ? t.accent : t.muted, icon,
                               devicePixelRatioF(), 1.75));
    y += icon + gap;
    p.setFont(titleFont);
    p.setPen(t.text);
    p.drawText(QRect(pad::page(), y, room, titleBox.height()), Qt::AlignHCenter | Qt::TextWordWrap, m_verdict.title);
    y += titleBox.height() + gap;
    if (!noteBox.isNull()) {
        p.setFont(noteFont);
        p.setPen(t.muted);
        p.drawText(QRect(pad::page(), y, room, noteBox.height()), Qt::AlignHCenter | Qt::TextWordWrap, m_verdict.note);
    }
}

} // namespace tk::ui
