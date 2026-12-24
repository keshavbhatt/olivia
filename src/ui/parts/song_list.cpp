#include "ui/parts/song_list.h"

#include "services/playback/playback.h"
#include "tk/ui/buttons.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "ui/parts/song_actions.h"
#include "ui/parts/song_row.h"

#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace olivia::ui {

SongList::SongList(const Music& music, Look look, QWidget* parent)
    : QWidget(parent)
    , m_music(music)
    , m_look(look)
    , m_list(new tk::ui::LongList([this](int index) { return makeRow(index); }))
{
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->addWidget(m_list);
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
    if (m_addShown) {
        QToolButton* add = tk::ui::iconButton(u"list-plus"_s, tr("Add to the queue"), {}, tk::ui::Kind::Flat,
                                              tk::ui::Size::Small);
        connect(add, &QToolButton::clicked, this, [this, song] {
            m_music.playback.playLast(song);
            tk::ui::showToast(window(), tr("%1 is in your queue").arg(song.title));
        });
        row->addAction(add);
    }
    row->addAction(likeButton(m_music, song));
    row->addMenu(moreButton(m_music, song));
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

} // namespace olivia::ui
