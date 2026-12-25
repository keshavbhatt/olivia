#include "ui/shell/queue_column.h"

#include "core/settings/settings.h"
#include "services/offline/connection.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/overlays.h"
#include "tk/ui/progress.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/look.h"
#include "ui/parts/cover.h"
#include "ui/parts/grip.h"
#include "ui/parts/places.h"
#include "ui/parts/playlist_sheets.h"
#include "ui/parts/quiet_bar.h"
#include "ui/parts/row_mover.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_row.h"
#include "ui/shell/picks_menu.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

using core::Queue;
using services::Playback;

namespace {

constexpr int kWidth = 316;
constexpr int kCover = 284;
/// Without the cover in a low window, so that the songs keep their room.
constexpr int kCoverFrom = 560;
constexpr qsizetype kMostRows = 20;
/// Of a list only the next songs show, so that what follows it is in sight too.
constexpr qsizetype kListRows = 3;

QStringList idsOf(const QList<core::Song>& songs, qsizetype most)
{
    QStringList ids;
    for (const core::Song& song : songs.first(qMin(most, songs.size()))) {
        ids.append(song.id);
    }
    return ids;
}

} // namespace

QueueColumn::QueueColumn(const Music& music, Place place, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_place(place)
    , m_cover(new Cover(music.covers, kCover))
    , m_menu(new PicksMenu(music.settings, this))
    , m_column(new QVBoxLayout(this))
    , m_queuedRows(kMostRows)
    , m_listRows(kListRows)
{
    using namespace tk::ui;
    setSizePolicy(place == Place::Window ? QSizePolicy::Fixed : QSizePolicy::Expanding,
                  QSizePolicy::Preferred);
    m_cover->setClickable(tr("Open Now playing"));
    connect(m_cover, &Cover::clicked, this, &QueueColumn::coverClicked);
    if (place != Place::Window) {
        m_cover->hide();
    }
    fitWidth();
    connect(notifier(), &StyleNotifier::scaleChanged, this, &QueueColumn::fitWidth);
    m_column->setContentsMargins(0, place == Place::Small ? 0 : gap::groups(), 0, 0);
    m_column->setSpacing(gap::items());
    m_column->addWidget(m_cover, 0, Qt::AlignHCenter);
    connect(&music.playback, &Playback::queueChanged, this, &QueueColumn::refresh);
    connect(&music.playback.player(), &services::Player::songChanged, this, [this] {
        m_cover->setCover(m_music.playback.player().song().cover);
        showCover();
        refresh();
    });
    refresh();
}

QueueColumn::~QueueColumn() = default;

QSize QueueColumn::sizeHint() const
{
    return {tk::ui::scaled(kWidth), QWidget::sizeHint().height()};
}

void QueueColumn::fitWidth()
{
    if (m_place == Place::Window) {
        setFixedWidth(tk::ui::scaled(kWidth));
    }
}

void QueueColumn::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    showCover();
}

void QueueColumn::showCover()
{
    m_cover->setVisible(m_place == Place::Window && !m_music.playback.player().isLive() &&
                        height() >= tk::ui::scaled(kCoverFrom));
}

void QueueColumn::paintEvent(QPaintEvent* /*event*/)
{
    if (m_place == Place::Window) {
        QPainter p(this);
        p.fillRect(rect(), Look::barOverBackdrop(Look::kSideBar));
    }
}

