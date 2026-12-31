#include "ui/parts/transport.h"

#include "services/playback/playback.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "ui/parts/play_button.h"

#include <QHBoxLayout>
#include <QToolButton>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Playback;
using services::Player;

namespace {

QString named(const core::Song& song)
{
    QStringList parts{song.title, song.artistNames()};
    parts.removeAll(QString());
    return parts.join(u" - "_s);
}

} // namespace

Transport::Transport(Playback& playback, QWidget* parent)
    : QWidget(parent)
    , m_playback(playback)
    , m_shuffle(tk::ui::iconButton(u"shuffle"_s, tr("Shuffle")))
    , m_previous(tk::ui::iconButton(u"skip-back"_s, tr("Previous"), QKeySequence(Qt::CTRL | Qt::Key_Left)))
    , m_play(new PlayButton)
    , m_next(tk::ui::iconButton(u"skip-forward"_s, tr("Next"), QKeySequence(Qt::CTRL | Qt::Key_Right)))
    , m_repeat(tk::ui::iconButton(u"repeat"_s, tr("Repeat this song")))
{
    using namespace tk::ui;
    m_play->setObjectName(u"playButton"_s);
    m_shuffle->setObjectName(u"shuffleButton"_s);
    m_repeat->setObjectName(u"repeatButton"_s);
    m_shuffle->setToolTip(tipWithKey(tr("Shuffle"), Qt::Key_S));
    m_repeat->setToolTip(tipWithKey(tr("Repeat this song"), Qt::Key_R));
    connect(m_previous, &QToolButton::clicked, &playback, &Playback::previous);
    connect(m_play, &QAbstractButton::clicked, &playback.player(), &Player::toggle);
    connect(m_next, &QToolButton::clicked, &playback, &Playback::next);
    connect(m_shuffle, &QToolButton::clicked, this, &Transport::toggleShuffle);
    connect(m_repeat, &QToolButton::clicked, this, &Transport::toggleRepeat);

    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(gap::related());
    row->addStretch();
    row->addWidget(m_shuffle);
    row->addWidget(m_previous);
    row->addWidget(m_play);
    row->addWidget(m_next);
    row->addWidget(m_repeat);
    row->addStretch();

    connect(&playback.player(), &Player::stateChanged, this, &Transport::refresh);
    connect(&playback.player(), &Player::songChanged, this, &Transport::refresh);
    connect(&playback, &Playback::queueChanged, this, &Transport::refresh);
    connect(&playback.player(), &Player::positionChanged, this, &Transport::nameSkips);
    refresh();
}

Transport::~Transport() = default;

void Transport::setLook(Look look)
{
    constexpr int kSmallDisc = 44;
    constexpr int kSmallGap = 14;
    constexpr int kSlimDisc = 36;
    m_look = look;
    refresh();
    if (look == Look::Bar) {
        return;
    }
    const bool slim = look == Look::Slim;
    m_play->setDisc(slim ? kSlimDisc : kSmallDisc);
    layout()->setSpacing(slim ? 0 : tk::ui::scaled(kSmallGap));
}

void Transport::toggleShuffle()
{
    m_playback.setShuffled(!m_playback.queue().isShuffled());
}

void Transport::toggleRepeat()
{
    m_playback.setRepeating(!m_playback.isRepeating());
}

void Transport::refresh()
{
    const Player& player = m_playback.player();
    const bool wantsSound = player.isGoing();
    const bool live = player.isLive();
    for (QToolButton* button : {m_previous, m_next}) {
        button->setHidden(live);
    }
    for (QToolButton* button : {m_shuffle, m_repeat}) {
        button->setHidden(live || m_look == Look::Slim);
    }
    m_play->setStops(live);
    m_play->setPlaying(wantsSound);
    m_play->setBusy(wantsSound && player.state() != Player::State::Playing);
    m_next->setEnabled(!m_playback.queue().coming().isEmpty());
    nameSkips();
    const auto tone = [](bool on) { return on ? tk::ui::Tone::Accent : tk::ui::Tone::Muted; };
    tk::ui::setButtonIcon(m_shuffle, u"shuffle"_s, tone(m_playback.queue().isShuffled()));
    tk::ui::setButtonIcon(m_repeat, u"repeat"_s, tone(m_playback.isRepeating()));
}

void Transport::nameSkips()
{
    const auto tell = [](QToolButton* button, const QString& words, Qt::Key key) {
        const QString tip = tk::ui::tipWithKey(words, QKeySequence(Qt::CTRL | key));
        if (button->toolTip() != tip) {
            button->setToolTip(tip);
        }
    };
    const QList<core::Song> coming = m_playback.queue().coming();
    tell(m_next, coming.isEmpty() ? tr("Next") : tr("Next: %1").arg(named(coming.first())), Qt::Key_Right);
    const std::optional<core::Song> before = m_playback.before();
    const bool some = !m_playback.player().song().id.isEmpty();
    tell(m_previous,
         before ? tr("Previous: %1").arg(named(*before))
         : some ? tr("Back to the start of this song")
                : tr("Previous"),
         Qt::Key_Left);
}

} // namespace olivia::ui
