#include "ui/shell/now_playing.h"

#include "core/settings/settings.h"
#include "services/lyrics/song_lyrics.h"
#include "services/playback/playback.h"
#include "services/player/player.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/cover.h"
#include "ui/parts/cover_shadow.h"
#include "ui/parts/lyrics_sheet.h"
#include "ui/parts/lyrics_view.h"
#include "ui/parts/visualizer_view.h"
#include "ui/shell/queue_column.h"

#include <QApplication>
#include <QEnterEvent>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Settings;
using services::SongLyrics;

namespace {

/// The cover's side: a share of the room, in px at the base text size at most and at least.
constexpr int kCover = 400;
constexpr int kLeastCover = 160;
constexpr int kMostCover = 560;
constexpr double kOfHeight = 0.75;
constexpr double kOfWidth = 0.32;
/// From the cover to what stands beside it, and the same at both ends.
constexpr int kApart = 64;
constexpr int kVisualizer = 116;
constexpr int kVisualizerLow = 72;
constexpr int kLowBelow = 560;
constexpr int kBars = 96;
constexpr int kMostSide = 760;

/// The lyrics, and under them a button that is seen only with the pointer or the keyboard there.
class TimedLyrics : public QWidget
{
public:
    TimedLyrics(QWidget* lines, QWidget* quiet)
        : m_quiet(quiet)
        , m_seen(new QGraphicsOpacityEffect(quiet))
    {
        setObjectName(u"timedLyrics"_s);
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(tk::ui::gap::items());
        column->addWidget(lines, 1);
        column->addWidget(quiet, 0, Qt::AlignLeading);
        // Hidden, it could not be reached with the Tab key.
        quiet->setGraphicsEffect(m_seen);
        connect(qApp, &QApplication::focusChanged, this, &TimedLyrics::showQuiet);
        showQuiet();
    }

protected:
    void enterEvent(QEnterEvent* event) override
    {
        QWidget::enterEvent(event);
        m_hover = true;
        showQuiet();
    }
    void leaveEvent(QEvent* event) override
    {
        QWidget::leaveEvent(event);
        m_hover = false;
        showQuiet();
    }

private:
    void showQuiet()
    {
        m_seen->setOpacity(m_hover || tk::ui::showsFocusRing(m_quiet) ? 1 : 0);
    }

    QWidget* m_quiet;
    QGraphicsOpacityEffect* m_seen;
    bool m_hover = false;
};

} // namespace

NowPlaying::NowPlaying(const Music& music, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_side(music.settings.showsLyrics() ? Side::Lyrics : Side::Song)
    , m_cover(new Cover(music.covers, kCover))
    , m_body(new QWidget)
    , m_column(new QVBoxLayout)
    , m_visualizer(new VisualizerView(music.playback.player().visualizer(), music.settings, kBars))
{
    setObjectName(u"nowPlaying"_s);
    auto* row = new QHBoxLayout(m_body);
    row->addWidget(m_cover, 0, Qt::AlignVCenter);
    m_column->setContentsMargins(0, 0, 0, 0);
    row->addLayout(m_column, 1);

    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);
    all->addWidget(makeTop());
    all->addWidget(m_body, 1);
    all->addWidget(m_visualizer);

    connect(&music.playback.player(), &services::Player::songChanged, this, &NowPlaying::refresh);
    connect(&music.lyrics, &SongLyrics::changed, this, [this](const QString& song) {
        if (song == m_music.playback.player().song().id && m_side == Side::Lyrics) {
            refresh();
        }
    });
    connect(&music.settings, &Settings::visualizerChanged, this, &NowPlaying::arrange);
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, &NowPlaying::arrange);
    connect(m_cover, &Cover::imageChanged, this, qOverload<>(&QWidget::update));
    m_cover->installEventFilter(this);
    m_body->installEventFilter(this);
}

NowPlaying::~NowPlaying() = default;