void QueueColumn::refresh()
{
    using namespace tk::ui;
    const Playback& playback = m_music.playback;
    const Queue& queue = playback.queue();
    const QList<core::Song>& queued = queue.part(Queue::Part::Queued);
    const QList<core::Song>& list = queue.part(Queue::Part::List);
    if (list.isEmpty() || queue.listName() != m_shown.listName) {
        m_listRows = kListRows;
    }
    if (queued.isEmpty()) {
        m_queuedRows = kMostRows;
    }
    const Shown shown{.queued = idsOf(queued, m_queuedRows),
                      .list = idsOf(list, m_listRows),
                      .picked = idsOf(queue.part(Queue::Part::Picked), kMostRows),
                      .queuedMore = qMax(0, queued.size() - m_queuedRows),
                      .listMore = qMax(0, list.size() - m_listRows),
                      .listName = queue.listName(),
                      .chosen = queue.chosen() ? queue.chosen()->title : QString(),
                      .picking = playback.isPicking(),
                      .failed = playback.pickError() != services::CatalogueError::None,
                      .fillsIn = playback.isFillingIn(),
                      .files = playback.goesOnWithFiles(),
                      .offline = m_music.connection.isOffline(),
                      .goesOn = playback.goesOn(),
                      .repeats = playback.isRepeating(),
                      .live = playback.player().isLive()};
    if (m_body != nullptr && shown == m_shown) {
        return;
    }
    // Taking a song out or asking for more leaves the eye where it was.
    const int scrolled =
        m_body != nullptr && shown.chosen == m_shown.chosen ? m_body->verticalScrollBar()->value() : 0;
    m_shown = shown;
    if (m_body != nullptr) {
        m_body->hide();
        m_body->deleteLater();
    }

    auto* page = new QWidget;
    m_bodyColumn = new QVBoxLayout(page);
    m_bodyColumn->setContentsMargins(m_place == Place::Small ? 0 : gap::related(), 0, 0, gap::groups());
    m_bodyColumn->setSpacing(gap::tight());
    if (!shown.queued.isEmpty()) {
        addChosen(Queue::Part::Queued, tr("Your queue"), m_queuedRows);
    }
    if (!shown.list.isEmpty()) {
        addChosen(Queue::Part::List,
                  shown.listName.isEmpty() ? tr("The rest of the list")
                                           : tr("The rest of %1").arg(shown.listName),
                  m_listRows);
    }
    if (shown.live) {
        addLive();
    } else if (shown.repeats) {
        addRepeats();
    } else {
        addPicks(shown);
    }
    m_bodyColumn->addStretch();

    auto* area = new QScrollArea;
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(page);
    keepRightMargin(area, m_bodyColumn, [] { return gap::related(); });
    if (m_place == Place::Small) {
        quietBar(area);
    }
    if (scrolled > 0) {
        QScrollBar* bar = area->verticalScrollBar();
        connect(
            bar, &QScrollBar::rangeChanged, bar, [bar, scrolled] { bar->setValue(scrolled); },
            Qt::SingleShotConnection);
    }
    m_body = area;
    m_column->addWidget(area, 1);
}

void QueueColumn::addHead(const QString& title, const QList<QWidget*>& actions)
{
    auto* row = new QHBoxLayout;
    // In line with the covers of the rows.
    row->setContentsMargins(tk::ui::gap::related(), 0, tk::ui::gap::related(), 0);
    row->setSpacing(tk::ui::gap::related());
    row->addWidget(tk::ui::label(title, tk::ui::Role::BodyStrong));
    row->addStretch();
    for (QWidget* action : actions) {
        row->addWidget(action);
    }
    m_bodyColumn->addLayout(row);
}

void QueueColumn::addWords(QWidget* words, Qt::Alignment alignment)
{
    auto* row = new QHBoxLayout;
    row->setContentsMargins(tk::ui::gap::related(), 0, tk::ui::gap::related(), 0);
    row->addWidget(words, 0, alignment);
    m_bodyColumn->addLayout(row);
}

