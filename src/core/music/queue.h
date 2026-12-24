#pragma once

#include "core/music/song.h"

#include <QList>

#include <optional>

namespace olivia::core {

/// What plays, what played before it and what comes after: first the songs the listener queued,
/// then the rest of the list the song was started from, then the songs Olivia picked.
class Queue
{
public:
    enum class Part
    {
        Queued,
        List,
        Picked,
    };

    /// One song by itself. The songs the listener queued stay.
    void play(const Song& song);
    /// A song of a list, which goes on with the songs after it.
    void play(const QList<Song>& list, qsizetype from);

    void playNext(const Song& song) { m_queued.prepend(song); }
    void playLast(const Song& song) { m_queued.append(song); }
    void setPicked(const QList<Song>& songs) { m_picked = songs; }
    void addPicked(const QList<Song>& songs) { m_picked.append(songs); }
    void removeAt(Part part, qsizetype index);
    void clearQueued() { m_queued.clear(); }

    /// Goes to the next song, or the one before; false when there is none.
    bool next();
    bool previous();

    [[nodiscard]] const std::optional<Song>& current() const { return m_current; }
    /// Every song after the current one, in order.
    [[nodiscard]] QList<Song> coming() const { return m_queued + m_list + m_picked; }
    [[nodiscard]] const QList<Song>& part(Part part) const;
    [[nodiscard]] const QList<Song>& played() const { return m_played; }
    /// The last song the listener chose: the picks go on from it, not from one another.
    [[nodiscard]] const std::optional<Song>& chosen() const { return m_chosen; }

    /// How many played songs previous() can go back over.
    static constexpr qsizetype kMostPlayed = 200;

private:
    void begin(const Song& song);

    std::optional<Song> m_current;
    std::optional<Song> m_chosen;
    QList<Song> m_played;
    QList<Song> m_queued;
    QList<Song> m_list;
    QList<Song> m_picked;
};

} // namespace olivia::core
