#include "ui/pages/browse_page.h"

#include "core/settings/settings.h"
#include "services/library/library.h"
#include "services/playback/playback.h"
#include "services/radio/stations.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/fields.h"
#include "tk/ui/lists.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/country.h"
#include "ui/parts/failed.h"
#include "ui/parts/head_fold.h"
#include "ui/parts/mood_grid.h"
#include "ui/parts/motion.h"
#include "ui/parts/places.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_list.h"

#include <QComboBox>
#include <QDesktopServices>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

using core::Kind;
using services::CatalogueError;

namespace {

/// What was read this long ago is asked for again.
constexpr auto kFresh = 6h;
constexpr int kCountryWidth = 124;
constexpr QStringView kRadiobox =
    u"https://ktechpit.com/USS/public/product.php?slug=radiobox&ref=olivia-radio";

QWidget* waiting(const QString& words)
{
    return tk::ui::busyLine(words, true);
}

QVBoxLayout* bodyColumn(QWidget* body)
{
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::sections());
    return column;
}

QWidget* makeMoodShelf(const Music& music, const QString& title, const QList<core::Card>& moods)
{
    auto* shelf = new QWidget;
    auto* column = new QVBoxLayout(shelf);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::items());
    column->addWidget(new ShelfHead(title));
    column->addWidget(new MoodGrid(music, moods));
    return shelf;
}

/// The list is short on purpose: a radio with everything is an app of its own.
QWidget* radioboxNote()
{
    using namespace tk::ui;
    auto* note = new QWidget;
    auto* column = new QVBoxLayout(note);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::groups());
    QLabel* words = label(BrowsePage::tr("A short list. Radiobox, also from Ktechpit, plays more than 60,000 "
                                         "stations and records them."),
                          Role::Small, Tone::Muted);
    words->setWordWrap(true);
    column->addWidget(words);
    QPushButton* get =
        button(BrowsePage::tr("Get Radiobox"), tk::ui::Kind::Default, Size::Small, u"external-link"_s);
    get->setObjectName(u"getRadiobox"_s);
    QObject::connect(get, &QPushButton::clicked, get,
                     [] { QDesktopServices::openUrl(QUrl(kRadiobox.toString())); });
    column->addWidget(get, 0, Qt::AlignLeading);
    return note;
}

} // namespace

BrowsePage::BrowsePage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_tabs(new tk::ui::Tabs({tr("Top songs"), tr("New music"), tr("Moods and genres"), tr("Live radio")}))
    , m_play(tk::ui::button(tr("Play all"), tk::ui::Kind::Default, tk::ui::Size::Default, u"play"_s))
    , m_country(new QComboBox)
    , m_column(nullptr)
{
    setObjectName(u"browsePage"_s);
    auto* page = new QWidget;
    m_column = pageColumn(page);
    addInLine(m_column, makeHead());
    m_column->addStretch();
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, tk::ui::gap::tight(), 0, 0);
    all->addWidget(scrolled(page, m_column));

    connect(m_tabs, &tk::ui::Tabs::currentChanged, this, &BrowsePage::showOpenTab);
    // Read again when it is opened next.
    connect(&music.settings, &core::Settings::countryChanged, this, [this] { m_age.invalidate(); });
    connect(m_country, &QComboBox::activated, this, [this] {
        m_music.settings.setChartCountry(m_country->currentData().toString());
        m_chart.reset();
        showOpenTab();
    });
}

BrowsePage::~BrowsePage() = default;

QWidget* BrowsePage::makeHead()
{
    using namespace tk::ui;
    m_play->setObjectName(u"playChart"_s);
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_chart) {
            playAll(m_music,
                    {.songs = m_chart->songs, .name = tr("the top songs"), .subject = tr("Top songs")}, this);
        }
    });
    m_country->setObjectName(u"chartCountry"_s);
    m_country->setAccessibleName(tr("Country"));
    styleComboPopup(m_country);
    fitToPanel(m_country);
    const auto fit = [this] { m_country->setFixedWidth(scaled(kCountryWidth)); };
    connect(notifier(), &StyleNotifier::scaleChanged, m_country, fit);
    fit();
    auto* title = new PageHead(tr("Browse"));
    title->addAction(m_play);
    title->addAction(m_country);
    new HeadFold(title);
    auto* head = new QWidget;
    auto* column = new QVBoxLayout(head);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::groups());
    column->addWidget(title);
    column->addWidget(m_tabs);
    return head;
}