void QueueColumn::addChosen(Queue::Part part, const QString& title, qsizetype& most)
{
    using namespace tk::ui;
    QToolButton* clear = iconButton(u"x"_s, tr("Clear these songs"), {}, Kind::Flat, Size::Small);
    connect(clear, &QToolButton::clicked, this, [this, part] { m_music.playback.clear(part); });
    QList<QWidget*> actions{clear};
    if (part == Queue::Part::Queued || m_music.playback.queue().part(Queue::Part::Queued).isEmpty()) {
        QToolButton* save =
            iconButton(u"list-plus"_s, tr("Save the queue as a playlist"), {}, Kind::Flat, Size::Small);
        save->setObjectName(u"saveQueue"_s);
        connect(save, &QToolButton::clicked, this, [this] {
            const Queue& queue = m_music.playback.queue();
            QList<core::Song> songs = queue.part(Queue::Part::Queued) + queue.part(Queue::Part::List);
            if (queue.current()) {
                songs.prepend(*queue.current());
            }
            openNewPlaylist(m_music, songs, m_music.places.windowFor(this));
        });
        actions.prepend(save);
    }
    addHead(title, actions);
    addSongs(part, most);
    const qsizetype more = m_music.playback.queue().part(part).size() - most;
    if (more > 0) {
        QPushButton* show = button(more == 1 ? tr("1 more song") : tr("%1 more songs").arg(more), Kind::Link);
        connect(show, &QPushButton::clicked, this, [this, &most] {
            most += kMostRows;
            refresh();
        });
        addWords(show, Qt::AlignLeading);
    }
    m_bodyColumn->addSpacing(gap::related());
}

void QueueColumn::addSongs(Queue::Part part, qsizetype most)
{
    using namespace tk::ui;
    const QList<core::Song>& songs = m_music.playback.queue().part(part);
    auto* list = new QWidget;
    auto* rows = new QVBoxLayout(list);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(gap::tight());
    m_bodyColumn->addWidget(list);
    const auto shown = static_cast<int>(qMin(most, songs.size()));
    const QString name = part == Queue::Part::Queued ? u"queuedSongs"_s
                         : part == Queue::Part::List ? u"listedSongs"_s
                                                     : u"pickedSongs"_s;
    list->setObjectName(name);
    RowMover* mover = nullptr;
    if (shown > 1) {
        mover = new RowMover(list, {.count = [shown] { return shown; },
                                    .rect = [rows](int index) { return rows->itemAt(index)->geometry(); }});
        connect(mover, &RowMover::moved, this,
                [this, part](int from, int to) { m_music.playback.move(part, from, to); });
        connect(mover, &RowMover::stepped, this, [this, part, name](int from, int to) {
            m_music.playback.move(part, from, to);
            // The keyboard stays on the song that moved.
            const QList<Grip*> grips = m_body->findChild<QWidget*>(name)->findChildren<Grip*>();
            if (to < grips.size()) {
                grips.at(to)->setFocus(Qt::OtherFocusReason);
            }
        });
    }
    for (qsizetype i = 0; i < shown; ++i) {
        const core::Song& song = songs.at(i);
        auto* row = new SongRow(m_music.covers, song, SongRow::Look::Narrow);
        connect(row, &SongRow::clicked, this, [this, part, i] { m_music.playback.skipTo(part, i); });
        connect(row, &SongRow::hinted, this, [this, song] { m_music.playback.hint(song); });
        const bool picked = part == Queue::Part::Picked;
        QToolButton* out =
            picked ? iconButton(u"ban"_s, tr("Not for me: skip it and songs like it"), {}, Kind::Flat,
                                Size::Small)
                   : iconButton(u"x"_s, tr("Take it out of the queue"), {}, Kind::Flat, Size::Small);
        connect(out, &QToolButton::clicked, this, [this, part, i, picked, song] {
            if (picked) {
                turnAway(m_music, song, window());
            } else {
                m_music.playback.remove(part, i);
            }
        });
        out->setObjectName(picked ? u"turnAway"_s : u"takeOut"_s);
        if (picked) {
            row->addQuietAction(out);
        } else {
            row->addAction(out);
        }
        row->addMenu(moreButton(m_music, song));
        if (mover != nullptr) {
            auto* grip = new Grip;
            row->addGrip(grip);
            mover->follow(grip, static_cast<int>(i));
        }
        rows->addWidget(row);
    }
}

void QueueColumn::addLive()
{
    addHead(tr("Live radio"));
    auto* why = new tk::ui::Paragraph(tr("It plays until you choose something else."));
    tk::ui::setTone(why, tk::ui::Tone::Muted);
    addWords(why);
}

