#pragma once

#include "core/music/page.h"
#include "core/music/queue.h"
#include "core/music/song.h"

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QSqlDatabase>
#include <QString>

#include <chrono>

class QSqlQuery;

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
    [[nodiscard]] bool isKept() const { return m_kept; }

    void setLiked(const core::Song& song, bool liked);
    [[nodiscard]] bool isLiked(const QString& songId) const { return m_liked.contains(songId); }
    /// The latest first.
    [[nodiscard]] QList<core::Song> liked() const;
    [[nodiscard]] qsizetype likedCount() const { return m_liked.size(); }

    /// Albums, artists and playlists of the catalogue, by their page.
    void setLiked(const core::Card& card, bool liked);
    [[nodiscard]] bool isPageLiked(const QString& pageId) const { return m_likedPages.contains(pageId); }
    [[nodiscard]] QList<core::Card> likedPages(core::Kind kind) const;

    /// Olivia never picks it again, until it is liked.
    void setNotForMe(const core::Song& song);
    void takeBackNotForMe(const QString& songId);
    [[nodiscard]] bool isNotForMe(const QString& songId) const { return m_notForMe.contains(songId); }

    void addPlay(const core::Song& song, std::chrono::milliseconds heard, const QDateTime& at);
    /// Every song once, the latest first.
    [[nodiscard]] QList<core::Song> recentlyPlayed(int most) const;
    /// Songs that were liked or heard at any time, in no order.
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
    /// Forgets everything heard, and returns it for restorePlays().
    QList<Play> clearPlays();
    void restorePlays(const QList<Play>& plays);

    /// A list worth keeping for a while, such as the songs like another one. Those made before
    /// `since` are gone.
    void keepList(const QString& name, const QList<core::Song>& songs);
    [[nodiscard]] QList<core::Song> list(const QString& name, const QDateTime& since) const;

    void keepSession(const Session& session);
    [[nodiscard]] Session session() const;

Q_SIGNALS:
    void likedChanged(const QString& songId, bool liked);
    void likedPageChanged(const QString& pageId, bool liked);
    void played();

private:
    bool open(const QString& file);
    bool run(const QString& statement) const;
    static bool run(QSqlQuery& query);
    void keepState(const QString& name, const QString& value);
    [[nodiscard]] QString state(const QString& name) const;
    [[nodiscard]] QSqlQuery prepared(const QString& statement) const;
    void keepSong(const core::Song& song);
    [[nodiscard]] QList<core::Song> songsOf(QSqlQuery& query) const;
    [[nodiscard]] QSet<QString> idsIn(const QString& table, const QString& column) const;

    QString m_name;
    QSqlDatabase m_store;
    bool m_kept = false;
    QSet<QString> m_liked;
    QSet<QString> m_notForMe;
    QSet<QString> m_likedPages;
    /// Of what was liked; read again after a like.
    mutable std::optional<QSet<QString>> m_likedArtists;
};

} // namespace olivia::services
