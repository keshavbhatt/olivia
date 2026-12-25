#include "ui/shell/player_bar.h"

#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/parts/cover.h"
#include "ui/parts/seek_row.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_state.h"
#include "ui/parts/transport.h"
#include "ui/shell/equalizer_menu.h"
#include "ui/shell/sleep_menu.h"
#include "ui/shell/volume_menu.h"

#include <QHBoxLayout>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Player;

namespace {

constexpr int kHeight = 88;
constexpr int kArt = 56;
constexpr int kLeastMiddle = 180;
constexpr int kMostMiddle = 440;
constexpr double kMiddleShare = 0.34;
/// The least room the title gets before a part beside it gives way.
constexpr int kLeastWords = 88;

} // namespace

PlayerBar::PlayerBar(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_cover(new Cover(music.covers, kArt))
    , m_tile(new tk::ui::IconTile(u"music"_s, kArt))
    , m_title(new tk::ui::ElidedLabel)
    , m_line(new tk::ui::ElidedLabel)
    , m_skip(tk::ui::button(tr("Skip"), tk::ui::Kind::Default, tk::ui::Size::Small))
    , m_heart(tk::ui::iconButton(u"heart"_s, tr("Like")))
    , m_like(new LikeButton(music, {}, m_heart))
    , m_more(tk::ui::iconButton(u"ellipsis"_s, tr("More for this song")))
    , m_middle(nullptr)
    , m_sleep(new SleepButton(music.playback.sleepTimer()))
    , m_lyrics(tk::ui::iconButton(u"mic-vocal"_s, tr("Lyrics")))
    , m_queue(tk::ui::iconButton(u"list-music"_s, tr("Queue"), QKeySequence(Qt::CTRL | Qt::Key_U)))
    , m_equalizer(new EqualizerMenu(music.playback.player(), music.settings, this))
    , m_volume(new VolumeMenu(music.playback.player(), music.settings, this))
    , m_small(tk::ui::iconButton(u"picture-in-picture-2"_s, tr("Small player"),
                                 QKeySequence(Qt::CTRL | Qt::Key_M)))
    , m_now(tk::ui::iconButton(u"chevron-up"_s, tr("Now playing"), QKeySequence(Qt::CTRL | Qt::Key_L)))
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_middle = makeMiddle();
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(tk::ui::pad::card(), 0, tk::ui::pad::card(), 0);
    row->setSpacing(tk::ui::gap::groups());
    row->addWidget(makeWho(), 1);
    row->addWidget(m_middle);
    row->addWidget(makeEnd(), 1);

    services::Playback& playback = music.playback;
    Player& player = playback.player();
    connect(&player, &Player::stateChanged, this, &PlayerBar::onState);
    connect(&player, &Player::songChanged, this, &PlayerBar::onState);
    connect(&playback, &services::Playback::queueChanged, this, &PlayerBar::onState);
    connect(&playback, &services::Playback::secondsToNextChanged, this, &PlayerBar::onState);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &PlayerBar::arrange);
    connect(m_sleep, &SleepButton::turned, this, &PlayerBar::arrange);
    connect(m_equalizer, &EqualizerMenu::turned, this, &PlayerBar::arrange);
    auto* key = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_E), this);
    connect(key, &QShortcut::activated, this, &PlayerBar::openEqualizer);
    onState();
}

PlayerBar::~PlayerBar() = default;

QWidget* PlayerBar::makeWho()
{
    using namespace tk::ui;
    setRole(m_title, Role::BodyStrong);
    setRole(m_line, Role::Small);
    m_line->setObjectName(u"playerLine"_s);
    m_words = new QWidget;
    auto* words = new QVBoxLayout(m_words);
    words->setContentsMargins(0, 0, 0, 0);
    words->setSpacing(gap::tight());
    words->addStretch();
    words->addWidget(m_title);
    words->addWidget(m_line);
    words->addStretch();

    auto* who = new QWidget;
    who->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* row = new QHBoxLayout(who);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::items());
    row->addWidget(m_cover);
    row->addWidget(m_tile);
    row->addWidget(m_words, 1);
    row->addWidget(m_skip);
    auto* actions = new QHBoxLayout;
    actions->setSpacing(0);
    actions->addWidget(m_heart);
    actions->addWidget(m_more);
    row->addLayout(actions);
    row->addStretch();
    connect(m_more, &QToolButton::clicked, this, [this] {
        openSongMenu(m_music, m_music.playback.player().song(), m_more, {},
                     [this](QMenu* menu) { addHidden(menu); });
    });
    connect(m_skip, &QPushButton::clicked, &m_music.playback, &services::Playback::next);
    return who;
}