void QueueColumn::addRepeats()
{
    using namespace tk::ui;
    addHead(tr("This song repeats"));
    auto* why = new Paragraph(tr("Nothing follows until Repeat is turned off."));
    setTone(why, Tone::Muted);
    addWords(why);
    QPushButton* off = button(tr("Turn Repeat off"), Kind::Default, Size::Small, u"repeat"_s);
    connect(off, &QPushButton::clicked, this, [this] { m_music.playback.setRepeating(false); });
    addWords(off, Qt::AlignLeading);
}

QToolButton* QueueColumn::tuneButton()
{
    using namespace tk::ui;
    QToolButton* tune =
        iconButton(u"sliders-horizontal"_s, tr("How Olivia picks"), {}, Kind::Flat, Size::Small);
    tune->setObjectName(u"tunePicks"_s);
    connect(tune, &QToolButton::clicked, m_menu, [this, tune] { popUnder(m_menu, tune); });
    return tune;
}

void QueueColumn::addShare()
{
    core::Settings& settings = m_music.settings;
    auto* share = PicksMenu::shareChoice(settings, tk::ui::SegmentFit::Equal);
    share->setSmall(true);
    addWords(share);
}

void QueueColumn::addPicks(const Shown& shown)
{
    using namespace tk::ui;
    Playback& playback = m_music.playback;
    if (!shown.goesOn) {
        addHead(tr("Goes on with"));
        auto* off = new Paragraph(tr("Olivia stops when the queue ends."));
        setTone(off, Tone::Muted);
        addWords(off);
        QPushButton* on = button(tr("Go on with similar songs"), Kind::Default, Size::Small, u"sparkles"_s);
        connect(on, &QPushButton::clicked, this, [this] { m_music.settings.setGoesOn(true); });
        addWords(on, Qt::AlignLeading);
        return;
    }
    QToolButton* other = iconButton(u"refresh-cw"_s, tr("Other picks"), {}, Kind::Flat, Size::Small);
    other->setEnabled(!shown.picking);
    connect(other, &QToolButton::clicked, &playback, &Playback::pickAgain);
    if (m_place == Place::Small) {
        addHead(tr("Goes on with"), {other});
        addShare();
    } else {
        addHead(tr("Goes on with"), {other, tuneButton()});
    }
    if (shown.picked.isEmpty() && shown.picking) {
        addWords(busyLine(tr("Finding songs like %1...").arg(shown.chosen)));
        return;
    }
    if (shown.offline && shown.picked.isEmpty() && shown.failed) {
        auto* none = new Paragraph(tr("Offline: keep songs here to go on with them."));
        setTone(none, Tone::Muted);
        addWords(none);
        return;
    }
    if (shown.fillsIn || (shown.picked.isEmpty() && shown.failed)) {
        StatusLine* line =
            statusLine(State::Warning, tr("Could not get songs like this one."), tr("Try again"));
        connect(line, &StatusLine::actionTriggered, &playback, &Playback::pickAgain);
        addWords(line);
        if (!shown.fillsIn) {
            return;
        }
    }
    if (shown.picked.isEmpty() && !shown.list.isEmpty()) {
        auto* later = new Paragraph(tr("Similar songs, once these have played."));
        setTone(later, Tone::Muted);
        addWords(later);
        return;
    }
    if (!shown.picked.isEmpty()) {
        if (m_place == Place::Small && !shown.fillsIn && !shown.files) {
            addSongs(Queue::Part::Picked, kMostRows);
            return;
        }
        auto* why =
            new ElidedLabel(shown.fillsIn                  ? tr("Until then: songs you liked")
                            : shown.files && shown.offline ? tr("Offline: from the songs you keep here")
                            : shown.files                  ? tr("Songs from your files")
                                                           : tr("Songs like %1").arg(shown.chosen));
        setRole(why, Role::Small);
        setTone(why, Tone::Muted);
        addWords(why);
        m_bodyColumn->addSpacing(gap::small());
        addSongs(Queue::Part::Picked, kMostRows);
    }
}

} // namespace olivia::ui