void BrowsePage::showTab(Tab tab)
{
    m_tabs->setCurrent(tab);
}

void BrowsePage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    if (!m_age.isValid() || m_age.durationElapsed() > kFresh) {
        m_age.start();
        m_chart.reset();
        m_new.reset();
        m_moods.reset();
        showOpenTab();
    }
}

void BrowsePage::showOpenTab()
{
    const int tab = m_tabs->current();
    const bool songs = tab == TopSongs && m_chart && !m_chart->songs.isEmpty();
    m_play->setVisible(songs);
    m_country->setVisible(tab == TopSongs && m_country->count() > 1);
    if (tab == TopSongs) {
        showBody(m_chart ? makeChart() : waiting(tr("Getting the top songs...")));
        if (!m_chart) {
            askForChart();
        }
    } else if (tab == NewMusic) {
        showBody(m_new ? makeNew() : waiting(tr("Getting new music...")));
        if (!m_new) {
            askForNew();
        }
    } else if (tab == Radio) {
        showBody(makeRadio());
    } else {
        showBody(m_moods ? makeMoods() : waiting(tr("Getting the moods...")));
        if (!m_moods) {
            askForMoods();
        }
    }
}

void BrowsePage::askForChart()
{
    const int asked = ++m_askedChart;
    m_music.catalogue.chart(m_music.settings.chartCountry())
        .then(this, [this, asked](const services::ChartAnswer& answer) {
            if (asked == m_askedChart) {
                onChart(answer);
            }
        });
}

void BrowsePage::onChart(const services::ChartAnswer& answer)
{
    m_chart = answer;
    if (!answer.countries.isEmpty()) {
        fillCountries();
    }
    if (m_tabs->current() == TopSongs) {
        showOpenTab();
    }
}

void BrowsePage::fillCountries()
{
    struct Country
    {
        QString code;
        QString name;
    };
    QList<Country> countries;
    for (const QString& code : std::as_const(m_chart->countries)) {
        if (!isEverywhere(code)) {
            countries.append({.code = code, .name = countryName(code)});
        }
    }
    std::ranges::sort(countries, [](const Country& one, const Country& other) {
        return one.name.localeAwareCompare(other.name) < 0;
    });
    const QSignalBlocker quiet(m_country);
    m_country->clear();
    const QString everywhere = u"ZZ"_s;
    m_country->addItem(countryName(everywhere), everywhere);
    for (const Country& country : std::as_const(countries)) {
        m_country->addItem(country.name, country.code);
    }
    m_country->setCurrentIndex(std::max(0, m_country->findData(m_chart->country)));
}

void BrowsePage::askForNew()
{
    m_music.catalogue.newMusic().then(this, [this](const services::PageAnswer& answer) {
        m_new = answer;
        if (m_tabs->current() == NewMusic) {
            showOpenTab();
        }
    });
}

void BrowsePage::askForMoods()
{
    m_music.catalogue.moods().then(this, [this](const services::PageAnswer& answer) {
        m_moods = answer;
        askForFirstMood();
        if (m_tabs->current() == Moods) {
            showOpenTab();
        }
    });
}

void BrowsePage::askForFirstMood()
{
    if (m_moods->page.shelves.isEmpty() || m_moods->page.shelves.first().cards.isEmpty()) {
        return;
    }
    const core::Card mood = m_moods->page.shelves.first().cards.first();
    m_music.catalogue.open(mood.id).then(this, [this, mood](const services::PageAnswer& answer) {
        for (const core::Shelf& shelf : answer.page.shelves) {
            if (!shelf.cards.isEmpty()) {
                m_firstMood = {.title = mood.title, .cards = shelf.cards};
                break;
            }
        }
        if (m_tabs->current() == Moods && m_moods) {
            showOpenTab();
        }
    });
}

