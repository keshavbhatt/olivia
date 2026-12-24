#include "ui/shell/player_bar.h"

#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/parts/cover.h"
#include "ui/parts/play_button.h"
#include "ui/parts/seek_line.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/time_text.h"
#include "ui/shell/volume_menu.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

using services::Player;
using services::SoundError;

namespace {

constexpr int kHeight = 88;
constexpr int kArt = 56;
constexpr int kLeastMiddle = 180;
constexpr int kMostMiddle = 440;
constexpr double kMiddleShare = 0.34;
constexpr int kTime = 34;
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
    , m_shuffle(tk::ui::iconButton(u"shuffle"_s, tr("Shuffle")))
    , m_repeat(tk::ui::iconButton(u"repeat"_s, tr("Repeat this song")))
    , m_middle(nullptr)
    , m_next(tk::ui::iconButton(u"skip-forward"_s, tr("Next"), QKeySequence(Qt::CTRL | Qt::Key_Right)))
    , m_play(new PlayButton)
    , m_seek(new SeekLine(tr("Move in the song")))
    , m_at(new tk::ui::NumberLabel(QString(), tk::ui::Role::Small))
    , m_length(new tk::ui::NumberLabel(QString(), tk::ui::Role::Small))
    , m_queue(tk::ui::iconButton(u"list-music"_s, tr("Queue"), QKeySequence(Qt::CTRL | Qt::Key_U)))
    , m_volume(new VolumeMenu(music.playback.player(), music.settings, this))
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
    connect(&player, &Player::positionChanged, this, &PlayerBar::onPosition);
    connect(&player, &Player::lengthChanged, this, &PlayerBar::onPosition);
    connect(&playback, &services::Playback::queueChanged, this, &PlayerBar::onState);
    connect(&playback, &services::Playback::secondsToNextChanged, this, &PlayerBar::onState);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &PlayerBar::arrange);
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
    connect(m_more, &QToolButton::clicked, this,
            [this] { openSongMenu(m_music, m_music.playback.player().song(), m_more); });
    connect(m_skip, &QPushButton::clicked, &m_music.playback, &services::Playback::next);
    return who;
}

QWidget* PlayerBar::makeMiddle()
{
    using namespace tk::ui;
    services::Playback& playback = m_music.playback;
    QToolButton* previous = iconButton(u"skip-back"_s, tr("Previous"), QKeySequence(Qt::CTRL | Qt::Key_Left));
    connect(previous, &QToolButton::clicked, &playback, &services::Playback::previous);
    connect(m_play, &QAbstractButton::clicked, &playback.player(), &Player::toggle);
    connect(m_next, &QToolButton::clicked, &playback, &services::Playback::next);
    m_play->setObjectName(u"playButton"_s);
    m_shuffle->setObjectName(u"shuffleButton"_s);
    m_repeat->setObjectName(u"repeatButton"_s);
    m_shuffle->setToolTip(tipWithKey(tr("Shuffle"), Qt::Key_S));
    m_repeat->setToolTip(tipWithKey(tr("Repeat this song"), Qt::Key_R));
    connect(m_shuffle, &QToolButton::clicked, this, &PlayerBar::toggleShuffle);
    connect(m_repeat, &QToolButton::clicked, this, &PlayerBar::toggleRepeat);

    auto* controls = new QHBoxLayout;
    controls->setSpacing(gap::related());
    controls->addStretch();
    controls->addWidget(m_shuffle);
    controls->addWidget(previous);
    controls->addWidget(m_play);
    controls->addWidget(m_next);
    controls->addWidget(m_repeat);
    controls->addStretch();

    for (NumberLabel* time : {m_at, m_length}) {
        setTone(time, Tone::Muted);
        time->setMinimumWidth(scaled(kTime));
    }
    m_length->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_seek->setObjectName(u"seekLine"_s);
    m_seek->setSingleStep(5000);
    m_seek->setPageStep(30000);
    connect(m_seek, &QSlider::sliderReleased, this,
            [this] { m_music.playback.player().seek(std::chrono::milliseconds(m_seek->value())); });
    connect(m_seek, &QSlider::valueChanged, this, [this](int value) {
        if (m_seek->isSliderDown()) {
            m_at->setText(timeText(std::chrono::seconds(value / 1000)));
        } else {
            m_music.playback.player().seek(std::chrono::milliseconds(value));
        }
    });
    auto* times = new QHBoxLayout;
    times->setSpacing(gap::related());
    times->addWidget(m_at);
    times->addWidget(m_seek, 1);
    times->addWidget(m_length);

    auto* middle = new QWidget;
    auto* column = new QVBoxLayout(middle);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::tight());
    column->addStretch();
    column->addLayout(controls);
    column->addLayout(times);
    column->addStretch();
    return middle;
}