QWidget* NowPlaying::makeTop()
{
    using namespace tk::ui;
    QPushButton* back = button(tr("Back"), Kind::Flat, Size::Default, u"arrow-left"_s);
    back->setObjectName(u"closeNowPlaying"_s);
    back->setToolTip(tipWithKey(tr("Close Now playing"), Qt::Key_Escape));
    connect(back, &QPushButton::clicked, this, &NowPlaying::closeAsked);
    QToolButton* full = iconButton(u"maximize-2"_s, tr("Visualizer in full screen"), Qt::Key_F11);
    full->setObjectName(u"openFullScreen"_s);
    connect(full, &QToolButton::clicked, this, &NowPlaying::fullScreenAsked);

    auto* top = new QWidget;
    auto* row = new QHBoxLayout(top);
    row->setContentsMargins(pad::card(), gap::groups(), pad::card(), 0);
    row->setSpacing(gap::related());
    row->addWidget(back);
    row->addStretch();
    row->addWidget(visualizerChoice(m_music.settings, true));
    row->addWidget(full);
    return top;
}

void NowPlaying::setSide(Side side)
{
    if (side == m_side) {
        return;
    }
    m_side = side;
    refresh();
    Q_EMIT sideChanged();
}

void NowPlaying::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    refresh();
}

void NowPlaying::refresh()
{
    const core::Song& song = m_music.playback.player().song();
    if (!isVisible() || song.id.isEmpty()) {
        return;
    }
    m_cover->setSong(song);
    m_cover->setToolTip(tk::ui::plainTip(song.album.name));
    if (m_side == Side::Lyrics && !core::isRadio(song.id)) {
        const SongLyrics::State state = m_music.lyrics.state(song.id);
        if (state == SongLyrics::State::Unknown) {
            m_music.lyrics.look(song);
            if (m_music.lyrics.state(song.id) != SongLyrics::State::Unknown) {
                return;
            }
        }
    }
    if (m_beside != nullptr) {
        m_beside->hide();
        m_beside->deleteLater();
    }
    m_beside = makeSide();
    if (m_beside->objectName() != u"timedLyrics") {
        m_beside->setContentsMargins(tk::ui::pad::control(), 0, 0, 0);
    }
    m_column->addWidget(m_beside);
    arrange();
}

QWidget* NowPlaying::makeSide()
{
    switch (m_side) {
    case Side::Song:
        return makeSong();
    case Side::Lyrics:
        return m_music.playback.player().isLive() ? makeSong() : makeLyrics();
    case Side::Queue:
        break;
    }
    return new QueueColumn(m_music, QueueColumn::Place::NowPlaying);
}

QWidget* NowPlaying::makeSong()
{
    using namespace tk::ui;
    const core::Song& song = m_music.playback.player().song();
    auto* title = new Paragraph(song.title);
    setRole(title, Role::Display);
    title->setObjectName(u"nowTitle"_s);
    QStringList by{core::isRadio(song.id) ? tr("Live radio") : song.artistNames()};
    if (!song.album.name.isEmpty() && song.album.name != song.title) {
        by.append(song.album.name);
    }
    by.removeAll(QString());
    auto* artist = new Paragraph(by.join(u", "_s));
    setRole(artist, Role::Heading);
    setTone(artist, Tone::Muted);
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(gap::related());
    column->addStretch();
    column->addWidget(title);
    column->addWidget(artist);
    column->addStretch();
    return part;
}

QWidget* NowPlaying::makeWithout(const QString& words, const QString& icon, const QString& action,
                                 void (NowPlaying::*way)())
{
    using namespace tk::ui;
    QWidget* part = makeSong();
    auto* column = static_cast<QVBoxLayout*>(part->layout());
    QPushButton* on = button(action, Kind::Default, Size::Default, icon);
    on->setObjectName(u"lyricsWay"_s);
    connect(on, &QPushButton::clicked, this, way);
    const int end = column->count() - 1;
    column->insertWidget(end, on, 0, Qt::AlignLeading);
    if (!words.isEmpty()) {
        auto* why = new Paragraph(words);
        why->setObjectName(u"noLyrics"_s);
        setTone(why, Tone::Muted);
        column->insertWidget(end, why);
    }
    return part;
}

