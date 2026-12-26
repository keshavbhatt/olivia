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

    /// All of it but what played before, to keep and to bring back.
    struct Songs
    {
        std::optional<Song> current{};
        std::optional<Song> chosen{};
        QList<Song> queued{};
        QList<Song> list{};
        QList<Song> picked{};
        QString listName{};
    };
    [[nodiscard]] Songs songs() const;
    void restore(const Songs& songs);

    /// One song by itself. The songs the listener queued stay.
    void play(const Song& song);
    /// A song of a list, which goes on with the songs after it. `name` is what the list is called.
    void play(const QList<Song>& list, qsizetype from, const QString& name = {});

    /// More songs at the end of the list; mixed, they go anywhere after its next song.
    void addToList(const QList<Song>& songs);

    void playNext(const Song& song) { m_queued.prepend(song); }
    void playLast(const Song& song) { m_queued.append(song); }
    void setPicked(const QList<Song>& songs) { m_picked = songs; }
    void addPicked(const QList<Song>& songs) { m_picked.append(songs); }
    /// Mixes the rest of the list, and lists played from now on; turned off, the songs that are
    /// left go back to their order.
    void setShuffled(bool shuffled);
    [[nodiscard]] bool isShuffled() const { return m_shuffled; }
    /// The picks go on from the current song, whoever chose it.
    void chooseCurrent() { m_chosen = m_current; }
    void removeAt(Part part, qsizetype index);
    void move(Part part, qsizetype from, qsizetype to);
    void clear(Part part);

    /// Goes to the next song, or the one before; false when there is none.
    bool next();
    bool previous();

    [[nodiscard]] const std::optional<Song>& current() const { return m_current; }
    /// Every song after the current one, in order.
    [[nodiscard]] QList<Song> coming() const { return m_queued + m_list + m_picked; }
    [[nodiscard]] const QList<Song>& part(Part part) const;
    [[nodiscard]] const QString& listName() const { return m_listName; }
    [[nodiscard]] const QList<Song>& played() const { return m_played; }
    /// The last song the listener chose: the picks go on from it, not from one another.
    [[nodiscard]] const std::optional<Song>& chosen() const { return m_chosen; }

    /// How many played songs previous() can go back over.
    static constexpr qsizetype kMostPlayed = 200;

private:
    [[nodiscard]] QList<Song>& songsIn(Part part);
    void mix();
    void begin(const Song& song);

    std::optional<Song> m_current;
    std::optional<Song> m_chosen;
    QList<Song> m_played;
    QList<Song> m_queued;
    QList<Song> m_list;
    /// The list in its own order, while it is mixed.
    QList<Song> m_ordered;
    bool m_shuffled = false;
    QString m_listName;
    QList<Song> m_picked;
};

} // namespace olivia::core
