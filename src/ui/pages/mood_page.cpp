#include "ui/pages/mood_page.h"

#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/failed.h"
#include "ui/parts/motion.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/shelf.h"

#include <QScrollArea>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

MoodPage::MoodPage(const Music& music, const core::Card& mood, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_mood(mood)
    , m_column(nullptr)
{
    setObjectName(u"moodPage"_s);
    auto* page = new QWidget;
    m_column = pageColumn(page);
    addInLine(m_column, new tk::ui::PageHead(mood.title));
    m_column->addStretch();
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, tk::ui::gap::tight(), 0, 0);
    all->addWidget(scrolled(page, m_column));
    load();
}

MoodPage::~MoodPage() = default;

void MoodPage::load()
{
    showBody(tk::ui::busyLine(tr("Getting the playlists..."), true));
    m_music.catalogue.open(m_mood.id).then(this,
                                           [this](const services::PageAnswer& answer) { onAnswer(answer); });
}

void MoodPage::onAnswer(const services::PageAnswer& answer)
{
    if (answer.error != services::CatalogueError::None || answer.page.shelves.isEmpty()) {
        showBody(makeFailed(m_music, tr("Could not open this page"), answer.error, [this] { load(); }));
        return;
    }
    auto* body = new QWidget;
    auto* column = new QVBoxLayout(body);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::sections());
    for (const core::Shelf& shelf : answer.page.shelves) {
        if (!shelf.cards.isEmpty()) {
            addInLine(column, new CardShelf(m_music, shelf));
        }
    }
    showBody(body);
}

void MoodPage::showBody(QWidget* body)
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