QWidget* PlayerBar::makeMiddle()
{
    using namespace tk::ui;
    auto* middle = new QWidget;
    auto* column = new QVBoxLayout(middle);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::tight());
    column->addStretch();
    column->addWidget(new Transport(m_music.playback));
    column->addWidget(new SeekRow(m_music.playback.player()));
    column->addStretch();
    return middle;
}

QWidget* PlayerBar::makeEnd()
{
    connect(m_equalizer->opener(), &QToolButton::clicked, this, &PlayerBar::openEqualizer);
    m_more->setObjectName(u"moreForSong"_s);
    m_queue->setObjectName(u"queueButton"_s);
    connect(m_queue, &QToolButton::clicked, this, &PlayerBar::queueClicked);
    m_lyrics->setObjectName(u"lyricsButton"_s);
    connect(m_lyrics, &QToolButton::clicked, this, &PlayerBar::lyricsClicked);
    m_small->setObjectName(u"smallPlayerButton"_s);
    connect(m_small, &QToolButton::clicked, this, &PlayerBar::smallPlayerClicked);
    m_now->setObjectName(u"nowPlayingButton"_s);
    connect(m_now, &QToolButton::clicked, this, &PlayerBar::nowPlayingClicked);
    m_cover->setClickable(tr("Open Now playing"));
    connect(m_cover, &Cover::clicked, this, &PlayerBar::nowPlayingClicked);
    auto* end = new QWidget;
    end->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* row = new QHBoxLayout(end);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(tk::ui::gap::tight());
    row->addStretch();
    row->addWidget(m_sleep);
    row->addWidget(m_lyrics);
    row->addWidget(m_queue);
    row->addWidget(m_equalizer->opener());
    row->addWidget(m_volume->opener());
    row->addWidget(m_small);
    row->addWidget(m_now);
    return end;
}

void PlayerBar::setNowPlaying(bool open, bool lyrics)
{
    using namespace tk::ui;
    m_nowOpen = open;
    const QKeySequence key(Qt::CTRL | Qt::Key_L);
    setButtonIcon(m_now, open ? u"chevron-down"_s : u"chevron-up"_s);
    m_now->setToolTip(tipWithKey(open ? tr("Close Now playing") : tr("Now playing"), key));
    m_now->setAccessibleName(open ? tr("Close Now playing") : tr("Now playing"));
    setButtonIcon(m_lyrics, u"mic-vocal"_s, open && lyrics ? Tone::Accent : Tone::Muted);
    arrange();
}

void PlayerBar::toggleLike()
{
    if (!m_music.playback.player().song().id.isEmpty()) {
        m_like->toggleLike();
    }
}

QSize PlayerBar::sizeHint() const
{
    return {QWidget::sizeHint().width(), tk::ui::scaled(kHeight)};
}

void PlayerBar::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

void PlayerBar::arrange()
{
    using namespace tk::ui;
    const int middle =
        std::max(m_middle->minimumSizeHint().width(), std::clamp(static_cast<int>(width() * kMiddleShare),
                                                                 scaled(kLeastMiddle), scaled(kMostMiddle)));
    m_middle->setFixedWidth(middle);
    fitWords();

    // In a narrow bar the heart gives way first, as the song's menu has it too, then the cover.
    const bool some = !m_music.playback.player().song().id.isEmpty();
    const bool fails = m_music.playback.secondsToNext() > 0;
    int room = (width() - middle) / 2 - pad::card() - gap::groups() - scaled(kLeastWords);
    if (some) {
        room -= m_more->sizeHint().width() + gap::items();
    }
    if (fails) {
        room -= m_skip->sizeHint().width() + gap::items();
    }
    const int cover = m_nowOpen ? 0 : scaled(kArt) + gap::items();
    m_heart->setVisible(some && !fails && room >= cover + m_heart->sizeHint().width());
    m_cover->setVisible(some && !m_nowOpen && room >= cover);
    arrangeEnd((width() - middle) / 2 - pad::card() - gap::groups());
}

