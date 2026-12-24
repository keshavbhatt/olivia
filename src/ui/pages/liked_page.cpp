#include "ui/pages/liked_page.h"

#include "services/library/library.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/play_actions.h"
#include "ui/parts/scrolled.h"
#include "ui/parts/song_list.h"
#include "ui/parts/time_text.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedLayout>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

LikedPage::LikedPage(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(new tk::ui::PageHead(tr("Liked songs")))
    , m_play(tk::ui::button(tr("Play"), tk::ui::Kind::Primary, tk::ui::Size::Default, u"play-solid"_s))
    , m_shuffle(tk::ui::button(tr("Shuffle"), tk::ui::Kind::Default, tk::ui::Size::Default, u"shuffle"_s))
    , m_keep(new KeepOffline(music, tr("your liked songs"), this))
    , m_list(new SongList(music))
    , m_body(new QStackedLayout)
{
    using namespace tk::ui;
    setObjectName(u"likedPage"_s);
    m_play->setObjectName(u"playLiked"_s);
    m_head->addAction(m_play);
    m_head->addAction(m_shuffle);
    m_head->addAction(m_keep->button());
    connect(m_play, &QPushButton::clicked, this, &LikedPage::onPlay);
    connect(m_shuffle, &QPushButton::clicked, this, [this] { shuffleAll(m_music, all(), this); });
    connect(m_list, &SongList::songClicked, this,
            [this](int index) { m_music.playback.play(m_list->songs(), index, tr("Liked songs")); });

    auto* head = new QVBoxLayout;
    head->setContentsMargins(pad::page(), 0, pad::page(), 0);
    head->setSpacing(gap::groups());
    head->addWidget(m_head);
    head->addWidget(m_keep->progress());
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, gap::tight(), 0, 0);
    column->setSpacing(gap::groups());
    column->addLayout(head);
    column->addLayout(m_body, 1);
    m_body->addWidget(makeNone());
    m_body->addWidget(makeList());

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

Playlist LikedPage::all() const
{
    return {.songs = m_list->songs(), .name = tr("Liked songs"), .subject = tr("Liked songs")};
}

QWidget* LikedPage::makeNone()
{
    auto* none = new tk::ui::EmptyState(
        u"heart"_s, tr("No liked songs yet"),
        tr("Press the heart on any song. Olivia also learns from it what to play next."));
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
    m_list->setSongs(m_music.library.liked());
    const qsizetype count = m_list->songs().size();
    m_head->setSubtitle(count > 0 ? songsInWords(m_list->songs()) : QString());
    m_keep->setSongs(m_list->songs(), tr("your liked songs"));
    m_play->setVisible(count > 0);
    m_shuffle->setVisible(count > 1);
    m_body->setCurrentIndex(count > 0 ? 1 : 0);
    showPlaying();
}

void LikedPage::showPlaying()
{
    const services::Player& player = m_music.playback.player();
    const bool plays = player.isGoing() && m_music.library.isLiked(player.song().id);
    tk::ui::setButtonIcon(m_play, plays ? u"pause-solid"_s : u"play-solid"_s);
    m_play->setText(plays ? tr("Pause") : tr("Play"));
}

void LikedPage::onPlay()
{
    services::Player& player = m_music.playback.player();
    if (m_music.library.isLiked(player.song().id)) {
        player.toggle();
    } else {
        playAll(m_music, all(), this);
    }
}

} // namespace olivia::ui
