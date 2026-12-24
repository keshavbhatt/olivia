#include "ui/pages/liked_page.h"

#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/lists.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_row.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QStackedLayout>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

LikedPage::LikedPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead(tr("Liked songs")))
    , m_play(tk::ui::button(tr("Play"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"play-solid"_s))
    , m_shuffle(tk::ui::button(tr("Shuffle"), tk::ui::Kind::Default, tk::ui::Size::Default, u"shuffle"_s))
    , m_list(new tk::ui::LongList([this](int index) { return makeRow(index); }))
    , m_body(new QStackedLayout)
{
    using namespace tk::ui;
    setObjectName(u"likedPage"_s);
    m_play->setObjectName(u"playLiked"_s);
    m_head->addAction(m_play);
    m_head->addAction(m_shuffle);
    connect(m_play, &QPushButton::clicked, this, &LikedPage::onPlay);
    connect(m_shuffle, &QPushButton::clicked, this, [this] {
        m_music.playback.setShuffled(true);
        m_music.playback.play(m_songs, QRandomGenerator::global()->bounded(m_songs.size()));
    });

    m_body->addWidget(makeNone());
    m_body->addWidget(makeList());
    auto* head = new QHBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->addWidget(m_head);
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    column->addLayout(head);
    column->addLayout(m_body, 1);

    connect(&music.library, &services::Library::likedChanged, this, [this] {
        m_stale = true;
        if (isVisible()) {
            refresh();
        }
    });
    connect(&music.playback.player(), &services::Player::stateChanged, this, &LikedPage::showPlaying);
    connect(&music.playback.player(), &services::Player::songChanged, this, &LikedPage::showPlaying);
    refresh();
}

LikedPage::~LikedPage() = default;

QWidget* LikedPage::makeNone()
{
    auto* none = new tk::ui::EmptyState(u"heart"_s, tr("No liked songs yet"),
                                        tr("Press the heart on any song to find it here again."));
    QPushButton* find = tk::ui::button(tr("Find something to like"), tk::ui::Kind::Default,
                                       tk::ui::Size::Default, u"search"_s);
    connect(find, &QPushButton::clicked, this, &LikedPage::findMusicRequested);
    none->addAction(find);
    return scrolled(none);
}

QWidget* LikedPage::makeList()
{
    using namespace tk::ui;
    auto* page = new QWidget;
    auto* column = new QVBoxLayout(page);
    column->setContentsMargins(pad::page() - gap::related(), 0, 0, pad::page());
    column->addWidget(m_list);
    column->addStretch();
    return scrolled(page, column);
}

QWidget* LikedPage::makeRow(int index)
{
    const core::Song song = m_songs.at(index);
    auto* row = new SongRow(m_music.covers, song, SongRow::Look::Wide);
    row->addAction(likeButton(m_music, song));
    row->addAction(moreButton(m_music, song));
    row->setCurrent(m_music.playback.player().song().id == song.id);
    connect(row, &SongRow::clicked, this, [this, index] { m_music.playback.play(m_songs, index); });
    connect(row, &SongRow::hinted, this, [this, song] { m_music.playback.hint(song); });
    return row;
}

void LikedPage::showEvent(QShowEvent* event)
{
    if (m_stale) {
        refresh();
    }
    QWidget::showEvent(event);
}

void LikedPage::refresh()
{
    m_stale = false;
    m_songs = m_music.library.liked();
    std::chrono::minutes all{0};
    std::chrono::seconds length{0};
    for (const core::Song& song : std::as_const(m_songs)) {
        length += song.length;
    }
    all = std::chrono::duration_cast<std::chrono::minutes>(length);
    const int count = static_cast<int>(m_songs.size());
    const int hours = static_cast<int>(all.count() / 60);
    const QString time = hours > 0 ? tr("%n hour(s)", nullptr, hours)
                                   : tr("%n minute(s)", nullptr, static_cast<int>(all.count()));
    m_head->setSubtitle(count > 0 ? tr("%n song(s)", nullptr, count) + u", "_s + time : QString());
    m_play->setVisible(count > 0);
    m_shuffle->setVisible(count > 1);
    m_body->setCurrentIndex(count > 0 ? 1 : 0);
    m_list->setCount(count);
    showPlaying();
}

void LikedPage::showPlaying()
{
    const services::Player& player = m_music.playback.player();
    const bool plays = player.isGoing() && m_music.library.isLiked(player.song().id);
    tk::ui::setButtonIcon(m_play, plays ? u"pause-solid"_s : u"play-solid"_s);
    m_play->setText(plays ? tr("Pause") : tr("Play"));
    for (int index = 0; index < m_list->count(); ++index) {
        if (auto* row = qobject_cast<SongRow*>(m_list->row(index))) {
            row->setCurrent(row->song().id == player.song().id);
        }
    }
}

void LikedPage::onPlay()
{
    services::Player& player = m_music.playback.player();
    if (m_music.library.isLiked(player.song().id)) {
        player.toggle();
    } else {
        m_music.playback.play(m_songs, 0);
    }
}

} // namespace olivia::ui
