#include "ui/pages/search_page.h"

#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/play_button.h"
#include "ui/parts/song_row.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::CatalogueError;

namespace {

constexpr int kBestCover = 132;

} // namespace

SearchPage::SearchPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead({}))
    , m_column(new QVBoxLayout(this))
{
    using namespace tk::ui;
    m_column->setContentsMargins(0, gap::tight(), 0, 0);
    m_column->setSpacing(gap::groups());
    auto* head = new QHBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->addWidget(m_head);
    m_column->addLayout(head);
}

SearchPage::~SearchPage() = default;

void SearchPage::search(const QString& words)
{
    m_words = words;
    m_head->setTitle(tr("\u201c%1\u201d").arg(words));
    showBody(waiting());
    const int asked = ++m_asked;
    m_music.catalogue.searchSongs(words).then(this, [this, asked, words](const services::SongPage& page) {
        if (asked == m_asked) {
            onAnswer(words, page);
        }
    });
}

void SearchPage::onAnswer(const QString& words, const services::SongPage& page)
{
    if (page.error != CatalogueError::None) {
        showBody(failed(page.error));
    } else if (page.songs.isEmpty()) {
        showBody(nothing(words));
    } else {
        m_music.playback.hint(page.songs.first());
        showBody(found(page.songs));
    }
}

void SearchPage::showBody(QWidget* body)
{
    if (m_body != nullptr) {
        m_body->hide();
        m_body->deleteLater();
    }
    m_body = body;
    m_column->addWidget(body, 1);
}

QWidget* SearchPage::waiting() const
{
    auto* page = new QWidget;
    auto* column = new QVBoxLayout(page);
    column->addStretch();
    column->addWidget(tk::ui::busyLine(tr("Searching..."), true));
    column->addStretch();
    return page;
}

QWidget* SearchPage::nothing(const QString& words) const
{
    return new tk::ui::EmptyState(u"search"_s, tr("Nothing found for \u201c%1\u201d").arg(words),
                                  tr("Check the spelling, or try fewer words."));
}

QWidget* SearchPage::failed(CatalogueError error)
{
    auto* page = new tk::ui::EmptyState(u"wifi-off"_s, tr("Could not search"),
                                        error == CatalogueError::Offline
                                            ? tr("The music service did not answer.")
                                            : tr("The music service answered in a way Olivia cannot use."),
                                        tk::ui::EmptyKind::Failed);
    QPushButton* again =
        tk::ui::button(tr("Try again"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"refresh-cw"_s);
    connect(again, &QPushButton::clicked, this, [this] { search(m_words); });
    page->addAction(again);
    return page;
}

QWidget* SearchPage::bestMatch(const core::Song& song)
{
    using namespace tk::ui;
    auto* cover = new Cover(m_music.covers, kBestCover);
    cover->setCover(song.cover);
    auto* title = new ElidedLabel(song.title);
    setRole(title, Role::Title);
    auto* by = new ElidedLabel(tr("Song by %1").arg(song.artistNames()));
    setTone(by, Tone::Muted);
    auto* play = new PlayButton;
    play->setObjectName(u"playBest"_s);
    play->setAccessibleDescription(song.title);
    connect(play, &QAbstractButton::clicked, this, [this, song] { m_music.playback.play(song); });
    auto* corner = new QVBoxLayout(cover);
    corner->setContentsMargins(0, 0, gap::tight(), gap::related());
    corner->addWidget(play, 0, Qt::AlignRight | Qt::AlignBottom);

    auto* words = new QVBoxLayout;
    words->setSpacing(gap::small());
    words->addStretch();
    words->addWidget(label(tr("Best match"), Role::Small, Tone::Muted));
    words->addWidget(title);
    words->addWidget(by);

    auto* best = new QWidget;
    auto* row = new QHBoxLayout(best);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::sections());
    row->addWidget(cover);
    row->addLayout(words, 1);
    return best;
}

QWidget* SearchPage::found(const QList<core::Song>& songs)
{
    using namespace tk::ui;
    auto* page = new QWidget;
    auto* column = new QVBoxLayout(page);
    // The rows reach out by their own padding, so that their covers stand under the headings.
    column->setContentsMargins(pad::page() - gap::related(), 0, 0, pad::page());
    column->setSpacing(gap::items());
    auto* heads = new QVBoxLayout;
    heads->setContentsMargins(gap::related(), 0, 0, 0);
    heads->setSpacing(gap::sections());
    heads->addWidget(bestMatch(songs.first()));
    heads->addWidget(label(tr("Songs"), Role::Heading));
    column->addLayout(heads);

    auto* rows = new QWidget;
    auto* list = new QVBoxLayout(rows);
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(gap::tight());
    services::Playback& playback = m_music.playback;
    for (const core::Song& song : songs) {
        auto* row = new SongRow(m_music.covers, song, SongRow::Look::Wide);
        QToolButton* add = iconButton(u"list-plus"_s, tr("Add to the queue"), {}, Kind::Flat, Size::Small);
        connect(add, &QToolButton::clicked, this, [this, song] {
            m_music.playback.playLast(song);
            showToast(window(), tr("%1 is in your queue").arg(song.title));
        });
        row->addAction(add);
        const auto mark = [this, row] {
            row->setCurrent(m_music.playback.player().song().id == row->song().id);
        };
        connect(&playback.player(), &services::Player::songChanged, row, mark);
        mark();
        connect(row, &SongRow::clicked, this, [this, song] { m_music.playback.play(song); });
        connect(row, &SongRow::hinted, this, [this, song] { m_music.playback.hint(song); });
        list->addWidget(row);
    }
    column->addWidget(rows);
    column->addStretch();

    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(page);
    keepRightMargin(area, column, [] { return pad::page() - gap::related(); });
    return area;
}

} // namespace olivia::ui
