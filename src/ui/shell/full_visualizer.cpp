#include "ui/shell/full_visualizer.h"

#include "services/playback/playback.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/song_state.h"
#include "ui/parts/transport.h"
#include "ui/parts/visualizer_view.h"
#include "ui/shell/now_playing.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace olivia::ui {

namespace {

constexpr int kCover = 84;
constexpr int kBars = 120;
constexpr auto kRestsAfter = 3s;

} // namespace

FullVisualizer::FullVisualizer(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_cover(new Cover(music.covers, kCover))
    , m_title(new tk::ui::ElidedLabel)
    , m_artist(new tk::ui::ElidedLabel)
{
    using namespace tk::ui;
    setObjectName(u"fullVisualizer"_s);
    QPushButton* leave = button(tr("Leave full screen"), Kind::Flat, Size::Default, u"minimize-2"_s);
    leave->setObjectName(u"leaveFullScreen"_s);
    leave->setToolTip(tipWithKey(tr("Leave full screen"), Qt::Key_Escape));
    connect(leave, &QPushButton::clicked, this, &FullVisualizer::leaveAsked);
    auto* choice = visualizerChoice(music.settings, false);
    auto* top = new QHBoxLayout;
    top->setContentsMargins(pad::card(), gap::groups(), pad::card(), 0);
    top->addWidget(leave);
    top->addStretch();
    top->addWidget(choice);

    setRole(m_title, Role::Title);
    setTone(m_artist, Tone::Muted);
    auto* words = new QVBoxLayout;
    words->setSpacing(gap::tight());
    words->addStretch();
    words->addWidget(m_title);
    words->addWidget(m_artist);
    words->addStretch();
    auto* controls = new Transport(music.playback);
    auto* foot = new QHBoxLayout;
    foot->setContentsMargins(pad::page(), 0, pad::page(), pad::page());
    foot->setSpacing(gap::groups());
    foot->addWidget(m_cover);
    foot->addLayout(words, 1);
    foot->addWidget(controls);

    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->addLayout(top);
    all->addWidget(new VisualizerView(music.playback.player().visualizer(), music.settings, kBars), 1);
    all->addLayout(foot);

    m_controls = {leave, choice, controls};
    for (QWidget* part : std::as_const(m_controls)) {
        QSizePolicy policy = part->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        part->setSizePolicy(policy);
    }
    m_rest.setSingleShot(true);
    m_rest.setInterval(kRestsAfter);
    connect(&m_rest, &QTimer::timeout, this, [this] { setResting(true); });
    connect(&music.playback.player(), &services::Player::songChanged, this, &FullVisualizer::refresh);
}

FullVisualizer::~FullVisualizer() = default;

void FullVisualizer::refresh()
{
    const core::Song& song = m_music.playback.player().song();
    m_cover->setSong(song);
    m_title->setText(song.title);
    m_artist->setText(core::isRadio(song.id) ? liveText(song) : song.artistNames());
}

void FullVisualizer::setResting(bool resting)
{
    m_resting = resting;
    for (QWidget* part : std::as_const(m_controls)) {
        part->setVisible(!resting);
    }
    if (resting) {
        setCursor(Qt::BlankCursor);
        setFocus();
    } else {
        unsetCursor();
    }
}

void FullVisualizer::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
    setResting(false);
    m_pointer = QCursor::pos();
    m_rest.start();
    QCoreApplication::instance()->installEventFilter(this);
}

void FullVisualizer::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    QCoreApplication::instance()->removeEventFilter(this);
    m_rest.stop();
}

bool FullVisualizer::eventFilter(QObject* watched, QEvent* event)
{
    const auto type = event->type();
    // A window that opens or closes sends moves with the pointer where it was.
    const bool moved = type == QEvent::MouseMove &&
                       static_cast<QMouseEvent*>(event)->globalPosition().toPoint() != m_pointer;
    if (moved || type == QEvent::MouseButtonPress || type == QEvent::KeyPress) {
        if (moved) {
            m_pointer = static_cast<QMouseEvent*>(event)->globalPosition().toPoint();
        }
        if (m_resting) {
            setResting(false);
        }
        m_rest.start();
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace olivia::ui
