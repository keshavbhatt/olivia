#include "ui/small/small_body.h"

#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/lyrics_line.h"
#include "ui/parts/seek_row.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_state.h"
#include "ui/parts/transport.h"
#include "ui/parts/visualizer_view.h"
#include "ui/parts/volume_line.h"
#include "ui/shell/queue_column.h"
#include "ui/small/small_menu.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Player;

namespace {

// In px at the base text size.
constexpr int kWidth = 384;
constexpr int kSide = 14;
constexpr int kTop = 8;
constexpr int kGap = 10;
constexpr int kArt = 76;
constexpr int kView = 92;
constexpr int kVolume = 100;
constexpr int kUpNext = 318;
constexpr int kBars = 48;

/// Keeps its room in the layout while it is hidden.
void keepRoom(QWidget* part)
{
    QSizePolicy policy = part->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    part->setSizePolicy(policy);
}

QWidget* room(int height)
{
    auto* empty = new QWidget;
    empty->setAttribute(Qt::WA_TransparentForMouseEvents);
    empty->setFixedHeight(height);
    return empty;
}

QToolButton* small(const QString& icon, const QString& tip, const QKeySequence& key = {})
{
    return tk::ui::iconButton(icon, tip, key, tk::ui::Kind::Flat, tk::ui::Size::Small);
}

} // namespace