QWidget* BrowsePage::makeChart()
{
    if (m_chart->songs.isEmpty()) {
        return makeFailed(m_music, tr("Could not get the charts"), m_chart->error, [this] {
            m_chart.reset();
            showOpenTab();
        });
    }
    auto* songs = new SongList(m_music, SongList::Look::Ranks);
    songs->setSongs(m_chart->songs);
    connect(songs, &SongList::songClicked, this,
            [this, songs](int index) { m_music.playback.play(songs->songs(), index, tr("the top songs")); });
    return songs;
}

QWidget* BrowsePage::makeNew()
{
    auto* body = new QWidget;
    QVBoxLayout* column = bodyColumn(body);
    for (core::Shelf shelf : std::as_const(m_new->page.shelves)) {
        if (shelf.title.isEmpty() || shelf.cards.isEmpty()) {
            continue;
        }
        shelf.title = shelf.cards.first().kind == Kind::Album ? tr("New albums")
                      : shelf.cards.first().song              ? tr("New songs")
                                                              : shelf.title;
        addInLine(column, new CardShelf(m_music, shelf));
    }
    if (column->count() > 0) {
        return body;
    }
    delete body;
    return makeFailed(m_music, tr("Could not get new music"), m_new->error, [this] {
        m_new.reset();
        showOpenTab();
    });
}

QWidget* BrowsePage::makeMoods()
{
    const QList<core::Shelf>& shelves = m_moods->page.shelves;
    if (shelves.isEmpty()) {
        return makeFailed(m_music, tr("Could not get the moods"), m_moods->error, [this] {
            m_moods.reset();
            showOpenTab();
        });
    }
    auto* body = new QWidget;
    QVBoxLayout* column = bodyColumn(body);
    addInLine(column, makeMoodShelf(m_music, tr("Moods"), shelves.first().cards));
    auto* first = new CardShelf(m_music, m_firstMood);
    first->setAll([this] { m_music.places.open(m_moods->page.shelves.first().cards.first()); });
    addInLine(column, first);
    for (const core::Shelf& shelf : shelves.mid(1)) {
        addInLine(column, makeMoodShelf(m_music, shelf.title, shelf.cards));
    }
    return body;
}

QWidget* BrowsePage::makeRadio()
{
    using namespace tk::ui;
    auto* body = new QWidget;
    auto* all = new QVBoxLayout(body);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(gap::sections());
    auto* column = new QVBoxLayout;
    column->setSpacing(gap::tight());
    all->addLayout(column);
    QList<services::Station> stations = services::stations();
    std::ranges::stable_partition(
        stations, [this](const services::Station& station) { return m_music.library.isLiked(station.id); });
    const services::Player& player = m_music.playback.player();
    for (const services::Station& station : std::as_const(stations)) {
        const core::Song song = station.song();
        auto* row = new ListRow(station.name);
        row->setObjectName(station.id);
        row->setTile(u"radio"_s);
        row->setNote(station.line);
        row->setClickable(true);
        row->addAction(likeButton(m_music, song));
        connect(row, &ListRow::clicked, this, [this, song] { m_music.playback.play(song); });
        const auto show = [row, &player, id = song.id] { row->setSelected(player.song().id == id); };
        connect(&player, &services::Player::songChanged, row, show);
        show();
        column->addWidget(row);
    }
    addInLine(all, radioboxNote());
    return body;
}

void BrowsePage::showBody(QWidget* body)
{
    fadeOver(this, Pace::Quick);
    if (m_body != nullptr) {
        m_body->hide();
        m_body->deleteLater();
    }
    m_body = body;
    m_column->insertWidget(1, body);
}

} // namespace olivia::ui