void PlayerBar::arrangeEnd(int room)
{
    const bool some = !m_music.playback.player().song().id.isEmpty();
    const int one = m_queue->sizeHint().width() + tk::ui::gap::tight();
    // The queue, the volume, the small player and Now playing are always there; what is at work
    // stays in sight.
    const bool sleeps = m_sleep->isRunning();
    room -= 4 * one;
    if (sleeps) {
        room -= m_sleep->sizeHint().width() + tk::ui::gap::tight();
    }
    if (m_equalizer->isOn()) {
        room -= one;
    }
    const auto fits = [&room, one] {
        room -= one;
        return room >= 0;
    };
    m_lyrics->setVisible(some && !m_music.playback.player().isLive() && fits());
    m_sleep->setVisible(some && (sleeps || fits()));
    m_equalizer->opener()->setVisible(some && (m_equalizer->isOn() || fits()));
}

void PlayerBar::addHidden(QMenu* menu)
{
    using tk::ui::addMenuItem;
    const bool noLyrics = m_lyrics->isHidden() && !m_music.playback.player().isLive();
    if (!noLyrics && !m_sleep->isHidden() && !m_equalizer->opener()->isHidden()) {
        return;
    }
    menu->addSeparator();
    if (noLyrics) {
        connect(addMenuItem(menu, u"mic-vocal"_s, tr("Lyrics")), &QAction::triggered, this,
                &PlayerBar::lyricsClicked);
    }
    if (m_sleep->isHidden()) {
        connect(addMenuItem(menu, u"timer"_s, tr("Sleep timer...")), &QAction::triggered, this,
                [this] { m_sleep->openMenu(m_more); });
    }
    if (m_equalizer->opener()->isHidden()) {
        connect(addMenuItem(menu, u"sliders-vertical"_s, tr("Equalizer"), QKeySequence(Qt::CTRL | Qt::Key_E)),
                &QAction::triggered, this, &PlayerBar::openEqualizer);
    }
}

void PlayerBar::openEqualizer()
{
    if (m_music.playback.player().song().id.isEmpty()) {
        return;
    }
    if (m_equalizer->opener()->isHidden()) {
        tk::ui::popOver(m_equalizer, m_more, Qt::AlignLeft);
    } else {
        tk::ui::popOver(m_equalizer, m_equalizer->opener());
    }
}

void PlayerBar::setEngineReady(bool ready)
{
    m_engineReady = ready;
    onState();
}

void PlayerBar::setQueueShown(bool shown)
{
    tk::ui::setButtonIcon(m_queue, u"list-music"_s, shown ? tk::ui::Tone::Accent : tk::ui::Tone::Muted);
}

void PlayerBar::onState()
{
    const services::Playback& playback = m_music.playback;
    const Player& player = playback.player();
    const core::Song& song = player.song();
    const bool some = !song.id.isEmpty();
    m_tile->setVisible(!some);
    m_middle->setVisible(some);
    m_queue->setVisible(some);
    m_now->setVisible(some);
    m_cover->setSong(song);
    m_title->setText(some ? song.title : tr("Nothing is playing"));

    const bool fails = playback.secondsToNext() > 0;
    m_skip->setVisible(fails);
    m_more->setVisible(some);
    m_like->setSong(song);
    showLine();
    arrange();
}

void PlayerBar::fitWords()
{
    // As wide as they are, so that the buttons follow them; the rest of the room stays empty.
    m_words->setMaximumWidth(std::max(m_title->sizeHint().width(), m_line->sizeHint().width()));
}

void PlayerBar::showLine()
{
    const bool some = !m_music.playback.player().song().id.isEmpty();
    const SongState state = some ? songState(m_music.playback, m_engineReady)
                                 : SongState{.words = tr("Click a song. Olivia goes on from there."),
                                             .tone = tk::ui::Tone::Muted};
    m_line->setText(state.words);
    tk::ui::setTone(m_line, state.tone);
    fitWords();
}

bool PlayerBar::isEmptyAt(QPoint at) const
{
    // A button that is off lets the press through, and beside the line of the song one may miss it.
    for (const QWidget* part = childAt(at); part != nullptr && part != this; part = part->parentWidget()) {
        if (qobject_cast<const QAbstractButton*>(part) != nullptr ||
            qobject_cast<const SeekRow*>(part) != nullptr) {
            return false;
        }
    }
    return rect().contains(at);
}

void PlayerBar::mousePressEvent(QMouseEvent* event)
{
    m_pressed = event->button() == Qt::LeftButton && isEmptyAt(event->position().toPoint());
    if (!m_pressed) {
        QWidget::mousePressEvent(event);
    }
}

void PlayerBar::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && std::exchange(m_pressed, false) &&
        isEmptyAt(event->position().toPoint())) {
        Q_EMIT nowPlayingClicked();
    }
}

void PlayerBar::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.fillRect(rect(), Look::barOverBackdrop(Look::kPlayerBar));
}

} // namespace olivia::ui
