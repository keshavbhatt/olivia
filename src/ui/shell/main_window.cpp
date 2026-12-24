#include "ui/shell/main_window.h"

#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/app_mark.h"
#include "ui/shell/info_sheets.h"
#include "ui/shell/player_bar.h"
#include "ui/shell/top_bar.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <array>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr QSize kStartSize(1280, 800);
constexpr QSize kLeastSize(760, 520);

struct PlaceInfo
{
    const char* glyph;
    const char* name;
};

/// In the order of MainWindow::Place.
constexpr std::array<PlaceInfo, MainWindow::kPlaces> kPlaceInfos{{
    {.glyph = "house", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Home")},
    {.glyph = "compass", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Browse")},
    {.glyph = "heart", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Liked")},
    {.glyph = "list-music", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Playlists")},
    {.glyph = "disc-3", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Albums and artists")},
    {.glyph = "download", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Offline")},
    {.glyph = "folder", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Your files")},
    {.glyph = "chart-column", .name = QT_TRANSLATE_NOOP("olivia::ui::MainWindow", "Recap")},
}};

QWidget* emptyPlace(const QString& name)
{
    auto* page = new tk::ui::Page;
    // The top bar already keeps the title off the window's edge.
    QMargins around = page->body()->contentsMargins();
    around.setTop(tk::ui::gap::tight());
    page->body()->setContentsMargins(around);
    page->body()->addWidget(new tk::ui::PageHead(name));
    page->body()->addStretch();
    return page;
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QWidget(parent)
    , m_rail(new tk::ui::Rail(QGuiApplication::applicationDisplayName(), u"headphones"_s))
    , m_pages(new QStackedWidget)
    , m_bar(new PlayerBar)
    , m_info(new InfoSheets(this))
{
    setWindowTitle(QGuiApplication::applicationDisplayName());
    setMinimumSize(kLeastSize);
    resize(kStartSize);
    m_rail->setPicture(appMark());

    for (const PlaceInfo& info : kPlaceInfos) {
        const QString name = tr(info.name);
        m_rail->addPlace(QString::fromLatin1(info.glyph), name);
        m_pages->addWidget(emptyPlace(name));
    }
    m_rail->addStretch();
    connect(m_rail, &tk::ui::Rail::currentChanged, m_pages, &QStackedWidget::setCurrentIndex);

    auto* bar = new TopBar;
    m_info->fillMenu(bar->menu());

    auto* place = new QVBoxLayout;
    place->setSpacing(0);
    place->addWidget(bar);
    place->addWidget(m_pages, 1);
    auto* top = new QHBoxLayout;
    top->setSpacing(0);
    top->addWidget(m_rail);
    top->addLayout(place, 1);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);
    all->addLayout(top, 1);
    all->addWidget(m_bar);

    openPlace(Home);
}

MainWindow::~MainWindow() = default;

void MainWindow::openPlace(int place)
{
    m_rail->setCurrent(place);
}

int MainWindow::place() const
{
    return m_pages->currentIndex();
}

void MainWindow::bringForward()
{
    setWindowState(windowState() & ~Qt::WindowMinimized);
    show();
    raise();
    activateWindow();
}

} // namespace olivia::ui
