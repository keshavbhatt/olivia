#include "core/music/queue.h"

#include <QMultiHash>
#include <QRandomGenerator>

#include <algorithm>
#include <utility>

namespace olivia::core {

void Queue::begin(const Song& song)
{
    if (m_current) {
        m_played.append(*m_current);
        if (m_played.size() > kMostPlayed) {
            m_played.removeFirst();
        }
    }
    m_current = song;
}

void Queue::play(const Song& song)
{
    begin(song);
    m_chosen = song;
    m_list.clear();
    m_picked.clear();
}

void Queue::play(const QList<Song>& list, qsizetype from, const QString& name)
{
    if (from < 0 || from >= list.size()) {
        return;
    }
    play(list.at(from));
    m_listName = name;
    m_list = list.sliced(from + 1);
    if (m_shuffled) {
        // Mixed, the songs before it have their turn too.
        m_list = list;
        m_list.removeAt(from);
        mix();
    }
}

void Queue::addToList(const QList<Song>& songs)
{
    if (!m_shuffled) {
        m_list.append(songs);
        return;
    }
    m_ordered.append(songs);
    for (const Song& song : songs) {
        const qsizetype first = std::min<qsizetype>(1, m_list.size());
        m_list.insert(QRandomGenerator::global()->bounded(first, m_list.size() + 1), song);
    }
}

void Queue::setShuffled(bool shuffled)
{
    if (shuffled == m_shuffled) {
        return;
    }
    m_shuffled = shuffled;
    if (shuffled) {
        mix();
        return;
    }
    QMultiHash<QString, Song> left;
    for (const Song& song : std::as_const(m_list)) {
        left.insert(song.id, song);
    }
    QList<Song> ordered;
    for (const Song& song : std::as_const(m_ordered)) {
        if (const auto here = left.find(song.id); here != left.end()) {
            ordered.append(*here);
            left.erase(here);
        }
    }
    // Those that came after it was mixed, in the order they stand in.
    for (const Song& song : std::as_const(m_list)) {
        if (const auto here = left.find(song.id); here != left.end()) {
            ordered.append(*here);
            left.erase(here);
        }
    }
    m_list = ordered;
    m_ordered.clear();
}

void Queue::mix()
{
    m_ordered = m_list;
    std::shuffle(m_list.begin(), m_list.end(), *QRandomGenerator::global());
}

Queue::Songs Queue::songs() const
{
    return {.current = m_current,
            .chosen = m_chosen,
            .queued = m_queued,
            .list = m_list,
            .picked = m_picked,
            .listName = m_listName};
}

void Queue::restore(const Songs& songs)
{
    m_current = songs.current;
    m_chosen = songs.chosen;
    m_queued = songs.queued;
    m_list = songs.list;
    m_picked = songs.picked;
    m_listName = songs.listName;
    m_ordered = m_list;
    m_played.clear();
}

const QList<Song>& Queue::part(Part part) const
{
    switch (part) {
    case Part::Queued:
        return m_queued;
    case Part::List:
        return m_list;
    case Part::Picked:
        break;
    }
    return m_picked;
}

QList<Song>& Queue::songsIn(Part part)
{
    return part == Part::Queued ? m_queued : (part == Part::List ? m_list : m_picked);
}

void Queue::clear(Part part)
{
    songsIn(part).clear();
}

void Queue::removeAt(Part part, qsizetype index)
{
    QList<Song>& songs = songsIn(part);
    if (index >= 0 && index < songs.size()) {
        songs.removeAt(index);
    }
}

void Queue::move(Part part, qsizetype from, qsizetype to)
{
    QList<Song>& songs = songsIn(part);
    if (from >= 0 && from < songs.size() && to >= 0 && to < songs.size()) {
        songs.move(from, to);
    }
}

bool Queue::next()
{
    if (!m_queued.isEmpty()) {
        begin(m_queued.takeFirst());
        m_chosen = m_current;
        return true;
    }
    if (!m_list.isEmpty()) {
        begin(m_list.takeFirst());
        m_chosen = m_current;
        return true;
    }
    if (!m_picked.isEmpty()) {
        begin(m_picked.takeFirst());
        return true;
    }
    return false;
}

bool Queue::previous()
{
    if (m_played.isEmpty()) {
        return false;
    }
    if (m_current) {
        // Next leads back to it.
        m_queued.prepend(*m_current);
    }
    m_current = m_played.takeLast();
    return true;
}

} // namespace olivia::core
