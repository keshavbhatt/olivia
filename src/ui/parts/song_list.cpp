#include "ui/parts/song_list.h"

#include "services/library/library.h"
#include "services/offline/offline_songs.h"
#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/parts/grip.h"
#include "ui/parts/offline_parts.h"
#include "ui/parts/row_mover.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_row.h"

#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace olivia::ui {

SongList::SongList(const Music& music, Look look, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_look(look)
    , m_list(new tk::ui::LongList([this](int index) { return makeRow(index); }))
    , m_mover(new RowMover(this, {.count = [this] { return m_list->count(); },
                                  .rect = [this](int index) { return m_list->rowRect(index); }}))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->addWidget(m_list);
    connect(m_mover, &RowMover::moved, this, &SongList::moved);
    connect(m_mover, &RowMover::stepped, this, &SongList::step);
    connect(&music.library, &services::Library::goneChanged, this, [this](const QString& songId) {
        if (std::ranges::find(m_songs, songId, &core::Song::id) != m_songs.end()) {
            m_list->refresh();
        }
    });
    connect(&music.playback.player(), &services::Player::songChanged, this, &SongList::showPlaying);
}

SongList::~SongList() = default;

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
    if (m_music.library.isGone(song.id) && !m_music.offline.isKept(song.id)) {
        row->setTrouble(tr("Not available online"));
        if (m_findShown) {
            QPushButton* other =
                tk::ui::button(tr("Find another"), tk::ui::Kind::Default, tk::ui::Size::Small);
            other->setObjectName(u"findAnother"_s);
            other->setToolTip(tk::ui::plainTip(tr("Look for the same song elsewhere")));
            other->setAccessibleDescription(song.title);
            connect(other, &QPushButton::clicked, this,
                    [this, song] { findAnother(m_music, song, window()); });
            row->addAction(other);
        }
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
    m_mover->follow(grip, index);
}

void SongList::step(int from, int to)
{
    Q_EMIT moved(from, to);
    // The keyboard stays on the song that moved.
    m_list->reveal(to);
    if (QWidget* there = m_list->row(to)) {
        there->findChild<Grip*>()->setFocus(Qt::OtherFocusReason);
    }
}

} // namespace olivia::ui