QWidget* NowPlaying::makeLyrics()
{
    using namespace tk::ui;
    services::Player& player = m_music.playback.player();
    const QString& song = player.song().id;
    const core::Lyrics& lyrics = m_music.lyrics.lyrics(song);
    switch (m_music.lyrics.state(song)) {
    case SongLyrics::State::Unknown:
    case SongLyrics::State::Looking:
        return busyLine(tr("Looking for the lyrics..."));
    case SongLyrics::State::None:
        return makeWithout(lyrics.instrumental ? tr("This song has no words.") : QString(),
                           u"search"_s, tr("Search for its lyrics"), &NowPlaying::searchLyrics);
    case SongLyrics::State::Offline:
        return makeWithout(tr("Its lyrics are not kept here, and Olivia is offline."), u"refresh-cw"_s,
                           tr("Try again"), &NowPlaying::lookAgain);
    case SongLyrics::State::Failed:
        return makeWithout(tr("The lyrics could not be looked up right now."), u"refresh-cw"_s,
                           tr("Try again"), &NowPlaying::lookAgain);
    case SongLyrics::State::Found:
        break;
    }
    if (!lyrics.timed) {
        return makeUntimed();
    }
    auto* lines = new LyricsView(player);
    lines->setLyrics(lyrics);
    QPushButton* other = button(tr("Other lyrics"), Kind::Flat, Size::Small, u"search"_s);
    other->setObjectName(u"otherLyrics"_s);
    other->setToolTip(plainTip(tr("Search when these are wrong")));
    connect(other, &QPushButton::clicked, this, &NowPlaying::searchLyrics);
    // In line with the icon of the flat button under them.
    lines->setContentsMargins(pad::control(), 0, 0, 0);
    return new TimedLyrics(lines, other);
}

QWidget* NowPlaying::makeUntimed()
{
    using namespace tk::ui;
    auto* why = new Paragraph(tr("These lyrics have no times, so they do not follow the song."));
    setTone(why, Tone::Muted);
    auto* words = new Paragraph(m_music.lyrics.lyrics(m_music.playback.player().song().id).plain());
    words->setObjectName(u"plainLyrics"_s);
    auto* page = new QWidget;
    auto* lines = new QVBoxLayout(page);
    lines->setContentsMargins(0, 0, gap::items(), 0);
    lines->addWidget(words);
    lines->addStretch();
    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(page);
    QPushButton* other = button(tr("Search for others"), Kind::Default, Size::Small, u"search"_s);
    other->setObjectName(u"otherLyrics"_s);
    connect(other, &QPushButton::clicked, this, &NowPlaying::searchLyrics);
    auto* part = new QWidget;
    auto* column = new QVBoxLayout(part);
    column->setContentsMargins(0, gap::groups(), 0, 0);
    column->setSpacing(gap::items());
    column->addWidget(why);
    column->addWidget(area, 1);
    column->addWidget(other, 0, Qt::AlignLeading);
    return part;
}

void NowPlaying::searchLyrics()
{
    openLyricsSearch(m_music, m_music.playback.player().song(), window());
}

void NowPlaying::lookAgain()
{
    m_music.lyrics.look(m_music.playback.player().song());
}

bool NowPlaying::eventFilter(QObject* watched, QEvent* event)
{
    // The shadow is drawn here, around the cover: it goes where the layout puts the cover.
    if (event->type() == QEvent::Move || event->type() == QEvent::Resize) {
        update();
    }
    return QWidget::eventFilter(watched, event);
}

void NowPlaying::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    arrange();
}

void NowPlaying::arrange()
{
    using tk::ui::scaled;
    m_visualizer->setVisible(m_music.settings.visualizer() != Settings::Visualizer::Off);
    m_visualizer->setFixedHeight(scaled(height() < scaled(kLowBelow) ? kVisualizerLow : kVisualizer));
    const int room = height() - m_visualizer->height();
    const int side = std::clamp(static_cast<int>(std::min(room * kOfHeight, width() * kOfWidth)),
                                scaled(kLeastCover), scaled(kMostCover));
    m_cover->setSide(side);
    // A wide window keeps the two together in its middle.
    const int apart = std::min(scaled(kApart), width() / 20);
    const int spare = width() - side - (3 * apart) - scaled(kMostSide);
    const int ends = apart + std::max(0, spare / 2);
    m_body->layout()->setContentsMargins(ends, 0, ends, 0);
    m_body->layout()->setSpacing(apart - tk::ui::pad::control());
    update();
}

void NowPlaying::paintEvent(QPaintEvent* /*event*/)
{
    // What stands in for a cover lets the shadow through.
    if (m_cover->image().isNull()) {
        return;
    }
    QPainter p(this);
    const QRect box(m_cover->mapTo(this, QPoint(0, 0)), m_cover->size());
    paintCoverShadow(p, box);
}

} // namespace olivia::ui
