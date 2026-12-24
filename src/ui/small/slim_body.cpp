#include "ui/small/slim_body.h"

#include "core/settings/settings.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/song_state.h"
#include "ui/parts/transport.h"
#include "ui/parts/visualizer_view.h"

#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using services::Player;

namespace {

// In px at the base text size.
constexpr int kWidth = 420;
constexpr int kTop = 8;
constexpr int kSide = 10;
constexpr int kArt = 48;
constexpr int kView = 44;
constexpr int kMostWords = 110;
constexpr int kBars = 16;

} // namespace

SlimBody::SlimBody(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_cover(new Cover(music.covers, kArt))
    , m_tile(new tk::ui::IconTile(u"music"_s, kArt))
    , m_title(new tk::ui::ElidedLabel)
    , m_line(new tk::ui::ElidedLabel)
    , m_view(new VisualizerView(music.playback.player().visualizer(), music.settings, kBars))
{
    using namespace tk::ui;
    setFixedWidth(scaled(kWidth));
    m_cover->setClickable(tr("Open the small player"));
    connect(m_cover, &Cover::clicked, this, &SlimBody::grow);
    setRole(m_title, Role::BodyStrong);
    setRole(m_line, Role::Small);
    m_view->setFixedHeight(scaled(kView));
    auto* transport = new Transport(music.playback);
    transport->setLook(Transport::Look::Slim);
    transport->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    QToolButton* larger = iconButton(u"chevron-down"_s, tr("Larger"), {}, Kind::Flat, Size::Small);
    larger->setObjectName(u"largerPlayer"_s);
    connect(larger, &QToolButton::clicked, this, &SlimBody::grow);

    auto* words = new QVBoxLayout;
    words->setSpacing(gap::tight());
    words->addStretch();
    words->addWidget(m_title);
    words->addWidget(m_line);
    words->addStretch();
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(scaled(kSide), scaled(kTop), scaled(kSide), scaled(kTop));
    row->setSpacing(scaled(kSide));
    row->addWidget(m_cover);
    row->addWidget(m_tile);
    row->addLayout(words);
    row->addWidget(m_view, 1);
    row->addWidget(transport);
    row->addWidget(larger);

    const services::Playback& playback = music.playback;
    connect(&playback.player(), &Player::stateChanged, this, &SlimBody::refresh);
    connect(&playback.player(), &Player::songChanged, this, &SlimBody::refresh);
    connect(&playback, &services::Playback::secondsToNextChanged, this, &SlimBody::refresh);
    follow();
}

SlimBody::~SlimBody() = default;

void SlimBody::grow()
{
    core::Settings::SmallPlayer now = m_music.settings.smallPlayer();
    now.slim = false;
    m_music.settings.setSmallPlayer(now);
}

void SlimBody::setEngineReady(bool ready)
{
    m_engineReady = ready;
    refresh();
}

void SlimBody::follow()
{
    m_view->setFixed(m_music.settings.smallPlayer().look);
    refresh();
}

void SlimBody::refresh()
{
    const core::Song& song = m_music.playback.player().song();
    const bool some = !song.id.isEmpty();
    m_cover->setCover(song.cover);
    m_cover->setVisible(some);
    m_tile->setVisible(!some);
    m_title->setText(some ? song.title : tr("Nothing is playing"));
    const SongState state = some ? songState(m_music.playback, m_engineReady) : SongState{};
    m_line->setText(state.words);
    tk::ui::setTone(m_line, state.tone);
    for (tk::ui::ElidedLabel* words : {m_title, m_line}) {
        const int wide = std::max(m_title->sizeHint().width(), m_line->sizeHint().width());
        words->setFixedWidth(std::min(wide, tk::ui::scaled(kMostWords)));
    }
}

} // namespace olivia::ui
