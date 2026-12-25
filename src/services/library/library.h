#pragma once

#include "core/music/page.h"
#include "core/music/queue.h"
#include "core/music/recap.h"
#include "core/music/song.h"
#include "services/home/hidden_suggestions.h"
#include "services/library/kept_queue.h"
#include "services/library/playlists.h"
#include "services/library/store.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

#include <chrono>

namespace olivia::services {

/// What the listener liked, turned away and heard, and the queue as it was left: kept in one
/// file on this computer.
class Library : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Library)

public:
    /// What is there again at the next start.
    struct Session
    {
        core::Queue::Songs songs;
        std::chrono::milliseconds position{0};
    };

    explicit Library(const QString& file, QObject* parent = nullptr);
    ~Library() override;

    /// False when the file cannot be used; everything then lasts until the app is closed.
    [[nodiscard]] bool isKept() const { return m_store.isKept(); }

    /// The listener's own.
    [[nodiscard]] Playlists& playlists() { return m_playlists; }
    /// Suggestions and shelves the listener took off Home.
    [[nodiscard]] HiddenSuggestions& hiddenOnHome() { return m_hiddenOnHome; }
    /// Where the listener's own files are kept account of.
    [[nodiscard]] Store& store() { return m_store; }

    void setLiked(const core::Song& song, bool liked);
    [[nodiscard]] bool isLiked(const QString& songId) const { return m_liked.contains(songId); }
    /// The latest first.
    [[nodiscard]] QList<core::Song> liked() const;
    /// Stations can be liked too, but are not among the songs.
    [[nodiscard]] qsizetype likedCount() const;

    /// Albums, artists and playlists of the catalogue, by their page.
    /// The catalogue has it no more, or not here.
    void setGone(const QString& songId, bool gone);
    [[nodiscard]] bool isGone(const QString& songId) const { return m_gone.contains(songId); }
    /// Puts `other` in its place among the liked songs and in every playlist.
    void swapSong(const core::Song& song, const core::Song& other);

    void setLiked(const core::Card& card, bool liked);
    [[nodiscard]] bool isPageLiked(const QString& pageId) const { return m_likedPages.contains(pageId); }
    [[nodiscard]] QList<core::Card> likedPages(core::Kind kind) const;

    /// Olivia never picks it again, until it is liked.
    void setNotForMe(const core::Song& song);
    void takeBackNotForMe(const QString& songId);
    /// The latest first.
    [[nodiscard]] QList<core::Song> notForMe() const;
    /// An artist by its page: none of its songs is picked.
    void setNotForMe(const core::Card& artist);
    void takeBackArtist(const QString& pageId);
    [[nodiscard]] QList<core::Card> artistsNotForMe() const;
    [[nodiscard]] bool isArtistNotForMe(const QString& pageId) const;
    [[nodiscard]] bool isNotForMe(const QString& songId) const { return m_notForMe.contains(songId); }
    /// The song itself, or one of its artists.
    [[nodiscard]] bool isNotForMe(const core::Song& song) const;

    /// While it does not learn, likes and plays say nothing about the listener's taste.
    void setLearns(bool learns);
    [[nodiscard]] bool learns() const { return m_learns; }
    /// Plays until now say nothing any more; they stay in the history.
    void forgetLearned();

    void addPlay(const core::Song& song, std::chrono::milliseconds heard, const QDateTime& at);
    /// Every song once, the latest first.
    [[nodiscard]] QList<core::Song> recentlyPlayed(int most) const;
    /// The latest one that may be learned from.
    [[nodiscard]] QList<core::Song> lastLearned() const;
    /// Songs that were liked or heard since it learns, in no order.
    [[nodiscard]] QList<core::Song> known(int most) const;
    [[nodiscard]] QList<core::Song> playedSince(const QDateTime& since) const;

    /// The songs heard and liked most, one for each artist.
    [[nodiscard]] QList<core::Song> favourites(int most) const;
    /// Whether the listener liked something by one of its artists.
    [[nodiscard]] bool isFavoured(const core::Song& song) const;

    struct Play
    {
        QString songId;
        QDateTime at;
        std::chrono::milliseconds heard;
    };
    [[nodiscard]] QList<core::Heard> heard(const QDateTime& from, const QDateTime& until) const;
    [[nodiscard]] QList<core::Song> songsHeard(const QDateTime& from, const QDateTime& until) const;
    /// The first day of every month something was heard in, the latest first.
    [[nodiscard]] QList<QDate> monthsHeard() const;
    /// How many different songs were heard at any time.
    [[nodiscard]] int songsHeardCount() const;
    /// One song or none.
    [[nodiscard]] QList<core::Song> song(const QString& id) const;
    /// The file was changed by other means.
    void readAnew();

    /// Forgets everything heard, and returns it for restorePlays().
    QList<Play> clearPlays();
    /// Songs heard since the first one.
    [[nodiscard]] int playCount() const;
    void restorePlays(const QList<Play>& plays);

    /// A list worth keeping for a while, such as the songs like another one. Those made before
    /// `since` are gone.
    void keepList(const QString& name, const QList<core::Song>& songs);
    [[nodiscard]] QList<core::Song> list(const QString& name, const QDateTime& since) const;

    void keepSession(const Session& session);
    [[nodiscard]] Session session() const;

Q_SIGNALS:
    /// Without an id any of them may have changed.
    void likedChanged(const QString& songId, bool liked);
    void goneChanged(const QString& songId);
    void likedPageChanged(const QString& pageId, bool liked);
    /// What was changed is not written to the disk.
    void notWritten();
    void played();
    /// What may be learned from is another now.
    void tasteChanged();
    void notForMeChanged();

private:
    void keepState(const QString& name, const QString& value);
    [[nodiscard]] QString state(const QString& name) const;
    void readArtistsNotForMe();
    [[nodiscard]] QSet<QString> idsIn(const QString& table, const QString& column) const;

    Store m_store;
    Playlists m_playlists;
    HiddenSuggestions m_hiddenOnHome;
    KeptQueue m_queue;
    QSet<QString> m_liked;
    QSet<QString> m_gone;
    QSet<QString> m_notForMe;
    QSet<QString> m_likedPages;
    /// By their names, as songs do not always say an artist's page.
    QHash<QString, QString> m_artistsNotForMe;
    bool m_learns = true;
    qint64 m_learnsFrom = 0;
    /// Of what was liked; read again after a like.
    mutable std::optional<QSet<QString>> m_likedArtists;
};

} // namespace olivia::services
