#include "core/music/queue.h"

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

void Queue::play(const QList<Song>& list, qsizetype from)
{
    if (from < 0 || from >= list.size()) {
        return;
    }
    play(list.at(from));
    m_list = list.sliced(from + 1);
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

void Queue::removeAt(Part part, qsizetype index)
{
    QList<Song>& songs = part == Part::Queued ? m_queued : (part == Part::List ? m_list : m_picked);
    if (index >= 0 && index < songs.size()) {
        songs.removeAt(index);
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