QWidget* PlayerBar::makeEnd()
{
    m_queue->setObjectName(u"queueButton"_s);
    connect(m_queue, &QToolButton::clicked, this, &PlayerBar::queueClicked);
    auto* end = new QWidget;
    end->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto* row = new QHBoxLayout(end);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(tk::ui::gap::tight());
    row->addStretch();
    row->addWidget(m_queue);
    row->addWidget(m_volume->opener());
    return end;
}

void PlayerBar::toggleLike()
{
    if (!m_music.playback.player().song().id.isEmpty()) {
        m_like->toggleLike();
    }
}

void PlayerBar::toggleShuffle()
{
    m_music.playback.setShuffled(!m_music.playback.queue().isShuffled());
}

void PlayerBar::toggleRepeat()
{
    m_music.playback.setRepeating(!m_music.playback.isRepeating());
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
    const int cover = scaled(kArt) + gap::items();
    m_heart->setVisible(some && !fails && room >= cover + m_heart->sizeHint().width());
    m_cover->setVisible(some && room >= cover);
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
    m_cover->setCover(song.cover);
    m_title->setText(some ? song.title : tr("Nothing is playing"));

    const bool wantsSound = player.isGoing();
    m_play->setPlaying(wantsSound);
    m_play->setBusy(wantsSound && player.state() != Player::State::Playing);
    m_seek->setEnabled(some && player.state() != Player::State::Starting &&
                       player.state() != Player::State::Failed);
    m_next->setEnabled(!playback.queue().coming().isEmpty());
    const bool fails = playback.secondsToNext() > 0;
    m_skip->setVisible(fails);
    m_more->setVisible(some);
    m_like->setSong(song);
    const auto tone = [](bool on) { return on ? tk::ui::Tone::Accent : tk::ui::Tone::Muted; };
    tk::ui::setButtonIcon(m_shuffle, u"shuffle"_s, tone(playback.queue().isShuffled()));
    tk::ui::setButtonIcon(m_repeat, u"repeat"_s, tone(playback.isRepeating()));
    showLine();
    arrange();
    onPosition();
}

void PlayerBar::fitWords()
{
    // As wide as they are, so that the buttons follow them; the rest of the room stays empty.
    m_words->setMaximumWidth(std::max(m_title->sizeHint().width(), m_line->sizeHint().width()));
}

void PlayerBar::showLine()
{
    using tk::ui::Tone;
    const services::Playback& playback = m_music.playback;
    const Player& player = playback.player();
    QString words = player.song().artistNames();
    Tone tone = Tone::Muted;
    if (player.song().id.isEmpty()) {
        words = tr("Click a song. Olivia goes on from there.");
    } else if (player.state() == Player::State::Starting) {
        words = m_engineReady ? tr("Getting the song...") : tr("Starts when Olivia is ready");
    } else if (player.state() == Player::State::Waiting) {
        words = tr("The internet is slow. Loading more...");
        tone = Tone::Warning;
    } else if (player.state() == Player::State::Failed) {
        tone = Tone::Danger;
        const bool onlyThis = player.error() == SoundError::Unavailable ||
                              player.error() == SoundError::Unknown || player.error() == SoundError::NotThere;
        const bool lost = player.error() == SoundError::NotThere;
        if (playback.secondsToNext() > 0) {
            words = (lost ? tr("The file is not there. Next in %1 s") : tr("Cannot be played. Next in %1 s"))
                        .arg(playback.secondsToNext());
        } else if (lost) {
            words = tr("The file is not there");
        } else if (onlyThis && playback.queue().coming().isEmpty()) {
            words = tr("Cannot be played");
        } else {
            words = tr("Songs cannot be played right now");
        }
    }
    m_line->setText(words);
    tk::ui::setTone(m_line, tone);
    fitWords();
}

void PlayerBar::onPosition()
{
    const Player& player = m_music.playback.player();
    const auto seconds = [](std::chrono::milliseconds time) {
        return timeText(std::chrono::duration_cast<std::chrono::seconds>(time));
    };
    m_length->setText(player.length() > 0ms ? seconds(player.length()) : QString());
    if (m_seek->isSliderDown()) {
        return;
    }
    const QSignalBlocker quiet(m_seek);
    m_seek->setRange(0, std::max(1, static_cast<int>(player.length().count())));
    m_seek->setValue(static_cast<int>(player.position().count()));
    m_at->setText(seconds(player.position()));
}

void PlayerBar::paintEvent(QPaintEvent* /*event*/)
{
    QPainter p(this);
    p.fillRect(rect(), Look::barOverBackdrop(Look::kPlayerBar));
}

} // namespace olivia::ui
