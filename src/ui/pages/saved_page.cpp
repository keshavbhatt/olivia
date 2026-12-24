#include "ui/pages/saved_page.h"

#include "services/library/library.h"
#include "tk/ui/choices.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/card_grid.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QScrollArea>
#include <QStackedLayout>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

enum Body
{
    Cards,
    NoAlbums,
    NoArtists,
};

} // namespace

SavedPage::SavedPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_kinds(new tk::ui::SegmentBox({tr("Albums"), tr("Artists")}, 0))
    , m_grid(new CardGrid(music, {}, CardGrid::Rows::All))
    , m_body(new QStackedLayout)
{
    using namespace tk::ui;
    auto* page = new QWidget;
    auto* cards = pageColumn(page);
    addInLine(cards, m_grid);
    cards->addStretch();
    m_body->addWidget(scrolled(page, cards));
    m_body->addWidget(makeNone(u"disc-3"_s, tr("No albums yet"),
                               tr("Press the heart on the page of an album to find it here again.")));
    m_body->addWidget(makeNone(u"user"_s, tr("No artists yet"),
                               tr("Press the heart on the page of an artist to find them here again.")));

    auto* head = new QVBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->setSpacing(gap::groups());
    head->addWidget(new PageHead(tr("Albums and artists")));
    head->addWidget(m_kinds, 0, Qt::AlignLeading);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    column->addLayout(head);
    column->addLayout(m_body, 1);

    connect(m_kinds->group(), &QButtonGroup::idToggled, this, [this](int /*id*/, bool on) {
        if (on) {
            refresh();
        }
    });
    connect(&music.library, &services::Library::likedPageChanged, this, &SavedPage::refresh);
    refresh();
}

SavedPage::~SavedPage() = default;

QWidget* SavedPage::makeNone(const QString& icon, const QString& title, const QString& text)
{
    return scrolled(new tk::ui::EmptyState(icon, title, text));
}

void SavedPage::refresh()
{
    const bool artists = m_kinds->current() == 1;
    const QList<core::Card> cards =
        m_music.library.likedPages(artists ? core::Kind::Artist : core::Kind::Album);
    m_grid->setCards(cards);
    m_body->setCurrentIndex(!cards.isEmpty() ? Cards : (artists ? NoArtists : NoAlbums));
}

} // namespace olivia::ui