SmallBody::SmallBody(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_head(nullptr)
    , m_upNext(small(u"list-music"_s, tr("Up next")))
    , m_lyrics(small(u"mic-vocal"_s, tr("Lyrics line")))
    , m_pin(small(u"pin"_s, tr("Stay on top of other windows")))
    , m_cover(new Cover(music.covers, kArt))
    , m_tile(new tk::ui::IconTile(u"music"_s, kArt))
    , m_title(new tk::ui::ElidedLabel)
    , m_line(new tk::ui::ElidedLabel)
    , m_heart(tk::ui::iconButton(u"heart"_s, tr("Like")))
    , m_like(new LikeButton(music, {}, m_heart))
    , m_viewRoom(room(tk::ui::scaled(kView)))
    , m_view(new VisualizerView(music.playback.player().visualizer(), music.settings, kBars, this))
    , m_wordsRoom(nullptr)
    , m_words(new LyricsLine(music, this))
    , m_controls(nullptr)
    , m_empty(new QWidget)
    , m_next(new QWidget)
{
    using tk::ui::scaled;
    setFixedWidth(scaled(kWidth));
    m_head = makeHead();
    m_controls = makeControls();
    m_wordsRoom = room(m_words->sizeHint().height());
    makeNext();

    QPushButton* open = tk::ui::button(tr("Open the full window"), tk::ui::Kind::Default, tk::ui::Size::Small,
                                       u"maximize-2"_s);
    connect(open, &QPushButton::clicked, this, &SmallBody::fullWindowAsked);
    auto* middle = new QHBoxLayout(m_empty);
    middle->setContentsMargins(0, 0, 0, 0);
    middle->addWidget(open, 0, Qt::AlignCenter);

    auto* column = new QVBoxLayout(this);
    column->setSpacing(scaled(kGap));
    column->addWidget(m_head);
    column->addWidget(makeSong());
    column->addWidget(m_viewRoom);
    column->addWidget(m_wordsRoom);
    column->addWidget(m_controls);
    column->addWidget(m_empty);
    column->addWidget(m_next);
    for (QWidget* part : {m_head, static_cast<QWidget*>(m_heart), m_controls}) {
        keepRoom(part);
    }

    const services::Playback& playback = music.playback;
    connect(&playback.player(), &Player::stateChanged, this, &SmallBody::refresh);
    connect(&playback.player(), &Player::songChanged, this, &SmallBody::refresh);
    connect(&playback, &services::Playback::queueChanged, this, &SmallBody::refresh);
    connect(&playback, &services::Playback::secondsToNextChanged, this, &SmallBody::refresh);
    for (QWidget* over : {static_cast<QWidget*>(m_view), static_cast<QWidget*>(m_words)}) {
        over->setProperty("floating", true);
    }
    follow();
}

SmallBody::~SmallBody() = default;

void SmallBody::makeNext()
{
    using tk::ui::scaled;
    auto* line = new QHBoxLayout;
    line->setContentsMargins(tk::ui::gap::related(), 0, scaled(kSide), 0);
    line->addWidget(tk::ui::hairline());
    auto* queue = new QueueColumn(m_music, QueueColumn::Place::Small);
    queue->setObjectName(u"smallQueue"_s);
    queue->setFixedHeight(scaled(kUpNext));
    auto* column = new QVBoxLayout(m_next);
    // The rows light up a little wider than the parts above them.
    column->setContentsMargins(scaled(kSide) - tk::ui::gap::related(), 0, 0, 0);
    column->setSpacing(scaled(kGap));
    column->addLayout(line);
    column->addWidget(queue);
}

QWidget* SmallBody::makeHead()
{
    using Small = core::Settings::SmallPlayer;
    const auto flips = [this](QToolButton* button, bool Small::* flag) {
        connect(button, &QToolButton::clicked, this, [this, flag] {
            Small now = m_music.settings.smallPlayer();
            now.*flag = !(now.*flag);
            m_music.settings.setSmallPlayer(now);
        });
    };
    flips(m_upNext, &Small::upNext);
    flips(m_lyrics, &Small::lyrics);
    flips(m_pin, &Small::onTop);
    m_upNext->setObjectName(u"smallUpNext"_s);
    m_lyrics->setObjectName(u"smallLyrics"_s);
    m_pin->setObjectName(u"smallPin"_s);
    QToolButton* more = small(u"ellipsis"_s, tr("More: see-through, slim, visualizer"));
    more->setObjectName(u"smallMore"_s);
    connect(more, &QToolButton::clicked, this, [this, more] { openSmallMenu(m_music.settings, more); });
    QToolButton* full =
        small(u"maximize-2"_s, tr("Back to the full window"), QKeySequence(Qt::CTRL | Qt::Key_M));
    full->setObjectName(u"backToFull"_s);
    connect(full, &QToolButton::clicked, this, &SmallBody::fullWindowAsked);
    QToolButton* close = small(u"x"_s, tr("Close, the music goes on"));
    close->setObjectName(u"closeSmall"_s);
    connect(close, &QToolButton::clicked, this, &SmallBody::closeAsked);

    auto* head = new QWidget;
    auto* row = new QHBoxLayout(head);
    row->setContentsMargins(tk::ui::scaled(kSide), 0, tk::ui::scaled(kTop), 0);
    row->setSpacing(tk::ui::gap::tight());
    row->addWidget(
        tk::ui::label(QGuiApplication::applicationDisplayName(), tk::ui::Role::Small, tk::ui::Tone::Muted),
        1);
    for (QToolButton* button : {m_upNext, m_lyrics, m_pin, more, full, close}) {
        row->addWidget(button);
    }
    m_pin->setVisible(canStayOnTop());
    return head;
}

QWidget* SmallBody::makeSong()
{
    using namespace tk::ui;
    setRole(m_title, Role::BodyStrong);
    setRole(m_line, Role::Small);
    m_line->setObjectName(u"smallLine"_s);
    auto* words = new QVBoxLayout;
    words->setSpacing(gap::tight());
    words->addStretch();
    words->addWidget(m_title);
    words->addWidget(m_line);
    words->addStretch();
    auto* song = new QWidget;
    auto* row = new QHBoxLayout(song);
    row->setContentsMargins(scaled(kSide), 0, scaled(kSide), 0);
    row->setSpacing(gap::items());
    row->addWidget(m_cover);
    row->addWidget(m_tile);
    row->addLayout(words, 1);
    row->addWidget(m_heart);
    return song;
}

QWidget* SmallBody::makeControls()
{
    Player& player = m_music.playback.player();
    auto* transport = new Transport(m_music.playback);
    transport->setLook(Transport::Look::Small);
    auto* volume = new VolumeLine(player, m_music.settings);
    volume->setFixedWidth(tk::ui::scaled(kVolume));
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(0);
    buttons->addWidget(transport, 1);
    buttons->addWidget(volume);
    auto* controls = new QWidget;
    auto* column = new QVBoxLayout(controls);
    column->setContentsMargins(tk::ui::scaled(kSide), 0, tk::ui::scaled(kSide), 0);
    column->setSpacing(tk::ui::scaled(kGap));
    auto* seek = new SeekRow(player);
    // The window keeps its size with a station too.
    keepRoom(seek);
    column->addWidget(seek);
    column->addLayout(buttons);
    return controls;
}

void SmallBody::setEngineReady(bool ready)
{
    m_engineReady = ready;
    refresh();
}

bool SmallBody::canRest() const
{
    const Player& player = m_music.playback.player();
    return !player.song().id.isEmpty() && player.state() != Player::State::Failed &&
           player.state() != Player::State::Stopped && !player.wantsPause() &&
           m_music.settings.smallPlayer().look != core::Settings::Visualizer::Off;
}

void SmallBody::toggleLike()
{
    if (!m_music.playback.player().song().id.isEmpty()) {
        m_like->toggleLike();
    }
}

void SmallBody::follow()
{
    using tk::ui::Tone;
    const core::Settings::SmallPlayer now = m_music.settings.smallPlayer();
    const auto light = [](QToolButton* button, const QString& icon, bool on) {
        tk::ui::setButtonIcon(button, icon, on ? Tone::Accent : Tone::Muted);
    };
    light(m_upNext, u"list-music"_s, now.upNext);
    light(m_lyrics, u"mic-vocal"_s, now.lyrics);
    light(m_pin, u"pin"_s, now.onTop);
    m_view->setFixed(now.look);
    refresh();
}

void SmallBody::setResting(bool resting)
{
    if (resting != m_resting) {
        m_resting = resting;
        refresh();
    }
}

void SmallBody::refresh()
{
    const core::Settings::SmallPlayer now = m_music.settings.smallPlayer();
    const core::Song& song = m_music.playback.player().song();
    const bool some = !song.id.isEmpty();
    m_cover->setSong(song);
    m_cover->setVisible(some);
    m_tile->setVisible(!some);
    m_like->setSong(song);
    m_title->setText(some ? song.title : tr("Nothing is playing"));
    const SongState state =
        some ? songState(m_music.playback, m_engineReady)
             : SongState{.words = tr("Search in the full window"), .tone = tk::ui::Tone::Muted};
    m_line->setText(state.words);
    tk::ui::setTone(m_line, state.tone);
    m_head->setVisible(!m_resting);
    m_heart->setVisible(some && !m_resting);
    // Its room is that of the button for the full window while there is no song.
    m_controls->setVisible(some && !m_resting);
    QSizePolicy policy = m_controls->sizePolicy();
    policy.setRetainSizeWhenHidden(some);
    m_controls->setSizePolicy(policy);
    m_empty->setFixedHeight(m_controls->sizeHint().height());
    m_empty->setVisible(!some);
    const bool draws = now.look != core::Settings::Visualizer::Off;
    m_viewRoom->setVisible(draws);
    m_view->setVisible(some && draws);
    m_wordsRoom->setVisible(some && now.lyrics);
    m_words->setVisible(some && now.lyrics && !core::isRadio(song.id));
    m_lyrics->setVisible(!core::isRadio(song.id));
    m_next->setVisible(some && now.upNext);
    const int foot = m_next->isHidden() ? tk::ui::scaled(kSide) : 0;
    layout()->setContentsMargins(0, tk::ui::scaled(kTop), 0, foot);
    updateGeometry();
    layout()->activate();
    place();
}

void SmallBody::place()
{
    const int foot = m_controls->geometry().bottom();
    const QRect room = m_viewRoom->geometry();
    const int side = tk::ui::scaled(kSide);
    QRect words = m_wordsRoom->geometry().adjusted(side, 0, -side, 0);
    int viewEnd = room.bottom();
    if (m_resting) {
        words.moveBottom(foot);
        viewEnd = m_words->isHidden() ? foot : words.top() - tk::ui::scaled(kGap);
    }
    m_words->setGeometry(words);
    m_view->setGeometry(0, room.top(), width(), viewEnd - room.top() + 1);
}

void SmallBody::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    place();
}

} // namespace olivia::ui
