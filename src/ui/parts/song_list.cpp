#include "ui/parts/song_list.h"

#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "ui/parts/grip.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_row.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

namespace {

constexpr int kLine = 2;
constexpr std::chrono::milliseconds kAlong(30);
constexpr int kSlower = 4;

class DropLine : public QWidget
{
public:
    using QWidget::QWidget;

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter(this).fillRect(rect(), tk::ui::tokens().accent);
    }
};

} // namespace

SongList::SongList(const Music& music, Look look, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_look(look)
    , m_list(new tk::ui::LongList([this](int index) { return makeRow(index); }))
    , m_line(new DropLine(this))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->addWidget(m_list);
    m_line->hide();
    m_along.setInterval(kAlong);
    connect(&m_along, &QTimer::timeout, this, &SongList::scrollAlong);
    connect(&music.playback.player(), &services::Player::songChanged, this, &SongList::showPlaying);
}

SongList::~SongList()
{
    m_along.stop();
}

void SongList::setSongs(const QList<core::Song>& songs)
{
    m_songs = songs;
    m_list->setCount(static_cast<int>(songs.size()));
}

void SongList::addSongs(const QList<core::Song>& songs)
{
    setSongs(m_songs + songs);
}

QWidget* SongList::makeRow(int index)
{
    const core::Song song = m_songs.at(index);
    const SongRow::Look look = m_look == Look::Numbers ? SongRow::Look::Numbered
                               : m_look == Look::Ranks ? SongRow::Look::Ranked
                                                       : SongRow::Look::Wide;
    auto* row = new SongRow(m_music.covers, song, look, index + 1);
    if (const auto line = m_lines.constFind(song.id); line != m_lines.cend()) {
        row->setLine(*line);
    }
    if (!core::isFile(song.id)) {
        row->addAction(new OfflineMark(m_music, song.id));
    }
    if (m_troubleShown && m_music.offline.state(song.id) == services::OfflineSongs::State::Failed) {
        row->setTrouble(tr("Could not be kept"));
        QPushButton* again = tk::ui::button(tr("Try again"), tk::ui::Kind::Default, tk::ui::Size::Small);
        again->setAccessibleDescription(song.title);
        connect(again, &QPushButton::clicked, this, [this, id = song.id] { m_music.offline.retry(id); });
        row->addAction(again);
    }
    if (m_addShown) {
        QToolButton* add = tk::ui::iconButton(u"list-plus"_s, tr("Add to the queue"), {}, tk::ui::Kind::Flat,
                                              tk::ui::Size::Small);
        connect(add, &QToolButton::clicked, this, [this, song] {
            m_music.playback.playLast(song);
            tk::ui::showToast(window(), tr("%1 is in your queue").arg(song.title));
        });
        row->addAction(add);
    }
    if (m_offer) {
        QPushButton* add = tk::ui::button(tr("Add"), tk::ui::Kind::Default, tk::ui::Size::Small, u"plus"_s);
        add->setAccessibleDescription(song.title);
        connect(add, &QPushButton::clicked, this, [this, song] { m_offer(song); });
        row->addAction(add);
    } else {
        row->addAction(likeButton(m_music, song));
    }
    if (m_own && m_songs.size() > 1) {
        addGrip(row, index);
    }
    row->addMenu(m_own ? moreButton(m_music, song, [this, index] { Q_EMIT removeAsked(index); })
                       : moreButton(m_music, song));
    row->setCurrent(m_music.playback.player().song().id == song.id);
    connect(row, &SongRow::clicked, this, [this, index] { Q_EMIT songClicked(index); });
    connect(row, &SongRow::hinted, this, [this, song] { m_music.playback.hint(song); });
    return row;
}

void SongList::showPlaying()
{
    const QString playing = m_music.playback.player().song().id;
    for (int index = 0; index < m_list->count(); ++index) {
        if (auto* row = qobject_cast<SongRow*>(m_list->row(index))) {
            row->setCurrent(row->song().id == playing);
        }
    }
}

void SongList::addGrip(SongRow* row, int index)
{
    auto* grip = new Grip;
    row->addGrip(grip);
    connect(grip, &Grip::held, this, [this, index] { hold(index); });
    connect(grip, &Grip::stepped, this, [this, index](int by) {
        const int to = index + by;
        if (to < 0 || to >= m_list->count()) {
            return;
        }
        Q_EMIT moved(index, to);
        // The keyboard stays on the song that moved.
        m_list->reveal(to);
        if (QWidget* there = m_list->row(to)) {
            there->findChild<Grip*>()->setFocus(Qt::OtherFocusReason);
        }
    });
}

void SongList::hold(int index)
{
    m_held = index;
    m_gap = index;
    // The list holds the pointer, not the row: that may be gone when the list has scrolled.
    grabMouse(Qt::ClosedHandCursor);
    grabKeyboard();
    m_along.start();
    placeLine();
}

void SongList::drop(bool take)
{
    if (m_held < 0) {
        return;
    }
    const int from = std::exchange(m_held, -1);
    const int to = m_gap > from ? m_gap - 1 : m_gap;
    m_along.stop();
    m_line->hide();
    releaseMouse();
    releaseKeyboard();
    if (take && to != from) {
        Q_EMIT moved(from, to);
    }
}

void SongList::placeLine()
{
    const int last = m_list->count() - 1;
    const bool still = m_gap == m_held || m_gap == m_held + 1;
    const int y = m_gap > last ? m_list->rowRect(last).bottom() + 1 : m_list->rowRect(m_gap).top();
    m_line->setGeometry(0, std::clamp(y - (kLine / 2), 0, height() - kLine), width(), kLine);
    m_line->raise();
    m_line->setVisible(!still);
}

void SongList::scrollAlong()
{
    QWidget* above = parentWidget();
    while (above != nullptr && qobject_cast<QScrollArea*>(above) == nullptr) {
        above = above->parentWidget();
    }
    const auto* area = qobject_cast<QScrollArea*>(above);
    if (area == nullptr) {
        return;
    }
    const int y = area->viewport()->mapFromGlobal(QCursor::pos()).y();
    const int edge = m_list->rowRect(0).height();
    const int past = y < edge ? y - edge : std::max(0, y - (area->viewport()->height() - edge));
    if (past != 0) {
        QScrollBar* bar = area->verticalScrollBar();
        bar->setValue(bar->value() + std::clamp(past / kSlower, -edge, edge));
    }
}

void SongList::mouseMoveEvent(QMouseEvent* event)
{
    if (m_held < 0) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const int step = m_list->count() > 1 ? m_list->rowRect(1).top() - m_list->rowRect(0).top() : height();
    m_gap = std::clamp(static_cast<int>(event->position().y() + (step / 2.0)) / step, 0, m_list->count());
    placeLine();
}

void SongList::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_held < 0) {
        QWidget::mouseReleaseEvent(event);
        return;
    }
    drop(true);
}

void SongList::keyPressEvent(QKeyEvent* event)
{
    if (m_held < 0) {
        QWidget::keyPressEvent(event);
    } else if (event->key() == Qt::Key_Escape) {
        drop(false);
    }
}

void SongList::hideEvent(QHideEvent* event)
{
    drop(false);
    QWidget::hideEvent(event);
}

} // namespace olivia::ui
